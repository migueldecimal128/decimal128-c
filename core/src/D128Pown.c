// SPDX-License-Identifier: MIT
#include "D128Pown.h"

#include <stddef.h> // NULL

#include "D128ArithCompare.h" // cmpMagFnzFnz
#include "D128ArithDiv.h"     // d128_divide_rnd_ctxnull
#include "D128ArithMul.h"     // d128_square_rnd_ctxnull, d128_multiply_rnd_ctxnull
#include "Finalize.h"         // finalize_128_ctxnull, finalizeOverflow_ctxnull, finalizeUnderflowFullySwamped
#include "PrimitiveTables.h"  // pow10U128
#include "Tier0.h"            // clz_int_64
#include "Verify.h"

// IEEE 754-2019 §9.2 pown — ported from the Swift reference (D128Pown.swift):
// left-to-right binary exponentiation in decimal128 precision, with exact fast
// paths for n in {0,1,2} and |x| in {1,10} plus the special classes.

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

static D128 pownFNZ_powGE3(D128 x, int n, Round rounding, Context *ctxnull) {
    verify("", n >= 3);
    bool resultSign = d128_signFlag(x) && (n & 1) != 0;
    int64_t estimatedResultExp = (int64_t)d128_sciExp(x) * (int64_t)n;
    if (estimatedResultExp > 6200) {
        return finalizeOverflow_ctxnull(resultSign, rounding, ctxnull);
    }
    if (estimatedResultExp < -6250) {
        return finalizeUnderflowFullySwamped(resultSign, rounding, ctxnull);
    }
    // Left-to-right binary exponentiation; the result sign falls out of the
    // multiplies, so no separate sign bookkeeping in the loop.
    D128 m = x;
    D128 z = m;
    int64_t bit = (int64_t)1 << (62 - clz_int_64((int64_t)n));
    while (bit != 0) {
        z = d128_square_rnd_ctxnull(z, rounding, ctxnull);
        if (((int64_t)n & bit) != 0) {
            z = d128_multiply_rnd_ctxnull(z, m, rounding, ctxnull);
        }
        bit = bit >> 1;
    }
    return z;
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

    // Negative power: raise to |n| then reciprocate. Choosing raise-first vs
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
