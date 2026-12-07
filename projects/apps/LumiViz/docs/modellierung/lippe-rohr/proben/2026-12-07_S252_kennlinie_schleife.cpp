// S252, 34m-6 Haltepunkt LR6 (Weg der Expression zum Blasdruck): die Kennlinie je Ton ueber den Blasdruck an Posaune
// (Conn 88H nach LR7 a, Lippe nach LR8 a) und Trompete (Soares, Lippe nach HP5 a / Herleitung §3.2).
// Zeitschritt nach Herleitung §2 (Eingangsglied 512, Reflexion 2048 Takte), im Zylinder die Ausbreitung endlicher Amplitude
// nach LR12 a (Hinweg ohne Gleichanteil, Tiefpass 2 Hz) mit beta_eff nach LR13 a (Posaune 1. Lage 1,96, 7. Lage 1,63,
// Trompete offen 1,50).
// Je Naturton: Zielton = der Ton im Tal der Analyse (kleinste Schwelle S); je Blasdruck mal * S die Lippenfrequenz so
// gestellt, dass der Ton im Dauerzustand auf dem Zielton bleibt; dann Pegel in 1 m, Schwerpunkt, Kessel, Einschwingen.
// Ausgabe: Tabelle mit Tabulatoren (stdout), ausgewertet von 2026-12-07_S252_wege.py.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [1 = Posaune 1. Lage | 2 = Trompete | 3 = Posaune 7. Lage] [anstoss]
// Mit `anstoss`: statt der Kennlinie die Zeit bis zum halben Hub mit und ohne Zungenstoss (Lippenfrequenz am Tal).
#define main s250_main
#include "2026-12-07_S250_zeitschritt.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

#include <deque>

namespace
{

/// Eine Welle mit druckabhaengiger Laufzeit (wie 2026-12-07_S251_schmettern.cpp).
struct Strecke
{
    std::deque<std::pair<double, double>> unterwegs;
    double letzte = -1e300;
    void sende(double jetzt, double takte, double wert)
    {
        double an = jetzt + takte;
        if (an < letzte) an = letzte;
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

constexpr double kEckHz = 2.0, kFensterS = 0.3;
// Anstoss: Anstieg des Blasdrucks in gAnstiegS, dazu ein Ueberschwinger P * (1 + gUeber * exp(-t / gTauS)) (Zungenstoss)
double gAnstiegS = 0.02, gUeber = 0.0, gTauS = 0.02;
bool gAnstoss = false;

s252::Lauf laufW(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, double druckPa, double dauerS, double beta)
{
    const Luft luft;
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    e.aussen.assign(frames, 0.0);
    const std::size_t m = f.zz.size(), mr = f.refl.size();
    std::vector<double> hu(2 * m, 0.0), hp(2 * m, 0.0), hplus(2 * mr, 0.0);
    std::size_t ku = 0, kp = 0, kplus = 0;
    Strecke hin, zurueck;
    const double weg = in.zylL * kRate, rc = luft.dichte * luft.schall;
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.k / lippeHz;
    const double tief = 1.0 - std::exp(-2.0 * kPi * kEckHz / kRate);
    double y = 0.0, v = 0.0, gleich = 0.0;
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
    const auto spaet = frames - static_cast<std::size_t>(kFensterS * kRate);
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double jetzt = static_cast<double>(n);
        const double druck = druckPa * std::min(1.0, jetzt * dt / gAnstiegS) * (1.0 + gUeber * std::exp(-jetzt * dt / gTauS));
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
        hin.sende(jetzt, weg / std::max(0.5 * luft.schall, luft.schall + beta * (pPlus - gleich) / rc), pPlus);
        const double ende = hin.lies(jetzt);
        kplus = kplus == 0 ? mr - 1 : kplus - 1;
        hplus[kplus] = hplus[kplus + mr] = ende;
        zurueck.sende(jetzt, weg / luft.schall, skalar(f.refl.data(), hplus.data() + kplus, mr));
        e.kessel[n] = vorher + d * u;
        e.fluss[n] = u;
        e.aussen[n] = ende;
        if (n >= spaet) e.spaltMax = std::max(e.spaltMax, h);
        if (!std::isfinite(e.kessel[n]))
        {
            e.endlich = false;
            return e;
        }
    }
    return e;
}

/// Druck in 1 m je Welle p+ am Ende des Zylinders (vor dessen Verlusten, wie `aussen`): Verluste des Zylinders, in den
/// Rest hinein, bis zum Fluss am offenen Ende, Monopol.
Komplex uebertragung(const Instrument& in, double zc, double hz)
{
    const Luft luft;
    const Komplex g = wellenzahl(in.zylR, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
    const Kettenmatrix km = kettenmatrix(in.rest, hz, luft);
    const Komplex zl = abschlussImpedanz(in.rest, hz, luft);
    const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
    const Komplex r = (z - zc) / (z + zc);
    const Komplex uEnde = std::exp(-g * in.zylL) * (1.0 - r) / zc / (km.c * zl + km.d);
    return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) * uEnde;
}

void kennlinie(const std::string& name, const Instrument& in, const std::function<Lippe(double)>& lippe, double beta, int von, int bis)
{
    const Raster r = rasterVon(in);
    const Filter f = filterFuer(in, 512, 2048);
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
    std::fprintf(stderr, "%s: %s, beta_eff %.2f\n", name.c_str(), in.name.c_str(), beta);
    if (gAnstoss)
    {
        // Zeit bis zum halben Hub am Tal: Anstieg 20 ms | 1 ms | 1 ms mit Ueberschwinger 1 | mit Ueberschwinger 3 (je 20 ms)
        std::printf("# %s: n, Ton Hz | je 1,5 / 2 / 3 mal Schwelle: halb s bei Anstieg 20 ms, 1 ms, 1 ms + Ueberschwinger 1, + 3\n", name.c_str());
        for (int n = von; n <= bis && n <= static_cast<int>(tal.size()); ++n)
        {
            const Schwelle a = tal[static_cast<std::size_t>(n - 1)];
            if (a.pm <= 0.0) continue;
            std::printf("%2d %6.1f |", n, a.hz);
            for (const double mal : {1.5, 2.0, 3.0})
            {
                const double v[4][2] = {{0.02, 0.0}, {0.001, 0.0}, {0.001, 1.0}, {0.001, 3.0}};
                for (const auto& x : v)
                {
                    gAnstiegS = x[0];
                    gUeber = x[1];
                    const s252::Lauf e = laufW(in, f, lippe(a.fl), a.fl, mal * a.pm, a.hz < 100.0 ? 4.0 : 2.5, beta);
                    const double ende = static_cast<double>(e.kessel.size()) / kRate;
                    std::printf(" %5.2f", s252::halbZeit(e.kessel, a.hz, s252::hub(e.kessel, ende - kFensterS, ende)));
                }
                std::printf("  |");
            }
            std::printf("\n");
        }
        return;
    }
    std::vector<std::function<std::string()>> auftraege;
    for (int n = von; n <= bis && n <= static_cast<int>(tal.size()); ++n)
    {
        const Schwelle a = tal[static_cast<std::size_t>(n - 1)];
        if (a.pm <= 0.0) continue;
        auftraege.emplace_back([=, &in, &f, &lippe] {
            std::string aus;
            double fl = a.fl;
            const double dauer = a.hz < 100.0 ? 4.0 : 2.5;
            const auto lauf = [&](double x, double druck) { return laufW(in, f, lippe(x), x, druck, dauer, beta); };
            const auto ueb = [&](double hz) { return uebertragung(in, f.zc, hz); };
            for (const double mal : s252::kMal)
            {
                if (mal * a.pm > 32000.0) break;
                aus += s252::zeile(name, n, a.hz, a.pm, s252::punkt(lauf, ueb, a.hz, a.pm, mal, fl, kFensterS));
            }
            return aus;
        });
    }
    s252::parallel(auftraege, stdout);
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    gAnstoss = argc > 2 && std::string(argv[2]) == "anstoss";
    if (!gAnstoss) s252::kopf(stdout);
    const auto lippeP = [](double) { return Lippe{1.0 / 0.11, 12.0, 0.012, 0.141}; };
    if (teil == 0 || teil == 1) kennlinie("posaune1", posaune(0.0), lippeP, 1.96, 1, 10);
    if (teil == 0 || teil == 2)
        kennlinie("trompete", trompete(), [](double fl) { return Lippe{9.0, 20.0, 0.012, 0.592e-3 * std::pow(fl / 246.4, -0.66) * fl}; }, 1.50, 2, 8);
    if (teil == 0 || teil == 3) kennlinie("posaune7", posaune(1.06), lippeP, 1.63, 2, 6);
    return 0;
}
