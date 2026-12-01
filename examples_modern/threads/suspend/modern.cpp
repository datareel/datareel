// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/suspend/testprog.cpp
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
 
Modern equivalent of the suspend example. The standard library cannot
suspend another thread (and SuspendThread() on a thread that holds a
lock is a classic deadlock). A thread waits instead: here on a C++20
std::binary_semaphore that main() releases. In C++11 the same is done
with a std::mutex, a std::condition_variable and a bool.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>

using namespace std::chrono_literals;

int main()
{
  std::binary_semaphore resume(0);
  std::atomic<bool> suspended{false};

  std::thread t([&] {
    suspended = true;
    resume.acquire(); // SuspendThread(thread): wait until released
    suspended = false;
    std::cout << "Executing thread...\n";
  });

  std::this_thread::sleep_for(100ms);
  std::cout << (suspended ? "Thread state: suspended\n"
                          : "Thread state: running\n");
  resume.release(); // ResumeThread(thread)
  t.join();
  std::cout << "Thread state: exited\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
