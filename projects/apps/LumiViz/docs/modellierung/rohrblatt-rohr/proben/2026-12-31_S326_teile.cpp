// 37-8b: where the time of a change goes, in percent of real time (96 kHz) per part
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/DotProduct.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
template <class F> double best(F f)
{
    double b = 1e9;
    for (int i = 0; i < 15; ++i)
    {
        const auto t0 = std::chrono::steady_clock::now();
        f();
        b = std::min(b, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    return 100.0 * b;
}
int main()
{
    double sink = 0.0;
    {
        std::vector<double> x(256, 0.3), a(256, 0.1), b(256, 0.2);
        std::vector<Complex> s(129);
        std::printf("fft 256 forward %.0f ns", 1e7 * best([&] { for (int i = 0; i < 1000; ++i) fft().forward(x, s); }) / 1000.0);
        std::printf(", backward %.0f ns", 1e7 * best([&] { for (int i = 0; i < 1000; ++i) fft().backward(s, x); }) / 1000.0);
        std::printf(", dot 128 %.1f ns\n", 1e7 * best([&] { for (int i = 0; i < 1000; ++i) sink += dotProduct(a.data() + i % 64, b.data() + i % 128, 128); }) / 1000.0);
    }
    for (const char* name : {"clarinet", "tenor_saxophone", "oboe", "bassoon"})
    {
        const wood::ReedPipePerformance p = reedpipe::performance(name);
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        for (const int key : {p.noteMin + 2, p.noteMax - 1})
        {
            const auto f = pipes.at(key);
            const auto stream = [&](const StreamFilter& s) {
                return best([&] {
                    StreamFir r(s);
                    for (int i = 0; i < 96000; ++i)
                    {
                        if (s.inputs == 2) r.push({1e-3 * (i % 7), 1e-3 * (i % 5)});
                        else r.push({1e-3 * (i % 7)});
                        sink += r.next(0);
                    }
                });
            };
            const std::vector<double> wave(96000, 0.5), part(4800, 0.5);
            std::printf("%-16s %3d: end %zu parts %.2f", name, key, f->end.stream.partitions, stream(f->end.stream));
            if (f->divided) std::printf(", above %zu parts %.2f", f->divided->stream.partitions, stream(f->divided->stream));
            std::printf(", pipe %.2f", best([&] { wood::Pipe q(f, 0.5); for (int i = 0; i < 96000; ++i) sink += q.after(1e-6 * (i % 7)); }));
            std::printf(", outside 1 s %.2f, 50 ms %.3f", best([&] { sink += wood::soundOutside(*f, wave)[5]; }), best([&] { sink += wood::soundOutside(*f, part)[5]; }));
            std::printf(", making a pipe %.4f\n", best([&] { sink += wood::Pipe(f, 0.5).passThrough(); }));
        }
    }
    return sink == 1.0;
}
