// SPDX-License-Identifier: MIT
#include "D38Compare.h"

#include "MulPow10.h"  // mulPow10_256_128
#include "U128Arith.h" // cmp_int_128x128
#include "U256.h"      // cmp_int_256x256

int d38_cmpMag(D38 x, D38 y) {
    int qDelta = d38_qExp(x) - d38_qExp(y);
    if (qDelta == 0) {
        return cmp_int_128x128(x.coeffLo64, x.coeffHi64, y.coeffLo64, y.coeffHi64);
    }
    U256 xAligned, yAligned;
    if (qDelta > 0) {
        xAligned = mulPow10_256_128(x.coeffLo64, x.coeffHi64, qDelta);
        U256 yc = {.dw0 = y.coeffLo64, .dw1 = y.coeffHi64, .dw2 = 0, .dw3 = 0};
        yAligned = yc;
    } else {
        U256 xc = {.dw0 = x.coeffLo64, .dw1 = x.coeffHi64, .dw2 = 0, .dw3 = 0};
        xAligned = xc;
        yAligned = mulPow10_256_128(y.coeffLo64, y.coeffHi64, -qDelta);
    }
    return cmp_int_256x256(xAligned.dw0, xAligned.dw1, xAligned.dw2, xAligned.dw3,
                           yAligned.dw0, yAligned.dw1, yAligned.dw2, yAligned.dw3);
}
