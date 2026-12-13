/**
 * @file Modalresonator.cpp
 * @brief Gemeinsam: der modale Resonator (Herleitung im Kopf von `Modalresonator.hpp`)
 */
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::kern
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// n × n komplex, Gauss mit Spaltenpivot (zeilenweise).
std::vector<Komplex> loeseKomplex(std::vector<Komplex> a, std::vector<Komplex> r, std::size_t n)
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

/// n × n reell, Gauss mit Spaltenpivot (zeilenweise).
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

}  // namespace

Komplex uebertragungZumEnde(const Bohrung& b, double hz, const Luft& luft)
{
    const Kettenmatrix km = kettenmatrix(b, hz, luft);
    return 1.0 / (km.c * abschlussImpedanz(b, hz, luft) + km.d);
}

std::vector<UebertragungsPol> poleAusUebertragung(const Bohrung& b, double bisHz, double rasterHz, const Luft& luft)
{
    constexpr double von = 15.0;
    std::vector<Komplex> h;
    for (double f = von; f <= bisHz + 40.0; f += rasterHz) h.push_back(uebertragungZumEnde(b, f, luft));
    std::vector<std::size_t> spitzen;
    for (std::size_t i = 1; i + 1 < h.size(); ++i)
        if (std::abs(h[i]) > std::abs(h[i - 1]) && std::abs(h[i]) >= std::abs(h[i + 1])) spitzen.push_back(i);
    std::vector<UebertragungsPol> pole;
    for (std::size_t k = 0; k < spitzen.size(); ++k)
    {
        const std::size_t i = spitzen[k];
        const double f0 = von + static_cast<double>(i) * rasterHz;
        if (f0 > bisHz) break;
        double nachbar = 1e9;
        if (k > 0) nachbar = std::min(nachbar, static_cast<double>(i - spitzen[k - 1]) * rasterHz);
        if (k + 1 < spitzen.size()) nachbar = std::min(nachbar, static_cast<double>(spitzen[k + 1] - i) * rasterHz);
        const double halb = std::min(12.0, 0.35 * nachbar);
        const auto w = static_cast<std::size_t>(std::max(3.0, halb / rasterHz));
        const std::size_t a = i > w ? i - w : 0, e = std::min(h.size() - 1, i + w);
        // H·s = p·H + q + c·s  (s auf die Kreisfrequenz der Spitze bezogen)
        const double w0 = 2.0 * kPi * f0;
        std::vector<Komplex> m(9, Komplex(0.0, 0.0)), r(3, Komplex(0.0, 0.0));
        for (std::size_t j = a; j <= e; ++j)
        {
            const Komplex s(0.0, (von + static_cast<double>(j) * rasterHz) / f0);
            const Komplex zeile[3] = {h[j], Komplex(1.0, 0.0), s};
            const Komplex rechts = h[j] * s;
            for (int x = 0; x < 3; ++x)
            {
                r[static_cast<std::size_t>(x)] += std::conj(zeile[x]) * rechts;
                for (int y = 0; y < 3; ++y) m[static_cast<std::size_t>(x * 3 + y)] += std::conj(zeile[x]) * zeile[y];
            }
        }
        const std::vector<Komplex> x = loeseKomplex(m, r, 3);
        UebertragungsPol p;
        p.s = x[0] * w0;
        p.hz = std::abs(p.s) / (2.0 * kPi);
        p.q = -std::abs(p.s) / (2.0 * p.s.real());
        if (p.s.real() < 0.0 && p.hz > 0.5 * f0 && p.hz < 1.5 * f0) pole.push_back(p);
    }
    return pole;
}

Komplex Modensumme::bei(double hz) const
{
    const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * hz / rate));
    Komplex s(0.0, 0.0);
    for (std::size_t n = 0; n < pol.size(); ++n) s += gewicht[n] / (1.0 - pol[n] * z) + std::conj(gewicht[n]) / (1.0 - std::conj(pol[n]) * z);
    return s / static_cast<double>(rate);
}

double Modensumme::durchgriff() const
{
    double d = 0.0;
    for (const Komplex& g : gewicht) d += 2.0 * g.real();
    return d / rate;
}

Modensumme passeResiduen(const std::vector<UebertragungsPol>& pole, const std::function<Komplex(double)>& ziel, double vonHz, double bisHz,
                         int rate, double schrittHz)
{
    const std::size_t n = pole.size(), u = 2 * n;
    Modensumme ms;
    ms.rate = rate;
    for (const UebertragungsPol& p : pole) ms.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    std::vector<double> m(u * u, 0.0), r(u, 0.0);
    std::vector<Komplex> zeile(u);
    for (double f = vonHz; f <= bisHz; f += schrittHz)
    {
        const Komplex t = ziel(f);
        const double w = 1.0 / std::abs(t);
        const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * f / rate));
        for (std::size_t i = 0; i < n; ++i)
        {
            const Komplex x = 1.0 / (1.0 - ms.pol[i] * z) / static_cast<double>(rate);
            const Komplex y = 1.0 / (1.0 - std::conj(ms.pol[i]) * z) / static_cast<double>(rate);
            zeile[2 * i] = (x + y) * w;                          // Realteil des Gewichts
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
    for (std::size_t i = 0; i < n; ++i) ms.gewicht.emplace_back(x[2 * i], x[2 * i + 1]);
    return ms;
}

double kleinsterRealteil(const Modensumme& m, double vonHz, double bisHz, double schrittHz, double* wo)
{
    double klein = 1e300;
    for (double f = vonHz; f <= bisHz; f += schrittHz)
    {
        const double r = m.bei(f).real();
        if (r < klein)
        {
            klein = r;
            if (wo) *wo = f;
        }
    }
    return klein;
}

ModalKern::ModalKern(const Modensumme& m)
    : m_pol(m.pol), m_gewicht(m.gewicht), m_zustand(m.pol.size(), Komplex(0.0, 0.0)), m_dt(1.0 / m.rate), m_durchgriff(m.durchgriff())
{
}

void ModalKern::nachher(double fluss)
{
    double v = 0.0;
    for (std::size_t n = 0; n < m_pol.size(); ++n)
    {
        m_zustand[n] = m_pol[n] * m_zustand[n] + fluss * m_dt;
        v += 2.0 * (m_gewicht[n] * m_pol[n] * m_zustand[n]).real();
    }
    m_vorher = v;
}

AbstrahlungJeFluss::AbstrahlungJeFluss(const Bohrung& b, int rate, const Luft& luft)
    : m_bohrung(b), m_luft(luft), m_rate(rate), m_faktor(abstrahlFaktor(b, rate, kFestFft, luft))
{
}

Komplex AbstrahlungJeFluss::operator()(double hz) const
{
    const double x = std::clamp(hz * static_cast<double>(kFestFft) / m_rate, 0.0, static_cast<double>(kFestFft / 2) - 1e-9);
    const auto k = static_cast<std::size_t>(x);
    const Komplex faktor = m_faktor[k] + (x - static_cast<double>(k)) * (m_faktor[k + 1] - m_faktor[k]);
    return Komplex(0.0, 2.0 * kPi * hz) * m_luft.dichte / (4.0 * kPi) * uebertragungZumEnde(m_bohrung, hz, m_luft) * faktor;
}

Komplex Ausgangsfilter::bei(double hz) const
{
    Komplex s = bank.pol.empty() ? Komplex(0.0, 0.0) : bank.bei(hz);
    const double w = 2.0 * kPi * hz / bank.rate;
    for (std::size_t j = 0; j < fir.size(); ++j) s += fir[j] * Komplex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

Ausgangsfilter passeAusgang(const std::vector<UebertragungsPol>& pole, const std::function<Komplex(double)>& ziel, std::size_t firTakte, int rate,
                            double bisHz)
{
    const std::size_t np = pole.size(), u = 2 * np + firTakte;
    Ausgangsfilter a;
    a.bank.rate = rate;
    for (const UebertragungsPol& p : pole) a.bank.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    // Normalgleichungen (nur das obere Dreieck)
    std::vector<double> m(u * u, 0.0), r(u, 0.0);
    std::vector<Komplex> zeile(u);
    const auto dazu = [&](double f, double gewicht) {
        const Komplex t = ziel(f);
        const double w = gewicht / std::abs(t);
        const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * f / rate));
        for (std::size_t i = 0; i < np; ++i)
        {
            const Komplex x = 1.0 / (1.0 - a.bank.pol[i] * z) / static_cast<double>(rate);
            const Komplex y = 1.0 / (1.0 - std::conj(a.bank.pol[i]) * z) / static_cast<double>(rate);
            zeile[2 * i] = (x + y) * w;
            zeile[2 * i + 1] = Komplex(0.0, 1.0) * (x - y) * w;
        }
        Komplex zk(1.0, 0.0);
        for (std::size_t j = 0; j < firTakte; ++j)
        {
            zeile[2 * np + j] = zk * w;
            zk *= z;
        }
        const Komplex rechts = t * w;
        for (std::size_t i = 0; i < u; ++i)
        {
            r[i] += zeile[i].real() * rechts.real() + zeile[i].imag() * rechts.imag();
            const double ar = zeile[i].real(), ai = zeile[i].imag();
            double* zm = m.data() + i * u;
            for (std::size_t j = i; j < u; ++j) zm[j] += ar * zeile[j].real() + ai * zeile[j].imag();
        }
    };
    for (double f = 30.0; f < std::min(2000.0, bisHz); f += 1.0) dazu(f, 1.0);
    for (double f = 2000.0; f <= bisHz; f += 5.0) dazu(f, std::sqrt(5.0));
    double spur = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        spur += m[i * u + i];
        for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
    }
    for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * spur / static_cast<double>(u);
    // Cholesky (symmetrisch positiv), unteres Dreieck
    for (std::size_t j = 0; j < u; ++j)
    {
        double d = m[j * u + j];
        for (std::size_t k = 0; k < j; ++k) d -= m[j * u + k] * m[j * u + k];
        d = std::sqrt(std::max(d, 1e-300));
        m[j * u + j] = d;
        for (std::size_t i = j + 1; i < u; ++i)
        {
            double s = m[i * u + j];
            for (std::size_t k = 0; k < j; ++k) s -= m[i * u + k] * m[j * u + k];
            m[i * u + j] = s / d;
        }
    }
    std::vector<double> x(r);
    for (std::size_t i = 0; i < u; ++i)
    {
        for (std::size_t k = 0; k < i; ++k) x[i] -= m[i * u + k] * x[k];
        x[i] /= m[i * u + i];
    }
    for (std::size_t i = u; i-- > 0;)
    {
        for (std::size_t k = i + 1; k < u; ++k) x[i] -= m[k * u + i] * x[k];
        x[i] /= m[i * u + i];
    }
    for (std::size_t i = 0; i < np; ++i) a.bank.gewicht.emplace_back(x[2 * i], x[2 * i + 1]);
    a.fir.assign(x.begin() + static_cast<std::ptrdiff_t>(2 * np), x.end());
    return a;
}

Rohrausgang::Rohrausgang(const Ausgangsfilter& f)
    : m_pol(f.bank.pol),
      m_gewicht(f.bank.gewicht),
      m_zustand(f.bank.pol.size(), Komplex(0.0, 0.0)),
      m_fir(f.fir),
      m_fluss(f.fir.size()),
      m_dt(1.0 / f.bank.rate)
{
}

double Rohrausgang::schritt(double fluss)
{
    double s = 0.0;
    for (std::size_t n = 0; n < m_pol.size(); ++n)
    {
        m_zustand[n] = m_pol[n] * m_zustand[n] + fluss * m_dt;
        s += 2.0 * (m_gewicht[n] * m_zustand[n]).real();
    }
    m_fluss.schiebe(fluss);
    return s + skalarprodukt(m_fir.data(), m_fluss.daten(), m_fir.size());
}

}  // namespace lumi::kern
