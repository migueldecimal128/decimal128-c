// SPDX-License-Identifier: MIT
//
// D48 primitives (D48CWorkOrder.md Phase 1) against the GMP big-integer oracle,
// ported from Swift TestU320: U192/U320 arithmetic, the width-aware power-of-ten
// helpers for every k = 0..96 (including each width-class boundary 19/20,
// 38/39, 57/58, 77/78), the recipmul divPow10-320 kernel, the 320÷160 MG
// divide (with the crafted add-back / all-ones-limb cases) and isqrt_320.
// Built twice: native and the `_synth` twin (DECIMAL128C_FORCE_SYNTH128).
#include "test_util.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "DivPow10RecipMul320.h"
#include "U320.h"
#include "U320DivMG.h"
#include "U320Isqrt.h"
#include "U320Mul.h"
#include "U320Pow10.h"

static int failures = 0;

// SplitMix64: deterministic, so a failure reproduces.
static uint64_t sm_state;
static void sm_seed(uint64_t s) { sm_state = s; }
static uint64_t sm_next(void) {
    sm_state += 0x9E3779B97F4A7C15ULL;
    uint64_t z = sm_state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// MARK: - mpz <-> U320

static void mpz_set_u320(mpz_t z, U320 x) {
    int64_t w[5] = {x.dw0, x.dw1, x.dw2, x.dw3, x.dw4};
    mpz_set_ui(z, 0);
    for (int i = 4; i >= 0; i--) {
        mpz_mul_2exp(z, z, 64);
        mpz_add_ui(z, z, (unsigned long)(uint64_t)w[i]);
    }
}

static void mpz_set_u192(mpz_t z, U192 x) { mpz_set_u320(z, u320_fromU192(x)); }

static U320 u320_of(const mpz_t z) {
    if ((mpz_sgn(z) < 0) || (mpz_sizeinbase(z, 2) > 320)) {
        fprintf(stderr, "u320_of: out of range\n");
        exit(2);
    }
    int64_t w[5];
    mpz_t t;
    mpz_init_set(t, z);
    mpz_get_limbs(t, w, 5);
    mpz_clear(t);
    U320 r = {.dw0 = w[0], .dw1 = w[1], .dw2 = w[2], .dw3 = w[3], .dw4 = w[4]};
    return r;
}

static U192 u192_of(const mpz_t z) { return u320_toU192(u320_of(z)); }

static int bitlen(const mpz_t z) { return (mpz_sgn(z) == 0) ? 0 : (int)mpz_sizeinbase(z, 2); }

// A uniformly random value of exactly `bits` bits (bits >= 1), or 0 for bits 0.
static void randomBits(mpz_t out, int bits) {
    mpz_set_ui(out, 0);
    if (bits == 0) { return; }
    int have = 0;
    while (have < bits) {
        mpz_mul_2exp(out, out, 64);
        mpz_add_ui(out, out, (unsigned long)sm_next());
        have += 64;
    }
    mpz_fdiv_q_2exp(out, out, (unsigned long)(have - bits));
    mpz_setbit(out, (unsigned long)(bits - 1));
}

// A random value below `max` (max > 0).
static void randomBelow(mpz_t out, const mpz_t max) {
    randomBits(out, bitlen(max) + 64);
    mpz_mod(out, out, max);
}

static void ten(mpz_t out, int k) { mpz_ui_pow_ui(out, 10, (unsigned long)k); }

// Residue of r against a general divisor d (any parity).
static int expectedResidue(const mpz_t r, const mpz_t d) {
    if (mpz_sgn(r) == 0) { return RESIDUE_EXACT; }
    mpz_t t;
    mpz_init(t);
    mpz_mul_2exp(t, r, 1);
    int c = mpz_cmp(t, d);
    mpz_clear(t);
    return (c < 0) ? RESIDUE_LT_HALF : (c == 0) ? RESIDUE_HALF : RESIDUE_GT_HALF;
}

static int sgn(int c) { return (c > 0) - (c < 0); }

// Fails with the operands printed.
#define CHECK_EQ_MPZ(got, want, fmt, ...)                                       \
    do {                                                                        \
        if (mpz_cmp((got), (want)) != 0) {                                      \
            failures++;                                                         \
            gmp_fprintf(stderr, "FAIL %s:%d: got %Zd want %Zd: " fmt "\n",      \
                        __FILE__, __LINE__, (got), (want), __VA_ARGS__);        \
        }                                                                       \
    } while (0)

static mpz_t TWO320, POW10_96;

// MARK: - arithmetic

static void test_addSubShiftsCompare(void) {
    sm_seed(1);
    mpz_t a, b, hi, lo, want, got, t;
    mpz_inits(a, b, hi, lo, want, got, t, NULL);
    for (int it = 0; it < 5000; it++) {
        randomBits(a, (int)(sm_next() % 320));
        randomBits(b, (int)(sm_next() % 320));
        if (mpz_cmp(a, b) >= 0) { mpz_set(hi, a); mpz_set(lo, b); } else { mpz_set(hi, b); mpz_set(lo, a); }
        mpz_add(want, hi, lo);
        if (mpz_cmp(want, TWO320) < 0) {
            mpz_set_u320(got, add_320_320x320(u320_of(hi), u320_of(lo)));
            CHECK_EQ_MPZ(got, want, "add it=%d", it);
        }
        mpz_sub(want, hi, lo);
        mpz_set_u320(got, sub_320_320x320(u320_of(hi), u320_of(lo)));
        CHECK_EQ_MPZ(got, want, "sub it=%d", it);
        CHECK(cmp_int_320x320(u320_of(a), u320_of(b)) == sgn(mpz_cmp(a, b)), "cmp it=%d", it);
        CHECK(bitLen_int_320(u320_of(a)) == bitlen(a), "bitLen it=%d", it);
        int n = (int)(sm_next() % 320);
        mpz_fdiv_q_2exp(want, a, (unsigned long)n);
        mpz_set_u320(got, shr_320_320(u320_of(a), n));
        CHECK_EQ_MPZ(got, want, "shr n=%d", n);
        if (bitlen(a) + n <= 320) {
            mpz_mul_2exp(want, a, (unsigned long)n);
            mpz_set_u320(got, shl_320_320(u320_of(a), n));
            CHECK_EQ_MPZ(got, want, "shl n=%d", n);
        }
        int low = (int)(sm_next() % 321);
        mpz_fdiv_r_2exp(t, a, (unsigned long)low);
        CHECK(lowBitsNonZero_320(u320_of(a), low) == ((mpz_sgn(t) != 0) && (low > 0)), "lowBitsNonZero n=%d", low);
    }
    mpz_clears(a, b, hi, lo, want, got, t, NULL);
}

static void test_multiplies(void) {
    sm_seed(2);
    mpz_t a, b, want, got, t, all1, all1w;
    mpz_inits(a, b, want, got, t, all1, all1w, NULL);
    mpz_set_ui(all1, 1);
    mpz_mul_2exp(all1, all1, 160);
    mpz_sub_ui(all1, all1, 1);
    mpz_sub_ui(all1w, TWO320, 1);
    for (int it = -3; it < 4000; it++) {
        if (it == -3) { mpz_set(a, all1); mpz_set(b, all1); }
        else if (it == -2) { mpz_set_ui(a, 0); mpz_set(b, all1); }
        else if (it == -1) { mpz_set_ui(a, 1); mpz_set(b, all1); }
        else { randomBits(a, (int)(sm_next() % 161)); randomBits(b, (int)(sm_next() % 161)); }
        mpz_mul(want, a, b);
        mpz_set_u320(got, mul_320_192x192(u192_of(a), u192_of(b)));
        CHECK_EQ_MPZ(got, want, "mul_320_192x192 it=%d", it);
    }
    for (int it = -3; it < 4000; it++) {
        if (it == -3) { mpz_set(a, all1w); mpz_set(b, all1w); }
        else if (it == -2) { mpz_set(a, all1w); mpz_set_ui(b, 1); }
        else if (it == -1) { mpz_set_ui(a, 0); mpz_set(b, all1w); }
        else { randomBits(a, (int)(sm_next() % 321)); randomBits(b, (int)(sm_next() % 321)); }
        mpz_mul(want, a, b);
        U640 p = mulWide_640_320x320(u320_of(a), u320_of(b));
        mpz_set_u320(got, p.hi);
        mpz_mul_2exp(got, got, 320);
        mpz_set_u320(t, p.lo);
        mpz_add(got, got, t);
        CHECK_EQ_MPZ(got, want, "mulWide_640_320x320 it=%d", it);
    }
    // mul_320_320x64 (exp's n * ln10): random x times a one-limb y that fits.
    for (int it = 0; it < 4000; it++) {
        int64_t y = (int64_t)(sm_next() >> (sm_next() % 64));
        if (it % 50 == 0) { y = 0; }
        randomBits(a, (int)(sm_next() % 257));
        mpz_set_ui(b, (unsigned long)(uint64_t)y);
        mpz_mul(want, a, b);
        if (mpz_cmp(want, TWO320) >= 0) { continue; }
        mpz_set_u320(got, mul_320_320x64(u320_of(a), y));
        CHECK_EQ_MPZ(got, want, "mul_320_320x64 it=%d", it);
    }
    mpz_clears(a, b, want, got, t, all1, all1w, NULL);
}

// MARK: - powers of ten, every k

static void test_mulPow10EveryKAndWidthClass(void) {
    sm_seed(3);
    static const int widths[] = {1, 63, 64, 65, 127, 128, 129, 160, 191, 192, 193, 255, 256, 257};
    mpz_t p, maxX, x, want, got, t;
    mpz_inits(p, maxX, x, want, got, t, NULL);
    for (int k = 0; k <= 96; k++) {
        ten(p, k);
        mpz_set_u320(got, mulPow10_320(u320_fromDw0(1), k));
        CHECK_EQ_MPZ(got, p, "10^%d", k);
        // The largest x whose product still fits, and random x below it, of every
        // limb length that fits.
        mpz_sub_ui(maxX, TWO320, 1);
        mpz_fdiv_q(maxX, maxX, p);
        int nx = 4 + 60 + (int)(sizeof widths / sizeof widths[0]);
        for (int i = 0; i < nx; i++) {
            if (i == 0) { mpz_set_ui(x, 0); }
            else if (i == 1) { mpz_set_ui(x, 1); }
            else if (i == 2) { mpz_set(x, maxX); }
            else if (i == 3) { mpz_fdiv_q_ui(x, maxX, 10); }
            else if (i < 64) { mpz_add_ui(t, maxX, 1); randomBelow(x, t); }
            else {
                int bits = widths[i - 64];
                if (bits > bitlen(maxX)) { continue; }
                randomBits(x, bits);
                if (mpz_cmp(x, maxX) > 0) { continue; }
            }
            mpz_mul(want, x, p);
            mpz_set_u320(got, mulPow10_320(u320_of(x), k));
            CHECK_EQ_MPZ(got, want, "mulPow10 k=%d i=%d", k, i);
        }
    }
    mpz_clears(p, maxX, x, want, got, t, NULL);
}

static void test_digitLenAndComparesEveryK(void) {
    sm_seed(4);
    static const int widths[] = {65, 129, 193, 257, 320};
    mpz_t p, t, x;
    mpz_inits(p, t, x, NULL);
    CHECK(digitLen_320(u320_fromDw0(0)) == 0, "digitLen(0)");
    for (int k = 0; k <= 96; k++) {
        ten(p, k);
        CHECK(digitLen_320(u320_of(p)) == k + 1, "digitLen 10^%d", k);
        if (k > 0) {
            mpz_sub_ui(t, p, 1);
            CHECK(digitLen_320(u320_of(t)) == k, "digitLen 10^%d-1", k);
            CHECK(cmp_int_320_pow10(u320_of(t), k) == -1, "cmp 10^%d-1", k);
        }
        CHECK(cmp_int_320_pow10(u320_of(p), k) == 0, "cmp 10^%d", k);
        mpz_add_ui(t, p, 1);
        CHECK(cmp_int_320_pow10(u320_of(t), k) == 1, "cmp 10^%d+1", k);
        // A value above 10^k whose extra width sits in limbs 10^k doesn't use.
        for (size_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
            if (widths[i] <= bitlen(p)) { continue; }
            randomBits(x, widths[i]);
            CHECK(cmp_int_320_pow10(u320_of(x), k) == 1, "cmp wide k=%d bits=%d", k, widths[i]);
        }
    }
    for (int it = 0; it < 5000; it++) {
        randomBits(x, (int)(sm_next() % 321));
        int want = 0;
        if (mpz_sgn(x) != 0) {
            char *s = mpz_get_str(NULL, 10, x);
            want = (int)strlen(s);
            free(s);
        }
        CHECK(digitLen_320(u320_of(x)) == want, "digitLen it=%d", it);
    }
    mpz_sub_ui(t, TWO320, 1);
    CHECK(digitLen_320(u320_of(t)) == 97, "digitLen 2^320-1");
    mpz_clears(p, t, x, NULL);
}

static void test_residuesAgainstPow10AndDivisor(void) {
    sm_seed(5);
    mpz_t d, r, half;
    mpz_inits(d, r, half, NULL);
    for (int p = 0; p <= 48; p++) {
        ten(d, p);
        mpz_fdiv_q_2exp(half, d, 1);
        for (int i = 0; i < 56; i++) {
            if (i == 0) { mpz_set_ui(r, 0); }
            else if (i == 1) { mpz_sub_ui(r, d, 1); }
            else if (i < 6) {
                if (p == 0) { continue; }
                if (i == 2) { mpz_set_ui(r, 1); }
                else if (i == 3) { mpz_sub_ui(r, half, 1); }
                else if (i == 4) { mpz_set(r, half); }
                else { mpz_add_ui(r, half, 1); }
            } else { randomBelow(r, d); }
            if (mpz_cmp(r, d) >= 0) { continue; }
            CHECK(residueFromRemainderPow10_320(u320_of(r), p) == expectedResidue(r, d), "pow10 p=%d i=%d", p, i);
        }
    }
    for (int it = 0; it < 5000; it++) {
        randomBits(d, (int)(sm_next() % 318) + 1);
        randomBelow(r, d);
        if (sm_next() % 4 == 0) { mpz_fdiv_q_2exp(r, d, 1); }
        CHECK(residueFromRemainderDivisor_320(u320_of(r), u320_of(d)) == expectedResidue(r, d), "divisor it=%d", it);
    }
    mpz_clears(d, r, half, NULL);
}

// MARK: - recipmul divPow10-320

// Candidates outside the kernel's contract (x < 10^96) are skipped, as Swift's
// test filters them.
static void checkDivPow10(const mpz_t x, int k) {
    if ((mpz_sgn(x) < 0) || (mpz_cmp(x, POW10_96) >= 0)) { return; }
    mpz_t d, q, r, got;
    mpz_inits(d, q, r, got, NULL);
    ten(d, k);
    mpz_fdiv_qr(q, r, x, d);
    Quot320Residue g = divPow10_q320res_320_recipmul(u320_of(x), k);
    mpz_set_u320(got, quot320Residue_quot(g));
    CHECK_EQ_MPZ(got, q, "recipmul quot k=%d", k);
    if (g.residue != expectedResidue(r, d)) {
        failures++;
        gmp_fprintf(stderr, "FAIL recipmul residue x=%Zd k=%d got %d\n", x, k, g.residue);
    }
    mpz_clears(d, q, r, got, NULL);
}

static void test_recipmulBoundaryAndRandomEveryK(void) {
    sm_seed(6);
    mpz_t xHi, d, half, x, b, t;
    mpz_inits(xHi, d, half, x, b, t, NULL);
    mpz_sub_ui(xHi, POW10_96, 1);
    for (int k = 1; k <= 96; k++) {
        ten(d, k);
        mpz_fdiv_q_2exp(half, d, 1);
        mpz_set_ui(x, 0); checkDivPow10(x, k);
        mpz_set_ui(x, 1); checkDivPow10(x, k);
        mpz_sub_ui(x, d, 1); checkDivPow10(x, k);
        checkDivPow10(d, k);
        mpz_add_ui(x, d, 1); checkDivPow10(x, k);
        checkDivPow10(half, k);
        mpz_add_ui(x, half, 1); checkDivPow10(x, k);
        checkDivPow10(xHi, k);
        mpz_sub_ui(x, xHi, 1); checkDivPow10(x, k);
        mpz_sub(x, xHi, half); checkDivPow10(x, k);
        for (int i = 0; i < 40; i++) {
            ten(t, 96 - k);
            randomBelow(b, t);
            mpz_mul(x, b, d); checkDivPow10(x, k);                              // b*d
            mpz_add(x, x, half); checkDivPow10(x, k);                           // + half
            mpz_sub_ui(t, x, 1); checkDivPow10(t, k);                           // + half - 1
            mpz_add_ui(t, x, 1); if (mpz_cmp(t, xHi) <= 0) { checkDivPow10(t, k); } // + half + 1
            mpz_mul(x, b, d); mpz_add(x, x, d); mpz_sub_ui(x, x, 1); checkDivPow10(x, k); // + d - 1
        }
        for (int i = 0; i < 200; i++) {
            randomBelow(x, POW10_96);
            checkDivPow10(x, k);
        }
    }
    mpz_clears(xHi, d, half, x, b, t, NULL);
}

// A remainder of 2^j, j < k - 1, lies wholly in the bits the kernel strips, so
// only the sticky bit distinguishes it from an exact quotient.
static void test_recipmulStrippedBitsSticky(void) {
    mpz_t d, base, x;
    mpz_inits(d, base, x, NULL);
    const unsigned long cfs[] = {0, 1, 7, 12345};
    for (int k = 2; k <= 96; k++) {
        ten(d, k);
        for (int c = 0; c < 4; c++) {
            mpz_mul_ui(base, d, cfs[c]);
            for (int j = 0; j < k - 1; j++) {
                mpz_set_ui(x, 1);
                mpz_mul_2exp(x, x, (unsigned long)j);
                mpz_add(x, x, base);
                checkDivPow10(x, k); // skips x >= 10^96
            }
        }
    }
    mpz_clears(d, base, x, NULL);
}

static void test_divPow10Wrappers(void) {
    mpz_t t;
    mpz_init(t);
    mpz_sub_ui(t, POW10_96, 1);
    U320 x = u320_of(t);
    Quot320Residue g = divPow10_q320res(x, 0);
    CHECK(cmp_int_320x320(quot320Residue_quot(g), x) == 0, "k=0 quot");
    CHECK(g.residue == RESIDUE_EXACT, "k=0 residue");
    Quot320Residue far = divPow10_checked_q320res(x, 200);
    CHECK(isZero_bool_320(quot320Residue_quot(far)) && (far.residue == RESIDUE_LT_HALF), "k=200");
    CHECK(divPow10_checked_q320res(u320_fromDw0(0), 200).residue == RESIDUE_EXACT, "0, k=200");
    CHECK(divPow10_checked_q320res(x, 96).residue == RESIDUE_GT_HALF, "k=96");
    CHECK(divPow10_q320res(u320_fromDw0(1250), 2).residue == RESIDUE_HALF, "1250/100");
    // The fixed-k entry points agree with the general kernel.
    sm_seed(48);
    for (int it = 0; it < 3000; it++) {
        randomBelow(t, POW10_96);
        U320 v = u320_of(t);
        static const int ks[3] = {48, 47, 1};
        for (int i = 0; i < 3; i++) {
            Quot320Residue want = divPow10_q320res_320_recipmul(v, ks[i]);
            Quot320Residue got = (i == 0) ? divPow10_q320res_320_recipmul_48(v)
                               : (i == 1) ? divPow10_q320res_320_recipmul_47(v)
                                          : divPow10_q320res_320_recipmul_1(v);
            CHECK((cmp_int_320x320(quot320Residue_quot(got), quot320Residue_quot(want)) == 0) &&
                      (got.residue == want.residue),
                  "fixed-k %d it=%d", ks[i], it);
        }
    }
    mpz_clear(t);
}

// MARK: - 320 ÷ 160 MG divide

static void checkDiv(const mpz_t x, const mpz_t y) {
    mpz_t q, r, got;
    mpz_inits(q, r, got, NULL);
    mpz_fdiv_qr(q, r, x, y);
    Quot320Rem160 g = divRem_320_160_mg(u320_of(x), u192_of(y));
    mpz_set_u320(got, quot320Rem160_quot(g));
    if (mpz_cmp(got, q) != 0) {
        failures++;
        gmp_fprintf(stderr, "FAIL divRem quot x=%Zd y=%Zd\n", x, y);
    }
    mpz_set_u192(got, quot320Rem160_rem(g));
    if (mpz_cmp(got, r) != 0) {
        failures++;
        gmp_fprintf(stderr, "FAIL divRem rem x=%Zd y=%Zd\n", x, y);
    }
    mpz_clears(q, r, got, NULL);
}

static void test_divRem320_160Random(void) {
    sm_seed(160);
    static const uint64_t ones[5] = {0, 1, UINT64_MAX, UINT64_MAX - 1, (uint64_t)1 << 63};
    mpz_t y, qv, r, prod, x, t;
    mpz_inits(y, qv, r, prod, x, t, NULL);
    for (int it = 0; it < 6000; it++) {
        // randomBits sets the top bit, so every y is exactly `bits` wide; bits
        // that are multiples of 64 give a top limb with its top bit set.
        randomBits(y, (int)(sm_next() % 160) + 1);
        // Quotients with all-ones / boundary limbs drive the add-back and the
        // n2:n1 == d1:d0 paths.
        mpz_set_ui(qv, 0);
        for (int i = 0; i < 5; i++) {
            uint64_t l = ((sm_next() & 1) == 0) ? ones[sm_next() % 5] : sm_next();
            mpz_mul_2exp(qv, qv, 64);
            mpz_add_ui(qv, qv, (unsigned long)l);
        }
        randomBelow(r, y);
        mpz_mul(prod, qv, y);
        mpz_add(prod, prod, r);
        if (mpz_cmp(prod, TWO320) < 0) { checkDiv(prod, y); }
        randomBits(x, (int)(sm_next() % 320) + 1);
        checkDiv(x, y);
        randomBits(t, (int)(sm_next() % 160) + 1);
        mpz_mul(x, y, t);
        if (mpz_cmp(x, TWO320) < 0) { checkDiv(x, y); }
    }
    mpz_sub_ui(x, TWO320, 1);
    mpz_set_ui(y, 1);
    mpz_mul_2exp(y, y, 160);
    mpz_sub_ui(y, y, 1);
    checkDiv(x, y);
    mpz_set_ui(y, 1);
    checkDiv(x, y);
    mpz_set_ui(x, 0);
    mpz_set_ui(y, 7);
    checkDiv(x, y);
    mpz_clears(y, qv, r, prod, x, t, NULL);
}

// The add-back and the n2:n1 == d1:d0 paths need a three-limb divisor (129-160
// bits) and numerators random inputs reach with probability ~2^-63, so build
// them in normalized space: yn has its top bit set and `shift` zero low bits
// (ported from Swift / Zig).
static void test_divRem320_160AddBackAndAllOnesLimb(void) {
    sm_seed(3);
    int addBack = 0, allOnes = 0;
    mpz_t two64, yn, y, top, xn, q, t, lowLimb, epsRange, eps, xs;
    mpz_inits(two64, yn, y, top, xn, q, t, lowLimb, epsRange, eps, xs, NULL);
    mpz_set_ui(two64, 1);
    mpz_mul_2exp(two64, two64, 64);
    for (int it = 0; it < 20000; it++) {
        int bits = 129 + (int)(sm_next() % 32);
        int shift = 192 - bits; // 32..63
        randomBits(yn, 192);    // top bit set
        mpz_fdiv_r_2exp(t, yn, (unsigned long)shift);
        mpz_sub(yn, yn, t);     // clear the low `shift` bits
        mpz_fdiv_q_2exp(y, yn, (unsigned long)shift);
        mpz_fdiv_r(t, yn, two64);
        mpz_sub(top, yn, t);    // the two limbs DIV3BY2 sees
        if (it % 2 == 0) {
            // Exact multiple of the top limbs + a small tail: the estimate is one
            // too large once the low limb is subtracted.
            randomBits(q, 128);
            mpz_fdiv_q_2exp(q, q, (unsigned long)(sm_next() % 64));
            mpz_mul(xn, q, top);
            mpz_add_ui(xn, xn, (unsigned long)sm_next());
            addBack++;
        } else {
            // Remainder = yn - eps (eps below the low limb) brought down one limb:
            // its top two limbs equal the divisor's.
            mpz_fdiv_r(lowLimb, yn, two64);
            mpz_fdiv_q_2exp(epsRange, lowLimb, (unsigned long)shift);
            if (mpz_sgn(epsRange) > 0) { randomBelow(eps, epsRange); } else { mpz_set_ui(eps, 0); }
            mpz_mul_2exp(eps, eps, (unsigned long)shift);
            mpz_sub(xn, yn, eps);
            mpz_mul_2exp(xn, xn, 64);
            mpz_add_ui(xn, xn, (unsigned long)sm_next());
            mpz_mul_2exp(t, yn, 128);
            mpz_mul_ui(t, t, (unsigned long)(sm_next() & 0xFF));
            mpz_add(xn, xn, t);
            allOnes++;
        }
        mpz_fdiv_r_2exp(t, xn, (unsigned long)shift);
        mpz_sub(xn, xn, t);     // clear the low `shift` bits
        mpz_fdiv_q_2exp(xs, xn, (unsigned long)shift);
        if (mpz_cmp(xs, TWO320) >= 0) { continue; }
        checkDiv(xs, y);
    }
    CHECK((addBack > 0) && (allOnes > 0), "crafted cases ran");
    mpz_clears(two64, yn, y, top, xn, q, t, lowLimb, epsRange, eps, xs, NULL);
}

// MARK: - isqrt_320

static void checkSqrt(const mpz_t r) {
    mpz_t s, t;
    mpz_inits(s, t, NULL);
    mpz_set_u192(s, isqrt_320(u320_of(r)));
    mpz_mul(t, s, s);
    if (mpz_cmp(t, r) > 0) {
        failures++;
        gmp_fprintf(stderr, "FAIL isqrt s^2 > r for r=%Zd\n", r);
    }
    mpz_add_ui(t, s, 1);
    mpz_mul(t, t, t);
    if (mpz_cmp(t, r) <= 0) {
        failures++;
        gmp_fprintf(stderr, "FAIL isqrt (s+1)^2 <= r for r=%Zd\n", r);
    }
    mpz_clears(s, t, NULL);
}

static void test_isqrt320(void) {
    sm_seed(96);
    mpz_t r, s, sq, t, got;
    mpz_inits(r, s, sq, t, got, NULL);
    for (int i = 0; i < 5000; i++) {
        randomBits(r, (int)(sm_next() % 320) + 1);
        checkSqrt(r);
        // Perfect squares and their neighbours.
        randomBits(s, 160);
        mpz_fdiv_q_2exp(s, s, (unsigned long)(i % 160));
        mpz_mul(sq, s, s);
        mpz_set_u192(got, isqrt_320(u320_of(sq)));
        CHECK_EQ_MPZ(got, s, "isqrt(s^2) i=%d", i);
        if (mpz_sgn(sq) > 0) {
            mpz_sub_ui(t, sq, 1);
            mpz_set_u192(got, isqrt_320(u320_of(t)));
            mpz_sub_ui(t, s, 1);
            CHECK_EQ_MPZ(got, t, "isqrt(s^2-1) i=%d", i);
        }
        mpz_mul_2exp(t, s, 1);
        mpz_add(t, t, sq);
        mpz_set_u192(got, isqrt_320(u320_of(t)));
        CHECK_EQ_MPZ(got, s, "isqrt(s^2+2s) i=%d", i);
    }
    static const unsigned long small[5] = {0, 1, 2, 3, 4};
    for (int i = 0; i < 5; i++) {
        mpz_set_ui(r, small[i]);
        checkSqrt(r);
    }
    mpz_sub_ui(r, POW10_96, 1); checkSqrt(r);
    mpz_sub_ui(r, TWO320, 1); checkSqrt(r);
    mpz_set_ui(r, 1); mpz_mul_2exp(r, r, 128); checkSqrt(r);
    mpz_sub_ui(r, r, 1); checkSqrt(r);
    mpz_clears(r, s, sq, t, got, NULL);
}

// Runs one test and reports its own failure count, so a failure is attributed.
#define RUN(test)                                                                \
    do {                                                                         \
        int before_ = failures;                                                  \
        test();                                                                  \
        if (failures != before_) {                                               \
            fprintf(stderr, "%s: %d failures\n", #test, failures - before_);      \
        }                                                                        \
    } while (0)

int main(void) {
    mpz_inits(TWO320, POW10_96, NULL);
    mpz_set_ui(TWO320, 1);
    mpz_mul_2exp(TWO320, TWO320, 320);
    ten(POW10_96, 96);

    RUN(test_addSubShiftsCompare);
    RUN(test_multiplies);
    RUN(test_mulPow10EveryKAndWidthClass);
    RUN(test_digitLenAndComparesEveryK);
    RUN(test_residuesAgainstPow10AndDivisor);
    RUN(test_recipmulBoundaryAndRandomEveryK);
    RUN(test_recipmulStrippedBitsSticky);
    RUN(test_divPow10Wrappers);
    RUN(test_divRem320_160Random);
    RUN(test_divRem320_160AddBackAndAllOnesLimb);
    RUN(test_isqrt320);

    mpz_clears(TWO320, POW10_96, NULL);
    if (failures != 0) {
        fprintf(stderr, "test_u320: %d failures\n", failures);
    } else {
        printf("test_u320: OK\n");
    }
    return failures != 0;
}
