// SPDX-License-Identifier: MIT
#include "DivPow10Barrett.h"

#include "BarrettStep.h"
#include "Quot64Rem64.h"
#include "PrimitiveTables.h" // POW5_64, BARRETT_POW5_MU
#include "Tier0.h"  // lo32_64, hi32_64
#include "U128Arith.h"   // shr_128_128
#include "Verify.h"

// Divides a 128-bit dividend by 5^pow5 over 32-bit chunks: three Barrett steps
// fold the high dword and the two 32-bit halves of the low dword, high to low.
Quot128Rem64 barrett_128_32_mu_q128r64(int64_t xDw0, int64_t xDw1, int64_t denom, int64_t mu) {
    uint64_t dwA = (uint64_t)lo32_64(xDw0); // low 32 of dw0
    uint64_t dwB = (uint64_t)hi32_64(xDw0); // high 32 of dw0
    uint64_t dwG = (uint64_t)xDw1;

    Quot64Rem64 qrG = divRem_q64r64_64x64x64_mu_barrettStep((int64_t)dwG, denom, mu);
    uint64_t qG = (uint64_t)qrG.quotDw0;
    uint64_t rG = (uint64_t)qrG.remDw0;
    Quot64Rem64 qrB = divRem_q64r64_64x64x64_mu_barrettStep((int64_t)((rG << 32) | dwB), denom, mu);
    uint64_t qB = (uint64_t)qrB.quotDw0;
    uint64_t rB = (uint64_t)qrB.remDw0;
    Quot64Rem64 qrA = divRem_q64r64_64x64x64_mu_barrettStep((int64_t)((rB << 32) | dwA), denom, mu);
    uint64_t qA = (uint64_t)qrA.quotDw0;
    uint64_t rA = (uint64_t)qrA.remDw0;

    uint64_t q1 = qG;
    uint64_t q0 = (qB << 32) | qA;
    Quot128Rem64 result = {.quotDw0 = (int64_t)q0, .quotDw1 = (int64_t)q1, .remDw0 = (int64_t)rA};
    return result;
}

// Computes x / 10^pow10 with the exact remainder. The 2^k factor is peeled off
// as a shift (its discarded low bits fold back into the final remainder); the
// 5^k factor goes through the Barrett kernel.
Quot128Rem64 divPow10_q128r64_128_barrett(int64_t xDw0, int64_t xDw1, int pow10) {
    uint64_t dw0 = (uint64_t)xDw0;
    verify("", pow10 >= 1);
    verify("", pow10 <= BARRETT_POW10_MAX);
    uint64_t loBits = dw0 & (((uint64_t)1 << pow10) - 1);
    U128 xShifted = shr_128_128(xDw0, xDw1, pow10);

    int64_t denom = POW5_64[pow10];
    int64_t mu = BARRETT_POW5_MU[pow10];
    Quot128Rem64 qr = barrett_128_32_mu_q128r64(xShifted.dw0, xShifted.dw1, denom, mu);

    uint64_t remainder5 = (uint64_t)qr.remDw0;
    uint64_t remainder10 = (remainder5 << pow10) + loBits;
    Quot128Rem64 result = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1,
                           .remDw0 = (int64_t)remainder10};
    return result;
}
