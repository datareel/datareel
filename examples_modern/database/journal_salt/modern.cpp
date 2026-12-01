// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_database/journal_salt/testprog.cpp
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
 
Modern equivalent of the journal salt test: 20 processes forked from
one parent each start a journal, and every journal header must get a
different salt (a salt copied into every child would let one process's
journal records pass as another's). The modern parts are a std::array
read of the header through std::ifstream, the salt assembled from
little-endian bytes in a loop, std::set to count distinct values,
std::filesystem::path for the names and an RAII cleanup of the files.
fork() stays: the test is about processes.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

#include "gxdbase.h"
#include "gxdjrnl.h"

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
  const fs::path dir = argc > 1 ? argv[1] : ".";
  const int N = 20;
  auto db_name = [&](int i) { return dir / ("modern_d" + std::to_string(i) + ".gxd"); };
  auto jn_name = [&](int i) { return dir / ("modern_j" + std::to_string(i) + ".jnl"); };

  auto *j = new gxdJournal;                  // Same address in every child
  for(int i = 0; i < N; i++) {
    if(fork() == 0) {
      gxDatabase f;
      if(j->Open(jn_name(i).string().c_str()) != gxDBASE_NO_ERROR ||
         f.Create(db_name(i).string().c_str()) != gxDBASE_NO_ERROR ||
         j->Attach(&f) != gxDBASE_NO_ERROR) _exit(2);
      j->Begin(); f.Alloc(16); j->Commit(0);  // Writes the journal header
      _exit(0);                               // No Close(): keep the header
    }
  }
  int bad = 0;
  for(int i = 0; i < N; i++) {
    int st = 0;
    wait(&st);
    if(!WIFEXITED(st) || WEXITSTATUS(st) != 0) bad++;
  }

  std::set<std::uint32_t> salts;
  for(int i = 0; i < N; i++) {
    std::array<unsigned char, 16> h{};
    std::ifstream in(jn_name(i), std::ios::binary);
    if(!in.read(reinterpret_cast<char *>(h.data()), h.size())) { bad++; continue; }
    std::uint32_t s = 0;
    for(int b = 3; b >= 0; b--) s = (s << 8) | h[std::size_t(12 + b)]; // Little endian
    salts.insert(s);
  }
  for(int i = 0; i < N; i++) { fs::remove(db_name(i)); fs::remove(jn_name(i)); }
  delete j;

  bool ok = salts.size() == std::size_t(N) && !bad;
  std::cout << N << " children, " << salts.size() << " distinct salts, " << bad
            << " errors\n" << (ok ? "PASS" : "FAIL") << " journal salts\n";
  return ok ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
