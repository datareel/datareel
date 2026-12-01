// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/disk_file_class/testprog.cpp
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
 
Modern equivalent of the DiskFileB test program. std::fstream reads and
writes files, text and binary: open/create (df_Open, df_Create), read,
write, seekg/seekp and tellg (df_Seek, df_Tell), flush, close. The file
system calls of DiskFileB (df_Exists, df_IsFile, df_IsDirectory,
df_FileSize, df_copy, df_rename, df_remove, df_mkdir, df_rmdir,
df_chdir, df_pwd) are std::filesystem functions. std::setw, setfill and
setprecision replace df_SetWidth, df_SetFill and df_Precision.
*/
// ----------------------------------------------------------- // 
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

struct Record {                // A fixed size binary record
  std::int32_t id;
  double value;
  char name[16];
};

int main()
{
  const fs::path fname = "testfile.dat";
  const fs::path tname = "testfile.txt";

  std::cout << "Writing 10 binary records to " << fname << "\n";
  {
    std::ofstream out(fname, std::ios::binary | std::ios::trunc); // df_Create
    if(!out) { std::cout << "Cannot create " << fname << "\n"; return 1; }
    for(std::int32_t i = 0; i < 10; i++) {
      Record r{i, i * 1.5, {}};
      std::snprintf(r.name, sizeof(r.name), "record %d", int(i));
      out.write(reinterpret_cast<const char *>(&r), sizeof r); // df_Write
    }
  } // ~ofstream() flushes and closes

  std::cout << "File size: " << fs::file_size(fname) << " bytes\n";

  std::cout << "Reading record 7 with seekg (df_Seek)\n";
  std::fstream io(fname, std::ios::in | std::ios::out | std::ios::binary);
  io.seekg(7 * std::streamoff(sizeof(Record)));
  Record r{};
  if(io.read(reinterpret_cast<char *>(&r), sizeof r))
    std::cout << "id " << r.id << ", value " << r.value << ", name "
              << r.name << ", tellg " << io.tellg() << "\n";

  std::cout << "Changing record 7 in place (df_READWRITE)\n";
  r.value = 99.5;
  io.seekp(7 * std::streamoff(sizeof(Record)));
  io.write(reinterpret_cast<const char *>(&r), sizeof r);
  io.flush();
  io.seekg(7 * std::streamoff(sizeof(Record)));
  io.read(reinterpret_cast<char *>(&r), sizeof r);
  std::cout << "value is now " << r.value << "\n";
  std::cout << "Reading past the end sets eof: ";
  io.seekg(0, std::ios::end);
  io.read(reinterpret_cast<char *>(&r), sizeof r);
  std::cout << io.eof() << ", read " << io.gcount() << " bytes\n";
  io.close();

  std::cout << "\nText output with width, fill and precision\n";
  {
    std::ofstream txt(tname);
    txt << std::setw(10) << std::setfill('*') << 42 << "\n"
        << std::setprecision(10) << 3.14159265358979 << "\n"
        << std::fixed << std::setprecision(2) << 1e300 << "\n";
  }
  std::ifstream txt(tname);
  for(std::string line; std::getline(txt, line);) // df_GetLine()
    std::cout << line.substr(0, 40) << (line.size() > 40 ? "..." : "") << "\n";
  txt.close();

  std::cout << "\nFile system functions\n";
  std::cout << "exists: " << fs::exists(fname)
            << ", regular file: " << fs::is_regular_file(fname)
            << ", directory: " << fs::is_directory(fname) << "\n";
  fs::copy_file(fname, "testfile.copy", fs::copy_options::overwrite_existing);
  fs::rename("testfile.copy", "testfile.renamed");
  std::cout << "copied and renamed: " << fs::exists("testfile.renamed") << "\n";
  fs::create_directory("testdir");
  std::cout << "mkdir: " << fs::is_directory("testdir") << "\n";
  std::cout << "pwd: " << fs::current_path().string() << "\n";
  fs::remove("testdir");
  fs::remove("testfile.renamed");
  fs::remove(fname);
  fs::remove(tname);
  std::cout << "removed: " << !fs::exists(fname) << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
