/**
 * @file Handweg.cpp
 * @brief InstrumentCore: der Weg der greifenden Hand (ZG3 b; die Rechnung wortgleich aus `loop/Instrument.cpp`, Stufen 25c, 28c-1b)
 */
#include "InstrumentCore/HandPath.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace lumi::kern
{

Handweg::Handweg(double rate, int kopfTon, const std::vector<HandWechsel>& wechsel, std::vector<std::pair<std::int64_t, double>> biegung,
                 bool bundlos, double msJeHalbton)
    : m_bundlos(bundlos), m_kopf(kopfTon), m_biegung(std::move(biegung))
{
    const double jeHalbton = std::clamp(msJeHalbton, kGleitMsMin, kGleitMsMax);
    int vorher = kopfTon;
    std::int64_t vorigerWechsel = 0;
    for (const HandWechsel& w : wechsel)
    {
        const int ton = w.ton;
        Abschnitt ab;
        ab.ankunft = std::max<std::int64_t>(vorigerWechsel, w.ankunft);
        ab.von = vorher;
        ab.nach = ton;
        ab.gleitet = w.gleitet;
        ab.start = ab.ankunft;
        if (w.gleitet)
        {
            const auto dauer = std::llround(std::abs(ton - vorher) * jeHalbton * rate / 1000.0);
            ab.start = std::max<std::int64_t>(vorigerWechsel, ab.ankunft - dauer);
        }
        m_abschnitte.push_back(ab);
        vorher = ton;
        vorigerWechsel = ab.ankunft;
    }
}

void Handweg::setzeSpuren(double rate, std::vector<std::pair<std::int64_t, double>> tonhoehe,
                          const std::vector<std::pair<std::int64_t, double>>& vibratoCent, double vibratoHz, double einsatzMs)
{
    for (auto& p : tonhoehe) m_spurTon.push_back(p);
    for (const auto& [frame, cent] : vibratoCent) m_spurVibrato.push_back({frame, std::max(0.0, cent)});
    m_vibratoSchritt = 2.0 * std::numbers::pi * vibratoHz / rate;
    m_vibratoEinsatz = std::max(1.0, einsatzMs * rate / 1000.0);
}

std::size_t Handweg::begonnen(std::int64_t t) const
{
    std::size_t k = 0;
    while (k < m_abschnitte.size() && m_abschnitte[k].start <= t) ++k;
    return k;
}

double Handweg::anteil(const Abschnitt& ab, std::int64_t t)
{
    return static_cast<double>(t - ab.start) / static_cast<double>(ab.ankunft - ab.start);
}

double Handweg::tonBei(std::int64_t t) const
{
    const std::size_t k = begonnen(t);
    if (k == 0) return m_kopf;
    const Abschnitt& ab = m_abschnitte[k - 1];
    return t < ab.ankunft ? gleite(ab.von, ab.nach, anteil(ab, t)) : ab.nach;
}

double Handweg::biegungBei(std::int64_t t) const
{
    if (m_biegung.empty()) return 0.0;
    if (t <= m_biegung.front().first) return m_biegung.front().second;
    for (std::size_t i = 1; i < m_biegung.size(); ++i)
    {
        const auto& [ta, ha] = m_biegung[i - 1];
        const auto& [tb, hb] = m_biegung[i];
        if (t < tb) return tb > ta ? ha + (hb - ha) * static_cast<double>(t - ta) / static_cast<double>(tb - ta) : hb;
    }
    return m_biegung.back().second;
}

double Handweg::verhaeltnis(std::int64_t t) const
{
    return std::exp2((tonBei(t) + biegungBei(t) + spurBei(t) - m_kopf) / 12.0);
}

double Handweg::spurBei(std::int64_t t) const
{
    double cent = 0.0;
    if (!m_spurVibrato.empty())
    {
        const double tiefe = linear(m_spurVibrato, t) * std::min(1.0, static_cast<double>(t) / m_vibratoEinsatz);
        cent = tiefe * std::sin(m_vibratoSchritt * static_cast<double>(t));
    }
    return linear(m_spurTon, t) + cent / 100.0;
}

double Handweg::hoechstes() const
{
    double ton = m_kopf;
    for (const Abschnitt& ab : m_abschnitte) ton = std::max(ton, static_cast<double>(ab.nach));
    double biegung = 0.0;
    for (const auto& punkt : m_biegung) biegung = std::max(biegung, punkt.second);
    double spur = 0.0;
    for (const auto& punkt : m_spurTon) spur = std::max(spur, punkt.second);
    double vibrato = 0.0;
    for (const auto& punkt : m_spurVibrato) vibrato = std::max(vibrato, punkt.second);
    return std::exp2((ton + biegung + spur - m_kopf) / 12.0 + vibrato / 1200.0);
}

double Handweg::tiefstes() const
{
    double ton = m_kopf;
    for (const Abschnitt& ab : m_abschnitte) ton = std::min(ton, static_cast<double>(ab.nach));
    double biegung = 0.0;
    for (const auto& punkt : m_biegung) biegung = std::min(biegung, punkt.second);
    double spur = 0.0;
    for (const auto& punkt : m_spurTon) spur = std::min(spur, punkt.second);
    double vibrato = 0.0;
    for (const auto& punkt : m_spurVibrato) vibrato = std::max(vibrato, punkt.second);
    return std::exp2((ton + biegung + spur - m_kopf) / 12.0 - vibrato / 1200.0);
}

double Handweg::gleite(int von, int nach, double w) const
{
    const int schritte = std::abs(nach - von);
    if (m_bundlos || schritte == 0) return von + (nach - von) * w;
    const double richtung = nach > von ? 1.0 : -1.0;
    const double stelle = std::clamp(w, 0.0, 1.0) * schritte;
    const double bund = std::min(std::floor(stelle), static_cast<double>(schritte - 1));
    const double innen = stelle - bund;
    const double weiter = innen < kBundHalt ? 0.0 : (innen - kBundHalt) / (1.0 - kBundHalt);
    return von + richtung * (bund + weiter);
}

double Handweg::linear(const std::vector<std::pair<std::int64_t, double>>& punkte, std::int64_t t)
{
    if (punkte.empty()) return 0.0;
    if (t <= punkte.front().first) return punkte.front().second;
    for (std::size_t i = 1; i < punkte.size(); ++i)
    {
        const auto& [ta, wa] = punkte[i - 1];
        const auto& [tb, wb] = punkte[i];
        if (t < tb) return tb > ta ? wa + (wb - wa) * static_cast<double>(t - ta) / static_cast<double>(tb - ta) : wb;
    }
    return punkte.back().second;
}

}  // namespace lumi::kern
