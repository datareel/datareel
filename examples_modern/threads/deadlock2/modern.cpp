// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/deadlock2/testprog.cpp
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
 
Modern equivalent of deadlock2, where the application recovers a mutex
whose owner died (gxMUTEX_OWNERDEAD_ERROR, MakeConsistent()). Inside one
process, RAII locks make an abandoned mutex impossible (see deadlock1).
What an application can still do is refuse to wait forever:
std::timed_mutex::try_lock_for() gives up after a timeout, and the
caller decides what to do. A lock that has to survive a crashed
process (a mutex in shared memory) still needs the platform API: a
POSIX robust mutex, see deadlock_posix_testing.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

using namespace std::chrono;

namespace {
std::timed_mutex mtx;
int value = 0;
}

void worker(int num)
{
  std::unique_lock<std::timed_mutex> lock(mtx, std::defer_lock);
  if(!lock.try_lock_for(milliseconds(500))) {
    std::cout << "Lock failed for " << num << " (timed out)\n";
    return;
  }
  if(num == 3) {
    // Hold the lock for longer than the others will wait, to show
    // the timeout path. The lock is still released on return.
    std::this_thread::sleep_for(milliseconds(800));
    return;
  }
  std::cout << "Thread " << num << " accessing shared resource\n";
  value++;
  std::cout << "Thread " << num << " releasing shared resource\n";
}

int main()
{
  const int NUM_THREADS = 10;
  std::vector<std::thread> threads;

  std::cout << "\nCreate " << NUM_THREADS << " threads\n";
  for(int i = 0; i < NUM_THREADS; i++) {
    threads.emplace_back(worker, i);
    if(i == 3) std::this_thread::sleep_for(milliseconds(50));
  }
  for(auto &t : threads) t.join();

  std::cout << "Final value = " << value << "\n\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
