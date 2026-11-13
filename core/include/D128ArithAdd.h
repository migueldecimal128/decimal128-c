// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHADD_H
#define DECIMAL128C_CORE_D128ARITHADD_H

#include <stddef.h> // NULL

#include "Compiler.h" // PRIM_ALWAYS_INLINE
#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754 decimal128 add. The same-sign, same-exponent hot path lives inline
// in d128_add_rnd_ctxnull (below) so it collapses into the caller; every other
// case tail-calls the out-of-line cold body d128_add_slow_rnd_ctxnull. The _tte
// (bare tiesToEven), _rnd, and _ctx forms are thin inline specializations.

// Cold path: non-finite, zero, and general (aligned/unaligned Fnz+Fnz) cases.
D128 d128_add_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

PRIM_ALWAYS_INLINE D128 d128_add_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

PRIM_ALWAYS_INLINE D128 d128_add_tte(D128 x, D128 y) {
    return d128_add_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_add_rnd(D128 x, D128 y, Round rnd) {
    return d128_add_rnd_ctxnull(x, y, rnd, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_add_ctx(D128 x, D128 y, Context *ctx) {
    return d128_add_rnd_ctxnull(x, y, ctx->round, ctx);
}

// Fast entry: same sign and exponent, coefficient sum fits in 112 bits -> no
// rounding, no flags. Otherwise tail-call the cold body.
PRIM_ALWAYS_INLINE D128 d128_add_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    int64_t hi49Sum = xHi49 + yHi49;
    if (ushr_64_64(hi49Sum, 48) == 0 && d128_qExpAndSignBit(x) == d128_qExpAndSignBit(y)) {
        // Add y's coefficient straight onto x's full UBD word. Because
        // qExpAndSignBit(x) == qExpAndSignBit(y) and hi49Sum < 2^48 (the summed
        // coefficient never carries into the exponent field), x's exponent/sign
        // ride along in the high word untouched -- so the raw two-word result
        // needs no qExpAndSignBit re-extract and no packed-ctor rebuild.
        U128 sum = add_128_128x128(x.ubdLo64, x.ubdHi64, y.ubdLo64, yHi49);
        return d128_make(sum.dw0, sum.dw1);
    }
    return d128_add_slow_rnd_ctxnull(x, y, rounding, ctxnull);
}

// Shared aligned Fnz+Fnz add core. Subtract delegates here via
// subtract(x, y) = add(x, negate(y)) for the aligned magnitude-add subcase, so
// this must be visible across the Add/Sub file boundary (module-internal).
D128 addFnzFnz_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

// Shared with fma: scale x's coefficient down toward otherExp using available
// precision headroom, exactly (numerically unchanged). Returns x unchanged when
// no headroom or otherExp >= qExp(x).
D128 preferMinimumQExp_exact(D128 x, int otherExp);

#endif
