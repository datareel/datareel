# Building and linking DataReel 7

## Requirements

- A C++17 compiler: GCC 8 or later (RHEL 8, 9, 10) or Visual Studio
  2022/2026 (64-bit).
- CMake 3.16 or later.
- TLS: OpenSSL 1.1.1 or later on Linux (`openssl-devel`); on Windows
  Schannel (built in, the default) or OpenSSL 3.x.

## Build the library

```sh
# Linux
sudo dnf install gcc-c++ cmake openssl-devel
cmake -S . -B cmake-build -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build -j
sudo cmake --install cmake-build              # /usr/local
```

```bat
rem Windows, Developer Command Prompt
cmake -S . -B cmake-build -G "Visual Studio 17 2022" -A x64
cmake --build cmake-build --config Release
cmake --install cmake-build --config Release --prefix C:\datareel
rem OpenSSL instead of Schannel:
rem   -DDATAREEL_SSL=OPENSSL -DOPENSSL_ROOT_DIR=C:/openssl64
```

Windows release checks (12/28/2026): build both TLS backends, x64 and
x86, with the examples and tests, and run the Windows test script on
each. `gxssl.cpp` is only compiled in the OpenSSL build, so a
Schannel-only test does not see it.

```bat
rem x64 (64-bit engine) and x86 (32-bit engine), Schannel then OpenSSL
cmake -S . -B b-x64 -A x64
cmake -S . -B b-x86 -A Win32 -DDATAREEL_64BIT_DATABASE=OFF
cmake -S . -B b-x64-ssl -A x64 -DDATAREEL_SSL=OPENSSL -DOPENSSL_ROOT_DIR=C:/openssl64 -DOPENSSL_USE_STATIC_LIBS=TRUE
cmake -S . -B b-x86-ssl -A Win32 -DDATAREEL_64BIT_DATABASE=OFF -DDATAREEL_SSL=OPENSSL -DOPENSSL_ROOT_DIR=C:/openssl32 -DOPENSSL_USE_STATIC_LIBS=TRUE
for %d in (b-x64 b-x86 b-x64-ssl b-x86-ssl) do cmake --build %d --config Release
```

```sh
# Git Bash, for each build folder: CERT_DIR holds the test certificates
# (see the header of tests/run_tests_win.sh); MOCK_PORT is optional.
# BUILD_DIR must be an absolute path: the script changes folder.
for d in b-x64 b-x86 b-x64-ssl b-x86-ssl; do
  tests/run_tests_win.sh "$PWD/$d" Release CERT_DIR [MOCK_PORT]
done
```

Every check must pass, except the 32-bit `vix_test` f16 table check
(KNOWN_ISSUES.md), and the build logs must have no new warnings in
`gxssl.cpp` or the TLS examples.

## Options

| Option | Default | Meaning |
|--------|---------|---------|
| `DATAREEL_SSL` | `OPENSSL` (Linux), `SCHANNEL` (Windows) | TLS backend |
| `DATAREEL_64BIT_DATABASE` | `OFF` | 64-bit file addresses (files over 2 GB). Changes the file format. |
| `DATAREEL_NATIVE_TYPES` | `ON` | Native integer/float types in records and file headers. The library's file headers are written in one layout on every platform since 7.4 beta 4 (old 4-byte layout files are read and written as they are; `gxd_upgrade` converts one), but with `ON` native gx types in an application's own records keep their platform's size (`gxUINT32` is 8 bytes on 64-bit Linux, 4 on Windows): use fixed-width types in records that move. `OFF` uses fixed-size byte-order classes instead. Changes the file format. |
| `DATAREEL_GUI` | `CONSOLE` | `WX` shows errors in wxWidgets message boxes |
| `BUILD_SHARED_LIBS` | `OFF` | Shared library (`libdatareel.so.7`, `datareel.dll`) |
| `DATAREEL_BUILD_EXAMPLES` | `ON` | Examples, utilities, tests and the docs/ai samples |

Pick the two file format options once per project and keep them: a
program can only open files written with the same settings.

## Use it from your project

```cmake
cmake_minimum_required(VERSION 3.16)
project(myapp CXX)
set(CMAKE_CXX_STANDARD 17)
find_package(DataReel 7 REQUIRED)         # after cmake --install
# or: add_subdirectory(third_party/datareel)
add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE DataReel::datareel)
```

The `DataReel::datareel` target adds the include directory, the
compile definitions that select the platform and file format, OpenSSL
or the Windows libraries, and threads. Compiling DataReel headers
without those definitions fails with "You must define a target
platform and/or compiler".

Without CMake (Linux), `build/makefile` builds `lib/libdatareel.a`
(`cd build; make; make install`; `make LARGEFILES=1` for the 64-bit
engine). Copy the compile flags from `env/linux.env`.

## Test

```sh
tests/run_tests.sh                       # build in ./cmake-build and run all checks
CMAKE_OPTS="-DDATAREEL_64BIT_DATABASE=ON" tests/run_tests.sh /tmp/dr-b64
CMAKE_OPTS="-DBUILD_SHARED_LIBS=ON" tests/run_tests.sh /tmp/dr-so
```

The script makes a test CA and server certificate, runs the database
examples, the TLS examples against each other, the mail and FTPS
clients against `tests/mock_servers.py` (needs python3), the docs/ai
samples, and `tests/damaged_files`, which opens thousands of damaged
database files.

## Run the examples

Built programs are in `cmake-build/examples/`. Database examples write
their files to the current directory. TLS examples take
`--ca ca.pem` to trust a test CA; see `docs/examples/examples.htm`.
