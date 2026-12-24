/**
 * @file Modalresonator.cpp
 * @brief Gemeinsam: der modale Resonator (Herleitung im Kopf von `Modalresonator.hpp`)
 */
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"

#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// n × n komplex, Gauss mit Spaltenpivot (zeilenweise).
///
/// Unter MSVC nicht eingebettet (S270): eingebettet in `poleAusUebertragung` traegt die Matrix Eintraege mit festem
/// Imaginaerteil 0 (Spalte (1, 0)); der Optimierer sieht dann in `<complex>` den Zweig „Divisor null“ erreichbar und
/// warnt C4723. Zur Laufzeit ist das Pivot nie null (es ist die Zahl der Punkte, mindestens 7). Der Weg rechnet gleich.
#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noinline)
#endif
std::vector<Complex> loeseKomplex(std::vector<Complex> a, std::vector<Complex> r, std::size_t n)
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
            const Complex f = a[i * n + s] / a[s * n + s];
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            r[i] -= f * r[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        Complex x = r[s];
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

/// f(x_k) fuer alle k, auf Threads (jede Stelle rechnet fuer sich; das Ergebnis haengt nicht an der Zahl der Threads).
std::vector<Complex> werteAuf(const std::function<Complex(double)>& f, const std::vector<double>& x)
{
    std::vector<Complex> y(x.size());
    constexpr std::size_t stueck = 128;
    parallelJe((x.size() + stueck - 1) / stueck, [&](std::size_t b) {
        for (std::size_t k = b * stueck; k < std::min(x.size(), (b + 1) * stueck); ++k) y[k] = f(x[k]);
    });
    return y;
}

/// Die Normalgleichungen M·x = r (nur das obere Dreieck von M) ueber `punkte` Zeilen der Ausgleichsrechnung;
/// `zeile(q, z)` fuellt die gewichtete Zeile des Punkts q und gibt die gewichtete rechte Seite. Auf Threads je Block von
/// Zeilen von M: jedes Element summiert ein Thread ueber die Punkte in derselben Reihenfolge — Bit fuer Bit wie
/// nacheinander, fuer jede Zahl der Threads.
void normalgleichungen(std::size_t punkte, std::size_t u, const std::function<Complex(std::size_t, std::vector<Complex>&)>& zeile,
                       std::vector<double>& m, std::vector<double>& r)
{
    m.assign(u * u, 0.0);
    r.assign(u, 0.0);
    // Bloecke gleicher Arbeit im oberen Dreieck (Zeile i hat u − i Elemente)
    constexpr std::size_t bloecke = 24;
    std::vector<std::size_t> grenze{0};
    const double gesamt = 0.5 * static_cast<double>(u) * static_cast<double>(u + 1);
    double summe = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        summe += static_cast<double>(u - i);
        if (summe >= gesamt * static_cast<double>(grenze.size()) / bloecke && grenze.size() < bloecke) grenze.push_back(i + 1);
    }
    if (grenze.back() != u) grenze.push_back(u);
    parallelJe(grenze.size() - 1, [&](std::size_t b) {
        const std::size_t i0 = grenze[b], i1 = grenze[b + 1];
        std::vector<Complex> z(u);
        for (std::size_t q = 0; q < punkte; ++q)
        {
            const Complex rechts = zeile(q, z);
            for (std::size_t i = i0; i < i1; ++i)
            {
                r[i] += z[i].real() * rechts.real() + z[i].imag() * rechts.imag();
                const double ar = z[i].real(), ai = z[i].imag();
                double* zm = m.data() + i * u;
                for (std::size_t j = i; j < u; ++j) zm[j] += ar * z[j].real() + ai * z[j].imag();
            }
        }
    });
}

}  // namespace

Complex uebertragungZumEnde(const Bohrung& b, double hz, const Luft& luft)
{
    const Kettenmatrix km = kettenmatrix(b, hz, luft);
    return 1.0 / (km.c * abschlussImpedanz(b, hz, luft) + km.d);
}

std::vector<UebertragungsPol> poleAusUebertragung(const Bohrung& b, double bisHz, double rasterHz, const Luft& luft)
{
    constexpr double von = 15.0;
    std::vector<double> raster;
    for (double f = von; f <= bisHz + 40.0; f += rasterHz) raster.push_back(f);
    const std::vector<Complex> h = werteAuf([&](double f) { return uebertragungZumEnde(b, f, luft); }, raster);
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
        std::vector<Complex> m(9, Complex(0.0, 0.0)), r(3, Complex(0.0, 0.0));
        for (std::size_t j = a; j <= e; ++j)
        {
            const Complex s(0.0, (von + static_cast<double>(j) * rasterHz) / f0);
            const Complex zeile[3] = {h[j], Complex(1.0, 0.0), s};
            const Complex rechts = h[j] * s;
            for (int x = 0; x < 3; ++x)
            {
                r[static_cast<std::size_t>(x)] += std::conj(zeile[x]) * rechts;
                for (int y = 0; y < 3; ++y) m[static_cast<std::size_t>(x * 3 + y)] += std::conj(zeile[x]) * zeile[y];
            }
        }
        const std::vector<Complex> x = loeseKomplex(m, r, 3);
        UebertragungsPol p;
        p.s = x[0] * w0;
        p.hz = std::abs(p.s) / (2.0 * kPi);
        p.q = -std::abs(p.s) / (2.0 * p.s.real());
        if (p.s.real() < 0.0 && p.hz > 0.5 * f0 && p.hz < 1.5 * f0) pole.push_back(p);
    }
    return pole;
}

Complex Modensumme::bei(double hz) const
{
    const Complex z = std::exp(Complex(0.0, -2.0 * kPi * hz / rate));
    Complex s(0.0, 0.0);
    for (std::size_t n = 0; n < pol.size(); ++n) s += gewicht[n] / (1.0 - pol[n] * z) + std::conj(gewicht[n]) / (1.0 - std::conj(pol[n]) * z);
    return s / static_cast<double>(rate);
}

double Modensumme::durchgriff() const
{
    double d = 0.0;
    for (const Complex& g : gewicht) d += 2.0 * g.real();
    return d / rate;
}

Modensumme passeResiduen(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel, double vonHz, double bisHz,
                         int rate, double schrittHz)
{
    const std::size_t n = pole.size(), u = 2 * n;
    Modensumme ms;
    ms.rate = rate;
    for (const UebertragungsPol& p : pole) ms.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    std::vector<double> stellen;
    for (double f = vonHz; f <= bisHz; f += schrittHz) stellen.push_back(f);
    const std::vector<Complex> t = werteAuf(ziel, stellen);
    std::vector<double> m, r;
    normalgleichungen(stellen.size(), u,
                      [&](std::size_t q, std::vector<Complex>& zeile) {
                          const double w = 1.0 / std::abs(t[q]);
                          const Complex z = std::exp(Complex(0.0, -2.0 * kPi * stellen[q] / rate));
                          for (std::size_t i = 0; i < n; ++i)
                          {
                              const Complex x = 1.0 / (1.0 - ms.pol[i] * z) / static_cast<double>(rate);
                              const Complex y = 1.0 / (1.0 - std::conj(ms.pol[i]) * z) / static_cast<double>(rate);
                              zeile[2 * i] = (x + y) * w;                          // Realteil des Gewichts
                              zeile[2 * i + 1] = Complex(0.0, 1.0) * (x - y) * w;  // Imaginaerteil
                          }
                          return t[q] * w;
                      },
                      m, r);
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

double mittlererRealteil(const std::function<Complex(double)>& ziel, double vonHz, double bisHz, double schrittHz)
{
    double summe = 0.0;
    int n = 0;
    for (double f = vonHz; f <= bisHz; f += schrittHz, ++n) summe += ziel(f).real();
    return n > 0 ? summe / n : 0.0;
}

Modensumme hochpassUeberDemBand(double k, double fcHz, int rate)
{
    const double wc = 2.0 * kPi * fcHz;
    Modensumme h;
    h.rate = rate;
    // K − K·ω_c/(s + ω_c): K ohne Gedaechtnis (Pol 0, Δt·2·Re g = K) und ein reeller Pol, impulsinvariant
    h.pol = {Complex(0.0, 0.0), Complex(std::exp(-wc / rate), 0.0)};
    h.gewicht = {Complex(0.5 * k * rate, 0.0), Complex(-0.5 * k * wc, 0.0)};
    return h;
}

Modensumme passeResiduenMitHochpass(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel, double vonHz,
                                    double bisHz, int rate, double restOhm, double fcHz, double* kOut)
{
    double k = restOhm;
    Modensumme m;
    for (int i = 0; i < 4; ++i)
    {
        const Modensumme h = hochpassUeberDemBand(k, fcHz, rate);
        m = passeResiduen(pole, [&](double f) { return ziel(f) - h.bei(f); }, vonHz, bisHz, rate);
        m.pol.insert(m.pol.end(), h.pol.begin(), h.pol.end());
        m.gewicht.insert(m.gewicht.end(), h.gewicht.begin(), h.gewicht.end());
        if (i == 3) break;
        // K so nachfuehren, dass Re Z_d ueber dem Band (200 Hz ueber dem letzten Pol bis 20 kHz) im Mittel `restOhm` ist
        k += restOhm - mittlererRealteil([&](double f) { return m.bei(f); }, bisHz + 200.0, 20000.0);
    }
    if (kOut) *kOut = k;
    return m;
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

namespace
{

/// Das Gewicht der Bank im Resonator: Residuum mal Pol (der Druck aus der Vergangenheit ist Σ 2·Re(g·p·z)).
std::vector<Complex> gewichtMalPol(const Modensumme& m)
{
    std::vector<Complex> g(m.pol.size());
    for (std::size_t n = 0; n < g.size(); ++n) g[n] = m.gewicht[n] * m.pol[n];
    return g;
}

}  // namespace

ModalKern::ModalKern(const Modensumme& m) : m_bank(m.pol, gewichtMalPol(m)), m_dt(1.0 / m.rate), m_durchgriff(m.durchgriff())
{
}

void ModalKern::nachher(double fluss)
{
    m_vorher = m_bank.schritt(fluss * m_dt);
}

AbstrahlungJeFluss::AbstrahlungJeFluss(const Bohrung& b, int rate, const Luft& luft)
    : m_bohrung(b), m_luft(luft), m_rate(rate), m_faktor(abstrahlFaktor(b, rate, kFestFft, luft))
{
}

Complex AbstrahlungJeFluss::operator()(double hz) const
{
    const double x = std::clamp(hz * static_cast<double>(kFestFft) / m_rate, 0.0, static_cast<double>(kFestFft / 2) - 1e-9);
    const auto k = static_cast<std::size_t>(x);
    const Complex faktor = m_faktor[k] + (x - static_cast<double>(k)) * (m_faktor[k + 1] - m_faktor[k]);
    return Complex(0.0, 2.0 * kPi * hz) * m_luft.dichte / (4.0 * kPi) * uebertragungZumEnde(m_bohrung, hz, m_luft) * faktor;
}

Complex Ausgangsfilter::bei(double hz) const
{
    Complex s = bank.pol.empty() ? Complex(0.0, 0.0) : bank.bei(hz);
    const double w = 2.0 * kPi * hz / bank.rate;
    for (std::size_t j = 0; j < fir.size(); ++j) s += fir[j] * Complex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

Ausgangsfilter passeAusgang(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel, std::size_t firTakte, int rate,
                            double bisHz)
{
    const std::size_t np = pole.size(), u = 2 * np + firTakte;
    Ausgangsfilter a;
    a.bank.rate = rate;
    for (const UebertragungsPol& p : pole) a.bank.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    // Normalgleichungen (nur das obere Dreieck)
    std::vector<double> stellen, gewichte;
    for (double f = 30.0; f < std::min(2000.0, bisHz); f += 1.0)
    {
        stellen.push_back(f);
        gewichte.push_back(1.0);
    }
    for (double f = 2000.0; f <= bisHz; f += 5.0)
    {
        stellen.push_back(f);
        gewichte.push_back(std::sqrt(5.0));
    }
    const std::vector<Complex> t = werteAuf(ziel, stellen);
    std::vector<double> m, r;
    normalgleichungen(stellen.size(), u,
                      [&](std::size_t q, std::vector<Complex>& zeile) {
                          const double w = gewichte[q] / std::abs(t[q]);
                          const Complex z = std::exp(Complex(0.0, -2.0 * kPi * stellen[q] / rate));
                          for (std::size_t i = 0; i < np; ++i)
                          {
                              const Complex x = 1.0 / (1.0 - a.bank.pol[i] * z) / static_cast<double>(rate);
                              const Complex y = 1.0 / (1.0 - std::conj(a.bank.pol[i]) * z) / static_cast<double>(rate);
                              zeile[2 * i] = (x + y) * w;
                              zeile[2 * i + 1] = Complex(0.0, 1.0) * (x - y) * w;
                          }
                          Complex zk(1.0, 0.0);
                          for (std::size_t j = 0; j < firTakte; ++j)
                          {
                              zeile[2 * np + j] = zk * w;
                              zk *= z;
                          }
                          return t[q] * w;
                      },
                      m, r);
    double spur = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        spur += m[i * u + i];
        for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
    }
    for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * spur / static_cast<double>(u);
    // Cholesky (symmetrisch positiv), unteres Dreieck, links schauend: L[i][j] = (M[i][j] − Σ_{k<j} L[i][k]·L[j][k]) / L[j][j].
    // Je Block von Spalten erst seine Zeilen nacheinander, dann die Zeilen darunter auf Threads — jedes Element mit
    // derselben Formel und Reihenfolge, Bit fuer Bit wie nacheinander.
    const auto element = [&](std::size_t i, std::size_t j) {
        double s = m[i * u + j];
        const double* li = m.data() + i * u;
        const double* lj = m.data() + j * u;
        for (std::size_t k = 0; k < j; ++k) s -= li[k] * lj[k];
        return s;
    };
    constexpr std::size_t block = 64;
    for (std::size_t j0 = 0; j0 < u; j0 += block)
    {
        const std::size_t j1 = std::min(u, j0 + block);
        for (std::size_t j = j0; j < j1; ++j)
        {
            const double d = std::sqrt(std::max(element(j, j), 1e-300));
            m[j * u + j] = d;
            for (std::size_t i = j + 1; i < j1; ++i) m[i * u + j] = element(i, j) / d;
        }
        if (j1 < u)
        {
            constexpr std::size_t stueck = 16;
            parallelJe((u - j1 + stueck - 1) / stueck, [&](std::size_t b) {
                for (std::size_t i = j1 + b * stueck; i < std::min(u, j1 + (b + 1) * stueck); ++i)
                    for (std::size_t j = j0; j < j1; ++j) m[i * u + j] = element(i, j) / m[j * u + j];
            });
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
    : m_bank(f.bank.pol, f.bank.gewicht),
      m_fir(f.fir),
      m_fluss(f.fir.size()),
      m_dt(1.0 / f.bank.rate)
{
}

double Rohrausgang::schritt(double fluss)
{
    const double s = m_bank.schritt(fluss * m_dt);
    m_fluss.schiebe(fluss);
    return s + skalarprodukt(m_fir.data(), m_fluss.daten(), m_fir.size());
}

}  // namespace lumi::kern
