// S252, 34m-6: Pianissimo nahe der Schwelle mit Zungenstoss (Herleitung §9.5; LR14 a: Faktor fuer pp vorlaeufig 1,25;
// LR16 a). Posaune 88H (1. Lage Spitzen 2, 4, 6, 8; 7. Lage Spitze 2) und Trompete (Spitzen 2, 3, 4, 6, 8).
// Je Ton und pp-Faktor 1,05 / 1,10 / 1,15 / 1,25 (mal Schwelle S im Tal der Analyse), aus der Ruhe, Lauf 6 s, Anstieg 1 ms,
// Ueberschwinger des Blasdrucks 1, 3, 6 ueber 20 ms und 3 ueber 50 ms:
//   feste Lippe (Lippenfrequenz des Tals): steht der Ton (Hub der letzten 0,3 s gegen 0,6 s davor auf 3 %), Zeit bis zum
//   dauerhaft halben Hub, dB(A) in 1 m, Ton in Cent gegen den Zielton;
//   Lippe gestellt (Sekante wie die Kennlinie, Stoss 3 ueber 20 ms): Cent, Weg der Lippe in %, dB(A), halbe Zeit.
// Bezug: der Pegel bei 3,4 * S (Lippe gestellt, 2,5 s, Stoss 3 ueber 20 ms).
// Bau: 2026-12-06_S245_bau.bat. Die Kennlinien-Probe wird in einem Namensraum eingebunden (wie umfang_trompete).
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace kl
{
#include "2026-12-07_S252_kennlinie_schleife.cpp"
}  // namespace kl
using namespace ic;
using namespace kl;

namespace
{

struct Ton
{
    std::string name;
    const Instrument* in = nullptr;
    const Filter* f = nullptr;
    std::function<Lippe(double)> lippe;
    double beta = 1.2;
    Schwelle tal;
    double laBezug = 0.0;  // dB(A) bei 3,4 S
};

struct Fest
{
    bool steht = false;
    double stetig = 0.0, halb = -1.0, la = -200.0, cent = 0.0, hubRel = 0.0;
};

constexpr double kFaktor[4] = {1.05, 1.10, 1.15, 1.25};
constexpr double kStoss[4][2] = {{1.0, 0.02}, {3.0, 0.02}, {6.0, 0.02}, {3.0, 0.05}};
constexpr double kDauer = 6.0;

std::vector<Schwelle> taeler(const Raster& r, const std::function<Lippe(double)>& lippe)
{
    std::vector<Schwelle> tal(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.002)
    {
        const Schwelle s = analyse(r, lippe(fl), fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (tal[n].pm == 0.0 || s.pm < tal[n].pm) tal[n] = s;
    }
    return tal;
}

Fest messe(const Ton& t, const s252::Lauf& e, double druck)
{
    Fest m;
    if (!e.endlich) return m;
    const double ende = static_cast<double>(e.kessel.size()) / kRate;
    const double endHub = s252::hub(e.kessel, ende - 0.3, ende);
    m.hubRel = endHub / druck;
    m.stetig = endHub / std::max(1e-9, s252::hub(e.kessel, ende - 0.9, ende - 0.6));
    const double hz = m.hubRel > 0.02 ? s252::grundton(e.fluss) : 0.0;
    if (hz <= 0.0) return m;
    m.cent = 1200.0 * std::log2(hz / t.tal.hz);
    m.steht = std::abs(m.stetig - 1.0) < 0.03 && std::abs(m.cent) < 60.0;
    m.halb = s252::halbZeit(e.kessel, hz, endHub);
    m.la = s252::schall(e.aussen, hz, ende - 0.3, ende, [&](double f) { return uebertragung(*t.in, t.f->zc, f); }).la;
    return m;
}

template <typename F> void jeTonUndFaktor(std::size_t toene, F&& f)
{
    std::vector<std::function<std::string()>> auftraege;
    for (std::size_t i = 0; i < toene; ++i)
        for (int k = 0; k < 4; ++k)
            auftraege.emplace_back([=, &f] {
                f(i, k);
                return std::string();
            });
    s252::parallel(auftraege, stderr, 2);
}

}  // namespace

int main()
{
    const Instrument p1 = posaune(0.0), p7 = posaune(1.06), tr = trompete();
    const Filter f1 = filterFuer(p1, 512, 2048), f7 = filterFuer(p7, 512, 2048), ft = filterFuer(tr, 512, 2048);
    const std::function<Lippe(double)> lp = [](double) { return Lippe{1.0 / 0.11, 12.0, 0.012, 0.141}; };
    const std::function<Lippe(double)> lt = [](double fl) { return Lippe{9.0, 20.0, 0.012, 0.592e-3 * std::pow(fl / 246.4, -0.66) * fl}; };
    const std::vector<Schwelle> t1 = taeler(rasterVon(p1), lp), t7 = taeler(rasterVon(p7), lp), tt = taeler(rasterVon(tr), lt);
    std::vector<Ton> toene;
    for (const int n : {2, 4, 6, 8}) toene.push_back({"Posaune 1. Lage, Spitze " + std::to_string(n), &p1, &f1, lp, 1.96, t1[n - 1]});
    toene.push_back({"Posaune 7. Lage, Spitze 2", &p7, &f7, lp, 1.63, t7[1]});
    for (const int n : {2, 3, 4, 6, 8}) toene.push_back({"Trompete, Spitze " + std::to_string(n), &tr, &ft, lt, 1.50, tt[n - 1]});
    const std::size_t zahl = toene.size();

    // feste Lippe, vier Stoesse
    std::vector<Fest> fest(zahl * 4 * 4);
    gAnstiegS = 0.001;
    for (int v = 0; v < 4; ++v)
    {
        gUeber = kStoss[v][0];
        gTauS = kStoss[v][1];
        jeTonUndFaktor(zahl, [&](std::size_t i, int k) {
            const Ton& t = toene[i];
            const double druck = kFaktor[k] * t.tal.pm;
            fest[(i * 4 + static_cast<std::size_t>(k)) * 4 + static_cast<std::size_t>(v)] =
                messe(t, laufW(*t.in, *t.f, t.lippe(t.tal.fl), t.tal.fl, druck, kDauer, t.beta), druck);
        });
    }
    // Lippe gestellt, Stoss 3 ueber 20 ms
    gUeber = 3.0;
    gTauS = 0.02;
    std::vector<s252::Punkt> gestellt(zahl * 4);
    std::vector<double> flGestellt(zahl * 4);
    jeTonUndFaktor(zahl, [&](std::size_t i, int k) {
        const Ton& t = toene[i];
        double fl = t.tal.fl;
        const auto lauf = [&](double x, double druck) { return laufW(*t.in, *t.f, t.lippe(x), x, druck, kDauer, t.beta); };
        const auto ueb = [&](double hz) { return uebertragung(*t.in, t.f->zc, hz); };
        gestellt[i * 4 + static_cast<std::size_t>(k)] = s252::punkt(lauf, ueb, t.tal.hz, t.tal.pm, kFaktor[k], fl, 0.3);
        flGestellt[i * 4 + static_cast<std::size_t>(k)] = fl;
    });
    // Bezug 3,4 S
    {
        std::vector<std::function<std::string()>> auftraege;
        for (std::size_t i = 0; i < zahl; ++i)
            auftraege.emplace_back([&, i] {
                Ton& t = toene[i];
                double fl = t.tal.fl;
                const auto lauf = [&](double x, double druck) { return laufW(*t.in, *t.f, t.lippe(x), x, druck, 2.5, t.beta); };
                const auto ueb = [&](double hz) { return uebertragung(*t.in, t.f->zc, hz); };
                t.laBezug = s252::punkt(lauf, ueb, t.tal.hz, t.tal.pm, 3.4, fl, 0.3).schall.la;
                return std::string();
            });
        s252::parallel(auftraege, stderr, 2);
    }

    std::printf("Pianissimo nahe der Schwelle mit Zungenstoss (Anstieg 1 ms), Lauf %.0f s aus der Ruhe.\n", kDauer);
    std::printf("fest = Lippenfrequenz des Tals; je Stoss (Ueberschwinger / Dauer): steht (j/n; a = klingt ab, w = waechst noch), halb s, dB(A), Cent\n");
    std::printf("gestellt = Lippe auf den Zielton gestellt (Stoss 3 / 20 ms): Stand, Cent, Lippe %%, dB(A), halb s; Dyn = dB(A) bei 3,4 S minus gestellt\n\n");
    for (std::size_t i = 0; i < zahl; ++i)
    {
        const Ton& t = toene[i];
        std::printf("== %s: Ton %.1f Hz, S %.0f Pa, f_L %.1f Hz, 3,4 S: %.1f dB(A)\n", t.name.c_str(), t.tal.hz, t.tal.pm, t.tal.fl, t.laBezug);
        std::printf("  mal |  1 / 20 ms             |  3 / 20 ms             |  6 / 20 ms             |  3 / 50 ms             | gestellt\n");
        for (int k = 0; k < 4; ++k)
        {
            std::printf(" %4.2f |", kFaktor[k]);
            for (int v = 0; v < 4; ++v)
            {
                const Fest& m = fest[(i * 4 + static_cast<std::size_t>(k)) * 4 + static_cast<std::size_t>(v)];
                const char st = m.steht ? 'j' : m.la < -100.0 ? 'n' : m.stetig < 1.0 ? 'a' : 'w';
                std::printf(" %c %5.2f %5.1f %+6.1f  |", st, m.halb, m.la, m.cent);
            }
            const s252::Punkt& g = gestellt[i * 4 + static_cast<std::size_t>(k)];
            std::printf(" %-14s %+5.1f  %+5.2f %%  %5.1f  %5.2f  stetig %.3f  Dyn %5.1f\n", g.stand, g.cent,
                        100.0 * std::log(flGestellt[i * 4 + static_cast<std::size_t>(k)] / t.tal.fl), g.schall.la, g.halb, g.stetig,
                        t.laBezug - g.schall.la);
        }
    }
    // Zusammenfassung je Faktor und Stoss: groesste Einschwingzeit ueber die Toene, die stehen; Zahl der stehenden Toene
    std::printf("\n== je Faktor und Stoss (feste Lippe): stehende Toene von %zu, groesste Zeit bis zum halben Hub s, Dynamik bis 3,4 S dB(A) kleinste … groesste\n", zahl);
    for (int k = 0; k < 4; ++k)
        for (int v = 0; v < 4; ++v)
        {
            int steht = 0;
            double tmax = 0.0, dmin = 1e9, dmax = -1e9;
            for (std::size_t i = 0; i < zahl; ++i)
            {
                const Fest& m = fest[(i * 4 + static_cast<std::size_t>(k)) * 4 + static_cast<std::size_t>(v)];
                if (!m.steht) continue;
                ++steht;
                tmax = std::max(tmax, m.halb);
                dmin = std::min(dmin, toene[i].laBezug - m.la);
                dmax = std::max(dmax, toene[i].laBezug - m.la);
            }
            std::printf("  %4.2f  Stoss %.0f / %2.0f ms:  %2d   %5.2f   %5.1f … %5.1f\n", kFaktor[k], kStoss[v][0], 1e3 * kStoss[v][1], steht, tmax,
                        steht ? dmin : 0.0, steht ? dmax : 0.0);
        }
    return 0;
}
