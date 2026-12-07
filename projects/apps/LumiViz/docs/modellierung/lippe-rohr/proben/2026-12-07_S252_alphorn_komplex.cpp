// S252, 34m-6, nach LR19 a / LR20 a: das Alphorn (Lippe D, Bohrung 3,457 m) am modalen Resonator mit komplexen Residuen.
//  1. Fassungen der Eingangsimpedanz aus den Polen von H = 1 / (C Z_L + D) (Probe 2026-12-07_S252_alphorn_pole.cpp) mit
//     komplexen Gewichten in der abgetasteten Form Z_d = R + dt * sum [g / (1 - e^{p dt} z^-1) + konj.]: 32 / 53 / 104 Pole,
//     angepasst bis zum letzten Pol; "passiv" = dazu ein reelles Restglied R, schwach an die genaue Impedanz bis 8 kHz
//     gebunden, und iterativ Zusatzgleichungen Re Z_d = kleiner positiver Wert an jeder Frequenz bis 24 kHz, an der der
//     Realteil negativ wird. Je Fassung: kleinster Realteil bis 24 kHz, Durchgriff, Haltepunkt LR2 (lr2 der Vorlage).
//  2. Der Kern im Zeitschritt: Zustand je Mode z_n[k] = e^{p dt} z_n[k-1] + dt u[k], p[k] = R u[k] + sum 2 Re(g_n z_n[k]),
//     also p = vorher + D u mit vorher = sum 2 Re(g_n e^{p dt} z_n[k-1]) und D = R + dt sum 2 Re g_n. Pruefung: die
//     Frequenzantwort der Impulsantwort gegen Z_d; Schwelle am Ton (3 s) gegen die Analyse an derselben Modensumme.
//  3. Kennfeld pp (1,25 S) und mf (2,06 S), Naturtoene 1-21, 17 Lippenfrequenzen (-6 % … +2 % um den Ort in 0,5 %), 12 s:
//     alter Kern (RohrKern, Spitzen von |Z|, reelle Gewichte) gegen den neuen, je mit Ort und S aus der eigenen Modensumme.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [threads = 4]
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <numbers>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace vorlage
{
#include "2026-12-07_S252_alphorn_pole.cpp"
}  // namespace vorlage

namespace
{
using namespace vorlage;

struct ModenZ
{
    ModenAus m;
    double rest = 0.0;
    [[nodiscard]] Komplex bei(double f) const { return m.bei(f) + rest; }
    [[nodiscard]] double durchgriff() const
    {
        double d = rest;
        for (const Komplex& g : m.g) d += 2.0 * g.real() / kRate;
        return d;
    }
};

/// Komplexe Gewichte an die genaue Eingangsimpedanz 30 Hz … fitBis (relativ gewichtet). `passiv`: Restglied, schwache
/// Bindung bis 8 kHz, Zusatzgleichungen fuer den Realteil bis 24 kHz.
/// art: 0 = nur anpassen; 1 = Restglied, Bindung bis 8 kHz, Zusatzgleichungen; 2 = nur Zusatzgleichungen.
ModenZ passeZ(const std::vector<Pol>& pole, const Bohrung& b, double fitBis, int art, int* runden, std::size_t* zusatz)
{
    const bool passiv = art == 1, zwang = art >= 1;
    const std::size_t n = pole.size(), u = 2 * n + (passiv ? 1 : 0);
    ModenZ z;
    for (const Pol& p : pole) z.m.pol.push_back(std::exp(p.p / static_cast<double>(kRate)));
    std::vector<Komplex> zeile(u);
    const auto basis = [&](double f) {
        const Komplex e = std::exp(Komplex(0.0, -2.0 * kPi * f / kRate));
        for (std::size_t i = 0; i < n; ++i)
        {
            const Komplex x = 1.0 / (1.0 - z.m.pol[i] * e) / static_cast<double>(kRate), y = 1.0 / (1.0 - std::conj(z.m.pol[i]) * e) / static_cast<double>(kRate);
            zeile[2 * i] = x + y;
            zeile[2 * i + 1] = Komplex(0.0, 1.0) * (x - y);
        }
        if (passiv) zeile[2 * n] = 1.0;
    };
    const auto dazu = [&](std::vector<double>& m, std::vector<double>& r, double w, Komplex rechts, bool nurReal) {
        const Komplex t = rechts * w;
        for (std::size_t i = 0; i < u; ++i)
        {
            const Komplex a = zeile[i] * w;
            r[i] += a.real() * t.real() + (nurReal ? 0.0 : a.imag() * t.imag());
            for (std::size_t j = i; j < u; ++j) m[i * u + j] += a.real() * zeile[j].real() * w + (nurReal ? 0.0 : a.imag() * zeile[j].imag() * w);
        }
    };
    std::vector<double> m0(u * u, 0.0), r0(u, 0.0);
    for (double f = 30.0; f <= fitBis; f += 1.0)
    {
        const Komplex t = eingangsImpedanz(b, f);
        basis(f);
        dazu(m0, r0, 1.0 / std::abs(t), t, false);
    }
    if (passiv)
        for (double f = fitBis + 10.0; f <= 8000.0; f += 10.0)
        {
            const Komplex t = eingangsImpedanz(b, f);
            basis(f);
            dazu(m0, r0, 0.2 / std::abs(t), t, false);
        }
    const auto loeseMit = [&](std::vector<double> m, const std::vector<double>& r) {
        double spur = 0.0;
        for (std::size_t i = 0; i < u; ++i)
        {
            spur += m[i * u + i];
            for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
        }
        for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * spur / static_cast<double>(u);
        const std::vector<double> x = loeseReell(m, r, u);
        z.m.g.clear();
        for (std::size_t i = 0; i < n; ++i) z.m.g.emplace_back(x[2 * i], x[2 * i + 1]);
        z.rest = passiv ? x[2 * n] : 0.0;
    };
    loeseMit(m0, r0);
    int runde = 0;
    std::set<int> schon;
    if (zwang)
        for (; runde < 60; ++runde)
        {
            std::vector<int> neu;
            for (int k = 2; k <= 4800; ++k)
                if (z.bei(5.0 * k).real() < 0.0 && !schon.count(k)) neu.push_back(k);
            if (neu.empty()) break;
            for (const int k : neu)
            {
                schon.insert(k);
                const double f = 5.0 * k;
                const double ziel = f <= 8000.0 ? std::max(2e4, eingangsImpedanz(b, f).real()) : 5e4;
                basis(f);
                dazu(m0, r0, 10.0 / ziel, ziel, true);
            }
            loeseMit(m0, r0);
        }
    if (runden) *runden = runde;
    if (zusatz) *zusatz = schon.size();
    return z;
}

/// Kleinster Realteil der abgetasteten Form 10 Hz … 24 kHz (Schritt 2 Hz).
double kleinsterRealteil(const ModenZ& z, double* wo)
{
    double klein = 1e300;
    for (double f = 10.0; f <= 24000.0; f += 2.0)
    {
        const double r = z.bei(f).real();
        if (r < klein)
        {
            klein = r;
            if (wo) *wo = f;
        }
    }
    return klein;
}

/// Groesster Faktor der Schwelle B / A am Tal von A, Naturtoene 2-21; `fehlt` zaehlt Naturtoene ohne eigene Schwelle
/// in B oder mit mehr als 30 Cent Abstand (dann gehoert die naechste Schwelle einem Nachbarn).
double schwellenFehler(const Raster& rFit, const std::vector<Schwelle>& ta, int* fehlt, double* cent)
{
    double fmax = 0.0, cmax = 0.0;
    int f = 0;
    for (std::size_t n = 1; n < 21 && n < ta.size(); ++n)
    {
        if (ta[n].pm <= 0.0) continue;
        std::vector<Schwelle> alle;
        (void)schwelle(rFit, kD, ta[n].fl, &alle);
        Schwelle bb;
        for (const Schwelle& s : alle)
            if (bb.pm == 0.0 || std::abs(std::log(s.hz / ta[n].hz)) < std::abs(std::log(bb.hz / ta[n].hz))) bb = s;
        const double c = bb.pm > 0.0 ? 1200.0 * std::log2(bb.hz / ta[n].hz) : 1e9;
        if (bb.pm <= 0.0 || std::abs(c) > 30.0)
        {
            ++f;
            continue;
        }
        fmax = std::max(fmax, std::abs(std::log(bb.pm / ta[n].pm)));
        cmax = std::max(cmax, std::abs(c));
    }
    if (fehlt) *fehlt = f;
    if (cent) *cent = cmax;
    return std::exp(fmax);
}

/// Der Kern mit komplexen Residuen.
class KernK
{
public:
    explicit KernK(const ModenZ& z) : m_pol(z.m.pol), m_g(z.m.g), m_zustand(z.m.pol.size(), 0.0), m_d(z.durchgriff()) {}
    [[nodiscard]] double vorher() const
    {
        double s = 0.0;
        for (std::size_t n = 0; n < m_pol.size(); ++n) s += 2.0 * (m_g[n] * m_pol[n] * m_zustand[n]).real();
        return s;
    }
    [[nodiscard]] double durchgriff() const { return m_d; }
    void nachher(double fluss)
    {
        for (std::size_t n = 0; n < m_pol.size(); ++n) m_zustand[n] = m_pol[n] * m_zustand[n] + fluss / kRate;
    }

private:
    std::vector<Komplex> m_pol, m_g, m_zustand;
    double m_d;
};

constexpr double kAnstiegS = 0.02;

template <class K> s252::Lauf laufK(K kern, const Lippe& l, double lippeHz, double druckPa, double dauerS, double fensterS)
{
    const Luft luft;
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.ruhe(lippeHz);
    double y = 0.0, v = 0.0;
    const auto spaet = frames - static_cast<std::size_t>(fensterS * kRate);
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
    return e;
}

/// Schwelle im Zeitschritt am erwarteten Ton (3 s; wie kernSchwelleAmTon in 2026-12-07_S250_alphorn.cpp).
template <class K> Schwelle schwelleAmTon(const K& kern, double fl, double zielHz, double von, double bis)
{
    Schwelle s;
    s.fl = fl;
    const auto ueberTon = [&](double druck, double& hz) {
        const s252::Lauf e = laufK(kern, kD, fl, druck, 3.0, 0.3);
        if (!e.endlich) return false;
        const double a1 = std::abs(s252::amp(e.kessel, zielHz, 0.6, 1.2)), a2 = std::abs(s252::amp(e.kessel, zielHz, 2.4, 3.0));
        hz = zielHz + std::arg(s252::amp(e.kessel, zielHz, 2.7, 3.0) / s252::amp(e.kessel, zielHz, 2.4, 2.7)) / (2.0 * kPi * 0.3);
        return a2 > 1e-9 * std::max(1.0, druck) && (a2 > a1 || 2.0 * a2 > 0.05 * druck);
    };
    const double lv = std::log(von), lb = std::log(bis);
    int erster = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && erster < 0; ++i)
        if (ueberTon(std::exp(lv + (lb - lv) * i / 12.0), hz)) erster = i;
    if (erster < 0) return s;
    if (erster == 0)
    {
        s.pm = von;
        s.hz = hz;
        return s;
    }
    double lo = lv + (lb - lv) * (erster - 1) / 12.0, hi = lv + (lb - lv) * erster / 12.0;
    for (int i = 0; i < 10; ++i)
    {
        const double m = 0.5 * (lo + hi);
        double h = 0.0;
        if (ueberTon(std::exp(m), h))
        {
            hi = m;
            hz = h;
        }
        else
            lo = m;
    }
    s.pm = std::exp(0.5 * (lo + hi));
    s.hz = hz;
    return s;
}

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    bool zuerst = false, aufZiel = false;
};

/// Je Naturton der Ort: der Ton an der Schwelle liegt auf n * Fis1 und der Naturton spricht zuerst an, sonst das Tal.
std::vector<Ort> orteVon(const Raster& rFit, std::size_t zahl)
{
    std::vector<std::vector<Ort>> je(zahl);
    std::vector<Schwelle> alle;
    for (double fl = 25.0; fl < 1000.0; fl *= 1.001)
    {
        alle.clear();
        const Schwelle beste = schwelle(rFit, kD, fl, &alle);
        std::vector<Ort> hier(zahl);
        for (const Schwelle& x : alle)
        {
            std::size_t n = 0;
            while (n + 1 < rFit.spitzen.size() && rFit.spitzen[n + 1] < x.hz) ++n;
            if (rFit.spitzen[n] > x.hz || n >= zahl) continue;
            if (hier[n].pm == 0.0 || x.pm < hier[n].pm) hier[n] = {fl, x.pm, x.hz, x.pm <= beste.pm * (1.0 + 1e-12), false};
        }
        for (std::size_t n = 0; n < zahl; ++n)
            if (hier[n].pm > 0.0) je[n].push_back(hier[n]);
    }
    std::vector<Ort> orte(zahl);
    for (std::size_t n = 0; n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        Ort tal, auf;
        for (const Ort& p : je[n])
            if (p.zuerst && (tal.pm == 0.0 || p.pm < tal.pm)) tal = p;
        for (std::size_t i = 0; i + 1 < je[n].size(); ++i)
        {
            const Ort &a = je[n][i], &c = je[n][i + 1];
            if (!a.zuerst || !c.zuerst || c.fl > a.fl * 1.0015 || (a.hz - ziel) * (c.hz - ziel) > 0.0) continue;
            const double t = (ziel - a.hz) / (c.hz - a.hz);
            const double pm = a.pm + t * (c.pm - a.pm);
            if (auf.pm == 0.0 || pm < auf.pm) auf = {a.fl + t * (c.fl - a.fl), pm, ziel, true, true};
        }
        orte[n] = auf.pm > 0.0 ? auf : tal;
    }
    return orte;
}

struct FeldPunkt
{
    int wer = 0;
    double cent = 0.0, la = -200.0, halb = -1.0, stetig = 0.0;
};

constexpr int kStelleVon = -12, kStelleBis = 4;  // Lippenfrequenz Ort * exp(0,005 i)
constexpr double kDauerS = 12.0, kFensterS = 0.6;

template <class K> FeldPunkt feldPunkt(const K& kern, double fl, double druck, const std::function<Komplex(double)>& ueb)
{
    FeldPunkt p;
    const s252::Lauf e = laufK(kern, kD, fl, druck, kDauerS, kFensterS);
    if (!e.endlich) return p;
    const double endHub = s252::hub(e.kessel, kDauerS - kFensterS, kDauerS);
    const double hz = endHub > 0.02 * druck ? s252::grundton(e.fluss) : 0.0;
    if (hz <= 0.0) return p;
    p.wer = std::max(1, static_cast<int>(std::lround(hz / kFis)));
    p.cent = 1200.0 * std::log2(hz / (p.wer * kFis));
    p.la = s252::schall(e.fluss, hz, kDauerS - kFensterS, kDauerS, ueb).la;
    p.halb = s252::halbZeit(e.kessel, hz, endHub);
    p.stetig = endHub / std::max(1e-9, s252::hub(e.kessel, kDauerS - 3.0 * kFensterS, kDauerS - 2.0 * kFensterS));
    return p;
}

struct Urteil
{
    bool klingt = false;
    double cent = 0.0, la = 0.0, halb = 0.0, breite = 0.0, mitteCent = 0.0;
};

Urteil urteile(const std::vector<FeldPunkt>& reihe, int n)
{
    Urteil u;
    std::vector<std::size_t> gut;
    for (std::size_t i = 0; i < reihe.size(); ++i)
        if (reihe[i].wer == n && std::abs(reihe[i].stetig - 1.0) < 0.03) gut.push_back(i);
    if (gut.empty()) return u;
    u.klingt = true;
    std::size_t best = gut[0];
    for (const std::size_t i : gut)
        if (std::abs(reihe[i].cent) < std::abs(reihe[best].cent)) best = i;
    u.cent = reihe[best].cent;
    u.la = reihe[best].la;
    u.halb = reihe[best].halb;
    u.breite = 0.5 * static_cast<double>(gut.size());
    u.mitteCent = reihe[gut[gut.size() / 2]].cent;
    return u;
}

}  // namespace

int main(int argc, char** argv)
{
    const unsigned threads = argc > 1 ? static_cast<unsigned>(std::atoi(argv[1])) : 4u;
    const Bohrung b = alphorn(kStreck);
    const Luft luft;
    std::printf("######## Alphorn, Lippe D, Streckung %.4f, %.3f m ohne Mundstueck\n", kStreck, laenge(b) - 0.100);
    const std::vector<Pol> pole = poleAus(b, 5200.0);
    const Raster genau = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
    const std::vector<Schwelle> ta = taeler(genau, kD);

    // --- 1. Fassungen
    std::printf("\n== 1. Fassungen der Eingangsimpedanz mit komplexen Residuen (abgetastete Form bei 48 kHz)\n");
    struct Fassung
    {
        std::string name;
        ModenZ z;
        double klein = 0.0, faktor = 0.0;
        int fehlt = 0;
    };
    std::vector<Fassung> fassungen;
    struct Plan
    {
        double polBis, fitBis;  // fitBis 0 = bis zum letzten Pol
        int art;
    };
    for (const auto& [polBis, fitWunsch, art] : {Plan{1500.0, 0.0, 0}, Plan{1500.0, 0.0, 1}, Plan{2500.0, 0.0, 0}, Plan{2500.0, 0.0, 1}, Plan{5000.0, 0.0, 0},
                                                 Plan{5000.0, 0.0, 1}, Plan{2500.0, 2000.0, 0}, Plan{2500.0, 2000.0, 2}, Plan{2500.0, 2000.0, 1},
                                                 Plan{2500.0, 1600.0, 2}, Plan{5000.0, 4500.0, 2}, Plan{5000.0, 2000.0, 2}})
    {
        std::vector<Pol> teil;
        for (const Pol& p : pole)
            if (p.hz < polBis) teil.push_back(p);
        int runden = 0;
        std::size_t zusatz = 0;
        Fassung f;
        const double fitBis = fitWunsch > 0.0 ? fitWunsch : teil.back().hz;
        f.z = passeZ(teil, b, fitBis, art, &runden, &zusatz);
        char name[160];
        std::snprintf(name, sizeof name, "%zu Pole bis %.0f Hz, angepasst bis %.0f Hz%s", teil.size(), teil.back().hz, fitBis,
                      art == 1 ? ", Restglied, Bindung bis 8 kHz, Zusatzgleichungen" : art == 2 ? ", Zusatzgleichungen fuer den Realteil" : "");
        f.name = name;
        double wo = 0.0;
        f.klein = kleinsterRealteil(f.z, &wo);
        const Raster rFit = rasterAus([&](double x) { return f.z.bei(x); });
        double cent = 0.0;
        f.faktor = schwellenFehler(rFit, ta, &f.fehlt, &cent);
        lr2(name, b, [&](double x) { return f.z.bei(x); }, teil.size(), teil.back().hz, f.z.durchgriff(), genau);
        std::printf("   >> kleinster Realteil 10 Hz-24 kHz: %+.4f MOhm bei %.0f Hz; Restglied %+.4f MOhm; Durchgriff %+.4f MOhm; Runden %d, "
                    "Zusatzgleichungen %zu; Schwelle B / A groesster Faktor %.3f, Ton %.1f Cent, fehlende Naturtoene %d\n",
                    f.klein / 1e6, wo, f.z.rest / 1e6, f.z.durchgriff() / 1e6, runden, zusatz, f.faktor, cent, f.fehlt);
        std::fflush(stdout);
        fassungen.push_back(std::move(f));
    }
    const Fassung* wahl = nullptr;
    for (const Fassung& f : fassungen)
        if (f.klein >= 0.0 && f.z.durchgriff() > 0.0 && f.fehlt == 0 && (!wahl || f.faktor < wahl->faktor)) wahl = &f;
    if (!wahl)
    {
        std::printf("\nKeine Fassung ist passiv und traegt alle Naturtoene; weiter mit der ersten.\n");
        wahl = &fassungen[0];
    }
    std::printf("\n>> Gewaehlt fuer 2 und 3 (passiv, alle Naturtoene, kleinster Faktor): %s\n", wahl->name.c_str());
    const ModenZ neuZ = wahl->z;
    const KernK kernNeu(neuZ);

    // --- 2. Kern im Zeitschritt
    std::printf("\n== 2. Der Kern mit komplexen Residuen im Zeitschritt\n");
    {
        // Impulsantwort gegen Z_d
        KernK k(neuZ);
        const std::size_t len = 1 << 18;
        std::vector<double> h(len);
        for (std::size_t i = 0; i < len; ++i)
        {
            const double u = i == 0 ? 1.0 : 0.0;
            h[i] = k.vorher() + k.durchgriff() * u;
            k.nachher(u);
        }
        double gross = 0.0;
        for (const double f : {46.0, 92.4, 185.0, 370.3, 500.0, 740.0, 1017.0, 1300.0, 2000.0, 5000.0, 12000.0})
        {
            Komplex s = 0.0;
            for (std::size_t i = 0; i < len; ++i) s += h[i] * std::exp(Komplex(0.0, -2.0 * kPi * f * static_cast<double>(i) / kRate));
            gross = std::max(gross, std::abs(20.0 * std::log10(std::abs(s) / std::abs(neuZ.bei(f)))));
        }
        std::printf("   Frequenzantwort der Impulsantwort (2^18 Takte) gegen Z_d an elf Frequenzen 46 Hz-12 kHz: groesste Abweichung %.4f dB\n", gross);
    }
    const Raster rNeu = rasterAus([&](double f) { return neuZ.bei(f); });
    const std::vector<Schwelle> tb = taeler(rNeu, kD);
    std::printf("   Schwelle im Zeitschritt am Ton (3 s) gegen die Analyse B am Tal von B:\n");
    for (const std::size_t n : {std::size_t{4}, std::size_t{8}, std::size_t{9}, std::size_t{10}, std::size_t{12}, std::size_t{16}})
    {
        const Schwelle s = tb[n - 1];
        if (s.pm <= 0.0)
        {
            std::printf("   %2zu: spricht in B nie zuerst an\n", n);
            continue;
        }
        const Schwelle c = schwelleAmTon(kernNeu, s.fl, s.hz, 0.25 * s.pm, 4.0 * s.pm);
        std::printf("   %2zu: f_L %.1f Hz, B %.0f Pa, Ton %.2f Hz | C / B %.3f, C - B %+.1f Cent\n", n, s.fl, s.pm, s.hz, c.pm > 0.0 ? c.pm / s.pm : 0.0,
                    c.pm > 0.0 ? 1200.0 * std::log2(c.hz / s.hz) : 0.0);
        std::fflush(stdout);
    }

    // Naturton 8: das Mass am Ton schlaegt schon am untersten Rasterpunkt an — steht dort wirklich ein Ton? Hub nach 12 s.
    {
        const Schwelle s = tb[7];
        std::printf("   Naturton 8 am Tal von B, Lauf 12 s: Blasdruck / B -> Hub im Kessel / Blasdruck, Naturton, Cent:");
        for (const double m : {0.25, 0.5, 0.8, 0.95, 1.05, 1.25})
        {
            const s252::Lauf e = laufK(kernNeu, kD, s.fl, m * s.pm, 12.0, 0.6);
            const double hub = s252::hub(e.kessel, 11.4, 12.0) / (m * s.pm);
            const double hz = hub > 0.02 ? s252::grundton(e.fluss) : 0.0;
            std::printf(" %.2f: %.4f", m, hub);
            if (hz > 0.0) std::printf(" (%ld, %+.1f)", std::lround(hz / kFis), 1200.0 * std::log2(hz / (std::lround(hz / kFis) * kFis)));
            std::printf(";");
        }
        std::printf("\n");
    }
    if (argc > 2) return 0;

    // --- 3. Kennfeld alt gegen neu
    std::printf("\n== 3. Kennfeld pp (1,25 S) und mf (2,06 S), Naturtoene 1-21: alter Kern (reelle Gewichte, Gueten aus |Z|) gegen den neuen\n");
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::vector<ImpedanzMode> basis = roh, alt = passeAn(roh, b, roh.back().hz + 30.0);
    for (int it = 0; it < 3; ++it)
    {
        const Raster rr = rasterAus([&](double f) { return modal(alt, f); });
        for (std::size_t n = 0; n < basis.size() && n < genau.spitzen.size(); ++n)
        {
            std::size_t naechste = 0;
            for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                if (std::abs(rr.spitzen[i] - genau.spitzen[n]) < std::abs(rr.spitzen[naechste] - genau.spitzen[n])) naechste = i;
            basis[n].hz *= genau.spitzen[n] / rr.spitzen[naechste];
        }
        alt = passeAn(basis, b, roh.back().hz + 30.0);
    }
    const RohrKern kernAlt(alt, kRate);
    const Raster rAlt = rasterAus([&](double f) { return modal(alt, f); });
    constexpr std::size_t zahl = 21;
    const std::vector<Ort> orteAlt = orteVon(rAlt, zahl), orteNeu = orteVon(rNeu, zahl);
    const std::function<Komplex(double)> ueb = [b, luft](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * abschlussImpedanz(b, hz, luft) + km.d);
    };
    const double mal[2] = {1.25, 2.06};
    const std::size_t stellen = static_cast<std::size_t>(kStelleBis - kStelleVon + 1);
    // feld[kern][n][mal][stelle]
    std::vector<FeldPunkt> feld(2 * zahl * 2 * stellen);
    const auto idx = [&](int k, std::size_t n, int m, std::size_t s) { return ((static_cast<std::size_t>(k) * zahl + n) * 2 + static_cast<std::size_t>(m)) * stellen + s; };
    std::vector<std::function<std::string()>> auftraege;
    for (int k = 0; k < 2; ++k)
        for (std::size_t n = 0; n < zahl; ++n)
            for (int m = 0; m < 2; ++m)
            {
                const Ort ort = (k == 0 ? orteAlt : orteNeu)[n];
                if (ort.pm <= 0.0) continue;
                auftraege.emplace_back([&, k, n, m, ort] {
                    for (std::size_t s = 0; s < stellen; ++s)
                    {
                        const double fl = ort.fl * std::exp(0.005 * (kStelleVon + static_cast<int>(s)));
                        feld[idx(k, n, m, s)] = k == 0 ? feldPunkt(kernAlt, fl, mal[m] * ort.pm, ueb) : feldPunkt(kernNeu, fl, mal[m] * ort.pm, ueb);
                    }
                    return std::string();
                });
            }
    s252::parallel(auftraege, stdout, threads);
    std::printf("    n | Ort alt: f_L Hz, S Pa %s| Ort neu: f_L Hz, S Pa | je pp, mf: alt Cent dB(A) halb s Breite %% || neu Cent dB(A) halb s Breite %% | Marke\n", "");
    std::vector<double> mitteAlt, mitteNeu;
    int aendern = 0;
    for (std::size_t n = 0; n < zahl; ++n)
    {
        std::printf("   %2zu | %6.1f %6.0f %s | %6.1f %6.0f %s |", n + 1, orteAlt[n].fl, orteAlt[n].pm, orteAlt[n].aufZiel ? "Ziel" : "Tal ", orteNeu[n].fl,
                    orteNeu[n].pm, orteNeu[n].aufZiel ? "Ziel" : "Tal ");
        std::string marke;
        for (int m = 0; m < 2; ++m)
        {
            Urteil u[2];
            for (int k = 0; k < 2; ++k)
            {
                const std::vector<FeldPunkt> reihe(feld.begin() + static_cast<std::ptrdiff_t>(idx(k, n, m, 0)),
                                                   feld.begin() + static_cast<std::ptrdiff_t>(idx(k, n, m, 0) + stellen));
                u[k] = urteile(reihe, static_cast<int>(n + 1));
                if (u[k].klingt)
                    std::printf(" %+6.1f %5.1f %5.2f %4.1f %s", u[k].cent, u[k].la, u[k].halb, u[k].breite, k == 0 ? "||" : "|");
                else
                    std::printf("  klingt nicht            %s", k == 0 ? "||" : "|");
                if (m == 1 && n >= 3 && n <= 11 && u[k].klingt) (k == 0 ? mitteAlt : mitteNeu).push_back(u[k].mitteCent);
            }
            const bool tA = u[0].klingt && std::abs(u[0].cent) <= 10.0, tN = u[1].klingt && std::abs(u[1].cent) <= 10.0;
            if (tA != tN) marke += m == 0 ? " pp:Urteil" : " mf:Urteil";
            if (u[0].klingt && u[1].klingt)
            {
                if (std::abs(u[0].cent - u[1].cent) > 5.0) marke += m == 0 ? " pp:Cent" : " mf:Cent";
                if (std::abs(u[0].la - u[1].la) > 2.0) marke += m == 0 ? " pp:dB" : " mf:dB";
            }
        }
        if (!marke.empty()) ++aendern;
        std::printf("%s\n", marke.c_str());
    }
    const auto median = [](std::vector<double> v) {
        if (v.empty()) return 0.0;
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    };
    std::printf("   Median der Mitte des klingenden Bereichs im mf, Naturtoene 4-12: alt %+.1f Cent (%zu), neu %+.1f Cent (%zu)\n", median(mitteAlt),
                mitteAlt.size(), median(mitteNeu), mitteNeu.size());
    std::printf("   Naturtoene mit Marke (Urteil +-10 Cent anders, mehr als 5 Cent oder 2 dB): %d von %zu\n", aendern, zahl);
    return 0;
}
