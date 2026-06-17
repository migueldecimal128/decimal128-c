// SPDX-License-Identifier: MIT
//
// libbid vs decimal128-c microbenchmark — SKELETON.
//
// Worked examples: Tier-1 add / mul / div, each in BOTH loop shapes for BOTH
// libraries (4 registrations per op). Extend with the rest of the op-pairing
// table (sqrt, fma, compare, Tier-2, Tier-3). See bench/README.md.
//
//   throughput  : independent ops over an indexed array
//   latency     : dependent chain (result feeds the next op's first operand)
//
// Every op result is sunk via benchmark::DoNotOptimize, or the compiler deletes
// the entire loop (ops are pure functions returning a 2-word struct).

#include <cstdlib>
#include <cstring>

#include <benchmark/benchmark.h>

#include "bridge.hpp"
#include "correctness_gate.hpp"

using namespace bench;

namespace {

// Throughput dataset: independent canonical class-N operands, built once.
const BinaryDataset& dataset_N() {
    static const BinaryDataset d = make_binary_dataset(generate_binary(InputClass::N));
    return d;
}

// Latency dataset: near-unit operands so add/sub chains stay bounded (see the
// mul/div drift caveat in bid_inputs.hpp).
const BinaryDataset& dataset_lat() {
    static const BinaryDataset d = make_binary_dataset(generate_latency_binary());
    return d;
}

// Per-input-class throughput dataset, built once per class. Used to measure an
// op across the alignment regimes (SE same-exp / NE near / FE far).
const BinaryDataset& dataset(InputClass cls) {
    switch (cls) {
    case InputClass::SE: { static const BinaryDataset d = make_binary_dataset(generate_binary(InputClass::SE)); return d; }
    case InputClass::NE: { static const BinaryDataset d = make_binary_dataset(generate_binary(InputClass::NE)); return d; }
    case InputClass::FE: { static const BinaryDataset d = make_binary_dataset(generate_binary(InputClass::FE)); return d; }
    default:             return dataset_N();
    }
}

} // namespace

// ---- binary-op benchmark template ------------------------------------------
//
// LIBBID_FN: __bid128_* ;  D128_FN: d128_*_ctx. Both rounding + flag bearing.
#define BENCH_BINARY(TAG, LIBBID_FN, D128_FN)                                   \
    static void BM_libbid_##TAG##_thr(benchmark::State& st) {                   \
        const auto& d = dataset_N();                                           \
        _IDEC_flags fl = 0;                                                     \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                BID_UINT128 r = LIBBID_FN(d.lx[i], d.ly[i],                     \
                                          LIBBID_RND_NEAREST_EVEN, &fl);        \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());             \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    static void BM_d128_##TAG##_thr(benchmark::State& st) {                     \
        const auto& d = dataset_N();                                           \
        Flags fl = flags_make();                                               \
        Context ctx = make_ctx(&fl);                                            \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                D128 r = D128_FN(d.dx[i], d.dy[i], &ctx);                       \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());             \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    static void BM_libbid_##TAG##_lat(benchmark::State& st) {                   \
        const auto& d = dataset_lat();                                         \
        _IDEC_flags fl = 0;                                                     \
        BID_UINT128 acc = d.lx[0];                                              \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i)                          \
                acc = LIBBID_FN(acc, d.ly[i], LIBBID_RND_NEAREST_EVEN, &fl);    \
        benchmark::DoNotOptimize(acc);                                          \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    static void BM_d128_##TAG##_lat(benchmark::State& st) {                     \
        const auto& d = dataset_lat();                                         \
        Flags fl = flags_make();                                               \
        Context ctx = make_ctx(&fl);                                            \
        D128 acc = d.dx[0];                                                     \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i)                          \
                acc = D128_FN(acc, d.dy[i], &ctx);                              \
        benchmark::DoNotOptimize(acc);                                          \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    BENCHMARK(BM_libbid_##TAG##_thr);                                           \
    BENCHMARK(BM_d128_##TAG##_thr);                                             \
    BENCHMARK(BM_libbid_##TAG##_lat);                                           \
    BENCHMARK(BM_d128_##TAG##_lat)

// Per-alignment THROUGHPUT pair for a binary op over one input class. Lets us
// measure add across same/near/far exponent regimes (one add body; the class
// selects how much alignment work it does — SE/NE ride the in-body fast path,
// FE crosses into the unaligned helpers).
#define BENCH_THR_CLASS(TAG, CLS, LIBBID_FN, D128_FN)                           \
    static void BM_libbid_##TAG(benchmark::State& st) {                         \
        const auto& d = dataset(CLS);                                          \
        _IDEC_flags fl = 0;                                                     \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                BID_UINT128 r = LIBBID_FN(d.lx[i], d.ly[i],                     \
                                          LIBBID_RND_NEAREST_EVEN, &fl);        \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());            \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    static void BM_d128_##TAG(benchmark::State& st) {                           \
        const auto& d = dataset(CLS);                                          \
        Flags fl = flags_make();                                               \
        Context ctx = make_ctx(&fl);                                            \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                D128 r = D128_FN(d.dx[i], d.dy[i], &ctx);                       \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());            \
        benchmark::DoNotOptimize(fl);                                           \
    }                                                                           \
    BENCHMARK(BM_libbid_##TAG);                                                 \
    BENCHMARK(BM_d128_##TAG)

// ---- lower-rung (tte/rnd) C-native arms ------------------------------------
//
// The flag-FREE ladder rungs, to sit beside the flag-bearing ctx rows above:
//   _tte = TTE_FN(x,y)              default ties-to-even, no Context/Flags
//   _rnd = RND_FN(x,y,round)        rounding-direction-only, no Flags
// libbid has NO flag-free rung (its ops always take &flags), so these rows are
// d128-native (+ the swiftL arm below) only — compare them against the matching
// BM_d128_##TAG ctx row to read the flag-sink cost on each port. DATASET is a
// `dataset(...)`/`dataset_N()` expression.
#define BENCH_RUNGS_C(TAG, DATASET, TTE_FN, RND_FN)                             \
    static void BM_d128_##TAG##_tte(benchmark::State& st) {                     \
        const auto& d = (DATASET);                                             \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                D128 r = TTE_FN(d.dx[i], d.dy[i]);                             \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());            \
    }                                                                           \
    static void BM_d128_##TAG##_rnd(benchmark::State& st) {                     \
        const auto& d = (DATASET);                                             \
        for (auto _ : st)                                                       \
            for (std::size_t i = 0; i < d.size(); ++i) {                        \
                D128 r = RND_FN(d.dx[i], d.dy[i], ROUND_TIES_TO_EVEN);         \
                benchmark::DoNotOptimize(r);                                    \
            }                                                                   \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());            \
    }                                                                           \
    BENCHMARK(BM_d128_##TAG##_tte);                                            \
    BENCHMARK(BM_d128_##TAG##_rnd)

// ---- Swift wrapper arm (decimal128-swift), opt-in -------------------------
//
// SWIFT_FN: a swift_d128_* shim entry (load x,y -> flag-bearing wrapper op ->
// store out). Mirrors the d128 bodies but over opaque SwiftD128 blobs through
// the dylib. When -DDECIMAL128C_BENCH_SWIFT is OFF these expand to a no-op so
// the two-way harness is unchanged. The shared swift_ctx is the d128 `&ctx`
// analog (one ties-to-even flag sink reused across the loop).
#ifdef DECIMAL128C_BENCH_SWIFT
#define BENCH_BINARY_SWIFT(TAG, SWIFT_FN)                                        \
    static void BM_swift_##TAG##_thr(benchmark::State& st) {                     \
        const auto& d = dataset_N();                                            \
        void* ctx = swift_ctx_make();                                           \
        SwiftD128 r;                                                             \
        for (auto _ : st)                                                        \
            for (std::size_t i = 0; i < d.size(); ++i) {                         \
                SWIFT_FN(&d.sx[i], &d.sy[i], ctx, &r);                           \
                benchmark::DoNotOptimize(r);                                     \
            }                                                                    \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());              \
        swift_ctx_free(ctx);                                                     \
    }                                                                            \
    static void BM_swift_##TAG##_lat(benchmark::State& st) {                     \
        const auto& d = dataset_lat();                                          \
        void* ctx = swift_ctx_make();                                           \
        SwiftD128 acc = d.sx[0];                                                 \
        for (auto _ : st)                                                        \
            for (std::size_t i = 0; i < d.size(); ++i)                           \
                SWIFT_FN(&acc, &d.sy[i], ctx, &acc);                            \
        benchmark::DoNotOptimize(acc);                                           \
        swift_ctx_free(ctx);                                                     \
    }                                                                            \
    BENCHMARK(BM_swift_##TAG##_thr);                                            \
    BENCHMARK(BM_swift_##TAG##_lat)
#define BENCH_THR_CLASS_SWIFT(TAG, CLS, SWIFT_FN)                               \
    static void BM_swift_##TAG(benchmark::State& st) {                           \
        const auto& d = dataset(CLS);                                           \
        void* ctx = swift_ctx_make();                                           \
        SwiftD128 r;                                                             \
        for (auto _ : st)                                                        \
            for (std::size_t i = 0; i < d.size(); ++i) {                         \
                SWIFT_FN(&d.sx[i], &d.sy[i], ctx, &r);                           \
                benchmark::DoNotOptimize(r);                                     \
            }                                                                    \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());              \
        swift_ctx_free(ctx);                                                     \
    }                                                                            \
    BENCHMARK(BM_swift_##TAG)
// Swift-INTERNAL-loop throughput: one C-ABI call runs the whole loop over the
// harness's own blob arrays (identical inputs to the libbid/d128 arms), so the
// per-op FFI cost is amortized and (CMO dylib) the kernel inlines into the Swift
// loop. DATASET is a `dataset(...)`/`dataset_N()` expression.
#define BENCH_SWIFTLOOP(TAG, DATASET, SWIFT_LOOP_FN)                            \
    static void BM_swiftL_##TAG(benchmark::State& st) {                         \
        const auto& d = (DATASET);                                             \
        void* ctx = swift_ctx_make();                                          \
        uint64_t sink = 0;                                                      \
        for (auto _ : st)                                                       \
            sink ^= SWIFT_LOOP_FN(d.sx.data(), d.sy.data(), (long)d.size(), ctx);\
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());             \
        benchmark::DoNotOptimize(sink);                                         \
        swift_ctx_free(ctx);                                                    \
    }                                                                           \
    BENCHMARK(BM_swiftL_##TAG)
// Swift-internal-loop LOWER RUNGS: _tte (no ctx) and _rnd (POD Round code) over
// the same identical-input blob arrays. No swift_ctx — the whole point is that
// no Context/Flags object exists on these paths. Pair with BENCH_RUNGS_C above
// and the BM_swiftL_##TAG (ctx) row to read the ARC cost of the flag sink.
#define BENCH_SWIFTLOOP_RUNGS(TAG, DATASET, TTE_LOOP_FN, RND_LOOP_FN)            \
    static void BM_swiftL_##TAG##_tte(benchmark::State& st) {                    \
        const auto& d = (DATASET);                                             \
        uint64_t sink = 0;                                                       \
        for (auto _ : st)                                                        \
            sink ^= TTE_LOOP_FN(d.sx.data(), d.sy.data(), (long)d.size());       \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());             \
        benchmark::DoNotOptimize(sink);                                          \
    }                                                                            \
    static void BM_swiftL_##TAG##_rnd(benchmark::State& st) {                    \
        const auto& d = (DATASET);                                             \
        uint64_t sink = 0;                                                       \
        for (auto _ : st)                                                        \
            sink ^= RND_LOOP_FN(d.sx.data(), d.sy.data(), (long)d.size(),        \
                                (long)ROUND_TIES_TO_EVEN);                       \
        st.SetItemsProcessed((int64_t)st.iterations() * d.size());             \
        benchmark::DoNotOptimize(sink);                                          \
    }                                                                            \
    BENCHMARK(BM_swiftL_##TAG##_tte);                                           \
    BENCHMARK(BM_swiftL_##TAG##_rnd)
#else
#define BENCH_BINARY_SWIFT(TAG, SWIFT_FN)         static_assert(true, "swift arm off")
#define BENCH_THR_CLASS_SWIFT(TAG, CLS, SWIFT_FN) static_assert(true, "swift arm off")
#define BENCH_SWIFTLOOP(TAG, DATASET, FN)         static_assert(true, "swift arm off")
#define BENCH_SWIFTLOOP_RUNGS(TAG, DATASET, A, B) static_assert(true, "swift arm off")
#endif

// Tier-1 worked examples.
// add: decomposed by alignment regime (SE same-exp / NE near / FE far) instead
// of the blended class-N throughput, which is skewed toward the far/unaligned
// path. (_lat below stays near-unit = aligned fast path.)
BENCH_THR_CLASS(add_SE, InputClass::SE, __bid128_add, d128_add_ctx);
BENCH_THR_CLASS(add_NE, InputClass::NE, __bid128_add, d128_add_ctx);
BENCH_THR_CLASS(add_FE, InputClass::FE, __bid128_add, d128_add_ctx);
BENCH_THR_CLASS_SWIFT(add_SE, InputClass::SE, swift_d128_add);
BENCH_THR_CLASS_SWIFT(add_NE, InputClass::NE, swift_d128_add);
BENCH_THR_CLASS_SWIFT(add_FE, InputClass::FE, swift_d128_add);

// sub: same alignment split. d128 subtract is x + (-y), so SE/NE/FE hit the same
// fast/unaligned paths as add but with the opposite like/unlike-sign branch.
BENCH_THR_CLASS(sub_SE, InputClass::SE, __bid128_sub, d128_subtract_ctx);
BENCH_THR_CLASS(sub_NE, InputClass::NE, __bid128_sub, d128_subtract_ctx);
BENCH_THR_CLASS(sub_FE, InputClass::FE, __bid128_sub, d128_subtract_ctx);
BENCH_THR_CLASS_SWIFT(sub_SE, InputClass::SE, swift_d128_sub);
BENCH_THR_CLASS_SWIFT(sub_NE, InputClass::NE, swift_d128_sub);
BENCH_THR_CLASS_SWIFT(sub_FE, InputClass::FE, swift_d128_sub);

BENCH_BINARY(add, __bid128_add, d128_add_ctx); // add_thr (class-N blend) + add_lat
BENCH_BINARY(mul, __bid128_mul, d128_multiply_ctx);
BENCH_BINARY(div, __bid128_div, d128_divide_ctx);
BENCH_BINARY_SWIFT(add, swift_d128_add);
BENCH_BINARY_SWIFT(mul, swift_d128_mul);
BENCH_BINARY_SWIFT(div, swift_d128_div);

// Swift-internal-loop arm: identical inputs to the libbid/d128 rows above, no
// per-op FFI. The decisive Swift-kernel-vs-C-kernel comparison.
BENCH_SWIFTLOOP(add_SE, dataset(InputClass::SE), swift_d128_add_loop);
BENCH_SWIFTLOOP(add_NE, dataset(InputClass::NE), swift_d128_add_loop);
BENCH_SWIFTLOOP(add_FE, dataset(InputClass::FE), swift_d128_add_loop);
BENCH_SWIFTLOOP(sub_SE, dataset(InputClass::SE), swift_d128_sub_loop);
BENCH_SWIFTLOOP(sub_NE, dataset(InputClass::NE), swift_d128_sub_loop);
BENCH_SWIFTLOOP(sub_FE, dataset(InputClass::FE), swift_d128_sub_loop);
BENCH_SWIFTLOOP(mul,    dataset_N(),             swift_d128_mul_loop);
BENCH_SWIFTLOOP(div,    dataset_N(),             swift_d128_div_loop);

// Lower rungs (tte/rnd) beside the ctx rows above: C-native + swift-internal
// loop, same datasets. The flag-sink-cost comparison the discussion is about —
// each rung's row sits next to its _ctx sibling for both ports.
BENCH_RUNGS_C(add_SE, dataset(InputClass::SE), d128_add_tte, d128_add_rnd);
BENCH_RUNGS_C(add_NE, dataset(InputClass::NE), d128_add_tte, d128_add_rnd);
BENCH_RUNGS_C(add_FE, dataset(InputClass::FE), d128_add_tte, d128_add_rnd);
BENCH_RUNGS_C(sub_SE, dataset(InputClass::SE), d128_subtract_tte, d128_subtract_rnd);
BENCH_RUNGS_C(sub_NE, dataset(InputClass::NE), d128_subtract_tte, d128_subtract_rnd);
BENCH_RUNGS_C(sub_FE, dataset(InputClass::FE), d128_subtract_tte, d128_subtract_rnd);
BENCH_RUNGS_C(mul,    dataset_N(),             d128_multiply_tte, d128_multiply_rnd);
BENCH_RUNGS_C(div,    dataset_N(),             d128_divide_tte, d128_divide_rnd);
BENCH_SWIFTLOOP_RUNGS(add_SE, dataset(InputClass::SE), swift_d128_add_tte_loop, swift_d128_add_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(add_NE, dataset(InputClass::NE), swift_d128_add_tte_loop, swift_d128_add_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(add_FE, dataset(InputClass::FE), swift_d128_add_tte_loop, swift_d128_add_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(sub_SE, dataset(InputClass::SE), swift_d128_sub_tte_loop, swift_d128_sub_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(sub_NE, dataset(InputClass::NE), swift_d128_sub_tte_loop, swift_d128_sub_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(sub_FE, dataset(InputClass::FE), swift_d128_sub_tte_loop, swift_d128_sub_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(mul,    dataset_N(),             swift_d128_mul_tte_loop, swift_d128_mul_rnd_loop);
BENCH_SWIFTLOOP_RUNGS(div,    dataset_N(),             swift_d128_div_tte_loop, swift_d128_div_rnd_loop);

// TODO: sqrt/exp (unary template), fma (ternary), compare (returns int/bool),
// Tier-2/Tier-3 rows, parametrize over input classes (SE/NE/FE/...), add the
// representation-conversion micro-bench, and a pre-timing correctness gate that
// asserts bit-identical BID output from both libraries.

// Custom main: run the correctness gate FIRST; refuse to benchmark on mismatch
// (skip with BENCH_SKIP_GATE=1 for harness debugging only).
int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;

    const char* skip = std::getenv("BENCH_SKIP_GATE");
    if (!(skip && std::strcmp(skip, "0") != 0)) {
        if (!run_correctness_gate()) {
            std::fprintf(stderr, "correctness gate FAILED -- refusing to report timings\n");
            return 1;
        }
    } else {
        std::fprintf(stderr, "WARNING: correctness gate SKIPPED (BENCH_SKIP_GATE set)\n");
    }

    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
