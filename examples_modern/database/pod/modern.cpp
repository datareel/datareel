// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.3
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/pod/testprog.cpp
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
 
Modern equivalent of the POD (Persistent Object Database) test. POD
opens a data file with one index, several index files with the same
key, and index files with different node orders. The modern parts:

- Index file names are a std::vector<std::string>; the char *[] POD
  wants is built from it in a std::array, so no string literal is cast
  to a non-const char *.
- POD::Open(dfname, PODIndexFile *) takes ownership of the
  PODIndexFile and deletes it. A std::unique_ptr holds it until then,
  and release() hands it over, which makes the transfer of ownership
  visible in the code.
- An error is reported by one function that throws, and records are
  written and found through the index with a small key class.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "pod.h"

class IdKey : public DatabaseKeyB {      // An integer key + object address
public:
  struct Entry { std::int32_t id; std::int32_t pad; FAU_t address; }; // On disk
  IdKey() : DatabaseKeyB(&e_) {}
  explicit IdKey(std::int32_t id, FAU_t addr = 0) : IdKey() { e_.id = id; e_.address = addr; }
  // right_child belongs to the B-tree (a child node), so the object
  // address is part of the key data.
  IdKey(const IdKey &o) : DatabaseKeyB(&e_), e_(o.e_) { right_child = o.right_child; }
  IdKey &operator=(const IdKey &o) { e_ = o.e_; right_child = o.right_child; return *this; }
  std::int32_t id() const { return e_.id; }
  FAU_t address() const { return e_.address; }
  size_t KeySize() override { return sizeof e_; }
  int CompareKey(const DatabaseKeyB &k) const {
    std::int32_t other = static_cast<const Entry *>(k.db_key)->id;
    return e_.id < other ? -1 : e_.id > other;
  }
  int operator==(const DatabaseKeyB &k) const { return CompareKey(k) == 0; }
  int operator>(const DatabaseKeyB &k) const { return CompareKey(k) > 0; }
private:
  Entry e_{};
};
static_assert(std::is_trivially_copyable_v<IdKey::Entry>);

void check(gxDatabaseError err, const std::string &what)
{
  if(err != gxDBASE_NO_ERROR)
    throw std::runtime_error(what + ": " + gxDatabaseExceptionMessage(err));
}

int main()
{
  namespace fs = std::filesystem;
  std::vector<std::string> made;
  const BtreeNodeOrder_t order = 29;
  try {
    IdKey key_type;
    {
      POD pod;                                       // One index file
      check(pod.Open("modern_pod.gxd", "modern_pod.btx", key_type, order), "open");
      made = {"modern_pod.gxd", "modern_pod.btx"};
      gxDatabase *df = pod.OpenDataFile();
      for(std::int32_t id = 1; id <= 10; id++) {
        std::array<char, 32> rec{};              // Fixed size record
        std::string text = "record " + std::to_string(id);
        text.copy(rec.data(), rec.size() - 1);
        FAU_t a = df->Alloc(__ULWORD__(rec.size()));
        df->Write(rec.data(), __ULWORD__(rec.size()), a);
        IdKey k(id, a), c;
        pod.Index()->Insert(k, c);
      }
      IdKey find(7), c;
      if(pod.Index()->Find(find, c)) {
        std::array<char, 32> buf{};
        if(df->Read(buf.data(), __ULWORD__(buf.size()), find.address()) != gxDBASE_NO_ERROR)
          std::cout << df->DatabaseExceptionMessage() << "\n";
        std::cout << "Found key 7 -> \"" << buf.data() << "\"\n";
      }
      std::cout << "Index holds " << pod.Index()->NumKeys() << " keys\n";
    } // ~POD() closes both files

    std::cout << "Opening a database with 5 index files, same key type\n";
    std::vector<std::string> names;
    for(int i = 0; i < 5; i++) names.push_back("modern_idx" + std::to_string(i) + ".btx");
    std::array<char *, POD_MAX_INDEX> ifnames{};
    for(std::size_t i = 0; i < names.size(); i++) ifnames[i] = names[i].data();
    {
      POD pod;
      check(pod.Open("modern_pod2.gxd", ifnames.data(), unsigned(names.size()),
                     key_type, order), "open 5 indexes");
    }
    made.insert(made.end(), names.begin(), names.end());
    made.push_back("modern_pod2.gxd");

    std::cout << "Opening a database with 5 index files, different node orders\n";
    auto index_files = std::make_unique<PODIndexFile>(5);
    for(unsigned i = 0; i < 5; i++) {
      std::string n = "modern_idx" + std::to_string(i + 5) + ".btx";
      check(index_files->Open(n.c_str(), i, key_type, BtreeNodeOrder_t(order + i)), "index " + n);
      made.push_back(n);
    }
    {
      POD pod;
      check(pod.Open("modern_pod3.gxd", index_files.release()), "open"); // POD owns it now
      made.push_back("modern_pod3.gxd");
      std::cout << "Index 4 node order: " << pod.Index(4)->NodeOrder() << "\n";
    }
  }
  catch(const std::exception &e) {
    std::cout << "POD error: " << e.what() << "\n";
    for(const auto &f : made) fs::remove(f);
    return 1;
  }
  for(const auto &f : made) fs::remove(f);
  std::cout << "Done\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
