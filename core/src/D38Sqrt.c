// SPDX-License-Identifier: MIT
#include "D38Sqrt.h"

#include "D38Finalize.h" // finalize38_256
#include "U256Sqrt.h"    // sqrtFloorScaled, SqrtFloor
#include "Verify.h"

D38 d38_sqrt(D38 x) {
    if (d38_isZero(x)) {
        // sqrt(+-0) = +0 with halved exponent; the internal domain has no -0.
        U128 zero = {.dw0 = 0, .dw1 = 0};
        return d38_fromSignQExp(false, d38_qExp(x) >> 1, zero);
    }
    verify("", !d38_signFlag(x));

    SqrtFloor f = sqrtFloorScaled(d38_u128(x), d38_qExp(x), d38_digitLen(x));
    return finalize38_256(false, f.resultQExp, f.s, f.residue);
}
