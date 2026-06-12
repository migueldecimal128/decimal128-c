// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT256REM256_H
#define DECIMAL128C_PRIMITIVE_QUOT256REM256_H

#include <stdint.h>

// Result aggregate for the 256-bit division kernels (PrimitiveLayer.md D23):
// a 256-bit quotient magnitude paired with a 256-bit remainder, stored as
// dword limbs (role-major, ascending). Returned by value
// (XPlatformCoreArchitecture §5). Constructed in Core (DivKnuth, U256Div);
// no primitive returns it.
typedef struct {
    int64_t quotDw0;
    int64_t quotDw1;
    int64_t quotDw2;
    int64_t quotDw3;
    int64_t remDw0;
    int64_t remDw1;
    int64_t remDw2;
    int64_t remDw3;
} Quot256Rem256;

#endif
