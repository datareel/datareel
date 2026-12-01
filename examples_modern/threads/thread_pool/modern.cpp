// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_threads/thread_pool/testprog.cpp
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
 
Modern equivalent of the thread pool example. The standard library has
no thread pool class (std::async may or may not use one), so this is
the usual small pool: a fixed set of std::thread workers, a queue of
std::function tasks protected by a std::mutex, and a
std::condition_variable to wake the workers. submit() returns a
std::future for the task's result, which replaces JoinThread(pool).
The destructor stops and joins the workers, so there is nothing to
destroy or rebuild by hand.
*/
// ----------------------------------------------------------- // 
#include <condition_variable>
#include <functional>
#include <future>
#include <iostream>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <vector>

class ThreadPool {
public:
  explicit ThreadPool(unsigned n) {
    for(unsigned i = 0; i < n; i++) workers_.emplace_back([this] { run(); });
  }
  ~ThreadPool() {
    {
      std::lock_guard<std::mutex> lock(m_);
      stopping_ = true;
    }
    cv_.notify_all();
    for(auto &w : workers_) w.join();
  }
  ThreadPool(const ThreadPool &) = delete;
  ThreadPool &operator=(const ThreadPool &) = delete;

  template <class F>
  auto submit(F f) -> std::future<std::invoke_result_t<F>> {
    using R = std::invoke_result_t<F>;
    auto task = std::make_shared<std::packaged_task<R()>>(std::move(f));
    std::future<R> result = task->get_future();
    {
      std::lock_guard<std::mutex> lock(m_);
      tasks_.emplace([task] { (*task)(); });
    }
    cv_.notify_one();
    return result;
  }

private:
  void run() {
    for(;;) {
      std::function<void()> task;
      {
        std::unique_lock<std::mutex> lock(m_);
        cv_.wait(lock, [this] { return stopping_ || !tasks_.empty(); });
        if(stopping_ && tasks_.empty()) return;
        task = std::move(tasks_.front());
        tasks_.pop();
      }
      task();
    }
  }
  std::vector<std::thread> workers_;
  std::queue<std::function<void()>> tasks_;
  std::mutex m_;
  std::condition_variable cv_;
  bool stopping_ = false;
};

int main()
{
  const unsigned NUM_WORKERS = 4;
  const unsigned NUM_TASKS = 10;
  std::mutex out;

  {
    ThreadPool pool(NUM_WORKERS);
    std::vector<std::future<unsigned>> results;
    for(unsigned i = 0; i < NUM_TASKS; i++) {
      results.push_back(pool.submit([i, &out] {
        std::lock_guard<std::mutex> lock(out);
        std::cout << "Executing worker task: " << i << "\n";
        return i * i;
      }));
    }
    unsigned sum = 0;
    for(auto &r : results) sum += r.get(); // Wait for every task
    std::cout << "Sum of the results: " << sum << "\n";
    std::cout << "Destroying the thread pool...\n";
  } // ~ThreadPool() joins the workers

  std::cout << "Exiting...\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
