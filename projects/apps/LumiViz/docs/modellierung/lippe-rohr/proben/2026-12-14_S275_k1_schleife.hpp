/**
 * Probe K1-1 a (S275): die Schleife des Kerns (`gemeinsam/Wellenschleife`) fuer eine gehaltene Note nachgestellt, mit
 * austauschbarer Behandlung der nichtlinearen Ausbreitung im Zylinder (Schmettern). Zug und Hand in Ruhe, ein gemischter
 * Satz. Die linearen Teile (Eingangsglied, Reflexion, Abstrahlung, Rueckweg) Takt fuer Takt wie der Kern.
 *
 * **Art der Ausbreitung** (`Stoss`):
 * - `Kern`     wie `Wellenschleife::nachher`: Ankunft je Takt n + L/(c + a·w)·fs, a = β/(ρc), w = p⁺ − Gleichanteil; eine
 *              ueberholende Ankunft wird auf die letzte gesetzt (der Stoss sitzt am Fuss der Front), dazwischen linear,
 *              am Takt abgetastet
 * - `Flaeche`  die Entropieloesung der verlustfreien Burgers-Gleichung nach Lax–Oleinik (Flaechenregel, schwache
 *              Stoesse): mit dem Vorlauf s(y) = L/c − L/(c + a·w(y)) (in Takten, zwischen den Takten linear) und
 *              Φ(y) = ∫ s dy ist der Ursprung y* der Welle, die zur verzoegerten Zeit θ ankommt, das Maximum von
 *              Φ(y) − (θ − y)²/2 ueber alle y mit y − s(y) = θ; am Takt abgetastet
 * - `Mittel`   dasselbe, gemittelt ueber den Takt (M Stellen gleichmaessig in [n − ½, n + ½)): ein Rechteckfilter vor
 *              dem Abtasten (Nullstellen bei allen Vielfachen der Rate)
 * - `Huelle`   die Flaechenregel als **konkave Huelle**: y* maximiert H(y) + θ·y mit H(y) = Φ(y) − y²/2, die Loesung ist
 *              also die obere konkave Huelle der Punkte (j, H_j) — je Takt ein Punkt hinten angefuegt, Punkte unter der
 *              Huelle fallen weg (Andrew, im Mittel O(1) je Takt). Eine Kante zwischen Nachbarn (j, j + 1) ist eine
 *              Welle mit Ankunft −Steigung und dem Mittel der beiden Werte, eine Kante ueber eine Luecke ein Stoss zur
 *              Zeit −Steigung mit dem Sprung p_k − p_i. Dazwischen linear, am Takt abgetastet
 * - `HuelleBlep` dasselbe, der Sprung jedes Stosses bandbegrenzt: zu den Takten um die Stosszeit kommt Sprung · r(n − t)
 *              mit r = bandbegrenzte Stufe − Stufe (Kaiser-Sinc, ±16 Takte, 70 dB, Durchlass bis 0,365 · Rate),
 *              linearphasig; der Vorgriff von 16 Takten liegt in der Laufzeit des Zylinders
 * - `HuelleBlamp` dazu jeder Knick des Linienzugs bandbegrenzt (Aenderung der Steigung · r2(n − t), r2 = bandbegrenzte
 *              Rampe − Rampe): die Ausgabe ist dann der bandbegrenzt abgetastete Linienzug — auch eine Front kurz vor
 *              dem Stoss (steiler als ein Takt, aber noch ohne Sprung) faltet nicht mehr
 * - `HuelleBlampSteil` wie `HuelleBlamp`, der Knick aber nur dort bandbegrenzt, wo eines der beiden Stuecke am Knick
 *              kuerzer als ein halber Takt ist (eine zusammengeschobene Front) — der billigere Weg
 *
 * **Verluste im Lauf** (`stufen` > 1): der Zylinder in K gleiche Stuecke, nach jedem Stueck die Ausbreitung nach
 * `Stoss` und der Wandverlust des Stuecks als FIR (aus `verlustFir`); die Reflexion des Kerns enthaelt die Verluste des
 * ganzen Zylinders hin und zurueck — fuer `stufen` > 1 braucht es eine Reflexion ohne den Hinweg (nicht in dieser Datei;
 * siehe `k1_stoss`).
 */
#pragma once

#include "2026-12-14_S275_k1_gemein.hpp"

#include "InstrumentModels/gemeinsam/Skalarprodukt.hpp"

#include <deque>

namespace k1
{

enum class Stoss
{
    Kern,
    Flaeche,
    Mittel,
    Huelle,
    HuelleBlep,
    HuelleBlamp,
    HuelleBlampSteil,
};

/// r(x) = bandbegrenzte Stufe − Stufe, x in Takten (|x| ≤ `halb`), Tafel mit 64 Stellen je Takt.
class BlepTafel
{
public:
    static constexpr int kJe = 512;
    explicit BlepTafel(int halb = 16, double fc = 0.4325, double beta = 6.76) : m_halb(halb)
    {
        const int n = 2 * halb * kJe + 1;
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
            const double x = static_cast<double>(i - halb * kJe) / kJe;
            const double a = 2.0 * std::numbers::pi * fc * x;
            const double sinc = std::abs(a) < 1e-12 ? 1.0 : std::sin(a) / a;
            const double u = x / halb;
            h[static_cast<std::size_t>(i)] = sinc * bessel(beta * std::sqrt(std::max(0.0, 1.0 - u * u))) / bessel(beta);
            summe += h[static_cast<std::size_t>(i)];
        }
        // die bandbegrenzte Stufe an den Stellen der Tafel (Trapez), links und rechts der Stufe getrennt abgelegt
        m_links.resize(static_cast<std::size_t>(n));
        double lauf = 0.0;
        for (int i = 0; i < n; ++i)
        {
            lauf += 0.5 * h[static_cast<std::size_t>(i)] / summe;
            m_links[static_cast<std::size_t>(i)] = lauf;
            lauf += 0.5 * h[static_cast<std::size_t>(i)] / summe;
        }
        // die bandbegrenzte Rampe: das Integral der Stufe
        m_rampe.resize(static_cast<std::size_t>(n));
        double flaeche = 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (i > 0) flaeche += 0.5 * (m_links[static_cast<std::size_t>(i - 1)] + m_links[static_cast<std::size_t>(i)]) / kJe;
            m_rampe[static_cast<std::size_t>(i)] = flaeche;
        }
    }
    /// r2(x) = bandbegrenzte Rampe − max(0, x).
    [[nodiscard]] double rampeBei(double x) const
    {
        const double pos = (x + m_halb) * kJe;
        if (pos <= 0.0 || pos >= static_cast<double>(m_rampe.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        return m_rampe[i] + (m_rampe[i + 1] - m_rampe[i]) * f - std::max(0.0, x);
    }
    [[nodiscard]] int halb() const { return m_halb; }
    [[nodiscard]] double bei(double x) const
    {
        const double pos = (x + m_halb) * kJe;
        if (pos <= 0.0 || pos >= static_cast<double>(m_links.size() - 1)) return 0.0;
        const auto i = static_cast<std::size_t>(pos);
        const double f = pos - static_cast<double>(i);
        const double stufe = m_links[i] + (m_links[i + 1] - m_links[i]) * f;
        return stufe - (x >= 0.0 ? 1.0 : 0.0);
    }

private:
    int m_halb;
    std::vector<double> m_links, m_rampe;
};

inline const BlepTafel& blepTafel()
{
    static const BlepTafel t;
    return t;
}

/// Die nichtlineare Laufstrecke: Werte je Takt hinein, Werte je Takt heraus (Laufzeit `takte` gebrochen).
class Laufstrecke
{
public:
    Laufstrecke(Stoss art, double laengeM, double a, int rate, const Luft& luft, int mittel = 8)
        : m_art(art), m_laenge(laengeM), m_a(a), m_rate(rate), m_luft(luft), m_mittel(mittel)
    {
        m_t0 = m_laenge / m_luft.schall * m_rate;
    }

    /// Den Wert `w` (um den Gleichanteil bereinigt: steuert die Geschwindigkeit) und `p` (der Druck selbst) des Takts n
    /// eintragen.
    void hinein(double w, double p)
    {
        const double n = static_cast<double>(m_n);
        if (istHuelle())
        {
            const double c = std::max(0.5 * m_luft.schall, m_luft.schall + m_a * w);
            const double s = m_t0 - m_laenge / c * m_rate;
            if (m_hatLetzt) m_phiEnde += 0.5 * (m_sLetzt + s);
            m_sLetzt = s;
            m_hatLetzt = true;
            const Knoten neu{m_n, p, m_phiEnde};
            while (m_huelle.size() >= 2 && steigung(m_huelle[m_huelle.size() - 2], m_huelle.back()) <= steigung(m_huelle.back(), neu))
                m_huelle.pop_back();
            m_huelle.push_back(neu);
            ++m_n;
            return;
        }
        if (m_art == Stoss::Kern)
        {
            const double c = m_luft.schall + m_a * w;
            double ankunft = n + m_laenge / std::max(0.5 * m_luft.schall, c) * m_rate;
            if (ankunft < m_letzte) ankunft = m_letzte;
            m_letzte = ankunft;
            m_hin.emplace_back(ankunft, p);
        }
        else
        {
            const double c = std::max(0.5 * m_luft.schall, m_luft.schall + m_a * w);
            const double s = m_t0 - m_laenge / c * m_rate;  // Vorlauf in Takten
            // Φ am Takt n: Trapez
            if (!m_s.empty()) m_phiEnde += 0.5 * (m_s.back() + s);
            m_s.push_back(s);
            m_p.push_back(p);
            m_phi.push_back(m_phiEnde);
            m_smax = std::max(m_smax * 0.9999, std::abs(s));
            while (m_s.size() > kHalte)
            {
                m_s.pop_front();
                m_p.pop_front();
                m_phi.pop_front();
                ++m_erster;
            }
        }
        ++m_n;
    }

    /// Der Wert am Ende zum Takt n (nach `hinein` des Takts n − 1 … wie der Kern: gelesen wird zur Zeit n).
    [[nodiscard]] double heraus(double n)
    {
        if (istHuelle()) return herausHuelle(static_cast<std::int64_t>(n));
        if (m_art == Stoss::Kern)
        {
            while (m_hin.size() >= 2 && m_hin[1].first <= n) m_hin.pop_front();
            if (!m_hin.empty() && m_hin.front().first <= n)
            {
                if (m_hin.size() >= 2)
                {
                    const auto& [t0, w0] = m_hin[0];
                    const auto& [t1, w1] = m_hin[1];
                    return t1 > t0 ? w0 + (w1 - w0) * (n - t0) / (t1 - t0) : w1;
                }
                return m_hin.front().second;
            }
            return 0.0;
        }
        if (m_art == Stoss::Flaeche) return bei(n - m_t0);
        double summe = 0.0;
        for (int k = 0; k < m_mittel; ++k) summe += bei(n - m_t0 - 0.5 + (k + 0.5) / m_mittel);
        return summe / m_mittel;
    }

    [[nodiscard]] std::size_t stoesse() const { return m_stoesse; }
    [[nodiscard]] bool istHuelle() const { return m_art != Stoss::Kern && m_art != Stoss::Flaeche && m_art != Stoss::Mittel; }
    [[nodiscard]] bool mitBlamp() const { return m_art == Stoss::HuelleBlamp || m_art == Stoss::HuelleBlampSteil; }
    [[nodiscard]] std::size_t verworfen() const { return m_verworfen; }

private:
    static constexpr std::size_t kHalte = 4096;
    static constexpr std::size_t kAus = 1024;

    struct Knoten
    {
        std::int64_t j;
        double p, phi;
    };
    [[nodiscard]] static double steigung(const Knoten& a, const Knoten& b)
    {
        return (b.phi - a.phi) / static_cast<double>(b.j - a.j) - 0.5 * static_cast<double>(a.j + b.j);
    }
    /// Sprung der Hoehe `sprung` zur Zeit t bandbegrenzt: die Takte ab n.
    void blep(double t, double sprung, std::int64_t n)
    {
        const BlepTafel& tafel = blepTafel();
        const int halb = tafel.halb();
        const auto von = static_cast<std::int64_t>(std::ceil(t - halb)), bis = static_cast<std::int64_t>(std::floor(t + halb));
        if (von < n) ++m_verworfen;
        for (std::int64_t k = std::max(von, n); k <= bis; ++k) m_aus[static_cast<std::size_t>(k) % kAus] += sprung * tafel.bei(static_cast<double>(k) - t);
    }
    /// Knick (Aenderung der Steigung `knick` je Takt) zur Zeit t bandbegrenzt.
    void blamp(double t, double knick, std::int64_t n)
    {
        const BlepTafel& tafel = blepTafel();
        const int halb = tafel.halb();
        const auto von = static_cast<std::int64_t>(std::ceil(t - halb)), bis = static_cast<std::int64_t>(std::floor(t + halb));
        if (von < n) ++m_verworfen;
        for (std::int64_t k = std::max(von, n); k <= bis; ++k)
            m_aus[static_cast<std::size_t>(k) % kAus] += knick * tafel.rampeBei(static_cast<double>(k) - t);
    }
    /// Den Stuetzpunkt (t, v) der Ausgabe anfuegen: die ganzen Takte bis t linear fuellen.
    void stuetze(double t, double v, std::int64_t n)
    {
        if (m_hatStuetze && mitBlamp())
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
            if (m_art == Stoss::HuelleBlamp || std::min(dauer, m_dauerVor) < 0.5) blamp(m_tS, steig - m_steigVor, n);
            m_steigVor = steig;
            m_dauerVor = dauer;
        }
        if (m_hatStuetze)
        {
            for (; static_cast<double>(m_fuelle) <= t; ++m_fuelle)
            {
                const double k = static_cast<double>(m_fuelle);
                const double wert = t > m_tS ? m_vS + (v - m_vS) * (k - m_tS) / (t - m_tS) : v;
                m_aus[static_cast<std::size_t>(m_fuelle) % kAus] += wert;
            }
        }
        else
            m_fuelle = static_cast<std::int64_t>(std::floor(t)) + 1;
        m_tS = t;
        m_vS = v;
        m_hatStuetze = true;
    }
    [[nodiscard]] double herausHuelle(std::int64_t n)
    {
        const int halb = m_art == Stoss::Huelle ? 0 : blepTafel().halb();
        const double grenze = static_cast<double>(n + halb + (mitBlamp() ? 8 : 2));
        while (m_huelle.size() >= 2)
        {
            const Knoten& a = m_huelle[0];
            const Knoten& b = m_huelle[1];
            const double t = m_t0 - steigung(a, b);
            if (t > grenze) break;
            if (b.j == a.j + 1)
                stuetze(t, 0.5 * (a.p + b.p), n);
            else
            {
                stuetze(t, a.p, n);
                ++m_stoesse;
                if (halb > 0) blep(t, b.p - a.p, n);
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
            // noch nicht gefuellt (die naechste Kante liegt hinter der Grenze): zur naechsten Kante hin linear
            double v = m_vS;
            if (m_huelle.size() >= 2)
            {
                const Knoten& a = m_huelle[0];
                const Knoten& b = m_huelle[1];
                const double t = m_t0 - steigung(a, b);
                const double ziel = b.j == a.j + 1 ? 0.5 * (a.p + b.p) : a.p;
                if (t > m_tS) v = m_vS + (ziel - m_vS) * (static_cast<double>(n) - m_tS) / (t - m_tS);
            }
            wert += v;
            m_fuelle = n + 1;  // der Takt gilt als gefuellt; die naechste Kante fuellt ab n + 1
        }
        return wert;
    }

    std::deque<Knoten> m_huelle;
    std::vector<double> m_aus = std::vector<double>(kAus, 0.0);
    double m_sLetzt = 0.0, m_tS = 0.0, m_vS = 0.0, m_steigVor = 0.0, m_dauerVor = 1.0;
    std::size_t m_verworfen = 0;
    bool m_hatLetzt = false, m_hatStuetze = false;
    std::int64_t m_fuelle = 0;
    std::size_t m_stoesse = 0;

    /// Lax–Oleinik: der Wert zur verzoegerten Zeit θ (in Takten ab dem ersten Takt).
    [[nodiscard]] double bei(double theta) const
    {
        if (m_s.empty()) return 0.0;
        // Ursprung y mit y − s(y) = θ, also y ∈ [θ − smax, θ + smax]
        const double rand = m_smax + 2.0;
        const auto letzter = static_cast<std::int64_t>(m_erster + m_s.size()) - 1;
        std::int64_t j0 = static_cast<std::int64_t>(std::floor(theta - rand));
        std::int64_t j1 = static_cast<std::int64_t>(std::ceil(theta + rand));
        j0 = std::max<std::int64_t>(j0, static_cast<std::int64_t>(m_erster));
        j1 = std::min<std::int64_t>(j1, letzter - 1);
        double bestG = -1e300, bestP = 0.0;
        bool gefunden = false;
        for (std::int64_t j = j0; j <= j1; ++j)
        {
            const auto i = static_cast<std::size_t>(j - static_cast<std::int64_t>(m_erster));
            const double s0 = m_s[i], s1 = m_s[i + 1], m = s1 - s0;
            if (m >= 1.0) continue;  // im Stueck gefaltet: das Extremum ist ein Minimum
            // G'(y) = s(y) + θ − y = 0 auf dem Stueck: x = y − j
            const double x = (s0 + theta - static_cast<double>(j)) / (1.0 - m);
            if (x < 0.0 || x > 1.0) continue;
            const double y = static_cast<double>(j) + x;
            const double phi = m_phi[i] + s0 * x + 0.5 * m * x * x;
            const double g = phi - 0.5 * (theta - y) * (theta - y);
            if (g > bestG)
            {
                bestG = g;
                bestP = m_p[i] + (m_p[i + 1] - m_p[i]) * x;
                gefunden = true;
            }
        }
        if (!gefunden)
        {
            // vor dem ersten Takt oder am Rand: ungestoert
            const double y = theta;
            if (y < static_cast<double>(m_erster)) return 0.0;
            const auto i = static_cast<std::size_t>(std::min<double>(std::floor(y) - static_cast<double>(m_erster), static_cast<double>(m_s.size() - 1)));
            return m_p[i];
        }
        return bestP;
    }

    Stoss m_art;
    double m_laenge, m_a;
    int m_rate;
    Luft m_luft;
    int m_mittel;
    double m_t0 = 0.0;
    std::int64_t m_n = 0;
    // Kern
    std::deque<std::pair<double, double>> m_hin;
    double m_letzte = -1e300;
    // Lax–Oleinik
    std::deque<double> m_s, m_p, m_phi;
    std::size_t m_erster = 0;
    double m_phiEnde = 0.0, m_smax = 0.0;
};

/// Die Schleife: Schnittstelle wie `Wellenschleife` (vorher, durchgriff, nachher).
class Schleife2
{
public:
    Schleife2(const Eingangsglied& glied, const SchleifenFilter& a, const SchleifenFilter* b, double mischung, double zylinderLaengeM,
              double beta, double eckHz, int rate, Stoss art, const Luft& luft = {}, int mittel = 8)
        : m_glied(glied),
          m_luft(luft),
          m_rate(rate),
          m_laenge(zylinderLaengeM),
          m_beta(beta),
          m_strecke(art, zylinderLaengeM, beta / (luft.dichte * luft.schall), rate, luft, mittel),
          m_fluss(std::max(glied.zz.size(), glied.tu.size())),
          m_zurueckAmEingang(std::max(glied.zr.size(), glied.rr.size())),
          m_amEnde(std::max(a.reflexion.size(), a.abstrahlung.size())),
          m_zurueck(kRing, 0.0)
    {
        if (b != nullptr && !b->reflexion.empty())
        {
            const double w = std::clamp(mischung, 0.0, 1.0);
            if (w == 0.0)
                m_satz = a;
            else if (w == 1.0)
                m_satz = *b;
            else
            {
                m_satz.reflexion.resize(a.reflexion.size());
                m_satz.abstrahlung.resize(a.abstrahlung.size());
                mischeLinear(a.reflexion.data(), b->reflexion.data(), w, m_satz.reflexion.data(), a.reflexion.size());
                mischeLinear(a.abstrahlung.data(), b->abstrahlung.data(), w, m_satz.abstrahlung.data(), a.abstrahlung.size());
            }
        }
        else
            m_satz = a;
        m_gleichPol = std::exp(-2.0 * std::numbers::pi * std::max(0.0, eckHz) / m_rate);
        bereite();
    }

    [[nodiscard]] double vorher() const { return m_vorher; }
    [[nodiscard]] double durchgriff() const { return m_glied.zz.empty() ? 0.0 : m_glied.zz.front(); }

    double nachher(double fluss)
    {
        m_fluss.schiebe(fluss);
        const double pPlus = skalarprodukt(m_glied.tu.data(), m_fluss.daten(), m_glied.tu.size()) +
                             skalarprodukt(m_glied.rr.data(), m_zurueckAmEingang.daten(), m_glied.rr.size());
        m_pPlusMax = std::max(m_pPlusMax, std::abs(pPlus - m_gleich));
        m_steilMax = std::max(m_steilMax, (pPlus - m_pPlusVor) * m_rate);
        m_pPlusVor = pPlus;
        m_strecke.hinein(pPlus - m_gleich, pPlus);
        m_gleich = m_gleichPol * m_gleich + (1.0 - m_gleichPol) * pPlus;
        const double rad = m_abgestrahlt;
        m_pos = (m_pos + 1) % kRing;
        m_zeit += 1.0;
        bereite();
        return rad;
    }

    [[nodiscard]] double pPlusMax() const { return m_pPlusMax; }
    [[nodiscard]] std::size_t verworfen() const { return m_strecke.verworfen(); }
    [[nodiscard]] std::size_t stoesse() const { return m_strecke.stoesse(); }
    void nullePPlusMax() { m_pPlusMax = 0.0; m_steilMax = 0.0; }
    /// groesster Anstieg dp⁺/dt am Eingang des Zylinders, Pa/s
    [[nodiscard]] double steilMax() const { return m_steilMax; }

private:
    static constexpr std::size_t kRing = 1 << 17;

    void bereite()
    {
        const double amEnde = m_strecke.heraus(m_zeit);
        m_amEnde.schiebe(amEnde);
        const double* h = m_amEnde.daten();
        const double refl = skalarprodukt(m_satz.reflexion.data(), h, m_satz.reflexion.size());
        m_abgestrahlt = skalarprodukt(m_satz.abstrahlung.data(), h, m_satz.abstrahlung.size());
        m_zurueck[m_pos] = refl;
        const double lesen = static_cast<double>(m_pos) - m_laenge / m_luft.schall * m_rate + kRing;
        const auto i0 = static_cast<std::size_t>(std::floor(lesen));
        const double frac = lesen - std::floor(lesen);
        const double pMinus = (1.0 - frac) * m_zurueck[i0 % kRing] + frac * m_zurueck[(i0 + 1) % kRing];
        m_zurueckAmEingang.schiebe(pMinus);
        const std::size_t lzz = m_glied.zz.size();
        m_vorher = (lzz > 1 ? skalarprodukt(m_glied.zz.data() + 1, m_fluss.daten(), lzz - 1) : 0.0) +
                   skalarprodukt(m_glied.zr.data(), m_zurueckAmEingang.daten(), m_glied.zr.size());
    }

    Eingangsglied m_glied;
    SchleifenFilter m_satz;
    Luft m_luft;
    double m_rate, m_laenge, m_beta;
    Laufstrecke m_strecke;
    double m_gleichPol = 0.0, m_gleich = 0.0, m_zeit = 0.0, m_vorher = 0.0, m_abgestrahlt = 0.0, m_pPlusMax = 0.0, m_steilMax = 0.0, m_pPlusVor = 0.0;
    Verlauf m_fluss, m_zurueckAmEingang, m_amEnde;
    std::vector<double> m_zurueck;
    std::size_t m_pos = 0;
};

/// Die Filter der Schleife bei `rate` mit Laengen wie bei 48 kHz in Sekunden (der Kern nimmt je Rate dieselbe Zahl Takte).
struct Satz
{
    Eingangsglied glied;
    SchleifenFilter zu, ganz;
    double zusatzGanzM = 0.0;
    int rate = 48000;
};

inline Satz satzBei(const BlechSpiel& s, int rate, bool laengeMit = true)
{
    const double f = laengeMit ? rate / 48000.0 : 1.0;
    const Luft luft;
    Satz r;
    r.rate = rate;
    r.glied = eingangsglied(s.bohrung.eingang, s.bohrung.zylinderRadiusM, rate, static_cast<std::size_t>(512 * f), luft);
    double ganz = s.zugMaxM;
    if (ganz <= 0.0)
        for (const double v : s.ventilM) ganz += v;
    r.zusatzGanzM = ganz;
    std::vector<double> laengen{s.bohrung.zylinderLaengeM};
    if (ganz > 0.0) laengen.push_back(s.bohrung.zylinderLaengeM + ganz);
    const std::vector<SchleifenFilter> fl = schleifenFilterFestJe(s.bohrung.rest, s.bohrung.zylinderRadiusM, laengen, rate,
                                                                  static_cast<std::size_t>(2048 * f), static_cast<std::size_t>(512 * f), luft);
    r.zu = fl.front();
    if (fl.size() > 1) r.ganz = fl[1];
    return r;
}

struct Lauf2 : Lauf
{
    double pPlusMax = 0.0, steilMax = 0.0;
    double flussMittel = 0.0;  ///< mittlerer Fluss der Lippe in der letzten Sekunde, m³/s
    std::size_t verworfen = 0, stoesse = 0;
};

/// Der gehaltene Ton an der Schleife `Schleife2` (nur Posaune und Trompete).
inline Lauf2 rechne2(const BlechSpiel& s, const Satz& satz, int note, double lippe, double zusatz, double druckPa, double anfang, double dauerS,
                     Stoss art, const Schalter& o = {}, int mittel = 8)
{
    Lauf2 r;
    const int rate = satz.rate;
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    r.aus.assign(static_cast<std::size_t>(frames), 0.0);
    r.y.assign(static_cast<std::size_t>(frames), 0.0);
    r.kessel.assign(static_cast<std::size_t>(frames), 0.0);
    const double fs = rate, dt = 1.0 / fs;
    const Luft luft;
    Schleife2 schleife(satz.glied, satz.zu, satz.zusatzGanzM > 0.0 ? &satz.ganz : nullptr,
                       satz.zusatzGanzM > 0.0 ? zusatz / satz.zusatzGanzM : 0.0, s.bohrung.zylinderLaengeM + zusatz,
                       betaWirksam(s, zusatz) * o.betaFaktor, s.schmetternEckHz, rate, art, luft, mittel);
    const double fL = zieltonHz(s, note) * lippe;
    const double wL = 2.0 * std::numbers::pi * fL;
    const double h0 = ruhespalt(s, fL) * o.spaltFaktor;
    r.h0 = h0;
    const double guete = o.guete > 0.0 ? o.guete : s.lippeGuete;
    const double mu = s.lippeMasseJeFlaeche * o.masseFaktor;
    double y = anfang * h0, v = 0.0;
    std::mt19937_64 zufall(o.saat);
    std::normal_distribution<double> normal(0.0, 1.0);
    const double tau = 1.0 / (2.0 * std::numbers::pi * std::max(1e-3, o.streuEckHz));
    const double ouA = dt / tau, ouB = std::sqrt(2.0 * dt / tau);
    double xP = o.druckStreu > 0.0 ? normal(zufall) : 0.0, xL = o.lippeStreu > 0.0 ? normal(zufall) : 0.0;
    const double rauschFaktor = o.strahlRauschen * std::sqrt(rate / 48000.0);
    double wLjetzt = wL, h0jetzt = h0;
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        if (o.haltenS > 0.0 && t >= o.haltenS) env *= std::max(0.0, 1.0 - (t - o.haltenS) / std::max(1e-4, s.absetzenS));
        if (o.druckStreu > 0.0) xP += -xP * ouA + ouB * normal(zufall);
        if (o.lippeStreu > 0.0)
        {
            xL += -xL * ouA + ouB * normal(zufall);
            const double f = fL * (1.0 + o.lippeStreu * xL);
            wLjetzt = 2.0 * std::numbers::pi * f;
            h0jetzt = ruhespalt(s, f) * o.spaltFaktor;
        }
        const double druck = druckPa * o.druckFaktor * env * (1.0 + o.druckStreu * xP);
        const double vorherRohr = schleife.vorher();
        const double d = schleife.durchgriff();
        const double h = std::max(0.0, h0jetzt + y);
        double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        if (rauschFaktor > 0.0) kA *= std::max(0.0, 1.0 + rauschFaktor * normal(zufall));
        const double x = druck - vorherRohr;
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        const double pLippe = vorherRohr + d * u;
        v += dt * (dp / mu - wLjetzt / guete * v - wLjetzt * wLjetzt * y);
        y += dt * v;
        if (n == frames - rate) schleife.nullePPlusMax();
        if (n >= frames - rate) r.flussMittel += u / rate;
        r.aus[static_cast<std::size_t>(n)] = schleife.nachher(u);
        r.y[static_cast<std::size_t>(n)] = y;
        r.kessel[static_cast<std::size_t>(n)] = pLippe;
    }
    r.pPlusMax = schleife.pPlusMax();
    r.steilMax = schleife.steilMax();
    r.verworfen = schleife.verworfen();
    r.stoesse = schleife.stoesse();
    return r;
}

}  // namespace k1
