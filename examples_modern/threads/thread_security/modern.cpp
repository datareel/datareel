// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/thread_security/testprog.cpp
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
 
Modern equivalent of the 6.4.1 thread checks. The legacy program checks
that gxThread reports the right state, keeps a cancel, sleeps for the
time asked and that gxCondition::ConditionTimedWait() waits for the time
asked. This program checks the same properties of the standard library
calls that replace them:

  state     A std::thread is joinable as soon as its constructor returns.
  cancel    A stop requested at once on a std::jthread is seen by the
            thread (stop_requested()) and the request is kept.
  sleep     std::this_thread::sleep_for() sleeps at least the time asked.
  timedwait std::condition_variable::wait_for() with no notify waits at
            least the time asked, including a part of a second written
            in nanoseconds that is one second or more.

The standard clocks used here are steady_clock (monotonic), so a change
of the system time does not change the waits.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stop_token>
#include <thread>

using namespace std::chrono;

static int failures = 0;

static void check(bool ok, const char *what)
{
  std::cout << (ok ? "PASS: " : "FAIL: ") << what << "\n";
  if(!ok) failures++;
}

static double elapsed_ms(steady_clock::time_point start)
{
  return duration<double, std::milli>(steady_clock::now() - start).count();
}

int main()
{
  // state
  {
    std::thread t([] {});
    check(t.joinable(), "state: joinable after the constructor returns");
    t.join();
    check(!t.joinable(), "state: not joinable after join()");
  }

  // cancel
  {
    bool seen = false;
    std::jthread t([&seen](std::stop_token st) {
      while(!st.stop_requested()) std::this_thread::yield();
      seen = true;
    });
    t.request_stop();
    t.join();
    check(seen, "cancel: stop seen by the thread");
    check(t.get_stop_token().stop_requested(), "cancel: request kept");
  }

  // sleep
  {
    auto start = steady_clock::now();
    std::this_thread::sleep_for(milliseconds(200));
    check(elapsed_ms(start) >= 200.0, "sleep: sleep_for(200ms)");
    start = steady_clock::now();
    std::this_thread::sleep_for(microseconds(150000));
    check(elapsed_ms(start) >= 150.0, "sleep: sleep_for(150000us)");
    start = steady_clock::now();
    std::this_thread::sleep_for(nanoseconds(120000000));
    check(elapsed_ms(start) >= 120.0, "sleep: sleep_for(120000000ns)");
  }

  // timedwait
  {
    std::mutex m;
    std::condition_variable cv;
    std::unique_lock<std::mutex> lock(m);
    auto start = steady_clock::now();
    cv.wait_for(lock, milliseconds(250), [] { return false; });
    check(elapsed_ms(start) >= 250.0, "timedwait: wait_for(250ms)");
    start = steady_clock::now();
    cv.wait_for(lock, nanoseconds(1100000000), [] { return false; });
    check(elapsed_ms(start) >= 1100.0, "timedwait: wait_for(1100000000ns)");
  }

  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
