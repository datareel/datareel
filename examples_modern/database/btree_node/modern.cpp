// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/btree_node/testprog.cpp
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
 
Modern equivalent of the B-tree node test. BtreeNode is DataReel's
on-disk node, so it stays; the program inserts keys into one node in
order, writes the node to a gxDatabase file and reads it back, deletes
a key and splits the node. The modern parts are the key class (array
storage, string_view access, correct copies), a std::vector of the
keys, and a node printer that is a lambda. The node is written with
BtreeNode's own sizes, not with field by field writes, and the file is
removed with std::filesystem.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

#include "btnode.h"
#include "gxdbase.h"

class NameKey : public DatabaseKeyB {
public:
  NameKey() : DatabaseKeyB(key_.data()) {}
  NameKey(const NameKey &o) : DatabaseKeyB(key_.data()), key_(o.key_) { right_child = o.right_child; }
  NameKey &operator=(const NameKey &o) { key_ = o.key_; right_child = o.right_child; return *this; }
  void assign(std::string_view s) { key_.fill(0); s.copy(key_.data(), std::min<std::size_t>(s.size(), 63)); }
  std::string_view name() const { return key_.data(); }
  size_t KeySize() override { return key_.size(); }
  int CompareKey(const DatabaseKeyB &k) const
  { return std::strncmp(key_.data(), static_cast<const char *>(k.db_key), key_.size()); }
  int operator==(const DatabaseKeyB &k) const { return CompareKey(k) == 0; }
  int operator>(const DatabaseKeyB &k) const { return CompareKey(k) > 0; }
private:
  std::array<char, 64> key_{};
};

int main()
{
  const BtreeNodeOrder_t order = 7;
  NameKey key, compare_key;
  BtreeNode n(key.SizeOfDatabaseKey(), order);
  std::cout << "Key entry size = " << key.SizeOfDatabaseKey() * (order - 1)
            << ", node size = " << n.SizeOfBtreeNode() << "\n";

  auto print = [](BtreeNode &node, const char *label) {
    NameKey k;
    std::cout << label << " (" << node.key_count << " keys):";
    for(BtreeKeyCount_t i = 0; i < node.key_count; i++) {
      node.LoadKey(k, BtreeKeyLocation_t(i));
      std::cout << ' ' << k.name();
    }
    std::cout << "\n";
  };

  const std::vector<std::string_view> names = {"DOG", "CAT", "PIG", "COW",
                                               "FISH", "ZEBRA", "HORSE"};
  for(auto s : names) {
    // BtreeNode holds order-1 keys and InsertDatabaseKey() does not
    // check: inserting into a full node writes past its buffer.
    if(n.IsFull()) { std::cout << "Node is full, " << s << " not inserted\n"; continue; }
    key.assign(s);
    BtreeKeyLocation_t loc = 0;
    if(n.FindKeyLocation(key, compare_key, loc) != 0)  // Not a duplicate
      n.InsertDatabaseKey(key, loc + 1);
  }
  print(n, "Node");

  const std::filesystem::path fname = "modern_btree_node.gxd";
  {
    gxDatabase f;
    f.Create(fname.string().c_str());
    FAU_t addr = f.Alloc(__ULWORD__(n.SizeOfBtreeNode()));
    f.Write(&n.key_count, sizeof n.key_count, addr);
    f.Write(&n.left_child, sizeof n.left_child);
    f.Write(n.key_entries, __ULWORD__(n.SizeOfBtreeNode() - sizeof n.key_count - sizeof n.left_child));
    BtreeNode back(key.SizeOfDatabaseKey(), order);
    f.Read(&back.key_count, sizeof back.key_count, addr);
    f.Read(&back.left_child, sizeof back.left_child);
    f.Read(back.key_entries, __ULWORD__(back.SizeOfBtreeNode() - sizeof back.key_count - sizeof back.left_child));
    print(back, "Read back");
    if(f.GetDatabaseError() != gxDBASE_NO_ERROR)
      std::cout << f.DatabaseExceptionMessage() << "\n";
  } // ~gxDatabase() closes the file
  std::filesystem::remove(fname);

  n.DeleteDatabaseKey(0);
  print(n, "After deleting the first key");
  BtreeNode right(key.SizeOfDatabaseKey(), order);
  n.SplitNode(right, n.node_order / 2);
  print(n, "Left half");
  print(right, "Right half");
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
