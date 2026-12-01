// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/comm_security/testprog.cpp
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
 
Modern equivalent of the serial port, telnet and ping checks. Only
local resources are used.

  serial  A pseudo terminal (posix_openpt) stands in for a serial port.
          The terminal settings are saved and restored by an RAII
          guard (TermiosGuard), so they come back on every path, which
          is what gxSerialComm::Close() was fixed to do; data written
          on one side is read on the other with a poll() timeout.
  telnet  gxsTelnetClient::RecvString() into a std::string sized
          buffer from a scripted server that never sends the pattern:
          it must stop at the buffer size (guard bytes after the
          buffer stay untouched) and report an error.
  ping    An ICMP echo reply parser over std::span refuses short and
          malformed packets and replies to other identifiers.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <optional>
#include <poll.h>
#include <span>
#include <string>
#include <termios.h>
#include <unistd.h>

#include "../common/modern_net.h"
#include "gxtelnet.h"

using namespace modern_net;
static int failures = 0;
static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

class TermiosGuard {                           // Restores the settings
public:
  explicit TermiosGuard(int fd) : fd_(fd) { ok_ = ::tcgetattr(fd_, &saved_) == 0; }
  ~TermiosGuard() { if(ok_) ::tcsetattr(fd_, TCSANOW, &saved_); }
  TermiosGuard(const TermiosGuard &) = delete;
  TermiosGuard &operator=(const TermiosGuard &) = delete;
  const termios &saved() const { return saved_; }
private:
  int fd_;
  termios saved_{};
  bool ok_ = false;
};

struct EchoReply { std::uint16_t id, seq; };

std::optional<EchoReply> parse_echo_reply(std::span<const std::uint8_t> pkt, std::uint16_t my_id)
{
  if(pkt.size() < 20) return std::nullopt;     // IPv4 header
  std::size_t ihl = std::size_t(pkt[0] & 0x0f) * 4;
  if((pkt[0] >> 4) != 4 || ihl < 20 || pkt.size() < ihl + 8) return std::nullopt;
  auto icmp = pkt.subspan(ihl);
  if(icmp[0] != 0 || icmp[1] != 0) return std::nullopt;  // Not an echo reply
  EchoReply r{std::uint16_t(icmp[4] << 8 | icmp[5]), std::uint16_t(icmp[6] << 8 | icmp[7])};
  if(r.id != my_id) return std::nullopt;        // Someone else's ping
  return r;
}

int main()
{
  SocketLibrary lib;
  { // serial
    int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    bool ok = master >= 0 && ::grantpt(master) == 0 && ::unlockpt(master) == 0;
    int slave = ok ? ::open(::ptsname(master), O_RDWR | O_NOCTTY) : -1;
    if(slave < 0) {
      std::cout << "SKIP serial: no pseudo terminals here\n";
    }
    else {
      termios before{};
      ::tcgetattr(slave, &before);
      {
        TermiosGuard guard(slave);
        termios raw = guard.saved();
        ::cfmakeraw(&raw);
        ::cfsetspeed(&raw, B115200);
        ::tcsetattr(slave, TCSANOW, &raw);
        const char msg[] = "AT\r";
        ::write(master, msg, sizeof msg - 1);
        pollfd p{slave, POLLIN, 0};
        std::array<char, 16> buf{};
        ssize_t n = ::poll(&p, 1, 2000) == 1 ? ::read(slave, buf.data(), buf.size()) : -1;
        check(n == 3 && std::string_view(buf.data(), 3) == "AT\r", "serial: data crosses the line in raw mode");
      }
      termios after{};
      ::tcgetattr(slave, &after);
      check(std::memcmp(&before.c_lflag, &after.c_lflag, sizeof before.c_lflag) == 0 &&
            ::cfgetospeed(&before) == ::cfgetospeed(&after),
            "serial: settings restored by the RAII guard");
      ::close(slave);
    }
    if(master >= 0) ::close(master);
  }
  { // telnet
    FakeServer fs;
    fs.send(std::string(3000, 'z'));            // Never sends "login"
    int port = fs.start();
    gxsTelnetClient telnet;
    telnet.SetTimeOut(2, 0);
    std::string area(64 + 16, 'G');             // 64 bytes plus guard bytes
    int rv = -1;
    if(telnet.ConnectClient("127.0.0.1", gxsPort_t(port)) == 0)
      rv = telnet.RecvString(area.data(), 64, "login");
    check(rv != 0, "telnet: no match in a full buffer is an error");
    check(area.substr(64) == std::string(16, 'G'), "telnet: nothing written past the buffer");
    telnet.Close();
    fs.join();
  }
  { // ping
    std::array<std::uint8_t, 28> good{0x45};
    good[24] = 0x12; good[25] = 0x34; good[27] = 7;     // id 0x1234, seq 7
    auto r = parse_echo_reply(good, 0x1234);
    check(r && r->seq == 7, "ping: a good echo reply");
    check(!parse_echo_reply(std::span(good).first(25), 0x1234), "ping: a short packet is refused");
    check(!parse_echo_reply(good, 0x9999), "ping: another program's reply is ignored");
    auto bad_ihl = good; bad_ihl[0] = 0x4f;               // Header longer than the packet
    check(!parse_echo_reply(bad_ihl, 0x1234), "ping: a bad header length is refused");
    auto unreach = good; unreach[20] = 3;                  // Destination unreachable
    check(!parse_echo_reply(unreach, 0x1234), "ping: an ICMP error is not a reply");
  }
  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
