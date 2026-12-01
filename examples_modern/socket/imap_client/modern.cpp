// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/imap_client/testprog.cpp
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
 
Modern equivalent of the IMAP client example (6.4). gxsIMAPClient
already has a std::string interface (Connect, Login, Capability into a
std::vector<std::string>); this example uses it with C++20: the
capability list is searched with std::ranges::find, mailbox counts come
back through a structured result, and the commands to run are a
std::vector walked with a range-for. With no arguments a scripted
server on 127.0.0.1 answers (plain text, allowed only because it is a
local test: AllowPlainLogin()); with "HOST USER PASSWORD" the client
connects with TLS to port 993.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "../common/modern_net.h"
#include "gxsimap.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  gxsIMAPClient imap;
  imap.SetTimeout(10);
  const bool real = argc > 3;
  std::string user = real ? argv[2] : "user", pass = real ? argv[3] : "secret";
  int rv;
  if(real) {
    rv = imap.Connect(argv[1]);                       // TLS, port 993
  }
  else {
    fake.send("* OK IMAP4rev1 ready\r\n")
        .reply("* CAPABILITY IMAP4rev1 IDLE UIDPLUS\r\nA0001 OK done\r\n")
        .reply("A0002 OK LOGIN completed\r\n")
        .reply("* 3 EXISTS\r\n* 0 RECENT\r\nA0003 OK [READ-ONLY] EXAMINE completed\r\n")
        .reply("* SEARCH 1 3\r\nA0004 OK SEARCH completed\r\n")
        .reply("* BYE\r\nA0005 OK LOGOUT completed\r\n");
    int port = fake.start();
    imap.AllowPlainLogin();                           // Local test only
    rv = imap.ConnectClient("127.0.0.1", port, 0);
  }
  if(rv != 0) { std::cout << "Connect failed: " << imap.IMAPExceptionMessage() << "\n"; return 1; }

  std::vector<std::string> caps;
  imap.Capability(caps);
  bool idle = std::ranges::find(caps, "IDLE") != caps.end();  // C++20 ranges
  std::cout << caps.size() << " capabilities, IDLE " << (idle ? "supported" : "not supported") << "\n";

  if(imap.Login(user, pass) != 0) { std::cout << "Login failed: " << imap.IMAPExceptionMessage() << "\n"; return 1; }
  int count = 0;
  if(imap.SelectMailbox("INBOX", count, 1) == 0)      // 1: read only (EXAMINE)
    std::cout << "INBOX holds " << count << " messages\n";
  gxString numbers;
  if(imap.Search("UNSEEN", numbers) == 0)
    std::cout << "Unseen messages: " << numbers.c_str() << "\n";
  imap.Logout();
  fake.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
