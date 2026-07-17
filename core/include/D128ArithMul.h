// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHMUL_H
#define DECIMAL128C_CORE_D128ARITHMUL_H

#include <stddef.h> // NULL

#include "Compiler.h" // PRIM_ALWAYS_INLINE
#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754 decimal128 multiply. The compact 64x64 hot path (both coefficients
// fit in 64 bits) lives inline in d128_multiply_rnd_ctxnull (below) so it
// collapses into the caller; every other case tail-calls the out-of-line cold
// body d128_multiply_slow_rnd_ctxnull. The bare _tte, _rnd, and _ctx forms are
// thin inline specializations that all share the compact fast path.

// Cold path: wide 128x128->256 product (with its own fits-in-112 early-out
// before finalize), plus the FNZ and non-finite cases. Also called by square's
// fast entry.
D128 d128_multiply_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

// Fast entry: both coefficients fit in 64 bits, exponent sum in range, and the
// 64x64 product fits in 112 bits (canonical significand) -> return directly, no
// rounding, no flags. Otherwise tail-call the cold body.
PRIM_ALWAYS_INLINE D128 d128_multiply_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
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
    return d128_multiply_slow_rnd_ctxnull(x, y, rounding, ctxnull);
}

PRIM_ALWAYS_INLINE D128 d128_multiply_tte(D128 x, D128 y) {
    return d128_multiply_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_multiply_rnd(D128 x, D128 y, Round rnd) {
    return d128_multiply_rnd_ctxnull(x, y, rnd, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_multiply_ctx(D128 x, D128 y, Context *ctx) {
    return d128_multiply_rnd_ctxnull(x, y, ctx->round, ctx);
}

// Square: x*x. The fast entry carries an x^2-specialized compact guard (single
// operand check, sign always non-negative) and tail-calls the shared multiply
// cold body for everything else.
PRIM_ALWAYS_INLINE D128 d128_square_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull) {
    U128 x128 = d128_u128(x);
    int xQ = d128_qExp(x);
    int prodQExp = xQ + xQ;
    if (x128.dw1 == 0 && prodQExp >= -6176 && prodQExp <= 6111) {
        U128 prod = mul_128_64x64(x128.dw0, x128.dw0);
        if (ushr_64_64(prod.dw1, 48) == 0) {
            return d128_fromSignQExpCoeff(false, prodQExp, prod); // a square is always non-negative
        }
    }
    return d128_multiply_slow_rnd_ctxnull(x, x, rounding, ctxnull);
}

PRIM_ALWAYS_INLINE D128 d128_square_tte(D128 x) {
    return d128_square_rnd_ctxnull(x, ROUND_TIES_TO_EVEN, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_square_rnd(D128 x, Round rnd) {
    return d128_square_rnd_ctxnull(x, rnd, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_square_ctx(D128 x, Context *ctx) {
    return d128_square_rnd_ctxnull(x, ctx->round, ctx);
}

#endif
