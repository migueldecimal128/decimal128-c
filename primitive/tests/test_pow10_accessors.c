// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "PrimitiveTables.h"
#include "U128Arith.h" // fromLoHi/add/sub_128_128x128

static int failures = 0;

int main(void) {
    mpz_t E, G;
    mpz_inits(E, G, NULL);

    // pow10Dw0/Dw1(p) must read POW10[(p<<1)|{0,1}] and reconstruct 10^p.
    for (int p = 0; p <= 38; p++) {
        int i = p << 1;
        CHECK(pow10Dw0(p) == POW10[i], "pow10Dw0(%d)", p);
        CHECK(pow10Dw1(p) == POW10[i | 1], "pow10Dw1(%d)", p);
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u128v(G, pow10Dw0(p), pow10Dw1(p));
        CHECK(mpz_cmp(E, G) == 0, "pow10 value %d", p);
    }

    // POW10_BCE masking: index wraps mod 64, so pow10Dw0(p) == pow10Dw0(p&0x3F).
    CHECK(pow10Dw0(64) == pow10Dw0(0), "pow10Dw0 BCE wrap 64");
    CHECK(pow10Dw1(64 + 19) == pow10Dw1(19), "pow10Dw1 BCE wrap 83");

    // pow10_256Dw0..3(i) must read POW10_256[(i<<2)|{0..3}] and reconstruct 10^(39+i).
    for (int i = 0; i <= 38; i++) {
        int b = i << 2;
        CHECK(pow10_256Dw0(i) == POW10_256[b], "pow10_256Dw0(%d)", i);
        CHECK(pow10_256Dw1(i) == POW10_256[b | 1], "pow10_256Dw1(%d)", i);
        CHECK(pow10_256Dw2(i) == POW10_256[b | 2], "pow10_256Dw2(%d)", i);
        CHECK(pow10_256Dw3(i) == POW10_256[b | 3], "pow10_256Dw3(%d)", i);
        mpz_ui_pow_ui(E, 10, (unsigned long)(39 + i));
        mpz_set_u256v(G, pow10_256Dw0(i), pow10_256Dw1(i), pow10_256Dw2(i), pow10_256Dw3(i));
        CHECK(mpz_cmp(E, G) == 0, "pow10_256 value %d", 39 + i);
    }

    // isLt/isGe_pow10_34 boundary: 10^34 - 1 (LT), 10^34 (GE), 10^34 + 1 (GE).
    int64_t b34lo = pow10Dw0(34), b34hi = pow10Dw1(34);
    U128 atBound = fromLoHi_128_64x64(b34lo, b34hi);
    U128 below = sub_128_128x128(atBound.dw0, atBound.dw1, 1, 0);
    U128 above = add_128_128x128(atBound.dw0, atBound.dw1, 1, 0);

    CHECK(isLt_pow10_34_bool_128(0, 0), "isLt(0)");
    CHECK(!isGe_pow10_34_bool_128(0, 0), "isGe(0)");
    CHECK(isLt_pow10_34_bool_128(below.dw0, below.dw1), "isLt(10^34-1)");
    CHECK(!isGe_pow10_34_bool_128(below.dw0, below.dw1), "isGe(10^34-1)");
    CHECK(!isLt_pow10_34_bool_128(atBound.dw0, atBound.dw1), "isLt(10^34)");
    CHECK(isGe_pow10_34_bool_128(atBound.dw0, atBound.dw1), "isGe(10^34)");
    CHECK(!isLt_pow10_34_bool_128(above.dw0, above.dw1), "isLt(10^34+1)");
    CHECK(isGe_pow10_34_bool_128(above.dw0, above.dw1), "isGe(10^34+1)");

    mpz_clears(E, G, NULL);
    if (failures == 0) {
        printf("pow10_accessors: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "pow10_accessors: %d failure(s)\n", failures);
    return 1;
}
