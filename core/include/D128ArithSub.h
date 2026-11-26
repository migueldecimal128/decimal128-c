// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHSUB_H
#define DECIMAL128C_CORE_D128ARITHSUB_H

#include <stddef.h> // NULL

#include "Compiler.h" // PRIM_ALWAYS_INLINE
#include "Context.h"
#include "D128.h"
#include "Round.h"
#include "U256AddSub.h"  // subAbs_d128swap_128x128

// IEEE 754 subtract. Subtraction is add-with-negated-y after its own aligned fast
// path: `d128_subtract_rnd_ctxnull` is the general body under the `_tte`, `_rnd` and
// `_ctx` forms. The aligned magnitude-add subcase delegates to add's
// `addFnzFnz_rnd_ctxnull`; the unaligned magnitude-subtract kernel
// `subMagUnalignedFnzFnz_rnd_ctxnull` lives here, and add's unlike-sign path reaches it
// too.

// Cold path: NaN, non-finite, zero, and general (unaligned / equal-magnitude)
// cases.
D128 d128_subtract_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

D128 subMagUnalignedFnzFnz_rnd_ctxnull(bool zSign, D128 m, D128 s, Round rounding,
                                       Context *ctxnull);

PRIM_ALWAYS_INLINE D128 d128_subtract_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

PRIM_ALWAYS_INLINE D128 d128_subtract_tte(D128 x, D128 y) {
    return d128_subtract_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_subtract_rnd(D128 x, D128 y, Round rnd) {
    return d128_subtract_rnd_ctxnull(x, y, rnd, NULL);
}

PRIM_ALWAYS_INLINE D128 d128_subtract_ctx(D128 x, D128 y, Context *ctx) {
    return d128_subtract_rnd_ctxnull(x, y, ctx->round, ctx);
}

// Fast entry: same exponent and a coefficient sum that fits in 112 bits.
// Opposite signs add the magnitudes; same signs subtract them, returning
// directly unless the difference is zero. A zero difference, and every other
// case, tail-calls the out-of-line d128_subtract_slow_rnd_ctxnull.
PRIM_ALWAYS_INLINE D128 d128_subtract_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    int64_t hi49Sum = xHi49 + yHi49;
    if (ushr_64_64(hi49Sum, 48) == 0 && d128_qExp(x) == d128_qExp(y)) {
        if (d128_qExpAndSignBit(x) != d128_qExpAndSignBit(y)) {
            // Opposite signs, same qExp: this is magnitude addition. Add y's
            // coefficient straight onto x's full UBD word. Because qExp(x) ==
            // qExp(y) and the summed coefficient never carries into the exponent
            // field (hi49Sum < 2^48), x's exponent/sign ride along in the high
            // word untouched -- the result sign is x's sign -- so the raw
            // two-word result needs no qExpAndSignBit re-extract and no
            // packed-ctor rebuild.
            U128 sum = add_128_128x128(x.ubdLo64, x.ubdHi64, y.ubdLo64, yHi49);
            return d128_make(sum.dw0, sum.dw1);
        }
        Diff128Swap ds = subAbs_d128swap_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
        if (!isZero_bool_128(ds.diffDw0, ds.diffDw1)) {
            int64_t resultQExpAndSignBit = d128_qExpAndSignBit(x) ^ ((ds.swap) ? 1 : 0);
            return d128_fromPackedQExpCoeff(resultQExpAndSignBit,
                                            fromLoHi_128_64x64(ds.diffDw0, ds.diffDw1));
        }
    }
    return d128_subtract_slow_rnd_ctxnull(x, y, rounding, ctxnull);
}

#endif
