// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_BENCH_BRIDGE_HPP
#define DECIMAL128C_BENCH_BRIDGE_HPP

// The fair-comparison bridge: one canonical BID input set, fanned out ONCE
// (outside the timed loop) into each library's native form. libbid is native
// BID; decimal128-c decodes BID -> its internal UBD via bid128Decode (the
// kernel-only framing keeps this conversion out of the timed region).

#include <vector>

#include "bid_inputs.hpp"
#include "libbid_shim.h"

// decimal128-c is C; include its headers with C linkage. Requires C++20 for the
// designated initializers in the inline headers. If any header fails to compile
// as C++, the fallback is a thin C shim TU exposing non-inline wrappers (see
// README) — at the cost of a cross-TU call in the timed loop.
extern "C" {
#include "D128.h"
#include "D128SerdeBid.h"
#include "Context.h"
#include "Flags.h"
#include "Round.h"
#include "D128ArithAddSub.h"
#include "D128ArithMul.h"
#include "D128ArithDiv.h"
}

namespace bench {

inline BID_UINT128 to_libbid(Bid128 v) { return BID_UINT128{{v.lo, v.hi}}; }

inline D128 to_d128(Bid128 v) {
    // bid128Decode(bidHi, bidLo) -> D128. Dwords cross as signed int64 (D29).
    return bid128Decode((int64_t)v.hi, (int64_t)v.lo);
}

// Parallel native arrays for a binary op, built once from canonical inputs.
struct BinaryDataset {
    std::vector<BID_UINT128> lx, ly; // libbid operands
    std::vector<D128> dx, dy;        // decimal128-c operands
    std::size_t size() const { return lx.size(); }
};

inline BinaryDataset make_binary_dataset(const std::vector<BinaryPair>& in) {
    BinaryDataset d;
    d.lx.reserve(in.size()); d.ly.reserve(in.size());
    d.dx.reserve(in.size()); d.dy.reserve(in.size());
    for (const auto& p : in) {
        d.lx.push_back(to_libbid(p.first));  d.ly.push_back(to_libbid(p.second));
        d.dx.push_back(to_d128(p.first));    d.dy.push_back(to_d128(p.second));
    }
    return d;
}

// A decimal128-c context over a caller-owned flag sink (libbid always computes
// flags, so the fair d128 pairing is the flag-accumulating `_ctx` form).
inline Context make_ctx(Flags* sink) {
    Context c;
    c.round = ROUND_TIES_TO_EVEN;
    c.flags = sink;
    return c;
}

} // namespace bench

#endif
