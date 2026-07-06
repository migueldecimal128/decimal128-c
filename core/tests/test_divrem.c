// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128ArithCompare.h"
#include "D128ArithDiv.h"
#include "D128Parse.h"
#include "D128ToIntegral.h"

// Phase D tail: divideInteger, remainder (trunc/near), round-to-integral, and
// convert-to-int64. No native corpus covers div/rem yet (dectest will), so
// these are hand-derived checks.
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
// Numeric equality (cohort-robust).
static bool eqv(D128 a, const char *s) { return d128_comparePartial(a, P(s)) == CMP754_EQ; }

int main(void) {
    Context *NIL = NULL;
    (void)NIL;

    // --- divideInteger: trunc(x/y), exact integer. ---
    CHECK(eqv(d128_divideInteger(P("7"), P("2")), "3"), "7 // 2 = 3");
    CHECK(eqv(d128_divideInteger(P("7"), P("3")), "2"), "7 // 3 = 2");
    CHECK(eqv(d128_divideInteger(P("-7"), P("2")), "-3"), "-7 // 2 = -3");
    CHECK(eqv(d128_divideInteger(P("10"), P("1")), "10"), "10 // 1 = 10");
    CHECK(eqv(d128_divideInteger(P("2"), P("7")), "0"), "2 // 7 = 0");
    CHECK(d128_qExp(d128_divideInteger(P("7"), P("2"))) == 0, "divideInteger qExp 0");

    // --- remainderTrunc: x - trunc(x/y)*y, sign of x. ---
    CHECK(eqv(d128_remainderTrunc(P("7"), P("2")), "1"), "7 rem 2 = 1");
    CHECK(eqv(d128_remainderTrunc(P("7"), P("3")), "1"), "7 rem 3 = 1");
    CHECK(eqv(d128_remainderTrunc(P("-7"), P("2")), "-1"), "-7 rem 2 = -1 (sign x)");
    CHECK(eqv(d128_remainderTrunc(P("10"), P("4")), "2"), "10 rem 4 = 2");
    CHECK(d128_isZER(d128_remainderTrunc(P("8"), P("4"))), "8 rem 4 = 0");

    // --- remainderNear: x - round(x/y, ties-even)*y. ---
    CHECK(eqv(d128_remainderNear(P("7"), P("2")), "-1"), "7 remNear 2 = -1 (3.5->4)");
    CHECK(eqv(d128_remainderNear(P("5"), P("2")), "1"), "5 remNear 2 = 1 (2.5->2)");
    CHECK(eqv(d128_remainderNear(P("10"), P("3")), "1"), "10 remNear 3 = 1");

    // --- round-to-integral. ---
    Flags fl = flags_make();
    Context ctx = context_ieee754(&fl);
    CHECK(eqv(d128_roundToIntegralTiesToEven_ctx(P("2.5"), &ctx), "2"), "round 2.5 -> 2 (even)");
    CHECK(eqv(d128_roundToIntegralTiesToEven_ctx(P("3.5"), &ctx), "4"), "round 3.5 -> 4 (even)");
    CHECK(eqv(d128_roundToIntegralTiesToEven_ctx(P("2.7"), &ctx), "3"), "round 2.7 -> 3");
    CHECK(eqv(d128_roundToIntegralTiesToEven_ctx(P("-2.5"), &ctx), "-2"), "round -2.5 -> -2");
    CHECK(eqv(d128_roundToIntegralTowardZero_ctx(P("2.9"), &ctx), "2"), "trunc 2.9 -> 2");
    CHECK(eqv(d128_roundToIntegralTowardZero_ctx(P("-2.9"), &ctx), "-2"), "trunc -2.9 -> -2");
    CHECK(eqv(d128_roundToIntegralTowardPositive_ctx(P("2.1"), &ctx), "3"), "ceil 2.1 -> 3");
    CHECK(eqv(d128_roundToIntegralTowardNegative_ctx(P("2.9"), &ctx), "2"), "floor 2.9 -> 2");
    // Non-Exact form: no inexact flag even though digits were dropped.
    flags_clearAll(&fl);
    d128_roundToIntegralTiesToEven_ctx(P("2.5"), &ctx);
    CHECK(!flags_isSet(&fl, EXC754_INEXACT), "non-Exact round: no inexact");
    // SignalInexact form: raises inexact when the value changes.
    flags_clearAll(&fl);
    CHECK(eqv(d128_roundToIntegralSignalInexact(P("2.5"), &ctx), "2"), "exact round 2.5 -> 2");
    CHECK(flags_isSet(&fl, EXC754_INEXACT), "SignalInexact: inexact raised");
    flags_clearAll(&fl);
    d128_roundToIntegralSignalInexact(P("5"), &ctx); // already integral
    CHECK(!flags_isSet(&fl, EXC754_INEXACT), "SignalInexact on integral: no inexact");

    // --- convertToInt64. ---
    CHECK(d128_toInt64TowardZero_ctxnull(P("7.9"), NULL) == 7, "toInt64 trunc 7.9 = 7");
    CHECK(d128_toInt64TowardZero_ctxnull(P("-7.9"), NULL) == -7, "toInt64 trunc -7.9 = -7");
    CHECK(d128_toInt64TiesToEven_ctxnull(P("2.5"), NULL) == 2, "toInt64 2.5 -> 2");
    CHECK(d128_toInt64TiesToEven_ctxnull(P("3.5"), NULL) == 4, "toInt64 3.5 -> 4");
    CHECK(d128_toInt64TowardZero_ctxnull(P("123456789"), NULL) == 123456789, "toInt64 exact");
    {
        Flags f2 = flags_make();
        Context c2 = context_ieee754(&f2);
        CHECK(d128_toInt64TowardZero_ctxnull(P("NaN"), &c2) == INT64_MIN, "toInt64 NaN -> INT64_MIN");
        CHECK(flags_isSet(&f2, EXC754_INVALID_OPERATION), "toInt64 NaN signals invalid");
        CHECK(d128_toInt64TowardZero_ctxnull(P("1E30"), &c2) == INT64_MIN, "toInt64 overflow -> INT64_MIN");
    }

    if (failures == 0) {
        printf("divrem: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "divrem: %d failure(s)\n", failures);
    return 1;
}
