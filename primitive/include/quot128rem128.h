// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT128REM128_H
#define DECIMAL128C_PRIMITIVE_QUOT128REM128_H

#include <stdint.h>

// Division result aggregate (PrimitiveLayer.md D23): 128-bit quotient
// magnitude paired with a 128-bit remainder, stored as dword limbs
// (role-major, ascending). Returned by value (XPlatformCoreArchitecture §5).
typedef struct {
    int64_t quotDw0;
    int64_t quotDw1;
    int64_t remDw0;
    int64_t remDw1;
} Quot128Rem128;

#endif
