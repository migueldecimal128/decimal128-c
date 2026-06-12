// SPDX-License-Identifier: MIT
#include <math.h> // ldexp

#include "test_util.h"
#include "U256Double.h"

static int failures = 0;

// Oracle for u256ToFloorDouble: keep the top <=53 bits, scaled by position.
static double expected_floor_double(int64_t dw0, int64_t dw1, int64_t dw2, int64_t dw3) {
    mpz_t x;
    mpz_init(x);
    mpz_set_u256v(x, dw0, dw1, dw2, dw3);
    if (mpz_sgn(x) == 0) {
        mpz_clear(x);
        return 0.0;
    }
    int bitLen = (int)mpz_sizeinbase(x, 2);
    int hiBitIndex = (bitLen > 53) ? (bitLen - 53) : 0;
    mpz_fdiv_q_2exp(x, x, (mp_bitcnt_t)hiBitIndex); // top <=53 bits
    double top = (double)(uint64_t)mpz_get_ui(x);
    mpz_clear(x);
    return ldexp(top, hiBitIndex);
}

int main(void) {
    static const int64_t V[][4] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0x1FFFFFFFFFFFFF, 0, 0, 0},   // 2^53 - 1 (largest exact-in-double)
        {0x20000000000000, 0, 0, 0},   // 2^53
        {-1, 0, 0, 0},                 // 2^64 - 1
        {0, 1, 0, 0},                  // 2^64
        {0x123456789ABCDEF0, 0x0FEDCBA987654321, 0, 0},
        {-1, -1, 0, 0},                // 2^128 - 1
        {0x1111222233334444, 0x5555666677778888, 0x1, 0},
        {-1, -1, -1, -1},              // 2^256 - 1
    };
    int n = (int)(sizeof(V) / sizeof(V[0]));
    for (int i = 0; i < n; i++) {
        U256 x = {V[i][0], V[i][1], V[i][2], V[i][3]};
        double got = u256ToFloorDouble(x);
        double want = expected_floor_double(V[i][0], V[i][1], V[i][2], V[i][3]);
        CHECK(got == want, "u256ToFloorDouble[%d]: got %a want %a", i, got, want);
    }

    // u128FromDouble: trunc(d) into a 128-bit integer (d finite, >= 0).
    mpz_t e;
    mpz_init(e);
    // fractional/small cases
    static const double small[] = {0.0, 0.5, 0.999, 1.0, 1.9, 2.5, 9.0, 10.0, 1234567.0};
    for (int i = 0; i < (int)(sizeof(small) / sizeof(small[0])); i++) {
        double d = small[i];
        U128 got = u128FromDouble(d);
        int64_t lim[2];
        mpz_set_d(e, d); // truncates toward zero
        mpz_get_limbs(e, lim, 2);
        CHECK(got.dw0 == lim[0] && got.dw1 == lim[1], "u128FromDouble(%g)", d);
    }
    // powers of two and scaled values up to ~2^110 (within U128, within contract)
    for (int k = 0; k <= 110; k++) {
        double d = ldexp(1.0, k);
        U128 got = u128FromDouble(d);
        int64_t lim[2];
        mpz_set_d(e, d);
        mpz_get_limbs(e, lim, 2);
        CHECK(got.dw0 == lim[0] && got.dw1 == lim[1], "u128FromDouble(2^%d)", k);

        double d2 = ldexp(1.5, k); // a value with a fractional mantissa bit
        U128 got2 = u128FromDouble(d2);
        mpz_set_d(e, d2);
        mpz_get_limbs(e, lim, 2);
        CHECK(got2.dw0 == lim[0] && got2.dw1 == lim[1], "u128FromDouble(1.5*2^%d)", k);
    }
    mpz_clear(e);

    if (failures == 0) {
        printf("u256double: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "u256double: %d failure(s)\n", failures);
    return 1;
}
