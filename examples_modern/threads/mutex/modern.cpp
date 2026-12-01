// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/mutex/testprog.cpp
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
 
Modern equivalent of the mutex example. gxMutex becomes std::mutex.
MutexLock()/MutexUnlock() pairs become std::scoped_lock (C++17) or
std::lock_guard (C++11), which unlock in their destructor. main() holds
the lock in a std::unique_lock so it can unlock it before the end of the
scope.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace {
std::mutex mtx;
int sharedData1 = 0;
int sharedData2 = 0;
}

void worker()
{
  std::cout << "Entering thread\n";
  std::scoped_lock lock(mtx);
  std::cout << "Start critical section, holding lock\n";
  ++sharedData1; --sharedData2;
  std::cout << "sharedData1 = " << sharedData1 << ", sharedData2 = "
            << sharedData2 << "\n";
  std::cout << "End critical section, release lock\n";
}

int main()
{
  const int NUMTHREADS = 3;
  std::vector<std::thread> threads;

  std::cout << "Hold Mutex to prevent access to shared data\n";
  std::unique_lock<std::mutex> lock(mtx);
  std::cout << "sharedData1 = " << sharedData1 << ", sharedData2 = "
            << sharedData2 << "\n";

  std::cout << "Create/start threads\n";
  for(int i = 0; i < NUMTHREADS; ++i) threads.emplace_back(worker);

  std::cout << "Wait until we are done with the shared data\n";
  std::this_thread::sleep_for(std::chrono::seconds(1));
  std::cout << "Unlock shared data\n";
  lock.unlock();

  std::cout << "Wait for the threads to complete\n";
  for(auto &t : threads) t.join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
