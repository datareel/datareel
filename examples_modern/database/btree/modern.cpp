// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/btree/testprog.cpp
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
 
Modern equivalent of the gxBtree test. The B-tree index file stays a
gxBtree (std::map is an in-memory tree with no file format), and the
modern C++ goes into the key class and the code around it:

- The key is a std::array<char, 64> with std::string_view access, so
  there are no strncpy() calls to get wrong.
- DatabaseKeyB keeps a pointer to the derived class's key bytes, so a
  copy made by the default copy constructor would point into the
  other object. The key class defines its copy operations (the rule
  of three) to point at its own bytes.
- The keys are a std::vector<std::string_view> from an initializer list
  instead of 104 named char * variables, and the checks are range-for
  loops.
- The same keys in a std::set show what the standard library gives
  for an in-memory index, and both are compared in sort order.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gxbtree.h"

class NameKey : public DatabaseKeyB {
public:
  static constexpr std::size_t name_size = 64;

  NameKey() : DatabaseKeyB(key_.data()) {}
  explicit NameKey(std::string_view s) : NameKey() { assign(s); }
  NameKey(const NameKey &o) : DatabaseKeyB(key_.data()), key_(o.key_) {
    right_child = o.right_child;   // db_key keeps pointing at our key_
  }
  NameKey &operator=(const NameKey &o) {
    key_ = o.key_;
    right_child = o.right_child;
    return *this;
  }

  void assign(std::string_view s) {
    key_.fill(0);
    s.copy(key_.data(), std::min(s.size(), name_size - 1));
  }
  std::string_view name() const { return key_.data(); }

  // Base class interface
  size_t KeySize() override { return key_.size(); }
  int CompareKey(const DatabaseKeyB &k) const
  { return std::strncmp(key_.data(), static_cast<const char *>(k.db_key), name_size); }
  int operator==(const DatabaseKeyB &k) const { return CompareKey(k) == 0; }
  int operator>(const DatabaseKeyB &k) const { return CompareKey(k) > 0; }

private:
  std::array<char, name_size> key_{};
};

const std::vector<std::string_view> keys = {
  "DOG", "CAT", "FISH", "MOUSE", "BIRD", "PIG", "HORSE", "LION", "SNAKE",
  "COW", "ARMADILLO", "GROUPER", "RAT", "MONKEY", "ZEBRA", "STARFISH",
  "LIZARD", "CRAB", "SNAIL", "GORILLA", "LOBSTER", "TURKEY", "BEETLE",
  "SHARK", "CLAM", "OYSTER", "FLEA", "BUTTERFLY", "SPARROW", "GOLDFISH",
  "TIGER", "BEAR", "TROUTE", "MOOSE", "DEAR", "SALMON", "TUNA", "GAZELLE",
  "SLOTH", "SPIDER", "LEAPORD", "GIRAFFE", "MUSTANG", "CONDOR", "KANGAROO",
  "SKUNK", "FOX", "PANTER", "CHEETAH", "TOUCAN", "PARROT", "BUFFALO",
  "KOALA", "HORSEFLY", "ANACONDA", "CROCODILE", "RACCOON", "ALLIGATOR",
  "RABBIT", "WHALE", "ANT", "CRANE", "LONGHORN", "CANARY", "WOMBAT",
  "WOLFHOUND", "COUGAR", "BAT", "OWL", "SHRIMP", "SCALLOP", "SQUID",
  "PYTHON", "SARDINE", "TAPIR", "ELEPHANT", "EEL", "RHINOCEROS", "LAMB",
  "BISON", "GRASSHOPPER", "MACKEREL", "FERRET", "WASP", "CATERPILLAR",
  "MILLIPEDE", "CENTIPEDE", "MOSQUITO", "POSSUM", "DUCK", "WEASEL",
  "CARIBOU", "ANTELOPE", "SALAMANDER", "NEWT", "CHICKEN", "BULL", "COBRA",
  "CHIMPANZEE", "URCHIN", "CROW", "WOLF", "SPONGE", "JELLYFISH"};

void status(gxBtree &btx)
{
  std::cout << "Root " << btx.Root() << ", keys " << btx.NumKeys()
            << ", nodes " << btx.NumNodes() << ", order " << btx.NodeOrder()
            << ", height " << btx.BtreeHeight() << "\n";
}

void require(bool ok, const std::string &what)
{
  if(!ok) throw std::runtime_error(what);
}

int main()
{
  const std::filesystem::path fname = "modern_btree.btx";
  const BtreeNodeOrder_t order = 7;
  try {
    NameKey key, compare_key;
    gxBtree btx(key, order);
    btx.Create(fname.string().c_str());
    require(btx.GetDatabaseError() == gxDBASE_NO_ERROR, "create failed");

    std::cout << "Inserting " << keys.size() << " keys...\n";
    for(auto k : keys) { key.assign(k); require(btx.Insert(key, compare_key) == 1, "insert"); }
    btx.Flush();
    status(btx);

    std::cout << "Verifying the insertions...\n";
    for(auto k : keys) { key.assign(k); require(btx.Find(key, compare_key) == 1, "find"); }

    std::cout << "Deleting all the entries...\n";
    for(auto k : keys) { key.assign(k); require(btx.Delete(key, compare_key) == 1, "delete"); }
    btx.Flush();
    status(btx);

    std::cout << "Re-inserting " << keys.size() << " keys...\n";
    for(auto k : keys) { key.assign(k); require(btx.Insert(key, compare_key) == 1, "insert"); }
    btx.Flush();
    status(btx);

    std::vector<std::string> on_disk;          // Sort order from the file
    for(bool ok = btx.FindFirst(key); ok; ok = btx.FindNext(key, compare_key))
      on_disk.emplace_back(key.name());

    std::set<std::string_view> in_memory(keys.begin(), keys.end());
    bool same = std::equal(on_disk.begin(), on_disk.end(), in_memory.begin(),
                           in_memory.end());
    std::cout << "First key " << on_disk.front() << ", last key "
              << on_disk.back() << "\n";
    std::cout << "gxBtree order matches std::set order: "
              << (same ? "yes" : "no") << "\n";

    std::cout << "Walking backward:";
    int n = 0;
    for(bool ok = btx.FindLast(key); ok && n < 5; ok = btx.FindPrev(key, compare_key), n++)
      std::cout << ' ' << key.name();
    std::cout << " ...\n";
    btx.Close();
    std::filesystem::remove(fname);
    return same ? 0 : 1;
  }
  catch(const std::exception &e) {
    std::cout << "B-tree error: " << e.what() << "\n";
    return 1;
  }
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
