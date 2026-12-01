// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/template/testprog.cpp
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
 
Modern equivalent of the template example. The legacy program casts
each argument to void * and back to TYPE * in the thread. std::thread
is already a template: it takes the function and its arguments with
their types, and copies them into the new thread, so no casts are
needed and a wrong type is a compile error. A generic lambda (C++14)
covers every type with one function.
*/
// ----------------------------------------------------------- // 
#include <iostream>
#include <string>
#include <thread>

template <class TYPE>
void entry(TYPE info)
{
  std::cout << "\nExecuting thread: " << info << "\n";
}

int main()
{
  std::thread(entry<int>, 5).join();
  std::thread(entry<char>, 'A').join();
  std::thread(entry<std::string>, "TEST").join(); // No char * casts

  // One generic lambda for every type
  auto print = [](const auto &info) {
    std::cout << "\nExecuting thread: " << info << "\n";
  };
  std::thread(print, 2.5).join();
  std::thread(print, std::string("generic lambda")).join();
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
