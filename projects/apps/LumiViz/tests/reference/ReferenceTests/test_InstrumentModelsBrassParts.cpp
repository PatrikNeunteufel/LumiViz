/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBlechBausteine.cpp
 * @brief  InstrumentModels, Stufe 34m-7a: die Bausteine der Rechenfassung 2 der Klasse 7 unter `gemeinsam/`
 *         (docs/audio/Instrumente_IC_Konzept.md §6, Teilplan 34m-7)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Herleitung und Zahlen der Proben:
 * `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2, §4, §9.6, §9.7, §10.
 *
 * - Abschluss ohne Flansch nach Silva u. a. 2009 (`Abschluss::Unbeflanscht`): Grenzfaelle und die Werte der Probe S252.
 * - Eingangsglied und Schleife: die Schleife mit Glied 512 und Reflexion fest 2048 trifft die genaue Eingangsimpedanz
 *   der ganzen Bohrung auf ±5 Cent und ±10 % (§2.2) — Posaune Conn 88H Zug zu, ganz und gemischt, Trompete
 *   Smith-Watkins offen, alle Ventile und gemischt; die Wellenschleife im Zeitschritt gleich der Rechnung im
 *   Frequenzbereich.
 * - Alphorn: Pole aus der Uebertragung, 32 Pole mit komplexen Residuen — passiv, Spitzen 1–22 auf ±5 Cent und ±10 %,
 *   Schwelle B/A an den Naturtoenen 2–21 wie §10.2 (Ton an derselben Lippenfrequenz verglichen); der modale Kern im
 *   Zeitschritt gleich der abgetasteten Form; der Ausgang nach LR27 a (113 Pole bis 6 kHz und FIR 1024) an den
 *   Teiltoenen bis 12 kHz und von 12–20 kHz auf 0,5 dB, im Zeitschritt gleich der abgetasteten Form.
 * - Abstrahlfilter nach LR26 a: der Faktor der Leistung, das FIR 512 gegen sein Ziel auf 0,5 dB.
 * - Messfall `LUMIVIZ_34M7A_MESSUNG=<datei.md>`: beide Abschluesse am Alphorn, Fassungen der Bank, Monopol gegen
 *   Leistung, Bank plus FIR 256 / 512 / 1024 (Grundlage von LR26 a, LR27 a; rund 1 min).
 * - Bei jedem Fall stehen die gemessenen Werte in der Ausgabe (MESSAGE).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentModels/brass/Brass.hpp"
#include "InstrumentModels/brass/Bores.hpp"
#include "InstrumentModels/common/ModalResonator.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
const double kFis = 440.0 * std::exp2((30 - 69) / 12.0);  // Fis1 = 46,249 Hz

struct Peak
{
    double hz = 0.0;
    double height = 0.0;
};

/// Die Spitzen einer Betragskurve: Raster `schritt`, dann Goldener Schnitt auf 10⁻⁴ Hz.
std::vector<Peak> peaksOf(const std::function<double(double)>& magnitude, double from, double to, double step = 0.5)
{
    std::vector<Peak> s;
    double f0 = from, f1 = from + step;
    double y0 = magnitude(f0), y1 = magnitude(f1);
    for (double f2 = from + 2.0 * step; f2 <= to; f2 += step)
    {
        const double y2 = magnitude(f2);
        if (y1 > y0 && y1 >= y2)
        {
            double a = f0, c = f2;
            const double g = 0.5 * (std::sqrt(5.0) - 1.0);
            double x1 = c - g * (c - a), x2 = a + g * (c - a);
            double v1 = magnitude(x1), v2 = magnitude(x2);
            while (c - a > 1e-4)
            {
                if (v1 > v2)
                {
                    c = x2;
                    x2 = x1;
                    v2 = v1;
                    x1 = c - g * (c - a);
                    v1 = magnitude(x1);
                }
                else
                {
                    a = x1;
                    x1 = x2;
                    v1 = v2;
                    x2 = a + g * (c - a);
                    v2 = magnitude(x2);
                }
            }
            const double fm = 0.5 * (a + c);
            s.push_back({fm, magnitude(fm)});
        }
        f0 = f1;
        y0 = y1;
        f1 = f2;
        y1 = y2;
    }
    return s;
}

struct Deviation
{
    double cent = 0.0;
    double percent = 0.0;
    std::string rows;
};

/// Je genauer Spitze 1 … `zahl` die naechste der Probe: groesste Abweichung in Cent und Hoehe.
Deviation compare(const std::vector<Peak>& exact, const std::vector<Peak>& probe, std::size_t number)
{
    Deviation a;
    std::ostringstream o;
    for (std::size_t n = 0; n < exact.size() && n < number; ++n)
    {
        const Peak* b = nullptr;
        for (const Peak& s : probe)
            if (!b || std::abs(s.hz - exact[n].hz) < std::abs(b->hz - exact[n].hz)) b = &s;
        REQUIRE(b != nullptr);
        const double cent = 1200.0 * std::log2(b->hz / exact[n].hz);
        const double percent = 100.0 * (b->height / exact[n].height - 1.0);
        o << "  " << n + 1 << ": " << exact[n].hz << " Hz " << exact[n].height / 1e6 << " MOhm | " << cent << " Cent, " << percent << " %\n";
        a.cent = std::max(a.cent, std::abs(cent));
        a.percent = std::max(a.percent, std::abs(percent));
    }
    a.rows = o.str();
    return a;
}

/// Eine Schleife einer geteilten Bohrung mit zwei Saetzen (Zusatz `zusatzA` und `zusatzB` fuer die Verluste).
struct Loop
{
    SplitBore bore;
    InputTerm term;
    LoopFilter a, b;
    double extraA = 0.0, extraB = 0.0;
};

Loop build(const SplitBore& g, double extraA, double extraB)
{
    Loop s;
    s.bore = g;
    s.extraA = extraA;
    s.extraB = extraB;
    s.term = inputTerm(g.input, g.cylinderRadiusM, kRate, 512);
    s.a = fixedLoopFilter(g.rest, g.cylinderRadiusM, g.cylinderLengthM + extraA, kRate, 2048, 512);
    s.b = fixedLoopFilter(g.rest, g.cylinderRadiusM, g.cylinderLengthM + extraB, kRate, 2048, 512);
    return s;
}

/// Die Schleife bei Zusatz `zusatz` (Mischung linear zwischen den Saetzen) gegen die genaue Eingangsimpedanz.
Deviation loopAgainstExact(const Loop& s, double extra, double toHz, std::size_t number, const std::string& name)
{
    const double w = s.extraB == s.extraA ? 0.0 : (extra - s.extraA) / (s.extraB - s.extraA);
    const Bore whole = wholeBore(s.bore, extra);
    const double zylL = s.bore.cylinderLengthM + extra;
    const std::vector<Peak> exact = peaksOf([&](double f) { return std::abs(inputImpedance(whole, f)); }, 15.0, toHz);
    const std::vector<Peak> loop =
        peaksOf([&](double f) { return std::abs(loopImpedance(s.term, s.a, s.b, w, zylL, f, kRate)); }, 15.0, toHz);
    Deviation a = compare(exact, loop, number);
    MESSAGE(name << ", mix " << w << ": largest deviation " << a.cent << " Cent, " << a.percent << " %\n" << a.rows);
    return a;
}

/// Die Antwort einer Folge bei f (DFT an einer Stelle).
Complex dft(const std::vector<double>& x, double hz)
{
    Complex s(0.0, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) s += x[i] * std::exp(Complex(0.0, -2.0 * kPi * hz * static_cast<double>(i) / kRate));
    return s;
}

/// Die abgetastete Form einer Modensumme, deren Impulsantwort nach `n` Takten abgeschnitten ist (geometrische Reihe je
/// Pol: Σ_{k<n} (e^{pΔt}·z⁻¹)^k = (1 − (e^{pΔt}·z⁻¹)^n)/(1 − e^{pΔt}·z⁻¹)) — der Vergleich mit dem Zeitschritt haengt so
/// nicht an langsam abklingenden Moden.
Complex cutOff(const ModeSum& m, double hz, std::size_t n)
{
    const Complex z = std::exp(Complex(0.0, -2.0 * kPi * hz / m.rate));
    Complex s(0.0, 0.0);
    for (std::size_t i = 0; i < m.pol.size(); ++i)
    {
        const Complex a = m.pol[i] * z, b = std::conj(m.pol[i]) * z;
        s += m.weight[i] * (1.0 - std::pow(a, static_cast<double>(n))) / (1.0 - a) +
             std::conj(m.weight[i]) * (1.0 - std::pow(b, static_cast<double>(n))) / (1.0 - b);
    }
    return s / static_cast<double>(m.rate);
}

/// Die Lippe D (Doc u. a. 2023 Tab. II: µ 9, Guete 20, 12 mm, H = 0,242 mm·(f/235)^(−0,333); Herleitung §3.3, LR15 a).
lumi::measure::LipLinear lipD()
{
    lumi::measure::LipLinear l;
    l.massPerArea = 9.0;
    l.qFactor = 20.0;
    l.widthM = 0.012;
    l.gapTimesHz = 0.242e-3 * std::pow(235.0, 0.333);
    l.gapExponent = 0.333;
    return l;
}

struct ThresholdComparison
{
    double factor = 0.0;  ///< groesstes max(B/A, A/B)
    double cent = 0.0;    ///< groesster |Ton B − Ton A|
    int missing = 0;
    std::string rows;
};

/// Die Schwelle der Analyse an A (genau) und B (Probe) je Naturton 2–21, am Tal je Spitze, Lippe D.
ThresholdComparison thresholdsBA(const std::function<Complex(double)>& za, const std::function<Complex(double)>& zb)
{
    namespace m = lumi::measure;
    const m::LipLinear l = lipD();
    const m::AdmittanceGrid ra = m::gridFrom(za, 15.0, 1100.0, 0.1), rb = m::gridFrom(zb, 15.0, 1100.0, 0.1);
    const std::vector<m::PeakThreshold> ta = m::thresholdPerPeak(ra, l), tb = m::thresholdPerPeak(rb, l);
    ThresholdComparison v;
    std::ostringstream o;
    for (int n = 2; n <= 21; ++n)
    {
        const double target = n * kFis;
        const auto next = [&](const std::vector<m::PeakThreshold>& t) {
            const m::PeakThreshold* best = nullptr;
            for (const m::PeakThreshold& x : t)
                if (x.threshold.pressurePa > 0.0 && (!best || std::abs(std::log(x.peak.hz / target)) < std::abs(std::log(best->peak.hz / target))))
                    best = &x;
            return best;
        };
        const m::PeakThreshold *sa = next(ta), *sb = next(tb);
        if (!sa || !sb || std::abs(1200.0 * std::log2(sa->peak.hz / target)) > 150.0)
        {
            ++v.missing;
            o << "  " << n << ": fehlt\n";
            continue;
        }
        // der Faktor je am eigenen Tal (wie die Probe S252); der Ton an derselben Lippenfrequenz — die Taeler liegen auf
        // einem Raster von 0,5 % (8,6 Cent), und der Ton an der Schwelle folgt f_L (S269: 6,3 / 6,5 Cent waren ein
        // Rasterschritt, mit beiden Abschluessen)
        const double factor = sb->threshold.pressurePa / sa->threshold.pressurePa;
        const m::Threshold bSame = m::thresholdAt(rb, l, sa->threshold.lipHz);
        const double c = bSame.pressurePa > 0.0 ? 1200.0 * std::log2(bSame.hz / sa->threshold.hz) : 1e9;
        o << "  " << n << ": A " << sa->threshold.pressurePa << " Pa bei f_L " << sa->threshold.lipHz << " Hz, Ton " << sa->threshold.hz
          << " Hz | B/A " << factor << " (Tal von B " << 1200.0 * std::log2(sb->threshold.lipHz / sa->threshold.lipHz)
          << " Cent daneben); an f_L von A: Ton " << c << " Cent\n";
        v.factor = std::max(v.factor, std::max(factor, 1.0 / factor));
        v.cent = std::max(v.cent, std::abs(c));
    }
    v.rows = o.str();
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7a termination without a flange after Silva et al. 2009")
{
    Bore b;
    b.sections = {{0.1, 0.01, 0.01}};
    const Air air;
    const double zc = air.density * air.speedOfSound / (kPi * 0.01 * 0.01);
    const auto zAt = [&](Termination art, double ka) {
        b.end = art;
        return terminationImpedance(b, ka * air.speedOfSound / (2.0 * kPi * 0.01), air) / zc;
    };
    // kleine ka: wie die Naeherung Levine–Schwinger
    const Complex tiny = zAt(Termination::Unflanged, 0.01), old = zAt(Termination::Open, 0.01);
    CHECK(std::abs(tiny - old) < 1e-3 * std::abs(old));
    // die Werte der Probe S252 (…_S252_abschluss_schleife.txt, Grenzfaelle Z / Z_c, auf drei Stellen gedruckt)
    const auto same = [](Complex z, double re, double im) { return std::abs(z.real() - re) < 6e-4 && std::abs(z.imag() - im) < 6e-4; };
    CHECK(same(zAt(Termination::Unflanged, 0.1), 0.00250, 0.06130));
    CHECK(same(zAt(Termination::Unflanged, 1.0), 0.240, 0.562));
    CHECK(same(zAt(Termination::Unflanged, 3.0), 1.053, 0.314));
    CHECK(same(zAt(Termination::Unflanged, 10.0), 0.994, 0.000));
    // passiv ueber den ganzen Bereich, gegen Z_c fuer grosse ka
    double smallestRe = 1e9;
    for (double ka = 0.0; ka <= 30.0; ka += 0.01) smallestRe = std::min(smallestRe, zAt(Termination::Unflanged, ka).real());
    CHECK(smallestRe >= 0.0);
    CHECK(std::abs(zAt(Termination::Unflanged, 30.0) - 1.0) < 0.01);
}

TEST_CASE("InstrumentModels 34m-7a input term of the trombone")
{
    const SplitBore p = brass::tromboneConn88H();
    const InputTerm g = inputTerm(p.input, p.cylinderRadiusM, kRate, 512);
    REQUIRE(g.zz.size() == 512);
    REQUIRE(g.zr.size() == 512);
    REQUIRE(g.tu.size() == 512);
    REQUIRE(g.rr.size() == 512);
    // der Durchgriff: Probe S250 0,809 MΩ (Wellenimpedanz am Eingang des Kessels 0,794 MΩ)
    MESSAGE("Pass-through h_zz[0] " << g.zz[0] / 1e6 << " MOhm");
    CHECK(g.zz[0] == doctest::Approx(0.809e6).epsilon(0.005));
    // das Glied ist kurz: im letzten Fuenftel unter 10⁻³ des Durchgriffs (Probe bei 256 Takten 9,3·10⁻⁴ MΩ)
    double rest = 0.0;
    for (std::size_t j = 512 - 512 / 5; j < 512; ++j) rest = std::max(rest, std::abs(g.zz[j]));
    MESSAGE("largest value in the last fifth " << rest / 1e6 << " MOhm");
    CHECK(rest < 1e-3 * g.zz[0]);
}

TEST_CASE("InstrumentModels 34m-7a loop against the exact impedance: trombone and trumpet")
{
    {
        const Loop s = build(brass::tromboneConn88H(), 0.0, brass::kSlideConn88HM);
        for (const double extra : {0.0, 0.265, 0.53, brass::kSlideConn88HM})
        {
            const Deviation a = loopAgainstExact(s, extra, 820.0, 12, "Posaune Conn 88H");
            CHECK(a.cent <= 5.0);
            CHECK(a.percent <= 10.0);
        }
    }
    {
        const Loop s = build(brass::trumpetSmithWatkins(), 0.0, brass::kAllValvesM);
        for (const double extra : {0.0, 0.5 * brass::kAllValvesM, brass::kAllValvesM})
        {
            const Deviation a = loopAgainstExact(s, extra, 1250.0, 8, "Trompete Smith-Watkins");
            CHECK(a.cent <= 5.0);
            CHECK(a.percent <= 10.0);
        }
    }
}

TEST_CASE("InstrumentModels 34m-7a wave loop in the time step equal to the calculation in the frequency domain")
{
    const Loop s = build(brass::tromboneConn88H(), 0.0, brass::kSlideConn88HM);
    const std::vector<double> frequencies = {58.0, 113.0, 175.3, 234.2, 298.9, 355.2, 475.3, 598.8, 718.9};
    for (const double w : {0.0, 0.5})
    {
        const double extra = w * brass::kSlideConn88HM;
        const double zylL = s.bore.cylinderLengthM + extra;
        WaveLoop loop(s.term, s.a, zylL, kRate);
        loop.setSecondSet(s.b);
        loop.setMix(w);
        // der Druck an der Lippe auf einen Fluss-Impuls (1 m³/s in einem Takt), 2^17 Takte
        std::vector<double> p(std::size_t{1} << 17);
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            const double u = i == 0 ? 1.0 : 0.0;
            p[i] = loop.previous() + loop.passThrough() * u;
            (void)loop.after(u);
        }
        double largest = 0.0;
        for (const double f : frequencies)
        {
            const Complex zt = dft(p, f), zf = loopImpedance(s.term, s.a, s.b, w, zylL, f, kRate);
            largest = std::max(largest, std::abs(zt / zf - 1.0));
        }
        MESSAGE("Mix " << w << ", cylinder " << zylL << " m: largest relative deviation time step against frequency domain " << largest);
        // ganzzahlige Laufzeit gibt es nicht; die lineare Interpolation der gebrochenen Verzoegerung daempft bis 0,9 kHz
        // um weniger als 0,4 % je Umlauf
        CHECK(largest < 0.05);
    }
    // ein Takt ohne Fluss nach Ruhe gibt nichts
    WaveLoop quiet(s.term, s.a, s.bore.cylinderLengthM, kRate);
    for (int i = 0; i < 100; ++i) (void)quiet.after(0.0);
    CHECK(quiet.previous() == 0.0);
}

TEST_CASE("InstrumentModels 34m-10c wave loop: the propagation stretch as an envelope forms shocks and outputs them in time")
{
    // SS1 a (S277): ein starker Fluss bei geschmetterter Ausbreitung bildet je Periode einen Stoss; jeder Sprung und jeder
    // steile Knick kommt mit seinem ganzen bandbegrenzten Beitrag (Vorgriff in der Laufzeit), die Ausgabe bleibt endlich
    const Loop s = build(brass::tromboneConn88H(), 0.0, brass::kSlideConn88HM);
    WaveLoop loop(s.term, s.a, s.bore.cylinderLengthM, kRate);
    loop.setNonlinear(1.2);
    double largest = 0.0;
    for (int i = 0; i < kRate / 2; ++i)
    {
        const double u = 1e-2 * std::max(0.0, std::sin(2.0 * std::numbers::pi * 233.0 * i / kRate));
        const double p = loop.after(u);
        REQUIRE(std::isfinite(p));
        largest = std::max(largest, std::abs(p));
    }
    MESSAGE("Shocks " << loop.shocks() << ", too late " << loop.discarded() << ", largest pressure " << largest << " Pa");
    CHECK(loop.shocks() > 0);
    CHECK(loop.discarded() == 0);
    // linear (β = 0) entsteht kein Stoss
    WaveLoop linear(s.term, s.a, s.bore.cylinderLengthM, kRate);
    for (int i = 0; i < kRate / 2; ++i)
        (void)linear.after(2e-3 * std::max(0.0, std::sin(2.0 * std::numbers::pi * 233.0 * i / kRate)));
    CHECK(linear.shocks() == 0);
}

TEST_CASE("InstrumentModels 34m-7a alphorn: poles from the transfer; complex residuals; output bank")
{
    // seit 34m-10g-3 an der gespielten Bohrung: Luft der Vorlage (LF1 a), Laenge nach LF2 a
    const brass::BrassPerformance defaultValue = brass::buildDefaultAlphorn();
    const Bore b = brass::alphorn();
    const Air air = defaultValue.air();
    const auto start = std::chrono::steady_clock::now();
    const std::vector<TransferPole> pole = polesFromTransfer(b, 6000.0, 0.25, air);
    const double sPole = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::vector<TransferPole> bank;
    for (const TransferPole& p : pole)
        if (p.hz < 6000.0) bank.push_back(p);
    // mit dem Abschluss nach Silva traegt |H| ueber rund 2 kHz weniger Spitzen (Probe S252 mit `Offen`: 125)
    MESSAGE("Poles below 6 kHz: " << bank.size() << " (up to S292 117 at 3.422 m and 20 degrees), searched in " << sPole << " s");
    CHECK(bank.size() == static_cast<std::size_t>(defaultValue.modalPole));

    // --- Eingangsimpedanz nach RT3 e: alle Pole unter 6 kHz (`modalPoles` 117 des Alphorns), darueber ein Hochpass mit
    // der Ecke beim halben letzten Pol, der im Mittel die genaue Re Z bis 20 kHz traegt
    const std::vector<TransferPole>& bottom = bank;
    const auto zExact = [&](double f) { return inputImpedance(b, f, air); };
    const double rest = meanRealPart(zExact, bottom.back().hz, 20000.0);
    const double corner = 0.5 * bottom.back().hz;
    double kRest = 0.0;
    const ModeSum z = fitResidualsWithHighPass(bottom, zExact, 30.0, bottom.back().hz, kRate, rest, corner, &kRest);
    double wo = 0.0;
    const double tiny = smallestRealPart(z, 10.0, 24000.0, 2.0, &wo);
    MESSAGE("smallest real part 10 Hz-24 kHz " << tiny / 1e6 << " MOhm at " << wo << " Hz; pass-through " << z.passThrough() / 1e6
                                               << " MOhm; rest above the band " << rest / 1e6 << " MOhm, K " << kRest / 1e6
                                               << " MOhm (probe S274: +0.029 MOhm, rest 1.692, K 2.0)");
    CHECK(tiny >= 0.0);
    CHECK(z.passThrough() > 0.0);
    // RT3 e: ueber dem letzten Pol liegt Re Z_d im Mittel beim Rest, und zwar bei jeder Rate
    for (const int rate : {44100, 48000, 96000})
    {
        const ModeSum zr = rate == kRate ? z : fitResidualsWithHighPass(bottom, zExact, 30.0, bottom.back().hz, rate, rest, corner);
        const double mean = meanRealPart([&](double f) { return zr.at(f); }, bottom.back().hz + 200.0, 0.45 * rate);
        MESSAGE("Rate " << rate << ": Re Z_d above the band on average " << mean / 1e6 << " MOhm");
        CHECK(mean == doctest::Approx(rest).epsilon(0.05));
    }
    const std::vector<Peak> exact = peaksOf([&](double f) { return std::abs(zExact(f)); }, 30.0, 1060.0);
    const std::vector<Peak> modal = peaksOf([&](double f) { return std::abs(z.at(f)); }, 30.0, 1060.0);
    const Deviation a = compare(exact, modal, 22);
    MESSAGE("Peaks 1-22: largest deviation " << a.cent << " Cent, " << a.percent << " %\n" << a.rows);
    CHECK(a.cent <= 5.0);
    CHECK(a.percent <= 10.0);

    // --- der Kern im Zeitschritt gleich der abgetasteten Form
    {
        ModalCore core(z);
        std::vector<double> p(std::size_t{1} << 18);
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            const double u = i == 0 ? 1.0 : 0.0;
            p[i] = core.previous() + core.passThrough() * u;
            core.after(u);
        }
        double largest = 0.0;
        for (const double f : {46.0, 92.4, 185.0, 370.3, 740.0, 1017.0, 2000.0, 5000.0, 12000.0})
            largest = std::max(largest, std::abs(dft(p, f) / cutOff(z, f, p.size()) - 1.0));
        MESSAGE("ModalCore against the sampled form: largest relative deviation " << largest);
        CHECK(largest < 1e-6);
    }

    // --- Schwelle B / A an den Naturtoenen 2-21 (Lippe D, am Tal je Spitze)
    {
        const ThresholdComparison v = thresholdsBA(zExact, [&](double f) { return z.at(f); });
        MESSAGE("Threshold B/A natural tones 2-21: largest factor " << v.factor << ", Ton " << v.cent << " cents, missing " << v.missing
                                                                  << " (Probe S252: 1,03-1,20, 2,6 Cent)\n"
                                                                  << v.rows);
        CHECK(v.missing == 0);
        CHECK(v.factor <= 1.25);
        CHECK(v.cent <= 5.0);
    }

    // --- Ausgang nach LR27 a und RT2 a: Bank (Pole bis 6 kHz) und FIR 1024 (bei 48 kHz), gemeinsam an p(1 m)/U nach
    // LR26 a bis 0,47 · Rate
    {
        const RadiationPerFlow target(b, kRate, air);
        const auto t0 = std::chrono::steady_clock::now();
        const OutputFilter out = fitOutput(bank, std::cref(target), 1024, kRate, 0.47 * kRate);
        const double fittingS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        double to12 = 0.0, woT = 0.0;
        for (const int nt : {4, 8, 12, 16})
            for (int k = 1; k * nt * kFis <= 12000.0; ++k)
            {
                const double f = k * nt * kFis;
                const double db = 20.0 * std::log10(std::abs(out.at(f)) / std::abs(target(f)));
                if (std::abs(db) > std::abs(to12))
                {
                    to12 = db;
                    woT = f;
                }
            }
        double high = 0.0;
        for (double f = 12000.0; f <= 0.47 * kRate; f += 7.0) high = std::max(high, std::abs(20.0 * std::log10(std::abs(out.at(f)) / std::abs(target(f)))));
        MESSAGE("Output (LR27 a, RT2 a): partials of the natural tones 4, 8, 12, 16 up to 12 kHz largest error " << to12 << " dB at " << woT
                                                                                                    << " Hz; 12-22.56 kHz " << high << " dB (measurement case S269 up to 20 kHz: 0.18 / 0.02); fitted in "
                                                                                                    << fittingS << " s");
        CHECK(std::abs(to12) <= 0.5);
        CHECK(high <= 0.5);
        // der Ausgang im Zeitschritt gleich der abgetasteten Form (die Bank nach 2^16 Takten abgeschnitten)
        TubeOutput time(out);
        std::vector<double> y(std::size_t{1} << 16);
        for (std::size_t i = 0; i < y.size(); ++i) y[i] = time.step(i == 0 ? 1.0 : 0.0);
        double largest = 0.0;
        for (const double f : {92.4, 740.0, 2000.0, 4500.0, 9000.0, 15000.0})
        {
            const Complex form = cutOff(out.bank, f, y.size()) + firResponse(out.fir, f, kRate);
            largest = std::max(largest, std::abs(dft(y, f) / form - 1.0));
        }
        MESSAGE("Tube output against the sampled form: largest relative deviation " << largest);
        CHECK(largest < 1e-6);
    }
}

TEST_CASE("InstrumentModels 34m-7a radiation filter after LR26 a: power over all directions; minimum-phase")
{
    const Air air;
    // der Faktor: bei kleinem ka 1, geschlossen ueberall 1, nie ueber 1 (die Leistung waechst langsamer als der Monopol)
    const Bore trombone = brass::tromboneConn88H().rest;
    const std::vector<Complex> f = radiationFactor(trombone, kRate);
    const auto bin = [&](double hz) { return f[static_cast<std::size_t>(std::lround(hz * static_cast<double>(kFixedFft) / kRate))]; };
    MESSAGE("factor (magnitude); trombone at 0.1 / 1 / 2 / 4 / 8 kHz: " << std::abs(bin(100.0)) << " / " << std::abs(bin(1000.0)) << " / " << std::abs(bin(2000.0))
                                                             << " / " << std::abs(bin(4000.0)) << " / " << std::abs(bin(8000.0)));
    CHECK(std::abs(std::abs(bin(100.0)) - 1.0) < 0.01);  // der Betrag; die Phase des minimalphasigen Faktors ist dort klein, nicht null
    CHECK(20.0 * std::log10(std::abs(bin(4000.0))) == doctest::Approx(-12.05).epsilon(0.01));
    Bore zu = trombone;
    zu.end = Termination::Closed;
    for (const Complex& x : radiationFactor(zu, kRate)) CHECK(x == Complex(1.0, 0.0));

    // das FIR 512 gegen das Ziel iωρ/(4π)·U_Ende·Faktor je p⁺, Teiltoene 1-40 von B♭2 und F3 bis 7 kHz
    for (const auto& [name, g] : {std::pair<std::string, SplitBore>{"Posaune", brass::tromboneConn88H()}, {"Trompete", brass::trumpetSmithWatkins()}})
    {
        const LoopFilter sf = fixedLoopFilter(g.rest, g.cylinderRadiusM, g.cylinderLengthM, kRate, 2048, 512);
        const std::vector<Complex> factor = radiationFactor(g.rest, kRate);
        const double zc = air.density * air.speedOfSound / (kPi * g.cylinderRadiusM * g.cylinderRadiusM);
        const auto targetAt = [&](double hz) {
            const ChainMatrix km = chainMatrix(g.rest, hz, air);
            const Complex zl = terminationImpedance(g.rest, hz, air);
            const Complex z = (km.a * zl + km.b) / (km.c * zl + km.d);
            const Complex refl = (z - zc) / (z + zc);
            const Complex gw = wavenumber(g.cylinderRadiusM, hz, air, true) - Complex(0.0, 2.0 * kPi * hz / air.speedOfSound);
            const Complex uEnd = (-km.c * (1.0 + refl) + km.a * (1.0 - refl) / zc) * std::exp(-gw * g.cylinderLengthM);
            const double x = hz * static_cast<double>(kFixedFft) / kRate;
            const auto k = static_cast<std::size_t>(x);
            return Complex(0.0, 2.0 * kPi * hz) * air.density / (4.0 * kPi) * uEnd *
                   (factor[k] + (x - static_cast<double>(k)) * (factor[k + 1] - factor[k]));
        };
        double errorText = 0.0;
        for (const double reason : {116.54, 174.61})
            for (int k = 1; k <= 40 && k * reason < 7000.0; ++k)
            {
                const double hz = k * reason;
                errorText = std::max(errorText, std::abs(20.0 * std::log10(std::abs(firResponse(sf.radiation, hz, kRate)) / std::abs(targetAt(hz)))));
            }
        MESSAGE(name << ": FIR 512 at the partials up to 7 kHz largest error " << errorText << " dB (measurement case S269: 0.23 / 0.28)");
        CHECK(errorText <= 0.5);
    }
}

TEST_CASE("InstrumentModels 34m-7a measurement case termination; output bank; radiation (LUMIVIZ_34M7A_MESSUNG)")
{
    const char* target = std::getenv("LUMIVIZ_34M7A_MESSUNG");
    if (!target || !*target)
    {
        MESSAGE("LUMIVIZ_34M7A_MESSUNG=<datei.md> not set — nothing measured");
        return;
    }
    std::ofstream md(target);
    REQUIRE(md.good());
    const Air air;
    md << "# 34m-7a Messfall: Abschluss, Ausgangsbank, Abstrahlung\n\n"
       << "Erzeugt von `test_InstrumentModelsBlechBausteine.cpp` (LUMIVIZ_34M7A_MESSUNG). Alphorn nach `blech::alphorn()`,\n"
       << "Lippe D; A = genaue Eingangsimpedanz, B = 32 Pole mit komplexen Residuen, angepasst bis zum letzten Pol.\n";

    // --- 1. Alphorn mit beiden Abschluessen
    std::vector<TransferPole> poleSilva;
    for (const Termination art : {Termination::Open, Termination::Unflanged})
    {
        Bore b = brass::alphorn();
        b.end = art;
        const char* name = art == Termination::Open ? "Offen (Levine–Schwinger, kleine ka)" : "Unbeflanscht (Silva u. a. 2009)";
        const std::vector<TransferPole> pole = polesFromTransfer(b, 10000.0);
        if (art == Termination::Unflanged) poleSilva = pole;
        md << "\n## 1. Abschluss " << name << "\n\nPole bis 1,5 / 5 / 6 / 8 / 10 kHz:";
        for (const double g : {1500.0, 5000.0, 6000.0, 8000.0, 10000.0})
            md << " " << std::count_if(pole.begin(), pole.end(), [&](const TransferPole& p) { return p.hz < g; });
        md << "\n\nGueten der Pole 16–40:";
        for (std::size_t i = 15; i < 40 && i < pole.size(); ++i) md << " " << std::lround(pole[i].hz) << " Hz Q " << pole[i].q << ";";
        std::vector<TransferPole> bottom;
        for (const TransferPole& p : pole)
            if (p.hz < 1500.0) bottom.push_back(p);
        const auto zExact = [&](double f) { return inputImpedance(b, f); };
        const ModeSum z = fitResiduals(bottom, zExact, 30.0, bottom.back().hz, kRate);
        double wo = 0.0;
        const double tiny = smallestRealPart(z, 10.0, 24000.0, 2.0, &wo);
        const Deviation a = compare(peaksOf([&](double f) { return std::abs(zExact(f)); }, 30.0, 1060.0),
                                        peaksOf([&](double f) { return std::abs(z.at(f)); }, 30.0, 1060.0), 22);
        const ThresholdComparison v = thresholdsBA(zExact, [&](double f) { return z.at(f); });
        md << "\n\nB: kleinster Realteil " << tiny / 1e6 << " MOhm at " << wo << " Hz, Durchgriff " << z.passThrough() / 1e6
           << " MOhm; Spitzen 1–22 hoechstens " << a.cent << " Cent, " << a.percent << " %; Schwelle B/A hoechstens Faktor " << v.factor
           << ", Ton " << v.cent << " cents, missing " << v.missing << "\n\n```\n"
           << v.rows << "```\n";
        md.flush();
    }

    // --- 2. Ausgangsbank (Silva): Pole bis g, angepasst bis f
    const Bore b = brass::alphorn();
    const auto transfer = [&](double f) { return Complex(0.0, 2.0 * kPi * f) * air.density / (4.0 * kPi) * transferToEnd(b, f, air); };
    md << "\n## 2. Ausgangsbank p(1 m)/U = iωρ/(4π)·H, Abschluss nach Silva\n\n"
       << "| Pole bis | angepasst bis | Moden | Teiltoene ≤ 5 kHz | Teiltoene ≤ 8 kHz | Raster 40–5000 Hz rms / groesster | ueber der Anpassung bis 12 kHz | 12–23 kHz |\n"
       << "|---|---|---|---|---|---|---|---|\n";
    for (const auto& [poleTo, fitTo] : {std::pair{6000.0, 5200.0}, std::pair{6000.0, 6000.0}, std::pair{8000.0, 5200.0}, std::pair{8000.0, 7200.0},
                                         std::pair{8000.0, 8000.0}, std::pair{10000.0, 8000.0}, std::pair{10000.0, 9200.0}})
    {
        std::vector<TransferPole> part;
        for (const TransferPole& p : poleSilva)
            if (p.hz < poleTo) part.push_back(p);
        const ModeSum out = fitResiduals(part, transfer, 30.0, fitTo, kRate);
        const auto db = [&](double f) { return 20.0 * std::log10(std::abs(out.at(f)) / std::abs(transfer(f))); };
        double t5 = 0.0, t8 = 0.0;
        for (const int n : {4, 8, 12, 16})
            for (int k = 1; k * n * kFis <= 8000.0; ++k)
            {
                const double f = k * n * kFis, d = db(f);
                if (f <= 5000.0 && std::abs(d) > std::abs(t5)) t5 = d;
                if (std::abs(d) > std::abs(t8)) t8 = d;
            }
        double rms = 0.0, large = 0.0;
        int number = 0;
        for (double f = 40.0; f <= 5000.0; f += 2.0)
        {
            const double d = db(f);
            rms += d * d;
            large = std::max(large, std::abs(d));
            ++number;
        }
        double oversampling = 0.0, high = 0.0;
        for (double f = fitTo; f <= 12000.0; f += 10.0) oversampling = std::max(oversampling, std::abs(db(f)));
        for (double f = 12000.0; f <= 23000.0; f += 10.0) high = std::max(high, std::abs(db(f)));
        md << "| " << poleTo << " | " << fitTo << " | " << part.size() << " | " << t5 << " | " << t8 << " | " << std::sqrt(rms / number) << " / " << large
           << " | " << oversampling << " | " << high << " |\n";
        md.flush();
    }

    // --- 3. Abstrahlung: Leistung ueber alle Richtungen gegen den Monopol aus U_Ende, je Abschluss
    md << "\n## 3. Abstrahlung: Leistung (ρc·Re Z_L·|U|²/2 über alle Richtungen, in 1 m) gegen den Monopol ωρ|U|/(4π)\n\n"
       << "Verhaeltnis der Pegel in dB, 4πc·Re Z_L/(ρω²), am Radius des Endes.\n\n| Instrument | Abschluss | 0,5 | 1 | 2 | 4 | 8 | 12 kHz |\n|---|---|---|---|---|---|---|---|\n";
    const std::pair<const char*, double> ends[3] = {{"Posaune (108,6 mm)", 0.10860}, {"Trompete (63,5 mm)", 0.063502}, {"Alphorn (89,5 mm)", 0.0895}};
    for (const auto& [name, r] : ends)
        for (const Termination art : {Termination::Open, Termination::Unflanged})
        {
            Bore e;
            e.sections = {{0.1, r, r}};
            e.end = art;
            md << "| " << name << " | " << (art == Termination::Open ? "Offen" : "Silva") << " |";
            for (const double f : {500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0})
            {
                const double w = 2.0 * kPi * f;
                md << " " << 10.0 * std::log10(4.0 * kPi * air.speedOfSound * terminationImpedance(e, f, air).real() / (air.density * w * w)) << " |";
            }
            md << "\n";
        }
    md.flush();

    // --- 4. Abstrahlfilter der Schleife: Monopol gegen Leistung (LR26 a), je FIR 512 gegen das eigene Ziel
    const std::size_t n = kFixedFft;
    const auto aDb = [](double f) {
        const double f2 = f * f;
        const double ra = 12194.0 * 12194.0 * f2 * f2 /
                          ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
        return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
    };
    md << "\n## 4. Abstrahlfilter der Schleife (Zug zu bzw. Ventile offen), FIR 512 gegen das eigene Ziel\n\n"
       << "Ziel je p⁺ am Ende des Zylinders: Monopol iωρ/(4π)·U_Ende; Leistung = Monopol mal `abstrahlFaktor` (minimalphasig,\n"
       << "Betrag √(4πc·Re Z_L/(ρω²)), LR26 a). Teiltoene 1–40 von B♭2 und F3 (bis 7 kHz): groesster Fehler des FIR in dB.\n"
       << "Pegel A eines Tons 233,08 Hz (Teiltoene bis 12 kHz, Fluss bis Eck flach, dann −6 / −12 dB je Oktave): gegen heute\n"
       << "(Abschluss `Offen`, Monopol, wie `schleifenFilter`).\n\n"
       << "| Instrument | Ziel | FIR 512 an den Teiltoenen | Pegel A Eck 700 Hz −6 / −12 | Eck 1500 Hz −6 / −12 | Eck 2500 Hz −6 / −12 |\n"
       << "|---|---|---|---|---|---|\n";
    const std::pair<const char*, SplitBore> loops[2] = {{"Posaune", brass::tromboneConn88H()}, {"Trompete", brass::trumpetSmithWatkins()}};
    for (const auto& [name, g] : loops)
    {
        const double zc = air.density * air.speedOfSound / (kPi * g.cylinderRadiusM * g.cylinderRadiusM);
        /// U_Ende je p⁺ mit den Verlusten des Zylinders, je Abschluss.
        const auto uEnd = [&](const Bore& rest, double hz) {
            const ChainMatrix km = chainMatrix(rest, hz, air);
            const Complex zl = terminationImpedance(rest, hz, air);
            const Complex z = (km.a * zl + km.b) / (km.c * zl + km.d);
            const Complex refl = (z - zc) / (z + zc);
            const Complex p1 = 1.0 + refl, u1 = (1.0 - refl) / zc;
            const Complex gw = wavenumber(g.cylinderRadiusM, hz, air, true) - Complex(0.0, 2.0 * kPi * hz / air.speedOfSound);
            return (-km.c * p1 + km.a * u1) * std::exp(-gw * g.cylinderLengthM);
        };
        Bore today = g.rest;
        today.end = Termination::Open;
        const std::vector<Complex> factor = radiationFactor(g.rest, kRate);
        std::vector<Complex> mono(n / 2 + 1), old(n / 2 + 1), power(n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            const double hz = std::max(1e-3, static_cast<double>(k) * kRate / static_cast<double>(n));
            const Complex iw(0.0, 2.0 * kPi * hz * air.density / (4.0 * kPi));
            mono[k] = iw * uEnd(g.rest, hz);
            old[k] = iw * uEnd(today, hz);
            power[k] = mono[k] * factor[k];
        }
        for (auto* x : {&mono, &old, &power})
        {
            (*x)[0] = 0.0;
            (*x)[n / 2] = (*x)[n / 2].real();
        }
        const auto amBin = [&](const std::vector<Complex>& s, double hz) {
            const double x = hz * static_cast<double>(n) / kRate;
            const auto k = static_cast<std::size_t>(x);
            return s[k] + (x - static_cast<double>(k)) * (s[k + 1] - s[k]);
        };
        for (const auto& [zname, s] : {std::pair<const char*, const std::vector<Complex>*>{"Monopol (Silva)", &mono}, {"Leistung (Silva)", &power}})
        {
            const std::vector<double> h = fixedFir(*s, n, 512);
            double errorText = 0.0;
            for (const double reason : {116.54, 174.61})
                for (int k = 1; k <= 40 && k * reason < 7000.0; ++k)
                {
                    const double f = k * reason;
                    errorText = std::max(errorText, std::abs(20.0 * std::log10(std::abs(firResponse(h, f, kRate)) / std::abs(amBin(*s, f)))));
                }
            md << "| " << name << " | " << zname << " | " << errorText << " |";
            for (const double corner : {700.0, 1500.0, 2500.0})
                for (const double falloff : {6.0, 12.0})
                {
                    double fresh = 0.0, previous = 0.0;
                    for (int k = 1; k * 233.08 < 12000.0; ++k)
                    {
                        const double f = k * 233.08;
                        const double u2 = f <= corner ? 1.0 : std::pow(10.0, -0.1 * falloff * std::log2(f / corner));
                        const double w = u2 * std::pow(10.0, 0.1 * aDb(f));
                        fresh += w * std::norm(amBin(*s, f));
                        previous += w * std::norm(amBin(old, f));
                    }
                    md << " " << 10.0 * std::log10(fresh / previous) << (falloff == 6.0 ? " /" : " |");
                }
            md << "\n";
            md.flush();
        }
    }

    // --- 5. Ausgang des Alphorns: Bank (Pole bis 6 kHz) und FIR gemeinsam angepasst bis 20 kHz (LR27 a)
    md << "\n## 5. Ausgang des Alphorns: Bank (Pole bis 6 kHz) und FIR gemeinsam, angepasst 30 Hz–20 kHz (relativ)\n\n"
       << "| Ziel | FIR | Teiltoene ≤ 5 kHz | Teiltoene ≤ 12 kHz | Raster 40–12000 Hz rms / groesster | 12–20 kHz groesster | Multiplikationen je Takt |\n"
       << "|---|---|---|---|---|---|---|\n";
    std::vector<TransferPole> bank;
    for (const TransferPole& p : poleSilva)
        if (p.hz < 6000.0) bank.push_back(p);
    const RadiationPerFlow powerAlp(b, kRate, air);
    for (const bool asPower : {false, true})
    {
        const std::function<Complex(double)> targetAlp = asPower ? std::function<Complex(double)>(std::cref(powerAlp)) : std::function<Complex(double)>(transfer);
        for (const std::size_t taps : {std::size_t{256}, std::size_t{512}, std::size_t{1024}})
        {
            const OutputFilter out = fitOutput(bank, targetAlp, taps, kRate);
            const auto db = [&](double f) { return 20.0 * std::log10(std::abs(out.at(f)) / std::abs(targetAlp(f))); };
            double t5 = 0.0, t12 = 0.0;
            for (const int nt : {4, 8, 12, 16})
                for (int k = 1; k * nt * kFis <= 12000.0; ++k)
                {
                    const double f = k * nt * kFis, d = db(f);
                    if (f <= 5000.0) t5 = std::max(t5, std::abs(d));
                    t12 = std::max(t12, std::abs(d));
                }
            double rms = 0.0, large = 0.0, high = 0.0;
            int number = 0;
            for (double f = 40.0; f <= 12000.0; f += 7.0)
            {
                const double d = db(f);
                rms += d * d;
                large = std::max(large, std::abs(d));
                ++number;
            }
            for (double f = 12000.0; f <= 20000.0; f += 7.0) high = std::max(high, std::abs(db(f)));
            md << "| " << (asPower ? "Leistung" : "Monopol") << " | " << taps << " | " << t5 << " | " << t12 << " | " << std::sqrt(rms / number) << " / "
               << large << " | " << high << " | " << 8 * bank.size() + taps << " |\n";
            md.flush();
        }
    }
    MESSAGE("written: " << target);
}

TEST_CASE("InstrumentModels 34m-7b measurement case loading time of the alphorn (LUMIVIZ_34M7B_LADEZEIT)")
{
    const char* an = std::getenv("LUMIVIZ_34M7B_LADEZEIT");
    if (!an || !*an)
    {
        MESSAGE("LUMIVIZ_34M7B_LADEZEIT=1 not set — nothing measured");
        return;
    }
    const Bore b = brass::alphorn();
    struct Run
    {
        double pole = 0.0, residuals = 0.0, output = 0.0;
        ModeSum z;
        OutputFilter out;
    };
    const auto run = [&](unsigned threads) {
        setPoolMax(threads);
        Run l;
        auto t = std::chrono::steady_clock::now();
        const auto soFar = [&] {
            const auto now = std::chrono::steady_clock::now();
            const double s = std::chrono::duration<double>(now - t).count();
            t = now;
            return s;
        };
        const std::vector<TransferPole> pole = polesFromTransfer(b, 6000.0);
        l.pole = soFar();
        std::vector<TransferPole> bottom;
        for (const TransferPole& p : pole)
            if (p.hz < 1500.0) bottom.push_back(p);
        l.z = fitResiduals(bottom, [&](double f) { return inputImpedance(b, f); }, 30.0, bottom.back().hz, kRate);
        l.residuals = soFar();
        const RadiationPerFlow target(b, kRate);
        l.out = fitOutput(pole, std::cref(target), 1024, kRate);
        l.output = soFar();
        setPoolMax(0);
        return l;
    };
    const Run one = run(1), many = run(kPoolMax);
    MESSAGE("Loading time alphorn on 1 thread: poles " << one.pole << " s, residuals " << one.residuals << " s, output " << one.output << " s, together "
                                                 << one.pole + one.residuals + one.output << " s");
    MESSAGE("on " << kPoolMax << " Threads: Pole " << many.pole << " s, residuals " << many.residuals << " s, output " << many.output
                   << " s, together " << many.pole + many.residuals + many.output << " s");
    CHECK(one.z.weight == many.z.weight);
    CHECK(one.out.bank.weight == many.out.bank.weight);
    CHECK(one.out.fir == many.out.fir);
}
