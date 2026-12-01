// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/proto_security/testprog.cpp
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
 
Modern equivalent of the 6.3.1 protocol parser checks. Two parts:

1. The modern parsers in common/proto_parse.h get the legacy test
   inputs: multi-line SMTP/FTP replies, incomplete and bad codes, mail
   address normalizing with injection attempts, FTP PASV ports that are
   out of range or overflow, and HTTP headers that never end.
2. gxsSMTPClient, the class a 6.x program keeps, runs against the
   scripted loopback server (common/modern_net.h, a std::jthread) and
   must refuse CR LF and parameter injection before sending anything.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <string>

#include "../common/modern_net.h"
#include "../common/proto_parse.h"
#include "gxsmtp.h"

using namespace modern_net;
using namespace proto_parse;
static int failures = 0;

static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

int main()
{
  SocketLibrary lib;
  // smtp / ftp replies
  auto r = smtp_reply("250-a\r\n250-b\r\n250 ok\r\nXX");
  check(r && r->code == 250 && r->length == 22, "reply: multi-line");
  bool valid = true;
  check(!smtp_reply("250-a\r\n250", &valid) && valid, "reply: incomplete is not an error");
  check(!smtp_reply("2x0 hi\r\n", &valid) && !valid && !smtp_reply("2500 hi\r\n") &&
        !smtp_reply("25\r\n"), "reply: bad codes refused");

  // addresses
  check(normalize_address("me@x.org") == "<me@x.org>", "address: bare");
  check(normalize_address(" Me Too <me@x.org> ") == "<me@x.org>", "address: display name");
  check(!normalize_address("a@b> NOTIFY=SUCCESS") && !normalize_address("<a@b> SIZE=1") &&
        !normalize_address("a@b SIZE=1") && !normalize_address("<a<b@c>") &&
        !normalize_address("a@b\r\nRSET"), "address: injection refused");

  // FTP PASV
  check(pasv_port("227 Entering (10,0,0,1,4,1)") == 1025 &&
        pasv_port("227 Entering 10,0,0,1,4,1") == 1025, "pasv: good replies");
  check(!pasv_port("227 Entering (10,0,0,1,256,1)") &&
        !pasv_port("227 Entering (1,2,3,4,99999999999,1)") &&
        !pasv_port("227 Entering (1,2,3,4,-1,1)") && !pasv_port("227 Entering (1,2,3,4,0,0)") &&
        !pasv_port("227 (1,2,3)"), "pasv: bad ports refused");

  // HTTP header
  auto h = http_header("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nBODY");
  check(h && h->status == 200 && h->fields["content-type"] == "text/plain", "http: header parsed");
  std::string endless = "HTTP/1.0 200 OK\r\n";
  for(int i = 0; i < 100; i++) endless += "X-Fill: " + std::string(1000, 'x') + "\r\n";
  check(!http_header(endless + "\r\n"), "http: a header over the limit is refused");
  check(!http_header("HTTP/1.0 200 OK\r\nno colon\r\n\r\n"), "http: a bad field is refused");

  // gxsSMTPClient against the scripted server
  FakeServer fs;
  fs.send("220 test\r\n").reply("250 hi\r\n").reply("250 ok\r\n").reply("221 bye\r\n");
  int port = fs.start();
  gxsSMTPClient smtp;
  smtp.SetTimeOut(5, 0);
  check(smtp.ConnectClient("127.0.0.1", port) == 0 && smtp.SMTPLogin("client") == 0, "smtp: connect");
  check(smtp.SMTPRcptTo("a@b> NOTIFY=SUCCESS") != 0 && smtp.SMTPRcptTo("a@b\r\nRSET") != 0,
        "smtp: injection refused by gxsSMTPClient");
  check(smtp.SMTPMailFrom("Me <me@x.org>") == 0, "smtp: MAIL FROM");
  smtp.SMTPLogout();
  smtp.Close();
  fs.join();
  check(fs.received().find("NOTIFY") == std::string::npos &&
        fs.received().find("RSET") == std::string::npos &&
        fs.received().find("MAIL FROM:<me@x.org>\r\n") != std::string::npos,
        "smtp: refused commands were not sent");

  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
