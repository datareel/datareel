// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/binary_search_tree/testprog.cpp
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
 
Modern equivalent of the binary search tree test. std::set is an
ordered tree of unique keys (a balanced red-black tree in every major
library, where gxBStree is not balanced). insert() returns whether the
key was new, find() and count() (contains() in C++20) look keys up,
erase() deletes, and the iterators walk the keys in order or in
reverse. C++17 extract() takes the first or last node out of the tree
(gxBStree ExtractFirst()/ExtractLast()) without copying the key.

The legacy program is an interactive menu; this one runs the same
operations in order. Pass -i to type commands: a KEY (add), d KEY
(delete), f KEY (find), l (list), r (reverse), q (quit).
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <set>
#include <sstream>
#include <string>

void list_in_order(const std::set<std::string> &tree)
{
  for(const auto &key : tree) std::cout << key << ' ';
  std::cout << "\n";
}

void list_in_reverse(const std::set<std::string> &tree)
{
  for(auto it = tree.rbegin(); it != tree.rend(); ++it) std::cout << *it << ' ';
  std::cout << "\n";
}

void run(std::set<std::string> &tree, std::istream &in, bool prompt)
{
  std::string line;
  for(;;) {
    if(prompt) std::cout << '>' << std::flush;
    if(!std::getline(in, line)) return;
    std::istringstream cmd(line);
    char op = 0;
    std::string key;
    cmd >> op >> key;
    switch(op) {
      case 'a':
        if(!tree.insert(key).second)
          std::cout << "An entry for " << key << " already exists\n";
        break;
      case 'd':
        std::cout << (tree.erase(key) ? "Removed " : "Not in the tree: ")
                  << key << "\n";
        break;
      case 'f':
        std::cout << (tree.count(key) ? "Found entry " : "Not in the tree: ")
                  << key << "\n";
        break;
      case 'l': list_in_order(tree); break;
      case 'r': list_in_reverse(tree); break;
      case 'q': return;
      default: if(op) std::cout << "Unrecognized command\n";
    }
  }
}

int main(int argc, char **argv)
{
  std::set<std::string> tree = {
    "dog", "cat", "fish", "mouse", "bird", "pig", "horse", "lion", "snake",
    "cow", "armadillo", "grouper", "rat", "monkey", "zebra", "starfish",
    "lizard", "crab"};                     // BuildTree()

  if(argc > 1 && std::string(argv[1]) == "-i") {
    run(tree, std::cin, true);
    return 0;
  }

  std::istringstream script("a dog\na eagle\nf eagle\nd cat\nf cat\nl\nr\n");
  run(tree, script, false);

  std::cout << "First: " << *tree.begin() << ", last: " << *tree.rbegin()
            << "\n";                       // FindFirst(), FindLast()
  auto first = tree.extract(tree.begin()); // ExtractFirst() (C++17)
  auto last = tree.extract(std::prev(tree.end()));
  std::cout << "Extracted " << first.value() << " and " << last.value()
            << "\n";
  std::cout << "Keys left: " << tree.size() << "\n";
  tree.clear();                            // Clear()
  std::cout << "Tree is empty: " << tree.empty() << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
