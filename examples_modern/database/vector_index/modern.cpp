// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3 built with the 7.x features (DATAREEL7_FEATURES_DIR)
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/vector_index/testprog.cpp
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
 
Modern equivalent of the 6.4 vector index example: records in a 6.x
gxDatabase file, found by vector similarity with the DataReel 7.x
vector index (gxv7VectorIndex, dr7features.h). The id of each vector
is the record's block address, so a search result is read straight
from the database. The modern parts:

- Vectors are std::vector<float> made with <random>
  (std::normal_distribution over a seeded std::mt19937), passed to the
  index through std::span.
- The brute force answer the index is checked against is computed with
  std::ranges (transform into distances, partial_sort).
- Recall is a std::ranges::count_if over the result ids, kept in a
  std::unordered_set.
- Records are a trivially copyable struct checked with static_assert.

Build: the 6.x CMake build with -DDATAREEL7_FEATURES_DIR=<7.4 or later
source tree>, then examples_modern (see README.txt).
*/
// ----------------------------------------------------------- // 
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <random>
#include <ranges>
#include <span>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <vector>

#include "dr7features.h"
#include "gxdbase.h"

struct Record { std::array<char, 24> name; std::int32_t number; std::int32_t pad; };
static_assert(std::is_trivially_copyable_v<Record>);

float l2(std::span<const float> a, std::span<const float> b)
{
  return std::transform_reduce(a.begin(), a.end(), b.begin(), 0.0f, std::plus<>(),
                               [](float x, float y) { return (x - y) * (x - y); });
}

int main()
{
  namespace fs = std::filesystem;
  const fs::path data = "modern_vectors.gxd", index = "modern_vectors.vix";
  fs::remove(data); fs::remove(index);
  const unsigned dim = 32, count = 1000, k = 10;

  std::mt19937 gen(6402);
  std::normal_distribution<float> normal(0.0f, 1.0f);
  auto random_vector = [&] { std::vector<float> v(dim); std::ranges::generate(v, [&] { return normal(gen); }); return v; };

  gxDatabase db;
  gxv7VectorIndex vix;
  if(db.Create(data.string().c_str()) != gxDBASE_NO_ERROR ||
     vix.Create(index.string().c_str(), dim) != 0) {
    std::cout << "Cannot create the files\n";
    return 1;
  }
  std::vector<std::pair<FAU_t, std::vector<float>>> all;   // For the exact answer
  for(unsigned i = 0; i < count; i++) {
    Record r{};
    std::string name = "record " + std::to_string(i);
    name.copy(r.name.data(), r.name.size() - 1);
    r.number = std::int32_t(i);
    FAU_t addr = db.Alloc(sizeof r);
    db.Write(&r, sizeof r, addr);
    auto v = random_vector();
    if(vix.Insert(addr, v.data()) != 0) { std::cout << "Insert failed\n"; return 1; }
    all.emplace_back(addr, std::move(v));
  }
  std::cout << "Index holds " << vix.Count() << " vectors of " << vix.Dim() << " floats\n";

  double recall_sum = 0;
  const int queries = 20;
  for(int q = 0; q < queries; q++) {
    auto query = random_vector();
    std::array<gxv7Result, k> found{};
    unsigned n = 0;
    vix.Search(query.data(), k, found.data(), n);

    std::vector<std::pair<float, FAU_t>> exact;
    for(const auto &[addr, v] : all) exact.emplace_back(l2(query, v), addr);
    std::ranges::partial_sort(exact, exact.begin() + k);
    std::unordered_set<FAU_t> truth;
    for(const auto &e : exact | std::views::take(k)) truth.insert(e.second);
    auto hits = std::ranges::count_if(std::span(found).first(n),
                                      [&](const gxv7Result &r) { return truth.contains(r.id); });
    recall_sum += double(hits) / k;

    if(q == 0) {                              // Show the first answer
      Record r{};
      db.Read(&r, sizeof r, found[0].id);     // The id is the block address
      std::cout << "Nearest to query 0: " << r.name.data() << " (distance "
                << found[0].distance << ")\n";
    }
  }
  double recall = recall_sum / queries;
  std::cout << "HNSW recall@" << k << " over " << queries << " queries: " << recall << "\n";
  vix.Close();
  db.Close();
  fs::remove(data); fs::remove(index);
  return recall >= 0.8 ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
