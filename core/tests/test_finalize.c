// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "Finalize.h"

// Phase C: Finalize branch coverage. Targeted, hand-derived cases for the fast
// path, precision truncation, ties-to-even rounding + INEXACT signaling, the
// clamp/overflow boundary, and swamped underflow. (The divider underneath is
// GMP-oracle-checked in test_core_divpow10; the full corpus arrives in R0.)
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

static U128 u128(int64_t lo, int64_t hi) {
    U128 v = {.dw0 = lo, .dw1 = hi};
    return v;
}

int main(void) {
    // 1. Exact canonical input passes through untouched.
    {
        D128 d = finalize_128_quiet(false, 5, u128(12345, 0), RESIDUE_EXACT);
        CHECK(d128_isFinite(d) && !d128_isNegative(d), "exact: finite positive");
        CHECK(d128_qExp(d) == 5, "exact: qExp preserved (%d)", d128_qExp(d));
        CHECK(d128_u128(d).dw0 == 12345 && d128_u128(d).dw1 == 0, "exact: coeff preserved");
    }

    // 2. Zero coefficient keeps its cohort exponent and sign.
    {
        D128 d = finalize_128_quiet(true, -3, u128(0, 0), RESIDUE_EXACT);
        CHECK(d128_isZER(d) && d128_isNegative(d), "zero: negative zero");
        CHECK(d128_qExp(d) == -3, "zero: qExp preserved");
    }

    // 3. Precision truncation: 10^34 (35 digits) scales down one decade exactly
    //    to 10^33 (34 digits) with qExp bumped, no rounding (EXACT).
    {
        D128 d = finalize_128_quiet(false, 0, pow10U128(34), RESIDUE_EXACT);
        CHECK(d128_qExp(d) == 1, "trunc: qExp bumped to 1 (%d)", d128_qExp(d));
        U128 c = d128_u128(d), e = pow10U128(33);
        CHECK(c.dw0 == e.dw0 && c.dw1 == e.dw1, "trunc: coeff is 10^33");
        CHECK(d128_digitLen(d) == 34, "trunc: 34 digits");
    }

    // 4. Ties-to-even at the half boundary: even retained digit stays, odd
    //    rounds up; both signal INEXACT.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 even = finalize_128_ctxnull(false, 0, u128(2, 0), RESIDUE_HALF, ctx.round, &ctx);
        CHECK(d128_u128(even).dw0 == 2, "ties-even: even digit stays 2");
        CHECK(context_isSet(&ctx, EXC754_INEXACT), "ties-even: inexact raised");

        Flags fl2 = flags_make();
        Context ctx2 = context_ieee754(&fl2);
        D128 odd = finalize_128_ctxnull(false, 0, u128(3, 0), RESIDUE_HALF, ctx2.round, &ctx2);
        CHECK(d128_u128(odd).dw0 == 4, "ties-even: odd digit rounds 3->4 (%lld)",
              (long long)d128_u128(odd).dw0);
        CHECK(context_isSet(&ctx2, EXC754_INEXACT), "ties-even odd: inexact raised");
    }

    // 5. Clamp: 5e6113 is representable as 500e6111 (exact, no signal).
    {
        D128 d = finalize_128_quiet(false, 6113, u128(5, 0), RESIDUE_EXACT);
        CHECK(d128_isFinite(d), "clamp: finite");
        CHECK(d128_qExp(d) == 6111, "clamp: qExp clamped to 6111 (%d)", d128_qExp(d));
        CHECK(d128_u128(d).dw0 == 500, "clamp: coeff scaled to 500 (%lld)",
              (long long)d128_u128(d).dw0);
    }

    // 6. Overflow: 5e6200 cannot be clamped (too many digits) -> +infinity under
    //    ties-to-even, and signals overflow+inexact.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 d = finalize_128_ctxnull(false, 6200, u128(5, 0), RESIDUE_EXACT, ctx.round, &ctx);
        CHECK(d128_isINF(d) && !d128_isNegative(d), "overflow: +inf");
        CHECK(context_isOverflow(&ctx) && context_isSet(&ctx, EXC754_INEXACT),
              "overflow: overflow+inexact raised");
    }

    // 7. Swamped underflow: 5e-7000 collapses to +0 at qExp -6176 under
    //    ties-to-even, signaling underflow+inexact.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 d = finalize_128_ctxnull(false, -7000, u128(5, 0), RESIDUE_EXACT, ctx.round, &ctx);
        CHECK(d128_isZER(d), "underflow: collapses to zero");
        CHECK(d128_qExp(d) == -6176, "underflow: qExp -6176 (%d)", d128_qExp(d));
        CHECK(context_isUnderflow(&ctx) && context_isSet(&ctx, EXC754_INEXACT),
              "underflow: underflow+inexact raised");
    }

    if (failures == 0) {
        printf("finalize: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "finalize: %d failure(s)\n", failures);
    return 1;
}
