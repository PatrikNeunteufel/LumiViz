// S314 (36-4): the round-trip filter of the 16 bowed strings with the values after BO7 a and BO8 a (report S313, section 5).
//
// Usage: umlauf_saiten.exe <string> single <from> <to>          one design per position (semitones above the open string)
//        umlauf_saiten.exe <string> bound <positions> <degree>  one table over the position (several minutes)
//        <string>: violin_G ... bass_G, or "top" (the highest string of each instrument), or "all"
// Threshold UL2 a: 3 cents, decay -30.1 ... +26.2 % per counting partial.
#include "InstrumentMeasure/RoundTripDesign.hpp"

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
    double length;   // m
    int key;         // MIDI, open string
    double tension;  // N
    double b;        // inharmonicity of the open string, 1e-6
    double etaF, etaB, etaA;
    bool top;
};

constexpr Row kRows[] = {
    {"violin_G", 0.329, 55, 44.57, 79, 18.7e-5, 0.055, 0.127, false},
    {"violin_D", 0.329, 62, 43.72, 45, 18.7e-5, 0.097, 0.191, false},
    {"violin_A", 0.329, 69, 56.25, 211, 18.7e-5, 0.021, 0.286, false},
    {"violin_E", 0.329, 76, 72.56, 69, 18.7e-5, 0.038, 0.429, true},
    {"viola_C", 0.37, 48, 48.05, 275, 18.7e-5, 0.016, 0.085, false},
    {"viola_G", 0.37, 55, 47.07, 152, 18.7e-5, 0.029, 0.127, false},
    {"viola_D", 0.37, 62, 49.03, 98, 18.7e-5, 0.045, 0.191, false},
    {"viola_A", 0.37, 69, 58.84, 78, 18.7e-5, 0.056, 0.286, true},
    {"cello_C", 0.69, 36, 131.5, 97.8, 12e-5, 0.047, 0.07, false},
    {"cello_G", 0.69, 43, 135.5, 28.7, 20e-5, 0.130, 0.04, false},
    {"cello_D", 0.69, 50, 135.9, 37.9, 23e-5, 0.125, 0.11, false},
    {"cello_A", 0.69, 57, 171.0, 39.5, 22e-5, 0.114, 0.12, true},
    {"bass_E", 1.06, 28, 323.6, 324, 18.7e-5, 0.014, 0.027, false},
    {"bass_A", 1.06, 33, 313.8, 182, 18.7e-5, 0.024, 0.036, false},
    {"bass_D", 1.06, 38, 304.0, 174, 18.7e-5, 0.025, 0.048, false},
    {"bass_G", 1.06, 43, 299.1, 103, 18.7e-5, 0.043, 0.064, true},
};

void print(const char* where, const mu::Rating& r)
{
    std::printf("%-8s largest error %6.3f cents, decay %6.1f %%, counting %3d, %s\n", where, r.centLargest, r.decayLargest,
                r.counting, r.holds() ? "holds" : "FAILS");
}

rt::StringValues valuesOf(const Row& row)
{
    const double f = 440.0 * std::exp2((row.key - 69) / 12.0);
    rt::StringValues s;
    s.tension = row.tension;
    s.mass = row.tension / std::pow(2.0 * row.length * f, 2);
    s.bendingStiffness = row.b * 1e-6 * row.tension * row.length * row.length / (std::numbers::pi * std::numbers::pi);
    s.lossInner = row.etaF;
    s.lossBending = row.etaB;
    s.lossAir = row.etaA;
    return s;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 5)
    {
        std::puts("usage: <string>|top|all single <from> <to>  |  <string>|top|all bound <positions> <degree>");
        return 2;
    }
    const std::string which = argv[1], mode = argv[2];
    const int first = std::atoi(argv[3]), second = std::atoi(argv[4]);
    bool found = false, held = true;
    for (const Row& row : kRows)
    {
        if (which != row.name && which != "all" && !(which == "top" && row.top)) continue;
        found = true;
        const rt::StringValues s = valuesOf(row);
        if (mode == "single")
        {
            for (int position = first; position <= second; ++position)
            {
                const auto key = mu::designPerKey(s, row.length * std::exp2(-position / 12.0));
                std::printf("%-9s +%2d  ", row.name, position);
                if (!key)
                {
                    std::puts("no design");
                    held = false;
                    continue;
                }
                std::printf("%5.1f s, %2zu biquads, term %d, delay %3d  ", key->effort.secondsTotal, key->filter.chain.size(),
                            key->filter.termOrder, key->filter.delayWhole);
                print("", key->rating);
                held = held && key->rating.holds();
                std::fflush(stdout);
            }
            continue;
        }
        mu::DesignOptions options;
        options.degree = second;
        const auto table = mu::designPerString(s, row.length, first, options);
        if (!table)
        {
            std::printf("%s: no design\n", row.name);
            held = false;
            continue;
        }
        std::printf("%s, %d positions, degree %d: %.0f s, %zu biquads\n", row.name, first, second, table->effort.secondsTotal,
                    table->radiusSeries.size());
        print("  frets", table->fretsRating);
        print("  halves", table->halfRating);
        print("  eighths", table->eighthRating);
        print("  foreign", table->foreignRating);
        held = held && table->foreignRating.holds() && table->fretsRating.holds();
        std::fflush(stdout);
    }
    if (!found) std::puts("unknown string");
    return found && held ? 0 : 1;
}
