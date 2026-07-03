// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256DIVMG_H
#define DECIMAL128C_PRIMITIVE_U256DIVMG_H

#include "Quot128Rem128.h"
#include "Quot256Rem128.h"
#include "U128.h"
#include "U256.h"

// Möller & Granlund reciprocal-divide wrappers (core), replacing Knuth Algorithm
// D for x > 2^128, y > 2^64. Two wrappers, deliberately distinct: the divide hot
// path needs only a <=128-bit quotient (D128 contract) → the branch-light 2-step
// div_256_128_q128r128_mg; sqrt / D38 consume the full U256 quotient → the
// div_256_128_q256r128_mg schoolbook loop. Do NOT collapse one into the other.

#ifdef __cplusplus
extern "C" {
#endif

// 256/128 → <=128-bit quotient (divide hot path). One reciprocal build + two
// DIV3BY2 steps. Requires x > 2^128, y > 2^64, quotient <= 2^128.
Quot128Rem128 div_256_128_q128r128_mg(U256 x, U128 y);

// 256/128 → full quotient (sqrt / D38), up to ~192 bits. The Knuth replacement.
Quot256Rem128 div_256_128_q256r128_mg(U256 x, U128 y);

#ifdef __cplusplus
}
#endif

#endif
