// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/cancel/testprog.cpp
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
 
Modern equivalent of the cancel example. gxThread::CancelThread() uses
pthread_cancel() (asynchronous cancellation) on POSIX. The standard
library has no forced cancellation: C++20 std::jthread gives each thread
a std::stop_token, and the thread checks it and returns. The cleanup
handler becomes a destructor (RAII), which runs on every way out of the
function. std::jthread also joins in its destructor.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stop_token>
#include <thread>

using namespace std::chrono_literals;

struct Cleanup { // Replaces ThreadCleanupHandler()
  ~Cleanup() { std::cout << "Executing clean up routine...\n\n"; }
};

int main()
{
  bool canceled = false;

  std::jthread t([&canceled](std::stop_token stop) {
    Cleanup cleanup;
    std::mutex m;
    std::condition_variable_any cv;
    std::cout << "\nExecuting thread...\n";
    while(!stop.stop_requested()) {
      std::cout << "Thread: Looping through a long running request\n";
      // Sleep for 1 second, but wake up at once when a stop is requested
      std::unique_lock<std::mutex> lock(m);
      cv.wait_for(lock, stop, 1s, [] { return false; });
    }
    canceled = true;
  });

  std::this_thread::sleep_for(3s); // Wait until the thread must stop
  t.request_stop();                // gxThread::CancelThread()
  t.join();                        // gxThread::JoinThread()

  std::cout << (canceled ? "The thread was canceled\n"
                         : "The thread was not canceled\n");
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
