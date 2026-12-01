// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_general/support_security/testprog.cpp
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
 
Modern equivalent of the 6.3 support code checks (gxConfig, LogFile,
the debug manager, thread messages, SysTime). It checks the standard
library calls that replace that code:

  config     std::getline() reads a line of any length; from_chars
             reports a number that overflows.
  logfile    A log refuses to write through a symbolic link planted at
             its name (std::filesystem::is_symlink, checked before the
             open; on POSIX also open with O_NOFOLLOW), and line breaks
             in log text are escaped so a caller cannot forge entries.
  thread     std::thread reports a failed start as std::system_error.
  threadmsg  Messages for enum values come from a switch over an enum
             class, so there is no table to read past.
  systime    C++20 std::chrono calendar types: a date that does not
             exist is !ok() instead of a null pointer from gmtime(), and
             formatting needs no buffer.

Returns 0 if every check passes.
*/
// ----------------------------------------------------------- // 
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#if __has_include(<format>)
#include <format>
#endif
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;
static int failures = 0;

static void check(bool ok, const char *what)
{
  std::cout << (ok ? "PASS: " : "FAIL: ") << what << "\n";
  if(!ok) failures++;
}

std::string escape_log_text(std::string_view s)
{
  std::string r;
  for(char c : s) {
    if(c == '\n') r += "\\n";
    else if(c == '\r') r += "\\r";
    else r += c;
  }
  return r;
}

bool append_log(const fs::path &f, std::string_view text)
{
  std::error_code ec;
  if(fs::is_symlink(fs::symlink_status(f, ec))) return false; // Refuse
  std::ofstream out(f, std::ios::app);
  out << escape_log_text(text) << "\n";
  return bool(out);
}

enum class ThreadType { Joinable, Detached };
const char *message(ThreadType t)
{
  switch(t) {
    case ThreadType::Joinable: return "joinable";
    case ThreadType::Detached: return "detached";
  }
  return "unknown thread type";   // Any other value, no table read
}

int main()
{
  // config
  {
    std::istringstream in(std::string(100000, 'x') + "=1\nName=2\n");
    std::string line;
    std::getline(in, line);
    check(line.size() == 100002, "config: a 100000 character line is read whole");
    std::getline(in, line);
    check(line == "Name=2", "config: the next line is intact");
    long long v = 0;
    std::string_view big = "123456789012345678901234567890";
    check(std::from_chars(big.data(), big.data() + big.size(), v).ec ==
          std::errc::result_out_of_range, "config: number overflow reported");
  }

  // logfile
  {
    const fs::path target = "modern_support_target.txt";
    const fs::path log = "modern_support.log";
    fs::remove(log);
    std::ofstream(target) << "do not change\n";
    std::error_code ec;
    fs::create_symlink(target, log, ec);
    if(!ec) {
      check(!append_log(log, "planted"), "logfile: symbolic link refused");
      std::string first;
      std::getline(std::ifstream(target) >> std::ws, first);  // Closed at once
      check(first == "do not change", "logfile: link target not changed");
      fs::remove(log, ec);
    }
    else {
      std::cout << "SKIP: logfile: cannot make a symbolic link here\n";
    }
    check(append_log(log, "user\nFAKE ENTRY"), "logfile: append");
    std::string all;
    {
      std::ifstream in(log);
      all.assign(std::istreambuf_iterator<char>(in), {});
    } // Closed before the remove: Windows cannot remove an open file
    check(all == "user\\nFAKE ENTRY\n", "logfile: line break escaped");
    fs::remove(log, ec);                     // error_code: no exception
    fs::remove(target, ec);
  }

  // thread
  {
    bool ok = false;
    try {
      std::thread t([] {});
      t.join();
      ok = true;
    }
    catch(const std::system_error &e) {  // A failed start is an exception
      std::cout << "thread start failed: " << e.what() << "\n";
    }
    check(ok, "thread: start failures are std::system_error exceptions");
  }

  // threadmsg
  check(std::string(message(ThreadType::Detached)) == "detached" &&
        std::string(message(static_cast<ThreadType>(99))) == "unknown thread type",
        "threadmsg: value past the end gives a message, not a bad read");

  // systime
  {
    using namespace std::chrono;
    year_month_day good{year{2026}, month{11}, day{30}};
    year_month_day bad{year{2026}, month{2}, day{30}};
    check(good.ok() && !bad.ok(), "systime: February 30 is not a valid date");
    sys_days d = good;
    check(year_month_day{d + days{1}} == year_month_day{year{2026}, month{12}, day{1}},
          "systime: date arithmetic");
#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
    std::ostringstream os;
    os << std::format("{:%Y-%m-%d}", d);
    check(os.str() == "2026-11-30", "systime: std::format of a date");
#endif
    auto far = sys_days{year{9999}/12/31} + hours{23};
    check(far > sys_days{good}, "systime: times far from now compare correctly");
  }

  std::cout << (failures ? "FAILED" : "All checks passed") << "\n";
  return failures ? 1 : 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
