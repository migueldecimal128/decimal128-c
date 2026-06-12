// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT64REM64_H
#define DECIMAL128C_PRIMITIVE_QUOT64REM64_H

#include <stdint.h>

// Division result aggregate (PrimitiveLayer.md D23): 64-bit quotient paired
// with 64-bit remainder, stored as dword limbs (role-major, ascending). C
// returns this struct by value (XPlatformCoreArchitecture §5).
typedef struct {
    int64_t quotDw0;
    int64_t remDw0;
} Quot64Rem64;

#endif
