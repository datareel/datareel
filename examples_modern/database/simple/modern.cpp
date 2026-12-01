// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/simple/testprog.cpp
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
 
Modern equivalent of the simple gxDatabase demo. The C++ standard
library has no database file, so the gxDatabase class stays: its file
format is what DataReel 6.x and 7.x programs read. What changes is the
code around it:

- The gxDatabase object lives on the stack (its destructor closes the
  file), not behind new/delete.
- Errors become exceptions from one small function, so the "if
  (CheckError(f) != 0) { delete f; return 1; }" after every call goes.
- The record written to disk is a struct whose fixed layout is checked
  at compile time with static_assert and std::is_trivially_copyable
  (C++17 _v traits): raw writes of a struct with a std::string or a
  pointer in it are compile errors, not corrupt files.
- std::array<char, N> holds the fixed-length name, std::string_view
  fills it without strcpy() overruns, and std::filesystem removes the
  file at the end.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

#include "gxdbase.h"

struct DatabaseObject {               // Exactly what is on disk
  std::array<char, 16> name{};        // Fixed length, zero filled
  std::int32_t oid = 0;
  std::int32_t pad = 0;               // Explicit padding: no garbage bytes
  double cid = 0;

  DatabaseObject() = default;
  DatabaseObject(std::string_view s, std::int32_t o, double c) : oid(o), cid(c) {
    s.copy(name.data(), name.size() - 1); // Always leaves a terminator
  }
};
static_assert(std::is_trivially_copyable_v<DatabaseObject>,
              "objects written as raw bytes must be trivially copyable");
static_assert(sizeof(DatabaseObject) == 32, "on-disk size must not change");

void check(gxDatabase &f)             // CheckError() as an exception
{
  if(f.GetDatabaseError() != gxDBASE_NO_ERROR)
    throw std::runtime_error(f.DatabaseExceptionMessage());
}

int main(int argc, char **argv)
{
  const std::filesystem::path fname = "modern_simple.gxd";
  char rev_letter = argc == 2 ? argv[1][0] : gxDatabaseRevisionLetter;
  if(rev_letter == '0') rev_letter = '\0';

  try {
    gxDatabase f;                     // No new/delete
    std::cout << "Creating " << fname << "\n";
    f.Create(fname.string().c_str(), FAU_t(0), rev_letter);
    check(f);

    DatabaseObject ob("Mouse", 0, 5000.101);
    FAU_t addr = f.Alloc(sizeof ob);
    check(f);
    ob.oid = std::int32_t(addr);
    f.Write(&ob, sizeof ob);
    check(f);
    std::cout << "Wrote object at file address " << addr << " (block at "
              << addr - FAU_t(f.BlockHeaderSize()) << ")\n";

    DatabaseObject buf;
    FAU_t first = f.FindFirstBlock();
    if(first) {
      f.Read(&buf, sizeof buf, first + FAU_t(f.BlockHeaderSize()));
      check(f);
      std::cout << "Database object name: " << buf.name.data() << "\n"
                << "Database object OID:  " << buf.oid << "\n"
                << "Database object CID:  " << std::fixed
                << std::setprecision(3) << buf.cid << "\n";
    }
    std::cout << "Total blocks: " << f.TotalBlocks() << "\n";
    f.Close();
    check(f);
  }
  catch(const std::exception &e) {
    std::cout << "Database error: " << e.what() << "\n";
    return 1;
  }
  std::filesystem::remove(fname);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
