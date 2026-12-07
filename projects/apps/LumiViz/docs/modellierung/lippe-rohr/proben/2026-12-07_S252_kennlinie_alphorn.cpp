// S252, 34m-6 Haltepunkt LR6 (Weg der Expression zum Blasdruck): die Kennlinie je Naturton ueber den Blasdruck am Alphorn
// (Bohrung nach Herleitung §4.1, modaler Resonator nach §4.2, Lippe T nach LR9 a; mit [P] die Lippe der Posaune nach LR8 a).
// Zielton n * Fis1 (LR10 a). Schwelle S: die Analyse an der Modensumme an der Lippenfrequenz, bei der der Ton an der
// Schwelle auf dem Zielton liegt und der Naturton zuerst anspricht (sonst das Tal). Je Blasdruck mal * S die Lippenfrequenz
// so gestellt, dass der Ton im Dauerzustand auf dem Zielton liegt (der zweite Naturton bleibt am Tal, LR11 a); Lauf 12 s.
// Ausgabe: Tabelle mit Tabulatoren (stdout), ausgewertet von 2026-12-07_S252_wege.py.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [T|P|D] [feld]   (D = Doc Tab. II unveraendert)
// Mit `feld`: das Kennfeld Blasdruck x Lippenfrequenz (0,885 … 1,04 mal die Lippenfrequenz des Orts in Schritten von 0,5 %)
// statt der Kennlinie — welcher Naturton klingt, wie weit von der Reihe.
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

namespace
{

constexpr double kDauerS = 12.0, kFensterS = 0.6, kAnstiegS = 0.02;

s252::Lauf laufA(const std::vector<ImpedanzMode>& moden, const Lippe& l, double lippeHz, double druckPa)
{
    const Luft luft;
    RohrKern kern(moden, kRate);
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(kDauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.ruhe(lippeHz);
    double y = 0.0, v = 0.0;
    const auto spaet = frames - static_cast<std::size_t>(kFensterS * kRate);
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double druck = druckPa * std::min(1.0, static_cast<double>(n) * dt / kAnstiegS);
        const double vorher = kern.vorher(), d = kern.durchgriff();
        const double h = std::max(0.0, ruhe + y);
        const double ka = l.breite * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorher;
        double u = 0.0;
        if (ka > 0.0)
        {
            const double a2 = ka * ka;
            u = x >= 0.0 ? 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x)) : -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        v += dt * (dp / l.mu - wl / l.q * v - wl * wl * y);
        y += dt * v;
        kern.nachher(u);
        e.kessel[n] = vorher + d * u;
        e.fluss[n] = u;
        if (n >= spaet) e.spaltMax = std::max(e.spaltMax, h);
        if (!std::isfinite(e.kessel[n]))
        {
            e.endlich = false;
            return e;
        }
    }
    e.aussen = e.fluss;
    return e;
}

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    bool zuerst = false;
};

bool gFeld = false;  // Aufruf <exe> <Lippe> feld: statt der Kennlinie das Kennfeld Blasdruck x Lippenfrequenz

/// Ein Punkt des Kennfelds: bei fester Lippenfrequenz und festem Blasdruck der klingende Naturton (naechstes Vielfaches
/// von Fis1), sein Abstand von der Reihe, Pegel, Zeit bis zum halben Hub.
std::string feldPunkt(const std::string& name, int n, double schwelle, double mal, double fl, const std::vector<ImpedanzMode>& fit, const Lippe& l,
                      const std::function<Komplex(double)>& ueb)
{
    const s252::Lauf e = laufA(fit, l, fl, mal * schwelle);
    char b[256];
    double lo = 0.0, hi = 0.0;
    const double endHub = e.endlich ? s252::hub(e.kessel, kDauerS - kFensterS, kDauerS, &lo, &hi) : 0.0;
    const double hz = e.endlich && endHub > 0.02 * mal * schwelle ? s252::grundton(e.fluss) : 0.0;
    if (hz <= 0.0)
    {
        std::snprintf(b, sizeof b, "%s\t%d\t%.0f\t%.2f\t%.2f\t0\t0\t-200\t-1\t0\t0\n", name.c_str(), n, schwelle, mal, fl);
        return b;
    }
    const int wer = std::max(1, static_cast<int>(std::lround(hz / kFis)));
    const s252::Schall s = s252::schall(e.aussen, hz, kDauerS - kFensterS, kDauerS, ueb);
    const double stetig = endHub / std::max(1e-9, s252::hub(e.kessel, kDauerS - 3.0 * kFensterS, kDauerS - 2.0 * kFensterS));
    std::snprintf(b, sizeof b, "%s\t%d\t%.0f\t%.2f\t%.2f\t%d\t%+.1f\t%.1f\t%.3f\t%.3f\t%.1f\n", name.c_str(), n, schwelle, mal, fl, wer,
                  1200.0 * std::log2(hz / (wer * kFis)), s.la, s252::halbZeit(e.kessel, hz, endHub), stetig, lo / 1e3);
    return b;
}

void kennlinie(const std::string& name, const Lippe& l)
{
    // Bohrung wie in S250 / S251 gestreckt
    double lo = 1.0, hi = 1.25;
    for (int i = 0; i < 14; ++i)
    {
        const double m = 0.5 * (lo + hi);
        const Bohrung b = alphorn(m);
        const Raster r = rasterAus([&](double f) { return eingangsImpedanz(b, f); }, 700.0);
        if (medianTon(r, l) > 0.0)
            lo = m;
        else
            hi = m;
    }
    const Bohrung b = alphorn(0.5 * (lo + hi));
    const Raster genau = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::vector<ImpedanzMode> basis = roh, fit = passeAn(roh, b, roh.back().hz + 30.0);
    for (int it = 0; it < 3; ++it)
    {
        const Raster rr = rasterAus([&](double f) { return modal(fit, f); });
        for (std::size_t n = 0; n < basis.size() && n < genau.spitzen.size(); ++n)
        {
            std::size_t naechste = 0;
            for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                if (std::abs(rr.spitzen[i] - genau.spitzen[n]) < std::abs(rr.spitzen[naechste] - genau.spitzen[n])) naechste = i;
            basis[n].hz *= genau.spitzen[n] / rr.spitzen[naechste];
        }
        fit = passeAn(basis, b, roh.back().hz + 30.0);
    }
    const Raster rFit = rasterAus([&](double f) { return modal(fit, f); });
    std::fprintf(stderr, "%s: Lippe %s, Laenge ohne Mundstueck %.3f m, %zu Moden\n", name.c_str(), l.name, laenge(b) - 0.100, fit.size());

    // je Naturton die Orte (f_L, Schwelle, Ton) an der Modensumme
    constexpr std::size_t zahl = 16;
    std::vector<std::vector<Ort>> je(zahl);
    std::vector<Schwelle> alle;
    for (double fl = 25.0; fl < 1000.0; fl *= 1.001)
    {
        alle.clear();
        const Schwelle beste = schwelle(rFit, l, fl, &alle);
        std::vector<Ort> hier(zahl);
        for (const Schwelle& x : alle)
        {
            std::size_t n = 0;
            while (n + 1 < rFit.spitzen.size() && rFit.spitzen[n + 1] < x.hz) ++n;
            if (rFit.spitzen[n] > x.hz || n >= zahl) continue;
            if (hier[n].pm == 0.0 || x.pm < hier[n].pm) hier[n] = {fl, x.pm, x.hz, x.pm <= beste.pm * (1.0 + 1e-12)};
        }
        for (std::size_t n = 0; n < zahl; ++n)
            if (hier[n].pm > 0.0) je[n].push_back(hier[n]);
    }
    const Luft luft;
    const auto ueb = [b, luft](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        const Komplex zl = abschlussImpedanz(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * zl + km.d);
    };
    std::vector<std::function<std::string()>> auftraege;
    for (std::size_t n = 0; n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        Ort tal, aufZiel;
        for (const Ort& p : je[n])
            if (p.zuerst && (tal.pm == 0.0 || p.pm < tal.pm)) tal = p;
        for (std::size_t i = 0; i + 1 < je[n].size(); ++i)
        {
            const Ort &a = je[n][i], &c = je[n][i + 1];
            if (!a.zuerst || !c.zuerst || c.fl > a.fl * 1.0015 || (a.hz - ziel) * (c.hz - ziel) > 0.0) continue;
            const double t = (ziel - a.hz) / (c.hz - a.hz);
            const double pm = a.pm + t * (c.pm - a.pm);
            if (aufZiel.pm == 0.0 || pm < aufZiel.pm) aufZiel = {a.fl + t * (c.fl - a.fl), pm, ziel, true};
        }
        if (tal.pm <= 0.0) continue;
        const bool stimmen = aufZiel.pm > 0.0;
        const Ort ort = stimmen ? aufZiel : tal;
        if (gFeld)
        {
            for (const double mal : {1.25, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0})
            {
                if (mal * ort.pm > 32000.0) break;
                auftraege.emplace_back([=, &fit, &l, &ueb] {
                    std::string aus;
                    for (int i = -24; i <= 8; ++i)
                        aus += feldPunkt(name, static_cast<int>(n + 1), ort.pm, mal, ort.fl * std::exp(0.005 * i), fit, l, ueb);
                    return aus;
                });
            }
            continue;
        }
        auftraege.emplace_back([=, &fit, &l, &ueb] {
            std::string aus;
            double fl = ort.fl;
            const auto lauf = [&](double x, double druck) { return laufA(fit, l, x, druck); };
            for (const double mal : s252::kMal)
            {
                if (mal * ort.pm > 32000.0) break;
                if (!stimmen) fl = ort.fl;
                aus += s252::zeile(name, static_cast<int>(n + 1), ziel, ort.pm, s252::punkt(lauf, ueb, ziel, ort.pm, mal, fl, kFensterS, stimmen));
            }
            return aus;
        });
    }
    s252::parallel(auftraege, stdout);
}

}  // namespace

int main(int argc, char** argv)
{
    const char w = argc > 1 ? argv[1][0] : 'T';
    gFeld = argc > 2 && std::string(argv[2]) == "feld";
    if (gFeld)
        std::printf("# instrument\tn\tschwelle_pa\tmal\tfl_hz\tklingt_n\tcent\tLA_dB\thalb_s\tstetig\tkessel_min_kpa\n");
    else
        s252::kopf(stdout);
    kennlinie(w == 'P' ? "alphornP" : w == 'D' ? "alphornD" : "alphorn", w == 'P' ? kP : w == 'D' ? kD : kT);
    return 0;
}
