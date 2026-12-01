// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/html_parser/testprog.cpp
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
 
Modern equivalent of the gxsHTML test. The standard library has no HTML
parser, and HTML is not a regular language, so std::regex is the wrong
tool for whole pages. What the standard library does give is a fast,
copy-free way to scan text: std::string_view. This program reads a page
into a std::string (one read, no fixed buffers), walks it with
string_view to list the tags, and counts the scripts and style sheets,
like gxsHTML's tag, script and style sheet lists. Comments and the
inside of <script> and <style> are skipped. For real-world HTML in
production use an HTML5 parser library (for example gumbo or lexbor),
or keep gxsHTML.

Usage: modern file.html ... (with no arguments it scans a built-in page).
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

struct Tag {
  std::string name;        // Lower case, "/p" for an end tag
  std::string_view text;   // The whole tag, a view into the page
};

std::string lower(std::string_view s)
{
  std::string r(s);
  std::transform(r.begin(), r.end(), r.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return r;
}

std::vector<Tag> scan_tags(std::string_view page)
{
  std::vector<Tag> tags;
  std::size_t pos = 0;
  while((pos = page.find('<', pos)) != std::string_view::npos) {
    if(page.substr(pos, 4) == "<!--") {             // Skip a comment
      auto end = page.find("-->", pos + 4);
      if(end == std::string_view::npos) break;
      pos = end + 3;
      continue;
    }
    auto end = page.find('>', pos + 1);
    if(end == std::string_view::npos) break;         // Unclosed tag
    std::string_view text = page.substr(pos, end - pos + 1);
    std::string_view inner = text.substr(1, text.size() - 2);
    auto name_end = inner.find_first_of(" \t\r\n/>", inner[0] == '/' ? 1 : 0);
    Tag tag{lower(inner.substr(0, name_end)), text};
    pos = end + 1;
    if(tag.name.empty() || !(std::isalpha((unsigned char)tag.name[0]) ||
                             tag.name[0] == '/' || tag.name[0] == '!'))
      continue;                                      // "a < b" in text
    tags.push_back(tag);
    if(tag.name == "script" || tag.name == "style") { // Raw text element
      auto close = lower(page.substr(pos)).find("</" + tag.name);
      if(close == std::string::npos) break;
      pos += close;
    }
  }
  return tags;
}

void report(std::string_view label, std::string_view page)
{
  auto tags = scan_tags(page);
  std::map<std::string, int> counts;
  int scripts = 0, sheets = 0;
  for(const auto &t : tags) {
    counts[t.name]++;
    if(t.name == "script") scripts++;
    std::string attrs = lower(t.text);
    if(t.name == "style" ||
       (t.name == "link" && attrs.find("stylesheet") != std::string::npos))
      sheets++;
  }
  std::cout << label << ": " << tags.size() << " tags, " << scripts
            << " scripts, " << sheets << " style sheets\n";
  for(const auto &[name, n] : counts)               // C++17 structured binding
    std::cout << "  <" << name << "> x " << n << "\n";
}

int main(int argc, char **argv)
{
  if(argc > 1) {
    for(int i = 1; i < argc; i++) {
      std::ifstream in(argv[i], std::ios::binary);
      if(!in) { std::cout << "Cannot open " << argv[i] << "\n"; continue; }
      std::ostringstream ss;
      ss << in.rdbuf();                              // Whole file, any size
      report(argv[i], ss.str());
    }
    return 0;
  }
  const std::string page =
    "<!DOCTYPE html><html><head><title>Test</title>"
    "<link rel=\"stylesheet\" href=\"a.css\"><style>p { color: red }</style>"
    "<script>if (a < b && c > d) {}</script></head>"
    "<body><!-- <p>not a tag</p> --><p>One</p><p>Two &amp; three</p>"
    "<a href=\"x.html\">link</a><br/></body></html>";
  report("built-in page", page);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
