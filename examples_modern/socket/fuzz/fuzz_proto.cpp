// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: fuzz_proto.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/fuzz/fuzz_proto.cpp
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
 
Modern equivalent of the libFuzzer targets for the 6.x HTTP, URL,
SMTP, POP3 and FTP readers, aimed at the modern parsers in
common/proto_parse.h: every input must give a value or a refusal,
never a crash or a read out of bounds. The input is a
std::string_view over the fuzzer's bytes; the first byte picks the
parser.

Build as a libFuzzer target (clang):
  clang++ -std=c++20 -fsanitize=fuzzer,address,undefined \
          -DMODERN_LIBFUZZER fuzz_proto.cpp -o fuzz_proto
Without -DMODERN_LIBFUZZER a main() feeds it random inputs built from
protocol-like characters (std::mt19937).
*/
// ----------------------------------------------------------- // 
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <string_view>

#include "../common/proto_parse.h"

using namespace proto_parse;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
  if(size == 0) return 0;
  std::string_view in(reinterpret_cast<const char *>(data) + 1, size - 1);
  switch(data[0] % 4) {
    case 0: {
      auto r = smtp_reply(in);
      if(r && r->length > in.size()) std::abort();   // Never past the input
      break;
    }
    case 1: {
      auto a = normalize_address(in);
      if(a && a->find_first_of("\r\n ") != std::string::npos) std::abort();
      break;
    }
    case 2: {
      auto p = pasv_port(in);
      if(p && (*p < 1 || *p > 65535)) std::abort();
      break;
    }
    default:
      (void)http_header(in, 4096);
  }
  return 0;
}

#if !defined(MODERN_LIBFUZZER)
int main(int argc, char **argv)
{
  int runs = argc > 1 ? std::atoi(argv[1]) : 50000;
  const std::string alphabet = "0123456789 -,()<>@:\r\nHTTP/1.0abcxyzOK";
  std::mt19937 gen(99);
  std::uniform_int_distribution<std::size_t> pick(0, alphabet.size() - 1), len(0, 80);
  std::uniform_int_distribution<int> which(0, 3);
  std::string in;
  for(int r = 0; r < runs; r++) {
    in.assign(1, char(which(gen)));
    for(std::size_t n = len(gen); n > 0; n--) in += alphabet[pick(gen)];
    LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t *>(in.data()), in.size());
  }
  std::cout << "fuzz_proto: " << runs << " random inputs, no failures\n";
  return 0;
}
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
