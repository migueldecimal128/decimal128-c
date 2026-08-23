# SPDX-License-Identifier: MIT

# The core decimal128 layer (XPlatformCoreArchitecture). Value-return structs,
# no heap; built on the primitive arithmetic layer, which it links for the
# verify/impossible mechanism, the Residue type, and the pow10/seam tables.
add_library(core
    src/Round.c
    src/Flags.c
    src/D128.c
    src/D128CodecBid.c
    src/D128CodecDpd.c
    src/Context.c
    src/DivPow10.c
    src/Finalize.c
    src/D128Parse.c
    src/BExpMinMax.c
    src/D128ArithCompare.c
    src/D128ArithAdd.c
    src/D128ArithSub.c
    src/D128ArithMul.c
    src/D128ArithDiv.c
    src/D128ArithFma.c
    src/D128ToIntegral.c
    src/D128LogBScaleB.c
    src/U256Sqrt.c
    src/D128StripTrailingZeros.c
    src/D128Sqrt.c
    src/D128TotalOrder.c
    src/D128MinMax.c
    src/D128NextUpDown.c
    src/IntegerParsePrint.c
    src/D128Print.c
    src/D38.c
    src/D38Finalize.c
    src/D38Compare.c
    src/D38Sqrt.c
    src/D38RoundToIntegral.c
    src/D38AddSub.c
    src/D38Fma.c
    src/D38Div.c
    src/D128LogConstants.c
    src/D128ExpConstants.c
    src/D128Log.c
    src/D128Exp.c
    src/D128Pown.c
    src/D128Pow.c
    src/D128Compound.c
    src/D128Rootn.c
    src/BasicFinance.c
)
target_include_directories(core PUBLIC include)
target_link_libraries(core PUBLIC primitive)
if(NOT WIN32)
    target_link_libraries(core PUBLIC m) # libm: sqrt() in U256Sqrt; on the MSVC CRT it is built in
endif()
target_compile_options(core PRIVATE ${DECIMAL128C_WARN_FLAGS})
# VERIFY_ENABLED defaults to 1 via Verify.h; respect a user-supplied override
# (e.g., -DCMAKE_C_FLAGS="-DVERIFY_ENABLED=0") from the bench build.

# --- tests ---
# Pure-logic tests -- no GMP oracle needed.
foreach(t test_enums test_flags test_round test_d128 test_codec test_context_signal test_finalize test_parse test_nan_paren_payload test_to_int64 test_quantize test_d38 test_finance test_fits_int64 test_to_uint64)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} PRIVATE core)
    target_compile_definitions(${t} PRIVATE VERIFY_ENABLED=1)
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# GMP-oracle tests: the divPow10 dispatch is validated against libgmp (the same
# big-integer oracle the primitive layer uses).
find_path(GMP_INCLUDE_DIR gmp.h HINTS /opt/homebrew/opt/gmp/include /usr/local/opt/gmp/include)
find_library(GMP_LIBRARY NAMES gmp HINTS /opt/homebrew/opt/gmp/lib /usr/local/opt/gmp/lib)
if(GMP_LIBRARY) # skipped where libgmp is unavailable (e.g. the MSVC Windows CI)
foreach(t test_core_divpow10 test_core_div256 test_core_sqrt)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} PRIVATE core ${GMP_LIBRARY})
    target_include_directories(${t} PRIVATE ${GMP_INCLUDE_DIR})
    target_compile_definitions(${t} PRIVATE VERIFY_ENABLED=1)
    add_test(NAME ${t} COMMAND ${t})
endforeach()
endif() # GMP_LIBRARY
