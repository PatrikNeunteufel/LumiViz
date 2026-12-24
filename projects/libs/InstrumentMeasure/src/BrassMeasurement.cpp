/**
 * @file BlechMessung.cpp
 * @brief Die Messkette am Kern `lipReed` (Herleitung im Kopf von `BlechMessung.hpp`)
 */
#include "InstrumentMeasure/BrassMeasurement.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace lumi::messung
{

using core_models::Complex;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

/// Die komplexe Amplitude von x bei hz im Fenster [von, bis] s (Hann, ohne Mittelwert nicht bereinigt).
Complex amp(const std::vector<double>& x, double hz, double von, double bis)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, von) * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    if (b <= a + 1) return {0.0, 0.0};
    Complex s(0.0, 0.0);
    double g = 0.0;
    const double dph = 2.0 * kPi * hz / kRate;
    const Complex dreh(std::cos(dph), -std::sin(dph));
    Complex z(std::cos(dph * static_cast<double>(a)), -std::sin(dph * static_cast<double>(a)));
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

/// A-Bewertung in dB.
double aDb(double f)
{
    const double f2 = f * f;
    const double ra = 12194.0 * 12194.0 * f2 * f2 / ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
}

/// K-Bewertung (ITU-R BS.1770, Beiwerte fuer 48 kHz) in dB.
double kDb(double f)
{
    const Complex z = std::exp(Complex(0.0, -2.0 * kPi * f / 48000.0));
    const Complex h1 = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1.0 - 1.69065929318241 * z + 0.73248077421585 * z * z);
    const Complex h2 = (1.0 - 2.0 * z + z * z) / (1.0 - 1.99004745483398 * z + 0.99007225036621 * z * z);
    return 20.0 * std::log10(std::max(1e-30, std::abs(h1 * h2)));
}

}  // namespace

double tonhoeheNahe(const std::vector<double>& x, double ziel, double dauerS)
{
    const auto n = std::min<std::size_t>(x.size(), static_cast<std::size_t>(std::max(0.0, dauerS) * kRate));
    if (n < 16 || ziel <= 0.0) return 0.0;
    const std::size_t ab = x.size() - n;
    std::vector<double> h(n);
    for (std::size_t i = 0; i < n; ++i)
        h[i] = x[ab + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n - 1)));
    const auto betrag = [&](double f) {
        const Complex schritt = std::exp(Complex(0.0, -2.0 * kPi * f / kRate));
        Complex z(1.0, 0.0), s(0.0, 0.0);
        for (std::size_t i = 0; i < n; ++i)
        {
            s += h[i] * z;
            z *= schritt;
            if ((i & 1023u) == 1023u) z /= std::abs(z);  // die Drehung bleibt auf dem Einheitskreis
        }
        return std::abs(s);
    };
    double besteC = 0.0, besteB = -1.0;
    for (double c = -150.0; c <= 150.0; c += 2.0)
        if (const double b = betrag(ziel * std::exp2(c / 1200.0)); b > besteB) besteB = b, besteC = c;
    if (besteB <= 0.0) return 0.0;
    std::vector<double> bs;
    for (int k = 0; k <= 80; ++k) bs.push_back(betrag(ziel * std::exp2((besteC - 2.0 + 0.05 * k) / 1200.0)));
    const auto k = static_cast<std::size_t>(std::max_element(bs.begin(), bs.end()) - bs.begin());
    double fein = besteC - 2.0 + 0.05 * static_cast<double>(k);
    if (k > 0 && k + 1 < bs.size())
    {
        const double a = bs[k - 1], b = bs[k], c = bs[k + 1];
        const double d = a - 2.0 * b + c;
        if (d < 0.0) fein += 0.05 * 0.5 * (a - c) / d;
    }
    return ziel * std::exp2(fein / 1200.0);
}

double grundtonAmEnde(const std::vector<double>& x)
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
    std::vector<Complex> a(n / 2 + 1);
    core_models::fft().forward(f, a);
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
            const Complex hinten = amp(x, g, ende - 0.15, ende), vorne = amp(x, g, ende - 0.30, ende - 0.15);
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

BlechSchall blechSchall(const std::vector<double>& p, double hz, double vonS, double bisS)
{
    BlechSchall s;
    if (hz <= 0.0) return s;
    double z = 0.0, a = 0.0, k = 0.0, oben = 0.0, unten = 0.0;
    for (int n = 1; n * hz < 12000.0; ++n)
    {
        const double f = n * hz;
        const double b = std::abs(amp(p, f, vonS, bisS));
        const double q = 0.5 * b * b;
        z += q;
        a += q * std::pow(10.0, 0.1 * aDb(f));
        k += q * std::pow(10.0, 0.1 * kDb(f));
        oben += f * b;
        unten += b;
    }
    const auto db = [](double q) { return 10.0 * std::log10(std::max(1e-30, q) / 4e-10); };
    s.lz = db(z);
    s.la = db(a);
    s.lk = db(k);
    s.schwerpunktHz = unten > 0.0 ? oben / unten : 0.0;
    return s;
}

namespace
{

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

}  // namespace

BlechLauf messeLauf(const core_models::blech::BlechInnen& innen, double dauerS, double druckPa)
{
    constexpr double fensterS = 0.6;
    BlechLauf m;
    const std::vector<double>& k = innen.kessel;
    m.endlich = !k.empty() && std::all_of(k.begin(), k.end(), [](double x) { return std::isfinite(x); });
    if (!m.endlich) return m;
    const double endHub = hub(k, dauerS - fensterS, dauerS, &m.kesselMinPa);
    m.hubRel = endHub / druckPa;
    if (m.hubRel < 0.02) return m;
    m.hz = grundtonAmEnde(innen.fluss);
    if (m.hz <= 0.0) return m;
    const double stetig = endHub / std::max(1e-9, hub(k, dauerS - 3.0 * fensterS, dauerS - 2.0 * fensterS));
    m.steht = std::abs(stetig - 1.0) <= 0.03 && m.hubRel > 0.5;
    m.schall = blechSchall(innen.summe, m.hz, dauerS - fensterS, dauerS);
    m.einschwingS = halbZeit(k, m.hz, endHub);
    return m;
}

KernSchwelle schwelleAmTon(const core_models::blech::BlechSpiel& s, double lippeHz, double zusatzM, double zielHz, double vonPa, double bisPa,
                           double dauerS)
{
    int note = s.noteMin;
    while (note < s.noteMax && !core_models::blech::spielbar(s, note)) ++note;
    const auto ueber = [&](double druck, double& hz) {
        core_models::blech::BlechAnschlag a;
        a.kette = {{0.0, note, lippeHz}};
        a.expression = 0.5;
        a.haltenS = dauerS + 1.0;
        a.rate = kRate;
        const core_models::blech::BlechSteuerung st{{1.0}, {zusatzM}, druck};
        core_models::blech::BlechInnen innen;
        innen.kesselMerken = true;
        std::vector<float> t;
        core_models::blech::rechneBlechTonGesteuert(s, a, st, t, static_cast<std::int64_t>(std::llround(dauerS * kRate)), &innen);
        const std::vector<double>& k = innen.kessel;
        if (k.size() < static_cast<std::size_t>(dauerS * kRate) - 1) return false;
        for (const double w : k)
            if (!std::isfinite(w)) return false;
        // ohne den Mittelwert des Fensters und mit Hann-Fenster: der Gleichdruck an der Lippe setzt sich langsam und
        // taeuschte sonst ein Wachstum am Ton vor (S269)
        const auto amplitude = [&](double von, double bis) {
            const auto i0 = static_cast<std::size_t>(von * kRate), i1 = static_cast<std::size_t>(bis * kRate);
            double mittel = 0.0;
            for (std::size_t i = i0; i < i1; ++i) mittel += k[i];
            mittel /= static_cast<double>(i1 - i0);
            Complex g(0.0, 0.0);
            for (std::size_t i = i0; i < i1; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - i0) / static_cast<double>(i1 - i0));
                g += w * (k[i] - mittel) * std::exp(Complex(0.0, -2.0 * kPi * zielHz * static_cast<double>(i) / kRate));
            }
            return g * (4.0 / static_cast<double>(i1 - i0));
        };
        const double a1 = std::abs(amplitude(0.2 * dauerS, 0.4 * dauerS)), a2 = std::abs(amplitude(0.8 * dauerS, dauerS));
        hz = zielHz + std::arg(amplitude(0.9 * dauerS, dauerS) / amplitude(0.8 * dauerS, 0.9 * dauerS)) / (2.0 * kPi * 0.1 * dauerS);
        // der Grundton aus den steigenden Nulldurchgaengen um den Mittelwert im letzten Fenster: auf dem erwarteten Ton
        // (sonst schwingt ein anderer Naturton, dessen Teilton hier liegt)
        const auto j0 = static_cast<std::size_t>(0.8 * dauerS * kRate), j1 = static_cast<std::size_t>(dauerS * kRate);
        double m = 0.0;
        for (std::size_t i = j0; i < j1; ++i) m += k[i];
        m /= static_cast<double>(j1 - j0);
        double erster = -1.0, letzter = -1.0;
        int durch = 0;
        for (std::size_t i = j0 + 1; i < j1; ++i)
            if (k[i - 1] < m && k[i] >= m)
            {
                const double t0 = static_cast<double>(i - 1) + (m - k[i - 1]) / (k[i] - k[i - 1]);
                if (erster < 0.0) erster = t0;
                letzter = t0;
                ++durch;
            }
        const double grund = durch >= 3 ? (durch - 1) * kRate / (letzter - erster) : 0.0;
        const bool aufZiel = grund > 0.0 && std::abs(cent(grund, zielHz)) < 50.0;
        return aufZiel && a2 > 1e-9 * std::max(1.0, druck) && (a2 > a1 || 2.0 * a2 > 0.05 * druck);
    };
    KernSchwelle r;
    const double lv = std::log(vonPa), lb = std::log(bisPa);
    int erster = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && erster < 0; ++i)
        if (ueber(std::exp(lv + (lb - lv) * i / 12.0), hz)) erster = i;
    if (erster <= 0)
    {
        r.unterVon = erster == 0;
        if (erster == 0) r.druckPa = vonPa;
        return r;
    }
    double lo = lv + (lb - lv) * (erster - 1) / 12.0, hi = lv + (lb - lv) * erster / 12.0;
    for (int i = 0; i < 10; ++i)
    {
        const double mitte = 0.5 * (lo + hi);
        double h = 0.0;
        if (ueber(std::exp(mitte), h))
        {
            hi = mitte;
            hz = h;
        }
        else
            lo = mitte;
    }
    r.druckPa = std::exp(0.5 * (lo + hi));
    r.hz = hz;
    return r;
}

}  // namespace lumi::messung
