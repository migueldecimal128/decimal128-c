// SPDX-License-Identifier: MIT
#include "D128Log.h"

#include <stddef.h> // NULL

#include "CalcBitLenDigitLen.h"  // d128_digitLen
#include "D128LogConstants.h"
#include "D38AddSub.h"           // d38_add, d38_subtract
#include "D38Compare.h"          // d38_cmpMag
#include "D38Div.h"              // d38_divide
#include "D38Fma.h"              // d38_fma
#include "D38Sqrt.h"             // d38_sqrt
#include "DivPow10.h"            // div_128_pow10_checked_q128res
#include "Finalize.h"            // finalize_256_ctxnull
#include "PrimitiveTables.h"     // cmp_int_128x128_pow10
#include "Verify.h"

D38 d38_padeEval(D38 zArg, const D38 *P, int pCount, const D38 *Q, int qCount) {
    D38 pAcc = P[pCount - 1];
    int i = pCount - 2;
    while (i >= 0) {
        pAcc = d38_fma(pAcc, zArg, P[i]);
        i -= 1;
    }
    D38 qAcc = Q[qCount - 1];
    i = qCount - 2;
    while (i >= 0) {
        qAcc = d38_fma(qAcc, zArg, Q[i]);
        i -= 1;
    }
    return d38_divide(pAcc, qAcc);
}

// The leading decimal digit of x rounded to nearest (ties away), in [1,10].
static int extractKMostSigDigitRounded(D38 x) {
    int digitLen = d38_digitLen(x);
    if (digitLen == 1) {
        return (int)x.coeffLo64;
    }
    Quot128Residue qr = div_128_pow10_checked_q128res(d38_u128(x), digitLen - 1);
    int64_t d = qr.quotDw0;
    if (qr.residue == RESIDUE_HALF || qr.residue == RESIDUE_GT_HALF) {
        d += 1; // ties away from zero
    }
    return (int)d;
}

// True iff x is exactly an integer power of ten (1 * 10^n) -- the log10 fast path.
static bool isExactPowerOf10(D128 x) {
    int digitLen = d128_digitLen(x);
    U128 c = d128_u128(x);
    return cmp_int_128x128_pow10(c.dw0, c.dw1, digitLen - 1) == 0;
}

// The 38-digit ln / log10 of a positive finite-nonzero value (sign-stripped
// `xd`), as a D38 before lowering to D128. `logImplFNZ` finalizes this; `pow`
// consumes it directly so y*log10(x) keeps full precision (a single final round).
D38 d38_logMagnitude(D38 xd, bool isLog10) {
    // Argument reduction: x = k*10^e; c' = x / (k*10^e) in [~0.75, 1.5).
    int eExp = d38_sciExp(xd);
    int k = extractKMostSigDigitRounded(xd);
    if (k == 10) { k = 1; eExp += 1; }

    D38 divisor = d38_fromSignQExp_64x64(false, eExp, k, 0);
    D38 cPrime = d38_divide(xd, divisor);

    // Variable square-root reduction until z = c'-1 is small enough for the Pade.
    D38 zArg = d38_subtract(cPrime, D38_ONE);
    int sqrtCount = 0;
    while (d38_cmpMag(zArg, D38_Z_THRESHOLD) >= 0) {
        cPrime = d38_sqrt(cPrime);
        zArg = d38_subtract(cPrime, D38_ONE);
        sqrtCount += 1;
    }

    const D38 *pWeights = (isLog10) ? padeLog10PWeights : padeLnPWeights;
    D38 r = d38_padeEval(zArg, pWeights, PADE_LN_P_COUNT, padeLogQWeights, PADE_LOG_Q_COUNT);
    r = d38_multiply(r, zArg); // log(c'^(1/2^N)) ~ z*P(z)/Q(z)
    D38 twoPowN = d38_fromInt32((int64_t)1 << sqrtCount);
    D38 eVal = d38_fromInt32(eExp);

    if (isLog10) {
        // log10(x) = 2^N*r + log10(k) + e
        r = d38_fma(r, twoPowN, D38_LOG10_TABLE[k]);
        r = d38_add(r, eVal);
    } else {
        // ln(x) = 2^N*r + ln(k) + e*ln(10)
        r = d38_fma(r, twoPowN, D38_LN_TABLE[k]);
        r = d38_fma(eVal, D38_LN10, r);
    }
    return r;
}

static D128 logImplFNZ(D128 x, bool isLog10, Round rounding, Context *ctxnull) {
    D38 xd = d38_fromSignQExp_64x64(false, d128_qExp(x), x.ubdLo64, d128_hi49(x));
    D38 r = d38_logMagnitude(xd, isLog10);

    U128 rCoeff = {.dw0 = r.coeffLo64, .dw1 = r.coeffHi64};
    D128 result = finalize_128_ctxnull(d38_signFlag(r), d38_qExp(r), rCoeff, RESIDUE_EXACT, rounding,
                                   ctxnull);

    // A non-zero ln/log10 of a finite value is irrational -> always INEXACT.
    // (r == 0 is the lone exact case, ln(1) = 0.)
    if (d38_isZero(r)) {
        return result;
    }
    if (ctxnull != NULL) {
        return ctxSignalInexact_ctxnull(ctxnull, result);
    }
    return result;
}

static D128 logDispatch(D128 x, bool isLog10, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return ctxSignalDivByZero_ctxnull(ctxnull, true); // log(+-0) = -inf
        }
        if (d128_signFlag(x)) {
            return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_LOG_OF_NEG_NUMBER);
        }
        if (isLog10 && isExactPowerOf10(x)) {
            return d128_fromInt64Value(d128_sciExp(x)); // log10(10^n) = n exactly
        }
        return logImplFNZ(x, isLog10, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    if (d128_signFlag(x)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_LOG_OF_NEG_NUMBER);
    }
    return D128_POS_INFINITY; // log(+inf) = +inf
}

D128 d128_ln_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    return logDispatch(x, false, rounding, ctxnull);
}
D128 d128_ln_tte(D128 x) { return d128_ln_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_ln_rnd(D128 x, Round rnd) { return d128_ln_rnd_ctxnull(x, rnd, NULL); }
D128 d128_ln_ctx(D128 x, Context *ctx) { return d128_ln_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_log10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    return logDispatch(x, true, rounding, ctxnull);
}
D128 d128_log10_tte(D128 x) { return d128_log10_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_log10_rnd(D128 x, Round rnd) { return d128_log10_rnd_ctxnull(x, rnd, NULL); }
D128 d128_log10_ctx(D128 x, Context *ctx) { return d128_log10_rnd_ctxnull(x, ctx->round, ctx); }
