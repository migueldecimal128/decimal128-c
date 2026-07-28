// SPDX-License-Identifier: MIT
//
// Losslessness proof for the swept corpus (cross-port sweep, step 1 gate).
//
// For every operand of every band: generate the canonical BID (same generators
// the dump tool uses), render it to a decimal string via libbid's
// __bid128_to_string, then parse that string back with the REAL C engine parser
// (d128_parse) and re-encode to BID. The round trip must reproduce the original
// BID bit-for-bit. This certifies that the string form the dump emits is exact
// AND that a conformant port parser recovers the identical value — the guarantee
// the whole "ship strings, every port parses them" architecture rests on.
//
// Exit 0 = all bands round-trip exactly; nonzero = mismatch count.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "bid_inputs.hpp"
#include "libbid_shim.h"

extern "C" {
#include "D128Parse.h"
#include "D128SerdeBid.h"
#include "U128.h"
}

using namespace bench;

namespace {

std::string canon_string(Bid128 v) {
    BID_UINT128 x{{v.lo, v.hi}};
    char buf[64];
    _IDEC_flags fl = 0;
    __bid128_to_string(buf, x, &fl);
    const char* s = buf;
    if (*s == '+') ++s;
    return std::string(s);
}

struct Band { InputClass cls; const char* name; };
const Band kBands[] = {
    {InputClass::SQ, "SQ"}, {InputClass::NQ, "NQ"}, {InputClass::MQ, "MQ"}, {InputClass::OQ, "OQ"},
    {InputClass::FQ, "FQ"}, {InputClass::CP, "CP"}, {InputClass::WP, "WP"},
    {InputClass::XP, "XP"}, {InputClass::CD, "CD"}, {InputClass::WD, "WD"},
    {InputClass::XD, "XD"}, {InputClass::ET, "ET"}, {InputClass::PT, "PT"},
    {InputClass::FM, "MIX"},
};

// One operand: string -> d128_parse -> BID; compare to the original.
bool roundtrip_ok(Bid128 orig, const char* where) {
    std::string s = canon_string(orig);
    D128 d;
    if (!d128_parse(s.c_str(), &d)) {
        std::fprintf(stderr, "  PARSE FAILED [%s] \"%s\"\n", where, s.c_str());
        return false;
    }
    U128 bid = d128_to_bid128(d);
    if ((uint64_t)bid.dw0 != orig.lo || (uint64_t)bid.dw1 != orig.hi) {
        std::fprintf(stderr,
            "  MISMATCH [%s] \"%s\": orig hi=%016llx lo=%016llx  got hi=%016llx lo=%016llx\n",
            where, s.c_str(),
            (unsigned long long)orig.hi, (unsigned long long)orig.lo,
            (unsigned long long)(uint64_t)bid.dw1, (unsigned long long)(uint64_t)bid.dw0);
        return false;
    }
    return true;
}

const Band* find_band(const std::string& name) {
    for (const Band& b : kBands) if (name == b.name) return &b;
    return nullptr;
}

struct ProfileSpec { Profile prof; const char* name; const char* bands; };
const ProfileSpec kProfiles[] = {
    {Profile::P_gen, "P-gen", "SQ NQ MQ OQ FQ CP WP XP CD WD XD ET PT"},
    {Profile::P_fin, "P-fin", "MIX CP WP CD WD ET PT"},
    {Profile::P_max, "P-max", "SQ OQ FQ XP XD"},
};

} // namespace

int main() {
    long long checked = 0, bad = 0;
    for (const ProfileSpec& ps : kProfiles) {
        std::fprintf(stderr, "profile %s:\n", ps.name);
        std::istringstream bs(ps.bands);
        std::string name;
        while (bs >> name) {
            const Band* b = find_band(name);
            if (!b) { std::fprintf(stderr, "  unknown band %s\n", name.c_str()); ++bad; continue; }
            // Add/sub alignment bands ship as sign-split _ss/_os dataset pairs
            // (AddSubSignSplitWorkOrder) — verify exactly what dump_corpus emits.
            const bool signSplit =
                (b->cls == InputClass::SQ || b->cls == InputClass::NQ ||
                 b->cls == InputClass::MQ || b->cls == InputClass::OQ ||
                 b->cls == InputClass::FQ);
            struct Variant { const char* suffix; std::vector<BinaryPair> pairs; };
            std::vector<Variant> variants;
            if (signSplit) {
                variants.push_back({"_ss", generate_binary_split(b->cls, SignSplit::Same,
                                            bench::kDefaultN, 0x1234567, ps.prof)});
                variants.push_back({"_os", generate_binary_split(b->cls, SignSplit::Opposite,
                                            bench::kDefaultN, 0x1234567, ps.prof)});
            } else {
                variants.push_back({"", generate_binary(b->cls, bench::kDefaultN, 0x1234567, ps.prof)});
            }
            for (const Variant& v : variants) {
                long long band_bad = 0;
                for (const auto& p : v.pairs) {
                    if (!roundtrip_ok(p.first,  b->name))  ++band_bad;
                    if (!roundtrip_ok(p.second, b->name))  ++band_bad;
                    checked += 2;
                }
                std::fprintf(stderr, "  %s/%s%s: %zu pairs, %lld mismatches\n",
                             ps.name, b->name, v.suffix, v.pairs.size(), band_bad);
                bad += band_bad;
            }
        }
    }
    // FMA (regime-based, 3-operand self+lhs*rhs) — verify each operand round-trips.
    std::fprintf(stderr, "FMA:\n");
    for (int far = 0; far <= 1; ++far) {
        const char* band = far ? "FF" : "FN";
        std::vector<FmaTriple> t = generate_fma(far != 0, bench::kDefaultN, 0x1234567);
        long long band_bad = 0;
        for (const auto& x : t) {
            if (!roundtrip_ok(x.fself, band)) ++band_bad;
            if (!roundtrip_ok(x.lhs,   band)) ++band_bad;
            if (!roundtrip_ok(x.rhs,   band)) ++band_bad;
            checked += 3;
        }
        std::fprintf(stderr, "  FMA/%s: %zu triples, %lld mismatches\n", band, t.size(), band_bad);
        bad += band_bad;
    }

    std::fprintf(stderr, "checked %lld operands, %lld mismatches\n", checked, bad);
    return bad == 0 ? 0 : 1;
}
