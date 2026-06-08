// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_TEST_UTIL_H
#define DECIMAL128C_TEST_UTIL_H

#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

// Minimal harness. Each test .c defines `static int failures = 0;`; CHECK
// increments it and reports. main returns `failures != 0` (CTest keys on it).
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

// Set an mpz to the unsigned value of a single limb (LP64: unsigned long = 64).
static inline void mpz_set_u64v(mpz_t z, int64_t v) {
    mpz_set_ui(z, (unsigned long)(uint64_t)v);
}

// Set an mpz to the unsigned 128-bit value of two ascending limbs.
static inline void mpz_set_u128v(mpz_t z, int64_t dw0, int64_t dw1) {
    mpz_t lo;
    mpz_init(lo);
    mpz_set_ui(z, (unsigned long)(uint64_t)dw1);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(lo, (unsigned long)(uint64_t)dw0);
    mpz_add(z, z, lo);
    mpz_clear(lo);
}

// Set an mpz to the unsigned 256-bit value of four ascending limbs.
static inline void mpz_set_u256v(mpz_t z, int64_t dw0, int64_t dw1, int64_t dw2, int64_t dw3) {
    mpz_t t;
    mpz_init(t);
    mpz_set_ui(z, (unsigned long)(uint64_t)dw3);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw2);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw1);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw0);
    mpz_add(z, z, t);
    mpz_clear(t);
}

#endif
