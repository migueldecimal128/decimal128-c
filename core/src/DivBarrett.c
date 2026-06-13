// SPDX-License-Identifier: MIT
#include "DivBarrett.h"

#include "BarrettStep.h"     // divRem_q64r64_64x64x64_mu_barrettStep, Quot64Rem64
#include "CalcBitLenDigitLen.h" // bitLen_int_256
#include "DivPow10Barrett.h" // divPow10_q128r64_128_barrett, barrett_128_32_mu_q128r64, BARRETT_POW10_MAX
#include "PrimitiveTables.h" // pow5_64, BARRETT_POW5_MU, MASK54L, fromLoHi
#include "Residue.h"         // residueFromRemainderPow10_64, residueMerge
#include "Tier0.h"           // ushr_64_64, lo32_64, hi32_64
#include "U256.h"
#include "U256Shift.h"       // shr_256_256
#include "Verify.h"

// Non-trapping left shift matching Swift's `<<` (high bits discarded, no UB):
// the chunk dividends/quotients exceed 2^63 (e.g. rG << 54), so a signed shift
// would be undefined. The barrettStep treats its dividend as unsigned.
static int64_t shl(int64_t v, int n) { return (int64_t)((uint64_t)v << n); }

static int imin(int a, int b) { return a < b ? a : b; }

static Quot256Rem64 q256r64(int64_t q0, int64_t q1, int64_t q2, int64_t q3, int64_t r) {
    Quot256Rem64 v = {.quotDw0 = q0, .quotDw1 = q1, .quotDw2 = q2, .quotDw3 = q3, .remDw0 = r};
    return v;
}

static bool u256HiZero(U256 x) { return isZero_bool_128(x.dw2, x.dw3); }

// MARK: - 128-bit Barrett (D128-specialized)

Quot128Residue div_128_pow10_q128res_barrett(U128 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    Quot128Rem64 qr = divPow10_q128r64_128_barrett(x.dw0, x.dw1, pow10);
    U128 q = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot128Residue r = {.quotDw0 = q.dw0, .quotDw1 = q.dw1, .residue = residue};
    return r;
}

// MARK: - 32-bit chunk kernels (larger pow5)

static Quot256Rem64 barrett_128_32_mu_q256r64(U128 x, int64_t denom, int64_t mu) {
    Quot128Rem64 qr = barrett_128_32_mu_q128r64(x.dw0, x.dw1, denom, mu);
    return q256r64(qr.quotDw0, qr.quotDw1, 0, 0, qr.remDw0);
}

static Quot256Rem64 barrett_192_32_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = lo32_64(x.dw0);
    int64_t dwB = hi32_64(x.dw0);
    int64_t dwC = lo32_64(x.dw1);
    int64_t dwD = hi32_64(x.dw1);
    int64_t dwG = x.dw2;

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrD = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 32) | dwD, denom, mu);
    int64_t qD = qrD.quotDw0, rD = qrD.remDw0;
    Quot64Rem64 qrC = divRem_q64r64_64x64x64_mu_barrettStep(shl(rD, 32) | dwC, denom, mu);
    int64_t qC = qrC.quotDw0, rC = qrC.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep(shl(rC, 32) | dwB, denom, mu);
    int64_t qB = qrB.quotDw0, rB = qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rB, 32) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q2 = qG;
    int64_t q1 = shl(qD, 32) | qC;
    int64_t q0 = shl(qB, 32) | qA;
    return q256r64(q0, q1, q2, 0, rA);
}

static Quot256Rem64 barrett_256_32_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = lo32_64(x.dw0);
    int64_t dwB = hi32_64(x.dw0);
    int64_t dwC = lo32_64(x.dw1);
    int64_t dwD = hi32_64(x.dw1);
    int64_t dwE = lo32_64(x.dw2);
    int64_t dwF = hi32_64(x.dw2);
    int64_t dwG = x.dw3;

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrF = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 32) | dwF, denom, mu);
    int64_t qF = qrF.quotDw0, rF = qrF.remDw0;
    Quot64Rem64 qrE = divRem_q64r64_64x64x64_mu_barrettStep(shl(rF, 32) | dwE, denom, mu);
    int64_t qE = qrE.quotDw0, rE = qrE.remDw0;
    Quot64Rem64 qrD = divRem_q64r64_64x64x64_mu_barrettStep(shl(rE, 32) | dwD, denom, mu);
    int64_t qD = qrD.quotDw0, rD = qrD.remDw0;
    Quot64Rem64 qrC = divRem_q64r64_64x64x64_mu_barrettStep(shl(rD, 32) | dwC, denom, mu);
    int64_t qC = qrC.quotDw0, rC = qrC.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep(shl(rC, 32) | dwB, denom, mu);
    int64_t qB = qrB.quotDw0, rB = qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rB, 32) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q3 = qG;
    int64_t q2 = shl(qF, 32) | qE;
    int64_t q1 = shl(qD, 32) | qC;
    int64_t q0 = shl(qB, 32) | qA;
    return q256r64(q0, q1, q2, q3, rA);
}

// MARK: - 54-bit chunk kernels (small pow5)

static Quot256Rem64 barrett_118_54_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = x.dw0 & MASK54L;
    int64_t dwG = shl(x.dw1, 10) | ushr_64_64(x.dw0, 54);

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 54) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q1 = ushr_64_64(qG, 10);
    int64_t q0 = shl(qG, 54) | qA;
    return q256r64(q0, q1, 0, 0, rA);
}

static Quot256Rem64 barrett_172_54_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = x.dw0 & MASK54L;
    int64_t dwB = (shl(x.dw1, 10) | ushr_64_64(x.dw0, 54)) & MASK54L;
    int64_t dwG = shl(x.dw2, 20) | ushr_64_64(x.dw1, 44);

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 54) | dwB, denom, mu);
    int64_t qB = qrB.quotDw0, rB = qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rB, 54) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q2 = ushr_64_64(qG, 20);
    int64_t q1 = shl(qG, 44) | ushr_64_64(qB, 10);
    int64_t q0 = shl(qB, 54) | qA;
    return q256r64(q0, q1, q2, 0, rA);
}

static Quot256Rem64 barrett_226_54_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = x.dw0 & MASK54L;
    int64_t dwB = (shl(x.dw1, 10) | ushr_64_64(x.dw0, 54)) & MASK54L;
    int64_t dwC = (shl(x.dw2, 20) | ushr_64_64(x.dw1, 44)) & MASK54L;
    int64_t dwG = shl(x.dw3, 30) | ushr_64_64(x.dw2, 34);

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrC = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 54) | dwC, denom, mu);
    int64_t qC = qrC.quotDw0, rC = qrC.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep(shl(rC, 54) | dwB, denom, mu);
    int64_t qB = qrB.quotDw0, rB = qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rB, 54) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q3 = ushr_64_64(qG, 30);
    int64_t q2 = shl(qG, 34) | ushr_64_64(qC, 20);
    int64_t q1 = shl(qC, 44) | ushr_64_64(qB, 10);
    int64_t q0 = shl(qB, 54) | qA;
    return q256r64(q0, q1, q2, q3, rA);
}

static Quot256Rem64 barrett_256_54_mu_q256r64(U256 x, int64_t denom, int64_t mu) {
    int64_t dwA = x.dw0 & MASK54L;
    int64_t dwB = (shl(x.dw1, 10) | ushr_64_64(x.dw0, 54)) & MASK54L;
    int64_t dwC = (shl(x.dw2, 20) | ushr_64_64(x.dw1, 44)) & MASK54L;
    int64_t dwD = (shl(x.dw3, 30) | ushr_64_64(x.dw2, 34)) & MASK54L;
    int64_t dwG = ushr_64_64(x.dw3, 24);

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep(dwG, denom, mu);
    int64_t qG = qrG.quotDw0, rG = qrG.remDw0;
    Quot64Rem64 qrD = divRem_q64r64_64x64x64_mu_barrettStep(shl(rG, 54) | dwD, denom, mu);
    int64_t qD = qrD.quotDw0, rD = qrD.remDw0;
    Quot64Rem64 qrC = divRem_q64r64_64x64x64_mu_barrettStep(shl(rD, 54) | dwC, denom, mu);
    int64_t qC = qrC.quotDw0, rC = qrC.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep(shl(rC, 54) | dwB, denom, mu);
    int64_t qB = qrB.quotDw0, rB = qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep(shl(rB, 54) | dwA, denom, mu);
    int64_t qA = qrA.quotDw0, rA = qrA.remDw0;

    int64_t q3 = shl(qG, 24) | ushr_64_64(qD, 30);
    int64_t q2 = shl(qD, 34) | ushr_64_64(qC, 20);
    int64_t q1 = shl(qC, 44) | ushr_64_64(qB, 10);
    int64_t q0 = shl(qB, 54) | qA;
    return q256r64(q0, q1, q2, q3, rA);
}

static Quot256Rem64 barrett_64_64_mu_q256r64(int64_t dw0, int64_t denom, int64_t mu) {
    Quot64Rem64 qr0 = divRem_q64r64_64x64x64_mu_barrettStep(dw0, denom, mu);
    return q256r64(qr0.quotDw0, 0, 0, 0, qr0.remDw0);
}

// Computes x / 5^pow5 by Barrett reduction, specialized by pow5 and bit length.
static Quot256Rem64 barrett_256_pow5_q256r64(U256 x, int pow5) {
    verify("", (pow5 >= 1) && (pow5 <= BARRETT_POW10_MAX));
    int64_t denom = pow5_64(pow5);
    int64_t mu = BARRETT_POW5_MU[pow5];
    int xBitLen = bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3);

    if (xBitLen <= 64) {
        return barrett_64_64_mu_q256r64(x.dw0, denom, mu);
    }
    if (pow5 <= 4) {
        // Small powers of 5: 54-bit chunks fit (5^4 = 625 leaves headroom).
        if (xBitLen <= 118) { return barrett_118_54_mu_q256r64(x, denom, mu); }
        if (xBitLen <= 172) { return barrett_172_54_mu_q256r64(x, denom, mu); }
        if (xBitLen <= 226) { return barrett_226_54_mu_q256r64(x, denom, mu); }
        return barrett_256_54_mu_q256r64(x, denom, mu);
    }
    // Larger pow5 (>= 5): shrink to 32-bit chunks.
    if (xBitLen <= 128) {
        U128 lo = {.dw0 = x.dw0, .dw1 = x.dw1};
        return barrett_128_32_mu_q256r64(lo, denom, mu);
    }
    if (xBitLen <= 192) { return barrett_192_32_mu_q256r64(x, denom, mu); }
    return barrett_256_32_mu_q256r64(x, denom, mu);
}

// Computes x / 10^pow10 and the exact remainder: 10^k = 2^k * 5^k, so divide by
// 2^k (a shift) then by 5^k (Barrett).
Quot256Rem64 div_256_pow10_q256r64_barrett(U256 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    int64_t loBits = x.dw0 & ((INT64_C(1) << pow10) - 1);
    U256 xShifted = shr_256_256(x.dw0, x.dw1, x.dw2, x.dw3, pow10);
    Quot256Rem64 qr = barrett_256_pow5_q256r64(xShifted, pow10);
    int64_t remainder5 = qr.remDw0;
    int64_t remainder10 = shl(remainder5, pow10) | loBits;
    return q256r64(qr.quotDw0, qr.quotDw1, qr.quotDw2, qr.quotDw3, remainder10);
}

Quot256Residue div_256_pow10_q256res_barrett(U256 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    Quot256Rem64 qr = div_256_pow10_q256r64_barrett(x, pow10);
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot256Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1,
                        .quotDw2 = qr.quotDw2, .quotDw3 = qr.quotDw3, .residue = residue};
    return r;
}

Quot128Residue div_256_pow10_q128res_barrett(U256 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= BARRETT_POW10_MAX);
    Quot256Rem64 qr = div_256_pow10_q256r64_barrett(x, pow10);
    if (!isZero_bool_128(qr.quotDw2, qr.quotDw3)) {
        impossible("div_256_pow10_q128res_barrett: quotient overflows U128");
    }
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot128Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .residue = residue};
    return r;
}

// MARK: - Barrett loops (chunked by BARRETT_POW10_MAX)

Quot128Residue div_128_pow10_q128res_barrett_loop(U128 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= 77);
    int pow10Remaining = pow10;
    Residue residue = RESIDUE_EXACT;
    U128 t128 = x;
    while (pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot128Residue qr = div_128_pow10_q128res_barrett(t128, pow10Step);
        t128 = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    Quot128Residue r = {.quotDw0 = t128.dw0, .quotDw1 = t128.dw1, .residue = residue};
    return r;
}

Quot128Residue div_256_pow10_q128res_barrett_loop(U256 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= 77);
    int pow10Remaining = pow10;
    Residue residue = RESIDUE_EXACT;
    U256 t256 = x;
    while (!u256HiZero(t256) && pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot256Residue qr = div_256_pow10_q256res_barrett(t256, pow10Step);
        U256 q256 = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
        t256 = q256;
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    demand("", u256HiZero(t256));
    U128 t128 = {.dw0 = t256.dw0, .dw1 = t256.dw1};
    while (pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot128Residue qr = div_128_pow10_q128res_barrett(t128, pow10Step);
        t128 = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    Quot128Residue r = {.quotDw0 = t128.dw0, .quotDw1 = t128.dw1, .residue = residue};
    return r;
}
