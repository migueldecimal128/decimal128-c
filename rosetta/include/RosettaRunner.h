// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_RUNNER_H
#define DECIMAL128C_ROSETTA_RUNNER_H

#include "RosettaCase.h"

// Rosetta -- the runner loop (Rosetta.md §7). For each RosettaCase: build the
// op context from the canonical rounding name, dispatch to the arm, reconcile
// value-by-kind and flags-by-string. Unsupported ops (no arm yet) are counted
// as skipped. Failure diagnostics are printed to stderr (capped).
typedef struct {
    int passed;
    int failed;
    int skipped;
} RosettaOutcome;

RosettaOutcome rrun_run(const RosettaCase *cases, int n);

#endif
