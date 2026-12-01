// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/message/testprog.cpp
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
 
Modern equivalent of the message example. The standard library keeps
no per-thread status messages; what it gives is std::thread::id
(std::this_thread::get_id()), native_handle() for the platform API and
std::thread::hardware_concurrency(). The object and class IDs and the
exit code that gxThread_t carried are ordinary members of a struct the
program owns, and the thread returns its exit code through a future.
*/
// ----------------------------------------------------------- // 
#include <future>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

const int THREAD_EXIT_CODE = 15;

struct ThreadInfo {        // What gxThread_t carried
  int object_id = 0;       // SetObjectID()
  int class_id = 1500;     // SetClassID()
  std::thread::id tid;     // The standard thread ID
};

std::mutex out;

void print_status(const ThreadInfo &info, const char *where)
{
  std::ostringstream id;
  id << info.tid;
  std::lock_guard<std::mutex> lock(out);
  std::cout << where << ": OID " << info.object_id << ", CID "
            << info.class_id << ", std::thread::id " << id.str() << "\n";
}

int main()
{
  const int NUM_THREADS = 10;
  std::cout << "Hardware threads: " << std::thread::hardware_concurrency()
            << "\n";

  std::vector<std::future<int>> results;
  for(int i = 0; i < NUM_THREADS; i++) {
    results.push_back(std::async(std::launch::async, [i] {
      ThreadInfo info;
      info.object_id = i;
      info.tid = std::this_thread::get_id();
      print_status(info, "Entry");
      print_status(info, "Exit ");
      return THREAD_EXIT_CODE;
    }));
  }
  for(auto &r : results) {
    int code = r.get();
    if(code != THREAD_EXIT_CODE) std::cout << "Bad exit code " << code << "\n";
  }
  std::cout << "All " << NUM_THREADS << " threads returned exit code "
            << THREAD_EXIT_CODE << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
