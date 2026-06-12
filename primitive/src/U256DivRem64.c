// SPDX-License-Identifier: MIT
#include "U256DivRem64.h"

#include "Verify.h"

// 256/64 -> 256-bit quotient, 64-bit remainder. Each step divides a 128-bit
// (carry:limb) pair by y via the native unsigned __int128 divide; the carry
// stays below y, so every quotient limb fits 64 bits.
Quot256Rem64 divRem_q256r64_256x64(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                   int64_t y0) {
    uint64_t y = (uint64_t)y0;
    if (y == 0) {
        impossible("division by zero");
    }
    if (y == 1) {
        Quot256Rem64 id = {.quotDw0 = xDw0, .quotDw1 = xDw1, .quotDw2 = xDw2, .quotDw3 = xDw3,
                           .remDw0 = 0};
        return id;
    }

    uint64_t q3 = (uint64_t)xDw3 / y;
    uint64_t r = (uint64_t)xDw3 % y;
    unsigned __int128 acc;
    acc = ((unsigned __int128)r << 64) | (uint64_t)xDw2;
    uint64_t q2 = (uint64_t)(acc / y);
    r = (uint64_t)(acc % y);
    acc = ((unsigned __int128)r << 64) | (uint64_t)xDw1;
    uint64_t q1 = (uint64_t)(acc / y);
    r = (uint64_t)(acc % y);
    acc = ((unsigned __int128)r << 64) | (uint64_t)xDw0;
    uint64_t q0 = (uint64_t)(acc / y);
    r = (uint64_t)(acc % y);

    Quot256Rem64 result = {.quotDw0 = (int64_t)q0, .quotDw1 = (int64_t)q1, .quotDw2 = (int64_t)q2,
                           .quotDw3 = (int64_t)q3, .remDw0 = (int64_t)r};
    return result;
}
