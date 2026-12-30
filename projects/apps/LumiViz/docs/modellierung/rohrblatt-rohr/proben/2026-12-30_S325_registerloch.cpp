/**
 * 37-5 (S325): the register hole with the loss of its jet.
 *
 * Usage: 2026-12-30_S325_registerloch.exe <part>
 *   split        the split bore without the loss against the reflection of the whole bore (clarinet, tenor)
 *   experiment   Szwarcberg et al. 2024: a tube with a hole of 1.0 to 5.0 mm opened in the running first register
 *   time         share of real time per fingering, whole reflection against the split bore (one thread)
 *   clarinet     second register of the clarinet over random lips, with and without the loss
 *   tenor        the same for the tenor
 * Build: 2026-12-30_S325_zeitschritt_bau.bat 2026-12-30_S325_registerloch.cpp <target.exe>
 */
#include "2026-12-30_S325_ansatz.hpp"
#include "2026-12-30_S325_registerloch.hpp"

#include <chrono>
#include <cstdio>

using namespace bench;

namespace
{

Reference below(bool tenor, const Bore& bore, std::size_t hole, const Air& air)
{
    if (!tenor) return {};
    // the cone goes on: at the hole its missing tip is longer by the way there
    const double x = bore.holes[hole].positionM;
    return {kTenorFactor, (kTenorLength + x) * waveImpedance(part(bore, x, 1e9), air) / air.speedOfSound};
}

void split()
{
    const Air air = airAt(26.85);
    std::vector<Case> all;
    for (const Case& c : cases(air))
        if (c.resonance == 2) all.push_back(c);
    std::vector<std::string> rows(all.size());
    parallel(all.size(), [&](std::size_t i) {
        const Case& c = all[i];
        const std::size_t hole = registerHole(c.bore);
        const TubeFilters whole = tubeFilters(c.bore, 48000, air, 4096, 0, kN, referenceOf(c.tenor, c.bore, air));
        const HoleFilters f = holeFilters(c.bore, hole, 48000, air, 2048, 512, below(c.tenor, c.bore, hole, air));
        const double f2 = modesFromMagnitude([&](double hz) { return std::abs(loaded(inputImpedance(c.bore, hz, air), c, hz, air)); }, 60, 2500, 2.0, 3)[1].hz;
        // guided into the second register where it holds, otherwise whatever comes
        Play p;
        p.pressure = 0.45 * c.reed.closingPressure();
        p.volumeM3 = c.volume;
        p.onset = Onset::Guided;
        p.guideHz = f2;
        p.riseS = 0.02;
        const Verdict a = judge(simulate(ReflectionTube(whole), c.reed, p, 48000, air), c.reed, 48000);
        const Verdict b = judge(simulate(HoleTube(f, 48000, air, 0.0), c.reed, p, 48000, air), c.reed, 48000);
        char text[200];
        std::snprintf(text, sizeof text, "  %s %-4s whole %.2f Hz %.0f Pa, split %.2f Hz %.0f Pa: %+.2f cents %+.2f dB", c.tenor ? "tenor   " : "clarinet", noteName(c.key).c_str(), a.hz,
                      a.peak, b.hz, b.peak, a.hz > 0 && b.hz > 0 ? cents(b.hz, a.hz) : 0.0, 20.0 * std::log10(std::max(1.0, b.peak) / std::max(1.0, a.peak)));
        rows[i] = text;
    });
    for (const std::string& s : rows) std::printf("%s\n", s.c_str());
}

void experiment()
{
    const Air air = airAt(20.0);
    struct Tube
    {
        const char* name;
        double l1, d1, l2, d2, l3, l4, la, da;
        const char* played;
    };
    // Table 1, upstream holes [mm]; the second, closed hole of the table is left out (no volume to speak of)
    const Tube tubes[] = {{"U1.0", 66.7, 12.8, 55.9, 11.2, 100, 296, 10.0, 0.76, "0 %"},
                          {"U1.5", 64.8, 12.8, 47.5, 11.4, 72.1, 334, 16.2, 1.5, "86 %"},
                          {"U2.4", 66.7, 12.4, 62.6, 11.0, 94.8, 294, 16.0, 2.4, "100 %"},
                          {"U3.0", 67.4, 12.2, 63.3, 11.0, 83.6, 304, 16.9, 3.0, "100 %"},
                          {"U5.0", 68.4, 11.8, 63.1, 10.4, 36.7, 350, 16.3, 4.6, "100 %"}};
    std::printf("hole opened at 0.5 s in the running first register; 400 reeds, gamma 0.05-2.2, zeta 0.05-0.4, 1000-2500 Hz, q 0.2-1\n");
    for (const Tube& t : tubes)
    {
        Bore b;
        b.sections = {{t.l1 * 1e-3, t.d1 * 5e-4, t.d1 * 5e-4}, {(t.l2 + t.l3 + t.l4) * 1e-3, t.d2 * 5e-4, t.d2 * 5e-4}};
        b.end = Termination::Unflanged;
        ToneHole h;
        h.positionM = (t.l1 + t.l2) * 1e-3;
        h.radiusM = t.da * 5e-4;
        h.chimneyM = t.la * 1e-3;
        h.open = true;
        b.holes = {h};
        const HoleFilters f = holeFilters(b, 0, 48000, air, 2048, 512);
        const auto peaksOf = [&](bool open) {
            Bore x = b;
            x.holes[0].open = open;
            return modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(x, hz, air)); }, 60, 2000, 2.0, 4);
        };
        const auto closed = peaksOf(false), opened = peaksOf(true);
        constexpr int n = 400;
        std::vector<std::array<char, 4>> r(n, {'.', '.', '.', '.'});
        HoleFilters fixed = f;  // the resistance of a jet of 10 m/s, whatever the flow is
        fixed.resistance += 0.5 * air.density * 10.0 / f.area;
        std::vector<double> fast(n);
        std::mt19937_64 g(37);
        std::vector<std::array<double, 4>> draw(n);
        for (auto& x : draw)
            for (double& v : x) v = static_cast<double>(g() >> 11) / 9007199254740992.0;
        parallel(n, [&](std::size_t i) {
            const double pM = 4000.0, gamma = 0.05 + 2.15 * draw[i][0], zeta = 0.05 + 0.35 * draw[i][1], w = 2.0 * kPi * (1000.0 + 1500.0 * draw[i][2]);
            Reed reed;
            reed.gap = 0.5e-3;
            reed.stiffness = pM / reed.gap;
            reed.mass = reed.stiffness / (w * w);
            reed.resistance = (0.2 + 0.8 * draw[i][3]) * reed.stiffness / w;
            reed.contact = 0.0;
            reed.contactGap = 0.0;
            reed.area = 5.5e-3 / air.speedOfSound * pM / (f.z1 * reed.gap);
            reed.width = zeta * pM / (reed.gap * f.z1) / std::sqrt(2.0 * pM / air.density);
            Play p;
            p.pressure = gamma * pM;
            p.onset = Onset::Guided;
            p.guideHz = closed[0].hz;
            p.riseS = 0.02;
            const auto letter = [&](const Verdict& v, const std::vector<ImpedanceMode>& m) {
                if (v.peak < 0.05 * p.pressure) return '.';
                if (v.periodicity < 0.97 || v.hz <= 0.0) return '~';
                std::size_t k = 0;
                for (std::size_t j = 1; j < m.size(); ++j)
                    if (std::abs(cents(v.hz, m[j].hz)) < std::abs(cents(v.hz, m[k].hz))) k = j;
                return static_cast<char>('1' + k);
            };
            p.seconds = 0.5;
            r[i][0] = letter(judge(simulate(HoleTube(f, 48000, air, 0.5, 1u << 30), reed, p, 48000, air), reed, 48000, 60.0, 0.12, 0.98), closed);
            if (r[i][0] != '1') return;
            p.seconds = 1.3;
            for (int s = 0; s < 3; ++s)
                r[i][static_cast<std::size_t>(s + 1)] =
                    letter(judge(simulate(HoleTube(s == 2 ? fixed : f, 48000, air, s == 1 ? 0.5 : 0.0, 24000), reed, p, 48000, air), reed, 48000, 60.0, 0.12, 0.98), opened);
        });
        std::printf("  %s: peaks open %.0f %.0f Hz;", t.name, opened[0].hz, opened[1].hz);
        for (int s = 1; s < 4; ++s)
        {
            int c[4] = {0, 0, 0, 0};
            for (const auto& x : r)
                if (x[0] == '1' && x[static_cast<std::size_t>(s)] != '.')
                    ++c[x[static_cast<std::size_t>(s)] == '1' ? 0 : x[static_cast<std::size_t>(s)] == '2' ? 1 : x[static_cast<std::size_t>(s)] == '~' ? 3 : 2];
            const int sum = std::max(1, c[0] + c[1] + c[2] + c[3]);
            std::printf("  %s: first %d, second %d (%.0f %%), higher %d, not periodic %d;", s == 1 ? "linear" : s == 2 ? "with loss" : "fixed 10 m/s", c[0], c[1], 100.0 * c[1] / sum, c[2], c[3]);
        }
        std::printf("  players %s\n", t.played);
    }
}

void time()
{
    const Air air = airAt(26.85);
    const wood::Woodwind w = wood::clarinet();
    const Bore b = wood::fingeredBore(w, w.fingerings.back());
    const TubeFilters whole = tubeFilters(b, 48000, air, 2048, 1024, kN / 2);
    HoleFilters f = holeFilters(b, registerHole(b), 48000, air, 2048, 512);
    Play p;
    p.pressure = 4500.0;
    p.seconds = 4.0;
    for (int repeat = 0; repeat < 3; ++repeat)
    {
        const auto t0 = std::chrono::steady_clock::now();
        (void)simulate(ReflectionTube(whole), clarinetReed(), p, 48000, air);
        const auto t1 = std::chrono::steady_clock::now();
        (void)simulate(HoleTube(f, 48000, air), clarinetReed(), p, 48000, air);
        const auto t2 = std::chrono::steady_clock::now();
        std::printf("  whole with radiation %.2f %%, split without radiation %.2f %%\n", 100.0 * std::chrono::duration<double>(t1 - t0).count() / p.seconds,
                    100.0 * std::chrono::duration<double>(t2 - t1).count() / p.seconds);
    }
}

void instrument(bool tenor, int n)
{
    const Air air = airAt(26.85);
    std::vector<Prepared> all = prepare(tenor, air);
    std::erase_if(all, [](const Prepared& p) { return p.c.resonance != 2; });
    std::vector<HoleFilters> f(all.size());
    parallel(all.size(), [&](std::size_t i) {
        const std::size_t hole = registerHole(all[i].c.bore);
        f[i] = holeFilters(all[i].c.bore, hole, 48000, air, 2048, 512, below(tenor, all[i].c.bore, hole, air));
    });
    const std::vector<Set> sets = draw(tenor, n);
    const std::vector<double> gamma = {0.4, 0.55, 0.7, 0.85};
    // [fingering][set][way]: bits over gamma
    std::vector<std::vector<std::array<int, 3>>> ok(all.size(), std::vector<std::array<int, 3>>(sets.size(), {0, 0, 0}));
    parallel(all.size() * sets.size(), [&](std::size_t j) {
        const std::size_t i = j / sets.size(), k = j % sets.size();
        const Reed r = reedOf(all[i].c.reed, sets[k]);
        for (std::size_t g = 0; g < gamma.size(); ++g)
            for (std::size_t way = 0; way < 3; ++way)
                ok[i][k][way] += speaks(all[i], r, gamma[g] * r.closingPressure(), way == 2 ? Onset::Breath : Onset::Tongue, way == 2 ? 0.05 : 0.002, air,
                                        HoleTube(f[i], 48000, air, way == 0 ? 0.0 : 0.5))
                                     ? 1 << g
                                     : 0;
    });
    std::printf("%s, second register, %d random lips: share that speaks at P/p_M = 0.40 0.55 0.70 0.85\n", tenor ? "tenor" : "clarinet", n);
    std::printf("  key    linear, tongue           with loss, tongue        with loss, breath 50 ms  | sets with all eight, medians:");
    for (const char* q : kNames) std::printf(" %s", q);
    std::printf("\n");
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        std::printf("  %-5s", noteName(all[i].c.key).c_str());
        for (std::size_t way = 0; way < 3; ++way)
        {
            for (std::size_t g = 0; g < gamma.size(); ++g)
            {
                int c = 0;
                for (const auto& o : ok[i]) c += (o[way] >> g) & 1;
                std::printf(" %4.0f%%", 100.0 * c / n);
            }
            std::printf("  ");
        }
        std::vector<double> v[kQuantities];
        for (std::size_t k = 0; k < sets.size(); ++k)
            if (ok[i][k][1] == 15 && ok[i][k][2] == 15)
                for (int q = 0; q < kQuantities; ++q) v[q].push_back(sets[k].v[q]);
        std::printf(" | %3zu", v[0].size());
        for (auto& x : v)
        {
            std::sort(x.begin(), x.end());
            if (x.empty()) std::printf("       -");
            else std::printf(" %7.2f", x[x.size() / 2]);
        }
        std::printf("\n");
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    const int n = argc > 2 ? std::atoi(argv[2]) : 150;
    if (part == "split") split();
    else if (part == "experiment") experiment();
    else if (part == "time") time();
    else if (part == "clarinet" || part == "tenor") instrument(part == "tenor", n);
    else
    {
        std::printf("part missing: split | experiment | time | clarinet | tenor\n");
        return 2;
    }
    return 0;
}
