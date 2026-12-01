// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/btree_cached/testprog.cpp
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
 
Modern equivalent of the cached B-tree test. The gxBtree and its
BtreeCache stay (they are the index file and its node cache). The
modern parts: a key class with safe copies and std::string_view access,
a std::vector of keys, one helper that runs an operation on every key
and reports the first failure with the library's message, and elapsed
time from std::chrono::steady_clock instead of clock(). An RAII guard
flushes the cache on every way out of main(), which the legacy program
did by hand before each return.
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "btcache.h"
#include "gxbtree.h"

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

struct FlushOnExit {                  // RAII: flush on every return path
  BtreeCache &cache;
  ~FlushOnExit() { cache.Flush(); }
};

int main()
{
  const std::filesystem::path fname = "modern_btree_cached.btx";
  std::vector<std::string> keys;
  for(int i = 0; i < 2000; i++) keys.push_back("KEY" + std::to_string(i * 7919 % 2000));

  NameKey key, compare_key;
  gxBtree btx(key, 7);
  if(btx.Create(fname.string().c_str()) != gxDBASE_NO_ERROR) {
    std::cout << "Cannot create " << fname << "\n";
    return 1;
  }
  BtreeCache cache(128, &btx);
  if(!cache) { std::cout << "Cannot construct the cache\n"; return 1; }
  std::cout << "Cache size = " << cache.CacheSize() << " bytes\n";
  FlushOnExit guard{cache};

  // Run one cached operation on every key; stop at the first failure
  auto for_all = [&](const char *what,
                     const std::function<int(NameKey &, NameKey &)> &op) {
    auto start = std::chrono::steady_clock::now();
    for(const auto &k : keys) {
      key.assign(k);
      if(op(key, compare_key) != 1)
        throw std::runtime_error(std::string(what) + " failed for " + k + ": " +
                                 btx.DatabaseExceptionMessage());
    }
    std::chrono::duration<double, std::milli> ms =
      std::chrono::steady_clock::now() - start;
    std::cout << what << " " << keys.size() << " keys in " << ms.count()
              << " ms (cached reads " << cache.cached_reads << ", uncached "
              << cache.uncached_reads << ", buckets in use "
              << cache.BucketsInUse() << ")\n";
  };

  try {
    for_all("Inserted", [&](NameKey &k, NameKey &c) { return btx.Insert(k, c, &cache); });
    for_all("Found", [&](NameKey &k, NameKey &c) { return btx.Find(k, c, &cache); });
    for_all("Deleted", [&](NameKey &k, NameKey &c) { return btx.Delete(k, c, &cache); });
    std::cout << "Keys left: " << btx.NumKeys() << "\n";
    for_all("Re-inserted", [&](NameKey &k, NameKey &c) { return btx.Insert(k, c, &cache); });
  }
  catch(const std::exception &e) {
    std::cout << e.what() << "\n";
    return 1;
  }
  std::sort(keys.begin(), keys.end());
  btx.FindFirst(key, &cache);
  std::cout << "First key " << key.name() << " (std::sort says " << keys.front()
            << ")\n";
  bool ok = key.name() == keys.front() && btx.NumKeys() == BtreeSize_t(keys.size());
  cache.Flush();
  btx.Close();
  std::filesystem::remove(fname);
  return ok ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
