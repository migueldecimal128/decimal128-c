// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHADD_H
#define DECIMAL128C_CORE_D128ARITHADD_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754 decimal128 add. d128_add_rnd_ctxnull is the general body; the _tte
// (bare tiesToEven), _rnd, and _ctx forms are thin specializations.

D128 d128_add_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_add_tte(D128 x, D128 y);
D128 d128_add_rnd(D128 x, D128 y, Round rnd);
D128 d128_add_ctx(D128 x, D128 y, Context *ctx);

// Shared aligned Fnz+Fnz add core. Subtract delegates here via
// subtract(x, y) = add(x, negate(y)) for the aligned magnitude-add subcase, so
// this must be visible across the Add/Sub file boundary (module-internal).
D128 addFnzFnz_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

// Shared with fma: scale x's coefficient down toward otherExp using available
// precision headroom, exactly (numerically unchanged). Returns x unchanged when
// no headroom or otherExp >= qExp(x).
D128 preferMinimumQExp_exact(D128 x, int otherExp);

#endif
