// S331 (38-7b): jet and time step of the library (`woodwind/AirJet`, `FlutePipe`) against the test bench, at 96 and at 48 kHz, and how long they take.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S331_kern_vergleich.cpp <out.exe>
//   <out.exe> bench <inst> <list> <keys>                     held tones at pp, mf, ff without noise: library at 96 kHz against the bench, library at 48 against 96 kHz
//   <out.exe> register <inst> <list> <keys> <seeds> <noise>  the registers at both rates; <noise> as in 2027-01-01_S331_atem_floeten.cpp: key=value,...
//   <out.exe> rates <inst> <list> <keys>                     the sound outside at 48 and 96 kHz against 192 kHz: pitch, partials, what lies between them
//   <out.exe> time <inst> <list>                             one second of tone on one thread, with noise and fluctuation
// inst: flute, alto, shakuhachi, recorder, organ (list - for the organ)
#define BREATH_MAIN breathMain
#include "2027-01-01_S331_atem_floeten.cpp"
#undef BREATH_MAIN

#include "InstrumentModels/woodwind/AirJet.hpp"
#include "InstrumentModels/woodwind/FlutePipe.hpp"

namespace
{
/// The filter of a voice at a rate: from the library where it has the instrument, else that of the bench.
std::shared_ptr<const woodwind::PipeFilter> filterOf(const std::string& inst, const Voice& v, int rate)
{
    if (inst == "flute" || inst == "alto" || inst == "shakuhachi")
    {
        const woodwind::Flute f = inst == "flute" ? woodwind::flute() : inst == "alto" ? woodwind::altoFlute() : woodwind::shakuhachi();
        return std::make_shared<const woodwind::PipeFilter>(woodwind::flutePipeFilter(f, *woodwind::fingeringFor(f, v.key), kAir, rate));
    }
    if (v.bore.divided) return v.bore.divided;
    auto f = std::make_shared<woodwind::PipeFilter>();
    f->rate = rate;
    f->density = kAir.density;
    f->end.zc = v.bore.zc;
    f->end.reflection = v.bore.reflection;
    f->end.stream = StreamFilter({&f->end.reflection});
    return f;
}

/// The flow in the mouth; with `outside` the pressure at 1 m instead.
std::vector<double> libraryTone(const Voice& v, const std::shared_ptr<const woodwind::PipeFilter>& filter, double strength, Breath a, double massPerCent, bool outside = false)
{
    const int rate = filter->rate;
    const std::size_t perMs = static_cast<std::size_t>(rate / 1000), count = static_cast<std::size_t>(a.seconds * rate), every = rate > 50000 ? 2 : 1;
    const Mouth m = mouthOf(v.player(strength).setup);
    woodwind::JetRun run({m.area, m.mass / kAir.density}, kAir, woodwind::Pipe(filter));
    if (a.periods > 0) a.rise = std::min(a.rise, a.periods / v.hz);
    std::optional<Drift> drift;
    if (a.strength > 0 || a.cent > 0) drift.emplace(a.seed, a.corner);
    RandomSequence random(std::uint64_t{a.seed} | std::uint64_t{1} << 32);
    double share = 0, jump0 = 0, jump1 = 0;
    const auto moveTo = [&](double t, std::size_t samples) {
        const Hold h = v.player(strength + (drift ? a.strength * drift->scale * drift->y2 : 0.0));
        const double x = std::clamp(t / a.rise, 0.0, 1.0);
        share = shareOf(h);
        woodwind::AirJet j{std::sqrt(2 * h.pressure / kAir.density * x * x * (3 - 2 * x)), h.setup.h, h.setup.w, 0, h.setup.drive};
        j.aim = h.setup.y0 / woodwind::halfWidthAtEdge(j);
        run.move(j, 1 - massPerCent * (drift ? a.cent * drift->scale * drift->y1 : 0.0), samples);
    };
    moveTo(0, 0);
    std::optional<JetNoise> noise;
    if (a.force > 0) noise.emplace(rate / static_cast<int>(every), a.q, a.k / v.player(strength).setup.w);
    std::vector<double> out;
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        if (i % perMs == 0)
        {
            if (drift) drift->step();
            moveTo(static_cast<double>(i + perMs) / rate, perMs);
        }
        if (noise && i % every == 0)
        {
            noise->setVelocity(run.jetVelocity());
            jump0 = jump1;
            jump1 = a.force * share * 0.5 * kAir.density * run.jetVelocity() * run.jetVelocity() * noise->step(random);
        }
        const double wave = run.step(every == 2 && i % 2 == 0 ? 0.5 * (jump0 + jump1) : jump1);
        out.push_back(outside ? wave : run.mouthFlow());
    }
    return outside ? woodwind::soundOutside(*filter, out) : out;
}

Sound heard(const std::vector<double>& x, int rate, double hz) { return listen(x, x.size(), rate, 0.55 * hz, hz < 200 ? 0.3 : 0.16); }
bool right(const Sound& s, double hz) { return s.level > 0 && std::abs(cents(s.hz, hz)) < 90 && s.aside < -15; }
constexpr double kStrengths[] = {0, 0.5, 1};

/// Voices at a rate; recorder and organ move by the logarithm of the pressure and sound at one strength.
std::vector<Voice> voicesAt(const Job& j, int rate)
{
    gSet["rate"] = rate;
    return voices(j);
}
std::size_t strengthsOf(const std::string& inst) { return inst == "recorder" || inst == "organ" ? 1 : 3; }
double strengthOf(const std::string& inst, std::size_t i) { return strengthsOf(inst) == 1 ? 0.0 : kStrengths[i]; }

void bench(const Job& j)
{
    // the players of the bench read the rate when they are called: first everything at 96 kHz
    const std::vector<Voice> v = voicesAt(j, 96000);
    const std::size_t n = strengthsOf(j.inst);
    struct Row { Sound bench, lib, half; };
    std::vector<Row> r(v.size() * n);
    parallel(r.size(), [&](std::size_t i) {
        const Voice& a = v[i / n];
        const double s = strengthOf(j.inst, i % n);
        Breath b;
        b.rise = 0.1, b.periods = 70, b.seconds = 1.0;
        Breath c = b;
        c.rise = std::min(c.rise, c.periods / a.hz), c.periods = 0;
        r[i].bench = heard(breathe(a.player, a.bore, s, c, 0), 96000, a.hz);
        r[i].lib = heard(libraryTone(a, filterOf(j.inst, a, 96000), s, b, 0), 96000, a.hz);
    });
    const std::vector<Voice> low = voicesAt(j, 48000);
    parallel(r.size(), [&](std::size_t i) {
        Breath b;
        b.rise = 0.1, b.periods = 70, b.seconds = 1.0;
        r[i].half = heard(libraryTone(low[i / n], filterOf(j.inst, low[i / n], 48000), strengthOf(j.inst, i % n), b, 0), 48000, v[i / n].hz);
    });
    for (std::size_t s = 0; s < n; ++s)
    {
        std::printf("  library minus bench, strength %.1f, median over the keys: ", strengthOf(j.inst, s));
        for (int h = 0; h < 6; ++h)
        {
            std::vector<double> d;
            for (std::size_t i = s; i < r.size(); i += n)
                if (right(r[i].lib, v[i / n].hz) && right(r[i].bench, v[i / n].hz)) d.push_back(r[i].lib.h[h] - r[i].bench.h[h]);
            std::sort(d.begin(), d.end());
            std::printf("H%d %+.1f  ", h + 1, d.empty() ? 0.0 : d[d.size() / 2]);
        }
        std::printf("dB of the flow\n");
    }
    const auto report = [&](const char* name, const auto& of) {
        std::vector<double> cent, level, partial;
        int other = 0;
        for (std::size_t i = 0; i < r.size(); ++i)
        {
            const auto [x, y] = of(r[i]);
            const double hz = v[i / n].hz;
            if (right(x, hz) != right(y, hz)) { ++other; std::printf("  %s: key %d strength %.1f: %s against %s\n", name, v[i / n].key, strengthOf(j.inst, i % n), right(x, hz) ? "right" : "wrong", right(y, hz) ? "right" : "wrong"); }
            if (!right(x, hz) || !right(y, hz)) continue;
            cent.push_back(std::abs(cents(x.hz, y.hz)));
            level.push_back(std::abs(x.level - y.level));
            double d = 0;
            for (int h = 0; h < 5; ++h)
                if (y.h[h] > -40) d = std::max(d, std::abs(x.h[h] - y.h[h]));
            partial.push_back(d);
        }
        const auto text = [](std::vector<double>& x) {
            std::sort(x.begin(), x.end());
            char a[80];
            std::snprintf(a, sizeof a, "%.2f / %.2f / %.2f", x[x.size() / 2], x[x.size() * 9 / 10], x.back());
            return std::string(a);
        };
        std::printf("%s %s: register differs %d of %zu; median / 90 %% / largest: pitch %s cents, level %s dB, partials 1-5 above -40 dB %s dB\n", j.inst.c_str(), name, other, r.size(), text(cent).c_str(),
                    text(level).c_str(), text(partial).c_str());
    };
    report("library against bench", [](const Row& x) { return std::pair{x.lib, x.bench}; });
    report("48 against 96 kHz", [](const Row& x) { return std::pair{x.half, x.lib}; });
}

/// Partials and what lies between them, below 20 kHz, of the last 0.3 s.
struct Spectrum { double hz = 0, total = 0, between = 0; std::vector<double> partial; };
Spectrum spectrumOf(const std::vector<double>& x, int rate, double hz)
{
    Spectrum s;
    s.hz = heard(x, rate, hz).hz;
    if (s.hz <= 0) return s;
    const std::size_t n = static_cast<std::size_t>(0.34 * rate) / 2 * 2;
    std::size_t size = 1;
    while (size < 2 * n) size *= 2;
    std::vector<double> w(size, 0.0);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double a = 2 * kPi * (static_cast<double>(i) + 0.5) / static_cast<double>(n);
        w[i] = x[x.size() - n + i] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a));
    }
    std::vector<Complex> f(size / 2 + 1);
    fft().forward(w, f);
    const double bin = static_cast<double>(rate) / static_cast<double>(size), half = 6.0 / 0.34;
    s.partial.assign(static_cast<std::size_t>(20000 / s.hz), 0.0);
    double inside = 0;
    for (std::size_t k = static_cast<std::size_t>(50 / bin); k * bin < 20000; ++k)
    {
        const double at = static_cast<double>(k) * bin, e = std::norm(f[k]) / static_cast<double>(n) / rate;
        const auto h = static_cast<std::size_t>(std::lround(at / s.hz));
        if (h >= 1 && h <= s.partial.size() && std::abs(at - static_cast<double>(h) * s.hz) < half) s.partial[h - 1] += e, inside += e;
        else s.between += e;
    }
    s.total = inside + s.between;
    return s;
}

void rates(const Job& j)
{
    constexpr int kRates[] = {48000, 96000, 192000};
    const std::vector<Voice> v = voicesAt(j, 96000);
    const std::size_t n = strengthsOf(j.inst);
    std::vector<Spectrum> s(v.size() * n * 3);
    parallel(s.size(), [&](std::size_t i) {
        const Voice& a = v[i / 3 / n];
        Breath b;
        b.rise = 0.05, b.seconds = 1.0;
        const int rate = kRates[i % 3];
        std::shared_ptr<const woodwind::PipeFilter> f;
        if (j.inst == "organ")
        {
            const woodwind::Flute p = woodwind::organPipe(a.key);
            f = std::make_shared<const woodwind::PipeFilter>(woodwind::flutePipeFilter(p, p.fingerings.front(), kAir, rate));
        }
        else f = filterOf(j.inst, a, rate);
        s[i] = spectrumOf(libraryTone(a, f, strengthOf(j.inst, i / 3 % n), b, 0, true), rate, a.hz);
    });
    for (std::size_t r = 0; r < 3; ++r)
    {
        std::vector<double> cent, between, band[3];
        for (std::size_t i = 0; i < v.size() * n; ++i)
        {
            const Spectrum &x = s[3 * i + r], &y = s[3 * i + 2];
            if (x.hz <= 0 || y.hz <= 0 || std::abs(cents(x.hz, y.hz)) > 60) continue;
            cent.push_back(std::abs(cents(x.hz, y.hz)));
            between.push_back(10 * std::log10(x.between / x.total));
            for (std::size_t h = 0; h < std::min(x.partial.size(), y.partial.size()); ++h)
                if (y.partial[h] > 1e-5 * y.total) band[(h + 1) * y.hz < 4000 ? 0 : (h + 1) * y.hz < 10000 ? 1 : 2].push_back(std::abs(10 * std::log10(x.partial[h] / y.partial[h])));
        }
        const auto text = [](std::vector<double>& x) {
            std::sort(x.begin(), x.end());
            char a[80];
            std::snprintf(a, sizeof a, "%.2f / %.2f / %.2f (%zu)", x.empty() ? 0 : x[x.size() / 2], x.empty() ? 0 : x[x.size() * 9 / 10], x.empty() ? 0 : x.back(), x.size());
            return std::string(a);
        };
        std::printf("%-10s %6d Hz: median / 90 %% / largest: pitch %s cents; partials above -50 dB below 4 kHz %s, to 10 kHz %s, to 20 kHz %s dB; between the partials %s dB\n", j.inst.c_str(), kRates[r], text(cent).c_str(),
                    text(band[0]).c_str(), text(band[1]).c_str(), text(band[2]).c_str(), text(between).c_str());
    }
}

void registersOf(const Job& j)
{
    for (const int rate : {96000, 48000})
    {
        const std::vector<Voice> v = voicesAt(j, rate);
        const std::size_t n = strengthsOf(j.inst);
        std::vector<std::shared_ptr<const woodwind::PipeFilter>> f(v.size());
        std::vector<double> slope(v.size() * n);
        parallel(v.size(), [&](std::size_t i) { f[i] = filterOf(j.inst, v[i], rate); });
        if (j.breath.cent > 0) parallel(slope.size(), [&](std::size_t i) { slope[i] = massPerCent(v[i / n], strengthOf(j.inst, i % n)); });
        std::vector<int> ok(slope.size() * j.seeds);
        parallel(ok.size(), [&](std::size_t i) {
            const std::size_t at = i / j.seeds;
            Breath b = j.breath;
            b.seed = 1 + 7919 * static_cast<std::uint32_t>(i % j.seeds) + 104729 * static_cast<std::uint32_t>(v[at / n].key);
            b.seconds = 1.2;
            ok[i] = right(heard(libraryTone(v[at / n], f[at / n], strengthOf(j.inst, at % n), b, slope[at]), rate, v[at / n].hz), v[at / n].hz);
        });
        std::printf("%s at %d Hz:", j.inst.c_str(), rate);
        for (std::size_t s = 0; s < n; ++s)
        {
            int good = 0;
            std::map<int, int> wrong;
            for (std::size_t i = 0; i < ok.size(); ++i)
                if (i / j.seeds % n == s) good += ok[i], wrong[v[i / j.seeds / n].key] += 1 - ok[i];
            std::printf(" strength %.1f %d of %zu", strengthOf(j.inst, s), good, v.size() * j.seeds);
            for (const auto& [key, count] : wrong)
                if (count > 0) std::printf(" %d:%d", key, count);
            std::printf(";");
        }
        std::printf("\n");
    }
}

void timeOf(const Job& j)
{
    Breath b;
    b.force = 0.05, b.far = 1, b.k = 0.16, b.q = 0.2, b.strength = 0.1, b.cent = 2, b.corner = 1, b.rise = 0.1, b.periods = 70, b.seconds = 1;
    for (const int rate : {96000, 48000})
    {
        const std::vector<Voice> v = voicesAt(j, rate);
        for (const std::size_t i : {std::size_t{0}, v.size() - 1})
        {
            const auto now = [] { return std::chrono::steady_clock::now(); };
            const auto ms = [](auto a, auto e) { return std::chrono::duration<double, std::milli>(e - a).count(); };
            auto t = now();
            const auto f = filterOf(j.inst, v[i], rate);
            const double filter = ms(t, now());
            double first = 0, best = 1e9, still = 1e9;
            Breath quiet;
            quiet.rise = 0.1, quiet.periods = 70, quiet.seconds = 1;
            const bool outside = !f->end.radiation.empty();  // the sound outside belongs to the tone; the filters of the bench have none
            for (int k = 0; k < 6; ++k)
            {
                t = now();
                (void)libraryTone(v[i], f, 0.5, b, 0.001, outside);
                const double x = ms(t, now());
                if (k == 0) first = x;
                best = std::min(best, x);
                t = now();
                (void)libraryTone(v[i], f, 0.5, quiet, 0, outside);
                still = std::min(still, ms(t, now()));
            }
            std::printf("%-10s %d Hz key %d%s: filter %.0f ms; 1 s of tone: first %.1f ms, then %.1f ms, without noise and fluctuation %.1f ms\n", j.inst.c_str(), rate, v[i].key, f->divided ? " divided" : "", filter, first,
                        best, still);
        }
    }
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    const std::string what = argv[1];
    Job j = jobOf("x|" + std::string(argv[2]) + "|x|0.5|" + (argc > 6 ? argv[6] : "keys=0"));
    j.list = argv[3];
    if (argc > 4) j.keys = static_cast<std::size_t>(std::atoi(argv[4]));
    if (argc > 5) j.seeds = static_cast<std::uint32_t>(std::atoi(argv[5]));
    if (what == "bench") bench(j);
    else if (what == "register") registersOf(j);
    else if (what == "rates") rates(j);
    else if (what == "time") timeOf(j);
    else return 2;
    return 0;
}
