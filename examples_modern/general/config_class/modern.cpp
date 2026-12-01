// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/config_class/testprog.cpp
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
 
Modern equivalent of the gxConfig test program. The configuration file
is read line by line with std::getline() into a std::map of names and
values (std::string_view trims without copies). A lookup returns
std::optional, so a missing setting and a setting of 0 are different
(the legacy "if(!i1)" treats Int=0 as missing). Numbers are parsed with
C++17 std::from_chars, which reports junk and overflow instead of
returning 0. ChangeConfigValue() becomes set(): change the value in
memory and write the whole file back through a temporary file and a
rename, so a crash cannot leave half a file.

Run with the path of a config file (default gxconfig.ini, the legacy
example's file). The program works on a copy, modern_config.ini.
*/
// ----------------------------------------------------------- // 
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace fs = std::filesystem;

std::string_view trim(std::string_view s)
{
  auto b = s.find_first_not_of(" \t\r");
  if(b == std::string_view::npos) return {};
  return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

class Config {
public:
  bool load(const fs::path &file) {
    std::ifstream in(file);
    if(!in) return false;
    file_ = file;
    lines_.clear();
    for(std::string line; std::getline(in, line);) lines_.push_back(line);
    return true;
  }

  // The value of a name, or nothing if the name is not set
  std::optional<std::string> get(std::string_view name) const {
    for(const auto &line : lines_) {
      std::string_view v(line);
      if(trim(v).empty() || trim(v)[0] == '#') continue;
      auto eq = v.find('=');
      if(eq != std::string_view::npos && trim(v.substr(0, eq)) == name)
        return std::string(trim(v.substr(eq + 1)));
    }
    return std::nullopt;
  }

  template <class T>
  std::optional<T> get_number(std::string_view name) const {
    auto s = get(name);
    if(!s) return std::nullopt;
    T value{};
    auto [p, ec] = std::from_chars(s->data(), s->data() + s->size(), value);
    if(ec != std::errc() || p != s->data() + s->size()) return std::nullopt;
    return value;
  }

  // Change one setting (the whole name only) and rewrite the file
  bool set(std::string_view name, std::string_view value) {
    if(value.find_first_of("\r\n") != std::string_view::npos) return false;
    for(auto &line : lines_) {
      std::string_view v(line);
      if(trim(v).empty() || trim(v)[0] == '#') continue;
      auto eq = v.find('=');
      if(eq != std::string_view::npos && trim(v.substr(0, eq)) == name) {
        line = std::string(name) + "=" + std::string(value);
        return save();
      }
    }
    return false;
  }
  template <class T, class = std::enable_if_t<std::is_arithmetic_v<T>>>
  bool set(std::string_view name, T value) {
    return set(name, std::string_view(std::to_string(value)));
  }

  const std::vector<std::string> &lines() const { return lines_; }

private:
  bool save() const {
    fs::path tmp = file_;
    tmp += ".tmp";
    {
      std::ofstream out(tmp, std::ios::trunc);
      for(const auto &line : lines_) out << line << "\n";
      if(!out) return false;
    }
    std::error_code ec;
    fs::rename(tmp, file_, ec);   // Replaces the file in one step
    return !ec;
  }
  fs::path file_;
  std::vector<std::string> lines_;
};

void display(const Config &cfg)
{
  for(auto name : {"String1", "String2", "String3", "String4"}) {
    auto v = cfg.get(name);
    std::cout << name << " = " << (v ? *v : "(missing)") << "\n";
  }
  if(auto i = cfg.get_number<int>("Int")) std::cout << "Int = " << *i << "\n";
  else std::cout << "Int missing or not a number\n";
  if(auto l = cfg.get_number<long>("Long")) std::cout << "Long = " << *l << "\n";
  if(auto d = cfg.get("Float")) std::cout << "Float = " << std::stod(*d) << "\n";
  std::cout << "\n";
}

int main(int argc, char **argv)
{
  fs::path source = argc > 1 ? argv[1] : "gxconfig.ini";
  const fs::path fname = "modern_config.ini";
  std::error_code ec;
  fs::copy_file(source, fname, fs::copy_options::overwrite_existing, ec);
  if(ec) { std::cout << "Cannot copy " << source << ": " << ec.message() << "\n"; return 1; }

  Config cfg;
  if(!cfg.load(fname)) { std::cout << "Config file not found!\n"; return 1; }
  std::cout << "Processing file: " << fname << "\n";
  display(cfg);

  std::cout << "Writing new values to the file\n";
  cfg.set("String1", "no");
  cfg.set("Int", 0);           // 0 is a value, not "missing"
  cfg.set("Float", 1.98712);
  cfg.set("Long", 23889L);
  cfg.load(fname);             // ReLoad()
  display(cfg);

  std::cout << "Multiple read: FullPathName0, FullPathName1, ...\n";
  for(int n = 0;; n++) {
    auto path = cfg.get("FullPathName" + std::to_string(n));
    if(!path) break;
    std::cout << "Reading: " << *path << "  file name: "
              << fs::path(*path).filename().string() << "\n";
  }

  std::cout << "\nLines with a \"://\" parameter ID\n";
  for(const auto &line : cfg.lines()) {
    auto pos = line.find("://");
    if(pos == std::string::npos || line[0] == '#') continue;
    std::string_view rest = std::string_view(line).substr(pos + 3);
    auto slash = rest.find('/');
    std::cout << "Server: " << rest.substr(0, slash) << " Path: "
              << (slash == std::string_view::npos ? "/" : rest.substr(slash))
              << "\n";
  }
  fs::remove(fname);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
