/**
 * @file Wellenschleife.cpp
 * @brief Gemeinsam: die Schleife der Rechenfassung 2 (Herleitung im Kopf von `Wellenschleife.hpp`)
 */
#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr std::size_t kRing = 1 << 15;  // 0,68 s bei 48 kHz: laenger als jede Verzoegerung
constexpr std::size_t kAus = 1024;      // Ring der Ausgabe der Laufstrecke: laenger als Vorgriff und Halbbreite
constexpr int kVorgriffKnick = 8;       // Takte ueber die Halbbreite hinaus, bis zu denen Kanten abgearbeitet werden

/// Rechenfassung 3 (SS1 a): r(x) = bandbegrenzte Stufe − Stufe und r2(x) = bandbegrenzte Rampe − Rampe, x in Takten,
/// |x| ≤ 16; Kaiser-Sinc mit Grenze 0,4325 · Rate (Durchlass bis 0,365 · Rate, 70 dB, β = 6,76), 512 Stellen je Takt —
/// wie die Probe `proben/2026-12-14_S275_k1_schleife.hpp` (`BlepTafel`).
class BlepTafel
{
public:
    static constexpr int kJe = 512;
    static constexpr int kHalb = 16;

    BlepTafel()
    {
        constexpr double fc = 0.4325, beta = 6.76;
        const int n = 2 * kHalb * kJe + 1;
        std::vector<double> h(static_cast<std::size_t>(n));
        const auto bessel = [](double x) {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        double summe = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double x = static_cast<double>(i - kHalb * kJe) / kJe;
            const double a = 2.0 * kPi * fc * x;
            const double sinc = std::abs(a) < 1e-12 ? 1.0 : std::sin(a) / a;
            const double u = x / kHalb;
            h[static_cast<std::size_t>(i)] = sinc * bessel(beta * std::sqrt(std::max(0.0, 1.0 - u * u))) / bessel(beta);
            summe += h[static_cast<std::size_t>(i)];
        }
        m_stufe.resize(static_cast<std::size_t>(n));
        double lauf = 0.0;
        for (int i = 0; i < n; ++i)
        {
            lauf += 0.5 * h[static_cast<std::size_t>(i)] / summe;
            m_stufe[static_cast<std::size_t>(i)] = lauf;
            lauf += 0.5 * h[static_cast<std::size_t>(i)] / summe;
        }
        m_rampe.resize(static_cast<std::size_t>(n));
        double flaeche = 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (i > 0) flaeche += 0.5 * (m_stufe[static_cast<std::size_t>(i - 1)] + m_stufe[static_cast<std::size_t>(i)]) / kJe;
            m_rampe[static_cast<std::size_t>(i)] = flaeche;
        }
    }
    /// r(x) = bandbegrenzte Stufe − Stufe.
    [[nodiscard]] double stufe(double x) const
    {
        const double pos = (x + kHalb) * kJe;
        if (pos <= 0.0 || pos >= static_cast<double>(m_stufe.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        return m_stufe[i] + (m_stufe[i + 1] - m_stufe[i]) * f - (x >= 0.0 ? 1.0 : 0.0);
    }
    /// r2(x) = bandbegrenzte Rampe − max(0, x).
    [[nodiscard]] double rampe(double x) const
    {
        const double pos = (x + kHalb) * kJe;
        if (pos <= 0.0 || pos >= static_cast<double>(m_rampe.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        return m_rampe[i] + (m_rampe[i + 1] - m_rampe[i]) * f - std::max(0.0, x);
    }

private:
    std::vector<double> m_stufe, m_rampe;
};

const BlepTafel& blepTafel()
{
    static const BlepTafel t;
    return t;
}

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
    std::vector<Complex> xzz(n / 2 + 1), xzr(n / 2 + 1), xtu(n / 2 + 1), xrr(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * rate / static_cast<double>(n));
        const Kettenmatrix m = kettenmatrix(eingang, hz, luft);
        const Complex nenner = zc * m.c + m.d;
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

Complex firAntwort(const std::vector<double>& h, double hz, int rate)
{
    const double w = 2.0 * kPi * hz / rate;
    Complex s(0.0, 0.0);
    for (std::size_t j = 0; j < h.size(); ++j) s += h[j] * Complex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

Complex schleifenImpedanz(const Eingangsglied& glied, const SchleifenFilter& a, const SchleifenFilter& b, double w, double zylinderLaengeM,
                          double hz, int rate, const Luft& luft)
{
    Complex r = firAntwort(a.reflexion, hz, rate);
    if (!b.reflexion.empty() && w != 0.0) r = (1.0 - w) * r + w * firAntwort(b.reflexion, hz, rate);
    const Complex g = r * std::exp(Complex(0.0, -2.0 * kPi * hz * 2.0 * zylinderLaengeM / luft.schall));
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
      m_aus(kAus, 0.0),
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
    m_zugFuer = -1.0;  // die gemischten Saetze neu
    groesseAmEnde();
}

void Wellenschleife::setzeHandSaetze(SchleifenFilter zuA, SchleifenFilter zuB)
{
    m_c = std::move(zuA);
    m_d = std::move(zuB);
    m_mitHand = true;
    m_zugFuer = -1.0;  // die gemischten Saetze neu
    groesseAmEnde();
}

void Wellenschleife::setzeNichtlinear(double beta, double eckHz)
{
    m_beta = beta;
    m_gleichPol = std::exp(-2.0 * kPi * std::max(0.0, eckHz) / m_rate);
}

void Wellenschleife::reflexionUndAbstrahlung(const double* h, double& refl, double& abstr)
{
    const auto aus = [&](const SchleifenFilter& s, bool reflexion) {
        const std::vector<double>& f = reflexion ? s.reflexion : s.abstrahlung;
        return skalarprodukt(f.data(), h, f.size());
    };
    if (!m_mitB && !m_mitHand)
    {
        refl = aus(m_a, true);
        abstr = aus(m_a, false);
        return;
    }
    const double w = m_mitB ? std::clamp(m_mischung, 0.0, 1.0) : 0.0;
    const double hand = m_mitHand ? std::clamp(m_hand, 0.0, 1.0) : 0.0;
    const bool zugRuhig = w == m_letzteW, handRuhig = hand == m_letzteHand;
    m_letzteW = w;
    m_letzteHand = hand;
    if (!zugRuhig)
    {
        // der Zug in Bewegung (je Takt neu): die Ausgaenge der Saetze gemischt, (1 − h)·[(1 − w)·A + w·B] + h·[…]
        const auto gemischt = [&](bool reflexion) {
            const auto zwischen = [&](const SchleifenFilter& a, const SchleifenFilter& b) {
                if (w == 0.0) return aus(a, reflexion);
                if (w == 1.0) return aus(b, reflexion);
                const double x = aus(a, reflexion);
                return x + w * (aus(b, reflexion) - x);
            };
            if (hand == 0.0) return zwischen(m_a, m_b);
            if (hand == 1.0) return zwischen(m_c, m_d);
            const double offen = zwischen(m_a, m_b);
            return offen + hand * (zwischen(m_c, m_d) - offen);
        };
        refl = gemischt(true);
        abstr = gemischt(false);
        return;
    }
    // der Zug in Ruhe: die Saetze einmal nach dem Zug gemischt (Hand offen, Hand zu)
    nachDemZug(w);
    if (hand == 0.0 || hand == 1.0)
    {
        const SchleifenFilter& s = hand == 0.0 ? m_offen : m_zu;
        refl = aus(s, true);
        abstr = aus(s, false);
        return;
    }
    if (!handRuhig)
    {
        // nur die Hand in Bewegung: zwei Skalarprodukte je Art, die Ausgaenge gemischt
        const auto gemischt = [&](bool reflexion) {
            const double offen = aus(m_offen, reflexion);
            return offen + hand * (aus(m_zu, reflexion) - offen);
        };
        refl = gemischt(true);
        abstr = gemischt(false);
        return;
    }
    // alles in Ruhe: die Filter auch nach der Hand einmal gemischt, ein Skalarprodukt je Art
    if (hand != m_handFuer)
    {
        mischeSatz(m_offen, m_zu, hand, m_gemischt);
        m_handFuer = hand;
    }
    refl = aus(m_gemischt, true);
    abstr = aus(m_gemischt, false);
}

namespace
{

/// Linear je Glied der Impulsantwort: x + a·(y − x); gleich lange Filter (eine Laenge je Art, §2.2).
void mische(const std::vector<double>& x, const std::vector<double>& y, double a, std::vector<double>& aus)
{
    if (a == 0.0)
        aus = x;
    else if (a == 1.0)
        aus = y;
    else if (x.size() != y.size())  // nicht vorgesehen: ungleich lange Saetze, mit Nullen aufgefuellt
    {
        aus.assign(std::max(x.size(), y.size()), 0.0);
        for (std::size_t j = 0; j < aus.size(); ++j)
        {
            const double u = j < x.size() ? x[j] : 0.0, v = j < y.size() ? y[j] : 0.0;
            aus[j] = u + a * (v - u);
        }
    }
    else
    {
        aus.resize(x.size());
        mischeLinear(x.data(), y.data(), a, aus.data(), x.size());
    }
}

}  // namespace

void Wellenschleife::mischeSatz(const SchleifenFilter& a, const SchleifenFilter& b, double x, SchleifenFilter& aus)
{
    mische(a.reflexion, b.reflexion, x, aus.reflexion);
    mische(a.abstrahlung, b.abstrahlung, x, aus.abstrahlung);
}

void Wellenschleife::nachDemZug(double w)
{
    if (w == m_zugFuer) return;
    mischeSatz(m_a, m_b, w, m_offen);
    if (m_mitHand) mischeSatz(m_c, m_d, w, m_zu);
    m_zugFuer = w;
    m_handFuer = -1.0;
}

void Wellenschleife::setzeZylinderLaenge(double laengeM)
{
    m_laenge = std::clamp(laengeM, 0.01, 0.4 * kRing * m_luft.schall / m_rate);
}

double Wellenschleife::steigung(const Knoten& a, const Knoten& b)
{
    return (b.phi - a.phi) / static_cast<double>(b.j - a.j) - 0.5 * static_cast<double>(a.j + b.j);
}

void Wellenschleife::blep(double t, double sprung, std::int64_t n)
{
    const BlepTafel& tafel = blepTafel();
    const auto von = static_cast<std::int64_t>(std::ceil(t - BlepTafel::kHalb));
    const auto bis = static_cast<std::int64_t>(std::floor(t + BlepTafel::kHalb));
    if (von < n) ++m_verworfen;
    for (std::int64_t k = std::max(von, n); k <= bis; ++k)
        m_aus[static_cast<std::size_t>(k) % kAus] += sprung * tafel.stufe(static_cast<double>(k) - t);
}

void Wellenschleife::blamp(double t, double knick, std::int64_t n)
{
    const BlepTafel& tafel = blepTafel();
    const auto von = static_cast<std::int64_t>(std::ceil(t - BlepTafel::kHalb));
    const auto bis = static_cast<std::int64_t>(std::floor(t + BlepTafel::kHalb));
    if (von < n) ++m_verworfen;
    for (std::int64_t k = std::max(von, n); k <= bis; ++k)
        m_aus[static_cast<std::size_t>(k) % kAus] += knick * tafel.rampe(static_cast<double>(k) - t);
}

void Wellenschleife::stuetze(double t, double v, std::int64_t n)
{
    if (m_hatStuetze)
    {
        const double dauer = t - m_tS;
        if (dauer < 1e-9)
        {
            // senkrecht: ein Sprung
            blep(t, v - m_vS, n);
            m_vS = v;
            return;
        }
        const double steig = (v - m_vS) / dauer;
        // Weg C: ein Knick nur dort bandbegrenzt, wo ein Stueck kuerzer als ein halber Takt ist (eine steile Front)
        if (std::min(dauer, m_dauerVor) < 0.5) blamp(m_tS, steig - m_steigVor, n);
        m_steigVor = steig;
        m_dauerVor = dauer;
        for (; static_cast<double>(m_fuelle) <= t; ++m_fuelle)
        {
            const double k = static_cast<double>(m_fuelle);
            m_aus[static_cast<std::size_t>(m_fuelle) % kAus] += m_vS + (v - m_vS) * (k - m_tS) / dauer;
        }
    }
    else
        m_fuelle = static_cast<std::int64_t>(std::floor(t)) + 1;
    m_tS = t;
    m_vS = v;
    m_hatStuetze = true;
}

double Wellenschleife::amEndeZu(std::int64_t n)
{
    // Kanten bis zum Vorgriff: ihre Ankunft liegt sicher hinter jeder noch kommenden (kleinste Laufzeit > Vorgriff).
    // Eine Kante zwischen Nachbarn ist eine Welle (Zeit = −Steigung, Wert = Mittel der beiden), eine Kante ueber eine
    // Luecke ein Stoss (Zeit = −Steigung, Sprung = Differenz der Enden) — die zur diskreten Huelle passende Darstellung
    // (S277: der Linienzug durch die Charakteristiken der Eckpunkte setzte den Stoss an den Fuss der Front zurueck, wo eine
    // Charakteristik ausserhalb ihres Intervalls liegt — 39 Faelle ueber −40 dB am Waechter 34m-K1).
    const double grenze = static_cast<double>(n + BlepTafel::kHalb + kVorgriffKnick);
    while (m_huelle.size() >= 2)
    {
        const Knoten& a = m_huelle[0];
        const Knoten& b = m_huelle[1];
        const double t = -steigung(a, b);
        if (t > grenze) break;
        if (b.j == a.j + 1)
            stuetze(t, 0.5 * (a.p + b.p), n);  // eine Welle
        else
        {
            // ein Stoss: bis zu ihm der Wert davor, dort der Sprung (bandbegrenzt)
            stuetze(t, a.p, n);
            ++m_stoesse;
            blep(t, b.p - a.p, n);
            m_tS = t;
            m_vS = b.p;
        }
        m_huelle.pop_front();
    }
    const std::size_t i = static_cast<std::size_t>(n) % kAus;
    double wert = m_aus[i];
    m_aus[i] = 0.0;
    if (m_hatStuetze && m_fuelle <= n)
    {
        // noch nicht gefuellt (die naechste Kante liegt hinter dem Vorgriff): zur naechsten Kante hin linear
        double v = m_vS;
        if (m_huelle.size() >= 2)
        {
            const Knoten& a = m_huelle[0];
            const Knoten& b = m_huelle[1];
            const double t = -steigung(a, b);
            const double ziel = b.j == a.j + 1 ? 0.5 * (a.p + b.p) : a.p;
            if (t > m_tS) v = m_vS + (ziel - m_vS) * (static_cast<double>(n) - m_tS) / (t - m_tS);
        }
        wert += v;
        m_fuelle = n + 1;
    }
    return wert;
}

void Wellenschleife::bereite()
{
    // 1. p⁺ am Ende jetzt: die Laufstrecke (Rechenfassung 3)
    const double amEnde = amEndeZu(static_cast<std::int64_t>(m_zeit));
    // 2. Reflexion und Abstrahlung am Ende
    m_amEnde.schiebe(amEnde);
    const double* h = m_amEnde.daten();
    double refl = 0.0;
    reflexionUndAbstrahlung(h, refl, m_abgestrahlt);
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
    m_fluss.schiebe(fluss);
    const double pPlus = skalarprodukt(m_glied.tu.data(), m_fluss.daten(), m_glied.tu.size()) +
                         skalarprodukt(m_glied.rr.data(), m_zurueckAmEingang.daten(), m_glied.rr.size());
    // in den Zylinder; die Laufzeit mit der Geschwindigkeit c + β·(p⁺ − p⁺₀)/(ρc) (LR12 a)
    const double c = m_luft.schall + m_beta * (pPlus - m_gleich) / (m_luft.dichte * m_luft.schall);
    m_gleich = m_gleichPol * m_gleich + (1.0 - m_gleichPol) * pPlus;
    // Rechenfassung 3: der Punkt (j, Φ_j − j²/2) hinten an die konkave Huelle, s_j = −Laufzeit in Takten (Ankunft
    // j − s_j); Φ als Trapez ueber s, Punkte unter der Huelle fallen weg
    const double s = -m_laenge / std::max(0.5 * m_luft.schall, c) * m_rate;
    if (m_hatLetzt) m_phiEnde += 0.5 * (m_sLetzt + s);
    m_sLetzt = s;
    m_hatLetzt = true;
    const Knoten neu{m_n, pPlus, m_phiEnde};
    while (m_huelle.size() >= 2 && steigung(m_huelle[m_huelle.size() - 2], m_huelle.back()) <= steigung(m_huelle.back(), neu))
        m_huelle.pop_back();
    m_huelle.push_back(neu);
    ++m_n;
    const double rad = m_abgestrahlt;
    m_pos = (m_pos + 1) % kRing;
    m_zeit += 1.0;
    bereite();
    return rad;
}

}  // namespace lumi::kern
