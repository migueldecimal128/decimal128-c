// SPDX-License-Identifier: MIT
#include "D128Pown.h"

#include <stddef.h> // NULL

#include "D128ArithCompare.h" // cmpMagFnzFnz
#include "D128ArithDiv.h"     // d128_divide_rnd_ctxnull
#include "D128ArithMul.h"     // d128_square_rnd_ctxnull
#include "D38.h"              // d38_fromSignQExp_64x64, d38_square, d38_multiply, accessors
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

// Quantum-exponent guard band on the running D38 ladder value. D38 is a bare
// finite carrier — it has no infinity, and it traps if the quantum exponent
// leaves int32 — so the ladder guards qExp instead of relying on saturation. A
// D38 coefficient is at most 38 digits, so a value with qExp > OVER has
// magnitude >= 10^6200 and one with qExp < UNDER has magnitude < 10^-6213 — both
// unrepresentable in every decimal128 cohort — hence clamping here never drops a
// representable result. The ladder magnitude is monotonic (grows for |x|>1,
// shrinks for |x|<1), so the first band crossing is terminal -> the
// correctly-signed overflow / underflow, and |qExp| within an iteration stays
// far inside int32.
#define POWN_QEXP_OVER 6200
#define POWN_QEXP_UNDER (-6250)

static D128 pownFNZ_powGE3(D128 x, int n, Round rounding, Context *ctxnull) {
    verify("", n >= 3);
    bool resultSign = d128_signFlag(x) && (n & 1) != 0;
    // Left-to-right binary exponentiation in the 38-digit D38 domain (4 guard
    // digits over decimal128), lowered to the result with a single final round —
    // the round-once discipline of pow. Each square/multiply rounds only to 38
    // digits (round-half-even), so the ladder no longer accumulates a decimal128
    // rounding at every step, and the caller's rounding mode is applied exactly
    // once (no directed-mode double rounding). The sign falls out of the
    // multiplies, so no separate sign bookkeeping in the loop.
    D38 m = d38_fromSignQExp_64x64(d128_signFlag(x), d128_qExp(x), x.ubdLo64, d128_hi49(x));
    D38 z = m;
    int64_t bit = (int64_t)1 << (62 - clz_int_64((int64_t)n));
    while (bit != 0) {
        z = d38_square(z);
        if (((int64_t)n & bit) != 0) {
            z = d38_multiply(z, m);
        }
        if (d38_qExp(z) > POWN_QEXP_OVER) {
            return finalizeOverflow_ctxnull(resultSign, rounding, ctxnull);
        }
        if (d38_qExp(z) < POWN_QEXP_UNDER) {
            return finalizeUnderflowFullySwamped(resultSign, rounding, ctxnull);
        }
        bit = bit >> 1;
    }
    return finalize_128_ctxnull(d38_signFlag(z), d38_qExp(z), d38_u128(z), RESIDUE_EXACT, rounding, ctxnull);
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
