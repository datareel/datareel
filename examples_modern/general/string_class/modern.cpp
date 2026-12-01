// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/string_class/testprog.cpp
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
 
Modern equivalent of the gxString (UString) test program. std::string
and std::string_view (C++17) do what gxString did: construction,
concatenation, find, replace, insert, erase, substrings, compares and
number conversions. C++20 adds starts_with(), ends_with() and
std::format(). The gxString helpers that the standard does not have
(case insensitive find, trim, filter, upper and lower case) are a few
lines each with <algorithm>, shown below as small functions.

Unicode: gxString's wide (UStringw) half maps to std::wstring for the
platform's wide strings and std::u8string (C++20, char8_t) for UTF-8.
The standard library no longer converts between them (std::codecvt is
deprecated since C++17), so use the platform API (MultiByteToWideChar on
Windows, iconv on Linux) or keep UTF-8 in std::string everywhere.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

// ----- Helpers for gxString functions the standard does not have ----- //
std::string to_upper(std::string s)          // gxString::ToUpper()
{
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return std::toupper(c); });
  return s;
}

std::string to_lower(std::string s)          // gxString::ToLower()
{
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return s;
}

std::string_view trim(std::string_view s)    // TrimLeading/TrimTrailing
{
  const char *ws = " \t\r\n";
  auto b = s.find_first_not_of(ws);
  if(b == std::string_view::npos) return {};
  return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

std::size_t ifind(std::string_view s, std::string_view pat,
                  std::size_t pos = 0)       // gxString::IFind()
{
  auto it = std::search(s.begin() + std::min(pos, s.size()), s.end(),
                        pat.begin(), pat.end(), [](char a, char b) {
    return std::tolower(static_cast<unsigned char>(a)) ==
           std::tolower(static_cast<unsigned char>(b));
  });
  return it == s.end() && !pat.empty() ? std::string_view::npos
                                       : std::size_t(it - s.begin());
}

bool iequals(std::string_view a, std::string_view b) // StringICompare()
{
  return a.size() == b.size() && ifind(a, b) == 0;
}

std::string replace_all(std::string s, std::string_view from,
                        std::string_view to)          // ReplaceString()
{
  if(from.empty()) return s;
  for(std::size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos;
      pos += to.size())
    s.replace(pos, from.size(), to);
  return s;
}

std::vector<std::string_view> split(std::string_view s, char sep)
{
  std::vector<std::string_view> parts;     // The string parser test
  for(std::size_t start = 0;;) {
    auto end = s.find(sep, start);
    parts.push_back(s.substr(start, end - start));
    if(end == std::string_view::npos) return parts;
    start = end + 1;
  }
}

template <class T>
std::optional<T> to_number(std::string_view s) // Atoi(), Atol(), Atof()
{
  T value{};
  auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
  if(ec != std::errc() || ptr != s.data() + s.size()) return std::nullopt;
  return value;   // Overflow and junk are errors, not a silent 0
}

int main()
{
  std::cout << "Testing constructors, assignment, += and concatenation\n";
  std::string a("The quick brown fox");
  std::string b = a + " jumps over the lazy dog";
  a += " jumps";
  std::cout << a << "\n" << b << "\n";

  std::cout << "\nTesting find functions\n";
  std::cout << "find(\"fox\") = " << b.find("fox") << "\n";
  std::cout << "rfind(\"o\") = " << b.rfind('o') << " (FindLast)\n";
  std::cout << "ifind(\"QUICK\") = " << ifind(b, "QUICK") << "\n";
  std::cout << "find(\"cat\") == npos: "
            << (b.find("cat") == std::string::npos) << "\n";

  std::cout << "\nRepeated pattern finding\n";
  for(auto pos = b.find('o'); pos != std::string::npos;
      pos = b.find('o', pos + 1))
    std::cout << "'o' at " << pos << "\n";

  std::cout << "\nDelete, replace and insert\n";
  std::string s = b;
  s.erase(s.find("quick "), 6);                   // DeleteAt()
  std::cout << s << "\n";
  s.replace(s.find("fox"), 3, "cat");             // ReplaceAt()
  std::cout << s << "\n";
  s.insert(s.find("cat"), "black ");              // InsertAt()
  std::cout << s << "\n";
  std::cout << replace_all(s, "the", "THE") << "\n"; // ReplaceString()
  std::replace(s.begin(), s.end(), ' ', '_');     // ReplaceChar()
  std::cout << s << "\n";

  std::cout << "\nSubstrings (Left, Mid, Right)\n";
  std::string_view v = b;                          // No copy
  std::cout << v.substr(0, 9) << "|" << v.substr(10, 5) << "|"
            << v.substr(v.size() - 3) << "\n";
  // DeleteBefore/DeleteAfter: keep what follows or precedes a pattern
  std::cout << v.substr(v.find("over")) << "\n";
  std::cout << v.substr(0, v.find("over")) << "\n";

  std::cout << "\nTrim, case and filters\n";
  std::cout << "[" << trim("   padded text \t ") << "]\n";
  std::cout << to_upper("Mixed Case") << " " << to_lower("Mixed Case") << "\n";
  std::string digits = "a1b2c3";
  digits.erase(std::remove_if(digits.begin(), digits.end(),
                              [](unsigned char c) { return std::isalpha(c); }),
               digits.end());                     // FilterString()
  std::cout << digits << "\n";

  std::cout << "\nComparisons\n";
  std::cout << "compare: " << (std::string("abc") < "abd") << " "
            << "iequals: " << iequals("DataReel", "DATAREEL") << "\n";
  std::cout << "starts_with/ends_with (C++20): " << b.starts_with("The")
            << " " << b.ends_with("dog") << "\n";

  std::cout << "\nNumber conversions\n";
  std::cout << "to_number<int>(\"12345\") = " << to_number<int>("12345").value()
            << "\n";
  std::cout << "to_number<int>(\"99999999999\") has value: "
            << to_number<int>("99999999999").has_value() << " (overflow)\n";
  std::cout << "to_number<long long>(\"-9000000000\") = "
            << to_number<long long>("-9000000000").value() << "\n";
  std::cout << "std::stod(\"3.25\") = " << std::stod("3.25") << "\n";
  std::cout << "std::to_string(42) = " << std::to_string(42) << "\n";

  std::cout << "\nFormatting (SetWidth, SetFill, Precision)\n";
  std::cout << std::format("[{:*>10}] [{:<8}] [{:.3f}] [{:#x}] [{:o}]\n",
                           42, "left", 3.14159, 255, 8);

  std::cout << "\nString parser\n";
  for(auto field : split("one,two,,four", ','))
    std::cout << "[" << field << "]";
  std::cout << "\n";

  std::cout << "\nUnicode strings\n";
  std::wstring w = L"Wide string";
  std::u8string u8 = u8"UTF-8 string: café";
  std::cout << "wstring length " << w.size() << ", u8string bytes "
            << u8.size() << "\n";
  std::string as_bytes(u8.begin(), u8.end());      // char8_t -> char
  std::cout << as_bytes << "\n";

  std::cout << "\nEmpty (null) strings are safe\n";
  std::string empty;
  std::cout << "empty.size() = " << empty.size() << ", c_str()[0] = "
            << int(empty.c_str()[0]) << "\n";
  try {
    std::cout << empty.at(5);                      // Bounds checked
  }
  catch(const std::out_of_range &) {
    std::cout << "at(5) on an empty string throws std::out_of_range\n";
  }
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
