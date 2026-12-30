/**
 * 37-5 (S325): which lip brings every fingering into its register by itself?
 *
 * Usage: 2026-12-30_S325_ansatz.exe <part> <clarinet|tenor> [sets]
 *   search   random sets of the reed under the lip; per fingering the share that speaks in its register, and what the sets
 *            that speak have in common
 *   holes    clarinet, second register: the same with a changed register hole
 * Build: 2026-12-30_S325_zeitschritt_bau.bat 2026-12-30_S325_ansatz.cpp <target.exe>
 */
#include "2026-12-30_S325_ansatz.hpp"

#include <cstdio>
#include <bit>

using namespace bench;

namespace
{

void search(bool tenor, int n, double registerRadius = 1.0)
{
    const Air air = airAt(26.85);
    std::vector<Prepared> all = prepare(tenor, air, registerRadius);
    if (registerRadius != 1.0) std::erase_if(all, [](const Prepared& p) { return p.c.resonance != 2; });
    const std::vector<Set> sets = draw(tenor, n);
    // the pressure relative to the closing pressure of the set: from just above the threshold to loud
    const std::vector<double> gamma = {0.4, 0.55, 0.7, 0.85};
    std::vector<std::vector<std::array<int, 2>>> ok(all.size(), std::vector<std::array<int, 2>>(sets.size(), {0, 0}));
    parallel(all.size() * sets.size(), [&](std::size_t j) {
        const std::size_t i = j / sets.size(), k = j % sets.size();
        const Reed r = reedOf(all[i].c.reed, sets[k]);
        for (std::size_t g = 0; g < gamma.size(); ++g)
        {
            const double p = gamma[g] * r.closingPressure();
            ok[i][k][0] += speaks(all[i], r, p, Onset::Tongue, 0.002, air) ? 1 << g : 0;
            ok[i][k][1] += speaks(all[i], r, p, Onset::Breath, 0.05, air) ? 1 << g : 0;
        }
    });
    std::printf("%s, %d sets, register hole x %.2f: share of the sets that speak at P/p_M = 0.40 0.55 0.70 0.85\n", tenor ? "tenor" : "clarinet", n, registerRadius);
    std::printf("  %-5s reg   tongue                   breath 50 ms             all four, both | medians of the sets with three or more of four by tongue:", "key");
    for (const char* q : kNames) std::printf(" %s", q);
    std::printf("\n");
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        std::printf("  %-5s %d  ", noteName(all[i].c.key).c_str(), all[i].c.resonance);
        for (int s = 0; s < 2; ++s)
        {
            for (std::size_t g = 0; g < gamma.size(); ++g)
            {
                int c = 0;
                for (const auto& o : ok[i]) c += (o[static_cast<std::size_t>(s)] >> g) & 1;
                std::printf(" %4.0f%%", 100.0 * c / n);
            }
            std::printf("  ");
        }
        int every = 0;
        std::vector<double> v[kQuantities];
        for (std::size_t k = 0; k < sets.size(); ++k)
        {
            every += ok[i][k][0] == 15 && ok[i][k][1] == 15;
            if (std::popcount(static_cast<unsigned>(ok[i][k][0])) >= 3)
                for (int q = 0; q < kQuantities; ++q) v[q].push_back(sets[k].v[q]);
        }
        std::printf("  %4.0f%%  | %3zu ", 100.0 * every / n, v[0].size());
        for (auto& x : v)
        {
            std::sort(x.begin(), x.end());
            if (x.empty()) std::printf("     -");
            else std::printf(" %7.2f", x[x.size() / 2]);
        }
        std::printf("\n");
    }
    // one set for all keys of a register?
    for (const int reg : {1, 2})
    {
        std::vector<std::pair<int, std::size_t>> rank;
        int keys = 0;
        for (const Prepared& p : all) keys += p.c.resonance == reg;
        for (std::size_t k = 0; k < sets.size(); ++k)
        {
            int c = 0;
            for (std::size_t i = 0; i < all.size(); ++i)
                if (all[i].c.resonance == reg) c += std::popcount(static_cast<unsigned>(ok[i][k][0]));
            rank.push_back({c, k});
        }
        std::sort(rank.rbegin(), rank.rend());
        std::printf("register %d, best single sets (of %d tongue cases):\n", reg, 4 * keys);
        for (std::size_t k = 0; k < 5; ++k)
        {
            std::printf("  %3d ", rank[k].first);
            for (const double x : sets[rank[k].second].v) std::printf(" %8.3f", x);
            std::printf("\n");
        }
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "", which = argc > 2 ? argv[2] : "clarinet";
    const int n = argc > 3 ? std::atoi(argv[3]) : 200;
    if (part == "search") search(which == "tenor", n);
    else if (part == "holes")
        for (const double x : {0.6, 0.8, 1.25, 1.6}) search(false, n, x);
    else
    {
        std::printf("part missing: search | holes\n");
        return 2;
    }
    return 0;
}
