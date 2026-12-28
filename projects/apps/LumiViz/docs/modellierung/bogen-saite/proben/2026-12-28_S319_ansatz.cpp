// S319 (36-6): the attack and the bow change. As 2026-12-28_S318_weg.cpp (string, friction BO6 a, body, finger BO17 a), but the
// bow force has a course at the start and the bow may turn once.
//
//   ansatz <jobs.tsv> <out.tsv> <threads> [folder for the bridge force of every run, float32 at 96 kHz]
//   jobs.tsv, one run per line (tab or blank separated, # = comment):
//     instrument string key beta vb_m/s accel_m/s2 force_N attack place hold_s release_s change_s turn_s dip seconds body|-
//   attack: the force starts at attack * force, stays there for hold_s and goes to force within release_s (cos)
//   place: the bow starts at place * beta and comes to beta on the same course as the force; with a change it goes there and back
//   change_s: middle of the bow change (0 = none); turn_s: time from +50 % to -50 % of the speed (Verrel et al. 2013), the speed
//   runs straight through zero; dip: force in the middle of the change relative to force (cos over the whole change)
//
// Per run:
//   one, depth  as in S318, second half of the run (with a change: from 40 % of the time left after the change)
//   first       s from the start of the bow to the first slip
//   settled     s from the start of the bow until every later period has exactly one slip (-1 = never); with a change: up to it
//   again       s from the middle of the change until every later period has exactly one slip (-1 = never)
//   hole, low   with a change: s that the level (rms over two periods) is more than 6 dB below the held one, and its lowest value, dB
//   over        highest level (rms over two periods) in the first half against the held one, dB
//   to3         s from the start until the level is within 3 dB of the held one
//   tone        s from the onset to the pitch, measured like BO4 a on the recordings (2026-12-26_S311_ziele_messung.cpp): onset at
//               -30 dB, then 50 cents for 25 ms; here on the bridge force without its slow part (-1 = not within three times the limit of BO4 a)
//   lost        with a change: s around it (from one turn before) in which the pitch is not within 50 cents
//   hz, a1..a40 as in S318
#include "InstrumentMeasure/BuildingBlocks.hpp"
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
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bow = lumi::core_models::bow;

static constexpr int kPartials = 40;

struct Job
{
    int instrument = 0, string = 0;
    double key = 0, beta = 0, vb = 0, accel = 1, force = 0, attack = 1, place = 1, hold = 0, release = 0, change = 0, turn = 0.15, dip = 1, seconds = 1;
    std::string body;
};

struct Result
{
    double one = 0, depth = 0, first = -1, settled = -1, again = -1, hole = 0, low = 0, over = 0, to3 = -1, tone = -1, lost = 0, hz = 0;
    double partial[kPartials] = {};
};

static Result run(const Job& job, const std::vector<bow::BodyMode>& body, const std::string& dump)
{
    const auto& s = bow::stringsOf(static_cast<bow::Instrument>(job.instrument))[static_cast<std::size_t>(job.string)];
    const double rate = 96000.0;
    const double length = s.length * std::pow(2.0, -(job.key - s.openKey) / 12.0);
    bow::BowedString string(s.values, s.torsion, s.length, job.beta * length, rate, body, bow::Finger{});
    string.jumpTo(length);
    string.setBowPlace(job.beta * job.place * length);
    ThermLoeser friction;
    friction.richte(ThermParam{}, job.force * job.attack, string.admittance(), rate);
    // the table of the steady friction hangs weakly on the force: mixed between the two ends of the course
    const std::vector<double> attackTable = friction.tafel;
    ThermLoeser held;
    held.richte(ThermParam{}, job.force, string.admittance(), rate);
    const bool course = job.attack != 1.0 || job.place != 1.0 || (job.change > 0.0 && job.dip != 1.0);
    Zaehler count;
    const double f0 = bow::modeOmega(bow::stoppedValues(s.values, s.length, length), length, 1) / (2.0 * kPi);
    const auto n = static_cast<int>(job.seconds * rate);
    const int from = job.change > 0.0 ? static_cast<int>((job.change + 0.4 * (job.seconds - job.change)) * rate) : n / 2;
    std::vector<double> bridge(static_cast<std::size_t>(n - from));
    std::vector<double> slips, whole_(static_cast<std::size_t>(n));
    bool sliding = false;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / rate;
        double v = std::min(job.vb, job.accel * t);
        if (job.change > 0.0) v = std::min(v, job.vb) * std::clamp((job.change - t) / job.turn, -1.0, 1.0);
        if (course && i % 96 == 0)
        {
            double w = t < job.hold ? 1.0 : t < job.hold + job.release ? 0.5 + 0.5 * std::cos(kPi * (t - job.hold) / job.release) : 0.0;
            double f = job.force * (1.0 + (job.attack - 1.0) * w);
            const double u = std::abs(t - job.change) / job.turn;
            if (job.change > 0.0 && u < 1.0) f *= 1.0 + (job.dip - 1.0) * (0.5 + 0.5 * std::cos(kPi * u));
            if (job.place != 1.0)
            {
                const double near = job.change > 0.0 && u < 2.0 ? std::max(w, 0.5 + 0.5 * std::cos(0.5 * kPi * u)) : w;
                string.setBowPlace(job.beta * (1.0 + (job.place - 1.0) * near) * length);
                friction.G = string.admittance();
            }
            friction.fb = f;
            friction.Fb = f / friction.p.Wb;
            if (job.attack != 1.0)
                for (std::size_t k = 0; k < attackTable.size(); ++k) friction.tafel[k] = held.tafel[k] + w * (attackTable[k] - held.tafel[k]);
        }
        const double free = string.approach();
        double relative = 0.0;
        const double f = friction.loese(v, free, relative, count);
        const double b = string.apply(f);
        const double r = std::abs(relative);
        const double scale = std::max(std::abs(v), 0.02 * job.vb);
        if (!sliding && r > 0.5 * scale)
        {
            sliding = true;
            slips.push_back(i / rate);
        }
        else if (sliding && r < 0.15 * scale)
            sliding = false;
        whole_[static_cast<std::size_t>(i)] = b;
        if (i >= from) bridge[static_cast<std::size_t>(i - from)] = b;
    }
    Result out;
    double good = 0.0;
    // settled: the last bad gap before `end` (seen from `begin`); at least ten periods must follow
    const auto settledIn = [&](double begin, double end) {
        double last = begin, start = -1.0;
        int run = 0;
        for (const double s : slips)
        {
            if (s < begin || s > end) continue;
            if (start >= 0.0 && std::abs((s - last) * f0 - 1.0) < 0.12)
                ++run;
            else
            {
                start = s;
                run = 0;
            }
            last = s;
        }
        return start >= 0.0 && run >= 10 && end - last < 2.5 / f0 ? start - begin : -1.0;
    };
    for (std::size_t i = 1; i < slips.size(); ++i)
    {
        const double d = (slips[i] - slips[i - 1]) * f0;
        if (std::abs(d - 1.0) < 0.12 && slips[i - 1] >= from / rate) good += d;
    }
    out.one = good / (bridge.size() / rate * f0);
    out.first = slips.empty() ? -1.0 : slips.front();
    out.settled = settledIn(0.0, job.change > 0.0 ? job.change - job.turn : job.seconds);
    if (job.change > 0.0)
    {
        out.again = settledIn(job.change, job.seconds);
    }
    // level: rms over two periods without the mean (the static part of the bridge force)
    {
        const int w = static_cast<int>(2.0 * rate / f0), hop = 96;
        std::vector<double> level;
        for (int a = 0; a + w < n; a += hop)
        {
            double m = 0.0, s = 0.0;
            for (int i = 0; i < w; ++i) m += whole_[static_cast<std::size_t>(a + i)];
            m /= w;
            for (int i = 0; i < w; ++i)
            {
                const double x = whole_[static_cast<std::size_t>(a + i)] - m;
                s += x * x;
            }
            level.push_back(10.0 * std::log10(s / w + 1e-20));
        }
        const auto at = [&](double s) { return std::min(level.size(), static_cast<std::size_t>(std::max(0.0, s * rate / hop))); };
        std::vector<double> steady(level.begin() + static_cast<std::ptrdiff_t>(std::min(at(from / rate), level.size() - 1)), level.end());
        std::nth_element(steady.begin(), steady.begin() + static_cast<std::ptrdiff_t>(steady.size() / 2), steady.end());
        const double ref = steady[steady.size() / 2];
        const std::size_t half = at(job.change > 0.0 ? 0.5 * job.change : 0.5 * job.seconds);
        out.over = -200.0;
        for (std::size_t i = 0; i < half; ++i)
        {
            out.over = std::max(out.over, level[i] - ref);
            if (out.to3 < 0.0 && level[i] > ref - 3.0) out.to3 = i * hop / rate;
        }
        if (job.change > 0.0)
        {
            int count6 = 0;
            for (std::size_t i = at(job.change - 2.0 * job.turn); i < at(job.change + 3.0 * job.turn); ++i)
            {
                out.low = std::min(out.low, level[i] - ref);
                if (level[i] < ref - 6.0) ++count6;
            }
            out.hole = count6 * hop / rate;
        }
    }
    // the pitch as on the recordings
    {
        const int w = static_cast<int>(2.0 * rate / f0);
        std::vector<double> x(static_cast<std::size_t>(n - w));
        double sum = 0.0;
        for (int i = 0; i < w; ++i) sum += whole_[static_cast<std::size_t>(i)];
        for (int i = 0; i + w < n; ++i)
        {
            x[static_cast<std::size_t>(i)] = whole_[static_cast<std::size_t>(i + w / 2)] - sum / w;
            sum += whole_[static_cast<std::size_t>(i + w)] - whole_[static_cast<std::size_t>(i)];
        }
        const auto r = static_cast<std::size_t>(std::max(0.01 * rate, 2.0 * rate / f0)), h = static_cast<std::size_t>(0.002 * rate);
        std::vector<double> p;
        for (std::size_t i = 0; i + r < x.size(); i += h)
        {
            double s = 0.0;
            for (std::size_t j = 0; j < r; ++j) s += x[i + j] * x[i + j];
            p.push_back(10.0 * std::log10(s / r + 1e-20));
        }
        const std::size_t steadyFrom = std::min(p.size() - 1, static_cast<std::size_t>(from) / h);
        std::vector<double> late(p.begin() + static_cast<std::ptrdiff_t>(steadyFrom), p.end());
        std::nth_element(late.begin(), late.begin() + static_cast<std::ptrdiff_t>(late.size() / 2), late.end());
        const double threshold = late[late.size() / 2] - 30.0;
        std::size_t on = 0;
        while (on < p.size() && p[on] <= threshold) ++on;
        const std::size_t a = job.change > 0.0 ? static_cast<std::size_t>((job.change - job.turn) * rate) : on * h, b = std::min(x.size(), a + static_cast<std::size_t>((3.0 * std::max(0.09, 18.0 / f0) + 0.05 + (job.change > 0.0 ? job.turn : 0.0)) * rate));
        if (on < p.size())
        {
            // at least 60 samples per period are enough for 50 cents
            const auto step = static_cast<std::size_t>(std::clamp(rate / (60.0 * f0), 1.0, 8.0));
            std::vector<double> low;
            for (std::size_t i = a; i + step <= b; i += step)
            {
                double s = 0.0;
                for (std::size_t j = 0; j < step; ++j) s += x[i + j];
                low.push_back(s / static_cast<double>(step));
            }
            const auto track = lumi::measure::pitch(std::span<const double>(low), static_cast<int>(rate) / static_cast<int>(step), 0.45 * f0, 2.3 * f0,
                                                    std::max(0.02, 1.5 / f0), 0.002);
            if (job.change > 0.0)
                for (const double hz : track.hz)
                    if (!(hz > 0.0 && std::abs(1200.0 * std::log2(hz / f0)) < 50.0)) out.lost += 0.002;
            int run = 0;
            for (std::size_t q = 0; q < track.hz.size() && out.tone < 0.0; ++q)
            {
                run = track.hz[q] > 0.0 && std::abs(1200.0 * std::log2(track.hz[q] / f0)) < 50.0 ? run + 1 : 0;
                if (run == 13) out.tone = (static_cast<double>(q) - 12.0) * 0.002;
            }
        }
    }
    if (!dump.empty())
    {
        std::ofstream file(dump, std::ios::binary);
        for (const double x : whole_)
        {
            const auto y = static_cast<float>(x);
            file.write(reinterpret_cast<const char*>(&y), sizeof y);
        }
    }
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
    if (argc < 4) return std::puts("ansatz <jobs.tsv> <out.tsv> <threads> [folder]"), 2;
    std::vector<Job> jobs;
    std::map<std::string, std::vector<bow::BodyMode>> bodies;
    std::ifstream list(argv[1]);
    for (std::string line; std::getline(list, line);)
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        Job j;
        if (!(in >> j.instrument >> j.string >> j.key >> j.beta >> j.vb >> j.accel >> j.force >> j.attack >> j.place >> j.hold >> j.release >> j.change >> j.turn >> j.dip >> j.seconds >> j.body)) continue;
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
            for (std::size_t i; (i = next++) < results.size();) results[i] = run(jobs[i], bodies.at(jobs[i].body), argc > 4 ? std::string(argv[4]) + "/" + std::to_string(i) + ".f32" : std::string());
        });
    for (auto& t : pool) t.join();
    std::ofstream out(argv[2]);
    out << "instrument\tstring\tkey\tbeta\tvb\taccel\tforce\tattack\tplace\thold\trelease\tchange\tturn\tdip\tone\tdepth\tfirst\tsettled\tagain\thole\tlow\tover\tto3\ttone\tlost\thz";
    for (int p = 1; p <= kPartials; ++p) out << "\ta" << p;
    out << "\n";
    for (std::size_t i = 0; i < results.size(); ++i)
    {
        const Result& r = results[i];
        const Job& j = jobs[i];
        char line[400];
        std::snprintf(line, sizeof line, "%d\t%d\t%.2f\t%.5f\t%.4f\t%.3f\t%.4f\t%.3f\t%.3f\t%.4f\t%.4f\t%.4f\t%.4f\t%.3f\t%.3f\t%.3f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%.2f\t%.4f\t%.4f\t%.4f\t%.3f", j.instrument, j.string, j.key, j.beta, j.vb,
                      j.accel, j.force, j.attack, j.place, j.hold, j.release, j.change, j.turn, j.dip, r.one, r.depth, r.first, r.settled, r.again, r.hole, r.low, r.over, r.to3, r.tone, r.lost, r.hz);
        out << line;
        for (double p : r.partial) out << '\t' << std::round(p * 10.0) / 10.0;
        out << '\n';
    }
    return 0;
}
