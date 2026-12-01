# ---------------------------------------------------------------
# CMake build for the DataReel 6.4.3 C++ transition guide examples
# (examples_modern). 11/30/2026.
#
#   cmake -S examples_modern -B build-modern -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-modern -j
#
# Every program says in its header the oldest C++ standard it needs
# ("C++ Standard: C++NN"). CMAKE_CXX_STANDARD (default 20) picks the
# standard for this build; programs that need a newer one are skipped
# with a message. Programs that use DataReel ("Libraries: DataReel")
# link the 6.4.3 library built from the parent folder with the same
# settings; programs that need the DataReel 7.x features link
# DataReel::dr7features and are built only when DATAREEL7_FEATURES_DIR
# is set. "Platforms: POSIX" programs are skipped on Windows.
# ---------------------------------------------------------------
cmake_minimum_required(VERSION 3.16)
project(DataReelModernExamples LANGUAGES CXX)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MODERN_WITH_DATAREEL "Build the examples that link DataReel 6.4.3" ON)

find_package(Threads REQUIRED)

if(MODERN_WITH_DATAREEL)
  # The 6.4.3 library (and dr7features with DATAREEL7_FEATURES_DIR)
  add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/.. datareel EXCLUDE_FROM_ALL)
endif()

file(GLOB_RECURSE _modern_sources CONFIGURE_DEPENDS
  RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
list(SORT _modern_sources)

set(_built "")
set(_skipped "")
foreach(_src IN LISTS _modern_sources)
  file(STRINGS ${_src} _std_line REGEX "^// C\\+\\+ Standard: C\\+\\+[0-9]+" LIMIT_COUNT 1)
  file(STRINGS ${_src} _lib_line REGEX "^// Libraries: " LIMIT_COUNT 1)
  file(STRINGS ${_src} _plat_line REGEX "^// Platforms: " LIMIT_COUNT 1)
  string(REGEX REPLACE "^// C\\+\\+ Standard: C\\+\\+([0-9]+).*" "\\1" _min "${_std_line}")

  # Target name: category_program, plus the file name when it is not modern.cpp
  get_filename_component(_dir ${_src} DIRECTORY)
  get_filename_component(_stem ${_src} NAME_WE)
  string(REPLACE "/" "_" _name "${_dir}")
  if(NOT _stem STREQUAL "modern")
    set(_name "${_name}_${_stem}")
  endif()

  set(_why "")
  if(_min GREATER CMAKE_CXX_STANDARD)
    set(_why "needs C++${_min}")
  elseif(WIN32 AND _plat_line MATCHES "POSIX")
    set(_why "POSIX only")
  elseif(_lib_line MATCHES "7\\.x features" AND NOT TARGET DataReel::dr7features)
    set(_why "needs DATAREEL7_FEATURES_DIR")
  elseif(_lib_line MATCHES "DataReel" AND NOT MODERN_WITH_DATAREEL)
    set(_why "needs DataReel")
  endif()
  if(_why)
    list(APPEND _skipped "${_name} (${_why})")
    continue()
  endif()

  add_executable(${_name} ${_src})
  set_target_properties(${_name} PROPERTIES OUTPUT_NAME ${_name})
  target_link_libraries(${_name} PRIVATE Threads::Threads)
  if(WIN32)
    # The DataReel headers include windows.h, whose min() and max()
    # macros break std::min, std::max and numeric_limits<T>::max()
    target_compile_definitions(${_name} PRIVATE NOMINMAX)
  endif()
  if(_lib_line MATCHES "7\\.x features")
    target_link_libraries(${_name} PRIVATE DataReel::dr7features)
  elseif(_lib_line MATCHES "DataReel")
    target_link_libraries(${_name} PRIVATE DataReel::datareel)
  endif()
  list(APPEND _built ${_name})
endforeach()

list(LENGTH _built _nb)
list(LENGTH _skipped _ns)
message(STATUS "Modern examples (C++${CMAKE_CXX_STANDARD}): ${_nb} to build, ${_ns} skipped")
foreach(_s IN LISTS _skipped)
  message(STATUS "  skipped: ${_s}")
endforeach()
