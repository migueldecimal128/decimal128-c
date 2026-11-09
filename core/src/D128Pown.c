// SPDX-License-Identifier: MIT
#include "D128Pown.h"

#include <stddef.h> // NULL

#include "D128ArithCompare.h" // cmpMagFnzFnz
#include "D128ArithDiv.h"     // d128_divide_rnd_ctxnull
#include "D128ArithMul.h"     // d128_square_rnd_ctxnull
#include "D128LogD48.h"       // d48_fromD128
#include "D48.h"              // d48_square, d48_multiply, d48_fromInt32, accessors
#include "D48Decide.h"        // finalizeD48_ctxnull, d48_forceInexact, d48_exactWithPreferred
#include "D48Div.h"           // d48_divide
#include "Finalize.h"         // finalize_128_ctxnull, finalizeOverflow_ctxnull, finalizeUnderflowFullySwamped
#include "PrimitiveTables.h"  // pow10U128
#include "Tier0.h"            // clz_int_64, ctz_int_64
#include "U128Arith.h"        // shl/shr/mul_128, cmp_int_128x128
#include "U128DivRem.h"       // divRem_q128r64_128x64
#include "U256Mul.h"          // mul_256_128x128
#include "Verify.h"

// IEEE 754-2019 §9.2 pown -- ported from the Swift reference (D128Pown.swift):
// left-to-right binary exponentiation in the 48-digit D48 domain with a single
// final round (n >= 3 and n <= -2; n <= -2 first tries the exact 2^a / 5^b
// rule), exact fast paths for n in {0, +-1, 2} and |x| in {1, 10}, plus the
// special classes. Correctly rounded except in the documented 1-ulp gap for
// bases very close to 1 in directed modes (CrossPlatformArchitecture.md §12,
// "Transcendental Accuracy").
//
// n is an int: every negation of n, and every product with |n|, is done in
// int64_t (|INT_MIN| does not fit an int; D48CWorkOrder.md Phase 4).

static D128 pownFNZ(D128 x, int n, Round rounding, Context *ctxnull);

// MARK: special classes

static D128 pownINF(D128 x, int n) {
    bool resultSign = d128_signFlag(x) && (n & 1) != 0;
    if (n > 0) {
        return d128_infinity(resultSign);
    }
    if (n < 0) {
        return d128_zero(resultSign, 0);
    }
    return d128_fromInt64(1);
}

static D128 pownZER(D128 x, int n, Context *ctxnull) {
    bool resultSign = d128_signFlag(x) && (n & 1) != 0;
    if (n > 0) {
        // +-0, exponent scaled by n; clamp the multiplier so the product stays
        // well inside int (d128_zero clamps the exponent into range).
        int pClamp = (n < 9999) ? n : 9999;
        return d128_zero(resultSign, d128_qExp(x) * pClamp);
    }
    if (n < 0) {
        return ctxSignalDivByZero_ctxnull(ctxnull, resultSign);
    }
    return d128_fromInt64(1);
}

// MARK: exact builders

// +-1 carrying quantum exponent qExp (in [-33, 0]); coefficient is 10^(-qExp).
static D128 oneWithQExp(bool sign, int qExp) {
    return d128_fromSignQExpCoeff(sign, qExp, pow10U128(-qExp));
}

// +-10^n with the preferred cohort exponent; finalize clamps the exponent into
// range / overflows in the large-n branch.
static D128 tenPowN(bool sign, int n, int preferredQExp, Round rounding, Context *ctxnull) {
    int coeffExp = n - preferredQExp;
    if (coeffExp <= 0 || coeffExp > 33) {
        // coefficient 1, qExp = n
        return finalize_128_ctxnull(sign, n, pow10U128(0), RESIDUE_EXACT, rounding, ctxnull);
    }
    return finalize_128_ctxnull(sign, preferredQExp, pow10U128(coeffExp), RESIDUE_EXACT, rounding, ctxnull);
}

// MARK: finite non-zero magnitude

// Quantum-exponent guard band on the running D48 ladder value. D48 is a bare
// finite carrier -- it has no infinity -- so the ladder guards qExp instead of
// relying on saturation. A D48 coefficient is at most 48 digits, so a value with
// qExp > OVER has magnitude >= 10^6200 and one with qExp < UNDER has magnitude
// < 10^-6203 -- both unrepresentable in every decimal128 cohort -- hence
// clamping here never drops a representable result. The ladder magnitude is
// monotonic, so the first band crossing is terminal -> the correctly-signed
// overflow / underflow.
#define POWN_QEXP_OVER 6200
#define POWN_QEXP_UNDER (-6250)

static bool u128_eq(U128 a, U128 b) { return (a.dw0 == b.dw0) && (a.dw1 == b.dw1); }

// True if x^n (n >= 3) has at most 34 significant digits, i.e. is exact in
// decimal128 before range limits: c'^n < 10^34 with c' the coefficient of x
// stripped of trailing zeros (c' not a multiple of 10, so neither is c'^n).
static bool pownPositiveExact(D128 x, int64_t n) {
    U128 c = d128_u128(x);
    for (;;) {
        Quot128Rem64 qr = divRem_q128r64_128x64(c.dw0, c.dw1, 10);
        if (qr.remDw0 != 0) { break; }
        c = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    }
    if (u128_eq(c, fromLoHi_128_64x64(1, 0))) { return true; }
    U128 p = fromLoHi_128_64x64(1, 0);
    for (int64_t i = 0; i < n; i++) { // c >= 2: at most 113 rounds before p >= 10^34
        U256 t = mul_256_128x128(p.dw0, p.dw1, c.dw0, c.dw1);
        if (((t.dw2 | t.dw3) != 0) || isGe_pow10_34_bool_128(t.dw0, t.dw1)) { return false; }
        p = fromLoHi_128_64x64(t.dw0, t.dw1);
    }
    return true;
}

static D128 pownFNZ_powGE3(D128 x, int n, Round rounding, Context *ctxnull) {
    verify("", n >= 3);
    bool resultSign = d128_signFlag(x) && (n & 1) != 0;
    // Left-to-right binary exponentiation in the 48-digit D48 domain, rounded once
    // into the result (the round-once discipline of pow).
    D48 m = d48_fromD128(x, d128_signFlag(x));
    D48 z = m;
    int64_t bit = (int64_t)1 << (62 - clz_int_64((int64_t)n));
    while (bit != 0) {
        z = d48_square(z);
        if (((int64_t)n & bit) != 0) {
            z = d48_multiply(z, m);
        }
        if (d48_qExp(z) > POWN_QEXP_OVER) { return finalizeOverflow_ctxnull(resultSign, rounding, ctxnull); }
        if (d48_qExp(z) < POWN_QEXP_UNDER) { return finalizeUnderflowFullySwamped(resultSign, rounding, ctxnull); }
        bit = bit >> 1;
    }
    // No boundary test: pown n >= 3 has no exact rule to gate (an exact x^n never
    // leaves 48 digits, so the ladder never rounded it), so z is rounded as is
    // (the documented 1-ulp gap near 1). Its tail can still fall below 48 digits
    // and land z on a decimal128 point: Inexact comes from the operands, not z.
    D128 r = finalizeD48_ctxnull(z, rounding, ctxnull);
    return (pownPositiveExact(x, n)) ? r : d48_forceInexact(r, ctxnull);
}

static int saturate(int64_t v) {
    if (v > 1000000000) { return 1000000000; }
    if (v < -1000000000) { return -1000000000; }
    return (int)v;
}

// Exact 1/x^m (m >= 2) when it exists in decimal128: true and *out set, else
// false. Strip x's trailing zeros: x = c'*10^e. 1/x^m is a terminating decimal
// iff c' = 2^a or 5^b (or 1), and fits 34 digits iff a*m <= 48 (5^48 < 10^34) or
// b*m <= 112 (2^112 < 10^34). The result takes the exponent closest to the
// preferred n*Q(x).
static bool pownNegativeExact(D128 x, int64_t m, Round rounding, Context *ctxnull, D128 *out) {
    U128 c = d128_u128(x);
    int p2 = (c.dw0 != 0) ? ctz_int_64(c.dw0) : 64 + ctz_int_64(c.dw1);
    U128 odd = shr_128_128(c.dw0, c.dw1, p2);
    int q5 = 0;
    for (;;) {
        Quot128Rem64 qr = divRem_q128r64_128x64(odd.dw0, odd.dw1, 5);
        if (qr.remDw0 != 0) { break; }
        odd = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        q5 += 1;
    }
    if (!u128_eq(odd, fromLoHi_128_64x64(1, 0))) { return false; } // c' has a prime factor other than 2 and 5
    int t = (p2 < q5) ? p2 : q5;
    int64_t a = p2 - t;                // power of two left after stripping tens
    int64_t b = q5 - t;                // power of five left (a and b are not both > 0)
    int64_t e = (int64_t)d128_qExp(x) + t;
    U128 coeff = fromLoHi_128_64x64(1, 0);
    int64_t k = 0;                     // 1/x^m = coeff * 10^(-k - e*m)
    if (a > 0) {
        if (a * m > 48) { return false; }
        for (int64_t i = 0; i < a * m; i++) { coeff = mul_128_128x128(coeff.dw0, coeff.dw1, 5, 0); }
        k = a * m;
    } else if (b > 0) {
        if (b * m > 112) { return false; }
        coeff = shl_128_128(1, 0, (int)(b * m));
        k = b * m;
    }
    bool sign = d128_signFlag(x) && ((m & 1) != 0);
    *out = d48_exactWithPreferred(sign, coeff, saturate(-k - e * m), saturate(-m * (int64_t)d128_qExp(x)),
                                  rounding, ctxnull);
    return true;
}

// pown for n <= -2 over D48: ladder on |n|, one D48 divide 1/z, one final
// rounding. The guard bands are inverted: a huge z means 1/z fully underflows,
// a tiny z means 1/z overflows.
static D128 pownFNZ_negative_d48(D128 x, int n, Round rounding, Context *ctxnull) {
    verify("", n <= -2);
    int64_t absPow = -(int64_t)n; // INT_MIN safe
    D128 exact;
    if (pownNegativeExact(x, absPow, rounding, ctxnull, &exact)) { return exact; }
    bool resultSign = d128_signFlag(x) && (absPow & 1) != 0;
    D48 m = d48_fromD128(x, d128_signFlag(x));
    D48 z = m;
    int64_t bit = (int64_t)1 << (62 - clz_int_64(absPow));
    while (bit != 0) {
        z = d48_square(z);
        if ((absPow & bit) != 0) {
            z = d48_multiply(z, m);
        }
        if (d48_qExp(z) > POWN_QEXP_OVER) { return finalizeUnderflowFullySwamped(resultSign, rounding, ctxnull); }
        if (d48_qExp(z) < POWN_QEXP_UNDER) { return finalizeOverflow_ctxnull(resultSign, rounding, ctxnull); }
        bit = bit >> 1;
    }
    // The exact rule ran first, so 1/x^m is inexact.
    D128 r = finalizeD48_ctxnull(d48_divide(d48_fromInt32(1), z), rounding, ctxnull);
    return d48_forceInexact(r, ctxnull);
}

static D128 pownFNZ(D128 x, int n, Round rounding, Context *ctxnull) {
    if (n == 0) {
        return d128_fromInt64(1);
    }
    if (n == 1) {
        return x;
    }
    if (n == 2) {
        return d128_square_rnd_ctxnull(x, rounding, ctxnull);
    }

    bool negative = d128_signFlag(x) && (n & 1) != 0;

    // |x| == 1: result is +-1 carrying the preferred exponent n*Q(x), clamped to [-33, 0].
    if (cmpMagFnzFnz(x, d128_fromInt64(1)) == 0) {
        int64_t prod = (int64_t)n * (int64_t)d128_qExp(x);
        int64_t clamped = (prod < 0) ? prod : 0;
        if (clamped < -33) {
            clamped = -33;
        }
        return oneWithQExp(negative, (int)clamped);
    }

    // |x| == 10: an exact power of ten, carrying the preferred cohort exponent.
    if (cmpMagFnzFnz(x, d128_fromInt64(10)) == 0) {
        if (n > 6144) {
            return finalizeOverflow_ctxnull(negative, rounding, ctxnull);
        }
        if (n < -6176) {
            return finalizeUnderflowFullySwamped(negative, rounding, ctxnull);
        }
        int64_t preferredQExpLong = (int64_t)n * (int64_t)d128_qExp(x);
        int64_t minPreferredQExp = (int64_t)n - 33;
        if (minPreferredQExp < -32) {
            minPreferredQExp = -32;
        }
        if (minPreferredQExp > 0) {
            minPreferredQExp = 0;
        }
        int64_t preferredQExp = (preferredQExpLong > minPreferredQExp) ? preferredQExpLong : minPreferredQExp;
        return tenPowN(negative, n, (int)preferredQExp, rounding, ctxnull);
    }

    // n <= -2: |x|^|n| and the reciprocal in D48, rounded once (pownFNZ_negative_d48).
    // n = -1 is a single correctly rounded divide, so it keeps the D128 path below.
    if (n < -1) {
        return pownFNZ_negative_d48(x, n, rounding, ctxnull);
    }
    // n = -1: raise to |n| then reciprocate. Choosing raise-first vs
    // reciprocate-first by the estimated result exponent avoids a spurious
    // subnormal underflow on the intermediate.
    if (n < 0) {
        int absPow = -n;
        int64_t estimatedResultExp = (int64_t)d128_sciExp(x) * (int64_t)absPow;
        if (estimatedResultExp < 6100) {
            D128 raised = pownFNZ(x, absPow, rounding, ctxnull);
            return d128_divide_rnd_ctxnull(d128_fromInt64(1), raised, rounding, ctxnull);
        }
        D128 reciprocal = d128_divide_rnd_ctxnull(d128_fromInt64(1), x, rounding, ctxnull);
        return pownFNZ(reciprocal, absPow, rounding, ctxnull);
    }

    return pownFNZ_powGE3(x, n, rounding, ctxnull);
}

// MARK: ladder

D128 d128_pown_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return pownZER(x, n, ctxnull);
        }
        return pownFNZ(x, n, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        // pown(x, 0) is 1 unless x is a signaling NaN (IEEE 754-2019 §9.2).
        if (n == 0 && d128_isQNAN(x)) {
            return d128_fromInt64(1);
        }
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    return pownINF(x, n);
}

D128 d128_pown_tte(D128 x, int n) { return d128_pown_rnd_ctxnull(x, n, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_pown_rnd(D128 x, int n, Round rnd) { return d128_pown_rnd_ctxnull(x, n, rnd, NULL); }
D128 d128_pown_ctx(D128 x, int n, Context *ctx) { return d128_pown_rnd_ctxnull(x, n, ctx->round, ctx); }
