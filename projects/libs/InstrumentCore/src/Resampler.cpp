/**
 * @file Umsetzer.cpp
 * @brief InstrumentCore: die Umsetzung der Abtastrate (siehe Kopf)
 */
#include "InstrumentCore/Resampler.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace lumi::kern
{

namespace
{
constexpr double kPi = std::numbers::pi;
constexpr double kDaempfungDb = 130.0;

/// Die Faktoren je Phase: `phasen` Zeilen zu `breite` Werten; die Zeile zu Phase p gehoert zur Stelle p / phasen nach einem
/// Eingangswert i und reicht ueber die Eingangswerte i − halb + 1 … i + halb.
struct Faktoren
{
    std::size_t phasen = 1, breite = 0, halb = 0;
    std::vector<double> h;
};

/// Die modifizierte Besselfunktion I₀ (Reihe).
double i0(double x)
{
    double s = 1.0, g = 1.0;
    for (int k = 1; k < 200; ++k)
    {
        g *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += g;
        if (g < 1e-18 * s) break;
    }
    return s;
}

std::shared_ptr<const Faktoren> faktorenFuer(int vonRate, int nachRate)
{
    static std::mutex sperre;
    static std::map<std::pair<int, int>, std::shared_ptr<const Faktoren>> merk;
    const std::pair<int, int> schluessel{vonRate, nachRate};
    {
        const std::lock_guard<std::mutex> l(sperre);
        if (const auto it = merk.find(schluessel); it != merk.end()) return it->second;
    }
    const double f = 0.5 * std::min(vonRate, nachRate);
    const double durchlass = std::min(20000.0, 0.907 * f);
    const double grenze = (durchlass + f) / vonRate;  // die Mitte in Halben der Eingangsrate: 2 f_c / vonRate
    const double breiteRad = 2.0 * kPi * (f - durchlass) / vonRate;
    const double halbWerte = 0.5 * (kDaempfungDb - 7.95) / (2.285 * breiteRad);
    const double beta = 0.1102 * (kDaempfungDb - 8.7);
    auto k = std::make_shared<Faktoren>();
    k->phasen = static_cast<std::size_t>(nachRate / std::gcd(vonRate, nachRate));
    k->halb = static_cast<std::size_t>(std::ceil(halbWerte));
    k->breite = 2 * k->halb;
    k->h.resize(k->phasen * k->breite);
    const double norm = i0(beta);
    for (std::size_t p = 0; p < k->phasen; ++p)
        for (std::size_t j = 0; j < k->breite; ++j)
        {
            // Abstand der Stelle vom Eingangswert i − halb + 1 + j
            const double x = static_cast<double>(p) / static_cast<double>(k->phasen) + static_cast<double>(k->halb) - 1.0 - static_cast<double>(j);
            const double u = x / halbWerte;
            if (std::abs(u) >= 1.0) continue;
            const double arg = kPi * grenze * x;
            const double sinc = std::abs(arg) < 1e-12 ? 1.0 : std::sin(arg) / arg;
            k->h[p * k->breite + j] = grenze * sinc * i0(beta * std::sqrt(1.0 - u * u)) / norm;
        }
    std::shared_ptr<const Faktoren> fertig = std::move(k);
    const std::lock_guard<std::mutex> l(sperre);
    return merk.emplace(schluessel, std::move(fertig)).first->second;
}
}  // namespace

std::size_t umgesetzteFrames(std::size_t frames, int vonRate, int nachRate)
{
    if (vonRate <= 0 || nachRate <= 0) throw std::invalid_argument("resampler: the rates must be positive");
    return (frames * static_cast<std::size_t>(nachRate) + static_cast<std::size_t>(vonRate) - 1) / static_cast<std::size_t>(vonRate);
}

std::vector<float> setzeUm(std::span<const float> ton, int kanaele, int vonRate, int nachRate)
{
    if (kanaele <= 0 || vonRate <= 0 || nachRate <= 0 || ton.size() % static_cast<std::size_t>(kanaele) != 0)
        throw std::invalid_argument("resampler: rates and channels must be positive and the samples complete");
    if (vonRate == nachRate) return {ton.begin(), ton.end()};
    const auto k = static_cast<std::size_t>(kanaele);
    const std::size_t ein = ton.size() / k, aus = umgesetzteFrames(ein, vonRate, nachRate);
    const std::shared_ptr<const Faktoren> f = faktorenFuer(vonRate, nachRate);
    const auto schritt = static_cast<std::size_t>(vonRate / std::gcd(vonRate, nachRate));
    std::vector<float> o(aus * k, 0.0f);
    std::vector<double> summe(k);
    for (std::size_t m = 0; m < aus; ++m)
    {
        const std::size_t stelle = m * schritt, i = stelle / f->phasen, p = stelle % f->phasen;
        const double* h = f->h.data() + p * f->breite;
        // der erste Eingangswert der Zeile ist i − halb + 1
        const std::size_t ab = i + 1 >= f->halb ? 0 : f->halb - 1 - i;
        std::fill(summe.begin(), summe.end(), 0.0);
        for (std::size_t j = ab; j < f->breite; ++j)
        {
            const std::size_t q = i + 1 + j - f->halb;
            if (q >= ein) break;
            for (std::size_t c = 0; c < k; ++c) summe[c] += h[j] * static_cast<double>(ton[q * k + c]);
        }
        for (std::size_t c = 0; c < k; ++c) o[m * k + c] = static_cast<float>(summe[c]);
    }
    return o;
}

}  // namespace lumi::kern
