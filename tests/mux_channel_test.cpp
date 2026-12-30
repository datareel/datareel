// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: mux_channel_test.cpp
// C++ Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/30/2026
// Date Last Modified: 12/30/2026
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

12/30/2026 (7.5.4): gxdMuxSession channel lifetime and limits
(gxdbmux.cpp). In 7.5.3 and older a peer that closed a channel and
opened the same channel number again, in one write, freed the channel
while the accepting side waited in Receive() on it (use after free,
found by the 12/30/2026 review; AddressSanitizer). The checks:
  1. close and reopen in one write: the waiting Receive() returns -1,
     the new channel is accepted and works
  2. opening and closing many channels: the session drops the closed
     ones (it does not keep every channel ever opened)
  3. more than gxdMUX_MAX_CHANNELS open at once: refused
  4. many tiny DATA frames: the channel closes at
     gxdMUX_MAX_QUEUED_FRAMES
Prints PASS or FAIL for each and returns non-zero on a failure. Build
with AddressSanitizer to see check 1 fail on 7.5.3.
*/
// ----------------------------------------------------------- //
#include "gxdbmux.h"

#include <stdio.h>
#include <string.h>
#include <chrono>
#include <thread>

using namespace datareel;

static int failures = 0;
static void result(const char *name, bool ok)
{
  printf("%s %s\n", ok ? "PASS" : "FAIL", name);
  if(!ok) failures++;
}

static void putstr(std::vector<unsigned char> &v, const std::string &s)
{
  uint32_t n = (uint32_t)s.size(); unsigned char b[4]; memcpy(b, &n, 4);
  v.insert(v.end(), b, b + 4); v.insert(v.end(), s.begin(), s.end());
}
static void put64(std::vector<unsigned char> &v, uint64_t x)
{ unsigned char b[8]; memcpy(b, &x, 8); v.insert(v.end(), b, b + 8); }
static void frame(std::vector<unsigned char> &out, uint8_t kind, uint32_t ch,
		  const std::vector<unsigned char> &payload, uint32_t flags = 0)
{
  gxdMuxFrame f; f.kind = kind; f.channel = ch; f.payload = payload; f.flags = flags;
  gxdMuxEncode(f, out);
}
static std::vector<unsigned char> open_payload()
{
  std::vector<unsigned char> p;
  putstr(p, "svc"); putstr(p, "db"); putstr(p, "read"); put64(p, 1 << 20);
  return p;
}
// Write all of buf to the raw peer transport
static bool send_all(gxdMuxTransport &t, const std::vector<unsigned char> &buf)
{
  size_t off = 0; std::string err;
  auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while(off < buf.size()) {
    long w = t.WriteSome(buf.data() + off, buf.size() - off, err);
    if(w < 0) return false;
    if(w == 0) {
      if(std::chrono::steady_clock::now() > end) return false;
      std::vector<unsigned char> junk; t.ReadSome(junk, err);  // keep the session's replies moving
      t.Wait(true, 20);
    }
    off += (size_t)w;
  }
  return true;
}

struct Server {
  std::unique_ptr<gxdMuxTransport> peer;   // the raw side the test writes frames to
  std::unique_ptr<gxdMuxSession> s;
  Server() {
    std::unique_ptr<gxdMuxTransport> a;
    gxdMuxPipe(a, peer);
    s.reset(new gxdMuxSession(a.release()));
    s->SetOpenHandler([](uint32_t, const std::string &, const std::string &, const std::string &,
			 std::vector<unsigned char> &, std::string &) { return true; });
    s->Start();
  }
  ~Server() { s->Shutdown(); }
  size_t channels() { return s->Status().size(); }
  size_t open_channels() {
    size_t n = 0;
    for(auto &c : s->Status()) if(c.state == "open") n++;
    return n;
  }
};

// Wait until cond() or about 10 seconds
template<class F> static bool wait_for(F cond)
{
  for(int i = 0; i < 1000; i++) {
    if(cond()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return cond();
}

int main()
{
  // 1. close and reopen the same channel number in one write
  {
    Server sv;
    std::vector<unsigned char> w;
    frame(w, gxdMUX_OPEN, 1, open_payload());
    bool ok = send_all(*sv.peer, w);
    uint32_t ch = 0; std::string s, n, m;
    ok = ok && sv.s->AcceptChannel(ch, s, n, m, 5000) == 0 && ch == 1;
    int rc = 0; std::string e;
    std::thread waiter([&] { gxdMuxFrame f; rc = sv.s->Receive(1, f, 5000, e); });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    w.clear();
    frame(w, gxdMUX_CLOSE, 1, {});
    frame(w, gxdMUX_OPEN, 1, open_payload());
    ok = ok && send_all(*sv.peer, w);
    waiter.join();
    ok = ok && rc == -1;
    ok = ok && sv.s->AcceptChannel(ch, s, n, m, 5000) == 0 && ch == 1;
    // the new channel takes data
    w.clear();
    std::vector<unsigned char> data(5, 'x');
    frame(w, gxdMUX_DATA, 1, data, gxdMUX_LAST);
    ok = ok && send_all(*sv.peer, w);
    std::vector<unsigned char> msg; uint64_t seq = 0;
    ok = ok && sv.s->ReceiveMessage(1, msg, seq, 5000, e) == 0 && msg == data;
    result("close and reopen of a channel a caller waits on", ok);
  }

  // 2. closed channels are dropped
  {
    Server sv;
    const uint32_t N = (uint32_t)gxdMUX_MAX_CHANNELS + 1000;
    bool ok = true;
    for(uint32_t base = 1; ok && base <= N; base += 500) {
      std::vector<unsigned char> w;
      for(uint32_t ch = base; ch < base + 500 && ch <= N; ch++) {
	frame(w, gxdMUX_OPEN, ch, open_payload());
	frame(w, gxdMUX_CLOSE, ch, {});
      }
      ok = send_all(*sv.peer, w);
      uint32_t ch; std::string s, n, m;   // take what was accepted, as a server would
      while(sv.s->AcceptChannel(ch, s, n, m, 50) == 0) { }
    }
    ok = ok && wait_for([&] { return sv.open_channels() == 0; });
    // one more open, to let the session drop what is closed
    std::vector<unsigned char> w;
    frame(w, gxdMUX_OPEN, N + 1, open_payload());
    ok = ok && send_all(*sv.peer, w);
    ok = ok && wait_for([&] { return sv.open_channels() == 1; });
    size_t kept = sv.channels();
    ok = ok && kept <= gxdMUX_MAX_CHANNELS;
    printf("     %u channels opened and closed, %u kept\n", (unsigned)N, (unsigned)kept);
    result("closed channels are dropped", ok);
  }

  // 3. at most gxdMUX_MAX_CHANNELS open at once
  {
    Server sv;
    const uint32_t N = (uint32_t)gxdMUX_MAX_CHANNELS + 10;
    std::vector<unsigned char> w;
    for(uint32_t ch = 1; ch <= N; ch++) frame(w, gxdMUX_OPEN, ch, open_payload());
    bool ok = send_all(*sv.peer, w);
    ok = ok && wait_for([&] { return sv.open_channels() >= gxdMUX_MAX_CHANNELS; });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    ok = ok && sv.open_channels() == gxdMUX_MAX_CHANNELS;
    result("channels over the limit are refused", ok);
  }

  // 4. tiny DATA frames: the channel closes at gxdMUX_MAX_QUEUED_FRAMES
  {
    Server sv;
    std::vector<unsigned char> w;
    frame(w, gxdMUX_OPEN, 1, open_payload());
    bool ok = send_all(*sv.peer, w);
    uint32_t ch; std::string s, n, m;
    ok = ok && sv.s->AcceptChannel(ch, s, n, m, 5000) == 0;
    w.clear();
    std::vector<unsigned char> one(1, 'y');
    for(size_t i = 0; i < gxdMUX_MAX_QUEUED_FRAMES + 10; i++) frame(w, gxdMUX_DATA, 1, one);
    ok = ok && send_all(*sv.peer, w);
    ok = ok && wait_for([&] { auto st = sv.s->Status(); return !st.empty() && st[0].state == "closed"; });
    auto st = sv.s->Status();
    ok = ok && !st.empty() && st[0].in_frames <= gxdMUX_MAX_QUEUED_FRAMES;
    result("too many queued frames close the channel", ok);
  }

  printf("%s\n", failures ? "mux_channel_test FAILED" : "mux_channel_test passed");
  return failures ? 1 : 0;
}

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
