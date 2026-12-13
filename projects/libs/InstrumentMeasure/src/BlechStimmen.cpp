/**
 * @file BlechStimmen.cpp
 * @brief Messen und Stimmen am Kern `lipReed` (Herleitung im Kopf von `BlechStimmen.hpp`)
 */
#include "InstrumentMeasure/BlechStimmen.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Anblasschwelle.hpp"
#include "InstrumentMeasure/Bausteine.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <complex>
#include <functional>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <string>
#include <utility>

namespace lumi::messung
{

using kern::Komplex;
using kern::blech::BlechAnschlag;
using kern::blech::BlechInnen;
using kern::blech::BlechSpiel;
using kern::blech::BlechSteuerung;

BlechTon messeBlechTon(const BlechInnen& innen, const BlechAnschlag& a, std::int64_t frames)
{
    // IC Blech.cpp:204–225 (die Zeitpunkte wie dort: `halten` in Frames, gerundet)
    BlechTon m;
    if (frames <= 0 || a.rate <= 0 || a.kette.empty() || innen.summe.size() < static_cast<std::size_t>(frames)) return m;
    const double fs = a.rate;
    const auto halten = static_cast<std::int64_t>(std::llround(a.haltenS * fs));
    m.kesselSchwankung = innen.kesselMax > innen.kesselMin ? (innen.kesselMax - innen.kesselMin) / std::max(1.0, innen.druckMax) : 0.0;
    // die Tonhoehe im gehaltenen Teil der letzten Note
    const double ab = std::max(a.kette.back().abS + 0.1, 0.5 * a.haltenS);
    const auto von = static_cast<std::size_t>(std::clamp(ab, 0.0, a.haltenS) * fs);
    const auto bis = static_cast<std::size_t>(std::min<std::int64_t>(frames, halten));
    if (bis > von + 4800)
    {
        const std::vector<double> stueck(innen.summe.begin() + static_cast<std::ptrdiff_t>(von), innen.summe.begin() + static_cast<std::ptrdiff_t>(bis));
        const Tonhoehe th = tonhoehe(stueck, a.rate, 25.0, 2000.0);
        std::vector<double> hz;
        for (const double f : th.hz)
            if (f > 0.0) hz.push_back(f);
        if (hz.size() > th.hz.size() / 2)
        {
            std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
            m.spielHz = hz[hz.size() / 2];
            m.schwingt = true;
        }
    }
    return m;
}

BlechTon messeBlech(const BlechSpiel& spiel, const BlechAnschlag& a, std::int64_t frames, std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    kern::blech::rechneBlechTon(spiel, a, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

BlechTon messeBlechGesteuert(const BlechSpiel& spiel, const BlechAnschlag& a, const BlechSteuerung& st, std::int64_t frames,
                             std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    kern::blech::rechneBlechTonGesteuert(spiel, a, st, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
/// Gemessen wird in den letzten 0,6 s eines Laufs; ob der Ton steht, gegen das Fenster 1,2 s davor.
constexpr double kFensterS = 0.6;
/// Der hoechste Blasdruck, den das Ende der Kennlinie prueft (wie die Proben S252).
constexpr double kHoechstPa = 32000.0;

bool enthaelt(const std::vector<std::string>& namen, std::string_view name)
{
    return std::find(namen.begin(), namen.end(), name) != namen.end();
}

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

// --- Analyse an der Impedanz, die die Lippe im Kern sieht -----------------------------------------------------------

/// Ein Ort der Analyse: bei Lippenfrequenz `fl` spricht die Spitze `n` (Index in den Spitzen, ab 0) zuerst an.
struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    std::size_t n = 0;
};

struct Analyse
{
    AdmittanzRaster raster;
    std::vector<ImpedanzSpitze> spitzen;
    std::vector<Ort> orte;  ///< nach steigender Lippenfrequenz
};

Analyse analyse(const BlechSpiel& s, double zusatz, double flVon, double flBis, double bisHz)
{
    Analyse a;
    a.raster = rasterAus([&](double f) { return kern::blech::impedanzImKern(s, zusatz, f); }, 15.0, bisHz, 0.1,
                         kern::blech::impedanzImKern(s, zusatz, 0.0).real());
    a.spitzen = spitzenAus(a.raster);
    const LippeLinear l = lippeAus(s);
    for (double fl = flVon; fl < flBis; fl *= 1.002)
    {
        const Schwelle w = schwelleBei(a.raster, l, fl);
        if (w.druckPa <= 0.0 || a.spitzen.empty()) continue;
        std::size_t n = 0;
        while (n + 1 < a.spitzen.size() && a.spitzen[n + 1].hz < w.hz) ++n;
        if (a.spitzen[n].hz > w.hz) continue;
        a.orte.push_back({fl, w.druckPa, w.hz, n});
    }
    return a;
}

/// Das Tal der Spitze n: die kleinste Schwelle, an der sie zuerst anspricht.
Ort talVon(const Analyse& a, std::size_t n)
{
    Ort t;
    for (const Ort& o : a.orte)
        if (o.n == n && (t.pm == 0.0 || o.pm < t.pm)) t = o;
    return t;
}

/// Der Ort mit der kleinsten Schwelle, an dem der Ton der Spitze n an der Schwelle auf `hz` liegt (zwischen Nachbarn).
Ort aufTon(const Analyse& a, std::size_t n, double hz)
{
    Ort best;
    for (std::size_t i = 0; i + 1 < a.orte.size(); ++i)
    {
        const Ort &u = a.orte[i], &v = a.orte[i + 1];
        if (u.n != n || v.n != n || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0) continue;
        const double t = (hz - u.hz) / (v.hz - u.hz);
        const double pm = u.pm + t * (v.pm - u.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {u.fl + t * (v.fl - u.fl), pm, hz, n};
    }
    return best;
}

/// Die Spitze, deren Tal der Taste am naechsten liegt.
std::size_t naechstesTal(const Analyse& a, double ziel)
{
    std::size_t wahl = 0;
    double nah = 1e300;
    for (std::size_t n = 0; n < a.spitzen.size(); ++n)
    {
        const Ort t = talVon(a, n);
        if (t.pm <= 0.0) continue;
        const double c = std::abs(cent(t.hz, ziel));
        if (c < nah)
        {
            nah = c;
            wahl = n;
        }
    }
    return wahl;
}

// --- Messen am Lauf (wie die Proben S252: Grundton aus dem Fluss, Pegel aus den Teiltoenen) -----------------------------

/// Die komplexe Amplitude von x bei hz im Fenster [von, bis] s (Hann).
Komplex amp(const std::vector<double>& x, double hz, double von, double bis)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, von) * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    if (b <= a + 1) return {0.0, 0.0};
    Komplex s(0.0, 0.0);
    double g = 0.0;
    const double dph = 2.0 * kPi * hz / kRate;
    const Komplex dreh(std::cos(dph), -std::sin(dph));
    Komplex z(std::cos(dph * static_cast<double>(a)), -std::sin(dph * static_cast<double>(a)));
    const double dw = 2.0 * kPi / static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(dw * static_cast<double>(i - a));
        s += w * x[i] * z;
        g += w;
        z *= dreh;
    }
    return 2.0 * s / g;
}

/// Der Grundton am Ende des Laufs: staerkste Linie 25–2000 Hz (FFT ueber die letzten 2^14 Takte), ueber die Phase
/// nachgeschaerft; traegt die halbe oder drittel Frequenz mehr als 15 % der Linie, ist sie der Grundton. 0 = kein Ton.
double grundton(const std::vector<double>& x)
{
    constexpr std::size_t n = std::size_t{1} << 14;
    if (x.size() < n + 16) return 0.0;
    const double ende = static_cast<double>(x.size()) / kRate;
    std::vector<double> f(n);
    double mittel = 0.0;
    for (std::size_t i = 0; i < n; ++i) mittel += x[x.size() - n + i];
    mittel /= static_cast<double>(n);
    for (std::size_t i = 0; i < n; ++i)
        f[i] = (x[x.size() - n + i] - mittel) * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<Komplex> a(n / 2 + 1);
    kern::fft().vorwaerts(f, a);
    std::size_t best = 0;
    double hoch = 0.0;
    for (auto k = static_cast<std::size_t>(25.0 * n / kRate); k < static_cast<std::size_t>(2000.0 * n / kRate); ++k)
        if (std::abs(a[k]) > hoch)
        {
            hoch = std::abs(a[k]);
            best = k;
        }
    if (best == 0 || hoch <= 0.0) return 0.0;
    const double l = std::abs(a[best - 1]), m = std::abs(a[best]), r = std::abs(a[best + 1]);
    const double nenner = l - 2.0 * m + r;
    double hz = (static_cast<double>(best) + (nenner != 0.0 ? 0.5 * (l - r) / nenner : 0.0)) * kRate / static_cast<double>(n);
    const auto schaerfe = [&](double g) {
        for (int i = 0; i < 4; ++i)
        {
            const Komplex hinten = amp(x, g, ende - 0.15, ende), vorne = amp(x, g, ende - 0.30, ende - 0.15);
            if (std::abs(hinten) == 0.0 || std::abs(vorne) == 0.0) break;
            g += std::arg(hinten / vorne) / (2.0 * kPi * 0.15);
        }
        return g;
    };
    hz = schaerfe(hz);
    const double stark = std::abs(amp(x, hz, ende - 0.3, ende));
    for (const int teiler : {3, 2})
    {
        const double g = hz / teiler;
        if (g < 25.0) continue;
        if (std::abs(amp(x, g, ende - 0.3, ende)) > 0.15 * stark) return schaerfe(g);
    }
    return hz;
}

/// A-Bewertung in dB.
double aDb(double f)
{
    const double f2 = f * f;
    const double ra = 12194.0 * 12194.0 * f2 * f2 / ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
}

/// Der A-bewertete Pegel des abgestrahlten Drucks in 1 m (Pa) aus seinen Teiltoenen bis 12 kHz, dB re 20 µPa.
double pegelA(const std::vector<double>& p, double hz, double von, double bis)
{
    if (hz <= 0.0) return -200.0;
    double q = 0.0;
    for (int k = 1; k * hz < 12000.0; ++k)
    {
        const double a = std::abs(amp(p, k * hz, von, bis));
        q += 0.5 * a * a * std::pow(10.0, 0.1 * aDb(k * hz));
    }
    return 10.0 * std::log10(std::max(1e-30, q) / 4e-10);
}

/// Spitze–Spitze von x in [von, bis] s.
double hub(const std::vector<double>& x, double von, double bis, double* lo = nullptr)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, von) * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    double l = 1e300, h = -1e300;
    for (std::size_t i = a; i < b; ++i)
    {
        l = std::min(l, x[i]);
        h = std::max(h, x[i]);
    }
    if (lo) *lo = l;
    return b > a ? h - l : 0.0;
}

/// Zeit, ab der der Hub (Fenster von wenigstens zwei Perioden) dauerhaft ueber dem halben Endwert bleibt.
double halbZeit(const std::vector<double>& x, double hz, double endHub)
{
    const double ende = static_cast<double>(x.size()) / kRate;
    const double fenster = std::max(0.025, 2.0 / std::max(20.0, hz));
    double ab = -1.0;
    bool drueber = false;
    for (double t = 0.0; t + fenster <= ende; t += 0.5 * fenster)
    {
        const bool jetzt = hub(x, t, t + fenster) >= 0.5 * endHub;
        if (jetzt && !drueber) ab = t + 0.5 * fenster;
        drueber = jetzt;
    }
    return drueber ? ab : -1.0;
}

/// Ein Punkt im Kennfeld: ein Lauf des Kerns mit fester Lippe und festem Blasdruck, gemessen.
struct Mess
{
    bool endlich = false, steht = false, richtig = false;
    double fl = 0.0, druck = 0.0, hz = 0.0, cent = 0.0, hubRel = 0.0, la = -200.0, halb = -1.0;
};

/// Was je Taste fest steht, waehrend die Lippe gesucht wird.
struct Taste
{
    const BlechSpiel* spiel = nullptr;
    int note = 0;
    double ziel = 0.0, zusatz = 0.0, dauerS = 4.0;
};

Mess miss(const Taste& t, double fl, double druck)
{
    Mess m;
    m.fl = fl;
    m.druck = druck;
    BlechAnschlag a;
    a.kette = {{0.0, t.note, t.ziel}};
    a.expression = 0.5;
    a.haltenS = t.dauerS + 1.0;
    a.rate = kRate;
    const BlechSteuerung st{{fl / t.ziel}, {t.zusatz}, druck};
    BlechInnen innen;
    innen.kesselMerken = true;
    std::vector<float> ton;
    kern::blech::rechneBlechTonGesteuert(*t.spiel, a, st, ton, static_cast<std::int64_t>(std::llround(t.dauerS * kRate)), &innen);
    m.endlich = std::all_of(innen.kessel.begin(), innen.kessel.end(), [](double x) { return std::isfinite(x); });
    if (!m.endlich || innen.kessel.empty()) return m;
    const double ende = t.dauerS;
    const double endHub = hub(innen.kessel, ende - kFensterS, ende);
    m.hubRel = endHub / druck;
    if (m.hubRel < 0.02) return m;
    m.hz = grundton(innen.fluss);
    if (m.hz <= 0.0) return m;
    m.cent = cent(m.hz, t.ziel);
    m.richtig = std::abs(m.cent) <= 60.0;
    const double stetig = endHub / std::max(1e-9, hub(innen.kessel, ende - 3.0 * kFensterS, ende - 2.0 * kFensterS));
    m.steht = std::abs(stetig - 1.0) <= 0.03 && m.hubRel > 0.5;
    m.la = pegelA(innen.summe, m.hz, ende - kFensterS, ende);
    m.halb = halbZeit(innen.kessel, m.hz, endHub);
    return m;
}

/// Das Kennfeld der Lippenfrequenz in Schritten von 0,5 % mit dem Blasdruck `druckBei(fl)` (fest oder je Lippe; 0 = die
/// Stelle faellt aus); die beste Stelle (stehender Ton des richtigen Registers, der Taste am naechsten), dann innerhalb
/// des Paars um sie nachgeschaerft (zwei Schritte linear in Cent, nur zwischen Nachbarn mit stehendem Ton und
/// Vorzeichenwechsel).
BlechStaerkeBericht feld(const Taste& t, double flVon, double flBis, const std::function<double(double)>& druckBei, double* flBest)
{
    BlechStaerkeBericht b;
    std::vector<Mess> punkte;
    for (double fl = flVon; fl <= flBis * 1.0001; fl *= std::exp(0.005))
    {
        const double p = druckBei(fl);
        if (p > 0.0)
            punkte.push_back(miss(t, fl, p));
        else
            punkte.emplace_back();
    }
    b.laeufe = static_cast<int>(punkte.size());
    const auto gut = [](const Mess& m) { return m.endlich && m.steht && m.richtig; };
    std::ptrdiff_t ib = -1;
    for (std::size_t i = 0; i < punkte.size(); ++i)
    {
        if (!gut(punkte[i])) continue;
        ++b.stellen;
        if (std::abs(punkte[i].cent) <= 10.0) ++b.innerhalb;
        if (ib < 0 || std::abs(punkte[i].cent) < std::abs(punkte[static_cast<std::size_t>(ib)].cent)) ib = static_cast<std::ptrdiff_t>(i);
    }
    if (ib < 0) return b;
    Mess best = punkte[static_cast<std::size_t>(ib)];
    // das Paar um die beste Stelle mit Vorzeichenwechsel
    Mess u, v;
    bool paar = false;
    for (const std::ptrdiff_t j : {ib - 1, ib + 1})
    {
        if (j < 0 || j >= static_cast<std::ptrdiff_t>(punkte.size())) continue;
        const Mess& n = punkte[static_cast<std::size_t>(j)];
        if (gut(n) && (n.cent > 0.0) != (best.cent > 0.0) && std::abs(n.cent - best.cent) < 40.0)
        {
            u = j < ib ? n : best;
            v = j < ib ? best : n;
            paar = true;
            break;
        }
    }
    for (int schritt = 0; paar && schritt < 2 && std::abs(best.cent) > 0.5; ++schritt)
    {
        const double x = std::log(u.fl) + (0.0 - u.cent) * (std::log(v.fl) - std::log(u.fl)) / (v.cent - u.cent);
        const double p = druckBei(std::exp(x));
        if (p <= 0.0) break;
        const Mess m = miss(t, std::exp(x), p);
        ++b.laeufe;
        if (!gut(m)) break;
        if (std::abs(m.cent) < std::abs(best.cent)) best = m;
        if ((m.cent > 0.0) == (u.cent > 0.0))
            u = m;
        else
            v = m;
    }
    b.steht = true;
    b.druckPa = best.druck;
    b.lippe = best.fl / t.ziel;
    b.cent = best.cent;
    b.pegelDbA = best.la;
    b.halbS = best.halb;
    if (flBest) *flBest = best.fl;
    return b;
}

}  // namespace

BlechStimmung blechStimmung(const BlechSpiel& spiel, const std::vector<int>& nurTasten, std::vector<BlechTastenBericht>* bericht)
{
    // aus dem ungestimmten Spiel (die gestimmten Kurven wirken beim Stimmen nicht)
    BlechSpiel s = spiel;
    s.lippeJeNote = s.lippeJeNoteLeise = s.lippeJeNoteLaut = s.zugJeNote = s.schwelleJeNote = s.endeJeNote = kern::Kurve{};
    if (!s.vorbereitet) kern::blech::bereite(s);
    const bool modal = s.resonator == kern::blech::Resonator::Modal;
    std::vector<int> noten;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (kern::blech::spielbar(s, note) && (nurTasten.empty() || std::find(nurTasten.begin(), nurTasten.end(), note) != nurTasten.end()))
            noten.push_back(note);
    const double obenHz = kern::blech::zieltonHz(s, s.noteMax);
    const double bisHz = std::min(2500.0, 1.4 * obenHz + 60.0);
    const double lauterMal = s.ffFaktor / s.ppFaktor;
    const std::array<double, 3> mal = {s.ppFaktor, s.ppFaktor * std::sqrt(lauterMal), s.ffFaktor};  // pp, mf, ff (LR14 a)

    // Posaune: der Ton im Tal je Spitze ueber ein Gitter von Zuglagen (der Zug stimmt; Herleitung §9.2)
    constexpr int kGitter = 22;
    std::vector<std::vector<double>> talHz;
    if (s.zugMaxM > 0.0)
    {
        talHz.assign(kGitter, {});
        kern::parallelJe(kGitter, [&](std::size_t i) {
            const Analyse a = analyse(s, s.zugMaxM * static_cast<double>(i) / (kGitter - 1), 25.0, 1.2 * obenHz, bisHz);
            for (std::size_t n = 0; n < a.spitzen.size(); ++n) talHz[i].push_back(talVon(a, n).hz);
        });
    }

    std::vector<BlechTastenBericht> je(noten.size());
    kern::parallelJe(noten.size(), [&](std::size_t ni) {
        const auto start = std::chrono::steady_clock::now();
        BlechTastenBericht& r = je[ni];
        r.note = noten[ni];
        r.zielHz = kern::blech::zieltonHz(s, r.note);
        const double ziel = r.zielHz;
        const double flVon = ziel / 3.0, flBis = 1.2 * ziel;
        // 1. Zug bzw. Griff und Register
        double zusatz = 0.0;
        bool imTal = true;
        std::size_t spitze = 0;
        bool spitzeFest = false;
        if (s.zugMaxM > 0.0)
        {
            // je Spitze die Zuglage, bei der ihr Tal auf der Taste liegt; die kuerzeste gewinnt
            double zWahl = 1e300;
            for (std::size_t n = 0; n < talHz[0].size(); ++n)
                for (int i = 0; i + 1 < kGitter; ++i)
                {
                    const auto& ga = talHz[static_cast<std::size_t>(i)];
                    const auto& gb = talHz[static_cast<std::size_t>(i + 1)];
                    if (n >= ga.size() || n >= gb.size()) break;
                    const double a = ga[n], b = gb[n];
                    if (a <= 0.0 || b <= 0.0 || (a - ziel) * (b - ziel) > 0.0) continue;
                    const double z = s.zugMaxM * (i + std::log(a / ziel) / std::log(a / b)) / (kGitter - 1);
                    if (z < zWahl)
                    {
                        zWahl = z;
                        spitze = n;
                    }
                    break;
                }
            if (zWahl > 1e299)
            {
                // kein Tal traegt die Taste: der Zug am Anschlag, die Spitze, deren Tal dort am naechsten liegt
                imTal = false;
                double nah = 1e300;
                for (const int i : {0, kGitter - 1})
                    for (std::size_t n = 0; n < talHz[static_cast<std::size_t>(i)].size(); ++n)
                    {
                        const double a = talHz[static_cast<std::size_t>(i)][n];
                        if (a <= 0.0) continue;
                        if (std::abs(cent(a, ziel)) < nah)
                        {
                            nah = std::abs(cent(a, ziel));
                            spitze = n;
                            zWahl = i == 0 ? 0.0 : s.zugMaxM;
                        }
                    }
            }
            zusatz = std::clamp(zWahl, 0.0, s.zugMaxM);
            spitzeFest = true;
        }
        else if (!s.ventilM.empty())
        {
            int griff = -1;
            for (const kern::blech::Taste& k : s.tasten)
                if (k.note == r.note) griff = k.griff;
            if (griff >= 0)
                for (std::size_t k = 0; k < s.ventilM.size(); ++k)
                    if (griff & (1 << k)) zusatz += s.ventilM[k];
        }
        Analyse a = analyse(s, zusatz, flVon, flBis, bisHz);
        if (!spitzeFest) spitze = naechstesTal(a, ziel);
        if (s.zugMaxM > 0.0 && imTal)
        {
            // einmal nachgestellt: der Ton ~ 1 / (wirksame Laenge), die Laenge aus dem Tal (Probe S252)
            const Ort t = talVon(a, spitze);
            if (t.pm > 0.0)
            {
                const double ganz = static_cast<double>(spitze + 1) * kern::Luft{}.schall / (2.0 * t.hz);
                zusatz = std::clamp(zusatz + ganz * (t.hz / ziel - 1.0), 0.0, s.zugMaxM);
                a = analyse(s, zusatz, flVon, flBis, bisHz);
            }
        }
        r.zusatzM = zusatz;
        r.spitze = static_cast<int>(spitze) + 1;
        const Ort tal = talVon(a, spitze);
        Ort ort = aufTon(a, spitze, ziel);
        r.ortAufTon = ort.pm > 0.0;
        if (!r.ortAufTon) ort = tal;
        r.talCent = tal.pm > 0.0 ? cent(tal.hz, ziel) : 0.0;
        r.schwellePa = ort.pm;
        if (ort.pm <= 0.0)
        {
            r.endeGrund = "das Register spricht bei keiner Lippenfrequenz zuerst an";
            r.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            return;
        }
        // 2. das Kennfeld vom Ort bis zum Tal, je 4 % darueber hinaus (ohne Ort auf der Taste 12 % unter das Tal)
        const double talFl = tal.pm > 0.0 ? tal.fl : ort.fl;
        const double feldVon = std::min(ort.fl, talFl) * std::exp(r.ortAufTon ? -0.04 : -0.12);
        const double feldBis = std::max(ort.fl, talFl) * std::exp(0.04);
        Taste t{&s, r.note, ziel, zusatz, modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0)};
        std::array<double, 3> fl = {ort.fl, ort.fl, ort.fl};
        const auto fest = [](double p) { return [p](double) { return p; }; };
        // BS2 a: das mf mit der Schwelle an jeder Lippe (wie die Probe trompete_sw2); S der Taste ist die Schwelle an der
        // gestimmten mf-Lippe, pp und ff mit diesem S fest (der Kern kennt eine Schwelle je Taste)
        double sTaste = ort.pm;
        const LippeLinear lippe = lippeAus(s);
        r.staerke[1] = feld(t, feldVon, feldBis, [&](double x) { return mal[1] * schwelleBei(a.raster, lippe, x).druckPa; }, &fl[1]);
        if (r.staerke[1].steht) sTaste = r.staerke[1].druckPa / mal[1];
        r.schwellePa = sTaste;
        for (const std::size_t k : {std::size_t{0}, std::size_t{2}}) r.staerke[k] = feld(t, feldVon, feldBis, fest(mal[k] * sTaste), &fl[k]);
        // 3. das Ende der Kennlinie: der erste Abfall ueber dem mf (Ton haelt nicht oder der Pegel faellt um mehr als 3 dB),
        //    die Lippe wie im Ton zwischen den gestimmten Staerken
        const auto lippeBei = [&](double m) {
            const double e = std::clamp(std::log(m / mal[0]) / std::log(mal[2] / mal[0]), 0.0, 1.0);
            const auto x = [&](std::size_t k) { return r.staerke[k].steht ? fl[k] : fl[1]; };
            return e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5;
        };
        double laVor = r.staerke[1].steht ? r.staerke[1].pegelDbA : -200.0;
        double letzteGut = mal[1] * sTaste;
        r.endeGrund = "kein Ende";
        bool gefallen = false;
        for (const double m : {2.25, 2.5, 2.75, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 4.5, 5.0, 6.0, 8.0, 10.0})
        {
            if (m <= mal[1]) continue;
            if (m * sTaste > kHoechstPa) break;
            const Mess x = miss(t, lippeBei(m), m * sTaste);
            const bool haelt = x.endlich && x.hz > 0.0 && x.richtig && x.hubRel > 0.5;
            if (!haelt || (laVor > -199.0 && x.la < laVor - 3.0))
            {
                r.endeGrund = haelt ? "Pegel faellt" : "Ton haelt nicht";
                r.endeMal = m;
                gefallen = true;
                break;
            }
            laVor = x.la;
            letzteGut = m * sTaste;
        }
        r.endePa = letzteGut;
        if (!gefallen) r.endeMal = letzteGut / sTaste;
        // liegt das Ende unter ff, wird ff dort gestimmt (LR14 a, LR17 a: ff endet am ersten Abfall)
        if (gefallen && r.endePa < mal[2] * sTaste) r.staerke[2] = feld(t, feldVon, feldBis, fest(r.endePa), &fl[2]);
        r.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    });

    BlechStimmung st;
    for (kern::Kurve* k : {&st.lippe, &st.lippeLeise, &st.lippeLaut, &st.zug, &st.schwelle, &st.ende})
    {
        k->belegkraft = kern::Belegkraft::Rechnung;
        k->herkunft = "tuned through the model (34m-7d): register and slide or fingering from the threshold analysis at the impedance the "
                      "lip sees in the core, the threshold where the note at threshold lies on the key (LR14 a), the lip per strength in a map "
                      "of the lip resonance at the steady state, the end of the characteristic as its first drop; one point per key";
    }
    for (const BlechTastenBericht& r : je)
    {
        if (r.schwellePa <= 0.0) continue;
        const double mitte = r.staerke[1].steht ? r.staerke[1].lippe : (r.staerke[0].steht ? r.staerke[0].lippe : r.staerke[2].lippe);
        const auto lippe = [&](std::size_t k) { return r.staerke[k].steht ? r.staerke[k].lippe : (mitte > 0.0 ? mitte : 1.0); };
        st.lippe.punkte.push_back({r.note, lippe(1)});
        st.lippeLeise.punkte.push_back({r.note, lippe(0)});
        st.lippeLaut.punkte.push_back({r.note, lippe(2)});
        st.zug.punkte.push_back({r.note, r.zusatzM});
        st.schwelle.punkte.push_back({r.note, r.schwellePa});
        st.ende.punkte.push_back({r.note, r.endePa});
    }
    if (bericht) *bericht = std::move(je);
    return st;
}

Stimmer blechStimmer()
{
    using namespace kern::blech;
    return Stimmer{std::string(kKernName), [](const kern::Fabrik&, const kern::Werte& werte, const std::vector<std::string>& namen) {
                       GestimmteWerte aus;
                       const std::string_view alle[] = {kLippe, kLippeLeise, kLippeLaut, kZug, kSchwelle, kEnde};
                       if (std::none_of(std::begin(alle), std::end(alle), [&](std::string_view n) { return enthaelt(namen, n); })) return aus;
                       // alle sechs entstehen zusammen (die Lippe an Zuglage bzw. Griff, Schwelle und Ende der Taste)
                       const BlechStimmung st = blechStimmung(spielAus(werte));
                       const auto gib = [&](std::string_view name, const kern::Kurve& k) {
                           if (enthaelt(namen, name)) aus.emplace_back(std::string(name), k);
                       };
                       gib(kLippe, st.lippe);
                       gib(kLippeLeise, st.lippeLeise);
                       gib(kLippeLaut, st.lippeLaut);
                       gib(kZug, st.zug);
                       gib(kSchwelle, st.schwelle);
                       gib(kEnde, st.ende);
                       return aus;
                   }};
}

}  // namespace lumi::messung
