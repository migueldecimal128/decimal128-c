// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128Parse.h"
#include "D128ToIntegral.h"

// convert-to-int64 (value + INT64_MIN sentinel + invalidOperation flag) — the
// deferred dedup: no native vector for the directed int-conversion family yet,
// so it stays port-local. The divideInteger / remainder / round-to-integral
// value-sanity moved to the shared corpus (dectest dqDivideInt / dqRemainder /
// dqRemainderNear / dqToIntegral + native roundintegral_{ctx,quiet}.txt).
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

int main(void) {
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
        printf("to_int64: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "to_int64: %d failure(s)\n", failures);
    return 1;
}
