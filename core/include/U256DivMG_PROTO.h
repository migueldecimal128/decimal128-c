// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_U256DIVMG_PROTO_H
#define DECIMAL128C_CORE_U256DIVMG_PROTO_H

#include "Quot128Rem128.h"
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

#ifdef __cplusplus
}
#endif

#endif
