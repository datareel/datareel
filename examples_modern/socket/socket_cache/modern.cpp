// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/socket_cache/client.cpp examples_socket/socket_cache/gxsfile.cpp examples_socket/socket_cache/server.cpp
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 11/30/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or 
modify it under the terms of the GNU Lesser General Public 
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version. 
  
This library is distributed in the hope that it will be useful, 
but WITHOUT ANY WARRANTY; without even the implied warranty of 
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU 
Lesser General Public License for more details.
 
You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.
 
Modern equivalent of the device cache client and server, which move a
file through cache buckets over a gxStream connection. This program
moves a file as length-prefixed blocks over a TCP stream on 127.0.0.1
(common/block_frame.h): the client reads the file with std::ifstream
into a std::vector<std::byte> bucket and sends each one as a block; the
server, a std::jthread, writes each block it receives with
std::ofstream and stops at an empty block. The server checks every
block length against a maximum before it allocates. Both files are
compared at the end.

For production transfers between DataReel programs keep gxStream: it
has the mutual TLS client authentication of the legacy server
(--client-ca, --allow-fingerprint, --allow-cn); this example shows the
modern C++ for the data path only.

Usage: modern [FILE]   (default: this program's own executable)
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <thread>
#include <vector>

#include "../common/block_frame.h"
#include "../common/modern_net.h"

using namespace modern_net;
namespace fs = std::filesystem;

constexpr std::size_t bucket_size = 4096;

bool same_file(const fs::path &a, const fs::path &b)
{
  std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
  return std::equal(std::istreambuf_iterator<char>(fa), {}, std::istreambuf_iterator<char>(fb), {});
}

int main(int argc, char **argv)
{
  SocketLibrary lib;
  const fs::path in = argc > 1 ? fs::path(argv[1]) : fs::path(argv[0]);
  const fs::path out = "modern_socket_cache.out";

  gxSocket server;
  int port = listen_loopback(server);
  if(port < 0) return 1;
  std::promise<std::size_t> blocks_received;
  auto result = blocks_received.get_future();
  std::jthread rx([&] {
    std::size_t blocks = 0;
    if(server.Accept() >= 0) {
      std::ofstream dst(out, std::ios::binary | std::ios::trunc);
      while(auto block = block_frame::read_block(server.GetRemoteSocket(), bucket_size)) {
        if(block->empty()) break;              // End of the file
        dst.write(reinterpret_cast<const char *>(block->data()), std::streamsize(block->size()));
        blocks++;
      }
    }
    blocks_received.set_value(blocks);
  });

  gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
  if(client.Connect() < 0) { std::cout << client.SocketExceptionMessage() << "\n"; return 1; }
  std::ifstream src(in, std::ios::binary);
  std::vector<std::byte> bucket(bucket_size);
  std::size_t sent = 0;
  while(src.read(reinterpret_cast<char *>(bucket.data()), std::streamsize(bucket.size())) ||
        src.gcount() > 0) {
    if(!block_frame::write_block(client.GetSocket(), std::span(bucket).first(std::size_t(src.gcount()))))
      break;
    sent++;
  }
  block_frame::write_block(client.GetSocket(), {});   // Empty block: done
  std::size_t received = result.get();
  client.Close();
  bool same = same_file(in, out);
  std::cout << "Sent " << sent << " blocks, server wrote " << received << "; files "
            << (same ? "match" : "DIFFER") << " (" << fs::file_size(in) << " bytes)\n";
  fs::remove(out);
  return same && sent == received ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
