// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT64REM128_H
#define DECIMAL128C_PRIMITIVE_QUOT64REM128_H

#include <stdint.h>

// Division result aggregate (PrimitiveLayer.md D23): 64-bit quotient paired
// with a 128-bit remainder, stored as dword limbs (role-major, ascending).
// Produced by the Möller–Granlund DIV3BY2 step
// (divRem_q64r128_192x128x64_v_mg): one quotient word, a < d remainder that
// can occupy the full 128 bits of the two-limb divisor. C returns this struct
// by value (XPlatformCoreArchitecture §5).
typedef struct {
    int64_t quotDw0;
    int64_t remDw0;
    int64_t remDw1;
} Quot64Rem128;

#endif
