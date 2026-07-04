// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "D128.h"
#include "D128NonComputational.h"

// Phase B: the D128 type -- encode/decode round trips, the bit-pattern
// predicates, and the non-finite factories vs. the precomputed constants.
// No corpus oracle yet (that arrives with Rosetta in Phase R0); these are
// structural self-checks.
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
    // --- Non-finite constants must equal their runtime factories (catches a
    // transcription error in the hand-written bit patterns). ---
    CHECK(d128_bitwiseEQ(d128_nan_64x64(false, false, 0, 0), D128_QNAN0), "QNAN0 factory");
    CHECK(d128_bitwiseEQ(d128_nan_64x64(false, true, 0, 0), D128_SNAN0), "SNAN0 factory");
    CHECK(d128_bitwiseEQ(d128_infinity(false), D128_POS_INFINITY), "POS_INF factory");
    CHECK(d128_bitwiseEQ(d128_infinity(true), D128_NEG_INFINITY), "NEG_INF factory");

    // --- Class predicates on the canonical non-finites. ---
    CHECK(d128_isNAN(D128_QNAN0) && d128_isQNAN(D128_QNAN0) && !d128_isSNAN(D128_QNAN0), "QNAN0 class");
    CHECK(d128_isNAN(D128_SNAN0) && d128_isSNAN(D128_SNAN0) && !d128_isQNAN(D128_SNAN0), "SNAN0 class");
    CHECK(d128_isINF(D128_POS_INFINITY) && !d128_isNegative(D128_POS_INFINITY), "+inf class");
    CHECK(d128_isINF(D128_NEG_INFINITY) && d128_isNegative(D128_NEG_INFINITY), "-inf class");
    CHECK(d128_isNonFinite(D128_QNAN0) && !d128_isFinite(D128_QNAN0), "QNAN0 nonfinite");
    CHECK(d128_isNonFinite(D128_POS_INFINITY) && !d128_isFinite(D128_POS_INFINITY), "+inf nonfinite");

    CHECK(d128_ieeeClass(D128_SNAN0) == CLASS_SIGNALING_NAN, "ieeeClass sNaN");
    CHECK(d128_ieeeClass(D128_QNAN0) == CLASS_QUIET_NAN, "ieeeClass qNaN");
    CHECK(d128_ieeeClass(D128_POS_INFINITY) == CLASS_POSITIVE_INFINITY, "ieeeClass +inf");
    CHECK(d128_ieeeClass(D128_NEG_INFINITY) == CLASS_NEGATIVE_INFINITY, "ieeeClass -inf");

    // --- quieted turns an sNaN into a qNaN with same payload bits otherwise. ---
    D128 q = d128_quieted(D128_SNAN0);
    CHECK(d128_isQNAN(q) && !d128_isSNAN(q), "quieted SNAN0 -> qNaN");

    // --- NaN payload round trip. ---
    U128 pl = u128(0x0123456789ABCDEFLL, 0x1A2B);
    D128 n = d128_nan_64x64(true, false, pl.dw0, pl.dw1);
    CHECK(d128_isNAN(n) && d128_isNegative(n), "nan payload sign");
    U128 got = d128_nanPayload(n);
    CHECK(got.dw0 == pl.dw0 && got.dw1 == pl.dw1, "nan payload round trip: %llx:%llx",
          (unsigned long long)got.dw1, (unsigned long long)got.dw0);
    CHECK(d128_nanPayload(D128_QNAN0).dw0 == 0 && d128_nanPayload(D128_QNAN0).dw1 == 0,
          "QNAN0 payload zero");

    // --- Finite encode/decode: sign, qExp, coefficient round trip. ---
    {
        U128 coeff = u128(0x00000000075BCD15LL, 0); // 123456789
        D128 d = d128_fromSignQExpCoeff(true, -3, coeff);
        CHECK(d128_isFinite(d) && d128_isFNZ(d), "finite predicates");
        CHECK(d128_isNegative(d), "finite sign");
        CHECK(d128_qExp(d) == -3, "finite qExp: %d", d128_qExp(d));
        U128 c = d128_u128(d);
        CHECK(c.dw0 == coeff.dw0 && c.dw1 == coeff.dw1, "finite coeff round trip");
        CHECK(d128_digitLen(d) == 9, "digitLen 123456789: %d", d128_digitLen(d));
        // sciExp = qExp + digitLen - 1 = -3 + 9 - 1 = 5.
        CHECK(d128_sciExp(d) == 5, "sciExp: %d", d128_sciExp(d));
    }

    // --- A coefficient using the top of the 49-bit hi word. ---
    {
        // 10^33: dw values from the pow10 table.
        U128 coeff = pow10U128(33);
        D128 d = d128_fromSignQExpCoeff(false, 0, coeff);
        U128 c = d128_u128(d);
        CHECK(c.dw0 == coeff.dw0 && c.dw1 == coeff.dw1, "10^33 coeff round trip");
        CHECK(d128_digitLen(d) == 34, "digitLen 10^33 == 34: %d", d128_digitLen(d));
        CHECK(!d128_isNegative(d) && d128_isFinite(d), "10^33 finite positive");
    }

    // --- Zero. ---
    {
        D128 z = d128_zero(false, 0);
        CHECK(d128_isZER(z) && d128_isFinite(z) && !d128_isFNZ(z), "zero predicates");
        CHECK(d128_ieeeClass(z) == CLASS_POSITIVE_ZERO, "+0 class");
        D128 nz = d128_zero(true, -10);
        CHECK(d128_isZER(nz) && d128_isNegative(nz), "negative zero");
        CHECK(d128_qExp(nz) == -10, "zero keeps qExp");
        CHECK(d128_ieeeClass(nz) == CLASS_NEGATIVE_ZERO, "-0 class");
    }

    // --- fromInt: sign and magnitude. ---
    {
        D128 p = d128_fromInt64(123456789);
        CHECK(!d128_isNegative(p) && d128_u128(p).dw0 == 123456789, "fromInt positive");
        D128 m = d128_fromInt64(-42);
        CHECK(d128_isNegative(m) && d128_u128(m).dw0 == 42, "fromInt negative magnitude");
        CHECK(d128_isZER(d128_fromInt64(0)), "fromInt 0 is zero");
        // branchless fromInt matches the branching ctor.
        CHECK(d128_bitwiseEQ(d128_fromInt64(-42), d128_fromInt64Value(-42)), "fromInt == ctor (neg)");
        CHECK(d128_bitwiseEQ(d128_fromInt64(987654321), d128_fromInt64Value(987654321)),
              "fromInt == ctor (pos)");
    }

    // --- Non-computational sign ops. ---
    {
        D128 a = d128_fromInt64(7);
        D128 neg = d128_negate(a);
        CHECK(d128_isNegative(neg) && d128_u128(neg).dw0 == 7, "negate");
        CHECK(d128_bitwiseEQ(d128_negate(neg), a), "double negate identity");
        CHECK(d128_bitwiseEQ(d128_negateIf(a, false), a), "negateIf false = identity");
        CHECK(d128_bitwiseEQ(d128_negateIf(a, true), neg), "negateIf true = negate");
        CHECK(d128_bitwiseEQ(d128_abs(neg), a), "abs of negative");
        CHECK(d128_bitwiseEQ(d128_abs(a), a), "abs of positive");
        CHECK(d128_isNegative(d128_copySign(a, neg)), "copySign takes donor sign");
        CHECK(!d128_isNegative(d128_copySign(neg, a)), "copySign clears with positive donor");
    }

    // --- packed-field constructor agrees with the sign/qExp/coeff one. ---
    {
        U128 coeff = u128(0x42, 0x99);
        D128 viaSign = d128_fromSignQExpCoeff(true, 100, coeff);
        int64_t qExpAndSignBit = ((int64_t)100 << 1) | 1; // qExp in bits, sign in bit 0
        D128 viaPacked = d128_fromPackedQExpCoeff(qExpAndSignBit, coeff);
        CHECK(d128_bitwiseEQ(viaSign, viaPacked), "packed ctor == sign/qExp ctor");
    }

    if (failures == 0) {
        printf("d128: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "d128: %d failure(s)\n", failures);
    return 1;
}
