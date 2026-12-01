// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/http_client/testprog.cpp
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
 
Modern equivalent of the HTTP client example. gxsHTTPClient and gxsURL
stay (no HTTP in the standard library). The document is read into a
MemoryBuffer and copied once into a std::string; the header fields the
legacy program prints one by one are a std::vector of {name, value}
pairs printed in a loop; SetMaxBodySize() caps the download. With no
arguments a scripted server on 127.0.0.1 answers; with a URL the
client fetches it (http:// only; see https_client for TLS).
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../common/modern_net.h"
#include "gxshttpc.h"
#include "gxsurl.h"
#include "membuf.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  FakeServer fake;
  std::string url_text;
  if(argc > 1) {
    url_text = argv[1];
  }
  else {
    fake.read_header()
        .send("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 30\r\n\r\n")
        .send("Hello from the scripted server");
    url_text = "http://127.0.0.1:" + std::to_string(fake.start()) + "/index.txt";
  }
  gxsURL url;
  gxsURLInfo u;
  if(!url.ParseURL(url_text.c_str(), u)) { std::cout << "Bad URL\n"; return 1; }

  gxsHTTPClient client;
  client.SetTimeOut(10, 0);
  client.SetMaxBodySize(10 * 1024 * 1024);
  gxsHTTPHeader hdr;
  MemoryBuffer mbuf;
  if(client.Request(u, hdr, mbuf) != 0) {
    std::cout << client.SocketExceptionMessage() << "\n";
    return 1;
  }
  const std::vector<std::pair<std::string_view, std::string>> fields = {
    {"Status", std::to_string(hdr.http_status)},
    {"Content type", hdr.content_type.c_str()},
    {"Content length", std::to_string(hdr.length)}};
  for(const auto &[name, value] : fields) std::cout << name << ": " << value << "\n";
  std::string body(reinterpret_cast<const char *>(mbuf.m_buf()), mbuf.length());
  std::cout << "Body (" << body.size() << " bytes): " << body.substr(0, 200) << "\n";
  fake.join();
  return hdr.http_status == 200 ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
