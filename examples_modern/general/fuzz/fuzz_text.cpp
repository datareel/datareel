// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: fuzz_text.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/fuzz/fuzz_text.cpp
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
 
Modern equivalent of the libFuzzer targets for the 6.x text code
(gxConfig, gxString, Base64). The code under test is the standard
library replacement for each: a key=value reader built on
std::getline() and std::string_view, string searches and edits on
std::string, number parsing with std::from_chars, and a Base64 round
trip. The input comes in as a std::string_view over the fuzzer's bytes.

Build as a libFuzzer target (clang):
  clang++ -std=c++17 -g -O1 -fsanitize=fuzzer,address,undefined \
          -DMODERN_LIBFUZZER fuzz_text.cpp -o fuzz_text
Without -DMODERN_LIBFUZZER it builds a main() that feeds the target
random inputs from std::mt19937 (C++11 <random>), so any compiler can
run a quick check.
*/
// ----------------------------------------------------------- // 
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>

static std::string_view trim(std::string_view s)
{
  auto b = s.find_first_not_of(" \t\r");
  if(b == std::string_view::npos) return {};
  return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

static void fuzz_cfg(std::string_view in)
{
  std::istringstream ss{std::string(in)};
  std::map<std::string, std::string, std::less<>> values;
  for(std::string line; std::getline(ss, line);) {
    std::string_view v = trim(line);
    if(v.empty() || v[0] == '#') continue;
    auto eq = v.find('=');
    if(eq == std::string_view::npos) continue;
    values[std::string(trim(v.substr(0, eq)))] = std::string(trim(v.substr(eq + 1)));
  }
  for(const auto &kv : values) {
    long long n = 0;
    (void)std::from_chars(kv.second.data(), kv.second.data() + kv.second.size(), n);
    double d = 0;
    (void)std::from_chars(kv.second.data(), kv.second.data() + kv.second.size(), d);
  }
}

static void fuzz_str(std::string_view in)
{
  if(in.empty()) return;
  std::size_t split = std::size_t(static_cast<unsigned char>(in[0])) % in.size();
  std::string s(in.substr(split));
  std::string_view pat = in.substr(0, split);
  for(auto pos = s.find(pat); pos != std::string::npos && !pat.empty();
      pos = s.find(pat, pos + 1)) {}
  (void)s.rfind(pat);
  std::string t = s;
  if(!pat.empty())
    for(std::size_t pos = 0; (pos = t.find(pat, pos)) != std::string::npos;
        pos += 3) t.replace(pos, pat.size(), "abc");
  if(!s.empty()) {
    std::size_t at = split % (s.size() + 1);
    s.insert(at, pat);
    s.erase(at, split);                    // Count past the end is clamped
  }
  unsigned long long u = 0;
  (void)std::from_chars(in.data(), in.data() + in.size(), u, 16);
}

static const char b64[] =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string b64_encode(std::string_view in)
{
  std::string out;
  std::uint32_t acc = 0;
  int bits = 0;
  for(unsigned char c : in) {
    acc = (acc << 8) | c;
    bits += 8;
    while(bits >= 6) { bits -= 6; out += b64[(acc >> bits) & 0x3f]; }
  }
  if(bits) out += b64[(acc << (6 - bits)) & 0x3f];
  while(out.size() % 4) out += '=';
  return out;
}

static std::optional<std::string> b64_decode(std::string_view in)
{
  if(in.size() % 4) return std::nullopt;
  std::string out;
  std::uint32_t acc = 0;
  int bits = 0;
  bool pad = false;
  for(std::size_t i = 0; i < in.size(); i++) {
    if(in[i] == '=') { if(i + 2 < in.size()) return std::nullopt; pad = true; continue; }
    if(pad) return std::nullopt;
    const char *p = std::char_traits<char>::find(b64, 64, in[i]);
    if(!p) return std::nullopt;
    acc = (acc << 6) | std::uint32_t(p - b64);
    bits += 6;
    if(bits >= 8) { bits -= 8; out += char((acc >> bits) & 0xff); }
  }
  return out;
}

static void fuzz_b64(std::string_view in)
{
  if(b64_decode(b64_encode(in)) != std::string(in)) std::abort(); // Round trip
  (void)b64_decode(in);                                           // Any input
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
  std::string_view in(reinterpret_cast<const char *>(data), size);
  fuzz_cfg(in);
  fuzz_str(in);
  fuzz_b64(in);
  return 0;
}

#if !defined(MODERN_LIBFUZZER)
int main(int argc, char **argv)
{
  int runs = argc > 1 ? std::atoi(argv[1]) : 20000;
  std::mt19937 gen(12345);                         // Repeatable inputs
  std::uniform_int_distribution<int> len(0, 256), byte(0, 255);
  std::string buf;
  for(int i = 0; i < runs; i++) {
    buf.resize(std::size_t(len(gen)));
    for(auto &c : buf) c = char(byte(gen));
    if(i % 3 == 0) buf = "Name = " + std::to_string(i) + "\n#c\nKey=0x" + buf;
    LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t *>(buf.data()),
                           buf.size());
  }
  std::cout << "fuzz_text: " << runs << " random inputs, no failures\n";
  return 0;
}
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
