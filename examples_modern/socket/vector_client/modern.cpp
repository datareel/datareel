// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: modern.cpp
// C++ Standard: C++20 or later (built with each standard from C++20 to C++20)
// Libraries: DataReel 6.4.3 built with the 7.x features (DATAREEL7_FEATURES_DIR)
// Platforms: Portable C++ (tested on Linux)
// Legacy Program: examples_socket/vector_client/testprog.cpp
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
 
Modern equivalent of the vector client example: VECTOR_INFO and
VECTOR_SEARCH on a DataReel 7.x object server over mutual TLS
(gxv7ObjectClient, dr7features.h). The connection settings are one
struct filled from the command line with designated initializers
(C++20), the client is closed by an RAII guard, the query is a
std::vector<float> passed as a std::span, and the results are printed
with a range-for over std::span(results).first(count).

It needs a running 7.x object server and certificates, as the legacy
example does (see examples_socket/vector_client/run_vector_client.sh):
  modern HOST PORT SERVER_NAME CERT KEY CA DB_NAME
With no arguments it prints the usage and exits 0.
*/
// ----------------------------------------------------------- // 
#include <cstdlib>
#include <iostream>
#include <span>
#include <string>
#include <vector>

#include "dr7features.h"

struct Settings {
  std::string host, server_name, cert, key, ca, db;
  int port = 0;
};

int main(int argc, char **argv)
{
  if(argc != 8) {
    std::cout << "Usage: " << argv[0] << " HOST PORT SERVER_NAME CERT KEY CA DB_NAME\n"
              << "(needs a DataReel 7.x object server; see run_vector_client.sh)\n";
    return 0;
  }
  const Settings s{.host = argv[1], .server_name = argv[3], .cert = argv[4], .key = argv[5],
                   .ca = argv[6], .db = argv[7], .port = std::atoi(argv[2])};

  gxv7ObjectClient client;
  struct Close { gxv7ObjectClient &c; ~Close() { c.Close(); } } guard{client};
  if(client.Connect(s.host.c_str(), s.port, s.server_name.c_str(), s.cert.c_str(),
                    s.key.c_str(), s.ca.c_str(), s.db.c_str()) != 0) {
    std::cout << "Connect refused: " << client.Error().c_str() << "\n";
    return 1;
  }
  gxv7VectorInfo info;
  if(client.VectorInfo(info) != 0) { std::cout << client.Error().c_str() << "\n"; return 1; }
  std::cout << "Server vectors: dim " << info.dim << "\n";

  std::vector<float> query(info.dim, 0.5f);
  std::vector<gxv7Result> results(10);
  unsigned count = 0;
  if(client.VectorSearch(std::span(query).data(), unsigned(query.size()), unsigned(results.size()),
                         results.data(), count) != 0) {
    std::cout << client.Error().c_str() << "\n";
    return 1;
  }
  for(const auto &r : std::span(results).first(count))
    std::cout << "id " << r.id << " distance " << r.distance << " file "
              << client.FileName(r.file).c_str() << "\n";
  return 0;
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
