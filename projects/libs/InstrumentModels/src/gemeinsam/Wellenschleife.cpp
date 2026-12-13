/**
 * @file Wellenschleife.cpp
 * @brief Gemeinsam: die Schleife der Rechenfassung 2 (Herleitung im Kopf von `Wellenschleife.hpp`)
 */
#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

#include <cmath>
#include <numbers>

namespace lumi::kern
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr std::size_t kRing = 1 << 15;  // 0,68 s bei 48 kHz: laenger als jede Verzoegerung

}  // namespace

Bohrung ganzeBohrung(const GeteilteBohrung& g, double zusatzM)
{
    Bohrung b = g.rest;
    b.abschnitte = g.eingang.abschnitte;
    b.abschnitte.push_back({g.zylinderLaengeM + zusatzM, g.zylinderRadiusM, g.zylinderRadiusM});
    for (const Abschnitt& a : g.rest.abschnitte) b.abschnitte.push_back(a);
    b.herkunft = g.herkunft;
    return b;
}

Eingangsglied eingangsglied(const Bohrung& eingang, double zylinderRadiusM, int rate, std::size_t takte, const Luft& luft)
{
    const std::size_t n = kFestFft;
    const double zc = luft.dichte * luft.schall / (kPi * zylinderRadiusM * zylinderRadiusM);
    std::vector<Komplex> xzz(n / 2 + 1), xzr(n / 2 + 1), xtu(n / 2 + 1), xrr(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
        const Kettenmatrix m = kettenmatrix(eingang, hz, luft);
        const Komplex nenner = zc * m.c + m.d;
        xzz[k] = (zc * m.a + m.b) / nenner;
        xzr[k] = 2.0 / nenner;
        xtu[k] = zc / nenner;
        xrr[k] = (m.d - zc * m.c) / nenner;
    }
    for (auto* x : {&xzz, &xzr, &xtu, &xrr})
    {
        (*x)[0] = (*x)[0].real();
        (*x)[n / 2] = (*x)[n / 2].real();
    }
    Eingangsglied g;
    g.zz = firFest(xzz, n, takte);
    g.zr = firFest(xzr, n, takte);
    g.tu = firFest(xtu, n, takte);
    g.rr = firFest(xrr, n, takte);
    g.zylinderZc = zc;
    return g;
}

Komplex firAntwort(const std::vector<double>& h, double hz, int rate)
{
    const double w = 2.0 * kPi * hz / rate;
    Komplex s(0.0, 0.0);
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Komplex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

Komplex schleifenImpedanz(const Eingangsglied& glied, const SchleifenFilter& a, const SchleifenFilter& b, double w, double zylinderLaengeM,
                          double hz, int rate, const Luft& luft)
{
    Komplex r = firAntwort(a.reflexion, hz, rate);
    if (!b.reflexion.empty() && w != 0.0) r = (1.0 - w) * r + w * firAntwort(b.reflexion, hz, rate);
    const Komplex g = r * std::exp(Komplex(0.0, -2.0 * kPi * hz * 2.0 * zylinderLaengeM / luft.schall));
    return firAntwort(glied.zz, hz, rate) +
           firAntwort(glied.zr, hz, rate) * g * firAntwort(glied.tu, hz, rate) / (1.0 - firAntwort(glied.rr, hz, rate) * g);
}

Wellenschleife::Wellenschleife(Eingangsglied glied, SchleifenFilter satz, double zylinderLaengeM, int rate, const Luft& luft)
    : m_glied(std::move(glied)),
      m_a(std::move(satz)),
      m_luft(luft),
      m_rate(rate),
      m_laenge(zylinderLaengeM),
      m_fluss(std::max(m_glied.zz.size(), m_glied.tu.size())),
      m_zurueckAmEingang(std::max(m_glied.zr.size(), m_glied.rr.size())),
      m_amEnde(std::max(m_a.reflexion.size(), m_a.abstrahlung.size())),
      m_zurueck(kRing, 0.0)
{
    setzeZylinderLaenge(zylinderLaengeM);
    bereite();
}

void Wellenschleife::groesseAmEnde()
{
    if (m_zeit != 0.0) return;
    std::size_t l = std::max(m_a.reflexion.size(), m_a.abstrahlung.size());
    for (const SchleifenFilter* s : {&m_b, &m_c, &m_d}) l = std::max({l, s->reflexion.size(), s->abstrahlung.size()});
    m_amEnde = Verlauf(l);
    m_zurueck.assign(kRing, 0.0);
    m_zurueckAmEingang = Verlauf(std::max(m_glied.zr.size(), m_glied.rr.size()));
    bereite();
}

void Wellenschleife::setzeZweitSatz(SchleifenFilter zweit)
{
    m_b = std::move(zweit);
    m_mitB = true;
    groesseAmEnde();
}

void Wellenschleife::setzeHandSaetze(SchleifenFilter zuA, SchleifenFilter zuB)
{
    m_c = std::move(zuA);
    m_d = std::move(zuB);
    m_mitHand = true;
    groesseAmEnde();
}

void Wellenschleife::setzeNichtlinear(double beta, double eckHz)
{
    m_beta = beta;
    m_gleichPol = std::exp(-2.0 * kPi * std::max(0.0, eckHz) / m_rate);
}

double Wellenschleife::gemischt(bool reflexion, const double* h) const
{
    const auto aus = [&](const SchleifenFilter& s) {
        const std::vector<double>& f = reflexion ? s.reflexion : s.abstrahlung;
        return skalarprodukt(f.data(), h, f.size());
    };
    const double w = m_mitB ? std::clamp(m_mischung, 0.0, 1.0) : 0.0;
    const double hand = m_mitHand ? std::clamp(m_hand, 0.0, 1.0) : 0.0;
    const auto zwischen = [&](const SchleifenFilter& a, const SchleifenFilter& b) {
        if (w == 0.0) return aus(a);
        if (w == 1.0) return aus(b);
        const double x = aus(a);
        return x + w * (aus(b) - x);
    };
    if (hand == 0.0) return zwischen(m_a, m_b);
    if (hand == 1.0) return zwischen(m_c, m_d);
    const double offen = zwischen(m_a, m_b);
    return offen + hand * (zwischen(m_c, m_d) - offen);
}

void Wellenschleife::setzeZylinderLaenge(double laengeM)
{
    m_laenge = std::clamp(laengeM, 0.01, 0.4 * kRing * m_luft.schall / m_rate);
}

void Wellenschleife::bereite()
{
    const double n = m_zeit;
    // 1. p⁺ am Ende jetzt: zwischen den Ankuenften linear (Ankunftszeiten nicht fallend)
    double amEnde = 0.0;
    while (m_hin.size() >= 2 && m_hin[1].first <= n) m_hin.pop_front();
    if (!m_hin.empty() && m_hin.front().first <= n)
    {
        if (m_hin.size() >= 2)
        {
            const auto& [t0, w0] = m_hin[0];
            const auto& [t1, w1] = m_hin[1];
            amEnde = t1 > t0 ? w0 + (w1 - w0) * (n - t0) / (t1 - t0) : w1;
        }
        else
            amEnde = m_hin.front().second;
    }
    // 2. Reflexion und Abstrahlung am Ende
    m_amEnde.schiebe(amEnde);
    const double* h = m_amEnde.daten();
    const double refl = gemischt(true, h);
    m_abgestrahlt = gemischt(false, h);
    // 3. zurueck: p⁻ kommt nach L/c am Eingang an (gebrochen gelesen)
    m_zurueck[m_pos] = refl;
    const double lesen = static_cast<double>(m_pos) - m_laenge / m_luft.schall * m_rate + kRing;
    const auto i0 = static_cast<std::size_t>(std::floor(lesen));
    const double frac = lesen - std::floor(lesen);
    const double pMinus = (1.0 - frac) * m_zurueck[i0 % kRing] + frac * m_zurueck[(i0 + 1) % kRing];
    m_zurueckAmEingang.schiebe(pMinus);
    // 4. der Druck an der Lippe aus der Vergangenheit
    const std::size_t lzz = m_glied.zz.size();
    m_vorher = (lzz > 1 ? skalarprodukt(m_glied.zz.data() + 1, m_fluss.daten(), lzz - 1) : 0.0) +
               skalarprodukt(m_glied.zr.data(), m_zurueckAmEingang.daten(), m_glied.zr.size());
}

double Wellenschleife::nachher(double fluss)
{
    const double n = m_zeit;
    m_fluss.schiebe(fluss);
    const double pPlus = skalarprodukt(m_glied.tu.data(), m_fluss.daten(), m_glied.tu.size()) +
                         skalarprodukt(m_glied.rr.data(), m_zurueckAmEingang.daten(), m_glied.rr.size());
    // in den Zylinder; die Ankunft am Ende mit der Geschwindigkeit c + β·(p⁺ − p⁺₀)/(ρc) (LR12 a)
    const double c = m_luft.schall + m_beta * (pPlus - m_gleich) / (m_luft.dichte * m_luft.schall);
    m_gleich = m_gleichPol * m_gleich + (1.0 - m_gleichPol) * pPlus;
    double ankunft = n + m_laenge / std::max(0.5 * m_luft.schall, c) * m_rate;
    if (ankunft < m_letzteAnkunft) ankunft = m_letzteAnkunft;  // ueberholt: Stoss, die Werte verschmelzen
    m_letzteAnkunft = ankunft;
    m_hin.emplace_back(ankunft, pPlus);
    const double rad = m_abgestrahlt;
    m_pos = (m_pos + 1) % kRing;
    m_zeit += 1.0;
    bereite();
    return rad;
}

}  // namespace lumi::kern
