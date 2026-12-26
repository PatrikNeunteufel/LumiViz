// S311 vor der Wahl der Reihenfolge: Messung an den IC-Vorlagen der Klassen 3, 6, 8, 9, 11 (harvest/instruments-calculation),
// nichts an der Vorlage geaendert. Muster: docs/modellierung/lippe-rohr/proben/2026-12-06_S245_ic_vorlage_messung.cpp.
// Bau: 2026-12-26_S311_bau.bat; Aufruf: <exe> <3|6|8|9|11> [zeit] - mit `zeit` nur Teil D, allein zu fahren.
//
// A  Beleg des Baus: die IC-Abdruecke (werte/abdruck_msvc.txt).
// B  Klassen 3, 8, 9: jede Taste bei Expression 0 / 0,5 / 1 (1 s gehalten, 1,2 s gerechnet): endlich, Tonhoehe dreifach
//    (Kern; YIN eng um die Taste; YIN weit ab der Oktave darunter, damit ein Registersprung nicht als richtige Periode
//    zaehlt), Lautheit BS.1770 ueber 0-1 s, Einschwingen (3 dB an den Dauerton).
// C  Spielweisen: Kette, Vibrato, Pitch; Rate 44,1 und 96 kHz an fuenf Tasten.
// D  Rechenzeit: tiefster und mittlerer Ton, das Kleinste aus drei Laeufen, ein Thread.
// Klasse 11 und 6 haben eigene Teile (Orgel ueber Clips, Becken ohne Tonhoehe).
#include "gemeinsam/Werkzeug.hpp"
#include "klassen/03_bogen_saite/Bogen.hpp"
#include "klassen/06_becken_gong/Becken.hpp"
#include "klassen/08_rohrblatt_rohr/Rohrblatt.hpp"
#include "klassen/09_luftstrahl_rohr/Luftstrahl.hpp"
#include "klassen/11_tonrad/Orgel.hpp"
#include "messung/Bausteine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <span>
#include <string>
#include <vector>

using namespace ic;

namespace
{

constexpr int kRate = 48000;
constexpr double kKein = 9999.0;
unsigned kThreads = 5;  // drei Klassen nebeneinander auf CCD2; LUMIVIZ_POOL_THREADS setzt sie
int gNur = -1;                    // nur dieses Instrument der Klasse (LUMIVIZ_IC_NUR)
bool gZeit = false;               // nur Teil D (Rechenzeit), allein zu fahren

double hzVon(int n)
{
    return 440.0 * std::exp2((n - 69) / 12.0);
}

std::string name(int n)
{
    static const char* namen[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string(namen[n % 12]) + std::to_string(n / 12 - 1);
}

long ersterNichtEndlich(const std::vector<float>& t)
{
    for (std::size_t i = 0; i < t.size(); ++i)
        if (!std::isfinite(t[i])) return static_cast<long>(i);
    return -1;
}

std::vector<double> f0Verlauf(const std::vector<float>& t, int rate, double f, double vonS, double bisS, double unten, double oben)
{
    const auto ab = static_cast<std::size_t>(vonS * rate), bis = std::min(t.size(), static_cast<std::size_t>(bisS * rate));
    if (bis <= ab + static_cast<std::size_t>(rate / 10)) return {};
    std::vector<double> x(t.begin() + static_cast<std::ptrdiff_t>(ab), t.begin() + static_cast<std::ptrdiff_t>(bis));
    const messung::Tonhoehe th = messung::tonhoehe(x, rate, std::max(18.0, f * unten), std::min(0.2 * rate, f * oben), std::max(0.04, 4.0 / f));
    std::vector<double> hz;
    for (const double h : th.hz)
        if (h > 0.0) hz.push_back(h);
    if (hz.size() < 3 || hz.size() < th.hz.size() / 2) return {};
    return hz;
}

double centMedian(std::vector<double> hz, double f)
{
    if (hz.empty()) return kKein;
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return 1200.0 * std::log2(hz[hz.size() / 2] / f);
}

struct KernAngabe
{
    double hz = 0.0;
    bool schwingt = false;
    double extra = 0.0;  ///< Klasse 3 Haftanteil, 8 Schwankung des Mundstueckdrucks, 9 Einschwingen des Kerns
};

/// Ein Instrument der Klassen 3, 8, 9 hinter einer gemeinsamen Form.
struct Instrument
{
    std::string name;
    int von = 0, bis = 0;
    std::string kennzeichen;
    /// (note, zweite Note oder 0, Expression, Halten s, Vibrato Cent, Pitch Cent, Rate, Dauer s) -> Ton
    std::function<KernAngabe(int, int, double, double, double, double, int, double, std::vector<float>&)> rechne;
};

struct Zeile
{
    long nan = -1;
    double kern = kKein, eng = kKein, weit = kKein, lufs = -300.0, spitze = 0.0, einschwingMs = 0.0, extra = 0.0;
    double ungerade = 0.0;  ///< Pegel der Teiltoene 1, 3, 5 gegen 2, 4, 6 der engen Tonhoehe in dB; stark negativ = die Oktave klingt
    bool schwingt = false;
    [[nodiscard]] bool trifft() const { return nan < 0 && schwingt && std::abs(eng) <= 10.0 && (std::abs(weit) <= 50.0 || (std::abs(weit - 1200.0) <= 50.0 && ungerade > -20.0)); }
};

Zeile messe(const Instrument& s, int note, double e, int rate)
{
    std::vector<float> t;
    const KernAngabe k = s.rechne(note, 0, e, 1.0, 0.0, 0.0, rate, 1.2, t);
    Zeile z;
    const double f = hzVon(note);
    z.nan = ersterNichtEndlich(t);
    z.schwingt = k.schwingt;
    z.extra = k.extra;
    if (k.schwingt && k.hz > 0.0) z.kern = 1200.0 * std::log2(k.hz / f);
    if (z.nan >= 0) return z;
    z.eng = centMedian(f0Verlauf(t, rate, f, 0.4, 0.95, 1.0 / 1.6, 1.6), f);
    z.weit = centMedian(f0Verlauf(t, rate, f, 0.4, 0.95, 0.45, 6.5), f);
    const std::vector<float> gehalten(t.begin(), t.begin() + rate);
    z.lufs = lautheit(gehalten, rate);
    z.spitze = spitze(t);
    const std::vector<double> d(gehalten.begin(), gehalten.end());
    z.einschwingMs = 1000.0 * messung::einschwingen(d, rate);
    if (z.eng < 1000.0)
    {
        double u = 0.0, g = 0.0;
        const double f1 = f * std::exp2(z.eng / 1200.0);
        for (int k = 1; k <= 6; ++k)
        {
            if (k * f1 > 0.45 * rate) break;
            const double a = std::pow(10.0, messung::amplitudenBei(d, rate, k * f1, {0.7}, 0.5).front() / 10.0);
            (k % 2 == 1 ? u : g) += a;
        }
        z.ungerade = 10.0 * std::log10((u + 1e-30) / (g + 1e-30));
    }
    return z;
}

double median(std::vector<double> x)
{
    if (x.empty()) return 0.0;
    std::sort(x.begin(), x.end());
    return x[x.size() / 2];
}

void messeTasten(const Instrument& s)
{
    const Stoppuhr uhr;
    std::printf("\n## %s  Umfang %d-%d (%s-%s), Kennzeichen: %s\n", s.name.c_str(), s.von, s.bis, name(s.von).c_str(), name(s.bis).c_str(),
                s.kennzeichen.c_str());
    std::printf("Taste | je Expression 0 / 0,5 / 1: Kern Cent, YIN eng, YIN weit, LUFS, Einschwingen ms, extra, ungerade gegen gerade Teiltoene dB, ok\n");
    const auto n = static_cast<std::size_t>(s.bis - s.von + 1);
    static const double e[3] = {0.0, 0.5, 1.0};
    std::vector<std::vector<Zeile>> alle(n, std::vector<Zeile>(3));
    parallelJe(n * 3, [&](std::size_t i) { alle[i / 3][i % 3] = messe(s, s.von + static_cast<int>(i / 3), e[i % 3], kRate); }, kThreads);
    int nan = 0, still = 0, ok = 0, register_ = 0, verstimmt = 0;
    for (std::size_t k = 0; k < n; ++k)
    {
        const int note = s.von + static_cast<int>(k);
        std::printf("%d %s", note, name(note).c_str());
        for (int j = 0; j < 3; ++j)
        {
            const Zeile& z = alle[k][static_cast<std::size_t>(j)];
            if (z.nan >= 0)
            {
                ++nan;
                std::printf("\t| NaN ab %.0f ms", 1000.0 * static_cast<double>(z.nan) / kRate);
                continue;
        }
            std::printf("\t| %+.0f %+.0f %+.0f %.1f %.0f %.2f %+.0f %s", z.kern, z.eng, z.weit, z.lufs, z.einschwingMs, z.extra, z.ungerade, z.trifft() ? "ok" : "--");
            if (z.trifft())
                ++ok;
            else if (!z.schwingt)
                ++still;
            else if (std::abs(z.weit) > 300.0 || std::abs(z.eng) > 300.0)
                ++register_;
            else
                ++verstimmt;
        }
        std::printf("\n");
    }
    std::printf("Summe von %zu: trifft (10 Cent) %d; nicht endlich %d; schwingt nicht (Kern) %d; andere Periode %d; verstimmt %d\n", 3 * n, ok, nan, still,
                register_, verstimmt);
    for (int j = 0; j < 3; ++j)
    {
        double lo = 1e9, hi = -1e9, sprung = 0.0;
        int wo = 0, tasten = 0;
        std::vector<double> ein;
        double vor = kKein;
        for (std::size_t k = 0; k < n; ++k)
        {
            const Zeile& z = alle[k][static_cast<std::size_t>(j)];
            if (z.nan >= 0 || !z.schwingt)
            {
                vor = kKein;
                continue;
        }
            ++tasten;
            lo = std::min(lo, z.lufs);
            hi = std::max(hi, z.lufs);
            ein.push_back(z.einschwingMs);
            if (vor < 1000.0 && std::abs(z.lufs - vor) > sprung)
            {
                sprung = std::abs(z.lufs - vor);
                wo = s.von + static_cast<int>(k);
            }
            vor = z.lufs;
        }
        if (tasten > 0)
            std::printf("Expression %.1f: %d Tasten klingen; Spanne %.1f LU (%.1f ... %.1f); groesster Sprung %.1f LU vor %s; Einschwingen Median %.0f ms\n",
                        e[j], tasten, hi - lo, lo, hi, sprung, name(wo).c_str(), median(ein));
    }
    double dLo = 1e9, dHi = -1e9;
    std::vector<double> dyn;
    for (const auto& z : alle)
        if (z[0].nan < 0 && z[2].nan < 0 && z[0].schwingt && z[2].schwingt)
        {
            dyn.push_back(z[2].lufs - z[0].lufs);
            dLo = std::min(dLo, dyn.back());
            dHi = std::max(dHi, dyn.back());
        }
    if (!dyn.empty()) std::printf("Dynamik 0 -> 1 je Taste: %.1f ... %.1f LU, Median %.1f\n", dLo, dHi, median(dyn));
    std::printf("Laufzeit Teil B: %.1f s auf %u Threads\n", uhr.sekunden(), kThreads);
}

void messeSpielweisen(const Instrument& s, bool mitPitch)
{
    const int mitte = (s.von + s.bis) / 2;
    std::vector<float> t;
    // Kette: eine Quinte hoeher ab 0,6 s
    for (const int abstand : {2, 7})
    {
        s.rechne(mitte, mitte + abstand, 0.5, 1.2, 0.0, 0.0, kRate, 1.4, t);
        const double f = hzVon(mitte + abstand);
        std::printf("C Kette %s -> %s: endlich %d, zweite Note eng %+.0f, weit %+.0f Cent\n", name(mitte).c_str(), name(mitte + abstand).c_str(),
                    ersterNichtEndlich(t) < 0, centMedian(f0Verlauf(t, kRate, f, 0.8, 1.15, 1.0 / 1.6, 1.6), f),
                    centMedian(f0Verlauf(t, kRate, f, 0.8, 1.15, 0.45, 6.5), f));
    }
    const double f = hzVon(mitte);
    for (const double tiefe : {0.0, 30.0})
    {
        s.rechne(mitte, 0, 0.5, 2.0, tiefe, 0.0, kRate, 2.2, t);
        std::vector<double> hz = f0Verlauf(t, kRate, f, 0.7, 1.9, 1.0 / 1.6, 1.6);
        if (hz.size() < 20)
        {
            std::printf("C Vibrato verlangt %.0f Cent an %s: keine Tonhoehe\n", tiefe, name(mitte).c_str());
            continue;
        }
        std::sort(hz.begin(), hz.end());
        const double halb = 600.0 * std::log2(hz[hz.size() * 95 / 100] / hz[hz.size() * 5 / 100]);
        std::printf("C Vibrato verlangt %.0f Cent an %s: halbe Spanne 5-95 %% %.1f Cent\n", tiefe, name(mitte).c_str(), halb);
    }
    if (mitPitch)
        for (const double p : {-50.0, -100.0, 100.0})
        {
            s.rechne(mitte, 0, 0.5, 1.0, 0.0, p, kRate, 1.2, t);
            std::printf("C Pitch verlangt %+.0f Cent an %s: %+.0f Cent, %.1f LUFS\n", p, name(mitte).c_str(),
                        centMedian(f0Verlauf(t, kRate, f, 0.4, 0.95, 1.0 / 1.6, 1.6), f), lautheit(t, kRate));
        }
    for (const int rate : {44100, 48000, 96000})
    {
        std::vector<Zeile> z(5);
        parallelJe(5, [&](std::size_t i) { z[i] = messe(s, s.von + static_cast<int>(i) * (s.bis - s.von) / 4, 0.5, rate); }, 5);
        std::printf("C Rate %d:", rate);
        for (std::size_t i = 0; i < 5; ++i)
            std::printf("  %s eng %+.1f weit %+.0f %.1f LUFS%s", name(s.von + static_cast<int>(i) * (s.bis - s.von) / 4).c_str(), z[i].eng, z[i].weit, z[i].lufs,
                        z[i].nan >= 0 ? " NaN" : z[i].schwingt ? "" : " schwingt nicht");
        std::printf("\n");
    }
}

void messeZeit(const Instrument& s)
{
    std::vector<float> t;
    std::printf("\n## %s\n", s.name.c_str());
    for (const int note : {s.von, (s.von + s.bis) / 2})
    {
        // zwei Laengen: die Vorbereitung je Ton getrennt von der Schleife
        const auto zeit = [&](double dauer) {
            const Stoppuhr uhr;
            s.rechne(note, 0, 0.5, dauer, 0.0, 0.0, kRate, dauer, t);
            return uhr.sekunden();
        };
        // abwechselnd, je das Kleinste: der Takt des Rechners schwankt
        double kurz = 1e9, lang = 1e9;
        for (int i = 0; i < 8; ++i)
        {
            kurz = std::min(kurz, zeit(1.0));
            lang = std::min(lang, zeit(3.0));
        }
        const double schleife = (lang - kurz) / 2.0;
        std::printf("D Rechenzeit %s: Schleife %.2f %% der Echtzeit, Vorbereitung %.0f ms je Ton\n", name(note).c_str(), 100.0 * schleife,
                    1000.0 * std::max(0.0, kurz - schleife));
    }
}

// --- Klasse 3 ------------------------------------------------------------------------------------------------

Instrument ausBogen(const bogen::StreichSpiel& s)
{
    return {s.name, s.noteMin, s.noteMax, s.kennzeichen, [s](int n, int n2, double e, double h, double vib, double pitch, int rate, double dauer, std::vector<float>& t) {
                bogen::StreichAnschlag a;
                a.kette = {{0.0, n, hzVon(n)}};
                if (n2 > 0) a.kette.push_back({0.6, n2, hzVon(n2)});
                a.expression = e;
                a.haltenS = h;
                a.vibratoCent = vib;
                a.pitchCent = pitch;
                a.rate = rate;
                if (std::getenv("LUMIVIZ_IC_KRAFT") != nullptr) a.kraftN = 0.5;  // feste Bogenkraft: ohne die Kurven je Takt
                bogen::StreichMessung m;
                rechneStreichTon(s, a, t, static_cast<std::int64_t>(dauer * rate), gZeit ? nullptr : &m);
                return KernAngabe{m.spielHz, m.schwingt, m.haftAnteil};
            }};
}

void klasse3()
{
    using namespace bogen;
    const std::vector<StreichSpiel> spiele = {baueVorgabeVioline(), baueVorgabeViola(), baueVorgabeCello(), baueVorgabeKontrabass()};
    const int probe[4] = {76, 62, 50, 40};
    for (std::size_t i = 0; i < 4; ++i)
    {
        StreichAnschlag a;
        a.kette = {{0.0, probe[i], hzVon(probe[i])}};
        a.haltenS = 0.6;
        std::vector<float> t;
        rechneStreichTon(spiele[i], a, t, 28800);
        std::printf("A Abdruck bogen_%s_m%d_mf %s\n", spiele[i].name.c_str(), probe[i], abdruck(t).c_str());
    }
    for (const StreichSpiel& s : spiele)
    {
        if (gNur >= 0 && gNur != static_cast<int>(&s - spiele.data())) continue;
        const Instrument in = ausBogen(s);
        if (gZeit)
        {
            messeZeit(in);
            continue;
        }
        messeTasten(in);
        messeSpielweisen(in, true);
        static const char* arten[] = {"Arco", "Pizzicato", "Spiccato", "Tremolo", "ColLegno"};
        const int mitte = (s.noteMin + s.noteMax) / 2;
        for (int art = 0; art < 5; ++art)
        {
            StreichAnschlag a;
            a.kette = {{0.0, mitte, hzVon(mitte)}};
            a.art = static_cast<Art>(art);
            std::vector<float> t;
            rechneStreichTon(s, a, t, static_cast<std::int64_t>(1.2 * kRate));
            std::printf("C %s an %s: %.1f LUFS, Spitze %.3f, YIN eng %+.0f Cent, endlich %d\n", arten[art], name(mitte).c_str(), lautheit(t, kRate), spitze(t),
                        centMedian(f0Verlauf(t, kRate, hzVon(mitte), 0.05, 0.6, 1.0 / 1.6, 1.6), hzVon(mitte)), ersterNichtEndlich(t) < 0);
        }
    }
}

// --- Klasse 8 ------------------------------------------------------------------------------------------------

void klasse8()
{
    using namespace rohrblatt;
    const std::vector<RohrblattSpiel> spiele = {baueVorgabeKlarinette(), baueVorgabeSopransaxophon(), baueVorgabeAltsaxophon(), baueVorgabeTenorsaxophon(),
                                                baueVorgabeOboe()};
    for (const auto& [i, note] : {std::pair<std::size_t, int>{0, 60}, {2, 70}})
    {
        RohrblattAnschlag a;
        a.kette = {{0.0, note, hzVon(note)}};
        a.haltenS = 0.6;
        std::vector<float> t;
        rechneRohrblattTon(spiele[i], a, t, 28800);
        std::printf("A Abdruck rohrblatt_%s_m%d_mf %s\n", spiele[i].name.c_str(), note, abdruck(t).c_str());
    }
    for (const RohrblattSpiel& s : spiele)
    {
        if (gNur >= 0 && gNur != static_cast<int>(&s - spiele.data())) continue;
        if (!s.spielbar)
        {
            std::printf("\n## %s: nicht spielbar (%s)\n", s.name.c_str(), s.grund.c_str());
            continue;
        }
        const Instrument in{s.name, s.noteMin, s.noteMax, s.kennzeichen,
                            [s](int n, int n2, double e, double h, double vib, double pitch, int rate, double dauer, std::vector<float>& t) {
                                RohrblattAnschlag a;
                                a.kette = {{0.0, n, hzVon(n)}};
                                if (n2 > 0) a.kette.push_back({0.6, n2, hzVon(n2)});
                                a.expression = e;
                                a.haltenS = h;
                                a.vibratoCent = vib;
                                a.pitchCent = pitch;
                                a.rate = rate;
                                RohrblattMessung m;
                                rechneRohrblattTon(s, a, t, static_cast<std::int64_t>(dauer * rate), gZeit ? nullptr : &m);
                                return KernAngabe{m.spielHz, m.schwingt, m.schwankung};
                            }};
        if (gZeit)
        {
            messeZeit(in);
            continue;
        }
        messeTasten(in);
        messeSpielweisen(in, true);
    }
}

// --- Klasse 9 ------------------------------------------------------------------------------------------------

void klasse9()
{
    using namespace luftstrahl;
    const std::vector<StrahlSpiel> spiele = {baueVorgabeBlockfloete(), baueVorgabeLabialpfeife(), baueVorgabeShakuhachi(), baueVorgabeQuerfloete()};
    for (const auto& [i, note] : {std::pair<std::size_t, int>{0, 74}, {1, 60}})
    {
        StrahlAnschlag a;
        a.kette = {{0.0, note, hzVon(note)}};
        a.haltenS = 0.6;
        std::vector<float> t;
        rechneStrahlTon(spiele[i], a, t, 28800);
        std::printf("A Abdruck luftstrahl_%s_m%d_mf %s\n", spiele[i].name.c_str(), note, abdruck(t).c_str());
    }
    for (const StrahlSpiel& s : spiele)
    {
        if (gNur >= 0 && gNur != static_cast<int>(&s - spiele.data())) continue;
        if (!s.spielbar)
        {
            std::printf("\n## %s: nicht spielbar (%s)\n", s.name.c_str(), s.grund.c_str());
            continue;
        }
        const Instrument in{s.name, s.noteMin, s.noteMax, s.kennzeichen,
                            [s](int n, int n2, double e, double h, double vib, double, int rate, double dauer, std::vector<float>& t) {
                                StrahlAnschlag a;
                                a.kette = {{0.0, n, hzVon(n)}};
                                if (n2 > 0) a.kette.push_back({0.6, n2, hzVon(n2)});
                                a.expression = e;
                                a.haltenS = h;
                                a.vibratoCent = vib;
                                a.rate = rate;
                                StrahlMessung m;
                                rechneStrahlTon(s, a, t, static_cast<std::int64_t>(dauer * rate), gZeit ? nullptr : &m);
                                return KernAngabe{m.spielHz, m.schwingt, m.einschwingS};
                            }};
        if (gZeit)
        {
            messeZeit(in);
            continue;
        }
        messeTasten(in);
        messeSpielweisen(in, false);
    }
}

// --- Klasse 11 -----------------------------------------------------------------------------------------------

double orgelLufs(const tonrad::OrgelSpiel& s, const std::vector<int>& noten, double schweller, double sekunden, std::vector<float>& t)
{
    std::vector<tonrad::OrgelNote> n;
    for (const int m : noten) n.push_back({0.0, sekunden, m, 0.7});
    tonrad::OrgelSpur spur;
    spur.schweller = schweller;
    rechneOrgel(s, n, spur, t, static_cast<std::int64_t>(sekunden * kRate));
    return ersterNichtEndlich(t) < 0 ? lautheit(t, kRate) : -999.0;
}

void klasse11()
{
    using namespace tonrad;
    const std::vector<OrgelSpiel> spiele = {baueVorgabeOrgel(), baueVorgabeHausorgel()};
    {
        std::vector<float> t;
        rechneOrgel(spiele[0], {{0.0, 1.0, 60, 0.7}, {0.0, 1.0, 64, 0.7}, {0.0, 1.0, 67, 0.7}}, OrgelSpur{}, t, 28800);
        std::printf("A Abdruck tonrad_Orgel_C-Dur %s\n", abdruck(t).c_str());
    }
    double cMax = 0.0;
    for (int taste = 1; taste <= 61; ++taste) cMax = std::max(cMax, std::abs(1200.0 * std::log2(radHz(radFuer(taste, 2)) / hzVon(taste + 35))));
    std::printf("B groesste Abweichung der Raeder am 8' von der gleichstufigen Stimmung: %.2f Cent\n", cMax);
    for (const OrgelSpiel& s : spiele)
    {
        const Stoppuhr uhr;
        std::vector<float> t;
        if (!gZeit)
        {
            std::printf("\n## %s  Tasten 36-96, 2,5 s, Schweller 0,7\n", s.name.c_str());
            std::printf("Taste | LUFS mit Rotary | ohne Rotary | nur 8' mit | nur 8' ohne | YIN nur 8' ohne Rotary (Cent)\n");
            OrgelSpiel ohne = s;
            ohne.rotary = false;
            OrgelSpiel acht = s;
            acht.register_ = {0, 0, 8, 0, 0, 0, 0, 0, 0};
            acht.perkussion = false;
            acht.scanner = Scanner::Aus;
            OrgelSpiel achtOhne = acht;
            achtOhne.rotary = false;
            const OrgelSpiel* fassung[4] = {&s, &ohne, &acht, &achtOhne};
            std::vector<std::array<double, 5>> z(61);
            parallelJe(61 * 4, [&](std::size_t i) {
                std::vector<float> t;
                const int note = 36 + static_cast<int>(i / 4);
                z[i / 4][i % 4] = orgelLufs(*fassung[i % 4], {note}, 0.7, 2.5, t);
                if (i % 4 == 3) z[i / 4][4] = centMedian(f0Verlauf(t, kRate, hzVon(note), 0.3, 1.2, 0.45, 4.5), hzVon(note));
            }, kThreads);
            for (std::size_t k = 0; k < 61; ++k)
                std::printf("%d %s\t%.1f\t%.1f\t%.1f\t%.1f\t%+.1f\n", 36 + static_cast<int>(k), name(36 + static_cast<int>(k)).c_str(), z[k][0], z[k][1], z[k][2], z[k][3],
                            z[k][4]);
            static const char* was[4] = {"mit Rotary", "ohne Rotary", "nur 8' mit", "nur 8' ohne"};
            for (std::size_t j = 0; j < 4; ++j)
            {
                double lo = 1e9, hi = -1e9, sprung = 0.0;
                for (std::size_t k = 0; k < 61; ++k)
                {
                    lo = std::min(lo, z[k][j]);
                    hi = std::max(hi, z[k][j]);
                    if (k > 0) sprung = std::max(sprung, std::abs(z[k][j] - z[k - 1][j]));
                }
                std::printf("%s: Spanne %.1f LU (%.1f ... %.1f), groesster Sprung %.1f LU\n", was[j], hi - lo, lo, hi, sprung);
            }
            for (const double sch : {0.0, 0.25, 0.5, 0.75, 1.0})
            {
                const double akkord = orgelLufs(s, {60, 64, 67}, sch, 2.5, t);
                const double sp = spitze(t);
                std::printf("Schweller %.2f, C-Dur: %.1f LUFS, Spitze %.3f\n", sch, akkord, sp);
            }
            OrgelSpiel voll = ohne;
            voll.register_ = {8, 8, 8, 8, 8, 8, 8, 8, 8};
            for (const double sch : {0.5, 1.0})
            {
                const double l = orgelLufs(voll, {36, 48, 60, 64, 67, 72, 76, 79}, sch, 1.0, t);
                const double sp = spitze(t);
                std::printf("888888888, acht Tasten, Schweller %.1f: %.1f LUFS, Spitze %.3f, Spitze/Effektivwert %.1f dB\n", sch, l, sp, 20.0 * std::log10(sp / rms(t)));
            }
            continue;
        }
        std::printf("\n## %s\n", s.name.c_str());
        for (const std::size_t zahl : {std::size_t{1}, std::size_t{10}})
        {
            std::vector<int> noten;
            for (std::size_t i = 0; i < zahl; ++i) noten.push_back(48 + 4 * static_cast<int>(i));
            double best = 1e9;
            for (int i = 0; i < 3; ++i)
            {
                const Stoppuhr u;
                orgelLufs(s, noten, 0.7, 2.0, t);
                best = std::min(best, u.sekunden());
            }
            std::printf("D Rechenzeit %zu Tasten zugleich: %.2f %% der Echtzeit\n", zahl, 50.0 * best);
        }
        {
            // ein Clip mit 400 Noten nacheinander, 20 s: haengt die Zeit an der Zahl der Noten?
            std::vector<OrgelNote> n;
            for (int i = 0; i < 400; ++i) n.push_back({0.05 * i, 0.05 * i + 0.045, 48 + i % 36, 0.7});
            const Stoppuhr u;
            rechneOrgel(s, n, OrgelSpur{}, t, 20 * kRate);
            std::printf("D Rechenzeit Clip 20 s mit 400 Noten nacheinander: %.2f %% der Echtzeit\n", 5.0 * u.sekunden());
        }
    }
    // Rotor: Zeit bis 90 % des Wegs
    {
        OrgelSpur spur;
        spur.rotarySchnell = {{1.0, true}, {8.0, false}};
        std::vector<float> t;
        OrgelMessung m;
        rechneOrgel(spiele[0], std::vector<OrgelNote>{OrgelNote{0.0, 15.0, 60, 0.7}}, spur, t, 15 * kRate, kRate, &m);
        const double lang = 48.0, schnell = 400.0;
        double hoch = -1.0, aus = -1.0;
        for (std::size_t i = 0; i < m.hornUpm.size(); ++i)
        {
            const double z = 0.01 * static_cast<double>(i);
            if (hoch < 0.0 && z > 1.0 && m.hornUpm[i] > lang + 0.9 * (schnell - lang)) hoch = z - 1.0;
            if (aus < 0.0 && z > 8.0 && m.hornUpm[i] < schnell - 0.9 * (schnell - lang)) aus = z - 8.0;
        }
        std::printf("\nC Horn: 90 %% des Hochlaufs nach %.2f s, des Auslaufs nach %.2f s\n", hoch, aus);
    }
}

// --- Klasse 6 ------------------------------------------------------------------------------------------------

/// Schwerpunkt der Terzpegel (Leistung) zwischen von und bis.
double schwerpunkt(const std::vector<float>& t, double von, double bis)
{
    // ohne FFT: Nulldurchgangsrate waere zu grob; Leistung der ersten Differenz gegen das Signal gibt den quadratischen Schwerpunkt
    double p = 0.0, d = 0.0;
    for (auto i = static_cast<std::size_t>(von * kRate) + 1; i < std::min(t.size(), static_cast<std::size_t>(bis * kRate)); ++i)
    {
        p += static_cast<double>(t[i]) * t[i];
        const double x = static_cast<double>(t[i]) - t[i - 1];
        d += x * x;
    }
    return p > 0.0 ? kRate / 3.141592653589793 * std::asin(std::min(1.0, 0.5 * std::sqrt(d / p))) : 0.0;
}

void klasse6()
{
    using namespace becken;
    using Bau = BeckenSpiel (*)();
    const std::vector<std::pair<const char*, Bau>> baue = {{"Tamtam", baueVorgabeTamtam}, {"Gong", baueVorgabeGong}, {"Crash", baueVorgabeCrash},
                                                           {"China", baueVorgabeChina},   {"Splash", baueVorgabeSplash}, {"Ride", baueVorgabeRide},
                                                           {"Hi-Hat", baueVorgabeHihat}};
    std::vector<BeckenSpiel> spiele(baue.size());
    std::vector<double> vorab(baue.size());
    for (std::size_t i = 0; i < baue.size(); ++i)
    {
        const Stoppuhr u;
        spiele[i] = baue[i].second();
        vorab[i] = u.sekunden();
    }
    {
        BeckenAnschlag a;
        a.staerke = 0.8;
        std::vector<float> t;
        rechneBeckenTon(spiele[2], a, t, 9600);
        std::printf("A Abdruck becken_Crash_e80 %s\n", abdruck(t).c_str());
    }
    if (gZeit)
    {
        for (std::size_t i = 0; i < spiele.size(); ++i)
        {
            BeckenAnschlag a;
            std::vector<float> t;
            const Stoppuhr u;
            rechneBeckenTon(spiele[i], a, t, kRate);
            std::printf("D %s: 1 s Ton in %.2f s, Vorabrechnung %.2f s\n", baue[i].first, u.sekunden(), vorab[i]);
        }
        return;
    }
    const Stoppuhr uhr;
    constexpr double kDauer = 3.0;
    struct Fall
    {
        double lufs = -300.0, spitze = 0.0, t60 = -1.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
        long nan = -1;
        BeckenMessung m;
    };
    std::vector<Fall> faelle(spiele.size() * 9);
    parallelJe(faelle.size(), [&](std::size_t i) {
        Fall& f = faelle[i];
        BeckenAnschlag a;
        a.staerke = 0.5 * static_cast<double>(i % 3);
        a.stelle = static_cast<Stelle>((i / 3) % 3);
        std::vector<float> t;
        rechneBeckenTon(spiele[i / 9], a, t, static_cast<std::int64_t>(kDauer * kRate), &f.m);
        f.nan = ersterNichtEndlich(t);
        if (f.nan >= 0) return;
        f.lufs = lautheit(t, kRate);
        f.spitze = spitze(t);
        f.s1 = schwerpunkt(t, 0.0, 0.05);
        f.s2 = schwerpunkt(t, 0.2, 0.3);
        f.s3 = schwerpunkt(t, 1.0, 1.2);
        const std::vector<double> b = dbJeBlock(t, kRate, 0.05);
        const double top = *std::max_element(b.begin(), b.end());
        for (std::size_t j = 0; j < b.size(); ++j)
            if (b[j] > top - 60.0) f.t60 = 0.05 * static_cast<double>(j + 1);
    }, kThreads);
    for (std::size_t k = 0; k < spiele.size(); ++k)
    {
        const BeckenSpiel& s = spiele[k];
        std::printf("\n## %s  Moden %zu, tiefste %.1f Hz, hoechste %.0f Hz, Kopplungen %zu, Vorabrechnung %.2f s\n", baue[k].first, s.kopplung->moden.size(),
                    s.kopplung->moden.front().hz, s.kopplung->moden.back().hz, s.kopplung->h.size(), vorab[k]);
        static const char* wo[3] = {"Flaeche", "Kuppe", "Rand"};
        for (std::size_t j = 0; j < 9; ++j)
        {
            const Fall& f = faelle[9 * k + j];
            if (f.nan >= 0)
            {
                std::printf("%s Staerke %.1f: NaN ab %.1f ms\n", wo[j / 3], 0.5 * static_cast<double>(j % 3), 1000.0 * static_cast<double>(f.nan) / kRate);
                continue;
            }
            std::printf("%s Staerke %.1f: %.1f LUFS, Spitze %.3f, -60 dB nach %.2f s%s, Schwerpunkt %.0f / %.0f / %.0f Hz (0-50 ms, 200-300 ms, 1-1,2 s), "
                        "Kontakt %.2f ms, Kraft %.0f N\n",
                        wo[j / 3], 0.5 * static_cast<double>(j % 3), f.lufs, f.spitze, f.t60, f.t60 >= kDauer - 0.06 ? " (Fenster zu Ende)" : "", f.s1, f.s2, f.s3,
                        1000.0 * f.m.kontaktS, f.m.kraftSpitzeN);
        }
        // Konvergenz des Kontakts und des Tons ueber die Rate
        for (const int rate : {48000, 96000, 192000})
        {
            BeckenAnschlag a;
            a.staerke = 1.0;
            a.rate = rate;
            std::vector<float> t;
            BeckenMessung m;
            rechneBeckenTon(s, a, t, rate / 5, &m);
            std::printf("Rate %d, ff: Kontakt %.3f ms, Kraft %.0f N, Effektivwert 50-200 ms %.2f dB, endlich %d\n", rate, 1000.0 * m.kontaktS, m.kraftSpitzeN,
                        dB(rms(std::span<const float>(t).subspan(static_cast<std::size_t>(rate / 20), static_cast<std::size_t>(rate * 3 / 20 - rate / 100)))),
                        ersterNichtEndlich(t) < 0);
        }
    }
    std::printf("\nLaufzeit: %.1f s\n", uhr.sekunden());
}

}  // namespace

int main(int argc, char** argv)
{
    const int k = argc > 1 ? std::atoi(argv[1]) : 0;
    gZeit = argc > 2 && std::string(argv[2]) == "zeit";
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS")) kThreads = static_cast<unsigned>(std::max(1, std::atoi(n)));
    if (const char* n = std::getenv("LUMIVIZ_IC_NUR")) gNur = std::atoi(n);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const Stoppuhr uhr;
    switch (k)
    {
    case 3: klasse3(); break;
    case 6: klasse6(); break;
    case 8: klasse8(); break;
    case 9: klasse9(); break;
    case 11: klasse11(); break;
    default: std::printf("Aufruf: <exe> 3|6|8|9|11\n"); return 2;
    }
    std::printf("\nGesamtlaufzeit %.1f s\n", uhr.sekunden());
    return 0;
}
