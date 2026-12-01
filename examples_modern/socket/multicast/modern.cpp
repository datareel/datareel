// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/multicast/client.cpp examples_socket/multicast/server.cpp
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
 
Modern equivalent of the UDP multicast client and server. A receiver
std::jthread joins the group (IP_ADD_MEMBERSHIP) and reads datagrams
with a select() timeout and a std::stop_token; main() sends to the group
with IP_MULTICAST_LOOP on, so this host's receiver gets the messages.
The group address is parsed with inet_pton() (inet_addr() cannot report
errors). If the host has no multicast route (some containers), the
program says so and exits 0.

Usage: modern [GROUP [PORT]]   (default 239.255.42.99 47312)
*/
// ----------------------------------------------------------- // 
#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#include "../common/modern_net.h"

using namespace std::chrono_literals;
using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  std::string group = argc > 1 ? argv[1] : "239.255.42.99";
  int port = argc > 2 ? std::atoi(argv[2]) : 47312;
  ip_mreq mreq{};
  if(inet_pton(AF_INET, group.c_str(), &mreq.imr_multiaddr) != 1) {
    std::cout << "Not an IPv4 address: " << group << "\n";
    return 1;
  }
  mreq.imr_interface.s_addr = htonl(INADDR_ANY);

  gxSocket rx(SOCK_DGRAM, SOCK_DGRAM, IPPROTO_UDP, port);
  int reuse = 1;
  rx.SetSockOpt(SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
  if(!rx || rx.Bind() < 0) { std::cout << rx.SocketExceptionMessage() << "\n"; return 1; }
  if(rx.SetSockOpt(IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof mreq) < 0) {
    std::cout << "Cannot join " << group << " (no multicast route here); skipped\n";
    return 0;
  }

  std::atomic<int> received{0};
  std::jthread receiver([&](std::stop_token st) {
    std::string buf(4096, '\0');
    while(!st.stop_requested()) {
      if(rx.ReadSelect(rx.GetSocket(), 0, 100000) <= 0) continue;
      int n = rx.RawReadFrom(buf.data(), int(buf.size()));
      if(n < 0) return;
      std::cout << "Received: " << std::string_view(buf.data(), std::size_t(n));
      received++;
    }
  });

  gxSocket tx(SOCK_DGRAM, SOCK_DGRAM, IPPROTO_UDP, port, group.data());
  unsigned char loop = 1, ttl = 1;           // Deliver here; stay on this LAN
  tx.SetSockOpt(IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof loop);
  tx.SetSockOpt(IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof ttl);
  bool sent = false;
  for(int i = 0; i < 3; i++) {
    std::string msg = "Multicast message " + std::to_string(i) + "\n";
    sent = tx.SendTo(msg.data(), int(msg.size())) >= 0 || sent;
    std::this_thread::sleep_for(200ms);
  }
  std::this_thread::sleep_for(300ms);
  receiver.request_stop();
  receiver.join();
  if(!sent) { std::cout << "Cannot send to " << group << " here; skipped\n"; return 0; }
  std::cout << received << " message(s) received\n";
  if(received == 0) std::cout << "No multicast delivery on this host; skipped\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
