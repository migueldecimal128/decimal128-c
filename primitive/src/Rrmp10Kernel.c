// SPDX-License-Identifier: MIT
#include "Rrmp10Kernel.h"

#include "Residue.h"
#include "Rrmp10Tables.h" // RRMP10_PARAMS, RRMP10_LOOKUP_*
#include "Tier0.h"  // ushr_64_64
#include "Verify.h"

// MARK: - Descriptor unpacking
//
// Each record-starting entry in RRMP10_PARAMS is a packed descriptor:
//   bits  0..15 : mDwordLen  -- number of uint64 limbs in the multiplier
//   bits 16..31 : shift S
//   bits 40..47 : K = pow10
// (the qMin/qMax/maxProdDwordLen fields are consulted only by core).

static inline int unpackK(uint64_t d) { return (int)((d >> 40) & 0xFF); }
static inline int unpackS(uint64_t d) { return (int)((d >> 16) & 0xFFFF); }
static inline int unpackMDwordLen(uint64_t d) { return (int)(d & 0xFFFF); }

// MARK: - Quotient assembler (kernels write 64-bit limbs little-endian).

typedef struct {
    uint64_t limbs[4];
    int nextIndex;
} QuotientLimbs;

static inline void ql_append(QuotientLimbs *q, uint64_t value) {
    q->limbs[q->nextIndex] = value;
    q->nextIndex += 1;
}

static inline void ql_set(QuotientLimbs *q, int index, uint64_t value) {
    q->limbs[index] = value;
}

// MARK: - Shift-parameter packet (computed once from the descriptor).

typedef struct {
    int fractionBitLen;
    uint64_t stickyBitsPow2;
    uint64_t shiftRightNonZeroMask;
    int shiftRight;
    int shiftLeft;
    uint64_t halfUlpBitMask;
    uint64_t fractionTailMask;
} ShiftParams;

static ShiftParams makeShiftParams(uint64_t descriptor, int kPow10, uint64_t x0) {
    int shift = unpackS(descriptor);
    int fractionBitLen = shift + 1;

    int dividendShiftRight = kPow10 - 1;
    verify("", dividendShiftRight >= 1 && dividendShiftRight < 64);
    uint64_t stickyBitsPow2 = x0 & (((uint64_t)1 << dividendShiftRight) - 1);

    int modulusBitLen = fractionBitLen & 0x3F;
    uint64_t shiftRightNonZeroMask = (modulusBitLen != 0) ? ~(uint64_t)0 : 0;
    int shiftRight = modulusBitLen;
    int shiftLeft = (64 - modulusBitLen) & 0x3F;
    int halfUlpBitIndex = (fractionBitLen - 1) & 0x3F;
    uint64_t halfUlpBitMask = (uint64_t)1 << halfUlpBitIndex;
    uint64_t fractionTailMask = halfUlpBitMask - 1;

    ShiftParams sp = {fractionBitLen,    stickyBitsPow2, shiftRightNonZeroMask, shiftRight,
                      shiftLeft,          halfUlpBitMask, fractionTailMask};
    return sp;
}

typedef struct {
    uint64_t roundBit;
    int stickyCmp;
} RoundSticky;

// MARK: - Residue packing -- residue = (round << 1) | sticky (D17).

static Residue residueFromRoundBitStickyBitsStickyBits(uint64_t isolatedRoundBit,
                                                       int stickyBitsFracCompare,
                                                       uint64_t stickyBitsPow2) {
    int stickyBit = (stickyBitsFracCompare >= 0 || stickyBitsPow2 != 0) ? 1 : 0;
    int roundBit = (isolatedRoundBit == 0) ? 0 : 1;
    return (roundBit << 1) | stickyBit;
}

// MARK: - Limb processing helpers

static void processLimbLoop(uint64_t z_curr, uint64_t z_prev, uint64_t mX,
                            int *fractionBitsRemaining, uint64_t *isolatedRoundBit,
                            int *stickyBitsFracCompare, uint64_t halfUlpBitMask,
                            uint64_t fractionTailMask, int shiftLeft, int shiftRight,
                            uint64_t shiftRightNonZeroMask, QuotientLimbs *quot) {
    if (*fractionBitsRemaining > 0) {
        *fractionBitsRemaining -= 64;
        uint64_t mask;
        if (*fractionBitsRemaining <= 0) {
            *isolatedRoundBit = z_curr & halfUlpBitMask;
            mask = fractionTailMask;
        } else {
            mask = ~(uint64_t)0;
        }
        if (mask != 0) {
            uint64_t masked = z_curr & mask;
            int cmp = masked == mX ? 0 : (masked < mX ? -1 : 1);
            if (cmp != 0) {
                *stickyBitsFracCompare = cmp;
            }
        }
    } else {
        uint64_t q0 = (z_curr << shiftLeft) | ((z_prev >> shiftRight) & shiftRightNonZeroMask);
        ql_append(quot, q0);
    }
}

static void processLimbTail(uint64_t z_curr, uint64_t z_prev, int *fractionBitsRemaining,
                            uint64_t *isolatedRoundBit, int *stickyBitsFracCompare,
                            uint64_t halfUlpBitMask, uint64_t fractionTailMask, int shiftLeft,
                            int shiftRight, uint64_t shiftRightNonZeroMask, QuotientLimbs *quot) {
    if (*fractionBitsRemaining > 0) {
        *fractionBitsRemaining -= 64;
        uint64_t mask;
        if (*fractionBitsRemaining <= 0) {
            *isolatedRoundBit = z_curr & halfUlpBitMask;
            mask = fractionTailMask;
        } else {
            mask = ~(uint64_t)0;
        }
        if (mask != 0 && (z_curr & mask) != 0) {
            *stickyBitsFracCompare = 1;
        }
    } else {
        uint64_t q0 = (z_curr << shiftLeft) | ((z_prev >> shiftRight) & shiftRightNonZeroMask);
        ql_append(quot, q0);
    }
}

// MARK: - Kernels

static RoundSticky rrmp10_kernel_128(QuotientLimbs *quot, int mOff, int mLen, uint64_t n1,
                                     uint64_t n0, int fractionBitLen,
                                     uint64_t shiftRightNonZeroMask, int shiftRight, int shiftLeft,
                                     uint64_t halfUlpBitMask, uint64_t fractionTailMask) {
    uint64_t isolatedRoundBit = 0;
    int fractionBitsRemaining = fractionBitLen;
    int stickyBitsFracCompare = 0;
    verify("", (fractionBitLen + 63) >> 6 >= mLen);

    uint64_t z_1 = 0;
    uint64_t pp11_2 = 0, pp11_1 = 0;
    uint64_t pp10_1 = 0, pp01_1 = 0, carry_1 = 0;

    for (int mI = 0; mI < mLen; mI++) {
        uint64_t mX = (uint64_t)RRMP10_PARAMS[mOff + mI];

        unsigned __int128 prod0 = (unsigned __int128)mX * n0;
        uint64_t pp01_0 = (uint64_t)(prod0 >> 64);
        uint64_t pp00_0 = (uint64_t)prod0;

        unsigned __int128 prod1 = (unsigned __int128)mX * n1;
        uint64_t pp11_0 = (uint64_t)(prod1 >> 64);
        uint64_t pp10_0 = (uint64_t)prod1;

        unsigned __int128 s = (unsigned __int128)pp11_2 + pp10_1 + pp01_1 + pp00_0 + carry_1;
        uint64_t carry_0 = (uint64_t)(s >> 64);
        uint64_t z_0 = (uint64_t)s;

        processLimbLoop(z_0, z_1, mX, &fractionBitsRemaining, &isolatedRoundBit,
                        &stickyBitsFracCompare, halfUlpBitMask, fractionTailMask, shiftLeft,
                        shiftRight, shiftRightNonZeroMask, quot);

        z_1 = z_0;
        pp11_2 = pp11_1; pp11_1 = pp11_0;
        pp10_1 = pp10_0;
        pp01_1 = pp01_0;
        carry_1 = carry_0;
    }

    unsigned __int128 s1 = (unsigned __int128)pp11_2 + pp10_1 + pp01_1 + carry_1;
    uint64_t carry1 = (uint64_t)(s1 >> 64);
    uint64_t z1 = (uint64_t)s1;
    processLimbTail(z1, z_1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    uint64_t z2 = pp11_1 + carry1;
    processLimbTail(z2, z1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    verify("", fractionBitsRemaining <= 0);

    uint64_t q2 = (z2 >> shiftRight) & shiftRightNonZeroMask;
    if (q2 != 0) {
        ql_set(quot, quot->nextIndex, q2);
    }

    RoundSticky rs = {isolatedRoundBit, stickyBitsFracCompare};
    return rs;
}

static RoundSticky rrmp10_kernel_192(QuotientLimbs *quot, int mOff, int mLen, uint64_t n2,
                                     uint64_t n1, uint64_t n0, int fractionBitLen,
                                     uint64_t shiftRightNonZeroMask, int shiftRight, int shiftLeft,
                                     uint64_t halfUlpBitMask, uint64_t fractionTailMask) {
    uint64_t isolatedRoundBit = 0;
    int fractionBitsRemaining = fractionBitLen;
    int stickyBitsFracCompare = 0;
    verify("", (fractionBitLen + 63) >> 6 >= mLen);

    uint64_t z_1 = 0;
    uint64_t pp21_3 = 0, pp21_2 = 0, pp21_1 = 0;
    uint64_t pp20_2 = 0, pp20_1 = 0;
    uint64_t pp11_2 = 0, pp11_1 = 0;
    uint64_t pp10_1 = 0, pp01_1 = 0, carry_1 = 0;

    for (int mI = 0; mI < mLen; mI++) {
        uint64_t mX = (uint64_t)RRMP10_PARAMS[mOff + mI];

        unsigned __int128 prod0 = (unsigned __int128)mX * n0;
        uint64_t pp01_0 = (uint64_t)(prod0 >> 64);
        uint64_t pp00_0 = (uint64_t)prod0;

        unsigned __int128 prod1 = (unsigned __int128)mX * n1;
        uint64_t pp11_0 = (uint64_t)(prod1 >> 64);
        uint64_t pp10_0 = (uint64_t)prod1;

        unsigned __int128 prod2 = (unsigned __int128)mX * n2;
        uint64_t pp21_0 = (uint64_t)(prod2 >> 64);
        uint64_t pp20_0 = (uint64_t)prod2;

        unsigned __int128 s =
            (unsigned __int128)pp21_3 + pp20_2 + pp11_2 + pp10_1 + pp01_1 + pp00_0 + carry_1;
        uint64_t carry_0 = (uint64_t)(s >> 64);
        uint64_t z_0 = (uint64_t)s;

        processLimbLoop(z_0, z_1, mX, &fractionBitsRemaining, &isolatedRoundBit,
                        &stickyBitsFracCompare, halfUlpBitMask, fractionTailMask, shiftLeft,
                        shiftRight, shiftRightNonZeroMask, quot);

        z_1 = z_0;
        pp21_3 = pp21_2; pp21_2 = pp21_1; pp21_1 = pp21_0;
        pp20_2 = pp20_1; pp20_1 = pp20_0;
        pp11_2 = pp11_1; pp11_1 = pp11_0;
        pp10_1 = pp10_0;
        pp01_1 = pp01_0;
        carry_1 = carry_0;
    }

    unsigned __int128 s1 =
        (unsigned __int128)pp21_3 + pp20_2 + pp11_2 + pp10_1 + pp01_1 + carry_1;
    uint64_t carry1 = (uint64_t)(s1 >> 64);
    uint64_t z1 = (uint64_t)s1;
    processLimbTail(z1, z_1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    unsigned __int128 s2 = (unsigned __int128)pp21_2 + pp20_1 + pp11_1 + carry1;
    uint64_t carry2 = (uint64_t)(s2 >> 64);
    uint64_t z2 = (uint64_t)s2;
    processLimbTail(z2, z1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    uint64_t z3 = pp21_1 + carry2;
    processLimbTail(z3, z2, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    verify("", fractionBitsRemaining <= 0);

    uint64_t q3 = (z3 >> shiftRight) & shiftRightNonZeroMask;
    if (q3 != 0) {
        ql_set(quot, quot->nextIndex, q3);
    }

    RoundSticky rs = {isolatedRoundBit, stickyBitsFracCompare};
    return rs;
}

static RoundSticky rrmp10_kernel_256(QuotientLimbs *quot, int mOff, int mLen, uint64_t n3,
                                     uint64_t n2, uint64_t n1, uint64_t n0, int fractionBitLen,
                                     uint64_t shiftRightNonZeroMask, int shiftRight, int shiftLeft,
                                     uint64_t halfUlpBitMask, uint64_t fractionTailMask) {
    uint64_t isolatedRoundBit = 0;
    int fractionBitsRemaining = fractionBitLen;
    int stickyBitsFracCompare = 0;
    verify("", (fractionBitLen + 63) >> 6 >= mLen);

    uint64_t z_1 = 0;
    uint64_t pp31_4 = 0, pp31_3 = 0, pp31_2 = 0, pp31_1 = 0;
    uint64_t pp30_3 = 0, pp30_2 = 0, pp30_1 = 0;
    uint64_t pp21_3 = 0, pp21_2 = 0, pp21_1 = 0;
    uint64_t pp20_2 = 0, pp20_1 = 0;
    uint64_t pp11_2 = 0, pp11_1 = 0;
    uint64_t pp10_1 = 0, pp01_1 = 0, carry_1 = 0;

    for (int mI = 0; mI < mLen; mI++) {
        uint64_t mX = (uint64_t)RRMP10_PARAMS[mOff + mI];

        unsigned __int128 prod0 = (unsigned __int128)mX * n0;
        uint64_t pp01_0 = (uint64_t)(prod0 >> 64);
        uint64_t pp00_0 = (uint64_t)prod0;

        unsigned __int128 prod1 = (unsigned __int128)mX * n1;
        uint64_t pp11_0 = (uint64_t)(prod1 >> 64);
        uint64_t pp10_0 = (uint64_t)prod1;

        unsigned __int128 prod2 = (unsigned __int128)mX * n2;
        uint64_t pp21_0 = (uint64_t)(prod2 >> 64);
        uint64_t pp20_0 = (uint64_t)prod2;

        unsigned __int128 prod3 = (unsigned __int128)mX * n3;
        uint64_t pp31_0 = (uint64_t)(prod3 >> 64);
        uint64_t pp30_0 = (uint64_t)prod3;

        unsigned __int128 s = (unsigned __int128)pp31_4 + pp30_3 + pp21_3 + pp20_2 + pp11_2 +
                              pp10_1 + pp01_1 + pp00_0 + carry_1;
        uint64_t carry_0 = (uint64_t)(s >> 64);
        uint64_t z_0 = (uint64_t)s;

        processLimbLoop(z_0, z_1, mX, &fractionBitsRemaining, &isolatedRoundBit,
                        &stickyBitsFracCompare, halfUlpBitMask, fractionTailMask, shiftLeft,
                        shiftRight, shiftRightNonZeroMask, quot);

        z_1 = z_0;
        pp31_4 = pp31_3; pp31_3 = pp31_2; pp31_2 = pp31_1; pp31_1 = pp31_0;
        pp30_3 = pp30_2; pp30_2 = pp30_1; pp30_1 = pp30_0;
        pp21_3 = pp21_2; pp21_2 = pp21_1; pp21_1 = pp21_0;
        pp20_2 = pp20_1; pp20_1 = pp20_0;
        pp11_2 = pp11_1; pp11_1 = pp11_0;
        pp10_1 = pp10_0;
        pp01_1 = pp01_0;
        carry_1 = carry_0;
    }

    unsigned __int128 s1 = (unsigned __int128)pp31_4 + pp30_3 + pp21_3 + pp20_2 + pp11_2 + pp10_1 +
                           pp01_1 + carry_1;
    uint64_t carry1 = (uint64_t)(s1 >> 64);
    uint64_t z1 = (uint64_t)s1;
    processLimbTail(z1, z_1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    unsigned __int128 s2 =
        (unsigned __int128)pp31_3 + pp30_2 + pp21_2 + pp20_1 + pp11_1 + carry1;
    uint64_t carry2 = (uint64_t)(s2 >> 64);
    uint64_t z2 = (uint64_t)s2;
    processLimbTail(z2, z1, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    unsigned __int128 s3 = (unsigned __int128)pp31_2 + pp30_1 + pp21_1 + carry2;
    uint64_t carry3 = (uint64_t)(s3 >> 64);
    uint64_t z3 = (uint64_t)s3;
    processLimbTail(z3, z2, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    uint64_t z4 = pp31_1 + carry3;
    processLimbTail(z4, z3, &fractionBitsRemaining, &isolatedRoundBit, &stickyBitsFracCompare,
                    halfUlpBitMask, fractionTailMask, shiftLeft, shiftRight, shiftRightNonZeroMask,
                    quot);

    verify("", fractionBitsRemaining <= 0);

    uint64_t q4 = (z4 >> shiftRight) & shiftRightNonZeroMask;
    if (q4 != 0) {
        ql_set(quot, quot->nextIndex, q4);
    }

    RoundSticky rs = {isolatedRoundBit, stickyBitsFracCompare};
    return rs;
}

// MARK: - Uniform entry points (D16)

Quot128Residue divPow10_q128res_128_rrmp10(int64_t xDw0, int64_t xDw1, int pIndex, int pow10) {
    uint64_t ux0 = (uint64_t)xDw0, ux1 = (uint64_t)xDw1;
    uint64_t descriptor = (uint64_t)RRMP10_PARAMS[pIndex];
    verify("", pow10 == unpackK(descriptor));
    verify("", ux1 != 0); // digitLen >= 21 -> dw1 != 0

    ShiftParams sp = makeShiftParams(descriptor, pow10, ux0);
    int dsr = pow10 - 1;
    int dsl = 64 - dsr;

    // Right-shift dividend by (pow10 - 1) bits.
    uint64_t d0 = (ux1 << dsl) | (uint64_t)ushr_64_64(xDw0, dsr);
    uint64_t d1 = (uint64_t)ushr_64_64(xDw1, dsr);

    int mOff = pIndex + 1;
    int mLen = unpackMDwordLen(descriptor);

    QuotientLimbs quot = {{0, 0, 0, 0}, 0};
    RoundSticky rs = rrmp10_kernel_128(&quot, mOff, mLen, d1, d0, sp.fractionBitLen,
                                       sp.shiftRightNonZeroMask, sp.shiftRight, sp.shiftLeft,
                                       sp.halfUlpBitMask, sp.fractionTailMask);

    // 128-bit-path quotients have at most 18 digits.
    verify("", (quot.limbs[3] | quot.limbs[2]) == 0);
    Residue residue = residueFromRoundBitStickyBitsStickyBits(rs.roundBit, rs.stickyCmp,
                                                              sp.stickyBitsPow2);
    Quot128Residue result = {.quotDw0 = (int64_t)quot.limbs[0], .quotDw1 = (int64_t)quot.limbs[1],
                             .residue = residue};
    return result;
}

Quot128Residue divPow10_q128res_256_rrmp10(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                           int pIndex, int pow10) {
    uint64_t ux0 = (uint64_t)xDw0, ux1 = (uint64_t)xDw1;
    uint64_t ux2 = (uint64_t)xDw2, ux3 = (uint64_t)xDw3;
    uint64_t descriptor = (uint64_t)RRMP10_PARAMS[pIndex];
    verify("", pow10 == unpackK(descriptor));
    verify("", ux2 != 0); // digitLen >= 54 -> dw2 != 0

    ShiftParams sp = makeShiftParams(descriptor, pow10, ux0);
    int dsr = pow10 - 1;
    int dsl = 64 - dsr;

    uint64_t d0 = (ux1 << dsl) | (uint64_t)ushr_64_64(xDw0, dsr);
    uint64_t d1 = (ux2 << dsl) | (uint64_t)ushr_64_64(xDw1, dsr);
    uint64_t d2 = (ux3 << dsl) | (uint64_t)ushr_64_64(xDw2, dsr);
    uint64_t d3 = (uint64_t)ushr_64_64(xDw3, dsr);

    int mOff = pIndex + 1;
    int mLen = unpackMDwordLen(descriptor);

    QuotientLimbs quot = {{0, 0, 0, 0}, 0};
    RoundSticky rs;
    if (d3 != 0) {
        rs = rrmp10_kernel_256(&quot, mOff, mLen, d3, d2, d1, d0, sp.fractionBitLen,
                               sp.shiftRightNonZeroMask, sp.shiftRight, sp.shiftLeft,
                               sp.halfUlpBitMask, sp.fractionTailMask);
    } else {
        rs = rrmp10_kernel_192(&quot, mOff, mLen, d2, d1, d0, sp.fractionBitLen,
                               sp.shiftRightNonZeroMask, sp.shiftRight, sp.shiftLeft,
                               sp.halfUlpBitMask, sp.fractionTailMask);
    }

    demand("rrmp10: result did not fit in 128 bits", (quot.limbs[3] | quot.limbs[2]) == 0);
    Residue residue = residueFromRoundBitStickyBitsStickyBits(rs.roundBit, rs.stickyCmp,
                                                              sp.stickyBitsPow2);
    Quot128Residue result = {.quotDw0 = (int64_t)quot.limbs[0], .quotDw1 = (int64_t)quot.limbs[1],
                             .residue = residue};
    return result;
}

// MARK: - Lookup accessors (D16)

int rrmp10Lookup128(int i) { return (int)RRMP10_LOOKUP_128[i]; }
int rrmp10Lookup256_34(int i) { return (int)RRMP10_LOOKUP_256_34[i]; }
int rrmp10Lookup256_38(int i) { return (int)RRMP10_LOOKUP_256_38[i]; }
