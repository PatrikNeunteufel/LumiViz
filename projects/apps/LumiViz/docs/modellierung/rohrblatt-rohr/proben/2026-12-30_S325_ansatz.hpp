/**
 * 37-5 (S325): random sets of the reed under the lip, and whether a fingering speaks in its register with them.
 */
#pragma once

#include "2026-12-30_S325_zeitschritt.hpp"

#include <array>
#include <random>

namespace bench
{

inline constexpr int kQuantities = 6;
inline const char* const kNames[kQuantities] = {"closing kPa", "opening mm", "resonance Hz", "damping q", "width mm", "lay"};
struct Set
{
    double v[kQuantities];
};

/// p_M (without the lay), H, f_r, q_r, w, stiffness of the lay relative to the source.
inline Reed reedOf(const Reed& base, const Set& s)
{
    Reed r = base;
    r.gap = s.v[1] * 1e-3;
    r.stiffness = s.v[0] * 1e3 / r.gap;
    const double w = 2.0 * kPi * s.v[2];
    r.mass = r.stiffness / (w * w);
    r.resistance = s.v[3] * std::sqrt(r.stiffness * r.mass);
    r.width = s.v[4] * 1e-3;
    r.contact = base.contact * s.v[5];
    r.contactGap = std::min(base.contactGap, 0.6 * r.gap);
    return r;
}

inline std::vector<Set> draw(bool tenor, int n)
{
    const double lo[kQuantities] = {tenor ? 2.5 : 4.0, tenor ? 0.3 : 0.25, 500.0, 0.05, 9.0, 0.2};
    const double hi[kQuantities] = {tenor ? 9.0 : 14.0, tenor ? 1.0 : 0.8, 4000.0, 1.5, 15.0, 3.0};
    std::mt19937_64 g(325);
    std::vector<Set> s(static_cast<std::size_t>(n));
    for (Set& x : s)
        for (int i = 0; i < kQuantities; ++i)
            x.v[i] = lo[i] * std::pow(hi[i] / lo[i], static_cast<double>(g() >> 11) / 9007199254740992.0);
    return s;
}

struct Prepared
{
    Case c;
    TubeFilters f;
    double target = 0.0;
};

inline std::vector<Prepared> prepare(bool tenor, const Air& air, double registerRadius = 1.0)
{
    std::vector<Prepared> all;
    for (const Case& c : cases(air))
        if (c.tenor == tenor) all.push_back({c, {}, 0.0});
    if (registerRadius != 1.0)
        for (Prepared& p : all)
            if (p.c.resonance == 2)
            {
                // the open hole nearest to the reed is the register hole
                auto best = p.c.bore.holes.end();
                for (auto h = p.c.bore.holes.begin(); h != p.c.bore.holes.end(); ++h)
                    if (h->open && (best == p.c.bore.holes.end() || h->positionM < best->positionM)) best = h;
                if (best != p.c.bore.holes.end()) best->radiusM *= registerRadius;
            }
    parallel(all.size(), [&](std::size_t i) {
        Prepared& p = all[i];
        p.f = tubeFilters(p.c.bore, 48000, air, 2048, 0, kN / 2, referenceOf(tenor, p.c.bore, air));
        p.target = modesFromMagnitude([&](double hz) { return std::abs(loaded(inputImpedance(p.c.bore, hz, air), p.c, hz, air)); }, 60, 2500, 2.0,
                                      4)[static_cast<std::size_t>(p.c.resonance - 1)].hz;
    });
    return all;
}

/// Speaks in the register of the fingering: periodic, loud enough, within 150 cents of its peak.
template <class Tube>
bool speaks(const Prepared& p, const Reed& r, double pressure, Onset onset, double riseS, const Air& air, const Tube& tube)
{
    Play q;
    q.pressure = pressure;
    q.onset = onset;
    q.riseS = riseS;
    q.volumeM3 = p.c.volume;
    q.seconds = 0.5;
    const Verdict v = judge(simulate(tube, r, q, 48000, air), r, 48000, 60.0, 0.1, 0.98);
    return v.peak > 0.05 * pressure && v.periodicity > 0.97 && v.hz > 0.0 && std::abs(cents(v.hz, p.target)) < 150.0;
}

inline bool speaks(const Prepared& p, const Reed& r, double pressure, Onset onset, double riseS, const Air& air)
{
    return speaks(p, r, pressure, onset, riseS, air, ReflectionTube(p.f));
}

}  // namespace bench
