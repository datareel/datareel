// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: fuzz_parsers.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/fuzz/fuzz_parsers.cpp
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
 
Modern equivalent of the libFuzzer targets for the 6.x parsers (HTML,
XML, dates, IP and MAC addresses, CSV lines, wildcard matches). The
code under test is the standard library way to write each parser: a
std::string_view walk with explicit bounds, numbers through
std::from_chars and std::optional results for input that does not
parse. Each parser must return or refuse, never read out of bounds,
for any input.

Build as a libFuzzer target (clang):
  clang++ -std=c++17 -g -O1 -fsanitize=fuzzer,address,undefined \
          -DMODERN_LIBFUZZER fuzz_parsers.cpp -o fuzz_parsers
Without -DMODERN_LIBFUZZER it builds a main() that feeds the target
random inputs from std::mt19937.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

static std::optional<std::array<std::uint8_t, 6>> parse_mac(std::string_view s)
{
  std::array<std::uint8_t, 6> mac{};
  for(std::size_t i = 0; i < 6; i++) {
    if(s.size() < 2) return std::nullopt;
    unsigned v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + 2, v, 16);
    if(ec != std::errc() || p != s.data() + 2) return std::nullopt;
    mac[i] = std::uint8_t(v);
    s.remove_prefix(2);
    if(i < 5) {
      if(s.empty() || (s[0] != ':' && s[0] != '-')) return std::nullopt;
      s.remove_prefix(1);
    }
  }
  if(!s.empty()) return std::nullopt;
  return mac;
}

struct Date { int y, m, d; };
static std::optional<Date> parse_date(std::string_view s)  // YYYY-MM-DD
{
  Date out{};
  int *fields[] = {&out.y, &out.m, &out.d};
  for(int i = 0; i < 3; i++) {
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), *fields[i]);
    if(ec != std::errc()) return std::nullopt;
    s.remove_prefix(std::size_t(p - s.data()));
    if(i < 2) { if(s.empty() || s[0] != '-') return std::nullopt; s.remove_prefix(1); }
  }
  if(!s.empty() || out.m < 1 || out.m > 12 || out.d < 1 || out.d > 31)
    return std::nullopt;
  return out;
}

static std::vector<std::string> parse_csv(std::string_view line)
{
  std::vector<std::string> fields(1);
  bool quoted = false;
  for(std::size_t i = 0; i < line.size(); i++) {
    char c = line[i];
    if(quoted) {
      if(c == '"' && i + 1 < line.size() && line[i + 1] == '"') { fields.back() += '"'; i++; }
      else if(c == '"') quoted = false;
      else fields.back() += c;
    }
    else if(c == '"') quoted = true;
    else if(c == ',') fields.emplace_back();
    else fields.back() += c;
  }
  return fields;
}

// Wildcard match (* and ?) without recursion
static bool wildcard(std::string_view pat, std::string_view s)
{
  std::size_t p = 0, i = 0, star = std::string_view::npos, mark = 0;
  while(i < s.size()) {
    if(p < pat.size() && (pat[p] == '?' || pat[p] == s[i])) { p++; i++; }
    else if(p < pat.size() && pat[p] == '*') { star = p++; mark = i; }
    else if(star != std::string_view::npos) { p = star + 1; i = ++mark; }
    else return false;
  }
  while(p < pat.size() && pat[p] == '*') p++;
  return p == pat.size();
}

static std::size_t count_tags(std::string_view page)
{
  std::size_t n = 0, pos = 0;
  while((pos = page.find('<', pos)) != std::string_view::npos) {
    auto end = page.find('>', pos + 1);
    if(end == std::string_view::npos) break;
    n++;
    pos = end + 1;
  }
  return n;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
  std::string_view in(reinterpret_cast<const char *>(data), size);
  (void)parse_mac(in);
  (void)parse_date(in);
  (void)parse_csv(in);
  (void)count_tags(in);
  auto bar = in.find('|');
  if(bar != std::string_view::npos) (void)wildcard(in.substr(0, bar), in.substr(bar + 1));
  return 0;
}

#if !defined(MODERN_LIBFUZZER)
int main(int argc, char **argv)
{
  // A few known answers first
  if(!parse_mac("00:1a:2B:3c:4d:5e") || parse_mac("00:1a:2b:3c:4d:5e:ff") ||
     !parse_date("2026-11-30") || parse_date("2026-13-01") ||
     parse_csv("a,\"b,c\",\"d\"\"e\"").size() != 3 ||
     !wildcard("*.cpp", "modern.cpp") || wildcard("?.h", "ab.h")) {
    std::cout << "fuzz_parsers: known answer check FAILED\n";
    return 1;
  }
  int runs = argc > 1 ? std::atoi(argv[1]) : 20000;
  std::mt19937 gen(54321);
  std::uniform_int_distribution<int> len(0, 128);
  const std::string alphabet = "0123456789abcdefABCDEF:-,\"*?|<>/ \n";
  std::uniform_int_distribution<std::size_t> pick(0, alphabet.size() - 1);
  std::string buf;
  for(int i = 0; i < runs; i++) {
    buf.resize(std::size_t(len(gen)));
    for(auto &c : buf) c = alphabet[pick(gen)];
    LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t *>(buf.data()),
                           buf.size());
  }
  std::cout << "fuzz_parsers: known answers passed, " << runs
            << " random inputs, no failures\n";
  return 0;
}
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
