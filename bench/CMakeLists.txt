# SPDX-License-Identifier: MIT
# libbid vs decimal128-c benchmark. OFF by default; enable with
#   cmake -B build -DDECIMAL128C_BENCH=ON -DLIBBID_A=/path/to/libbid.a
# Built natively on the target arch (see README); never built in a normal build.

option(DECIMAL128C_BENCH "Build the libbid-vs-decimal128-c benchmark" OFF)
if(NOT DECIMAL128C_BENCH)
    return()
endif()

# The root project declares only C; the benchmark TU is C++.
enable_language(CXX)

# --- libbid archive (built separately in the matching config) ----------------
# Build it with:  CALL_BY_REF=0 GLOBAL_RND=0 GLOBAL_FLAGS=0 CFLAGS_OPT="-O2 ..."
set(LIBBID_DIR "$ENV{HOME}/intel-libbid/IntelRDFPMathLib20U4/LIBRARY"
    CACHE PATH "Intel RDFP math library dir (contains libbid.a after build)")
find_library(LIBBID_A NAMES bid libbid PATHS "${LIBBID_DIR}" NO_DEFAULT_PATH)
if(NOT LIBBID_A)
    message(FATAL_ERROR
        "libbid.a not found in ${LIBBID_DIR}. Build it first (see bench/README.md) "
        "or pass -DLIBBID_A=/abs/path/to/libbid.a")
endif()

# --- Google Benchmark (prefer an installed package; else fetch) --------------
find_package(benchmark QUIET)
if(NOT benchmark_FOUND)
    include(FetchContent)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googlebenchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG v1.9.1)
    FetchContent_MakeAvailable(googlebenchmark)
endif()

# --- the benchmark executable ------------------------------------------------
add_executable(bench_libbid_vs_d128 bench_main.cpp bid_inputs.cpp)
target_compile_features(bench_libbid_vs_d128 PRIVATE cxx_std_20)
# Match decimal128-c's wrapping-arithmetic posture; opt flags come from the
# build type / CMAKE_CXX_FLAGS (use Release or -O2 [-march=native]; see README).
target_compile_options(bench_libbid_vs_d128 PRIVATE -fwrapv)
target_link_libraries(bench_libbid_vs_d128 PRIVATE core benchmark::benchmark "${LIBBID_A}")
# `core` brings its PUBLIC include dirs (D128.h etc.) and the primitive lib + m.

