/**
 * S311: Gleitphasen je Periode an der IC-Vorlage der Klasse 3 (Bogen und Saite).
 *
 * Die Vorlage bleibt unveraendert: `Bogen.cpp` wird eingebunden, ein Makro schiebt sich vor den Aufruf von `reibung` und
 * schreibt mit, wann die Saite gleitet. Helmholtz = genau eine Gleitphase je Periode (0,9 bis 1,1 im Mittel).
 *
 *   <exe> tasten   jede Taste bei Expression 0 / 0,5 / 1 mit der Kraft der Vorlage
 *   <exe> fenster  leere Saiten: Kraftreihe 0,05 bis 16 N im Raster 2^(1/4) bei den drei Bogengeschwindigkeiten
 *
 * Bauen: 2026-12-26_S311_gleitphasen_bau.bat <ziel.exe>
 */
#include "gemeinsam/Reibung.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace probe
{
struct Spur
{
    std::vector<char> gleitet;
};
thread_local Spur* spur = nullptr;

double gezaehlt(double vh, double vb, double fb, double z, double muS, bool& haftet, double& letzte)
{
    const double f = ic::reibung(vh, vb, fb, z, muS, haftet, letzte);
    if (spur != nullptr) spur->gleitet.push_back(haftet ? 0 : 1);
    return f;
}
}  // namespace probe

#define reibung ::probe::gezaehlt
#include "klassen/03_bogen_saite/Bogen.cpp"
#undef reibung

namespace
{
using namespace ic;
using namespace ic::bogen;

constexpr int kRate = 48000;

struct Ergebnis
{
    double phasen = 0.0;   ///< Gleitphasen je Periode (Phasen kuerzer als 1 % der Periode zaehlen nicht)
    double haften = 0.0;
    double cent = 9999.0;  ///< Messung des Kerns
    double rmsDb = -300.0;
};

double hzVon(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

Ergebnis miss(const StreichSpiel& s, int note, double e, double kraft, double dauer)
{
    probe::Spur spur;
    probe::spur = &spur;
    StreichAnschlag a;
    a.kette = {{0.0, note, hzVon(note)}};
    a.expression = e;
    a.haltenS = dauer;
    a.kraftN = kraft;
    a.rate = kRate;
    StreichMessung m;
    std::vector<float> t;
    rechneStreichTon(s, a, t, static_cast<std::int64_t>(dauer * kRate), &m);
    probe::spur = nullptr;
    Ergebnis r;
    r.haften = m.haftAnteil;
    if (m.schwingt && m.spielHz > 0.0) r.cent = 1200.0 * std::log2(m.spielHz / hzVon(note));
    // zweite Haelfte des Tons
    const double periode = 2.0 * kRate / hzVon(note);  // die Vorlage rechnet doppelt abgetastet
    const std::size_t ab = spur.gleitet.size() / 2;
    int phasen = 0, lang = 0;
    for (std::size_t i = ab; i < spur.gleitet.size(); ++i)
    {
        if (spur.gleitet[i] != 0)
            ++lang;
        else
        {
            if (lang > 0.01 * periode) ++phasen;
            lang = 0;
        }
    }
    r.phasen = phasen * periode / static_cast<double>(spur.gleitet.size() - ab);
    double p = 0.0;
    for (std::size_t i = t.size() / 2; i < t.size() * 9 / 10; ++i) p += static_cast<double>(t[i]) * t[i];
    r.rmsDb = 10.0 * std::log10(p / (0.4 * static_cast<double>(t.size())) + 1e-30);
    return r;
}

template <class F>
void parallel(std::size_t n, F f)
{
    std::atomic<std::size_t> naechster{0};
    std::vector<std::thread> faeden;
    for (int k = 0; k < 12; ++k)
        faeden.emplace_back([&] {
            for (std::size_t i = naechster++; i < n; i = naechster++) f(i);
        });
    for (std::thread& t : faeden) t.join();
}

bool helmholtz(const Ergebnis& r) { return r.phasen > 0.9 && r.phasen < 1.1 && std::abs(r.cent) < 50.0; }

}  // namespace

int main(int argc, char** argv)
{
    const std::string was = argc > 1 ? argv[1] : "";
    const std::vector<StreichSpiel> spiele = {baueVorgabeVioline(), baueVorgabeViola(), baueVorgabeCello(), baueVorgabeKontrabass()};
    if (was == "tasten")
    {
        for (const StreichSpiel& s : spiele)
        {
            const int n = s.noteMax - s.noteMin + 1;
            std::vector<Ergebnis> z(static_cast<std::size_t>(3 * n));
            parallel(z.size(), [&](std::size_t i) { z[i] = miss(s, s.noteMin + static_cast<int>(i / 3), 0.5 * static_cast<double>(i % 3), 0.0, 1.0); });
            std::printf("\n## %s\nTaste | je Expression 0 / 0,5 / 1: Gleitphasen je Periode, Haftanteil, Cent\n", s.name.c_str());
            int gut[3] = {0, 0, 0};
            for (int k = 0; k < n; ++k)
            {
                std::printf("%d", s.noteMin + k);
                for (int j = 0; j < 3; ++j)
                {
                    const Ergebnis& r = z[static_cast<std::size_t>(3 * k + j)];
                    std::printf(" | %.2f %.2f %+.0f", r.phasen, r.haften, r.cent);
                    if (helmholtz(r)) ++gut[j];
                }
                std::printf("\n");
            }
            std::printf("Helmholtz: %d / %d / %d von %d Tasten\n", gut[0], gut[1], gut[2], n);
        }
        return 0;
    }
    if (was == "fenster")
    {
        std::vector<double> kraft;
        for (double f = 0.05; f <= 16.5; f *= std::exp2(0.25)) kraft.push_back(f);
        const int leer[4][4] = {{55, 62, 69, 76}, {48, 55, 62, 69}, {36, 43, 50, 57}, {28, 33, 38, 43}};
        for (std::size_t k = 0; k < spiele.size(); ++k)
        {
            const std::size_t nk = kraft.size();
            std::vector<Ergebnis> z(12 * nk);
            std::vector<Ergebnis> heute(12);
            const double dauer = k < 2 ? 1.0 : 1.6;
            parallel(z.size() + 12, [&](std::size_t i) {
                const std::size_t fall = i < z.size() ? i / nk : i - z.size();
                const double e = 0.5 * static_cast<double>(fall % 3);
                if (i < z.size())
                    z[i] = miss(spiele[k], leer[k][fall / 3], e, kraft[i % nk], dauer);
                else
                    heute[fall] = miss(spiele[k], leer[k][fall / 3], e, 0.0, dauer);
            });
            std::printf("\n## %s, leere Saiten: laengster Lauf mit Helmholtz (N), Pegel dort gegen heute\n", spiele[k].name.c_str());
            for (std::size_t fall = 0; fall < 12; ++fall)
            {
                std::size_t best = 0, bestAb = 0, lauf = 0;
                for (std::size_t j = 0; j < nk; ++j)
                {
                    lauf = helmholtz(z[fall * nk + j]) ? lauf + 1 : 0;
                    if (lauf > best) best = lauf, bestAb = j + 1 - lauf;
                }
                std::printf("Saite %d e %.1f: heute %.2f Phasen", leer[k][fall / 3], 0.5 * static_cast<double>(fall % 3), heute[fall].phasen);
                if (best > 0)
                {
                    const Ergebnis& m = z[fall * nk + bestAb + best / 2];
                    std::printf(" | Fenster %.2f bis %.2f N (%zu Punkte), Mitte: Haften %.2f, %+.1f Cent, Pegel %+.1f dB gegen heute\n", kraft[bestAb],
                                kraft[bestAb + best - 1], best, m.haften, m.cent, m.rmsDb - heute[fall].rmsDb);
                }
                else
                    std::printf(" | kein Fenster bis 16 N\n");
            }
        }
        return 0;
    }
    std::printf("Aufruf: <exe> tasten|fenster\n");
    return 2;
}
