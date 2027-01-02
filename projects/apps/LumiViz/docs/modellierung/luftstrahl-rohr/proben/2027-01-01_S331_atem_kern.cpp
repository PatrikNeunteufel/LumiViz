// S331 (38-7d): breath of the core `jetPipe` with its tuned curves, for the programs that measured the recordings and the test bench.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S331_atem_kern.cpp <out.exe>
//   <out.exe> render <folder> <job> [<job> ...]    tones as WAV (48 kHz, float, pressure at 1 m) and <folder>/list.tsv
// Takes the place of the bench (`breath.exe`) in 2027-01-01_S331_atem_anpassen.py check; job as there, one word with bars between its parts:
//   name | flute, alto, shakuhachi or organ | (not read) | strength 0, 0.5, 1 | key=value,...   read are keys=<n>, seeds=<n>, seconds=, lead= (silence before, which the measurement of the attack needs),
//   rise=, periods=, push=, gone= (other values of the attack than the core has)
#include "../../../../tests/common/TestSupport/JetPipeTuned.hpp"

#include "InstrumentCore/Pool.hpp"

#include <cstdint>
#include <cstdlib>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{
constexpr std::uint32_t kRate = 48000;

void writeWav(const std::string& file, const std::vector<float>& x)
{
    std::ofstream o(file, std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); };
    const auto u16 = [&](std::uint16_t v) { o.write(reinterpret_cast<const char*>(&v), 2); };
    const auto bytes = static_cast<std::uint32_t>(4 * x.size());
    o << "RIFF", u32(36 + bytes), o << "WAVEfmt ", u32(16), u16(3), u16(1), u32(kRate), u32(4 * kRate), u16(4), u16(32), o << "data", u32(bytes);
    o.write(reinterpret_cast<const char*>(x.data()), bytes);
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4 || std::string(argv[1]) != "render") return 2;
    struct Tone
    {
        std::string job, inst;
        double strength, seconds;
        int key;
        std::uint32_t seed;
        std::map<std::string, double> o;
    };
    const std::map<std::string, std::string> names = {{"flute", "flute"}, {"alto", "alto_flute"}, {"shakuhachi", "shakuhachi"}, {"organ", "pipe_organ"}};
    struct Player
    {
        wood::JetPipePerformance p;
        std::unique_ptr<wood::FlutePipes> pipes;
    };
    std::map<std::string, Player> players;
    std::vector<Tone> tones;
    for (int a = 3; a < argc; ++a)
    {
        std::vector<std::string> part;
        std::istringstream in(argv[a]);
        for (std::string x; std::getline(in, x, '|');) part.push_back(x);
        part.resize(5);
        std::map<std::string, double> o{{"keys", 8}, {"seeds", 1}, {"seconds", 3}, {"lead", 0}};
        std::istringstream options(part[4]);
        for (std::string x; std::getline(options, x, ',');)
            if (const auto e = x.find('='); e != std::string::npos) o[x.substr(0, e)] = std::atof(x.c_str() + e + 1);
        Player& w = players[part[1]];
        if (w.pipes == nullptr)
        {
            w.p = jetpipe::performance(names.at(part[1]));
            w.p.outputReference = 1.0;
            w.pipes = std::make_unique<wood::FlutePipes>(wood::pipesOf(w.p));
        }
        const auto& keys = w.p.instrument.fingerings;
        const std::size_t n = o["keys"] > 0 ? std::min(keys.size(), static_cast<std::size_t>(o["keys"])) : keys.size();
        for (std::size_t k = 0; k < n; ++k)
            for (std::uint32_t seed = 1; seed <= static_cast<std::uint32_t>(o["seeds"]); ++seed)
                tones.push_back({part[0], part[1], std::atof(part[3].c_str()), o["seconds"], keys[n < 2 ? 0 : k * (keys.size() - 1) / (n - 1)].key, seed, o});
    }
    std::vector<std::string> lines(tones.size());
    const std::string folder = argv[2];
    parallelPer(tones.size(), [&](std::size_t i) {
        const Tone& t = tones[i];
        const Player& w = players.at(t.inst);
        wood::JetPipeStroke s;
        s.rate = kRate, s.note = t.key, s.hz = 440.0 * std::exp2((t.key - 69) / 12.0), s.holdS = t.seconds, s.seed = t.seed * 7919 + static_cast<std::uint32_t>(t.key);
        s.strength.value = t.strength;
        std::vector<float> x;
        wood::JetPipePerformance p = w.p;
        if (t.o.contains("rise")) p.attackS = t.o.at("rise");
        if (t.o.contains("periods")) p.attackPeriods = t.o.at("periods");
        if (t.o.contains("push")) p.tonguePush = t.o.at("push");
        if (t.o.contains("gone")) p.tonguePushPeriods = t.o.at("gone");
        wood::computeJetPipe(p, *w.pipes, s, static_cast<Frames>(t.seconds * kRate), x);
        // not digital silence: the measurement takes the level of the room from it
        std::vector<float> before(static_cast<std::size_t>(t.o.at("lead") * kRate));
        for (std::size_t q = 0; q < before.size(); ++q) before[q] = q % 2 == 0 ? 1e-5f : -1e-5f;
        x.insert(x.begin(), before.begin(), before.end());
        const std::string file = folder + "/" + std::to_string(i) + ".wav", key = std::to_string(t.key);
        writeWav(file, x);
        const std::string dyn = t.inst == "organ" ? "x" : t.strength < 0.25 ? "pp" : t.strength < 0.75 ? "mf" : "ff";
        lines[i] = t.job + "\t" + t.inst + "\tarco\t" + dyn + "\tn\t" + file + "\t" + key + "\t" + key + "\n";
    });
    std::ofstream o(folder + "/list.tsv", std::ios::binary);
    for (const std::string& l : lines) o << l;
    return 0;
}
