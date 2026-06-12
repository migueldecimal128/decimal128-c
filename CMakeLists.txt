# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(decimal128_c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Generate compile_commands.json for editor IntelliSense (VSCode C/C++ / clangd).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

add_subdirectory(primitive)
add_subdirectory(core)
add_subdirectory(rosetta)
