/**
 * @file Bindung.cpp
 * @brief Der Uebergang zwischen zwei gebundenen Noten (siehe `Bindung.hpp`)
 */
#include "InstrumentMeasure/Bindung.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>

namespace lumi::messung
{

namespace
{

/// Die Dauertoene: von 0,3 s bis 0,02 s vor einer Stelle (Pegel); fuer die Tonhoehe bis 0,03 s davor.
constexpr double kDauertonS = 0.3, kRandPegelS = 0.02, kRandTonS = 0.03;
constexpr double kAnCent = 25.0;

double cent(double a, double b) { return a > 0.0 && b > 0.0 ? 1200.0 * std::log2(a / b) : 1e9; }

double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t m = v.size() / 2;
    return v.size() % 2 == 1 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

/// Eine Reihe ueber der Zeit.
struct Reihe
{
    std::vector<double> t, wert;
};

std::size_t stelle(double s, int rate, std::size_t ende) { return std::min(ende, static_cast<std::size_t>(std::max(0.0, s * rate))); }

double pegelDb(const std::vector<double>& x, int rate, double vonS, double bisS)
{
    const std::size_t a = stelle(vonS, rate, x.size()), b = stelle(bisS, rate, x.size());
    double e = 0.0;
    for (std::size_t i = a; i < b; ++i) e += x[i] * x[i];
    return 10.0 * std::log10(e / static_cast<double>(std::max<std::size_t>(1, b - a)) + 1e-30);
}

/// Gleitender Effektivwert (dB) ueber `fensterS`, Schritt 1 ms.
Reihe huelle(const std::vector<double>& x, int rate, double fensterS)
{
    const std::size_t halb = std::max<std::size_t>(8, static_cast<std::size_t>(fensterS * rate)) / 2;
    std::vector<double> summe(x.size() + 1, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) summe[i + 1] = summe[i] + x[i] * x[i];
    Reihe r;
    const std::size_t schritt = std::max<std::size_t>(1, static_cast<std::size_t>(rate) / 1000);
    for (std::size_t m = halb; m + halb < x.size(); m += schritt)
    {
        r.t.push_back(static_cast<double>(m) / rate);
        r.wert.push_back(10.0 * std::log10((summe[m + halb] - summe[m - halb]) / static_cast<double>(2 * halb) + 1e-30));
    }
    return r;
}

/// Die Tonhoehe ab `abS` (siehe Kopf), 0 = kein Ton.
Reihe tonhoeheKurz(const std::vector<double>& x, int rate, double fmin, double fmax, double abS)
{
    const auto w = static_cast<std::size_t>(4.0 * rate / fmin);
    const auto lagMin = std::max<std::size_t>(1, static_cast<std::size_t>(rate / fmax));
    const std::size_t lagMax = static_cast<std::size_t>(rate / fmin) + 2;
    const std::size_t schritt = std::max<std::size_t>(1, static_cast<std::size_t>(rate) / 500);
    const std::size_t n = core_models::powerOfTwoFrom(2 * w);
    Reihe r;
    std::vector<double> s(n), c(lagMax + 2);
    std::vector<std::complex<double>> f(n / 2 + 1);
    const double mitte = 0.5 * static_cast<double>(w);
    for (std::size_t a = 0; a + w < x.size(); a += schritt)
    {
        const double t = (static_cast<double>(a) + mitte) / rate;
        if (t < abS) continue;
        double mittel = 0.0;
        for (std::size_t i = 0; i < w; ++i) mittel += x[a + i];
        mittel /= static_cast<double>(w);
        double energie = 0.0;
        for (std::size_t i = 0; i < w; ++i)
        {
            s[i] = x[a + i] - mittel;
            energie += s[i] * s[i];
        }
        r.t.push_back(t);
        r.wert.push_back(0.0);
        if (energie <= 1e-20) continue;
        std::fill(s.begin() + static_cast<std::ptrdiff_t>(w), s.end(), 0.0);
        core_models::fft().forward(s, f);
        for (std::complex<double>& z : f) z = std::norm(z);
        core_models::fft().backward(f, s);
        // auf die Ueberlappung normiert
        const double r0 = s[0];
        for (std::size_t k = 0; k < c.size(); ++k) c[k] = s[k] / std::max(r0 * static_cast<double>(w - k) / static_cast<double>(w), 1e-30);
        const auto gipfel = [&](std::size_t k) { return c[k] > c[k - 1] && c[k] >= c[k + 1]; };
        double hoechster = 0.0;
        for (std::size_t k = lagMin; k < lagMax; ++k)
            if (gipfel(k)) hoechster = std::max(hoechster, c[k]);
        if (hoechster < 0.5) continue;
        for (std::size_t k = lagMin; k < lagMax; ++k)
            if (gipfel(k) && c[k] >= 0.8 * hoechster)
            {
                const double nenner = c[k - 1] - 2.0 * c[k] + c[k + 1];
                const double d = nenner != 0.0 ? 0.5 * (c[k - 1] - c[k + 1]) / nenner : 0.0;
                r.wert.back() = rate / (static_cast<double>(k) + d);
                break;
            }
    }
    return r;
}

Reihe tonhoeheZu(const std::vector<double>& kessel, int rate, double f1, double f2, double abS)
{
    return tonhoeheKurz(kessel, rate, 0.45 * std::min(f1, f2), 2.6 * std::max(f1, f2), abS);
}

/// Der Median der Tonhoehe in [vonS, bisS]; 0, wenn weniger als die Haelfte der Rahmen einen Ton hat.
double tonIn(const Reihe& h, double vonS, double bisS)
{
    std::vector<double> v;
    std::size_t rahmen = 0;
    for (std::size_t i = 0; i < h.t.size(); ++i)
        if (h.t[i] >= vonS && h.t[i] <= bisS)
        {
            ++rahmen;
            if (h.wert[i] > 0.0) v.push_back(h.wert[i]);
        }
    return 2 * v.size() > rahmen ? median(std::move(v)) : 0.0;
}

double groessterBetrag(const std::vector<double>& x, int rate, double vonS, double bisS)
{
    double g = 1e-30;
    for (std::size_t i = stelle(vonS, rate, x.size()); i < stelle(bisS, rate, x.size()); ++i) g = std::max(g, std::abs(x[i]));
    return g;
}

double groessterSchritt(const std::vector<double>& x, int rate, double vonS, double bisS)
{
    double g = 1e-30;
    for (std::size_t i = stelle(vonS, rate, x.size()) + 1; i < stelle(bisS, rate, x.size()); ++i) g = std::max(g, std::abs(x[i] - x[i - 1]));
    return g;
}

}  // namespace

BindungMass messeBindung(const std::vector<double>& schall, const std::vector<double>& kessel, int rate, double wechselS, double f1, double f2)
{
    BindungMass r;
    if (rate <= 0 || f1 <= 0.0 || f2 <= 0.0 || kessel.size() != schall.size()) return r;
    const double dauer = static_cast<double>(schall.size()) / rate, ab = wechselS;
    if (ab < 0.35 || dauer - ab < 0.35) return r;
    r.pegel1Db = pegelDb(schall, rate, ab - kDauertonS, ab - kRandPegelS);
    r.pegel2Db = pegelDb(schall, rate, dauer - kDauertonS, dauer - kRandPegelS);
    const double bezug = std::min(r.pegel1Db, r.pegel2Db);
    const Reihe h = huelle(schall, rate, std::max(0.010, 2.0 / std::min(f1, f2)));
    r.muldeDb = 1e9;
    for (std::size_t i = 0; i < h.t.size(); ++i)
    {
        if (h.t[i] > dauer - 0.05) break;
        if (h.t[i] >= ab - 0.05 && h.t[i] <= ab + 1.2)
        {
            const double rel = h.wert[i] - bezug;
            r.muldeDb = std::min(r.muldeDb, rel);
            if (rel < -10.0) r.unter10Ms += 1.0;
            if (rel < -20.0) r.unter20Ms += 1.0;
        }
        if (h.t[i] >= ab && std::abs(h.wert[i] - r.pegel2Db) > 3.0) r.stehtMs = (h.t[i] - ab) * 1e3;
    }
    const double ruhig = kDauertonS - 0.06;  // die Dauertoene ohne die 60 ms vor dem Wechsel
    r.spitzeDb = 20.0 * std::log10(groessterBetrag(schall, rate, ab, ab + 0.06) /
                                   std::max(groessterBetrag(schall, rate, ab - kDauertonS, ab - kRandPegelS),
                                            groessterBetrag(schall, rate, dauer - kDauertonS, dauer - kRandPegelS)));
    r.sprungDb = 20.0 * std::log10(groessterSchritt(schall, rate, ab - 0.05, ab + 0.1) /
                                   std::max(groessterSchritt(schall, rate, ab - kDauertonS, ab - kDauertonS + ruhig),
                                            groessterSchritt(schall, rate, dauer - kDauertonS, dauer - kRandPegelS)));
    const Reihe ton = tonhoeheZu(kessel, rate, f1, f2, ab - kDauertonS);
    r.hz1 = tonIn(ton, ab - kDauertonS, ab - kRandTonS);
    r.hz2 = tonIn(ton, dauer - kDauertonS, dauer - kRandTonS);
    if (r.hz2 <= 0.0) return r;
    r.anMs = 0.0;
    if (std::abs(cent(r.hz2, r.hz1)) <= kAnCent) return r;
    for (std::size_t i = 0; i < ton.t.size() && ton.t[i] <= dauer - kRandTonS; ++i)
        if (ton.t[i] >= ab - 0.15 && std::abs(cent(ton.wert[i], r.hz2)) > kAnCent)
            r.anMs = std::max(0.0, (ton.t[std::min(i + 1, ton.t.size() - 1)] - ab) * 1e3);
    return r;
}

Endton messeEnde(const std::vector<double>& schall, const std::vector<double>& kessel, int rate, double f1, double f2)
{
    Endton r;
    const double dauer = rate > 0 ? static_cast<double>(schall.size()) / rate : 0.0;
    if (dauer < 0.35 || f1 <= 0.0 || f2 <= 0.0 || kessel.size() != schall.size()) return r;
    r.pegelDb = pegelDb(schall, rate, dauer - kDauertonS, dauer - kRandPegelS);
    r.hz = tonIn(tonhoeheZu(kessel, rate, f1, f2, dauer - kDauertonS), dauer - kDauertonS, dauer - kRandTonS);
    return r;
}

}  // namespace lumi::messung
