// SPDX-License-Identifier: MIT
#include "bid_inputs.hpp"

#include <algorithm>

// Deterministic generators producing CANONICAL decimal128 values (coefficient
// strictly < 10^34), which is what makes the correctness gate meaningful: two
// conforming, correctly-rounded implementations must agree bit-for-bit on
// canonical finite inputs. Coefficients are built with unsigned __int128.
//
// Implemented: N, SQ, NQ, OQ, FQ, CX, DQ, DL, SV. RT (Intel readtest corpus) still
// needs the rosetta operand parser wired in — falls back to N for now.

namespace bench {
namespace {

using u128 = unsigned __int128;

// 10^k for k in 0..38 (10^34 < 2^113 < 2^128).
u128 pow10(int k) {
    u128 p = 1;
    for (int i = 0; i < k; ++i) p *= 10;
    return p;
}

// splitmix64 — deterministic, platform-stable; both libraries see identical
// inputs across runs and machines.
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed) {}
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    u128 next128() { return ((u128)next() << 64) | next(); }
    int range(int lo, int hi) { return lo + (int)(next() % (uint64_t)(hi - lo + 1)); }
    bool sign() { return (next() & 1) != 0; }
    // Biased sign: negative 1-in-oneIn (true == negative). Consumes exactly one
    // next() call, identical to sign(), so swapping sign()->signBias() leaves the
    // RNG stream position unchanged (only the sign bit changes; magnitudes/quanta
    // stay byte-identical, and other bands are untouched).
    bool signBias(int oneIn) { return (next() % (uint64_t)oneIn) == 0; }
};

// A coefficient with exactly k decimal digits: value in [10^(k-1), 10^k - 1].
// k is clamped to 1..34.
u128 coeff_kdigits(Rng& r, int k) {
    if (k < 1) k = 1;
    if (k > 34) k = 34;
    u128 lo = pow10(k - 1);
    u128 span = pow10(k) - lo; // 10^k - 10^(k-1)
    return lo + (r.next128() % span);
}

Bid128 make_bid_c(bool sign, int unbiasedExp, u128 coeff) {
    return make_bid(sign, unbiasedExp, (uint64_t)(coeff >> 64), (uint64_t)coeff);
}

// Random canonical finite: random digit length, moderate exponent band so
// arithmetic does not constantly overflow/underflow (which would collapse to
// special-value fast paths and corrupt timing).
Bid128 randFinite(Rng& r, int expLo = -40, int expHi = 40) {
    int k = r.range(1, 34);
    return make_bid_c(r.sign(), r.range(expLo, expHi), coeff_kdigits(r, k));
}

const Bid128 kSpecials[6] = {
    bid_zero(false), bid_zero(true), bid_inf(false),
    bid_inf(true),   bid_qnan(false), bid_snan(false)
};

// Coefficient-width band for a magnitude profile (BenchmarkMatrix.md §2.1).
// P_fin: < 2^64 ⇒ ≤19 significant digits. P_max: full-width 33..34.
void profWidth(Profile p, int& lo, int& hi) {
    if (p == Profile::P_fin) { lo = 1;  hi = 19; }
    else                     { lo = 33; hi = 34; } // P_max
}

// P_fin currency quantum: fractional digits ∈ {0,2,4,6} (qExp ∈ {0,-2,-4,-6}). A
// k-digit coefficient admits up to k-1 fractional places (so the value keeps ≥1
// integer digit, i.e. ≥ 1). pickFrac returns an allowed fractional count ≤ cap.
const int kFrac[4] = {0, 2, 4, 6};
int fracCount(int cap) { int m = 0; for (int i = 0; i < 4; ++i) if (kFrac[i] <= cap) ++m; return m; }
int pickFrac(Rng& r, int cap) { return kFrac[r.range(0, fracCount(cap) - 1)]; }

int digits10(u128 v) { int d = 0; do { ++d; v /= 10; } while (v); return d; }

// P_fin / P_max operand pairs (BenchmarkMatrix.md §2.1). Same band RELATION as
// P_gen, but operand MAGNITUDES follow the profile. P_fin: ≤19-digit log-uniform
// coefficients, currency quantum {0,-2,-4,-6}, every operand ≥1 integer digit —
// the ≤19-digit cap bounds the aligned span < 34, so add/sub is only SQ (same
// qExp, the ~75% same-quantum reality) and NQ (differing qExp, gap 2/4/6, aligns
// with NO rounding); OQ/FQ cannot occur and are not emitted. P_max: full-width
// 33..34 wide-path stress. Callers emit only the feasible (cls, profile) pairs
// (dump_corpus.cpp); coefficients stay canonical (< 10^34).
std::vector<BinaryPair> generate_profiled(InputClass cls, std::size_t n,
                                          uint64_t seed, Profile p) {
    Rng r(seed);
    std::vector<BinaryPair> out;
    out.reserve(n);
    int wlo, whi;
    profWidth(p, wlo, whi);

    if (p == Profile::P_fin) {
        for (std::size_t i = 0; i < n; ++i) {
            switch (cls) {
            case InputClass::FM: { // realistic add/sub MIX: 75% same qExp, 25% independent;
                                   // signs 15/16 positive (financial reality: amounts skew +)
                int ka = r.range(1, 19), kb = r.range(1, 19);          // log-uniform, ≤19 digits
                bool independent = (r.range(1, 4) == 4);               // 25% independent quanta
                if (independent) {
                    // each operand its own quantum ⇒ gap ∈ {0,2,4,6}; gap>4 leaves the pack path
                    out.push_back({make_bid_c(r.signBias(16), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                                   make_bid_c(r.signBias(16), -pickFrac(r, kb - 1), coeff_kdigits(r, kb))});
                } else {
                    // 75%: both operands SAME qExp (same-quantum add/sub ⇒ SQ path)
                    int frac = pickFrac(r, std::min(ka, kb) - 1);      // shared; both ≥1 int digit
                    out.push_back({make_bid_c(r.signBias(16), -frac, coeff_kdigits(r, ka)),
                                   make_bid_c(r.signBias(16), -frac, coeff_kdigits(r, kb))});
                }
                break;
            }
            case InputClass::CP: { // compact product ≤34 from ≤19-digit operands
                int s = r.range(2, 34);
                int ka = r.range(std::max(1, s - 19), std::min(19, s - 1)), kb = s - ka;
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                               make_bid_c(r.sign(), -pickFrac(r, kb - 1), coeff_kdigits(r, kb))});
                break;
            }
            case InputClass::WP: { // wide product 35–38 (e.g. 19×19)
                int s = r.range(36, 38);
                int ka = r.range(std::max(1, s - 19), std::min(19, s - 1)), kb = s - ka;
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                               make_bid_c(r.sign(), -pickFrac(r, kb - 1), coeff_kdigits(r, kb))});
                break;
            }
            case InputClass::CD: { // compact divisor 1–4, ≤19-digit dividend
                int ka = r.range(1, 19), kd = r.range(1, 4);
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                               make_bid_c(r.sign(), -pickFrac(r, kd - 1), coeff_kdigits(r, kd))});
                break;
            }
            case InputClass::WD: { // wide divisor 5–19, ≤19-digit dividend
                int ka = r.range(1, 19), kd = r.range(5, 19);
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                               make_bid_c(r.sign(), -pickFrac(r, kd - 1), coeff_kdigits(r, kd))});
                break;
            }
            case InputClass::ET: { // exact x = y·q, CD-width divisor, x ≤19 digits
                int ky = r.range(1, 4);
                u128 y = coeff_kdigits(r, ky);
                u128 q = coeff_kdigits(r, r.range(1, std::max(1, 19 - ky)));
                u128 x = y * q;
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, digits10(x) - 1), x),
                               make_bid_c(r.sign(), -pickFrac(r, ky - 1), y)});
                break;
            }
            case InputClass::PT: { // power-of-ten divisor 10^k, ≤19-digit dividend
                int ka = r.range(1, 19);
                out.push_back({make_bid_c(r.sign(), -pickFrac(r, ka - 1), coeff_kdigits(r, ka)),
                               make_bid_c(r.sign(), r.range(0, 15), (u128)1)});
                break;
            }
            default: // infeasible under P_fin (OQ/FQ/XP/XD) — not emitted
                out.push_back({make_bid_c(r.sign(), 0, coeff_kdigits(r, r.range(1, 19))),
                               make_bid_c(r.sign(), 0, coeff_kdigits(r, r.range(1, 19)))});
                break;
            }
        }
        return out;
    }

    // P_max: full-width 33–34 wide-path stress (exponents span the range).
    auto w = [&](int lo, int hi) { return coeff_kdigits(r, r.range(lo, hi)); };
    for (std::size_t i = 0; i < n; ++i) {
        switch (cls) {
        case InputClass::SQ: {
            int e = r.range(-40, 40);
            out.push_back({make_bid_c(r.sign(), e, w(wlo, whi)),
                           make_bid_c(r.sign(), e, w(wlo, whi))});
            break;
        }
        case InputClass::OQ: {
            int e = r.range(-40, 40), d = r.range(2, 12);
            out.push_back({make_bid_c(r.sign(), e,     w(wlo, whi)),
                           make_bid_c(r.sign(), e + d, w(wlo, whi))});
            break;
        }
        case InputClass::FQ: {
            out.push_back({make_bid_c(r.sign(), r.range(20, 40),   w(wlo, whi)),
                           make_bid_c(r.sign(), r.range(-40, -20), w(wlo, whi))});
            break;
        }
        case InputClass::XP: {
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), w(wlo, whi)),
                           make_bid_c(r.sign(), r.range(-10, 10), w(wlo, whi))});
            break;
        }
        case InputClass::XD: {
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), w(wlo, whi)),
                           make_bid_c(r.sign(), r.range(-10, 10), w(std::max(20, wlo), whi))});
            break;
        }
        default:
            out.push_back({make_bid_c(r.sign(), r.range(-40, 40), w(wlo, whi)),
                           make_bid_c(r.sign(), r.range(-40, 40), w(wlo, whi))});
            break;
        }
    }
    return out;
}

} // namespace

std::vector<BinaryPair> generate_binary(InputClass cls, std::size_t n, uint64_t seed,
                                        Profile profile) {
    if (profile != Profile::P_gen) return generate_profiled(cls, n, seed, profile);

    Rng r(seed);
    std::vector<BinaryPair> out;
    out.reserve(n);

    for (std::size_t i = 0; i < n; ++i) {
        switch (cls) {
        case InputClass::N:
            out.push_back({randFinite(r), randFinite(r)});
            break;

        case InputClass::SQ: { // same qExp (Δ=0); compact regime so the compact
            // alternatives (rust_decimal / System.Decimal, ≤28 digits, scale ≤28)
            // can represent operands AND the sum: qExp ∈ [0,-8] (scale ≤8) and
            // widths ≤27 so the carry keeps the sum ≤28 digits (<10^28).
            int e = r.range(-8, 0);
            int ka = r.range(1, 27), kb = r.range(1, 27);
            out.push_back({make_bid_c(r.sign(), e, coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), e, coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::NQ: { // near qExp: 1≤Δ≤4, trim=0 (pack-direct path). Compact
            // (qExp ∈ [0,-8]). The aligned result spans max(kLo, Δ+kHi) digits, so
            // cap the higher-exponent operand at 27-Δ ⇒ result ≤28 digits (<10^28,
            // compact-alt representable) and trim=0.
            int d = r.range(1, 4);
            int eLo = r.range(-8, -d);          // lower-exp operand; higher = eLo+d ≤ 0
            int ka = r.range(1, 27), kb = r.range(1, 27 - d);
            out.push_back({make_bid_c(r.sign(), eLo,     coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), eLo + d, coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::MQ: { // middle qExp: Δ>4 (5..8), trim=0 (qAlignDelta>4 path,
            // no round). Same compact construction as NQ with the wider gap.
            int d = r.range(5, 8);
            int eLo = r.range(-8, -d);
            int ka = r.range(1, 27), kb = r.range(1, 27 - d);
            out.push_back({make_bid_c(r.sign(), eLo,     coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), eLo + d, coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::OQ: { // overlapping qExp: align + round (trim>=1, smaller
            // operand still overlaps, not swamped). Wide operands (25..34 digits)
            // with a moderate gap (2..12 << width) force a real divPow10 + residue.
            int e = r.range(-40, 40), d = r.range(2, 12);
            int ka = r.range(25, 34), kb = r.range(25, 34);
            out.push_back({make_bid_c(r.sign(), e,     coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), e + d, coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::FQ: { // far qExp: smaller operand fully swamped (gap >> 34)
            int ka = r.range(1, 34), kb = r.range(1, 34);
            out.push_back({make_bid_c(r.sign(), r.range(20, 40), coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), r.range(-40, -20), coeff_kdigits(r, kb))});
            break;
        }
        // --- Multiply bands by product digitLen (§3.2). Pick the digit-sum s so the
        // product (= ka+kb or ka+kb-1) lands strictly in band regardless of carry. ---
        case InputClass::CP: { // Compact Product: ≤34 digits (no scaling)
            int s = r.range(2, 34); // product ≤ s ≤ 34
            int ka = r.range(std::max(1, s - 34), std::min(34, s - 1)), kb = s - ka;
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::WP: { // Wide Product: 35–38 digits (128-bit rmp10)
            int s = r.range(36, 38); // product ∈ {35..38} (s-1..s)
            int ka = r.range(std::max(1, s - 34), std::min(34, s - 1)), kb = s - ka;
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, kb))});
            break;
        }
        case InputClass::XP: { // eXtra-wide Product: >38 digits (256-bit rmp10)
            int s = r.range(40, 68); // product ≥ 39 (s-1)
            int ka = r.range(std::max(1, s - 34), std::min(34, s - 1)), kb = s - ka;
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, ka)),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, kb))});
            break;
        }
        // --- Divide bands by divisor digitLen (§3.3). dividend width varies (it
        // cancels from the path); the divisor's digitLen picks the kernel. ---
        case InputClass::CD: { // Compact Divide: divisor 1–4 digits (128÷64)
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(1, 34))),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(1, 4)))});
            break;
        }
        case InputClass::WD: { // Wide Divide: divisor 5–19 digits (256÷64)
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(1, 34))),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(5, 19)))});
            break;
        }
        case InputClass::XD: { // eXtra Divide: divisor 20–34 digits (256÷128 M&G)
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(1, 34))),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, r.range(20, 34)))});
            break;
        }
        case InputClass::ET: { // Exact/Terminating: x = y·q exact (residue EXACT).
            // CD-width divisor (1–4 digits) so ET pairs against CD — the CD↔ET delta
            // is purely the exact-result + trailing-zero-strip cost (§3.3). Constrain
            // the product to <10^34 (k_y + k_q ≤ 34) so x = y·q stays canonical/exact.
            int ky = r.range(1, 4);
            u128 y = coeff_kdigits(r, ky);
            u128 q = coeff_kdigits(r, r.range(1, 34 - ky));
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), y * q),
                           make_bid_c(r.sign(), r.range(-10, 10), y)});
            break;
        }
        case InputClass::PT: { // Power-of-Ten divisor: y = 10^k (coeff 1) -> exponent-
            // only exact result; digitLen(y)=1 runs the CD kernel (candidate fast path).
            out.push_back({randFinite(r, -10, 10),
                           make_bid_c(r.sign(), r.range(-15, 15), (u128)1)});
            break;
        }
        case InputClass::CX: { // near-cancellation: x and -(x +/- tiny) at same exp
            int e = r.range(-40, 40), k = r.range(20, 34);
            u128 c = coeff_kdigits(r, k);
            u128 delta = (u128)r.range(0, 9); // collapse ~k digits down to ~1
            bool s = r.sign();
            out.push_back({make_bid_c(s, e, c), make_bid_c(!s, e, c + delta)});
            break;
        }
        case InputClass::DQ: { // divide quotient length: short (exact-ish) vs long
            if (r.next() & 1) {           // short: dividend = q * divisor
                u128 q = coeff_kdigits(r, r.range(1, 4));
                u128 d = coeff_kdigits(r, r.range(1, 8));
                u128 prod = q * d;        // may exceed 34 digits; reduce if so
                while (prod >= pow10(34)) prod /= 10;
                out.push_back({make_bid_c(r.sign(), r.range(-10, 10), prod),
                               make_bid_c(r.sign(), r.range(-10, 10), d ? d : 1)});
            } else {                      // long: coprime-ish random operands
                out.push_back({randFinite(r, -10, 10), randFinite(r, -10, 10)});
            }
            break;
        }
        case InputClass::DL: { // digit-length sweep: both operands k digits, k cycles 1..34
            int k = 1 + (int)(i % 34);
            out.push_back({make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, k)),
                           make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, k))});
            break;
        }
        case InputClass::SV: // special value vs finite
            out.push_back({kSpecials[r.next() % 6], randFinite(r)});
            break;

        case InputClass::RT: // TODO: load + decode Intel readtest operands
        default:
            out.push_back({randFinite(r), randFinite(r)});
            break;
        }
    }
    return out;
}

// Sign-split post-assignment (see bid_inputs.hpp). The BID sign is bit 63 of the
// high limb; the generated draw sequence is untouched, so magnitudes stay
// byte-identical to the unsplit stream and between the two variants.
std::vector<BinaryPair> generate_binary_split(InputClass cls, SignSplit split,
                                              std::size_t n, uint64_t seed,
                                              Profile profile) {
    std::vector<BinaryPair> out = generate_binary(cls, n, seed, profile);
    constexpr uint64_t kSignBit = 1ull << 63;
    for (BinaryPair& p : out) {
        uint64_t s = p.first.hi & kSignBit;                     // pair sign = x's draw
        uint64_t ys = (split == SignSplit::Same) ? s : (s ^ kSignBit);
        p.second.hi = (p.second.hi & ~kSignBit) | ys;           // y's draw discarded
    }
    return out;
}

// FMA (self + lhs*rhs) triples. lhs/rhs are 33–34-digit coefficients at a fixed
// small exponent ⇒ the product is genuinely wide (~66–68 sig digits, value ~1e9
// spanning exp ~9..-58). `self` is a 1–3-digit coefficient whose exponent picks
// the finalize path: FN (near) drops it INSIDE the product's span (exp -4..4) so
// the full wide product survives ⇒ 256-bit Barrett finalize; FF (far) puts it far
// ABOVE the product MSD (exp 18..24) so the product rounds off ⇒ result fits 128.
std::vector<FmaTriple> generate_fma(bool far, std::size_t n, uint64_t seed) {
    Rng r(seed);
    std::vector<FmaTriple> out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        Bid128 lhs = make_bid_c(r.sign(), -29, coeff_kdigits(r, r.range(33, 34)));
        Bid128 rhs = make_bid_c(r.sign(), -29, coeff_kdigits(r, r.range(33, 34)));
        int se = far ? r.range(18, 24) : r.range(-4, 4);
        Bid128 fself = make_bid_c(r.sign(), se, coeff_kdigits(r, r.range(1, 3)));
        out.push_back({fself, lhs, rhs});
    }
    return out;
}

std::vector<Bid128> generate_unary(InputClass cls, std::size_t n, uint64_t seed) {
    Rng r(seed);
    std::vector<Bid128> out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        switch (cls) {
        case InputClass::SV:
            out.push_back(kSpecials[r.next() % 6]);
            break;
        case InputClass::DL:
            out.push_back(make_bid_c(r.sign(), r.range(-10, 10), coeff_kdigits(r, 1 + (int)(i % 34))));
            break;
        case InputClass::N:
        default:
            // NOTE: includes negatives/zero; sqrt/ln of those yield NaN on BOTH
            // sides (gate is NaN-payload-agnostic). Domain-limit per op for
            // representative *timing* of transcendentals.
            out.push_back(randFinite(r));
            break;
        }
    }
    return out;
}

std::vector<BinaryPair> generate_latency_binary(std::size_t n, uint64_t seed) {
    Rng r(seed);
    std::vector<BinaryPair> out;
    out.reserve(n);
    // Near-unit magnitude in [1.0, 2.0): leading digit 1, exp = -(k-1).
    auto nearUnit = [&](void) -> Bid128 {
        int k = r.range(2, 6);
        u128 base = pow10(k - 1);
        u128 coeff = base + (r.next128() % base); // [10^(k-1), 2*10^(k-1))
        return make_bid_c(false, -(k - 1), coeff);
    };
    for (std::size_t i = 0; i < n; ++i) out.push_back({nearUnit(), nearUnit()});
    return out;
}

} // namespace bench
