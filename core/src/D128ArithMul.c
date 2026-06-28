// SPDX-License-Identifier: MIT
#include "D128ArithMul.h"

#include <stddef.h> // NULL

#include "Finalize.h"  // finalize_256_ctxnull
#include "Tier0.h"     // ushr_64_64
#include "U128Arith.h" // mul_128_64x64, fromLoHi
#include "U256Mul.h"   // mul_256_128x128
#include "Verify.h"

static D128 mulFnzFnz_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

D128 d128_multiply_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    U256 prod = mul_256_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
    int64_t hi49Sum = xHi49 + yHi49;
    int prodQExp = d128_qExp(x) + d128_qExp(y);
    bool prodSignFlag = d128_signFlag(x) != d128_signFlag(y);
    if (ushr_64_64(hi49Sum, 48) == 0 && prodQExp >= -6176 && prodQExp <= 6111
        && ((prod.dw3 | prod.dw2) == 0 && ushr_64_64(prod.dw1, 48) == 0)) {
        // Fast path: product fits in 112 bits, exponent in range.
        U128 lo = {.dw0 = prod.dw0, .dw1 = prod.dw1};
        return d128_fromSignQExpCoeff(prodSignFlag, prodQExp, lo);
    }
    if (bothFinite(x, y)) {
        return mulFnzFnz_rnd_ctxnull(x, y, rounding, ctxnull);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    verify("", d128_isINF(x) || d128_isINF(y));
    if ((d128_isINF(x) && d128_isZER(y)) || (d128_isINF(y) && d128_isZER(x))) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_MUL_ZERO_BY_INFINITY);
    }
    return d128_infinity(prodSignFlag);
}

D128 d128_multiply_tte(D128 x, D128 y) {
    U128 x128 = d128_u128(x);
    U128 y128 = d128_u128(y);
    int64_t allHiBits = x128.dw1 | y128.dw1;
    int prodQExp = d128_qExp(x) + d128_qExp(y);
    if (allHiBits == 0 && prodQExp >= -6176 && prodQExp <= 6111) {
        bool prodSignFlag = d128_signFlag(x) != d128_signFlag(y);
        U128 prod = mul_128_64x64(x128.dw0, y128.dw0);
        if (ushr_64_64(prod.dw1, 48) == 0) {
            return d128_fromSignQExpCoeff(prodSignFlag, prodQExp, prod);
        }
    }
    return d128_multiply_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_multiply_rnd(D128 x, D128 y, Round rnd) {
    return d128_multiply_rnd_ctxnull(x, y, rnd, NULL);
}

D128 d128_multiply_ctx(D128 x, D128 y, Context *ctx) {
    return d128_multiply_rnd_ctxnull(x, y, ctx->round, ctx);
}

// Square: x*x; forwards to the multiply ladder, with the _tte form specialized
// for the squaring fast path (a square is always non-negative).

D128 d128_square_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    return d128_multiply_rnd_ctxnull(x, x, rounding, ctxnull);
}

D128 d128_square_tte(D128 x) {
    U128 x128 = d128_u128(x);
    int xQ = d128_qExp(x);
    int prodQExp = xQ + xQ;
    if (x128.dw1 == 0 && prodQExp >= -6176 && prodQExp <= 6111) {
        U128 prod = mul_128_64x64(x128.dw0, x128.dw0);
        if (ushr_64_64(prod.dw1, 48) == 0) {
            return d128_fromSignQExpCoeff(false, prodQExp, prod); // a square is always non-negative
        }
    }
    return d128_multiply_rnd_ctxnull(x, x, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_square_rnd(D128 x, Round rnd) {
    return d128_multiply_rnd_ctxnull(x, x, rnd, NULL);
}

D128 d128_square_ctx(D128 x, Context *ctx) {
    return d128_multiply_rnd_ctxnull(x, x, ctx->round, ctx);
}

static D128 mulFnzFnz_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    U256 prod = mul_256_128x128(x.ubdLo64, d128_hi49(x), y.ubdLo64, d128_hi49(y));
    bool prodSign = d128_signFlag(x) != d128_signFlag(y);
    int prodQExp = d128_qExp(x) + d128_qExp(y);
    return finalize_256_ctxnull(prodSign, prodQExp, prod, RESIDUE_EXACT, rounding, ctxnull);
}
