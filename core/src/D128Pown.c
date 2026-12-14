// SPDX-License-Identifier: MIT
#include "D128Pown.h"

#include <stddef.h> // NULL

#include "D128ArithDiv.h"    // d128_divide_rnd_ctxnull
#include "D128ArithMul.h"    // d128_square_rnd_ctxnull
#include "D48.h"             // D48, d48_multiply
#include "D48Fma.h"          // d48_fma
#include "D48LogConstants.h" // D48_LOG1P_WEIGHTS
#include "Finalize.h"        // finalize_128_ctxnull
#include "MultiPrecisionPowers.h"              // multiPrecisionPown128
#include "PrimitiveTables.h" // pow10_128_dw0/dw1
#include "U128Arith.h"       // fromLoHi_128_64x64
#include "Round05Up.h"

// IEEE 754-2019 §9.2 pown(x, n) = x^n, Go's math/decimal Pown: the special
// cases and the exact powers decided from the coefficients, and the rest
// computed in multiple precision (MultiPrecisionPowers.c) and rounded once, so that the results
// are Go's bit for bit under ties to even. Go rounds only to nearest with ties
// to even; the other rounding directions round the same 37 digits and sticky
// bit, which serve any direction. The flags are decimal128-c's: zero to a
// negative power is a division by zero, and the rounding signals inexact,
// overflow and underflow.

D128 d128_pown_tte(D128 x, int n) { return d128_pown_rnd_ctxnull(x, n, ROUND_TIES_TO_EVEN, NULL); }

D128 d128_pown_rnd(D128 x, int n, Round rnd) { return d128_pown_rnd_ctxnull(x, n, rnd, NULL); }

D128 d128_pown_ctx(D128 x, int n, Context *ctx) { return d128_pown_rnd_ctxnull(x, n, ctx->round, ctx); }

D128 d128_pown_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull) {
    if (rounding == ROUND_05_UP) {
        // Cold route: toward zero, then fix the last digit (Round05Up.h).
        Flags local = flags_make();
        Context tz = context_make(ROUND_TOWARD_ZERO, &local);
        D128 t = d128_pown_rnd_ctxnull(x, n, ROUND_TOWARD_ZERO, &tz);
        return round05Up_finish_ctxnull(t, &local, ctxnull);
    }
    if (d128_isNAN(x)) {
        // pown(x, 0) is 1 unless x is a signaling NaN (IEEE 754-2019 §9.2).
        if (n == 0 && d128_isQNAN(x)) {
            return d128_fromInt64(1);
        }
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    if (d128_isFIN(x) && !d128_isZER(x)) {
        // One correctly rounded operation, whose preferred exponent is pown's
        // n * Q(x): the same result as the evaluation below, without it.
        switch (n) {
        case 1:
            return x;
        case 2:
            return d128_square_rnd_ctxnull(x, rounding, ctxnull);
        case -1:
            return d128_divide_rnd_ctxnull(d128_fromInt64(1), x, rounding, ctxnull);
        default:
            break;
        }
    }
    UnpackedDecimal dx = {UNPACKED_FINITE, d128_signFlag(x), {0, 0}, 0};
    if (d128_isINF(x)) {
        dx.kind = UNPACKED_INFINITY;
    } else {
        U128 c = d128_u128(x);
        dx.coefficient.lo = (uint64_t)c.dw0;
        dx.coefficient.hi = (uint64_t)c.dw1;
        dx.exponent = d128_qExp(x);
    }
    UnroundedResult r = multiPrecisionPown128(dx, n);
    if (r.value.kind == UNPACKED_INFINITY) {
        if (dx.kind == UNPACKED_FINITE) {
            return ctxSignalDivByZero_ctxnull(ctxnull, r.value.negative); // 0^(n<0)
        }
        return d128_infinity(r.value.negative); // inf^(n>0)
    }
    U128 c = fromLoHi_128_64x64((int64_t)r.value.coefficient.lo, (int64_t)r.value.coefficient.hi);
    // c has 37 digits when sticky is set, so the rounding drops at least three
    // and the fraction below c's last digit only breaks a tie among them.
    return finalize_128_ctxnull(r.value.negative, r.value.exponent, c, r.sticky ? RESIDUE_LT_HALF : RESIDUE_EXACT, rounding,
                                ctxnull);
}

// +/-1 carrying quantum exponent `qExp` (in [-33, 0]); coefficient is 10^(-qExp).
D128 d128_oneWithQExp(bool sign, int qExp) {
    int p = -qExp;
    U128 coeff = fromLoHi_128_64x64(pow10_128_dw0(p), pow10_128_dw1(p));
    return d128_fromSignQExpCoeff(sign, qExp, coeff);
}

// log1p(eps) for |eps| < 10^-5: eps*sum (-1)^(k+1)*eps^(k-1)/k, Horner in D48. Ten terms
// reach 48 digits relative to eps however small eps is; the general
// d48_logMagnitude is only absolutely accurate near 1.
D48 d48_log1pSeries(D48 eps) {
    D48 acc = D48_LOG1P_WEIGHTS[D48_LOG1P_COUNT - 1];
    int k = D48_LOG1P_COUNT - 2;
    while (k >= 0) {
        acc = d48_fma(acc, eps, D48_LOG1P_WEIGHTS[k]);
        k -= 1;
    }
    return d48_multiply(acc, eps);
}
