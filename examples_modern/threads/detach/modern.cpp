// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/detach/testprog.cpp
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
 
Modern equivalent of the detach example. std::thread::detach() replaces
gxTHREAD_TYPE_DETACHED. A detached thread cannot be joined, so the
legacy program sleeps and hopes the threads are done. C++20 std::latch
lets main() wait until every detached thread has counted down, which
is exact. Errors from thread creation are std::system_error exceptions
instead of GetThreadError() codes.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <latch>
#include <mutex>
#include <system_error>
#include <thread>

int main()
{
  const unsigned NUM_THREADS = 10;
  std::latch done(NUM_THREADS);
  std::mutex out; // Keeps each line in one piece

  std::cout << "Creating " << NUM_THREADS << " threads\n";
  for(unsigned i = 0; i < NUM_THREADS; i++) {
    try {
      std::thread([i, &done, &out] {
        {
          std::lock_guard<std::mutex> lock(out);
          std::cout << "Executing thread: " << i << ", detached\n";
        }
        done.count_down(); // Last use of shared state in this thread
      }).detach();
    }
    catch(const std::system_error &e) {
      std::cout << "Could not create thread " << i << ": " << e.what() << "\n";
      done.count_down();
    }
  }

  std::cout << "Waiting for the all threads to finish...\n";
  done.wait(); // Instead of sSleep(3)
  std::cout << "Exiting...\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
