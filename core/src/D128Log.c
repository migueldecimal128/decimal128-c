// SPDX-License-Identifier: MIT
#include "D128Log.h"

#include <stddef.h> // NULL

#include "CalcBitLenDigitLen.h" // d128_digitLen
#include "FixedPointElementary.h" // fixedPointLog
#include "MultiPrecisionElementary.h" // multiPrecisionLog128
#include "PrimitiveTables.h"    // cmp_int_128x128_pow10
#include "Verify.h"
#include "Round05Up.h"

static D128 logDispatch(D128 x, bool isLog10, Round rounding, Context *ctxnull);
static D128 logImplFNZ(D128 x, bool isLog10, Round rounding, Context *ctxnull);

// Natural log and base-10 log. A finite x above zero is computed in fixed point first
// (FixedPointElementary.c, decimal128-c-libbid's method), which decides nearly every
// result; the rest are computed in multiple precision to as many digits as the rounding
// needs (MultiPrecisionElementary.c, Go's math/decimal method). Either way the result is
// rounded once: correctly rounded in every rounding direction.

D128 d128_ln_tte(D128 x) { return d128_ln_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_ln_rnd(D128 x, Round rnd) { return d128_ln_rnd_ctxnull(x, rnd, NULL); }
D128 d128_ln_ctx(D128 x, Context *ctx) { return d128_ln_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_ln_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    if (rounding == ROUND_05_UP) {
        // Cold route: toward zero, then fix the last digit (Round05Up.h).
        Flags local = flags_make();
        Context tz = context_make(ROUND_TOWARD_ZERO, &local);
        D128 t = d128_ln_rnd_ctxnull(x, ROUND_TOWARD_ZERO, &tz);
        return round05Up_finish_ctxnull(t, &local, ctxnull);
    }
    return logDispatch(x, false, rounding, ctxnull);
}
D128 d128_log10_tte(D128 x) { return d128_log10_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_log10_rnd(D128 x, Round rnd) { return d128_log10_rnd_ctxnull(x, rnd, NULL); }
D128 d128_log10_ctx(D128 x, Context *ctx) { return d128_log10_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_log10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    if (rounding == ROUND_05_UP) {
        // Cold route: toward zero, then fix the last digit (Round05Up.h).
        Flags local = flags_make();
        Context tz = context_make(ROUND_TOWARD_ZERO, &local);
        D128 t = d128_log10_rnd_ctxnull(x, ROUND_TOWARD_ZERO, &tz);
        return round05Up_finish_ctxnull(t, &local, ctxnull);
    }
    return logDispatch(x, true, rounding, ctxnull);
}

// The IEEE 754-2019 Section 9.2 special cases of log and log10 (zero,
// negative, NaN, infinity, and log10 of an exact power of ten); any other
// finite x goes to logImplFNZ.
static D128 logDispatch(D128 x, bool isLog10, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return ctxSignalDivByZero_ctxnull(ctxnull, true); // log(+-0) = -inf
        }
        if (d128_signFlag(x)) {
            return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_LOG_OF_NEG_NUMBER, D128_QNAN0);
        }
        if (isLog10 && isExactPowerOf10(x)) {
            return d128_fromInt64(d128_sciExp(x)); // log10(10^n) = n exactly
        }
        return logImplFNZ(x, isLog10, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    if (d128_signFlag(x)) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_LOG_OF_NEG_NUMBER, D128_QNAN0);
    }
    return D128_POS_INFINITY; // log(+inf) = +inf
}

// ln(x) or log10(x) for a finite x above zero, rounded once into D128. ln(1) = 0 is
// the one exact natural log; log10's exact results take the fast path above.
static D128 logImplFNZ(D128 x, bool isLog10, Round rounding, Context *ctxnull) {
    D128 r;
    if (fixedPointLog(x, isLog10 ? FIXED_POINT_BASE_10 : FIXED_POINT_BASE_E, rounding, ctxnull, &r)) { return r; }
    return roundUnroundedResult_ctxnull(multiPrecisionLog128(unpackedFromD128(x), isLog10), rounding, ctxnull);
}

// True iff x is exactly an integer power of ten (1 * 10^n) -- the log10 fast path.
bool isExactPowerOf10(D128 x) {
    int digitLen = d128_digitLen(x);
    U128 c = d128_u128(x);
    return cmp_int_128x128_pow10(c.dw0, c.dw1, digitLen - 1) == 0;
}
