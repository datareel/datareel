// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/defrag/testprog.cpp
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
 
Modern equivalent of the defrag test: allocate objects of growing size,
delete them, undelete every other one, and allocate again with the best
fit and the first fit methods, showing how deleted blocks are reused.
The addresses go in a std::vector (not a fixed array), the method is a
loop over a std::array of {method, name} pairs with a C++17 structured
binding, the statistics come back as a struct, and std::filesystem
removes the file between the runs.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gxdbase.h"

struct Stats { FAU_t total, deleted, removed, eof; };

Stats stats(gxDatabase &f)
{
  FAU_t d = 0, r = 0;
  f.DeletedBlocks(&d, &r);
  return {f.TotalBlocks(), d, r, FAU_t(f.GetEOF())};
}

void print(std::string_view what, const Stats &s)
{
  std::cout << "  " << what << ": blocks " << s.total << ", deleted "
            << s.deleted << ", removed " << s.removed << ", file size "
            << s.eof << "\n";
}

int main()
{
  const std::array<std::pair<gxDatabaseReclaimMethod, std::string_view>, 2>
    methods = {{{gxDBASE_RECLAIM_BESTFIT, "best fit"},
                {gxDBASE_RECLAIM_FIRSTFIT, "first fit"}}};
  const std::filesystem::path fname = "modern_defrag.gxd";
  const int NumObjects = 100;
  bool ok = true;

  for(const auto &[method, name] : methods) {
    std::filesystem::remove(fname);
    gxDatabase f;
    if(f.Create(fname.string().c_str()) != gxDBASE_NO_ERROR) return 1;
    std::cout << "Reclaim method: " << name << "\n";

    std::vector<FAU_t> addrs;
    for(int i = 0; i < NumObjects; i++) {
      std::string data(std::size_t(i) + 1, 'X');   // Objects of 1..100 bytes
      FAU_t a = f.Alloc(__ULWORD__(data.size()), method);
      f.Write(data.data(), __ULWORD__(data.size()), a);
      addrs.push_back(a);
    }
    print("allocated", stats(f));

    for(FAU_t a : addrs) f.Delete(a);
    print("deleted all", stats(f));

    for(std::size_t i = 0; i < addrs.size(); i += 2) f.UnDelete(addrs[i]);
    print("undeleted every other one", stats(f));

    FAU_t eof = FAU_t(f.GetEOF());
    for(int i = 0; i < NumObjects / 2; i++) {
      std::string data(std::size_t(i % 50) + 1, 'Y');
      FAU_t a = f.Alloc(__ULWORD__(data.size()), method);
      f.Write(data.data(), __ULWORD__(data.size()), a);
    }
    Stats s = stats(f);
    print("allocated 50 more", s);
    std::cout << "  file grew by " << s.eof - eof << " bytes\n";
    ok = ok && f.GetDatabaseError() == gxDBASE_NO_ERROR;
  }
  std::filesystem::remove(fname);
  return ok ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
