// S323: why the tremolo of the bowed string sounds flat, as a probe on the built library (`Bowing`), the core is untouched.
//
//   tremolo <jobs.tsv> <out folder> <threads>
//   jobs.tsv: id instrument string key hz place(share of the length) body seconds v rate F floor power edge torsion drift
//     rate 0: steady stroke at the speed v (acceleration 2 m/s2) with the force F
//     else:   speed = v clamp(edge sin(pi rate t), -1, 1); force = F (floor + (1 - floor) |speed / v|^power)
//     torsion: factor on the impedance ratio of the torsion (0 = no torsion)
//     drift:   1 = the force is taken off (0) while |speed / v| < 0.1
//   writes <id>.f32 (force on the bridge, 48 kHz), <id>.slip (times of the slips, s, double)
#include "InstrumentModels/bow/Bow.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace bow = lumi::core_models::bow;

struct Job
{
    std::string id, body;
    int instrument = 0, string = 0, key = 0;
    double hz = 0, place = 0, seconds = 1, v = 0, rate = 0, force = 0, floor = 1, power = 1, edge = 1, torsion = 1, drift = 0;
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
        if (!(s >> j.id >> j.instrument >> j.string >> j.key >> j.hz >> j.place >> j.body >> j.seconds >> j.v >> j.rate >> j.force >> j.floor >> j.power >> j.edge >> j.torsion >> j.drift)) continue;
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
    std::atomic<std::size_t> next{0};
    const auto work = [&] {
        for (std::size_t i; (i = next++) < jobs.size();)
        {
            const Job& j = jobs[i];
            const bow::BowPerformance& p = instruments[j.instrument];
            bow::InstrumentString s = p.strings[static_cast<std::size_t>(j.string)];
            if (j.torsion <= 0.0) s.torsion.speedRatio = 0.0;
            const double rate = bow::kBowRate, dt = 1.0 / rate, length = bow::lengthFor(s, j.hz);
            bow::Bowing bowing(s, p.finger, p.friction, steady, length, j.place, rate, bodies.at(j.body));
            bow::SlipCounter counter;
            std::vector<double> slips;
            const auto n = static_cast<std::size_t>(j.seconds * rate);
            std::vector<float> force(n);
            for (std::size_t k = 0; k < n; ++k)
            {
                const double t = static_cast<double>(k) * dt;
                double share = 0.0, f = j.force;
                if (j.rate > 0.0)
                {
                    share = std::clamp(j.edge * std::sin(std::numbers::pi * j.rate * t), -1.0, 1.0);
                    f *= j.floor + (1.0 - j.floor) * std::pow(std::abs(share), j.power);
                    if (j.drift > 0.0 && std::abs(share) < 0.1) f = 0.0;
                }
                else
                    share = std::min(1.0, 2.0 * t / j.v);
                force[k] = static_cast<float>(bowing.step(j.v * share, f));
                if (f > 0.0 && counter.step(bowing.relative(), j.v * share, j.v)) slips.push_back(t);
            }
            std::ofstream(out + "/" + j.id + ".f32", std::ios::binary).write(reinterpret_cast<const char*>(force.data()), static_cast<std::streamsize>(4 * n));
            std::ofstream(out + "/" + j.id + ".slip", std::ios::binary).write(reinterpret_cast<const char*>(slips.data()), static_cast<std::streamsize>(8 * slips.size()));
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < std::atoi(argv[3]); ++i) pool.emplace_back(work);
    for (auto& t : pool) t.join();
}
