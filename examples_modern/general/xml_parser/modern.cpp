// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/xml_parser/testprog.cpp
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
 
Modern equivalent of the gxsXML DOM test: build a tree, write it to a
file, load the file back and write it again. The standard library has
no XML parser, so this shows the modern C++ for the parts a program
owns: the tree is a struct whose children are a std::vector of nodes
(no AddChild()/AddSibling() pointers to free), attributes are a
std::map, output escapes the five XML special characters, and the
loader is a small recursive descent parser over std::string_view that
reports errors with an exception. It reads elements, attributes, text,
comments and CDATA; it does not read DTDs or entities beyond the five
predefined ones. For production XML use a library (libxml2, pugixml,
tinyxml2, Xerces) or keep gxsXML.

Usage: modern file.xml (load and print), or no arguments for the
build-write-load-compare test.
*/
// ----------------------------------------------------------- // 
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

struct Node {
  std::string name;
  std::map<std::string, std::string> attributes;
  std::string text;
  std::vector<Node> children;   // C++17: vector of an incomplete type

  Node &add_child(std::string n, std::string t = {}) {
    children.push_back(Node{std::move(n), {}, std::move(t), {}});
    return children.back();
  }
};

std::string escape(std::string_view s)
{
  std::string r;
  for(char c : s) {
    switch(c) {
      case '&': r += "&amp;"; break;
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '"': r += "&quot;"; break;
      case '\'': r += "&apos;"; break;
      default: r += c;
    }
  }
  return r;
}

void write(std::ostream &os, const Node &n, int depth = 0)
{
  std::string indent(std::size_t(depth) * 2, ' ');
  os << indent << '<' << n.name;
  for(const auto &[k, v] : n.attributes) os << ' ' << k << "=\"" << escape(v) << '"';
  if(n.children.empty() && n.text.empty()) { os << "/>\n"; return; }
  os << '>' << escape(n.text);
  if(!n.children.empty()) {
    os << '\n';
    for(const auto &c : n.children) write(os, c, depth + 1);
    os << indent;
  }
  os << "</" << n.name << ">\n";
}

class Parser {
public:
  explicit Parser(std::string_view s) : s_(s) {}

  Node parse_document() {
    skip_misc();
    Node root = parse_element();
    skip_misc();
    if(pos_ != s_.size()) fail("text after the root element");
    return root;
  }

private:
  [[noreturn]] void fail(const std::string &what) {
    throw std::runtime_error("XML error at offset " + std::to_string(pos_) +
                             ": " + what);
  }
  bool starts(std::string_view p) const { return s_.substr(pos_, p.size()) == p; }
  void skip_ws() {
    while(pos_ < s_.size() && std::string_view(" \t\r\n").find(s_[pos_]) !=
                              std::string_view::npos) pos_++;
  }
  void skip_past(std::string_view end) {
    auto e = s_.find(end, pos_);
    if(e == std::string_view::npos) fail("missing " + std::string(end));
    pos_ = e + end.size();
  }
  void skip_misc() { // Declarations, comments and white space
    for(;;) {
      skip_ws();
      if(starts("<?")) skip_past("?>");
      else if(starts("<!--")) skip_past("-->");
      else if(starts("<!DOCTYPE")) skip_past(">");
      else return;
    }
  }
  std::string name() {
    std::size_t start = pos_;
    while(pos_ < s_.size() && std::string_view(" \t\r\n/>=").find(s_[pos_]) ==
                              std::string_view::npos) pos_++;
    if(pos_ == start) fail("expected a name");
    return std::string(s_.substr(start, pos_ - start));
  }
  std::string unescape(std::string_view t) {
    std::string r;
    for(std::size_t i = 0; i < t.size(); i++) {
      if(t[i] != '&') { r += t[i]; continue; }
      auto semi = t.find(';', i);
      if(semi == std::string_view::npos) fail("bad entity");
      std::string_view e = t.substr(i, semi - i + 1);
      if(e == "&amp;") r += '&'; else if(e == "&lt;") r += '<';
      else if(e == "&gt;") r += '>'; else if(e == "&quot;") r += '"';
      else if(e == "&apos;") r += '\'';
      else fail("unknown entity " + std::string(e));
      i = semi;
    }
    return r;
  }
  Node parse_element() {
    if(!starts("<")) fail("expected '<'");
    pos_++;
    Node n;
    n.name = name();
    for(;;) {
      skip_ws();
      if(starts("/>")) { pos_ += 2; return n; }
      if(starts(">")) { pos_++; break; }
      std::string key = name();
      skip_ws();
      if(!starts("=")) fail("expected '='");
      pos_++;
      skip_ws();
      if(pos_ >= s_.size() || (s_[pos_] != '"' && s_[pos_] != '\'')) fail("expected a quote");
      char q = s_[pos_++];
      auto end = s_.find(q, pos_);
      if(end == std::string_view::npos) fail("unterminated attribute");
      n.attributes[key] = unescape(s_.substr(pos_, end - pos_));
      pos_ = end + 1;
    }
    for(;;) {                                   // Content
      if(pos_ >= s_.size()) fail("missing </" + n.name + ">");
      if(starts("</")) {
        pos_ += 2;
        if(name() != n.name) fail("mismatched end tag for " + n.name);
        skip_ws();
        if(!starts(">")) fail("expected '>'");
        pos_++;
        auto b = n.text.find_first_not_of(" \t\r\n");   // Trim the text
        n.text = b == std::string::npos ? "" :
          n.text.substr(b, n.text.find_last_not_of(" \t\r\n") - b + 1);
        return n;
      }
      if(starts("<!--")) { skip_past("-->"); continue; }
      if(starts("<![CDATA[")) {
        pos_ += 9;
        auto end = s_.find("]]>", pos_);
        if(end == std::string_view::npos) fail("unterminated CDATA");
        n.text += s_.substr(pos_, end - pos_);
        pos_ = end + 3;
        continue;
      }
      if(starts("<")) { n.children.push_back(parse_element()); continue; }
      auto next = s_.find('<', pos_);
      if(next == std::string_view::npos) next = s_.size();
      n.text += unescape(s_.substr(pos_, next - pos_));
      pos_ = next;
    }
  }
  std::string_view s_;
  std::size_t pos_ = 0;
};

Node load(const std::string &fname)
{
  std::ifstream in(fname, std::ios::binary);
  if(!in) throw std::runtime_error("cannot open " + fname);
  std::ostringstream ss;
  ss << in.rdbuf();
  std::string doc = ss.str();
  return Parser(doc).parse_document();
}

int main(int argc, char **argv)
{
  try {
    if(argc > 1) {
      write(std::cout, load(argv[1]));
      return 0;
    }
    Node root{"Headlines", {}, {}, {}};          // AddRoot()
    root.add_child("Author");
    root.add_child("publisher", "DataReel Software Development Group");
    Node &h = root.add_child("Headline");        // AddChild()
    h.add_child("Title", "News Headlines & <Updates>");
    Node &s = h.add_child("support1");
    s.attributes["link"] = "http://www.example.com/?a=1&b=2";
    s.add_child("email", "example@example.com");
    s.add_child("name", "support name");

    const std::string fname = "modern_testfile.xml";
    {
      std::ofstream out(fname);
      out << "<?xml version=\"1.0\"?>\n";
      write(out, root);                          // WriteXMLFile()
    }
    Node back = load(fname);                     // LoadXMLFile()
    std::ostringstream a, b;
    write(a, root);
    write(b, back);
    std::cout << b.str();
    std::cout << (a.str() == b.str() ? "Loaded tree matches the written tree\n"
                                     : "MISMATCH\n");
    std::remove(fname.c_str());
    return a.str() == b.str() ? 0 : 1;
  }
  catch(const std::exception &e) {
    std::cout << e.what() << "\n";
    return 1;
  }
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
