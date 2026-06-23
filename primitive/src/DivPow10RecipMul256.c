// SPDX-License-Identifier: MIT
#include "DivPow10RecipMul256.h"

#include <stdbool.h>

#include "DivPow10RecipMul256Tables.h"  // RMP10_256_MLO/MHI/S256
#include "Residue.h"                    // Residue, RESIDUE_*
#include "U128.h"                       // u128_pack / u128_unpack, U128
#include "Verify.h"                     // impossible

// The 256-bit-dividend recipmul divPow10 kernel (PrimitiveLayer.md D47),
// transliterated from the swift reference one tier up from D45: strip k-1 low
// bits of the dividend (the 2^(k-1) factor of 10^k), multiply by the 5^k
// reciprocal M (<= 256 bits, two 128-bit limbs mHi:mLo) into a 512-bit product,
// shift right by S, classify the residue. M = ceil(2^S / 5^k), S = s256 + 256;
// stripping one bit short of 2^k keeps the half-ulp bit as the product LSB.

#define MASK64 0xFFFFFFFFFFFFFFFFULL

// 256x256 -> 512 product as eight 64-bit limbs (r[0] least significant).
// Comba with a (accLo:__int128, accHi:uint64) accumulator so each column's
// up-to-four 64x64 products never lose carry. Mirrors the swift mul512_256x256.
static inline void mul512_256x256(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t m0,
                                  uint64_t m1, uint64_t m2, uint64_t m3, uint64_t r[8]) {
    unsigned __int128 accLo = 0;
    uint64_t accHi = 0;

#define MAC(a, b)                                            \
    do {                                                     \
        unsigned __int128 prod = (unsigned __int128)(a) * (uint64_t)(b); \
        unsigned __int128 s = accLo + prod;                  \
        if (s < accLo) {                                     \
            accHi++;                                         \
        }                                                    \
        accLo = s;                                           \
    } while (0)
#define EMIT(idx)                                                          \
    do {                                                                   \
        r[idx] = (uint64_t)accLo;                                          \
        accLo = (accLo >> 64) | ((unsigned __int128)accHi << 64);         \
        accHi = 0;                                                         \
    } while (0)

    MAC(a0, m0);                                       EMIT(0);
    MAC(a1, m0); MAC(a0, m1);                           EMIT(1);
    MAC(a2, m0); MAC(a1, m1); MAC(a0, m2);              EMIT(2);
    MAC(a3, m0); MAC(a2, m1); MAC(a1, m2); MAC(a0, m3); EMIT(3);
    MAC(a3, m1); MAC(a2, m2); MAC(a1, m3);              EMIT(4);
    MAC(a3, m2); MAC(a2, m3);                           EMIT(5);
    MAC(a3, m3);                                        EMIT(6);
    r[7] = (uint64_t)accLo;

#undef MAC
#undef EMIT
}

Quot128Residue divPow10_q128res_256_recipmul(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                             int pow10) {
    if (pow10 > 0 && pow10 <= 77) {
        int k = pow10;
        unsigned __int128 mLo = RMP10_256_MLO[k];
        unsigned __int128 mHi = RMP10_256_MHI[k];
        int s256 = RMP10_256_S256[k];  // = S - 256, in 0..127

        unsigned __int128 xLo = u128_pack(xDw0, xDw1);
        unsigned __int128 xHi = u128_pack(xDw2, xDw3);

        // Strip k-1 low bits (the 2^(k-1) factor of 10^k); track as sticky.
        // k-1 in 0..76 (< 128), so this is a single cross-limb funnel shift.
        int sh = k - 1;
        unsigned __int128 aLo, aHi;
        bool stickyAlfa;
        if (sh == 0) {
            aLo = xLo;
            aHi = xHi;
            stickyAlfa = false;
        } else {
            aLo = (xLo >> sh) | (xHi << (128 - sh));
            aHi = xHi >> sh;
            stickyAlfa = (xLo & (((unsigned __int128)1 << sh) - 1)) != 0;
        }

        // P = A * M  (512-bit), A = aHi:aLo, M = mHi:mLo.
        uint64_t r[8];
        mul512_256x256((uint64_t)aLo, (uint64_t)(aLo >> 64), (uint64_t)aHi, (uint64_t)(aHi >> 64),
                       (uint64_t)mLo, (uint64_t)(mLo >> 64), (uint64_t)mHi, (uint64_t)(mHi >> 64), r);
        unsigned __int128 pLoLo = (unsigned __int128)r[0] | ((unsigned __int128)r[1] << 64);
        unsigned __int128 pLoHi = (unsigned __int128)r[2] | ((unsigned __int128)r[3] << 64);
        unsigned __int128 pHiLo = (unsigned __int128)r[4] | ((unsigned __int128)r[5] << 64);
        unsigned __int128 pHiHi = (unsigned __int128)r[6] | ((unsigned __int128)r[7] << 64);

        // quotPlusRound = P >> S = pHi >> s256  (= 2q + roundBit, < 2^129).
        unsigned __int128 qprLo, qprHi;
        if (s256 == 0) {
            qprLo = pHiLo;
            qprHi = pHiHi;
        } else {
            qprLo = (pHiLo >> s256) | (pHiHi << (128 - s256));
            qprHi = pHiHi >> s256;
        }
        // q = quotPlusRound >> 1; q fits 128 bits (the q128res contract).
        unsigned __int128 q = (qprLo >> 1) | (qprHi << 127);
        bool roundBit = (qprLo & 1) != 0;

        // stickyBeta = (P mod 2^S) >= M, without a 512-bit compare:
        //   low s256 bits of pHi nonzero  ->  fraction >= 2^256 > M
        //   else compare the low 256 bits (pLo) against M (= mHi:mLo).
        bool highFrac = (s256 != 0) && ((pHiLo & (((unsigned __int128)1 << s256) - 1)) != 0);
        bool pLoGeM = (pLoHi > mHi) || (pLoHi == mHi && pLoLo >= mLo);
        bool sticky = stickyAlfa || highFrac || pLoGeM;

        Residue residue;
        if (roundBit && sticky) {
            residue = RESIDUE_GT_HALF;
        } else if (roundBit) {
            residue = RESIDUE_HALF;
        } else if (sticky) {
            residue = RESIDUE_LT_HALF;
        } else {
            residue = RESIDUE_EXACT;
        }

        U128 qu = u128_unpack(q);
        Quot128Residue result = {.quotDw0 = qu.dw0, .quotDw1 = qu.dw1, .residue = residue};
        return result;
    }
    impossible("divPow10_q128res_256_recipmul: pow10 out of range");
}
