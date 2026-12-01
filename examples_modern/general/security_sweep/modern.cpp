// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/security_sweep/testprog.cpp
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
 
Modern equivalent of the 6.3 security sweep checks. The legacy program
checks that DataReel's own string, buffer, Base64, number and file code
stays in bounds. With the standard library most of those bugs cannot be
written: containers know their size, at() and substr() check their
arguments, and std::from_chars/std::to_chars report errors instead of
writing past a buffer. This program checks those properties, and the
one place where the standard behaves differently from gxString (rfind
of an empty pattern), so code moved from one to the other stays right.

  config    Whole-name match of a setting; values with line breaks refused.
  logfile   A new file made owner-only with std::filesystem::permissions.
  base64    RFC 4648 encode/decode, bytes of 0x80 and more, bad input.
  findlast  rfind("") returns size(), not -1 (gxString::FindLast()).
  buffers   vector::at() and string::substr() throw past the end; a
            count past the end is clamped by substr() and erase().
  numbers   from_chars: overflow, junk and a minus sign for unsigned are
            errors; to_chars reports a buffer that is too small.
  dfile     A read at the end of a file reads 0 bytes and sets eof.
  parsers   IPv4 strings with extra groups or big numbers are refused.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
static int failures = 0;

static void check(bool ok, const char *what)
{
  std::cout << (ok ? "PASS: " : "FAIL: ") << what << "\n";
  if(!ok) failures++;
}

// ---- base64 (RFC 4648) ------------------------------------------ //
static const char b64[] =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(std::string_view in)
{
  std::string out;
  std::uint32_t acc = 0;
  int bits = 0;
  for(unsigned char c : in) {        // unsigned: bytes >= 0x80 are safe
    acc = (acc << 8) | c;
    bits += 8;
    while(bits >= 6) { bits -= 6; out += b64[(acc >> bits) & 0x3f]; }
  }
  if(bits) out += b64[(acc << (6 - bits)) & 0x3f];
  while(out.size() % 4) out += '=';
  return out;
}

std::optional<std::string> base64_decode(std::string_view in)
{
  if(in.size() % 4) return std::nullopt;
  std::string out;
  std::uint32_t acc = 0;
  int bits = 0;
  std::size_t pad = 0;
  for(std::size_t i = 0; i < in.size(); i++) {
    char c = in[i];
    if(c == '=') { if(i + 2 < in.size()) return std::nullopt; pad++; continue; }
    if(pad) return std::nullopt;
    const char *p = std::char_traits<char>::find(b64, 64, c);
    if(!p) return std::nullopt;      // Not a base64 character
    acc = (acc << 6) | std::uint32_t(p - b64);
    bits += 6;
    if(bits >= 8) { bits -= 8; out += char((acc >> bits) & 0xff); }
  }
  return out;
}

// ---- config whole-name match ------------------------------------ //
bool set_value(std::vector<std::string> &lines, std::string_view name,
               std::string_view value)
{
  if(value.find_first_of("\r\n") != std::string_view::npos) return false;
  for(auto &line : lines) {
    auto eq = line.find('=');
    if(line.empty() || line[0] == '#' || eq == std::string::npos) continue;
    if(std::string_view(line).substr(0, eq) == name) {
      line = std::string(name) + "=" + std::string(value);
      return true;
    }
  }
  return false;
}

// ---- IPv4 parser ------------------------------------------------- //
std::optional<std::array<std::uint8_t, 4>> parse_ipv4(std::string_view s)
{
  std::array<std::uint8_t, 4> ip{};
  for(std::size_t i = 0; i < 4; i++) {
    unsigned v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if(ec != std::errc() || v > 255 || p == s.data()) return std::nullopt;
    ip[i] = std::uint8_t(v);
    s.remove_prefix(std::size_t(p - s.data()));
    if(i < 3) {
      if(s.empty() || s[0] != '.') return std::nullopt;
      s.remove_prefix(1);
    }
  }
  if(!s.empty()) return std::nullopt;  // Extra groups or text
  return ip;
}

int main()
{
  // config
  std::vector<std::string> cfg = {"# Name=commented", "LongName=1", "Name=2"};
  check(set_value(cfg, "Name", "3") && cfg[1] == "LongName=1" &&
        cfg[2] == "Name=3", "config: only the whole name is changed");
  check(!set_value(cfg, "Name", "a\nInjected=1"), "config: line break refused");

  // logfile
  {
    const fs::path f = "modern_sweep.log";
    std::ofstream(f) << "log\n";
    fs::permissions(f, fs::perms::owner_read | fs::perms::owner_write,
                    fs::perm_options::replace);
    auto p = fs::status(f).permissions();
#if defined(_WIN32)
    check(true, "logfile: permissions (POSIX bits not used on Windows)");
#else
    check((p & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none,
          "logfile: owner-only");
#endif
    fs::remove(f);
  }

  // base64
  check(base64_encode("foobar") == "Zm9vYmFy" && base64_encode("fo") == "Zm8=",
        "base64: RFC 4648 test vectors");
  std::string high("\x80\xff\xfe\x81", 4);
  check(base64_decode(base64_encode(high)) == high, "base64: bytes >= 0x80");
  check(!base64_decode("Zm9v!mFy") && !base64_decode("Zm9") &&
        !base64_decode("Z=9v"), "base64: bad input refused");

  // findlast
  std::string s = "abcabc";
  check(s.rfind("bc") == 4, "findlast: rfind finds the last match");
  check(s.rfind("") == s.size(),
        "findlast: rfind(\"\") is size() (gxString::FindLast gives -1)");

  // buffers
  std::vector<unsigned char> v(4);
  bool threw = false;
  try { v.at(4) = 1; } catch(const std::out_of_range &) { threw = true; }
  check(threw, "buffers: vector::at() past the end throws");
  threw = false;
  try { (void)s.substr(7); } catch(const std::out_of_range &) { threw = true; }
  check(threw, "buffers: substr() with a start past the end throws");
  check(s.substr(2, std::string::npos - 1) == "cabc",
        "buffers: substr() count past the end is clamped");
  std::string e = s;
  e.erase(1, std::size_t(-1));
  check(e == "a", "buffers: erase() count that would wrap is clamped");
  std::vector<unsigned char> empty, copy(empty);
  check(copy.empty(), "buffers: copy of an empty buffer");

  // numbers
  int iv = 0;
  std::string_view big = "99999999999";
  check(std::from_chars(big.data(), big.data() + big.size(), iv).ec ==
        std::errc::result_out_of_range, "numbers: int overflow reported");
  std::uint64_t u = 0;
  std::string_view neg = "-5";
  check(std::from_chars(neg.data(), neg.data() + neg.size(), u).ec ==
        std::errc::invalid_argument, "numbers: minus sign refused for unsigned");
  std::string_view junk = "12ab";
  auto r = std::from_chars(junk.data(), junk.data() + junk.size(), iv);
  check(r.ptr == junk.data() + 2, "numbers: parse stops at junk (caller checks ptr)");
  char small[4];                     // "1e+300" needs 6
  check(std::to_chars(small, small + sizeof small, 1e300).ec ==
        std::errc::value_too_large, "numbers: to_chars reports a short buffer");

  // dfile
  {
    const fs::path f = "modern_sweep.dat";
    std::ofstream(f, std::ios::binary) << "1234";
    std::ifstream in(f, std::ios::binary);
    char buf[8];
    in.read(buf, 4);
    in.read(buf, 8);
    check(in.eof() && in.gcount() == 0, "dfile: read at the end reads 0 bytes");
    in.close();
    fs::remove(f);
  }

  // parsers
  check(parse_ipv4("192.168.1.10").has_value(), "parsers: good IPv4");
  check(!parse_ipv4("1.2.3.4.5") && !parse_ipv4("1.2.3.256") &&
        !parse_ipv4("1.2.3") && !parse_ipv4("99999999999.1.1.1"),
        "parsers: bad IPv4 refused");

  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
