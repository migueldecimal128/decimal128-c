# SPDX-License-Identifier: MIT

# The Rosetta conformance harness (Rosetta.md). Test infrastructure that runs
# the shared corpora through one dispatch+reconcile core; links the core
# decimal128 layer. Regime-exempt test code, but kept in the portable subset so
# it mirrors the Swift/Java/Kotlin harnesses.
set(ROSETTA_SOURCES
    src/RosettaText.c
    src/RosettaCanonicalOp.c
    src/RosettaCase.c
    src/RosettaRender.c
    src/RosettaDialect.c
    src/RosettaNative.c
    src/RosettaFptest.c
    src/RosettaIntel.c
    src/RosettaIntelMaps.c
    src/RosettaIntelSkips.c
    src/RosettaIntelNormalize.c
    src/RosettaDectest.c
    src/RosettaDectestMaps.c
    src/RosettaDectestSkips.c
    src/RosettaDispatch.c
    src/RosettaCompare.c
    src/RosettaSiblings.c
    src/RosettaRunner.c
)
add_library(rosetta ${ROSETTA_SOURCES})
target_include_directories(rosetta PUBLIC include)
target_link_libraries(rosetta PUBLIC core)
target_compile_options(rosetta PRIVATE ${DECIMAL128C_WARN_FLAGS})
target_compile_definitions(rosetta PRIVATE VERIFY_ENABLED=1)

# Public-API ("wrapper") variant: the identical harness, but the dispatch arm
# resolves the entire numeric API through the public umbrella header
# (decimal128.h) via -DROSETTA_PUBLIC_API. The _pub corpus runners below reuse
# the same tests/*.c sources against this library, so a green run proves the
# curated public surface is complete enough to drive the whole corpus -- the C
# analogue of the Swift/Kotlin/Java/Rust WrapperRosetta (no source copied).
add_library(rosetta_pub ${ROSETTA_SOURCES})
target_include_directories(rosetta_pub PUBLIC include)
target_link_libraries(rosetta_pub PUBLIC core)
target_compile_options(rosetta_pub PRIVATE ${DECIMAL128C_WARN_FLAGS})
target_compile_definitions(rosetta_pub PRIVATE VERIFY_ENABLED=1 ROSETTA_PUBLIC_API)

# --- tests ---
add_executable(test_rosetta_text tests/test_rosetta_text.c)
target_link_libraries(test_rosetta_text PRIVATE rosetta)
target_compile_definitions(test_rosetta_text PRIVATE VERIFY_ENABLED=1)
add_test(NAME test_rosetta_text COMMAND test_rosetta_text)

# Golden transcendental oracle (bit-exact Kotlin ln/log10/exp/exp10 vectors).
add_executable(test_golden_logexp tests/test_golden_logexp.c)
target_link_libraries(test_golden_logexp PRIVATE rosetta)
target_compile_definitions(test_golden_logexp PRIVATE VERIFY_ENABLED=1
    GOLDEN_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/golden")
add_test(NAME test_golden_logexp COMMAND test_golden_logexp)

# Native corpus runner: loads resources/rosetta/native/<file> by absolute path. One
# ctest per file in native.index minus this port's exclusions (NativeCorpus.cmake;
# native is strict: 0 skips allowed).
include(${CMAKE_CURRENT_SOURCE_DIR}/NativeCorpus.cmake)
add_executable(run_native tests/run_native.c)
target_link_libraries(run_native PRIVATE rosetta)
target_compile_definitions(run_native PRIVATE VERIFY_ENABLED=1
    NATIVE_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/native")
native_corpus_select("${CMAKE_SOURCE_DIR}/resources/rosetta" c core NATIVE_CORE_FILES)
foreach(f IN LISTS NATIVE_CORE_FILES)
    add_test(NAME run_native_${f} COMMAND run_native ${f})
endforeach()

# D48 gap-line identity: every recorded `// gap:` / `// pow-cohort:` /
# `// compound-1+x:` D48 answer in the D48 sweep and oracle files, bit for bit
# (D48CWorkOrder.md Phase 4).
add_executable(test_d48_gap_lines tests/test_d48_gap_lines.c)
target_link_libraries(test_d48_gap_lines PRIVATE rosetta)
target_compile_definitions(test_d48_gap_lines PRIVATE VERIFY_ENABLED=1
    NATIVE_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/native")
add_test(NAME test_d48_gap_lines COMMAND test_d48_gap_lines)

# fptest corpus runner: one ctest per file. Only d128 lines survive the width
# pre-filter; the four arithmetic operators are all wired, so 0 skips expected.
add_executable(run_fptest tests/run_fptest.c)
target_link_libraries(run_fptest PRIVATE rosetta)
target_compile_definitions(run_fptest PRIVATE VERIFY_ENABLED=1
    FPTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/fptest")
foreach(f Decimal-Basic-Types-Inputs.fptest
          Decimal-Basic-Types-Intermediate.fptest
          Decimal-Clamping.fptest
          Decimal-Mul-Trailing-Zeros.fptest
          Decimal-Overflow-correctedByMTH.fptest
          Decimal-Rounding.fptest
          Decimal-Trailing-And-Leading-Zeros-Input.fptest
          Decimal-Trailing-And-Leading-Zeros-Result.fptest
          Decimal-Underflow.fptest)
    add_test(NAME run_fptest_${f} COMMAND run_fptest ${f})
endforeach()

# fptest operator-coverage meta-test (§6 partition invariant): every d128
# operator token in the corpus must be in the include map (fail loudly on drift).
add_executable(test_fptest_coverage tests/test_fptest_coverage.c)
target_link_libraries(test_fptest_coverage PRIVATE rosetta)
target_compile_definitions(test_fptest_coverage PRIVATE VERIFY_ENABLED=1
    FPTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/fptest")
add_test(NAME test_fptest_coverage COMMAND test_fptest_coverage)

# Intel corpus runner: readtest.in -> included bid128_ cases. 43 per-line skips
# are expected; failures are not. (Target: 20007 passed / 43 skipped of 20050.)
add_executable(run_intel tests/run_intel.c)
target_link_libraries(run_intel PRIVATE rosetta)
target_compile_definitions(run_intel PRIVATE VERIFY_ENABLED=1
    INTEL_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/intel")
add_test(NAME run_intel COMMAND run_intel readtest.in)

# Intel operator-coverage meta-test (§6 partition invariant): every bid128_
# token is in exactly one of {include, exclude}.
add_executable(test_intel_coverage tests/test_intel_coverage.c)
target_link_libraries(test_intel_coverage PRIVATE rosetta)
target_compile_definitions(test_intel_coverage PRIVATE VERIFY_ENABLED=1
    INTEL_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/intel")
add_test(NAME test_intel_coverage COMMAND test_intel_coverage)

# Decimal64 (DPD) decode oracle: d128_from_dpd64 vs the Cowlishaw telco corpus,
# which stores each duration both as a dpd64 word (.testr/.1e6r) and as a plain
# big-endian uint64 integer (.testb/.1e6b). The 1e6 pair is optional (skipped if
# absent). Small pair alone checks 10 records; with the 1e6 pair, 1,000,010.
add_executable(test_dpd64 tests/test_dpd64.c)
target_link_libraries(test_dpd64 PRIVATE rosetta)
target_compile_definitions(test_dpd64 PRIVATE VERIFY_ENABLED=1
    TELCO_DIR="${CMAKE_SOURCE_DIR}/resources/telco")
add_test(NAME test_dpd64 COMMAND test_dpd64)

# Dectest corpus runner: stateful per-file directive parse -> precision-34
# included cases. 160 per-line skips are expected. (Target: 12388 / 160.)
add_executable(run_dectest tests/run_dectest.c)
target_link_libraries(run_dectest PRIVATE rosetta)
target_compile_definitions(run_dectest PRIVATE VERIFY_ENABLED=1
    DECTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/dectest")
add_test(NAME run_dectest COMMAND run_dectest)

# Dectest operator-coverage meta-test (§6 partition invariant): every operation
# token is in exactly one of {include, exclude}.
add_executable(test_dectest_coverage tests/test_dectest_coverage.c)
target_link_libraries(test_dectest_coverage PRIVATE rosetta)
target_compile_definitions(test_dectest_coverage PRIVATE VERIFY_ENABLED=1
    DECTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/dectest")
add_test(NAME test_dectest_coverage COMMAND test_dectest_coverage)

# --- public-API (umbrella header) Rosetta -----------------------------------
# The same three official corpora (dectest + fptest + Intel) run through the
# rosetta_pub harness, whose dispatch reaches the Core only via decimal128.h.
# Reuses the run_*.c sources verbatim. Identical pass counts to the granular
# runners above confirm the public umbrella is a complete, sufficient surface.

add_executable(run_dectest_pub tests/run_dectest.c)
target_link_libraries(run_dectest_pub PRIVATE rosetta_pub)
target_compile_definitions(run_dectest_pub PRIVATE VERIFY_ENABLED=1
    DECTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/dectest")
add_test(NAME run_dectest_pub COMMAND run_dectest_pub)

add_executable(run_intel_pub tests/run_intel.c)
target_link_libraries(run_intel_pub PRIVATE rosetta_pub)
target_compile_definitions(run_intel_pub PRIVATE VERIFY_ENABLED=1
    INTEL_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/intel")
add_test(NAME run_intel_pub COMMAND run_intel_pub readtest.in)

add_executable(run_fptest_pub tests/run_fptest.c)
target_link_libraries(run_fptest_pub PRIVATE rosetta_pub)
target_compile_definitions(run_fptest_pub PRIVATE VERIFY_ENABLED=1
    FPTEST_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/fptest")
foreach(f Decimal-Basic-Types-Inputs.fptest
          Decimal-Basic-Types-Intermediate.fptest
          Decimal-Clamping.fptest
          Decimal-Mul-Trailing-Zeros.fptest
          Decimal-Overflow-correctedByMTH.fptest
          Decimal-Rounding.fptest
          Decimal-Trailing-And-Leading-Zeros-Input.fptest
          Decimal-Trailing-And-Leading-Zeros-Result.fptest
          Decimal-Underflow.fptest)
    add_test(NAME run_fptest_pub_${f} COMMAND run_fptest_pub ${f})
endforeach()

# Public-API native runner (the `wrapper` runner in native.exclude): the same
# native files replayed through rosetta_pub, which resolves every op through the
# public umbrella header, to prove the public surface computes (and parses and
# rejects) identically. Runs native.index minus the `c:wrapper` exclusions.
add_executable(run_native_pub tests/run_native.c)
target_link_libraries(run_native_pub PRIVATE rosetta_pub)
target_compile_definitions(run_native_pub PRIVATE VERIFY_ENABLED=1
    NATIVE_DIR="${CMAKE_SOURCE_DIR}/resources/rosetta/native")
native_corpus_select("${CMAKE_SOURCE_DIR}/resources/rosetta" c wrapper NATIVE_PUB_FILES)
foreach(f IN LISTS NATIVE_PUB_FILES)
    add_test(NAME run_native_pub_${f} COMMAND run_native_pub ${f})
endforeach()
