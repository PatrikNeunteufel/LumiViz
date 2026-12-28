// S321 (36-8a): articulations of the bowed string as a probe on the built library (`Bowing`, `BowedString`), the core is untouched.
//
//   spielweisen <jobs.tsv> <out folder> <threads>
//   jobs.tsv: id kind instrument string key hz place_m body seconds a b c d e f     (blank separated)
//     arco   a speed m/s  b acceleration m/s2  c force N
//     trem   a speed m/s  b strokes per s      c force N     speed = a sin, the force stays
//     spic   a speed m/s  b time of a stroke s c force N  d share of the stroke with contact  e phase of the force, degrees
//            after Guettler & Askenfelt 1997 p. 47: v = a sin(pi t / b), force = cos(2 pi t / b - e) above a threshold; one note
//     pluck  a force N    b time of the pull s c time of the release s
//     strike a speed m/s  b mass kg  c stiffness of the contact N/m      wood on the string, no friction
//   writes <id>.f32 (force on the bridge, 48 kHz) and slips.tsv: id, share of the time with one slip per period, slips per period
#include "InstrumentModels/bow/Bow.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bow = lumi::core_models::bow;
constexpr double kPi = std::numbers::pi;

struct Job
{
    std::string id, kind, body;
    int instrument = 0, string = 0, key = 0;
    double hz = 0, place = 0, seconds = 1, a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
};

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    const std::string out = argv[2];
    std::vector<Job> jobs;
    std::map<std::string, std::vector<bow::BodyMode>> bodies;
    std::ifstream in(argv[1]);
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream s(line);
        Job j;
        if (!(s >> j.id >> j.kind >> j.instrument >> j.string >> j.key >> j.hz >> j.place >> j.body >> j.seconds >> j.a >> j.b >> j.c >> j.d >> j.e >> j.f)) continue;
        if (!bodies.contains(j.body))
        {
            std::ifstream b(j.body);
            auto& m = bodies[j.body];
            for (double hz, loss, shape; b >> hz >> loss >> shape;) m.push_back({hz, loss, shape});
            if (m.empty()) { std::printf("no body %s\n", j.body.c_str()); return 1; }
        }
        jobs.push_back(j);
    }
    const bow::BowPerformance instruments[4] = {bow::defaultViolin(), bow::defaultViola(), bow::defaultCello(), bow::defaultBass()};
    const auto steady = std::make_shared<const bow::SteadyFriction>(instruments[0].friction);
    std::vector<std::string> lines(jobs.size());
    std::atomic<std::size_t> next{0};
    const auto work = [&] {
        for (std::size_t i; (i = next++) < jobs.size();)
        {
            const Job& j = jobs[i];
            const bow::BowPerformance& p = instruments[j.instrument];
            const bow::InstrumentString& s = p.strings[static_cast<std::size_t>(j.string)];
            const double rate = bow::kBowRate, dt = 1.0 / rate, length = bow::lengthFor(s, j.hz);
            bow::Bowing bowing(s, p.finger, p.friction, steady, length, j.place / length, rate, bodies[j.body]);
            bow::SlipCounter counter;
            std::vector<double> slips;
            const auto n = static_cast<std::size_t>(j.seconds * rate);
            std::vector<float> force(n);
            double x = 0.0, v = j.a, y = 0.0;  // strike: way and speed of the stick, way of the string
            double bowedFrom = 0.0, bowedTo = 0.0;
            for (std::size_t k = 0; k < n; ++k)
            {
                const double t = static_cast<double>(k) * dt;
                double b = 0.0;
                if (j.kind == "pluck" || j.kind == "strike")
                {
                    const double free = bowing.string().approach(), g = bowing.string().admittance();
                    double f = 0.0;
                    if (j.kind == "pluck")
                        f = t < j.b ? j.a * 0.5 * (1.0 - std::cos(kPi * t / j.b)) : t < j.b + j.c ? j.a * 0.5 * (1.0 + std::cos(kPi * (t - j.b) / j.c)) : 0.0;
                    else if (t < 0.05)
                    {
                        // both ways after this tick, linear in the force
                        const double gap = x - y + dt * (v - free);
                        f = std::max(0.0, j.c * gap / (1.0 + j.c * dt * (g + dt / j.b)));
                        v -= f * dt / j.b;
                        x += v * dt;
                        y += (free + g * f) * dt;
                    }
                    b = bowing.string().apply(f);
                }
                else
                {
                    double speed = 0.0, f = j.c;
                    if (j.kind == "arco")
                    {
                        speed = std::min(j.a, j.b * t);
                        const double left = j.seconds - 0.4 - t;  // 0.4 s of ringing
                        f *= left <= 0.0 ? 0.0 : std::min(1.0, left / p.liftTime);
                        bowedTo = j.seconds - 0.4;
                        bowedFrom = 0.3 * bowedTo;
                    }
                    else if (j.kind == "trem")
                    {
                        speed = j.a * std::sin(kPi * j.b * t);
                        const double left = j.seconds - 0.4 - t;
                        f *= left <= 0.0 ? 0.0 : std::min(1.0, left / p.liftTime);
                        bowedTo = j.seconds - 0.4;
                    }
                    else
                    {
                        const double lag = j.e / 360.0 * j.b, half = 0.5 * j.d * j.b, u = t - half;  // u = 0 in the middle of the contact
                        const double edge = std::cos(2.0 * kPi * half / j.b);
                        f *= std::abs(u) < half ? (std::cos(2.0 * kPi * u / j.b) - edge) / (1.0 - edge) : 0.0;
                        speed = j.a * std::sin(kPi * (u + lag) / j.b);
                        bowedTo = 2.0 * half;
                    }
                    b = bowing.step(speed, f);
                    if (f > 0.0 && counter.step(bowing.relative(), speed, j.a)) slips.push_back(t);
                }
                force[k] = static_cast<float>(b);
            }
            double good = 0.0;
            int count = 0;
            for (std::size_t k = 1; k < slips.size(); ++k)
            {
                if (slips[k - 1] < bowedFrom || slips[k] > bowedTo) continue;
                const double d = (slips[k] - slips[k - 1]) * j.hz;
                if (std::abs(d - 1.0) < 0.12) good += d;
                ++count;
            }
            const double periods = std::max(1.0, (bowedTo - bowedFrom) * j.hz);
            char text[200];
            std::snprintf(text, sizeof text, "%s\t%.3f\t%.3f\n", j.id.c_str(), good / periods, count / periods);
            lines[i] = text;
            std::ofstream(out + "/" + j.id + ".f32", std::ios::binary).write(reinterpret_cast<const char*>(force.data()), static_cast<std::streamsize>(4 * n));
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < std::atoi(argv[3]); ++i) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    std::ofstream o(out + "/slips.tsv");
    for (const auto& l : lines) o << l;
}
