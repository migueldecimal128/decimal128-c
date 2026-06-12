# SPDX-License-Identifier: MIT

# The core decimal128 layer (XPlatformCoreArchitecture). Value-return structs,
# no heap; built on the primitive arithmetic layer, which it links for the
# verify/impossible mechanism, the Residue type, and the pow10/seam tables.
add_library(core
    src/Round.c
    src/Flags.c
    src/D128.c
    src/D128SerdeBid.c
    src/D128SerdeDpd.c
    src/Context.c
)
target_include_directories(core PUBLIC include)
target_link_libraries(core PUBLIC primitive)
target_compile_options(core PRIVATE -Wall -Wextra)
target_compile_definitions(core PRIVATE VERIFY_ENABLED=1)

# --- tests ---
# Phase A (value/enum/context tier) is pure logic -- no GMP oracle needed.
foreach(t test_enums test_flags test_round test_d128 test_serde test_context_signal)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} PRIVATE core)
    target_compile_definitions(${t} PRIVATE VERIFY_ENABLED=1)
    add_test(NAME ${t} COMMAND ${t})
endforeach()
