// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/https_client/testprog.cpp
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
 
Modern equivalent of the HTTPS client example. gxsHTTPSClient and gxSSL
stay. Certificate checking is on, not left in comments: the client is
given a CA list and RequireVerifyCert(), and the test certificate is
the CA. The body is read into a MemoryBuffer and copied once into a
std::string. With no arguments the example makes a self-signed test
certificate and runs a TLS server on 127.0.0.1 (TlsServer in
../common/modern_tls.h, a std::jthread); with "URL [CA_FILE]" it
fetches a real page (CA_FILE defaults to the system bundle).

Windows Schannel builds (the default) cannot make keys or certificates:
put modern_test_key.pem and modern_test_cert.pem, made with openssl
(CN localhost) or by a Linux run of this program, in the folder first.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <string>

#include "../common/modern_tls.h"
#include "gxshttpc.h"
#include "gxsurl.h"
#include "membuf.h"

using namespace modern_net;

int main(int argc, char **argv)
{
  SocketLibrary lib;
  std::string url_text, ca;
  std::unique_ptr<TlsServer> server;
  if(argc > 1) {
    url_text = argv[1];
    ca = argc > 2 ? argv[2] : "/etc/pki/tls/certs/ca-bundle.crt";
  }
  else {
    if(!make_test_cert("modern_test_key.pem", "modern_test_cert.pem")) {
      std::cout << "Cannot make a test certificate\n";
      return 1;
    }
    server = std::make_unique<TlsServer>("modern_test_cert.pem", "modern_test_key.pem",
      "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 18\r\n\r\nHello over TLS 1.3");
    int port = server->start();
    if(port < 0) { std::cout << "TLS server: " << server->error() << "\n"; return 1; }
    url_text = "https://localhost:" + std::to_string(port) + "/";
    ca = "modern_test_cert.pem";                 // Trust only the test cert
  }
  gxsURL url;
  gxsURLInfo u;
  if(!url.ParseURL(url_text.c_str(), u)) { std::cout << "Bad URL\n"; return 1; }

  gxsHTTPSClient client;
  client.openssl.SetCAList(ca.c_str());
  client.openssl.RequireVerifyCert();            // Check the server's certificate
  gxsHTTPHeader hdr;
  MemoryBuffer mbuf;
  if(client.Request(u, hdr, mbuf) != 0) {
    std::cout << client.SocketExceptionMessage() << "\n"
              << client.openssl.SSLExceptionMessage() << "\n";
    return 1;
  }
  std::string body(reinterpret_cast<const char *>(mbuf.m_buf()), mbuf.length());
  std::cout << "Status " << hdr.http_status << ", " << body.size() << " bytes: "
            << body.substr(0, 200) << "\n";
  return hdr.http_status == 200 ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
