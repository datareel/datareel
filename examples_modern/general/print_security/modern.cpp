// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/print_security/testprog.cpp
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
 
Modern equivalent of the 6.3.1 print driver checks. The legacy bugs
were C string copies that lost their terminator while a long line was
cut, filtered or wrapped, and a color table read out of range. With
std::string_view a cut or a wrap is a view with a length (no
terminator to lose), the output escapes PostScript and HTML special
characters into a std::string that grows as needed, and the color table
is a std::array read with a checked index.

  ps_cut      Cutting a long line to a maximum length.
  ps_escape   PostScript string escapes for ( ) and backslash.
  ps_wrap     Wrapping a long line at spaces, no part over the width.
  html_escape HTML escapes for & < > and quotes.
  html_color  A color index out of range gives the default color.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

static int failures = 0;
static void check(bool ok, const char *what)
{
  std::cout << (ok ? "PASS: " : "FAIL: ") << what << "\n";
  if(!ok) failures++;
}

std::string_view cut(std::string_view line, std::size_t max_len)
{
  return line.substr(0, max_len);
}

std::string ps_escape(std::string_view s)
{
  std::string r;
  for(char c : s) {
    if(c == '(' || c == ')' || c == '\\') r += '\\';
    r += c;
  }
  return "(" + r + ")";
}

std::vector<std::string_view> wrap(std::string_view line, std::size_t width)
{
  std::vector<std::string_view> parts;
  while(line.size() > width) {
    auto space = line.rfind(' ', width);
    std::size_t len = (space == std::string_view::npos || space == 0) ? width : space;
    parts.push_back(line.substr(0, len));
    line.remove_prefix(len);
    if(!line.empty() && line[0] == ' ') line.remove_prefix(1);
  }
  parts.push_back(line);
  return parts;
}

std::string html_escape(std::string_view s)
{
  std::string r;
  for(char c : s) {
    switch(c) {
      case '&': r += "&amp;"; break;
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '"': r += "&quot;"; break;
      case '\'': r += "&#39;"; break;
      default: r += c;
    }
  }
  return r;
}

constexpr std::array<std::string_view, 4> colors = {"#000000", "#ff0000",
                                                    "#00ff00", "#0000ff"};
std::string_view color(int index)
{
  if(index < 0 || std::size_t(index) >= colors.size()) return colors[0];
  return colors[std::size_t(index)];
}

int main()
{
  std::string long_line(5000, 'x');
  check(cut(long_line, 80).size() == 80, "ps_cut: cut to 80 characters");
  check(cut("short", 80) == "short", "ps_cut: short line unchanged");

  check(ps_escape("a(b)c\\d") == "(a\\(b\\)c\\\\d)", "ps_escape: ( ) and \\");

  std::string words;
  for(int i = 0; i < 500; i++) words += "word ";
  bool ok = true;
  std::size_t total = 0;
  for(auto part : wrap(words, 72)) { ok = ok && part.size() <= 72; total += part.size(); }
  check(ok, "ps_wrap: no part longer than the width");
  check(wrap(std::string(300, 'y'), 72).size() == 5, "ps_wrap: a line with no spaces");

  check(html_escape("<a href=\"x\">&</a>") ==
        "&lt;a href=&quot;x&quot;&gt;&amp;&lt;/a&gt;", "html_escape");
  check(color(2) == "#00ff00" && color(4) == "#000000" && color(-1) == "#000000",
        "html_color: out of range index");

  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
