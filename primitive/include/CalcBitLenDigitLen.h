// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_CALCBITLENDIGITLEN_H
#define DECIMAL128C_PRIMITIVE_CALCBITLENDIGITLEN_H

#include <stdint.h>

// The length family (PrimitiveLayer.md D6, D22): bitLen/digitLen over 128- and
// 256-bit magnitudes. digitLen is the two-step (bitLen*1233)>>12 floor estimate
// plus one unsigned POW10 compare; bitLen composes from leading-zero counts.
// Lengths are always recomputed, never cached (D7).

int bitLen_int_128(int64_t xDw0, int64_t xDw1);
int digitLen_int_128(int64_t xDw0, int64_t xDw1);
int digitLen_int_128_withBitLen(int64_t xDw0, int64_t xDw1, int bitLen);

int bitLen_int_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3);
int digitLen_int_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3);
int digitLen_int_256_withBitLen(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int bitLen);

// Decimal digit length of a small non-negative scalar (qExp etc.). Same
// (bitLen*1233)>>12 estimate + one POW10 compare as the 128-bit form; D6
// platform-local decomposition. Used by D128Print.
int digitLen_int_32(int x);

#endif
