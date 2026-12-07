# CodSpeed benchmarks for NSPR.
#
# This builds NSPR from the parent directory with its own configure script,
# then links the benchmarks against the resulting shared libraries, as NSPR
# consumers such as NSS do. See bench/README.md.

cmake_minimum_required(VERSION 3.16)
include(ExternalProject)
include(FetchContent)

project(nspr_bench LANGUAGES C CXX)

# Optimized, with debug symbols so CodSpeed's profiles show function names.
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(NSPR_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(NSPR_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/nspr")
set(NSPR_DIST "${NSPR_BUILD_DIR}/dist")

# The build step defaults to make, run as $(MAKE) under the Makefile
# generators so that it shares their -j job slots.
# BUILD_ALWAYS so that edits to the NSPR sources are rebuilt; make keeps it incremental.
ExternalProject_Add(nspr_build
  SOURCE_DIR "${NSPR_SOURCE_DIR}"
  BINARY_DIR "${NSPR_BUILD_DIR}"
  CONFIGURE_COMMAND
    ${CMAKE_COMMAND} -E env "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}"
    "${NSPR_SOURCE_DIR}/configure" --enable-64bit --enable-optimize=-O2
    --enable-debug-symbols --prefix=${NSPR_DIST}
  INSTALL_COMMAND ""
  BUILD_ALWAYS ON
  BUILD_BYPRODUCTS
    "${NSPR_DIST}/lib/${CMAKE_SHARED_LIBRARY_PREFIX}nspr4${CMAKE_SHARED_LIBRARY_SUFFIX}"
    "${NSPR_DIST}/lib/${CMAKE_SHARED_LIBRARY_PREFIX}plc4${CMAKE_SHARED_LIBRARY_SUFFIX}"
    "${NSPR_DIST}/lib/${CMAKE_SHARED_LIBRARY_PREFIX}plds4${CMAKE_SHARED_LIBRARY_SUFFIX}"
)

# The include directory only exists after the build, but CMake checks it at configure time.
file(MAKE_DIRECTORY "${NSPR_DIST}/include/nspr")

foreach(lib nspr4 plc4 plds4)
  add_library(nspr::${lib} SHARED IMPORTED)
  set_target_properties(nspr::${lib} PROPERTIES
    IMPORTED_LOCATION
      "${NSPR_DIST}/lib/${CMAKE_SHARED_LIBRARY_PREFIX}${lib}${CMAKE_SHARED_LIBRARY_SUFFIX}"
    INTERFACE_INCLUDE_DIRECTORIES "${NSPR_DIST}/include/nspr")
  add_dependencies(nspr::${lib} nspr_build)
endforeach()

set(BENCHMARK_DOWNLOAD_DEPENDENCIES ON)
set(BENCHMARK_ENABLE_TESTING OFF)
FetchContent_Declare(
  google_benchmark
  GIT_REPOSITORY https://github.com/CodSpeedHQ/codspeed-cpp
  GIT_TAG 0c9cd95d8a5674e283a7e8df90bdd1523f4ae5c0 # v3.0.1
  SOURCE_SUBDIR google_benchmark
)
FetchContent_MakeAvailable(google_benchmark)

add_executable(nspr_bench
  main.cpp
  bench_ds.cpp
  bench_format.cpp
  bench_io.cpp
  bench_sync.cpp
  bench_time.cpp
)
target_compile_features(nspr_bench PRIVATE cxx_std_17)
target_link_libraries(nspr_bench PRIVATE
  benchmark::benchmark nspr::plc4 nspr::plds4 nspr::nspr4)
