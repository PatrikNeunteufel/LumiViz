// S252, 34m-6, LR20 a: das Alphorn mit Moden aus richtigen Polen. Bohrung nach Herleitung §4.1 mit der Lippe D gestreckt
// (1,0964 * 0,9933, 3,457 m ohne Mundstueck, LR19 a).
//  1. Pole aus der reellen Achse: H(f) = 1 / (C Z_L + D) (derselbe Nenner wie die Eingangsimpedanz). Je Spitze von |H| ein
//     Pol aus einer lokalen rationalen Anpassung H ~ R / (s - p) + c (komplexe kleinste Quadrate im Fenster um die Spitze);
//     Gegenprobe: Guete aus der Halbwertsbreite von |H|^2. Vergleich mit `impedanzModen` (Guete aus der Breite von |Z|).
//  2. Eingangsimpedanz aus diesen Polen bis 1,5 kHz (Gewichte nicht negativ wie `passeAn`): Haltepunkt LR2 neu, gegen die
//     bisherige Modensumme (Spitzen von |Z|, Frequenzen nachgefuehrt).
//  3. Ausgang p(1 m) / U aus den Polen bis 5 / 6 / 8 kHz mit komplexen Gewichten, angepasst an der abgetasteten Form
//     dt / (1 - e^{p dt} e^{-i w dt}) (so rechnet der Takt), relativ gewichtet.
//  4. Zeitbereich: zwei Naturtoene, Pegel aus dem Modenausgang gegen den Pegel aus dem Fluss mit der genauen Uebertragung.
// Bau: 2026-12-06_S245_bau.bat.
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

namespace
{

const double kStreck = 1.0964 * 0.9933;
constexpr double kRasterHz = 0.25;

struct Pol
{
    double hz = 0.0, q = 0.0, qBreite = 0.0, spitzeHz = 0.0;
    Komplex p;  // rad/s
};

Komplex hVon(const Bohrung& b, double f)
{
    const Luft luft;
    const Kettenmatrix km = kettenmatrix(b, f, luft);
    return 1.0 / (km.c * abschlussImpedanz(b, f, luft) + km.d);
}

/// n x n komplex, Gauss mit Spaltenpivot.
std::vector<Komplex> loese(std::vector<Komplex> a, std::vector<Komplex> r, std::size_t n)
{
    for (std::size_t s = 0; s < n; ++s)
    {
        std::size_t p = s;
        for (std::size_t i = s + 1; i < n; ++i)
            if (std::abs(a[i * n + s]) > std::abs(a[p * n + s])) p = i;
        if (p != s)
        {
            for (std::size_t j = 0; j < n; ++j) std::swap(a[s * n + j], a[p * n + j]);
            std::swap(r[s], r[p]);
        }
        for (std::size_t i = s + 1; i < n; ++i)
        {
            const Komplex f = a[i * n + s] / a[s * n + s];
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            r[i] -= f * r[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        Komplex x = r[s];
        for (std::size_t j = s + 1; j < n; ++j) x -= a[s * n + j] * r[j];
        r[s] = x / a[s * n + s];
    }
    return r;
}

std::vector<double> loeseReell(std::vector<double> a, std::vector<double> r, std::size_t n)
{
    for (std::size_t s = 0; s < n; ++s)
    {
        std::size_t p = s;
        for (std::size_t i = s + 1; i < n; ++i)
            if (std::abs(a[i * n + s]) > std::abs(a[p * n + s])) p = i;
        if (p != s)
        {
            for (std::size_t j = 0; j < n; ++j) std::swap(a[s * n + j], a[p * n + j]);
            std::swap(r[s], r[p]);
        }
        for (std::size_t i = s + 1; i < n; ++i)
        {
            const double f = a[i * n + s] / a[s * n + s];
            if (f == 0.0) continue;
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            r[i] -= f * r[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        double x = r[s];
        for (std::size_t j = s + 1; j < n; ++j) x -= a[s * n + j] * r[j];
        r[s] = x / a[s * n + s];
    }
    return r;
}

/// Pole aus den Spitzen von |H| bis `bis`.
std::vector<Pol> poleAus(const Bohrung& b, double bis)
{
    std::vector<Komplex> h;
    const double von = 15.0;
    for (double f = von; f <= bis + 40.0; f += kRasterHz) h.push_back(hVon(b, f));
    std::vector<std::size_t> spitzen;
    for (std::size_t i = 1; i + 1 < h.size(); ++i)
        if (std::abs(h[i]) > std::abs(h[i - 1]) && std::abs(h[i]) >= std::abs(h[i + 1])) spitzen.push_back(i);
    std::vector<Pol> pole;
    for (std::size_t k = 0; k < spitzen.size(); ++k)
    {
        const std::size_t i = spitzen[k];
        const double f0 = von + static_cast<double>(i) * kRasterHz;
        if (f0 > bis) break;
        // Fenster: 0,35 mal der Abstand zum naechsten Nachbarn, hoechstens 12 Hz
        double nachbar = 1e9;
        if (k > 0) nachbar = std::min(nachbar, static_cast<double>(i - spitzen[k - 1]) * kRasterHz);
        if (k + 1 < spitzen.size()) nachbar = std::min(nachbar, static_cast<double>(spitzen[k + 1] - i) * kRasterHz);
        const double halb = std::min(12.0, 0.35 * nachbar);
        const auto w = static_cast<std::size_t>(std::max(3.0, halb / kRasterHz));
        const std::size_t a = i > w ? i - w : 0, e = std::min(h.size() - 1, i + w);
        // H s = p H + q + c s  (s auf die Kreisfrequenz der Spitze bezogen)
        const double w0 = 2.0 * kPi * f0;
        std::vector<Komplex> m(9, 0.0), r(3, 0.0);
        for (std::size_t j = a; j <= e; ++j)
        {
            const Komplex s(0.0, (von + static_cast<double>(j) * kRasterHz) / f0);
            const Komplex zeile[3] = {h[j], 1.0, s};
            const Komplex rechts = h[j] * s;
            for (int x = 0; x < 3; ++x)
            {
                r[static_cast<std::size_t>(x)] += std::conj(zeile[x]) * rechts;
                for (int y = 0; y < 3; ++y) m[static_cast<std::size_t>(x * 3 + y)] += std::conj(zeile[x]) * zeile[y];
            }
        }
        const std::vector<Komplex> x = loese(m, r, 3);
        Pol p;
        p.p = x[0] * w0;
        p.spitzeHz = f0;
        p.hz = std::abs(p.p) / (2.0 * kPi);
        p.q = -std::abs(p.p) / (2.0 * p.p.real());
        // Gegenprobe: Halbwertsbreite von |H|^2
        const double halbwert = 0.5 * std::norm(h[i]);
        std::size_t l = i, rr = i;
        while (l > 0 && std::norm(h[l]) > halbwert && (k == 0 || l > spitzen[k - 1])) --l;
        while (rr + 1 < h.size() && std::norm(h[rr]) > halbwert && (k + 1 >= spitzen.size() || rr < spitzen[k + 1])) ++rr;
        p.qBreite = std::norm(h[l]) <= halbwert && std::norm(h[rr]) <= halbwert ? f0 / (static_cast<double>(rr - l) * kRasterHz) : 0.0;
        if (p.p.real() < 0.0 && p.hz > 0.5 * f0 && p.hz < 1.5 * f0) pole.push_back(p);
    }
    return pole;
}

struct Raster2
{
    std::vector<double> spitzen, hoehe;
};

template <typename Z> Raster2 spitzenVon(Z&& z, double bis)
{
    Raster2 r;
    double a = 0.0, c = 0.0;
    int i = 0;
    for (double f = 15.0; f <= bis; f += 0.1, ++i)
    {
        const double d = std::abs(z(f));
        if (i >= 2 && c > a && c >= d)
        {
            const double v = 0.5 * (a - d) / (a - 2.0 * c + d);
            r.spitzen.push_back(f - 0.1 + v * 0.1);
            r.hoehe.push_back(c - 0.25 * (a - d) * v);
        }
        a = c;
        c = d;
    }
    return r;
}

void lr2(const char* name, const Bohrung& b, const std::function<Komplex(double)>& zm, std::size_t zahl, double bisHz, double durchgriff,
         const Raster& genau)
{
    std::printf("\n== 2. %s: %zu Moden bis %.0f Hz, Durchgriff bei 48 kHz %+.3f MOhm\n", name, zahl, bisHz, durchgriff / 1e6);
    const Raster2 g = spitzenVon([&](double f) { return eingangsImpedanz(b, f); }, 1100.0), m = spitzenVon(zm, 1100.0);
    std::printf("   Spitzen 1-22, Cent / Hoehe %%:");
    double c16 = 0, h16 = 0, c22 = 0, h22 = 0;
    for (std::size_t n = 0; n < 22 && n < g.spitzen.size(); ++n)
    {
        std::size_t best = 0;
        for (std::size_t i = 0; i < m.spitzen.size(); ++i)
            if (std::abs(m.spitzen[i] - g.spitzen[n]) < std::abs(m.spitzen[best] - g.spitzen[n])) best = i;
        const double cent = 1200.0 * std::log2(m.spitzen[best] / g.spitzen[n]), hoehe = 100.0 * (m.hoehe[best] / g.hoehe[n] - 1.0);
        std::printf(" %+.2f/%+.1f", cent, hoehe);
        (n < 16 ? c16 : c22) = std::max(n < 16 ? c16 : c22, std::abs(cent));
        (n < 16 ? h16 : h22) = std::max(n < 16 ? h16 : h22, std::abs(hoehe));
    }
    std::printf("\n   groesste Abweichung Spitzen 1-16: %.2f Cent, %.1f %%; 17-22: %.2f Cent, %.1f %%\n", c16, h16, c22, h22);
    // |Z| ueberall
    for (const auto& [von, bis] : {std::pair{30.0, 1000.0}, std::pair{1000.0, 1500.0}})
    {
        double gross = 0.0, wo = 0.0, quad = 0.0;
        int zahl = 0;
        for (double f = von; f <= bis; f += 0.5)
        {
            const double db = 20.0 * std::log10(std::abs(zm(f)) / std::abs(eingangsImpedanz(b, f)));
            quad += db * db;
            ++zahl;
            if (std::abs(db) > std::abs(gross))
            {
                gross = db;
                wo = f;
            }
        }
        std::printf("   |Z| %4.0f-%4.0f Hz: groesster Fehler %+.2f dB bei %.1f Hz, rms %.2f dB\n", von, bis, gross, wo, std::sqrt(quad / zahl));
    }
    // Schwelle B / A am Tal von A je Naturton
    // Passivitaet: kleinster Realteil der Modensumme 20 Hz - 20 kHz
    {
        double klein = 1e300, wo = 0.0;
        for (double f = 20.0; f <= 20000.0; f += 2.0)
            if (zm(f).real() < klein)
            {
                klein = zm(f).real();
                wo = f;
            }
        std::printf("   kleinster Realteil der Modensumme 20 Hz-20 kHz: %+.4f MOhm bei %.0f Hz\n", klein / 1e6, wo);
    }
    const Raster rFit = rasterAus(zm);
    const std::vector<Schwelle> ta = taeler(genau, kD);
    std::printf("   Schwelle B / A (Ton B - A Cent) an der Lippenfrequenz des Tals von A, Naturtoene 2-21:\n   ");
    double fmax = 0.0, cmax = 0.0;
    for (std::size_t n = 1; n < 21 && n < ta.size(); ++n)
    {
        if (ta[n].pm <= 0.0)
        {
            std::printf(" %zu: -", n + 1);
            continue;
        }
        // die Schwelle von B, die demselben Naturton gehoert
        std::vector<Schwelle> alle;
        (void)schwelle(rFit, kD, ta[n].fl, &alle);
        Schwelle bb;
        for (const Schwelle& s : alle)
            if (bb.pm == 0.0 || std::abs(std::log(s.hz / ta[n].hz)) < std::abs(std::log(bb.hz / ta[n].hz))) bb = s;
        if (bb.pm <= 0.0)
        {
            std::printf(" %zu: keine", n + 1);
            continue;
        }
        const double v = bb.pm / ta[n].pm, c = 1200.0 * std::log2(bb.hz / ta[n].hz);
        std::printf(" %zu: %.3f (%+.1f)", n + 1, v, c);
        fmax = std::max(fmax, std::abs(std::log(v)));
        cmax = std::max(cmax, std::abs(c));
    }
    std::printf("\n   groesster Faktor %.3f, groesste Abweichung des Tons %.1f Cent\n", std::exp(fmax), cmax);
    // B am eigenen Tal gegen A am eigenen Tal (der Naturton spricht dort jeweils zuerst an)
    const std::vector<Schwelle> tb = taeler(rFit, kD);
    std::printf("   B am eigenen Tal / A am eigenen Tal (Ton B - A Cent; f_L B / A):\n   ");
    for (std::size_t n = 1; n < 21 && n < ta.size() && n < tb.size(); ++n)
    {
        if (ta[n].pm <= 0.0 || tb[n].pm <= 0.0)
            std::printf(" %zu: %s", n + 1, tb[n].pm <= 0.0 ? "B nie zuerst" : "A nie zuerst");
        else
            std::printf(" %zu: %.3f (%+.1f; %.3f)", n + 1, tb[n].pm / ta[n].pm, 1200.0 * std::log2(tb[n].hz / ta[n].hz), tb[n].fl / ta[n].fl);
    }
    std::printf("\n");
}

struct ModenAus
{
    std::vector<Komplex> pol;  // e^{p dt}
    std::vector<Komplex> g;
    [[nodiscard]] Komplex bei(double f) const
    {
        const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * f / kRate));
        Komplex s = 0.0;
        for (std::size_t n = 0; n < pol.size(); ++n) s += g[n] / (1.0 - pol[n] * z) + std::conj(g[n]) / (1.0 - std::conj(pol[n]) * z);
        return s / static_cast<double>(kRate);
    }
};

ModenAus passeAusgangAn(const std::vector<Pol>& pole, const std::function<Komplex(double)>& ziel, double bisHz)
{
    const std::size_t n = pole.size(), u = 2 * n;
    ModenAus a;
    for (const Pol& p : pole) a.pol.push_back(std::exp(p.p / static_cast<double>(kRate)));
    std::vector<double> m(u * u, 0.0), r(u, 0.0);
    std::vector<Komplex> zeile(u);
    for (double f = 30.0; f <= bisHz; f += 1.0)
    {
        const Komplex t = ziel(f);
        const double w = 1.0 / std::abs(t);
        const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * f / kRate));
        for (std::size_t i = 0; i < n; ++i)
        {
            const Komplex x = 1.0 / (1.0 - a.pol[i] * z) / static_cast<double>(kRate), y = 1.0 / (1.0 - std::conj(a.pol[i]) * z) / static_cast<double>(kRate);
            zeile[2 * i] = (x + y) * w;                       // Realteil des Gewichts
            zeile[2 * i + 1] = Komplex(0.0, 1.0) * (x - y) * w;  // Imaginaerteil
        }
        const Komplex rechts = t * w;
        for (std::size_t i = 0; i < u; ++i)
        {
            r[i] += zeile[i].real() * rechts.real() + zeile[i].imag() * rechts.imag();
            for (std::size_t j = i; j < u; ++j) m[i * u + j] += zeile[i].real() * zeile[j].real() + zeile[i].imag() * zeile[j].imag();
        }
    }
    double spur = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        spur += m[i * u + i];
        for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
    }
    for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * spur / static_cast<double>(u);
    const std::vector<double> x = loeseReell(m, r, u);
    for (std::size_t i = 0; i < n; ++i) a.g.emplace_back(x[2 * i], x[2 * i + 1]);
    return a;
}

void pruefeAusgang(const char* name, const ModenAus& a, const std::function<Komplex(double)>& ziel)
{
    double unten = 0.0, oben = 0.0, woU = 0.0, woO = 0.0, pegel = 0.0;
    for (const int n : {4, 8, 12, 16})
    {
        for (const int steil : {1, 2})
            for (const bool aBew : {true, false})
            {
                double genau = 0.0, fit = 0.0;
                for (int k = 1; k * n * kFis <= 5000.0; ++k)
                {
                    const double f = k * n * kFis;
                    const double u = std::pow(static_cast<double>(k), -steil);
                    const double w = std::pow(10.0, 0.1 * (aBew ? s252::aDb(f) : s252::kDb(f)));
                    genau += w * u * u * std::norm(ziel(f));
                    fit += w * u * u * std::norm(a.bei(f));
                }
                const double d = 10.0 * std::log10(fit / genau);
                if (std::abs(d) > std::abs(pegel)) pegel = d;
            }
        for (int k = 1; k * n * kFis <= 5000.0; ++k)
        {
            const double f = k * n * kFis;
            const double db = 20.0 * std::log10(std::abs(a.bei(f)) / std::abs(ziel(f)));
            double& g = f < 1400.0 ? unten : oben;
            double& wo = f < 1400.0 ? woU : woO;
            if (std::abs(db) > std::abs(g))
            {
                g = db;
                wo = f;
            }
        }
    }
    // dazu der Fehler ueberall auf dem Raster (nicht nur an den Teiltoenen)
    double rms = 0.0, gross = 0.0;
    int zahl = 0;
    for (double f = 40.0; f <= 5000.0; f += 2.0)
    {
        const double db = 20.0 * std::log10(std::abs(a.bei(f)) / std::abs(ziel(f)));
        rms += db * db;
        gross = std::max(gross, std::abs(db));
        ++zahl;
    }
    std::printf("   %-34s %3zu Moden, %4zu Mult. | Teiltoene < 1,4 kHz %+6.2f dB (%.0f Hz), darueber %+6.2f dB (%.0f Hz) | Pegel A/K %+5.2f dB | "
                "Raster 40-5000 Hz: rms %.2f, groesster %.2f dB\n",
                name, a.pol.size(), 8 * a.pol.size(), unten, woU, oben, woO, pegel, std::sqrt(rms / zahl), gross);
}

}  // namespace

int main()
{
    const Bohrung b = alphorn(kStreck);
    const Luft luft;
    std::printf("######## Alphorn, Lippe D, Streckung %.4f, %.3f m ohne Mundstueck\n", kStreck, laenge(b) - 0.100);

    // --- 1. Pole
    const std::vector<Pol> pole = poleAus(b, 8200.0);
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::printf("\n== 1. Pole aus H = 1 / (C Z_L + D): %zu bis 8,2 kHz; impedanzModen: %zu bis 1,5 kHz\n", pole.size(), roh.size());
    std::printf("    n   Pol Hz    Guete (Anpassung)  Guete (Breite von |H|^2) | impedanzModen: Hz     Guete  | Hz neu - alt Cent  Guete neu / alt\n");
    for (std::size_t n = 0; n < pole.size() && pole[n].hz < 1500.0; ++n)
    {
        std::size_t best = 0;
        for (std::size_t i = 0; i < roh.size(); ++i)
            if (std::abs(roh[i].hz - pole[n].hz) < std::abs(roh[best].hz - pole[n].hz)) best = i;
        const bool passt = std::abs(roh[best].hz - pole[n].hz) < 20.0;
        std::printf("   %2zu  %8.2f   %8.2f            %8.2f          |", n + 1, pole[n].hz, pole[n].q, pole[n].qBreite);
        if (passt)
            std::printf("  %8.2f  %8.2f  |    %+7.1f          %6.2f\n", roh[best].hz, roh[best].q, 1200.0 * std::log2(pole[n].hz / roh[best].hz), pole[n].q / roh[best].q);
        else
            std::printf("  keine Mode in 20 Hz   |\n");
    }
    std::printf("   darueber (Auszug): ");
    for (std::size_t n = 0; n < pole.size(); ++n)
        if (pole[n].hz >= 1500.0 && (n % 8 == 0)) std::printf(" %.0f Hz Q %.1f (%.1f);", pole[n].hz, pole[n].q, pole[n].qBreite);
    std::printf("\n   Zahl der Pole bis 1,5 / 5 / 6 / 8 kHz:");
    for (const double g : {1500.0, 5000.0, 6000.0, 8000.0})
        std::printf(" %td", std::count_if(pole.begin(), pole.end(), [&](const Pol& p) { return p.hz < g; }));
    std::printf("\n");

    // --- 2. Eingangsimpedanz
    const Raster genau = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
    std::vector<ImpedanzMode> basis = roh, alt = passeAn(roh, b, roh.back().hz + 30.0);
    {
        const Raster2 g = spitzenVon([&](double f) { return eingangsImpedanz(b, f); }, 1100.0);
        for (int it = 0; it < 3; ++it)
        {
            const Raster2 rr = spitzenVon([&](double f) { return modal(alt, f); }, 1100.0);
            for (std::size_t n = 0; n < basis.size() && n < g.spitzen.size(); ++n)
            {
                std::size_t naechste = 0;
                for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                    if (std::abs(rr.spitzen[i] - g.spitzen[n]) < std::abs(rr.spitzen[naechste] - g.spitzen[n])) naechste = i;
                basis[n].hz *= g.spitzen[n] / rr.spitzen[naechste];
            }
            alt = passeAn(basis, b, roh.back().hz + 30.0);
        }
    }
    const auto pruefe = [&](const char* name, const std::vector<ImpedanzMode>& fit) {
        lr2(name, b, [&](double f) { return modal(fit, f); }, fit.size(), fit.back().hz, durchgriffAus(fit, kRate), genau);
    };
    pruefe("alt (Spitzen von |Z|, nachgefuehrt)", alt);
    std::vector<ImpedanzMode> neuRoh;
    for (const Pol& p : pole)
        if (p.hz < 1500.0) neuRoh.push_back({p.hz, p.q, 1.0});
    const std::vector<ImpedanzMode> neu = passeAn(neuRoh, b, neuRoh.back().hz + 30.0);
    pruefe("neu (Pole aus H, bis 1,5 kHz, Gewichte reell nicht negativ)", neu);
    std::vector<ImpedanzMode> neuRoh25;
    for (const Pol& p : pole)
        if (p.hz < 2500.0) neuRoh25.push_back({p.hz, p.q, 1.0});
    const std::vector<ImpedanzMode> neu25 = passeAn(neuRoh25, b, 1530.0);
    pruefe("neu (Pole aus H, bis 2,5 kHz, angepasst bis 1,53 kHz, Gewichte reell nicht negativ)", neu25);
    // dieselben Pole mit komplexen Gewichten (Residuen), abgetastete Form, relativ gewichtet: die Phase zwischen den Spitzen
    for (const auto& [polBis, fitBis] : {std::pair{1500.0, 1500.0}, std::pair{2500.0, 2000.0}, std::pair{5000.0, 4500.0}})
    {
        std::vector<Pol> teil;
        for (const Pol& p : pole)
            if (p.hz < polBis) teil.push_back(p);
        const ModenAus zk = passeAusgangAn(teil, [&](double f) { return eingangsImpedanz(b, f); }, fitBis);
        double d = 0.0;
        for (const Komplex& g : zk.g) d += 2.0 * g.real() / kRate;
        char name[128];
        std::snprintf(name, sizeof name, "neu, komplexe Gewichte (Pole bis %.1f kHz, angepasst 30 Hz-%.1f kHz)", polBis / 1e3, fitBis / 1e3);
        lr2(name, b, [&](double f) { return zk.bei(f); }, teil.size(), teil.back().hz, d, genau);
        std::fflush(stdout);
    }
    std::fflush(stdout);

    // --- 3. ModenAus
    const auto ueb = [&](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * abschlussImpedanz(b, hz, luft) + km.d);
    };
    std::printf("\n== 3. Ausgang p(1 m) / U aus Moden mit Polen aus H, komplexe Gewichte (Grenze 0,5 dB an den Teiltoenen, 0,3 dB im Pegel)\n");
    ModenAus bester;
    for (const double g : {1500.0, 5000.0, 6000.0, 8000.0})
    {
        std::vector<Pol> teil;
        for (const Pol& p : pole)
            if (p.hz < g) teil.push_back(p);
        const ModenAus a = passeAusgangAn(teil, ueb, g >= 8000.0 ? 8000.0 : std::min(g, 5200.0));
        char name[64];
        std::snprintf(name, sizeof name, "Pole bis %.1f kHz", g / 1e3);
        pruefeAusgang(name, a, ueb);
        if (g == 8000.0) bester = a;  // angepasst 30 Hz - 8 kHz
        for (const auto& [von, bis] : {std::pair{5000.0, 8000.0}, std::pair{8000.0, 12000.0}})
        {
            double gross = 0.0;
            for (double f = von; f <= bis; f += 5.0) gross = std::max(gross, std::abs(20.0 * std::log10(std::abs(a.bei(f)) / std::abs(ueb(f)))));
            std::printf("      ausserhalb: %.0f-%.0f kHz groesster Fehler %.1f dB\n", von / 1e3, bis / 1e3, gross);
        }
        std::fflush(stdout);
    }

    // --- 4. Zeitbereich: RohrKern mit den neuen Moden, ModenAus aus der Modenbank (Pole bis 6 kHz) gegen den Fluss mal genaue Uebertragung
    std::printf("\n== 4. Zeitbereich (12 s, 2,06 mal Schwelle am Tal der neuen Modensumme): Pegel in 1 m\n");
    const Raster rNeu = rasterAus([&](double f) { return modal(neu, f); });
    const std::vector<Schwelle> tn = taeler(rNeu, kD);
    for (const std::size_t n : {std::size_t{8}, std::size_t{16}})
    {
        const Schwelle ort = tn[n - 1];
        if (ort.pm <= 0.0) continue;
        RohrKern kern(neu, kRate);
        const double dauer = 12.0, dt = 1.0 / kRate, druckZiel = 2.06 * ort.pm;
        const auto frames = static_cast<std::size_t>(dauer * kRate);
        std::vector<double> fluss(frames), aus(frames);
        std::vector<Komplex> z(bester.pol.size(), 0.0);
        const double wl = 2.0 * kPi * ort.fl, ruhe = kD.ruhe(ort.fl);
        double y = 0.0, v = 0.0;
        for (std::size_t i = 0; i < frames; ++i)
        {
            const double druck = druckZiel * std::min(1.0, static_cast<double>(i) * dt / 0.02);
            const double vorher = kern.vorher(), d = kern.durchgriff();
            const double h = std::max(0.0, ruhe + y);
            const double ka = kD.breite * h * std::sqrt(2.0 / luft.dichte);
            const double x = druck - vorher;
            double u = 0.0;
            if (ka > 0.0)
            {
                const double a2 = ka * ka;
                u = x >= 0.0 ? 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x)) : -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
            }
            const double dp = x - d * u;
            v += dt * (dp / kD.mu - wl / kD.q * v - wl * wl * y);
            y += dt * v;
            kern.nachher(u);
            fluss[i] = u;
            double s = 0.0;
            for (std::size_t m = 0; m < z.size(); ++m)
            {
                z[m] = bester.pol[m] * z[m] + dt * u;
                s += 2.0 * (bester.g[m] * z[m]).real();
            }
            aus[i] = s;
        }
        const double hz = s252::grundton(fluss);
        const s252::Schall genauS = s252::schall(fluss, hz, dauer - 0.6, dauer, ueb);
        const s252::Schall modenS = s252::schall(aus, hz, dauer - 0.6, dauer, [](double) { return Komplex(1.0, 0.0); });
        std::printf("   Naturton %2zu: f_L %.1f Hz, P %.0f Pa, Ton %.2f Hz (%+.1f Cent gg. n Fis1) | aus dem Fluss mal genaue Uebertragung: LZ %.2f LA %.2f LK %.2f, "
                    "Schwerpunkt %.0f Hz | Modenausgang: LZ %.2f LA %.2f LK %.2f, Schwerpunkt %.0f Hz | Differenz LA %+.2f dB\n",
                    n, ort.fl, druckZiel, hz, hz > 0.0 ? 1200.0 * std::log2(hz / (n * kFis)) : 0.0, genauS.lz, genauS.la, genauS.lk, genauS.schwerpunkt,
                    modenS.lz, modenS.la, modenS.lk, modenS.schwerpunkt, modenS.la - genauS.la);
    }
    return 0;
}
