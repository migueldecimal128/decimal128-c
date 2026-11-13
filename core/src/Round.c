// SPDX-License-Identifier: MIT
#include "Round.h"

#include <stdint.h>

#include "Verify.h"

// Packed bias table for needsRoundUp, eight bits per rounding code, indexed by
// (code << 3) + residue, with the isOdd bit OR'd into bit 2 of each group:
//
//   code 0 (TIES_TO_EVEN)     0x08
//   code 1 (TIES_TO_AWAY)     0x0C
//   code 2 (TOWARD_ZERO)      0x00
//   code 3 (TOWARD_POSITIVE)  0x0E
//   code 4 (TOWARD_NEGATIVE)  0x00
static const int64_t ULP_BIAS_MAP = INT64_C(0x0E000C08);

static int64_t ulpBias(Round rounding, bool isOdd, Residue residue);

bool needsRoundUp(Round rounding, bool sign, bool isOdd, Residue residue) {
    return ulpBias(forMagnitude(rounding, sign), isOdd, residue) != 0;
}

// Bias for the magnitude-mapped rounding direction: 1 if the truncated value
// rounds up, 0 otherwise. biasMapEvenOdd is a non-negative packed bit-table and
// bitIndex < 64, so a plain shift gives the bit extraction without a trap.
static int64_t ulpBias(Round roundingCode, bool isOdd, Residue residue) {
    verify("", (residue & ~3) == 0);
    int64_t biasMapEvenOdd = ULP_BIAS_MAP | ((int64_t)((isOdd) ? 1 : 0) << 2);
    int bitIndex = (roundingCode << 3) + residue;
    int64_t roundingMapShifted = biasMapEvenOdd >> bitIndex;
    int64_t bias = roundingMapShifted & 1;
    return bias;
}

// Returns the rounding direction to apply when operating on the magnitude of a
// signed value with this rounding direction. The two directional rules
// (towardPositive / towardNegative) swap on a negative sign; the three
// sign-symmetric rules are unchanged. Branchless via a packed nybble lookup
// indexed by (sign ? 8 : 0) | code (XPlatformCoreArchitecture Section 6.4).
Round forMagnitude(Round roundingCode, bool sign) {
    const int64_t magnitudeMap = INT64_C(0x0003421000043210);
    int index = ((sign) ? 8 : 0) | roundingCode;
    int shift = index << 2; // index * 4
    return (Round)((magnitudeMap >> shift) & 0xF);
}

// Branchless via a packed lookup: nybble per code, bit 0 = answer when
// sign=false, bit 1 = answer when sign=true. Lookup is
// (table >> (code * 4 + signBit)) & 1; returns false for any code outside 0..4.
bool roundingOverflowsToInfinity(Round rounding, bool sign) {
    const int table = 0x21033;
    int signBit = (sign) ? 1 : 0;
    int shift = (rounding << 2) + signBit;
    return ((table >> shift) & 1) != 0;
}

bool roundingUnderflowsToZero(Round rounding, bool sign) {
    const int table = 0x12333;
    int signBit = (sign) ? 1 : 0;
    int shift = (rounding << 2) + signBit;
    return ((table >> shift) & 1) != 0;
}
