// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_BENCH_SWIFT_SHIM_H
#define DECIMAL128C_BENCH_SWIFT_SHIM_H

// Consumer view of the decimal128-swift @_cdecl bench shim (the third arm of
// the comparison). These symbols live in libDecimal128CBench.dylib, built from
// the Swift package's `Decimal128CBench` dynamic product:
//
//   cd <decimal128-swift>; swift build -c release --product Decimal128CBench
//   -> .build/<triple>/release/libDecimal128CBench.dylib
//
// The shim wraps the PUBLIC `Decimal128` wrapper's flag-bearing
// `adding(_:context:)` family — the honest match for libbid's always-flags ops
// and decimal128-c's `*_ctx` pairing. Operands are pre-decoded from BID into
// opaque 16-byte `Decimal128` blobs ONCE (swift_d128_from_bid), so the timed op
// only reinterprets the blob and runs the kernel (kernel-only framing).
//
// FAIRNESS NOTE: these are real cross-module calls into a dylib (like libbid's
// archive). decimal128-c's inline headers get inlined into the loop and pay no
// call — that inlining edge is decimal128-c's, not a Swift regression. Read the
// numbers with that asymmetry in mind.
//
// A `Decimal128` blob is two little-endian 64-bit words (D128 = ubdLo64,
// ubdHi64). C++ carries it as `alignas(16) { uint64_t w[2]; }` (SwiftD128 in
// bridge.hpp); the shim load/stores it with no conversion.

#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

// --- setup / teardown (untimed) ---------------------------------------------

// Pre-decode a BID value (lo/hi limbs) into a 16-byte Decimal128 blob at `out`.
void swift_d128_from_bid(uint64_t lo, uint64_t hi, void *out);

// Re-encode a blob back to BID limbs (correctness gate only).
void swift_d128_to_bid(const void *x, uint64_t *out_lo, uint64_t *out_hi);

// Make/destroy a ties-to-even flag-accumulating context (opaque, retained).
void *swift_ctx_make(void);
void  swift_ctx_free(void *ctx);

// --- timed binary ops (flag-bearing wrapper family) -------------------------
// load(x), load(y) -> op -> store(out). `out` may alias `x` (latency chains).
// One cross-module C-ABI call PER op (the FFI-inclusive cost).
void swift_d128_add(const void *x, const void *y, void *ctx, void *out);
void swift_d128_sub(const void *x, const void *y, void *ctx, void *out);
void swift_d128_mul(const void *x, const void *y, void *ctx, void *out);
void swift_d128_div(const void *x, const void *y, void *ctx, void *out);

// --- timed LOOP entry points (identical inputs, no per-op FFI) ---------------
// Run the whole throughput loop inside Swift over the harness's own blob arrays
// (xs/ys = contiguous SwiftD128, 16-byte stride, `count` ops). Amortizes the
// FFI call and (CMO build) inlines the Core kernel into the Swift loop — the
// apples-to-apples Swift-kernel-vs-C-kernel number on IDENTICAL inputs. Returns
// a fold of the results; XOR it into a DoNotOptimize sink C-side.
uint64_t swift_d128_add_loop(const void *xs, const void *ys, long count, void *ctx);
uint64_t swift_d128_sub_loop(const void *xs, const void *ys, long count, void *ctx);
uint64_t swift_d128_mul_loop(const void *xs, const void *ys, long count, void *ctx);
uint64_t swift_d128_div_loop(const void *xs, const void *ys, long count, void *ctx);

// --- lower-rung LOOP entry points: _tte and _rnd (no flag sink) --------------
// Same identical-inputs internal loop, but over the flag-FREE ladder rungs:
// _tte = bare operators (default ties-to-even), _rnd = rounding-direction-only
// (POD Round code in `round`; mirrors the core ordering, ROUND_* values). No
// Context/Flags object crosses the boundary, so no per-op ARC — the arms that
// test whether the lower rungs really are cheaper than the class-bearing _ctx.
uint64_t swift_d128_add_tte_loop(const void *xs, const void *ys, long count);
uint64_t swift_d128_sub_tte_loop(const void *xs, const void *ys, long count);
uint64_t swift_d128_mul_tte_loop(const void *xs, const void *ys, long count);
uint64_t swift_d128_div_tte_loop(const void *xs, const void *ys, long count);
uint64_t swift_d128_add_rnd_loop(const void *xs, const void *ys, long count, long round);
uint64_t swift_d128_sub_rnd_loop(const void *xs, const void *ys, long count, long round);
uint64_t swift_d128_mul_rnd_loop(const void *xs, const void *ys, long count, long round);
uint64_t swift_d128_div_rnd_loop(const void *xs, const void *ys, long count, long round);

#if defined(__cplusplus)
} // extern "C"
#endif

#endif
