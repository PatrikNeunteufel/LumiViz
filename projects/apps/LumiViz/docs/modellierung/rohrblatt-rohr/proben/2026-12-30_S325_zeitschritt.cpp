/**
 * 37-4 (S325): the test bench of `2026-12-30_S325_zeitschritt.hpp` at work.
 *
 * Usage: 2026-12-30_S325_zeitschritt.exe <part>
 *   closed     checks with known answers: impedance of the filters, pressure of a lossless tube, silence below the threshold
 *   chatz      Chatziioannou et al. 2024 Fig. 2: three amplitudes, threshold line of the map
 *   lay        their Fig. 3: collision stiffness and exponent
 *   variants   which reading of their printed equations gives the published amplitudes
 *   grid       begin and stiffness of the lay that come closest to the published amplitudes
 *   rate       the same tones at 48, 96, 192 kHz
 * Build: 2026-12-30_S325_zeitschritt_bau.bat
 */
#include "2026-12-30_S325_zeitschritt.hpp"

#include <cstdio>
#include <cstring>

using namespace bench;

namespace
{

/// Chatziioannou et al. 2024 p. 2, stiffness per area as the axis of their map. Two readings fixed with `grid` and `lay`:
/// y_lay = 0.246 mm is the opening left when the contact begins ("mouthpiece height"), not the path of the reed; and the
/// stiffness of the lay is about 6.0e6, not the printed 1.97e6 (both halves of their Fig. 3 agree only then).
Reed reedChatziioannou(double stiffnessPerArea, double lay = 6.0e6, double power = 2.0)
{
    Reed r;
    r.area = 98.6e-6;
    r.mass = 3.25e-6 / r.area;
    r.resistance = 3000.0 * r.mass;
    r.stiffness = stiffnessPerArea;
    r.gap = 0.41e-3;
    r.width = 0.012;
    r.contact = lay / r.area;
    r.contactGap = 0.246e-3;
    r.contactPower = power;
    r.contactDamping = 2.0;
    return r;
}

Bore cylinder(double radius, double lengthM)
{
    Bore b;
    b.sections = {{lengthM, radius, radius}};
    b.end = Termination::Unflanged;
    return b;
}

void closedCases()
{
    const Air air = airAt(20.0);
    const Bore b = cylinder(0.0075, 0.4126);
    std::printf("impedance of the truncated filter against the matrix, cylinder, 48 kHz, first five peaks\n");
    for (const std::size_t taps : {512u, 1024u, 2048u, 4096u})
    {
        const TubeFilters f = tubeFilters(b, 48000, air, taps, 0);
        const auto z = [&](double hz) {
            const Complex r = firResponse(f.reflection, hz, 48000);
            return std::abs(f.zc * (1.0 + r) / (1.0 - r));
        };
        const auto exact = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 50, 3000, 1.0, 5);
        const auto got = modesFromMagnitude(z, 50, 3000, 1.0, 5);
        std::printf("  %4zu taps:", taps);
        for (std::size_t i = 0; i < std::min(exact.size(), got.size()); ++i)
            std::printf("  %+.2f cents %+.2f dB", cents(got[i].hz, exact[i].hz), 20.0 * std::log10(got[i].peak / exact[i].peak));
        std::printf("\n");
    }
    // a lossless cylinder with a massless reed far below the contact: just above the threshold p must swing around the
    // mean; at gamma in (1/3, 1/2) the square wave of Helmholtz has the amplitude sqrt(3 gamma^2 - 4 gamma + 1)-type law -
    // for losses -> 0 the non-beating law is |p|/p_M = sqrt((3 gamma - 1)(1 - gamma)) (Kergomard: x^2 = 1 - 4 gamma + ... )
    std::printf("silence below the threshold and the static curve\n");
    Reed r = reedChatziioannou(1.79e7);
    for (const double g : {0.2, 0.3})
    {
        Play p;
        p.pressure = g * r.stiffness * r.gap;
        p.riseS = 0.05;
        const Signals s = simulate(ReflectionTube(tubeFilters(b, 48000, air, 2048, 0)), r, p, 48000, air);
        const Verdict v = judge(s, r, 48000);
        std::printf("  gamma %.2f: oscillation %.2f Pa of %.0f Pa\n", g, v.peak, p.pressure);
    }
}

void chatziioannou()
{
    struct Case
    {
        const char* name;
        double stiffness, pressure, amplitude;
    };
    const Case cases[] = {{"bottom, above the threshold", 1.79e7, 3000, 673}, {"middle, beating", 1.79e7, 4500, 3820},
                          {"top, above saturation", 0.20e7, 4500, 3770}};
    for (const double celsius : {20.0, 26.85})
        for (const double radius : {0.0070, 0.0075, 0.0080})
        {
            const Air air = airAt(celsius);
            const Bore b = cylinder(radius, 0.4126);
            const TubeFilters f = tubeFilters(b, 48000, air, 2048, 0);
            const double f1 = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 50, 400, 1.0, 1)[0].hz;
            std::printf("\nradius %.1f mm, %.1f degrees, first resonance %.1f Hz\n", radius * 1e3, celsius, f1);
            for (const Case& c : cases)
            {
                const Reed r = reedChatziioannou(c.stiffness);
                Play p;
                p.pressure = c.pressure;
                p.seconds = 1.0;
                const Verdict v = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000);
                std::printf("  %-28s amplitude %5.0f Pa, published %4.0f (%+5.1f %%)  %.1f Hz %+.0f cents\n", c.name, v.peak, c.amplitude,
                            100.0 * (v.peak / c.amplitude - 1.0), v.hz, v.hz > 0 ? cents(v.hz, f1) : 0.0);
            }
        }
    // the map: per stiffness the lowest and the highest playable pressure (their two criteria)
    const Air air = airAt(20.0);
    const Bore b = cylinder(0.0075, 0.4126);
    const TubeFilters f = tubeFilters(b, 48000, air, 2048, 0);
    const double f1 = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 50, 400, 1.0, 1)[0].hz;
    std::printf("\nmap, radius 7.5 mm: playable range of the pressure per stiffness (their criteria: amplitude > P/6, within 200 cents)\n");
    const std::vector<double> stiffness = {0.2e7, 0.4e7, 0.6e7, 0.8e7, 1.0e7, 1.5e7, 1.79e7, 2.0e7, 2.5e7, 3.0e7, 3.5e7};
    std::vector<std::string> rows(stiffness.size());
    parallel(stiffness.size(), [&](std::size_t i) {
        const Reed r = reedChatziioannou(stiffness[i]);
        char text[200];
        std::snprintf(text, sizeof text, "  %.2fe7  p_M/3 = %4.0f Pa  played:", stiffness[i] / 1e7, r.stiffness * r.gap / 3.0);
        rows[i] = text;
        for (double q = 500; q <= 8000; q += 100)
        {
            Play p;
            p.pressure = q;
            const Verdict v = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000);
            const bool good = v.peak > q / 6.0 && v.hz > 0.0 && std::abs(cents(v.hz, f1)) < 200.0;
            rows[i] += good ? '#' : '.';
        }
    });
    for (const std::string& s : rows) std::printf("%s\n", s.c_str());
    std::printf("  (one character per 100 Pa from 500 to 8000 Pa)\n");
}

/// Their Fig. 3: the stiffness of the collision (left) and its exponent (right) against the blowing pressure.
void chatzLay()
{
    const Air air = airAt(20.0);
    const Bore b = cylinder(0.0075, 0.4126);
    const TubeFilters f = tubeFilters(b, 48000, air, 1024, 0);
    const double f1 = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 50, 400, 1.0, 1)[0].hz;
    const auto row = [&](const Reed& r) {
        std::string s;
        for (double q = 500; q <= 8000; q += 250)
        {
            Play p;
            p.pressure = q;
            const Verdict v = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000);
            s += v.peak > q / 6.0 && v.hz > 0.0 && std::abs(cents(v.hz, f1)) < 200.0 ? '#' : '.';
        }
        return s;
    };
    const std::vector<double> lay = {0.197e7, 0.4e7, 0.6e7, 0.8e7, 1.0e7, 1.2e7, 1.4e7, 1.6e7, 1.8e7, 2.0e7};
    const std::vector<double> power = {2.05, 2.0, 1.95, 1.9, 1.85};
    std::vector<std::string> left(lay.size()), right(power.size()), other(power.size());
    parallel(lay.size() + 2 * power.size(), [&](std::size_t i) {
        if (i < lay.size()) left[i] = row(reedChatziioannou(1.79e7, lay[i]));
        else if (i < lay.size() + power.size()) right[i - lay.size()] = row(reedChatziioannou(1.79e7, 1.97e6, power[i - lay.size()]));
        else other[i - lay.size() - power.size()] = row(reedChatziioannou(1.79e7, 6.0e6, power[i - lay.size() - power.size()]));
    });
    std::printf("one character per 250 Pa from 500 to 8000 Pa\nexponent 2, stiffness of the collision:\n");
    for (std::size_t i = 0; i < lay.size(); ++i) std::printf("  %.2fe7 %s\n", lay[i] / 1e7, left[i].c_str());
    std::printf("exponent at 1.97e6 (as printed) and at 6.0e6:\n");
    for (std::size_t i = 0; i < power.size(); ++i) std::printf("  %.2f %s   %s\n", power[i], right[i].c_str(), other[i].c_str());
    std::printf("the three published amplitudes (673, 3820, 3770 Pa) over the stiffness of the collision:\n");
    for (const double k : lay)
    {
        std::printf("  %.2fe7:", k / 1e7);
        for (const auto& [s, q] : {std::pair{1.79e7, 3000.0}, {1.79e7, 4500.0}, {0.20e7, 4500.0}})
        {
            const Reed r = reedChatziioannou(s, k);
            Play p;
            p.pressure = q;
            p.seconds = 1.0;
            const Verdict v = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000);
            std::printf("  %5.0f Pa %6.1f Hz", v.peak, v.hz);
        }
        std::printf("\n");
    }
}

/// Which reading of the printed equations gives the three published amplitudes? Floor of the opening, begin of the lay.
void chatzVariants()
{
    const Air air = airAt(20.0);
    const Bore b = cylinder(0.0075, 0.4126);
    const TubeFilters f = tubeFilters(b, 48000, air, 1024, 0);
    std::printf("published: 673, 3820, 3770 Pa\n");
    for (const bool open : {false, true})
        for (const double begin : {0.246e-3, 0.164e-3, 0.08e-3, 0.0})
            for (const double lay : {1.97e6, 1.97e7})
            {
                std::printf("  %s, lay from %.3f mm, %.2e:", open ? "without floor" : "with floor   ", begin * 1e3, lay);
                for (const auto& [s, q] : {std::pair{1.79e7, 3000.0}, {1.79e7, 4500.0}, {0.20e7, 4500.0}, {1.0e7, 7500.0}})
                {
                    Reed r = reedChatziioannou(s, lay);
                    r.contactGap = r.gap - begin;
                    r.signedGap = open;
                    Play p;
                    p.pressure = q;
                    p.seconds = 1.0;
                    const Verdict v = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000);
                    std::printf("  %5.0f Pa %6.1f Hz", v.peak, v.hz);
                }
                std::printf("\n");
            }
}

/// The largest relative error of the three amplitudes over begin and stiffness of the lay and the radius of the tube.
void chatzGrid()
{
    const Air air = airAt(20.0);
    struct Hit
    {
        double error, radius, begin, lay, a[3];
    };
    std::vector<Hit> hits;
    for (const double radius : {0.0060, 0.0070, 0.0075, 0.0080})
        for (double begin = 0.10e-3; begin < 0.27e-3; begin += 0.0125e-3)
            for (double lay = 1.0e6; lay < 5.0e8; lay *= 1.35) hits.push_back({0.0, radius, begin, lay, {0.0, 0.0, 0.0}});
    parallel(hits.size(), [&](std::size_t i) {
        Hit& h = hits[i];
        const TubeFilters f = tubeFilters(cylinder(h.radius, 0.4126), 48000, air, 1024, 0, std::size_t{1} << 12);
        const double target[3] = {673.0, 3820.0, 3770.0};
        const std::pair<double, double> at[3] = {{1.79e7, 3000.0}, {1.79e7, 4500.0}, {0.20e7, 4500.0}};
        for (int k = 0; k < 3; ++k)
        {
            Reed r = reedChatziioannou(at[k].first, h.lay);
            r.contactGap = r.gap - h.begin;
            Play p;
            p.pressure = at[k].second;
            p.seconds = 1.0;
            h.a[k] = judge(simulate(ReflectionTube(f), r, p, 48000, air), r, 48000).peak;
            h.error = std::max(h.error, std::abs(h.a[k] / target[k] - 1.0));
        }
    });
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.error < b.error; });
    for (std::size_t i = 0; i < 12; ++i)
        std::printf("  radius %.1f mm, lay from %.3f mm, %.2e: %5.0f %5.0f %5.0f Pa, largest error %.0f %%\n", hits[i].radius * 1e3, hits[i].begin * 1e3,
                    hits[i].lay, hits[i].a[0], hits[i].a[1], hits[i].a[2], 100.0 * hits[i].error);
}

void rates()
{
    const Air air = airAt(26.85);
    struct Row
    {
        const char* name;
        Bore bore;
        Reed reed;
        double pressure, volume;
    };
    const wood::Woodwind cl = wood::clarinet(), te = wood::tenorSaxophone();
    Reed tenor;
    std::vector<Row> rows;
    for (const int key : {50, 62}) rows.push_back({"clarinet", wood::fingeredBore(cl, *wood::fingeringFor(cl, key)), reedChatziioannou(1.24e7), 3500, 0.0});
    for (const int key : {52, 58}) rows.push_back({"tenor", wood::fingeredBore(te, *wood::fingeringFor(te, key)), tenor, 2400, 1.0e-6});
    for (const Row& row : rows)
        for (const int rate : {48000, 96000, 192000})
        {
            const std::size_t scale = static_cast<std::size_t>(rate / 48000);
            const TubeFilters f = tubeFilters(row.bore, rate, air, 4096 * scale, 0, kN * scale);
            Play p;
            p.pressure = row.pressure;
            p.volumeM3 = row.volume;
            p.seconds = 0.8;
            const Verdict v = judge(simulate(ReflectionTube(f), row.reed, p, rate, air), row.reed, rate);
            std::printf("  %-9s %6d Hz: %.2f Hz, amplitude %.0f Pa, closed %.3f, periodicity %.4f\n", row.name, rate, v.hz, v.peak, v.closed,
                        v.periodicity);
        }
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "closed") closedCases();
    else if (part == "chatz") chatziioannou();
    else if (part == "lay") chatzLay();
    else if (part == "variants") chatzVariants();
    else if (part == "grid") chatzGrid();
    else if (part == "rate") rates();
    else
    {
        std::printf("part missing: closed | chatz | lay | variants | grid | rate\n");
        return 2;
    }
    return 0;
}
