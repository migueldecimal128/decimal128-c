// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256_H
#define DECIMAL128C_PRIMITIVE_U256_H

#include <stdint.h>

// U256 - a pure 256-bit arithmetic magnitude (XPlatformCoreArchitecture
// Section 4.2). A struct of four signed int64_t dwords, dw0 least significant
// (D23/D28). Minimal for now; arithmetic arrives with the U256 families.
//
// C and Swift return U256 by value in registers (§5.1). Bodies pack the limbs
// into unsigned __int128 halves and unpack; the compiler is expected to fuse
// the pack/unpack to nothing.
typedef struct {
    int64_t dw0;
    int64_t dw1;
    int64_t dw2;
    int64_t dw3;
} U256;

#endif
