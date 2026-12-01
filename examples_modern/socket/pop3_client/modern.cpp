// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/pop3_client/testprog.cpp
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
 
Modern equivalent of the POP3 client example. gxsPOP3Client stays; the
message list is read into a std::string sized for it (no fixed char
array), split into lines with std::string_view, and each line's
message number and size are parsed with std::from_chars. With no
arguments a scripted server on 127.0.0.1 plays the mailbox; with
"SERVER USER PASSWORD" it uses a real one (POP3 over plain TCP sends
the password in the clear: use it only on a test server).
*/
// ----------------------------------------------------------- // 
#include <charconv>
#include <iostream>
#include <string>
#include <string_view>

#include "../common/modern_net.h"
#include "gxspop3.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  std::string server = argc > 3 ? argv[1] : "127.0.0.1";
  std::string user = argc > 3 ? argv[2] : "user", pass = argc > 3 ? argv[3] : "pass";
  int port = 110;
  if(argc <= 3) {
    fake.send("+OK fake POP3 ready\r\n").reply("+OK\r\n").reply("+OK logged in\r\n")
        .reply("+OK 3 messages\r\n1 120\r\n2 4500\r\n3 87\r\n.\r\n")
        .reply("+OK bye\r\n");
    port = fake.start();
  }
  gxsPOP3Client pop3;
  pop3.SetTimeOut(10, 0);
  if(pop3.ConnectClient(server.c_str(), port) != 0 ||
     pop3.POP3Login(user.c_str(), pass.c_str()) != 0) {
    std::cout << pop3.SocketExceptionMessage() << "\n";
    return 1;
  }
  std::string list(64 * 1024, '\0');
  if(pop3.POP3List(list.data(), int(list.size())) != 0) {
    std::cout << pop3.SocketExceptionMessage() << "\n";
    return 1;
  }
  list.resize(list.find('\0'));
  std::string_view rest = list;
  rest.remove_prefix(rest.find("\r\n") + 2);         // The +OK line
  for(std::size_t eol; (eol = rest.find("\r\n")) != std::string_view::npos;
      rest.remove_prefix(eol + 2)) {
    std::string_view line = rest.substr(0, eol);
    if(line == ".") break;
    int number = 0;
    long size = 0;
    auto [p, ec] = std::from_chars(line.data(), line.data() + line.size(), number);
    if(ec == std::errc() && p < line.data() + line.size())
      std::from_chars(p + 1, line.data() + line.size(), size);
    std::cout << "Message " << number << ": " << size << " bytes\n";
  }
  pop3.POP3Logout();
  pop3.Close();
  fake.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
