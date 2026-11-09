// SPDX-License-Identifier: MIT
#include "D48Decide.h"

#include <stddef.h> // NULL

#include "CalcBitLenDigitLen.h"  // digitLen_int_128
#include "DivPow10RecipMul320.h" // divPow10_q320res_320_recipmul
#include "Finalize.h"            // finalize_128_ctxnull, finalize_256_ctxnull
#include "MulPow10.h"            // mulPow10_128_128
#include "PrimitiveTables.h"     // pow10_128_dw0/1
#include "Residue.h"
#include "U128Arith.h"           // sub_128_128x128
#include "U320Mul.h"             // mulPow10_320
#include "U320Pow10.h"           // digitLen_320, cmp_int_320_pow10

static int imin(int a, int b) { return (a < b) ? a : b; }

// The unit 10^drop is never built as a value (C-4): each comparison against it
// is cmp_int_320_pow10. tail >= unit - e <=> tail + e >= 10^drop, and (the unit
// is even) |tail - unit/2| <= e <=> 2*tail - 2e <= 10^drop <= 2*tail + 2e.
bool d48_ambiguous(U320 coeff, int qExp, U320 e) {
    if (isZero_bool_320(coeff) || isZero_bool_320(e)) { return false; }
    int len = digitLen_320(coeff);
    int drop = len - 34;
    if (qExp + drop < -6176) { drop = -6176 - qExp; }
    if (drop <= 0) { return true; }                            // R is representable, the true value is not
    if (drop > 96) { return cmp_int_320x320(coeff, e) <= 0; }  // far below half a unit unless ~0
    U320 q = quot320Residue_quot(divPow10_q320res_320_recipmul(coeff, drop));
    U320 tail = sub_320_320x320(coeff, mulPow10_320(q, drop));
    if (cmp_int_320x320(tail, e) <= 0) { return true; }
    if (cmp_int_320_pow10(add_320_320x320(tail, e), drop) >= 0) { return true; }
    U320 twoTail = add_320_320x320(tail, tail);
    U320 twoE = add_320_320x320(e, e);
    if (cmp_int_320_pow10(add_320_320x320(twoTail, twoE), drop) < 0) { return false; }
    if (cmp_int_320x320(twoTail, twoE) <= 0) { return true; }
    return cmp_int_320_pow10(sub_320_320x320(twoTail, twoE), drop) <= 0;
}

D128 d48_exactWithPreferred(bool sign, U128 cIn, int qIn, int preferred, Round rounding, Context *ctxnull) {
    U128 c = cIn;
    int q = qIn;
    if (preferred < q) {
        int len = digitLen_int_128(c.dw0, c.dw1);
        int pad = imin(q - preferred, 34 - len);
        if (q > -6176) {
            pad = imin(pad, q + 6176);
        } else {
            pad = 0;
        }
        if (pad > 0) {
            c = mulPow10_128_128(c.dw0, c.dw1, pad);
            q -= pad;
        }
    }
    return finalize_128_ctxnull(sign, q, c, RESIDUE_EXACT, rounding, ctxnull);
}

D128 d48_forceInexact(D128 d, Context *ctxnull) {
    if (ctxnull != NULL) {
        return ctxSignalInexact_ctxnull(ctxnull, d);
    }
    return d;
}

D128 d48_onePlusTiny(bool positive, Round rounding, Context *ctxnull) {
    if (positive) {
        return finalize_128_ctxnull(false, -33, fromLoHi_128_64x64(pow10_128_dw0(33), pow10_128_dw1(33)),
                                    RESIDUE_LT_HALF, rounding, ctxnull);
    }
    U128 nines = sub_128_128x128(pow10_128_dw0(34), pow10_128_dw1(34), 1, 0); // 10^34 - 1
    return finalize_128_ctxnull(false, -34, nines, RESIDUE_GT_HALF, rounding, ctxnull);
}

D128 finalizeD48_ctxnull(D48 r, Round rounding, Context *ctxnull) {
    U256 c = {.dw0 = r.coeffDw0, .dw1 = r.coeffDw1, .dw2 = r.coeffDw2, .dw3 = 0};
    return finalize_256_ctxnull(d48_signFlag(r), d48_qExp(r), c, RESIDUE_EXACT, rounding, ctxnull);
}
