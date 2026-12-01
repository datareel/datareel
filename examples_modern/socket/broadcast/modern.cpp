// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/broadcast/client.cpp examples_socket/broadcast/server.cpp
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
 
Modern equivalent of the UDP broadcast client and server. A receiver
std::jthread binds the port and reads datagrams with a select()
timeout; main() sets SO_BROADCAST and sends a few messages with
std::this_thread::sleep_for() and std::chrono literals between them (in
place of the #ifdef Sleep()/sleep() pair). The default broadcast
address is 127.255.255.255, the loopback network, so the program runs
without touching a real network; give another one to broadcast on a
LAN: modern 192.168.0.255 12345.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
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
  std::string ip = argc > 1 ? argv[1] : "127.255.255.255";
  int port = argc > 2 ? std::atoi(argv[2]) : 47311;
  std::atomic<int> received{0};

  gxSocket rx(SOCK_DGRAM, SOCK_DGRAM, IPPROTO_UDP, port);   // Any interface
  int reuse = 1;
  rx.SetSockOpt(SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
  if(!rx || rx.Bind() < 0) { std::cout << rx.SocketExceptionMessage() << "\n"; return 1; }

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

  gxSocket tx(SOCK_DGRAM, SOCK_DGRAM, IPPROTO_UDP, port, ip.data());
  int permission = 1;                        // Sockets cannot broadcast by default
  if(!tx || tx.SetSockOpt(SOL_SOCKET, SO_BROADCAST, &permission, sizeof permission) < 0) {
    std::cout << tx.SocketExceptionMessage() << "\n";
    return 1;
  }
  std::cout << "Sending broadcast messages to " << ip << ":" << port << "\n";
  for(int i = 0; i < 3; i++) {
    std::string msg = "Broadcast message " + std::to_string(i) + "\n";
    if(tx.SendTo(msg.data(), int(msg.size())) < 0) {
      std::cout << tx.SocketExceptionMessage() << "\n";
      break;
    }
    std::this_thread::sleep_for(200ms);
  }
  std::this_thread::sleep_for(300ms);
  receiver.request_stop();
  receiver.join();
  std::cout << received << " message(s) received\n";
  return received > 0 ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
