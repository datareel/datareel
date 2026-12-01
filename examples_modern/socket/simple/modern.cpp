// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/simple/client.cpp examples_socket/simple/server.cpp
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
 
Modern equivalent of the simple TCP client and server, in one program.
The legacy pair is two programs started by hand; here the server runs
in a std::jthread on 127.0.0.1 and a free port, and main() is the
client, so the example runs (and is tested) by itself. The sockets stay
gxSocket (the C++ standard library has no sockets). Modern parts:
std::string and std::string_view buffers in place of char arrays,
RAII for the socket library, a std::promise/std::future pair that hands
the server's port to the client, and std::jthread, which joins itself.

Usage: modern               (both ends in this process)
       modern server PORT   modern client HOST PORT   (like the legacy pair)
*/
// ----------------------------------------------------------- // 
#include <cstdlib>
#include <future>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#include "../common/modern_net.h"

using namespace modern_net;

int run_server(gxSocket &server, std::promise<int> *ready = nullptr)
{
  if(ready) ready->set_value(bound_port(server));
  if(server.Accept() < 0) { std::cout << server.SocketExceptionMessage() << "\n"; return 1; }
  std::string buf(255, '\0');
  int rv = server.RawRemoteRead(buf.data(), int(buf.size()));
  if(rv < 0) { std::cout << server.SocketExceptionMessage() << "\n"; return 1; }
  buf.resize(std::size_t(rv));                  // No null terminator needed
  std::cout << "Server received " << rv << " bytes: " << buf;
  server.Close();
  return 0;
}

int run_client(const char *host, int port)
{
  gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>(host));
  if(!client || client.Connect() < 0) {
    std::cout << client.SocketExceptionMessage() << "\n";
    return 1;
  }
  constexpr std::string_view block = "The quick brown fox jumps over the lazy dog 0123456789\n";
  std::cout << "Sending a block " << block.size() << " bytes long...\n";
  int rv = client.Send(block.data(), int(block.size()));
  if(rv < 0) { std::cout << client.SocketExceptionMessage() << "\n"; return 1; }
  std::cout << "Sent " << rv << " bytes\n";
  client.Close();
  return 0;
}

int main(int argc, char **argv)
{
  ignore_sigpipe();
  SocketLibrary lib;
  if(!lib) return 1;
  const std::string_view mode = argc > 1 ? argv[1] : "";

  if(mode == "server" && argc == 3) {
    gxSocket server(SOCK_STREAM, gxsPort_t(std::atoi(argv[2])));
    if(!server || server.Bind() < 0 || server.Listen() < 0) return 1;
    return run_server(server);
  }
  if(mode == "client" && argc == 4) return run_client(argv[2], std::atoi(argv[3]));

  gxSocket server;
  if(listen_loopback(server) < 0) { std::cout << "Cannot listen\n"; return 1; }
  std::promise<int> ready;
  std::future<int> port = ready.get_future();
  int server_rv = 1;
  std::jthread t([&] { server_rv = run_server(server, &ready); });
  int client_rv = run_client("127.0.0.1", port.get());
  t.join();
  return client_rv || server_rv;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
