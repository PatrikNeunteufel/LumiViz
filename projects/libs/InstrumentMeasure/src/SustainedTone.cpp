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

namespace lumi::measure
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
std::vector<double> binPower(std::span<const double> x, const std::vector<double>& w, std::size_t M)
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

std::size_t powerOfTwo(std::size_t n)
{
    std::size_t m = 1;
    while (m < n) m <<= 1;
    return m;
}

const std::vector<double> kTimeBands = {0.0, 2.0, 8.0, 20.0, 100.0};

}  // namespace

const std::vector<double>& sustainedToneCombBands()
{
    static const std::vector<double> b = {100.0, 2000.0, 8000.0, 16000.0};
    return b;
}

const std::vector<double>& sustainedToneOctaves()
{
    static const std::vector<double> b = {125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0};
    return b;
}

std::vector<double> effectivePerBand(const std::vector<double>& r, double stepS, const std::vector<double>& limits)
{
    const std::size_t n = r.size();
    std::vector<double> out(limits.size() - 1, 0.0);
    if (n < 8) return out;
    double m = 0.0;
    for (double v : r) m += v;
    m /= static_cast<double>(n);
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = r[i] - m;
    std::vector<std::complex<double>> X(n / 2 + 1);
    lumi::core_models::fft().forward(x, X);
    const double df = 1.0 / (static_cast<double>(n) * stepS);
    for (std::size_t k = 1; k < X.size(); ++k)
    {
        const double f = static_cast<double>(k) * df;
        const double weight = (k == n - k) ? 1.0 : 2.0;  // einseitig
        const double p = weight * std::norm(X[k]) / (static_cast<double>(n) * static_cast<double>(n));
        for (std::size_t b = 0; b + 1 < limits.size(); ++b)
            if (f >= limits[b] && f < limits[b + 1]) out[b] += p;
    }
    for (double& v : out) v = std::sqrt(v);
    return out;
}

NoiseInComb noiseInComb(const std::vector<double>& x, int rate, const Pitch& th, double f0, const std::vector<double>& band)
{
    NoiseInComb k;
    const std::size_t nb = band.size() - 1;
    k.length = std::max<std::size_t>(static_cast<std::size_t>(0.046 * rate), static_cast<std::size_t>(12.0 * rate / f0));
    const std::size_t L = k.length, M = powerOfTwo(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> eTone(nb, 0.0), eNoise(nb, 0.0), nNoise(nb, 0.0), nBand(nb, 0.0);
    for (std::size_t a = 0; a + L <= x.size(); a += L / 2)
    {
        const double centerS = (static_cast<double>(a) + 0.5 * static_cast<double>(L)) / rate;
        const auto j = static_cast<std::size_t>(std::max(0.0, std::round((centerS - 0.02) / th.stepS)));
        const double f = (j < th.hz.size() && th.hz[j] > 0.0) ? th.hz[j] : f0;
        const auto c = binPower(std::span<const double>(x).subspan(a, L), w, M);
        const double binHz = static_cast<double>(rate) / static_cast<double>(M);
        const double half = 8.0 * static_cast<double>(M) / (2.0 * static_cast<double>(L));  // Hauptkeule BH: ±4 Bins bei M = L
        std::vector<double> rb(nb, 0.0), rn(nb, 0.0), tb(nb, 0.0), bb(nb, 0.0);
        for (std::size_t q = 1; q < c.size(); ++q)
        {
            const double fq = static_cast<double>(q) * binHz;
            std::size_t b = nb;
            for (std::size_t s = 0; s < nb; ++s)
                if (fq >= band[s] && fq < band[s + 1]) b = s;
            if (b == nb) continue;
            const double h = std::round(fq / f);
            const double distanceBins = std::abs(fq - h * f) / binHz;
            bb[b] += 1.0;
            if (h >= 1.0 && distanceBins <= half) tb[b] += c[q];
            else if (distanceBins > half + 1.0)
            {
                rb[b] += c[q];
                rn[b] += 1.0;
            }
        }
        for (std::size_t s = 0; s < nb; ++s)
        {
            eTone[s] += tb[s];
            eNoise[s] += rb[s];
            nNoise[s] += rn[s];
            nBand[s] += bb[s];
        }
    }
    double toneTotal = 0.0;
    std::vector<double> noise(nb), tone(nb);
    for (std::size_t s = 0; s < nb; ++s)
    {
        const double proBin = nNoise[s] > 0.0 ? eNoise[s] / nNoise[s] : 0.0;
        noise[s] = proBin * nBand[s];
        tone[s] = std::max(0.0, eTone[s] - proBin * (nBand[s] - nNoise[s]));
        toneTotal += tone[s];
        k.noiseBinMean.push_back(proBin);
    }
    for (std::size_t s = 0; s < nb; ++s)
    {
        k.hnDb.push_back(db(tone[s]) - db(noise[s]));
        k.againstToneDb.push_back(db(noise[s]) - db(toneTotal));
    }
    return k;
}

std::vector<double> floorPerBin(const std::vector<double>& x, std::size_t from, std::size_t to, int rate, std::size_t L, const std::vector<double>& band)
{
    const std::size_t nb = band.size() - 1, M = powerOfTwo(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> s(nb, 0.0), n(nb, 0.0);
    for (std::size_t i = from; i + L <= to; i += L / 2)
    {
        const auto c = binPower(std::span<const double>(x).subspan(i, L), w, M);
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

std::optional<HeldWindow> heldWindow(const std::vector<double>& mean, int rate)
{
    const std::size_t n = mean.size();
    const auto r = static_cast<std::size_t>(0.05 * rate);
    std::vector<double> rd;
    for (std::size_t i = 0; i + r <= n; i += r)
    {
        double p = 0.0;
        for (std::size_t j = i; j < i + r; ++j) p += mean[j];
        rd.push_back(db(p / static_cast<double>(r)));
    }
    if (rd.size() < 10) return std::nullopt;
    HeldWindow g;
    // Boden: die leiseste Strecke von fuenf Rahmen (0,25 s) irgendwo im Signal, Leistung gemittelt
    double noiseFloor = 1e300;
    for (std::size_t q = 0; q + 5 <= rd.size(); ++q)
    {
        double p = 0.0;
        for (std::size_t u = q; u < q + 5; ++u) p += std::pow(10.0, rd[u] / 10.0);
        if (db(p / 5.0) < noiseFloor)
        {
            noiseFloor = db(p / 5.0);
            g.noiseFloor.from = q * r;
        }
    }
    g.noiseFloor.db = noiseFloor;
    g.noiseFloor.to = g.noiseFloor.from + 5 * r;
    const double high = *std::max_element(rd.begin(), rd.end());
    std::size_t bestA = 0, bestL = 0;
    for (std::size_t q = 0; q < rd.size();)
    {
        if (rd[q] < high - 6.0)
        {
            ++q;
            continue;
        }
        std::size_t e = q;
        while (e < rd.size() && rd[e] >= high - 6.0) ++e;
        if (e - q > bestL)
        {
            bestL = e - q;
            bestA = q;
        }
        q = e;
    }
    const auto cut = static_cast<std::size_t>(0.15 * rate);
    const std::size_t a = bestA * r + cut, b = (bestA + bestL) * r;
    if (b <= a + cut + static_cast<std::size_t>(0.3 * rate)) return std::nullopt;
    g.from = a;
    g.to = b - cut;
    return g;
}

SustainedTone measureSustainedTone(const std::vector<double>& channel, const std::vector<double>& meanPower, std::size_t a, std::size_t b, int rate,
                       double expectedHz, const SustainedToneFloor* noiseFloor)
{
    SustainedTone e;
    e.windowS = static_cast<double>(b - a) / rate;
    std::vector<double> piece(channel.begin() + static_cast<std::ptrdiff_t>(a), channel.begin() + static_cast<std::ptrdiff_t>(b));

    // Tonhoehe: B2 mit Vorgaben, Standardabweichung in Cent gegen den Median
    const Pitch th = pitch(piece, rate, 0.5 * expectedHz, 2.0 * expectedHz);
    std::vector<double> hz;
    for (double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    e.voiced = th.hz.empty() ? 0.0 : static_cast<double>(hz.size()) / static_cast<double>(th.hz.size());
    if (hz.size() * 2 < th.hz.size()) return e;
    std::vector<double> sorted = hz;
    std::sort(sorted.begin(), sorted.end());
    e.f0 = sorted[sorted.size() / 2];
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
    e.centBand = effectivePerBand(c, th.stepS, kTimeBands);

    // Pegel: Rahmen 50 ms, Standardabweichung der dB; einmal ueber alle Kanaele, einmal am Kanal
    auto sdFrames = [&](auto&& power) {
        const auto r = static_cast<std::size_t>(0.05 * rate);
        double t1 = 0.0, t2 = 0.0, n = 0.0;
        for (std::size_t i = a; i + r <= b; i += r)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += power(j);
            const double d = db(p / static_cast<double>(r));
            t1 += d;
            t2 += d * d;
            n += 1.0;
        }
        return std::sqrt(std::max(0.0, t2 / n - (t1 / n) * (t1 / n)));
    };
    e.sdDbMean = sdFrames([&](std::size_t j) { return meanPower[j]; });
    e.sdDbChannel = sdFrames([&](std::size_t j) { return channel[j] * channel[j]; });

    // Huelle fuer die Baender: Rahmen drei Perioden (mindestens 20 ms), Schritt 5 ms, Mittel ueber alle Kanaele
    {
        const std::size_t r = std::max<std::size_t>(static_cast<std::size_t>(0.02 * rate), static_cast<std::size_t>(3.0 * rate / e.f0));
        const auto h = static_cast<std::size_t>(0.005 * rate);
        std::vector<double> d;
        for (std::size_t i = a; i + r <= b; i += h)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += meanPower[j];
            d.push_back(db(p / static_cast<double>(r)));
        }
        e.dbBand = effectivePerBand(d, 0.005, kTimeBands);
    }

    // Geraeusch gegen Ton als Kamm (B4 `rest` passt Rauschspitzen als Spuren an, Messbericht §1)
    e.comb = noiseInComb(piece, rate, th, e.f0, sustainedToneCombBands());
    e.octaves = noiseInComb(piece, rate, th, e.f0, sustainedToneOctaves());
    if (noiseFloor != nullptr)
    {
        const auto oversampling = [&](const NoiseInComb& g, const std::vector<double>& band, std::vector<double>& out) {
            const auto bo = floorPerBin(channel, noiseFloor->from, noiseFloor->to, rate, g.length, band);
            for (std::size_t s = 0; s < bo.size(); ++s)
                out.push_back(bo[s] > 1e-18 ? db(g.noiseBinMean[s]) - db(bo[s]) : std::numeric_limits<double>::quiet_NaN());  // digitale Stille
        };
        oversampling(e.comb, sustainedToneCombBands(), e.aboveFloorDb);
        oversampling(e.octaves, sustainedToneOctaves(), e.octavesAboveFloorDb);
        double p = 0.0;
        for (std::size_t j = a; j < b; ++j) p += meanPower[j];
        e.toneAboveFloorDb = db(p / static_cast<double>(b - a)) - noiseFloor->db;
    }
    e.valid = true;
    return e;
}

}  // namespace lumi::messung
