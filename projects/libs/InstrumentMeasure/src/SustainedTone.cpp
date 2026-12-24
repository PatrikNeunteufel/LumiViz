/**
 * @file Dauerton.cpp
 * @brief Messen eines gehaltenen Tons (34m-10d), Rechnung wie die Probe S279 `2026-12-16_S279_at1_messung.cpp`
 */
#include "InstrumentMeasure/SustainedTone.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <span>

namespace lumi::messung
{

namespace
{

double db(double p) { return 10.0 * std::log10(p + 1e-30); }

std::vector<double> blackmanHarris(std::size_t n)
{
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1);
        w[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x) - 0.01168 * std::cos(3 * x);
    }
    return w;
}

/// Leistung je Bin (einseitig, Parseval) eines Rahmens der Laenge L, aufgefuellt auf M.
std::vector<double> binLeistung(std::span<const double> x, const std::vector<double>& w, std::size_t M)
{
    std::vector<double> z(M, 0.0);
    double sw = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i)
    {
        z[i] = x[i] * w[i];
        sw += w[i] * w[i];
    }
    std::vector<std::complex<double>> X(M / 2 + 1);
    lumi::core_models::fft().forward(z, X);
    std::vector<double> c(X.size());
    for (std::size_t k = 0; k < X.size(); ++k) c[k] = 2.0 * std::norm(X[k]) / (static_cast<double>(M) * sw);
    return c;
}

std::size_t zweierpotenz(std::size_t n)
{
    std::size_t m = 1;
    while (m < n) m <<= 1;
    return m;
}

const std::vector<double> kZeitBaender = {0.0, 2.0, 8.0, 20.0, 100.0};

}  // namespace

const std::vector<double>& dauertonKammBaender()
{
    static const std::vector<double> b = {100.0, 2000.0, 8000.0, 16000.0};
    return b;
}

const std::vector<double>& dauertonOktaven()
{
    static const std::vector<double> b = {125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0};
    return b;
}

std::vector<double> effektivJeBand(const std::vector<double>& r, double schrittS, const std::vector<double>& grenzen)
{
    const std::size_t n = r.size();
    std::vector<double> aus(grenzen.size() - 1, 0.0);
    if (n < 8) return aus;
    double m = 0.0;
    for (double v : r) m += v;
    m /= static_cast<double>(n);
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = r[i] - m;
    std::vector<std::complex<double>> X(n / 2 + 1);
    lumi::core_models::fft().forward(x, X);
    const double df = 1.0 / (static_cast<double>(n) * schrittS);
    for (std::size_t k = 1; k < X.size(); ++k)
    {
        const double f = static_cast<double>(k) * df;
        const double gew = (k == n - k) ? 1.0 : 2.0;  // einseitig
        const double p = gew * std::norm(X[k]) / (static_cast<double>(n) * static_cast<double>(n));
        for (std::size_t b = 0; b + 1 < grenzen.size(); ++b)
            if (f >= grenzen[b] && f < grenzen[b + 1]) aus[b] += p;
    }
    for (double& v : aus) v = std::sqrt(v);
    return aus;
}

GeraeuschImKamm geraeuschImKamm(const std::vector<double>& x, int rate, const Tonhoehe& th, double f0, const std::vector<double>& band)
{
    GeraeuschImKamm k;
    const std::size_t nb = band.size() - 1;
    k.laenge = std::max<std::size_t>(static_cast<std::size_t>(0.046 * rate), static_cast<std::size_t>(12.0 * rate / f0));
    const std::size_t L = k.laenge, M = zweierpotenz(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> eTon(nb, 0.0), eRausch(nb, 0.0), nRausch(nb, 0.0), nBand(nb, 0.0);
    for (std::size_t a = 0; a + L <= x.size(); a += L / 2)
    {
        const double mitteS = (static_cast<double>(a) + 0.5 * static_cast<double>(L)) / rate;
        const auto j = static_cast<std::size_t>(std::max(0.0, std::round((mitteS - 0.02) / th.schrittS)));
        const double f = (j < th.hz.size() && th.hz[j] > 0.0) ? th.hz[j] : f0;
        const auto c = binLeistung(std::span<const double>(x).subspan(a, L), w, M);
        const double binHz = static_cast<double>(rate) / static_cast<double>(M);
        const double halb = 8.0 * static_cast<double>(M) / (2.0 * static_cast<double>(L));  // Hauptkeule BH: ±4 Bins bei M = L
        std::vector<double> rb(nb, 0.0), rn(nb, 0.0), tb(nb, 0.0), bb(nb, 0.0);
        for (std::size_t q = 1; q < c.size(); ++q)
        {
            const double fq = static_cast<double>(q) * binHz;
            std::size_t b = nb;
            for (std::size_t s = 0; s < nb; ++s)
                if (fq >= band[s] && fq < band[s + 1]) b = s;
            if (b == nb) continue;
            const double h = std::round(fq / f);
            const double abstandBins = std::abs(fq - h * f) / binHz;
            bb[b] += 1.0;
            if (h >= 1.0 && abstandBins <= halb) tb[b] += c[q];
            else if (abstandBins > halb + 1.0)
            {
                rb[b] += c[q];
                rn[b] += 1.0;
            }
        }
        for (std::size_t s = 0; s < nb; ++s)
        {
            eTon[s] += tb[s];
            eRausch[s] += rb[s];
            nRausch[s] += rn[s];
            nBand[s] += bb[s];
        }
    }
    double tonGesamt = 0.0;
    std::vector<double> geraeusch(nb), ton(nb);
    for (std::size_t s = 0; s < nb; ++s)
    {
        const double proBin = nRausch[s] > 0.0 ? eRausch[s] / nRausch[s] : 0.0;
        geraeusch[s] = proBin * nBand[s];
        ton[s] = std::max(0.0, eTon[s] - proBin * (nBand[s] - nRausch[s]));
        tonGesamt += ton[s];
        k.rauschBinMittel.push_back(proBin);
    }
    for (std::size_t s = 0; s < nb; ++s)
    {
        k.hnDb.push_back(db(ton[s]) - db(geraeusch[s]));
        k.gegenTonDb.push_back(db(geraeusch[s]) - db(tonGesamt));
    }
    return k;
}

std::vector<double> bodenJeBin(const std::vector<double>& x, std::size_t von, std::size_t bis, int rate, std::size_t L, const std::vector<double>& band)
{
    const std::size_t nb = band.size() - 1, M = zweierpotenz(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> s(nb, 0.0), n(nb, 0.0);
    for (std::size_t i = von; i + L <= bis; i += L / 2)
    {
        const auto c = binLeistung(std::span<const double>(x).subspan(i, L), w, M);
        for (std::size_t q = 1; q < c.size(); ++q)
        {
            const double fq = static_cast<double>(q) * rate / static_cast<double>(M);
            for (std::size_t t = 0; t < nb; ++t)
                if (fq >= band[t] && fq < band[t + 1])
                {
                    s[t] += c[q];
                    n[t] += 1.0;
                }
        }
    }
    for (std::size_t t = 0; t < nb; ++t) s[t] = n[t] > 0.0 ? s[t] / n[t] : 0.0;
    return s;
}

std::optional<GehaltenesFenster> gehaltenesFenster(const std::vector<double>& mittel, int rate)
{
    const std::size_t n = mittel.size();
    const auto r = static_cast<std::size_t>(0.05 * rate);
    std::vector<double> rd;
    for (std::size_t i = 0; i + r <= n; i += r)
    {
        double p = 0.0;
        for (std::size_t j = i; j < i + r; ++j) p += mittel[j];
        rd.push_back(db(p / static_cast<double>(r)));
    }
    if (rd.size() < 10) return std::nullopt;
    GehaltenesFenster g;
    // Boden: die leiseste Strecke von fuenf Rahmen (0,25 s) irgendwo im Signal, Leistung gemittelt
    double boden = 1e300;
    for (std::size_t q = 0; q + 5 <= rd.size(); ++q)
    {
        double p = 0.0;
        for (std::size_t u = q; u < q + 5; ++u) p += std::pow(10.0, rd[u] / 10.0);
        if (db(p / 5.0) < boden)
        {
            boden = db(p / 5.0);
            g.boden.von = q * r;
        }
    }
    g.boden.db = boden;
    g.boden.bis = g.boden.von + 5 * r;
    const double hoch = *std::max_element(rd.begin(), rd.end());
    std::size_t bestA = 0, bestL = 0;
    for (std::size_t q = 0; q < rd.size();)
    {
        if (rd[q] < hoch - 6.0)
        {
            ++q;
            continue;
        }
        std::size_t e = q;
        while (e < rd.size() && rd[e] >= hoch - 6.0) ++e;
        if (e - q > bestL)
        {
            bestL = e - q;
            bestA = q;
        }
        q = e;
    }
    const auto schnitt = static_cast<std::size_t>(0.15 * rate);
    const std::size_t a = bestA * r + schnitt, b = (bestA + bestL) * r;
    if (b <= a + schnitt + static_cast<std::size_t>(0.3 * rate)) return std::nullopt;
    g.von = a;
    g.bis = b - schnitt;
    return g;
}

Dauerton messeDauerton(const std::vector<double>& kanal, const std::vector<double>& mittelLeistung, std::size_t a, std::size_t b, int rate,
                       double sollHz, const DauertonBoden* boden)
{
    Dauerton e;
    e.fensterS = static_cast<double>(b - a) / rate;
    std::vector<double> stueck(kanal.begin() + static_cast<std::ptrdiff_t>(a), kanal.begin() + static_cast<std::ptrdiff_t>(b));

    // Tonhoehe: B2 mit Vorgaben, Standardabweichung in Cent gegen den Median
    const Tonhoehe th = tonhoehe(stueck, rate, 0.5 * sollHz, 2.0 * sollHz);
    std::vector<double> hz;
    for (double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    e.stimmhaft = th.hz.empty() ? 0.0 : static_cast<double>(hz.size()) / static_cast<double>(th.hz.size());
    if (hz.size() * 2 < th.hz.size()) return e;
    std::vector<double> sortiert = hz;
    std::sort(sortiert.begin(), sortiert.end());
    e.f0 = sortiert[sortiert.size() / 2];
    std::vector<double> c;
    double s1 = 0.0, s2 = 0.0;
    for (double f : th.hz)
    {
        // Luecken (nicht stimmhaft) mit dem Median fuellen, damit die Reihe gleichmaessig bleibt
        const double v = f > 0.0 ? 1200.0 * std::log2(f / e.f0) : 0.0;
        c.push_back(v);
        if (f > 0.0)
        {
            s1 += v;
            s2 += v * v;
        }
    }
    const double k = static_cast<double>(hz.size());
    e.sdCent = std::sqrt(std::max(0.0, s2 / k - (s1 / k) * (s1 / k)));
    e.centBand = effektivJeBand(c, th.schrittS, kZeitBaender);

    // Pegel: Rahmen 50 ms, Standardabweichung der dB; einmal ueber alle Kanaele, einmal am Kanal
    auto sdRahmen = [&](auto&& leistung) {
        const auto r = static_cast<std::size_t>(0.05 * rate);
        double t1 = 0.0, t2 = 0.0, n = 0.0;
        for (std::size_t i = a; i + r <= b; i += r)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += leistung(j);
            const double d = db(p / static_cast<double>(r));
            t1 += d;
            t2 += d * d;
            n += 1.0;
        }
        return std::sqrt(std::max(0.0, t2 / n - (t1 / n) * (t1 / n)));
    };
    e.sdDbMittel = sdRahmen([&](std::size_t j) { return mittelLeistung[j]; });
    e.sdDbKanal = sdRahmen([&](std::size_t j) { return kanal[j] * kanal[j]; });

    // Huelle fuer die Baender: Rahmen drei Perioden (mindestens 20 ms), Schritt 5 ms, Mittel ueber alle Kanaele
    {
        const std::size_t r = std::max<std::size_t>(static_cast<std::size_t>(0.02 * rate), static_cast<std::size_t>(3.0 * rate / e.f0));
        const auto h = static_cast<std::size_t>(0.005 * rate);
        std::vector<double> d;
        for (std::size_t i = a; i + r <= b; i += h)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += mittelLeistung[j];
            d.push_back(db(p / static_cast<double>(r)));
        }
        e.dbBand = effektivJeBand(d, 0.005, kZeitBaender);
    }

    // Geraeusch gegen Ton als Kamm (B4 `rest` passt Rauschspitzen als Spuren an, Messbericht §1)
    e.kamm = geraeuschImKamm(stueck, rate, th, e.f0, dauertonKammBaender());
    e.oktaven = geraeuschImKamm(stueck, rate, th, e.f0, dauertonOktaven());
    if (boden != nullptr)
    {
        const auto ueber = [&](const GeraeuschImKamm& g, const std::vector<double>& band, std::vector<double>& aus) {
            const auto bo = bodenJeBin(kanal, boden->von, boden->bis, rate, g.laenge, band);
            for (std::size_t s = 0; s < bo.size(); ++s)
                aus.push_back(bo[s] > 1e-18 ? db(g.rauschBinMittel[s]) - db(bo[s]) : std::numeric_limits<double>::quiet_NaN());  // digitale Stille
        };
        ueber(e.kamm, dauertonKammBaender(), e.ueberBodenDb);
        ueber(e.oktaven, dauertonOktaven(), e.oktavenUeberBodenDb);
        double p = 0.0;
        for (std::size_t j = a; j < b; ++j) p += mittelLeistung[j];
        e.tonUeberBodenDb = db(p / static_cast<double>(b - a)) - boden->db;
    }
    e.gueltig = true;
    return e;
}

}  // namespace lumi::messung
