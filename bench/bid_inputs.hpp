// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_BENCH_BID_INPUTS_HPP
#define DECIMAL128C_BENCH_BID_INPUTS_HPP

// Input-class generators (see the op-pairing table legend). A "canonical" input
// is a BID-encoded decimal128 value as two limbs; the bridge fans it out to each
// library's native form. Generators are DETERMINISTIC (seeded) so every run and
// both libraries see byte-identical inputs.
//
// Status: SCAFFOLD. make_bid / specials / class N are implemented; the
// distribution-specific classes are stubbed with TODOs.

#include <cstdint>
#include <utility>
#include <vector>

namespace bench {

// A BID-encoded decimal128 value: w[0]=low64, w[1]=high64 (little-endian).
struct Bid128 {
    uint64_t lo;
    uint64_t hi;
};

// The pairing-table input classes.
// Add/sub alignment bands follow the BenchmarkMatrix.md taxonomy
// (SQ/NQ/OQ/FQ); see www/BenchmarkMatrix.md §3.1.
enum class InputClass {
    N,   // finite-normal random
    SQ,  // same qExp pair (Δ=0); was SE
    NQ,  // near qExp, NO rounding (trim=0): result still fits 34 digits
    OQ,  // overlapping qExp: align + round (trim≥1, smaller operand overlaps); was NE
    FQ,  // far qExp: smaller operand fully swamped; was FE
    // Multiply bands by product digitLen (BenchmarkMatrix.md §3.2):
    CP,  // Compact Product  (≤34 digits): no scaling
    WP,  // Wide Product     (35–38): 128-bit recipMulPow10
    XP,  // eXtra-wide Product (>38, up to 68): 256-bit recipMulPow10
    // Divide bands by divisor digitLen (§3.3); scaled dividend = 34 + digitLen(y):
    CD,  // Compact Divide  (digitLen(y) 1–4): 128÷64
    WD,  // Wide Divide     (5–~19): 256÷64
    XD,  // eXtra Divide    (~20–34): 256÷128 Möller–Granlund
    // Value-driven divide fast/slow paths (§3.3): residue EXACT, not generic.
    ET,  // Exact/Terminating: x = y·q exact -> residue EXACT + trailing-zero strip
    PT,  // Power-of-Ten divisor: y = 10^k -> exponent-only exact result (CD kernel)
    CX,  // cancellation (near-equal subtract) — the SQ-x/NQ-x modifier
    DQ,  // divide-quotient-length variants
    DL,  // digit-length sweep (feed GB Complexity())
    SV,  // special values (0 / Inf / NaN)
    RT   // reuse Intel readtest operands (realistic mixed)
};

// --- Encoding helpers --------------------------------------------------------

// Canonical BID for a finite value: (-1)^sign * coeff * 10^unbiasedExp, with
// coeff = (coeffHi << 64 | coeffLo) and coeff < 10^34. Uses the common BID form
// (combination top bits != 0b11): sign[127], 14-bit biased exp [126:113],
// 113-bit coefficient [112:0]. 10^34-1 < 2^113, so every canonical coefficient
// fits this form — the 0b11 form is never needed here.
inline Bid128 make_bid(bool sign, int unbiasedExp, uint64_t coeffHi, uint64_t coeffLo) {
    const uint32_t biased = (uint32_t)(unbiasedExp + 6176); // exp in [-6176, 6111]
    Bid128 b;
    b.lo = coeffLo;
    b.hi = (sign ? (1ull << 63) : 0ull)
         | ((uint64_t)(biased & 0x3FFF) << 49)
         | (coeffHi & ((1ull << 49) - 1)); // coeff high bits [112:64]
    return b;
}

inline Bid128 bid_inf(bool sign)  { return Bid128{0, (sign ? 0xF800000000000000ull : 0x7800000000000000ull)}; }
inline Bid128 bid_qnan(bool sign) { return Bid128{0, (sign ? 0xFC00000000000000ull : 0x7C00000000000000ull)}; }
inline Bid128 bid_snan(bool sign) { return Bid128{0, (sign ? 0xFE00000000000000ull : 0x7E00000000000000ull)}; }
inline Bid128 bid_zero(bool sign) { return make_bid(sign, 0, 0, 0); }

// --- Generators --------------------------------------------------------------

using BinaryPair = std::pair<Bid128, Bid128>;

// Default sample size per class (override per registration as needed).
inline constexpr std::size_t kDefaultN = 4096;

// Generate `n` operand pairs for a binary op of the given class.
// IMPLEMENTED: N, SQ, NQ, OQ, FQ, CX, DQ, DL, SV (representative). STUBBED: RT.
std::vector<BinaryPair> generate_binary(InputClass cls, std::size_t n = kDefaultN, uint64_t seed = 0x1234567);

// Generate `n` operands for a unary op (sqrt, exp, predicates, ...).
std::vector<Bid128> generate_unary(InputClass cls, std::size_t n = kDefaultN, uint64_t seed = 0x1234567);

// Operand pairs for LATENCY chains (acc = op(acc, b[i])): both operands are
// near unit magnitude ([1.0, 2.0)) so add/sub chains stay bounded. NOTE: a
// multiplicative chain (mul/div) still drifts toward Inf/0 over a long run — a
// magnitude-stable scheme (reciprocal pairing or periodic reseed) is a TODO;
// throughput is the trustworthy headline until then.
std::vector<BinaryPair> generate_latency_binary(std::size_t n = kDefaultN, uint64_t seed = 0xABCDEF);

} // namespace bench

#endif
