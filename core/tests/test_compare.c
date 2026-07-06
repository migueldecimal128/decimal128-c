// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128ArithCompare.h"
#include "D128Parse.h"

// Phase D: direct checks of the compare core -- cohort equality, cross-exponent
// magnitude ordering, non-finite ordering, and the quiet-vs-signaling NaN
// flag semantics (the corpus validates breadth; this pins the invariants).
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
    bool ok = d128_parse(s, &d);
    CHECK(ok, "parse '%s'", s);
    return d;
}

int main(void) {
    // Cohort equality: same value, different exponents, compares EQ.
    CHECK(d128_comparePartial(P("1"), P("1.0")) == CMP754_EQ, "1 == 1.0");
    CHECK(d128_comparePartial(P("1.5"), P("15E-1")) == CMP754_EQ, "1.5 == 15e-1");
    CHECK(d128_isEqual(P("100"), P("1E2")), "100 == 1e2");

    // Magnitude ordering across exponents.
    CHECK(d128_comparePartial(P("3"), P("5")) == CMP754_LT, "3 < 5");
    CHECK(d128_comparePartial(P("5"), P("3")) == CMP754_GT, "5 > 3");
    CHECK(d128_comparePartial(P("9.99E10"), P("1E11")) == CMP754_LT, "9.99e10 < 1e11");
    CHECK(d128_comparePartial(P("-2"), P("-1")) == CMP754_LT, "-2 < -1");
    CHECK(d128_comparePartial(P("-1"), P("1")) == CMP754_LT, "-1 < 1");

    // Signed zeros compare equal.
    CHECK(d128_comparePartial(P("0"), P("-0")) == CMP754_EQ, "0 == -0");
    CHECK(d128_comparePartial(P("0"), P("0.000")) == CMP754_EQ, "0 == 0.000");

    // Infinities.
    CHECK(d128_comparePartial(P("Infinity"), P("1E6000")) == CMP754_GT, "+inf > big");
    CHECK(d128_comparePartial(P("-Infinity"), P("Infinity")) == CMP754_LT, "-inf < +inf");
    CHECK(d128_comparePartial(P("Infinity"), P("Infinity")) == CMP754_EQ, "+inf == +inf");

    // NaN -> unordered (quiet).
    CHECK(d128_comparePartial(P("NaN"), P("1")) == CMP754_UNORDERED, "NaN unordered");
    CHECK(d128_isUnordered(P("NaN"), P("NaN")), "NaN NaN unordered");
    CHECK(!d128_isLess(P("NaN"), P("1")), "NaN not less");
    CHECK(d128_isNotLess(P("NaN"), P("1")), "NaN isNotLess true (unordered)");

    // Quiet ctx compare: qNaN raises NO flag; sNaN DOES.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        d128_comparePartial_ctx(P("NaN"), P("1"), &ctx);
        CHECK(!context_isSet(&ctx, EXC754_INVALID_OPERATION), "quiet compare qNaN: no flag");

        flags_clearAll(&fl);
        d128_comparePartial_ctx(d128_nan_64x64(false, true, 0, 0), P("1"), &ctx);
        CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "quiet compare sNaN: invalid flag");
    }

    // Signaling ctx compare: ANY NaN raises invalid.
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        d128_comparePartialSignaling_ctx(P("NaN"), P("1"), &ctx);
        CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "signaling compare qNaN: invalid flag");
    }

    if (failures == 0) {
        printf("compare: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "compare: %d failure(s)\n", failures);
    return 1;
}
