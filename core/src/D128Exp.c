// SPDX-License-Identifier: MIT
#include "D128Exp.h"

#include <stddef.h> // NULL

#include "Finalize.h"                 // finalizeOverflow_ctxnull, finalizeUnderflowFullySwamped
#include "FixedPointElementary.h"     // fixedPointExp, fixedPointExp10
#include "MultiPrecisionElementary.h" // multiPrecisionExp128, multiPrecisionExp10_128
#include "Verify.h"
#include "Round05Up.h"

static D128 expDispatch(D128 x, bool isExp10, Round rounding, Context *ctxnull);

// exp(x) = e^x and exp10(x) = 10^x. A finite non-zero x is computed in fixed point
// first (FixedPointElementary.c, decimal128-c-libbid's method), which decides nearly every
// result; the rest are computed in multiple precision to as many digits as the rounding
// needs (MultiPrecisionElementary.c, Go's math/decimal method). Either way the result is
// rounded once: correctly rounded in every rounding direction.

D128 d128_exp_tte(D128 x) { return d128_exp_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_exp_rnd(D128 x, Round rnd) { return d128_exp_rnd_ctxnull(x, rnd, NULL); }
D128 d128_exp_ctx(D128 x, Context *ctx) { return d128_exp_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_exp_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    if (rounding == ROUND_05_UP) {
        // Cold route: toward zero, then fix the last digit (Round05Up.h).
        Flags local = flags_make();
        Context tz = context_make(ROUND_TOWARD_ZERO, &local);
        D128 t = d128_exp_rnd_ctxnull(x, ROUND_TOWARD_ZERO, &tz);
        return round05Up_finish_ctxnull(t, &local, ctxnull);
    }
    return expDispatch(x, false, rounding, ctxnull);
}
D128 d128_exp10_tte(D128 x) { return d128_exp10_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_exp10_rnd(D128 x, Round rnd) { return d128_exp10_rnd_ctxnull(x, rnd, NULL); }
D128 d128_exp10_ctx(D128 x, Context *ctx) { return d128_exp10_rnd_ctxnull(x, ctx->round, ctx); }

D128 d128_exp10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    if (rounding == ROUND_05_UP) {
        // Cold route: toward zero, then fix the last digit (Round05Up.h).
        Flags local = flags_make();
        Context tz = context_make(ROUND_TOWARD_ZERO, &local);
        D128 t = d128_exp10_rnd_ctxnull(x, ROUND_TOWARD_ZERO, &tz);
        return round05Up_finish_ctxnull(t, &local, ctxnull);
    }
    return expDispatch(x, true, rounding, ctxnull);
}

static D128 expDispatch(D128 x, bool isExp10, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return d128_fromInt64(1); // exp(+-0) = 1 exactly
        }
        // |x| >= 10^6: the result overflows (x > 0) or underflows to 0 (x < 0).
        if (d128_sciExp(x) >= 6) {
            return (d128_signFlag(x)) ? finalizeUnderflowFullySwamped(false, rounding, ctxnull)
                                      : finalizeOverflow_ctxnull(false, rounding, ctxnull);
        }
        D128 fixed;
        if (isExp10 ? fixedPointExp10(x, rounding, ctxnull, &fixed) : fixedPointExp(x, rounding, ctxnull, &fixed)) {
            return fixed;
        }
        UnpackedDecimal d = unpackedFromD128(x);
        UnroundedResult r = (isExp10) ? multiPrecisionExp10_128(d) : multiPrecisionExp128(d);
        return roundUnroundedResult_ctxnull(r, rounding, ctxnull);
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
