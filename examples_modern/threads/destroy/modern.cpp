// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/destroy/testprog.cpp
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
 
Modern equivalent of the destroy example. A std::thread object owns
its thread: there is no gxThread_t to delete and no DestroyThread().
The rule is that a std::thread must be joined or detached before it is
destroyed (std::terminate() is called otherwise). The thread state that
gxThread_t kept (ThreadStateMessage()) is kept here by the program in a
std::atomic, which is safe to read from another thread.
*/
// ----------------------------------------------------------- // 
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

enum class State { New, Running, Exited };

const char *to_string(State s)
{
  switch(s) {
    case State::New: return "Thread state: new";
    case State::Running: return "Thread state: running";
    case State::Exited: return "Thread state: exited";
  }
  return "Thread state: unknown";
}

int main()
{
  std::atomic<State> state{State::New};

  std::cout << "Creating thread...\n";
  std::thread t([&state] {
    state = State::Running;
    std::cout << "Executing thread...\n";
    state = State::Exited;
  });
  std::cout << to_string(state) << "\n";

  t.join(); // Instead of sSleep(1) and DestroyThread()
  std::cout << to_string(state) << "\n";
  std::cout << "Destroying the thread object...\n";
  return 0; // ~thread() is safe: the thread was joined
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
