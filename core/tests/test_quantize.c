// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128ArithCompare.h"
#include "D128LogBScaleB.h"
#include "D128NextUpDown.h"
#include "D128NonComputational.h"
#include "D128Parse.h"

// Phase D tail: quantize / scaleB / logB / sameQuantum / quantum. No native
// corpus covers these yet (dectest will); hand-derived checks here.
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

static D128 P(const char *s) {
    D128 d;
    d128_parse(s, &d);
    return d;
}
static bool eqv(D128 a, const char *s) { return d128_comparePartial(a, P(s)) == CMP754_EQ; }

int main(void) {
    // --- quantize: result takes x's value rounded to y's exponent, x's sign. ---
    {
        D128 r = d128_quantize_tte(P("2.17"), P("0.001")); // finer: append zeros
        CHECK(eqv(r, "2.17") && d128_qExp(r) == -3, "quantize 2.17 to e-3 = 2.170");
        r = d128_quantize_tte(P("2.17"), P("0.1")); // coarser: rounds
        CHECK(eqv(r, "2.2") && d128_qExp(r) == -1, "quantize 2.17 to e-1 = 2.2");
        r = d128_quantize_tte(P("2"), P("0.001"));
        CHECK(eqv(r, "2") && d128_qExp(r) == -3, "quantize 2 to e-3 = 2.000");
        CHECK(d128_isZER(d128_quantize_tte(P("0"), P("1E5"))), "quantize 0 stays 0");
    }
    // quantize inexact + invalid.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        d128_quantize_ctx(P("2.17"), P("0.1"), &ctx);
        CHECK(flags_isSet(&fl, EXC754_INEXACT), "quantize coarser signals inexact");
        flags_clearAll(&fl);
        D128 r = d128_quantize_ctx(P("2"), P("Infinity"), &ctx);
        CHECK(d128_isNAN(r) && flags_isSet(&fl, EXC754_INVALID_OPERATION), "quantize one inf -> NaN+invalid");
        CHECK(d128_isINF(d128_quantize_tte(P("-Infinity"), P("Infinity"))), "quantize both inf");
    }
    // quantize _rnd rung: rounding as a value, no flag sink. Direction is honored
    // and the result matches the _ctx rung fed the same direction.
    {
        // 2.175 -> e-2 : toward-zero truncates to 2.17, ties-even rounds to 2.18.
        CHECK(eqv(d128_quantize_rnd(P("2.175"), P("0.01"), ROUND_TOWARD_ZERO), "2.17"),
              "quantize_rnd toward-zero truncates");
        CHECK(eqv(d128_quantize_rnd(P("2.175"), P("0.01"), ROUND_TIES_TO_EVEN), "2.18"),
              "quantize_rnd ties-even rounds");
        Flags fl = flags_make();
        Context ctx = context_make(ROUND_TOWARD_ZERO, &fl);
        CHECK(d128_comparePartial(d128_quantize_rnd(P("2.175"), P("0.01"), ROUND_TOWARD_ZERO),
                                  d128_quantize_ctx(P("2.175"), P("0.01"), &ctx)) == CMP754_EQ,
              "quantize_rnd == quantize_ctx for same direction");
    }

    // --- scaleB: x * 10^delta. ---
    CHECK(eqv(d128_scaleB_ctxnull(P("1.5"), 3, NULL), "1500"), "scaleB 1.5 e+3 = 1500");
    CHECK(eqv(d128_scaleB_ctxnull(P("1.5"), -3, NULL), "0.0015"), "scaleB 1.5 e-3 = 0.0015");
    CHECK(d128_isINF(d128_scaleB_ctxnull(P("Infinity"), 5, NULL)), "scaleB inf = inf");
    CHECK(d128_qExp(d128_scaleB_ctxnull(P("1.5"), 3, NULL)) == 2, "scaleB shifts qExp");

    // --- logB: adjusted exponent. ---
    CHECK(eqv(d128_logB_ctxnull(P("1000"), NULL), "3"), "logB 1000 = 3");
    CHECK(eqv(d128_logB_ctxnull(P("0.001"), NULL), "-3"), "logB 0.001 = -3");
    CHECK(eqv(d128_logB_ctxnull(P("1"), NULL), "0"), "logB 1 = 0");
    CHECK(eqv(d128_logB_ctxnull(P("9.99"), NULL), "0"), "logB 9.99 = 0");
    CHECK(d128_isINF(d128_logB_ctxnull(P("Infinity"), NULL)), "logB inf = inf");
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 r = d128_logB_ctxnull(P("0"), &ctx);
        CHECK(d128_isINF(r) && d128_isNegative(r), "logB 0 = -inf");
        CHECK(flags_isSet(&fl, EXC754_DIVISION_BY_ZERO), "logB 0 signals divByZero");
    }

    // --- sameQuantum. ---
    CHECK(d128_isSameQuantum(P("1.0"), P("2.0")), "1.0 ~q 2.0 (both e-1)");
    CHECK(!d128_isSameQuantum(P("1.0"), P("1.00")), "1.0 !~q 1.00");
    CHECK(d128_isSameQuantum(P("Infinity"), P("-Infinity")), "inf ~q inf");
    CHECK(d128_isSameQuantum(P("NaN"), P("sNaN")), "NaN ~q NaN");
    CHECK(!d128_isSameQuantum(P("1.0"), P("Infinity")), "finite !~q inf");

    // --- quantum (encoded exponent). ---
    CHECK(d128_quantumInt_ctxnull(P("1.00"), NULL) == -2, "quantum 1.00 = -2");
    CHECK(d128_quantumInt_ctxnull(P("5"), NULL) == 0, "quantum 5 = 0");
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        CHECK(d128_quantumInt_ctxnull(P("Infinity"), &ctx) == INT64_MIN, "quantum inf = INT64_MIN");
        CHECK(flags_isSet(&fl, EXC754_INVALID_OPERATION), "quantum non-finite signals invalid");
    }

    // --- nextUp / nextDown. ---
    CHECK(eqv(d128_nextUp_ctxnull(P("0"), NULL), "1E-6176"), "nextUp +0 = min subnormal");
    CHECK(eqv(d128_nextDown_ctxnull(P("0"), NULL), "-1E-6176"), "nextDown +0 = -min subnormal");
    CHECK(d128_isINF(d128_nextUp_ctxnull(P("Infinity"), NULL)), "nextUp +inf = +inf");
    {
        D128 mn = d128_nextUp_ctxnull(P("-Infinity"), NULL); // most-negative finite
        CHECK(d128_isFNZ(mn) && d128_isNegative(mn), "nextUp -inf = max finite negative");
        D128 mx = d128_nextDown_ctxnull(P("Infinity"), NULL);
        CHECK(d128_isFNZ(mx) && !d128_isNegative(mx), "nextDown +inf = max finite positive");
    }
    CHECK(d128_isQNAN(d128_nextUp_ctxnull(P("NaN"), NULL)), "nextUp NaN = NaN");
    // Round trip and duality.
    CHECK(eqv(d128_nextDown_ctxnull(d128_nextUp_ctxnull(P("5"), NULL), NULL), "5"), "nextDown(nextUp(5)) = 5");
    {
        D128 x = P("3.5");
        CHECK(d128_bitwiseEQ(d128_nextDown_ctxnull(x, NULL), d128_negate(d128_nextUp_ctxnull(d128_negate(x), NULL))),
              "nextDown(x) == -nextUp(-x)");
    }

    if (failures == 0) {
        printf("quantize: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "quantize: %d failure(s)\n", failures);
    return 1;
}
