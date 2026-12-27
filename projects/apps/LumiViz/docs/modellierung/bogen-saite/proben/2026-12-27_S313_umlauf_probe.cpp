// S313 (36-4): the round-trip filter of the plucked string, designed for strings of the violin family.
// Usage: 2026-12-27_S313_umlauf_probe.exe <string> <frets>    e.g. cello_D 24
// Prints the errors at the frets and between them (threshold UL2 a: 3 cents, decay factor -30.1 ... +26.2 %) and the time.
#include "InstrumentMeasure/RoundTripDesign.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <string>

namespace rt = lumi::core_models::roundtrip;
namespace mu = lumi::measure::roundtrip;

namespace
{

struct Row
{
    const char* name;
    double length;       // m
    double fundamental;  // Hz
    double tension;      // N
    double b;            // inharmonicity of the open string, 1e-6
    double etaF, etaB, etaA;
};

// Cello: Mansour 2016 Tab. 2.1. Violin: tension and B Pickering 1985. Double bass: tension Thomastik Spirocore, B from
// the plucked Iowa notes. Losses outside the cello are carried over from it (probe values, not decided).
constexpr Row kRows[] = {
    {"cello_C", 0.69, 65.4, 131.5, 97.8, 12e-5, 4.7e-2, 0.07},   {"cello_G", 0.69, 98.0, 135.5, 28.7, 20e-5, 13e-2, 0.04},
    {"cello_D", 0.69, 146.8, 135.9, 37.9, 23e-5, 12.5e-2, 0.11}, {"cello_A", 0.69, 220.0, 171.0, 39.5, 22e-5, 11.4e-2, 0.12},
    {"violin_G", 0.329, 196.0, 44.57, 79, 20e-5, 5e-2, 0.12},    {"violin_E", 0.329, 659.3, 72.56, 69, 22e-5, 5e-2, 0.12},
    {"bass_E", 1.06, 41.2, 323.6, 324, 12e-5, 1.5e-2, 0.04},     {"bass_G", 1.06, 98.0, 299.1, 103, 20e-5, 4e-2, 0.04},
};

void print(const char* where, const mu::Rating& r)
{
    std::printf("  %-10s largest error %7.3f cents, decay %6.1f %%, counting %3d, within %3d, %s\n", where, r.centLargest,
                r.decayLargest, r.counting, r.withinThreshold, r.holds() ? "holds" : "FAILS");
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::puts("usage: <string> <frets>");
        return 2;
    }
    for (const Row& row : kRows)
    {
        if (std::string(row.name) != argv[1]) continue;
        rt::StringValues s;
        s.tension = row.tension;
        s.mass = row.tension / std::pow(2.0 * row.length * row.fundamental, 2);
        s.bendingStiffness = row.b * 1e-6 * row.tension * row.length * row.length / (std::numbers::pi * std::numbers::pi);
        s.lossInner = row.etaF;
        s.lossBending = row.etaB;
        s.lossAir = row.etaA;
        if (argc > 3)  // single position: the design per key (harp, harpsichord), <frets> is the position
        {
            const double length = row.length * std::exp2(-std::atof(argv[2]) / 12.0);
            const auto key = mu::designPerKey(s, length);
            std::printf("%s, position %s: ", row.name, argv[2]);
            if (!key)
            {
                std::puts("no design");
                return 1;
            }
            std::printf("%.0f s, %zu biquads, term %d, gain %.6f, delay %d", key->effort.secondsTotal, key->filter.chain.size(),
                        key->filter.termOrder, key->filter.loss.gain, key->filter.delayWhole);
            print("", key->rating);
            return 0;
        }
        const auto start = std::chrono::steady_clock::now();
        const auto table = mu::designPerString(s, row.length, std::atoi(argv[2]));
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("%s, %s positions: %.0f s\n", row.name, argv[2], seconds);
        if (!table)
        {
            std::puts("  no design");
            return 1;
        }
        std::printf("  %zu biquads, %zu loss sections\n", table->radiusSeries.size(), table->loss.size());
        print("frets", table->fretsRating);
        print("halves", table->halfRating);
        print("eighths", table->eighthRating);
        print("foreign", table->foreignRating);
        return 0;
    }
    std::puts("unknown string");
    return 2;
}
