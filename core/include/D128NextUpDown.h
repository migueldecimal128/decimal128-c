// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128NEXTUPDOWN_H
#define DECIMAL128C_CORE_D128NEXTUPDOWN_H

#include "Context.h"
#include "D128.h"

// IEEE 754-2019 Section 5.3.1 nextUp / nextDown: the immediately larger /
// smaller representable value. (max/minFiniteMagnitude live in Finalize.)

D128 d128_nextUp_ctxnull(D128 x, Context *ctxnull);
D128 d128_nextDown_ctxnull(D128 x, Context *ctxnull);

#endif
