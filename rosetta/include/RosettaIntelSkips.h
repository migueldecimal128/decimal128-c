// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_INTEL_SKIPS_H
#define DECIMAL128C_ROSETTA_INTEL_SKIPS_H

#include <stdbool.h>

#include "RosettaCase.h"

// Rosetta -- Intel per-line vector filter (Rosetta.md §8). A skip of individual
// erroneous / out-of-scope *lines* within an *included* operator, distinct from
// the operator-level exclusion (§6). Matched by exact (trimmed) line text.
// Generated from decimal128-swift RosettaIntelSkips.swift -- do not hand-edit.
//
// The 43 lines are Intel-corpus cases whose expectation neither Intel's
// first-NaN-wins rule nor GDAS/754-2019 produces (canonical -qNaN(0) payloads),
// tiny exp/exp10 results Intel mis-marks EXACT, and a handful of rem cases the
// legacy runner skipped. They are the source of the Intel "43 skipped" total.
bool intel_skips(const RosettaCase *tc);

#endif
