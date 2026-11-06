// SPDX-License-Identifier: MIT
#include "D128Rootn.h"

#include <stddef.h> // NULL

#include "D128ArithDiv.h"       // d128_divide_rnd_ctxnull, d128_divide_tte
#include "D128NonComputational.h" // d128_abs, d128_negate
#include "D128Pow.h"            // d128_pow_rnd_ctxnull
#include "D128Sqrt.h"           // d128_sqrt_rnd_ctxnull, d128_sqrt_tte
#include "InvalidCause.h"
#include "Tier0.h" // popcount_int_64, ctz_int_64
#include "Verify.h"

// Ported from the Swift reference (D128Rootn.swift). Intermediate sqrt steps use
// the public correctly-rounded d128_sqrt (the legacy used 38-digit working
// precision); the perfect-root and special cases are unaffected.

static D128 rootnFNZ(D128 x, int n, Round rounding, Context *ctxnull) {
    // |n| as an unsigned magnitude (handles n == INT32_MIN without overflow).
    uint64_t nAbs = (n < 0) ? (uint64_t)(-(int64_t)n) : (uint64_t)n;

    if (popcount_int_64((int64_t)nAbs) == 1) {
        // |n| is a power of two: sqrt applied `shifts` times. Intermediate roots
        // are quiet/ties-to-even; the last honors the caller's rounding + flags.
        int shifts = ctz_int_64((int64_t)nAbs);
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
