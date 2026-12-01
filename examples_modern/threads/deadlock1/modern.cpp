// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/deadlock1/testprog.cpp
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
 
Modern equivalent of deadlock1. The legacy program makes threads 3, 4
and 6 return while they hold the mutex, and gxMutex recovers the lock
(a POSIX robust mutex). With std::lock_guard or std::scoped_lock the
unlock is done by a destructor, so a return (or an exception) in the
middle of the critical section cannot leave the mutex locked: the
deadlock cannot happen, and no recovery code is needed.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {
std::mutex mtx;
int value = 0;
}

void worker(int num)
{
  std::scoped_lock lock(mtx);   // C++17; std::lock_guard in C++11

  // The legacy "simulate a deadlock by exiting before unlocking":
  // here the return releases the lock.
  if(num == 3 || num == 4 || num == 6) {
    std::cout << "Thread " << num << " returned early, lock released\n";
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
  // The thread number is copied into the thread: no new int / delete
  for(int i = 0; i < NUM_THREADS; i++) threads.emplace_back(worker, i);
  for(auto &t : threads) t.join();

  std::cout << "Final value = " << value << "\n\n";
  return value == NUM_THREADS - 3 ? 0 : 1;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
