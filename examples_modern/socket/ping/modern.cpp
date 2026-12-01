// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/ping/testprog.cpp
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
 
Modern equivalent of the ping example. The legacy program opens a raw
ICMP socket, which needs root or a setuid binary. Linux (and macOS)
also offer unprivileged ICMP "ping sockets" (SOCK_DGRAM with
IPPROTO_ICMP, allowed by net.ipv4.ping_group_range), so this program
needs no privileges. The echo request is a std::array of bytes, the
round trip is timed with std::chrono::steady_clock, the socket is
closed by an RAII guard, and poll() waits with a timeout. If ping
sockets are not allowed on the host the program says so and exits 0.

Usage: modern [IPv4 address]   (default 127.0.0.1)
*/
// ----------------------------------------------------------- // 
#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <netinet/ip_icmp.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

struct Fd {                                    // RAII for a descriptor
  int fd;
  ~Fd() { if(fd >= 0) close(fd); }
};

int main(int argc, char **argv)
{
  const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
  sockaddr_in to{};
  to.sin_family = AF_INET;
  if(inet_pton(AF_INET, host.c_str(), &to.sin_addr) != 1) {
    std::cout << "Not an IPv4 address: " << host << "\n";
    return 1;
  }
  Fd s{socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP)};
  if(s.fd < 0) {
    std::cout << "ICMP ping sockets are not allowed here (" << std::strerror(errno)
              << "); skipped\n";
    return 0;
  }

  std::array<unsigned char, 8 + 32> packet{};  // ICMP header + 32 data bytes
  packet[0] = ICMP_ECHO;                       // Type 8, code 0
  for(std::size_t i = 8; i < packet.size(); i++) packet[i] = static_cast<unsigned char>(i);
  // The kernel fills in the identifier and checksum for ping sockets

  for(int seq = 1; seq <= 3; seq++) {
    packet[6] = 0; packet[7] = static_cast<unsigned char>(seq);
    auto start = std::chrono::steady_clock::now();
    if(sendto(s.fd, packet.data(), packet.size(), 0,
              reinterpret_cast<sockaddr *>(&to), sizeof to) < 0) {
      std::cout << "sendto: " << std::strerror(errno) << "\n";
      return 1;
    }
    pollfd p{s.fd, POLLIN, 0};
    if(poll(&p, 1, 1000) <= 0) { std::cout << "Request timed out\n"; continue; }
    std::array<unsigned char, 1500> reply{};
    ssize_t n = recv(s.fd, reply.data(), reply.size(), 0);
    auto rtt = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start);
    if(n >= 8 && reply[0] == ICMP_ECHOREPLY)
      std::cout << "Reply from " << host << ": bytes=" << n - 8 << " seq=" << seq
                << " time=" << rtt.count() << " ms\n";
  }
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
