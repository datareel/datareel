// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: fuzz_stream.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: POSIX (Linux, UNIX)
// Legacy Program: examples_socket/stream_fuzz/fuzz_stream.cpp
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
 
Modern equivalent of the libFuzzer target for the gxStream peer data:
the fuzz input is what a peer sends over a socket pair (closed after
the input), and the reader in common/block_frame.h must return good
blocks or nothing, never crash, hang or allocate more than its maximum.
The input arrives as a std::span; the writer runs in a std::jthread so
inputs larger than the socket buffer cannot deadlock.

Build as a libFuzzer target (clang):
  clang++ -std=c++20 -fsanitize=fuzzer,address,undefined \
          -DMODERN_LIBFUZZER fuzz_stream.cpp -o fuzz_stream
Without -DMODERN_LIBFUZZER a main() feeds it random and mutated inputs
from std::mt19937.
*/
// ----------------------------------------------------------- // 
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <span>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "../common/block_frame.h"

using namespace block_frame;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
  int fd[2];
  if(::socketpair(AF_UNIX, SOCK_STREAM, 0, fd) != 0) return 0;
  std::span<const std::byte> in(reinterpret_cast<const std::byte *>(data), size);
  std::jthread writer([fd, in] { write_all(fd[0], in); ::close(fd[0]); });
  std::size_t total = 0;
  while(auto block = read_block(fd[1], 64 * 1024)) {
    total += block->size();
    if(total > size) std::abort();             // Cannot read more than was sent
  }
  writer.join();
  ::close(fd[1]);
  return 0;
}

#if !defined(MODERN_LIBFUZZER)
int main(int argc, char **argv)
{
  int runs = argc > 1 ? std::atoi(argv[1]) : 5000;
  std::mt19937 gen(73);
  std::uniform_int_distribution<int> byte(0, 255), len(0, 64);
  for(int r = 0; r < runs; r++) {
    std::vector<std::uint8_t> in;
    // Half the inputs start with a good header and a random length
    if(r % 2 == 0) {
      std::uint32_t h[2] = {to_little(magic), to_little(std::uint32_t(gen()))};
      if(r % 4 == 0) h[1] = to_little(std::uint32_t(len(gen)));
      auto *p = reinterpret_cast<const std::uint8_t *>(h);
      in.assign(p, p + 8);
    }
    for(int n = len(gen); n > 0; n--) in.push_back(std::uint8_t(byte(gen)));
    LLVMFuzzerTestOneInput(in.data(), in.size());
  }
  std::cout << "fuzz_stream: " << runs << " peer inputs, no failures\n";
  return 0;
}
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
