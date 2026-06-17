// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_BENCH_CORRECTNESS_GATE_HPP
#define DECIMAL128C_BENCH_CORRECTNESS_GATE_HPP

// Pre-timing correctness gate: a fast-but-wrong kernel is meaningless, so before
// benchmarking we assert the two libraries agree on the SAME inputs. On
// canonical finite operands two conforming, correctly-rounded decimal128
// implementations must produce bit-identical BID. NaN results are compared
// payload-agnostically (Intel first-NaN-wins vs GDAS sNaN-prefers is a known,
// legitimate divergence — the rosetta harness normalizes it).

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "bridge.hpp"

namespace bench {

using LibbidBin = BID_UINT128 (*)(BID_UINT128, BID_UINT128, _IDEC_round, _IDEC_flags*);
using D128Bin   = D128 (*)(D128, D128, Context*);

inline bool bid_limbs_eq(BID_UINT128 a, U128 b) {
    return a.w[0] == (uint64_t)b.dw0 && a.w[1] == (uint64_t)b.dw1;
}

struct GateResult { long checked = 0; long mismatch = 0; };

inline GateResult gate_binary_class(const char* op, const char* cls,
                                    LibbidBin lf, D128Bin df,
                                    const std::vector<BinaryPair>& in) {
    GateResult g;
    _IDEC_flags lfl = 0;
    Flags dfl = flags_make();
    Context ctx = make_ctx(&dfl);
    int shown = 0;
    for (const auto& p : in) {
        BID_UINT128 lr = lf(to_libbid(p.first), to_libbid(p.second),
                            LIBBID_RND_NEAREST_EVEN, &lfl);
        D128 dr = df(to_d128(p.first), to_d128(p.second), &ctx);
        U128 drb = d128_toBID(dr);
        g.checked++;

        // NaN-payload-agnostic: both NaN => agree.
        D128 lr_d = bid128Decode((int64_t)lr.w[1], (int64_t)lr.w[0]);
        if (d128_isNAN(lr_d) && d128_isNAN(dr)) continue;

        if (!bid_limbs_eq(lr, drb)) {
            g.mismatch++;
            if (shown++ < 4) {
                std::printf("    [%s/%s] x=%016llx%016llx y=%016llx%016llx | "
                            "libbid=%016llx%016llx d128=%016llx%016llx\n",
                            op, cls,
                            (unsigned long long)p.first.hi,  (unsigned long long)p.first.lo,
                            (unsigned long long)p.second.hi, (unsigned long long)p.second.lo,
                            (unsigned long long)lr.w[1],     (unsigned long long)lr.w[0],
                            (unsigned long long)(uint64_t)drb.dw1,
                            (unsigned long long)(uint64_t)drb.dw0);
            }
        }
    }
    return g;
}

#ifdef DECIMAL128C_BENCH_SWIFT
// Swift arm: compute each op via the public wrapper (swift_d128_*), re-encode to
// BID, and compare to libbid bit-for-bit (NaN-payload-agnostic). Same contract
// as gate_binary_class, kept separate so the Op table stays two-field.
using SwiftBin = void (*)(const void*, const void*, void*, void*);

inline GateResult gate_swift_class(const char* op, const char* cls,
                                   LibbidBin lf, SwiftBin sf,
                                   const std::vector<BinaryPair>& in) {
    GateResult g;
    _IDEC_flags lfl = 0;
    void* sctx = swift_ctx_make();
    int shown = 0;
    for (const auto& p : in) {
        BID_UINT128 lr = lf(to_libbid(p.first), to_libbid(p.second),
                            LIBBID_RND_NEAREST_EVEN, &lfl);
        SwiftD128 sx = to_swift(p.first), sy = to_swift(p.second), sr;
        sf(&sx, &sy, sctx, &sr);
        uint64_t srlo, srhi;
        swift_d128_to_bid(&sr, &srlo, &srhi);
        g.checked++;

        D128 lr_d = bid128Decode((int64_t)lr.w[1], (int64_t)lr.w[0]);
        D128 sr_d = bid128Decode((int64_t)srhi, (int64_t)srlo);
        if (d128_isNAN(lr_d) && d128_isNAN(sr_d)) continue;

        if (lr.w[0] != srlo || lr.w[1] != srhi) {
            g.mismatch++;
            if (shown++ < 4) {
                std::printf("    [swift %s/%s] x=%016llx%016llx y=%016llx%016llx | "
                            "libbid=%016llx%016llx swift=%016llx%016llx\n",
                            op, cls,
                            (unsigned long long)p.first.hi,  (unsigned long long)p.first.lo,
                            (unsigned long long)p.second.hi, (unsigned long long)p.second.lo,
                            (unsigned long long)lr.w[1], (unsigned long long)lr.w[0],
                            (unsigned long long)srhi,    (unsigned long long)srlo);
            }
        }
    }
    swift_ctx_free(sctx);
    return g;
}

inline bool run_swift_gate(std::size_t per_class) {
    struct Op  { const char* name; LibbidBin lf; SwiftBin sf; };
    struct Cls { const char* name; InputClass c; };
    const Op ops[] = {
        {"add", &__bid128_add, &swift_d128_add},
        {"mul", &__bid128_mul, &swift_d128_mul},
        {"div", &__bid128_div, &swift_d128_div},
    };
    const Cls classes[] = {
        {"N",  InputClass::N},  {"SE", InputClass::SE}, {"NE", InputClass::NE},
        {"FE", InputClass::FE}, {"CX", InputClass::CX}, {"DQ", InputClass::DQ},
        {"DL", InputClass::DL}, {"SV", InputClass::SV},
    };
    std::printf("== swift gate: wrapper vs libbid, bit-identical BID "
                "(%zu/class) ==\n", per_class);
    long total = 0, totalMis = 0;
    for (const auto& op : ops) {
        long opChk = 0, opMis = 0;
        for (const auto& cl : classes) {
            auto in = generate_binary(cl.c, per_class);
            GateResult g = gate_swift_class(op.name, cl.name, op.lf, op.sf, in);
            opChk += g.checked; opMis += g.mismatch;
        }
        std::printf("  %-3s: %7ld checked, %6ld mismatch%s\n",
                    op.name, opChk, opMis, opMis ? "   <-- FAIL" : "   ok");
        total += opChk; totalMis += opMis;
    }
    std::printf("== swift gate %s: %ld checked, %ld mismatch ==\n",
                totalMis ? "FAILED" : "PASSED", total, totalMis);
    return totalMis == 0;
}
#endif // DECIMAL128C_BENCH_SWIFT

// Returns true iff every checked op/class agrees. Extend `ops` as the pairing
// table fills in (unary/ternary/compare need their own gate shapes).
inline bool run_correctness_gate(std::size_t per_class = 5000) {
    struct Op  { const char* name; LibbidBin lf; D128Bin df; };
    struct Cls { const char* name; InputClass c; };

    const Op ops[] = {
        {"add", &__bid128_add, &d128_add_ctx},
        {"mul", &__bid128_mul, &d128_multiply_ctx},
        {"div", &__bid128_div, &d128_divide_ctx},
    };
    const Cls classes[] = {
        {"N",  InputClass::N},  {"SE", InputClass::SE}, {"NE", InputClass::NE},
        {"FE", InputClass::FE}, {"CX", InputClass::CX}, {"DQ", InputClass::DQ},
        {"DL", InputClass::DL}, {"SV", InputClass::SV},
    };

    std::printf("== correctness gate: bit-identical BID, NaN-payload-agnostic "
                "(%zu/class) ==\n", per_class);
    long total = 0, totalMis = 0;
    for (const auto& op : ops) {
        long opChk = 0, opMis = 0;
        for (const auto& cl : classes) {
            auto in = generate_binary(cl.c, per_class);
            GateResult g = gate_binary_class(op.name, cl.name, op.lf, op.df, in);
            opChk += g.checked;
            opMis += g.mismatch;
        }
        std::printf("  %-3s: %7ld checked, %6ld mismatch%s\n",
                    op.name, opChk, opMis, opMis ? "   <-- FAIL" : "   ok");
        total += opChk;
        totalMis += opMis;
    }
    std::printf("== gate %s: %ld checked, %ld mismatch ==\n",
                totalMis ? "FAILED" : "PASSED", total, totalMis);
    bool ok = totalMis == 0;
#ifdef DECIMAL128C_BENCH_SWIFT
    ok = run_swift_gate(per_class) && ok;
#endif
    return ok;
}

} // namespace bench

#endif
