/**
 * @file HammerTon.cpp
 * @brief InstrumentModels, Kern `hammerString`: ein Ton der Hammer-Saite (Stufe 31b; Herleitung des Chors in
 *        docs/audio/Spielweisen_Konzept.md §4.1 nach HT3 a)
 *
 * Bis S175 `src/loop/HammerTon.cpp` der App; seit 34d hier, mit den beiden Erweiterungen des IC-Ports
 * (`klassen/01_hammer_saite/HammerTon.cpp`, `bb7e6d6`): `tempoFaktor` (Soft) und der Moderator in Reihe (Practice).
 * Mit den Vorgaben (1, 0) rechnet der Ton Bit fuer Bit wie vorher (Uebernahme-Journal J12).
 */
#include "InstrumentModels/hammer/HammerTone.hpp"

#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace lumi::core_models::hammer
{

namespace
{

using Complex = std::complex<double>;

/// −60 dB: e^(−σ·T60) = 1/1000.
constexpr double kLn1000 = 6.907755278982137;
/// So lange laeuft der Kontakt hoechstens (ein Bass-Hammer liegt rund 4 ms an).
constexpr double kContactMaxS = 0.03;
/// So lange muss der Hammer frei sein, bis der Kontakt als vorbei gilt.
constexpr double kFreeS = 0.001;
/// Am Ende blendet der Ton so lange aus.
constexpr double kFadeOutS = 0.005;
/// Die Laengsmoden klingen zehnmal schneller ab als die Quermoden: „the decay time of the
/// longitudinal modes are an order of a magnitude lower than that of the transverse modes“
/// (Bank, Dissertation 2006, S. 80).
constexpr double kLongitudinalSpeedRatio = 10.0;
/// Die Laengskraft wird gerechnet, bis ihr Spannungsanteil 100 dB unter seiner Spitze liegt
/// (sie ist quadratisch in der Auslenkung und klingt doppelt so schnell ab) — hoechstens so lange.
constexpr double kLongitudinalMaxS = 10.0;
/// Der Hochpass auf der Laengskraft: die Spannung traegt einen Gleichanteil, den sonst erst der
/// Resonanzboden (31c) wegnaehme (von Claude gesetzt).
constexpr double kLongitudinalHighPassHz = 20.0;

/// Die Werte der Kurven an einer Taste, in SI.
struct Values
{
    double f0 = 0.0;           ///< Grundfrequenz der Saite ohne Steife (der erste Teilton liegt bei f0·√(1+B))
    double b = 0.0;
    double sigmaEarly1 = 0.0;  ///< erste Stufe am ersten Teilton, 1/s
    double lateToEarly = 1.0; ///< σ_spät/σ_früh, ueber die Teiltoene fest
    double highDamping = 0.0;         ///< σ_k = σ_1·(1 + hoch·((f_k/f_1)² − 1))
    int course = 1;
    double cent = 0.0;
    double hammerKg = 0.01;
    double q0 = 1.0;           ///< N/mm^p, die statische Steife
    double p = 2.5;
    double eps = 0.0;          ///< Hysterese ε (HU3-1 c): F0 = q0/(1 − ε)
    double tauS = 0.0;         ///< Relaxation τ, s
    double position = 0.12;
    double sigmaDamper = 0.0;
    double length = 1.0;       ///< m
    double mu = 0.005;         ///< kg/m
    double t0 = 700.0;         ///< N
    double es = 0.0;           ///< N — aus f_l0 = (1/2L)·√(ES/µ)
    double longitudinalF0 = 0.0;     ///< Hz, die Grundfrequenz der Laengsschwingung
    double angle = 0.0;       ///< rad, der Winkel der Saite am Steg (HT4 a)
    double gamma = 0.0;        ///< rad, die erste Eigenrichtung gegen die Senkrechte (P2 a)
    double deltaCent = 0.0;    ///< so viel hoeher liegt die zweite Eigenrichtung
    double ratioH = 0.0; ///< so viel nimmt der Steg waagrecht im Verhaeltnis zu senkrecht (P3-1 a)
    double impulse = 0.0;        ///< u, der ungleiche Stoss je Saite an dieser Stufe (US2 a)
};

Values valuesAt(const HammerString& s, const HammerStrike& a)
{
    const int t = std::clamp(a.key, kKeyMin, kKeyMax);
    const auto log = [t](const Curve& k) { return valueAtNote(k, t, Scale::Logarithmic); };
    const auto lin = [t](const Curve& k) { return valueAtNote(k, t, Scale::Linear); };
    Values w;
    w.b = log(s.inharmonicity);
    w.f0 = a.hz / std::sqrt(1.0 + w.b);  // der erste Teilton liegt auf der Tonhoehe
    const double early = log(s.decayS);
    const double late = std::max(early, log(s.decayLateS));
    w.sigmaEarly1 = kLn1000 / early;
    w.lateToEarly = early / late;
    w.highDamping = (1.0 / log(s.decayHigh) - 1.0) / 99.0;
    w.course = courseAt(s, t);
    w.cent = lin(s.detuneCent);
    w.hammerKg = lin(s.hammerMassG) * 1e-3;
    w.q0 = log(s.hammerStiffness);
    w.p = lin(s.hammerExponent);
    w.eps = std::clamp(lin(s.hammerHysteresis), 0.0, 0.999);
    w.tauS = log(s.hammerRelaxationUs) * 1e-6;
    w.position = lin(s.strikePosition);
    w.sigmaDamper = kLn1000 / log(s.damperS);
    w.length = log(s.stringLengthM);
    w.mu = log(s.stringMassGm) * 1e-3;
    w.t0 = 4.0 * w.length * w.length * w.f0 * w.f0 * w.mu;  // f0 = (1/2L)·√(T0/µ)
    w.longitudinalF0 = lin(s.longitudinalRatio) * w.f0;
    w.es = w.mu * std::pow(2.0 * w.length * w.longitudinalF0, 2.0);
    w.angle = lin(s.bridgeAngleDegrees) * std::numbers::pi / 180.0;
    w.gamma = lin(s.polarizationAngleDegrees) * std::numbers::pi / 180.0;
    w.deltaCent = lin(s.polarizationCent);
    w.ratioH = std::clamp(lin(s.horizontalRatio), 0.0, 1.0);
    // der Stoss: leise und laut an ihren Stufen, dazwischen linear, an den Grenzen festgehalten (US2 a)
    const double interpolated = std::clamp(static_cast<double>(a.velocityLevel - kImpulseLevelSoft) / (kImpulseLevelLoud - kImpulseLevelSoft), 0.0, 1.0);
    const double soft = std::clamp(lin(s.impulseSoft), 0.0, 1.0);
    w.impulse = soft + interpolated * (std::clamp(lin(s.impulseLoud), 0.0, 1.0) - soft);
    return w;
}

/// Die Verstimmung der Saiten im Chor in Cent: bei zwei ±c/2, bei drei −c/2, 0, +c/2.
std::vector<double> courseCent(int n, double c)
{
    if (n <= 1) return {0.0};
    if (n == 2) return {-c / 2.0, c / 2.0};
    return {-c / 2.0, 0.0, c / 2.0};
}

/// Eine Mode beim Rechnen: ihr Zustand ist komplex, die Auslenkung sein Imaginaerteil.
struct Mode
{
    Complex state;
    Complex input;   ///< (b0/ω)·g·sin(kπx_H): so viel bringt eine Kraft von 1 N·s
    Complex pol;       ///< e^(λΔt)
    Complex poleFine;   ///< e^(λΔt/U), waehrend des Kontakts
    Complex poleDamper;
    Complex lambda;    ///< der Eigenwert, fuer die Zwischenstellungen des Daempfers (S306)
    double pickupPoint = 0.0;  ///< sin(kπx_H)/N: die Auslenkung am Hammer
    Complex pickupUna;    ///< *Una corda* (UF11 a): sin(kπx_H) · `getroffeneAuslenkung`
    double bridge = 0.0;     ///< kπT0/L: die Kraft am Steg
    int partial = 1;
    double hz = 0.0;       ///< die Frequenz des Teiltons
    /// Je Stelle 2j + a (Saite j, Eigenrichtung a) die Auslenkung je Einheit des Zustands — nur die von null
    /// verschiedenen (`EbenenMode::form`; fuer die Laengsschwingung, P5 a).
    std::vector<std::pair<int, Complex>> form;
};

/// Eine Laengsmode (Bank 2010, Gl. 20, 27, 28): nur ihre dynamische Antwort zaehlt — die volle
/// minus die statische, ein Hochpass zweiter Ordnung.
struct LongitudinalMode
{
    Complex state;
    Complex pol;
    double input = 0.0;   ///< 2/(Lµω): die volle Antwort je N·s
    double staticPart = 0.0;  ///< 2/(Lµω²): die Antwort unter der Resonanz
    double bridge = 0.0;      ///< N·ES·kπ/L: die Kraft am Steg aus allen Saiten
    bool even = false;    ///< gerade Moden nehmen die Kraft von Mode 4, ungerade die von Mode 3
    double previous = 0.0;    ///< die Kraft des vorigen Schritts (die volle Antwort kommt einen Takt spaeter)
};

/// Die Laengskraft am Steg (Bank 2010, Abschnitt V): die gleichmaessige Spannung (Gl. 26) und
/// die dynamische Antwort der Laengsmoden (Gl. 27, 28), angeregt von Paaren der Quermoden
/// (Gl. 22b) — eine Kraft fuer die ungeraden (wie Mode 3), eine fuer die geraden (wie Mode 4).
/// Je Saite aus ihren beiden Ebenen (Bank 2006, Gl. 2.9–2.10: (∂y/∂x)² + (∂z/∂x)²; P5 a), die
/// Auslenkungen aus den Eigenvektoren der Moden; die Laengsmoden aller Saiten sind gleich, ihre
/// Antwort am Steg ist die auf die Summe der Kraefte.
class Longitudinal
{
public:
    Longitudinal(const Values& w, const std::vector<Mode>& modes, double fs)
    {
        if (w.es <= 0.0 || w.longitudinalF0 <= 0.0) return;
        const double pi = std::numbers::pi;
        const double l2 = w.length * w.length;
        m_slots = 2 * w.course;
        m_tension = w.es * pi * pi / (4.0 * l2);                   // Gl. 26, je Saite
        m_excitation = -2.0 * w.es * std::pow(pi, 3.0) / (8.0 * l2);  // Gl. 22b
        // Quermoden in die Produkte nur bis fs/4 (Bank 2010, S. 8: kein Aliasing)
        for (const Mode& m : modes)
            if (m.hz < 0.25 * fs) m_partials = std::max(m_partials, m.partial);
        m_x.assign((static_cast<std::size_t>(m_partials) + 5) * static_cast<std::size_t>(m_slots), 0.0);
        // nur die Stellen, die eine Mode traegt (mit γ = 0 die senkrechten)
        std::vector<bool> carried(static_cast<std::size_t>(m_slots), false);
        for (const Mode& m : modes)
            for (const auto& [position, f] : m.form) carried[static_cast<std::size_t>(position)] = true;
        for (int i = 0; i < m_slots; ++i)
            if (carried[static_cast<std::size_t>(i)]) m_carried.push_back(static_cast<std::size_t>(i));
        // die Beitraege der Moden zu den Auslenkungen flach, in der Reihenfolge der Moden (S156: die Formen
        // liegen sonst je Mode verstreut im Speicher; gerechnet wird gleich)
        const auto positions = static_cast<std::size_t>(m_slots);
        for (std::size_t j = 0; j < modes.size(); ++j)
        {
            const Mode& m = modes[j];
            if (m.partial > m_partials) continue;
            const std::size_t ab = static_cast<std::size_t>(m.partial) * positions;
            for (const auto& [position, f] : m.form) m_contributions.push_back({j, ab + static_cast<std::size_t>(position), f.real(), f.imag()});
        }
        const double sigma = w.sigmaEarly1 * kLongitudinalSpeedRatio;
        for (int k = 1;; ++k)
        {
            const double fk = k * w.longitudinalF0;
            if (fk >= kHammerPartialLimit * fs) break;
            const double omega = 2.0 * pi * fk;
            LongitudinalMode lm;
            lm.pol = std::exp(Complex(-sigma, omega) / fs);
            lm.input = 2.0 / (w.length * w.mu * omega);
            lm.staticPart = 2.0 / (w.length * w.mu * omega * omega);
            lm.bridge = w.es * k * pi / w.length;  // je Saite; angeregt von der Summe ueber die Saiten
            lm.even = k % 2 == 0;
            m_modes.push_back(lm);
        }
        m_weight = std::sin(w.angle);  // am Steg wirkt sie mit sin α (HT4 a)
        m_an = m_partials > 0 && m_weight > 0.0;
        const double rc = 1.0 / (2.0 * pi * kLongitudinalHighPassHz);
        m_highPass = rc / (rc + 1.0 / fs);
    }

    [[nodiscard]] bool an() const { return m_an; }

    /// Einen Schritt: die Laengskraft am Steg aus den Zustaenden der Quermoden.
    double step(const std::vector<Mode>& modes, double dt)
    {
        std::fill(m_x.begin(), m_x.end(), 0.0);
        const auto positions = static_cast<std::size_t>(m_slots);
        for (const Contribution& b : m_contributions)
        {
            // Im(f·z), ausgeschrieben
            const Complex& z = modes[b.mode].state;
            m_x[b.position] += b.re * z.imag() + b.im * z.real();
        }
        // je Saite und Ebene; die Summen sind gegen die Drehung γ unveraendert (beide Teiltoene einer Taste)
        double squares = 0.0;
        double odd = 0.0;
        double even = 0.0;
        for (int n = 1; n <= m_partials; ++n)
            for (const std::size_t i : m_carried)
            {
                const double xn = m_x[static_cast<std::size_t>(n) * positions + i];
                squares += static_cast<double>(n) * n * xn * xn;
                if (n + 3 <= m_partials) odd += n * (n + 3.0) * xn * m_x[static_cast<std::size_t>(n + 3) * positions + i];
                if (n + 4 <= m_partials) even += n * (n + 4.0) * xn * m_x[static_cast<std::size_t>(n + 4) * positions + i];
            }
        const double tension = m_tension * squares;
        const double forceOdd = m_excitation * 3.0 * odd;
        const double forceEven = m_excitation * 4.0 * even;
        double dynamicPart = 0.0;
        for (LongitudinalMode& lm : m_modes)
        {
            const double force = lm.even ? forceEven : forceOdd;
            dynamicPart += lm.bridge * (lm.state.imag() - lm.staticPart * lm.previous);
            lm.state = lm.pol * (lm.state + Complex(0.0, lm.input * force * dt));
            lm.previous = force;
        }
        m_peak = std::max(m_peak, tension);
        m_last = tension;
        // der Gleichanteil der Spannung strahlt nicht ab: ein Hochpass erster Ordnung
        const double input = tension + dynamicPart;
        m_out = m_highPass * (m_out + input - m_previousInput);
        m_previousInput = input;
        return m_out * m_weight;
    }

    /// Liegt die Spannung so weit unter ihrer Spitze, dass die Laengskraft nicht mehr zaehlt?
    [[nodiscard]] bool hasDecayed() const { return m_peak > 0.0 && m_last < 1e-5 * m_peak; }

private:
    /// Ein Beitrag einer Mode zu einer Auslenkung: f an der Stelle `stelle` von `m_x`.
    struct Contribution
    {
        std::size_t mode = 0;
        std::size_t position = 0;
        double re = 0.0;
        double im = 0.0;
    };

    bool m_an = false;
    std::vector<Contribution> m_contributions;
    int m_slots = 2;  ///< 2N: Saite j, Eigenrichtung a an 2j + a
    int m_partials = 0;
    double m_tension = 0.0;
    double m_excitation = 0.0;
    std::vector<double> m_x;  ///< je Teilton n und Stelle die Auslenkung, an n·2N + Stelle
    std::vector<std::size_t> m_carried;  ///< die Stellen, die eine Mode traegt
    std::vector<LongitudinalMode> m_modes;
    double m_peak = 0.0;
    double m_last = 0.0;
    double m_highPass = 0.0;
    double m_out = 0.0;
    double m_previousInput = 0.0;
    double m_weight = 0.0;
};

}  // namespace

std::vector<CourseMode> courseModes(const std::vector<double>& omega, double sigmaString, double sigmaBridge)
{
    const auto n = static_cast<int>(omega.size());
    if (n == 0) return {};
    double center = 0.0;
    for (const double o : omega) center += o;
    center /= n;
    const auto [smallest, large] = std::minmax_element(omega.begin(), omega.end());
    if (n == 1 || *large - *smallest <= 1e-12 * std::max(1.0, center))
    {
        // ohne Verstimmung bleibt die Gleichlage allein: die Gegenlagen bekommen nichts
        return {CourseMode{Complex(-sigmaString - n * sigmaBridge, center), Complex(1.0, 0.0)}};
    }
    // A = D − σ_b·J: die Eigenwerte sind die Nullstellen von R(z) = Q(z) + σ_b·Q'(z),
    // Q(z) = Π (z − d_j), d_j = i(ω_j − ω̄) − σ_s (eine Stoerung vom Rang eins)
    std::vector<Complex> d(n);
    for (int j = 0; j < n; ++j) d[j] = Complex(-sigmaString, omega[j] - center);
    const auto r = [&](Complex z) {
        Complex q(1.0, 0.0);
        Complex dq(0.0, 0.0);
        for (const Complex& dj : d)
        {
            dq = dq * (z - dj) + q;
            q *= z - dj;
        }
        return q + sigmaBridge * dq;
    };
    // Durand–Kerner, begonnen an den Diagonalwerten (leicht versetzt, damit sie verschieden sind)
    std::vector<Complex> z(n);
    for (int j = 0; j < n; ++j) z[j] = d[j] - sigmaBridge + Complex(0.0, 1e-3 * (j + 1) * (*large - *smallest));
    for (int round = 0; round < 200; ++round)
    {
        double step = 0.0;
        for (int j = 0; j < n; ++j)
        {
            Complex denominator(1.0, 0.0);
            for (int l = 0; l < n; ++l)
                if (l != j) denominator *= z[j] - z[l];
            const Complex delta = r(z[j]) / denominator;
            z[j] -= delta;
            step = std::max(step, std::abs(delta));
        }
        if (step < 1e-13 * std::max(1.0, sigmaBridge + (*large - *smallest))) break;
    }
    std::vector<CourseMode> modes;
    modes.reserve(n);
    for (const Complex& value : z)
    {
        // Eigenvektor v = (D − λ)⁻¹·1; A ist komplex symmetrisch, der linke ist vᵀ:
        // g = (1ᵀv)² / (N·vᵀv)
        Complex sum(0.0, 0.0);
        Complex squares(0.0, 0.0);
        for (const Complex& dj : d)
        {
            const Complex v = 1.0 / (dj - value);
            sum += v;
            squares += v * v;
        }
        modes.push_back(CourseMode{value + Complex(0.0, center), sum * sum / (static_cast<double>(n) * squares)});
    }
    return modes;
}

std::vector<double> impulsePerString(int course, double u)
{
    if (u <= 0.0 || course <= 1) return {};
    if (course == 2) return {1.0 + u, 1.0 - u};
    return {1.0 + u, 1.0, 1.0 - u};
}

std::vector<double> impulseUnaCorda(int course, double u)
{
    if (course <= 1) return {};
    std::vector<double> impulse = impulsePerString(course, u);
    if (impulse.empty()) impulse.assign(static_cast<std::size_t>(course), 1.0);
    impulse.front() = 0.0;
    if (course == 2) impulse.back() = 1.0;  // die eine getroffene bekommt alles (auch bei u = 1)
    return impulse;
}

std::complex<double> struckDisplacement(const PlaneMode& mode, int course, double gamma)
{
    Complex sum(0.0, 0.0);
    for (int j = 1; j < course; ++j)  // die erste Saite bleibt frei
    {
        const auto i = static_cast<std::size_t>(2 * j);
        if (i + 1 >= mode.form.size()) break;
        sum += std::cos(gamma) * mode.form[i] - std::sin(gamma) * mode.form[i + 1];
    }
    return course > 1 ? sum / static_cast<double>(course - 1) : sum;
}

std::vector<PlaneMode> planeModes(const std::vector<double>& omega, double deltaCent, double gamma, double sigmaString,
                                    double sigmaV, double sigmaH, const std::vector<double>& excitation)
{
    const auto n = static_cast<int>(omega.size());
    if (n == 0) return {};
    // der Stoss je Saite, auf das Mittel 1 bezogen
    std::vector<double> impulse(static_cast<std::size_t>(n), 1.0);
    if (excitation.size() == static_cast<std::size_t>(n))
    {
        double sum = 0.0;
        for (const double g : excitation) sum += g;
        if (sum > 0.0)
            for (int j = 0; j < n; ++j) impulse[static_cast<std::size_t>(j)] = excitation[static_cast<std::size_t>(j)] * n / sum;
    }
    double center = 0.0;
    for (const double o : omega) center += o;
    center /= n;
    const double higher = std::exp2(deltaCent / 1200.0);
    // Stelle 2j + a: Saite j, Eigenrichtung a; um die Mitte verschoben (wie `chorModen`)
    SmallMatrix a(2 * n);
    std::vector<double> vertical(static_cast<std::size_t>(2 * n));
    std::vector<double> horizontal(static_cast<std::size_t>(2 * n));
    for (int j = 0; j < n; ++j)
    {
        const double o = omega[static_cast<std::size_t>(j)];
        a(2 * j, 2 * j) = Complex(-sigmaString, o - center);
        a(2 * j + 1, 2 * j + 1) = Complex(-sigmaString, o * higher - center);
        vertical[static_cast<std::size_t>(2 * j)] = std::cos(gamma);
        vertical[static_cast<std::size_t>(2 * j + 1)] = -std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j)] = std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j + 1)] = std::cos(gamma);
    }
    // der Steg nimmt auf die Summe: senkrecht σ_V, waagrecht σ_H (P2 a, ohne Kreuzterm)
    for (int z = 0; z < 2 * n; ++z)
        for (int s = 0; s < 2 * n; ++s)
            a(z, s) -= sigmaV * vertical[static_cast<std::size_t>(z)] * vertical[static_cast<std::size_t>(s)] +
                       sigmaH * horizontal[static_cast<std::size_t>(z)] * horizontal[static_cast<std::size_t>(s)];
    const EigenDecomposition zer = decomposeSmall(a);
    // der Hammer stoesst senkrecht mit F/N, am Steg zaehlt die Summe der senkrechten Anteile
    std::vector<PlaneMode> modes;
    double largest = 0.0;
    for (int m = 0; m < 2 * n; ++m)
    {
        Complex out(0.0, 0.0);
        Complex in(0.0, 0.0);
        for (int i = 0; i < 2 * n; ++i)
        {
            out += vertical[static_cast<std::size_t>(i)] * zer.right(i, m);
            in += zer.left(m, i) * vertical[static_cast<std::size_t>(i)] * impulse[static_cast<std::size_t>(i / 2)];
        }
        PlaneMode mode;
        mode.lambda = zer.values[static_cast<std::size_t>(m)] + Complex(0.0, center);
        mode.share = out * in / static_cast<double>(n);
        if (std::abs(out) > 0.0)
            for (int i = 0; i < 2 * n; ++i) mode.form.push_back(zer.right(i, m) / out);
        largest = std::max(largest, std::abs(mode.share));
        modes.push_back(std::move(mode));
    }
    std::erase_if(modes, [&](const PlaneMode& m) { return std::abs(m.share) < kPlaneShareMin * largest; });
    return modes;
}

double damperShare(int velocityLevel, bool touch)
{
    if (velocityLevel <= 0) return 1.0;
    if (velocityLevel >= kDamperSteps) return 0.0;
    const double zu = 1.0 - static_cast<double>(velocityLevel) / kDamperSteps;
    return touch ? zu : std::pow(zu, kDamperExponent);
}

std::vector<DamperPiece> damperPieces(const HammerStrike& strike)
{
    std::vector<DamperPiece> pieces{{0, 0.0}};
    if (!strike.damped) return pieces;
    const auto set = [&](std::int64_t ab, double share) {
        while (!pieces.empty() && pieces.back().abFrame >= ab) pieces.pop_back();
        if (pieces.empty() || pieces.back().share != share) pieces.push_back({ab, share});
    };
    const std::int64_t los = std::max<std::int64_t>(0, strike.hold);
    // die Stufen ab dem Loslassen: die letzte davor (ohne eine davor die erste), dann die Wechsel danach
    int velocityLevel = strike.dampers.empty() ? 0 : strike.dampers.front().velocityLevel;
    std::vector<DamperPoint> changes;
    for (const DamperPoint& p : strike.dampers)
        if (p.abFrame <= los)
            velocityLevel = p.velocityLevel;
        else
            changes.push_back(p);
    changes.insert(changes.begin(), DamperPoint{los, velocityLevel});
    const auto duration = std::max<std::int64_t>(1, std::llround(kTouchS * strike.rate));
    bool free = true;                  // bis zum Loslassen haelt die Taste den Daempfer weg
    std::int64_t touchedUntil = 0;
    for (std::size_t i = 0; i < changes.size(); ++i)
    {
        const std::int64_t ab = changes[i].abFrame;
        const int s = std::clamp(changes[i].velocityLevel, 0, kDamperSteps);
        const std::int64_t to = i + 1 < changes.size() ? changes[i + 1].abFrame : std::numeric_limits<std::int64_t>::max();
        if (to <= ab) continue;  // zwei Punkte an einer Stelle: der letzte gilt
        if (s >= kDamperSteps)
        {
            free = true;
            set(ab, 0.0);
            continue;
        }
        if (free) touchedUntil = ab + duration;
        free = false;
        if (ab < touchedUntil)
        {
            set(ab, damperShare(s, true));
            if (touchedUntil < to) set(touchedUntil, damperShare(s, false));
        }
        else
            set(ab, damperShare(s, false));
    }
    return pieces;
}

namespace
{

/// Die Rate des Verlusts mit dem Anteil g des Daempfers; an den Enden genau die freie und die gedaempfte.
double sigmaWithDamper(double sigma, double sigmaDamper, double share)
{
    if (share <= 0.0) return sigma;
    const double zu = std::max(sigmaDamper, sigma);
    return share >= 1.0 ? zu : sigma + (zu - sigma) * share;
}

/// Der Pol einer Mode in einem Stueck; an den Enden genau `pol` und `polDaempfer`.
Complex poleWithDamper(const Mode& m, double sigmaDamper, double share, double dt)
{
    if (share <= 0.0) return m.pol;
    if (share >= 1.0) return m.poleDamper;
    return std::exp(Complex(-sigmaWithDamper(-m.lambda.real(), sigmaDamper, share), m.lambda.imag()) * dt);
}

}  // namespace

double damperReleaseTailS(const HammerString& stringIndex, int key, int velocityLevel)
{
    HammerStrike strike;
    strike.key = key;
    const Values w = valuesAt(stringIndex, strike);
    return kLn1000 / sigmaWithDamper(w.sigmaEarly1 * w.lateToEarly, w.sigmaDamper, damperShare(velocityLevel, false));
}

std::int64_t hammerTail(const HammerString& stringIndex, const HammerStrike& strike, std::int64_t maxFrames)
{
    const Values w = valuesAt(stringIndex, strike);
    // die 60 dB fallen ueber die Stuecke nach dem Loslassen; ohne Verlauf ist es eines
    const std::vector<DamperPiece> pieces = damperPieces(strike);
    const std::int64_t los = std::max<std::int64_t>(0, strike.hold);
    double rest = kLn1000;
    double frames = 0.0;
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const bool isLast = i + 1 == pieces.size();
        if (!isLast && pieces[i + 1].abFrame <= los) continue;
        const double sigma = sigmaWithDamper(w.sigmaEarly1 * w.lateToEarly, w.sigmaDamper, pieces[i].share);
        const double needed = rest / sigma * strike.rate;
        const double length = isLast ? needed : static_cast<double>(pieces[i + 1].abFrame - std::max(pieces[i].abFrame, los));
        if (isLast || length >= needed)
        {
            frames += needed;
            break;
        }
        frames += length;
        rest -= sigma * length / strike.rate;
    }
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::ceil(frames)), 1, std::max<std::int64_t>(1, maxFrames));
}

std::vector<PartialModes> hammerPartialModes(const HammerString& stringIndex, const HammerStrike& strike)
{
    std::vector<PartialModes> partials;
    if (strike.rate <= 0) return partials;
    const Values w = valuesAt(stringIndex, strike);
    const double fs = strike.rate;
    const double pi = std::numbers::pi;
    const double f1 = w.f0 * std::sqrt(1.0 + w.b);
    const bool una = strike.unaCorda && w.course > 1;
    const std::vector<double> cents = courseCent(w.course, una ? std::max(w.cent, kUnaCordaCentMin) : w.cent);
    const std::vector<double> impulse = una ? impulseUnaCorda(w.course, w.impulse) : impulsePerString(w.course, w.impulse);
    for (int k = 1; k <= kHammerPartialsMax; ++k)
    {
        const double fk = k * w.f0 * std::sqrt(1.0 + w.b * k * k);
        if (fk >= kHammerPartialLimit * fs) break;
        const double omegaK = 2.0 * pi * fk;
        const double ratio = fk / f1;
        const double sigmaEarly = w.sigmaEarly1 * std::max(1.0, 1.0 + w.highDamping * (ratio * ratio - 1.0));
        const double sigmaLate = sigmaEarly * w.lateToEarly;
        // P3-1 a: die zweite Stufe ist der innere Verlust, die erste dazu der senkrechte am Steg; waagrecht
        // nimmt der Steg im Verhaeltnis h
        const double sigmaString = sigmaLate;
        double atBridge = sigmaEarly - sigmaString;
        // 31i-8 (LT2 a): der Boden bremst diesen Teilton mehr oder weniger als ueblich
        if (static_cast<std::size_t>(k) <= strike.braking.size())
            atBridge = std::max(0.0, atBridge + strike.braking[static_cast<std::size_t>(k - 1)]);
        const double sigmaV = atBridge / w.course;
        const double sigmaH = w.ratioH * sigmaV;
        std::vector<double> omega;
        for (const double c : cents) omega.push_back(omegaK * std::exp2(c / 1200.0));
        partials.push_back({k, fk, std::sin(k * pi * w.position), planeModes(omega, w.deltaCent, w.gamma, sigmaString, sigmaV, sigmaH, impulse)});
    }
    return partials;
}

void computeHammerTone(const HammerString& stringIndex, const HammerStrike& strike, std::vector<float>& mono, std::int64_t frames,
                     HammerMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || strike.rate <= 0) return;
    const Values w = valuesAt(stringIndex, strike);
    const double fs = strike.rate;
    const double dt = 1.0 / fs;
    const int oversampling = std::max(1, strike.oversampling);
    const double dtFine = dt / oversampling;
    const double pi = std::numbers::pi;

    // *Una corda* (31f, UF11 a): nur ein Chor hat eine Saite, die frei bleiben kann
    const bool una = strike.unaCorda && w.course > 1;

    // --- die Moden: je Teilton der Chor (HT3 a) ---
    std::vector<Mode> modes;
    const double b0 = 2.0 / (w.length * w.mu);  // Bank 2010, Gl. 4c
    for (const PartialModes& t : hammerPartialModes(stringIndex, strike))
    {
        const int k = t.partial;
        const double fk = t.hz;
        const double omegaK = 2.0 * pi * fk;
        const double sinus = t.sinus;
        for (const PlaneMode& m : t.modes)
        {
            Mode mode;
            mode.input = (b0 / omegaK) * m.share * sinus;
            mode.lambda = m.lambda;
            mode.pol = std::exp(m.lambda * dt);
            mode.poleFine = std::exp(m.lambda * dtFine);
            // der Daempfer verkuerzt die Abklingzeit (Bank 2010, S. 12), nie verlaengert er sie
            const Complex damped(std::min(m.lambda.real(), -w.sigmaDamper), m.lambda.imag());
            mode.poleDamper = std::exp(damped * dt);
            mode.pickupPoint = sinus / w.course;
            if (una) mode.pickupUna = sinus * struckDisplacement(m, w.course, w.gamma);
            // Gl. 16; am Steg wirkt die Querkraft mit cos α (HT4 a)
            mode.bridge = k * pi * w.t0 / w.length * std::cos(w.angle);
            mode.partial = k;
            mode.hz = fk;
            // nur, was zaehlt: mit γ = 0 bleibt die waagrechte Seite einer senkrechten Mode beim Zerlegen
            // nur im Rauschen (um 10⁻¹⁷) von null verschieden
            double largest = 0.0;
            for (const Complex& f : m.form) largest = std::max(largest, std::abs(f));
            for (std::size_t i = 0; i < m.form.size(); ++i)
                if (m.form[i] != Complex(0.0, 0.0) && std::abs(m.form[i]) >= 1e-12 * largest)
                    mode.form.emplace_back(static_cast<int>(i), m.form[i]);
            modes.push_back(std::move(mode));
        }
    }
    std::vector<double> sum(mono.size(), 0.0);
    Longitudinal longitudinal(w, modes, fs);

    // --- der Kontakt: Hammer und Saite, achtfach feiner ---
    const double tempo = hammerTempo(strike.velocityLevel) * strike.tempoFactor;
    double hammerY = 0.0;  // m, zur Saite hin positiv
    double hammerV = tempo;
    const auto contactMax = std::min<std::int64_t>(frames, std::llround(kContactMaxS * fs));
    const auto freeRequired = std::max<std::int64_t>(1, std::llround(kFreeS * fs * oversampling));
    std::int64_t free = 0;
    bool touched = false;
    double first = 0.0;
    std::int64_t n = 0;
    const bool forceCourse = measurement != nullptr && measurement->withForceContour;
    if (measurement != nullptr)
    {
        *measurement = HammerMeasurement{};
        measurement->withForceContour = forceCourse;
    }
    // die groesste Auslenkung einer Saite an neun Stellen (nur mit `messung`)
    const auto displacement = [&]() {
        if (measurement == nullptr) return;
        for (int position = 1; position <= 9; ++position)
        {
            double y = 0.0;
            for (const Mode& m : modes) y += std::sin(m.partial * pi * position / 10.0) * m.state.imag();
            measurement->displacementPeakM = std::max(measurement->displacementPeakM, std::abs(y) / w.course);
        }
    };
    const auto measureEnd = std::llround(0.03 * fs);
    // Stulov Gl. 2 (HU3-1 c): F = F0·[φ − (ε/τ)·∫φ(ξ)·e^(−(t−ξ)/τ)dξ], φ = (Δy)₊^p, F0 = Q0/(1 − ε) — das
    // Gedaechtnis des Filzes als Rekursion ueber den feinen Schritt (φ je Schritt konstant):
    // I ← I·e^(−Δt/τ) + φ·τ·(1 − e^(−Δt/τ)); bei stehendem φ wird I = φ·τ und F = Q0·φ. Mit ε = 0 rechnet der
    // Hammer wie vor HU3-1 (F = Q0·φ). Unter null zieht der Filz nicht.
    const double f0Hammer = w.q0 / (1.0 - w.eps);
    const double core = w.tauS > 0.0 ? std::exp(-dtFine / w.tauS) : 0.0;
    double memory = 0.0;
    for (; n < contactMax; ++n)
    {
        double out = 0.0;
        for (const Mode& m : modes) out += m.bridge * m.state.imag();
        if (longitudinal.an()) out += longitudinal.step(modes, dt);
        sum[static_cast<std::size_t>(n)] = out;
        if (n < measureEnd) displacement();
        for (int u = 0; u < oversampling; ++u)
        {
            double stringY = 0.0;
            if (una)
                for (const Mode& m : modes) stringY += (m.pickupUna * m.state).imag();
            else
                for (const Mode& m : modes) stringY += m.pickupPoint * m.state.imag();
            double pressure = (hammerY - stringY) * 1000.0;  // mm
            if (strike.moderatorStiffness > 0.0 && pressure > 0.0)
            {
                // der Moderator in Reihe (aus IC, Klasse 1 Rest, Session 4): die Eindrueckung teilt sich so, dass
                // beide Filze dieselbe Kraft tragen — Q_m·(δ − δ_H)^p_m = F_H(δ_H), F_H mit dem Gedaechtnis des
                // vorigen Schritts; halbiert
                double bottom = 0.0, top = pressure;
                for (int i = 0; i < 60; ++i)
                {
                    const double center = 0.5 * (bottom + top);
                    const double fh = f0Hammer * (std::pow(center, w.p) - (w.tauS > 0.0 ? w.eps * memory * core / w.tauS : 0.0));
                    const double fm = strike.moderatorStiffness * std::pow(pressure - center, strike.moderatorExponent);
                    if (fh < fm)
                        bottom = center;
                    else
                        top = center;
                }
                pressure = 0.5 * (bottom + top);
            }
            const double phi = pressure > 0.0 ? std::pow(pressure, w.p) : 0.0;
            memory = memory * core + phi * w.tauS * (1.0 - core);
            const double force = std::max(0.0, f0Hammer * (phi - (w.tauS > 0.0 ? w.eps * memory / w.tauS : 0.0)));
            if (forceCourse) measurement->forceN.push_back(force);
            // die Moden sehen die Kraft erst im naechsten Schritt (Impulsinvarianz, Gl. 10)
            for (Mode& m : modes) m.state = m.poleFine * (m.state + m.input * (force * dtFine));
            hammerV -= force / w.hammerKg * dtFine;
            hammerY += hammerV * dtFine;
            if (force > 0.0)
            {
                if (measurement != nullptr)
                {
                    const double t = (static_cast<double>(n) * oversampling + u) * dtFine;
                    if (!touched) first = t;
                    measurement->contactS = t - first;
                    measurement->forcePeakN = std::max(measurement->forcePeakN, force);
                }
                touched = true;
                free = 0;
            }
            else if (touched && hammerV < 0.0)
            {
                ++free;
            }
        }
        if (touched && free >= freeRequired)
        {
            ++n;
            break;
        }
    }

    // --- der Daempfer: Stuecke mit festem Anteil (halbes Pedal, S306); waehrend des Kontakts wirkt er nicht ---
    const std::vector<DamperPiece> pieces = damperPieces(strike);
    const auto segmentAt = [&](std::int64_t frame) {
        std::size_t s = 0;
        while (s + 1 < pieces.size() && pieces[s + 1].abFrame <= frame) ++s;
        return s;
    };
    const auto segmentEnd = [&](std::size_t s) { return s + 1 < pieces.size() ? std::min(pieces[s + 1].abFrame, frames) : frames; };

    // --- frei mit Laengskraft: Takt fuer Takt ueber alle Moden, bis die Spannung verklungen ist ---
    if (longitudinal.an())
    {
        std::vector<Complex> pole(modes.size());
        std::size_t piece = 0;
        std::int64_t changes = n;  // dort sind die Pole neu zu holen
        const auto longitudinalEnd = std::min<std::int64_t>(frames, std::llround(kLongitudinalMaxS * fs));
        for (; n < longitudinalEnd && !longitudinal.hasDecayed(); ++n)
        {
            if (n >= changes)
            {
                piece = segmentAt(n);
                changes = segmentEnd(piece);
                for (std::size_t i = 0; i < modes.size(); ++i)
                    pole[i] = poleWithDamper(modes[i], w.sigmaDamper, pieces[piece].share, dt);
            }
            if (n < measureEnd) displacement();
            double out = longitudinal.step(modes, dt);
            for (std::size_t i = 0; i < modes.size(); ++i)
            {
                Mode& m = modes[i];
                out += m.bridge * m.state.imag();
                m.state *= pole[i];
            }
            sum[static_cast<std::size_t>(n)] = out;
        }
    }

    // --- frei: je Mode ein abklingender Zeiger, je Stueck des Daempfers mit seinem Pol ---
    double largest = 0.0;
    for (const Mode& m : modes) largest += std::abs(m.bridge * m.state);
    const double threshold = 1e-7 * largest;
    const std::size_t firstSegment = segmentAt(n);
    for (const Mode& m : modes)
    {
        Complex z = m.state;
        bool still = false;
        std::int64_t i = n;
        for (std::size_t s = firstSegment; s < pieces.size() && i < frames && !still; ++s)
        {
            const Complex pol = poleWithDamper(m, w.sigmaDamper, pieces[s].share, dt);
            const std::int64_t end = segmentEnd(s);
            for (; i < end; ++i)
            {
                sum[static_cast<std::size_t>(i)] += m.bridge * z.imag();
                z *= pol;
                if ((i & 63) == 0 && std::abs(m.bridge * z) < threshold)
                {
                    still = true;
                    break;
                }
            }
        }
    }

    // in Einheiten von kHammerKraftBezug; am Ende ausgeblendet, damit der Klang bei null endet
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kFadeOutS * fs)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double value = sum[static_cast<std::size_t>(i)] / kHammerForceReference;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) value *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(value);
    }
}

}  // namespace lumi::kern::hammer
