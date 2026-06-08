// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256DIVREM64_H
#define DECIMAL128C_PRIMITIVE_U256DIVREM64_H

#include <stdint.h>

#include "quot256rem64.h"

// The simple-division unit (PrimitiveLayer.md D3, Section 4.4): full 256/64
// quotient and 64-bit remainder, divisor nonzero. The contract is the entry
// point's behavior; Swift's narrow-divisor kernel ladder is JVM tuning for
// platforms lacking 128/64 hardware, so C -- which divides 128/64 natively via
// unsigned __int128 -- uses the plain 4-step base-2^64 long division.
Quot256Rem64 divRem_q256r64_256x64(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                   int64_t y0);

#endif
