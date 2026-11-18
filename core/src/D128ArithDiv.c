// SPDX-License-Identifier: MIT
#include "D128ArithDiv.h"

#include <stddef.h> // NULL

#include "D128ToIntegral.h"       // d128_roundToIntegralTowardZeroSignalInexact_ctxnull
#include "Finalize.h"             // finalize_128_ctxnull
#include "MulPow10.h"             // mulPow10_256_128, mulPow10_128_128
#include "PrimitiveTables.h"      // pow10_128_dw0/dw1 (PT power-of-ten detect)
#include "Residue.h"              // residueFromRemainderDivisor_64
#include "U128Arith.h"            // fromLoHi_128_64x64, isZero_bool_128, shl/sub/cmp_128
#include "U128DivRem.h"           // divRem_q128r64_128x64, Quot128Rem64
#include "U128Strip.h"            // strip_s128sc_128, Stripped128StripCount
#include "U256Div.h"              // u256DivResidue_128, u256DivRem_128
#include "U256Mul.h"              // mul_256_128x128
#include "Verify.h"

static D128 divFnzFnz_rnd_ctx(D128 x, D128 y, bool resultSign, Round rounding, Context *ctxnull);
static D128 divPow10Divisor_rnd_ctx(D128 x, bool resultSign, int qPreferred, int m,
                                    Round rounding, Context *ctxnull);
static D128 divIntFnzFnz_rnd_ctx(D128 x, D128 y, Context *ctxnull);
static D128 remainderTruncFnzFnz(D128 x, D128 y);
static D128 remainderNearFnzFnz(D128 x, D128 y);

static int imin(int a, int b) { return (a < b) ? a : b; }

D128 d128_divide_tte(D128 x, D128 y) {
    return d128_divide_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_divide_rnd(D128 x, D128 y, Round rnd) {
    return d128_divide_rnd_ctxnull(x, y, rnd, NULL);
}

D128 d128_divide_ctx(D128 x, D128 y, Context *ctx) {
    return d128_divide_rnd_ctxnull(x, y, ctx->round, ctx);
}

// MARK: - divideInteger

D128 d128_divideInteger(D128 x, D128 y) { return d128_divideInteger_ctxnull(x, y, NULL); }
D128 d128_divideInteger_ctx(D128 x, D128 y, Context *ctx) {
    return d128_divideInteger_ctxnull(x, y, ctx);
}

D128 d128_divide_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    bool resultSign = d128_signFlag(x) != d128_signFlag(y);
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return divFnzFnz_rnd_ctx(x, y, resultSign, rounding, ctxnull);
        }
        if (d128_isZER(x) && d128_isZER(y)) {
            return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_ZERO_BY_ZERO, D128_QNAN0);
        }
        if (d128_isZER(x)) {
            return d128_zero(resultSign, d128_qExp(x) - d128_qExp(y));
        }
        return ctxSignalDivByZero_ctxnull(ctxnull, resultSign);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    verify("", d128_isINF(x) || d128_isINF(y));
    if (d128_isINF(x) && d128_isINF(y)) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_INF_BY_INF, D128_QNAN0);
    }
    if (d128_isINF(y)) {
        return d128_zero(resultSign, -6176);
    }
    return d128_infinity(resultSign);
}

D128 d128_remainderTrunc(D128 x, D128 y) { return d128_remainderTrunc_ctxnull(x, y, NULL); }

D128 d128_remainderTrunc_ctx(D128 x, D128 y, Context *ctx) {
    return d128_remainderTrunc_ctxnull(x, y, ctx);
}

D128 d128_remainderTrunc_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return remainderTruncFnzFnz(x, y);
        }
        if (d128_isZER(x) && d128_isNotZER(y)) {
            return d128_zero(d128_signFlag(x), imin(d128_qExp(x), d128_qExp(y)));
        }
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_BY_ZERO_IN_REMAINDER_OP, D128_QNAN0);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    if (d128_isINF(x)) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_INF_NUMERATOR_IN_REMAINDER_OP, D128_QNAN0);
    }
    return x;
}

D128 d128_remainderNear(D128 x, D128 y) { return d128_remainderNear_ctxnull(x, y, NULL); }

D128 d128_remainderNear_ctx(D128 x, D128 y, Context *ctx) {
    return d128_remainderNear_ctxnull(x, y, ctx);
}

D128 d128_remainderNear_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return remainderNearFnzFnz(x, y);
        }
        if (d128_isZER(x) && d128_isNotZER(y)) {
            return d128_zero(d128_signFlag(x), imin(d128_qExp(x), d128_qExp(y)));
        }
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_BY_ZERO_IN_REMAINDER_OP, D128_QNAN0);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    if (d128_isINF(x)) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_INF_NUMERATOR_IN_REMAINDER_OP, D128_QNAN0);
    }
    return x;
}

D128 d128_divideInteger_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return divIntFnzFnz_rnd_ctx(x, y, ctxnull);
        }
        bool resultSign = d128_signFlag(x) != d128_signFlag(y);
        if (d128_isZER(x) && d128_isZER(y)) {
            return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_ZERO_BY_ZERO, D128_QNAN0);
        }
        if (d128_isZER(x)) {
            return d128_zero(resultSign, 0);
        }
        return ctxSignalDivByZero_ctxnull(ctxnull, resultSign);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    bool resultSign = d128_signFlag(x) != d128_signFlag(y);
    verify("", d128_isINF(x) || d128_isINF(y));
    if (d128_isINF(x) && d128_isINF(y)) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_INF_BY_INF, D128_QNAN0);
    }
    if (d128_isINF(x)) {
        return d128_infinity(resultSign);
    }
    return d128_zero(resultSign, 0);
}

static D128 divFnzFnz_rnd_ctx(D128 x, D128 y, bool resultSign, Round rounding, Context *ctxnull) {
    // Power-of-ten divisor fast path (PT). When y is a power of ten,
    // x / y = Cx * 10^(qExp(x) - qExp(y) - m) is exact and coefficient-preserving
    // (m = digitLen(y) - 1), so we skip the dividend scale + 256/128 divide and reuse
    // the exact trailing-zero strip + finalize. "Divisor coefficient is a power of ten"
    // is cohort-invariant, so one dword compare detects every representation of y.
    int m = d128_digitLen(y) - 1;
    U128 yCoeff = d128_u128(y);
    int qPreferred = d128_qExp(x) - d128_qExp(y);
    if (yCoeff.dw0 == pow10_128_dw0(m) && yCoeff.dw1 == pow10_128_dw1(m)) {
        return divPow10Divisor_rnd_ctx(x, resultSign, qPreferred, m, rounding, ctxnull);
    }

    // CD-width divisor (digitLen(y) <= 4, so m <= 3). Two sub-paths:
    //   (a) integer-exact: xCoeff / yCoeff has remainder 0, so qI already sits at the preferred
    //       exponent as the canonical cohort member -- return it directly, no scale and
    //       no trailing-zero strip. This is the ET band: one 128/64 divide.
    //   (b) inexact: the scaled dividend is exactly 34 + digitLen(y) <= 38 digits, so it
    //       fits 128 bits, and the divisor fits 64 bits -- the whole correctly-rounded
    //       result is a single 128/64 on the scaled numerator. This is the WD/XD
    //       scaled-numerator path (below) narrowed to 128-bit width; it stays 128 bits
    //       throughout rather than widening the dividend to 256 for a full-width divide.
    if (m <= 3) {
        U128 xCoeff = d128_u128(x);
        Quot128Rem64 qint = divRem_q128r64_128x64(xCoeff.dw0, xCoeff.dw1, yCoeff.dw0);
        if (qint.remDw0 == 0 && !isZero_bool_128(qint.quotDw0, qint.quotDw1)) {
            return finalize_128_ctxnull(resultSign, qPreferred,
                                        fromLoHi_128_64x64(qint.quotDw0, qint.quotDw1),
                                        RESIDUE_EXACT, rounding, ctxnull);
        }
        int digitLenDeltaCD = d128_digitLen(x) - (m + 1);
        int numeratorScaleCD = 34 - digitLenDeltaCD;
        verify("", numeratorScaleCD > 0);
        U128 scaledNumCD = mulPow10_128_128(x.ubdLo64, d128_hi49(x), numeratorScaleCD);
        Quot128Rem64 qr = divRem_q128r64_128x64(scaledNumCD.dw0, scaledNumCD.dw1, yCoeff.dw0);
        Residue residueCD = residueFromRemainderDivisor_64(qr.remDw0, yCoeff.dw0);
        int qZcd = qPreferred - numeratorScaleCD;
        U128 coefficientCD = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        if (residueCD == RESIDUE_EXACT && qZcd < qPreferred) {
            Stripped128StripCount ss = strip_s128sc_128(coefficientCD.dw0, coefficientCD.dw1,
                                                        qPreferred - qZcd);
            coefficientCD = fromLoHi_128_64x64(ss.strippedDw0, ss.strippedDw1);
            qZcd += ss.stripCount;
        }
        return finalize_128_ctxnull(resultSign, qZcd, coefficientCD, residueCD, rounding, ctxnull);
    }

    int digitLenDelta = d128_digitLen(x) - (m + 1);
    int numeratorScale = 34 - digitLenDelta;
    verify("", numeratorScale > 0);

    // Scale x up so the quotient carries a full 34 (+1 guard) digits.
    U256 scaledNumerator = mulPow10_256_128(x.ubdLo64, d128_hi49(x), numeratorScale);
    Quot128Residue qr = u256DivResidue_128(scaledNumerator, yCoeff);
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = qr.residue;

    int qZ = qPreferred - numeratorScale;
    U128 coefficient = quot;

    // Exact quotient below the preferred exponent: strip trailing zeros back
    // toward the preferred exponent (preserves the natural cohort).
    if (residue == RESIDUE_EXACT && qZ < qPreferred) {
        Stripped128StripCount ss = strip_s128sc_128(coefficient.dw0, coefficient.dw1,
                                                    qPreferred - qZ);
        coefficient = fromLoHi_128_64x64(ss.strippedDw0, ss.strippedDw1);
        qZ += ss.stripCount;
    }

    return finalize_128_ctxnull(resultSign, qZ, coefficient, residue, rounding, ctxnull);
}

// PT fast path: divide by a power of ten (value 10^(m + qExp(y))).
// The result is exact and keeps the dividend's coefficient: `Cx * 10^(qPreferred - m)`,
// where `qPreferred = qExp(x) - qExp(y)`. As in the general exact case, the natural
// exponent sits `m` below the preferred exponent, so strip up to `m` trailing zeros
// from `Cx` back toward it (no-op when `Cx` has none), then let `finalize` apply the
// usual range/clamp/subnormal handling. Never rounds.
static D128 divPow10Divisor_rnd_ctx(D128 x, bool resultSign, int qPreferred, int m,
                                    Round rounding, Context *ctxnull) {
    int qZ = qPreferred - m;
    U128 coefficient = d128_u128(x);
    if (m > 0) {  // qZ < qPreferred: trailing zeros in Cx can move us back toward preferred
        Stripped128StripCount ss = strip_s128sc_128(coefficient.dw0, coefficient.dw1, m);
        coefficient = fromLoHi_128_64x64(ss.strippedDw0, ss.strippedDw1);
        qZ += ss.stripCount;
    }
    return finalize_128_ctxnull(resultSign, qZ, coefficient, RESIDUE_EXACT, rounding, ctxnull);
}

static D128 divIntFnzFnz_rnd_ctx(D128 x, D128 y, Context *ctxnull) {
    D128 q1 = d128_divide_rnd_ctxnull(x, y, ROUND_TOWARD_ZERO, NULL); // quiet
    verify("", d128_isFIN(q1));
 
    // Round to integral toward zero: drops the fractional part, qExp >= 0.
    D128 q2 = d128_roundToIntegralTowardZeroSignalInexact_ctxnull(q1, NULL);
    verify("", d128_isFIN(q2));
    int q2Q = d128_qExp(q2);
    verify("", q2Q >= 0);
 
    if (q2Q == 0) {
        return q2;
    }
    if (d128_isZER(q2)) {
        return d128_zero(d128_signFlag(q2), 0);
    }
    int zQ = q2Q;
    int digitLen = d128_digitLen(q2);
    int headroom = 34 - digitLen;
    if (headroom < zQ) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_DIV_INT_OVERFLOWS_COEFFICIENT, D128_QNAN0);
    }
    return decimalFNZ_128(d128_signFlag(q2), 0, mulPow10_128_128(q2.ubdLo64, d128_hi49(q2), zQ));
}

// MARK: - remainder

// RemainderExactWorkOrder.md §2. Both remainders are exact for every finite
// non-zero x and y, however large the quotient x/y (IEEE 754-2019 §5.3.1).
// Everything happens on coefficients at the common exponent
// e = min(qExp(x), qExp(y)):
//
//   X = |x|'s coefficient at e,  h = |y|'s coefficient at e,  r2 = X mod 2h
//
// r2 gives both the truncated remainder (r2 or r2 - h) and the parity of the
// truncated quotient (odd iff r2 >= h), which remainderNear needs for ties.
// When qExp(x) > qExp(y), X = xCoeff * 10^k is never formed: r2 = xCoeff * (10^k mod 2h)
// mod 2h. No quotient is ever formed, and the result's coefficient is below h
// (or below xCoeff when qExp(x) < qExp(y)), so it always fits 34 digits at e.
// Signs are applied last: the result takes the sign of x, or its negation
// when remainderNear rounds the quotient away from zero.

// Whether qExp(x) < qExp(y) and the digit lengths alone show |y| > 2|x|:
// both quotients are 0 and both remainders are x itself.
static bool remQuotientIsZero(D128 x, D128 y) {
    int d = d128_qExp(y) - d128_qExp(x);
    return (d > 0) && (d128_digitLen(y) + d > d128_digitLen(x) + 1);
}

// h: |y|'s coefficient at e = min(qExp(x), qExp(y)). Below 10^35 once
// remQuotientIsZero has been ruled out.
static U128 remDivisorAtMinExp(D128 x, D128 y) {
    int d = d128_qExp(y) - d128_qExp(x);
    if (d <= 0) {
        return d128_u128(y);
    }
    verify("", d <= 34);
    return mulPow10_128_128(y.ubdLo64, d128_hi49(y), d);
}

// a mod m.
static U128 remMod(U128 a, U128 m) {
    U256 x = {.dw0 = a.dw0, .dw1 = a.dw1, .dw2 = 0, .dw3 = 0};
    Quot128Rem128 qr = u256DivRem_128(x, m);
    return fromLoHi_128_64x64(qr.remDw0, qr.remDw1);
}

// (a * b) mod m. The caller guarantees a * b / m < 2^128 (the u256DivRem_128
// contract): here always a < 2^128 and b < m, or a, b < m.
static U128 remMulMod(U128 a, U128 b, U128 m) {
    U256 p = mul_256_128x128(a.dw0, a.dw1, b.dw0, b.dw1);
    Quot128Rem128 qr = u256DivRem_128(p, m);
    return fromLoHi_128_64x64(qr.remDw0, qr.remDw1);
}

// 10^k mod m, k in 1...12287, m >= 2. k <= 38 reads the table; larger k
// runs left-to-right over 5-bit windows of k: acc <- acc^32 * 10^w mod m.
// Each squaring has acc < m, and each window multiply has 10^w < 2^103, so
// every quotient stays below 2^128.
static U128 remPow10Mod(int k, U128 m) {
    if (k <= 38) {
        return remMod(pow10U128(k), m);
    }
    int shift = 0;
    while ((k >> shift) > 31) {
        shift += 5;
    }
    U128 acc = remMod(pow10U128(k >> shift), m);
    while (shift > 0) {
        shift -= 5;
        int i = 0;
        while (i < 5) {
            acc = remMulMod(acc, acc, m);
            i += 1;
        }
        int w = (k >> shift) & 31;
        if (w != 0) {
            acc = remMulMod(pow10U128(w), acc, m);
        }
    }
    return acc;
}

// r2 = X mod 2h, X = |x|'s coefficient at e = min(qExp(x), qExp(y)).
static U128 remCoeffMod2H(D128 x, D128 y, U128 h) {
    U128 m = shl_128_128(h.dw0, h.dw1, 1);
    int k = d128_qExp(x) - d128_qExp(y);
    if (k <= 0) {
        return remMod(d128_u128(x), m);
    }
    return remMulMod(d128_u128(x), remPow10Mod(k, m), m);
}

// The finite result sign * r * 10^e; a zero r gives a zero of that sign.
static D128 remResult(bool sign, int e, U128 r) {
    if (isZero_bool_128(r.dw0, r.dw1)) {
        return d128_zero(sign, e);
    }
    return decimalFNZ_128(sign, e, r);
}

// x - trunc(x/y) * y, exact.
static D128 remainderTruncFnzFnz(D128 x, D128 y) {
    if (remQuotientIsZero(x, y)) {
        return x;
    }
    U128 h = remDivisorAtMinExp(x, y);
    U128 r2 = remCoeffMod2H(x, y, h);
    int e = imin(d128_qExp(x), d128_qExp(y));
    if (cmp_int_128x128(r2.dw0, r2.dw1, h.dw0, h.dw1) >= 0) {
        return remResult(d128_signFlag(x), e, sub_128_128x128(r2.dw0, r2.dw1, h.dw0, h.dw1));
    }
    return remResult(d128_signFlag(x), e, r2);
}

// x - n * y, n = x/y rounded to the nearest integer, ties to even; exact.
static D128 remainderNearFnzFnz(D128 x, D128 y) {
    if (remQuotientIsZero(x, y)) {
        return x;
    }
    U128 h = remDivisorAtMinExp(x, y);
    U128 r2 = remCoeffMod2H(x, y, h);
    int e = imin(d128_qExp(x), d128_qExp(y));
    bool truncIsOdd = (cmp_int_128x128(r2.dw0, r2.dw1, h.dw0, h.dw1) >= 0);
    U128 r = (truncIsOdd) ? sub_128_128x128(r2.dw0, r2.dw1, h.dw0, h.dw1) : r2;
    // Round the quotient away from zero when r > h/2, or r == h/2 and the
    // truncated quotient is odd: the remainder becomes -(h - r), 0 < h - r < h.
    U128 twoR = shl_128_128(r.dw0, r.dw1, 1);
    int cmp = cmp_int_128x128(twoR.dw0, twoR.dw1, h.dw0, h.dw1);
    if ((cmp > 0) || ((cmp == 0) && truncIsOdd)) {
        return decimalFNZ_128(!d128_signFlag(x), e, sub_128_128x128(h.dw0, h.dw1, r.dw0, r.dw1));
    }
    return remResult(d128_signFlag(x), e, r);
}