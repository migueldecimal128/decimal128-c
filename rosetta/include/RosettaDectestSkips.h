// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_DECTEST_SKIPS_H
#define DECIMAL128C_ROSETTA_DECTEST_SKIPS_H

#include <stdbool.h>

#include "RosettaCase.h"

// Rosetta -- dectest per-line vector filter (Rosetta.md §8). Matched by exact
// (trimmed) line text. Covers abs/minus/reduce/remainder sNaN & division-
// impossible, scaleB non-integer/out-of-range op2, toSci/toEng/log10
// conversion-syntax, and the max/min/maxmag/minmag *Number sNaN cases where the
// pre-2019 dectest file still quiets sNaN to NaN but 754-2019 returns the number
// (+invalid). Generated from decimal128-swift RosettaDectestSkips.swift.
bool dect_skips(const RosettaCase *tc);

#endif
