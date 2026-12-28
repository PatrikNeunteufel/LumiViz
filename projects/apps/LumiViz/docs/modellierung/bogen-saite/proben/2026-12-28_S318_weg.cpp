// S318 (36-6): the way of the strength. The building block BowedString (InstrumentModels) with a body as modes at the bridge,
// bowed with the friction law of BO6 a (ThermLoeser, taken unchanged from 2026-12-26_S312_pruefstand.cpp by 2026-12-27_S316_reibung.py),
// with the loss at the finger of BO17 a. One run per line of a job list, so that every run has its own bow place, speed and force.
//
//   weg <jobs.tsv> <out.tsv> <threads>
//   jobs.tsv, one run per line (tab or blank separated, # = comment):
//     instrument(0..3 = violin viola cello bass) string(0..3, lowest first) key beta vb_m/s accel_m/s2 force_N seconds body|-
//   body: lines "f_Hz Q mass_kg" (2026-12-28_S317_koerper_liste.py), - = rigid bridge
//
// Per run (bow from rest with `accel`, then constant):
//   one      share of the periods with exactly one slip (Helmholtz) in the second half
//   depth    (max - min) / (max + min) of the envelope of the fundamental of the bridge force in the second half
//   settled  s from the start of the bow until every later period has exactly one slip (-1 = never)
//   hz       the pitch that sounds
//   a1..a40  amplitude of the partials of the bridge force at that pitch, dB re 1 N
#include "InstrumentModels/bow/Strings.hpp"

#include "2026-12-27_S316_reibung.inc"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bow = lumi::core_models::bow;

static constexpr int kPartials = 40;

struct Job
{
    int instrument = 0, string = 0;
    double key = 0, beta = 0, vb = 0, accel = 1, force = 0, seconds = 1;
    std::string body;
};

struct Result
{
    double one = 0, depth = 0, settled = -1, hz = 0;
    double partial[kPartials] = {};
};

static Result run(const Job& job, const std::vector<bow::BodyMode>& body)
{
    const auto& s = bow::stringsOf(static_cast<bow::Instrument>(job.instrument))[static_cast<std::size_t>(job.string)];
    const double rate = 96000.0;
    const double length = s.length * std::pow(2.0, -(job.key - s.openKey) / 12.0);
    bow::BowedString string(s.values, s.torsion, s.length, job.beta * length, rate, body, bow::Finger{});
    string.jumpTo(length);
    string.setBowPlace(job.beta * length);
    ThermLoeser friction;
    friction.richte(ThermParam{}, job.force, string.admittance(), rate);
    Zaehler count;
    const double f0 = bow::modeOmega(bow::stoppedValues(s.values, s.length, length), length, 1) / (2.0 * kPi);
    const auto n = static_cast<int>(job.seconds * rate);
    const int from = n / 2;
    std::vector<double> bridge(static_cast<std::size_t>(n - from));
    std::vector<double> slips;
    bool sliding = false;
    for (int i = 0; i < n; ++i)
    {
        const double v = std::min(job.vb, job.accel * i / rate);
        const double free = string.approach();
        double relative = 0.0;
        const double f = friction.loese(v, free, relative, count);
        const double b = string.apply(f);
        const double r = std::abs(relative);
        if (!sliding && r > 0.5 * job.vb)
        {
            sliding = true;
            slips.push_back(i / rate);
        }
        else if (sliding && r < 0.15 * job.vb)
            sliding = false;
        if (i >= from) bridge[static_cast<std::size_t>(i - from)] = b;
    }
    Result out;
    double good = 0.0;
    std::size_t lastBad = 0;
    for (std::size_t i = 1; i < slips.size(); ++i)
    {
        const double d = (slips[i] - slips[i - 1]) * f0;
        const bool fine = std::abs(d - 1.0) < 0.12;
        if (!fine) lastBad = i;
        if (fine && slips[i - 1] >= from / rate) good += d;
    }
    out.one = good / (bridge.size() / rate * f0);
    // settled only if the single slips last to the end of the run and for at least ten periods
    if (slips.size() > lastBad + 10 && job.seconds - slips.back() < 2.5 / f0) out.settled = slips[lastBad];
    // envelope of the fundamental: heterodyne, Hann window over four periods
    const int w = static_cast<int>(4.0 * rate / f0), hop = 96;
    std::vector<double> env;
    for (int a = 0; a + w < static_cast<int>(bridge.size()); a += hop)
    {
        std::complex<double> z = 0.0;
        double norm = 0.0;
        for (int i = 0; i < w; i += 4)
        {
            const double h = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / w);
            const double ph = 2.0 * kPi * f0 * (a + i) / rate;
            z += h * bridge[static_cast<std::size_t>(a + i)] * std::complex<double>(std::cos(ph), -std::sin(ph));
            norm += h;
        }
        env.push_back(2.0 * std::abs(z) / norm);
    }
    if (!env.empty())
    {
        const auto [lo, hi] = std::minmax_element(env.begin(), env.end());
        out.depth = (*hi - *lo) / (*hi + *lo + 1e-12);
    }
    // the pitch that sounds: phase advance of the fundamental between two windows
    const auto quarter = bridge.size() / 4;
    double sounding = f0;
    for (const std::size_t gap : {static_cast<std::size_t>(0.02 * rate), quarter / 4, quarter})
    {
        std::complex<double> a = 0.0, b = 0.0;
        for (std::size_t i = 0; i < 2 * quarter; ++i)
        {
            const double h = 0.5 - 0.5 * std::cos(kPi * (i + 0.5) / quarter), ph = 2.0 * kPi * sounding * i / rate;
            const std::complex<double> turn(std::cos(ph), -std::sin(ph));
            a += h * bridge[quarter + i] * turn;
            b += h * bridge[quarter + i + gap] * turn;
        }
        const double ph = 2.0 * kPi * sounding * gap / rate;
        sounding += std::arg(b * std::conj(a) * std::complex<double>(std::cos(ph), -std::sin(ph))) / (2.0 * kPi * gap / rate);
    }
    out.hz = sounding;
    const auto whole = static_cast<std::size_t>(std::floor(bridge.size() * 0.5 / rate * sounding) / sounding * rate);
    for (int p = 1; p <= kPartials; ++p)
    {
        if (sounding * p > 0.45 * rate)
        {
            out.partial[p - 1] = -200.0;
            continue;
        }
        std::complex<double> z = 0.0;
        double norm = 0.0;
        for (std::size_t i = 0; i < whole; ++i)
        {
            const double h = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / whole), ph = 2.0 * kPi * sounding * p * i / rate;
            z += h * bridge[bridge.size() - whole + i] * std::complex<double>(std::cos(ph), -std::sin(ph));
            norm += h;
        }
        out.partial[p - 1] = 20.0 * std::log10(2.0 * std::abs(z) / norm + 1e-12);
    }
    return out;
}

int main(int argc, char** argv)
{
    if (argc < 4) return std::puts("weg <jobs.tsv> <out.tsv> <threads>"), 2;
    std::vector<Job> jobs;
    std::map<std::string, std::vector<bow::BodyMode>> bodies;
    std::ifstream list(argv[1]);
    for (std::string line; std::getline(list, line);)
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        Job j;
        if (!(in >> j.instrument >> j.string >> j.key >> j.beta >> j.vb >> j.accel >> j.force >> j.seconds >> j.body)) continue;
        if (j.body != "-" && !bodies.count(j.body))
        {
            std::ifstream modes(j.body);
            if (!modes) return std::printf("missing %s\n", j.body.c_str()), 2;
            auto& b = bodies[j.body];
            for (std::string m; std::getline(modes, m);)
            {
                double hz, quality, mass;
                if (m.empty() || m[0] == '#' || std::sscanf(m.c_str(), "%lf %lf %lf", &hz, &quality, &mass) != 3) continue;
                b.push_back({hz, 1.0 / quality, 1.0 / std::sqrt(mass)});
            }
        }
        jobs.push_back(std::move(j));
    }
    bodies["-"];
    std::vector<Result> results(jobs.size());
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < std::atoi(argv[3]); ++t)
        pool.emplace_back([&] {
            for (std::size_t i; (i = next++) < results.size();) results[i] = run(jobs[i], bodies.at(jobs[i].body));
        });
    for (auto& t : pool) t.join();
    std::ofstream out(argv[2]);
    out << "instrument\tstring\tkey\tbeta\tvb\taccel\tforce\tone\tdepth\tsettled\thz";
    for (int p = 1; p <= kPartials; ++p) out << "\ta" << p;
    out << "\n";
    for (std::size_t i = 0; i < results.size(); ++i)
    {
        const Result& r = results[i];
        const Job& j = jobs[i];
        char line[256];
        std::snprintf(line, sizeof line, "%d\t%d\t%.2f\t%.5f\t%.4f\t%.3f\t%.4f\t%.3f\t%.3f\t%.4f\t%.3f", j.instrument, j.string, j.key, j.beta, j.vb,
                      j.accel, j.force, r.one, r.depth, r.settled, r.hz);
        out << line;
        for (double p : r.partial) out << '\t' << std::round(p * 10.0) / 10.0;
        out << '\n';
    }
    return 0;
}
