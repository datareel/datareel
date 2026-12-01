// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/ssl_security/testprog.cpp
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
 
Modern equivalent of the 6.3.1 gxSSL checks. The legacy program forks
fake peers; this one runs them in std::jthreads and measures with
std::chrono::steady_clock:

  handshake  A TLS client talking to a server that never answers gives
             up after SetHandshakeTimeout() seconds instead of hanging.
  verify     VerifyCert() refuses a good certificate for the wrong
             host name.
  close      CloseSSLSocket() twice, and on an object never opened, is
             safe.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

#include "../common/modern_tls.h"

using namespace modern_net;
using namespace std::chrono;

static int failures = 0;
static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

int main()
{
  ignore_sigpipe();
  SocketLibrary lib;
  gxSSL::InitSSLibrary();
  if(!make_test_cert("modern_test_key.pem", "modern_test_cert.pem")) return 1;

  { // handshake: a peer that accepts the TCP connection and says nothing
    gxSocket silent;
    int port = listen_loopback(silent);
    std::jthread peer([&](std::stop_token st) {
      if(silent.ReadSelect(silent.GetSocket(), 5, 0) > 0) silent.Accept();
      while(!st.stop_requested()) std::this_thread::sleep_for(50ms);
    });
    gxSocket sock;
    sock.InitSocket(SOCK_STREAM, port, const_cast<char *>("127.0.0.1"));
    sock.Connect();
    gxSSL tls;
    tls.InitCTX();
    tls.SetHandshakeTimeout(2);
    auto start = steady_clock::now();
    int rv = tls.OpenSSLSocket(sock.GetSocket());
    if(rv == gxSSL_NO_ERROR) rv = tls.ConnectSSLSocket();
    auto took = duration_cast<milliseconds>(steady_clock::now() - start);
    check(rv != gxSSL_NO_ERROR && took < 10s,
          "handshake: gave up after " + std::to_string(took.count()) + " ms");
    tls.CloseSSLSocket();
  }

  { // verify: right certificate, wrong host name
    TlsServer server("modern_test_cert.pem", "modern_test_key.pem", "HTTP/1.0 204 x\r\n\r\n");
    int port = server.start();
    gxSocket sock;
    sock.InitSocket(SOCK_STREAM, port, const_cast<char *>("127.0.0.1"));
    sock.Connect();
    gxSSL tls;
    tls.SetCAList("modern_test_cert.pem");
    tls.InitCTX();
    bool up = tls.OpenSSLSocket(sock.GetSocket()) == gxSSL_NO_ERROR &&
              tls.ConnectSSLSocket() == gxSSL_NO_ERROR;
    check(up, "verify: TLS connection to the test server");
    check(up && tls.VerifyCert("localhost") == gxSSL_NO_ERROR, "verify: right host name accepted");
    check(up && tls.VerifyCert("www.example.com") != gxSSL_NO_ERROR, "verify: wrong host name refused");
    tls.CloseSSLSocket();
    // close: a second close
    tls.CloseSSLSocket();
    check(true, "close: CloseSSLSocket() twice");
  }
  {
    gxSSL never_opened;
    never_opened.CloseSSLSocket();
    check(true, "close: CloseSSLSocket() on an object never opened");
  }
  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
