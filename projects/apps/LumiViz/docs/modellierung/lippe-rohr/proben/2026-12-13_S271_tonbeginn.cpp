// S271, 34m-8 Tonbeginn (TB1 a): Einschwingen des Kerns lipReed (Rechenfassung 2, Stand ec86ca0a) gegen die Messung
// (Bericht 43). Eigenstaendige Probe: der Kern als Kopie (`…_tonbeginn_blech.cpp`, Schalter in `…_tonbeginn.hpp`), die
// uebrigen Quellen aus InstrumentCore / InstrumentModels unveraendert dazu gebaut (`…_tonbeginn_bau.bat`), die Stimmung aus
// tests/unit/UnitTests/werte/blech_ic.txt (34m-7f, Bezug 1).
//
// Aufrufe (Ausgabe TSV auf stdout):
//   zeiten <blech_ic.txt> [threads]   je spielbare Taste pp / mf / ff und Option A0 … A3b: Einschwingzeiten (Kessel und
//                                     Schall), Ton, Pegel im Dauerzustand
//   sigma <blech_ic.txt> [threads]    lineare Wachstumsrate je Taste bei 1,1 / 1,25 / 1,5 / 2,06 / 3,4 · S
//   rohr <blech_ic.txt>               Guete der Spitze der Eingangsimpedanz am gespielten Ton, Fuellzeit tau = Q/(pi f)
//   varianten <blech_ic.txt> [threads] Wachstumsrate bei geaenderten Lippenwerten (Schwelle je Variante neu gesucht)
//   schwelle <blech_ic.txt> [threads]  steht der Ton knapp unter / ueber S mit und ohne Anfangszustand der Lippe?
//   spur <blech_ic.txt> <instr> <note> <e> <option>  Kessel, Schall, Lippe je Frame (fuer Bilder)
//
// Optionen am Tonbeginn:
//   A0  heute: Blasdruck linear in 5 ms (anblasS des Kerns), Lippe in Ruhe
//   A1  Drucksprung beim Loesen: linear in 1 ms
//   A2  A1 + Ueberschwinger nach LR16 a heute: Blasdruck mal 3, linear zurueck in 20 ms
//   A3  A1 + Lippe startet ganz offen: y0 = groesste Auslenkung der Lippe im Dauerzustand von A0, v0 = 0
//   A3h A1 + Lippe startet halb so weit: y0 = 0,5 · groesste Auslenkung
//   A3b A1 + Anfangszustand nach Berjamin u. a. Tab. 2: Spalt 8 · H0 (y0 = 7 · H0), v0 = −4 m/s
#include "InstrumentModels/blech/Blech.hpp"
#include "2026-12-13_S271_tonbeginn.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::blech;

namespace
{

constexpr double kFs = 48000.0;
constexpr double kPi = std::numbers::pi;

struct Instrument
{
    std::string name;
    BlechSpiel s;
};

double ausHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

std::vector<Instrument> ladeInstrumente(const char* datei)
{
    std::vector<Instrument> in = {{"trombone", baueVorgabePosaune()}, {"alphorn", baueVorgabeAlphorn()}, {"trumpet", baueVorgabeTrompete()}};
    std::map<std::string, std::map<std::string, std::vector<NotenWert>>> k;
    std::ifstream f(datei);
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, name, welche, hex;
        int note = 0;
        z >> art >> name;
        if (art != "kurve") continue;
        z >> welche >> note >> hex;
        k[name][welche].push_back(NotenWert{note, ausHex(hex)});
    }
    for (Instrument& i : in)
    {
        const auto& m = k.at(i.name);
        i.s.lippeJeNote.punkte = m.at("lipRatio");
        i.s.lippeJeNoteLeise.punkte = m.at("lipRatioPp");
        i.s.lippeJeNoteLaut.punkte = m.at("lipRatioFf");
        i.s.zugJeNote.punkte = m.at("slideExtension");
        i.s.schwelleJeNote.punkte = m.at("blowingThreshold");
        i.s.endeJeNote.punkte = m.at("blowingEnd");
        i.s.ausgangBezug = 1.0;
    }
    return in;
}

std::vector<int> tastenVon(const BlechSpiel& s)
{
    std::vector<int> t;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
        if (spielbar(s, n)) t.push_back(n);
    return t;
}

double dauerVon(const Instrument& in, double hz) { return in.s.resonator == Resonator::Modal ? 12.0 : (hz < 300.0 ? 6.0 : 4.0); }

double schwelle(const BlechSpiel& s, int note) { return wertAn(s.schwelleJeNote, note, Skala::Logarithmisch); }

struct Lauf
{
    std::vector<double> kessel, summe, lippe;
    double druck = 0.0;
    double hz = 0.0;
    double dauer = 0.0;
};

/// Ein Lauf mit den Schaltern `tb` und Anstieg `anblasS`; druckPa > 0 setzt den Blasdruck fest.
Lauf rechne(const BlechSpiel& s0, int note, double e, double dauer, double anblasS, Tonbeginn tb, double druckPa = 0.0)
{
    BlechSpiel s = s0;
    s.anblasS = anblasS;
    BlechAnschlag a;
    a.kette = {{0.0, note, zieltonHz(s, note)}};
    a.expression = e;
    a.haltenS = dauer + 1.0;
    a.rate = static_cast<int>(kFs);
    BlechSteuerung st = steuerungAus(s, a);
    st.druckPa = druckPa;
    Lauf l;
    tb.lippe = &l.lippe;
    tonbeginn = tb;
    BlechInnen innen;
    innen.kesselMerken = true;
    std::vector<float> mono;
    const auto frames = static_cast<std::int64_t>(std::llround(dauer * kFs));
    rechneBlechTonGesteuert(s, a, st, mono, frames, &innen);
    tonbeginn = Tonbeginn{};
    l.kessel = std::move(innen.kessel);
    l.summe = std::move(innen.summe);
    l.druck = innen.druckMax;
    l.hz = zieltonHz(s, note);
    l.dauer = dauer;
    return l;
}

double hubIn(const std::vector<double>& x, double von, double bis)
{
    const auto a = static_cast<std::size_t>(std::clamp(von * kFs, 0.0, static_cast<double>(x.size())));
    const auto b = static_cast<std::size_t>(std::clamp(bis * kFs, 0.0, static_cast<double>(x.size())));
    if (b <= a) return 0.0;
    const auto [lo, hi] = std::minmax_element(x.begin() + static_cast<std::ptrdiff_t>(a), x.begin() + static_cast<std::ptrdiff_t>(b));
    return *hi - *lo;
}

struct Zeiten
{
    double halbMess = -1, halb = -1, t95 = -1, steht = -1, steht10 = -1;
};

/// halbMess: wie BlechMessung (Fenster >= 25 ms und zwei Perioden, Endwert = Hub der letzten 0,6 s, ab dann dauerhaft
/// ueber der Haelfte). Die uebrigen mit Fenster zwei Perioden, Schritt eine halbe Periode, Endwert = Median der Fenster in
/// den letzten 0,6 s: halb = ab dann dauerhaft >= 0,5; t95 = zuerst >= 0,95 (Velut); steht = ab dann dauerhaft auf ±5 %.
Zeiten zeitenVon(const std::vector<double>& x, double hz, double dauer)
{
    Zeiten z;
    {
        const double w = std::max(0.025, 2.0 / std::max(20.0, hz));
        const double end = hubIn(x, dauer - 0.6, dauer);
        bool drueber = false;
        double ab = -1.0;
        for (double t = 0.0; t + w <= dauer; t += 0.5 * w)
        {
            const bool jetzt = hubIn(x, t, t + w) >= 0.5 * end;
            if (jetzt && !drueber) ab = t + 0.5 * w;
            drueber = jetzt;
        }
        z.halbMess = drueber ? ab : -1.0;
    }
    const double w = 2.0 / hz, schritt = 0.5 / hz;
    std::vector<double> tz, hz2;
    for (double t = 0.0; t + w <= dauer; t += schritt)
    {
        tz.push_back(t + 0.5 * w);
        hz2.push_back(hubIn(x, t, t + w));
    }
    std::vector<double> letzte;
    for (std::size_t i = 0; i < tz.size(); ++i)
        if (tz[i] >= dauer - 0.6) letzte.push_back(hz2[i]);
    if (letzte.empty()) return z;
    std::nth_element(letzte.begin(), letzte.begin() + static_cast<std::ptrdiff_t>(letzte.size() / 2), letzte.end());
    const double end = letzte[letzte.size() / 2];
    if (end <= 0.0) return z;
    long unterHalb = -1, ausserhalb = -1, ausserhalb10 = -1;
    for (std::size_t i = 0; i < tz.size(); ++i)
    {
        if (hz2[i] < 0.5 * end) unterHalb = static_cast<long>(i);
        if (std::abs(hz2[i] / end - 1.0) > 0.05) ausserhalb = static_cast<long>(i);
        if (std::abs(hz2[i] / end - 1.0) > 0.10) ausserhalb10 = static_cast<long>(i);
        if (z.t95 < 0 && hz2[i] >= 0.95 * end) z.t95 = tz[i];
    }
    const auto ab = [&](long i) { return i + 1 < static_cast<long>(tz.size()) ? tz[static_cast<std::size_t>(i + 1)] : -1.0; };
    z.halb = ab(unterHalb);
    z.steht = ab(ausserhalb);
    z.steht10 = ab(ausserhalb10);
    return z;
}

/// Grundton aus den steigenden Nulldurchgaengen um den Mittelwert in [von, bis].
double grundton(const std::vector<double>& x, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kFs), b = std::min(x.size(), static_cast<std::size_t>(bis * kFs));
    double m = 0.0;
    for (std::size_t i = a; i < b; ++i) m += x[i];
    m /= static_cast<double>(b - a);
    double erste = -1, letzte = -1;
    int n = 0;
    for (std::size_t i = a + 1; i < b; ++i)
        if (x[i - 1] < m && x[i] >= m)
        {
            const double t = (static_cast<double>(i) - 1.0 + (m - x[i - 1]) / (x[i] - x[i - 1])) / kFs;
            if (erste < 0) erste = t;
            else ++n;
            letzte = t;
        }
    return n > 0 ? n / (letzte - erste) : 0.0;
}

/// Grundton ueber die Autokorrelation in [von, bis], Periode gesucht zwischen 1/(1,3 f) und 1/(0,77 f) (ein Nachbar-
/// Naturton faellt damit als Abweichung von Hunderten Cent auf), parabolisch verfeinert.
double tonAk(const std::vector<double>& x, double von, double bis, double hzErwartet)
{
    const auto a = static_cast<std::size_t>(von * kFs), b = std::min(x.size(), static_cast<std::size_t>(bis * kFs));
    std::vector<double> y(x.begin() + static_cast<std::ptrdiff_t>(a), x.begin() + static_cast<std::ptrdiff_t>(b));
    double m = 0.0;
    for (double v : y) m += v;
    m /= static_cast<double>(y.size());
    for (double& v : y) v -= m;
    const int l0 = static_cast<int>(kFs / (1.3 * hzErwartet)), l1 = static_cast<int>(kFs / (0.77 * hzErwartet)) + 1;
    std::vector<double> r(static_cast<std::size_t>(l1 + 2), 0.0);
    for (int l = l0 - 1; l <= l1 + 1; ++l)
    {
        double s = 0.0, e0 = 0.0, e1 = 0.0;
        for (std::size_t i = 0; i + static_cast<std::size_t>(l) < y.size(); ++i)
        {
            s += y[i] * y[i + static_cast<std::size_t>(l)];
            e0 += y[i] * y[i];
            e1 += y[i + static_cast<std::size_t>(l)] * y[i + static_cast<std::size_t>(l)];
        }
        r[static_cast<std::size_t>(l)] = s / std::sqrt(e0 * e1 + 1e-300);
    }
    int best = l0;
    for (int l = l0; l <= l1; ++l)
        if (r[static_cast<std::size_t>(l)] > r[static_cast<std::size_t>(best)]) best = l;
    const double r0 = r[static_cast<std::size_t>(best - 1)], r1 = r[static_cast<std::size_t>(best)], r2 = r[static_cast<std::size_t>(best + 1)];
    const double d = 0.5 * (r0 - r2) / (r0 - 2.0 * r1 + r2);
    return kFs / (best + (std::isfinite(d) ? d : 0.0));
}

double rmsDb(const std::vector<double>& x, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kFs), b = std::min(x.size(), static_cast<std::size_t>(bis * kFs));
    double m = 0.0, q = 0.0;
    for (std::size_t i = a; i < b; ++i) m += x[i];
    m /= static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i) q += (x[i] - m) * (x[i] - m);
    return 10.0 * std::log10(q / static_cast<double>(b - a) + 1e-300);
}

/// Der Grundton der fein gerechneten Periode: verfeinert ueber eine Kreuzkorrelation ist nicht noetig — die Nulldurchgaenge
/// ueber 0,6 s geben den Ton auf rund 0,05 Cent.
struct Dauerzustand
{
    double hz = 0, cent = 0, db = 0, lippeMax = 0, lippeMin = 0;
    bool steht = false;
};

Dauerzustand dauerzustand(const Lauf& l)
{
    Dauerzustand d;
    d.hz = tonAk(l.summe, l.dauer - 0.6, l.dauer, l.hz);
    d.cent = d.hz > 0 ? 1200.0 * std::log2(d.hz / l.hz) : 0.0;
    d.db = rmsDb(l.summe, l.dauer - 0.6, l.dauer);
    const double endHub = hubIn(l.kessel, l.dauer - 0.6, l.dauer);
    const double vorher = hubIn(l.kessel, l.dauer - 1.8, l.dauer - 1.2);
    d.steht = endHub > 0.5 * l.druck && std::abs(endHub / std::max(1e-12, vorher) - 1.0) <= 0.03;
    const auto a = static_cast<std::size_t>((l.dauer - 0.6) * kFs);
    d.lippeMax = *std::max_element(l.lippe.begin() + static_cast<std::ptrdiff_t>(a), l.lippe.end());
    d.lippeMin = *std::min_element(l.lippe.begin() + static_cast<std::ptrdiff_t>(a), l.lippe.end());
    return d;
}

void parallel(std::size_t n, int threads, const std::function<void(std::size_t)>& f)
{
    std::atomic<std::size_t> naechste{0};
    std::vector<std::thread> t;
    for (int k = 0; k < threads; ++k)
        t.emplace_back([&] {
            for (std::size_t i = naechste++; i < n; i = naechste++) f(i);
        });
    for (auto& x : t) x.join();
}

const char* kOptionen[] = {"A0", "A1", "A2", "A3", "A3h", "A3z", "A3b"};

double eAusFaktor(double f) { return std::clamp(std::log(f / 1.25) / std::log(3.4 / 1.25), 0.0, 1.0); }

int zeiten(const char* datei, int threads)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    struct Fall
    {
        const Instrument* in;
        int note;
        double e;
    };
    std::vector<Fall> faelle;
    for (const Instrument& i : in)
        for (const int n : tastenVon(i.s))
            for (const double e : {0.0, 0.5, 1.0}) faelle.push_back({&i, n, e});
    std::vector<std::string> zeilen(faelle.size());
    std::mutex mx;
    std::size_t fertig = 0;
    parallel(faelle.size(), threads, [&](std::size_t k) {
        const Fall& f = faelle[k];
        const BlechSpiel& s = f.in->s;
        const double hz = zieltonHz(s, f.note);
        const double dauer = dauerVon(*f.in, hz);
        const double S = schwelle(s, f.note);
        std::ostringstream o;
        Dauerzustand bezug;
        double lippeOffen = 0.0, lippeZu = 0.0;
        std::vector<std::string> optionen(std::begin(kOptionen), std::end(kOptionen));
        if (f.e == 0.0)
            for (const char* p : {"A1@1.5", "A3@1.5", "A1@1.75", "A3@1.75"}) optionen.emplace_back(p);
        for (const std::string& op : optionen)
        {
            const char* opt = op.c_str();
            Tonbeginn tb;
            double anblas = 0.001, druckPa = 0.0, e = f.e;
            if (op.size() > 3 && op[2] == '@')
            {
                const double fa = std::atof(op.c_str() + 3);
                druckPa = fa * S;
                e = eAusFaktor(fa);
                if (op[1] == '3') tb.y0 = lippeOffen;  // die Lippe aus dem Lauf A1@ davor
            }
            if (op == "A0") anblas = s.anblasS;
            else if (op == "A2") tb.stossFaktor = 3.0;
            else if (op == "A3") tb.y0 = lippeOffen;
            else if (op == "A3h") tb.y0 = 0.5 * lippeOffen;
            else if (op == "A3z") tb.y0 = lippeZu;
            else if (op == "A3b")
            {
                const BlechSteuerung st = [&] {
                    BlechAnschlag a;
                    a.kette = {{0.0, f.note, hz}};
                    a.expression = f.e;
                    return steuerungAus(s, a);
                }();
                tb.y0 = 7.0 * ruhespalt(s, hz * st.lippeJeNote[0]);
                tb.v0 = -4.0;
            }
            const Lauf l = rechne(s, f.note, e, dauer, anblas, tb, druckPa);
            const Dauerzustand d = dauerzustand(l);
            if (op == "A0") bezug = d;
            if (op == "A0" || op.rfind("A1@", 0) == 0)
            {
                lippeOffen = d.lippeMax;
                lippeZu = d.lippeMin;
            }
            const Zeiten zk = zeitenVon(l.kessel, hz, dauer);
            const Zeiten zs = zeitenVon(l.summe, hz, dauer);
            char b[640];
            std::snprintf(b, sizeof b,
                          "%s\t%d\t%.3f\t%.4f\t%.1f\t%s\t%.3f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.3f\t%.3f\t%.3f\t%.3f\t%d\t%.3e\t%.3e\t%.4f\t%.4f\n",
                          f.in->name.c_str(), f.note, hz, wertAn(s.zugJeNote, f.note, Skala::Linear), f.e, opt, l.druck / S, zk.halbMess,
                          zk.halb, zk.t95, zk.steht, zs.halb, zs.t95, zs.steht, zs.steht10, d.cent, d.cent - bezug.cent, d.db, d.db - bezug.db,
                          d.steht ? 1 : 0, d.lippeMax, tb.y0, zk.steht10, ruhespalt(s, hz * steuerungAus(s, [&] {
                                                                                         BlechAnschlag a;
                                                                                         a.kette = {{0.0, f.note, hz}};
                                                                                         a.expression = e;
                                                                                         return a;
                                                                                     }()).lippeJeNote[0]));
            o << b;
        }
        zeilen[k] = o.str();
        std::lock_guard<std::mutex> g(mx);
        std::fprintf(stderr, "\r%zu / %zu", ++fertig, faelle.size());
    });
    std::printf("instr\tnote\thz\tzug\te\topt\tP/S\thalbMess\thalbK\tt95K\tstehtK\thalbS\tt95S\tstehtS\tsteht10S\tcent\tdCent\tdB\tdDb\tsteht\tlippeMax\ty0\tsteht10K\tH0\n");
    for (const std::string& z : zeilen) std::fputs(z.c_str(), stdout);
    return 0;
}

/// Lineare Wachstumsrate: Blasdruck P fest, Anstieg als halbe Kosinuswelle in `rampe` s, danach Steigung von ln(Hub)
/// (Fenster zwei Perioden) bis der Hub 1 % von P erreicht; mindestens 0,15 s Daten.
double sigmaBei(const BlechSpiel& s, int note, double e, double druckPa, double rampe, double dauer)
{
    Tonbeginn tb;
    tb.kosinus = true;
    const Lauf l = rechne(s, note, e, dauer, rampe, tb, druckPa);
    const double hz = l.hz, w = 2.0 / hz;
    std::vector<double> tt, yy;
    for (double t = rampe + 0.05; t + w <= dauer; t += 0.5 / hz)
    {
        const double h = hubIn(l.kessel, t, t + w);
        if (h > 0.01 * druckPa) break;
        if (h > 0.0)
        {
            tt.push_back(t + 0.5 * w);
            yy.push_back(std::log(h));
        }
    }
    if (tt.size() < 4 || tt.back() - tt.front() < 0.15) return std::nan("");
    double mt = 0, my = 0;
    for (std::size_t i = 0; i < tt.size(); ++i) mt += tt[i], my += yy[i];
    mt /= static_cast<double>(tt.size());
    my /= static_cast<double>(tt.size());
    double sxy = 0, sxx = 0;
    for (std::size_t i = 0; i < tt.size(); ++i) sxy += (tt[i] - mt) * (yy[i] - my), sxx += (tt[i] - mt) * (tt[i] - mt);
    return sxy / sxx;
}

int sigma(const char* datei, int threads)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    struct Fall
    {
        const Instrument* in;
        int note;
    };
    std::vector<Fall> faelle;
    for (const Instrument& i : in)
        for (const int n : tastenVon(i.s)) faelle.push_back({&i, n});
    const double faktoren[] = {1.1, 1.25, 1.5, 2.06, 3.4};
    std::vector<std::string> zeilen(faelle.size());
    parallel(faelle.size(), threads, [&](std::size_t k) {
        const Fall& f = faelle[k];
        const double S = schwelle(f.in->s, f.note);
        const double hz = zieltonHz(f.in->s, f.note);
        std::ostringstream o;
        o << f.in->name << '\t' << f.note << '\t' << hz << '\t' << S;
        for (const double fa : faktoren)
        {
            const double sg = sigmaBei(f.in->s, f.note, eAusFaktor(fa), fa * S, 0.2, f.in->s.resonator == Resonator::Modal ? 6.0 : 3.0);
            char b[64];
            std::snprintf(b, sizeof b, "\t%.3f", sg);
            o << b;
        }
        o << '\n';
        zeilen[k] = o.str();
    });
    std::printf("instr\tnote\thz\tS\tsigma_1.1\tsigma_1.25\tsigma_1.5\tsigma_2.06\tsigma_3.4\n");
    for (const std::string& z : zeilen) std::fputs(z.c_str(), stdout);
    return 0;
}

int rohr(const char* datei)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    std::printf("instr\tnote\thz\tspitzeHz\tQ\ttau_ms\tperioden_tau\tt95_ms\n");
    for (const Instrument& i : in)
        for (const int n : tastenVon(i.s))
        {
            const double hz = zieltonHz(i.s, n);
            const double zug = wertAn(i.s.zugJeNote, n, Skala::Linear);
            const auto betrag = [&](double f) { return std::abs(impedanzImKern(i.s, zug, f)); };
            // die Spitze (lokales Maximum) am naechsten am gespielten Ton
            double fmax = hz, ymax = 0;
            {
                const double d = std::max(0.02, hz * 1e-4);
                double y0 = betrag(0.7 * hz - d), y1 = betrag(0.7 * hz);
                for (double f = 0.7 * hz + d; f <= 1.3 * hz; f += d)
                {
                    const double y2 = betrag(f);
                    if (y1 > y0 && y1 >= y2 && std::abs(f - d - hz) < std::abs(fmax - hz) + (ymax == 0 ? 1e9 : 0)) fmax = f - d, ymax = y1;
                    y0 = y1;
                    y1 = y2;
                }
            }
            const double grenze = ymax / std::sqrt(2.0);
            double fu = fmax, fo = fmax;
            while (fu > 0.5 * hz && betrag(fu) > grenze) fu -= 0.01;
            while (fo < 2.0 * hz && betrag(fo) > grenze) fo += 0.01;
            const double q = fmax / (fo - fu);
            const double tau = q / (kPi * fmax);
            std::printf("%s\t%d\t%.3f\t%.3f\t%.2f\t%.2f\t%.2f\t%.1f\n", i.name.c_str(), n, hz, fmax, q, 1e3 * tau, tau * hz, 3e3 * tau);
        }
    return 0;
}

/// Schwelle bei fester Lippe (mf-Lippe) ueber das Vorzeichen der Wachstumsrate, Halbierung in log P.
double schwelleSuchen(const BlechSpiel& s, int note, double start)
{
    double lo = 0.3 * start, hi = 4.0 * start;
    for (int k = 0; k < 14; ++k)
    {
        const double m = std::sqrt(lo * hi);
        const double sg = sigmaBei(s, note, 0.5, m, 0.2, s.resonator == Resonator::Modal ? 4.0 : 2.5);
        if (std::isnan(sg) || sg > 0) hi = m;
        else lo = m;
    }
    return std::sqrt(lo * hi);
}

int varianten(const char* datei, int threads)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    struct Variante
    {
        const char* name;
        std::function<void(BlechSpiel&)> f;
    };
    const std::vector<Variante> var = {
        {"heute", [](BlechSpiel&) {}},
        {"Q/2", [](BlechSpiel& s) { s.lippeGuete *= 0.5; }},
        {"Q*2", [](BlechSpiel& s) { s.lippeGuete *= 2.0; }},
        {"mu/2", [](BlechSpiel& s) { s.lippeMasseJeFlaeche *= 0.5; }},
        {"mu*2", [](BlechSpiel& s) { s.lippeMasseJeFlaeche *= 2.0; }},
        {"H0/2", [](BlechSpiel& s) { s.lippeSpaltM *= 0.5; }},
        {"H0*2", [](BlechSpiel& s) { s.lippeSpaltM *= 2.0; }},
        {"w*2", [](BlechSpiel& s) { s.lippeBreiteM *= 2.0; }},
    };
    struct Fall
    {
        const Instrument* in;
        int note;
        std::size_t v;
    };
    const std::map<std::string, std::vector<int>> tasten = {{"trombone", {46, 58, 47}}, {"trumpet", {58, 65, 77}}, {"alphorn", {54, 61, 70}}};
    std::vector<Fall> faelle;
    for (const Instrument& i : in)
        for (const int n : tasten.at(i.name))
            for (std::size_t v = 0; v < var.size(); ++v) faelle.push_back({&i, n, v});
    std::vector<std::string> zeilen(faelle.size());
    parallel(faelle.size(), threads, [&](std::size_t k) {
        const Fall& f = faelle[k];
        BlechSpiel s = f.in->s;
        var[f.v].f(s);
        const double Sheute = schwelle(f.in->s, f.note);
        const double S = schwelleSuchen(s, f.note, Sheute);
        const double dauer = s.resonator == Resonator::Modal ? 6.0 : 3.0;
        const double s125 = sigmaBei(s, f.note, 0.5, 1.25 * S, 0.2, dauer);
        const double s2 = sigmaBei(s, f.note, 0.5, 2.0 * S, 0.2, dauer);
        const double s34 = sigmaBei(s, f.note, 0.5, 3.4 * S, 0.2, dauer);
        char b[256];
        std::snprintf(b, sizeof b, "%s\t%d\t%s\t%.1f\t%.1f\t%.3f\t%.3f\t%.3f\n", f.in->name.c_str(), f.note, var[f.v].name, Sheute, S, s125, s2, s34);
        zeilen[k] = b;
    });
    std::printf("instr\tnote\tvariante\tS_gestimmt\tS_mfLippe\tsigma_1.25\tsigma_2\tsigma_3.4\n");
    for (const std::string& z : zeilen) std::fputs(z.c_str(), stdout);
    return 0;
}

/// Verschiebt der Anfangszustand die Schwelle? Je Taste (pp-Lippe) die Lippe aus A1 bei 1,25 · S, dann A1 und A3 bei
/// 0,9 / 0,97 / 1,03 · S: steht der Ton (Hub im Kessel > halber Blasdruck und auf 3 % stetig), Hub / P am Ende.
int schwelleProbe(const char* datei, int threads)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    struct Fall
    {
        const Instrument* in;
        int note;
    };
    std::vector<Fall> faelle;
    for (const Instrument& i : in)
        for (const int n : tastenVon(i.s)) faelle.push_back({&i, n});
    std::vector<std::string> zeilen(faelle.size());
    parallel(faelle.size(), threads, [&](std::size_t k) {
        const Fall& f = faelle[k];
        const BlechSpiel& s = f.in->s;
        const double S = schwelle(s, f.note);
        const double dauer = dauerVon(*f.in, zieltonHz(s, f.note));
        const Dauerzustand d0 = dauerzustand(rechne(s, f.note, 0.0, dauer, 0.001, Tonbeginn{}, 1.25 * S));
        std::ostringstream o;
        o << f.in->name << '\t' << f.note;
        for (const double fa : {0.9, 0.97, 1.03})
            for (const bool mitLippe : {false, true})
            {
                Tonbeginn tb;
                if (mitLippe) tb.y0 = d0.lippeMax;
                const Lauf l = rechne(s, f.note, 0.0, dauer, 0.001, tb, fa * S);
                const Dauerzustand d = dauerzustand(l);
                char b[64];
                std::snprintf(b, sizeof b, "\t%d:%.3f", d.steht ? 1 : 0, hubIn(l.kessel, dauer - 0.6, dauer) / (fa * S));
                o << b;
            }
        o << '\n';
        zeilen[k] = o.str();
    });
    std::printf("instr\tnote\tA1@0.9\tA3@0.9\tA1@0.97\tA3@0.97\tA1@1.03\tA3@1.03\n");
    for (const std::string& z : zeilen) std::fputs(z.c_str(), stdout);
    return 0;
}

int spur(const char* datei, const std::string& name, int note, double e, const std::string& op)
{
    const std::vector<Instrument> in = ladeInstrumente(datei);
    for (const Instrument& i : in)
        if (i.name == name)
        {
            const double hz = zieltonHz(i.s, note);
            const double dauer = dauerVon(i, hz);
            const Lauf l0 = rechne(i.s, note, e, dauer, i.s.anblasS, Tonbeginn{});
            const Dauerzustand d0 = dauerzustand(l0);
            Tonbeginn tb;
            double anblas = op == "A0" ? i.s.anblasS : 0.001;
            if (op == "A2") tb.stossFaktor = 3.0;
            if (op == "A3") tb.y0 = d0.lippeMax;
            if (op == "A3h") tb.y0 = 0.5 * d0.lippeMax;
            const Lauf l = rechne(i.s, note, e, std::min(dauer, 1.0), anblas, tb);
            std::printf("t\tkessel\tschall\tlippe\n");
            for (std::size_t k = 0; k < l.kessel.size(); ++k)
                std::printf("%.6f\t%.3f\t%.6e\t%.6e\n", static_cast<double>(k) / kFs, l.kessel[k], l.summe[k], l.lippe[k]);
            return 0;
        }
    return 1;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    const std::string was = argv[1];
    const int threads = argc > 3 ? std::atoi(argv[3]) : 8;
    if (was == "zeiten") return zeiten(argv[2], threads);
    if (was == "sigma") return sigma(argv[2], threads);
    if (was == "rohr") return rohr(argv[2]);
    if (was == "varianten") return varianten(argv[2], threads);
    if (was == "schwelle") return schwelleProbe(argv[2], threads);
    if (was == "spur" && argc >= 7) return spur(argv[2], argv[3], std::atoi(argv[4]), std::atof(argv[5]), argv[6]);
    return 2;
}
