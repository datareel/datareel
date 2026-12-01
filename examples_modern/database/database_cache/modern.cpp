// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/database_cache/testprog.cpp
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
 
Modern equivalent of the database file cache test. The legacy program
reads objects through gxDatabaseCache segments and copies each one out
with memmove(). Since 6.3 a gxDatabase has its own page cache
(EnablePageCache()), so the program reads with plain Read() calls and
the cache is a setting. This program writes the objects, reads them all
without and then with the page cache, checks every object and times
both with std::chrono. The records are checked with
std::is_trivially_copyable and read into a std::vector.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "gxdbase.h"

struct DatabaseObject {
  std::array<char, 24> name{};
  std::int64_t oid = 0;
  double cid = 0;
};
static_assert(std::is_trivially_copyable_v<DatabaseObject>);

void check(gxDatabase &f)
{
  if(f.GetDatabaseError() != gxDBASE_NO_ERROR)
    throw std::runtime_error(f.DatabaseExceptionMessage());
}

double read_all(gxDatabase &f, std::vector<FAU_t> &addrs, int rounds)
{
  auto start = std::chrono::steady_clock::now();
  for(int r = 0; r < rounds; r++) {
    std::int64_t expect = 0;
    for(FAU_t a : addrs) {
      DatabaseObject ob;
      f.Read(&ob, sizeof ob, a);
      check(f);
      if(ob.oid != expect++) throw std::runtime_error("object mismatch");
    }
  }
  return std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - start).count();
}

int main()
{
  const std::filesystem::path fname = "modern_database_cache.gxd";
  const int INSERTIONS = 5000;
  try {
    std::vector<FAU_t> addrs;
    addrs.reserve(INSERTIONS);
    {
      gxDatabase f;
      f.Create(fname.string().c_str());
      check(f);
      for(std::int64_t i = 0; i < INSERTIONS; i++) {
        DatabaseObject ob;
        ob.oid = i;
        ob.cid = double(i) * 1.5;
        FAU_t a = f.Alloc(sizeof ob);
        f.Write(&ob, sizeof ob, a);
        check(f);
        addrs.push_back(a);
      }
    }
    gxDatabase f;
    f.Open(fname.string().c_str(), gxDBASE_READONLY);
    check(f);
    std::cout << "Read " << INSERTIONS << " objects x 5, no cache:   "
              << read_all(f, addrs, 5) << " ms\n";
    if(f.EnablePageCache() != gxDBASE_NO_ERROR) {
      std::cout << "Page cache not available\n";
      return 1;
    }
    std::cout << "Read " << INSERTIONS << " objects x 5, page cache: "
              << read_all(f, addrs, 5) << " ms\n";
    f.Close();
    std::filesystem::remove(fname);
    std::cout << "All objects verified\n";
    return 0;
  }
  catch(const std::exception &e) {
    std::cout << "Database error: " << e.what() << "\n";
    return 1;
  }
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
