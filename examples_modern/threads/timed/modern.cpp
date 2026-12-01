// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++14 or later (built with each standard from C++14 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/timed/testprog.cpp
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
 
Modern equivalent of the timed example. std::this_thread::sleep_for()
with std::chrono durations replaces sSleep(), mSleep(), uSleep() and
nSleep(): one function, and the unit is part of the type, so 1s, 1000ms
and 1000000us are the same duration (the literals are C++14; in C++11
write std::chrono::seconds(1)). The thread's message is passed to the
thread as an argument instead of a public char * member.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

using namespace std::chrono_literals;

int main()
{
  auto entry = [](const std::string &message) {
    std::cout << "\n" << message << "\n";
  };
  std::thread(entry, "Test message 1").join();
  std::thread(entry, "Test message 2").join();

  std::cout << "\nTesting the std::chrono sleep durations...\n";
  auto timed = [](const char *what, auto d) {
    auto start = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(d);
    auto took = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - start);
    std::cout << "Slept for " << what << " (" << took.count() << " us)\n";
  };
  timed("1s", 1s);
  timed("1000ms", 1000ms);
  timed("1000000us", 1000000us);
  timed("100us", 100us);
  timed("1000000000ns", 1000000000ns);
  timed("100ns", 100ns);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
