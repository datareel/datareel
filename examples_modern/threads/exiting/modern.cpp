// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/exiting/testprog.cpp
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
 
Modern equivalent of the exiting example. A thread's result comes back
through a std::future: std::async() runs the function and get() returns
its value or rethrows its exception. gxThread::ExitThread(thread, code)
and GetThreadExitCode() become "return code" and future.get(); an error
can be an exception instead of a magic exit code.
*/
// ----------------------------------------------------------- // 
#include <future>
#include <iostream>
#include <stdexcept>

enum class ThreadResult { Pass, Fail };

ThreadResult entry(bool err_condition)
{
  std::cout << "Executing thread\n";
  if(err_condition) {
    std::cout << "Reached error condition!\n";
    return ThreadResult::Fail; // ExitThread(thread, THREADFAIL)
  }
  std::cout << "Exiting the thread with no errors reported\n";
  return ThreadResult::Pass;
}

void check_exit_code(std::future<ThreadResult> &f)
{
  std::cout << "Checking the thread's status\n";
  try {
    ThreadResult r = f.get(); // Joins the thread
    std::cout << (r == ThreadResult::Pass ? "The thread passed\n"
                                          : "The thread failed\n");
  }
  catch(const std::exception &e) { // An exception thrown in the thread
    std::cout << "The thread threw: " << e.what() << "\n";
  }
  std::cout << "\n";
}

int main()
{
  auto f1 = std::async(std::launch::async, entry, false);
  check_exit_code(f1);

  auto f2 = std::async(std::launch::async, entry, true); // Error condition
  check_exit_code(f2);

  auto f3 = std::async(std::launch::async, []() -> ThreadResult {
    std::cout << "Executing thread\n";
    throw std::runtime_error("error reported with an exception");
  });
  check_exit_code(f3);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
