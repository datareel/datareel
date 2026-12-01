// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: modern_tls.h
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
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
 
Shared TLS helpers for the modern socket examples. make_test_cert()
needs an OpenSSL build; a Schannel build (the Windows default) cannot
make keys, so give it the .pem files made with openssl (it uses files
that are already there).

  make_test_cert() A 2048-bit RSA key and a self-signed certificate for
                   a local test, made with gxSSL (the files are only
                   made if missing).
  TlsServer        A small HTTPS server on 127.0.0.1 in a std::jthread:
                   it answers each request with one fixed response and
                   stops through a std::stop_token between select()
                   timeouts. Each connection has its own gxSSL object
                   sharing the server's SSL context; RAII closes it.
*/
// ----------------------------------------------------------- // 
#ifndef MODERN_TLS_H
#define MODERN_TLS_H

#include <filesystem>
#include <string>
#include <thread>

#include "gxssl.h"
#include "modern_net.h"

namespace modern_net {

inline bool make_test_cert(const std::string &key, const std::string &cert,
                           const char *cn = "localhost")
{
  namespace fs = std::filesystem;
  if(fs::exists(key) && fs::exists(cert)) return true;
  gxSSL ssl;
  if(ssl.InitPRNG() != gxSSL_NO_ERROR) return false;
  if(ssl.MakeRSAPrivateKey(key.c_str(), 2048) != gxSSL_NO_ERROR) return false;
  fs::permissions(key, fs::perms::owner_read | fs::perms::owner_write,
                  fs::perm_options::replace);
  gxCertIssuerInfo ci;
  ci.sn = 1;
  ci.days = 30;
  ci.C = "US"; ci.ST = "State"; ci.L = "City";
  ci.O = "DataReel modern example"; ci.OU = "Test"; ci.CN = cn;
  return ssl.MakeCertReq(key.c_str(), ci, cert.c_str()) == gxSSL_NO_ERROR;
}

class TlsServer {
public:
  TlsServer(std::string cert, std::string key, std::string response)
    : cert_(std::move(cert)), key_(std::move(key)), response_(std::move(response)) {}
  ~TlsServer() { worker_.request_stop(); if(worker_.joinable()) worker_.join(); }

  int start() {                                // Returns the port or -1
    if(!gxSSL::InitSSLibrary()) return -1;
    if(!ctx_.InitCTX(cert_.c_str(), key_.c_str())) return -1;
    int port = listen_loopback(listener_);
    if(port > 0) worker_ = std::jthread([this](std::stop_token st) { run(st); });
    return port;
  }
  const char *error() { return ctx_.SSLExceptionMessage(); }

private:
  void run(std::stop_token st) {
    while(!st.stop_requested()) {
      if(listener_.ReadSelect(listener_.GetSocket(), 0, 100000) <= 0) continue;
      gxsSocketAddress sa{};
      gxsSocket_t c = listener_.Accept(listener_.GetSocket(), &sa);
      if(c < 0) continue;
      {
        gxSSL conn(ctx_.GetCTX());             // Shares the context
        struct Release {                       // RAII, on every path
          gxSSL &s;
          ~Release() { s.CloseSSLSocket(); s.ReleaseCTX(); } // ~gxSSL() must not free the context
        } release{conn};
        conn.SetHandshakeTimeout(5);
        if(conn.OpenSSLSocket(c) == gxSSL_NO_ERROR &&
           conn.AcceptSSLSocket() == gxSSL_NO_ERROR) {
          std::string req(2048, '\0');
          if(conn.RecvSSLSocket(req.data(), int(req.size()) - 1, 5, 0) > 0)
            conn.SendSSLSocket(response_.data(), int(response_.size()));
        }
      }
      listener_.Close(c);
    }
  }
  std::string cert_, key_, response_;
  gxSSL ctx_;
  gxSocket listener_;
  std::jthread worker_;
};

} // namespace modern_net

#endif // MODERN_TLS_H
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
