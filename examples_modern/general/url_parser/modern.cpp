// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/url_parser/testprog.cpp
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
 
Modern equivalent of the gxsURL test. A URL is split with
std::string_view (no copies, no fixed size buffers) into a struct of
std::string_view parts; the port is parsed with std::from_chars and is
a std::optional, so "no port given" is not port 0. The standard library
has no URL class (C++ networking was not standardized), so this parser
is a small function. For untrusted input in production, also check the
characters allowed in each part (RFC 3986) or use a URL library.

Usage: modern URL ... (with no arguments it parses a few examples).
*/
// ----------------------------------------------------------- // 
#include <charconv>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>

struct UrlInfo {
  std::string_view proto, user, passwd, host, path, dir, file, query;
  std::optional<std::uint16_t> port;
};

std::optional<UrlInfo> parse_url(std::string_view url)
{
  UrlInfo u;
  auto scheme = url.find("://");
  if(scheme != std::string_view::npos) {
    u.proto = url.substr(0, scheme);
    url.remove_prefix(scheme + 3);
  }
  else {
    u.proto = "http";              // gxsURL::SetDefaultProto()
  }
  auto q = url.find('?');
  if(q != std::string_view::npos) {
    u.query = url.substr(q + 1);
    url = url.substr(0, q);
  }
  auto slash = url.find('/');
  std::string_view authority = url.substr(0, slash);
  u.path = slash == std::string_view::npos ? "/" : url.substr(slash);

  auto at = authority.rfind('@');
  if(at != std::string_view::npos) {
    std::string_view cred = authority.substr(0, at);
    auto colon = cred.find(':');
    u.user = cred.substr(0, colon);
    if(colon != std::string_view::npos) u.passwd = cred.substr(colon + 1);
    authority.remove_prefix(at + 1);
  }
  auto colon = authority.rfind(':');
  if(colon != std::string_view::npos && authority.find(']') == std::string_view::npos) {
    std::string_view p = authority.substr(colon + 1);
    std::uint16_t port = 0;
    auto [end, ec] = std::from_chars(p.data(), p.data() + p.size(), port);
    if(ec != std::errc() || end != p.data() + p.size() || p.empty())
      return std::nullopt;         // Bad or out of range port
    u.port = port;
    authority = authority.substr(0, colon);
  }
  if(authority.empty()) return std::nullopt;
  u.host = authority;

  auto last = u.path.rfind('/');
  u.dir = u.path.substr(0, last + 1);
  u.file = u.path.substr(last + 1);
  return u;
}

std::uint16_t default_port(std::string_view proto)
{
  if(proto == "https") return 443;
  if(proto == "ftp") return 21;
  return 80;
}

void print(std::string_view url)
{
  std::cout << "URL = " << url << "\n";
  auto u = parse_url(url);
  if(!u) { std::cout << "Error parsing URL\n\n"; return; }
  std::cout << "  protocol = " << u->proto << "\n  host = " << u->host
            << "\n  port = " << u->port.value_or(default_port(u->proto))
            << (u->port ? "" : " (default)") << "\n  path = " << u->path
            << "\n  dir = " << u->dir << "\n  file = " << u->file << "\n";
  if(!u->user.empty()) std::cout << "  user = " << u->user << "\n";
  if(!u->query.empty()) std::cout << "  query = " << u->query << "\n";
  std::cout << "\n";
}

int main(int argc, char **argv)
{
  if(argc > 1) {
    for(int i = 1; i < argc; i++) print(argv[i]);
    return 0;
  }
  print("http://www.example.com/docs/index.html");
  print("https://user:secret@www.example.com:8443/cgi-bin/q.cgi?a=1&b=2");
  print("ftp://ftp.example.com/pub/file.tar.gz");
  print("www.example.com");
  print("http://www.example.com:99999/too/big/port");
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
