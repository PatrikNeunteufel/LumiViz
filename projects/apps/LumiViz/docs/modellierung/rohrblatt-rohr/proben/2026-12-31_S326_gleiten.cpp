// 37-7f: does the pitch glide audibly in the soft attack (RO21 a)?  glide.exe <instrument> <curves>
// Per key at mf, f, ff, hard and soft: frames of 25 ms (step 5 ms) after the onset against the held tone. A glide counts as audible when it stays
// 20 cents or more beside the held pitch for 50 ms or longer, at most 15 dB below the held level.
#define main tune_main
#include "2026-12-31_S326_ton_je_taste.cpp"
#undef main
#include "InstrumentMeasure/BuildingBlocks.hpp"

int main(int, char** v)
{
    const wood::ReedPipePerformance p = load(v[1], v[2]);
    const wood::PipeSet pipes(p.instrument, airAt(p.airC));
    const auto& f = p.instrument.fingerings;
    struct Row { double late = 0; int run = 0; bool ok = false; };
    std::vector<Row> r(6 * f.size());
    parallelPer(r.size(), [&](std::size_t i) {
        const int key = f[i / 6].key;
        const double hz = 440 * std::exp2((key - 69) / 12.0);
        wood::ReedPipeStroke a;
        a.note = key, a.hz = hz, a.holdS = 0.8, a.strength.value = 0.5 + 0.25 * static_cast<double>(i % 3), a.soft = i % 6 >= 3;
        std::vector<float> t;
        wood::computeReedPipe(p, pipes, a, 38400, t);
        const std::vector<double> x(t.begin(), t.end());
        const double window = std::max(0.025, 2.5 / hz);
        const measure::Pitch q = measure::pitch(x, 48000, 0.6 * hz, 1.7 * hz, window);
        std::vector<double> held;
        for (std::size_t k = 100; k < q.hz.size() && k < 145; ++k) if (q.hz[k] > 0) held.push_back(q.hz[k]);
        if (held.size() < 20) return;
        std::sort(held.begin(), held.end());
        const double end = held[held.size() / 2];
        const auto rms = [&](std::size_t from) {
            double e = 0;
            const auto n = static_cast<std::size_t>(window * 48000);
            for (std::size_t k = from; k < from + n && k < x.size(); ++k) e += x[k] * x[k];
            return e;
        };
        const double level = rms(24000);
        r[i].ok = true;
        int run = 0;
        for (std::size_t k = 0; k < 80 && k < q.hz.size(); ++k)
        {
            const double c = q.hz[k] > 0 ? std::abs(1200 * std::log2(q.hz[k] / end)) : 0.0;
            if (k >= 14 && k < 40) r[i].late = std::max(r[i].late, c);
            run = c >= 20 && rms(k * 240) > 0.0316 * level ? run + 1 : 0;
            r[i].run = std::max(r[i].run, run);
        }
    });
    const char* const names[] = {"hard mf", "hard f", "hard ff", "soft mf", "soft f", "soft ff"};
    for (std::size_t w = 0; w < 6; ++w)
    {
        std::vector<double> l;
        int audible = 0;
        std::string which;
        for (std::size_t i = w; i < r.size(); i += 6)
            if (r[i].ok)
            {
                l.push_back(r[i].late);
                if (r[i].run >= 10) ++audible, which += " " + std::to_string(f[i / 6].key) + "(" + std::to_string(5 * r[i].run) + "ms)";
            }
        std::sort(l.begin(), l.end());
        std::printf("%-18s %-8s n %2zu  70-200 ms: median %5.1f, 90 %% %5.1f cent | audible %d:%s\n", v[1], names[w], l.size(), l[l.size() / 2], l[l.size() * 9 / 10], audible, which.c_str());
    }
}
