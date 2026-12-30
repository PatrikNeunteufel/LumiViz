/**
 * 37-4 (S325): which form of the tube — the whole bore as a reflection of fixed length, or a sum of modes per fingering?
 *
 * Usage: 2026-12-30_S325_bauart.exe <part> <folder>
 *   export     input impedance per fingering (clarinet, tenor, alto low B) as binary for `2026-12-30_S325_modenfit.py`
 *   reference  against which wave impedance and which mass the reflection is shortest
 *   loop       reflection of 512 ... 4096 samples against the exact impedance, radiation of 256 ... 1024 samples
 *   modes      the fitted modes: accuracy, passivity, pass-through, the played tone against the loop
 *   time       computing time per sample, loading time and memory per fingering (one thread)
 *   change     change of the fingering in the running tone with mixed reflections
 * Build: 2026-12-30_S325_zeitschritt_bau.bat 2026-12-30_S325_bauart.cpp <target.exe>
 */
#include "2026-12-30_S325_zeitschritt.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>

using namespace bench;

namespace
{

std::map<std::string, std::vector<TransferPole>> readPoles(const std::string& file)
{
    std::map<std::string, std::vector<TransferPole>> m;
    std::ifstream in(file);
    std::string id;
    double re = 0.0, im = 0.0;
    while (in >> id >> re >> im)
    {
        TransferPole p;
        p.s = Complex(re, im);
        p.hz = std::abs(p.s) / (2.0 * kPi);
        p.q = -std::abs(p.s) / (2.0 * re);
        m[id].push_back(p);
    }
    return m;
}

struct PeakError
{
    double centsMax = 0.0, dbMax = 0.0;
    int missing = 0;  ///< peaks without a counterpart within a semitone
    std::string where;
};

/// Lowest six peaks as loaded by the reed.
void comparePeaks(const Case& c, const Air& air, const std::function<Complex(double)>& form, PeakError& e)
{
    const auto a = modesFromMagnitude([&](double hz) { return std::abs(loaded(inputImpedance(c.bore, hz, air), c, hz, air)); }, 60, 1800, 1.0, 6);
    const auto b = modesFromMagnitude([&](double hz) { return std::abs(loaded(form(hz), c, hz, air)); }, 60, 1800, 1.0, 6);
    for (const ImpedanceMode& m : a)
    {
        // the nearest peak; none within a semitone counts as missing
        double x = 1e300, d = 0.0;
        for (const ImpedanceMode& o : b)
            if (std::abs(cents(o.hz, m.hz)) < x) x = std::abs(cents(o.hz, m.hz)), d = std::abs(20.0 * std::log10(o.peak / m.peak));
        if (x > 100.0)
        {
            ++e.missing;
            continue;
        }
        if (x > e.centsMax) e.where = c.id;
        e.centsMax = std::max(e.centsMax, x);
        e.dbMax = std::max(e.dbMax, d);
    }
}

/// Grid over factor and mass: which reference leaves the least behind the last sample?
void reference()
{
    const Air air = airAt(26.85);
    const std::vector<Case> all = cases(air);
    std::vector<TubeResponse> t(all.size());
    parallel(all.size(), [&](std::size_t i) { t[i] = tubeResponse(all[i].bore, 48000, air, false); });
    for (const bool tenor : {false, true})
    {
        struct Hit
        {
            double factor, length, tail[2];
        };
        std::vector<Hit> hits;
        for (const double factor : {0.5, 0.7, 0.85, 1.0, 1.2, 1.4, 1.7, 2.0, 2.4, 2.8, 3.4})
            for (const double length : {0.0, 0.05, 0.075, 0.1, 0.125, 0.15, 0.175, 0.2, 0.25, 0.3, 0.4, 0.6, 1.0}) hits.push_back({factor, length, {0.0, 0.0}});
        parallel(hits.size(), [&](std::size_t k) {
            for (std::size_t i = 0; i < all.size(); ++i)
            {
                if (all[i].tenor != tenor) continue;
                const Reference r{hits[k].factor, hits[k].length * t[i].zc / air.speedOfSound};
                const TubeFilters f = filtersFrom(t[i], r, kN, 0);
                const std::size_t from[2] = {1024, 2048};
                for (int j = 0; j < 2; ++j)
                {
                    double e = 0.0;
                    for (std::size_t m = from[j]; m < 3 * kN / 4; ++m) e += f.reflection[m] * f.reflection[m];
                    hits[k].tail[j] = std::max(hits[k].tail[j], std::sqrt(e));
                }
            }
        });
        std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.tail[0] < b.tail[0]; });
        std::printf("%s: rest of the reflection behind 1024 / 2048 samples, worst fingering (mass = length * Zc / c)\n", tenor ? "tenor" : "clarinet");
        for (std::size_t i = 0; i < 8; ++i)
            std::printf("  factor %.2f, length %.3f m: %.2e  %.2e\n", hits[i].factor, hits[i].length, hits[i].tail[0], hits[i].tail[1]);
        for (const Hit& h : hits)
            if (h.factor == 1.0 && h.length == 0.0) std::printf("  plain:                        %.2e  %.2e\n", h.tail[0], h.tail[1]);
    }
}

void exportImpedance(const std::string& folder)
{
    const Air air = airAt(26.85);
    std::vector<Case> all = cases(air);
    const wood::Woodwind alto = wood::altoSaxophone();
    Bore low = wood::fingeredBore(alto, *wood::fingeringFor(alto, 50));
    low.inputVolumeM3 = 0.0;
    all.push_back({"al50", low, 0.0, Reed{}, 0.0, 50, 1, false});
    std::vector<double> hz;
    for (double f = 20.0; f < 3000.0; f += 2.0) hz.push_back(f);
    for (double f = 3000.0; f <= 20000.0; f += 8.0) hz.push_back(f);
    std::vector<std::vector<double>> z(all.size());
    parallel(all.size(), [&](std::size_t i) {
        const Air a = all[i].id == "al50" ? airAt(20.0) : air;
        const double zc = waveImpedance(all[i].bore, a);
        for (const double f : hz)
        {
            const Complex v = inputImpedance(all[i].bore, f, a) / zc;
            z[i].insert(z[i].end(), {v.real(), v.imag()});
        }
    });
    std::ofstream names(folder + "/names.txt");
    for (const Case& c : all) names << c.id << "\n";
    std::ofstream(folder + "/hz.bin", std::ios::binary).write(reinterpret_cast<const char*>(hz.data()), static_cast<std::streamsize>(hz.size() * 8));
    std::ofstream out(folder + "/z.bin", std::ios::binary);
    for (const auto& v : z) out.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size() * 8));
    std::printf("%zu fingerings, %zu frequencies\n", all.size(), hz.size());
}

void loop()
{
    const Air air = airAt(26.85);
    const std::vector<Case> all = cases(air);
    for (const bool tenor : {false, true})
    {
        std::printf("%s: reflection against the exact impedance, six peaks as loaded by the reed, all fingerings\n", tenor ? "tenor" : "clarinet");
        std::vector<Case> part;
        for (const Case& c : all)
            if (c.tenor == tenor) part.push_back(c);
        for (const int rate : {44100, 48000, 96000})
            for (const std::size_t base : {512u, 1024u, 2048u, 4096u})
            {
                const std::size_t taps = rate == 96000 ? 2 * base : base;
                std::vector<PeakError> e(part.size());
                std::vector<double> gain(part.size());
                parallel(part.size(), [&](std::size_t i) {
                    const TubeFilters f = tubeFilters(part[i].bore, rate, air, taps, 0, kN, referenceOf(tenor, part[i].bore, air));
                    comparePeaks(part[i], air, [&](double hz) { return impedanceOf(f, hz); }, e[i]);
                    for (double hz = 10.0; hz < 0.5 * rate; hz += 10.0) gain[i] = std::max(gain[i], std::abs(firResponse(f.reflection, hz, rate)));
                });
                PeakError w;
                double g = 0.0;
                for (std::size_t i = 0; i < e.size(); ++i)
                {
                    if (e[i].centsMax > w.centsMax) w.where = e[i].where;
                    w.centsMax = std::max(w.centsMax, e[i].centsMax);
                    w.dbMax = std::max(w.dbMax, e[i].dbMax);
                    w.missing += e[i].missing;
                    g = std::max(g, gain[i]);
                }
                std::printf("  %5d Hz, %4zu samples: %.2f cents, %.2f dB (%s), %d peaks missing, largest |R| %.5f\n", rate, taps, w.centsMax, w.dbMax, w.where.c_str(), w.missing, g);
            }
        // radiation: the magnitude of the FIR against the exact one, 80 Hz to 12 kHz
        for (const std::size_t taps : {256u, 512u, 1024u})
        {
            std::vector<double> worst(part.size()), at(part.size()), deep(part.size());
            parallel(part.size(), [&](std::size_t i) {
                const TubeResponse t = tubeResponse(part[i].bore, 48000, air, true);
                const TubeFilters f = filtersFrom(t, referenceOf(tenor, part[i].bore, air), 2048, taps);
                std::vector<double> exact(t.n / 2 + 1);
                double top = 0.0;
                for (std::size_t k = 34; k < 4096; ++k) exact[k] = t.radiated[k] * std::abs(1.0 + f.r[k]), top = std::max(top, exact[k]);
                for (std::size_t k = 34; k < 4096; k += 2)
                {
                    const double hz = static_cast<double>(k) * 48000.0 / static_cast<double>(t.n);
                    const double e = std::abs(20.0 * std::log10(std::abs(firResponse(f.radiation, hz, 48000)) / exact[k]));
                    if (exact[k] > 0.01 * top && e > worst[i]) worst[i] = e, at[i] = hz;
                    deep[i] = std::max(deep[i], e);
                }
            });
            const auto w = static_cast<std::size_t>(std::max_element(worst.begin(), worst.end()) - worst.begin());
            std::printf("  radiation %4zu samples: largest error %.2f dB from 100 Hz to 12 kHz within 40 dB of the largest value (%s, %.0f Hz), in the notches below %.0f dB\n",
                        taps, worst[w], part[w].id.c_str(), at[w], *std::max_element(deep.begin(), deep.end()));
        }
    }
}

double harmonicDb(const std::vector<double>& x, double f0, int k, int rate)
{
    const auto n = static_cast<std::size_t>(std::lround(std::floor(0.2 * f0) / f0 * rate));
    Complex s(0.0, 0.0);
    double wsum = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n));
        s += w * x[x.size() - n + i] * std::polar(1.0, -2.0 * kPi * f0 * k * static_cast<double>(i) / rate);
        wsum += w;
    }
    return 20.0 * std::log10(2.0 * std::abs(s) / wsum + 1e-12);
}

void modes(const std::string& folder)
{
    const Air air = airAt(26.85);
    const std::vector<Case> all = cases(air);
    for (const char* limit : {"6000", "12000"})
    {
        const auto poles = readPoles(folder + "/poles_" + limit + ".txt");
        for (const bool tenor : {false, true})
        {
            struct Row
            {
                PeakError e;
                double smallest = 0.0, pass = 0.0, hz = 0.0, db = 0.0;
                std::size_t n = 0;
                bool other = false;
            };
            std::vector<Case> part;
            for (const Case& c : all)
                if (c.tenor == tenor && poles.contains(c.id)) part.push_back(c);
            std::vector<Row> rows(part.size());
            parallel(part.size(), [&](std::size_t i) {
                const Case& c = part[i];
                Row& r = rows[i];
                const auto& pole = poles.at(c.id);
                r.n = pole.size();
                const double top = std::min(20000.0, std::atof(limit));
                const ModeSum m = fitResiduals(pole, [&](double hz) { return inputImpedance(c.bore, hz, air); }, 30.0, top, 48000, 4.0);
                const TubeFilters f = tubeFilters(c.bore, 48000, air, 4096, 0, kN, referenceOf(tenor, c.bore, air));
                comparePeaks(c, air, [&](double hz) { return m.at(hz); }, r.e);
                r.smallest = smallestRealPart(m, 20.0, 24000.0, 20.0) / f.zc;
                r.pass = m.passThrough() / f.zc;
                Play p;
                p.pressure = c.pressure;
                p.volumeM3 = c.volume;
                const Signals a = simulate(ReflectionTube(f), c.reed, p, 48000, air), b = simulate(ModalTube(m, f), c.reed, p, 48000, air);
                const Verdict va = judge(a, c.reed, 48000), vb = judge(b, c.reed, 48000);
                if (va.hz <= 0.0 || vb.hz <= 0.0 || std::abs(cents(va.hz, vb.hz)) > 100.0) r.other = true;
                else
                {
                    r.hz = std::abs(cents(vb.hz, va.hz));
                    for (int k = 1; k <= 10 && k * va.hz < 4000.0; ++k)
                    {
                        const double x = harmonicDb(a.p, va.hz, k, 48000), y = harmonicDb(b.p, vb.hz, k, 48000);
                        if (x > harmonicDb(a.p, va.hz, 1, 48000) - 40.0) r.db = std::max(r.db, std::abs(x - y));
                    }
                }
            });
            Row w;
            w.smallest = 1e300;
            std::size_t other = 0, negative = 0, from = 1000, to = 0;
            double passLow = 1e300, passHigh = -1e300;
            for (const Row& r : rows)
            {
                w.e.centsMax = std::max(w.e.centsMax, r.e.centsMax);
                w.e.dbMax = std::max(w.e.dbMax, r.e.dbMax);
                w.e.missing += r.e.missing;
                w.smallest = std::min(w.smallest, r.smallest);
                negative += r.smallest < 0.0;
                w.hz = std::max(w.hz, r.hz);
                w.db = std::max(w.db, r.db);
                other += r.other;
                from = std::min(from, r.n);
                to = std::max(to, r.n);
                passLow = std::min(passLow, r.pass);
                passHigh = std::max(passHigh, r.pass);
            }
            std::printf("up to %5s Hz, %-8s %zu-%zu modes: peaks %.2f cents %.2f dB, %d missing; smallest real part %.3f Zc, not passive at %zu of %zu; pass-through "
                        "%.2f-%.2f Zc; tone against the loop: %.2f cents, partials %.2f dB, other regime or silent at %zu\n",
                        limit, tenor ? "tenor" : "clarinet", from, to, w.e.centsMax, w.e.dbMax, w.e.missing, w.smallest, negative, rows.size(), passLow, passHigh, w.hz, w.db,
                        other);
        }
    }
}

void timing(const std::string& folder)
{
    const Air air = airAt(26.85);
    const std::vector<Case> all = cases(air);
    const auto poles = readPoles(folder + "/poles_12000.txt");
    using Clock = std::chrono::steady_clock;
    const auto ms = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
    for (const char* id : {"cl50", "cl70", "te44", "te70"})
    {
        const Case& c = *std::find_if(all.begin(), all.end(), [&](const Case& x) { return x.id == id; });
        const Reference ref = referenceOf(c.tenor, c.bore, air);
        Play p;
        p.pressure = c.pressure;
        p.volumeM3 = c.volume;
        p.seconds = 4.0;
        const auto best = [&](const auto& tube) {
            double b = 1e300;
            for (int i = 0; i < 5; ++i)
            {
                const auto t = Clock::now();
                (void)simulate(tube, c.reed, p, 48000, air);
                b = std::min(b, ms(t));
            }
            return b / 40.0;
        };
        std::printf("%s, %zu holes\n", id, c.bore.holes.size());
        for (const std::size_t n : {kN, kN / 2})
        {
            auto t0 = Clock::now();
            (void)tubeResponse(c.bore, 48000, air, false, n);
            const double z = ms(t0);
            t0 = Clock::now();
            const TubeResponse r = tubeResponse(c.bore, 48000, air, true, n);
            const double both = ms(t0);
            t0 = Clock::now();
            const TubeFilters f = filtersFrom(r, ref, 2048, 1024);
            const double filters = ms(t0);
            PeakError e;
            comparePeaks(c, air, [&](double hz) { return impedanceOf(f, hz); }, e);
            std::printf("  loading, %5zu points: impedance %.0f ms, with radiation %.0f ms, filters %.1f ms (one thread); peaks %.2f cents %.2f dB\n", n, z, both,
                        filters, e.centsMax, e.dbMax);
        }
        const TubeResponse r = tubeResponse(c.bore, 48000, air, true);
        for (const auto& [taps, radiation] : {std::pair<std::size_t, std::size_t>{1024, 512}, {2048, 512}, {2048, 1024}, {4096, 1024}})
        {
            const TubeFilters f = filtersFrom(r, ref, taps, radiation);
            std::printf("  loop %4zu + %4zu: %.2f %% of real time, %zu KiB\n", taps, radiation, best(ReflectionTube(f)), (taps + radiation) * 8 / 1024);
        }
        const TubeFilters f = filtersFrom(r, ref, 2048, 1024);
        const auto t0 = Clock::now();
        const ModeSum m = fitResiduals(poles.at(c.id), [&](double hz) { return inputImpedance(c.bore, hz, air); }, 30.0, 12000.0, 48000, 4.0);
        const double load = ms(t0);
        std::printf("  modes %3zu + 1024: %.2f %% of real time, residues %.0f ms, %zu KiB\n", m.pol.size(), best(ModalTube(m, f)), load,
                    (m.pol.size() * 32 + 1024 * 8) / 1024);
    }
}

/// Two fingerings on one history of the forward wave; the reflections mixed linearly while the finger moves. Both are at
/// most 1 against the same impedance, so every mixture is too: the change adds no energy.
class FadingTube
{
public:
    FadingTube(const TubeFilters& a, const TubeFilters& b, std::size_t from, std::size_t length)
        : m_a(a.reflection), m_b(b.reflection), m_forward(a.reflection.size()), m_zc(a.zc), m_inertance(a.inertance), m_from(from), m_length(length)
    {
        mix();
    }
    [[nodiscard]] double previous() const { return 2.0 * m_past / (1.0 - m_r0); }
    [[nodiscard]] double passThrough() const { return m_zc * (1.0 + m_r0) / (1.0 - m_r0); }
    [[nodiscard]] double inertance() const { return m_inertance; }
    double after(double u)
    {
        m_forward.push((m_past + m_zc * u) / (1.0 - m_r0));
        ++m_step;
        mix();
        const std::size_t n = m_a.size() - 1;
        double a = 0.0, b = 0.0;
        if (m_g < 1.0) a = dotProduct(m_a.data() + 1, m_forward.data(), n);
        if (m_g > 0.0) b = dotProduct(m_b.data() + 1, m_forward.data(), n);
        m_past = (1.0 - m_g) * a + m_g * b;
        return 0.0;
    }

private:
    void mix()
    {
        const double x = m_step <= m_from ? 0.0 : std::min(1.0, static_cast<double>(m_step - m_from) / static_cast<double>(m_length));
        m_g = 0.5 - 0.5 * std::cos(kPi * x);
        m_r0 = (1.0 - m_g) * m_a[0] + m_g * m_b[0];
    }
    std::vector<double> m_a, m_b;
    History m_forward;
    double m_zc, m_inertance;
    std::size_t m_from, m_length, m_step = 0;
    double m_g = 0.0, m_r0 = 0.0, m_past = 0.0;
};

void change()
{
    const Air air = airAt(26.85);
    const std::vector<Case> all = cases(air);
    const auto find = [&](const std::string& id) { return *std::find_if(all.begin(), all.end(), [&](const Case& x) { return x.id == id; }); };
    std::printf("change of the fingering in the running tone at 0.6 s, 10 ms, breath 4 ms\n");
    for (const auto& [a, b] : {std::pair<std::string, std::string>{"cl53", "cl55"}, {"cl55", "cl53"}, {"cl53", "cl65"}, {"te55", "te57"}, {"te57", "te55"}, {"te58", "te64"}})
    {
        const Case from = find(a), to = find(b);
        const Reference ref = referenceOf(from.tenor, from.bore, air);
        const TubeFilters fa = tubeFilters(from.bore, 48000, air, 2048, 0, kN, ref), fb = tubeFilters(to.bore, 48000, air, 2048, 0, kN, ref);
        Play p;
        p.pressure = from.pressure;
        p.volumeM3 = from.volume;
        p.seconds = 1.2;
        const Signals s = simulate(FadingTube(fa, fb, 28800, 480), from.reed, p, 48000, air);
        const Signals before = [&] {
            Signals x = s;
            x.p.resize(28000);
            x.gap.resize(28000);
            return x;
        }();
        const Signals alone = simulate(ReflectionTube(fb), from.reed, p, 48000, air);
        double peak = 0.0;
        for (std::size_t i = 28800; i < 33600; ++i) peak = std::max(peak, std::abs(s.p[i]));
        const Verdict v = judge(before, from.reed, 48000), w = judge(s, from.reed, 48000), x = judge(alone, from.reed, 48000);
        std::printf("  %s -> %s: %.2f Hz %.0f Pa, then %.2f Hz %.0f Pa (the second fingering alone %.2f Hz %.0f Pa), largest pressure in the change %.0f Pa\n",
                    a.c_str(), b.c_str(), v.hz, v.peak, w.hz, w.peak, x.hz, x.peak, peak);
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "", folder = argc > 2 ? argv[2] : ".";
    if (part == "export") exportImpedance(folder);
    else if (part == "reference") reference();
    else if (part == "loop") loop();
    else if (part == "modes") modes(folder);
    else if (part == "time") timing(folder);
    else if (part == "change") change();
    else
    {
        std::printf("part missing: export | reference | loop | modes | time | change\n");
        return 2;
    }
    return 0;
}
