// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/telnet_client/testprog.cpp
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
 
Modern equivalent of the telnet client example. gxsTelnetClient stays.
The login conversation is a table of {expected prompt, what to send}
pairs walked with a structured binding, the receive buffer is a
std::string, and each step's error ends the loop with the library's
message. With no arguments a scripted server on 127.0.0.1 plays the
login; with "HOST USER PASSWORD [PORT]" it uses a real one. (Telnet
sends the password in the clear: use SSH for anything real.)
*/
// ----------------------------------------------------------- // 
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include "../common/modern_net.h"
#include "gxtelnet.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  const bool real = argc > 3;
  std::string host = real ? argv[1] : "127.0.0.1";
  std::string user = real ? argv[2] : "user", pass = real ? argv[3] : "pass";
  int port = argc > 4 ? std::atoi(argv[4]) : 23;
  if(!real) {
    fake.send("Fake telnet server\r\nlogin: ").read_line()
        .send("Password: ").read_line()
        .send("Welcome\r\n$ ").read_line().send("modern\r\n$ ");
    port = fake.start();
  }
  gxsTelnetClient telnet;
  telnet.SetTimeOut(10, 0);
  if(telnet.ConnectClient(host.c_str(), gxsPort_t(port)) != 0) {
    std::cout << telnet.SocketExceptionMessage() << "\n";
    return 1;
  }
  struct Step { std::string_view prompt; std::string send; };
  const std::vector<Step> script = {{"login", user + "\n"}, {"Password", pass + "\n"},
                                    {"$", "uname\n"}, {"$", ""}};
  std::string buf(4096, '\0');
  for(const auto &[prompt, send] : script) {
    if(telnet.RecvString(buf.data(), int(buf.size()), std::string(prompt).c_str()) != 0) {
      std::cout << "Waiting for \"" << prompt << "\": " << telnet.SocketExceptionMessage() << "\n";
      return 1;
    }
    std::cout << "Got \"" << prompt << "\"\n";
    if(!send.empty()) telnet.SendString(send.c_str(), int(send.size()));
  }
  telnet.Close();
  fake.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
