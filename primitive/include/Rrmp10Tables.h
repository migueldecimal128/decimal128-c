// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_RRMP10TABLES_H
#define DECIMAL128C_PRIMITIVE_RRMP10TABLES_H

#include <stdint.h>

// Range-reciprocal (rrmp10) tables (PrimitiveLayer.md D16): packed descriptors
// + multiplier limbs, read as uint64; byte-packed digitLen->pIndex lookups read
// via the Int accessors in Rrmp10Kernel.h. Defined once in Rrmp10Tables.c.
extern const int64_t RRMP10_PARAMS[242];
extern const uint8_t RRMP10_LOOKUP_128[171];
extern const uint8_t RRMP10_LOOKUP_256_34[24];
extern const uint8_t RRMP10_LOOKUP_256_38[20];

#endif
