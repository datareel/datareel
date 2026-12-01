// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/damaged/testprog.cpp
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
 
Modern equivalent of the damaged database file tests. The checks are
the legacy ones (zero, tiny and huge block lengths; a file that is not
a database file), written with the standard library around gxDatabase:

- Each check runs in a std::async task and the main thread waits with
  future::wait_for(). A check that does not finish in time (the old
  endless block walks) is reported as a FAIL and the program ends with
  std::_Exit(), in place of alarm() and a signal handler, so the
  watchdog also works on Windows.
- Object addresses are a std::vector, the file comparison uses
  std::istreambuf_iterator and std::equal, and the test files are made
  and removed with <fstream> and <filesystem>.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include "gxdbase.h"

namespace fs = std::filesystem;
static int failures = 0;
const int NUM_OBJECTS = 100;
const std::size_t OBJECT_SIZE = 64;

static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

// Run a check with a time limit
static bool within(std::chrono::seconds limit, const std::function<bool()> &f)
{
  auto task = std::async(std::launch::async, f);
  if(task.wait_for(limit) == std::future_status::timeout) {
    std::cout << "FAIL a check did not finish in " << limit.count() << " s\n";
    std::_Exit(1);                       // The task cannot be stopped
  }
  return task.get();
}

static std::vector<FAU_t> make_db(const fs::path &fname)
{
  std::vector<FAU_t> objects;
  gxDatabase f;
  if(f.Create(fname.string().c_str(), FAU_t(0), 'C') != gxDBASE_NO_ERROR) return objects;
  for(int i = 0; i < NUM_OBJECTS; i++) {
    std::string buf(OBJECT_SIZE, char('a' + i % 26));
    FAU_t a = f.Alloc(__ULWORD__(OBJECT_SIZE));
    if(!a || f.Write(buf.data(), __ULWORD__(OBJECT_SIZE), a) != gxDBASE_NO_ERROR) return {};
    f.WriteObjectChecksum(a);
    objects.push_back(a);
  }
  return f.Close() == gxDBASE_NO_ERROR ? objects : std::vector<FAU_t>{};
}

static bool set_length(const fs::path &fname, FAU_t object, gxUINT32 len)
{
  gxDatabase f;
  if(f.Open(fname.string().c_str()) != gxDBASE_NO_ERROR) return false;
  gxBlockHeader blk;
  FAU_t a = object - FAU_t(f.BlockHeaderSize());
  if(f.Read(&blk, sizeof blk, a) != gxDBASE_NO_ERROR) return false;
  blk.block_length = len;
  return f.Write(&blk, sizeof blk, a) == gxDBASE_NO_ERROR;
}

static bool same_file(const fs::path &a, const fs::path &b)
{
  std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
  return fa && fb && std::equal(std::istreambuf_iterator<char>(fa), {},
                                std::istreambuf_iterator<char>(fb), {});
}

static bool walk_ends(const fs::path &fname)  // Blocks and objects walks end
{
  gxDatabase f;
  f.Open(fname.string().c_str(), gxDBASE_READONLY);
  FAU_t n = f.TotalBlocks();
  int walked = 0;
  for(FAU_t a = f.FindFirstObject(); a && walked <= NUM_OBJECTS * 2;
      a = f.FindNextObject(a)) walked++;
  return n <= FAU_t(NUM_OBJECTS) && walked <= NUM_OBJECTS;
}

int main()
{
  const fs::path fname = "modern_damaged.gxd";
  auto objects = make_db(fname);
  check(objects.size() == std::size_t(NUM_OBJECTS), "create the test file");
  if(objects.empty()) return 1;
  {
    gxDatabase f;
    f.Open(fname.string().c_str(), gxDBASE_READONLY);
    check(f.TotalBlocks() == FAU_t(NUM_OBJECTS), "undamaged file: every block counted");
  }

  struct Damage { const char *name; gxUINT32 length; };
  for(const Damage &d : {Damage{"zero_length", 0}, Damage{"tiny_length", 3},
                         Damage{"huge_length", gxUINT32(0) - gxUINT32(90)}}) {
    objects = make_db(fname);
    set_length(fname, objects[10], d.length);
    check(within(std::chrono::seconds(10), [&] { return walk_ends(fname); }),
          std::string(d.name) + ": the block and object walks end");
  }

  // wrong_file
  const fs::path other = "modern_not_a_database.txt", copy = "modern_not_a_database.orig";
  for(const auto &p : {other, copy}) {
    std::ofstream out(p, std::ios::binary);
    for(int i = 0; i < 4096; i++) out << "text of another program\n";
  }
  bool refused = true;
  for(int i = 0; i < 50; i++) {
    gxDatabase f;
    if(f.Open(other.string().c_str(), gxDBASE_READWRITE) != gxDBASE_WRONG_FILE_TYPE || f.IsOpen())
      refused = false;
  }
  check(refused, "wrong_file: Open() refuses the file and leaves it closed");
  check(same_file(other, copy), "wrong_file: the other program's file is not changed");

  for(const auto &p : {fname, other, copy}) fs::remove(p);
  std::cout << failures << " failure(s)\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
