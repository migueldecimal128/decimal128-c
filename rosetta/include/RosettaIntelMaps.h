// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_INTEL_MAPS_H
#define DECIMAL128C_ROSETTA_INTEL_MAPS_H

#include <stdbool.h>

// Rosetta -- Intel stage-1 operator maps (Rosetta.md §6, decimal128 only).
//
// readtest.in carries 199 distinct bid128_ operator tokens (plus bid32/bid64/
// binary-interchange tokens dropped by the width pre-filter). The include map
// (98) and the exclude map (101) PARTITION that bid128_ universe: every bid128_
// token is in exactly one. intel_includeOp / intel_isExcluded expose the two
// halves; the operator-coverage meta-test asserts the partition is total and
// disjoint, so a refreshed corpus introducing a new bid128_ op fails the build
// until consciously decided.
//
// Generated from decimal128-swift RosettaIntelMaps.swift (do not hand-edit the
// tables -- regenerate from that source to avoid transcription drift).

// Coarse width/format pre-filter: a corpus token survives to the partition only
// if it is a decimal128 ("bid128_") operation.
bool intel_inScope(const char *op);

// Conscious INCLUDE: bid128_ operator -> the CanonicalOp (stage-2 dispatch key),
// or -1 if not in the include map.
int intel_includeOp(const char *op);

// Conscious EXCLUDE: true iff op is in the exclude blacklist (out of scope, with
// a documented reason in the Swift source).
bool intel_isExcluded(const char *op);

#endif
