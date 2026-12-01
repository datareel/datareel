// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: fuzz_db.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/fuzz/fuzz_db.cpp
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
 
Modern equivalent of the libFuzzer targets for the object database
(the .gxd data file target; the legacy file also has .btx and journal
targets built the same way). The input bytes come in as a C++20
std::span<const std::uint8_t>, are written to a file with <fstream>,
and the file is opened and walked like a damaged file: every object is
read into a std::vector sized from ObjectLength() and capped, checksums
are read, and the walk is bounded. Each run must end with an error
code or good data.

Build as a libFuzzer target (clang, with the 6.4.3 library):
  clang++ -std=c++20 -fsanitize=fuzzer,address,undefined \
          -DMODERN_LIBFUZZER fuzz_db.cpp ... -ldatareel
Without -DMODERN_LIBFUZZER it builds a main() that makes a good
database file and then feeds the target copies of it with random bytes
changed (std::mt19937), so it runs as an ordinary test.
*/
// ----------------------------------------------------------- // 
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "gxdbase.h"

static const char *const fuzz_file = "modern_fz.gxd";

static void walk_gxd(bool cache)
{
  gxDatabase db;
  if(db.Open(fuzz_file, gxDBASE_READONLY) != gxDBASE_NO_ERROR) return;
  if(cache) db.EnablePageCache(64 * 1024);
  std::vector<unsigned char> buf;
  int n = 0;
  for(FAU_t a = db.FindFirstObject(); a && n < 2000; a = db.FindNextObject(a), n++) {
    __ULWORD__ len = db.ObjectLength(a);
    if(len > 0 && len <= 4096) {               // Never trust a length
      buf.resize(len);
      db.Read(buf.data(), len, a);
    }
    db.ReadObjectChecksum(a);
  }
  db.TotalBlocks();
}

static void fuzz_gxd(std::span<const std::uint8_t> in)
{
  {
    std::ofstream out(fuzz_file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(in.data()), std::streamsize(in.size()));
  }
  walk_gxd(false);
  walk_gxd(true);
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
  fuzz_gxd({data, size});
  return 0;
}

#if !defined(MODERN_LIBFUZZER)
int main(int argc, char **argv)
{
  {
    gxDatabase db;                             // A good seed file
    db.Create(fuzz_file, FAU_t(0), 'C');
    for(int i = 0; i < 50; i++) {
      std::string rec(32 + i, char('a' + i % 26));
      FAU_t a = db.Alloc(__ULWORD__(rec.size()));
      db.Write(rec.data(), __ULWORD__(rec.size()), a);
      db.WriteObjectChecksum(a);
    }
  }
  std::vector<std::uint8_t> seed;
  {
    std::ifstream in(fuzz_file, std::ios::binary);
    seed.assign(std::istreambuf_iterator<char>(in), {});
  }
  int runs = argc > 1 ? std::atoi(argv[1]) : 300;
  std::mt19937 gen(2026);
  std::uniform_int_distribution<std::size_t> pos(0, seed.size() - 1);
  std::uniform_int_distribution<int> byte(0, 255), count(1, 8);
  for(int r = 0; r < runs; r++) {
    std::vector<std::uint8_t> input = seed;
    for(int c = count(gen); c > 0; c--) input[pos(gen)] = std::uint8_t(byte(gen));
    if(r % 10 == 0) input.resize(pos(gen));   // Cut short too
    LLVMFuzzerTestOneInput(input.data(), input.size());
  }
  std::filesystem::remove(fuzz_file);
  std::cout << "fuzz_db: " << runs << " damaged copies opened and walked\n";
  return 0;
}
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
