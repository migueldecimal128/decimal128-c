// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128Parse.h"
#include "D128ToIntegral.h"
#include "Flags.h"

// d128_toUInt64TowardZero_ctxnull: truncate toward zero to UInt64.
// Mirrors the Swift TestToUInt64. NaN / infinity / negative-magnitude /
// overflow -> 0 + invalidOperation; a discarded fraction stays quiet.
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

// A valid conversion: expect `want`, and no invalidOperation flag raised.
static void okCase(const char *s, uint64_t want) {
    Flags sink = flags_make();
    Context ctx = context_ieee754(&sink);
    uint64_t got = d128_toUInt64TowardZero_ctxnull(P(s), &ctx);
    CHECK(got == want, "'%s' -> %llu (want %llu)",
          s, (unsigned long long)got, (unsigned long long)want);
    CHECK(!context_isSet(&ctx, EXC754_INVALID_OPERATION),
          "'%s' must NOT raise invalidOperation", s);
}

// An invalid conversion: expect 0 AND invalidOperation raised.
static void invalidCase(const char *s) {
    Flags sink = flags_make();
    Context ctx = context_ieee754(&sink);
    uint64_t got = d128_toUInt64TowardZero_ctxnull(P(s), &ctx);
    CHECK(got == 0, "'%s' invalid -> 0 (got %llu)", s, (unsigned long long)got);
    CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION),
          "'%s' must raise invalidOperation", s);
}

int main(void) {
    // VALID (toward-zero truncation; magnitude < 2^64).
    okCase("0", 0);
    okCase("-0", 0);
    okCase("1", 1);
    okCase("3.7", 3);
    okCase("-0.3", 0); // (-1, 0] truncates to 0, quiet
    okCase("255", 255);
    okCase("1E3", 1000);
    okCase("9223372036854775807", 9223372036854775807ULL);       // Int64.max
    okCase("9223372036854775808", 9223372036854775808ULL);       // > Int64.max
    okCase("10000000000000000000", 10000000000000000000ULL);     // 1e19
    okCase("18446744073709551615", 18446744073709551615ULL);     // UInt64.max
    okCase("18446744073709551615.9", 18446744073709551615ULL);   // fraction discarded

    // A valid in-range conversion does not raise invalidOperation (explicit).
    okCase("42", 42);

    // INVALID (-> 0 AND invalidOperation).
    invalidCase("-1");
    invalidCase("-3.7");
    invalidCase("18446744073709551616"); // UInt64.max + 1
    invalidCase("1E20");
    invalidCase("1E100");
    invalidCase("NaN");
    invalidCase("Infinity");
    invalidCase("-Infinity");

    if (failures == 0) {
        printf("test_to_uint64: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "test_to_uint64: %d failure(s)\n", failures);
    return 1;
}
