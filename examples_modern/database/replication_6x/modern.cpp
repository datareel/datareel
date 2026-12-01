// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3 built with the 7.x features (DATAREEL7_FEATURES_DIR)
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/replication_6x/repl6_writer.cpp examples_database/replication_6x/repl6_check.cpp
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
 
Modern equivalent of repl6_writer (primary) and repl6_check (copy): a
6.x program replicating its records with the DataReel 7.x object
replication (gxv7ObjRepl, dr7features.h). One program has both roles,
and a self test runs the copy in a std::jthread and the primary in
main() over 127.0.0.1 with mutual TLS. The modern parts:

- The record is a trivially copyable struct (std::array for the
  station name) with its layout fixed by static_assert, so it stays
  byte compatible with the legacy programs' records.
- Ids are a std::vector, not new[]/delete[]; every gxv7ObjRepl error
  becomes an exception carrying Error(), so one try/catch replaces the
  "printf; delete[] ids; return 1" after each call.
- A batch is committed by an RAII guard that rolls back if the batch
  is left early.
- The copy stops through Stop() from the main thread (no signal
  handler needed in the self test); std::jthread joins it.

Usage: modern primary ROOT CONF RECORDS | copy ROOT CONF |
       selftest CERTDIR   (CERTDIR holds ca.pem, primary.pem/.key and
       copy.pem/.key with CNs objrepl-primary and objrepl-copy, as
       run_repl6_cross.sh makes them)
*/
// ----------------------------------------------------------- // 
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "dr7features.h"
#include "gxcrc32.h"
#include "membuf.h"

struct Reading {                               // Same bytes as repl6_records.h
  std::array<char, 16> station{};
  long long seq = 0;
  double value = 0;
  unsigned int day = 0;
  unsigned int crc = 0;
};
static_assert(std::is_trivially_copyable_v<Reading>);
static_assert(sizeof(Reading) == 40 && offsetof(Reading, crc) == 36);

constexpr const char *DB = "readings";

unsigned int crc_of(const Reading &r)
{
  return (unsigned int)calcCRC32(reinterpret_cast<const char *>(&r), unsigned(offsetof(Reading, crc)));
}

Reading make_reading(long long seq, int version)
{
  Reading r;
  std::string s = "KST" + std::to_string(seq % 97);
  s.copy(r.station.data(), r.station.size() - 1);
  r.seq = seq;
  r.value = double(seq) * 0.25 + version;
  r.day = 20261117u + unsigned(seq % 3);
  r.crc = crc_of(r);
  return r;
}

void ok(gxv7ObjRepl &p, int rv, const char *what)
{
  if(rv != 0) throw std::runtime_error(std::string(what) + ": " + p.Error().c_str());
}

class Batch {                                   // Commit, or roll back if left early
public:
  explicit Batch(gxv7ObjRepl &p) : p_(p) { ok(p_, p_.Begin(), "Begin"); }
  void commit() { ok(p_, p_.Commit(), "Commit"); done_ = true; }
  ~Batch() { if(!done_) p_.Rollback(); }
private:
  gxv7ObjRepl &p_;
  bool done_ = false;
};

int primary(gxv7ObjRepl &p, long records)
{
  ok(p, p.OpenDatabase(DB), "OpenDatabase");
  std::vector<unsigned long long> ids;
  for(long i = 0; i < records;) {
    Batch batch(p);
    for(int k = 0; k < 25 && i < records; k++, i++) {
      unsigned long long id = p.NewId();
      if(id == 0) throw std::runtime_error("NewId: " + std::string(p.Error().c_str()));
      Reading r = make_reading(i + 1, 0);
      ok(p, p.Put(DB, id, &r, sizeof r), "Put");
      ids.push_back(id);
    }
    batch.commit();
    p.Pump();
  }
  int rc = p.Drain(60);
  std::cout << "primary: " << ids.size() << " records, last_seq " << p.LastSeq()
            << ", copy has " << p.CopyApplied() << (rc == 0 ? " (drained)\n" : " (not drained)\n");
  return rc;
}

int check_copy(gxv7ObjRepl &c)
{
  unsigned long long *raw = nullptr;
  unsigned long count = 0;
  if(c.Ids(DB, raw, count) != 0) return -1;
  std::vector<unsigned long long> ids(raw, raw + count);   // Own the array
  delete[] raw;
  int bad = 0;
  for(auto id : ids) {
    MemoryBuffer b;
    Reading r;
    if(c.Get(DB, id, b) != 0 || b.length() != sizeof r) { bad++; continue; }
    std::memcpy(&r, b.m_buf(), sizeof r);
    bad += r.crc != crc_of(r);
  }
  std::cout << "copy: " << ids.size() << " records, " << bad << " bad\n";
  return bad ? -1 : int(ids.size());
}

int main(int argc, char **argv)
{
  try {
    const std::string mode = argc > 1 ? argv[1] : "";
    if(mode == "primary" && argc == 5) {
      gxv7ObjRepl p;
      ok(p, p.LoadConfig(argv[3]), "LoadConfig");
      ok(p, p.Open(argv[2], gxv7ObjRepl::PRIMARY), "Open");
      return primary(p, std::atol(argv[4])) == 0 ? 0 : 2;
    }
    if(mode == "copy" && argc == 4) {
      gxv7ObjRepl c;
      ok(c, c.LoadConfig(argv[3]), "LoadConfig");
      ok(c, c.Open(argv[2], gxv7ObjRepl::COPY), "Open");
      return c.Serve();
    }
    if(mode == "selftest" && argc == 3) {
      namespace fs = std::filesystem;
      const fs::path certs = argv[2];
      fs::remove_all("modern_r_primary");
      fs::remove_all("modern_r_copy");
      const std::string port = "47391";
      gxv7ObjRepl copy;
      for(auto [k, v] : {std::pair{"name", "copy1"}, {"peer-name", "primary1"}})
        copy.SetConfig(k, v);
      copy.SetConfig("listen", ("127.0.0.1:" + port).c_str());
      copy.SetConfig("ca", (certs / "ca.pem").string().c_str());
      copy.SetConfig("cert", (certs / "copy.pem").string().c_str());
      copy.SetConfig("key", (certs / "copy.key").string().c_str());
      copy.SetConfig("allow-cn", "objrepl-primary");
      ok(copy, copy.Open("modern_r_copy", gxv7ObjRepl::COPY), "copy Open");
      std::jthread server([&copy] { copy.Serve(); });
      std::this_thread::sleep_for(std::chrono::milliseconds(300));

      int rc;
      {
        gxv7ObjRepl p;
        p.SetConfig("name", "primary1");
        p.SetConfig("peer-name", "copy1");
        p.SetConfig("copy", ("127.0.0.1:" + port).c_str());
        p.SetConfig("ca", (certs / "ca.pem").string().c_str());
        p.SetConfig("cert", (certs / "primary.pem").string().c_str());
        p.SetConfig("key", (certs / "primary.key").string().c_str());
        ok(p, p.Open("modern_r_primary", gxv7ObjRepl::PRIMARY), "primary Open");
        rc = primary(p, 200);
        p.Close();
      }
      copy.Stop();                             // Serve() returns
      server.join();
      int n = check_copy(copy);
      copy.Close();
      fs::remove_all("modern_r_primary");
      fs::remove_all("modern_r_copy");
      return (rc == 0 && n == 200) ? 0 : 1;
    }
  }
  catch(const std::exception &e) {
    std::cout << "objrepl error: " << e.what() << "\n";
    return 1;
  }
  std::cout << "usage: " << argv[0] << " primary ROOT CONF RECORDS | copy ROOT CONF | selftest CERTDIR\n";
  return 64;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
