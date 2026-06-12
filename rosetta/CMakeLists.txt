# SPDX-License-Identifier: MIT

# The Rosetta conformance harness (Rosetta.md). Test infrastructure that runs
# the shared corpora through one dispatch+reconcile core; links the core
# decimal128 layer. Regime-exempt test code, but kept in the portable subset so
# it mirrors the Swift/Java/Kotlin harnesses.
add_library(rosetta
    src/RosettaText.c
    src/RosettaCanonicalOp.c
    src/RosettaCase.c
    src/RosettaRender.c
    src/RosettaDialect.c
    src/RosettaNative.c
    src/RosettaDispatch.c
    src/RosettaCompare.c
    src/RosettaRunner.c
)
target_include_directories(rosetta PUBLIC include)
target_link_libraries(rosetta PUBLIC core)
target_compile_options(rosetta PRIVATE -Wall -Wextra)
target_compile_definitions(rosetta PRIVATE VERIFY_ENABLED=1)

# --- tests ---
add_executable(test_rosetta_text tests/test_rosetta_text.c)
target_link_libraries(test_rosetta_text PRIVATE rosetta)
target_compile_definitions(test_rosetta_text PRIVATE VERIFY_ENABLED=1)
add_test(NAME test_rosetta_text COMMAND test_rosetta_text)

# Golden transcendental oracle (bit-exact Kotlin ln/log10/exp/exp10 vectors).
add_executable(test_golden_logexp tests/test_golden_logexp.c)
target_link_libraries(test_golden_logexp PRIVATE rosetta)
target_compile_definitions(test_golden_logexp PRIVATE VERIFY_ENABLED=1
    GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Resources/golden")
add_test(NAME test_golden_logexp COMMAND test_golden_logexp)

# Native corpus runner: loads Resources/native/<file> by absolute path. One
# ctest per file whose ops are all wired (native is strict: 0 skips allowed).
add_executable(run_native tests/run_native.c)
target_link_libraries(run_native PRIVATE rosetta)
target_compile_definitions(run_native PRIVATE VERIFY_ENABLED=1
    NATIVE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Resources/native")
foreach(f nonfinite.txt isless.txt isequal.txt compare.txt
          add.txt add1.txt subtract.txt sub1.txt
          multiply.txt mul1.txt mul2.txt mulrounding.txt
          divide.txt div1.txt fma.txt fma2.txt
          roundintegral_ctx.txt roundintegral_quiet.txt
          sqrt.txt minmax.txt totalorder.txt
          printauto.txt printnan.txt printinfinity.txt nanpayload.txt formatstyle.txt
          logexp.txt)
    add_test(NAME run_native_${f} COMMAND run_native ${f})
endforeach()
