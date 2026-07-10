// SPDX-License-Identifier: MIT
// Standalone fixed-operand FMA microbenchmark for the decimal128-c core.
//
// Mirrors the Swift value-type methodology for cross-port comparability:
//   - fixed operands (parsed once, outside the timing loop)
//   - calibrate an iteration count, then adaptively grow to ~30ms/measurement
//   - report the MINIMUM over 7 repetitions
//   - a compiler black-box on the addend each iteration (prevents hoisting)
//   - clock via clock_gettime(CLOCK_MONOTONIC)
//
// FMA op: result = d128_fma_tte(lhs, rhs, self)  == lhs*rhs + self  (self = addend).
// Rows printed (exactly): "fma gen", "fma wide", "fma near".
//
// This is a STANDALONE fixed-operand arm (cross-port-comparable with the Swift/Rust/
// Zig value-type harnesses), deliberately NOT the swept Google-Benchmark bench_main.cpp
// (which is P-gen swept and not cross-port-comparable). It is not wired into CMake.
// Build (run Rfma, arm64) — build the core+primitive static libs verify-off, then link:
//   cmake -S . -B build-fma -DCMAKE_BUILD_TYPE=Release -DDECIMAL128_VERIFY=OFF \
//     && cmake --build build-fma --target core -j
//   cc -O3 -march=native -std=c11 -fwrapv \
//     -Icore/include -Iprimitive/include benchmark/cd128_fma_bench.c \
//     build-fma/core/libcore.a build-fma/primitive/libprimitive.a -lm -o cd128_fma_bench
//   ./cd128_fma_bench

#include <stdio.h>
#include <stdint.h>
#include <time.h>

#include "decimal128.h"

// ---- timing -----------------------------------------------------------------

static inline double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

// Compiler black-box: force the value to be "used"/reloaded so the optimizer
// cannot hoist the op out of the loop or fold across iterations.
static inline D128 blackbox(D128 v) {
    __asm__ volatile("" : "+r"(v.ubdLo64), "+r"(v.ubdHi64));
    return v;
}

// Volatile sink for results so the whole computation is observed.
static volatile int64_t g_sink;

static inline void consume(D128 v) {
    g_sink ^= v.ubdLo64 ^ v.ubdHi64;
}

// ---- the measured kernel ----------------------------------------------------
// One measurement: run `iters` FMA ops, black-boxing the addend each iteration.
static double measure_fma(D128 lhs, D128 rhs, D128 self, uint64_t iters) {
    double t0 = now_seconds();
    for (uint64_t i = 0; i < iters; i++) {
        D128 a = blackbox(self);
        D128 r = d128_fma_tte(lhs, rhs, a);
        consume(r);
    }
    double t1 = now_seconds();
    return t1 - t0;
}

// Calibrate to ~30ms/measurement, take the min over 7 reps, return ns/op.
static double bench_fma(D128 lhs, D128 rhs, D128 self) {
    const double target = 0.030; // 30 ms
    const int reps = 7;

    // Calibrate: grow iters until a single measurement exceeds the target.
    uint64_t iters = 1000;
    for (;;) {
        double dt = measure_fma(lhs, rhs, self, iters);
        if (dt >= target) {
            // Scale to hit ~target based on the observed rate.
            double scale = target / (dt > 0 ? dt : 1e-9);
            uint64_t next = (uint64_t)((double)iters * scale);
            iters = (next > iters) ? next : iters;
            break;
        }
        iters *= 4;
    }

    double best = 1e300;
    for (int r = 0; r < reps; r++) {
        double dt = measure_fma(lhs, rhs, self, iters);
        double ns = (dt * 1e9) / (double)iters;
        if (ns < best) best = ns;
    }
    return best;
}

// ---- operands ---------------------------------------------------------------

static D128 parse(const char *s) {
    D128 out;
    if (!d128_parse(s, &out)) {
        fprintf(stderr, "parse failed: %s\n", s);
    }
    return out;
}

int main(void) {
    const char *A34 = "12345.67890123456789012345678901234";
    const char *B34 = "98765.43210987654321098765432109876";

    D128 a34 = parse(A34);
    D128 b34 = parse(B34);

    // gen : self=2.5,   lhs=A34,        rhs=B34
    D128 gen_self = parse("2.5");
    double gen = bench_fma(a34, b34, gen_self);

    // wide: self=1E20,  lhs=A34,        rhs=B34
    D128 wide_self = parse("1E20");
    double wide = bench_fma(a34, b34, wide_self);

    // near: self=A34,   lhs=12345.678,  rhs=9876.54321
    D128 near_lhs = parse("12345.678");
    D128 near_rhs = parse("9876.54321");
    double near = bench_fma(near_lhs, near_rhs, a34);

    printf("%-9s %7.2f\n", "fma gen", gen);
    printf("%-9s %7.2f\n", "fma wide", wide);
    printf("%-9s %7.2f\n", "fma near", near);

    // Keep the sink observable so nothing is dead-code-eliminated.
    if (g_sink == 0x1234567) fprintf(stderr, "sink=%lld\n", (long long)g_sink);
    return 0;
}
