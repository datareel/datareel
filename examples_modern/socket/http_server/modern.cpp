// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/http_server/httpserv.cpp examples_socket/http_server/server.cpp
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
 
Modern equivalent of the multi-threaded HTTP server framework. The
request line is parsed with std::string_view (method, path, version)
with no copies and no fixed buffers; the documents are a
std::unordered_map from path to body; the response is built with C++20
std::format. Each connection is handled by a std::jthread, the acceptor
checks a std::stop_token between select() timeouts, and the server
stops when the object is destroyed. main() runs a few requests against
it with a plain gxSocket client and checks the status codes.
*/
// ----------------------------------------------------------- // 
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../common/modern_net.h"

using namespace modern_net;

struct Request { std::string_view method, path, version; };

std::optional<Request> parse_request_line(std::string_view text)
{
  auto eol = text.find("\r\n");
  if(eol == std::string_view::npos) return std::nullopt;
  std::string_view line = text.substr(0, eol);
  auto sp1 = line.find(' '), sp2 = line.rfind(' ');
  if(sp1 == std::string_view::npos || sp2 == sp1) return std::nullopt;
  Request r{line.substr(0, sp1), line.substr(sp1 + 1, sp2 - sp1 - 1), line.substr(sp2 + 1)};
  if(!r.version.starts_with("HTTP/") || !r.path.starts_with('/')) return std::nullopt;
  return r;
}

class HttpServer {
public:
  explicit HttpServer(std::unordered_map<std::string, std::string> docs) : docs_(std::move(docs)) {}
  int start() {
    port_ = listen_loopback(listener_, 16);
    if(port_ > 0) acceptor_ = std::jthread([this](std::stop_token st) { run(st); });
    return port_;
  }
  ~HttpServer() { acceptor_.request_stop(); acceptor_.join(); }

private:
  void run(std::stop_token st) {
    while(!st.stop_requested()) {
      if(listener_.ReadSelect(listener_.GetSocket(), 0, 100000) <= 0) continue;
      gxsSocketAddress sa{};
      gxsSocket_t c = listener_.Accept(listener_.GetSocket(), &sa);
      if(c >= 0) workers_.emplace_back([this, c] { handle(c); });
    }
  }
  void handle(gxsSocket_t c) {
    std::string in;
    std::string buf(1024, '\0');
    while(in.find("\r\n\r\n") == std::string::npos && in.size() < 8192) {
      if(listener_.ReadSelect(c, 5, 0) <= 0) break;
      int n = listener_.RawRead(c, buf.data(), int(buf.size()));
      if(n <= 0) break;
      in.append(buf, 0, std::size_t(n));
    }
    int status = 400;
    std::string_view reason = "Bad Request", body = "bad request\n";
    if(auto req = parse_request_line(in)) {
      if(req->method != "GET") { status = 501; reason = "Not Implemented"; body = "GET only\n"; }
      else if(auto it = docs_.find(std::string(req->path)); it != docs_.end()) {
        status = 200; reason = "OK"; body = it->second;
      }
      else { status = 404; reason = "Not Found"; body = "not found\n"; }
    }
    std::string out = std::format("HTTP/1.0 {} {}\r\nContent-Type: text/plain\r\n"
                                  "Content-Length: {}\r\nConnection: close\r\n\r\n{}",
                                  status, reason, body.size(), body);
    listener_.Send(c, out.data(), int(out.size()));
    gxsSocket_t s = c;
    listener_.Close(s);
  }
  gxSocket listener_;
  int port_ = -1;
  std::unordered_map<std::string, std::string> docs_;
  std::vector<std::jthread> workers_;
  std::jthread acceptor_;
};

std::string get(int port, std::string_view request)
{
  gxSocket c(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
  if(c.Connect() < 0) return {};
  c.Send(request.data(), int(request.size()));
  std::string reply, buf(4096, '\0');
  for(int n; (n = c.Recv(buf.data(), int(buf.size()), 5, 0)) > 0;) reply.append(buf, 0, std::size_t(n));
  return reply;
}

int main()
{
  ignore_sigpipe();
  SocketLibrary lib;
  HttpServer server({{"/", "Welcome to the modern DataReel HTTP server\n"},
                     {"/status", "OK\n"}});
  int port = server.start();
  if(!lib || port < 0) return 1;
  struct Case { std::string_view request; std::string_view expect; };
  int failures = 0;
  for(auto [request, expect] : {Case{"GET / HTTP/1.0\r\n\r\n", "HTTP/1.0 200"},
                                Case{"GET /status HTTP/1.0\r\n\r\n", "HTTP/1.0 200"},
                                Case{"GET /missing HTTP/1.0\r\n\r\n", "HTTP/1.0 404"},
                                Case{"POST / HTTP/1.0\r\n\r\n", "HTTP/1.0 501"},
                                Case{"garbage\r\n\r\n", "HTTP/1.0 400"}}) {
    std::string reply = get(port, request);
    bool ok = reply.starts_with(expect);
    std::cout << (ok ? "PASS " : "FAIL ") << request.substr(0, request.find('\r'))
              << " -> " << reply.substr(0, reply.find('\r')) << "\n";
    failures += !ok;
  }
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
