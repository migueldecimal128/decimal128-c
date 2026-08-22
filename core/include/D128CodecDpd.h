// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128CODECDPD_H
#define DECIMAL128C_CORE_D128CODECDPD_H

// DPD (Densely Packed Decimal) encode/decode for decimal128. The on-the-wire
// format is 1 sign bit + 17-bit combination field G + 110-bit trailing
// significand T encoded as 11 declets of 10 bits.

#include "D128.h"
#include "U128.h"

// Decode a D128 from the 128-bit DPD high/low words (dpdHi = most significant).
D128 dpd128Decode(int64_t dpdHi, int64_t dpdLo);

// Encode a D128 into its 128-bit DPD representation (dw1 = high word).
U128 dpd128Encode(D128 d);

// 10-bit DPD declet <-> 0..999 codec (Cowlishaw's tables, branchless).
int64_t dpdDecodeDeclet(int64_t declet);
int64_t dpdEncodeDeclet(int64_t n);

// Decode a D128 from a 128-bit DPD-encoded value.
D128 d128_from_dpd128(U128 dpd);

// Encode a D128 into a 128-bit DPD-encoded value.
U128 d128_to_dpd128(D128 x);

// Decode a D128 from a 64-bit DPD-encoded decimal64 value.
D128 dpd64Decode(int64_t dpd64);

// Decode a D128 from a 64-bit DPD-encoded decimal64 value.
D128 d128_from_dpd64(int64_t dpd64);

#endif
