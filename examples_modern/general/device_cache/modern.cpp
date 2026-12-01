// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/device_cache/testprog.cpp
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
 
Modern equivalent of the device cache test, which copies a file through
gxDeviceBucketCache buckets. The standard library buffers streams
itself, so a copy is std::filesystem::copy_file() (which can use the
operating system's fast copy), or, when the data has to pass through
the program, a read/write loop over a std::vector<char> buffer. Writing
"out << in.rdbuf()" copies a whole stream in one statement. Each method
is timed with std::chrono::steady_clock.

Usage: modern infile outfile (with no arguments the program makes a
1 MB test file).
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using clock_type = std::chrono::steady_clock;

long long ms_since(clock_type::time_point t)
{
  return std::chrono::duration_cast<std::chrono::microseconds>(
    clock_type::now() - t).count();
}

std::uintmax_t copy_with_buffer(const fs::path &in, const fs::path &out)
{
  std::ifstream src(in, std::ios::binary);
  std::ofstream dst(out, std::ios::binary | std::ios::trunc);
  std::vector<char> bucket(64 * 1024);  // One cache "bucket"
  std::uintmax_t bytes = 0;
  while(src.read(bucket.data(), std::streamsize(bucket.size())) || src.gcount()) {
    dst.write(bucket.data(), src.gcount());
    bytes += std::uintmax_t(src.gcount());
  }
  return bytes;
}

int main(int argc, char **argv)
{
  fs::path in = argc > 2 ? argv[1] : "devcache_test.in";
  fs::path out = argc > 2 ? argv[2] : "devcache_test.out";
  bool made = false;
  if(argc <= 2) {
    std::ofstream f(in, std::ios::binary);
    for(int i = 0; i < 1024 * 1024; i++) f.put(char('A' + i % 26));
    made = true;
  }
  if(!fs::exists(in)) { std::cout << "Cannot open " << in << "\n"; return 1; }

  auto t = clock_type::now();
  auto bytes = copy_with_buffer(in, out);
  std::cout << "Buffered copy: " << bytes << " bytes in " << ms_since(t)
            << " us\n";

  t = clock_type::now();
  {
    std::ifstream src(in, std::ios::binary);
    std::ofstream dst(out, std::ios::binary | std::ios::trunc);
    dst << src.rdbuf();
  }
  std::cout << "rdbuf() copy:  " << fs::file_size(out) << " bytes in "
            << ms_since(t) << " us\n";

  t = clock_type::now();
  fs::copy_file(in, out, fs::copy_options::overwrite_existing);
  std::cout << "copy_file():   " << fs::file_size(out) << " bytes in "
            << ms_since(t) << " us\n";

  bool same = fs::file_size(in) == fs::file_size(out);
  std::cout << (same ? "The copies match in size\n" : "Size mismatch\n");
  if(made) { fs::remove(in); fs::remove(out); }
  return same ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
