// S251, 34m-6 Punkt (7): das Schmettern an der Schwelle (AS1 a). Der Zeitschritt mit Eingangsglied aus S250
// (2026-12-07_S250_zeitschritt.cpp), dazu die Ausbreitung endlicher Amplitude im Zylinder in vier Arten:
//   L  linear (beta = 0)
//   V  wie die Vorlage: hin mit c + beta p+ / (rho c) aus dem ganzen p+, zurueck linear
//   G  Gegenprobe: linear, aber der Hinweg mit der festen Geschwindigkeit c + beta <p+> / (rho c), <p+> der Gleichanteil
//      aus dem Lauf V an der Schwelle
//   W  hin mit c + beta (p+ - Gleichanteil) / (rho c), Gleichanteil ueber einen Tiefpass 10 Hz; zurueck linear
//   B  beide Richtungen: hin mit c + beta p+ / (rho c), zurueck mit c + beta p- / (rho c)
// Teil 1: Schwelle und Ton gegen die Analyse an der genauen Impedanz, Spitzen 2-8.
// Teil 2: bei hohem Blasdruck der Ton und der Schwerpunkt des Spektrums der Welle am Ende des Zylinders.
// Lippen: Posaune nach LR8 a (Guete 12, H = 0,141 m Hz / f_L), Trompete nach HP5 a / §3.2 der Herleitung.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [1 = Posaune | 2 = Trompete]
#define main s250_main
#include "2026-12-07_S250_zeitschritt.cpp"
#undef main

#include <deque>
#include <functional>

namespace
{

enum class Art { Linear, Vorlage, FesteGeschwindigkeit, OhneGleichanteil, BeideRichtungen };

double gBeta = 1.2;     // Aufruf <exe> <teil> <beta> <Eckfrequenz Hz>: rechnet nur Teil 2 mit diesen Werten
double gEckHz = 10.0;   // Tiefpass fuer den Gleichanteil (Art W)
bool gNurTeil2 = false;

struct Ergebnis
{
    bool endlich = true;
    double gleichPlus = 0.0;  // Mittel von p+ am Eingang des Zylinders im letzten Fuenftel
    std::vector<double> kessel, amEnde;
};

/// Eine Welle mit druckabhaengiger Laufzeit: Werte mit Ankunftszeit, am Ziel linear gelesen (wie `Rohrschleife`).
struct Strecke
{
    std::deque<std::pair<double, double>> unterwegs;
    double letzte = -1e300;
    void sende(double jetzt, double takte, double wert)
    {
        double an = jetzt + takte;
        if (an < letzte) an = letzte;  // ueberholt: Stoss
        letzte = an;
        unterwegs.emplace_back(an, wert);
    }
    double lies(double jetzt)
    {
        while (unterwegs.size() >= 2 && unterwegs[1].first <= jetzt) unterwegs.pop_front();
        if (unterwegs.empty() || unterwegs.front().first > jetzt) return 0.0;
        if (unterwegs.size() < 2) return unterwegs.front().second;
        const auto& [t0, w0] = unterwegs[0];
        const auto& [t1, w1] = unterwegs[1];
        return t1 > t0 ? w0 + (w1 - w0) * (jetzt - t0) / (t1 - t0) : w1;
    }
};

Ergebnis laufMit(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, double druckPa, double anstiegS, double dauerS, Art art,
                 double beta, double festerGleich = 0.0)
{
    const Luft luft;
    Ergebnis e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.amEnde.assign(frames, 0.0);
    const std::size_t m = f.zz.size(), mr = f.refl.size();
    std::vector<double> hu(2 * m, 0.0), hp(2 * m, 0.0), hplus(2 * mr, 0.0);
    std::size_t ku = 0, kp = 0, kplus = 0;
    Strecke hin, zurueck;
    const double weg = in.zylL * kRate;  // Takte = weg / Geschwindigkeit
    const double rc = luft.dichte * luft.schall;
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.k / lippeHz;
    const double tief = 1.0 - std::exp(-2.0 * kPi * gEckHz / kRate);
    double y = 0.0, v = 0.0, gleich = 0.0, summe = 0.0;
    std::size_t zahl = 0;
    const auto skalar = [](const double* a, const double* b, std::size_t n) {
        double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
        std::size_t j = 0;
        for (; j + 4 <= n; j += 4)
        {
            s0 += a[j] * b[j];
            s1 += a[j + 1] * b[j + 1];
            s2 += a[j + 2] * b[j + 2];
            s3 += a[j + 3] * b[j + 3];
        }
        for (; j < n; ++j) s0 += a[j] * b[j];
        return (s0 + s1) + (s2 + s3);
    };
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double jetzt = static_cast<double>(n);
        const double druck = druckPa * std::min(1.0, jetzt * dt / std::max(1e-4, anstiegS));
        const double pMinus = zurueck.lies(jetzt);
        kp = kp == 0 ? m - 1 : kp - 1;
        hp[kp] = hp[kp + m] = pMinus;
        const double ausP = skalar(f.tu.data(), hp.data() + kp, m);
        const double vorher = skalar(f.zz.data() + 1, hu.data() + ku, m - 1) + 2.0 / f.zc * ausP;
        const double h = std::max(0.0, ruhe + y);
        const double ka = l.breite * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorher, d = f.zz[0];
        double u = 0.0;
        if (ka > 0.0)
        {
            const double a2 = ka * ka;
            u = x >= 0.0 ? 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x)) : -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        v += dt * (dp / l.mu - wl / l.q * v - wl * wl * y);
        y += dt * v;
        ku = ku == 0 ? m - 1 : ku - 1;
        hu[ku] = hu[ku + m] = u;
        const double pPlus = skalar(f.tu.data(), hu.data() + ku, m) + skalar(f.rr.data(), hp.data() + kp, m);
        gleich += tief * (pPlus - gleich);
        // hin
        double cHin = luft.schall;
        if (art == Art::Vorlage || art == Art::BeideRichtungen) cHin += beta * pPlus / rc;
        if (art == Art::OhneGleichanteil) cHin += beta * (pPlus - gleich) / rc;
        if (art == Art::FesteGeschwindigkeit) cHin += beta * festerGleich / rc;
        hin.sende(jetzt, weg / std::max(0.5 * luft.schall, cHin), pPlus);
        const double ende = hin.lies(jetzt);
        e.amEnde[n] = ende;
        kplus = kplus == 0 ? mr - 1 : kplus - 1;
        hplus[kplus] = hplus[kplus + mr] = ende;
        const double q = skalar(f.refl.data(), hplus.data() + kplus, mr);
        double cZurueck = luft.schall;
        if (art == Art::BeideRichtungen) cZurueck += beta * q / rc;
        zurueck.sende(jetzt, weg / std::max(0.5 * luft.schall, cZurueck), q);
        e.kessel[n] = vorher + d * u;
        if (n >= frames - frames / 5)
        {
            summe += pPlus;
            ++zahl;
        }
        if (!std::isfinite(e.kessel[n]))
        {
            e.endlich = false;
            return e;
        }
    }
    e.gleichPlus = summe / static_cast<double>(std::max<std::size_t>(1, zahl));
    return e;
}

struct Stelle
{
    double pm = 0.0, hz = 0.0, gleich = 0.0;
};

/// Schwelle wie `InstrumentMeasure/Anblasschwelle` (S248): 13 Punkte in ln P, dann achtmal gehalbiert.
Stelle schwelleMit(const Instrument& in, const Filter& f, const Lippe& l, double fl, double von, double bis, Art art, double beta, double fest = 0.0)
{
    const auto ueber = [&](double druck, double& hz, double& gleich) {
        const Ergebnis e = laufMit(in, f, l, fl, druck, 0.1, 1.5, art, beta, fest);
        if (!e.endlich) return false;
        const Fenster a = miss(e.kessel, 0.30, 0.60), b = miss(e.kessel, 1.20, 1.50);
        const double boden = 1e-9 * std::max(1.0, druck);
        const double wachstum = b.rms <= boden ? -1e3 : std::log(b.rms / std::max(a.rms, boden)) / 0.9;
        hz = b.hz;
        gleich = e.gleichPlus;
        return wachstum > 0.0 || b.spitzeSpitze / std::max(1.0, druck) > 0.1;
    };
    Stelle s;
    const double lv = std::log(von), lb = std::log(bis);
    int erster = -1;
    for (int i = 0; i < 13 && erster < 0; ++i)
        if (ueber(std::exp(lv + (lb - lv) * i / 12.0), s.hz, s.gleich)) erster = i;
    if (erster < 0) return s;
    if (erster == 0)
    {
        s.pm = von;
        return s;
    }
    double lo = lv + (lb - lv) * (erster - 1) / 12.0, hi = lv + (lb - lv) * erster / 12.0;
    for (int i = 0; i < 8; ++i)
    {
        const double mitte = 0.5 * (lo + hi);
        double hz = 0.0, gleich = 0.0;
        if (ueber(std::exp(mitte), hz, gleich))
        {
            hi = mitte;
            s.hz = hz;
            s.gleich = gleich;
        }
        else
            lo = mitte;
    }
    s.pm = std::exp(0.5 * (lo + hi));
    return s;
}

/// Grundton (Nulldurchgaenge) und Schwerpunkt des Spektrums (Betraege der Teiltoene bis 10 kHz) im Fenster.
void spektrum(const std::vector<double>& x, double von, double bis, double& hz, double& schwerpunkt, double& pegelDb)
{
    const Fenster f = miss(x, von, bis);
    hz = f.hz;
    schwerpunkt = 0.0;
    pegelDb = 20.0 * std::log10(std::max(1e-12, f.rms));
    if (hz <= 0.0) return;
    const auto a = static_cast<std::size_t>(von * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    double oben = 0.0, unten = 0.0;
    for (int k = 1; k * hz < 10000.0; ++k)
    {
        Komplex s = 0.0;
        for (std::size_t i = a; i < b; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - a) / static_cast<double>(b - a));
            const double ph = 2.0 * kPi * k * hz * static_cast<double>(i) / kRate;
            s += w * x[i] * Komplex(std::cos(ph), -std::sin(ph));
        }
        const double betrag = std::abs(s);
        oben += k * hz * betrag;
        unten += betrag;
    }
    schwerpunkt = unten > 0.0 ? oben / unten : 0.0;
}

void rechne(const Instrument& in, const std::function<Lippe(double)>& lippe)
{
    const Luft luft;
    const double beta = gBeta;
    const Raster r = rasterVon(in);
    const Filter f = filterFuer(in, 512, 2048);
    std::printf("\n######## %s; Zylinder %.3f m, Z_c %.2f MOhm, beta %.1f\n", in.name.c_str(), in.zylL, f.zc / 1e6, beta);
    std::vector<Schwelle> tal(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.005)
    {
        const Schwelle s = analyse(r, lippe(fl), fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (tal[n].pm == 0.0 || s.pm < tal[n].pm) tal[n] = s;
    }
    std::printf("== 1. Schwelle und Ton gegen die Analyse A (Schwelle C / A; Ton C - A in Cent)\n");
    std::printf("    n   f_L Hz   A: P Pa  Ton Hz |  L linear    |  V Vorlage   | <p+> Pa  beta<p+>/(rho c^2) %% |  G fest      |  W ohne Gleich. |  B beide\n");
    for (std::size_t n = 1; n < 8 && n < tal.size() && !gNurTeil2; ++n)
    {
        const Schwelle a = tal[n];
        if (a.pm <= 0.0) continue;
        const Lippe l = lippe(a.fl);
        const auto cent = [&](const Stelle& s) { return s.pm > 0.0 ? 1200.0 * std::log2(s.hz / a.hz) : 0.0; };
        const Stelle sl = schwelleMit(in, f, l, a.fl, 0.5 * a.pm, 2.0 * a.pm, Art::Linear, 0.0);
        const Stelle sv = schwelleMit(in, f, l, a.fl, 0.5 * a.pm, 2.0 * a.pm, Art::Vorlage, beta);
        const Stelle sg = schwelleMit(in, f, l, a.fl, 0.5 * a.pm, 2.0 * a.pm, Art::FesteGeschwindigkeit, beta, sv.gleich);
        const Stelle sw = schwelleMit(in, f, l, a.fl, 0.5 * a.pm, 2.0 * a.pm, Art::OhneGleichanteil, beta);
        const Stelle sb = schwelleMit(in, f, l, a.fl, 0.5 * a.pm, 2.0 * a.pm, Art::BeideRichtungen, beta);
        std::printf("   %2zu  %7.1f  %7.0f  %6.1f | %5.3f %+5.1f | %5.3f %+5.1f |  %6.0f        %5.3f         | %5.3f %+5.1f |  %5.3f %+5.1f   | %5.3f %+5.1f\n", n + 1,
                    a.fl, a.pm, a.hz, sl.pm / a.pm, cent(sl), sv.pm / a.pm, cent(sv), sv.gleich,
                    100.0 * beta * sv.gleich / (luft.dichte * luft.schall * luft.schall), sg.pm / a.pm, cent(sg), sw.pm / a.pm, cent(sw), sb.pm / a.pm,
                    cent(sb));
    }
    std::printf("== 2. Ueber der Schwelle (Lauf 1,5 s, gemessen 1,2-1,5 s): Ton gegen L in Cent; Welle am Ende des Zylinders: Pegel dB, "
                "Schwerpunkt Hz\n");
    std::printf("    n   P / Schwelle  P Pa |  L: Ton Hz  Pegel  Schwerp. |  V: Ton  Pegel  Schwerp. |  W: Ton  Pegel  Schwerp. |  B: Ton  Pegel  Schwerp.\n");
    for (const std::size_t n : {std::size_t{1}, std::size_t{3}, std::size_t{5}, std::size_t{7}})
    {
        if (n >= tal.size() || tal[n].pm <= 0.0) continue;
        const Schwelle a = tal[n];
        const Lippe l = lippe(a.fl);
        for (const double mal : {1.5, 3.0, 6.0})
        {
            const double druck = mal * a.pm;
            std::printf("   %2zu      %4.1f     %6.0f |", n + 1, mal, druck);
            double hzL = 0.0;
            for (const Art art : {Art::Linear, Art::Vorlage, Art::OhneGleichanteil, Art::BeideRichtungen})
            {
                const Ergebnis e = laufMit(in, f, l, a.fl, druck, 0.02, 1.5, art, art == Art::Linear ? 0.0 : beta);
                if (!e.endlich)
                {
                    std::printf("  nicht endlich           |");
                    continue;
                }
                double hz = 0.0, sp = 0.0, db = 0.0;
                spektrum(e.amEnde, 1.2, 1.5, hz, sp, db);
                if (art == Art::Linear)
                {
                    hzL = hz;
                    std::printf("   %7.1f  %5.1f   %6.0f  |", hz, db, sp);
                }
                else
                    std::printf("   %+5.1f  %5.1f   %6.0f  |", hzL > 0.0 && hz > 0.0 ? 1200.0 * std::log2(hz / hzL) : 0.0, db, sp);
            }
            std::printf("\n");
        }
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    if (argc > 3)
    {
        gBeta = std::atof(argv[2]);
        gEckHz = std::atof(argv[3]);
        gNurTeil2 = true;
        std::printf("#### nur Teil 2: beta %.2f, Eckfrequenz des Tiefpasses %.0f Hz\n", gBeta, gEckHz);
    }
    if (teil == 0 || teil == 1)
        rechne(posaune(0.0), [](double) { return Lippe{1.0 / 0.11, 12.0, 0.012, 0.141}; });
    if (teil == 0 || teil == 2)
        rechne(trompete(), [](double fl) { return Lippe{9.0, 20.0, 0.012, 0.592e-3 * std::pow(fl / 246.4, -0.66) * fl}; });
    return 0;
}
