// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/condition/testprog.cpp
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
 
Modern equivalent of the condition variable example. gxMutex and
gxCondition become std::mutex and std::condition_variable. The wait
takes the predicate, so the "while(is_locked) ConditionWait()" loop is
one call and spurious wake ups are handled. std::unique_lock unlocks on
every return path.

The legacy program passes &i (the loop counter) to every thread, so a
thread can print a number another thread also prints. std::thread copies
its arguments, so each thread gets its own number.
*/
// ----------------------------------------------------------- // 
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {
bool is_locked = false;          // Boolean predicate
std::condition_variable cond;    // gxCondition
std::mutex mtx;                  // gxMutex
}

void worker(int num)
{
  std::unique_lock<std::mutex> lock(mtx);   // MutexLock()
  if(is_locked) std::cout << "Thread " << num << " execution blocked...\n";
  cond.wait(lock, [] { return !is_locked; }); // ConditionWait() loop

  is_locked = true;
  // ********** Enter Critical Section ******************* //
  std::cout << "Thread " << num << " accessing shared resource\n";
  std::cout << "Thread " << num << " releasing shared resource\n";
  // ********** Leave Critical Section ******************* //
  is_locked = false;

  cond.notify_one();                        // ConditionSignal()
}                                           // MutexUnlock() by ~unique_lock

int main()
{
  const int NUM_THREADS = 5;
  std::vector<std::thread> threads;

  std::cout << "Create " << NUM_THREADS << " threads\n";
  for(int i = 0; i < NUM_THREADS; i++) threads.emplace_back(worker, i);

  std::cout << "Waiting for all threads before exiting\n";
  for(auto &t : threads) t.join();          // No delete needed

  std::cout << "Exiting program\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
