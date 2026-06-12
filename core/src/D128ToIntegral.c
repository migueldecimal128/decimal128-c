// SPDX-License-Identifier: MIT
#include "D128ToIntegral.h"

#include <stddef.h> // NULL

#include "DivPow10.h"        // div_128_pow10_q128res
#include "Finalize.h"        // finalize_128_ctx
#include "PrimitiveTables.h" // pow10Dw0, fromLoHi, cmp_int_128x128
#include "Residue.h"         // residueFromDecadeWithDigitLen_128
#include "U128Arith.h"
#include "Verify.h"

// Wrapping arithmetic matching Swift's &-/&+/&*/&<< (no signed-overflow UB).
static int64_t wsub(int64_t a, int64_t b) { return (int64_t)((uint64_t)a - (uint64_t)b); }
static int64_t wmul(int64_t a, int64_t b) { return (int64_t)((uint64_t)a * (uint64_t)b); }
static int64_t wshl(int64_t a, int n) { return (int64_t)((uint64_t)a << n); }

// MARK: - roundToIntegral core

D128 roundToIntegral128(D128 x, Round rounding, Context *ctxnull, bool suppressInexact) {
    if (d128_isNAN(x)) {
        return ctxNanOperand1(ctxnull, x);
    }
    // Infinities and already-integral finites (qExp >= 0) return unchanged.
    if (!d128_isFIN(x) || d128_qExp(x) >= 0) {
        return x;
    }

    bool xSign = d128_signFlag(x);

    if (d128_isZER(x)) {
        return d128_zero(xSign, 0);
    }

    int xDigitLen = d128_digitLen(x);
    int fracDigitLen = -d128_qExp(x);

    // Case A: all digits fractional (|x| < 1) -> zero or +-1.
    if (fracDigitLen >= xDigitLen) {
        Residue residue;
        if (fracDigitLen > xDigitLen) {
            residue = RESIDUE_LT_HALF;
        } else {
            U128 xU128 = d128_u128(x);
            residue = residueFromDecadeWithDigitLen_128(xU128.dw0, xU128.dw1, xDigitLen);
            verify("", residue != RESIDUE_EXACT);
        }
        bool isOdd = false;
        bool roundUp = needsRoundUp(rounding, xSign, isOdd, residue);
        U128 one = {.dw0 = 1, .dw1 = 0};
        D128 z = roundUp ? decimalFNZ(xSign, 0, one) : d128_zero(xSign, 0);
        if (!suppressInexact && ctxnull != NULL) {
            return ctxSignalInexact(ctxnull, z);
        }
        return z;
    }

    // Case B: mixed integral + fractional. Scale down by fracDigitLen, then let
    // finalize apply the rounding (incl. the 999..9 -> 10^N rollover).
    Quot128Residue qr = div_128_pow10_q128res(d128_u128(x), fracDigitLen);
    U128 coeff = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = qr.residue;
    Context *ctxForFinalize = suppressInexact ? NULL : ctxnull;
    return finalize_128_ctx(xSign, 0, coeff, residue, rounding, ctxForFinalize);
}

D128 d128_roundedToIntegral(D128 x) {
    return roundToIntegral128(x, ROUND_TIES_TO_EVEN, NULL, true);
}
D128 d128_roundedToIntegralRnd(D128 x, Round rounding) {
    return roundToIntegral128(x, rounding, NULL, true);
}

D128 d128_roundToIntegralTiesToEven_ctx(D128 x, Context *ctx) {
    return roundToIntegral128(x, ROUND_TIES_TO_EVEN, ctx, true);
}
D128 d128_roundToIntegralTiesToAway_ctx(D128 x, Context *ctx) {
    return roundToIntegral128(x, ROUND_TIES_TO_AWAY, ctx, true);
}
D128 d128_roundToIntegralTowardZero_ctx(D128 x, Context *ctx) {
    return roundToIntegral128(x, ROUND_TOWARD_ZERO, ctx, true);
}
D128 d128_roundToIntegralTowardPositive_ctx(D128 x, Context *ctx) {
    return roundToIntegral128(x, ROUND_TOWARD_POSITIVE, ctx, true);
}
D128 d128_roundToIntegralTowardNegative_ctx(D128 x, Context *ctx) {
    return roundToIntegral128(x, ROUND_TOWARD_NEGATIVE, ctx, true);
}

D128 d128_roundToIntegralTiesToEvenSignalInexact(D128 x, Context *ctxnull) {
    return roundToIntegral128(x, ROUND_TIES_TO_EVEN, ctxnull, false);
}
D128 d128_roundToIntegralTiesToAwaySignalInexact(D128 x, Context *ctxnull) {
    return roundToIntegral128(x, ROUND_TIES_TO_AWAY, ctxnull, false);
}
D128 d128_roundToIntegralTowardZeroSignalInexact(D128 x, Context *ctxnull) {
    return roundToIntegral128(x, ROUND_TOWARD_ZERO, ctxnull, false);
}
D128 d128_roundToIntegralTowardPositiveSignalInexact(D128 x, Context *ctxnull) {
    return roundToIntegral128(x, ROUND_TOWARD_POSITIVE, ctxnull, false);
}
D128 d128_roundToIntegralTowardNegativeSignalInexact(D128 x, Context *ctxnull) {
    return roundToIntegral128(x, ROUND_TOWARD_NEGATIVE, ctxnull, false);
}
D128 d128_roundToIntegralSignalInexact(D128 x, Context *ctx) {
    return roundToIntegral128(x, ctx->round, ctx, false);
}

// MARK: - convertToInteger64 core

int64_t d128ConvertToInt64(D128 x, Round rounding, bool suppressInexact, Context *ctxnull) {
    if (d128_isFIN(x)) {
        int64_t signMask = (int64_t)d128_signMask(x); // 0 (pos) or -1 (neg)
        bool sign = d128_signFlag(x);
        int qExp = d128_qExp(x);
        int64_t dw0 = x.ubdLo64;

        if (d128_isZER(x)) {
            return 0;
        }

        if (qExp == 0) {
            U128 coeff = d128_u128(x);
            if (cmp_int_128x128(coeff.dw0, coeff.dw1, 0, 1) < 0) { // coeff < 2^64
                int64_t w0 = coeff.dw0;
                if (w0 >= 0) {
                    return wsub(w0 ^ signMask, signMask);
                }
                if (w0 == INT64_MIN && sign) {
                    return INT64_MIN;
                }
            }
            // falls through to signalInvalid
        } else if (qExp > 0) {
            int digitLen = d128_digitLen(x);
            if (digitLen + qExp <= 19) {
                int64_t scaled = wmul(dw0, pow10Dw0(qExp));
                if (scaled >= 0) {
                    return wsub(scaled ^ signMask, signMask);
                }
            }
            // falls through to signalInvalid
        } else {
            int xDigitLen = d128_digitLen(x);
            int fracDigitLen = -qExp;

            if (fracDigitLen >= xDigitLen) {
                Residue residue;
                if (fracDigitLen > xDigitLen) {
                    residue = RESIDUE_LT_HALF;
                } else {
                    U128 xU128 = d128_u128(x);
                    residue = residueFromDecadeWithDigitLen_128(xU128.dw0, xU128.dw1, xDigitLen);
                    verify("", residue != RESIDUE_EXACT);
                }
                bool isOdd = false;
                bool roundUp = needsRoundUp(rounding, sign, isOdd, residue);
                int64_t ret;
                if (!roundUp) {
                    ret = 0;
                } else {
                    ret = wshl(signMask, 1) | 1; // 0->1, -1->-1
                }
                if (!suppressInexact && ctxnull != NULL) {
                    (void)ctxSignalInexact(ctxnull, x);
                }
                return ret;
            }

            int intDigitLen = xDigitLen - fracDigitLen;
            if (intDigitLen <= 19) {
                Quot128Residue qr = div_128_pow10_q128res(d128_u128(x), fracDigitLen);
                Residue residue = qr.residue;
                verify("", qr.quotDw1 == 0);
                int64_t r0Initial = qr.quotDw0;
                bool isOdd = (r0Initial & 1) != 0;
                bool roundUp = needsRoundUp(rounding, sign, isOdd, residue);
                int64_t r0 = roundUp ? (int64_t)((uint64_t)r0Initial + 1) : r0Initial;

                if (r0 >= 0 || (r0 == INT64_MIN && sign)) {
                    int64_t ret = wsub(r0 ^ signMask, signMask);
                    if (!suppressInexact && residue != RESIDUE_EXACT && ctxnull != NULL) {
                        (void)ctxSignalInexact(ctxnull, x);
                    }
                    return ret;
                }
            }
            // falls through to signalInvalid
        }
    }

    // NaN, Infinity, or out-of-range finite.
    (void)ctxSignalInvalidOperation(ctxnull, INVALID_CAUSE_CONVERT_NON_FINITE_TO_INTEGER, D128_QNAN0);
    return INT64_MIN;
}

int64_t d128_toInt64TiesToEven(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TIES_TO_EVEN, true, ctxnull);
}
int64_t d128_toInt64TiesToAway(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TIES_TO_AWAY, true, ctxnull);
}
int64_t d128_toInt64TowardZero(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_ZERO, true, ctxnull);
}
int64_t d128_toInt64TowardPositive(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_POSITIVE, true, ctxnull);
}
int64_t d128_toInt64TowardNegative(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_NEGATIVE, true, ctxnull);
}
int64_t d128_toInt64TiesToEvenSignalInexact(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TIES_TO_EVEN, false, ctxnull);
}
int64_t d128_toInt64TiesToAwaySignalInexact(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TIES_TO_AWAY, false, ctxnull);
}
int64_t d128_toInt64TowardZeroSignalInexact(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_ZERO, false, ctxnull);
}
int64_t d128_toInt64TowardPositiveSignalInexact(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_POSITIVE, false, ctxnull);
}
int64_t d128_toInt64TowardNegativeSignalInexact(D128 x, Context *ctxnull) {
    return d128ConvertToInt64(x, ROUND_TOWARD_NEGATIVE, false, ctxnull);
}
