// S252, 34m-6 Abstrahlung (Schleife): die genaue Uebertragung p(1 m) / p+ (Welle am Ende des Zylinders, vor dessen
// Verlusten — wie `SchleifenFilter::abstrahlung` des Kerns) gegen ein FIR: feste Laenge 128 … 2048 Takte und die Kuerzung
// wie `firAus` (99,99 % der Energie, hoechstens 2048). Dazu das Mischen zweier Saetze (Zug zu / Zug ganz) nach der Zuglaenge.
// Nur Frequenzbereich, kein Zeitschritt. Bau: 2026-12-06_S245_bau.bat.
#define main s250_main
#include "2026-12-07_S250_zeitschritt.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

namespace
{

Komplex genau(const Instrument& in, double hz)
{
    const Luft luft;
    const double zc = luft.dichte * luft.schall / (kPi * in.zylR * in.zylR);
    const Komplex g = wellenzahl(in.zylR, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
    const Kettenmatrix km = kettenmatrix(in.rest, hz, luft);
    const Komplex zl = abschlussImpedanz(in.rest, hz, luft);
    const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
    const Komplex r = (z - zc) / (z + zc);
    return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) * std::exp(-g * in.zylL) * (1.0 - r) / zc / (km.c * zl + km.d);
}

/// Die Impulsantwort (kN Takte Periode), die ersten m Werte, ohne Blende.
std::vector<double> roh(const Instrument& in, std::size_t m)
{
    std::vector<Komplex> x(kN / 2 + 1);
    for (std::size_t k = 1; k <= kN / 2; ++k) x[k] = genau(in, static_cast<double>(k) * kRate / kN);
    x[0] = 0.0;
    x[kN / 2] = x[kN / 2].real();
    std::vector<double> h(m);
    for (std::size_t j = 0; j < m; ++j)
    {
        double s = ((j % 2) ? -1.0 : 1.0) * x[kN / 2].real();
        for (std::size_t k = 1; k < kN / 2; ++k)
        {
            const double w = 2.0 * kPi * static_cast<double>(k * j % kN) / kN;
            s += 2.0 * (x[k].real() * std::cos(w) - x[k].imag() * std::sin(w));
        }
        h[j] = s / kN;
    }
    return h;
}

std::vector<double> gekuerzt(const std::vector<double>& voll, std::size_t m)
{
    std::vector<double> h(voll.begin(), voll.begin() + static_cast<std::ptrdiff_t>(m));
    const std::size_t blende = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < blende; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / blende);
    return h;
}

/// Die Laenge, die `firAus` waehlt: 99,99 % der Energie von kN Takten, gesucht bis hoechstens `laengeMax`.
std::size_t firAusLaenge(const std::vector<double>& voll, std::size_t laengeMax)
{
    double gesamt = 0.0, summe = 0.0;
    for (const double v : voll) gesamt += v * v;
    std::size_t l = 1;
    for (std::size_t i = 0; i < std::min(voll.size(), laengeMax); ++i)
    {
        summe += voll[i] * voll[i];
        l = i + 1;
        if (summe >= 0.9999 * gesamt) break;
    }
    return l;
}

Komplex antwort(const std::vector<double>& h, double hz)
{
    Komplex s = 0.0;
    const double d = -2.0 * kPi * hz / kRate;
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Komplex(std::cos(d * static_cast<double>(j)), std::sin(d * static_cast<double>(j)));
    return s;
}

struct Fehler
{
    double db = 0.0, grad = 0.0, a6 = 0.0, k6 = 0.0, a12 = 0.0, k12 = 0.0;
};

/// Groesste Abweichung an den Teiltoenen 1–40 (unter 20 kHz) der Toene; bewerteter Pegel fuer ein Spektrum von p+, das mit
/// 6 bzw. 12 dB je Oktave faellt (groesste Abweichung ueber die Toene).
Fehler vergleiche(const std::function<Komplex(double)>& soll, const std::function<Komplex(double)>& ist, const std::vector<double>& toene)
{
    Fehler e;
    for (const double f0 : toene)
    {
        double s[4] = {0, 0, 0, 0}, i[4] = {0, 0, 0, 0};
        for (int k = 1; k <= 40 && k * f0 < 20000.0; ++k)
        {
            const double f = k * f0;
            const Komplex a = soll(f), b = ist(f);
            e.db = std::max(e.db, std::abs(20.0 * std::log10(std::abs(b) / std::abs(a))));
            e.grad = std::max(e.grad, std::abs(std::arg(b / a)) * 180.0 / kPi);
            const double wa = std::pow(10.0, 0.1 * s252::aDb(f)), wk = std::pow(10.0, 0.1 * s252::kDb(f));
            const double g6 = 1.0 / (k * 1.0 * k), g12 = g6 * g6;  // Leistung
            s[0] += std::norm(a) * g6 * wa;
            i[0] += std::norm(b) * g6 * wa;
            s[1] += std::norm(a) * g6 * wk;
            i[1] += std::norm(b) * g6 * wk;
            s[2] += std::norm(a) * g12 * wa;
            i[2] += std::norm(b) * g12 * wa;
            s[3] += std::norm(a) * g12 * wk;
            i[3] += std::norm(b) * g12 * wk;
        }
        const auto d = [&](int n) { return 10.0 * std::log10(i[n] / s[n]); };
        const auto groesser = [](double x, double y) { return std::abs(y) > std::abs(x) ? y : x; };
        e.a6 = groesser(e.a6, d(0));
        e.k6 = groesser(e.k6, d(1));
        e.a12 = groesser(e.a12, d(2));
        e.k12 = groesser(e.k12, d(3));
    }
    return e;
}

void zeile(const char* name, const Fehler& e)
{
    std::printf("   %-28s  %6.2f dB  %6.1f Grad | A %+5.2f  K %+5.2f | A %+5.2f  K %+5.2f\n", name, e.db, e.grad, e.a6, e.k6, e.a12, e.k12);
}

void pruefe(const Instrument& in, const std::vector<double>& toene)
{
    const Luft luft;
    std::printf("\n######## %s; Zylinder %.3f m; Toene", in.name.c_str(), in.zylL);
    for (const double t : toene) std::printf(" %.1f", t);
    std::printf(" Hz\n");
    const double rEnde = in.rest.abschnitte.back().radiusAusM;
    std::printf("   Radius am Ende %.1f mm: ka = 1 bei %.0f Hz, ka = 2 bei %.0f Hz\n", rEnde * 1e3, luft.schall / (2.0 * kPi * rEnde),
                2.0 * luft.schall / (2.0 * kPi * rEnde));
    std::printf("   |p(1 m) / p+| genau, dB re 1:");
    for (const double f : {100.0, 300.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) std::printf("  %.0f Hz %.1f", f, 20.0 * std::log10(std::abs(genau(in, f))));
    std::printf("\n");
    const std::vector<double> voll = roh(in, kN / 2);
    const std::size_t la = firAusLaenge(voll, 2048);
    // wo die Antwort liegt: Zeit des groessten Werts und die Laenge bis 99 / 99,9 / 99,99 / 99,999 % der Energie
    double gesamt = 0.0;
    for (const double v : voll) gesamt += v * v;
    std::printf("   Energie der Impulsantwort erreicht nach Takten:");
    for (const double anteil : {0.99, 0.999, 0.9999, 0.99999, 0.999999})
    {
        double s = 0.0;
        std::size_t i = 0;
        for (; i < voll.size() && s < anteil * gesamt; ++i) s += voll[i] * voll[i];
        std::printf("  %g %%: %zu", 100.0 * anteil, i);
    }
    std::printf("\n   groesste Abweichung an den Teiltoenen 1-40      | Pegel, Spektrum -6 dB/Okt | -12 dB/Okt\n");
    const auto soll = [&](double f) { return genau(in, f); };
    for (const std::size_t m : {std::size_t{128}, std::size_t{256}, std::size_t{512}, std::size_t{1024}, std::size_t{2048}})
    {
        const std::vector<double> h = gekuerzt(voll, m);
        char name[64];
        std::snprintf(name, sizeof name, "fest %zu Takte", m);
        zeile(name, vergleiche(soll, [&](double f) { return antwort(h, f); }, toene));
    }
    {
        const std::vector<double> h = gekuerzt(voll, la);
        char name[64];
        std::snprintf(name, sizeof name, "wie firAus: %zu Takte", la);
        zeile(name, vergleiche(soll, [&](double f) { return antwort(h, f); }, toene));
    }
}

void mische(double zugMax, const std::vector<double>& toene)
{
    std::printf("\n######## Posaune: Mischen zweier Saetze (Zug zu, Zug +%.2f m), je fest 1024 Takte, linear nach der Zuglaenge\n", zugMax);
    const Instrument zu = posaune(0.0), ganz = posaune(zugMax);
    std::printf("   Uebertragung Zug ganz gegen Zug zu, dB:");
    for (const double f : {100.0, 300.0, 1000.0, 2000.0, 5000.0, 10000.0}) std::printf("  %.0f Hz %+.2f", f, 20.0 * std::log10(std::abs(genau(ganz, f) / genau(zu, f))));
    std::printf("\n");
    const std::vector<double> h0 = gekuerzt(roh(zu, 1024), 1024), h1 = gekuerzt(roh(ganz, 1024), 1024);
    std::printf("   groesste Abweichung an den Teiltoenen 1-40      | Pegel, Spektrum -6 dB/Okt | -12 dB/Okt\n");
    for (const double t : {0.25, 0.5, 0.75})
    {
        const Instrument mitte = posaune(t * zugMax);
        const auto soll = [&](double f) { return genau(mitte, f); };
        char name[64];
        std::snprintf(name, sizeof name, "Zug %.2f: gemischt", t);
        zeile(name, vergleiche(soll, [&](double f) { return (1.0 - t) * antwort(h0, f) + t * antwort(h1, f); }, toene));
        std::snprintf(name, sizeof name, "Zug %.2f: nur Satz 'zu'", t);
        zeile(name, vergleiche(soll, [&](double f) { return antwort(h0, f); }, toene));
        std::snprintf(name, sizeof name, "Zug %.2f: Satz der Mitte", t);
        const std::vector<double> hm = gekuerzt(roh(posaune(0.5 * zugMax), 1024), 1024);
        zeile(name, vergleiche(soll, [&](double f) { return antwort(hm, f); }, toene));
    }
}

}  // namespace

int main()
{
    pruefe(posaune(0.0), {127.29, 244.53, 476.94});
    pruefe(posaune(1.06), {90.58, 179.21, 265.04});
    pruefe(trompete(), {258.93, 471.76, 942.87});
    mische(1.06, {110.0, 220.0, 440.0});
    return 0;
}
