# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(decimal128_c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Generate compile_commands.json for editor IntelliSense (VSCode C/C++ / clangd).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

# Dwords are bit-buckets and all dword arithmetic is intended to wrap (two's
# complement), matching Swift's &*/&-/&<< and the JVM's wrapping `long` ops.
# -fwrapv makes signed +/-/* overflow defined-wrapping so the core can spell
# that arithmetic with plain signed operators instead of cast-through-unsigned
# helpers. Applied project-wide (all targets, incl. the static-inline headers
# every TU instantiates) for uniformity. Note: GCC scopes -fwrapv to +/-/*;
# logical bit-assembly shifts whose result can exceed the signed range stay
# spelled as unsigned shifts, which are defined everywhere regardless.
add_compile_options(-fwrapv)

add_subdirectory(primitive)
add_subdirectory(core)
add_subdirectory(rosetta)

# Benchmark vs Intel libbid. No-op unless configured with -DDECIMAL128C_BENCH=ON
# (the subdir early-returns otherwise), so normal builds are unaffected.
add_subdirectory(bench)
