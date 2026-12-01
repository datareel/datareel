// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: block_frame.h
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: C++ standard library only
// Platforms: Portable C++ (tested on Linux)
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
 
Length-prefixed blocks over a stream socket, written the modern way,
for the socket_cache, stream_security and stream_fuzz examples. A
block is an 8-byte header (a 4-byte magic number and a 4-byte length,
both little-endian on the wire) followed by the data.

- The byte order is fixed with C++20 std::endian and a byteswap helper,
  not by hoping both ends are the same machine.
- read_block() checks the length against a maximum BEFORE it allocates,
  and reads into a std::vector, so a peer cannot make the program
  allocate gigabytes or write past a buffer (the gxStream bugs the
  6.3 security sweep fixed).
- The I/O functions take std::span, so they work with any contiguous
  bytes and always know the size.
- Errors come back as std::optional (empty) or a bool, never as a
  negative length.

POSIX descriptors (send/recv); MSG_NOSIGNAL keeps a write to a closed
peer from raising SIGPIPE on Linux.
*/
// ----------------------------------------------------------- // 
#ifndef MODERN_BLOCK_FRAME_H
#define MODERN_BLOCK_FRAME_H

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>
#include <sys/socket.h>

namespace block_frame {

constexpr std::uint32_t magic = 0x67784231;     // "gxB1"
constexpr std::size_t header_size = 8;

constexpr std::uint32_t to_little(std::uint32_t v)
{
  if constexpr(std::endian::native == std::endian::little) return v;
  else return ((v & 0xff) << 24) | ((v & 0xff00) << 8) | ((v >> 8) & 0xff00) | (v >> 24);
}

inline bool write_all(int fd, std::span<const std::byte> data)
{
  while(!data.empty()) {
    ssize_t n = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
    if(n <= 0) return false;
    data = data.subspan(std::size_t(n));
  }
  return true;
}

inline bool read_all(int fd, std::span<std::byte> data)
{
  while(!data.empty()) {
    ssize_t n = ::recv(fd, data.data(), data.size(), 0);
    if(n <= 0) return false;                    // Closed or error
    data = data.subspan(std::size_t(n));
  }
  return true;
}

inline bool write_block(int fd, std::span<const std::byte> data)
{
  if(data.size() > 0xffffffffu) return false;
  std::array<std::uint32_t, 2> hdr = {to_little(magic), to_little(std::uint32_t(data.size()))};
  return write_all(fd, std::as_bytes(std::span(hdr))) && write_all(fd, data);
}

// One block, or nothing if the header is bad, the length is over
// max_len, or the peer closes early.
inline std::optional<std::vector<std::byte>> read_block(int fd, std::size_t max_len)
{
  std::array<std::uint32_t, 2> hdr{};
  if(!read_all(fd, std::as_writable_bytes(std::span(hdr)))) return std::nullopt;
  if(to_little(hdr[0]) != magic) return std::nullopt;
  std::size_t len = to_little(hdr[1]);
  if(len > max_len) return std::nullopt;        // Checked before allocating
  std::vector<std::byte> data(len);
  if(!read_all(fd, data)) return std::nullopt;
  return data;
}

} // namespace block_frame

#endif // MODERN_BLOCK_FRAME_H
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
