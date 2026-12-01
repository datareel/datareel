// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/doubly_linked_list/testprog.cpp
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
 
Modern equivalent of the doubly linked list test. std::list is a doubly
linked list that owns its nodes: no gxListNode is new'd, and nothing is
freed by hand. gxList's MoveBefore()/MoveAfter()/MoveToFront()/
MoveToBack() are std::list::splice(), which relinks a node without
copying it, so iterators to it stay valid. The memory test at the end of
the legacy program (strings allocated with new[] that need
DestroyArrayList()) becomes a std::list<std::string>, which frees
everything in its destructor.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <iterator>
#include <list>
#include <string>

void scroll_forward(const std::list<char> &list)
{
  std::cout << "Walking through the list...\n";
  for(char c : list) std::cout << c << ' ';
  std::cout << "\n";
}

void rewind_list(const std::list<char> &list)
{
  std::cout << "Walking through the list in a backward direction...\n";
  for(auto it = list.rbegin(); it != list.rend(); ++it) std::cout << *it << ' ';
  std::cout << "\n";
}

int main()
{
  std::list<char> list;
  std::cout << "Loading data elements into linked list...\n";
  auto na = list.insert(list.end(), 'A');  // InsertAfter() at the end
  auto nb = list.insert(list.end(), 'B');
  auto nc = list.insert(list.end(), 'C');
  auto nd = list.insert(list.end(), 'D');
  list.insert(na, 'E');                    // InsertBefore(na, n1)
  list.insert(nc, 'F');                    // InsertBefore(nc, n2)
  list.insert(std::next(nb), 'G');         // InsertAfter(nb, n3)
  list.insert(std::next(nd), 'H');         // InsertAfter(nd, n4)
  scroll_forward(list);

  std::cout << "Reordering the list with splice()...\n";
  list.splice(list.end(), list, na);              // MoveToBack(na)
  list.splice(std::next(na), list, nc);           // MoveAfter(na, nc)
  list.splice(nc, list, nb);                      // MoveBefore(nc, nb)
  scroll_forward(list);
  rewind_list(list);

  std::cout << "Adding another item to the list...\n";
  auto ptr = list.insert(list.end(), 'I');        // Add()
  scroll_forward(list);
  std::cout << "Moving list item to the front of the list\n";
  list.splice(list.begin(), list, ptr);           // MoveToFront()
  scroll_forward(list);
  std::cout << "Moving item to the back of the list...\n";
  list.splice(list.end(), list, ptr);             // MoveToBack()
  scroll_forward(list);

  std::cout << "Removing the head and the tail of the list...\n";
  list.pop_front();
  list.pop_back();
  scroll_forward(list);
  list.clear();                                   // ClearList()

  std::cout << "Allocating 1000 strings...\n";
  std::list<std::string> dlist;
  for(int i = 0; i < 1000; i++)
    dlist.emplace_back("The quick brown fox jumps over the lazy dog");
  std::cout << "List holds " << dlist.size() << " strings\n";
  std::cout << "Releasing memory: nothing to do, ~list() frees it\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
