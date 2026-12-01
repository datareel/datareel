// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/memory_buffer/testprog.cpp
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
 
Modern equivalent of the MemoryBuffer test program. A growable block
of bytes is std::vector<unsigned char> (or std::vector<std::byte>):
copy, assign, append, insert, erase, resize, fill and search come from
the container and <algorithm>. std::search() finds a byte pattern
anywhere, including bytes of zero. C++20 std::span gives a view of part
of a buffer without a copy, and of any contiguous bytes (an array, a
vector, a string) through one function signature.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

using Buffer = std::vector<unsigned char>;

Buffer make(std::string_view s) { return Buffer(s.begin(), s.end()); }

void print(const char *label, std::span<const unsigned char> bytes)
{
  std::cout << label;
  std::cout.write(reinterpret_cast<const char *>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
  std::cout << "\n";
}

// MemoryBuffer::Find(): the offset of a pattern, or npos
std::size_t find(std::span<const unsigned char> buf, std::string_view pat,
                 std::size_t from = 0)
{
  if(from > buf.size()) return std::string_view::npos;
  auto it = std::search(buf.begin() + from, buf.end(), pat.begin(),
                        pat.end());
  return it == buf.end() ? std::string_view::npos : std::size_t(it - buf.begin());
}

int main()
{
  Buffer a = make("The quick brown fox jumps over the lazy dog");
  Buffer c = make("This is a test...");
  Buffer b;
  print("a: ", a);

  b = a; print("b = a: ", b);             // Copy assignment
  b = c; print("b = c: ", b);
  Buffer aa(a);                           // Copy constructor
  print("aa(a): ", aa);

  Buffer sbuf = a;                        // operator+=
  Buffer nums = make(" 0123456789");
  sbuf.insert(sbuf.end(), nums.begin(), nums.end());
  print("a += nums: ", sbuf);

  Buffer m1 = make("DOG ");               // Load() and Cat()
  for(auto s : {"CAT ", "MOUSE"}) {
    std::string_view v(s);
    m1.insert(m1.end(), v.begin(), v.end());
  }
  print("m1: ", m1);
  std::cout << "find(CAT) = " << find(m1, "CAT ") << "\n";

  std::cout << "Every \"is\" in c:";
  for(auto pos = find(c, "is"); pos != std::string_view::npos;
      pos = find(c, "is", pos + 1))
    std::cout << " " << pos;
  std::cout << "\n";

  Buffer x1 = a;                          // DeleteAt()
  auto at = find(x1, "fox");
  x1.erase(x1.begin() + at, x1.begin() + at + 3);
  print("delete fox: ", x1);

  Buffer x2 = a;                          // ReplaceAt() (same length)
  at = find(x2, "fox");
  std::string_view cat = "cat";
  std::copy(cat.begin(), cat.end(), x2.begin() + at);
  print("replace fox: ", x2);

  Buffer x4 = a;                          // InsertAt()
  std::string_view yellow = "and yellow ";
  at = find(x4, "fox");
  x4.insert(x4.begin() + at, yellow.begin(), yellow.end());
  print("insert: ", x4);

  Buffer rs = a;                          // resize(), shrink_to_fit()
  rs.resize(24);
  rs.shrink_to_fit();                     // FreeBytes()
  print("resize(24): ", rs);

  std::span<const unsigned char> view(a); // A view, no copy (C++20)
  print("span subspan(4, 5): ", view.subspan(4, 5));

  Buffer fill_buf(25);                    // MemSet()
  std::fill(fill_buf.begin(), fill_buf.end(), '*');
  print("fill: ", fill_buf);
  std::fill_n(fill_buf.begin() + 10, 5, '?');
  print("fill_n: ", fill_buf);
  fill_buf.front() = fill_buf.back() = '!';
  print("ends: ", fill_buf);

  std::vector<std::byte> raw(4, std::byte{0x80}); // Bytes, not characters
  std::cout << "std::byte buffer of " << raw.size() << " bytes, first = 0x"
            << std::hex << std::to_integer<int>(raw[0]) << std::dec << "\n";

  c.clear(); c.shrink_to_fit();           // Destroy()
  std::cout << "after clear(): size " << c.size() << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
