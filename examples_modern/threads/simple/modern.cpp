// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/simple/testprog.cpp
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
 
Modern equivalent of the simple gxThread example. A std::thread runs
any callable (here a lambda), so no class has to be derived to get an
entry routine. The exit routine becomes ordinary code at the end of the
lambda, and main() joins the thread instead of sleeping and hoping the
thread has finished.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <thread>

int main()
{
  // gxThread: derive a class, override ThreadEntryRoutine() and
  // ThreadExitRoutine(), call CreateThread(), sSleep(1), delete the
  // gxThread_t pointer. std::thread: pass a callable.
  std::thread t([] {
    std::cout << "\nExecuting thread...\n";
    // What ThreadExitRoutine() did runs when the entry code is done
    std::cout << "Exiting thread...\n\n";
  });

  t.join(); // Wait for the thread; nothing to delete
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
