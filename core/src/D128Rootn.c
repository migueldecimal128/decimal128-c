// SPDX-License-Identifier: MIT
#include "D128Rootn.h"

#include <stddef.h> // NULL

#include "D128ArithDiv.h"       // d128_divide_rnd_ctxnull, d128_divide_tte
#include "D128NonComputational.h" // d128_abs, d128_negate
#include "D128Pow.h"            // d128_pow_rnd_ctxnull
#include "D128Sqrt.h"           // d128_sqrt_rnd_ctxnull, d128_sqrt_tte
#include "D128LogD48.h"         // d48_fromD128
#include "D48.h"
#include "D48Decide.h"          // d48_ambiguous, finalizeD48_ctxnull, d48_exactWithPreferred, d48_forceInexact
#include "D48Div.h"             // d48_divide
#include "D48Sqrt.h"            // d48_sqrt
#include "InvalidCause.h"
#include "Tier0.h"              // popcount_int_64, ctz_int_64
#include "U128Arith.h"          // shr_128_128, fromLoHi_128_64x64
#include "U128DivRem.h"         // divRem_q128r64_128x64
#include "U256Mul.h"            // mul_256_128x128
#include "Verify.h"

// Ported from the Swift reference (D128Rootn.swift): rootn(x, n) = x^(1/n) for
// integer n != 0. When |n| is a power of two, take sqrt repeatedly (then the
// reciprocal for n < 0): in D48 with one final round when that is two or more
// steps, as single D128 operations for n = 2 and n = +-1. Otherwise |x|^(1/n) via
// pow, restoring the sign for odd n. Correctly rounded except in the documented
// 1-ulp gap near 1 in directed modes (CrossPlatformArchitecture.md §12,
// "Transcendental Accuracy").

// MARK: D48 chain for power-of-two n

// (c, q) with c free of trailing zeros: the same value c*10^q.
static void stripTens(U128 *c, int64_t *q) {
    while ((c->dw0 | c->dw1) != 0) {
        Quot128Rem64 qr = divRem_q128r64_128x64(c->dw0, c->dw1, 10);
        if (qr.remDw0 != 0) { break; }
        *c = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        *q += 1;
    }
}

// c = 2^a * 5^b exactly: true and *a, *b set, else false.
static bool twoFive(U128 cIn, int64_t *a, int64_t *b) {
    int p2 = (cIn.dw0 != 0) ? ctz_int_64(cIn.dw0) : 64 + ctz_int_64(cIn.dw1);
    U128 c = shr_128_128(cIn.dw0, cIn.dw1, p2);
    int64_t q5 = 0;
    for (;;) {
        Quot128Rem64 qr = divRem_q128r64_128x64(c.dw0, c.dw1, 5);
        if (qr.remDw0 != 0) { break; }
        c = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        q5 += 1;
    }
    if ((c.dw0 != 1) || (c.dw1 != 0)) { return false; }
    *a = p2;
    *b = q5;
    return true;
}

// If y = candidate is exactly x^(+-1/2^shifts), set *out to it at the exponent
// closest to the preferred one the D128 chain would give (sqrt: floor(Q/2) per
// step; 1/z: -Q(z)) and return true. Exact test in integers: y^(2^s) == x, or
// y^(2^s)*x == 1. y^(2^s) == x needs the power to equal x's coefficient
// (< 2^113), so it is computed in 128 bits and abandoned on overflow;
// y^(2^s)*x = 10^k needs both stripped coefficients to be 2^a*5^b, which reduces
// it to exponent arithmetic. Exponents are int64_t: shifts reaches 31.
static bool rootnExact(D128 x, int shifts, bool invert, D128 candidate, Round rounding, Context *ctxnull,
                       D128 *out) {
    if (!d128_isFNZ(candidate)) { return false; }
    U128 yc = d128_u128(candidate);
    int64_t yq = d128_qExp(candidate);
    stripTens(&yc, &yq);
    U128 xc = d128_u128(x);
    int64_t xq = d128_qExp(x);
    stripTens(&xc, &xq);
    int64_t qPow = yq * ((int64_t)1 << shifts);
    if (!invert) {
        U128 p = yc;
        for (int j = 0; j < shifts; j++) {
            U256 t = mul_256_128x128(p.dw0, p.dw1, p.dw0, p.dw1);
            if ((t.dw2 | t.dw3) != 0) { return false; }
            p = fromLoHi_128_64x64(t.dw0, t.dw1);
        }
        if ((p.dw0 != xc.dw0) || (p.dw1 != xc.dw1) || (qPow != xq)) { return false; }
    } else {
        // y^(2^s) * x = P*c_x * 10^(qPow + q_x) must equal 1.
        int64_t k = -(qPow + xq);
        if ((k < 0) || (k > 231)) { return false; }
        int64_t ya, yb, xa, xb;
        if (!twoFive(yc, &ya, &yb) || !twoFive(xc, &xa, &xb)) { return false; }
        if (((ya << shifts) + xa != k) || ((yb << shifts) + xb != k)) { return false; }
    }
    int preferred = d128_qExp(x);
    for (int j = 0; j < shifts; j++) {
        preferred = preferred >> 1; // floor(Q/2) (arithmetic shift)
    }
    if (invert) { preferred = -preferred; }
    *out = d48_exactWithPreferred(false, yc, (int)yq, preferred, rounding, ctxnull);
    return true;
}

// x^(+-1/2^shifts) for x > 0 over D48, rounded once. The boundary test gates the
// exactness check (rootnExact); a result it doesn't decide is rounded as is, and
// is inexact. Error bound: each sqrt halves the error so far and adds 1/2 ulp
// (< 1 ulp in total), 1/z adds 1/2: under 1.5 units; 40 leaves wide slack.
static D128 rootnChain_d48(D128 x, int shifts, bool invert, Round rounding, Context *ctxnull) {
    D48 z = d48_fromD128(x, false);
    for (int j = 0; j < shifts; j++) { z = d48_sqrt(z); }
    if (invert) { z = d48_divide(d48_fromInt32(1), z); }
    if (d48_ambiguous(d48_u320(z), d48_qExp(z), u320_fromDw0(40))) {
        // Near a boundary. An exact root lands on a 34-digit point: check it exactly.
        D128 candidate = finalizeD48_ctxnull(z, ROUND_TIES_TO_EVEN, NULL);
        D128 exact;
        if (rootnExact(x, shifts, invert, candidate, rounding, ctxnull, &exact)) { return exact; }
    }
    return d48_forceInexact(finalizeD48_ctxnull(z, rounding, ctxnull), ctxnull);
}

static D128 rootnFNZ(D128 x, int n, Round rounding, Context *ctxnull) {
    // |n| as an unsigned magnitude (handles n == INT32_MIN without overflow).
    uint64_t nAbs = (n < 0) ? (uint64_t)(-(int64_t)n) : (uint64_t)n;

    if (popcount_int_64((int64_t)nAbs) == 1) {
        // |n| is a power of two: x^(1/n) = sqrt applied `shifts` times. When that
        // would round more than once (two or more sqrt steps, or a sqrt followed
        // by 1/z), run the whole chain in D48 and round once. n = 2 and n = +-1
        // stay single D128 operations (below). Intermediate roots there are quiet
        // / ties-to-even; the last honors the caller's rounding + flags.
        int shifts = ctz_int_64((int64_t)nAbs);
        int steps = shifts + ((n < 0) ? 1 : 0);
        if (steps >= 2) {
            return rootnChain_d48(x, shifts, n < 0, rounding, ctxnull);
        }
        D128 z = x;
        for (int i = 0; i < shifts; i++) {
            z = (i == shifts - 1) ? d128_sqrt_rnd_ctxnull(z, rounding, ctxnull) : d128_sqrt_tte(z);
        }
        if (n < 0) {
            z = d128_divide_rnd_ctxnull(d128_fromInt64(1), z, rounding, ctxnull);
        }
        return z;
    }

    // General case: |x|^(1/n), with the sign restored for odd n.
    D128 absX = d128_abs(x);
    D128 nReciprocal = d128_divide_tte(d128_fromInt64(1), d128_fromInt64(n));
    D128 z = d128_pow_rnd_ctxnull(absX, nReciprocal, forMagnitude(rounding, d128_signFlag(x)), ctxnull);
    return (d128_signFlag(x)) ? d128_negate(z) : z;
}

D128 d128_rootn_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull) {
    if (n == 0) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_ROOTN_BAD_ARGS);
    }
    bool xSign = d128_signFlag(x);
    bool nIsOdd = (n & 1) != 0;

    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            // rootn(+-0, n): n < 0 -> +-inf (divideByZero); n > 0 -> +-0. Sign
            // carries only for odd n.
            bool resultSign = nIsOdd && xSign;
            if (n < 0) {
                return ctxSignalDivByZero_ctxnull(ctxnull, resultSign);
            }
            return d128_zero(resultSign, 0);
        }
        if (xSign && !nIsOdd) {
            return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_ROOTN_BAD_ARGS); // even root of negative
        }
        return rootnFNZ(x, n, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    if (xSign && nIsOdd) {
        return (n < 0) ? d128_zero(true, 0) : D128_NEG_INFINITY; // -inf, odd n
    }
    if (xSign) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_ROOTN_BAD_ARGS); // -inf, even n
    }
    return (n < 0) ? d128_zero(false, 0) : D128_POS_INFINITY; // +inf
}

D128 d128_rootn_tte(D128 x, int n) { return d128_rootn_rnd_ctxnull(x, n, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_rootn_rnd(D128 x, int n, Round rnd) { return d128_rootn_rnd_ctxnull(x, n, rnd, NULL); }
D128 d128_rootn_ctx(D128 x, int n, Context *ctx) { return d128_rootn_rnd_ctxnull(x, n, ctx->round, ctx); }
