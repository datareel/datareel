// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/ftp_client/testprog.cpp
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
 
Modern equivalent of the FTP client example. gxsFTPClient stays. The
directory listing goes into a std::string buffer and is split into a
std::vector<std::string> of names with std::string_view; the steps
report errors through one lambda. With no arguments a scripted server
on 127.0.0.1 (with a passive mode data connection) answers; with
"SERVER USER PASSWORD" it uses a real server (FTP sends the password in
the clear: test servers only).
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include "../common/modern_net.h"
#include "gxsftp.h"

using namespace modern_net;

std::vector<std::string> split_lines(std::string_view text)
{
  std::vector<std::string> lines;
  for(std::size_t eol; (eol = text.find("\r\n")) != std::string_view::npos; text.remove_prefix(eol + 2))
    if(eol) lines.emplace_back(text.substr(0, eol));
  return lines;
}

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  const bool real = argc > 3;
  std::string server = real ? argv[1] : "127.0.0.1";
  int port = 21;
  if(!real) {
    fake.send("220 fake FTP ready\r\n").reply("331 password\r\n").reply("230 logged in\r\n")
        .data_listen().reply("227 Entering Passive Mode (127,0,0,1,%PORT%)\r\n")
        .reply("150 listing\r\n").data_send("README.txt\r\nsrc\r\nversion.txt\r\n")
        .sleep(100).send("226 done\r\n").reply("221 bye\r\n");
    port = fake.start();
  }
  gxsFTPClient ftp;
  ftp.SetTimeOut(10, 0);
  ftp.FTPPassive();
  auto ok = [&ftp](int rv, std::string_view what) {
    if(rv != 0) std::cout << what << " failed: " << ftp.SocketExceptionMessage() << "\n";
    return rv == 0;
  };
  if(!ok(ftp.ConnectClient(server.c_str(), port), "connect") ||
     !ok(ftp.FTPLogin(real ? argv[2] : "user", real ? argv[3] : "pass"), "login"))
    return 1;
  std::string list(64 * 1024, '\0');
  if(!ok(ftp.FTPList(list.data(), unsigned(list.size()), 0), "list")) return 1;
  list.resize(list.find('\0'));
  for(const auto &name : split_lines(list)) std::cout << "  " << name << "\n";
  ok(ftp.FTPLogout(), "logout");
  ftp.Close();
  fake.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
