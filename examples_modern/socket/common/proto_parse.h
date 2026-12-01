// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: proto_parse.h
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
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
 
Protocol reply parsers written the modern way, for the proto_security
and fuzz_proto examples. Each takes a std::string_view of what the
server sent (no null terminator needed, no buffer to overrun), parses
numbers with std::from_chars (overflow and junk are errors), and
returns std::optional: empty means "refused", which a caller cannot
mistake for a value.

  smtp_reply()       A complete SMTP or FTP reply (one or more lines,
                     "250-..." then "250 ..."): its code and length.
  normalize_address  "Name <a@b>" or "a@b" to "<a@b>"; refuses CR, LF,
                     spaces and anything after '>' (header and command
                     injection).
  pasv_port()        The port in an FTP "227 ... (h1,h2,h3,h4,p1,p2)".
  http_header()      An HTTP response header into a status code and a
                     std::map of fields, with a size limit.
*/
// ----------------------------------------------------------- // 
#ifndef MODERN_PROTO_PARSE_H
#define MODERN_PROTO_PARSE_H

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace proto_parse {

struct Reply { int code; std::size_t length; };

inline std::optional<int> three_digit_code(std::string_view line)
{
  if(line.size() < 4 || !(line[3] == ' ' || line[3] == '-')) return std::nullopt;
  int code = 0;
  auto [p, ec] = std::from_chars(line.data(), line.data() + 3, code);
  if(ec != std::errc() || p != line.data() + 3 || code < 100 || code > 599) return std::nullopt;
  return code;
}

// Returns the reply when it is complete; nothing if it is not complete
// yet or not valid (check `valid` to tell them apart).
inline std::optional<Reply> smtp_reply(std::string_view buf, bool *valid = nullptr)
{
  if(valid) *valid = true;
  std::size_t pos = 0;
  while(true) {
    auto eol = buf.find("\r\n", pos);
    if(eol == std::string_view::npos) return std::nullopt;   // Incomplete
    auto code = three_digit_code(buf.substr(pos, eol - pos));
    if(!code) { if(valid) *valid = false; return std::nullopt; }
    if(buf[pos + 3] == ' ') return Reply{*code, eol + 2};
    pos = eol + 2;
  }
}

inline std::optional<std::string> normalize_address(std::string_view a)
{
  auto lt = a.find('<');
  if(lt != std::string_view::npos) {
    auto gt = a.find('>', lt);
    if(gt == std::string_view::npos) return std::nullopt;
    auto after = a.substr(gt + 1);
    if(after.find_first_not_of(' ') != std::string_view::npos) return std::nullopt;
    a = a.substr(lt + 1, gt - lt - 1);
  }
  else {
    auto b = a.find_first_not_of(' '), e = a.find_last_not_of(' ');
    if(b == std::string_view::npos) return std::nullopt;
    a = a.substr(b, e - b + 1);
  }
  if(a.empty() || a.find_first_of("<> \r\n\t") != std::string_view::npos ||
     a.find('@') == std::string_view::npos) return std::nullopt;
  return "<" + std::string(a) + ">";
}

inline std::optional<int> pasv_port(std::string_view reply)
{
  if(!three_digit_code(reply)) return std::nullopt;
  reply.remove_prefix(4);                       // Skip "227 "
  std::string_view nums;
  if(auto open = reply.find('('); open != std::string_view::npos) {
    auto close = reply.find(')', open);
    if(close == std::string_view::npos) return std::nullopt;
    nums = reply.substr(open + 1, close - open - 1);
  }
  else {
    auto first = reply.find_first_of("0123456789");
    if(first == std::string_view::npos) return std::nullopt;
    nums = reply.substr(first);
  }
  std::array<int, 6> v{};
  for(std::size_t i = 0; i < 6; i++) {
    auto [p, ec] = std::from_chars(nums.data(), nums.data() + nums.size(), v[i]);
    if(ec != std::errc() || v[i] < 0 || v[i] > 255) return std::nullopt;
    nums.remove_prefix(std::size_t(p - nums.data()));
    if(i < 5) { if(nums.empty() || nums[0] != ',') return std::nullopt; nums.remove_prefix(1); }
  }
  int port = v[4] * 256 + v[5];
  if(port == 0) return std::nullopt;
  return port;
}

struct HttpHeader { int status = 0; std::map<std::string, std::string> fields; };

inline std::optional<HttpHeader> http_header(std::string_view text, std::size_t max_size = 64 * 1024)
{
  auto end = text.find("\r\n\r\n");
  if(end == std::string_view::npos || end > max_size) return std::nullopt;
  text = text.substr(0, end + 2);
  auto eol = text.find("\r\n");
  std::string_view status = text.substr(0, eol);
  if(!status.starts_with("HTTP/") || status.size() < 12) return std::nullopt;
  HttpHeader h;
  auto sp = status.find(' ');
  auto [p, ec] = std::from_chars(status.data() + sp + 1, status.data() + status.size(), h.status);
  if(ec != std::errc() || h.status < 100 || h.status > 599) return std::nullopt;
  for(text.remove_prefix(eol + 2); !text.empty();) {
    eol = text.find("\r\n");
    std::string_view line = text.substr(0, eol);
    text.remove_prefix(eol + 2);
    auto colon = line.find(':');
    if(colon == std::string_view::npos || colon == 0) return std::nullopt;
    std::string name(line.substr(0, colon));
    std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    std::string_view value = line.substr(colon + 1);
    value.remove_prefix(std::min(value.find_first_not_of(' '), value.size()));
    h.fields[name] = std::string(value);
  }
  return h;
}

} // namespace proto_parse

#endif // MODERN_PROTO_PARSE_H
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
