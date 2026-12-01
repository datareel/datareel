// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/smtp_client/testprog.cpp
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
 
Modern equivalent of the SMTP client example. gxsSMTPClient stays (the
standard library has no mail or network classes). The modern parts:

- Every step is one entry in a list of {description, function} pairs
  run by one loop, which stops at the first error and prints the
  library's message, in place of "if(!CheckError(&smtp)) return 1;"
  after each call.
- std::string and std::string_view for the message parts.
- With no arguments the example talks to a scripted server on
  127.0.0.1 (FakeServer in ../common/modern_net.h, a std::jthread), so
  it runs without a mail server; with "SERVER FROM" it uses a real one.
*/
// ----------------------------------------------------------- // 
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../common/modern_net.h"
#include "gxsmtp.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  std::string server = argc > 2 ? argv[1] : "127.0.0.1";
  const std::string from = argc > 2 ? argv[2] : "me@example.com";
  int port = 25;
  if(argc <= 2) {
    fake.send("220 fake ESMTP ready\r\n").reply("250 hello\r\n")   // HELO
        .reply("250 ok\r\n").reply("250 ok\r\n")                     // MAIL, RCPT
        .reply("354 go ahead\r\n").read_data().send("250 queued\r\n")
        .reply("221 bye\r\n");                                       // QUIT
    port = fake.start();
  }
  const std::string to = "example@example.com";
  const std::string_view body = "Test test test...\n";

  gxsSMTPClient smtp;
  smtp.SetTimeOut(10, 0);
  using Step = std::pair<std::string_view, std::function<int()>>;
  const std::vector<Step> steps = {
    {"connect", [&] { return int(smtp.ConnectClient(server.c_str(), port)); }},
    {"HELO", [&] { return int(smtp.SMTPLogin("modern.example")); }},
    {"MAIL FROM", [&] { return int(smtp.SMTPMailFrom(from.c_str())); }},
    {"RCPT TO", [&] { return int(smtp.SMTPRcptTo(to.c_str())); }},
    {"DATA", [&] { return int(smtp.SMTPData(body.data(), int(body.size()))); }},
    {"QUIT", [&] { return int(smtp.SMTPLogout()); }}};

  for(const auto &[what, step] : steps) {
    if(step() != 0) {
      std::cout << what << " failed: " << smtp.SocketExceptionMessage() << "\n";
      return 1;
    }
    std::cout << what << ": " << smtp.reply_buf;
  }
  smtp.Close();
  fake.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
