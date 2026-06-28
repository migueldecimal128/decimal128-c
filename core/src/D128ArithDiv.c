// SPDX-License-Identifier: MIT
#include "D128ArithDiv.h"

#include <stddef.h> // NULL

#include "D128ArithAddSub.h"      // d128_add_ctx, d128_subtract_ctx
#include "D128ArithCompare.h"     // cmpMagFnzFnz
#include "D128ArithFma.h"         // d128_fma_tte
#include "D128NonComputational.h" // d128_negate
#include "D128ToIntegral.h"       // d128_roundToIntegralTowardZeroSignalInexact_ctxnull
#include "CalcBitLenDigitLen.h"   // digitLen_int_128
#include "Finalize.h"             // finalize_128_ctxnull
#include "MulPow10.h"             // mulPow10_256_128, mulPow10_128_128
#include "PrimitiveTables.h"      // pow10_128_dw0/dw1 (PT power-of-ten detect)
#include "Residue.h"              // residueFromRemainderDivisor_64
#include "U128Arith.h"            // fromLoHi_128_64x64, add_128_128x128, isZero_bool_128
#include "U128DivRem.h"           // divRem_q128r64_128x64, Quot128Rem64
#include "U128Strip.h"            // strip_s128sc_128, Stripped128StripCount
#include "U256Div.h"              // u256DivResidue_128
#include "Verify.h"

static int imin(int a, int b) { return a < b ? a : b; }

// PT fast path: divide by a power of ten (value 10^(m + qExp(y))).
// The result is exact and keeps the dividend's coefficient: Cx * 10^(qPreferred - m),
// where qPreferred = qExp(x) - qExp(y). As in the general exact case the natural
// exponent sits m below the preferred exponent, so strip up to m trailing zeros from
// Cx back toward it (no-op when Cx has none), then let finalize apply the usual
// range/clamp/subnormal handling. Never rounds.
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

// Quotient-first divide finish for a single-word divisor (CD/WD bands; ET is
// drawn at CD width). The caller has integer-divided the coefficients
// cx / cy -> (qr.quot = qI, qr.rem = R0) for single-dword divisor cy, with qI >= 1.
//
// qI supplies the high digitLen(qI) significant digits at the preferred exponent
// qPreferred = qExp(x) - qExp(y); the remaining fracScale = 34 - digitLen(qI) low
// digits come from the remainder alone: qF = (R0 * 10^fracScale) / cy. Since
// cx * 10^fracScale = cy * (qI * 10^fracScale + qF) + remF, the combined coefficient
// and remF are exactly the truncated quotient and residue a scale-by-fracScale divide
// would produce, so finalize rounds identically -- but the dividend never widened to
// 256 bits for the integer part.
//
// R0 == 0: integer-exact, already at the preferred exponent -> no strip.
// remF == 0 (residue EXACT, fracScale > 0): terminating fraction sits fracScale digits
// below preferred with trailing zeros -> strip back toward preferred.
static D128 divQuotientFirstFinish_rnd_ctx(Quot128Rem64 qr, int64_t cy, bool resultSign,
                                           int qPreferred, Round rounding, Context *ctxnull) {
    // Exact: qI is already at the preferred exponent -- no strip, no fraction.
    if (qr.remDw0 == 0) {
        return finalize_128_ctxnull(resultSign, qPreferred,
                                fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1),
                                RESIDUE_EXACT, rounding, ctxnull);
    }

    int qILen = digitLen_int_128(qr.quotDw0, qr.quotDw1);
    int fracScale = 34 - qILen;
    if (fracScale == 0) {
        // qI already fills all 34 digits (only possible when cy is a single digit,
        // so R0 < cy <= 9 -- within the 64-bit residue classifier's range). The
        // integer remainder is the whole residue.
        Residue residue = residueFromRemainderDivisor_64(qr.remDw0, cy);
        return finalize_128_ctxnull(resultSign, qPreferred,
                                fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1),
                                residue, rounding, ctxnull);
    }

    // Fractional digits from the remainder only: (R0 * 10^fracScale) / cy.
    U256 scaledRemainder = mulPow10_256_128(qr.remDw0, 0, fracScale);
    Quot128Residue frac = u256DivResidue_128(scaledRemainder, fromLoHi_128_64x64(cy, 0));
    U128 qIscaled = mulPow10_128_128(qr.quotDw0, qr.quotDw1, fracScale);
    U128 coefficient = add_128_128x128(qIscaled.dw0, qIscaled.dw1, frac.quotDw0, frac.quotDw1);
    int qZ = qPreferred - fracScale;
    // A terminating fraction (remF == 0) is exact but sits fracScale digits below the
    // preferred exponent with trailing zeros -- strip them back toward preferred
    // (capped at fracScale, so never above it). Unlike the integer-exact case above,
    // the fraction did scale, so the strip is required.
    if (frac.residue == RESIDUE_EXACT) {
        Stripped128StripCount ss = strip_s128sc_128(coefficient.dw0, coefficient.dw1, fracScale);
        coefficient = fromLoHi_128_64x64(ss.strippedDw0, ss.strippedDw1);
        qZ += ss.stripCount;
    }
    return finalize_128_ctxnull(resultSign, qZ, coefficient, frac.residue, rounding, ctxnull);
}

static D128 divFnzFnz_rnd_ctx(D128 x, D128 y, bool resultSign, Round rounding, Context *ctxnull) {
    // Power-of-ten divisor fast path (PT). When y is a power of ten,
    // x / y = Cx * 10^(qExp(x) - qExp(y) - m) is exact and coefficient-preserving
    // (m = digitLen(y) - 1), so we skip the dividend scale + 256/128 divide and reuse
    // the exact trailing-zero strip + finalize. "Divisor coefficient is a power of ten"
    // is cohort-invariant, so one dword compare detects every representation of y.
    int m = d128_digitLen(y) - 1;
    U128 yCoeff = d128_u128(y);
    if (yCoeff.dw0 == pow10_128_dw0(m) && yCoeff.dw1 == pow10_128_dw1(m)) {
        return divPow10Divisor_rnd_ctx(x, resultSign, d128_qExp(x) - d128_qExp(y), m, rounding, ctxnull);
    }

    // Quotient-first path for a CD-width divisor (digitLen(y) <= 4, so m <= 3; ET is
    // drawn at CD width too): integer-divide the coefficients, then fill the fractional
    // digits from the remainder only. The dividend stays 128 bits in the integer step,
    // and an exact quotient (R0 == 0) terminates with no rounding and no strip. Wider
    // divisors (WD/XD) keep the scaled-numerator divide below: there the extra integer
    // divide is pure overhead (the result is rarely exact and the fractional divide is
    // no cheaper). A sub-unit quotient (cx < cy) also falls through.
    if (m <= 3) {
        U128 cx = d128_u128(x);
        Quot128Rem64 qr = divRem_q128r64_128x64(cx.dw0, cx.dw1, yCoeff.dw0);
        if (!isZero_bool_128(qr.quotDw0, qr.quotDw1)) {
            return divQuotientFirstFinish_rnd_ctx(qr, yCoeff.dw0, resultSign,
                                                  d128_qExp(x) - d128_qExp(y), rounding, ctxnull);
        }
    }

    int digitLenDelta = d128_digitLen(x) - d128_digitLen(y);
    int numeratorScale = 34 - digitLenDelta;
    verify("", numeratorScale > 0);

    // Scale x up so the quotient carries a full 34 (+1 guard) digits.
    U256 scaledNumerator = mulPow10_256_128(x.ubdLo64, d128_hi49(x), numeratorScale);
    Quot128Residue qr = u256DivResidue_128(scaledNumerator, d128_u128(y));
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = qr.residue;

    int qPreferred = d128_qExp(x) - d128_qExp(y);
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

D128 d128_divide_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    bool resultSign = d128_signFlag(x) != d128_signFlag(y);
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return divFnzFnz_rnd_ctx(x, y, resultSign, rounding, ctxnull);
        }
        if (d128_isZER(x) && d128_isZER(y)) {
            return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_ZERO_BY_ZERO);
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
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_INF_BY_INF);
    }
    if (d128_isINF(y)) {
        return d128_zero(resultSign, -6176);
    }
    return d128_infinity(resultSign);
}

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

static D128 divIntFnzFnz_rnd_ctx(D128 x, D128 y, Context *ctxnull) {
    D128 q1 = d128_divide_rnd_ctxnull(x, y, ROUND_TOWARD_ZERO, NULL); // quiet
    verify("", d128_isFIN(q1));

    // Round to integral toward zero: drops the fractional part, qExp >= 0.
    D128 q2 = d128_roundToIntegralTowardZeroSignalInexact_ctxnull(q1, NULL);
    verify("", d128_isFIN(q2));
    verify("", d128_qExp(q2) >= 0);

    if (d128_qExp(q2) == 0) {
        return q2;
    }
    if (d128_isZER(q2)) {
        return d128_zero(d128_signFlag(q2), 0);
    }
    int zQ = d128_qExp(q2);
    int digitLen = d128_digitLen(q2);
    int headroom = 34 - digitLen;
    if (headroom < zQ) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_INT_OVERFLOWS_COEFFICIENT);
    }
    return decimalFNZ_128(d128_signFlag(q2), 0, mulPow10_128_128(q2.ubdLo64, d128_hi49(q2), zQ));
}

D128 d128_divideInteger_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return divIntFnzFnz_rnd_ctx(x, y, ctxnull);
        }
        bool resultSign = d128_signFlag(x) != d128_signFlag(y);
        if (d128_isZER(x) && d128_isZER(y)) {
            return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_ZERO_BY_ZERO);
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
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_INF_BY_INF);
    }
    if (d128_isINF(x)) {
        return d128_infinity(resultSign);
    }
    return d128_zero(resultSign, 0);
}

D128 d128_divideInteger(D128 x, D128 y) { return d128_divideInteger_ctxnull(x, y, NULL); }
D128 d128_divideInteger_ctx(D128 x, D128 y, Context *ctx) {
    return d128_divideInteger_ctxnull(x, y, ctx);
}

// MARK: - remainder

// The truncated remainder plus the parity of the (pre-negation) truncated
// quotient (used by remainderNear to break ties to even).
typedef struct {
    D128 r;
    bool truncIsOdd;
} RemTrunc;

static RemTrunc remTruncFnzFnz(D128 x, D128 y, Context *ctxnull) {
    // Scratch context: toward-zero rounding, isolated flags (intermediates must
    // not propagate to the caller).
    Flags fl = flags_make();
    Context truncCtx = context_make(ROUND_TOWARD_ZERO, &fl);

    D128 n1 = d128_divide_ctx(x, y, &truncCtx);

    // Overflow: the true quotient exceeds decimal128 range, so divide saturated
    // and n*y won't equal x. Signal invalid.
    if (context_isOverflow(&truncCtx)) {
        RemTrunc rt = {.r = ctxSignalInvalidOperationQNan(ctxnull,
                                                          INVALID_CAUSE_DIV_INT_OVERFLOWS_COEFFICIENT),
                       .truncIsOdd = false};
        return rt;
    }
    verify("", d128_isFIN(n1));

    D128 n;
    if (d128_qExp(n1) < 0) {
        n = d128_roundToIntegralTowardZeroSignalInexact_ctxnull(n1, &truncCtx);
    } else {
        n = n1;
    }
    verify("", d128_qExp(n) >= 0);

    // Parity of the unsigned truncated quotient (n = u128 * 10^qExp): odd only
    // when qExp == 0 and the low bit is set.
    bool truncIsOdd;
    if (d128_isZER(n) || d128_qExp(n) != 0) {
        truncIsOdd = false;
    } else {
        truncIsOdd = (n.ubdLo64 & 1) != 0;
    }

    // r = x - n*y via a single-rounding quiet fma(-n, y, x) (exact, |r| < |y|).
    D128 negN = d128_negate(n);
    D128 r1 = d128_fma_tte(negN, y, x);

    if (d128_isZER(r1)) {
        RemTrunc rt = {.r = d128_zero(d128_signFlag(x), imin(d128_qExp(x), d128_qExp(y))),
                       .truncIsOdd = truncIsOdd};
        return rt;
    }
    RemTrunc rt = {.r = r1, .truncIsOdd = truncIsOdd};
    return rt;
}

D128 d128_remainderTrunc_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return remTruncFnzFnz(x, y, ctxnull).r;
        }
        if (d128_isZER(x) && d128_isNotZER(y)) {
            return d128_zero(d128_signFlag(x), imin(d128_qExp(x), d128_qExp(y)));
        }
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_BY_ZERO_IN_REMAINDER_OP);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    if (d128_isINF(x)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_INF_NUMERATOR_IN_REMAINDER_OP);
    }
    return x;
}

D128 d128_remainderTrunc(D128 x, D128 y) { return d128_remainderTrunc_ctxnull(x, y, NULL); }
D128 d128_remainderTrunc_ctx(D128 x, D128 y, Context *ctx) {
    return d128_remainderTrunc_ctxnull(x, y, ctx);
}

static D128 remainderNearFnzFnz(D128 x, D128 y, Context *ctxnull) {
    RemTrunc rt = remTruncFnzFnz(x, y, ctxnull);
    D128 r1 = rt.r;
    if (!d128_isFIN(r1)) { return r1; }
    if (d128_isZER(r1)) { return r1; }

    // r2 = |y| - |r1| (r1 + y if r1 < 0, else r1 - y). Toward-zero scratch ctx
    // with isolated flags.
    Flags fl = flags_make();
    Context truncCtx = context_make(ROUND_TOWARD_ZERO, &fl);
    D128 r2;
    if (d128_signFlag(r1)) {
        r2 = d128_add_ctx(r1, y, &truncCtx);
    } else {
        r2 = d128_subtract_ctx(r1, y, &truncCtx);
    }

    // Pick the smaller-magnitude remainder; on a tie pick the even-quotient one
    // (r2's quotient parity is opposite truncIsOdd).
    int cmp = cmpMagFnzFnz(r1, r2);
    if (cmp > 0 || (cmp == 0 && rt.truncIsOdd)) {
        return r2;
    }
    return r1;
}

D128 d128_remainderNear_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return remainderNearFnzFnz(x, y, ctxnull);
        }
        if (d128_isZER(x) && d128_isNotZER(y)) {
            return d128_zero(d128_signFlag(x), imin(d128_qExp(x), d128_qExp(y)));
        }
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_BY_ZERO_IN_REMAINDER_OP);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    if (d128_isINF(x)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_INF_NUMERATOR_IN_REMAINDER_OP);
    }
    return x;
}

D128 d128_remainderNear(D128 x, D128 y) { return d128_remainderNear_ctxnull(x, y, NULL); }
D128 d128_remainderNear_ctx(D128 x, D128 y, Context *ctx) {
    return d128_remainderNear_ctxnull(x, y, ctx);
}
