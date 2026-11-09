# SPDX-License-Identifier: MIT

# The primitive arithmetic layer. Bodies use the unsigned __int128 extension
# (clang/gcc); dwords are signed int64_t (D29), cast to unsigned where needed.
add_library(primitive
    src/Verify.c
    src/U256AddSub.c
    src/U256Mul.c
    src/PrimitiveTables.c
    src/MulPow10.c
    src/CalcBitLenDigitLen.c
    src/U256DivRem64.c
    src/U256DivMG.c
    src/U256Div.c
    src/DivMagic.c
    src/DivPow10Barrett.c
    src/DivPow10RecipMul128.c
    src/DivPow10RecipMul192.c
    src/DivPow10RecipMul256.c
    src/DivPow10RecipMul320.c
    src/U320DivMG.c
    src/U320Isqrt.c
    src/U128Strip.c
    src/U256Double.c
    src/Residue.c
)
target_include_directories(primitive PUBLIC include)
if(NOT WIN32)
    target_link_libraries(primitive PUBLIC m) # libm: sqrt() in U320Isqrt; on the MSVC CRT it is built in
endif()
target_compile_options(primitive PRIVATE ${DECIMAL128C_WARN_FLAGS})
# VERIFY_ENABLED defaults to 1 via Verify.h; respect a user-supplied override
# (e.g. -DCMAKE_C_FLAGS="-DVERIFY_ENABLED=0") from the bench build, exactly as
# the core library does. Hardcoding =1 here silently forced verify ON in the hot
# primitive kernels during benchmarking (the shipping fast path is verify-off).

# A synth-backend twin of the primitive lib: the same sources forced to the
# synthesize-from-limbs 128-bit backend (DECIMAL128C_FORCE_SYNTH128), used to
# validate the MSVC bodies on this Clang/GCC host. Concerns not yet converted to
# a synth body still compile here via the Native128.h __int128 fallback, so this
# builds and stays green throughout the incremental MSVC port.
add_library(primitive_synth
    src/Verify.c
    src/U256AddSub.c
    src/U256Mul.c
    src/PrimitiveTables.c
    src/MulPow10.c
    src/CalcBitLenDigitLen.c
    src/U256DivRem64.c
    src/U256DivMG.c
    src/U256Div.c
    src/DivMagic.c
    src/DivPow10Barrett.c
    src/DivPow10RecipMul128.c
    src/DivPow10RecipMul192.c
    src/DivPow10RecipMul256.c
    src/DivPow10RecipMul320.c
    src/U320DivMG.c
    src/U320Isqrt.c
    src/U128Strip.c
    src/U256Double.c
    src/Residue.c
)
target_include_directories(primitive_synth PUBLIC include)
if(NOT WIN32)
    target_link_libraries(primitive_synth PUBLIC m)
endif()
target_compile_options(primitive_synth PRIVATE ${DECIMAL128C_WARN_FLAGS})
target_compile_definitions(primitive_synth PRIVATE VERIFY_ENABLED=1 DECIMAL128C_FORCE_SYNTH128)

# --- tests ---
# GMP is the test-only big-integer oracle (libgmp), linked only into the test
# targets. HINTS cover Homebrew on Apple Silicon and Intel.
find_path(GMP_INCLUDE_DIR gmp.h HINTS /opt/homebrew/opt/gmp/include /usr/local/opt/gmp/include)
find_library(GMP_LIBRARY NAMES gmp HINTS /opt/homebrew/opt/gmp/lib /usr/local/opt/gmp/lib)

# The GMP-oracle tests (and their synth twins) are skipped where libgmp is
# unavailable -- notably the MSVC Windows CI, where the Rosetta conformance suite
# is the validation instead.
if(GMP_LIBRARY)

# GMP-oracle tests (link primitive for impossible/, gmp for the oracle).
# GMP-oracle tests. Each builds twice: the native variant (link primitive) and a
# `_synth` twin (link primitive_synth, compiled -DDECIMAL128C_FORCE_SYNTH128) that
# runs the same oracle against the synthesize-from-limbs 128-bit bodies -- the
# MSVC-backend local-test lever. Concerns not yet converted pass via the
# __int128 fallback; each lands real synth coverage as its body is converted.
set(GMP_ORACLE_TESTS
    test_tier0 test_u128 test_u256add test_u256mul test_tables test_mulpow10
    test_shift test_length test_div128 test_u256divrem64 test_divpow10 test_strip
    test_divpow10_recipmul test_divpow10_recipmul192 test_divpow10_recipmul256 test_primitive_mg
    test_pow10_accessors test_calcdigitlen test_cmp256 test_u256double test_div192 test_u320)
foreach(t ${GMP_ORACLE_TESTS})
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} PRIVATE primitive ${GMP_LIBRARY})
    target_include_directories(${t} PRIVATE ${GMP_INCLUDE_DIR})
    target_compile_definitions(${t} PRIVATE VERIFY_ENABLED=1)
    add_test(NAME ${t} COMMAND ${t})

    add_executable(${t}_synth tests/${t}.c)
    target_link_libraries(${t}_synth PRIVATE primitive_synth ${GMP_LIBRARY})
    target_include_directories(${t}_synth PRIVATE ${GMP_INCLUDE_DIR})
    target_compile_definitions(${t}_synth PRIVATE VERIFY_ENABLED=1 DECIMAL128C_FORCE_SYNTH128)
    add_test(NAME ${t}_synth COMMAND ${t}_synth)
endforeach()

endif() # GMP_LIBRARY

# No-GMP tests (still link primitive for impossible).
add_executable(test_residue tests/test_residue.c)
target_link_libraries(test_residue PRIVATE primitive)
target_compile_definitions(test_residue PRIVATE VERIFY_ENABLED=1)
add_test(NAME test_residue COMMAND test_residue)

# Fork-based death tests: each trap runs in a child checked for abnormal exit.
# POSIX fork() -- skipped on Windows (the MSVC CI relies on the Rosetta suite).
if(NOT WIN32)
foreach(t test_u256add_trap test_u256mul_trap test_mulpow10_trap test_div_trap)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} PRIVATE primitive)
    target_compile_definitions(${t} PRIVATE VERIFY_ENABLED=1)
    add_test(NAME ${t} COMMAND ${t})
endforeach()
endif() # NOT WIN32
