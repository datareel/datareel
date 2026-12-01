// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/file_utils/testprog.cpp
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
 
Modern equivalent of the file utilities test. C++17 <filesystem>
replaces the futils_* functions: directory_iterator for
opendir/readdir/rewinddir/closedir, create_directory, exists,
is_directory, current_path for getcwd and chdir, remove for rmdir, and
path::root_name() for the drive letter on Windows. Errors are reported
through std::error_code (or std::filesystem_error exceptions), and a
path holds the right character type on each platform.
*/
// ----------------------------------------------------------- // 
#include <filesystem>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

void list_directory(const fs::path &dir)
{
  std::error_code ec;
  for(const auto &entry : fs::directory_iterator(dir, ec))
    std::cout << entry.path().filename().string()
              << (entry.is_directory() ? "/" : "") << "\n";
  if(ec) std::cout << "Cannot open " << dir << ": " << ec.message() << "\n";
}

void directory_function_test()
{
  std::cout << "Testing general purpose directory functions\n";
  const fs::path dirname = "testdir";
  std::error_code ec;

  std::cout << "Creating " << dirname << " directory\n";
  if(!fs::create_directory(dirname, ec) && ec) {
    std::cout << "Error creating the directory: " << ec.message() << "\n";
    return;
  }
  if(fs::exists(dirname) && fs::is_directory(dirname))
    std::cout << "The " << dirname << " directory was created\n";

  const fs::path start = fs::current_path();
  fs::current_path(dirname, ec);                      // chdir
  if(ec) { std::cout << "Error changing directory\n"; return; }
  fs::path pwd = fs::current_path();                  // getcwd
  std::cout << "Present working directory: " << pwd.string() << "\n";
  if(pwd.has_root_name())                             // Drive letter
    std::cout << "Root name (drive) = " << pwd.root_name().string() << "\n";

  fs::current_path(start);                            // chdir ..
  std::cout << "Present working directory: " << fs::current_path().string()
            << "\n";

  std::cout << "Removing " << dirname << " directory\n";
  if(!fs::remove(dirname, ec))                        // rmdir
    std::cout << "Error removing directory: " << ec.message() << "\n";
}

int main(int argc, char *argv[])
{
  fs::path directory = argc > 1 ? fs::path(argv[1]) : fs::current_path();
  std::cout << "Listing " << directory.string() << "\n\n";
  list_directory(directory);
  std::cout << "\nListing it again (no rewinddir: a new iterator)\n\n";
  list_directory(directory);
  std::cout << "\n";
  directory_function_test();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
