// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_DECTEST_MAPS_H
#define DECIMAL128C_ROSETTA_DECTEST_MAPS_H

#include <stdbool.h>

// Rosetta -- dectest stage-1 operator maps (Rosetta.md §6).
//
// dectest carries no width prefix (every decQuad vector is decimal128), so there
// is no coarse pre-filter -- every operation token in the corpus is decided
// here. The include map (37 keys) and exclude map (4) PARTITION the dectest
// operation universe (41 distinct ops); the coverage meta-test enforces it.
// Several native ops collapse onto one canonical op (copyabs->abs, minus/
// copynegate->negate). Operation tokens are case-sensitive (toSci/toEng/tosci).
//
// Generated from decimal128-swift RosettaDectestMaps.swift -- do not hand-edit.

// Conscious INCLUDE: dectest operation -> CanonicalOp, or -1 if not included.
int dect_includeOp(const char *op);

// Conscious EXCLUDE: true iff op is in the exclude blacklist (documented reason
// in the Swift source: plus/shift not in 754-2019, canonical no-op, class
// covered by intel).
bool dect_isExcluded(const char *op);

#endif
