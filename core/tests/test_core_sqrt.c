// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

#include "U256Sqrt.h"

// Phase F: isqrtFloor (the exact integer floor square root over U256 behind
// d128_sqrt) against GMP's mpz_sqrt, over the 75-76 digit radicand range the
// sqrt magnitude path produces. The double-seeded Newton + bidirectional pin is
// subtle, so it gets a big-integer oracle (the corpus covers rounding).
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

static void mpz_set_u256(mpz_t z, int64_t d0, int64_t d1, int64_t d2, int64_t d3) {
    mpz_t t;
    mpz_init(t);
    mpz_set_ui(z, (uint64_t)d3);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d2);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d1);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d0);
    mpz_add(z, z, t);
    mpz_clear(t);
}

static uint64_t rng = 0x9E3779B97F4A7C15ULL;
static uint64_t nextRand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

int main(void) {
    mpz_t ten, lo, hi, R, s, sgot, ssq, splus, spsq;
    mpz_inits(ten, lo, hi, R, s, sgot, ssq, splus, spsq, NULL);
    mpz_set_ui(ten, 10);
    mpz_pow_ui(lo, ten, 75); // radicand in [10^75, 10^76)
    mpz_pow_ui(hi, ten, 76);

    for (int it = 0; it < 50000; it++) {
        // Random R uniformly in [10^75, 10^76).
        int64_t d[4] = {(int64_t)nextRand(), (int64_t)nextRand(), (int64_t)nextRand(),
                        (int64_t)(nextRand() & 0x0FFFFFFFFFFFFFFFULL)};
        mpz_set_u256(R, d[0], d[1], d[2], d[3]);
        mpz_sub(R, R, lo);
        mpz_mod(R, R, hi); // keep < 10^76 (R may dip below 10^75; fine)
        mpz_add(R, R, lo); // now in [10^75, 2*10^76); clamp:
        mpz_mod(R, R, hi);
        if (mpz_cmp(R, lo) < 0) { mpz_add(R, R, lo); }

        int64_t rl[4];
        {
            mpz_t t;
            mpz_init_set(t, R);
            for (int i = 0; i < 4; i++) {
                rl[i] = (int64_t)mpz_get_ui(t);
                mpz_fdiv_q_2exp(t, t, 64);
            }
            mpz_clear(t);
        }
        U256 Rv = {.dw0 = rl[0], .dw1 = rl[1], .dw2 = rl[2], .dw3 = rl[3]};

        U256 sv = isqrtFloor(Rv);
        int64_t sl[4] = {sv.dw0, sv.dw1, sv.dw2, sv.dw3};
        mpz_set_u256(sgot, sl[0], sl[1], sl[2], sl[3]);

        mpz_sqrt(s, R); // floor sqrt
        if (mpz_cmp(sgot, s) != 0) {
            // Also report the invariant directly for diagnostics.
            mpz_mul(ssq, sgot, sgot);
            mpz_add_ui(splus, sgot, 1);
            mpz_mul(spsq, splus, splus);
            CHECK(0, "isqrtFloor mismatch at it=%d: s^2<=R<(s+1)^2 = %d/%d",
                  it, mpz_cmp(ssq, R) <= 0, mpz_cmp(R, spsq) < 0);
            if (failures > 10) { break; }
        }
    }

    mpz_clears(ten, lo, hi, R, s, sgot, ssq, splus, spsq, NULL);

    if (failures == 0) {
        printf("core_sqrt: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "core_sqrt: %d failure(s)\n", failures);
    return 1;
}
