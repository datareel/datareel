// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/socket_security/testprog.cpp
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
 
Modern equivalent of the gxSocket security checks. The properties are
the legacy ones; the modern C++ is in how they are guaranteed and
checked:

  close      A move-only RAII owner (UniqueFd) closes a descriptor
             exactly once: after a move or a reset() the old owner has
             nothing to close, so it cannot close a descriptor the
             program opened later (the gxSocket double Close() bug).
  poll       poll() has no FD_SETSIZE limit, so a descriptor numbered
             above 1024 can be waited on (select() wrote past its
             fd_set); the check dup()s a socket to a high number.
  sigpipe    A Send() to a closed peer returns -1 instead of killing
             the program (MSG_NOSIGNAL in gxSocket on Linux).
  iotimeout  SetIOTimeout(): a Recv() from a silent peer returns after
             the timeout, measured with std::chrono::steady_clock.
  cloexec    Sockets from gxSocket are close-on-exec.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <string>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

#include "../common/modern_net.h"

using namespace modern_net;
using namespace std::chrono;

static int failures = 0;
static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

class UniqueFd {                               // Like std::unique_ptr, for a descriptor
public:
  explicit UniqueFd(int fd = -1) : fd_(fd) {}
  UniqueFd(UniqueFd &&o) noexcept : fd_(std::exchange(o.fd_, -1)) {}
  UniqueFd &operator=(UniqueFd &&o) noexcept { reset(std::exchange(o.fd_, -1)); return *this; }
  UniqueFd(const UniqueFd &) = delete;
  UniqueFd &operator=(const UniqueFd &) = delete;
  ~UniqueFd() { reset(); }
  void reset(int fd = -1) { if(fd_ >= 0) ::close(fd_); fd_ = fd; }
  int get() const { return fd_; }
private:
  int fd_;
};

int main()
{
  SocketLibrary lib;
  { // close
    UniqueFd a(::socket(AF_INET, SOCK_STREAM, 0));
    UniqueFd b(std::move(a));                  // a owns nothing now
    b.reset();                                 // Closed once
    UniqueFd later(::socket(AF_INET, SOCK_STREAM, 0));  // May reuse the number
    a.reset(); b.reset();                      // Nothing to close: later survives
    check(::fcntl(later.get(), F_GETFD) != -1, "close: a moved-from owner cannot close a reused descriptor");
  }
  { // poll above FD_SETSIZE
    rlimit rl{};
    getrlimit(RLIMIT_NOFILE, &rl);
    int sv[2];
    ::socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    UniqueFd r(sv[0]), w(sv[1]);
    int high = rl.rlim_cur > 2000 ? ::fcntl(r.get(), F_DUPFD, 1500) : -1;
    if(high < 0) {
      std::cout << "SKIP poll: cannot get a descriptor above 1024 here\n";
    }
    else {
      UniqueFd h(high);
      ::write(w.get(), "x", 1);
      pollfd p{h.get(), POLLIN, 0};
      check(::poll(&p, 1, 1000) == 1 && (p.revents & POLLIN), "poll: descriptor " +
            std::to_string(high) + " (above FD_SETSIZE) waited on");
    }
  }
  { // sigpipe
    ignore_sigpipe();                          // Belt and braces
    gxSocket server;
    int port = listen_loopback(server);
    gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
    client.Connect();
    server.Accept();
    server.CloseRemoteSocket();                // The peer goes away
    std::string data(65536, 'x');
    int rv = 0;
    for(int i = 0; i < 20 && rv >= 0; i++) rv = client.Send(data.data(), int(data.size()));
    check(rv < 0, "sigpipe: Send() to a closed peer returns -1");
  }
  { // iotimeout
    gxSocket server;
    int port = listen_loopback(server);
    gxSocket client(SOCK_STREAM, gxsPort_t(port), const_cast<char *>("127.0.0.1"));
    client.Connect();
    server.Accept();                           // Accepted, never writes
    client.SetIOTimeout(1);
    char c;
    auto start = steady_clock::now();
    int rv = client.RawRead(&c, 1);
    auto took = duration_cast<milliseconds>(steady_clock::now() - start);
    check(rv < 0 && took >= 900ms && took < 5s, "iotimeout: Recv() returned after " +
          std::to_string(took.count()) + " ms");
    // cloexec
    check((::fcntl(client.GetSocket(), F_GETFD) & FD_CLOEXEC) != 0 &&
          (::fcntl(server.GetRemoteSocket(), F_GETFD) & FD_CLOEXEC) != 0,
          "cloexec: Socket() and Accept() descriptors are close-on-exec");
  }
  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
