// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/hostinfo/testprog.cpp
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
 
Modern equivalent of the host name information example. The legacy
program uses gethostbyname() through GetHostInformation() and must
delete the result. getaddrinfo() is the modern call: it returns IPv4
and IPv6 addresses, is thread safe, and its list is freed by
freeaddrinfo(), here owned by a std::unique_ptr with a custom deleter
so it is freed on every return path. Addresses are printed with
inet_ntop() into a std::array. (getaddrinfo is POSIX and Winsock 2;
gxSocket is only used to start the socket library on Windows.)

Usage: modern [HOSTNAME]   (default: localhost)
*/
// ----------------------------------------------------------- // 
#include <array>
#include <iostream>
#include <memory>
#include <string>
#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#endif

#include "gxsocket.h"

int main(int argc, char **argv)
{
  gxSocket lib;
  if(lib.InitSocketLibrary() != 0) return 1;
  const std::string host = argc > 1 ? argv[1] : "localhost";

  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;                 // IPv4 and IPv6
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_CANONNAME;
  addrinfo *raw = nullptr;
  if(int rv = getaddrinfo(host.c_str(), nullptr, &hints, &raw); rv != 0) {
    std::cout << "Cannot resolve " << host << ": " << gai_strerror(rv) << "\n";
    return 1;
  }
  std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> list(raw, &freeaddrinfo);

  std::cout << "Host name: " << (list->ai_canonname ? list->ai_canonname : host) << "\n";
  for(const addrinfo *ai = list.get(); ai; ai = ai->ai_next) {
    std::array<char, INET6_ADDRSTRLEN> text{};
    const void *addr = ai->ai_family == AF_INET
      ? static_cast<const void *>(&reinterpret_cast<const sockaddr_in *>(ai->ai_addr)->sin_addr)
      : static_cast<const void *>(&reinterpret_cast<const sockaddr_in6 *>(ai->ai_addr)->sin6_addr);
    inet_ntop(ai->ai_family, addr, text.data(), text.size());
    std::cout << (ai->ai_family == AF_INET ? "IPv4 address: " : "IPv6 address: ")
              << text.data() << "\n";
  }
  lib.ReleaseSocketLibrary();
  return 0;                                    // ~unique_ptr frees the list
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
