// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_WIDEPRECISIONTABLES_H
#define DECIMAL128C_CORE_WIDEPRECISIONTABLES_H

// Constants of the wide-precision kernel, 12 words, least significant first, the top bit of
// the last word set: decimal128-c-libbid 648b420 src/bid_wide_tables.h (make_wide_tables.py).

#include <stdint.h>

// ln 2, 768 fraction bits
static const uint64_t WIDE_LN2[12] = {
    0x256fa0ec7657f74bu, 0xb9ea9bc3b136603bu, 0x1acbda11317c387eu, 0x3e96ca16224ae8c5u,
    0x27573b291169b825u, 0xed2eae35c1382144u, 0x559552fb4afa1b10u, 0xe7b876206debac98u,
    0x8a0d175b8baafa2bu, 0x40f343267298b62du, 0xc9e3b39803f2f6afu, 0xb17217f7d1cf79abu};

// pi / 4, 768 fraction bits (pi with the exponent 2)
static const uint64_t WIDE_PI[12] = {
    0xee386bfb5a899fa6u, 0x0bff5cb6f406b7edu, 0xf44c42e9a637ed6bu, 0xe485b576625e7ec6u,
    0x4fe1356d6d51c245u, 0x302b0a6df25f1437u, 0xef9519b3cd3a431bu, 0x514a08798e3404ddu,
    0x020bbea63b139b22u, 0x29024e088a67cc74u, 0xc4c6628b80dc1cd1u, 0xc90fdaa22168c234u};

#endif
