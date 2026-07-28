// SPDX-License-Identifier: MIT
//
// Swept-corpus DUMP MODE (cross-port sweep, step 1).
//
// Re-uses the existing deterministic band generators (bid_inputs.cpp) and emits
// each generated operand as a CANONICAL decimal string via libbid's
// __bid128_to_string. The string corpus is the single source of truth: every
// port parses the SAME strings with its own rosetta-proven parser, so the
// cross-port swept numbers run over byte-identical operands — and identical to
// the operands the C bench (bench_main.cpp) already sweeps, since both draw from
// generate_binary(cls) with the same default seed/N.
//
// Output: one file per band, <outdir>/<profile>/<band>.txt — except the add/sub
// alignment bands, which emit a sign-split dataset PAIR <band>_ss.txt (same-sign)
// + <band>_os.txt (opposite-sign) with identical magnitudes
// (AddSubSignSplitWorkOrder). Each data line is a space-separated operand pair
// "<x> <y>". Header comments record band/profile/
// seed/count. Profiles: only P-gen (digit-length-uniform 1..34) is emitted today
// — it is exactly what the C generators produce and what the bench measures. The
// P-fin (64-bit) and P-max (34-digit) profiles are a follow-up (they need a
// width knob threaded through the generators); the directory layout already
// reserves their slot.
//
// Usage:  dump_corpus [outdir]      (default outdir = ./corpus)

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <vector>

#include "bid_inputs.hpp"
#include "libbid_shim.h"

using namespace bench;

namespace {

// Canonical decimal string of a generated (already-canonical) BID operand.
// __bid128_to_string is exact on a canonical value (coeff < 10^34) — no float
// round-trip. libbid emits a leading '+' on non-negative values; strip it so the
// text matches the ecosystem's canonical form (e.g. "0E+10", "1.00"), which
// every port's parser already round-trips (rosetta string_bid corpus).
std::string canon_string(Bid128 v) {
    BID_UINT128 x{{v.lo, v.hi}};
    char buf[64];
    _IDEC_flags fl = 0;
    __bid128_to_string(buf, x, &fl);
    const char* s = buf;
    if (*s == '+') ++s;           // drop the leading '+'; keep '-'
    return std::string(s);
}

struct Band {
    InputClass cls;
    const char* name;
    const char* desc; // human expansion of the two-letter code (written into the file)
    bool signSplit;   // add/sub alignment band -> emit _ss/_os dataset pair
                      // (AddSubSignSplitWorkOrder) instead of one blended file
};

// The 12 binary bands the cross-port sweep headlines (BenchmarkMatrix §3.1–3.3):
// add/sub alignment SQ/NQ/OQ/FQ, mul product-width CP/WP/XP, div divisor-width
// CD/WD/XD plus value-driven ET/PT. add and sub share one operand distribution
// per band, so a single file (or _ss/_os file pair) per band serves both ops.
const Band kBands[] = {
    {InputClass::SQ, "SQ", "Same QExponent (delta=0; pack-direct fast path)", true},
    {InputClass::NQ, "NQ", "Near QExponent (1<=delta<=4, no rounding; pack-direct path; compact)", true},
    {InputClass::MQ, "MQ", "Middle QExponent (delta>4, no rounding; qAlignDelta>4 path; compact)", true},
    {InputClass::OQ, "OQ", "Overlapping QExponent (align + round; heaviest add/sub path)", true},
    {InputClass::FQ, "FQ", "Far QExponent (smaller operand fully swamped)", true},
    {InputClass::CP, "CP", "Compact Product (<=34 digits; no scaling)", false},
    {InputClass::WP, "WP", "Wide Product (35-38 digits; 128-bit recipmul)", false},
    {InputClass::XP, "XP", "eXtra-wide Product (>38 digits; 256-bit recipmul)", false},
    {InputClass::CD, "CD", "Compact Divide (divisor 1-4 digits; 128/64)", false},
    {InputClass::WD, "WD", "Wide Divide (divisor 5-19 digits; 256/64)", false},
    {InputClass::XD, "XD", "eXtra Divide (divisor 20-34 digits; 256/128 Moller-Granlund)", false},
    {InputClass::ET, "ET", "Exact/Terminating divide (x = y*q exact; residue exact + trailing-zero strip)", false},
    {InputClass::PT, "PT", "Power-of-Ten divisor (y = 10^k; exponent-only exact result)", false},
    {InputClass::FM, "MIX", "Financial add/sub mix (P-fin; currency quantum {0,-2,-4,-6}, 75% same qExp / 25% independent)", false},
};

// A magnitude profile (BenchmarkMatrix.md §2.1) and the bands feasible under it.
// P-gen = all 12 per-band. P-fin (≤19-digit, currency quantum {0,-2,-4,-6}) uses
// ONE realistic add/sub MIX file (SQ + NQ-pack + qAlignDelta>4, no OQ/FQ rounding
// at ≤19 digits) plus per-band mul CP/WP and div CD/WD/ET/PT (XP/XD need >19-digit
// operands). P-max (33–34-digit) keeps the wide-path bands: SQ/OQ/FQ, XP, XD.
struct ProfileSpec {
    Profile prof;
    const char* name;
    const char* bands;
};
const ProfileSpec kProfiles[] = {
    {Profile::P_gen, "P-gen", "SQ NQ MQ OQ FQ CP WP XP CD WD XD ET PT"},
    {Profile::P_fin, "P-fin", "MIX CP WP CD WD ET PT"},
    {Profile::P_max, "P-max", "SQ OQ FQ XP XD"},
};

const Band* find_band(const std::string& name) {
    for (const Band& b : kBands) {
        if (name == b.name) return &b;
    }
    return nullptr;
}

void ensure_dir(const std::string& path) {
    // mkdir -p for a single level under an existing parent (outdir/profile).
    if (mkdir(path.c_str(), 0755) != 0 && errno != EEXIST) {
        std::fprintf(stderr, "mkdir %s: %s\n", path.c_str(), std::strerror(errno));
    }
}

bool write_band_file(const std::string& dir, const ProfileSpec& ps,
                     const std::string& fileName, const char* bandName,
                     const std::string& desc, uint64_t seed,
                     const std::vector<BinaryPair>& pairs) {
    std::string path = dir + "/" + fileName + ".txt";
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) {
        std::fprintf(stderr, "open %s: %s\n", path.c_str(), std::strerror(errno));
        return false;
    }
    std::fprintf(f, "# swept corpus: band=%s profile=%s seed=0x%llx count=%zu\n",
                 fileName.c_str(), ps.name, (unsigned long long)seed, pairs.size());
    std::fprintf(f, "# %s = %s\n", bandName, desc.c_str());
    std::fprintf(f, "# format: two space-separated canonical decimal strings per "
                    "line (operand x, operand y)\n");
    for (const auto& p : pairs) {
        std::string sx = canon_string(p.first);
        std::string sy = canon_string(p.second);
        std::fprintf(f, "%s %s\n", sx.c_str(), sy.c_str());
    }
    std::fclose(f);
    std::fprintf(stderr, "  %s/%s.txt (%zu pairs)\n", ps.name, fileName.c_str(), pairs.size());
    return true;
}

bool dump_band(const std::string& dir, const ProfileSpec& ps, const Band& b,
               uint64_t seed) {
    // seed/N match generate_binary's defaults so P-gen equals the bench's
    // dataset(cls) operands exactly; the profile clamps operand widths.
    if (b.signSplit) {
        // Add/sub alignment band: emit the _ss/_os dataset pair
        // (AddSubSignSplitWorkOrder). Magnitudes are identical between the two
        // files (and to the retired unsplit stream); only the sign relation differs.
        std::vector<BinaryPair> ss =
            generate_binary_split(b.cls, SignSplit::Same, kDefaultN, seed, ps.prof);
        std::vector<BinaryPair> os =
            generate_binary_split(b.cls, SignSplit::Opposite, kDefaultN, seed, ps.prof);
        bool ok = write_band_file(dir, ps, std::string(b.name) + "_ss", b.name,
                                  std::string(b.desc) + "; same-sign pair (pure add path on add, subtract path on sub)",
                                  seed, ss);
        ok &= write_band_file(dir, ps, std::string(b.name) + "_os", b.name,
                              std::string(b.desc) + "; opposite-sign pair (subtract path on add, add path on sub)",
                              seed, os);
        return ok;
    }
    std::vector<BinaryPair> pairs = generate_binary(b.cls, kDefaultN, seed, ps.prof);
    return write_band_file(dir, ps, b.name, b.name, b.desc, seed, pairs);
}

// FMA is regime-based (3-operand self + lhs*rhs), not a magnitude profile, so it
// lives in its own FMA/ dir with the two feasible bands (BenchmarkMatrix §3.4):
// FN (near ⇒ Barrett) and FF (far ⇒ fits-128). Three canonical strings per line.
bool dump_fma(const std::string& dir, bool far, const char* band, const char* desc,
              uint64_t seed) {
    std::vector<FmaTriple> t = generate_fma(far, kDefaultN, seed);
    std::string path = dir + "/" + band + ".txt";
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) { std::fprintf(stderr, "open %s: %s\n", path.c_str(), std::strerror(errno)); return false; }
    std::fprintf(f, "# swept corpus: band=%s profile=FMA seed=0x%llx count=%zu\n",
                 band, (unsigned long long)seed, t.size());
    std::fprintf(f, "# %s = %s\n", band, desc);
    std::fprintf(f, "# format: three space-separated canonical decimal strings per "
                    "line (self lhs rhs) for self + lhs*rhs\n");
    for (const auto& x : t) {
        std::fprintf(f, "%s %s %s\n", canon_string(x.fself).c_str(),
                     canon_string(x.lhs).c_str(), canon_string(x.rhs).c_str());
    }
    std::fclose(f);
    std::fprintf(stderr, "  FMA/%s.txt (%zu triples)\n", band, t.size());
    return true;
}

} // namespace

int main(int argc, char** argv) {
    const std::string outdir = (argc > 1) ? argv[1] : "corpus";
    const uint64_t seed = 0x1234567; // generate_binary's default

    ensure_dir(outdir);
    int fails = 0;
    for (const ProfileSpec& ps : kProfiles) {
        const std::string pdir = outdir + "/" + ps.name;
        ensure_dir(pdir);
        std::fprintf(stderr, "dumping swept corpus -> %s\n", pdir.c_str());
        std::istringstream bs(ps.bands);
        std::string name;
        while (bs >> name) {
            const Band* b = find_band(name);
            if (!b) { std::fprintf(stderr, "  unknown band %s\n", name.c_str()); ++fails; continue; }
            if (!dump_band(pdir, ps, *b, seed)) ++fails;
        }
    }
    // FMA (regime-based, 3-operand) — its own FMA/ dir, not a magnitude profile.
    const std::string fdir = outdir + "/FMA";
    ensure_dir(fdir);
    std::fprintf(stderr, "dumping FMA corpus -> %s\n", fdir.c_str());
    if (!dump_fma(fdir, false, "FN", "FMA Near (self inside product span; genuinely-wide, 256-bit Barrett finalize)", seed)) ++fails;
    if (!dump_fma(fdir, true,  "FF", "FMA Far (self far above product MSD; product rounds off, fits-128 fast path)", seed)) ++fails;

    std::fprintf(stderr, "done (%d failures)\n", fails);
    return fails == 0 ? 0 : 1;
}
