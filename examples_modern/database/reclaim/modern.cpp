// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/reclaim/testprog.cpp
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
 
Modern equivalent of the reclaim test (best fit and first fit reuse of
freed blocks). The legacy program already uses std::string; this one
also uses C++17: a structured binding over a std::array of the two
methods, std::filesystem::path for the file names, a struct returned
from a function instead of two out-parameters, and std::string(n, c)
buffers checked with ==.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#include "gxdbase.h"

namespace fs = std::filesystem;
static int pass = 0, fail = 0;

static void check(bool ok, const std::string &what)
{
  std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
  (ok ? pass : fail)++;
}

struct FreeBlocks { FAU_t deleted = 0, removed = 0; FAU_t total() const { return deleted + removed; } };

static FreeBlocks free_blocks(gxDatabase &f)
{
  FreeBlocks fb;
  f.DeletedBlocks(&fb.deleted, &fb.removed);
  return fb;
}

static FAU_t put(gxDatabase &f, std::size_t n, gxDatabaseReclaimMethod m)
{
  const std::string b(n, 'x');
  FAU_t a = f.Alloc(__ULWORD__(n), m);
  if(a) f.Write(b.data(), __ULWORD__(n), a);
  return a;
}

int main(int argc, char **argv)
{
  const fs::path dir = argc > 1 ? argv[1] : ".";
  const std::array<std::pair<gxDatabaseReclaimMethod, std::string_view>, 2> methods{{
    {gxDBASE_RECLAIM_BESTFIT, "best fit"}, {gxDBASE_RECLAIM_FIRSTFIT, "first fit"}}};

  for(const auto &[m, label] : methods) {
    const std::string name(label);
    const fs::path fn = dir / ("modern_reclaim_" + std::string(label.substr(0, label.find(' '))) + ".gxd");
    gxDatabase f;
    if(f.Create(fn.string().c_str()) != gxDBASE_NO_ERROR) { check(false, name + ": create"); continue; }
    // 4000, 1000 and 2000 byte blocks with small separators between them
    FAU_t big = put(f, 4000, m);       put(f, 10, m);
    FAU_t small_blk = put(f, 1000, m); put(f, 10, m);
    FAU_t mid = put(f, 2000, m);       put(f, 10, m);
    const FAU_t eof = FAU_t(f.GetEOF());
    for(FAU_t a : {big, small_blk, mid}) f.Delete(a);
    const FreeBlocks before = free_blocks(f);

    FAU_t a = put(f, 700, m);
    check(a != 0 && FAU_t(f.GetEOF()) == eof, name + ": a 700 byte object reuses a freed block");
    if(m == gxDBASE_RECLAIM_BESTFIT)
      check(a == small_blk, name + ": it took the smallest block that fits");
    const FreeBlocks after = free_blocks(f);
    check(after.total() >= 1 && after.total() <= before.total(),
          name + ": free blocks " + std::to_string(before.total()) + " -> " +
          std::to_string(after.total()));
    put(f, 100, m); put(f, 100, m);
    check(FAU_t(f.GetEOF()) == eof, name + ": two more 100 byte objects fit in freed space");
    std::string back(700, '\0');
    check(f.Read(back.data(), 700, a) == gxDBASE_NO_ERROR && back == std::string(700, 'x'),
          name + ": the reused block reads back");    // C++17: non-const data()
    f.Close();
    fs::remove(fn);
  }
  std::cout << pass << " passed, " << fail << " failed\n";
  return fail ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
