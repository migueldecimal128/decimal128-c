// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_MULPOW10_H
#define DECIMAL128C_PRIMITIVE_MULPOW10_H

#include <stdint.h>

#include "U128.h"
#include "U256.h"

// The mulPow10 family (PrimitiveLayer.md D4): multiply by 10^pow10,
// table-driven over the consolidated POW10 store (two-limb and quad regions),
// dispatching by result width and operand magnitude. Traps where the result
// must fit.

U128 mulPow10_128_128(int64_t xDw0, int64_t xDw1, int pow10);
U256 mulPow10_256_128(int64_t xDw0, int64_t xDw1, int pow10);
U256 mulPow10_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int pow10);

#endif
