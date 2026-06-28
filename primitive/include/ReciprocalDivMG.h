// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_RECIPROCALDIVMG_H
#define DECIMAL128C_PRIMITIVE_RECIPROCALDIVMG_H

#include <stdint.h>

#include "Quot64Rem128.h"
#include "Quot64Rem64.h"

// Möller & Granlund 2011 ("Improved division by invariant integers") reciprocal
// division primitives (tier-1, header-only static inline like barrettStep). Each
// division STEP estimates a quotient word by multiplying the numerator by a
// precomputed reciprocal v, then applies <=2 compare-subtract corrections — no
// hardware divide in the step. One 128/64 divide remains in the reciprocal build
// (vReciprocal_*); a table+Newton build would remove even that (work order §9).
//
// Algorithm numbering (M&G): Alg. 3 = single-word reciprocal; Alg. 4 = DIV2BY1
// (2-word / 1-word); Alg. 5 = DIV3BY2 (3-word / 2-word). GMP symbols invert_limb,
// invert_pi1, udiv_qrnnd_preinv, udiv_qr_3by2. Native unsigned __int128 carries
// the 128-bit intermediates exactly.

// --- Single-word reciprocal (M&G Alg. 3, GMP invert_limb) ---

// Reciprocal v of a normalized 1-word divisor d (top bit set):
// v = floor((2^128 - 1) / d) - 2^64. The value DIV2BY1 (Alg. 4) consumes.
static inline int64_t vReciprocal_64_64_mg(int64_t d) {
    uint64_t ud = (uint64_t)d;
    uint64_t x = -ud - 1;
    return (int64_t)(uint64_t)((((unsigned __int128)x << 64) | (uint64_t)-1) / ud);
}

// --- Two-word reciprocal (extends Alg. 3; GMP invert_pi1) ---

// Reciprocal v of the normalized 2-word divisor (d1:d0) (d1's top bit set):
// extends the Alg. 3 reciprocal of d1 to the two-word divisor. The value
// DIV3BY2 (Alg. 5) consumes. One 128/64 divide.
static inline int64_t vReciprocal_64_128_mg(int64_t d1in, int64_t d0in) {
    uint64_t d1 = (uint64_t)d1in, d0 = (uint64_t)d0in;
    uint64_t x = -d1 - 1;
    uint64_t v = (uint64_t)((((unsigned __int128)x << 64) | (uint64_t)-1) / d1);
    uint64_t p = d1 * v + d0;
    if (p < d0) {
        v -= 1;
        if (p >= d1) { v -= 1; p -= d1; }
        p -= d1;
    }
    unsigned __int128 t = (unsigned __int128)d0 * v;
    uint64_t t1 = (uint64_t)(t >> 64), t0 = (uint64_t)t;
    p += t1;
    if (p < t1) {
        v -= 1;
        if ((p >= d1) && ((p > d1) || (t0 >= d0))) { v -= 1; }
    }
    return (int64_t)v;
}

// --- 2-by-1 word division (M&G Alg. 4, GMP udiv_qrnnd_preinv) ---

// Divide the 2-word numerator (u1:u0) by the normalized 1-word divisor d
// (top bit set) using the precomputed reciprocal v. Requires u1 < d. Returns
// the 64-bit quotient and the < d remainder. No hardware divide.
static inline Quot64Rem64 divRem_q64r64_128x64x64_v_mg(int64_t u1in, int64_t u0in,
                                                       int64_t din, int64_t vin) {
    uint64_t u1 = (uint64_t)u1in, u0 = (uint64_t)u0in, d = (uint64_t)din, v = (uint64_t)vin;
    unsigned __int128 prod = (unsigned __int128)u1 * v;
    uint64_t pHi = (uint64_t)(prod >> 64), pLo = (uint64_t)prod;
    unsigned __int128 qfull = (((unsigned __int128)pHi << 64) | pLo)
                            + (((unsigned __int128)u1 << 64) | u0);
    uint64_t q = (uint64_t)(qfull >> 64);
    uint64_t q0 = (uint64_t)qfull;
    q += 1;
    uint64_t r = u0 - q * d;
    if (r > q0) { q -= 1; r += d; }   // estimate one too large
    if (r >= d) { q += 1; r -= d; }   // still one short (rare)
    Quot64Rem64 result = {.quotDw0 = (int64_t)q, .remDw0 = (int64_t)r};
    return result;
}

// --- 3-by-2 word division (M&G Alg. 5, GMP udiv_qr_3by2) ---

// Divide the 3-word numerator (n2:n1:n0) by the normalized 2-word divisor
// (d1:d0) using the precomputed reciprocal v. Requires (n2:n1) < (d1:d0).
// Returns the 64-bit quotient and the < d 128-bit remainder. No hardware divide.
static inline Quot64Rem128 divRem_q64r128_192x128x64_v_mg(int64_t n2in, int64_t n1in,
                                                          int64_t n0in, int64_t d1in,
                                                          int64_t d0in, int64_t vin) {
    uint64_t n2 = (uint64_t)n2in, n1 = (uint64_t)n1in, n0 = (uint64_t)n0in;
    uint64_t d1 = (uint64_t)d1in, d0 = (uint64_t)d0in, v = (uint64_t)vin;
    unsigned __int128 d = ((unsigned __int128)d1 << 64) | d0;

    // (q : q0) = n2*v + (n2 : n1)
    unsigned __int128 prod = (unsigned __int128)n2 * v;
    uint64_t pHi = (uint64_t)(prod >> 64), pLo = (uint64_t)prod;
    unsigned __int128 qfull = (((unsigned __int128)pHi << 64) | pLo)
                            + (((unsigned __int128)n2 << 64) | n1);
    uint64_t q = (uint64_t)(qfull >> 64);
    uint64_t q0 = (uint64_t)qfull;

    // rem = (n1 : n0) - (q+1)*d  (low 128 bits exact; true rem < d)
    unsigned __int128 n10 = ((unsigned __int128)n1 << 64) | n0;
    unsigned __int128 rem = n10 - ((unsigned __int128)q * d) - d;
    q += 1;

    if ((uint64_t)(rem >> 64) >= q0) { q -= 1; rem += d; }  // estimate one too large
    if (rem >= d) { q += 1; rem -= d; }                     // still one short (rare)
    Quot64Rem128 result = {.quotDw0 = (int64_t)q,
                           .remDw0 = (int64_t)(uint64_t)rem,
                           .remDw1 = (int64_t)(uint64_t)(rem >> 64)};
    return result;
}

#endif
