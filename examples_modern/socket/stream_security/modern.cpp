// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/stream_security/testprog.cpp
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
 
Modern equivalent of the gxStream data path checks, applied to the
modern block code in common/block_frame.h over a socket pair:

  request   A peer that announces a 4 GB block gets nothing back and
            nothing is allocated (the length is checked first).
  sized     A block longer than the reader's maximum is refused.
  magic     A header with the wrong magic number is refused.
  short     A peer that closes in the middle of a block is an error,
            not a short block.
  result64  A 64-bit value survives the trip, in a fixed byte order
            (std::endian), with std::bit_cast for the bytes.
  plain     Blocks of 0, 1 and 4096 bytes round trip.

The mutual TLS checks of the legacy program belong to gxStream itself
(see socket_cache); this program covers the data path. Returns 0 if
every check passes.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

#include "../common/block_frame.h"

using namespace block_frame;
static int failures = 0;

static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

struct SocketPair {                          // RAII for socketpair()
  int fd[2] = {-1, -1};
  SocketPair() { ::socketpair(AF_UNIX, SOCK_STREAM, 0, fd); }
  ~SocketPair() { for(int f : fd) if(f >= 0) ::close(f); }
  void close_writer() { ::close(fd[0]); fd[0] = -1; }
};

static void send_raw_header(int fd, std::uint32_t m, std::uint32_t len)
{
  std::array<std::uint32_t, 2> h = {to_little(m), to_little(len)};
  write_all(fd, std::as_bytes(std::span(h)));
}

int main()
{
  { SocketPair p; send_raw_header(p.fd[0], magic, 0xffffffffu); p.close_writer();
    check(!read_block(p.fd[1], 1 << 20), "request: a 4 GB block announcement is refused"); }
  { SocketPair p; std::vector<std::byte> big(5000);
    write_block(p.fd[0], big); p.close_writer();
    check(!read_block(p.fd[1], 4096), "sized: a block over the maximum is refused"); }
  { SocketPair p; send_raw_header(p.fd[0], 0x12345678, 4); p.close_writer();
    check(!read_block(p.fd[1], 4096), "magic: a bad header is refused"); }
  { SocketPair p; send_raw_header(p.fd[0], magic, 100);
    std::array<std::byte, 10> part{}; write_all(p.fd[0], part); p.close_writer();
    check(!read_block(p.fd[1], 4096), "short: a block cut short is an error"); }
  { SocketPair p;
    const std::int64_t addr = 0x0123456789abcdefLL;
    auto bytes = std::bit_cast<std::array<std::byte, 8>>(addr);  // C++20
    if constexpr(std::endian::native == std::endian::big)
      for(std::size_t i = 0; i < 4; i++) std::swap(bytes[i], bytes[7 - i]);
    write_block(p.fd[0], bytes);
    auto back = read_block(p.fd[1], 8);
    std::int64_t got = 0;
    if(back && back->size() == 8) {
      std::array<std::byte, 8> b{};
      std::copy(back->begin(), back->end(), b.begin());
      if constexpr(std::endian::native == std::endian::big)
        for(std::size_t i = 0; i < 4; i++) std::swap(b[i], b[7 - i]);
      got = std::bit_cast<std::int64_t>(b);
    }
    check(got == addr, "result64: a 64-bit file address round trips"); }
  { SocketPair p; bool ok = true;
    for(std::size_t n : {std::size_t(0), std::size_t(1), std::size_t(4096)}) {
      std::vector<std::byte> data(n, std::byte{0x5a});
      write_block(p.fd[0], data);
      auto back = read_block(p.fd[1], 4096);
      ok = ok && back && *back == data;
    }
    check(ok, "plain: blocks of 0, 1 and 4096 bytes round trip"); }
  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
