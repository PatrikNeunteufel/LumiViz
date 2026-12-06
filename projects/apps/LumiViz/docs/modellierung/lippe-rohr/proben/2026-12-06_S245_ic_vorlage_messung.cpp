// S245 vor dem Teilplan 34m: Messung an der IC-Vorlage der Klasse 7 (harvest/instruments-calculation), nichts im Repo
// geaendert. Muster: docs/modellierung/gezupfte-saite/proben/2026-11-12_S192_ic_vorlage_messung.cpp. Bau: 2026-12-06_S245_bau.bat.
//
// A  Beleg des Baus: die drei IC-Abdruecke (werte/abdruck_msvc.txt: blech_Alphorn_m57_mf, blech_Posaune_m58_mf,
//    blech_Trompete_m70_mf).
// B  je spielbarem Instrument jede Taste bei Expression 0 / 0,5 / 1 (1 s gehalten, 1,2 s gerechnet): endlich (und ab wann
//    nicht), Tonhoehe zweifach (die Messung des Kerns, YIN unabhaengig davon 0,3–0,9 s), Lautheit BS.1770 ueber 0–1 s,
//    Spitze, Schwankung des Kesseldrucks (die Schwelle des Kerns: 0,3).
// C  Register: Spitzen der Eingangsimpedanz des Alphorns gegen die Naturtonreihe des Fis-Horns, Laenge der Bohrung.
// D  Spielweisen: Kette, Vibrato, Growl, Daempfer, Wah-Wah, Fall/Doit (endlich, Lautheit); Rechenzeit.
#include "gemeinsam/Werkzeug.hpp"
#include "klassen/07_lippe_rohr/Blech.hpp"
#include "messung/Bausteine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace ic;
using namespace ic::blech;

namespace
{

constexpr int kRate = 48000;

double hzVon(int n)
{
    return 440.0 * std::exp2((n - 69) / 12.0);
}

BlechAnschlag ton(int note, double e, double haltenS)
{
    BlechAnschlag a;
    a.kette = {{0.0, note, hzVon(note)}};
    a.expression = e;
    a.haltenS = haltenS;
    return a;
}

double yinCent(const std::vector<float>& t, int note, double vonS, double bisS)
{
    const auto ab = static_cast<std::size_t>(vonS * kRate), bis = std::min(t.size(), static_cast<std::size_t>(bisS * kRate));
    if (bis <= ab + 4800) return 1e9;
    std::vector<double> x(t.begin() + static_cast<std::ptrdiff_t>(ab), t.begin() + static_cast<std::ptrdiff_t>(bis));
    const double f = hzVon(note);
    const messung::Tonhoehe th = messung::tonhoehe(x, kRate, std::max(20.0, f / 1.6), std::min(8000.0, f * 1.6));
    std::vector<double> hz;
    for (const double h : th.hz)
        if (h > 0.0) hz.push_back(h);
    if (hz.size() < 3 || hz.size() < th.hz.size() / 2) return 1e9;
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return 1200.0 * std::log2(hz[hz.size() / 2] / f);
}

/// Index des ersten nicht endlichen Werts, -1 wenn alle endlich.
long ersterNichtEndlich(const std::vector<float>& t)
{
    for (std::size_t i = 0; i < t.size(); ++i)
        if (!std::isfinite(t[i])) return static_cast<long>(i);
    return -1;
}

struct Zeile
{
    double centKern = 1e9, centYin = 1e9, lufs = -300.0, spitze = 0.0, kessel = 0.0;
    long nan = -1;
};

Zeile messe(const BlechSpiel& s, int note, double e)
{
    const BlechAnschlag a = ton(note, e, 1.0);
    std::vector<float> t;
    BlechMessung m;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(1.2 * kRate), &m);
    Zeile z;
    z.nan = ersterNichtEndlich(t);
    z.kessel = m.kesselSchwankung;
    if (m.schwingt) z.centKern = 1200.0 * std::log2(m.spielHz / hzVon(note));
    if (z.nan < 0)
    {
        z.centYin = yinCent(t, note, 0.3, 0.9);
        const std::vector<float> gehalten(t.begin(), t.begin() + kRate);
        z.lufs = lautheit(gehalten, kRate);
        z.spitze = spitze(t);
    }
    return z;
}

const char* namen[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H"};

std::string name(int n)
{
    return std::string(namen[n % 12]) + std::to_string(n / 12 - 1);
}

double lufsVon(const BlechSpiel& s, const BlechAnschlag& a, double sekunden, long* nan = nullptr)
{
    std::vector<float> t;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(sekunden * kRate));
    const long i = ersterNichtEndlich(t);
    if (nan) *nan = i;
    return i < 0 ? lautheit(t, kRate) : -999.0;
}

}  // namespace

int main()
{
    std::vector<BlechSpiel> spiele = {baueVorgabePosaune(), baueVorgabeAlphorn(), baueVorgabeTrompete()};
    // A: Beleg des Baus (wie test_blech.cpp „Determinismus, Abdruck, Rechenzeit“)
    {
        std::vector<float> t;
        rechneBlechTon(spiele[1], ton(57, 0.5, 0.6), t, 28800);
        std::printf("A Abdruck blech_Alphorn_m57_mf %s\n", abdruck(t).c_str());
        rechneBlechTon(spiele[0], ton(58, 0.5, 0.6), t, 28800);
        std::printf("A Abdruck blech_Posaune_m58_mf %s\n", abdruck(t).c_str());
        rechneBlechTon(spiele[2], ton(70, 0.5, 0.6), t, 28800);
        std::printf("A Abdruck blech_Trompete_m70_mf %s\n", abdruck(t).c_str());
    }
    // B: jede Taste
    for (const BlechSpiel& s : spiele)
    {
        std::printf("\n## %s  Umfang %d-%d (%s-%s)  Bezug %.6g  Druck %.0f-%.0f Pa  Kessel %.2f cm3  Laenge %.3f m (+Zug %.2f)\n", s.name.c_str(),
                    s.noteMin, s.noteMax, name(s.noteMin).c_str(), name(s.noteMax).c_str(), s.ausgangBezug, s.druckMinPa, s.druckMaxPa,
                    s.kesselM3 * 1e6, s.zylinderGrundM + laenge(s.rest), s.zugMaxM);
        std::printf("note\tSchwelle Pa\t| e0: ctK ctYin LUFS kessel | e.5: ctK ctYin LUFS spitze kessel | e1: ctK ctYin LUFS kessel | NaN ab (ms)\n");
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; ++n) noten.push_back(n);
        std::vector<std::vector<Zeile>> alle(noten.size(), std::vector<Zeile>(3));
        parallelJe(noten.size() * 3, [&](std::size_t i) {
            static const double e[3] = {0.0, 0.5, 1.0};
            alle[i / 3][i % 3] = messe(s, noten[i / 3], e[i % 3]);
        }, 8);
        double minL = 1e9, maxL = -1e9, dMin = 1e9, dMax = -1e9;
        int danebenK = 0, danebenYin = 0, ohneYin = 0, stumm = 0, unendlich = 0, gesamt = 0;
        for (std::size_t k = 0; k < noten.size(); ++k)
        {
            const double ps = s.schwelleJeNote.punkte.empty() ? 0.0 : wertAn(s.schwelleJeNote, noten[k], Skala::Logarithmisch);
            std::printf("%d %s\t%.0f", noten[k], name(noten[k]).c_str(), ps);
            std::string nan;
            for (int j = 0; j < 3; ++j)
            {
                const Zeile& z = alle[k][static_cast<std::size_t>(j)];
                ++gesamt;
                if (z.nan >= 0)
                {
                    ++unendlich;
                    std::printf("\t| NaN");
                    nan += " e" + std::to_string(j) + ":" + std::to_string(static_cast<int>(z.nan * 1000.0 / kRate));
                    continue;
                }
                std::printf("\t| %+.0f %+.0f %.1f %.2f", z.centKern > 1e8 ? 9999.0 : z.centKern, z.centYin > 1e8 ? 9999.0 : z.centYin, z.lufs,
                            z.kessel);
                if (j == 1) std::printf(" %.3f", z.spitze);
                if (z.kessel < 0.3) ++stumm;
                if (z.centKern > 1e8 || std::abs(z.centKern) > 10.0) ++danebenK;
                if (z.centYin > 1e8)
                    ++ohneYin;
                else if (std::abs(z.centYin) > 10.0)
                    ++danebenYin;
            }
            std::printf("\t|%s\n", nan.c_str());
            const Zeile& m = alle[k][1];
            if (m.nan < 0 && m.lufs > -200.0)
            {
                minL = std::min(minL, m.lufs);
                maxL = std::max(maxL, m.lufs);
            }
            if (alle[k][0].nan < 0 && alle[k][2].nan < 0 && alle[k][0].lufs > -200.0 && alle[k][2].lufs > -200.0)
            {
                const double d = alle[k][2].lufs - alle[k][0].lufs;
                dMin = std::min(dMin, d);
                dMax = std::max(dMax, d);
            }
        }
        std::printf("Spanne LUFS ueber den Umfang bei 0,5: %.1f LU (%.1f … %.1f); Dynamik e0 -> e1 je Note %.1f bis %.1f LU\n", maxL - minL, minL, maxL,
                    dMin, dMax);
        std::printf("von %d Toenen: nicht endlich %d; Kessel unter 0,3 %d; ueber 10 Cent daneben: Kern %d, YIN %d (ohne YIN %d)\n", gesamt, unendlich,
                    stumm, danebenK, danebenYin, ohneYin);
    }
    // C: Register des Alphorns gegen die Naturtonreihe Fis (F#2 = 92,5 Hz als zweiter Naturton)
    {
        const BlechSpiel& al = spiele[1];
        const std::vector<double> z = registerSpitzen(al, 0.0, 800.0);
        const double f1 = hzVon(42) / 2.0;
        std::printf("\nC Alphorn: Laenge %.3f m; Spitzen der Eingangsimpedanz mit Kessel gegen n·%.2f Hz:\n", al.zylinderGrundM + laenge(al.rest), f1);
        for (std::size_t i = 0; i < z.size(); ++i)
            std::printf("  Spitze %zu: %.1f Hz, gegen %zu·f1 %+.0f Cent\n", i + 1, z[i], i + 1, 1200.0 * std::log2(z[i] / (f1 * static_cast<double>(i + 1))));
    }
    // D: Spielweisen
    {
        const BlechSpiel& p = spiele[0];
        long nan = -1;
        const double grund = lufsVon(p, ton(58, 0.5, 1.0), 1.2);
        std::printf("\nD Posaune B3 mf: %.1f LUFS\n", grund);
        BlechAnschlag k = ton(53, 0.5, 1.2);
        k.kette.push_back({0.6, 58, hzVon(58)});
        std::vector<float> t;
        BlechMessung m;
        rechneBlechTon(p, k, t, static_cast<std::int64_t>(1.4 * kRate), &m);
        std::printf("D Posaune Kette F3 -> B3: endlich %d, zweite Note %+.0f Cent (Kern)\n", ersterNichtEndlich(t) < 0,
                    m.schwingt ? 1200.0 * std::log2(m.spielHz / hzVon(58)) : 9999.0);
        BlechAnschlag v = ton(58, 0.5, 1.0);
        v.vibratoCent = 30.0;
        std::printf("D Posaune Vibrato 30 ct: %.1f LUFS\n", lufsVon(p, v, 1.2, &nan));
        BlechAnschlag g = ton(53, 0.7, 1.0);
        g.growl = true;
        std::printf("D Posaune Growl F3: %.1f LUFS (ohne %.1f)\n", lufsVon(p, g, 1.2, &nan), lufsVon(p, ton(53, 0.7, 1.0), 1.2));
        for (int d = 0; d < static_cast<int>(p.daempfer.size()); ++d)
        {
            BlechAnschlag dd = ton(58, 0.5, 1.0);
            dd.daempfer = d;
            std::printf("D Posaune Daempfer %s: %.1f LUFS\n", p.daempfer[static_cast<std::size_t>(d)].name.c_str(), lufsVon(p, dd, 1.2, &nan));
        }
        for (const Endart e : {Endart::Fall, Endart::Doit})
            for (std::size_t i = 0; i < spiele.size(); ++i)
            {
                const BlechSpiel& s = spiele[i];
                BlechAnschlag f = ton((s.noteMin + s.noteMax) / 2, 0.5, 1.0);
                f.ende = e;
                const double l = lufsVon(s, f, 1.2, &nan);  // erst rechnen: die Reihenfolge der Argumente ist nicht festgelegt
                if (nan >= 0)
                    std::printf("D %s %s %s: NaN ab %.1f ms\n", s.name.c_str(), name(f.kette.front().note).c_str(), e == Endart::Fall ? "Fall" : "Doit",
                                nan * 1000.0 / kRate);
                else
                    std::printf("D %s %s %s: %.1f LUFS\n", s.name.c_str(), name(f.kette.front().note).c_str(), e == Endart::Fall ? "Fall" : "Doit", l);
            }
        const BlechSpiel& tr = spiele[2];
        BlechAnschlag kt = ton(60, 0.5, 1.2);
        kt.kette.push_back({0.6, 62, hzVon(62)});
        rechneBlechTon(tr, kt, t, static_cast<std::int64_t>(1.4 * kRate), &m);
        std::printf("D Trompete Kette C4 -> D4: endlich %d, zweite Note %+.0f Cent (Kern)\n", ersterNichtEndlich(t) < 0,
                    m.schwingt ? 1200.0 * std::log2(m.spielHz / hzVon(62)) : 9999.0);
    }
    // Rechenzeit: tiefster Ton, 2 s, das Kleinste aus drei Laeufen
    for (const BlechSpiel& s : spiele)
    {
        std::vector<float> t;
        double best = 1e9;
        for (int i = 0; i < 3; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            rechneBlechTon(s, ton(s.noteMin, 0.5, 2.0), t, 2 * kRate);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        std::printf("Rechenzeit %s %s je Note: %.2f %% der Echtzeit\n", s.name.c_str(), name(s.noteMin).c_str(), 100.0 * best / 2.0);
    }
    return 0;
}
