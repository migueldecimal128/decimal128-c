// SPDX-License-Identifier: MIT
#include "CalcBitLenDigitLen.h"

#include "PrimitiveTables.h"
#include "U128.h" // u128_pack
#include "Verify.h" // verify (digitLen_int_32)

// Leading-zero count of an unsigned __int128; clz128(0) == 128.
static inline int clz128(unsigned __int128 v) {
    uint64_t hi = (uint64_t)(v >> 64);
    uint64_t lo = (uint64_t)v;
    if (hi != 0) {
        return __builtin_clzll((unsigned long long)hi);
    }
    if (lo != 0) {
        return 64 + __builtin_clzll((unsigned long long)lo);
    }
    return 128;
}

// 10^p as a 128-bit value from the flat (lo, hi) pair layout.
static inline unsigned __int128 pow10_128(int p) {
    int i = p << 1;
    return u128_pack(POW10[i], POW10[i | 1]);
}

int bitLen_int_128(int64_t xDw0, int64_t xDw1) {
    return 128 - clz128(u128_pack(xDw0, xDw1));
}

int digitLen_int_128_withBitLen(int64_t xDw0, int64_t xDw1, int bitLen) {
    int loDigitCount = (bitLen * 1233) >> 12;
    int hiDigitCount = loDigitCount + 1;
    if (u128_pack(xDw0, xDw1) < pow10_128(loDigitCount)) {
        return loDigitCount;
    }
    return hiDigitCount;
}

int digitLen_int_128(int64_t xDw0, int64_t xDw1) {
    return digitLen_int_128_withBitLen(xDw0, xDw1, bitLen_int_128(xDw0, xDw1));
}

int bitLen_int_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
    if ((xDw2 | xDw3) != 0) {
        return 256 - clz128(u128_pack(xDw2, xDw3));
    }
    return 128 - clz128(u128_pack(xDw0, xDw1));
}

int digitLen_int_256_withBitLen(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int bitLen) {
    if (bitLen <= 128) {
        return digitLen_int_128_withBitLen(xDw0, xDw1, bitLen);
    }

    // bitLen > 128: needs the U256 region lookup. 10^39 (quad index 0) has bitLen 130.
    int loDigitCount = (bitLen * 1233) >> 12;
    if (loDigitCount < 39) {
        loDigitCount = 39;
    }
    int b = loDigitCount - 39; // 0-based quad index
    // Unsigned 256-bit compare x < 10^loDigitCount over the two halves.
    unsigned __int128 xHi = u128_pack(xDw2, xDw3);
    unsigned __int128 pHi = u128_pack(pow10_256_dw2(b), pow10_256_dw3(b));
    int less;
    if (xHi != pHi) {
        less = xHi < pHi;
    } else {
        unsigned __int128 xLo = u128_pack(xDw0, xDw1);
        unsigned __int128 pLo = u128_pack(pow10_256_dw0(b), pow10_256_dw1(b));
        less = xLo < pLo;
    }
    return less ? loDigitCount : loDigitCount + 1;
}

int digitLen_int_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
    if ((xDw2 | xDw3) != 0) {
        return digitLen_int_256_withBitLen(xDw0, xDw1, xDw2, xDw3,
                                           bitLen_int_256(xDw0, xDw1, xDw2, xDw3));
    }
    return digitLen_int_128_withBitLen(xDw0, xDw1, bitLen_int_128(xDw0, xDw1));
}

// Bit length of a non-negative int; calcBitLenInt(0) == 0 (matches Swift's
// leadingZeroBitCount path). Platform-local helper (D6).
static inline int calcBitLenInt(int x) {
    verify("", x >= 0);
    if (x == 0) {
        return 0;
    }
    return 32 - __builtin_clz((unsigned int)x);
}

// Digit length of a 64-bit value given its bit length, via the shared
// (bitLen*1233)>>12 estimate plus one unsigned POW10 compare.
static inline int calcDigitLen64(int bitLen, uint64_t x) {
    int loDigitCount = (bitLen * 1233) >> 12;
    int hiDigitCount = loDigitCount + 1;
    if (x < (uint64_t)pow10_128_dw0(loDigitCount)) {
        return loDigitCount;
    }
    return hiDigitCount;
}

int digitLen_int_32(int x) {
    verify("", x >= 0);
    return calcDigitLen64(calcBitLenInt(x), (uint64_t)(uint32_t)x);
}
