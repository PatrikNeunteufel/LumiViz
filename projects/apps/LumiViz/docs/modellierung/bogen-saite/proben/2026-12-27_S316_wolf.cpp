// S316 (36-5): the wolf note of the cello. The building block BowedString (InstrumentModels) with a body as modes at the bridge,
// bowed with the friction law of BO6 a (ThermLoeser, taken unchanged from 2026-12-26_S312_pruefstand.cpp by 2026-12-27_S316_reibung.py).
//
//   wolf <bodies.txt> <out.tsv> <string 0..3 = C G D A> <key from> <key to> <step> <beta> <vb> <seconds> <threads> <forces N,N,...>
//   [instrument 0..3 = violin viola cello bass, default 2] as the last argument (S317)
//   environment (S317, BO7): FINGER = added to eta_F on stopped notes, times (length open / length)^FINGER_PLACE; REST = added to eta_F
//   on all notes; the last columns are the levels of the partials 1 to 30 of the bridge force, dB against partial 1
//   bodies.txt: one body per line: name file|- qFactor frequencyFactor   (file: lines "f_Hz Q mass_kg", # = comment)
//
// Per run (bow from rest, 1 m/s^2, then constant) the second half is judged:
//   one    share of the periods with exactly one slip (Helmholtz)
//   depth  (max - min) / (max + min) of the envelope of the fundamental of the bridge force
//   rate   strongest frequency of that envelope between 2 and 40 Hz
//   body   rms velocity of the bridge, m/s
#include "InstrumentModels/bow/Strings.hpp"

#include "2026-12-27_S316_reibung.inc"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bow = lumi::core_models::bow;

struct BodyCase
{
    std::string name;
    std::vector<bow::BodyMode> modes;
};

struct Result
{
    double one = 0, depth = 0, rate = 0, body = 0, level = 0;
    double partial[30] = {};
};

static double fromEnvironment(const char* name, double other)
{
    const char* v = std::getenv(name);
    return v ? std::atof(v) : other;
}

static Result run(const bow::InstrumentString& s, const std::vector<bow::BodyMode>& body, double key, double beta, double vb, double force,
                  double seconds)
{
    const double rate = 96000.0;
    const double length = s.length * std::pow(2.0, -(key - s.openKey) / 12.0);
    auto values = s.values;
    static const double finger = fromEnvironment("FINGER", 0.0), place = fromEnvironment("FINGER_PLACE", 0.52), rest = fromEnvironment("REST", 0.0);
    values.lossInner += rest;
    bow::BowedString string(values, s.torsion, s.length, beta * length, rate, body, bow::Finger{finger, place});
    string.jumpTo(length);
    string.setBowPlace(beta * length);
    ThermLoeser friction;
    friction.richte(ThermParam{}, force, string.admittance(), rate);
    Zaehler count;
    const double f0 = bow::modeOmega(s.values, length, 1) / (2.0 * kPi);
    const auto n = static_cast<int>(seconds * rate);
    const int from = n / 2;
    std::vector<double> bridge(static_cast<std::size_t>(n - from));
    std::vector<double> slips;
    bool sliding = false;
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double v = std::min(vb, 1.0 * i / rate);
        const double free = string.approach();
        double relative = 0.0;
        const double f = friction.loese(v, free, relative, count);
        const double b = string.apply(f);
        const double r = std::abs(relative);
        if (!sliding && r > 0.5 * vb)
        {
            sliding = true;
            if (i >= from) slips.push_back((i - from) / rate);
        }
        else if (sliding && r < 0.15 * vb)
            sliding = false;
        if (i >= from)
        {
            bridge[static_cast<std::size_t>(i - from)] = b;
            sum += string.bridgeVelocity() * string.bridgeVelocity();
        }
    }
    Result out;
    out.body = std::sqrt(sum / bridge.size());
    // periods with one slip: intervals between slips within 12 % of the period, weighted by their time
    double good = 0.0;
    for (std::size_t i = 1; i < slips.size(); ++i)
    {
        const double d = (slips[i] - slips[i - 1]) * f0;
        if (std::abs(d - 1.0) < 0.12) good += d;
    }
    out.one = good / (bridge.size() / rate * f0);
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
    const auto [lo, hi] = std::minmax_element(env.begin(), env.end());
    out.depth = (*hi - *lo) / (*hi + *lo + 1e-12);
    double mean = 0.0;
    for (double e : env) mean += e;
    mean /= env.size();
    out.level = mean;
    // partials over whole periods at the end of the run
    // at the pitch that sounds: phase advance of the fundamental between two windows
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
        // b turns by the whole gap against its own start: take the turn of `sounding` over the gap out
        const double ph = 2.0 * kPi * sounding * gap / rate;
        sounding += std::arg(b * std::conj(a) * std::complex<double>(std::cos(ph), -std::sin(ph))) / (2.0 * kPi * gap / rate);
    }
    const auto whole = static_cast<std::size_t>(std::floor(bridge.size() * 0.5 / rate * sounding) / sounding * rate);
    for (int p = 1; p <= 30; ++p)
    {
        std::complex<double> z = 0.0;
        for (std::size_t i = 0; i < whole; ++i)
        {
            const double h = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / whole), ph = 2.0 * kPi * sounding * p * i / rate;
            z += h * bridge[bridge.size() - whole + i] * std::complex<double>(std::cos(ph), -std::sin(ph));
        }
        out.partial[p - 1] = 20.0 * std::log10(std::abs(z) + 1e-12);
    }
    for (int p = 30; p >= 1; --p) out.partial[p - 1] -= out.partial[0];
    double best = 0.0;
    for (double f = 2.0; f <= 40.0; f += 0.25)
    {
        std::complex<double> z = 0.0;
        for (std::size_t i = 0; i < env.size(); ++i)
        {
            const double h = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / env.size());
            z += h * (env[i] - mean) * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * i * hop / rate));
        }
        if (std::abs(z) > best) best = std::abs(z), out.rate = f;
    }
    return out;
}

int main(int argc, char** argv)
{
    if (argc < 12) return std::puts("wolf <bodies.txt> <out.tsv> <string> <from> <to> <step> <beta> <vb> <seconds> <threads> <forces>"), 2;
    std::vector<BodyCase> bodies;
    std::ifstream list(argv[1]);
    for (std::string line; std::getline(list, line);)
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        std::string file;
        double q = 1.0, f = 1.0;
        BodyCase c;
        in >> c.name >> file >> q >> f;
        if (file != "-")
        {
            std::ifstream modes(file);
            if (!modes) return std::printf("missing %s\n", file.c_str()), 2;
            for (std::string m; std::getline(modes, m);)
            {
                double hz, quality, mass;
                if (m.empty() || m[0] == '#' || std::sscanf(m.c_str(), "%lf %lf %lf", &hz, &quality, &mass) != 3) continue;
                c.modes.push_back({hz * f, 1.0 / (quality * q), 1.0 / std::sqrt(mass)});
            }
        }
        bodies.push_back(std::move(c));
    }
    const auto& s = bow::stringsOf(argc > 12 ? static_cast<bow::Instrument>(std::atoi(argv[12])) : bow::Instrument::Cello)[static_cast<std::size_t>(std::atoi(argv[3]))];
    std::vector<double> keys, forces;
    for (double k = std::atof(argv[4]); k <= std::atof(argv[5]) + 1e-9; k += std::atof(argv[6])) keys.push_back(k);
    const double beta = std::atof(argv[7]), vb = std::atof(argv[8]), seconds = std::atof(argv[9]);
    std::istringstream fs(argv[11]);
    for (std::string t; std::getline(fs, t, ',');) forces.push_back(std::atof(t.c_str()));
    std::vector<Result> results(bodies.size() * keys.size() * forces.size());
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < std::atoi(argv[10]); ++t)
        pool.emplace_back([&] {
            for (std::size_t i; (i = next++) < results.size();)
                results[i] = run(s, bodies[i / (keys.size() * forces.size())].modes, keys[i / forces.size() % keys.size()], beta, vb,
                                 forces[i % forces.size()], seconds);
        });
    for (auto& t : pool) t.join();
    std::ofstream out(argv[2]);
    out << "body\tkey\tforce\tone\tdepth\trate\tbridge\tlevel";
    for (int p = 1; p <= 30; ++p) out << "\tp" << p;
    out << "\n";
    for (std::size_t i = 0; i < results.size(); ++i)
    {
        const Result& r = results[i];
        char line[256];
        std::snprintf(line, sizeof line, "%s\t%.2f\t%.3f\t%.3f\t%.3f\t%.2f\t%.4f\t%.4f", bodies[i / (keys.size() * forces.size())].name.c_str(),
                      keys[i / forces.size() % keys.size()], forces[i % forces.size()], r.one, r.depth, r.rate, r.body, r.level);
        out << line;
        for (double p : r.partial) out << '\t' << std::round(p * 10.0) / 10.0;
        out << '\n';
    }
    return 0;
}
