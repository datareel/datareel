// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/stack/testprog.cpp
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
 
Modern equivalent of the stack size example. std::thread cannot set a
stack size (the C++ standard has no thread attributes; std::jthread
does not add them). A program that needs a bigger or smaller stack
still uses the platform call. This program keeps that in one small
function that runs any std::function on a POSIX thread with the stack
size asked, and returns a std::thread-like joinable object. On Windows
the same is done with the stack size argument of _beginthreadex().
*/
// ----------------------------------------------------------- // 
#include <functional>
#include <iostream>
#include <memory>
#include <system_error>
#include <vector>
#if defined(__unix__)
#include <limits.h>
#include <pthread.h>
#endif

#if defined(__unix__)
class SizedThread {
public:
  SizedThread(std::size_t stack_size, std::function<void()> fn)
    : fn_(new std::function<void()>(std::move(fn))) {
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    const std::size_t min_size = PTHREAD_STACK_MIN;
    if(stack_size < min_size) stack_size = min_size;
    pthread_attr_setstacksize(&attr, stack_size);
    int rv = pthread_create(&tid_, &attr, &SizedThread::run, fn_.get());
    pthread_attr_destroy(&attr);
    if(rv != 0) throw std::system_error(rv, std::generic_category());
    joinable_ = true;
  }
  SizedThread(const SizedThread &) = delete;
  SizedThread &operator=(const SizedThread &) = delete;
  SizedThread(SizedThread &&o) noexcept
    : tid_(o.tid_), fn_(std::move(o.fn_)), joinable_(o.joinable_) {
    o.joinable_ = false;
  }
  ~SizedThread() { join(); }
  void join() { if(joinable_) { pthread_join(tid_, nullptr); joinable_ = false; } }

private:
  static void *run(void *p) {
    (*static_cast<std::function<void()> *>(p))();
    return nullptr;
  }
  pthread_t tid_{};
  std::unique_ptr<std::function<void()>> fn_;
  bool joinable_ = false;
};
#endif

int main()
{
#if defined(__unix__)
  const unsigned NUM_THREADS = 10;
  const std::size_t ssize = 4096 * 5; // Min size under POSIX is 16K
  std::cout << "Creating " << NUM_THREADS << " threads\n";
  std::cout << "New stack size per thread = " << ssize << "\n";
  for(unsigned i = 0; i < NUM_THREADS; i++) {
    SizedThread t(ssize, [i] {
      pthread_attr_t attr;
      std::size_t size = 0;
      pthread_getattr_np(pthread_self(), &attr); // GNU extension
      pthread_attr_getstacksize(&attr, &size);
      pthread_attr_destroy(&attr);
      std::cout << "Executing thread: " << i << ", Stack Size: " << size
                << "\n";
    });
    t.join(); // Keep the output in order
  }
  std::cout << "Exiting...\n";
#else
  std::cout << "This example uses POSIX threads; see the comments.\n";
#endif
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
