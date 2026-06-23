// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_U256DIVMG_PROTO_H
#define DECIMAL128C_CORE_U256DIVMG_PROTO_H

#include "Quot128Rem128.h"
#include "Quot256Rem64.h"
#include "Quot256Rem128.h"
#include "U128.h"
#include "U256.h"

// PROTOTYPE — Möller & Granlund 2011 ("Improved division by invariant integers")
// for the 256/128 divide backing D128 division. Drop-in for the Knuth path on the
// class-N case (x > 2^128, y > 2^64, quotient fits in 128 bits): one divide (the
// reciprocal build) + DIV3BY2 multiplies, replacing Knuth's ~5 serial divides.
// Transliterated from decimal128-swift Sources/Core/U256DivMG_PROTO.swift.

#ifdef __cplusplus
extern "C" {
#endif

// Dispatch toggle: when nonzero, u256DivRem_128's class-N case routes through MG.
extern int g_div_use_mg_proto;

Quot128Rem128 u256DivRem_128_mg(U256 x, U128 y);

// M&G Algorithm 4 (DIV2BY1) replacement for the 33–64-bit-divisor path.
Quot256Rem64 divRem256by64_div2by1(U256 x, uint64_t d0);

// General full-quotient M&G replacement for Knuth (sqrt / D38 wide-quotient path).
Quot256Rem128 u256DivRem_q256r128_recip(U256 x, U128 y);

#ifdef __cplusplus
}
#endif

#endif
