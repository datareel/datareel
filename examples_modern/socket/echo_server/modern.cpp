// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/echo_server/client.cpp examples_socket/echo_server/server.cpp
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
 
Modern equivalent of the TCP echo client and server. The server runs
in a std::jthread and echoes every block back until the client closes;
it waits for data with a select() timeout and checks its
std::stop_token, so it can be stopped without canceling the thread
(the legacy server loops forever in a blocking read). The client sends
lines from a std::vector<std::string> and checks each echo.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "../common/modern_net.h"

using namespace modern_net;

void echo_server(std::stop_token st, gxSocket &server)
{
  while(!st.stop_requested()) {                 // Accept, with a timeout
    if(server.ReadSelect(server.GetSocket(), 0, 100000) <= 0) continue;
    if(server.Accept() < 0) return;
    std::string buf(1024, '\0');
    while(!st.stop_requested()) {
      if(server.ReadSelect(server.GetRemoteSocket(), 0, 100000) <= 0) continue;
      int n = server.RawRemoteRead(buf.data(), int(buf.size()));
      if(n <= 0) break;                         // Client closed
      server.RemoteSend(buf.data(), n);         // Echo it back
    }
    server.CloseRemoteSocket();
  }
}

int main()
{
  ignore_sigpipe();
  SocketLibrary lib;
  gxSocket server;
  int port = listen_loopback(server);
  if(!lib || port < 0) { std::cout << "Cannot start the server\n"; return 1; }
  std::jthread t(echo_server, std::ref(server));  // Stops and joins itself

  gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
  if(client.Connect() < 0) { std::cout << client.SocketExceptionMessage() << "\n"; return 1; }
  const std::vector<std::string> lines = {"hello\n", "The quick brown fox\n", "0123456789\n"};
  int errors = 0;
  for(const auto &line : lines) {
    client.Send(line.data(), int(line.size()));
    std::string back(line.size(), '\0');
    int n = client.Recv(back.data(), int(back.size()), 5, 0); // 5 s timeout
    back.resize(n > 0 ? std::size_t(n) : 0);
    std::cout << "Echo: " << back;
    if(back != line) errors++;
  }
  client.Close();
  t.request_stop();
  std::cout << (errors ? "Echo mismatch\n" : "All echoes matched\n");
  return errors ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
