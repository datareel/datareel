// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/database/testprog.cpp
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
 
Modern equivalent of the 32-bit/64-bit engine comparison. The engine
is chosen when the library is built (DATAREEL_64BIT_DATABASE); this
program shows which one it was built with through the size of FAU_t
and std::numeric_limits, adds objects to a file with a static area,
reads every one back by walking the blocks, and times both with
std::chrono::steady_clock (the legacy program used clock(), which
measures CPU time, not elapsed time). Names are made with C++20
std::format instead of sprintf() into a fixed buffer.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "gxdbase.h"

struct DatabaseObject {
  std::array<char, 64> name{};
  std::int64_t oid = 0;
  double cid = 0;
};
static_assert(std::is_trivially_copyable_v<DatabaseObject>);

void check(gxDatabase &f)
{
  if(f.GetDatabaseError() != gxDBASE_NO_ERROR)
    throw std::runtime_error(f.DatabaseExceptionMessage());
}

int main()
{
  using clock = std::chrono::steady_clock;
  const std::filesystem::path fname = "modern_database.gxd";
  const unsigned long INSERTIONS = 1000;
  const FAU_t STATIC_AREA_SIZE = FAU_t(255) * 255;

#if defined(__64_BIT_DATABASE_ENGINE__)
  std::cout << "Database engine: 64-bit (DATAREEL_64BIT_DATABASE=ON)\n";
#else
  std::cout << "Database engine: 32-bit (DATAREEL_64BIT_DATABASE=OFF)\n";
#endif
  std::cout << std::format("FAU_t: {} bytes in memory, max {}\n",
                           sizeof(FAU_t), std::numeric_limits<FAU_t>::max());
  try {
    gxDatabase f;
    f.Create(fname.string().c_str(), STATIC_AREA_SIZE);
    check(f);

    auto start = clock::now();
    for(unsigned long i = 0; i < INSERTIONS; i++) {
      DatabaseObject ob;
      std::format_to_n(ob.name.data(), ob.name.size() - 1, "Mouse {}", i);
      ob.oid = std::int64_t(i);
      ob.cid = 5000.101;
      f.Alloc(sizeof ob);
      check(f);
      f.Write(&ob, sizeof ob);         // At the address Alloc() returned
      check(f);
    }
    auto insert_time = std::chrono::duration<double>(clock::now() - start);
    std::cout << std::format("Inserted {} objects in {:.4f} s\n", INSERTIONS,
                             insert_time.count());

    start = clock::now();
    unsigned long found = 0;
    for(FAU_t addr = f.FindFirstBlock(); addr; addr = f.FindNextBlock(addr)) {
      DatabaseObject ob;
      f.Read(&ob, sizeof ob, addr + FAU_t(f.BlockHeaderSize()));
      check(f);
      if(ob.oid != std::int64_t(found)) throw std::runtime_error("bad object");
      found++;
    }
    auto read_time = std::chrono::duration<double>(clock::now() - start);
    std::cout << std::format("Read {} objects back in {:.4f} s\n", found,
                             read_time.count());
    std::cout << std::format("File size: {} bytes\n",
                             std::filesystem::file_size(fname));
    f.Close();
    check(f);
    std::filesystem::remove(fname);
    return found == INSERTIONS ? 0 : 1;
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
