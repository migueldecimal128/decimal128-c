// SPDX-License-Identifier: MIT
#include "D38.h"

#include "D38Finalize.h" // finalize38_256
#include "U256Mul.h"     // mul_256_128x128

const D38 D38_ZERO = {.coeffLo64 = 0, .coeffHi64 = 0, .qExpAndSignBit = 0};

D38 d38_multiply(D38 x, D38 y) {
    bool zSign = d38_signFlag(x) != d38_signFlag(y);
    int zExp = d38_qExp(x) + d38_qExp(y);
    U256 u256 = mul_256_128x128(x.coeffLo64, x.coeffHi64, y.coeffLo64, y.coeffHi64);
    return finalize38_256(zSign, zExp, u256, RESIDUE_EXACT);
}

D38 d38_square(D38 x) {
    int zExp = d38_qExp(x) + d38_qExp(x);
    U256 u256 = mul_256_128x128(x.coeffLo64, x.coeffHi64, x.coeffLo64, x.coeffHi64);
    return finalize38_256(false, zExp, u256, RESIDUE_EXACT);
}

D38 d38_fromInt(int64_t n) {
    uint64_t mag = (n < 0) ? (~(uint64_t)n + 1) : (uint64_t)n; // |n|
    U128 u = {.dw0 = (int64_t)mag, .dw1 = 0};
    return d38_fromSignQExp(n < 0, 0, u);
}

void parseD38Weights(const char *const *strings, int count, D38 *out) {
    int i = 0;
    while (i < count) {
        out[i] = d38_parse(strings[i]);
        i += 1;
    }
}

void negateOddIndexed(const D38 *p, int count, D38 *out) {
    int i = 0;
    while (i < count) {
        out[i] = ((i & 1) == 0) ? p[i] : d38_negated(p[i]);
        i += 1;
    }
}
