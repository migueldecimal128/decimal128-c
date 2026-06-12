// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128Parse.h"

// Phase C: D128 string parsing. Parsed values are cross-checked against
// directly-constructed D128s (parse routes finite values through Finalize, so
// this also exercises the rounding path end to end), plus the non-finite words
// and failure/flag behavior.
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

// Parse s and assert it equals d128_fromSignQExpCoeff(sign, qExp, coeff).
static void checkFinite(const char *s, bool sign, int qExp, U128 coeff) {
    D128 got;
    bool ok = d128_parse(s, &got);
    CHECK(ok, "parse '%s' succeeds", s);
    if (!ok) { return; }
    D128 want = d128_fromSignQExpCoeff(sign, qExp, coeff);
    CHECK(d128_bitwiseEQ(got, want),
          "parse '%s': got %llx:%llx want %llx:%llx", s,
          (unsigned long long)got.ubdHi64, (unsigned long long)got.ubdLo64,
          (unsigned long long)want.ubdHi64, (unsigned long long)want.ubdLo64);
}

int main(void) {
    // --- Finite values (value + cohort exponent). ---
    checkFinite("0", false, 0, u128(0, 0));
    checkFinite("1", false, 0, u128(1, 0));
    checkFinite("-1", true, 0, u128(1, 0));
    checkFinite("123456789", false, 0, u128(123456789, 0));
    checkFinite("-123.45", true, -2, u128(12345, 0));
    checkFinite("1.00", false, -2, u128(100, 0));      // trailing zeros preserved
    checkFinite("1E5", false, 5, u128(1, 0));
    checkFinite("1.5E-3", false, -4, u128(15, 0));
    checkFinite("1_000", false, 0, u128(1000, 0));     // digit separators
    checkFinite("+42", false, 0, u128(42, 0));
    checkFinite("0.001", false, -3, u128(1, 0));

    // --- A full 34-digit coefficient is exact. ---
    {
        // 10^33 has 34 digits.
        D128 got;
        bool ok = d128_parse("1000000000000000000000000000000000", &got); // 10^33
        CHECK(ok && d128_digitLen(got) == 34, "34-digit exact");
        U128 c = d128_u128(got), e = pow10U128(33);
        CHECK(c.dw0 == e.dw0 && c.dw1 == e.dw1, "34-digit coeff is 10^33");
    }

    // --- 35 digits rounds to 34 (finite, no trap). ---
    {
        D128 got;
        bool ok = d128_parse("12345678901234567890123456789012345", &got); // 35 digits
        CHECK(ok && d128_isFinite(got) && d128_digitLen(got) <= 34, "35-digit rounds to <=34");
    }

    // --- Non-finites (case-insensitive). ---
    {
        D128 d;
        CHECK(d128_parse("Infinity", &d) && d128_isINF(d) && !d128_isNegative(d), "Infinity");
        CHECK(d128_parse("-inf", &d) && d128_isINF(d) && d128_isNegative(d), "-inf");
        CHECK(d128_parse("INF", &d) && d128_isINF(d), "INF");
        CHECK(d128_parse("NaN", &d) && d128_isQNAN(d), "NaN");
        CHECK(d128_parse("-nan", &d) && d128_isQNAN(d) && d128_isNegative(d), "-nan");
        CHECK(d128_parse("sNaN", &d) && d128_isSNAN(d), "sNaN");
        CHECK(d128_parse("NaN123", &d) && d128_isNAN(d)
                  && d128_nanPayload(d).dw0 == 123 && d128_nanPayload(d).dw1 == 0,
              "NaN payload 123");
    }

    // --- Syntactic failures return false. ---
    {
        D128 d;
        CHECK(!d128_parse("", &d), "empty string fails");
        CHECK(!d128_parse("abc", &d), "garbage fails");
        CHECK(!d128_parse("1.2.3", &d), "double dot fails");
        CHECK(!d128_parse("1e", &d), "no exponent digit fails");
        CHECK(!d128_parse("1x", &d), "trailing junk fails");
        CHECK(!d128_parse("in", &d), "partial infinity fails");
    }

    // --- Failure on a context raises INVALID_OPERATION; success does not. ---
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 d;
        bool ok = d128_parse_ctx("not-a-number", &ctx, &d);
        CHECK(!ok && context_isSet(&ctx, EXC754_INVALID_OPERATION), "parse failure signals invalidOp");

        Flags fl2 = flags_make();
        Context ctx2 = context_ieee754(&fl2);
        ok = d128_parse_ctx("3.14", &ctx2, &d);
        CHECK(ok && !context_isSet(&ctx2, EXC754_INVALID_OPERATION), "parse success: no invalidOp");
    }

    // --- parseOrNaN never fails. ---
    CHECK(d128_isQNAN(d128_parseOrNaN("garbage")), "parseOrNaN -> qNaN on failure");
    {
        D128 v = d128_parseOrNaN("2.5");
        CHECK(d128_bitwiseEQ(v, d128_fromSignQExpCoeff(false, -1, u128(25, 0))), "parseOrNaN value");
    }

    if (failures == 0) {
        printf("parse: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "parse: %d failure(s)\n", failures);
    return 1;
}
