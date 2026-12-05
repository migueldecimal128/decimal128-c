// SPDX-License-Identifier: MIT
#include "D128Print.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_128, digitLen_int_32
#include "Compiler.h"           // PRIM_NOINLINE
#include "D128Constants.h"      // ascii_*
#include "IntegerParsePrint.h"  // u128ToASCII, u64ToASCII, uIntToASCII, renderTailDigitsBeforeIndex
#include "Tier0.h"              // umulHi_64_64x64
#include "U128Arith.h"          // isZero_bool_128, cmp_int_128x128
#include "Verify.h"

#include <string.h> // memcpy (lane store)

static int d128ToString(D128 x, int formatStyle, char *out);
static int toNonFiniteString(D128 x, uint8_t *ascii);
static int toFiniteString(bool sign, int qExp, U128 u128, int formatStyle, uint8_t *ascii);
static int toIntegerString(bool sign, U128 u128, uint8_t *ascii);
static int toDecimalPointString(bool sign, int qExp, U128 u128, int digitLen, uint8_t *ascii);
static int toExponentialString(bool sign, int eExp, U128 u128, int digitLen,
                               uint8_t *ascii);
static int toEngineeringString(bool sign, int eExp, U128 u128, int digitLen,
                               uint8_t *ascii);
static int toCoefficientQExpString(bool sign, int qExp, U128 u128, int digitLen, uint8_t *ascii);

static int imax(int a, int b) { return (a > b) ? a : b; }
static int imin(int a, int b) { return (a < b) ? a : b; }

static const char *const SPECIAL_VALUE_STRINGS[6] = {
    "Infinity", "-Infinity", "NaN", "-NaN", "sNaN", "-sNaN",
};

static const char *const SMALL_INTEGER_STRINGS[32] = {
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
    "-0", "-1", "-2", "-3", "-4", "-5", "-6", "-7", "-8", "-9", "-10", "-11", "-12", "-13", "-14", "-15",
};

#define MIN_PLAIN_EXPONENT (-6)
#define SMALL_INTEGER_MAXX_POW2 4
#define SMALL_INTEGER_MAXX (INT64_C(1) << SMALL_INTEGER_MAXX_POW2)
#define SMALL_INTEGER_BCE ((1 << (SMALL_INTEGER_MAXX_POW2 + 1)) - 1)


// Copy a NUL-terminated literal into ascii; returns its length.
static int copyLiteral(uint8_t *ascii, const char *s) {
    int n = 0;
    while (s[n] != '\0') {
        ascii[n] = (uint8_t)s[n];
        n += 1;
    }
    return n;
}

// ---- 64-bit coefficient fast path ----
//
// Plain output (an integer, or digits with a decimal point and no exponent) of a finite
// value whose coefficient fits in 64 bits (at most 20 digits) is written straight into
// `out` with 8-byte word stores. The coefficient becomes up to three 8-digit lanes held
// in registers: l0 (top, at most 4 digits), l1, l2 (low 8 digits), read as a
// 24-character, zero-padded digit string. A lane is one 64-bit word whose bytes are
// ASCII digits, first digit in the low byte. Any 8-character window of the digit
// string is a funnel shift across two lanes, so nothing is read back from memory. Each
// store may write up to 7 bytes past the characters it owns; the next store or the NUL
// overwrites them. The furthest byte written is out[31], inside the 64-byte `out`
// contract. Everything else goes to d128ToString.

#define LANE_DIGIT_ZEROS UINT64_C(0x3030303030303030)
#define LANE_ZERO_POINT_ZEROS UINT64_C(0x3030303030302E30) // "0.000000"
#define M_U64_DIV_1E4_LANE UINT64_C(0x346DC5D63886594B)
#define M_U64_DIV_1E8_LANE UINT64_C(0xABCC77118461CEFD)
#define LANE_1E8 UINT64_C(100000000)

// Writes the 8 bytes of `lane` to p[0..7], low byte first, on any host byte order.
static inline void storeLane(char *p, uint64_t lane) {
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    lane = __builtin_bswap64(lane);
#endif
    memcpy(p, &lane, 8);
}

// v < 1e8 -> its 8 decimal digits as one lane. Splits by 1e4 (multiply-high), then
// divides every packed group by 100 and by 10 at once (multiply-shift-mask).
static inline uint64_t render8Lane(uint64_t v) {
    uint64_t hi = (uint64_t)umulHi_64_64x64((int64_t)v, (int64_t)M_U64_DIV_1E4_LANE) >> 11;
    uint64_t x = hi | ((v - hi * 10000) << 32);
    uint64_t y = ((x * 10486) >> 20) & UINT64_C(0x0000007F0000007F);
    x = y | ((x - y * 100) << 16);
    uint64_t z = ((x * 103) >> 10) & UINT64_C(0x000F000F000F000F);
    return (z | ((x - z * 10) << 8)) | LANE_DIGIT_ZEROS;
}

typedef struct {
    uint64_t l0;
    uint64_t l1;
    uint64_t l2;
} Lanes64;

// Builds only the lanes `u` needs: one below 1e8, two below 1e16, else three.
static inline Lanes64 u64ToLanes(uint64_t u) {
    Lanes64 r = { 0, 0, 0 };
    if (u < LANE_1E8) {
        r.l2 = render8Lane(u);
    } else if (u < LANE_1E8 * LANE_1E8) {
        uint64_t q1 = (uint64_t)umulHi_64_64x64((int64_t)u, (int64_t)M_U64_DIV_1E8_LANE) >> 26;
        r.l2 = render8Lane(u - q1 * LANE_1E8);
        r.l1 = render8Lane(q1);
    } else {
        uint64_t q1 = (uint64_t)umulHi_64_64x64((int64_t)u, (int64_t)M_U64_DIV_1E8_LANE) >> 26;
        r.l2 = render8Lane(u - q1 * LANE_1E8);
        uint64_t q2 = (uint64_t)umulHi_64_64x64((int64_t)q1, (int64_t)M_U64_DIV_1E8_LANE) >> 26;
        r.l1 = render8Lane(q1 - q2 * LANE_1E8);
        r.l0 = render8Lane(q2);
    }
    return r;
}

// The 8 characters starting at position p (0..23) of the 24-character digit string.
static inline uint64_t laneWindow(Lanes64 lanes, int p) {
    int k = p >> 3;
    int r = (p & 7) << 3;
    uint64_t a = (k == 0) ? lanes.l0 : ((k == 1) ? lanes.l1 : lanes.l2);
    uint64_t b = (k == 0) ? lanes.l1 : ((k == 1) ? lanes.l2 : 0);
    return (a >> r) | ((b << (56 - r)) << 8);
}

// Integer output of coefficient u (sign length s): writes out and the NUL, returns the length.
static int toIntegerString64(int s, uint64_t u, char *out) {
    int n = digitLen_int_128((int64_t)u, 0);
    if (n == 0) {
        n = 1;
    }
    Lanes64 lanes = u64ToLanes(u);
    int p = 24 - n;
    int j = 0;
    while (j < n) {
        storeLane(out + s + j, laneWindow(lanes, p + j));
        j += 8;
    }
    out[s + n] = '\0';
    return s + n;
}

// Decimal-point output of an n-digit coefficient u with f digits after the point
// (f - n <= 5; f <= 6 when n is 0): writes out and the NUL, returns the length.
static int toDecimalPointString64(int s, uint64_t u, int n, int f, char *out) {
    Lanes64 lanes = u64ToLanes(u);
    int p = 24 - n;
    if (n > f) {
        int ip = n - f;
        int j = 0;
        while (j < ip) {
            storeLane(out + s + j, laneWindow(lanes, p + j));
            j += 8;
        }
        out[s + ip] = (char)ascii_dot;
        int at = s + ip + 1;
        j = 0;
        while (j < f) {
            storeLane(out + at + j, laneWindow(lanes, p + ip + j));
            j += 8;
        }
        out[s + n + 1] = '\0';
        return s + n + 1;
    }
    // "0." then f - n zeros, then the n digits: one prefix word, digits stored over its tail.
    storeLane(out + s, LANE_ZERO_POINT_ZEROS);
    int at = s + 2 + (f - n);
    int j = 0;
    while (j < n) {
        storeLane(out + at + j, laneWindow(lanes, p + j));
        j += 8;
    }
    out[s + 2 + f] = '\0';
    return s + 2 + f;
}

int d128_format(D128 x, int formatStyle, char *out) {
    if ((formatStyle == FORMAT_AUTO || formatStyle == FORMAT_ENGINEERING) && d128_isFIN(x)) {
        U128 c = d128_u128(x);
        if (c.dw1 == 0) {
            int s = (d128_signFlag(x)) ? 1 : 0;
            out[0] = (char)ascii_minus;
            int qExp = d128_qExp(x);
            if (qExp == 0) {
                return toIntegerString64(s, (uint64_t)c.dw0, out);
            }
            int n = digitLen_int_128(c.dw0, 0);
            int eExp = qExp + ((n == 0) ? 0 : n - 1);
            if (qExp < 0 && eExp >= MIN_PLAIN_EXPONENT) {
                return toDecimalPointString64(s, (uint64_t)c.dw0, n, -qExp, out);
            }
        }
    }
    return d128ToString(x, formatStyle, out);
}

static PRIM_NOINLINE int d128ToString(D128 x, int formatStyle, char *out) {
    uint8_t ascii[64];
    // A minus sign is always written at index 0; routines overwrite it for
    // non-negative values.
    ascii[0] = ascii_minus;
    int len;
    if (d128_isFIN(x)) {
        len = toFiniteString(d128_signFlag(x), d128_qExp(x), d128_u128(x), formatStyle, ascii);
    } else {
        len = toNonFiniteString(x, ascii);
    }
    int i = 0;
    while (i < len) {
        out[i] = (char)ascii[i];
        i += 1;
    }
    out[len] = '\0';
    return len;
}

static int toNonFiniteString(D128 x, uint8_t *ascii) {
    int signBit = d128_signBit(x);
    if (d128_isINF(x)) {
        return copyLiteral(ascii, SPECIAL_VALUE_STRINGS[signBit]);
    }
    int snanBit = (d128_isNotSNAN(x)) ? 0 : 1;
    int nanIndex = 2 + (snanBit << 1);
    const char *nanStr = SPECIAL_VALUE_STRINGS[nanIndex + signBit];
    U128 nanPayload = d128_nanPayload(x);
    if (isZero_bool_128(nanPayload.dw0, nanPayload.dw1)) {
        return copyLiteral(ascii, nanStr);
    }

    int nanPrefLen = snanBit == (1) ? 4 : 3;
    int prefLen = signBit + nanPrefLen;
    int digitLen = digitLen_int_128(nanPayload.dw0, nanPayload.dw1);
    int totalLen = prefLen + digitLen;

    if (signBit == 1) {
        ascii[0] = ascii_minus;
    }
    int i = signBit;
    if (snanBit == 1) {
        ascii[i] = ascii_s;
        i += 1;
    }
    ascii[i] = ascii_N; i += 1;
    ascii[i] = ascii_a; i += 1;
    ascii[i] = ascii_N; i += 1;

    u128ToASCII(digitLen, nanPayload, ascii, i);
    return totalLen;
}

static int toFiniteString(bool sign, int qExp, U128 u128, int formatStyle, uint8_t *ascii) {
    int digitLen = digitLen_int_128(u128.dw0, u128.dw1);
    int eExp = qExp + ((digitLen == 0) ? 0 : digitLen - 1);
    if (formatStyle == FORMAT_COEFFICIENT_QEXP) {
        return toCoefficientQExpString(sign, qExp, u128, digitLen, ascii);
    }
    if (formatStyle != FORMAT_EXPONENTIAL) {
        if (qExp == 0) {
            return toIntegerString(sign, u128, ascii);
        }
        if (qExp < 0 && eExp >= MIN_PLAIN_EXPONENT) {
            return toDecimalPointString(sign, qExp, u128, digitLen, ascii);
        }
        if (formatStyle == FORMAT_ENGINEERING) {
            return toEngineeringString(sign, eExp, u128, digitLen, ascii);
        }
    }
    return toExponentialString(sign, eExp, u128, digitLen, ascii);
}

static int toIntegerString(bool sign, U128 u128, uint8_t *ascii) {
    int64_t signBit = (sign) ? 1 : 0;
    if (cmp_int_128x128(u128.dw0, u128.dw1, SMALL_INTEGER_MAXX, 0) < 0) {
        int64_t raw = (int64_t)((uint64_t)signBit << SMALL_INTEGER_MAXX_POW2) + u128.dw0;
        int i = (int)(raw & (int64_t)SMALL_INTEGER_BCE);
        return copyLiteral(ascii, SMALL_INTEGER_STRINGS[i]);
    }
    int digitLen = digitLen_int_128(u128.dw0, u128.dw1);
    int signLen = (int)signBit;
    if (sign) {
        ascii[0] = ascii_minus;
    }
    u128ToASCII(digitLen, u128, ascii, signLen);
    return signLen + digitLen;
}

static int toDecimalPointString(bool sign, int qExp, U128 u128, int digitLen, uint8_t *ascii) {
    int digitsRightOfDecimal = -qExp;
    int leadingZeroCount = imax(1 + digitsRightOfDecimal - digitLen, 0);
    int signLen = (sign) ? 1 : 0;
    int decimalPointLen = 1;
    int totalLen = signLen + leadingZeroCount + decimalPointLen + digitLen;
    if (sign) {
        ascii[0] = ascii_minus;
    }
    
    if (leadingZeroCount > 0) {
        ascii[signLen] = ascii_0;
        ascii[signLen + 1] = ascii_dot;
        int idx = signLen + 2;
        while (idx < signLen + leadingZeroCount + 1) {
            ascii[idx] = ascii_0;
            idx += 1;
        }
        u128ToASCII(digitLen, u128, ascii, signLen + leadingZeroCount + 1);
        return totalLen;
    }
    
    u128ToASCII(digitLen, u128, ascii, signLen);
    int iDot = totalLen - digitsRightOfDecimal - 1;
    int i = totalLen - 1;
    while (i > iDot) {
        ascii[i] = ascii[i - 1];
        i -= 1;
    }
    ascii[iDot] = ascii_dot;
    return totalLen;
}

static int toExponentialString(bool sign, int eExp, U128 u128, int digitLen,
                               uint8_t *ascii) {
    int eExpMask = eExp >> 31;
    int eExpAbs = (eExp ^ eExpMask) - eExpMask;
    int signLen = (sign) ? 1 : 0;
    int decimalPointLen = (digitLen > 1) ? 1 : 0;
    int printedDigitLen = imax(digitLen, 1);
    int expELen = 1;
    int expSignLen = 1;
    uint8_t expSignByte = (eExp < 0) ? ascii_minus : ascii_plus;
    int expDigitLen = imax(digitLen_int_32(eExpAbs), 1);
    int totalLen = signLen + decimalPointLen + printedDigitLen + expELen + expSignLen + expDigitLen;
    if (sign) {
        ascii[0] = ascii_minus;
    }
    u128ToASCII(printedDigitLen, u128, ascii, signLen + decimalPointLen);
    if (decimalPointLen > 0) {
        ascii[signLen] = ascii[signLen + 1];
        ascii[signLen + 1] = ascii_dot;
    }
    int iE = signLen + decimalPointLen + printedDigitLen;
    ascii[iE] = ascii_E;
    ascii[iE + 1] = expSignByte;
    renderTailDigitsBeforeIndex(expDigitLen, (int64_t)eExpAbs, ascii, totalLen);
    return totalLen;
}

static int toEngineeringString(bool sign, int eExp, U128 u128, int digitLen,
                               uint8_t *ascii) {
    int signLen = (sign) ? 1 : 0;
    bool isZero = digitLen == 0;
    int zerExpAdjustment = 0;
    int fnzExpAdjustment = 0;
    if (isZero) {
        zerExpAdjustment = (3 - ((eExp % 3) + 3) % 3) % 3;
    } else {
        fnzExpAdjustment = ((eExp >= 0) ? eExp : ((eExp % 3) + 3)) % 3;
    }
    int adjustedExp = eExp + zerExpAdjustment - fnzExpAdjustment;
    int adjustedExpMask = adjustedExp >> 31;
    int adjustedExpAbs = (adjustedExp ^ adjustedExpMask) - adjustedExpMask;
    uint8_t expSign = (adjustedExp < 0) ? ascii_minus : ascii_plus;
    int expSignLen = 1;
    int expDigitLen = imax(digitLen_int_32(adjustedExpAbs), 1);
    int i;
    if (isZero) {
        i = signLen + 1 + ((zerExpAdjustment == 0) ? 0 : 1 + zerExpAdjustment);
    } else {
        int leftOfRadixPointCount = 1 + fnzExpAdjustment;
        int decimalPointLen = (digitLen > leftOfRadixPointCount) ? 1 : 0;
        int expAlignZeroCount = imin(imax(0, 1 + fnzExpAdjustment - digitLen), 2);
        i = signLen + decimalPointLen + digitLen + expAlignZeroCount;
    }

    int totalLen = i + ((adjustedExp == 0) ? 0 : 1 + expSignLen + expDigitLen);

    if (sign) {
        ascii[0] = ascii_minus;
    }
    if (isZero) {
        ascii[signLen] = ascii_0;
        if (zerExpAdjustment > 0) {
            ascii[signLen + 1] = ascii_dot;
            ascii[signLen + 2] = ascii_0;
            if (zerExpAdjustment > 1) {
                ascii[signLen + 3] = ascii_0;
            }
        }
    } else {
        int leftOfRadixPointCount = 1 + fnzExpAdjustment;
        int decimalPointLen = (digitLen > leftOfRadixPointCount) ? 1 : 0;
        int expAlignZeroCount = imin(imax(0, 1 + fnzExpAdjustment - digitLen), 2);

        u128ToASCII(digitLen, u128, ascii, signLen + decimalPointLen);

        if (expAlignZeroCount >= 1) {
            int startZeroIdx = signLen + decimalPointLen + digitLen;
            if (expAlignZeroCount > 1) {
                ascii[startZeroIdx] = ascii_0;
                ascii[startZeroIdx + 1] = ascii_0;
            } else {
                ascii[startZeroIdx] = ascii_0;
            }
        } else if (digitLen > leftOfRadixPointCount) {
            int j = 0;
            while (j < leftOfRadixPointCount) {
                ascii[signLen + j] = ascii[signLen + j + 1];
                j += 1;
            }
            ascii[signLen + leftOfRadixPointCount] = ascii_dot;
        }
    }

    if (adjustedExp != 0) {
        ascii[i] = ascii_E;
        ascii[i + 1] = expSign;
        uIntToASCII(expDigitLen, adjustedExpAbs, ascii, i + 1 + expSignLen);
    }
    return totalLen;
}

static int toCoefficientQExpString(bool sign, int qExp, U128 u128, int digitLen, uint8_t *ascii) {
    int signLen = (sign) ? 1 : 0;
    int qExpAbs = (qExp < 0) ? -qExp : qExp;
    int printedDigitLen = imax(digitLen, 1);
    int expELen = 1;
    int expSignLen = 1;
    uint8_t expSignByte = (qExp < 0) ? ascii_minus : ascii_plus;
    int expDigitLen = imax(digitLen_int_32(qExpAbs), 1);
    int totalLen = signLen + printedDigitLen + expELen + expSignLen + expDigitLen;
    if (sign) {
        ascii[0] = ascii_minus;
    }
    int i = signLen;
    u128ToASCII(printedDigitLen, u128, ascii, signLen);
    i += printedDigitLen;
    ascii[i] = ascii_E;
    i += 1;
    ascii[i] = expSignByte;
    i += expSignLen;
    u64ToASCII(expDigitLen, (int64_t)qExpAbs, ascii, i);
    i += expDigitLen;
    verify("", i == totalLen);
    return totalLen;
}
