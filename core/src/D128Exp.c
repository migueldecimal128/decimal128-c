// SPDX-License-Identifier: MIT
#include "D128Exp.h"

#include <stddef.h> // NULL

#include "D128ExpConstants.h"
#include "D128Log.h"          // d38_padeEval
#include "D128LogConstants.h" // D38_LN10
#include "D38AddSub.h"        // d38_subtract
#include "D38Div.h"           // d38_divide
#include "D38Fma.h"           // d38_addWide
#include "D38RoundToIntegral.h" // d38_roundToIntegralTiesToAway, d38_toLongOrMin
#include "Finalize.h"         // finalize_128/256_ctx, finalizeOverflow/UnderflowFullySwamped
#include "U256Mul.h"          // mul_256_256x256
#include "Verify.h"

// A non-special exp/exp10 result is irrational, hence inexact. Force the flag
// for the rare exact-looking 38-digit landing.
static D128 forceInexact(D128 d, Context *ctxnull) {
    if (ctxnull != NULL) {
        return ctxSignalInexact_ctxnull(ctxnull, d);
    }
    return d;
}

static D128 transcendentalOverflow(Round rounding, Context *ctxnull) {
    return finalizeOverflow_ctxnull(false, rounding, ctxnull);
}
static D128 transcendentalUnderflow(Round rounding, Context *ctxnull) {
    return finalizeUnderflowFullySwamped(false, rounding, ctxnull);
}

static D128 expImplFNZ(D128 x, Round rounding, Context *ctxnull) {
    // |x| >= 10^6: exp overflows (x>0) or underflows to 0 (x<0); also keeps
    // n = round(x/ln10) in range.
    if (d128_sciExp(x) >= 6) {
        return (d128_signFlag(x)) ? transcendentalUnderflow(rounding, ctxnull)
                                : transcendentalOverflow(rounding, ctxnull);
    }
    D38 xd = d38_fromSignQExp_64x64(d128_signFlag(x), d128_qExp(x), x.ubdLo64, d128_hi49(x));

    // Range reduction: n = round(x/ln10), r = x - n*ln10.
    D38 nDec = d38_roundToIntegralTiesToAway(d38_divide(xd, D38_LN10));
    int n = (int)d38_toLongOrMin(nDec);
    D38 r = xd;
    if (n != 0) {
        int64_t nMag = (int64_t)(uint64_t)((n < 0) ? -(int64_t)n : (int64_t)n); // |n|
        U256 nLn10 = mul_256_256x256(U256_LN10_50_COEFF.dw0, U256_LN10_50_COEFF.dw1, U256_LN10_50_COEFF.dw2,
                                     U256_LN10_50_COEFF.dw3, nMag, 0, 0, 0);
        U256 xdCoeff = {.dw0 = xd.coeffLo64, .dw1 = xd.coeffHi64, .dw2 = 0, .dw3 = 0};
        r = d38_addWide(d38_signFlag(xd), d38_qExp(xd), xdCoeff, n > 0, LN10_50_QEXP, nLn10);
    }

    // exp(r) = exp(r/8)^8 -- three squarings.
    D38 rPrime = d38_divide(r, D38_EIGHT);
    D38 e = d38_padeEval(rPrime, padeExpPWeights, PADE_EXP_COUNT, padeExpQWeights, PADE_EXP_COUNT);
    e = d38_square(e);
    e = d38_square(e);
    e = d38_square(e);

    // exp(x) = exp(r) * 10^n -- shift the exponent by n.
    U128 eCoeff = {.dw0 = e.coeffLo64, .dw1 = e.coeffHi64};
    D128 result = finalize_128_ctxnull(false, d38_qExp(e) + n, eCoeff, RESIDUE_EXACT, rounding, ctxnull);
    return forceInexact(result, ctxnull);
}

// 10^xd for a 38-digit argument, lowered to D128 with the caller's rounding.
// exp10ImplFNZ lifts a D128 into this; pow feeds the full-precision y*log10(x)
// product directly, so the result is rounded exactly once.
D128 d128_exp10_from_d38(D38 xd, Round rounding, Context *ctxnull) {
    // Exact fast path: 10^(integer) is exact.
    int64_t l = d38_toLongOrMin(xd);
    if (l != INT64_MIN) {
        if (l > 6144) { return transcendentalOverflow(rounding, ctxnull); }
        if (l < -6176) { return transcendentalUnderflow(rounding, ctxnull); }
        U128 one = {.dw0 = 1, .dw1 = 0};
        return finalize_128_ctxnull(false, (int)l, one, RESIDUE_EXACT, rounding, ctxnull);
    }

    // Range reduction: n = round(x), r = x - n in [-0.5, 0.5] (exact, no ln10).
    D38 nDec = d38_roundToIntegralTiesToAway(xd);
    int64_t nLong = d38_toLongOrMin(nDec);
    if (nLong == INT64_MIN) {
        return (d38_signFlag(xd)) ? transcendentalUnderflow(rounding, ctxnull)
                                : transcendentalOverflow(rounding, ctxnull);
    }
    if (nLong > 6200) { return transcendentalOverflow(rounding, ctxnull); }
    if (nLong < -6200) { return transcendentalUnderflow(rounding, ctxnull); }
    int n = (int)nLong;
    D38 r = d38_subtract(xd, nDec);

    // 10^r = 10^(r/8)^8 -- three squarings.
    D38 rPrime = d38_divide(r, D38_EIGHT);
    D38 z = d38_padeEval(rPrime, padeExp10PWeights, PADE_EXP_COUNT, padeExp10QWeights, PADE_EXP_COUNT);
    z = d38_square(z);
    z = d38_square(z);
    z = d38_square(z);

    U128 zCoeff = {.dw0 = z.coeffLo64, .dw1 = z.coeffHi64};
    D128 result = finalize_128_ctxnull(false, d38_qExp(z) + n, zCoeff, RESIDUE_EXACT, rounding, ctxnull);
    return forceInexact(result, ctxnull);
}

static D128 exp10ImplFNZ(D128 x, Round rounding, Context *ctxnull) {
    D38 xd = d38_fromSignQExp_64x64(d128_signFlag(x), d128_qExp(x), x.ubdLo64, d128_hi49(x));
    return d128_exp10_from_d38(xd, rounding, ctxnull);
}

static D128 expDispatch(D128 x, bool isExp10, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return d128_fromInt64(1); // exp(+-0) = 1
        }
        return (isExp10) ? exp10ImplFNZ(x, rounding, ctxnull) : expImplFNZ(x, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    if (d128_signFlag(x)) {
        return d128_zero(false, 0); // exp(-inf) = +0
    }
    return D128_POS_INFINITY; // exp(+inf) = +inf
}

D128 d128_exp_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    return expDispatch(x, false, rounding, ctxnull);
}
D128 d128_exp_tte(D128 x) { return d128_exp_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_exp_rnd(D128 x, Round rnd) { return d128_exp_rnd_ctxnull(x, rnd, NULL); }
D128 d128_exp_ctx(D128 x, Context *ctx) { return d128_exp_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_exp10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    return expDispatch(x, true, rounding, ctxnull);
}
D128 d128_exp10_tte(D128 x) { return d128_exp10_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_exp10_rnd(D128 x, Round rnd) { return d128_exp10_rnd_ctxnull(x, rnd, NULL); }
D128 d128_exp10_ctx(D128 x, Context *ctx) { return d128_exp10_rnd_ctxnull(x, ctx->round, ctx); }
