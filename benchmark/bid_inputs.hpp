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
    SQ,  // same qExp pair (Δ=0); compact (qExp 0..-8, result <10^28 ⇒ compact-alt representable)
    NQ,  // near qExp: 1≤Δ≤4, trim=0 (pack-direct path); compact
    MQ,  // middle qExp: Δ>4 (5..8), trim=0 (qAlignDelta>4 path, no round); compact
    OQ,  // overlapping qExp: align + round (trim≥1, smaller operand overlaps); was NE
    FQ,  // far qExp: smaller operand fully swamped; was FE
    FM,  // P-fin financial add/sub MIX: currency quantum {0,-2,-4,-6}, 75% same
         // qExp / 25% independent — one realistic stream spanning SQ, NQ-pack
         // (gap ≤4) and the qAlignDelta>4 path. P-fin only (see generate_profiled).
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

// Operand MAGNITUDE profile (BenchmarkMatrix.md §2.1) — a cross-cutting axis
// orthogonal to the band. The band fixes the RELATION between the two operands
// (exponent gap / product width / divisor width); the profile fixes each
// operand's coefficient WIDTH (significant digits). Width gates the fast path, so
// a band number is meaningless without its profile.
enum class Profile {
    P_gen,  // significant digits log-/range-uniform 1..34 (the default; spans >64-bit)
    P_fin,  // financial: coefficients < 2^64 (≤19 sig digits) — the compact reality
    P_max   // full-width stress: coefficients pinned 33..34 digits (wide-path diagnostic)
};

// Generate `n` operand pairs for a binary op of the given class, under the given
// magnitude profile. profile=P_gen reproduces the historical output byte-for-byte
// (untouched code path). P_fin/P_max clamp operand widths to the profile band; some
// (class, profile) pairs are infeasible (e.g. XP/XD under P_fin need >19-digit
// operands; NQ/compact bands under P_max) — callers pick the feasible set (see
// dump_corpus.cpp). IMPLEMENTED: N, SQ, NQ, OQ, FQ, CX, DQ, DL, SV. STUBBED: RT.
std::vector<BinaryPair> generate_binary(InputClass cls, std::size_t n = kDefaultN,
                                        uint64_t seed = 0x1234567,
                                        Profile profile = Profile::P_gen);

// Sign-split datasets for the add/sub alignment bands (AddSubSignSplitWorkOrder):
// the effective operation is op × sign(x) × sign(y), so a 50/50-signed stream
// makes every add/sub cell a blend of the like-sign add path and the unlike-sign
// magnitude-subtract path. The split makes the sign RELATION an explicit corpus
// axis: Same (`_ss`) pairs both operands on one 50/50 draw; Opposite (`_os`)
// negates y relative to x. Post-assignment over generate_binary's output — the
// pair sign is x's drawn sign, y's draw is discarded — so magnitudes are
// byte-identical to the unsplit stream (and between the two variants).
enum class SignSplit {
    Same,     // sign(y) := sign(x)  — add measures the add path, sub the subtract path
    Opposite  // sign(y) := !sign(x) — the same kernels through the other op's entry
};
std::vector<BinaryPair> generate_binary_split(InputClass cls, SignSplit split,
                                              std::size_t n = kDefaultN,
                                              uint64_t seed = 0x1234567,
                                              Profile profile = Profile::P_gen);

// FMA (self + lhs*rhs) operand triple. lhs/rhs are wide (33–34 digit) ⇒ the
// product is genuinely wide (~68 significant digits). `self`'s exponent selects
// the finalize path — the only FMA cost distinction that matters (BenchmarkMatrix
// §3.4): far=false → FN (near): self inside the product's digit span ⇒ full wide
// result ⇒ 256-bit Barrett finalize (slow); far=true → FF (far): self far above
// the product MSD ⇒ product rounds off ⇒ result fits 128 ⇒ fits-128 fast path.
struct FmaTriple { Bid128 fself, lhs, rhs; };
std::vector<FmaTriple> generate_fma(bool far, std::size_t n = kDefaultN, uint64_t seed = 0x1234567);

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
