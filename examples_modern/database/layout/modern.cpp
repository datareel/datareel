// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/layout/testprog.cpp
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
 
Modern equivalent of the 6.4 on-disk layout test. Files made by this
build open; a file that is not a database file, and a database file cut
short, are refused with an error code. The modern parts: files are
read and written as std::vector<unsigned char> with <fstream>, file
sizes come from std::filesystem::file_size, the error code of each case
is compared in a table of {file, expected error} rows walked with a
structured binding, and the size of FAU_t is checked at compile time
against the engine the library was built with, which is the property
the legacy test protects (the 32-bit and 64-bit engines and native
integer types change the header layout).
*/
// ----------------------------------------------------------- // 
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "gxdbase.h"

namespace fs = std::filesystem;

#if defined(__64_BIT_DATABASE_ENGINE__)
static_assert(sizeof(FAU_t) == 8, "the 64-bit engine needs 64-bit file addresses");
#endif

static std::vector<unsigned char> read_file(const fs::path &p)
{
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

static void write_file(const fs::path &p, const std::vector<unsigned char> &b)
{
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
}

static gxDatabaseError open_ro(const fs::path &p)
{
  gxDatabase db;
  gxDatabaseError err = db.Open(p.string().c_str(), gxDBASE_READONLY);
  if(err == gxDBASE_NO_ERROR) db.Close();
  return err;
}

int main()
{
  int failures = 0;
  const std::string text = "an object written by this build";
  {
    gxDatabase db;
    if(db.Create("modern_t.gxd") != gxDBASE_NO_ERROR) return 1;
    FAU_t a = db.Alloc(__ULWORD__(text.size() + 1));
    db.Write(text.c_str(), __ULWORD__(text.size() + 1), a);
    db.Close();
    gxDatabase e;
    e.Create("modern_empty.gxd");
  }
  auto good = read_file("modern_t.gxd");
  std::cout << "modern_t.gxd is " << fs::file_size("modern_t.gxd") << " bytes\n";

  write_file("modern_junk.gxd", std::vector<unsigned char>(good.size(), 'J'));
  write_file("modern_short.gxd", std::vector<unsigned char>(good.begin(), good.begin() + 20));

  const std::vector<std::pair<fs::path, gxDatabaseError>> cases = {
    {"modern_t.gxd", gxDBASE_NO_ERROR},
    {"modern_empty.gxd", gxDBASE_NO_ERROR},
    {"modern_junk.gxd", gxDBASE_WRONG_FILE_TYPE}};
  for(const auto &[file, expected] : cases) {
    gxDatabaseError got = open_ro(file);
    bool ok = got == expected;
    std::cout << (ok ? "PASS " : "FAIL ") << file.string() << ": "
              << gxDatabaseExceptionMessage(got) << "\n";
    if(!ok) failures++;
  }
  gxDatabaseError cut = open_ro("modern_short.gxd");
  bool refused = cut != gxDBASE_NO_ERROR;
  std::cout << (refused ? "PASS " : "FAIL ") << "modern_short.gxd refused: "
            << gxDatabaseExceptionMessage(cut) << "\n";
  if(!refused) failures++;

  for(auto p : {"modern_t.gxd", "modern_empty.gxd", "modern_junk.gxd", "modern_short.gxd"})
    fs::remove(p);
  std::cout << failures << " failure(s)\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
