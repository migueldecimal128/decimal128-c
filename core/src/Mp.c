// SPDX-License-Identifier: MIT
#include "Mp.h"

#include <stddef.h> // NULL
#include <string.h> // memcpy, memmove, memset

#include "FinalizeTte.h" // mul64, add64, sub64, bitLen_u64
#include "Native128.h"   // udiv128
#include "Tier0.h"       // clz_int_64

// A port of Go's math/decimal multiple-precision arithmetic (internal/decimal
// mp.go) and of the parts of elementary.go that compound uses: the 128-bit
// integer helpers, the exact powers, the conversions between decimal and
// binary, the logarithm and the exponential, and the evaluation loop (ziv).
// Function by function it follows Go, so that its results are Go's: the names
// are Go's, the comments say where C differs.
//
// In C: Go's slices are a pointer and a length (MpF). Go's arena takes words
// from the heap when its store runs out; decimal128-c uses no heap, so the
// store here is fixed (MP_STORE words on the stack of mp_compound128), and an
// evaluation stops doubling its precision before it would need more (see ziv).
// Go's shifts by 64 give zero and C's are undefined: shr guards the one that can.

// MARK: - Words

static inline uint64_t shr(uint64_t x, unsigned s) { return (s >= 64) ? 0 : x >> s; }
static inline int lz64(uint64_t x) { return clz_int_64((int64_t)x); }
static inline int len64(uint64_t x) { return 64 - lz64(x); }

// Go's bits.Div64, for hi < d.
static inline uint64_t div64(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem) {
    return udiv128(hi, lo, d, rem);
}

static inline int imin(int a, int b) { return (a < b) ? a : b; }
static inline int imax(int a, int b) { return (a > b) ? a : b; }
static inline int64_t i64min(int64_t a, int64_t b) { return (a < b) ? a : b; }
static inline int64_t i64max(int64_t a, int64_t b) { return (a > b) ? a : b; }

// MARK: - mpf and the arena

// An MpF is the number (-1)^neg * m * 2^exp, where m is the integer whose len
// words, least significant first, are at m. A nonzero MpF returned by a
// function here is normalized: the top bit of its last word is set. len 0 is
// zero (Go's nil slice).
typedef struct {
    uint64_t *m;
    int len;
    int exp;
    bool neg;
} MpF;

static const MpF MPF_ZERO = {NULL, 0, 0, false};

// top returns the exponent of the power of two just above |x|.
static inline int mpTop2(MpF x) { return x.exp + 64 * x.len; }

// The words of one evaluation (Go's arena). overflow is set when a request
// does not fit: the words handed out are then the store's first ones again,
// so that nothing is written outside it, and the evaluation's value is not
// used (ziv sizes its precisions to the store; this is the backstop).
typedef struct {
    uint64_t *buf;
    int len, cap;
    bool overflow;
} Arena;

static uint64_t *arenaWords(Arena *a, int k) {
    if (a->len + k > a->cap) {
        a->overflow = true;
        return a->buf; // k is far below cap: see ziv
    }
    uint64_t *w = a->buf + a->len;
    a->len += k;
    return w;
}

static uint64_t *arenaZeros(Arena *a, int k) {
    uint64_t *w = arenaWords(a, k);
    memset(w, 0, (size_t)k * sizeof(uint64_t));
    return w;
}

static inline int arenaMark(Arena *a) { return a->len; }
static inline void arenaRelease(Arena *a, int m) { a->len = m; }

// ret gives back the words handed out since m, and returns x in words of its
// own (x may be among those given back).
static MpF arenaRet(Arena *a, int m, MpF x) {
    arenaRelease(a, m);
    if (x.len == 0) {
        return x;
    }
    uint64_t *w = arenaWords(a, x.len);
    memmove(w, x.m, (size_t)x.len * sizeof(uint64_t));
    x.m = w;
    return x;
}

// mpKeep copies x, of at most the slot's words, into slot.
static MpF mpKeep(uint64_t *slot, MpF x) {
    if (x.len == 0) {
        return x;
    }
    memmove(slot, x.m, (size_t)x.len * sizeof(uint64_t));
    x.m = slot;
    return x;
}

// mpNormTo sets m (n words), which must not overlap w, to the first n words of
// the integer w (l words), and returns (-1)^neg * w * 2^exp truncated to them.
static MpF mpNormTo(uint64_t *m, int n, const uint64_t *w, int l, int exp, bool neg) {
    while (l > 0 && w[l - 1] == 0) {
        l--;
    }
    if (l == 0) {
        return MPF_ZERO;
    }
    unsigned lz = (unsigned)lz64(w[l - 1]);
    int d = l - n;
    if (d >= 0) {
        const uint64_t *s = w + d;
        if (lz == 0) {
            memcpy(m, s, (size_t)n * sizeof(uint64_t));
        } else {
            uint64_t lo = (d > 0) ? w[d - 1] : 0;
            for (int i = 0; i < n; i++) {
                uint64_t hi = s[i];
                m[i] = hi << lz | lo >> (64 - lz);
                lo = hi;
            }
        }
        return (MpF){m, n, exp + 64 * d - (int)lz, neg};
    }
    for (int i = n - 1; i >= 0; i--) {
        int j = l - n + i;
        uint64_t hi = 0, lo = 0;
        if (j >= 0) {
            hi = w[j];
        }
        if (j >= 1) {
            lo = w[j - 1];
        }
        m[i] = hi << lz;
        if (lz != 0) {
            m[i] |= lo >> (64 - lz);
        }
    }
    return (MpF){m, n, exp + 64 * (l - n) - (int)lz, neg};
}

static MpF mpNorm(Arena *a, int n, const uint64_t *w, int l, int exp, bool neg) {
    return mpNormTo(arenaWords(a, n), n, w, l, exp, neg);
}

static MpF mpWord(Arena *a, int n, uint64_t w) {
    if (w == 0) {
        return MPF_ZERO;
    }
    uint64_t *m = arenaZeros(a, n);
    int lz = lz64(w);
    m[n - 1] = w << lz;
    return (MpF){m, n, 64 * (1 - n) - lz, false};
}

static MpF mpInt(Arena *a, int n, uint64_t hi, uint64_t lo) {
    if (hi == 0) {
        return mpWord(a, n, lo);
    }
    uint64_t *m = arenaZeros(a, n);
    unsigned lz = (unsigned)lz64(hi);
    if (lz != 0) {
        hi = hi << lz | lo >> (64 - lz);
        lo = lo << lz;
    }
    m[n - 1] = hi;
    if (n >= 2) {
        m[n - 2] = lo;
    }
    return (MpF){m, n, 64 * (2 - n) - (int)lz, false};
}

static inline MpF mpNeg(MpF x) {
    x.neg = !x.neg;
    return x;
}

static inline MpF mpShift(MpF x, int k) {
    if (x.len != 0) {
        x.exp += k;
    }
    return x;
}

// MARK: - Three words

// top3 sets z to the first 192 bits of w, the product of two three-word
// numbers whose top bits are set, and returns how far it shifted them up.
static int top3(uint64_t z[3], const uint64_t w[6]) {
    unsigned s = (unsigned)(~w[5] >> 63);
    z[0] = w[3] << s | shr(w[2], 64 - s);
    z[1] = w[4] << s | shr(w[3], 64 - s);
    z[2] = w[5] << s | shr(w[4], 64 - s);
    return (int)s;
}

static void mulWords3(uint64_t w[6], const uint64_t x[3], const uint64_t y[3]) {
    uint64_t c, h0, l0, h1, l1, h2, l2;
    h0 = mul64(x[0], y[0], &l0);
    h1 = mul64(x[0], y[1], &l1);
    h2 = mul64(x[0], y[2], &l2);
    uint64_t w0 = l0;
    uint64_t w1 = add64(l1, h0, 0, &c);
    uint64_t w2 = add64(l2, h1, c, &c);
    uint64_t w3 = h2 + c;

    h0 = mul64(x[1], y[0], &l0);
    h1 = mul64(x[1], y[1], &l1);
    h2 = mul64(x[1], y[2], &l2);
    w1 = add64(w1, l0, 0, &c);
    w2 = add64(w2, l1, c, &c);
    w3 = add64(w3, l2, c, &c);
    uint64_t w4 = c;
    w2 = add64(w2, h0, 0, &c);
    w3 = add64(w3, h1, c, &c);
    w4 += h2 + c;

    h0 = mul64(x[2], y[0], &l0);
    h1 = mul64(x[2], y[1], &l1);
    h2 = mul64(x[2], y[2], &l2);
    w2 = add64(w2, l0, 0, &c);
    w3 = add64(w3, l1, c, &c);
    w4 = add64(w4, l2, c, &c);
    uint64_t w5 = c;
    w3 = add64(w3, h0, 0, &c);
    w4 = add64(w4, h1, c, &c);
    w5 += h2 + c;

    w[0] = w0; w[1] = w1; w[2] = w2; w[3] = w3; w[4] = w4; w[5] = w5;
}

static void sqrWords3(uint64_t w[6], const uint64_t x[3]) {
    uint64_t c, c1, l02, l12;
    uint64_t h01 = mul64(x[0], x[1], &c1);
    uint64_t h02 = mul64(x[0], x[2], &l02);
    uint64_t h12 = mul64(x[1], x[2], &l12);
    uint64_t c2 = add64(h01, l02, 0, &c);
    uint64_t c3 = add64(h02, l12, c, &c);
    uint64_t c4 = h12 + c;

    uint64_t w0, l1, l2;
    uint64_t h0 = mul64(x[0], x[0], &w0);
    uint64_t h1 = mul64(x[1], x[1], &l1);
    uint64_t h2 = mul64(x[2], x[2], &l2);
    uint64_t w1 = add64(c1 << 1, h0, 0, &c);
    uint64_t w2 = add64(c2 << 1 | c1 >> 63, l1, c, &c);
    uint64_t w3 = add64(c3 << 1 | c2 >> 63, h1, c, &c);
    uint64_t w4 = add64(c4 << 1 | c3 >> 63, l2, c, &c);
    uint64_t w5 = (c4 >> 63) + h2 + c;

    w[0] = w0; w[1] = w1; w[2] = w2; w[3] = w3; w[4] = w4; w[5] = w5;
}

// powWords3 sets r to b^u for u >= 1, b the three-word number b * 2^bexp with
// its top bit set, and returns r's exponent.
static int powWords3(uint64_t r[3], const uint64_t b[3], int bexp, uint64_t u) {
    r[0] = b[0]; r[1] = b[1]; r[2] = b[2];
    int exp = bexp;
    uint64_t w[6];
    for (int i = len64(u) - 2; i >= 0; i--) {
        sqrWords3(w, r);
        exp = 2 * exp + 3 * 64 - top3(r, w);
        if (((u >> i) & 1) != 0) {
            mulWords3(w, r, b);
            exp += bexp + 3 * 64 - top3(r, w);
        }
    }
    return exp;
}

// MARK: - Arithmetic

static MpF mpMul(Arena *a, int n, MpF x, MpF y) {
    if (x.len == 0 || y.len == 0) {
        return MPF_ZERO;
    }
    uint64_t *r = arenaWords(a, n);
    if (n == 3 && x.len <= 3 && y.len <= 3) {
        uint64_t xs[3] = {0, 0, 0}, ys[3] = {0, 0, 0}, w[6];
        memcpy(xs + 3 - x.len, x.m, (size_t)x.len * sizeof(uint64_t));
        memcpy(ys + 3 - y.len, y.m, (size_t)y.len * sizeof(uint64_t));
        mulWords3(w, xs, ys);
        int exp = x.exp + y.exp + 64 * (x.len + y.len - 3);
        return (MpF){r, 3, exp - top3(r, w), x.neg != y.neg};
    }
    int m = arenaMark(a);
    int lw = x.len + y.len;
    uint64_t *w = arenaZeros(a, lw);
    for (int i = 0; i < x.len; i++) {
        uint64_t c = 0;
        for (int j = 0; j < y.len; j++) {
            uint64_t lo, c1, c2;
            uint64_t hi = mul64(x.m[i], y.m[j], &lo);
            lo = add64(lo, w[i + j], 0, &c1);
            lo = add64(lo, c, 0, &c2);
            w[i + j] = lo;
            c = hi + c1 + c2;
        }
        w[i + y.len] = c;
    }
    MpF z = mpNormTo(r, n, w, lw, x.exp + y.exp, x.neg != y.neg);
    arenaRelease(a, m);
    return z;
}

static MpF mpMulWord(Arena *a, int n, MpF x, uint64_t w) {
    if (x.len == 0 || w == 0) {
        return MPF_ZERO;
    }
    uint64_t *r = arenaWords(a, n);
    int m = arenaMark(a);
    uint64_t *p = arenaWords(a, x.len + 1);
    uint64_t c = 0;
    for (int i = 0; i < x.len; i++) {
        uint64_t lo, c1;
        uint64_t hi = mul64(x.m[i], w, &lo);
        p[i] = add64(lo, c, 0, &c1);
        c = hi + c1;
    }
    p[x.len] = c;
    MpF z = mpNormTo(r, n, p, x.len + 1, x.exp, x.neg);
    arenaRelease(a, m);
    return z;
}

// divSmall returns the quotient and remainder of hi*2^64 + lo by d, for
// hi < d < 2^32.
static inline uint64_t divSmall(uint64_t hi, uint64_t lo, uint64_t d, uint64_t *rem) {
    uint64_t t = hi << 32 | lo >> 32;
    uint64_t qh = t / d, r = t % d;
    t = r << 32 | (lo & 0xffffffffu);
    *rem = t % d;
    return qh << 32 | t / d;
}

static MpF mpDivWord(Arena *a, int n, MpF x, uint64_t w) {
    if (x.len == 0) {
        return MPF_ZERO;
    }
    uint64_t *r = arenaWords(a, n);
    int m = arenaMark(a);
    int k = imax(n - x.len, 0) + 1;
    int lq = x.len + k;
    uint64_t *q = arenaWords(a, lq);
    uint64_t rem = 0;
    if (w >> 32 == 0) {
        for (int i = x.len - 1; i >= 0; i--) {
            q[i + k] = divSmall(rem, x.m[i], w, &rem);
        }
        for (int i = k - 1; i >= 0; i--) {
            q[i] = divSmall(rem, 0, w, &rem);
        }
    } else {
        for (int i = x.len - 1; i >= 0; i--) {
            q[i + k] = div64(rem, x.m[i], w, &rem);
        }
        for (int i = k - 1; i >= 0; i--) {
            q[i] = div64(rem, 0, w, &rem);
        }
    }
    MpF z = mpNormTo(r, n, q, lq, x.exp - 64 * k, x.neg);
    arenaRelease(a, m);
    return z;
}

// shlWords sets r, which is zero and long enough, to w (l words) * 2^s.
static void shlWords(uint64_t *r, const uint64_t *w, int l, unsigned s) {
    int ws = (int)(s / 64);
    unsigned bs = s % 64;
    for (int i = 0; i < l; i++) {
        r[i + ws] |= w[i] << bs;
        if (bs != 0) {
            r[i + ws + 1] = w[i] >> (64 - bs);
        }
    }
}

static int mpCmpAbs(MpF x, MpF y) {
    if (x.len == 0 && y.len == 0) {
        return 0;
    }
    if (x.len == 0) {
        return -1;
    }
    if (y.len == 0) {
        return 1;
    }
    if (mpTop2(x) != mpTop2(y)) {
        return (mpTop2(x) < mpTop2(y)) ? -1 : 1;
    }
    int i = x.len - 1, j = y.len - 1;
    for (; i >= 0 && j >= 0; i--, j--) {
        if (x.m[i] != y.m[j]) {
            return (x.m[i] < y.m[j]) ? -1 : 1;
        }
    }
    for (; i >= 0; i--) {
        if (x.m[i] != 0) {
            return 1;
        }
    }
    for (; j >= 0; j--) {
        if (y.m[j] != 0) {
            return -1;
        }
    }
    return 0;
}

static MpF mpAdd(Arena *a, int n, MpF x, MpF y) {
    if (x.len == 0) {
        return mpNorm(a, n, y.m, y.len, y.exp, y.neg);
    }
    if (y.len == 0) {
        return mpNorm(a, n, x.m, x.len, x.exp, x.neg);
    }
    if (mpTop2(x) < mpTop2(y)) {
        MpF t = x; x = y; y = t;
    }
    if (mpTop2(x) - mpTop2(y) > 64 * n + 64) {
        return mpNorm(a, n, x.m, x.len, x.exp, x.neg);
    }
    bool sub = x.neg != y.neg;
    if (sub && mpCmpAbs(x, y) < 0) {
        MpF t = x; x = y; y = t;
    }
    uint64_t *r = arenaWords(a, n);
    int m = arenaMark(a);
    int e = imin(x.exp, y.exp);
    unsigned sx = (unsigned)(x.exp - e), sy = (unsigned)(y.exp - e);
    int l = imax(x.len + (int)(sx / 64), y.len + (int)(sy / 64)) + 2;
    uint64_t *p = arenaZeros(a, l);
    shlWords(p, x.m, x.len, sx);
    int ws = (int)(sy / 64);
    unsigned bs = sy % 64;
    uint64_t c = 0, low = 0;
    uint64_t *t = p + ws;
    for (int i = 0; i < y.len; i++) {
        uint64_t w = y.m[i];
        uint64_t v = w << bs | low;
        low = 0;
        if (bs != 0) {
            low = w >> (64 - bs);
        }
        t[i] = sub ? sub64(t[i], v, c, &c) : add64(t[i], v, c, &c);
    }
    for (int i = y.len; (c | low) != 0; i++) {
        t[i] = sub ? sub64(t[i], low, c, &c) : add64(t[i], low, c, &c);
        low = 0;
    }
    MpF z = mpNormTo(r, n, p, l, e, x.neg);
    arenaRelease(a, m);
    return z;
}

static MpF mpSub(Arena *a, int n, MpF x, MpF y) { return mpAdd(a, n, x, mpNeg(y)); }

// reciprocal returns floor((2^128-1)/d) - 2^64 for d with its top bit set.
static uint64_t reciprocal(uint64_t d) {
    uint64_t r;
    return div64(~d, ~(uint64_t)0, d, &r);
}

// divRecip returns the quotient and remainder of hi*2^64 + lo by d, whose top
// bit is set and whose reciprocal is inv, for hi < d.
static uint64_t divRecip(uint64_t hi, uint64_t lo, uint64_t d, uint64_t inv, uint64_t *rem) {
    uint64_t q0, c;
    uint64_t q = mul64(inv, hi, &q0);
    q0 = add64(q0, lo, 0, &c);
    q = add64(q, hi, c, &c);
    q++;
    uint64_t r = lo - q * d;
    if (r > q0) {
        q--;
        r += d;
    }
    if (r >= d) {
        q++;
        r -= d;
    }
    *rem = r;
    return q;
}

// divWords sets q (lq words) to the quotient of the integer u (lu words) by v
// (nv words), whose top bit is set. The top word of u is zero, lq = lu - nv,
// and u is overwritten.
static void divWords(uint64_t *q, int lq, uint64_t *u, const uint64_t *v, int nv) {
    uint64_t inv = reciprocal(v[nv - 1]);
    if (nv == 1) {
        uint64_t r = 0;
        for (int i = lq - 1; i >= 0; i--) {
            q[i] = divRecip(r, u[i], v[0], inv, &r);
        }
        return;
    }
    uint64_t vn1 = v[nv - 1], vn2 = v[nv - 2];
    for (int j = lq - 1; j >= 0; j--) {
        uint64_t qhat = ~(uint64_t)0;
        uint64_t ujn = u[j + nv];
        if (ujn < vn1) {
            uint64_t rhat;
            qhat = divRecip(ujn, u[j + nv - 1], vn1, inv, &rhat);
            for (;;) {
                uint64_t lo;
                uint64_t hi = mul64(qhat, vn2, &lo);
                if (hi < rhat || (hi == rhat && lo <= u[j + nv - 2])) {
                    break;
                }
                qhat--;
                rhat += vn1;
                if (rhat < vn1) {
                    break;
                }
            }
        }
        uint64_t borrow = 0, carry = 0;
        for (int i = 0; i < nv; i++) {
            uint64_t lo, c;
            uint64_t hi = mul64(qhat, v[i], &lo);
            lo = add64(lo, carry, 0, &c);
            carry = hi + c;
            u[j + i] = sub64(u[j + i], lo, borrow, &borrow);
        }
        u[j + nv] = sub64(u[j + nv], carry, borrow, &borrow);
        if (borrow != 0) {
            qhat--;
            uint64_t c = 0;
            for (int i = 0; i < nv; i++) {
                u[j + i] = add64(u[j + i], v[i], c, &c);
            }
            u[j + nv] += c;
        }
        q[j] = qhat;
    }
}

static MpF mpDiv(Arena *a, int n, MpF x, MpF y) {
    if (x.len == 0) {
        return MPF_ZERO;
    }
    uint64_t *r = arenaWords(a, n);
    int m = arenaMark(a);
    int k = imax(n + 1 + y.len - x.len, 0);
    int lu = k + x.len + 1;
    uint64_t *u = arenaZeros(a, lu);
    memcpy(u + k, x.m, (size_t)x.len * sizeof(uint64_t));
    int lq = lu - y.len;
    uint64_t *q = arenaWords(a, lq);
    divWords(q, lq, u, y.m, y.len);
    MpF z = mpNormTo(r, n, q, lq, x.exp - 64 * k - y.exp, x.neg != y.neg);
    arenaRelease(a, m);
    return z;
}

// MARK: - 128-bit integers

static const uint64_t POW10_WORD[20] = {
    UINT64_C(1), UINT64_C(10), UINT64_C(100), UINT64_C(1000), UINT64_C(10000),
    UINT64_C(100000), UINT64_C(1000000), UINT64_C(10000000), UINT64_C(100000000),
    UINT64_C(1000000000), UINT64_C(10000000000), UINT64_C(100000000000),
    UINT64_C(1000000000000), UINT64_C(10000000000000), UINT64_C(100000000000000),
    UINT64_C(1000000000000000), UINT64_C(10000000000000000), UINT64_C(100000000000000000),
    UINT64_C(1000000000000000000), UINT64_C(10000000000000000000),
};

static inline MpU128 u128(uint64_t hi, uint64_t lo) { return (MpU128){lo, hi}; }

// pow10U returns 10^k, for k in [0, 38].
static MpU128 pow10U(int k) {
    if (k < 20) {
        return u128(0, POW10_WORD[k]);
    }
    uint64_t lo;
    uint64_t hi = mul64(POW10_WORD[19], POW10_WORD[k - 19], &lo);
    return u128(hi, lo);
}

static int cmpU(MpU128 a, MpU128 b) {
    if (a.hi != b.hi) {
        return (a.hi < b.hi) ? -1 : 1;
    }
    if (a.lo != b.lo) {
        return (a.lo < b.lo) ? -1 : 1;
    }
    return 0;
}

static inline bool isOneU(MpU128 a) { return a.hi == 0 && a.lo == 1; }
static inline bool isZeroU(MpU128 a) { return (a.hi | a.lo) == 0; }

static MpU128 addU(MpU128 a, MpU128 b) {
    uint64_t c;
    uint64_t lo = add64(a.lo, b.lo, 0, &c);
    uint64_t hi = add64(a.hi, b.hi, c, &c);
    return u128(hi, lo);
}

static MpU128 subU(MpU128 a, MpU128 b) {
    uint64_t c;
    uint64_t lo = sub64(a.lo, b.lo, 0, &c);
    uint64_t hi = sub64(a.hi, b.hi, c, &c);
    return u128(hi, lo);
}

// mulU returns a * b and whether it fits in 128 bits.
static MpU128 mulU(MpU128 a, MpU128 b, bool *fits) {
    if (a.hi != 0 && b.hi != 0) {
        *fits = false;
        return u128(0, 0);
    }
    uint64_t lo, l1, l2, c1, c2;
    uint64_t hi = mul64(a.lo, b.lo, &lo);
    uint64_t h1 = mul64(a.hi, b.lo, &l1);
    uint64_t h2 = mul64(a.lo, b.hi, &l2);
    hi = add64(hi, l1, 0, &c1);
    hi = add64(hi, l2, 0, &c2);
    *fits = (h1 | h2 | c1 | c2) == 0;
    return u128(hi, lo);
}

// divWordU returns the quotient and remainder of a by d.
static MpU128 divWordU(MpU128 a, uint64_t d, uint64_t *rem) {
    uint64_t hi = a.hi / d, r = a.hi % d;
    uint64_t lo = div64(r, a.lo, d, &r);
    *rem = r;
    return u128(hi, lo);
}

static int lenU(MpU128 a) {
    if (a.hi != 0) {
        return 64 + len64(a.hi);
    }
    return len64(a.lo);
}

// digitsU returns the number of decimal digits of a, and 0 for zero.
static int digitsU(MpU128 a) {
    int d = lenU(a) * 1233 >> 12;
    if (d < 39 && cmpU(a, pow10U(d)) >= 0) {
        d++;
    }
    return d;
}

// stripU returns a nonzero a without its trailing decimal zeros, and how many
// there were.
static MpU128 stripU(MpU128 a, int *n) {
    *n = 0;
    while ((a.lo & 1) == 0) {
        uint64_t r;
        MpU128 q = divWordU(a, 10, &r);
        if (r != 0) {
            break;
        }
        a = q;
        (*n)++;
    }
    return a;
}

// powU returns a^n and whether it fits in 128 bits.
static MpU128 powU(MpU128 a, unsigned n, bool *ok) {
    unsigned l = (unsigned)lenU(a);
    if (l > 1 && (n >= 128 || (l - 1) * n >= 128)) {
        *ok = false;
        return u128(0, 0);
    }
    MpU128 r = u128(0, 1);
    for (int i = len64(n) - 1; i >= 0; i--) {
        bool fits;
        r = mulU(r, r, &fits);
        if (!fits) {
            *ok = false;
            return r;
        }
        if (((n >> i) & 1) != 0) {
            r = mulU(r, a, &fits);
            if (!fits) {
                *ok = false;
                return r;
            }
        }
    }
    *ok = true;
    return r;
}

// MARK: - Decimals

// farExp is an exponent beyond every format's range in either direction.
#define FAR_EXP (1 << 24)

static int clampExp(int64_t e) { return (int)i64min(i64max(e, -FAR_EXP), FAR_EXP); }

// mulExp returns e * n, limited to +-2*farExp.
static int64_t mulExp(int e, int64_t n) {
    if (e == 0 || n == 0) {
        return 0;
    }
    if (n > FAR_EXP || n < -FAR_EXP) {
        if ((e < 0) != (n < 0)) {
            return -2 * (int64_t)FAR_EXP;
        }
        return 2 * (int64_t)FAR_EXP;
    }
    return (int64_t)e * n;
}

#define P128 34 // decimal128's digits

static MpResult resNaN(void) { return (MpResult){{MP_NAN, false, {0, 0}, 0}, false}; }
static MpResult resInf(bool neg) { return (MpResult){{MP_INF, neg, {0, 0}, 0}, false}; }
static MpResult resZero(bool neg, int64_t e) { return (MpResult){{MP_FINITE, neg, {0, 0}, clampExp(e)}, false}; }
static MpResult resOne(void) { return (MpResult){{MP_FINITE, false, {1, 0}, 0}, false}; }

// exact returns the result for the exact value (-1)^neg * c * 10^e, written
// with the exponent nearest to pref that the precision allows.
static MpResult exactRes(bool neg, MpU128 c, int64_t e, int64_t pref) {
    if (isZeroU(c)) {
        return resZero(neg, pref);
    }
    int64_t k = i64min(e - pref, (int64_t)(P128 - digitsU(c)));
    if (k > 0) {
        bool fits;
        c = mulU(c, pow10U((int)k), &fits);
        e -= k;
    }
    return (MpResult){{MP_FINITE, neg, c, clampExp(e)}, false};
}

// strip returns x, finite and not zero, with no trailing zeros.
static MpU128 strip(MpDec x, int *e) {
    int n;
    MpU128 c = stripU(x.c, &n);
    *e = x.e + n;
    return c;
}

static inline bool isOne(MpU128 c, int e) { return isOneU(c) && e == 0; }
static inline bool belowOne(MpU128 c, int e) { return digitsU(c) + e <= 0; }
static inline bool decIsZero(MpDec x) { return x.kind == MP_FINITE && isZeroU(x.c); }

// powExact returns (c * 10^e)^n as N * 10^exp when that is a decimal of at most
// 38 digits; c has no trailing zeros and n is not 0.
static bool powExact(MpU128 c, int e, int64_t n, MpU128 *N, int64_t *exp) {
    *exp = mulExp(e, n);
    if (isOneU(c)) {
        *N = c;
        return true;
    }
    if (n > 127 || n < -127) {
        return false;
    }
    bool ok;
    if (n > 0) {
        *N = powU(c, (unsigned)n, &ok);
        return ok;
    }
    int64_t m = -n;
    if ((c.hi == 0 && (c.lo & (c.lo - 1)) == 0) || (c.lo == 0 && (c.hi & (c.hi - 1)) == 0)) {
        // 1/2^a = 5^a / 10^a
        int64_t a = (int64_t)(lenU(c) - 1) * m;
        if (a > 55) {
            return false;
        }
        *N = powU(u128(0, 5), (unsigned)a, &ok);
        *exp -= a;
        return ok;
    }
    // 1/5^b = 2^b / 10^b
    int64_t b = 0;
    for (;;) {
        uint64_t r;
        MpU128 q = divWordU(c, 5, &r);
        if (r != 0) {
            break;
        }
        c = q;
        b++;
    }
    if (!isOneU(c) || b * m > 127) {
        return false;
    }
    b *= m;
    *N = (b >= 64) ? u128((uint64_t)1 << (b - 64), 0) : u128(0, (uint64_t)1 << b);
    *exp -= b;
    return true;
}

// onePlus returns 1 + x as c * 10^e with c below 10^38 and no trailing zeros, if
// it can be written so. x is finite, not zero and above -1.
static bool onePlus(MpDec x, MpU128 *cOut, int *eOut) {
    int e;
    MpU128 c = strip(x, &e);
    *cOut = c;
    *eOut = e;
    if (e >= 0) {
        if (x.neg || e > 37) {
            return false;
        }
        bool fits;
        MpU128 v = mulU(c, pow10U(e), &fits);
        if (!fits || cmpU(v, pow10U(38)) >= 0) {
            return false;
        }
        v = addU(v, u128(0, 1));
        int n;
        v = stripU(v, &n);
        *cOut = v;
        *eOut = n;
        return cmpU(v, pow10U(38)) < 0;
    }
    if (-e > 37) {
        return false;
    }
    MpU128 one = pow10U(-e);
    c = x.neg ? subU(one, c) : addU(one, c);
    int n;
    c = stripU(c, &n);
    *cOut = c;
    *eOut = e + n;
    return true;
}

// MARK: - Constants

#define LN2_EXP (-576)
#define LN10_EXP (-574)
#define LN_WORDS 9

static const uint64_t LN2_WORDS[LN_WORDS] = {
    UINT64_C(0x3e96ca16224ae8c5), UINT64_C(0x27573b291169b825), UINT64_C(0xed2eae35c1382144),
    UINT64_C(0x559552fb4afa1b10), UINT64_C(0xe7b876206debac98), UINT64_C(0x8a0d175b8baafa2b),
    UINT64_C(0x40f343267298b62d), UINT64_C(0xc9e3b39803f2f6af), UINT64_C(0xb17217f7d1cf79ab),
};

static const uint64_t LN10_WORDS[LN_WORDS] = {
    UINT64_C(0x782cf8a28a8c911e), UINT64_C(0xfb8f788402e516d6), UINT64_C(0x2c622418410be2da),
    UINT64_C(0xcc70cbc02c5f0d68), UINT64_C(0x962f02d7b1a8105c), UINT64_C(0x83c61e8201f02d72),
    UINT64_C(0xe28fecf9da5df90e), UINT64_C(0xea56d62b82d30a28), UINT64_C(0x935d8dddaaa8ac16),
};

#define MAX_POW10_RECIP 38

// POW10_RECIP[k-1] is the first 192 bits of 10^-k, least significant word
// first: the integer part of 2^(t+191) / 10^k, where 10^k has t bits.
static const uint64_t POW10_RECIP[MAX_POW10_RECIP][3] = {
#include "MpPow10Recip.inc"
};

// The functions below never write the words of an operand, so the constant
// tables can be operands: the casts drop const only for the MpF type.
static MpF mpPow10Recip(int k) {
    return (MpF){(uint64_t *)POW10_RECIP[k - 1], 3, -(lenU(pow10U(k)) + 191), false};
}

// MARK: - Powers of ten

static MpF mpPow10(Arena *a, int n, int e) {
    unsigned u = (e < 0) ? (unsigned)(-e) : (unsigned)e;
    int m0 = arenaMark(a);
    if (u < 20) {
        if (e < 0) {
            return arenaRet(a, m0, mpDivWord(a, n, mpWord(a, n, 1), POW10_WORD[u]));
        }
        return mpWord(a, n, POW10_WORD[u]);
    }
    uint64_t *slot = arenaWords(a, n + 1);
    uint64_t one = 1;
    MpF r = mpNormTo(slot, n + 1, &one, 1, 0, false);
    MpF p = mpWord(a, n + 1, 10);
    for (int i = len64(u) - 1; i >= 0; i--) {
        int m = arenaMark(a);
        MpF t = mpMul(a, n + 1, r, r);
        if (((u >> i) & 1) != 0) {
            t = mpMul(a, n + 1, t, p);
        }
        r = mpKeep(slot, t);
        arenaRelease(a, m);
    }
    if (e < 0) {
        return arenaRet(a, m0, mpDiv(a, n, mpWord(a, n + 1, 1), r));
    }
    return arenaRet(a, m0, mpNorm(a, n, r.m, r.len, r.exp, false));
}

#define MAX_POW10_EXACT 76

static MpF mpPow10Exact(Arena *a, int k) {
    if (k <= 38) {
        MpU128 p = pow10U(k);
        if (p.hi == 0) {
            return mpWord(a, 1, p.lo);
        }
        return mpInt(a, 2, p.hi, p.lo);
    }
    MpU128 x = pow10U(38), y = pow10U(k - 38);
    uint64_t w[4], c, hi, lo;
    w[1] = mul64(x.lo, y.lo, &w[0]);
    hi = mul64(x.hi, y.lo, &lo);
    w[1] = add64(w[1], lo, 0, &c);
    w[2] = hi + c;
    hi = mul64(x.lo, y.hi, &lo);
    w[1] = add64(w[1], lo, 0, &c);
    w[2] = add64(w[2], hi, c, &c);
    w[3] = c;
    hi = mul64(x.hi, y.hi, &lo);
    w[2] = add64(w[2], lo, 0, &c);
    w[3] += hi + c;
    int l = 4;
    while (w[l - 1] == 0) {
        l--;
    }
    return mpNormTo(arenaWords(a, l), l, w, l, 0, false);
}

// mpDec returns (-1)^neg * c * 10^e to within four units in the last of n words.
static MpF mpDec(Arena *a, int n, bool neg, MpU128 c, int e) {
    if (e < 0 && -e <= MAX_POW10_RECIP && n == 3) {
        uint64_t store[3];
        Arena t = {store, 0, 3, false};
        MpF v = mpMul(a, n, mpInt(&t, n, c.hi, c.lo), mpPow10Recip(-e));
        v.neg = neg;
        return v;
    }
    int m = arenaMark(a);
    MpF v = mpInt(a, n, c.hi, c.lo);
    if (e > 0 && e < 20) {
        v = mpMulWord(a, n, v, POW10_WORD[e]);
    } else if (e < 0 && -e < 20) {
        v = mpDivWord(a, n, v, POW10_WORD[-e]);
    } else if (e > 0 && e <= MAX_POW10_EXACT) {
        v = mpMul(a, n, v, mpPow10Exact(a, e));
    } else if (e < 0 && -e <= MAX_POW10_EXACT) {
        v = mpDiv(a, n, v, mpPow10Exact(a, -e));
    } else if (e != 0) {
        v = mpMul(a, n, v, mpPow10(a, n, e));
    }
    v.neg = neg;
    return arenaRet(a, m, v);
}

// mpScale10 returns v * 10^-q to within four units in the last of n words.
static MpF mpScale10(Arena *a, int n, MpF v, int q) {
    uint64_t store[4];
    Arena t = {store, 0, 4, false};
    if (q == 0) {
        return mpNorm(a, n, v.m, v.len, v.exp, v.neg);
    }
    if (q > 0 && q <= MAX_POW10_RECIP && n == 3) {
        return mpMul(a, n, v, mpPow10Recip(q));
    }
    if (q < 0 && q >= -MAX_POW10_EXACT) {
        return mpMul(a, n, v, mpPow10Exact(&t, -q));
    }
    if (q > 0 && q <= MAX_POW10_EXACT) {
        return mpDiv(a, n, v, mpPow10Exact(&t, q));
    }
    int m = arenaMark(a);
    return arenaRet(a, m, mpMul(a, n, v, mpPow10(a, n, -q)));
}

// MARK: - Powers, logarithms, the exponential

// The outcomes of an evaluation other than a value (Go's ev*).
enum { EV_VALUE, EV_ABOVE, EV_BELOW, EV_OVERFLOW, EV_UNDERFLOW };

#define MAX_POW_INT (1 << 20)

// mpPowInt returns b^k for a positive b and |k| <= 2^20, by repeated squaring.
static MpF mpPowInt(Arena *a, int n, MpF b, int64_t k, int *ev) {
    uint64_t u = (k < 0) ? (uint64_t)(-k) : (uint64_t)k;
    bool huge = false, tiny = false;
    int64_t t = mpTop2(b);
    if (t > 1) {
        huge = u * (uint64_t)(t - 1) > ((uint64_t)1 << 24);
    } else if (t < 0) {
        tiny = u * (uint64_t)(-t) > ((uint64_t)1 << 24);
    }
    if ((huge && k > 0) || (tiny && k < 0)) {
        *ev = EV_OVERFLOW;
        return MPF_ZERO;
    }
    if (huge || tiny) {
        *ev = EV_UNDERFLOW;
        return MPF_ZERO;
    }
    *ev = EV_VALUE;
    int m0 = arenaMark(a);
    uint64_t *slot = arenaWords(a, n);
    if (u == 0) {
        uint64_t one = 1;
        return mpNormTo(slot, n, &one, 1, 0, false);
    }
    MpF r;
    if (n == 3 && b.len == 3) {
        uint64_t w[3];
        int exp = powWords3(w, b.m, b.exp, u);
        memcpy(slot, w, sizeof w);
        r = (MpF){slot, 3, exp, false};
    } else {
        r = mpNormTo(slot, n, b.m, b.len, b.exp, b.neg);
        for (int i = len64(u) - 2; i >= 0 && !a->overflow; i--) {
            int m = arenaMark(a);
            MpF tt = mpMul(a, n, r, r);
            if (((u >> i) & 1) != 0) {
                tt = mpMul(a, n, tt, b);
            }
            r = mpKeep(slot, tt);
            arenaRelease(a, m);
        }
    }
    if (k < 0) {
        r = mpDiv(a, n, mpWord(a, n, 1), r);
    }
    return arenaRet(a, m0, r);
}

static int termWords(int n, int top) {
    return imin(imax((64 * n + top + 8 + len64((uint64_t)n) + 63) / 64, 1), n);
}

// mpTopK returns x truncated to its first k words, if it has more (Go's mpTop).
static MpF mpTopK(MpF x, int k) {
    int d = x.len - k;
    if (d > 0) {
        x.m += d;
        x.len = k;
        x.exp += 64 * d;
    }
    return x;
}

static MpF mpMulInt(Arena *a, int n, MpF x, int64_t k) {
    if (k < 0) {
        return mpNeg(mpMulWord(a, n, x, (uint64_t)(-k)));
    }
    return mpMulWord(a, n, x, (uint64_t)k);
}

// mpAtanh2 returns 2 atanh(z) = ln((1+z)/(1-z)), for |z| <= 1/2.
static MpF mpAtanh2(Arena *a, int n, MpF z) {
    if (z.len == 0) {
        return MPF_ZERO;
    }
    int m0 = arenaMark(a);
    MpF w = mpMul(a, n, z, z);
    uint64_t *sumSlot = arenaWords(a, n), *pSlot = arenaWords(a, n);
    uint64_t one = 1;
    MpF sum = mpNormTo(sumSlot, n, &one, 1, 0, false);
    MpF p = mpKeep(pSlot, sum);
    for (uint64_t k = 3; !a->overflow; k += 2) {
        int m = arenaMark(a);
        int nk = termWords(n, mpTop2(p) + mpTop2(w));
        p = mpKeep(pSlot, mpMul(a, nk, mpTopK(p, nk), mpTopK(w, nk)));
        if (p.len == 0 || mpTop2(p) < -(64 * n + 2)) {
            break;
        }
        sum = mpKeep(sumSlot, mpAdd(a, n, sum, mpDivWord(a, nk, p, k)));
        arenaRelease(a, m);
    }
    return arenaRet(a, m0, mpShift(mpMul(a, n, z, sum), 1));
}

static MpF mpLn2Series(Arena *a, int n) {
    int m = arenaMark(a);
    return arenaRet(a, m, mpAtanh2(a, n, mpDivWord(a, n, mpWord(a, n, 1), 3)));
}

static MpF mpLn2(Arena *a, int n) {
    if (n <= LN_WORDS) {
        return (MpF){(uint64_t *)LN2_WORDS + (LN_WORDS - n), n, LN2_EXP + 64 * (LN_WORDS - n), false};
    }
    return mpLn2Series(a, n);
}

static MpF mpLn10(Arena *a, int n) {
    if (n <= LN_WORDS) {
        return (MpF){(uint64_t *)LN10_WORDS + (LN_WORDS - n), n, LN10_EXP + 64 * (LN_WORDS - n), false};
    }
    int m = arenaMark(a);
    return arenaRet(a, m, mpAdd(a, n, mpMulWord(a, n, mpLn2Series(a, n), 3),
                                mpAtanh2(a, n, mpDivWord(a, n, mpWord(a, n, 1), 9))));
}

static MpU128 mulWordU(uint64_t a, uint64_t b) {
    uint64_t lo;
    uint64_t hi = mul64(a, b, &lo);
    return u128(hi, lo);
}

// mpLn returns ln(c * 10^e), for 0 < c < 10^38. The value must not be 1.
static MpF mpLn(Arena *a, int n, MpU128 c, int e) {
    int d = digitsU(c) - 1;
    MpU128 p = pow10U(d);
    if (cmpU(c, addU(p, addU(p, p))) >= 0) {
        d++;
    }
    p = pow10U(d);
    int b = lenU(c) - lenU(p);
    int m0 = arenaMark(a);
    uint64_t tc = mpInt(a, 1, c.hi, c.lo).m[0];
    uint64_t tp = mpInt(a, 1, p.hi, p.lo).m[0];
    if (cmpU(mulWordU(tc, 70), mulWordU(tp, 99)) >= 0) {
        b++;
    } else if (cmpU(mulWordU(tc, 99), mulWordU(tp, 70)) < 0) {
        b--;
    }
    MpF num = mpInt(a, n, c.hi, c.lo), den = mpInt(a, n, p.hi, p.lo);
    if (b < 0) {
        num = mpShift(num, -b);
    } else {
        den = mpShift(den, b);
    }
    MpF z = mpDiv(a, n, mpSub(a, n, num, den), mpAdd(a, n, num, den));
    MpF v = mpAtanh2(a, n, z);
    if (b != 0) {
        v = mpAdd(a, n, v, mpMulInt(a, n, mpLn2(a, n), (int64_t)b));
    }
    if (e + d != 0) {
        v = mpAdd(a, n, v, mpMulInt(a, n, mpLn10(a, n), (int64_t)(e + d)));
    }
    return arenaRet(a, m0, v);
}

// mpLn1p returns ln(1+x) for a finite x above -1 and not zero.
static MpF mpLn1p(Arena *a, int n, MpDec x) {
    MpU128 c;
    int e;
    if (onePlus(x, &c, &e)) {
        return mpLn(a, n, c, e);
    }
    int m = arenaMark(a);
    c = strip(x, &e);
    MpF xf = mpDec(a, n, x.neg, c, e);
    MpF two = mpWord(a, n, 2);
    if (e < 0) {
        return arenaRet(a, m, mpAtanh2(a, n, mpDiv(a, n, xf, mpAdd(a, n, two, xf))));
    }
    MpF inv = mpDiv(a, n, mpWord(a, n, 1), xf);
    return arenaRet(a, m, mpAdd(a, n, mpLn(a, n, c, e),
                                mpAtanh2(a, n, mpDiv(a, n, inv, mpAdd(a, n, two, inv)))));
}

// mpFloor returns the integer part of |x| as a 128-bit integer; near reports
// that the fraction is within 2^guard units of x's last bit of 0 or of 1. ok is
// false if the integer part does not fit or x has too few fraction bits.
static uint64_t floorWord(MpF x, int p) {
    int i = p >> 6;
    unsigned s = (unsigned)(p & 63);
    uint64_t w = 0;
    if (i < x.len) {
        w = x.m[i] >> s;
    }
    if (s != 0 && i + 1 < x.len) {
        w |= x.m[i + 1] << (64 - s);
    }
    return w;
}

static bool mpFloor(MpF x, int guard, uint64_t *hi, uint64_t *lo, bool *near) {
    int fracBits = -x.exp;
    if (x.len == 0 || fracBits < guard + 2 || mpTop2(x) > 128) {
        *hi = *lo = 0;
        *near = false;
        return false;
    }
    bool zeros = true, ones = true;
    for (int p = guard; p < fracBits; p += 64) {
        uint64_t w = floorWord(x, p);
        int k = fracBits - p;
        if (k < 64) {
            w |= ~(uint64_t)0 << k;
            if (w != ~(uint64_t)0) {
                ones = false;
            }
            w &= ~(~(uint64_t)0 << k);
            if (w != 0) {
                zeros = false;
            }
            break;
        }
        if (w != 0) {
            zeros = false;
        }
        if (w != ~(uint64_t)0) {
            ones = false;
        }
    }
    *hi = floorWord(x, fracBits + 64);
    *lo = floorWord(x, fracBits);
    *near = zeros || ones;
    return true;
}

static MpF mpExpSmall(Arena *a, int n, MpF r) {
    const int j = 12;
    int m0 = arenaMark(a);
    uint64_t *sumSlot = arenaWords(a, n), *termSlot = arenaWords(a, n);
    uint64_t one = 1;
    MpF sum = mpNormTo(sumSlot, n, &one, 1, 0, false);
    if (r.len != 0) {
        r = mpShift(r, -j);
        int m = arenaMark(a);
        sum = mpKeep(sumSlot, mpAdd(a, n, sum, r));
        arenaRelease(a, m);
        MpF term = r;
        for (uint64_t i = 2; !a->overflow; i++) {
            m = arenaMark(a);
            int ni = termWords(n, mpTop2(term) + mpTop2(r));
            term = mpKeep(termSlot, mpDivWord(a, ni, mpMul(a, ni, mpTopK(term, ni), mpTopK(r, ni)), i));
            if (term.len == 0 || mpTop2(term) < -(64 * n + 2)) {
                break;
            }
            sum = mpKeep(sumSlot, mpAdd(a, n, sum, term));
            arenaRelease(a, m);
        }
    }
    for (int i = 0; i < j; i++) {
        int m = arenaMark(a);
        sum = mpKeep(sumSlot, mpMul(a, n, sum, sum));
        arenaRelease(a, m);
    }
    return arenaRet(a, m0, sum);
}

// mpExp returns e^t, t not zero.
static MpF mpExp(Arena *a, int n, MpF t, int *ev) {
    *ev = EV_VALUE;
    if (mpTop2(t) > 15) {
        *ev = t.neg ? EV_UNDERFLOW : EV_OVERFLOW;
        return MPF_ZERO;
    }
    if (mpTop2(t) < -(64 * n - 50)) {
        *ev = t.neg ? EV_BELOW : EV_ABOVE;
        return MPF_ZERO;
    }
    if (mpTop2(t) < -1) {
        return mpExpSmall(a, n, t);
    }
    int m = arenaMark(a);
    MpF ln2 = mpLn2(a, n + 1);
    uint64_t halfWord = (uint64_t)1 << 63;
    MpF half = {&halfWord, 1, -64, t.neg};
    uint64_t hi, lo;
    bool near;
    mpFloor(mpAdd(a, 2, mpDiv(a, 2, t, ln2), half), 0, &hi, &lo, &near);
    int64_t k = (int64_t)lo;
    if (t.neg) {
        k = -k;
    }
    MpF r = mpSub(a, n + 1, t, mpMulInt(a, n + 1, ln2, k));
    return arenaRet(a, m, mpShift(mpExpSmall(a, n, mpNorm(a, n, r.m, r.len, r.exp, r.neg)), (int)k));
}

// MARK: - The digits

#define GUARD_BITS 44
#define LOG10_TWO INT64_C(330985980541) // log10(2) * 2^40, truncated

// mpDigits returns the first k digits of v, which is positive: c with
// 10^(k-1) <= c < 10^k and c <= v/10^q < c+1. It returns false if an error of
// up to 2^GUARD_BITS units in the last place of v could change c.
static bool mpDigits(Arena *a, int n, MpF v, int k, MpU128 *c, int *qOut) {
    int q = (int)(((int64_t)(mpTop2(v) - 1) * LOG10_TWO) >> 40) - (k - 1);
    for (int try = 0; try < 4; try++) {
        int m = arenaMark(a);
        uint64_t hi, lo;
        bool near;
        bool fits = mpFloor(mpScale10(a, n, v, q), GUARD_BITS, &hi, &lo, &near);
        arenaRelease(a, m);
        *c = u128(hi, lo);
        *qOut = q;
        if (!fits || cmpU(*c, pow10U(k)) >= 0) {
            q++;
        } else if (cmpU(*c, pow10U(k - 1)) < 0) {
            q--;
        } else {
            return !near;
        }
    }
    *qOut = q;
    return false;
}

// MARK: - Evaluation

typedef enum { EVAL_POW_INT, EVAL_COMPOUND_FAR, EVAL_POW_LN, EVAL_COMPOUND } EvalOp;

// A value for ziv to compute (Go's eval, the operations of pown and compound).
typedef struct {
    EvalOp op;
    MpU128 c; // the base of a power: c * 10^e, c stripped
    int e;
    int64_t n; // the count of the power
    MpDec x;   // the operand of a compound
    int bit;   // evalCompoundFar: 2|n|/x is below 2^bit
    bool exact; // evalCompoundFar: x^n is a short decimal
} Eval;

static MpF evalRun(const Eval *v, Arena *a, int n, int *ev) {
    MpF t;
    switch (v->op) {
    case EVAL_POW_INT:
        return mpPowInt(a, n, mpDec(a, n, false, v->c, v->e), v->n, ev);
    case EVAL_COMPOUND_FAR:
        if (v->bit >= -(64 * n - 50)) {
            t = mpMulInt(a, n, mpLn1p(a, n, v->x), v->n);
        } else if (!v->exact) {
            t = mpMulInt(a, n, mpLn(a, n, v->c, v->e), v->n);
        } else {
            *ev = (v->n < 0) ? EV_BELOW : EV_ABOVE;
            return MPF_ZERO;
        }
        break;
    case EVAL_POW_LN:
        t = mpMulInt(a, n, mpLn(a, n, v->c, v->e), v->n);
        break;
    default: // EVAL_COMPOUND
        t = mpMulInt(a, n, mpLn1p(a, n, v->x), v->n);
        break;
    }
    return mpExp(a, n, t, ev);
}

#define FAR_TOP (1 << 17)

// The store of an evaluation. Go's first evaluation, at 3 words, uses up to 53
// words of it and a second, at 6, up to 101; each doubling about doubles that.
// An evaluation runs at n words only if MP_WORDS_PER_N * n + MP_WORDS_SLACK fit,
// which allows 3, 6, ..., 96 words: beyond Go's first two attempts (one value
// in 2^24 needs a second) by four doublings.
#define MP_STORE 4096
#define MP_WORDS_PER_N 24
#define MP_WORDS_SLACK 128

// ziv returns the result for the positive, inexact value that v computes, with
// the sign neg (Go's ziv with scale 0): the first 37 digits of the value and
// sticky, once an evaluation is close enough to be sure of them.
static MpResult ziv(bool neg, MpDec near, const Eval *v) {
    const int k = P128 + 3;
    if (isZeroU(near.c)) {
        near.c.lo = 1;
    }
    uint64_t store[MP_STORE];
    Arena a = {store, 0, MP_STORE, false};
    MpResult last = {{MP_FINITE, neg, {1, 0}, 0}, true};
    for (int n = 3;; n *= 2) {
        if (MP_WORDS_PER_N * n + MP_WORDS_SLACK > MP_STORE) {
            // Go doubles on to 4096 words. A value that 96 words (6144 bits)
            // cannot separate from a number of 37 digits is one in about
            // 2^6000; the last digits found are used.
            return last;
        }
        arenaRelease(&a, 0);
        a.overflow = false;
        int ev = EV_VALUE;
        MpF x = evalRun(v, &a, n, &ev);
        if (a.overflow) {
            continue; // the value is not used: try a precision that fits
        }
        if (ev == EV_VALUE) {
            int t = mpTop2(x);
            if (t > FAR_TOP) {
                ev = EV_OVERFLOW;
            } else if (t < -FAR_TOP) {
                ev = EV_UNDERFLOW;
            }
        }
        MpResult r = {{MP_FINITE, neg, {0, 0}, 0}, true};
        switch (ev) {
        case EV_ABOVE:
        case EV_BELOW: {
            r.d.c = near.c;
            r.d.e = near.e;
            int j = k - digitsU(r.d.c);
            if (j > 0) {
                bool fits;
                r.d.c = mulU(r.d.c, pow10U(j), &fits);
                r.d.e -= j;
            }
            if (ev == EV_BELOW) {
                r.d.c = subU(r.d.c, u128(0, 1));
            }
            break;
        }
        case EV_OVERFLOW:
            r.d.c = u128(0, 1);
            r.d.e = FAR_EXP;
            break;
        case EV_UNDERFLOW:
            r.d.c = u128(0, 1);
            r.d.e = -FAR_EXP;
            break;
        default: {
            MpU128 c;
            int q;
            bool ok = mpDigits(&a, n, x, k, &c, &q);
            if (a.overflow) {
                continue;
            }
            last.d.c = c;
            last.d.e = clampExp(q);
            if (!ok) {
                continue;
            }
            r.d.c = c;
            r.d.e = q;
            break;
        }
        }
        r.d.e = clampExp(r.d.e);
        return r;
    }
}

// MARK: - pown and compound

MpResult mp_pown128(MpDec x, int64_t n) {
    bool neg = x.neg && (n & 1) != 0;
    if (n == 0) {
        return resOne();
    }
    if (decIsZero(x)) {
        if (n < 0) {
            return resInf(neg);
        }
        return resZero(neg, mulExp(x.e, n));
    }
    if (x.kind == MP_INF) {
        if (n < 0) {
            return resZero(neg, 0);
        }
        return resInf(neg);
    }
    int e;
    MpU128 c = strip(x, &e);
    MpU128 N;
    int64_t exp;
    if (powExact(c, e, n, &N, &exp)) {
        return exactRes(neg, N, exp, mulExp(x.e, n));
    }
    EvalOp op = (n <= MAX_POW_INT && n >= -MAX_POW_INT) ? EVAL_POW_INT : EVAL_POW_LN;
    MpDec none = {MP_FINITE, false, {0, 0}, 0};
    Eval v = {op, c, e, n, none, 0, false};
    return ziv(neg, none, &v);
}

MpResult mp_compound128(MpDec x, int64_t n) {
    if (x.kind == MP_NAN) {
        return resOne(); // n is 0
    }
    if (x.kind == MP_INF) {
        if (x.neg) {
            return resNaN();
        }
        if (n == 0) {
            return resOne();
        }
        if (n < 0) {
            return resZero(false, 0);
        }
        return resInf(false);
    }
    if (decIsZero(x) || n == 0) {
        if (x.neg && !decIsZero(x)) {
            int e;
            MpU128 c = strip(x, &e);
            if (!belowOne(c, e) && !isOne(c, e)) {
                return resNaN(); // x < -1, even for n = 0
            }
        }
        return resOne();
    }
    int e;
    MpU128 c = strip(x, &e);
    if (x.neg && !belowOne(c, e)) {
        if (!isOne(c, e)) {
            return resNaN(); // x < -1
        }
        if (n < 0) {
            return resInf(false); // 0^n, a division by zero
        }
        // An exact zero: the preferred exponent floor(n * min(0, Q(x))) (IEEE
        // 754-2019 9.2.2). Go returns +0E+0 here; fixed there too.
        return resZero(false, mulExp(imin(x.e, 0), n));
    }
    MpU128 b;
    int eb;
    bool shortB = onePlus(x, &b, &eb);
    MpDec none = {MP_FINITE, false, {0, 0}, 0};
    if (shortB) {
        MpU128 N;
        int64_t exp;
        if (powExact(b, eb, n, &N, &exp)) {
            return exactRes(false, N, exp, mulExp(imin(x.e, 0), n));
        }
    }
    if (shortB && n <= MAX_POW_INT && n >= -MAX_POW_INT) {
        Eval v = {EVAL_POW_INT, b, eb, n, none, 0, false};
        return ziv(false, none, &v);
    }
    if (shortB || e < 0) {
        Eval v = {EVAL_COMPOUND, {0, 0}, 0, n, x, 0, false};
        return ziv(false, none, &v);
    }
    // x is 10^37 or more: the result is x^n, a little more or less of it.
    MpU128 N = {0, 0};
    int64_t exp = 0;
    bool exact = powExact(c, e, n, &N, &exp);
    uint64_t an = (n < 0) ? (uint64_t)(-n) : (uint64_t)n;
    int bit = len64(an) + 1 - 3 * (digitsU(c) - 1 + e);
    MpDec near = {MP_FINITE, false, N, clampExp(exp)};
    Eval v = {EVAL_COMPOUND_FAR, c, e, n, x, bit, exact};
    return ziv(false, near, &v);
}
