// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++11 or later (built with each standard from C++11 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/deadlock_posix_testing/testprog.cpp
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
 
Modern equivalent of the POSIX robust mutex test. std::mutex has no
robust (owner died) mode, so a robust mutex stays a POSIX object, but it
can be wrapped in a small RAII class with the standard Lockable
interface (lock, unlock, try_lock). std::lock_guard then works with it,
and EOWNERDEAD is handled in one place.

Linux and other POSIX systems only (pthread_mutex_consistent is POSIX
2008; the legacy program used the older _np names).
*/
// ----------------------------------------------------------- // 
#include <cerrno>
#include <iostream>
#include <mutex>
#include <pthread.h>
#include <system_error>
#include <thread>
#include <vector>

class RobustMutex { // Meets the standard Lockable requirements
public:
  RobustMutex() {
    pthread_mutexattr_t ma;
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_PRIVATE);
    pthread_mutexattr_setrobust(&ma, PTHREAD_MUTEX_ROBUST);
    int rv = pthread_mutex_init(&m_, &ma);
    pthread_mutexattr_destroy(&ma);
    if(rv != 0) throw std::system_error(rv, std::generic_category());
  }
  ~RobustMutex() { pthread_mutex_destroy(&m_); }
  RobustMutex(const RobustMutex &) = delete;
  RobustMutex &operator=(const RobustMutex &) = delete;

  void lock() {
    int rv = pthread_mutex_lock(&m_);
    if(rv == EOWNERDEAD) {
      owner_died_ = true;
      rv = pthread_mutex_consistent(&m_); // We now own the lock
    }
    if(rv != 0) throw std::system_error(rv, std::generic_category());
  }
  void unlock() { pthread_mutex_unlock(&m_); }
  bool try_lock() { return pthread_mutex_trylock(&m_) == 0; }

  // True once after a lock that recovered from a dead owner
  bool owner_died() { bool d = owner_died_; owner_died_ = false; return d; }

private:
  pthread_mutex_t m_;
  bool owner_died_ = false;
};

namespace {
RobustMutex mtx;
int value = 0;
}

void worker(int tid)
{
  if(tid == 2) {
    // Simulate a thread that ends while it holds the mutex. With a
    // lock_guard this cannot happen, so it calls lock() by hand.
    mtx.lock();
    return;
  }
  std::lock_guard<RobustMutex> lock(mtx);
  if(mtx.owner_died())
    std::cout << "In thread " << tid
              << " mutex owner is dead, took ownership\n";
  std::cout << "Thread " << tid << " accessing shared resource\n";
  value++;
}

int main()
{
  const int NUM_THREADS = 5;
  for(int test = 1; test <= 3; test++) {
    std::cout << "Test number " << test << "\n";
    std::vector<std::thread> threads;
    for(int i = 0; i < NUM_THREADS; i++) threads.emplace_back(worker, i);
    for(auto &t : threads) t.join();
    std::cout << "Final value = " << value << "\n\n";
    value = 0;
  }
  // If thread 2 of the last test was the last to lock, its lock is
  // still held by a dead thread: lock() recovers it.
  mtx.lock();
  if(mtx.owner_died()) std::cout << "Recovered the lock left by thread 2\n";
  mtx.unlock();
  std::cout << "Exiting program\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
