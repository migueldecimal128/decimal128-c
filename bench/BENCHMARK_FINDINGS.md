# Benchmark findings: Intel libbid vs decimal128-c

Context and results captured so far, so a session on another machine inherits the
"why" behind the harness. **All numbers below are arm64 macOS, single unpinned
runs — preliminary. The x86-2019 run is the real target (see Outstanding work).**

For build/run mechanics and the fairness checklist, see `README.md` in this dir.

## What this compares

- **Intel libbid** — the BID decimal library shipped in GCC's libgcc. Source:
  Intel RDFP Math Library (`IntelRDFPMathLib20U4/LIBRARY`, public API
  `src/bid_functions.h`). Built in the by-value / explicit-rounding+flags config
  (`CALL_BY_REF=0 GLOBAL_RND=0 GLOBAL_FLAGS=0`); exported symbols are
  `__bid128_*` (bid_conf.h renames them). It is **pure portable C** — no
  `__int128`, no intrinsics, no asm; its 64x64->128 multiply is hand-split into
  four 32x32 products.
- **decimal128-c** — this repo. Uses `unsigned __int128` (`Tier0.h
  umulHi_64_64x64`) -> a single hardware `mulq` on x86-64, and can reach
  MULX/ADCX/ADOX in its U256 chains under `-march`.

## Methodology

- **BID bridge.** libbid's `BID_UINT128` *is* the BID encoding; decimal128-c is
  internally UBD but exposes `d128_toBID`/`bid128Decode`. One canonical BID input
  set is fanned into each library's native form ONCE, outside the timed loop
  (kernel-only framing). UBD<->BID conversion would be a separate micro-bench.
- **Correctness gate (runs before timing, aborts on mismatch).** Asserts the two
  libraries produce **bit-identical BID** on the same inputs, NaN-payload-agnostic
  (Intel first-NaN-wins vs GDAS sNaN-prefers is a legitimate divergence). Result:
  **120,000 / 120,000 bit-identical** across add/mul/div x 8 input classes.
- **Input classes** (canonical, coeff < 10^34): N (random), SE (same exp),
  NE (near, |dexp| 2-4), FE (far), CX (cancellation), DQ (divide quotient len),
  DL (digit-length sweep), SV (special values). RT (Intel readtest corpus) is a
  stub. Generators are deterministic (splitmix64).
- **Pairing.** decimal128-c uses the `_ctx` variant — libbid always computes
  flags, so the flag-accumulating `_ctx` form is the honest match.

### Fairness rules (learned the hard way)

1. **`-O` parity.** libbid's stock build is `-O0` (makefile `_CFLAGS_OPT` empty).
   Always set it. Both libraries built `-O3` for the results below.
2. **`-O3` barely helps libbid** — rebuilding it `-O2`->`-O3` moved only far-add
   (+13%); everything else <=3%. It is opt-saturated at `-O2` (portable
   32-bit-split C). So an `-O` mismatch favors decimal128-c; equalize it.
3. **decimal128-c's `verify` is ON by default.** It is gated on `VERIFY_ENABLED`
   (Verify.h, default 1), **independent of NDEBUG** — a plain CMake Release does
   NOT disable it. Benchmark the fast path with `-DVERIFY_ENABLED=0` (pass via
   CMAKE_C_FLAGS + CMAKE_CXX_FLAGS). `demand` is always-on (intended). Measured
   verify cost: ~30% add, ~12% mul, ~11% div (hits cheap ops hardest).
4. **`-march=native` on the target** — on x86 this is what lets decimal128-c's
   `__int128` paths use MULX/ADX; libbid gains little. Apply to both.

## Results (both `-O3`, `VERIFY_ENABLED=0`, arm64, throughput)

Add and sub split by alignment regime (one add body; the class selects the path —
SE/NE with |dexp|<=4 ride the in-body fast path, FE crosses into the
`addFnzFnzUnaligned*` helpers; sub = x + (-y), same paths):

| op / class | libbid (M/s) | decimal128-c (M/s) | winner |
|---|---|---|---|
| add SE (same exp) | 107 | 194 | **d128 1.82x** |
| add NE (near)     | 99  | 125 | **d128 1.27x** |
| add FE (far)      | 101 | 49  | **libbid 2.04x** |
| sub SE (same exp) | 101 | 297 | **d128 2.94x** |
| sub NE (near)     | 81  | 111 | **d128 1.37x** |
| sub FE (far)      | 89  | 48  | **libbid 1.86x** |
| mul (class N)     | 33  | 46  | **d128 1.41x** |
| div (class N)     | 26  | 17  | **libbid 1.55x** |

(Run-to-run noise ~ a few %; no turbo/affinity pinning on macOS.)

### The structural result (robust, expected to hold qualitatively on x86)

- **decimal128-c is alignment-SLOPED:** add 194 -> 125 -> 49 M/s (SE->NE->FE),
  ~3.9x spread; sub even steeper (297 -> 111 -> 48). Fast when aligned, slow when
  far.
- **libbid is alignment-FLAT:** ~100 M/s regardless of exponent gap (constant-cost
  algorithm).
- **Crossover between NE and FE.** decimal128-c wins same/near, libbid wins far.
- decimal128-c's aligned *subtract* is its fastest op (297 M/s / 3.4 ns) — the
  opposite-sign magnitude-subtract branch skips the >=10^34 / `finalize` check
  that like-sign addition can trigger.
- **mul** is a decimal128-c strength (its `__int128` multiply); **div** is a
  libbid strength.
- **Caution:** the blended class-N add number (d128 49 vs libbid 91) is dominated
  by the far case and HIDES the SE/NE wins entirely. Always decompose add/sub by
  alignment.

## Optimization target

**The far/unaligned add path (`addFnzFnzUnaligned*` in `core/src/D128ArithAddSub.c`)
is decimal128-c's one clear loss** — ~1.8-2x slower than libbid on FE add/sub,
while SE/NE win 1.3-2.9x. Shared by add AND sub (sub routes through it via
`x + (-y)`), so a single fix helps both. **Re-measure on x86 before optimizing**
to confirm the deficit holds on the target arch.

## Outstanding work

- **Run on the x86-2019 target** (the headline; decimal128-c's `__int128`
  mul/div should gain MULX/ADX under `-march=native` -> likely widen the mul lead
  and narrow the div gap). Add Linux perf hygiene: `--benchmark_perf_counters`,
  turbo off, `performance` governor, `taskset` pinning.
- **mul/div latency still drifts** (near-unit chain pulls acc toward 0/Inf — d128
  div_lat came out < its throughput). Needs reciprocal pairing or periodic
  reseed. add latency + all throughput are valid.
- Extend the gate + benchmarks to **unary (sqrt/exp), ternary (fma), and compare**
  shapes.
- Wire the **RT (Intel readtest) corpus loader** for a realistic mixed input set.
- Equalize / document the assert posture decision for the shipping config.

## Scope notes

- **Trig is permanently out of scope** for decimal128 — never add or flag it.
- `pow` / `npow` are wanted but not yet implemented.
- Narrowing/binary conversions and non-int64 integer conversions are out of scope.
