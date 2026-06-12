// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_STRIPPED128STRIPCOUNT_H
#define DECIMAL128C_PRIMITIVE_STRIPPED128STRIPCOUNT_H

#include <stdint.h>

// Result aggregate for trailing-zero-digit stripping (PrimitiveLayer.md D18):
// the stripped 128-bit magnitude paired with the number of zero digits
// removed (non-limb scalar last). Returned by value
// (XPlatformCoreArchitecture §5).
typedef struct {
    int64_t strippedDw0;
    int64_t strippedDw1;
    int stripCount;
} Stripped128StripCount;

#endif
