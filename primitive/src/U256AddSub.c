// SPDX-License-Identifier: MIT
#include "U256AddSub.h"

#include <stdbool.h>

#include "U128.h"
#include "Verify.h"

U256 add_256_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    unsigned __int128 lo;
    bool c = __builtin_add_overflow(u128_pack(xDw0, xDw1), u128_pack(yDw0, yDw1), &lo);
    return u256_from_halves(lo, (unsigned __int128)(c ? 1 : 0));
}

U256 add_256_256x64(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int64_t y) {
    unsigned __int128 lo;
    bool c1 = __builtin_add_overflow(u128_pack(xDw0, xDw1), (unsigned __int128)(uint64_t)y, &lo);
    unsigned __int128 hi;
    bool c2 = __builtin_add_overflow(u128_pack(xDw2, xDw3), (unsigned __int128)(c1 ? 1 : 0), &hi);
    if (c2) {
        impossible("add_256_256x64 overflow");
    }
    return u256_from_halves(lo, hi);
}

U256 add_256_256x128(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1) {
    unsigned __int128 lo;
    bool c1 = __builtin_add_overflow(u128_pack(xDw0, xDw1), u128_pack(yDw0, yDw1), &lo);
    unsigned __int128 hi;
    bool c2 = __builtin_add_overflow(u128_pack(xDw2, xDw3), (unsigned __int128)(c1 ? 1 : 0), &hi);
    if (c2) {
        impossible("add_256_256x128 overflow");
    }
    return u256_from_halves(lo, hi);
}

U256 add_256_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
    unsigned __int128 lo;
    bool c1 = __builtin_add_overflow(u128_pack(xDw0, xDw1), u128_pack(yDw0, yDw1), &lo);
    unsigned __int128 hiTmp;
    bool c2 = __builtin_add_overflow(u128_pack(xDw2, xDw3), u128_pack(yDw2, yDw3), &hiTmp);
    unsigned __int128 hi;
    bool c3 = __builtin_add_overflow(hiTmp, (unsigned __int128)(c1 ? 1 : 0), &hi);
    if (c2 || c3) {
        impossible("add_256_256x256 overflow");
    }
    return u256_from_halves(lo, hi);
}

U256 sub_256_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
    unsigned __int128 lo;
    bool b1 = __builtin_sub_overflow(u128_pack(xDw0, xDw1), u128_pack(yDw0, yDw1), &lo);
    unsigned __int128 hiTmp;
    bool b2 = __builtin_sub_overflow(u128_pack(xDw2, xDw3), u128_pack(yDw2, yDw3), &hiTmp);
    unsigned __int128 hi;
    bool b3 = __builtin_sub_overflow(hiTmp, (unsigned __int128)(b1 ? 1 : 0), &hi);
    if (b2 || b3) {
        impossible("sub_256_256x256 underflow");
    }
    return u256_from_halves(lo, hi);
}

// Shared body (Section 3.4). diff = x - y (mod 2^256), swap = borrow-out;
// then (diff ^ mask) + (mask & 1) negates the diff when swap (D2).
static Diff256Swap subAbs(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                          int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
    unsigned __int128 lo;
    bool b1 = __builtin_sub_overflow(u128_pack(xDw0, xDw1), u128_pack(yDw0, yDw1), &lo);
    unsigned __int128 hiTmp;
    bool b2 = __builtin_sub_overflow(u128_pack(xDw2, xDw3), u128_pack(yDw2, yDw3), &hiTmp);
    unsigned __int128 hi;
    bool b3 = __builtin_sub_overflow(hiTmp, (unsigned __int128)(b1 ? 1 : 0), &hi);

    bool swap = b2 || b3;
    unsigned __int128 mask = swap ? ~(unsigned __int128)0 : 0;
    unsigned __int128 newLo;
    bool c = __builtin_add_overflow(lo ^ mask, mask & 1, &newLo);
    unsigned __int128 newHi = (hi ^ mask) + (unsigned __int128)(c ? 1 : 0);

    U256 u = u256_from_halves(newLo, newHi);
    Diff256Swap d = {
        .diffDw0 = u.dw0, .diffDw1 = u.dw1, .diffDw2 = u.dw2, .diffDw3 = u.dw3, .swap = swap};
    return d;
}

Diff256Swap subAbs_d256swap_256x128(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                    int64_t yDw0, int64_t yDw1) {
    return subAbs(xDw0, xDw1, xDw2, xDw3, yDw0, yDw1, 0, 0);
}

Diff256Swap subAbs_d256swap_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                    int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
    return subAbs(xDw0, xDw1, xDw2, xDw3, yDw0, yDw1, yDw2, yDw3);
}
