/**
 * @file Psola.cpp
 * @brief Loop: TD-PSOLA fuer einstimmigen Gesang (Stufe 15h, S170)
 */

#include "loop/Psola.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace lumi::loop
{

namespace
{

/// Bis hierhin glaettet der Tiefpass vor der Suche nach dem Gipfel (von Claude gesetzt): ueber
/// dem Grundton jeder Stimme, unter den meisten zweiten Formanten — der Gipfel je Periode ist
/// dann der Puls, nicht ein Nachschwingen des Formanten.
constexpr double kSmoothingHz = 1000.0;
/// So weit (Anteil der Periode) um die erwartete Stelle wird der Gipfel gesucht.
constexpr double kSearchShare = 0.2;

/// Das Lesen auf Bruchteile: gefensterter Sinc, 16 Stuetzen (k = −7 … 8 um den Abtastwert vor der
/// Stelle), Kaiser β = 8, 1024 Phasen, je Phase auf die Summe 1 gebracht (von Claude gesetzt).
constexpr int kSupportPoints = 16;
constexpr int kPhases = 1024;
constexpr double kKaiserBeta = 8.0;

/// I0, die modifizierte Besselfunktion erster Art, als Reihe (fuer das Kaiser-Fenster).
double besselI0(double x)
{
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 50; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-17 * sum) break;
    }
    return sum;
}

using SincTable = std::array<std::array<double, kSupportPoints>, kPhases>;

const SincTable& sincTable()
{
    static const SincTable table = [] {
        SincTable t{};
        const double half = kSupportPoints / 2.0;
        const double norm = besselI0(kKaiserBeta);
        for (int p = 0; p < kPhases; ++p)
        {
            const double fraction = static_cast<double>(p) / kPhases;
            double sum = 0.0;
            for (int k = 0; k < kSupportPoints; ++k)
            {
                const double x = fraction - static_cast<double>(k - (kSupportPoints / 2 - 1));  // Abstand zur Stuetze k − 7
                const double sinc = x == 0.0 ? 1.0 : std::sin(std::numbers::pi * x) / (std::numbers::pi * x);
                const double r = x / half;
                const double window = std::abs(r) >= 1.0 ? 0.0 : besselI0(kKaiserBeta * std::sqrt(1.0 - r * r)) / norm;
                t[static_cast<std::size_t>(p)][static_cast<std::size_t>(k)] = sinc * window;
                sum += sinc * window;
            }
            for (double& w : t[static_cast<std::size_t>(p)]) w /= sum;
        }
        return t;
    }();
    return table;
}

/// Ein Kanal (`kanal` 0 oder 1) von `stereo` an der Stelle `q` mit Bruchteil; ausserhalb Stille.
double read(const std::vector<float>& stereo, std::int64_t n, int channel, double q)
{
    auto bottom = static_cast<std::int64_t>(std::floor(q));
    auto phase = std::llround((q - static_cast<double>(bottom)) * kPhases);
    if (phase == kPhases)
    {
        phase = 0;
        ++bottom;
    }
    const auto& w = sincTable()[static_cast<std::size_t>(phase)];
    double sum = 0.0;
    for (int k = 0; k < kSupportPoints; ++k)
    {
        const std::int64_t i = bottom + k - (kSupportPoints / 2 - 1);
        if (i < 0 || i >= n) continue;
        sum += w[static_cast<std::size_t>(k)] * stereo[static_cast<std::size_t>(2 * i + channel)];
    }
    return sum;
}

/// Ein Pol vorwaerts und rueckwaerts: ohne Versatz in der Zeit.
std::vector<double> smoothed(const std::vector<double>& x, int rate)
{
    const double a = std::exp(-2.0 * std::numbers::pi * kSmoothingHz / rate);
    std::vector<double> y(x.size());
    double z = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) y[i] = z = (1.0 - a) * x[i] + a * z;
    z = 0.0;
    for (std::size_t i = x.size(); i-- > 0;) y[i] = z = (1.0 - a) * y[i] + a * z;
    return y;
}

/// Die Frequenz des Verlaufs an Abtastwert `t`; 0 = nicht gesungen. Zwischen zwei gesungenen
/// Rahmen linear, sonst der naechste Rahmen.
double hzAt(const PitchContour& v, double t)
{
    if (v.hz.empty() || v.step <= 0) return 0.0;
    const double j = t / v.step;
    const auto last = static_cast<std::int64_t>(v.hz.size()) - 1;
    const auto bottom = std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor(j)), 0, last);
    const auto top = std::min(bottom + 1, last);
    const double a = v.hz[static_cast<std::size_t>(bottom)];
    const double b = v.hz[static_cast<std::size_t>(top)];
    if (a > 0.0 && b > 0.0)
    {
        const double f = std::clamp(j - static_cast<double>(bottom), 0.0, 1.0);
        return a + (b - a) * f;
    }
    return j - static_cast<double>(bottom) < 0.5 ? a : b;
}

/// Wo im Bereich [von, bis] das Signal am hoechsten ist, parabolisch ueber die Nachbarn verfeinert.
double findPeak(const std::vector<double>& x, std::int64_t from, std::int64_t to)
{
    std::int64_t best = from;
    for (std::int64_t i = from + 1; i <= to; ++i)
        if (x[static_cast<std::size_t>(i)] > x[static_cast<std::size_t>(best)]) best = i;
    if (best <= 0 || best + 1 >= static_cast<std::int64_t>(x.size())) return static_cast<double>(best);
    const double l = x[static_cast<std::size_t>(best - 1)];
    const double m = x[static_cast<std::size_t>(best)];
    const double r = x[static_cast<std::size_t>(best + 1)];
    const double denominator = l - 2.0 * m + r;
    return static_cast<double>(best) + (denominator < 0.0 ? std::clamp(0.5 * (l - r) / denominator, -0.5, 0.5) : 0.0);
}

/// Hann je Haelfte: 1 an der Marke, 0 an der Nachbarmarke.
double window(double share)
{
    return 0.5 * (1.0 + std::cos(std::numbers::pi * share));
}

class TimeStretcherPsola final : public TimeStretcher
{
public:
    explicit TimeStretcherPsola(const PYinSettings& pyin) : m_pyin(pyin) {}

    [[nodiscard]] std::string name() const override { return "TD-PSOLA"; }
    [[nodiscard]] bool keepsFormants() const override { return true; }

    [[nodiscard]] std::vector<float> compute(const std::vector<float>& stereo, int rate, std::int64_t outFrames,
                                            const std::function<double(std::int64_t)>& semitones,
                                            const std::function<double(double)>& map) const override
    {
        if (outFrames <= 0 || rate <= 0) return {};
        std::vector<float> result(static_cast<std::size_t>(2 * outFrames), 0.0f);
        const auto n = static_cast<std::int64_t>(stereo.size() / 2);
        if (n == 0) return result;

        // die Tonhoehe je Block, gefragt in der Mitte des Blocks (Vertrag von `Dehner`)
        std::vector<double> beta(static_cast<std::size_t>((outFrames + kTimeStretcherBlock - 1) / kTimeStretcherBlock), 1.0);
        for (std::size_t b = 0; b < beta.size(); ++b)
        {
            const auto k = static_cast<std::int64_t>(b) * kTimeStretcherBlock;
            const std::int64_t block = std::min<std::int64_t>(kTimeStretcherBlock, outFrames - k);
            // begrenzt auf drei Oktaven, damit der Abstand der Koerner nie gegen null geht
            beta[b] = semitones ? std::pow(2.0, std::clamp(semitones(k + block / 2), -36.0, 36.0) / 12.0) : 1.0;
        }

        std::vector<double> mono(static_cast<std::size_t>(n));
        for (std::int64_t i = 0; i < n; ++i)
            mono[static_cast<std::size_t>(i)] =
                0.5 * (static_cast<double>(stereo[static_cast<std::size_t>(2 * i)]) + stereo[static_cast<std::size_t>(2 * i + 1)]);
        const std::vector<PsolaMarker> markers = psolaMarkers(mono, rate, measurePitchContour(stereo, rate, m_pyin));
        const auto m = static_cast<std::int64_t>(markers.size());
        const auto position = [&markers](std::int64_t i) { return markers[static_cast<std::size_t>(i)].position; };

        std::vector<double> left(static_cast<std::size_t>(outFrames), 0.0);
        std::vector<double> right(static_cast<std::size_t>(outFrames), 0.0);
        std::vector<double> sum(static_cast<std::size_t>(outFrames), 0.0);
        const double ratio = static_cast<double>(n) / static_cast<double>(outFrames);
        const double muted = std::max(1.0, std::round(kPsolaUnvoicedDistanceS * rate));

        // SPT3-1 a: die Stelle der Eingabe unter Abtastwert o des Ergebnisses; ohne Karte genau `o * verhaeltnis`
        const auto inputAt = [&](double o) { return map ? map(o) : o * ratio; };
        // und umgekehrt fuer die erste Marke (mit Karte durch Halbieren — sie steigt)
        const auto outputAt = [&](double e) {
            if (!map) return e / ratio;
            double lo = 0.0;
            double hi = static_cast<double>(outFrames);
            for (int i = 0; i < 60; ++i)
            {
                const double center = 0.5 * (lo + hi);
                (map(center) < e ? lo : hi) = center;
            }
            return 0.5 * (lo + hi);
        };
        double ts = outputAt(position(0));
        while (ts < static_cast<double>(outFrames))
        {
            // die Marke, die der Stelle der Eingabe am naechsten liegt
            const double ta = inputAt(ts);
            auto i = static_cast<std::int64_t>(
                std::lower_bound(markers.begin(), markers.end(), ta, [](const PsolaMarker& mk, double t) { return mk.position < t; }) -
                markers.begin());
            if (i == m || (i > 0 && ta - position(i - 1) < position(i) - ta)) --i;
            const PsolaMarker& marker = markers[static_cast<std::size_t>(i)];
            // mindestens ein Abtastwert, damit der Schritt nie null wird
            const double toRight =
                std::max(1.0, i + 1 < m ? position(i + 1) - marker.position : (i > 0 ? marker.position - position(i - 1) : muted));
            const double toLeft = std::max(1.0, i > 0 ? marker.position - position(i - 1) : toRight);

            const auto block = std::min<std::size_t>(static_cast<std::size_t>(ts) / kTimeStretcherBlock, beta.size() - 1);
            const double b = marker.sung ? beta[block] : 1.0;
            const double factor = b < 1.0 ? std::sqrt(1.0 / b) : 1.0;
            // das Korn liegt auf ts (mit Bruchteil); Abtastwert o liest den Klang an marke + (o − ts)
            const auto from = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::floor(ts - toLeft)) + 1);
            const auto to = std::min<std::int64_t>(outFrames - 1, static_cast<std::int64_t>(std::ceil(ts + toRight)) - 1);
            for (std::int64_t o = from; o <= to; ++o)
            {
                const double j = static_cast<double>(o) - ts;
                if (j <= -toLeft || j >= toRight) continue;
                const double w = j < 0.0 ? window(-j / toLeft) : window(j / toRight);
                const double q = marker.position + j;
                left[static_cast<std::size_t>(o)] += factor * w * read(stereo, n, 0, q);
                right[static_cast<std::size_t>(o)] += factor * w * read(stereo, n, 1, q);
                sum[static_cast<std::size_t>(o)] += w;
            }
            ts += toRight / b;
        }

        for (std::int64_t k = 0; k < outFrames; ++k)
        {
            const double divisor = std::max(1.0, sum[static_cast<std::size_t>(k)]);
            result[static_cast<std::size_t>(2 * k)] = static_cast<float>(left[static_cast<std::size_t>(k)] / divisor);
            result[static_cast<std::size_t>(2 * k + 1)] = static_cast<float>(right[static_cast<std::size_t>(k)] / divisor);
        }
        return result;
    }

private:
    PYinSettings m_pyin;
};

}  // namespace

std::vector<PsolaMarker> psolaMarkers(const std::vector<double>& mono, int rate, const PitchContour& contour)
{
    std::vector<PsolaMarker> markers;
    const auto n = static_cast<std::int64_t>(mono.size());
    if (n == 0 || rate <= 0) return markers;
    const std::vector<double> smooth = smoothed(mono, rate);
    const auto muted = std::max<std::int64_t>(1, std::llround(kPsolaUnvoicedDistanceS * rate));

    std::int64_t t = 0;  // ab hier wird die naechste Marke gesucht
    while (t < n)
    {
        const double hz = hzAt(contour, static_cast<double>(t));
        if (hz <= 0.0)
        {
            // nach einer gesungenen Marke nicht gleich daneben, sondern im Abstand der stummen
            const std::int64_t s =
                markers.empty() ? t : std::max(t, static_cast<std::int64_t>(std::ceil(markers.back().position)) + muted);
            if (s >= n) break;
            markers.push_back({static_cast<double>(s), false});
            t = s + muted;
            continue;
        }
        const double period = rate / hz;
        std::int64_t from = t;
        std::int64_t to = t + std::llround(period) - 1;
        if (!markers.empty() && markers.back().sung)
        {
            // um die erwartete Stelle: eine Periode nach der vorigen Marke
            const double expected = markers.back().position + period;
            from = std::max<std::int64_t>(static_cast<std::int64_t>(std::floor(markers.back().position)) + 1,
                           std::llround(expected - kSearchShare * period));
            to = std::llround(expected + kSearchShare * period);
        }
        to = std::min(to, n - 1);
        if (from > to) break;
        const double g = findPeak(smooth, from, to);
        markers.push_back({g, true});
        t = static_cast<std::int64_t>(std::floor(g)) + 1;
    }
    if (markers.empty()) markers.push_back({0.0, false});
    return markers;
}

std::unique_ptr<TimeStretcher> timeStretcherPsola(const PYinSettings& pyin)
{
    return std::make_unique<TimeStretcherPsola>(pyin);
}

}  // namespace lumi::loop
