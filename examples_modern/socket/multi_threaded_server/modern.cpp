// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/multi_threaded_server/client.cpp examples_socket/multi_threaded_server/m_thread.cpp examples_socket/multi_threaded_server/server.cpp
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
 
Modern equivalent of the multi-threaded client and server. The legacy
server derives from gxThread, keeps a thrPool of client threads, and is
stopped by canceling the thread blocked in accept(). Here:

- The server is a class that owns a std::jthread acceptor. It waits
  for connections with a select() timeout and checks its
  std::stop_token, so stopping it is a request, not a cancel.
- Each client connection gets a std::jthread kept in a std::vector,
  joined automatically when the server is destroyed.
- The connection count is a std::atomic.
- The clients run at the same time through std::async and each
  returns its result through a std::future.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <future>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../common/modern_net.h"

using namespace modern_net;

class EchoServer {
public:
  int start() {
    port_ = listen_loopback(listener_, 16);
    if(port_ > 0) acceptor_ = std::jthread([this](std::stop_token st) { accept_loop(st); });
    return port_;
  }
  int connections() const { return connections_; }
  ~EchoServer() {
    acceptor_.request_stop();
    acceptor_.join();
    for(auto &w : workers_) w.request_stop();
  } // ~vector<jthread> joins the workers

private:
  void accept_loop(std::stop_token st) {
    while(!st.stop_requested()) {
      if(listener_.ReadSelect(listener_.GetSocket(), 0, 100000) <= 0) continue;
      gxsSocketAddress sa{};
      gxsSocket_t c = listener_.Accept(listener_.GetSocket(), &sa);
      if(c < 0) continue;
      connections_++;
      workers_.emplace_back([this, c](std::stop_token wst) { serve(wst, c); });
    }
  }
  void serve(std::stop_token st, gxsSocket_t c) {   // One client
    std::string buf(1024, '\0');
    while(!st.stop_requested()) {
      if(listener_.ReadSelect(c, 0, 100000) <= 0) continue;
      int n = listener_.RawRead(c, buf.data(), int(buf.size()));
      if(n <= 0) break;
      std::string reply = "ECHO " + buf.substr(0, std::size_t(n));
      listener_.Send(c, reply.data(), int(reply.size()));
    }
    gxsSocket_t s = c;
    listener_.Close(s);
  }
  gxSocket listener_;
  int port_ = -1;
  std::atomic<int> connections_{0};
  std::vector<std::jthread> workers_;   // Only the acceptor thread adds
  std::jthread acceptor_;               // Declared last: stopped first
};

int main()
{
  ignore_sigpipe();
  SocketLibrary lib;
  EchoServer server;
  int port = server.start();
  if(!lib || port < 0) { std::cout << "Cannot start the server\n"; return 1; }
  std::cout << "Server listening on 127.0.0.1:" << port << "\n";

  const int NUM_CLIENTS = 8;
  std::vector<std::future<bool>> clients;
  for(int i = 0; i < NUM_CLIENTS; i++) {
    clients.push_back(std::async(std::launch::async, [port, i] {
      gxSocket c(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
      if(c.Connect() < 0) return false;
      std::string msg = "client " + std::to_string(i) + "\n";
      c.Send(msg.data(), int(msg.size()));
      std::string reply(64, '\0');
      int n = c.Recv(reply.data(), int(reply.size()), 5, 0);
      c.Close();
      return n > 0 && reply.substr(0, std::size_t(n)) == "ECHO " + msg;
    }));
  }
  int ok = 0;
  for(auto &f : clients) ok += f.get();
  std::cout << ok << " of " << NUM_CLIENTS << " clients got their echo, "
            << server.connections() << " connections accepted\n";
  return ok == NUM_CLIENTS ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
