// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/ssl_server/m_thread.cpp examples_socket/ssl_server/server.cpp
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
 
Modern equivalent of the multi-threaded HTTPS server. The legacy server
is a gxThread subclass with a console thread that waits for "quit", and
it stops by canceling the thread blocked in accept(). Here:

- One std::jthread accepts connections, waiting in select() with a
  timeout and checking its std::stop_token; each connection is served
  by its own std::jthread kept in a std::vector.
- Each connection's gxSSL shares the server's SSL context and is
  cleaned up by an RAII guard on every path.
- The number of requests served is a std::atomic.
- The key and self-signed certificate are made once with gxSSL (no
  prompts), and the server runs until the requests are done: main()
  sends several HTTPS requests at the same time with std::async and
  gxsHTTPSClient, with certificate checking on.

Usage: modern               (self test)
       modern PORT          (serve until Enter is pressed)

Windows Schannel builds (the default) cannot make keys or certificates:
put modern_server_key.pem and modern_server_cert.pem, made with openssl
(CN localhost) or by a Linux run of this program, in the folder first.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <cstdlib>
#include <future>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "../common/modern_tls.h"
#include "gxshttpc.h"
#include "gxsurl.h"
#include "membuf.h"

using namespace modern_net;

class HttpsServer {
public:
  HttpsServer(const std::string &cert, const std::string &key) : cert_(cert), key_(key) {}
  int start(int port = 0) {
    if(!gxSSL::InitSSLibrary() || !ctx_.InitCTX(cert_.c_str(), key_.c_str())) return -1;
    if(port == 0) port = listen_loopback(listener_, 16);
    else if(listener_.InitSocket(SOCK_STREAM, port) < 0 || listener_.Bind() < 0 ||
            listener_.Listen(16) < 0) port = -1;
    if(port > 0) acceptor_ = std::jthread([this](std::stop_token st) { accept_loop(st); });
    return port;
  }
  int served() const { return served_; }
  ~HttpsServer() { acceptor_.request_stop(); if(acceptor_.joinable()) acceptor_.join(); }

private:
  void accept_loop(std::stop_token st) {
    while(!st.stop_requested()) {
      if(listener_.ReadSelect(listener_.GetSocket(), 0, 100000) <= 0) continue;
      gxsSocketAddress sa{};
      gxsSocket_t c = listener_.Accept(listener_.GetSocket(), &sa);
      if(c >= 0) workers_.emplace_back([this, c] { serve(c); });
    }
  }
  void serve(gxsSocket_t c) {
    gxSSL tls(ctx_.GetCTX());
    struct Cleanup {
      gxSSL &t; gxSocket &l; gxsSocket_t fd;
      ~Cleanup() { t.CloseSSLSocket(); t.ReleaseCTX(); l.Close(fd); }
    } cleanup{tls, listener_, c};
    tls.SetHandshakeTimeout(10);
    if(tls.OpenSSLSocket(c) != gxSSL_NO_ERROR || tls.AcceptSSLSocket() != gxSSL_NO_ERROR) return;
    std::string request(4096, '\0');
    int n = tls.RecvSSLSocket(request.data(), int(request.size()) - 1, 10, 0);
    if(n <= 0) return;
    request.resize(std::size_t(n));
    std::string first = request.substr(0, request.find("\r\n"));
    std::string body = "You asked for: " + first + "\n";
    std::string reply = "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: " +
                        std::to_string(body.size()) + "\r\n\r\n" + body;
    tls.SendSSLSocket(reply.data(), int(reply.size()));
    served_++;
  }
  std::string cert_, key_;
  gxSSL ctx_;
  gxSocket listener_;
  std::atomic<int> served_{0};
  std::vector<std::jthread> workers_;
  std::jthread acceptor_;
};

int main(int argc, char **argv)
{
  ignore_sigpipe();
  SocketLibrary lib;
  if(!make_test_cert("modern_server_key.pem", "modern_server_cert.pem")) {
    std::cout << "Cannot make the server key and certificate\n";
    return 1;
  }
  HttpsServer server("modern_server_cert.pem", "modern_server_key.pem");
  if(argc > 1) {
    if(server.start(std::atoi(argv[1])) < 0) return 1;
    std::cout << "Serving HTTPS on port " << argv[1] << "; press Enter to stop\n";
    std::cin.get();
    return 0;                                   // ~HttpsServer() stops it
  }
  int port = server.start();
  if(port < 0) { std::cout << "Cannot start the server\n"; return 1; }

  const int NUM_CLIENTS = 4;
  std::vector<std::future<int>> clients;
  for(int i = 0; i < NUM_CLIENTS; i++) {
    clients.push_back(std::async(std::launch::async, [port, i] {
      gxsURL url;
      gxsURLInfo u;
      std::string text = "https://localhost:" + std::to_string(port) + "/page" + std::to_string(i);
      url.ParseURL(text.c_str(), u);
      gxsHTTPSClient client;
      client.openssl.SetCAList("modern_server_cert.pem");
      client.openssl.RequireVerifyCert();
      gxsHTTPHeader hdr;
      MemoryBuffer mbuf;
      if(client.Request(u, hdr, mbuf) != 0) return 0;
      std::cout << std::string(reinterpret_cast<const char *>(mbuf.m_buf()), mbuf.length());
      return hdr.http_status;
    }));
  }
  int ok = 0;
  for(auto &f : clients) ok += f.get() == 200;
  std::cout << ok << " of " << NUM_CLIENTS << " HTTPS requests answered, " << server.served()
            << " served\n";
  return ok == NUM_CLIENTS ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
