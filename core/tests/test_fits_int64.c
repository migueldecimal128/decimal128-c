// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdio.h>

#include "D128.h"
#include "D128Parse.h"
#include "D128ToIntegral.h"

// Range predicates d128_fitsInt64 / d128_fitsUInt64 (rounding-independent,
// conservative closed-interval semantics). Mirrors the Swift TestFitsInt64.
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
    // fitsInt64 in-range (range only, not integrality).
    CHECK(d128_fitsInt64(P("0")), "0 fits Int64");
    CHECK(d128_fitsInt64(P("-0")), "-0 fits Int64");
    CHECK(d128_fitsInt64(P("1")), "1 fits Int64");
    CHECK(d128_fitsInt64(P("-1")), "-1 fits Int64");
    CHECK(d128_fitsInt64(P("3.7")), "3.7 fits Int64");
    CHECK(d128_fitsInt64(P("-3.7")), "-3.7 fits Int64");
    CHECK(d128_fitsInt64(P("1E-10")), "1E-10 fits Int64");
    CHECK(d128_fitsInt64(P("9223372036854775807")), "Int64.max fits");
    CHECK(d128_fitsInt64(P("-9223372036854775808")), "Int64.min fits");

    // fitsInt64 out-of-range.
    CHECK(!d128_fitsInt64(P("9223372036854775808")), "Int64.max+1 does not fit");
    CHECK(!d128_fitsInt64(P("-9223372036854775809")), "Int64.min-1 does not fit");
    CHECK(!d128_fitsInt64(P("9223372036854775807.5")), "max+.5 conservative");
    CHECK(!d128_fitsInt64(P("18446744073709551615")), "UInt64.max does not fit Int64");
    CHECK(!d128_fitsInt64(P("1E100")), "1E100 does not fit");

    // fitsInt64 non-finite.
    CHECK(!d128_fitsInt64(P("NaN")), "NaN does not fit Int64");
    CHECK(!d128_fitsInt64(P("Infinity")), "Inf does not fit Int64");
    CHECK(!d128_fitsInt64(P("-Infinity")), "-Inf does not fit Int64");

    // fitsUInt64 in-range.
    CHECK(d128_fitsUInt64(P("0")), "0 fits UInt64");
    CHECK(d128_fitsUInt64(P("-0")), "-0 fits UInt64"); // negative zero converts to 0
    CHECK(d128_fitsUInt64(P("1")), "1 fits UInt64");
    CHECK(d128_fitsUInt64(P("3.7")), "3.7 fits UInt64");
    CHECK(d128_fitsUInt64(P("9223372036854775808")), ">Int64.max fits UInt64");
    CHECK(d128_fitsUInt64(P("18446744073709551615")), "UInt64.max fits");

    // fitsUInt64 rejects negatives and overflow.
    CHECK(!d128_fitsUInt64(P("-1")), "-1 does not fit UInt64");
    CHECK(!d128_fitsUInt64(P("-0.3")), "-0.3 does not fit UInt64"); // negative nonzero
    CHECK(!d128_fitsUInt64(P("18446744073709551616")), "UInt64.max+1 does not fit");
    CHECK(!d128_fitsUInt64(P("18446744073709551615.5")), "UInt64.max+.5 conservative");
    CHECK(!d128_fitsUInt64(P("NaN")), "NaN does not fit UInt64");
    CHECK(!d128_fitsUInt64(P("Infinity")), "Inf does not fit UInt64");

    if (failures == 0) {
        printf("test_fits_int64: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "test_fits_int64: %d failure(s)\n", failures);
    return 1;
}
