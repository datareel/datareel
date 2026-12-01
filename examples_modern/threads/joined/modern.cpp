// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/joined/testprog.cpp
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
 
Modern equivalent of the joined example. Each thread returns its exit
code through a std::future (std::async), and future::get() is the join.
The legacy shared counter "thread_count++" is a data race; here it is a
std::atomic<int>.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <future>
#include <iostream>
#include <vector>

const int THREAD_EXIT_CODE = 15;

int main()
{
  std::atomic<int> thread_count{0};
  const int num_threads = 10;
  std::vector<std::future<int>> results;

  for(int i = 0; i < num_threads; i++) {
    results.push_back(std::async(std::launch::async, [&thread_count] {
      std::cout << "Executing thread: " << thread_count++ << "\n";
      return THREAD_EXIT_CODE;
    }));
    results.back().wait(); // Keep the output in order, like sSleep(1)
  }

  for(auto &r : results) {
    if(r.get() != THREAD_EXIT_CODE)
      std::cout << "This thread exited with an error\n";
  }
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
