// SPDX-License-Identifier: MIT
// The wide-precision kernel in BN-word binary floating point: simple and slow, for what the
// fixed-point paths do not decide. Included by WidePrecisionKernel.c once for each BN (6 and 12).
// Ported from decimal128-c-libbid 648b420 (src/bid_wide_impl.h): the arithmetic, exp, ln, sqrt,
// the rounding test and the hyperbolic functions; its trig functions follow with their own step.
// A number is (-1)^neg * 0.w * 2^e, with the top bit of w set, or zero, with w all 0.
// Each operation is right to a few last bits; WIDE_SAFE leaves 80 bits for all of them.

#define WIDE_SAFE (64 * BN - 80)
#define WIDE_CAT2(a, b) a##_##b
#define WIDE_CAT(a, b) WIDE_CAT2(a, b)
#define W(name) WIDE_CAT(name, BN)
#define wf W(wf)

typedef struct {
    uint64_t w[BN];
    int e;
    bool neg;
} wf;

static bool W(isZero)(const wf *a) { return a->w[BN - 1] == 0; }

static wf W(norm)(const uint64_t *w, int n, int e, bool neg) { // n words, at least BN + 1
    wf r = {{0}, 0, false};
    int top = n - 1;
    while ((top >= 0) && (w[top] == 0)) { top--; }
    if (top < 0) { return r; }
    int sh = 64 - bitLen_u64(w[top]);
    for (int i = 0; i < BN; i++) {
        uint64_t hi = (top - i >= 0) ? w[top - i] : 0, lo = (top - i - 1 >= 0) ? w[top - i - 1] : 0;
        r.w[BN - 1 - i] = (sh == 0) ? hi : ((hi << sh) | (lo >> (64 - sh)));
    }
    r.e = e - 64 * (n - 1 - top) - sh;
    r.neg = neg;
    return r;
}

static wf W(of)(int64_t v) {
    uint64_t w[BN + 1] = {0};
    w[BN] = (v < 0) ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
    return W(norm)(w, BN + 1, 64, v < 0);
}

static wf W(of128)(u128 c) {
    uint64_t w[BN + 1] = {0};
    w[BN] = u128_hi(c);
    w[BN - 1] = u128_lo(c);
    return W(norm)(w, BN + 1, 128, false);
}

static wf W(load)(const uint64_t *c, int e) { // of 12 words
    wf r = {{0}, e, false};
    for (int i = 0; i < BN; i++) { r.w[i] = c[12 - BN + i]; }
    return r;
}

static wf W(mul)(wf a, wf b) {
    uint64_t p[2 * BN];
    words_mul(p, a.w, BN, b.w, BN);
    return W(norm)(p, 2 * BN, a.e + b.e, a.neg != b.neg);
}

static wf W(mulw)(wf a, uint64_t m) {
    uint64_t p[BN + 1];
    words_mul(p, &m, 1, a.w, BN);
    return W(norm)(p, BN + 1, a.e + 64, a.neg);
}

static wf W(divw)(wf a, uint64_t d) {
    uint64_t q[BN + 2], r = 0;
    for (int i = BN + 1; i >= 0; i--) { q[i] = udiv128(r, (i >= 2) ? a.w[i - 2] : 0, d, &r); }
    return W(norm)(q, BN + 2, a.e, a.neg);
}

static wf W(negate)(wf a) {
    a.neg = !a.neg;
    return a;
}

static wf W(scale)(wf a, int n) {
    a.e += n;
    return a;
}

static wf W(add)(wf a, wf b) {
    if (W(isZero)(&a)) { return b; }
    if (W(isZero)(&b)) { return a; }
    if (a.e < b.e) {
        wf t = a;
        a = b;
        b = t;
    }
    if (a.e - b.e > 64 * (BN + 1)) { return a; }
    uint64_t x[BN + 2] = {0}, y[BN + 2] = {0}, z[BN + 2], c = 0;
    for (int i = 0; i < BN; i++) {
        x[i + 1] = a.w[i];
        y[i + 1] = b.w[i];
    }
    words_shr(z, BN + 2, y, BN + 2, a.e - b.e);
    if (a.neg == b.neg) {
        for (int i = 0; i < BN + 2; i++) { c = addCarry64(c, x[i], z[i], &x[i]); }
        return W(norm)(x, BN + 2, a.e + 64, a.neg);
    }
    for (int i = 0; i < BN + 2; i++) { c = subBorrow64(c, x[i], z[i], &x[i]); }
    if (c != 0) { words_negate(x, BN + 2); }
    return W(norm)(x, BN + 2, a.e + 64, a.neg != (c != 0));
}

static wf W(sub)(wf a, wf b) { return W(add)(a, W(negate)(b)); }

static double W(toDouble)(wf a) { // for |exponent| below 1000
    double d = ldexp((double)a.w[BN - 1] + (double)a.w[BN - 2] * 0x1p-64, a.e - 64);
    return a.neg ? -d : d;
}

static wf W(ofDouble)(double d) {
    int e;
    double m = frexp(d, &e);
    return W(scale)(W(of)((int64_t)ldexp(m, 53)), e - 53);
}

static wf W(inv)(wf a) {
    int e = a.e;
    a.e = 0;
    wf r = W(ofDouble)(1 / W(toDouble)(a));
    for (int bits = 50; bits < 64 * BN; bits *= 2) { r = W(add)(r, W(mul)(r, W(sub)(W(of)(1), W(mul)(a, r)))); }
    return W(scale)(r, -e);
}

static wf W(div)(wf a, wf b) { return W(mul)(a, W(inv)(b)); }

// a * 10^j
static wf W(pow10)(wf a, int j) {
    int n = (j < 0) ? -j : j;
    if (n <= 76) {
        for (; n > 0; n -= 19) {
            uint64_t t = p10lo((n < 19) ? n : 19);
            a = (j < 0) ? W(divw)(a, t) : W(mulw)(a, t);
        }
        return a;
    }
    wf r = W(of)(1), p = W(of)(10);
    for (; n > 0; n >>= 1) {
        if ((n & 1) != 0) { r = W(mul)(r, p); }
        p = W(mul)(p, p);
    }
    return (j < 0) ? W(div)(a, r) : W(mul)(a, r);
}

static wf W(exp)(wf a) { // |a| below 2^20
    if (W(isZero)(&a) || (a.e < -64 * BN)) { return W(add)(W(of)(1), a); }
    int k = (int)floor(W(toDouble)((a.e < -900) ? W(of)(0) : a) * 1.4426950408889634 + 0.5);
    wf r = W(sub)(a, W(scale)(W(mulw)(W(load)(WIDE_LN2, 0), (uint64_t)((k < 0) ? -k : k)), 0));
    if (k < 0) { r = W(add)(a, W(mulw)(W(load)(WIDE_LN2, 0), (uint64_t)-k)); }
    r.e -= 12;
    wf s = W(of)(1);
    for (int n = 64 * BN / 12; n >= 1; n--) { s = W(add)(W(of)(1), W(divw)(W(mul)(s, r), (uint64_t)n)); }
    for (int i = 0; i < 12; i++) { s = W(mul)(s, s); }
    return W(scale)(s, k);
}

static wf W(ln)(wf a) { // a > 0
    int k = a.e;
    a.e = 0;
    if (W(toDouble)(a) < 0.7) {
        a.e = 1;
        k--;
    }
    wf y = W(ofDouble)(log(W(toDouble)(a)));
    wf t = W(sub)(W(mul)(a, W(exp)(W(negate)(y))), W(of)(1)), s = W(of)(0);
    if (!W(isZero)(&t)) {
        for (int n = 64 * BN / -t.e + 2; n >= 1; n--) { s = W(sub)(W(divw)(W(of)(1), (uint64_t)n), W(mul)(t, s)); }
        s = W(mul)(s, t);
    }
    wf l = W(mulw)(W(load)(WIDE_LN2, 0), (uint64_t)((k < 0) ? -k : k));
    l.neg = k < 0;
    // Near 1, where they would cancel, k is 0.
    return W(add)(l, W(add)(y, s));
}

static wf W(sqrt)(wf a) { // a >= 0
    if (W(isZero)(&a)) { return a; }
    int half = a.e >> 1;
    a.e &= 1;
    wf r = W(ofDouble)(1 / sqrt(W(toDouble)(a)));
    for (int bits = 50; bits < 64 * BN; bits *= 2) {
        wf t = W(sub)(W(of)(1), W(mul)(a, W(mul)(r, r)));
        r = W(add)(r, W(scale)(W(mul)(r, t), -1));
    }
    return W(scale)(W(mul)(a, r), half);
}

// Rounds v, whose error is below 2^(v.e - safe). False when undecided; 12 words take the result
// as it is.
static bool W(round)(wf v, int safe, Round rounding, Context *ctxnull, D128 *out) {
    if (W(isZero)(&v) || ((safe < 130) && (BN != 12))) { return false; }
    bool neg = v.neg;
    v.neg = false;
    int d = (int)floor(((double)v.e - 1) * 0.30102999566398120);
    for (int tries = 0; tries < 4; tries++) {
        wf y = W(pow10)(v, 33 - d);
        if ((y.e < 100) || (y.e > 127)) { return false; } // y is near 10^33 to 10^34
        uint64_t o[BN + 2], a[BN + 2] = {0};
        for (int i = 0; i < BN; i++) { a[i] = y.w[i]; }
        // the value is a / 2^(64 BN - y.e): the integer, and the 256 bits below it
        words_shr(o, 6, a, BN, (64 * BN - y.e - 256 < 0) ? 0 : 64 * BN - y.e - 256);
        u128 z = u128_of(o[5], o[4]);
        if (!u128_lt(z, fixed_ten(34))) {
            d++;
            continue;
        }
        if (u128_lt(z, ten33())) {
            d--;
            continue;
        }
        uint64_t f[4] = {o[0] << 1, (o[1] << 1) | (o[0] >> 63), (o[2] << 1) | (o[1] >> 63), (o[3] << 1) | (o[2] >> 63)};
        int window = safe - y.e;
        if (window > 250) { window = 250; }
        uint64_t ones = ~UINT64_C(0), all0 = 0, all1 = ones;
        for (int left = window - 1, i = 3; (left > 0) && (i >= 0); left -= 64, i--) {
            uint64_t mask = (left >= 64) ? ones : ~(ones >> left);
            all0 |= f[i] & mask;
            all1 &= f[i] | ~mask;
        }
        if (((window < 8) || (all0 == 0) || (all1 == ones)) && (BN != 12)) { return false; }
        U128 coeff = {.dw0 = (int64_t)u128_lo(z), .dw1 = (int64_t)u128_hi(z)};
        Residue residue = ((o[3] >> 63) != 0) ? RESIDUE_GT_HALF : RESIDUE_LT_HALF;
        *out = finalize_128_ctxnull(neg, d - 33, coeff, residue, rounding, ctxnull);
        return true;
    }
    return false;
}

// |x| = c 10^q, below 10^5 for sinh and cosh.
static bool W(hyperbolic)(WideHyperbolic fn, bool neg, u128 c, int q, Round rounding, Context *ctxnull, D128 *out) {
    wf x = W(pow10)(W(of128)(c), q), one = W(of)(1), v;
    int safe = WIDE_SAFE;
    if ((fn == WIDE_SINH) || (fn == WIDE_COSH) || (fn == WIDE_TANH)) {
        wf e = W(exp)(x), i = W(inv)(e), sum = W(add)(e, i), diff = W(sub)(e, i);
        if (fn != WIDE_COSH) { safe -= e.e - diff.e; } // for a small x
        v = (fn == WIDE_TANH) ? W(div)(diff, sum) : W(scale)((fn == WIDE_SINH) ? diff : sum, -1);
    } else {
        // |x - 1| exactly, for x near 1
        u128 unit = ((q <= 0) && (q >= -34)) ? fixed_ten(-q) : u128_of(0, 0);
        wf less = !u128_is0(unit)
                      ? W(pow10)(W(of128)(u128_lt(unit, c) ? u128_sub(c, unit) : u128_sub(unit, c)), q)
                      : W(sub)(x, one);
        less.neg = false;
        if (fn == WIDE_ATANH) {
            v = W(scale)(W(ln)(W(div)(W(add)(one, x), less)), -1);
        } else {
            wf sq = (fn == WIDE_ACOSH) ? W(mul)(less, W(add)(x, one)) : W(add)(W(mul)(x, x), one);
            v = W(ln)(W(add)(x, W(sqrt)(sq)));
        }
        if (v.e < 0) { safe += v.e - 1; } // the logarithm of a value near 1
    }
    v.neg = neg;
    return W(round)(v, safe, rounding, ctxnull, out);
}

#undef wf
#undef W
#undef WIDE_CAT
#undef WIDE_CAT2
#undef WIDE_SAFE
