// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/specific/testprog.cpp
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
 
Modern equivalent of the thread-specific data example. The C++11
thread_local storage class replaces gxThreadKey, ThreadKeyCreate(),
ThreadSetSpecific(), ThreadGetSpecific() and ThreadKeyDelete(). Each
thread has its own copy of a thread_local variable, constructed in that
thread and destroyed when the thread ends, so nothing is new'd, cast
from void * or deleted by hand.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

struct ThreadSpecificData {
  int value1 = 0;
  int value2 = 0;
  int object_id = 0;
};

thread_local ThreadSpecificData tls; // One per thread
std::mutex out;

void bar()
{
  std::lock_guard<std::mutex> lock(out);
  std::cout << "Thread: " << tls.object_id << " entering bar(), "
            << "threadSpecific data = " << tls.value1 << ' ' << tls.value2
            << "\n";
}

void foo()
{
  {
    std::lock_guard<std::mutex> lock(out);
    std::cout << "Thread: " << tls.object_id << " entering foo(), "
              << "threadSpecific data = " << tls.value1 << ' ' << tls.value2
              << "\n";
  }
  bar();
}

void entry(int i)
{
  tls.value1 = i;          // ThreadSetSpecific(): just assign
  tls.value2 = (i + 1) * 2;
  tls.object_id = i + 1;
  {
    std::lock_guard<std::mutex> lock(out);
    std::cout << "Entering thread: " << tls.object_id << "\n";
  }
  foo();
  std::lock_guard<std::mutex> lock(out);
  std::cout << "Thread: " << tls.object_id << " exiting\n";
}

int main()
{
  const int NUM_THREADS = 2;
  std::vector<std::thread> threads;
  std::cout << "Creating " << NUM_THREADS << " threads\n";
  for(int i = 0; i < NUM_THREADS; i++) threads.emplace_back(entry, i);
  for(auto &t : threads) t.join();
  std::cout << "main() has its own copy: " << tls.value1 << ' '
            << tls.value2 << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
