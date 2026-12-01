// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/tcp_send_file/tcp_send_file.cpp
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
 
Modern equivalent of tcp_send_file: send a file over a TCP stream. The
file is read with std::ifstream into a std::vector<char> buffer (no
memset, no null terminator, no special case for the last block), the
size comes from std::filesystem::file_size, and a receiver std::jthread
on 127.0.0.1 counts the bytes so the program checks itself.

Usage: modern [FILE]  (default: this program's own executable)
       modern HOST PORT FILE  (send to a server, like the legacy program)
*/
// ----------------------------------------------------------- // 
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <thread>
#include <vector>

#include "../common/modern_net.h"

using namespace modern_net;
namespace fs = std::filesystem;

// Sends the whole file; returns the bytes sent or -1
long long send_file(gxSocket &client, const fs::path &file)
{
  std::ifstream in(file, std::ios::binary);
  if(!in) return -1;
  std::vector<char> buf(64 * 1024);
  long long total = 0;
  while(in.read(buf.data(), std::streamsize(buf.size())) || in.gcount() > 0) {
    int n = int(in.gcount());
    if(client.Send(buf.data(), n) != n) return -1;  // Send() sends it all
    total += n;
  }
  return total;
}

int main(int argc, char **argv)
{
  ignore_sigpipe();
  SocketLibrary lib;
  if(argc == 4) {
    gxSocket client(SOCK_STREAM, gxsPort_t(std::atoi(argv[2])), argv[1]);
    if(client.Connect() < 0) { std::cout << client.SocketExceptionMessage() << "\n"; return 1; }
    long long sent = send_file(client, argv[3]);
    std::cout << "Sent " << sent << " bytes\n";
    return sent < 0;
  }
  const fs::path file = argc > 1 ? fs::path(argv[1]) : fs::path(argv[0]);

  gxSocket server;
  int port = listen_loopback(server);
  std::promise<long long> received;
  auto result = received.get_future();
  std::jthread rx([&] {
    long long total = 0;
    if(server.Accept() >= 0) {
      std::vector<char> buf(64 * 1024);
      for(int n; (n = server.RawRemoteRead(buf.data(), int(buf.size()))) > 0;) total += n;
    }
    received.set_value(total);
  });

  gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
  if(client.Connect() < 0) { std::cout << client.SocketExceptionMessage() << "\n"; return 1; }
  long long sent = send_file(client, file);
  client.Close();                                   // End of the stream
  long long got = result.get();
  std::cout << "File " << file.filename().string() << ": " << fs::file_size(file)
            << " bytes, sent " << sent << ", received " << got << "\n";
  return (sent == got && got == (long long)fs::file_size(file)) ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
