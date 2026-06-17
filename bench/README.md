# libbid vs decimal128-c (vs decimal128-swift) benchmark (skeleton)

Microbenchmark comparing Intel **libbid** against **decimal128-c** on identical
BID inputs, with an optional third arm for the **decimal128-swift** public
wrapper. See the cross-session design notes in memory
(`benchmark-libbid-vs-c.md`) for the full plan and op-pairing table.

> **Status: SKELETON.** Tier-1 `add`/`mul`/`div` are wired as worked examples
> (4 registrations each: {libbid, d128} × {throughput, latency}). Input
> generators implement `N`/`SE`/`NE`/`FE`/`SV`; the rest are stubbed. The
> correctness gate and most ops are TODO.

## Files
- `libbid_shim.h` — minimal `__bid128_*` prototypes in the chosen config (by
  value, explicit rounding + flags). No dependency on libbid's header tangle.
- `bid_inputs.{hpp,cpp}` — canonical BID input-class generators (deterministic).
- `bridge.hpp` — fan a canonical input set into each lib's native form, ONCE,
  outside the timed loop (kernel-only framing).
- `bench_main.cpp` — the Google Benchmark registrations.

## Build libbid first (matching config, optimized)
The stock libbid build is unoptimized (`-O0`); you **must** set opt flags, and
the config must match `libbid_shim.h`. Put the Intel lib at the **standard
location** `~/intel-libbid/IntelRDFPMathLib20U4/` (same path on every machine —
that's what the CMake default `LIBBID_DIR` expects), then build in place:
```sh
cd ~/intel-libbid/IntelRDFPMathLib20U4/LIBRARY
make CC=cc CALL_BY_REF=0 GLOBAL_RND=0 GLOBAL_FLAGS=0 \
     CFLAGS_OPT="-O3 -march=native"
# produces ./libbid.a (and ~246 .o files) right here in LIBRARY/
```
Build natively on each machine (`libbid.a` is per-arch — don't copy it across
arm64<->x86). The ~2019 x86 box gives the headline numbers; the arm64 Mac is a
secondary "portable C" point. Don't cross-compile.

## Build + run the benchmark
`LIBBID_DIR` defaults to `~/intel-libbid/IntelRDFPMathLib20U4/LIBRARY`; override
with `-DLIBBID_DIR=...` if the lib is elsewhere.
```sh
cd decimal128-c
cmake -B build-bench -DDECIMAL128C_BENCH=ON -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="-DVERIFY_ENABLED=0 -march=native" \
  -DCMAKE_CXX_FLAGS="-DVERIFY_ENABLED=0 -march=native"
cmake --build build-bench --target bench_libbid_vs_d128
./build-bench/bench/bench_libbid_vs_d128 --benchmark_repetitions=10 \
     --benchmark_report_aggregates_only=true
```
`-DVERIFY_ENABLED=0` measures decimal128-c's fast path (verify is on by default,
NDEBUG-independent); `-march=native` lets its `__int128` mul/div use MULX/ADX.
Apply identical flags to both libraries (libbid via `CFLAGS_OPT` above).

## Fairness checklist (do NOT skip)
- **Same explicit opt flags for both** libraries. `-march`/BMI2/ADX help
  decimal128-c more than libbid (libbid is portable 32-bit-split C with no
  `__int128`); measure both at `-O2` and `-O2 -march=native` and report which.
- **decimal128-c assert posture must be the shipping one** (`verify`/`demand`):
  benchmark the configuration the library actually ships, or the numbers lie.
- **Correctness gate before trusting timing**: assert both produce bit-identical
  BID output on the input set (TODO in `bench_main.cpp`).
- On x86 **Linux** add `--benchmark_perf_counters=CYCLES,INSTRUCTIONS`, disable
  turbo, set the `performance` governor. (Unavailable on macOS arm64.)

## Optional third arm: decimal128-swift wrapper
A `BM_swift_*` arm benchmarks the **public `Decimal128` wrapper** (not the core)
via an `@_cdecl` shim, so the comparison is libbid vs decimal128-c vs the
user-facing Swift API at equivalent flag-computing work:

| op | libbid | decimal128-c | decimal128-swift |
|---|---|---|---|
| add/sub/mul/div | `__bid128_*` | `d128_*_ctx` | `Decimal128.adding(_:context:)` … |

Pieces: Swift `Sources/BenchShim/` (the `@_cdecl` functions) + the `.dynamic`
`Decimal128CBench` product in the Swift package → `libDecimal128CBench.dylib`;
C++ side `swift_shim.h` + the guarded `sx/sy` dataset arm and `BENCH_*_SWIFT`
macros. Operands are pre-decoded BID → opaque 16-byte `Decimal128` blobs once
(`swift_d128_from_bid`); the timed op only reinterprets the blob and runs the
flag-bearing wrapper kernel.

```sh
cmake -B build-bench -DDECIMAL128C_BENCH=ON -DDECIMAL128C_BENCH_SWIFT=ON \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="-DVERIFY_ENABLED=0 -O3 -march=native" \
  -DCMAKE_CXX_FLAGS="-DVERIFY_ENABLED=0 -O3 -march=native"
cmake --build build-bench --target bench_libbid_vs_d128
```
CMake auto-runs `swift build -c release --product Decimal128CBench` in the Swift
package (`-DSWIFT_BENCH_PKG=`, default `~/decimal128/swift`) and sets the exe's
rpath to the `.build/release` dir. The Swift arm is also checked by the
correctness gate (`run_swift_gate`: wrapper BID vs libbid, bit-identical).

**Read the Swift numbers with this asymmetry in mind:** the shim is a real
cross-module call into a dylib (like libbid's archive call), whereas
decimal128-c's inline headers get inlined into the loop and pay no call. That
inlining edge is decimal128-c's — it shows up most on cheap ops (add ~5 ns,
where the call + load/store + context ARC are a large fraction) and shrinks as
kernel work grows (mul/div). A static-lib + `-static-stdlib` build (no PLT
indirection) and/or a Swift-internal timed loop would tighten the comparison;
deferred until call overhead is shown to dominate the op being studied.

## Known seam risk
`bridge.hpp` includes decimal128-c's C headers under `extern "C"` and needs
C++20 (designated initializers in inline headers). If a header won't compile as
C++, fall back to a thin **C** shim TU exposing non-inline `extern "C"` wrappers
— at the cost of a cross-TU call inside the timed loop (use LTO to recover
inlining, or accept it for the slower ops).
