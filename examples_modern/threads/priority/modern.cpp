// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/priority/testprog.cpp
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
 
Modern equivalent of the priority example. The standard library has no
thread priorities. Two parts of the legacy program map to it:

1. Running work in priority order: a std::priority_queue of tasks,
   taken by a worker thread, highest priority first.
2. The operating system priority of a thread: std::thread gives the
   platform handle with native_handle(), for pthread_setschedparam()
   (POSIX) or SetThreadPriority() (Windows). On Linux a normal
   (SCHED_OTHER) thread has priority 0 and raising it needs privileges,
   so this program only reads it.
*/
// ----------------------------------------------------------- // 
#include <functional>
#include <iostream>
#include <queue>
#include <thread>
#include <vector>
#if defined(__unix__)
#include <pthread.h>
#endif

enum class Priority { Low = 0, Normal = 1, High = 2 };

struct Task {
  Priority priority;
  unsigned id;
  bool operator<(const Task &other) const { // priority_queue: max first
    return priority < other.priority ||
           (priority == other.priority && id > other.id);
  }
};

const char *name(Priority p)
{
  return p == Priority::High ? "high" : p == Priority::Low ? "low" : "normal";
}

int main()
{
  const unsigned NUM_WORKERS = 10;
  std::priority_queue<Task> tasks;
  for(unsigned i = 0; i < NUM_WORKERS; i++) {
    Priority p = Priority::Normal;
    if(i >= NUM_WORKERS - 3) p = Priority::High;
    if(i < 3) p = Priority::Low;
    tasks.push({p, i});
  }

  std::thread worker([&tasks] {
#if defined(__unix__)
    int policy = 0;
    sched_param sp{};
    pthread_getschedparam(pthread_self(), &policy, &sp);
    std::cout << "Worker OS policy " << policy << ", priority "
              << sp.sched_priority << "\n";
#endif
    while(!tasks.empty()) { // Only this thread uses the queue now
      Task t = tasks.top();
      tasks.pop();
      std::cout << "Executing task: " << t.id << ", priority "
                << name(t.priority) << "\n";
    }
  });
  worker.join();
  std::cout << "Exiting...\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
