// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: DataReel 6.4.2
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_database/journal/testprog.cpp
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
 
Modern equivalent of the page cache and journal tests, as an example
of the modern way to use gxdJournal. The legacy program calls Begin(),
then Commit() or Rollback() by hand on each path. Here a small RAII
Transaction class begins in its constructor, commits only when commit()
is called, and rolls back in its destructor otherwise, so an early
return or an exception can never leave a half-done batch. The checks
match the legacy "commit" and "rollback" tests: committed records are
in the files after a reopen without the journal, and a rolled back
batch leaves nothing behind. Errors are exceptions with the library's
message.
*/
// ----------------------------------------------------------- // 
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "gxdbase.h"
#include "gxdjrnl.h"

namespace fs = std::filesystem;

void check(gxDatabaseError err, const char *what)
{
  if(err != gxDBASE_NO_ERROR)
    throw std::runtime_error(std::string(what) + ": " + gxDatabaseExceptionMessage(err));
}

class Transaction {                      // RAII: commit or roll back
public:
  explicit Transaction(gxdJournal &j) : j_(j) { check(j_.Begin(), "begin"); }
  Transaction(const Transaction &) = delete;
  Transaction &operator=(const Transaction &) = delete;
  void commit(bool durable = true) { check(j_.Commit(durable ? 1 : 0), "commit"); done_ = true; }
  ~Transaction() { if(!done_) j_.Rollback(); } // Never throws
private:
  gxdJournal &j_;
  bool done_ = false;
};

FAU_t count_objects(gxDatabase &db)
{
  FAU_t n = 0;
  for(FAU_t a = db.FindFirstObject(); a; a = db.FindNextObject(a)) n++;
  return n;
}

void add_records(gxDatabase &db, int first, int count)
{
  for(int i = first; i < first + count; i++) {
    std::array<char, 32> rec{};
    std::string text = "record " + std::to_string(i);
    text.copy(rec.data(), rec.size() - 1);
    FAU_t a = db.Alloc(__ULWORD__(rec.size()));
    check(db.Write(rec.data(), __ULWORD__(rec.size()), a), "write");
  }
}

int main()
{
  const fs::path data = "modern_journal.gxd", jnl = "modern_journal.jnl";
  fs::remove(data); fs::remove(jnl);
  int failures = 0;
  auto expect = [&failures](bool ok, const char *what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
    if(!ok) failures++;
  };
  try {
    {
      gxdJournal j;
      gxDatabase db;
      check(j.Open(jnl.string().c_str()), "journal open");  // Recover first
      check(db.Create(data.string().c_str()), "create");
      check(j.Attach(&db), "attach");

      { Transaction t(j); add_records(db, 0, 25); t.commit(); }
      { Transaction t(j); add_records(db, 25, 25); t.commit(false); }
      expect(count_objects(db) == 50, "commit: 50 records after two batches");

      { Transaction t(j); add_records(db, 50, 10); }       // No commit()
      expect(count_objects(db) == 50, "rollback: destructor rolled back 10 records");

      try {
        Transaction t(j);
        add_records(db, 60, 5);
        throw std::runtime_error("simulated error in the middle of a batch");
      }
      catch(const std::runtime_error &e) {
        std::cout << "Caught: " << e.what() << "\n";
      }
      expect(count_objects(db) == 50, "rollback: an exception rolled back the batch");

      check(j.Close(), "journal close");                 // Checkpoint
      check(db.Close(), "close");
    }
    expect(!fs::exists(jnl), "private: a clean Close() removes the journal");
    {
      gxDatabase db;                                     // No journal
      check(db.Open(data.string().c_str(), gxDBASE_READONLY), "reopen");
      expect(count_objects(db) == 50, "commit: the records are in the file after a reopen");
    }
  }
  catch(const std::exception &e) {
    std::cout << "Error: " << e.what() << "\n";
    failures++;
  }
  fs::remove(data); fs::remove(jnl);
  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
