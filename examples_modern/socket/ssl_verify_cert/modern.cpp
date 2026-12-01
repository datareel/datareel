// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/ssl_verify_cert/testprog.cpp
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
 
Modern equivalent of the client side certificate check. The client
connects with gxSocket, starts TLS with gxSSL, prints the peer
certificate's subject and issuer, and checks it with VerifyCert()
against the host name. The result is a std::optional<std::string>
error (empty when the certificate is good), and the TLS connection is
closed by an RAII guard. With no arguments it checks a local test
server twice: once with the test certificate as the CA (good) and once
with an unrelated certificate as the CA (refused); with "HOST [PORT [CA_FILE]]" it
checks a real server.

Windows Schannel builds (the default) cannot make keys or certificates:
put modern_test_*.pem and modern_other_*.pem, made with openssl
(CN localhost) or by a Linux run of this program, in the folder first.
*/
// ----------------------------------------------------------- // 
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>

#include "../common/modern_tls.h"

using namespace modern_net;

std::optional<std::string> check_server(const std::string &host, int port, const std::string &ca)
{
  gxSocket sock;
  if(sock.InitSocket(SOCK_STREAM, port, const_cast<char *>(host.c_str())) < 0 || sock.Connect() < 0)
    return std::string(sock.SocketExceptionMessage());
  gxSSL tls;
  struct Close { gxSSL &t; ~Close() { t.CloseSSLSocket(); } } guard{tls};
  tls.SetCAList(ca.c_str());
  if(!tls.InitCTX()) return std::string(tls.SSLExceptionMessage());
  if(tls.OpenSSLSocket(sock.GetSocket()) != gxSSL_NO_ERROR || tls.ConnectSSLSocket() != gxSSL_NO_ERROR)
    return std::string(tls.SSLExceptionMessage());
  gxString subject, issuer;
  if(tls.GetPeerCertInfo(subject, issuer) == gxSSL_NO_ERROR)
    std::cout << "  subject: " << subject.c_str() << "\n  issuer:  " << issuer.c_str() << "\n";
  long code = 0;
  if(tls.VerifyCert(host.c_str(), &code) != gxSSL_NO_ERROR)
    return std::string("verify failed: ") + gxSSL::CertVerifyErrorString(code);
  return std::nullopt;                           // Good certificate
}

int main(int argc, char **argv)
{
  SocketLibrary lib;
  if(argc > 1) {
    int port = argc > 2 ? std::atoi(argv[2]) : 443;
    std::string ca = argc > 3 ? argv[3] : "/etc/pki/tls/certs/ca-bundle.crt";
    auto err = check_server(argv[1], port, ca);
    std::cout << (err ? "Certificate refused: " + *err : std::string("Certificate verified")) << "\n";
    return err ? 1 : 0;
  }
  if(!make_test_cert("modern_test_key.pem", "modern_test_cert.pem")) return 1;
  TlsServer server("modern_test_cert.pem", "modern_test_key.pem", "HTTP/1.0 204 No Content\r\n\r\n");
  int port = server.start();
  if(port < 0) { std::cout << "TLS server: " << server.error() << "\n"; return 1; }

  std::cout << "With the test certificate as the CA:\n";
  auto good = check_server("localhost", port, "modern_test_cert.pem");
  std::cout << (good ? "  refused: " + *good : std::string("  verified")) << "\n";

  // A CA the server's certificate was not signed by
  if(!make_test_cert("modern_other_key.pem", "modern_other_cert.pem", "other")) return 1;
  std::cout << "With another certificate as the CA:\n";
  auto bad = check_server("localhost", port, "modern_other_cert.pem");
  std::cout << (bad ? "  refused: " + *bad : std::string("  verified")) << "\n";
  return (!good && bad) ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
