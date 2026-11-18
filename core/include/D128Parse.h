// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128PARSE_H
#define DECIMAL128C_CORE_D128PARSE_H

#include <stdbool.h>

#include "Context.h"
#include "D128.h"

// Parse a decimal128 from an ASCII (NUL-terminated) string. The Swift `D128?`
// return becomes a bool result with an out-parameter (§2): true on success
// with *out set; false on syntactic failure (and INVALID_OPERATION signaled on
// a non-NULL context, matching the Swift nil-with-signal behavior).
//
// Accepts the usual decimal128 spellings: optional sign, coefficient with
// optional '.', optional 'E'/'e' exponent, '_' digit separators, and the
// non-finite words Infinity / NaN / sNaN (case-insensitive, with optional NaN
// payload digits).

// Parse a `D128`, observing parse flags on `ctx` when non-nil. `ctx == nil`
// means a quiet parse. Returns `false (no result)` on syntactic failure.
bool d128_parse_ctxnull(const char *s, Context *ctxnull, D128 *out);

// Parse a `D128` using the default decimal128 context (tiesToEven, no flag
// sink). Returns `false (no result)` on syntactic failure.
bool d128_parse(const char *s, D128 *out);

// Parse a `D128`, observing flags raised during parsing on `ctx`.
bool d128_parse_ctx(const char *s, Context *ctx, D128 *out);

// Parse, or return a quiet NaN on failure ("best effort", never `nil`).
D128 d128_parseOrNaN(const char *s);

#endif
