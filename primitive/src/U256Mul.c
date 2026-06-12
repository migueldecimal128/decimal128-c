// SPDX-License-Identifier: MIT
#include "U256Mul.h"

#include <stdbool.h>
#include <stdint.h>

#include "U128.h"
#include "Verify.h"

// Full-width 128x128 -> 256, by carry columns. Each column sum holds at most
// three 64-bit values plus a tiny carry, so it fits in unsigned __int128.
U256 mul_256_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    uint64_t a0 = (uint64_t)xDw0, a1 = (uint64_t)xDw1;
    uint64_t b0 = (uint64_t)yDw0, b1 = (uint64_t)yDw1;
    unsigned __int128 p00 = (unsigned __int128)a0 * b0;
    unsigned __int128 p01 = (unsigned __int128)a0 * b1;
    unsigned __int128 p10 = (unsigned __int128)a1 * b0;
    unsigned __int128 p11 = (unsigned __int128)a1 * b1;

    uint64_t r0 = (uint64_t)p00;
    unsigned __int128 c1 = (p00 >> 64) + (uint64_t)p01 + (uint64_t)p10;
    uint64_t r1 = (uint64_t)c1;
    unsigned __int128 c2 = (c1 >> 64) + (p01 >> 64) + (p10 >> 64) + (uint64_t)p11;
    uint64_t r2 = (uint64_t)c2;
    unsigned __int128 c3 = (c2 >> 64) + (p11 >> 64);
    uint64_t r3 = (uint64_t)c3;

    U256 r = {(int64_t)r0, (int64_t)r1, (int64_t)r2, (int64_t)r3};
    return r;
}

U256 mul_256_256x64(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int64_t y) {
    uint64_t a0 = (uint64_t)xDw0, a1 = (uint64_t)xDw1, a2 = (uint64_t)xDw2, a3 = (uint64_t)xDw3;
    uint64_t b = (uint64_t)y;
    unsigned __int128 c = (unsigned __int128)a0 * b;
    uint64_t r0 = (uint64_t)c;
    c = (c >> 64) + (unsigned __int128)a1 * b;
    uint64_t r1 = (uint64_t)c;
    c = (c >> 64) + (unsigned __int128)a2 * b;
    uint64_t r2 = (uint64_t)c;
    c = (c >> 64) + (unsigned __int128)a3 * b;
    uint64_t r3 = (uint64_t)c;
    if ((uint64_t)(c >> 64) != 0) {
        impossible("mul_256_256x64 overflow");
    }
    U256 r = {(int64_t)r0, (int64_t)r1, (int64_t)r2, (int64_t)r3};
    return r;
}

// lo = (x0,x1)*y, hi = (x2,x3)*y; result = lo + (hi << 128). The bits of hi
// above 128 (and any carry past 256) are overflow.
U256 mul_256_256x128(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1) {
    U256 lo = mul_256_128x128(xDw0, xDw1, yDw0, yDw1);
    U256 hi = mul_256_128x128(xDw2, xDw3, yDw0, yDw1);
    if (((uint64_t)hi.dw2 | (uint64_t)hi.dw3) != 0) {
        impossible("mul_256_256x128 overflow");
    }
    unsigned __int128 sum;
    bool c = __builtin_add_overflow(u128_pack(lo.dw2, lo.dw3), u128_pack(hi.dw0, hi.dw1), &sum);
    if (c) {
        impossible("mul_256_256x128 overflow");
    }
    U256 r = {lo.dw0, lo.dw1, (int64_t)(uint64_t)sum, (int64_t)(uint64_t)(sum >> 64)};
    return r;
}

// acc[0]=lo, acc[1]=hi (128-bit running column), acc[2]=overflow flag.
static void addProduct(uint64_t acc[3], uint64_t a, uint64_t b) {
    unsigned __int128 p = (unsigned __int128)a * b;
    unsigned __int128 lo = (unsigned __int128)acc[0] + (uint64_t)p;
    unsigned __int128 hi = (unsigned __int128)acc[1] + (uint64_t)(p >> 64) + (uint64_t)(lo >> 64);
    acc[0] = (uint64_t)lo;
    acc[1] = (uint64_t)hi;
    acc[2] |= (uint64_t)(hi >> 64);
}

static void shift64(uint64_t acc[3]) {
    acc[0] = acc[1];
    acc[1] = 0;
}

// Column accumulator; overflow trap is conservative (matches Swift/Java) -- its
// consumer mulPow10_256_256 stays inside the supported envelope.
U256 mul_256_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
    uint64_t a0 = (uint64_t)xDw0, a1 = (uint64_t)xDw1, a2 = (uint64_t)xDw2, a3 = (uint64_t)xDw3;
    uint64_t b0 = (uint64_t)yDw0, b1 = (uint64_t)yDw1, b2 = (uint64_t)yDw2, b3 = (uint64_t)yDw3;
    uint64_t acc[3] = {0, 0, 0};

    unsigned __int128 p = (unsigned __int128)a0 * b0;
    acc[0] = (uint64_t)p;
    acc[1] = (uint64_t)(p >> 64);
    uint64_t r0 = acc[0];
    shift64(acc);

    addProduct(acc, a1, b0);
    addProduct(acc, a0, b1);
    uint64_t r1 = acc[0];
    shift64(acc);

    addProduct(acc, a2, b0);
    addProduct(acc, a1, b1);
    addProduct(acc, a0, b2);
    uint64_t r2 = acc[0];
    shift64(acc);

    addProduct(acc, a3, b0);
    addProduct(acc, a2, b1);
    addProduct(acc, a1, b2);
    addProduct(acc, a0, b3);
    uint64_t r3 = acc[0];
    shift64(acc);

    addProduct(acc, a3, b1);
    addProduct(acc, a2, b2);
    addProduct(acc, a1, b3);
    addProduct(acc, a3, b2);
    addProduct(acc, a2, b3);
    addProduct(acc, a3, b3);

    if (acc[2] != 0 || acc[0] != 0 || acc[1] != 0) {
        impossible("mul_256_256x256 overflow");
    }
    U256 r = {(int64_t)r0, (int64_t)r1, (int64_t)r2, (int64_t)r3};
    return r;
}

U256 mul_256_128x64(int64_t xDw0, int64_t xDw1, int64_t y) {
    uint64_t a0 = (uint64_t)xDw0, a1 = (uint64_t)xDw1, b = (uint64_t)y;
    unsigned __int128 c = (unsigned __int128)a0 * b;
    uint64_t r0 = (uint64_t)c;
    c = (c >> 64) + (unsigned __int128)a1 * b;
    uint64_t r1 = (uint64_t)c;
    uint64_t r2 = (uint64_t)(c >> 64);
    U256 r = {(int64_t)r0, (int64_t)r1, (int64_t)r2, 0};
    return r;
}
