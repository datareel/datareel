// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++17 or later (built with each standard from C++17 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/logfile/testprog.cpp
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
 
Modern equivalent of the LogFile test. A log file is a std::ofstream
opened for truncate (OverWrite()) or append; std::chrono::system_clock
gives the time stamp (WriteSysTime(), GetSystemTime()). With C++20
std::format formats the time point directly; in C++17 the time is
converted with std::localtime and printed with std::put_time. The file
is read back with std::getline() (df_GetLine()).

Note: a production log should also do what LogFile does since 6.3:
create the file owner-only and refuse to follow a symbolic link at the
log file name. The standard library has no call for either, so use
open() with O_NOFOLLOW and mode 0600 (POSIX) and wrap the descriptor,
or set std::filesystem::permissions() right after creating the file.
*/
// ----------------------------------------------------------- // 
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#if __has_include(<format>)
#include <format>
#endif

std::string system_time()
{
  auto now = std::chrono::system_clock::now();
#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
  return std::format("{:%Y-%m-%d %H:%M:%S}",
                     std::chrono::floor<std::chrono::seconds>(now));
#else
  std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm_buf{};
#if defined(_WIN32)
  localtime_s(&tm_buf, &t);
#else
  localtime_r(&t, &tm_buf);   // Thread safe, unlike std::localtime
#endif
  std::ostringstream os;
  os << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
  return os.str();
#endif
}

class Log {                    // A small thread safe log
public:
  explicit Log(const std::string &fname, bool append = false)
    : out_(fname, append ? std::ios::app : std::ios::trunc) {}
  explicit operator bool() const { return bool(out_); }
  template <class... Args>
  void write(const Args &...args) {
    std::lock_guard<std::mutex> lock(m_);
    (out_ << ... << args);     // C++17 fold expression
    out_ << "\n";
  }
  void flush() { out_.flush(); }
private:
  std::ofstream out_;
  std::mutex m_;
};

int main()
{
  const std::string fname = "logfile.log";
  std::cout << "Writing to " << fname << " @ " << system_time() << "\n";
  {
    Log log(fname);            // OverWrite()
    if(!log) { std::cout << "Could not write to log file\n"; return 1; }
    log.write("Writing to logfile @ ", system_time());
    std::cout << "Appending 10 entries to " << fname << "\n";
    for(int i = 0; i < 10; i++) log.write("Appending to logfile [", i, "]");
    log.write("Appending string ", 1, " and ", 2);
    log.write("Appending string ", 1.5, ' ', 2.5, " and ", 3.5);
  } // Closed and flushed here

  std::cout << "\nPrinting the logfile to the console\n\n";
  std::ifstream in(fname);
  for(std::string line; std::getline(in, line);) std::cout << line << "\n";
  in.close();
  std::filesystem::remove(fname);
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
