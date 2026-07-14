// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "D38.h"
#include "D38AddSub.h"
#include "D38Compare.h"
#include "D38Div.h"
#include "D38Fma.h"
#include "D38RoundToIntegral.h"
#include "D38Sqrt.h"

// Phase G: D38 extended-precision engine sanity. Exact small-value cases (where
// the 38-digit result fits in <= 34 digits so it can be compared as a D128) plus
// structural checks. The deep validation is exp/ln/log10 vs the golden oracle.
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

static D38 P(const char *s) { return d38_parse(s); }

// Numeric (sign-aware, cohort-robust) D38 equality: a D38 result (often 38
// digits) compared to the parsed expectation by value.
static bool eqv(D38 a, const char *s) {
    D38 b = P(s);
    bool az = d38_isZero(a), bz = d38_isZero(b);
    if (az || bz) { return az && bz; }
    return d38_signFlag(a) == d38_signFlag(b) && d38_cmpMag(a, b) == 0;
}

int main(void) {
    // --- multiply / square. ---
    CHECK(eqv(d38_multiply(P("3"), P("4")), "12"), "3*4 = 12");
    CHECK(eqv(d38_multiply(P("1.5"), P("1.5")), "2.25"), "1.5*1.5 = 2.25");
    CHECK(eqv(d38_multiply(P("-2"), P("3")), "-6"), "-2*3 = -6");
    CHECK(eqv(d38_square(P("1.5")), "2.25"), "1.5^2 = 2.25");
    CHECK(eqv(d38_multiply(P("0"), P("5")), "0"), "0*5 = 0");

    // --- add / subtract. ---
    CHECK(eqv(d38_add(P("1.5"), P("2.5")), "4"), "1.5+2.5 = 4");
    CHECK(eqv(d38_add(P("1"), P("0.0001")), "1.0001"), "unaligned add");
    CHECK(eqv(d38_subtract(P("5"), P("3")), "2"), "5-3 = 2");
    CHECK(eqv(d38_subtract(P("1"), P("1")), "0"), "1-1 = 0");
    CHECK(eqv(d38_add(P("-7"), P("3")), "-4"), "-7+3 = -4");
    CHECK(eqv(d38_subtract(P("0.3"), P("0.1")), "0.2"), "0.3-0.1 = 0.2 (exact in decimal)");

    // --- divide. ---
    CHECK(eqv(d38_divide(P("1"), P("4")), "0.25"), "1/4 = 0.25");
    CHECK(eqv(d38_divide(P("1"), P("8")), "0.125"), "1/8 = 0.125");
    CHECK(eqv(d38_divide(P("6"), P("3")), "2"), "6/3 = 2");
    CHECK(d38_digitLen(d38_divide(P("1"), P("3"))) == 38, "1/3 carries 38 digits");

    // --- sqrt. ---
    CHECK(eqv(d38_sqrt(P("4")), "2"), "sqrt(4) = 2");
    CHECK(eqv(d38_sqrt(P("9")), "3"), "sqrt(9) = 3");
    CHECK(eqv(d38_sqrt(P("2.25")), "1.5"), "sqrt(2.25) = 1.5");
    CHECK(d38_digitLen(d38_sqrt(P("2"))) == 38 && !d38_signFlag(d38_sqrt(P("2"))),
          "sqrt(2) is 38 positive digits");
    CHECK(d38_isZero(d38_sqrt(P("0"))), "sqrt(0) = 0");

    // --- fma. ---
    CHECK(eqv(d38_fma(P("2"), P("3"), P("1")), "7"), "2*3+1 = 7");
    CHECK(eqv(d38_fma(P("2"), P("3"), P("0")), "6"), "2*3+0 = 6");
    CHECK(eqv(d38_fma(P("0"), P("3"), P("5")), "5"), "0*3+5 = 5");
    CHECK(eqv(d38_fma(P("1.5"), P("2"), P("-3")), "0"), "1.5*2-3 = 0");

    // --- compare. ---
    CHECK(d38_cmpMag(P("3"), P("5")) < 0, "|3| < |5|");
    CHECK(d38_cmpMag(P("5"), P("3")) > 0, "|5| > |3|");
    CHECK(d38_cmpMag(P("1.0"), P("1")) == 0, "|1.0| == |1|");

    // --- roundToIntegralTiesToAway. ---
    CHECK(eqv(d38_roundToIntegralTiesToAway(P("2.5")), "3"), "round-away 2.5 -> 3");
    CHECK(eqv(d38_roundToIntegralTiesToAway(P("-2.5")), "-3"), "round-away -2.5 -> -3");
    CHECK(eqv(d38_roundToIntegralTiesToAway(P("2.4")), "2"), "round-away 2.4 -> 2");
    CHECK(eqv(d38_roundToIntegralTiesToAway(P("0.5")), "1"), "round-away 0.5 -> 1");
    CHECK(eqv(d38_roundToIntegralTiesToAway(P("7")), "7"), "round-away integral");

    // --- toLongOrMin. ---
    CHECK(d38_toLongOrMin(P("42")) == 42, "toLong 42");
    CHECK(d38_toLongOrMin(P("-1000")) == -1000, "toLong -1000");
    CHECK(d38_toLongOrMin(P("100")) == 100, "toLong 100 (qExp>0 path)");
    CHECK(d38_toLongOrMin(P("2.5")) == INT64_MIN, "toLong non-integer -> sentinel");
    CHECK(d38_toLongOrMin(P("0")) == 0, "toLong 0");

    // --- fromInt. ---
    CHECK(eqv(d38_fromInt32(7), "7"), "fromInt 7");
    CHECK(eqv(d38_fromInt32(-123), "-123"), "fromInt -123");
    CHECK(d38_sciExp(P("1000")) == 3 && d38_sciExp(P("0.001")) == -3, "sciExp");

    if (failures == 0) {
        printf("d38: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "d38: %d failure(s)\n", failures);
    return 1;
}
