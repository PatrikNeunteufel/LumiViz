/**
 * @file Schleife.cpp
 * @brief Die Saitenschleife des Kerns `pluckedString` Rechenfassung 2 (34k-7d-4 (a)) — siehe Kopf
 */
#include "InstrumentModels/zupf/Schleife.hpp"

#include "InstrumentCore/LeastSquares.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/zupf/ModenSchritt.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <stdexcept>

namespace lumi::kern::zupf
{

namespace
{
using cplx = std::complex<double>;
constexpr double kPi = std::numbers::pi;
constexpr cplx kI{0.0, 1.0};

/// ∫₀ᴸ y₀(x) e^(−i κ x) dx fuer das Dreieck y₀ (Spitze d bei a, null an beiden Enden), geschlossen.
cplx dreieckIntegral(cplx kappa, double a, double L, double d)
{
    const cplx Ea = std::exp(-kI * kappa * a), EL = std::exp(-kI * kappa * L);
    return d * (Ea - 1.0) / (a * kappa * kappa) - d * (EL - Ea) / ((L - a) * kappa * kappa);
}

/// Die Impedanz der Saite am Steg im Takt: fest √(T μ), die der langen Wellen ohne Steife.
double impedanzImTakt(const umlauf::Saitenwerte& sa)
{
    return std::sqrt(sa.zug * sa.masse);
}

/// Die Quelle g(ω) einer Saite (`quelle` des Bezugs, Geschwindigkeit als Kraftstoss); `filter` der Faktor des
/// Quellfilters an diesem ω (Neigung je Stufe und Bandgrenze, kausal: `quellfilterKausal`, VL2 a, VL5 a).
///
/// ZT1 a (S225): die Kraft am Steg ist z (2 v⁺ − u) mit festem z (`impedanzImTakt`), die Quelle v⁺ ∝ f / (2 z(ω)). Mit
/// z(ω) = T k / ω des Bezugs stand in der Kraft z / z(ω) — an steifen Saiten ueber 4 kHz bis +2 dB (Cembalo 36 +0,10 LU
/// am Hoerort). Die Quelle nimmt darum den Anteil der Steife heraus: sie rechnet mit z(ω) · √(T′μ) / (T′ k_vf / ω). Der
/// Verlust bleibt darin — er kuerzt sich mit dem in k (mit festem z allein blieb bei tiefen Frequenzen ein Anteil ∝ 1/ω).
///
/// ZI1 a (S225): die steife Saite ist am Steg gelenkig. Ihre Kraft am starren Steg ist f (1 + x) / (1 + 2 x) = f v_ph / v_g
/// mit x = EI′ k² / T′ — die Quelle traegt diesen Faktor. Die Impedanz am Steg √(T μ) [(1 + x)^1,5 + i x^1,5] / (1 + 2 x)
/// liegt nahe am festen √(T μ) (am Hoerort ≤ 0,006 LU; `proben/2026-11-29_S225_impedanz_steife_saite.txt`).
cplx quelleBei(const umlauf::Saitenwerte& sa, double L, const Zupfangabe& z, cplx w, cplx filter, double R, double a,
               const umlauf::KausalerVerlustAufGerade& verlust, const umlauf::KausalAngepasst& angepasst)
{
    const Welle wl = welleBei(sa, w, verlust, angepasst);
    const cplx z0 = wl.z0 * wl.zLang / wl.zVerlustfrei * (1.0 + 2.0 * wl.steife) / (1.0 + wl.steife);
    const double T = sa.zug, m = sa.masse, xp = z.ort, d = z.auslenkung;
    if (z.endeTempo > 0.0)
    {
        // 34k-8d-3 (ZG8 a): die Schnelle des Saitenendes (Hammer-on, Tapping), v_Ende e^(−i k L). Die Kraft am Steg traegt mit
        // festem z (ZT1 a) und gelenkig steif (ZI1 a) wie die Kraftquellen oben z_r / z_lang mit dem verlustfreien z: der Faktor
        // z_vf (1 + x)² / ((1 + 2 x) z_lang)
        const double tau = z.endeHoehe / z.endeTempo;
        const cplx x = wl.steife;
        const cplx v = -z.endeHoehe * (1.0 - std::exp(-kI * w * tau)) / (kI * w * tau) * filter;
        return v * std::exp(-kI * wl.k * L) * wl.zVerlustfrei * (1.0 + x) * (1.0 + x) / ((1.0 + 2.0 * x) * wl.zLang);
    }
    if (z.teilton >= 2)
    {
        // 34k-8d-2 (ZG5 a): das Flageolett — die n Bilder derselben Kraftstufe, dazu die Kuppe als Tiefpass (mit der
        // Fingerbreite ein Gauss). Ein Bild an x_m = x_p + 2 L m / n (auf 0 … 2 L gefaltet) traegt am starren Sattel,
        // gespiegelt oder nicht, (e^(−i k x_m) − e^(−i k (2 L − x_m))) / n (`flageolettBilder`): die Phasen als Reihe mit dem
        // Schritt e^(−i k 2 L / n), beim Falten mal e^(2 i k L) = Schritt^(−n). Ein Flageolett gibt es nur am Saitensatz, nie
        // mit Lautenzug
        const cplx arg2 = w * w * (z.breite * z.breite + z.kuppe * z.kuppe) / (T / m);
        const cplx fb = -(T * d * L / (xp * (L - xp))) / (kI * w) * std::exp(-arg2) * filter;
        const int n = z.teilton;
        const cplx schritt = std::exp(-kI * wl.k * (2.0 * L / n));
        cplx umlauf = schritt;
        for (int j = 1; j < n; ++j) umlauf *= schritt;
        const cplx hinAnfang = std::exp(-kI * wl.k * xp);
        cplx hin = hinAnfang, her = umlauf / hinAnfang, summeHin{0.0}, summeHer{0.0};  // her = e^(−i k (2 L − x_m))
        const cplx herSchritt = 1.0 / schritt;
        bool gefaltet = false;
        for (int j = 0; j < n; ++j)
        {
            if (!gefaltet && xp + 2.0 * L * j / n >= 2.0 * L)
            {
                hin *= 1.0 / umlauf;  // x_m − 2 L
                her *= umlauf;
                gefaltet = true;
            }
            summeHin += hin;
            summeHer += her;
            hin *= schritt;
            her *= herSchritt;
        }
        return fb / (2.0 * z0) * (summeHin - summeHer) / static_cast<double>(n);
    }
    const cplx arg = w * z.breite / std::sqrt(T / m);
    const cplx breit = std::exp(-(arg * arg)) * filter;
    const cplx f = -(T * d * L / (xp * (L - xp))) / (kI * w) * breit;
    const bool filz = R > 0.0;  // Lautenzug: die Spiegelung am Sattel
    const cplx rho = filz ? sattelBei(wl.k, wl.z0, R, a) : cplx(-1.0);
    cplx g = filz ? f / (2.0 * z0) * (std::exp(-kI * wl.k * xp) + rho * std::exp(-kI * wl.k * (2.0 * L - xp)))
                  : f / (2.0 * z0) * (std::exp(-kI * wl.k * xp) - std::exp(-kI * wl.k * (2.0 * L - xp)));
    if (z.tempo != 0.0)
    {
        const cplx q = -m * (z.tempo / d) * breit;  // Kraftstoss je Laenge und Auslenkung: μ v₀(x) = q y₀(x)
        g += q / (2.0 * z0) *
             (dreieckIntegral(wl.k, xp, L, d) + (filz ? rho : cplx(-1.0)) * std::exp(-2.0 * kI * wl.k * L) * dreieckIntegral(-wl.k, xp, L, d));
    }
    return g;
}

/// Eine Mode im Takt, „genau fuer stueckweise lineare Kraft“ (`moden_diskret` „foh“ des Kandidaten S200).
struct TaktMode
{
    cplx pol, b0, b1;
};

TaktMode taktMode(double hz, double eta)
{
    const double dt = 1.0 / kSchleifenRate;
    const double wn = 2.0 * kPi * hz;
    const double beta = eta * wn;
    const double wd = std::sqrt(std::max(1e-12, wn * wn - 0.25 * beta * beta));
    const cplx lam(-0.5 * beta, wd);
    const cplx c = lam / (kI * wd);  // h(t) = Re c exp(λ t), h(0) = 1
    const cplx pol = std::exp(lam * dt);
    const cplx x = lam * dt;
    TaktMode m;
    m.pol = pol;
    m.b0 = c * (pol - 1.0 - x) / (lam * x);
    m.b1 = c * (pol * (x - 1.0) + 1.0) / (lam * x);
    return m;
}
}  // namespace

std::vector<std::pair<double, double>> flageolettBilder(double ort, double laenge, int teilton)
{
    std::vector<std::pair<double, double>> aus;
    const int n = std::max(1, teilton);
    for (int m = 0; m < n; ++m)
    {
        const double x = std::fmod(ort + 2.0 * laenge * m / n, 2.0 * laenge);
        aus.emplace_back(x <= laenge ? x : 2.0 * laenge - x, (x <= laenge ? 1.0 : -1.0) / n);
    }
    return aus;
}

double leitwertFuerAbklingen(double z0, double umlaeufe, double sekunden)
{
    const double ziel = -std::log(1000.0) / std::max(umlaeufe * sekunden, 1e-12);  // ∫₀¹ ln ρ dx
    const auto integral = [](double a) { return -((1.0 - a) * std::log(1.0 - a) + (1.0 + a) * std::log(1.0 + a)) / a; };
    double lo = 1e-12, hi = 0.999;
    if (integral(hi) > ziel) return hi / z0;  // auch der staerkste Daempfer reicht nicht in der Zeit
    for (int i = 0; i < 200; ++i)
    {
        const double mitte = 0.5 * (lo + hi);
        (integral(mitte) > ziel ? lo : hi) = mitte;
    }
    return 0.5 * (lo + hi) / z0;
}

Daempfer daempferAn(const Steg::Dichte& dichte, double streuung)
{
    Daempfer d;
    d.streuung = streuung;
    if (dichte.dichte <= 0.0) return d;
    std::vector<double> f;
    for (double x = 500.0; x <= 4500.0; x += 250.0) f.push_back(x);
    for (double x = 5250.0; x <= 20000.0; x += 250.0) f.push_back(x);
    const std::size_t n = kDaempferMitten.size();
    Matrix A(f.size(), n);
    std::vector<double> b(f.size());
    for (std::size_t i = 0; i < f.size(); ++i)
    {
        const double ziel = f[i] >= dichte.vonHz ? (dichte.dichte + dichte.anstieg * (f[i] - dichte.vonHz)) * streuung * streuung / 4.0 : 0.0;
        const double gew = f[i] < dichte.vonHz ? 3.0 : 1.0;
        const double w = 2.0 * kPi * f[i];
        for (std::size_t j = 0; j < n; ++j)
        {
            const double wn = 2.0 * kPi * kDaempferMitten[j];
            A(i, j) = (kI * w / (wn * wn - w * w + kI * kDaempferVerlust * wn * w)).real() * gew;
        }
        b[i] = ziel * gew;
    }
    const std::vector<double> phi2 = nnls(A, b);
    for (std::size_t j = 0; j < n; ++j) d.gewichte[j] = phi2[j];
    return d;
}

Welle welleBei(const umlauf::Saitenwerte& s, double laenge, cplx w)
{
    return welleBei(s, w, *umlauf::kausalerVerlustAuf(s, -w.imag()), umlauf::kausalAngepasst(s, laenge));
}

Welle welleBei(const umlauf::Saitenwerte& s, cplx w, const umlauf::KausalerVerlustAufGerade& v, const umlauf::KausalAngepasst& a)
{
    // VL7 a: der Verlust kausal — die verlustfreie Wellenzahl mit angepasstem Zug und Biegesteife, fortgesetzt auf die
    // Gerade ω − i s₀, und Δk + i Im k als eine analytische Funktion dorthin fortgesetzt (`umlauf::kausalerVerlustAuf`;
    // `wellen_kausal` des Bezugs). z₀ mit dem Zug der Saite.
    const double T = s.zug, m = s.masse, EI = s.biegesteife;
    const cplx kvf = umlauf::wellenzahlVerlustfrei(T * a.zugFaktor, m, EI * a.steifeFaktor, w);
    const cplx k = kvf + v.bei(w.real());
    return {k, T * k / w, T * a.zugFaktor * kvf / w, std::sqrt(T * a.zugFaktor * m), EI * a.steifeFaktor * kvf * kvf / (T * a.zugFaktor)};
}

std::shared_ptr<const std::vector<double>> quellfilterKausal(double neigungDb)
{
    // VL2 a, VL5 a: der Betrag 10^(p lb(max(f, 20 Hz) / 1 kHz) / 20) mal der Bandgrenze (1 bis kBandDurchlass, darueber mit
    // einem halben Kosinus bis kBandSperre auf kBandBodenDb, darueber der Boden) auf kNeigungFein Werten der reellen Achse, das reelle Cepstrum
    // gefaltet (kausal), h = IFFT(exp(FFT(gefaltet))) — wie `quellfilter` des Bezugs. Je p einmal gerechnet.
    static std::mutex sperre;
    static std::map<double, std::shared_ptr<const std::vector<double>>> merk;
    {
        const std::lock_guard<std::mutex> l(sperre);
        if (const auto it = merk.find(neigungDb); it != merk.end()) return it->second;
    }
    const std::size_t N = kNeigungFein;
    std::vector<cplx> spektrum(N / 2 + 1);
    for (std::size_t k = 0; k < spektrum.size(); ++k)
    {
        const double f = std::max(static_cast<double>(k) * kSchleifenRate / static_cast<double>(N), 20.0);
        const double fk = static_cast<double>(k) * kSchleifenRate / static_cast<double>(N);
        const double x = std::clamp((fk - kBandDurchlass) / (kBandSperre - kBandDurchlass), 0.0, 1.0);
        const double db = neigungDb * std::log2(f / 1000.0) + kBandBodenDb * 0.5 * (1.0 - std::cos(kPi * x));
        spektrum[k] = db / 20.0 * std::numbers::ln10;  // ln |H|
    }
    std::vector<double> c(N);
    fft().rueckwaerts(spektrum, c);
    for (std::size_t q = 1; q < N / 2; ++q) c[q] *= 2.0;
    for (std::size_t q = N / 2 + 1; q < N; ++q) c[q] = 0.0;
    fft().vorwaerts(c, spektrum);
    for (cplx& x : spektrum) x = std::exp(x);
    std::vector<double> h(N);
    fft().rueckwaerts(spektrum, h);
    h.resize(kQuelleLaenge);
    auto fertig = std::make_shared<const std::vector<double>>(std::move(h));
    const std::lock_guard<std::mutex> l(sperre);
    return merk.emplace(neigungDb, std::move(fertig)).first->second;
}

cplx sattelBei(cplx k, cplx z0, double R, double a)
{
    if (R <= 0.0) return -1.0;
    const cplx zl = R + z0 / (kI * std::tan(k * a));
    return (z0 - zl) / (z0 + zl) * std::exp(2.0 * kI * k * a);
}

Sattelfilter sattelfilterFuer(const umlauf::Saitenwerte& sa, double R, double a)
{
    Sattelfilter f;
    if (R <= 0.0 || a <= 0.0) return f;
    const double z0 = std::sqrt(sa.zug * sa.masse), K = sa.zug / a, c2 = 2.0 * kSchleifenRate;
    const double n = (z0 + R) * c2 + K;
    f.b0 = -((z0 - R) * c2 - K) / n;
    f.b1 = ((z0 - R) * c2 + K) / n;
    f.a1 = (K - (z0 + R) * c2) / n;
    const double delta = 2.0 * a * kSchleifenRate / std::sqrt(sa.zug / sa.masse);
    f.vorziehen = static_cast<std::size_t>(std::floor(delta + 0.3)) + 1;
    const double rest = static_cast<double>(f.vorziehen) - delta;
    f.g = (1.0 - rest) / (1.0 + rest);
    return f;
}

std::vector<double> quelleImTakt(const umlauf::Saitenwerte& saite, double laenge, const Zupfangabe& zupf, std::size_t frames, double vorlauf,
                                 double sattelWiderstand, double sattelAbstand)
{
    // VL3 a: die FFT richtet sich nach der Quelle, nicht nach der Note — immer kQuelleLaenge Werte auf der Geraden
    // ω − i s₀ mit s₀ · Dauer = 8 (wie der Bezug: 4 s · 2 1/s); genutzt wird nur die erste Haelfte. Was vor dem Loslassen
    // liegt, faltet die FFT ans Ende (dort um e^(s₀ n) = e⁸ gehoben), was ueber das Ende reicht, um e⁻⁸ gedaempft auf den
    // Anfang; beides bleibt so ausserhalb der genutzten Haelfte bzw. unter −70 dB. Bis S224 reichte die FFT ueber die Note
    // (hoechstens 2¹⁸) mit s₀ = 2: an Noten ueber 5,4 s sprang die Kraft um 20–90 dB (`proben/2026-11-27_S224_vorlauf.txt`).
    // g selbst ist kurz (zwei Stufen im Abstand 2 (L − x_p) / c, geglaettet), die Neigung (VL2 a, kausal) gibt ihm einen
    // Auslaeufer, der in der halben FFT (2,7 s) abklingt. Das Quellfilter (Neigung und Bandgrenze, VL5 a) gilt immer.
    const std::size_t n = kQuelleLaenge;
    if (vorlauf * kSchleifenRate >= static_cast<double>(n / 2))
        throw std::invalid_argument("plucked string loop: the lead-in must be shorter than half the source window");
    const double s0 = kQuelleS0;
    std::vector<cplx> filter(n / 2 + 1);
    {
        const std::shared_ptr<const std::vector<double>> h = quellfilterKausal(zupf.neigung * zupf.kipp);
        std::vector<double> gedaempft(n);
        for (std::size_t t = 0; t < n; ++t) gedaempft[t] = (*h)[t] * std::exp(-s0 * static_cast<double>(t) / kSchleifenRate);
        fft().vorwaerts(gedaempft, filter);
    }
    // RK2 a (S232): die Merkwerte des Verlusts einmal je Saite (vorher je Frequenz, unter einer Sperre aus einer Map)
    const std::shared_ptr<const umlauf::KausalerVerlustAufGerade> verlust = umlauf::kausalerVerlustAuf(saite, s0);
    const umlauf::KausalAngepasst angepasst = umlauf::kausalAngepasst(saite, laenge);
    std::vector<cplx> spektrum(n / 2 + 1);
    for (std::size_t k = 0; k < spektrum.size(); ++k)
    {
        const cplx w(2.0 * kPi * static_cast<double>(k) * kSchleifenRate / static_cast<double>(n), -s0);
        spektrum[k] = quelleBei(saite, laenge, zupf, w, filter[k], sattelWiderstand, sattelAbstand, *verlust, angepasst) * std::exp(-kI * w * vorlauf);
    }
    std::vector<double> zeit(n);
    fft().rueckwaerts(spektrum, zeit);
    std::vector<double> g(frames, 0.0);
    for (std::size_t t = 0; t < std::min(frames, n / 2); ++t)
        g[t] = zeit[t] * kSchleifenRate * std::exp(s0 * static_cast<double>(t) / kSchleifenRate);
    return g;
}

// ---------------------------------------------------------------- 34k-8c: die Lage ueber die Zeit (ZG3 b)

Lagelauf::Lagelauf(umlauf::Saitentafel tafel, umlauf::Saitenwerte werte, double lageStart, Handweg weg, long long vorlaufFrames,
                   double slideVerlustDb)
    : m_tafel(std::move(tafel)), m_werte(werte), m_start(lageStart), m_weg(std::move(weg)), m_vorlauf(vorlaufFrames)
{
    if (m_tafel.buende <= 0 || m_tafel.verlust.empty()) return;
    // das Raster ueber alle Lagen, die der Weg erreicht, eine Stelle Rand zu jeder Seite — vor den Gleitfenstern: ihre Suche
    // liest den Umlauf aus ihm (UB1 a, S238)
    {
        const double unten = m_start + 12.0 * std::log2(m_weg.tiefstes()) - kLageRaster;
        const double oben = m_start + 12.0 * std::log2(m_weg.hoechstes()) + kLageRaster;
        m_von = std::floor(unten / kLageRaster) * kLageRaster;
        const auto stellen = static_cast<std::size_t>(std::ceil((oben - m_von) / kLageRaster)) + 1;
        for (std::size_t i = 0; i < stellen; ++i)
        {
            const double lage = m_von + kLageRaster * static_cast<double>(i);
            const double gehalten = std::clamp(lage, 0.0, static_cast<double>(m_tafel.buende));
            umlauf::Umlauffilter f;
            f.rate = m_tafel.rate;
            f.kette = m_tafel.ketteAn(gehalten);
            f.verlust = m_tafel.verlustAn(gehalten);
            const std::optional<umlauf::GliedZiel> z = umlauf::gliedZielAmGrundton(f, m_werte, laengeAn(lage));
            if (!z || !umlauf::stimmeGlied(f, z->omega, z->soll)) return;
            m_ziele.push_back(*z);
            m_verzugHoechstens = std::max(m_verzugHoechstens, f.verzugGanz);
        }
    }
    // 34k-8d-4 (ZG8 a, GW1 a): je Slide ein Fenster ueber die Gleitdauer, die Spitze auf den Verlust gesucht
    const long long ue = static_cast<long long>(kUeberabtastung);
    for (const Handweg::Abschnitt& ab : m_weg.abschnitte())
    {
        if (!ab.gleitet || ab.ankunft <= ab.start) continue;
        m_glatt = m_glatt || m_weg.bundlos();
        if (!(slideVerlustDb > 0.0)) continue;
        Gleitfenster g;
        g.von = (ab.start + m_vorlauf) * ue;
        g.bis = (ab.ankunft + m_vorlauf) * ue;
        // GW2 a: wenigstens ein Umlauf vor der Ankunft — kuerzer trifft der Widerstand nur den Teil der Welle, der gerade am
        // Ende vorbeikommt (E2, ein Bund in 5 ms: im Mittel ueber die Phase +0,06 statt −2 dB); S136 misst die 2 dB schon bei 5 ms
        g.von = std::min(g.von, g.bis - static_cast<long long>(std::ceil(umlaufBei(g.bis))));
        // Die Welle im Ring kommt je Umlauf einmal am Ende vorbei: eine Stelle der Phase φ (ein Umlauf vor dem Fenster) zu den
        // Zeiten φ, φ + N(φ), … mit N = f_s / f₁ an der Lage (je kLageSchritt Takte, wie die Schleife ihr Filter nimmt). Der
        // Verlust ist die Energie danach, gemittelt ueber die Phase: 10 lg ⟨Π r(t_k)²⟩ — ist das Fenster kuerzer als ein Umlauf
        // (5 ms an E2), trifft der Widerstand nur einen Teil der Welle (die Summe ueber die Umlaeufe allein laege dort bis
        // 1,8 dB daneben)
        const double n0 = umlaufBei(g.von);
        const auto phasen = static_cast<long long>(std::ceil(n0));
        std::vector<std::vector<std::pair<long long, double>>> durchgaenge(static_cast<std::size_t>(phasen));  // je Phase: Takt, Glocke
        for (long long ph = 0; ph < phasen; ++ph)
        {
            double t = static_cast<double>(g.von - phasen + ph);
            while (t < static_cast<double>(g.bis))
            {
                const auto ti = static_cast<long long>(std::floor(t));
                if (ti >= g.von)
                {
                    const double s = std::sin(kPi * static_cast<double>(ti - g.von) / static_cast<double>(g.bis - g.von));
                    durchgaenge[static_cast<std::size_t>(ph)].push_back({ti, s * s});
                }
                t += umlaufBei(ti);
            }
        }
        const auto verlustDb = [&](double a) {
            double e = 0.0;
            for (const auto& d : durchgaenge)
            {
                double p = 1.0;
                for (const auto& [ti, w] : d)
                {
                    const double r = (1.0 - a * w) / (1.0 + a * w);
                    p *= r * r;
                }
                e += p;
            }
            return 10.0 * std::log10(e / static_cast<double>(durchgaenge.size()));
        };
        const double ziel = -slideVerlustDb;
        if (verlustDb(kGleitSpitzeMax) > ziel)
        {
            g.spitze = kGleitSpitzeMax;
            g.erreicht = false;
        }
        else
        {
            // halbiert: der Verlust faellt streng mit a
            double unten = 0.0, oben = kGleitSpitzeMax;
            for (int schritt = 0; schritt < 60 && oben - unten > 1e-14; ++schritt)
            {
                const double a = 0.5 * (unten + oben);
                if (verlustDb(a) > ziel) unten = a;
                else oben = a;
            }
            g.spitze = 0.5 * (unten + oben);
        }
        m_gleiten.push_back(g);
    }
    m_gilt = true;
}

double Lagelauf::laengeAn(double lage) const { return m_tafel.mensur * std::exp2(-lage / 12.0); }

long long Lagelauf::frameBei(long long takt) const
{
    return std::max<long long>(0, takt / static_cast<long long>(kUeberabtastung) - m_vorlauf);
}

double Lagelauf::griffBei(long long takt) const { return m_start + m_weg.tonBei(frameBei(takt)) - m_weg.kopf(); }

double Lagelauf::gleitDaempfung(long long takt) const
{
    for (const Gleitfenster& g : m_gleiten)
    {
        if (takt < g.von) break;
        if (takt >= g.bis) continue;
        const double s = std::sin(kPi * static_cast<double>(takt - g.von) / static_cast<double>(g.bis - g.von));
        return g.spitze * s * s;
    }
    return 0.0;
}

double Lagelauf::umlaufBei(long long takt) const
{
    const long long block = takt - ((takt % kLageSchritt) + kLageSchritt) % kLageSchritt;
    if (m_ziele.size() < 2) return kSchleifenRate / umlauf::grundtonDerSaite(m_werte, laengeAn(lageBei(block)));
    // UB1 a (S238): der Grundton aus dem Raster, aus dem auch das Glied gestimmt wird, dazwischen linear — N passt so zum
    // Filter, das die Schleife rechnet (der genaue Grundton je Block kostete am glatten Slide der Oud bis 156 % der Echtzeit)
    const double x = (lageBei(block) - m_von) / kLageRaster;
    const auto i = static_cast<std::size_t>(std::clamp(std::floor(x), 0.0, static_cast<double>(m_ziele.size() - 2)));
    const double u = x - static_cast<double>(i);
    const double omega = m_ziele[i].omega + u * (m_ziele[i + 1].omega - m_ziele[i].omega);
    return kSchleifenRate / (omega * m_tafel.rate / (2.0 * kPi));
}

bool Lagelauf::gleitetGlattBei(long long takt) const
{
    if (!m_glatt) return false;
    const long long frame = frameBei(takt);
    for (const Handweg::Abschnitt& ab : m_weg.abschnitte())
        if (ab.gleitet && ab.ankunft > ab.start && frame > ab.start && frame <= ab.ankunft) return true;
    return false;
}

double Lagelauf::gleitMass(long long takt) const
{
    if (!m_glatt) return 0.0;
    const long long frame = frameBei(takt);
    double halbtoene = 0.0;
    for (const Handweg::Abschnitt& ab : m_weg.abschnitte())
    {
        if (!ab.gleitet || ab.ankunft <= ab.start || frame <= ab.start) continue;
        const double w = frame >= ab.ankunft ? 1.0 : Handweg::anteil(ab, frame);
        halbtoene += m_weg.gleite(ab.von, ab.nach, w) - static_cast<double>(ab.von);
    }
    return halbtoene * std::log(2.0) / 12.0;
}

void ruheInDieMitte(std::vector<double>& ring, std::size_t stelle, std::size_t alt, std::size_t neu, std::size_t davor)
{
    const std::size_t r = ring.size();
    if (!(alt < neu && neu + davor < r)) throw std::invalid_argument("plucked string loop: the ring cannot take this longer string");
    const std::size_t haelfte = alt / 2, mehr = neu - alt;
    // GW5 a: die `davor` Takte hinter dem aeltesten ruecken mit (dort liest das Glied seine Eingaenge), aelteste zuerst
    for (std::size_t k = davor; k >= 1; --k) ring[(stelle + 2 * r - neu - k) % r] = ring[(stelle + 2 * r - alt - k) % r];
    for (std::size_t i = 0; i < haelfte; ++i) ring[(stelle + r - neu + i) % r] = ring[(stelle + r - alt + i) % r];
    for (std::size_t i = 0; i < mehr; ++i) ring[(stelle + r - neu + haelfte + i) % r] = 0.0;
}

double Lagelauf::lageBei(long long takt) const { return m_start + m_weg.halbtoeneBei(frameBei(takt)); }

std::optional<umlauf::Umlauffilter> Lagelauf::filterAn(double lage) const
{
    if (!m_gilt) return std::nullopt;
    const double bis = m_von + kLageRaster * static_cast<double>(m_ziele.size() - 1);
    const double l = std::clamp(lage, m_von, bis);
    const double t = (l - m_von) / kLageRaster;
    const std::size_t j = std::min(static_cast<std::size_t>(t), m_ziele.size() - 1);
    const std::size_t k = std::min(j + 1, m_ziele.size() - 1);
    const double u = t - static_cast<double>(j);
    const double gehalten = std::clamp(l, 0.0, static_cast<double>(m_tafel.buende));
    umlauf::Umlauffilter f;
    f.rate = m_tafel.rate;
    f.kette = m_tafel.ketteAn(gehalten);
    f.verlust = m_tafel.verlustAn(gehalten);
    const double omega = m_ziele[j].omega + u * (m_ziele[k].omega - m_ziele[j].omega);
    const double soll = m_ziele[j].soll + u * (m_ziele[k].soll - m_ziele[j].soll);
    if (!umlauf::stimmeGlied(f, omega, soll)) return std::nullopt;
    return f;
}

/// Alles, was von Takt zu Takt bleibt, und was beim Bauen einmal gerechnet wird.
struct Schleife::Zustand
{
    struct DaempferMode
    {
        std::size_t d = 0;
        TaktMode t;
        double e = 0.0;
        cplx z = 0.0;
        double ef = 0.0;
    };
    /// Ein Zupf im Takt der Schleife.
    struct Quelle
    {
        std::vector<double> g;
        long long beginn = 0;  ///< Takt
        double cz = 1.0, sz = 0.0;

        [[nodiscard]] double bei(long long takt) const
        {
            const long long i = takt - beginn;
            return i >= 0 && i < static_cast<long long>(g.size()) ? g[static_cast<std::size_t>(i)] : 0.0;
        }
    };

    /// 34k-8d (ZG7 a): die Punkte im Ring einer Polarisation — je Stueck bis zum letzten Punkt Hin- und Rueckweg gleicher Laenge
    /// (gelesen wird, was vor so vielen Takten geschrieben wurde), je Punkt die Streuung.
    struct Hand
    {
        struct Stueck
        {
            std::vector<double> hin, her;
            std::size_t i = 0;
        };
        std::vector<Stueck> stuecke;
        std::vector<double> reflexion, durchgang;  ///< je Punkt −ρ / (2 + ρ), 2 / (2 + ρ)
        long long vorziehen = 0;                   ///< der Abstand des letzten Punkts, Takte
        double rueck = 0.0;                        ///< was der Ring in diesem Takt zurueckgibt (nach Filter und Daempfer)
        std::vector<double> hinAus, herAus;        ///< die Ausgaenge der Stuecke in diesem Takt
    };

    std::size_t S = 0, P = 0, K = 0, D = 0, N = 0;
    std::vector<SchleifenSaite> saiten;
    std::vector<Hand> hand;  ///< je Polarisation; leer = keine Punkte
    std::vector<Daempfer> daempfer;
    std::vector<double> polR, polI, b0R, b0I, b1R, b1I, zR, zI, ef, e;
    std::vector<std::size_t> zeilenLaenge;  ///< LS3-2 a: je Richtung die Moden, an die sie koppelt (vorne; N = alle)
    std::vector<DaempferMode> breite;
    Matrix M{1, 1};
    std::vector<double> z0, A;
    std::vector<std::size_t> richtung;
    std::vector<std::vector<Quelle>> quellen;  ///< je Saite
    std::vector<umlauf::Umlauflauf> lauf;
    std::vector<Sattelfilter> sattel;
    std::vector<std::vector<double>> ring;
    std::vector<std::size_t> stelle;
    /// 34k-8c: wo gelesen wird — `verzug` Takte hinter `stelle`; bei festem Verzug ist der Ring so lang wie er, dann
    /// `lese` = `stelle` (Bit fuer Bit wie vorher)
    std::vector<std::size_t> lese;
    std::vector<std::size_t> mitLage;  ///< die Saiten mit wechselnder Lage
    std::vector<long long> letzteLage; ///< je Saite die gerundete Lage (`kLageTeile`)
    std::vector<double> letzterGriff;  ///< 34k-8d-3: je Saite die gegriffene Lage beim letzten Schritt
    std::vector<std::map<long long, umlauf::Umlauffilter>> gemerkt;  ///< je Saite die Filter je gerundeter Lage
    /// 34k-8d-4: die Saiten mit Slide (Verlust am Saitenende oder glattes Gleiten), je Polarisation der Faktor des glatten
    /// Gleitens exp(m(t) − m(t − N)) (je `kLageSchritt` Takte neu), je Saite (1 − a) / (1 + a) des Verlusts in diesem Takt
    std::vector<std::size_t> mitSlide;
    std::vector<double> glatt;
    std::vector<double> slideFaktor;
    bool stoss = false;
    double stossSpitze = 0.0, stossBreite = 0.0, vorlauf = 0.0;
    std::vector<double> v, w, uf, kraft;  ///< w = 2 v⁺ − u: die Kraft je Impedanz
    long long takt = 0;

    explicit Zustand(const Schleifenauftrag& a);
    Schleifenkraft weiter(std::size_t frames);
};

Schleife::Zustand::Zustand(const Schleifenauftrag& a)
{
    if (a.saiten.empty() || a.steg == nullptr || a.punkte.empty())
        throw std::invalid_argument("plucked string loop: strings, bridge and bridge points are required");
    for (const Steg::Punkt* p : a.punkte)
        if (p == nullptr || p->form.size() != a.steg->moden.size())
            throw std::invalid_argument("plucked string loop: a bridge point does not carry a value for every mode");
    S = a.saiten.size(), P = 2 * S, K = a.punkte.size(), D = 2 * K, N = a.steg->moden.size();
    for (const SchleifenSaite& s : a.saiten)
    {
        if (s.filter.verzugGanz < 1) throw std::invalid_argument("plucked string loop: the loop filter needs an integer delay of at least 1");
        if (s.sattelWiderstand > 0.0 &&
            sattelfilterFuer(s.werte, s.sattelWiderstand, s.sattelAbstand).vorziehen >= static_cast<std::size_t>(s.filter.verzugGanz))
            throw std::invalid_argument("plucked string loop: the buff stop is too far from the nut for this string");
        if (s.punkt >= K) throw std::invalid_argument("plucked string loop: a string without a bridge point");
        if (s.lage && (!s.lage->gilt() || s.sattelWiderstand > 0.0))
            throw std::invalid_argument("plucked string loop: a moving string needs a valid path and no buff stop");
        if (!s.punkte.empty())
        {
            std::size_t vorher = 0;
            for (const Ringpunkt& r : s.punkte)
            {
                if (r.takte <= vorher || !(r.rho >= 0.0))
                    throw std::invalid_argument("plucked string loop: points on the string must rise from one cycle on and resist with rho >= 0");
                vorher = r.takte;
            }
            if (s.sattelWiderstand > 0.0 || static_cast<std::size_t>(s.filter.verzugGanz) <= 2 * vorher)
                throw std::invalid_argument("plucked string loop: points on the string need no buff stop and a loop longer than twice their distance");
        }
    }
    for (const Zupfung& z : a.zupfe)
        if (z.saite >= S || z.beginn < 0) throw std::invalid_argument("plucked string loop: a pluck without a string or before the start");
    saiten = a.saiten;
    vorlauf = a.vorlauf;
    for (std::size_t k = 0; k < K; ++k) daempfer.push_back(daempferAn(a.steg->dichte, a.punkte[k]->streuung));

    // die Moden der Datei, je Feld hintereinander; die Formwerte je Richtung d (2 · Punkt: senkrecht, + 1: parallel)
    for (std::vector<double>* feld : {&polR, &polI, &b0R, &b0I, &b1R, &b1I, &zR, &zI, &ef}) feld->assign(N, 0.0);
    e.assign(N * D, 0.0);
    for (std::size_t n = 0; n < N; ++n)
    {
        const Steg::Mode& m = a.steg->moden[n];
        const TaktMode t = taktMode(m.hz, m.verlust);
        polR[n] = t.pol.real(), polI[n] = t.pol.imag();
        b0R[n] = t.b0.real(), b0I[n] = t.b0.imag();
        b1R[n] = t.b1.real(), b1I[n] = t.b1.imag();
        const double winkel = m.winkelGrad * kPi / 180.0;
        for (std::size_t k = 0; k < K; ++k)
        {
            e[2 * k * N + n] = a.punkte[k]->form[n] * std::cos(winkel);
            e[(2 * k + 1) * N + n] = a.punkte[k]->form[n] * std::sin(winkel);
        }
    }
    // LS3-2 a, LS3-2-1 a: an Punkten ohne gezupfte Saite die Formwerte ueber der Grenze null (vor dem Durchgriff, der dieselben
    // Formen traegt), die Zeile endet nach dem letzten Wert ungleich null — auf ein Vielfaches von 4 gerundet, sonst N
    zeilenLaenge.assign(D, N);
    if (std::any_of(a.steg->moden.begin(), a.steg->moden.end(), [&](const Steg::Mode& m) { return m.hz > a.mitschwingenBisHz; }))
    {
        std::vector<bool> gezupftAn(K, false);
        if (a.zupfe.empty())
        {
            for (const SchleifenSaite& s : a.saiten)
                if (s.gezupft) gezupftAn[s.punkt] = true;
        }
        else
            for (const Zupfung& z : a.zupfe) gezupftAn[a.saiten[z.saite].punkt] = true;
        const std::size_t N4 = N & ~std::size_t{3};
        for (std::size_t k = 0; k < K; ++k)
        {
            if (gezupftAn[k]) continue;
            std::size_t letzte = 0;  // eins hinter dem letzten Wert ungleich null
            for (std::size_t n = 0; n < N; ++n)
                if (a.steg->moden[n].hz > a.mitschwingenBisHz)
                    e[2 * k * N + n] = e[(2 * k + 1) * N + n] = 0.0;
                else if (e[2 * k * N + n] != 0.0 || e[(2 * k + 1) * N + n] != 0.0)
                    letzte = n + 1;
            const std::size_t gerundet = (letzte + 3) & ~std::size_t{3};
            zeilenLaenge[2 * k] = zeilenLaenge[2 * k + 1] = gerundet <= N4 ? gerundet : N;
        }
    }
    // der Daempfer, an jedem Punkt fuer sich und nur senkrecht
    for (std::size_t k = 0; k < K; ++k)
        for (std::size_t j = 0; j < kDaempferMitten.size(); ++j)
            if (daempfer[k].gewichte[j] > 0.0)
                breite.push_back({2 * k, taktMode(kDaempferMitten[j], kDaempferVerlust), std::sqrt(daempfer[k].gewichte[j])});

    // der Durchgriff ueber alle Punkte (DSP1 a): M = Σ Re B0 e eᵀ je Paar von Richtungen, A = (I + M Z)⁻¹ mit Z je Saite √(T m)
    M = Matrix(D, D);
    for (std::size_t c = 0; c < D; ++c)
        for (std::size_t d = 0; d < D; ++d)
        {
            double s = 0.0;
            for (std::size_t n = 0; n < N; ++n) s += b0R[n] * e[c * N + n] * e[d * N + n];
            M(c, d) = s;
        }
    for (const DaempferMode& m : breite) M(m.d, m.d) += m.t.b0.real() * m.e * m.e;
    z0.assign(P, 0.0);
    richtung.assign(P, 0);
    for (std::size_t i = 0; i < S; ++i)
    {
        z0[2 * i] = z0[2 * i + 1] = impedanzImTakt(a.saiten[i].werte);
        richtung[2 * i] = 2 * a.saiten[i].punkt;
        richtung[2 * i + 1] = 2 * a.saiten[i].punkt + 1;
    }
    Matrix IMZ(P, P);
    for (std::size_t p = 0; p < P; ++p)
        for (std::size_t q = 0; q < P; ++q) IMZ(p, q) = (p == q ? 1.0 : 0.0) + M(richtung[p], richtung[q]) * z0[q];
    A.assign(P * P, 0.0);  // (I + M Z)⁻¹, spaltenweise
    for (std::size_t q = 0; q < P; ++q)
    {
        std::vector<double> eins(P, 0.0);
        eins[q] = 1.0;
        const std::vector<double> x = loese(IMZ, eins);
        std::copy(x.begin(), x.end(), A.begin() + static_cast<std::ptrdiff_t>(q * P));
    }

    // die Quelle je Zupf, der Umlauf je Saite und Polarisation. Die Quelle ist ab der halben FFT null (VL3 a): so viele Werte
    // genuegen fuer jede Laenge
    ring.resize(P);
    hand.resize(P);
    stelle.assign(P, 0);
    lese.assign(P, 0);
    letzteLage.assign(S, std::numeric_limits<long long>::min());  // der erste Schritt setzt das Filter an der Lage
    letzterGriff.assign(S, 0.0);
    for (std::size_t i = 0; i < S; ++i)
        if (a.saiten[i].lage) letzterGriff[i] = a.saiten[i].lage->griffBei(0);
    gemerkt.resize(S);
    quellen.resize(S);
    const auto quelleFuer = [&](std::size_t i, const Zupfangabe& z, long long beginn, double laenge) {
        const SchleifenSaite& sa = saiten[i];
        const double wz = z.winkelGrad * kPi / 180.0;
        quellen[i].push_back({quelleImTakt(sa.werte, laenge > 0.0 ? laenge : sa.laenge, z, kQuelleLaenge / 2, a.vorlauf, sa.sattelWiderstand,
                                           sa.sattelAbstand),
                              beginn * static_cast<long long>(kUeberabtastung), std::cos(wz), std::sin(wz)});
    };
    for (std::size_t i = 0; i < S; ++i)
    {
        const SchleifenSaite& sa = saiten[i];
        if (a.zupfe.empty() && sa.gezupft) quelleFuer(i, a.zupf, 0, 0.0);
        for (const Zupfung& z : a.zupfe)
            if (z.saite == i) quelleFuer(i, z.zupf, z.beginn, z.laenge);
        for (int pol = 0; pol < 2; ++pol)
        {
            lauf.emplace_back(sa.filter, sa.lage != nullptr);  // GW5 a: mit wechselnder Lage in Direktform I am Ring
            sattel.push_back(sattelfilterFuer(sa.werte, sa.sattelWiderstand, sa.sattelAbstand));
            const std::size_t p = 2 * i + static_cast<std::size_t>(pol);
            // 34k-8d (ZG7 a): die Stuecke bis zum letzten Punkt; der Ring dahinter ist um zweimal dessen Abstand kuerzer
            Hand& h = hand[p];
            std::size_t vorne = 0;
            for (const Ringpunkt& r : sa.punkte)
            {
                Hand::Stueck st;
                st.hin.assign(r.takte - vorne, 0.0);
                st.her.assign(r.takte - vorne, 0.0);
                h.stuecke.push_back(std::move(st));
                h.reflexion.push_back(-r.rho / (2.0 + r.rho));
                h.durchgang.push_back(2.0 / (2.0 + r.rho));
                vorne = r.takte;
            }
            h.vorziehen = static_cast<long long>(vorne);
            h.hinAus.assign(h.stuecke.size(), 0.0);
            h.herAus.assign(h.stuecke.size(), 0.0);
            const std::size_t verzug = static_cast<std::size_t>(sa.filter.verzugGanz) - sattel.back().vorziehen - 2 * vorne;
            // 34k-8c: mit wechselnder Lage traegt der Ring den groessten Verzug des Wegs; gelesen wird `verzug` dahinter
            // (GW5 a: dazu die Takte hinter dem Lesezeiger, an denen das Glied liest)
            const std::size_t laenge =
                sa.lage ? std::max(verzug, static_cast<std::size_t>(sa.lage->verzugHoechstens())) + 2 + umlauf::kGliedTakteAmRing : verzug;
            ring[p].assign(laenge, 0.0);
            lese[p] = (laenge - verzug) % laenge;
        }
        if (sa.lage) mitLage.push_back(i);
        if (sa.lage && (!sa.lage->gleitfenster().empty() || sa.lage->gleitetGlatt())) mitSlide.push_back(i);
    }
    glatt.assign(P, 1.0);
    slideFaktor.assign(S, 1.0);

    // der Tastenstoss (GZ10 a): ein Gauss um den Vorlauf, senkrecht am ersten Punkt
    stoss = a.stossImpuls != 0.0 && a.stossBreite > 0.0;
    stossBreite = a.stossBreite;
    stossSpitze = stoss ? a.stossImpuls / (a.stossBreite * std::sqrt(2.0 * kPi)) : 0.0;

    v.assign(P, 0.0);
    w.assign(P, 0.0);
    uf.assign(D, 0.0);
    kraft.assign(D, 0.0);
}

Schleifenkraft Schleife::Zustand::weiter(std::size_t frames)
{
    // SU1 a: die Schleife im eigenen Takt, die Kraft je kUeberabtastung Takte ein Wert (ueber 24 kHz traegt sie nichts)
    const std::size_t takte = frames * kUeberabtastung;
    const long long ue = static_cast<long long>(kUeberabtastung);
    Schleifenkraft aus;
    aus.punkte.resize(K);
    for (std::size_t k = 0; k < K; ++k)
    {
        aus.punkte[k].senkrecht.assign(frames, 0.0);
        aus.punkte[k].parallel.assign(frames, 0.0);
        aus.punkte[k].daempfer = daempfer[k];
    }
    // RK2 a: die Moden ueber `ModenSchritt` (skalar oder AVX, einmal je Aufruf gewaehlt, Bit fuer Bit gleich); die Felder
    // aendern ihre Groesse in `weiter` nicht
    const ModenWeg& moden = modenWeg();
    const ModenFelder felder{zR.data(), zI.data(), ef.data(), polR.data(), polI.data(), b0R.data(), b0I.data(), b1R.data(), b1I.data(), e.data(), N, D, zeilenLaenge.data()};
    // RK1 a: die Grenzen lokal (ein Feld des Zustands liest der Compiler nach jedem Schreiben neu, "uncountable loop"),
    // Zeiger ohne Ueberlappung
    const std::size_t nP = P;
    double* __restrict mw = w.data();
    const double* __restrict mA = A.data();
    for (std::size_t hier = 0; hier < takte; ++hier, ++takt)
    {
        const long long t = takt;
        // 34k-8c (ZG3 b): je `kLageSchritt` Takte das Filter an der Lage der Saiten mit wechselnder Lage, der Lesezeiger dazu
        if (!mitLage.empty() && t % kLageSchritt == 0)
            for (const std::size_t i : mitLage)
            {
                const long long gerundet = std::llround(saiten[i].lage->lageBei(t) * kLageTeile);
                // 34k-8d-3: wird die Saite wirklich laenger (die Hand, nicht der Bend), ruht das neue Stueck — ausser die Hand
                // gleitet glatt (34k-8d-4: dann wird die Welle gedehnt, `gleitetGlattBei`)
                const double griff = saiten[i].lage->griffBei(t);
                const bool laenger = griff < letzterGriff[i] && !saiten[i].lage->gleitetGlattBei(t);
                letzterGriff[i] = griff;
                if (gerundet == letzteLage[i]) continue;
                letzteLage[i] = gerundet;
                auto da = gemerkt[i].find(gerundet);
                if (da == gemerkt[i].end())
                {
                    const std::optional<umlauf::Umlauffilter> neu = saiten[i].lage->filterAn(static_cast<double>(gerundet) / kLageTeile);
                    if (!neu) continue;  // das Glied passt nicht: das vorige bleibt
                    da = gemerkt[i].emplace(gerundet, *neu).first;
                }
                const umlauf::Umlauffilter* f = &da->second;
                for (std::size_t p = 2 * i; p < 2 * i + 2; ++p)
                {
                    lauf[p].setze(*f);
                    const std::size_t r = ring[p].size();
                    // 34k-8d: hinter den Punkten im Ring um zweimal den Abstand des letzten kuerzer (wenigstens 1)
                    const long long ganz = std::max<long long>(1, f->verzugGanz - 2 * hand[p].vorziehen);
                    const std::size_t verzug = std::min(static_cast<std::size_t>(ganz), r - 1 - umlauf::kGliedTakteAmRing);
                    const std::size_t alt = (stelle[p] + r - lese[p]) % r;
                    if (laenger && verzug > alt) ruheInDieMitte(ring[p], stelle[p], alt, verzug, umlauf::kGliedTakteAmRing);
                    lese[p] = (stelle[p] + r - verzug) % r;
                }
            }
        // 34k-8d-4 (ZG8 a, GW1 a): der Verlust je Slide in diesem Takt; beim glatten Gleiten je `kLageSchritt` Takte der Faktor
        // ueber den Umlauf, der gerade zurueckkommt (N = f_s / f₁ an der Lage: Ring, Glied und Kette; mit dem Verzug des Rings
        // allein schloss sich die Summe nicht, an der Oud wirkte der Faktor nur zu 70 %)
        for (const std::size_t i : mitSlide)
        {
            const Lagelauf& l = *saiten[i].lage;
            if (!l.gleitfenster().empty())
            {
                const double ag = l.gleitDaempfung(t);
                slideFaktor[i] = (1.0 - ag) / (1.0 + ag);
            }
            if (l.gleitetGlatt() && t % kLageSchritt == 0)
            {
                const double jetzt = l.gleitMass(t);
                const auto n = static_cast<long long>(std::llround(l.umlaufBei(t)));
                const double faktor = std::exp(jetzt - l.gleitMass(t - n));
                glatt[2 * i] = glatt[2 * i + 1] = faktor;
            }
        }
        for (std::size_t p = 0; p < P; ++p)
        {
            const SchleifenSaite& sa = saiten[p / 2];
            double rueck = lauf[p].amRing() ? lauf[p].schrittAmRing(ring[p], lese[p]) : lauf[p].schritt(ring[p][lese[p]]);
            if (sa.sattelWiderstand > 0.0) rueck = sattel[p].schritt(rueck);
            if (!mitSlide.empty()) rueck *= glatt[p] * slideFaktor[p / 2];
            if (sa.daempferAb >= 0 && t >= sa.daempferAb * ue)
            {
                const double anteil = sa.daempferRampe > 0
                                          ? std::min(1.0, static_cast<double>(t - sa.daempferAb * ue) / static_cast<double>(sa.daempferRampe * ue))
                                          : 1.0;
                const double zg = z0[p] * sa.daempferLeitwert * anteil;
                rueck *= (1.0 - zg) / (1.0 + zg);
            }
            const std::vector<Quelle>& q = quellen[p / 2];
            Hand& h = hand[p];
            if (!h.stuecke.empty())
            {
                // 34k-8d: am Steg kommt an, was das erste Stueck zurueck traegt; Ring und Quelle wirken am letzten Punkt
                h.rueck = rueck;
                const Hand::Stueck& st = h.stuecke.front();
                v[p] = st.her[st.i];
            }
            else if (q.empty())
                v[p] = -rueck;
            else
            {
                double summe = q.front().bei(t) * (p % 2 == 0 ? q.front().cz : q.front().sz);
                for (std::size_t i = 1; i < q.size(); ++i) summe += q[i].bei(t) * (p % 2 == 0 ? q[i].cz : q[i].sz);
                v[p] = summe - rueck;
            }
        }
        // die Moden einen Takt weiter (`ef` ist ihre Kraft aus dem letzten Takt), die Bewegung je Richtung — in vier festen
        // Bahnen summiert: das Ergebnis haengt nicht davon ab, wie vektorisiert wird (RK1 a, RK2 a: `ModenSchritt`)
        moden.vor(felder, uf.data());
        for (DaempferMode& m : breite)
        {
            m.z = m.z * m.t.pol + m.t.b1 * m.ef;
            uf[m.d] += m.e * m.z.real();
        }
        double fStoss = 0.0;
        if (stoss)
        {
            const double x = (static_cast<double>(t) / kSchleifenRate - vorlauf) / stossBreite;
            fStoss = stossSpitze * std::exp(-0.5 * x * x);
            for (std::size_t d = 0; d < D; ++d) uf[d] += M(d, 0) * fStoss;  // sein Durchgriff
        }
        // F = Z A (2 v⁺ − u_frei)
        for (std::size_t p = 0; p < nP; ++p) mw[p] = 0.0;
        for (std::size_t q = 0; q < nP; ++q)
        {
            const double x = 2.0 * v[q] - uf[richtung[q]];
            const double* __restrict spalte = mA + q * nP;
            for (std::size_t p = 0; p < nP; ++p) mw[p] += spalte[p] * x;
        }
        std::fill(kraft.begin(), kraft.end(), 0.0);
        for (std::size_t p = 0; p < nP; ++p) kraft[richtung[p]] += z0[p] * mw[p];
        if (stoss) kraft[0] += fStoss;  // der Boden traegt Saite und Stoss
        moden.zurueck(felder, kraft.data());
        for (DaempferMode& m : breite)
        {
            m.ef = m.e * kraft[m.d];
            m.z += m.t.b0 * m.ef;
        }
        for (std::size_t p = 0; p < P; ++p)
        {
            Hand& h = hand[p];
            if (h.stuecke.empty())
                ring[p][stelle[p]] = v[p] - mw[p];  // u − v⁺
            else
            {
                // 34k-8d (ZG7 a): erst alle Ausgaenge lesen, dann je Punkt streuen und schreiben
                const std::size_t J = h.stuecke.size();
                for (std::size_t j = 0; j < J; ++j)
                {
                    h.hinAus[j] = h.stuecke[j].hin[h.stuecke[j].i];
                    h.herAus[j] = h.stuecke[j].her[h.stuecke[j].i];
                }
                // was hinter dem letzten Punkt auf ihn zulaeuft: der Ring und die Quelle, um den Abstand frueher
                const std::vector<Quelle>& q = quellen[p / 2];
                double hinten = -h.rueck;
                for (const Quelle& z : q) hinten += z.bei(t + h.vorziehen) * (p % 2 == 0 ? z.cz : z.sz);
                double hinein = v[p] - mw[p];  // u − v⁺ in das erste Stueck
                for (std::size_t j = 0; j < J; ++j)
                {
                    const double a = h.hinAus[j];
                    const double b = j + 1 < J ? h.herAus[j + 1] : hinten;
                    Hand::Stueck& st = h.stuecke[j];
                    st.hin[st.i] = hinein;
                    st.her[st.i] = h.durchgang[j] * b + h.reflexion[j] * a;
                    hinein = h.durchgang[j] * a + h.reflexion[j] * b;
                    if (++st.i == st.hin.size()) st.i = 0;
                }
                ring[p][stelle[p]] = hinein;
            }
            if (++stelle[p] == ring[p].size()) stelle[p] = 0;
            if (++lese[p] == ring[p].size()) lese[p] = 0;
        }
        if (hier % kUeberabtastung == 0)
            for (std::size_t k = 0; k < K; ++k)
            {
                aus.punkte[k].senkrecht[hier / kUeberabtastung] = kraft[2 * k];
                aus.punkte[k].parallel[hier / kUeberabtastung] = kraft[2 * k + 1];
            }
    }
    return aus;
}

Schleife::Schleife(const Schleifenauftrag& auftrag) : m_z(std::make_unique<Zustand>(auftrag)) {}
Schleife::~Schleife() = default;
Schleife::Schleife(Schleife&&) noexcept = default;
Schleife& Schleife::operator=(Schleife&&) noexcept = default;

Schleifenkraft Schleife::weiter(std::size_t frames)
{
    return m_z->weiter(frames);
}

Schleifenkraft rechneSchleife(const Schleifenauftrag& a)
{
    return Schleife(a).weiter(a.frames);
}

}  // namespace lumi::kern::zupf
