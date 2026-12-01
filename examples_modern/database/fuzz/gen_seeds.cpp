// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: gen_seeds.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/fuzz/gen_seeds.cpp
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
 
Modern equivalent of the seed file generator for the database fuzz
targets: a data file, an index and a journal with two committed
batches, copied into gxd/, btx/ and jnl/ folders. The legacy program is
already mostly C++17 (std::filesystem); this one also uses a C++20
std::format_to_n into a std::array record instead of snprintf, a
std::filesystem::path built with operator/, a key class with safe
copies, and an RAII guard that commits a batch or rolls it back.

Usage: gen_seeds [DIR]   (default: modern_seeds)
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <format>
#include <iostream>

#include "gxbtree.h"
#include "gxdjrnl.h"

namespace fs = std::filesystem;

struct SeedKeyData { std::array<char, 16> k; FAU addr; };

class SeedKey : public DatabaseKeyB {
public:
  SeedKey() : DatabaseKeyB(&d_) { std::memset(&d_, 0, sizeof d_); }
  SeedKey(const SeedKey &o) : DatabaseKeyB(&d_), d_(o.d_) { right_child = o.right_child; }
  SeedKey &operator=(const SeedKey &o) { d_ = o.d_; right_child = o.right_child; return *this; }
  SeedKeyData &data() { return d_; }
  size_t KeySize() override { return sizeof d_; }
  int CompareKey(const DatabaseKeyB &o) const
  { return std::memcmp(d_.k.data(), static_cast<const SeedKeyData *>(o.db_key)->k.data(), 16); }
  int operator==(const DatabaseKeyB &o) const { return CompareKey(o) == 0; }
  int operator>(const DatabaseKeyB &o) const { return CompareKey(o) > 0; }
private:
  SeedKeyData d_;
};

class Batch {                                  // Commit or roll back
public:
  explicit Batch(gxdJournal &j) : j_(j) { j_.Begin(); }
  void commit() { j_.Commit(1); done_ = true; }
  ~Batch() { if(!done_) j_.Rollback(); }
private:
  gxdJournal &j_;
  bool done_ = false;
};

int main(int argc, char **argv)
{
  const fs::path dir = argc > 1 ? argv[1] : "modern_seeds";
  fs::create_directories(dir / "db");
  const fs::path gxd = dir / "db" / "seed.gxd", btx_name = dir / "db" / "seed.btx",
                 jnl = dir / "db" / "seed.jnl";
  {
    gxdJournal j;
    j.Open(jnl.string().c_str());
    j.SetWriteMode(gxdJOURNAL_WRITE_BACK);
    gxDatabase db;
    SeedKey type;
    gxBtree btx(type, 16);
    db.Create(gxd.string().c_str());
    btx.Create(btx_name.string().c_str());
    j.Attach(&db);
    j.Attach(&btx);
    for(int b = 0; b < 2; b++) {
      Batch batch(j);
      for(int i = 0; i < 150; i++) {
        std::array<char, 64> rec{};
        int id = b * 150 + i;
        std::format_to_n(rec.data(), rec.size() - 1, "{:016} record {}", id, id);
        FAU_t a = db.Alloc(__ULWORD__(rec.size()));
        db.Write(rec.data(), __ULWORD__(rec.size()), a);
        SeedKey key, cmp;
        std::copy_n(rec.begin(), 16, key.data().k.begin());
        key.data().addr = a;
        btx.Insert(key, cmp);
      }
      batch.commit();
    }
    fs::create_directories(dir / "jnl");
    fs::copy_file(jnl, dir / "jnl" / "seed.jnl", fs::copy_options::overwrite_existing);
    j.Close();                                 // Before the files close
  }
  fs::create_directories(dir / "gxd");
  fs::create_directories(dir / "btx");
  fs::copy_file(gxd, dir / "gxd" / "seed.gxd", fs::copy_options::overwrite_existing);
  fs::copy_file(btx_name, dir / "btx" / "seed.btx", fs::copy_options::overwrite_existing);
  std::cout << "seeds in " << dir.string() << "/{gxd,btx,jnl}\n";
  for(auto sub : {"gxd", "btx", "jnl"})
    for(const auto &e : fs::directory_iterator(dir / sub))
      std::cout << "  " << e.path().string() << " (" << e.file_size() << " bytes)\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
