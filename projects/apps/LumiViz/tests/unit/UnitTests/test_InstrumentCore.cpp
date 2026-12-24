/**
 ****************************************************************************************
 * @file   test_InstrumentCore.cpp
 * @brief  InstrumentCore, Stufe 34c: die Bibliothek der Rechenkerne gegen ihre Schnittstellen
 *         (docs/audio/Instrumente_IC_Konzept.md KN1 a, KN2 a, IK2-3 a, IK2-4 a, IK2-9, IK2-10 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Fft: pocketfft gegen die direkte DFT (Pruefumsetzung aus IC), Name der Fassung.
 * - Eigenzerlegung: die IC-Fassung meldet Entartung und rechnet bis 32 × 32.
 * - Anschlagstufe, SHA-256 (Pruefwerte aus FIPS 180-2 Anhang B), Pool (jede Aufgabe einmal, Ausnahme).
 * - Kurve: Grenzen, Ersatz, Abweichung (bis 34d auch Bit fuer Bit gegen `Tastenkurve` der App).
 * - Modal: eine Mode gegen die geschlossene Impulsantwort, Nachklang.
 * - Tonauftrag: Spurwerte, Pruefung.
 * - Parametertafel: Pruefung der Tafel, Vorgaben, Richten mit Fehlern, Abdruck der gestimmten Werte, ungemessen.
 * - Fabrik und `normiere` an einem Pruefkern (gedaempfter Sinus).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/EigenDecomposition.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/HandPath.hpp"
#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentCore/Resampler.hpp"


#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <mutex>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;

namespace
{

/// Zahlen in [−1, 1), auf jedem Rechner dieselben (SplitMix64).
struct Zufall
{
    std::uint64_t samen;
    double operator()()
    {
        samen += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = samen;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0;
    }
};

// --- der Pruefkern: ein gedaempfter Sinus je Note --------------------------------------------------------

/// Roh (vor dem Bezug) hat der Ton bei Stufe 0 die Amplitude 2 — `normiere` muss den Bezug 4 finden.
constexpr double kRohAmplitude = 2.0;

class Sinuskern final : public ToneCore
{
public:
    explicit Sinuskern(const Values& w) : m_t60(w.number("t60")), m_bezug(w.number("outputReference")) {}

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override
    {
        return std::min<Frames>(maximum, std::llround(m_t60 * job.rate));
    }

    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const override
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        const Lane* expression = findLane(job, lane::kExpression);
        std::vector<double> huelle(tone.size(), 0.0);
        for (const ChainNote& n : job.notes)
            for (Frames f = n.start; f < job.frames; ++f)
            {
                const double t = static_cast<double>(f - n.start) / job.rate;
                const double e = expression != nullptr ? laneValue(*expression, f, 1.0) : 1.0;
                const double a = kRohAmplitude * velocityFactor(job.velocityLevel) * e * std::exp(-kLn1000 * t / m_t60);
                huelle[static_cast<std::size_t>(f)] += a;
                tone[static_cast<std::size_t>(f)] += static_cast<float>(a * std::sin(2.0 * std::numbers::pi * n.hz * t) / m_bezug);
            }
        if (innerQuantities != nullptr)
            for (const std::string& g : innerQuantities->requested)
                if (g == "envelope") innerQuantities->result.push_back(InnerQuantity{"envelope", "", huelle});
    }

private:
    double m_t60;
    double m_bezug;
};

ParameterSpec zahlAngabe(std::string name, std::string gruppe, double von, double bis, double vorgabe, EvidenceLevel b = EvidenceLevel::Source)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = std::move(gruppe);
    a.art = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.from = von;
    a.to = bis;
    a.defaultValue = vorgabe;
    a.evidenceLevel = b;
    a.origin = "test";
    return a;
}

ParameterTable pruefTafel()
{
    ParameterTable t;
    t.core = "testSine";
    t.title = "Test sine";
    t.noteMin = 36;
    t.noteMax = 96;
    t.groups = {"Tone", "Voices", "Output"};

    t.values.push_back(zahlAngabe("t60", "Tone", 0.05, 10.0, 1.0));
    t.values.back().unit = "s";

    ParameterSpec form;
    form.name = "waveform";
    form.group = "Tone";
    form.art = ValueKind::Choice;
    form.rendering = Rendering::Selection;
    form.choices = {"sine", "square"};
    form.defaultValue = std::string("sine");
    form.definesSound = false;
    t.values.push_back(form);

    ParameterSpec hell;
    hell.name = "bright";
    hell.group = "Tone";
    hell.art = ValueKind::Switch;
    hell.rendering = Rendering::CheckBox;
    hell.defaultValue = false;
    hell.definesSound = false;
    t.values.push_back(hell);

    ParameterSpec gewicht;
    gewicht.name = "weight";
    gewicht.group = "Tone";
    gewicht.art = ValueKind::Curve;
    gewicht.rendering = Rendering::Curve;
    gewicht.scale = Scale::Logarithmic;
    gewicht.from = 0.1;
    gewicht.to = 10.0;
    gewicht.defaultValue = curveFromPoints({{36, 1.0}, {96, 2.0}}, EvidenceLevel::Source, "test p. 1");
    t.values.push_back(gewicht);

    ParameterSpec chor;
    chor.name = "chorus";
    chor.group = "Voices";
    chor.art = ValueKind::List;
    chor.rendering = Rendering::Dialog;
    chor.fields.push_back(zahlAngabe("detune", "", -50.0, 50.0, 0.0));
    chor.entriesMin = 1;
    chor.entriesMax = 3;
    Values stimme;
    stimme.set("detune", 0.0);
    chor.defaultValue = List{{stimme}};
    chor.definesSound = false;
    t.values.push_back(chor);

    ParameterSpec laenge;
    laenge.name = "lengthTuned";
    laenge.group = "Tone";
    laenge.art = ValueKind::Curve;
    laenge.rendering = Rendering::Curve;
    laenge.from = 0.5;
    laenge.to = 2.0;
    laenge.defaultValue = constantCurve(1.0, EvidenceLevel::Calculation, "tuned", 36, 96);
    laenge.tuned = true;
    laenge.dependsOn = {"t60"};
    t.values.push_back(laenge);

    ParameterSpec bezug = zahlAngabe("outputReference", "Output", 1e-6, 1e6, 1.0, EvidenceLevel::Calculation);
    bezug.definesSound = false;
    t.values.push_back(bezug);
    return t;
}

CoreType pruefTyp()
{
    CoreType typ;
    typ.table = pruefTafel();
    typ.info.lanes = {std::string(lane::kExpression)};
    typ.info.innerQuantities = {"envelope"};
    typ.create = [](const Values& w) { return std::make_shared<const Sinuskern>(w); };
    return typ;
}

}  // namespace

TEST_CASE("InstrumentCore 34c Fft gegen die direkte DFT")
{
    const std::unique_ptr<Fft> direkt = directDft();
    CHECK(direkt->name() == "direct");
    CHECK(fft().name() == "pocketfft 4d865cb");
    REQUIRE(fftImplementations().size() == 1);
    for (const std::size_t n : {1u, 2u, 7u, 8u, 15u, 16u, 64u, 100u})
    {
        CAPTURE(n);
        Zufall z{n};
        std::vector<double> x(n);
        for (double& v : x) v = z();
        std::vector<std::complex<double>> a(n / 2 + 1), b(n / 2 + 1);
        fft().forward(x, a);
        direkt->forward(x, b);
        for (std::size_t k = 0; k < a.size(); ++k) CHECK(std::abs(a[k] - b[k]) < 1e-12 * static_cast<double>(n));
        std::vector<double> zurueck(n);
        direkt->backward(b, zurueck);
        for (std::size_t t = 0; t < n; ++t) CHECK(std::abs(zurueck[t] - x[t]) < 1e-12);
    }
    // ein zu kurzes Spektrum ist ein Fehler, nicht ein stiller Schreibzugriff
    std::vector<double> x(8, 1.0);
    std::vector<std::complex<double>> kurz(3);
    CHECK_THROWS_AS(fft().forward(x, kurz), std::invalid_argument);
    CHECK_THROWS_AS(direkt->forward(x, kurz), std::invalid_argument);
}

TEST_CASE("InstrumentCore 34c Eigenzerlegung meldet Entartung, bis 32")
{
    CHECK(kSmallMatrixMax == 32);
    // diagonal mit zwei gleichen Werten: entartet, Abstand 0
    SmallMatrix d(3);
    d(0, 0) = 1.0;
    d(1, 1) = 1.0;
    d(2, 2) = 2.0;
    const EigenDecomposition zd = decomposeSmall(d);
    CHECK(zd.degenerate);
    CHECK(zd.smallestDistance == 0.0);
    // eine allgemeine 20 × 20 (ueber der alten Grenze 16): A·v = λ·v
    const int n = 20;
    SmallMatrix a(n);
    Zufall z{2026};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) a(i, j) = std::complex<double>(z(), z());
    const EigenDecomposition e = decomposeSmall(a);
    REQUIRE(e.values.size() == static_cast<std::size_t>(n));
    CHECK(e.complete);
    CHECK_FALSE(e.degenerate);
    double groesse = 0.0;
    for (const auto& w : a.values) groesse += std::norm(w);
    groesse = std::sqrt(groesse);
    double rest = 0.0;
    for (int m = 0; m < n; ++m)
        for (int i = 0; i < n; ++i)
        {
            std::complex<double> av = 0.0;
            for (int j = 0; j < n; ++j) av += a(i, j) * e.right(j, m);
            rest = std::max(rest, std::abs(av - e.values[static_cast<std::size_t>(m)] * e.right(i, m)));
        }
    CHECK(rest < 1e-10 * groesse);
}

TEST_CASE("InstrumentCore 34e zerlegeSymmetrisch: Tridiagonale gegen die geschlossene Loesung, A·v = λv, orthonormal")
{
    // ME2 a: der Jacobi-Loeser aus IC `gemeinsam/Balken`. Die Matrix mit 2 auf der Diagonale und 1 daneben hat die
    // Eigenwerte 2 + 2·cos(kπ/(n + 1)), k = 1 … n, und die Vektoren sin(i·kπ/(n + 1)).
    for (const int n : {1, 2, 8, 40})
    {
        CAPTURE(n);
        std::vector<double> a(static_cast<std::size_t>(n * n), 0.0);
        const auto bei = [&](std::vector<double>& m, int z, int s) -> double& { return m[static_cast<std::size_t>(z * n + s)]; };
        for (int i = 0; i < n; ++i)
        {
            bei(a, i, i) = 2.0;
            if (i + 1 < n) bei(a, i, i + 1) = bei(a, i + 1, i) = 1.0;
        }
        const lumi::core_models::SymmetricDecomposition z = lumi::core_models::decomposeSymmetric(n, a);
        REQUIRE(z.complete);
        REQUIRE(z.values.size() == static_cast<std::size_t>(n));
        std::vector<double> soll;
        for (int k = 1; k <= n; ++k) soll.push_back(2.0 + 2.0 * std::cos(k * std::numbers::pi / (n + 1)));
        std::sort(soll.begin(), soll.end());
        double rest = 0.0, ortho = 0.0;
        for (int j = 0; j < n; ++j)
        {
            CHECK(z.values[static_cast<std::size_t>(j)] == doctest::Approx(soll[static_cast<std::size_t>(j)]).epsilon(1e-12));
            if (j > 0) CHECK(z.values[static_cast<std::size_t>(j)] >= z.values[static_cast<std::size_t>(j - 1)]);
            for (int i = 0; i < n; ++i)
            {
                double av = 0.0;
                for (int k = 0; k < n; ++k) av += bei(a, i, k) * z.vectors[static_cast<std::size_t>(k * n + j)];
                rest = std::max(rest, std::abs(av - z.values[static_cast<std::size_t>(j)] * z.vectors[static_cast<std::size_t>(i * n + j)]));
            }
            for (int m = 0; m < n; ++m)
            {
                double s = 0.0;
                for (int i = 0; i < n; ++i) s += z.vectors[static_cast<std::size_t>(i * n + j)] * z.vectors[static_cast<std::size_t>(i * n + m)];
                ortho = std::max(ortho, std::abs(s - (j == m ? 1.0 : 0.0)));
            }
        }
        CHECK(rest < 1e-12);
        CHECK(ortho < 1e-12);
    }
    // eine schon diagonale Matrix bleibt, wie sie ist (nur sortiert)
    const lumi::core_models::SymmetricDecomposition d = lumi::core_models::decomposeSymmetric(3, {3.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 2.0});
    REQUIRE(d.complete);
    CHECK(d.values == std::vector<double>{1.0, 2.0, 3.0});
    CHECK(d.vectors == std::vector<double>{0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0});
}

TEST_CASE("InstrumentCore 34c Anschlagstufe")
{
    CHECK(velocityLevelOf(1.0) == 0);
    CHECK(velocityLevelOf(0.5) == -6);
    CHECK(velocityLevelOf(0.0) == kVelocityLevelMin);
    CHECK(velocityLevelOf(1e-4) == kVelocityLevelMin);
    CHECK(velocityLevelOf(2.0) == 0);
    CHECK(velocityFactor(0) == 1.0);
    CHECK(velocityFactor(-20) == doctest::Approx(0.1).epsilon(1e-15));
    CHECK(velocityFactor(-100) == velocityFactor(kVelocityLevelMin));
    for (const double laut : {0.9, 0.31, 0.07})
        CHECK(velocityRemainder(laut, velocityLevelOf(laut)) * velocityFactor(velocityLevelOf(laut)) == doctest::Approx(laut).epsilon(1e-14));
}

TEST_CASE("InstrumentCore 34c SHA-256")
{
    // FIPS 180-2 Anhang B.1 und B.2, dazu die leere Eingabe
    CHECK(sha256(std::string_view("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256(std::string_view("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const std::string_view b2 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(sha256(b2) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // stueckweise wie am Stueck, ueber Blockgrenzen
    std::string lang(1000, 'x');
    for (std::size_t i = 0; i < lang.size(); ++i) lang[i] = static_cast<char>('a' + i % 26);
    Sha256 stueck;
    for (std::size_t ab = 0; ab < lang.size(); ab += 37) stueck.add(std::string_view(lang).substr(ab, 37));
    CHECK(stueck.finish() == sha256(std::string_view(lang)));
    // der Abdruck eines Tons: die Bytes der floats in Little-Endian
    const std::vector<float> ton{1.0f, -0.5f};
    const std::uint8_t bytes[] = {0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0xbf};
    CHECK(fingerprint(ton) == sha256(std::span<const std::uint8_t>(bytes, 8)));
}

TEST_CASE("InstrumentCore 34c Pool")
{
    CHECK(poolThreads() >= 1);
    CHECK(poolThreads() <= kPoolMax);
    for (const unsigned threads : {0u, 1u, 3u, 16u})
    {
        CAPTURE(threads);
        std::vector<std::atomic<int>> mal(97);
        parallelJe(mal.size(), [&](std::size_t i) { ++mal[i]; }, threads);
        CHECK(std::all_of(mal.begin(), mal.end(), [](const std::atomic<int>& m) { return m.load() == 1; }));
    }
    parallelJe(0, [](std::size_t) { FAIL("keine Aufgabe"); });
    // eine Ausnahme kommt beim Rufer an, die uebrigen Aufgaben laufen zu Ende
    std::atomic<int> fertig{0};
    CHECK_THROWS_AS(parallelJe(
                        40,
                        [&](std::size_t i) {
                            if (i == 7) throw std::runtime_error("sieben");
                            ++fertig;
                        },
                        4),
                    std::runtime_error);
    CHECK(fertig.load() == 39);

    // 0.9.0 (S222): eine Grenze fuer den Prozess gilt ohne und mit Angabe; 0 hebt sie auf
    CHECK(poolMax() == kPoolMax);
    setPoolMax(2);
    CHECK(poolMax() == 2);
    CHECK(poolThreads() <= 2);
    std::mutex schutz;
    std::set<std::thread::id> threads;
    parallelJe(64, [&](std::size_t) {
        const std::lock_guard<std::mutex> sperre(schutz);
        threads.insert(std::this_thread::get_id());
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }, 8);
    CHECK(threads.size() <= 2);
    setPoolMax(99);  // hoechstens kPoolHoechstens
    CHECK(poolMax() == kPoolMax);
    setPoolMax(0);
    CHECK(poolMax() == kPoolMax);
}

TEST_CASE("InstrumentCore 34c Kurve: Grenzen und Ersatz")
{
    // bis 34d lief hier ein Vergleich Bit fuer Bit gegen `Tastenkurve` der App; seit 34d rechnet der Fluegel mit
    // `Kurve` selbst, die Gleichheit belegt der Bezug der Hammer-Toene (test_LoopHammerTon, alle Toene Bit fuer Bit)
    // Grenzen und Ersatz
    Curve leer;
    sanitizeCurve(leer, 0.0, 1.0, constantCurve(0.5, EvidenceLevel::Source, "Ersatz"), 36, 96);
    CHECK(valueAtNote(leer, 60, Scale::Linear) == 0.5);
    CHECK(leer.origin == "Ersatz");
    Curve weit = curveFromPoints({{0, -5.0}, {127, 5.0}});
    sanitizeCurve(weit, 0.0, 1.0, Curve{}, 36, 96);
    CHECK(weit.points.front().note == 36);
    CHECK(weit.points.back().note == 96);
    CHECK(weit.points.front().value == 0.0);
    CHECK(weit.points.back().value == 1.0);
    CHECK(curveAsText(curveFromPoints({{36, 1.0}, {96, 2.5}})) == "36:1 96:2.5");
}

TEST_CASE("InstrumentCore 34c Modal: eine Mode")
{
    const double rate = 48000.0;
    const double hz = 440.0;
    const double t60 = 0.5;
    const double masse = 0.01;
    const Mode m = modeFrom(hz, t60, masse, 1.0, 1.0, 1.0);
    const std::vector<double> h = impulseResponse({m}, rate, 4800);
    REQUIRE(h.size() == 4800);
    // h(t) = 1/(m·ω_d) · e^(−σt) · sin(ω_d t), die Mode sieht den Stoss einen Schritt spaeter (Bank 2010 Gl. 10)
    const double sigma = sigmaFromT60(t60);
    const double omega = 2.0 * std::numbers::pi * hz;
    double groesste = 0.0, fehler = 0.0;
    for (std::size_t i = 1; i < h.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        const double soll = std::exp(-sigma * t) * std::sin(omega * t) / (masse * omega);
        groesste = std::max(groesste, std::abs(soll));
        fehler = std::max(fehler, std::abs(h[i] - soll));
    }
    CHECK(fehler < 1e-9 * groesste);
    // Nachklang bis −60 dB: T60 in Frames
    CHECK(tailFrames({m}, rate, 60.0, 1'000'000) == doctest::Approx(t60 * rate).epsilon(1e-3));
    CHECK(tailFrames({m}, rate, 60.0, 1000) == 1000);
}

TEST_CASE("InstrumentCore 34c Tonauftrag")
{
    Lane s{std::string(lane::kExpression), {{100, 0.0}, {200, 1.0}}};
    CHECK(laneValue(s, 0, 0.7) == 0.0);
    CHECK(laneValue(s, 150, 0.7) == 0.5);
    CHECK(laneValue(s, 1000, 0.7) == 1.0);
    CHECK(laneValue(Lane{}, 5, 0.7) == 0.7);

    ToneJob a = singleNote(60, 261.6, -6, 4800, 9600, 48000.0);
    CHECK(checkJob(a).empty());
    a.lanes.push_back(s);
    CHECK(findLane(a, lane::kExpression) != nullptr);
    CHECK(findLane(a, lane::kPitch) == nullptr);
    a.lanes.push_back(s);  // doppelt
    a.velocityLevel = 3;
    a.notes.push_back(ChainNote{-10, -20, 200, 0.0, Slur::New});
    const std::vector<std::string> f = checkJob(a);
    CHECK(f.size() == 6);  // Stufe; Note 1: ende, note, hz, Reihenfolge; Spur doppelt
}

TEST_CASE("InstrumentCore 34c Parametertafel: Pruefung und Vorgaben")
{
    const ParameterTable t = pruefTafel();
    CHECK(checkTable(t).empty());
    const Values v = defaults(t);
    REQUIRE(v.fields.size() == t.values.size());
    CHECK(v.number("t60") == 1.0);
    CHECK(v.choice("waveform") == "sine");
    CHECK_FALSE(v.switchValue("bright"));
    CHECK(v.list("chorus").entries.size() == 1);
    CHECK_THROWS_AS((void)v.number("waveform"), std::out_of_range);
    CHECK_THROWS_AS((void)v.number("fehlt"), std::out_of_range);
    CHECK(renderingFor(ValueKind::List) == Rendering::Dialog);

    ParameterTable falsch = t;
    falsch.values[0].group = "Nirgends";             // Gruppe nicht gelistet
    falsch.values[1].defaultValue = std::string("saw");    // Wahl nicht unter den Wahlen
    falsch.values[2].rendering = Rendering::Control;  // Schalter als Regler
    falsch.values[3].defaultValue = 1.0;                   // Kurve mit Zahl als Vorgabe
    falsch.values[5].dependsOn = {"gibtsNicht"};   // Abhaengigkeit fehlt
    falsch.values.push_back(falsch.values[0]);         // Name doppelt (und Gruppe)
    falsch.noteMin = 100;                            // Umfang verkehrt
    const std::vector<std::string> f = checkTable(falsch);
    for (const char* teil : {"group not listed", "default not among the choices", "display does not fit", "default is not a curve",
                             "dependency unknown", "name twice", "key range invalid"})
    {
        CAPTURE(teil);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(teil) != std::string::npos; }));
    }
}

TEST_CASE("InstrumentCore 34c Parametertafel: Werte richten")
{
    const ParameterTable t = pruefTafel();
    Values w = defaults(t);
    w.set("t60", 99.0);                                                     // geklemmt
    w.set("weight", curveFromPoints({{0, 50.0}, {127, 0.2}}, EvidenceLevel::Measured));  // Noten und Werte geklemmt
    std::vector<std::string> f = sanitizeValues(t, w);
    CHECK(f.empty());
    CHECK(w.number("t60") == 10.0);
    CHECK(w.curve("weight").points.front().note == 36);
    CHECK(w.curve("weight").points.front().value == 10.0);
    CHECK(w.curve("weight").evidenceLevel == EvidenceLevel::Measured);

    // fehlt, unbekannt, falsche Art, unbekannte Wahl, Liste zu lang, gestimmte Kurve leer
    Values schlecht = defaults(t);
    schlecht.fields.erase(schlecht.fields.begin());  // t60 fehlt
    schlecht.set("extra", 1.0);
    schlecht.set("bright", 1.0);
    schlecht.set("waveform", std::string("saw"));
    Values stimme;
    stimme.set("detune", 0.0);
    schlecht.set("chorus", List{{stimme, stimme, stimme, stimme}});
    schlecht.set("lengthTuned", Curve{});
    f = sanitizeValues(t, schlecht);
    for (const char* teil : {"t60: missing", "extra: unknown", "bright: is not a switch", "unknown choice saw", "4 entries",
                             "lengthTuned: tuned value empty"})
    {
        CAPTURE(teil);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(teil) != std::string::npos; }));
    }
    CHECK(f.size() == 6);
    // ein Wert mit Fehler bleibt, wie er ist; ein unbekannter faellt weg; ein fehlender wird nicht ersetzt
    CHECK(schlecht.choice("waveform") == "saw");
    CHECK(schlecht.find("extra") == nullptr);
    CHECK(schlecht.find("t60") == nullptr);
    // die Reihenfolge der Tafel
    const Values vorgabe = defaults(t);
    Values umgekehrt;
    for (auto it = vorgabe.fields.rbegin(); it != vorgabe.fields.rend(); ++it) umgekehrt.set(it->first, it->second);
    CHECK(sanitizeValues(t, umgekehrt).empty());
    CHECK(umgekehrt == vorgabe);
}

TEST_CASE("InstrumentCore 34c Parametertafel: gestimmte Werte und ungemessen")
{
    const ParameterTable t = pruefTafel();
    Values w = defaults(t);
    // ohne gemerkten Abdruck: veraltet
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned"});
    const std::string abdruck = inputsFingerprint(t, w, "lengthTuned");
    CHECK(abdruck.size() == 64);
    CHECK(inputsFingerprint(t, w, "t60").empty());  // kein gestimmter Wert
    w.rememberFingerprint("lengthTuned", abdruck);
    CHECK(staleTunedValues(t, w).empty());
    // eine Aenderung ausserhalb der Abhaengigkeiten aendert nichts ...
    w.set("weight", constantCurve(3.0, EvidenceLevel::Source, "", 36, 96));
    CHECK(staleTunedValues(t, w).empty());
    // ... eine an `t60` macht ihn veraltet, auch im letzten Bit
    w.set("t60", std::nextafter(1.0, 2.0));
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned"});
    // eine neue Fassung der Rechnung ebenso
    ParameterTable neu = t;
    neu.algorithmVersion = 2;
    w.set("t60", 1.0);
    CHECK(inputsFingerprint(neu, w, "lengthTuned") != abdruck);
    CHECK(inputsFingerprint(t, w, "lengthTuned") == abdruck);

    // ungemessen, bis jeder klangbestimmende Wert gemessen ist
    CHECK(isUnmeasured(t, w));
    ParameterTable gemessen = t;
    for (ParameterSpec& a : gemessen.values) a.evidenceLevel = EvidenceLevel::Measured;
    w.set("weight", constantCurve(3.0, EvidenceLevel::Measured, "Messung", 36, 96));
    CHECK(isUnmeasured(gemessen, w));  // die gestimmte Kurve traegt Rechnung
    Curve gestimmt = w.curve("lengthTuned");
    gestimmt.evidenceLevel = EvidenceLevel::Measured;
    w.set("lengthTuned", gestimmt);
    CHECK_FALSE(isUnmeasured(gemessen, w));

    for (const EvidenceLevel b : {EvidenceLevel::Source, EvidenceLevel::Calculation, EvidenceLevel::Measured, EvidenceLevel::Open})
    {
        EvidenceLevel zurueck = EvidenceLevel::Open;
        REQUIRE(evidenceLevelFromName(evidenceLevelName(b), zurueck));
        CHECK(zurueck == b);
    }
    EvidenceLevel x = EvidenceLevel::Source;
    CHECK_FALSE(evidenceLevelFromName("guessed", x));
    CHECK(valueAsText(1.0) == "d3ff0000000000000");
}

namespace
{

ParameterSpec tasteAngabe(std::string name, std::int64_t vorgabe)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = "Keys";
    a.art = ValueKind::Integer;
    a.rendering = Rendering::Control;
    a.unit = "MIDI";
    a.from = kNoteMin;
    a.to = kNoteMax;
    a.defaultValue = vorgabe;
    a.definesSound = false;
    return a;
}

/// Eine Tafel fuer viele Instrumente (KS1 a): moeglich 21–108, das Instrument traegt seinen Umfang.
ParameterTable vieleTafel()
{
    ParameterTable t;
    t.core = "testMany";
    t.title = "Test many";
    t.noteMin = kNoteMin;
    t.noteMax = kNoteMax;
    t.groups = {"Keys", "Tone"};
    t.values.push_back(tasteAngabe("noteMin", 48));
    t.values.push_back(tasteAngabe("noteMax", 72));
    ParameterSpec k;
    k.name = "weight";
    k.title = k.name;
    k.group = "Tone";
    k.art = ValueKind::Curve;
    k.rendering = Rendering::Curve;
    k.from = 0.1;
    k.to = 10.0;
    k.defaultValue = curveFromPoints({{48, 1.0}, {72, 2.0}}, EvidenceLevel::Source, "test");
    t.values.push_back(k);
    t.keyRangeFrom = "noteMin";
    t.keyRangeTo = "noteMax";
    return t;
}

}  // namespace

TEST_CASE("InstrumentCore 34g Tastenumfang je Instrument (KS1 a)")
{
    const ParameterTable t = vieleTafel();
    CHECK(checkTable(t).empty());
    // ohne Namen gilt der Umfang der Tafel (der Fluegel bleibt, wie er ist)
    CHECK(keyRangeOf(pruefTafel(), defaults(pruefTafel())) == std::pair<int, int>{36, 96});
    CHECK(keyRangeOf(t, Values{}) == std::pair<int, int>{kNoteMin, kNoteMax});

    Values w = defaults(t);
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{48, 72});
    // KL4-1 a (S181): die Kurven richten sich nur nach dem Umfang der Tafel — der Umfang des Instruments verschiebt
    // keine Stuetzpunkte, ein Wert in ihm bleibt Bit fuer Bit der der ungerichteten Kurve
    w.set("noteMin", std::int64_t{60});
    const Curve breit = curveFromPoints({{40, 1.0}, {50, 1.5}, {100, 3.0}}, EvidenceLevel::Source, "test");
    w.set("weight", breit);
    CHECK(sanitizeValues(t, w).empty());
    const Curve& k = w.curve("weight");
    CHECK(k.points == breit.points);
    for (int n = 60; n <= 72; ++n) CHECK(valueAtNote(k, n, Scale::Linear) == valueAtNote(breit, n, Scale::Linear));
    // nur ausserhalb der Tafel geklemmt
    w.set("weight", curveFromPoints({{-5, 1.0}, {200, 3.0}}, EvidenceLevel::Source, "test"));
    CHECK(sanitizeValues(t, w).empty());
    CHECK(w.curve("weight").points == std::vector<NoteValue>{{kNoteMin, 1.0}, {kNoteMax, 3.0}});
    // eine leere Kurve bekommt die Vorgabe der Tafel, mit Herkunft und Quellen (34g); ein zweites Richten aendert nichts
    Values leer = w;
    Curve ohne;
    leer.set("weight", ohne);
    REQUIRE(sanitizeValues(t, leer).empty());
    CHECK(leer.curve("weight").points == std::vector<NoteValue>{{48, 1.0}, {72, 2.0}});
    CHECK(leer.curve("weight").origin == "test");
    const Values einmal = leer;
    CHECK(sanitizeValues(t, leer).empty());
    CHECK(leer == einmal);
    // die Probe des Bezugs an der Mitte des Instruments
    const ToneJob p = referenceProbe(t, w);
    REQUIRE(p.notes.size() == 1);
    CHECK(p.notes.front().note == 66);
    CHECK(referenceProbe(t).notes.front().note == (kNoteMin + kNoteMax) / 2);
    // ausserhalb der Tafel geklemmt; verkehrt: Fehler, gerichtet auf den der Tafel
    w.set("noteMax", std::int64_t{200});
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{60, kNoteMax});
    w.set("noteMin", std::int64_t{80});
    w.set("noteMax", std::int64_t{70});
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{kNoteMin, kNoteMax});
    const std::vector<std::string> f = sanitizeValues(t, w);
    REQUIRE(f.size() == 1);
    CHECK(f.front().find("reversed") != std::string::npos);

    // die Tafel prueft die Namen
    ParameterTable einer = t;
    einer.keyRangeTo.clear();
    CHECK_FALSE(checkTable(einer).empty());
    ParameterTable keineGanzzahl = t;
    keineGanzzahl.keyRangeFrom = "weight";
    CHECK_FALSE(checkTable(keineGanzzahl).empty());
    ParameterTable verkehrt = t;
    verkehrt.values[0].defaultValue = std::int64_t{80};
    CHECK_FALSE(checkTable(verkehrt).empty());
    ParameterTable aussen = t;
    aussen.noteMin = 50;
    CHECK_FALSE(checkTable(aussen).empty());
}

TEST_CASE("InstrumentCore 34g gestimmte Werte in Reihenfolge (KS2 a)")
{
    ParameterTable t = pruefTafel();
    t.referenceValue = "outputReference";
    // ein zweiter gestimmter Wert nach `lengthTuned`, ohne genannte Abhaengigkeiten: er haengt an allem davor
    ParameterSpec zweit = t.values[5];
    REQUIRE(zweit.name == "lengthTuned");
    zweit.name = "windowTuned";
    zweit.dependsOn.clear();
    t.values.insert(t.values.begin() + 6, zweit);
    CHECK(checkTable(t).empty());

    Values w = defaults(t);
    const std::string a1 = inputsFingerprint(t, w, "lengthTuned");
    const std::string b1 = inputsFingerprint(t, w, "windowTuned");
    // aendert sich der fruehere gestimmte Wert, veraltet der spaetere mit — der fruehere nicht durch den spaeteren
    w.set("lengthTuned", constantCurve(1.5, EvidenceLevel::Calculation, "tuned", 36, 96));
    CHECK(inputsFingerprint(t, w, "lengthTuned") == a1);
    CHECK(inputsFingerprint(t, w, "windowTuned") != b1);
    const std::string b2 = inputsFingerprint(t, w, "windowTuned");
    w.set("windowTuned", constantCurve(0.7, EvidenceLevel::Calculation, "tuned", 36, 96));
    CHECK(inputsFingerprint(t, w, "lengthTuned") == a1);
    CHECK(inputsFingerprint(t, w, "windowTuned") == b2);
    // der Bezug zaehlt weiter nicht
    w.set("outputReference", 3.0);
    CHECK(inputsFingerprint(t, w, "windowTuned") == b2);

    // eine Abhaengigkeit auf einen gestimmten Wert nur, wenn er davor steht
    ParameterTable genannt = t;
    genannt.values[6].dependsOn = {"lengthTuned", "t60"};
    CHECK(checkTable(genannt).empty());
    ParameterTable spaeter = t;
    spaeter.values[5].dependsOn = {"windowTuned"};
    CHECK_FALSE(checkTable(spaeter).empty());
    ParameterTable selbst = t;
    selbst.values[5].dependsOn = {"lengthTuned"};
    CHECK_FALSE(checkTable(selbst).empty());
}

TEST_CASE("InstrumentCore 34c Fabrik und normiere")
{
    // die eingebauten Kerne stehen in InstrumentModels (BK1 a, test_InstrumentModels.cpp)
    Factory fabrik;
    CHECK(fabrik.registerType(pruefTyp()).empty());
    CHECK_FALSE(fabrik.registerType(pruefTyp()).empty());  // doppelt
    CoreType ohne = pruefTyp();
    ohne.table.core = "other";
    ohne.create = nullptr;
    CHECK_FALSE(fabrik.registerType(ohne).empty());
    CHECK(fabrik.names() == std::vector<std::string>{"testSine"});
    REQUIRE(fabrik.type("testSine") != nullptr);
    CHECK(fabrik.type("testSine")->info.computePath == ComputePath::Note);

    std::vector<std::string> fehler;
    CHECK(fabrik.create("nope", Values{}, &fehler) == nullptr);
    CHECK(fehler.size() == 1);
    fehler.clear();
    CHECK(fabrik.create("testSine", Values{}, &fehler) == nullptr);  // jeder Wert fehlt
    CHECK(fehler.size() == pruefTafel().values.size());

    const Values v = defaults(pruefTafel());
    const std::shared_ptr<const ToneCore> k = fabrik.create("testSine", v);
    REQUIRE(k);
    const ToneJob probe = singleNote(66, 440.0, 0, 24000, 24000, 48000.0);
    CHECK(k->tail(probe, 1'000'000) == 48000);
    std::vector<float> ton;
    InnerQuantities innere;
    innere.requested = {"envelope", "unknown"};
    k->compute(probe, ton, &innere);
    CHECK(ton.size() == 24000);
    REQUIRE(innere.result.size() == 1);
    CHECK(innere.result[0].values.front() == doctest::Approx(kRohAmplitude));

    // normiere findet den Bezug, mit dem die Spitze 0,5 ist (roh knapp unter 2: die erste Spitze liegt nach dem Abklingen
    // eines Viertels einer Schwingung)
    const double bezug = normalize(fabrik, "testSine", v, "outputReference", probe, 2);
    CHECK(bezug == doctest::Approx(kRohAmplitude / kNormPeak).epsilon(0.01));
    Values mit = v;
    mit.set("outputReference", bezug);
    fabrik.create("testSine", mit)->compute(probe, ton);
    double spitze = 0.0;
    for (const float x : ton) spitze = std::max(spitze, static_cast<double>(std::abs(x)));
    CHECK(spitze == doctest::Approx(kNormPeak).epsilon(1e-6));
    fehler.clear();
    CHECK(normalize(fabrik, "testSine", v, "waveform", probe, 1, &fehler) == 0.0);
    CHECK(fehler.size() == 1);
}

// --- 34k-7b: Saite und Bund, der Koerper am Steg, die Kraft je Stegpunkt ------------------------------------------------

namespace
{
/// Ein kleiner Steg: drei Moden, zwei Stegpunkte, ein statistischer Teil.
Bridge pruefSteg()
{
    Bridge s;
    s.modes = {{100.0, 0.02, 0.0}, {250.0, 0.015, 30.0}, {400.0, 0.01, -90.0}};
    s.points = {{40, {0.5, -0.2, 0.1}, 0.3}, {45, {0.4, 0.3, -0.05}, 0.25}};
    s.density = {5000.0, 20000.0, 0.02, 1e-6};
    return s;
}

/// Ein Kern, der den Steg liest: je Note eine Kraft am Stegpunkt ihrer Taste, so gross wie der Formwert der ersten Mode.
class Stegkern final : public ToneCore
{
public:
    [[nodiscard]] Frames tail(const ToneJob&, Frames) const override { return 0; }
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities*) const override
    {
        tone.assign(static_cast<std::size_t>(job.frames), 0.0f);
    }
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities*) const override
    {
        forces.clear();
        for (const ChainNote& n : job.notes)
        {
            const Bridge::Point* p = job.bridge ? job.bridge->pointFor(n.note) : nullptr;
            if (p == nullptr) continue;
            forces.push_back(BridgeForce{p->key, std::vector<float>(static_cast<std::size_t>(job.frames),
                                                                    static_cast<float>(p->form.front()))});
        }
    }
};
}  // namespace

TEST_CASE("InstrumentCore 34k-7b Saite und Bund in der Note (ZK2 a)")
{
    ToneJob a = singleNote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.notes.size() == 1);
    CHECK(a.notes[0].stringIndex == -1);  // ohne Angabe
    CHECK(a.notes[0].fret == -1);
    CHECK(a.bridge == nullptr);
    CHECK(checkJob(a).empty());

    a.notes[0].stringIndex = 4;
    a.notes[0].fret = 0;  // leer
    CHECK(checkJob(a).empty());
    a.notes[0].fret = 7;
    CHECK(checkJob(a).empty());
    ChainNote b = a.notes[0];
    CHECK(b == a.notes[0]);
    b.fret = 8;
    CHECK_FALSE(b == a.notes[0]);  // der Bund gehoert zum Vergleich

    a.notes[0].stringIndex = -1;  // Bund ohne Saite
    CHECK(checkJob(a).size() == 1);
    a.notes[0].stringIndex = -2;
    a.notes[0].fret = -3;
    CHECK(checkJob(a).size() == 2);
}

TEST_CASE("InstrumentCore 34k-8c Bindung der Note und Weg der Hand (ZG3 b)")
{
    // die Bindung: ohne Angabe neu; gebunden erst ab der zweiten Note
    ToneJob a = singleNote(64, 329.6, 0, 4800, 9600, 48000.0);
    CHECK(a.notes[0].slur == Slur::New);
    a.notes.push_back(ChainNote{4800, 9600, 66, 370.0, Slur::Slide});
    CHECK(checkJob(a).empty());
    a.notes[1].slur = Slur::Legato;
    CHECK(checkJob(a).empty());
    a.notes[0].slur = Slur::Legato;  // die erste kann nicht gebunden sein
    CHECK(checkJob(a).size() == 1);
    a.notes[0].slur = Slur::New;
    a.notes[1].slur = Slur::Soft;  // seit 0.23.0 (34m-10h-2, BH1 a)
    CHECK(checkJob(a).empty());
    a.notes[0].slur = static_cast<Slur>(4);  // unbekannt
    CHECK(checkJob(a).size() == 1);
    CHECK(std::string(lane::kBend) == "bend");
    // seit 0.22.0 (34m-10h-1) die eigene Stufe der Note: ohne Angabe die des Auftrags, sonst im Bereich der Anschlagstufe
    a = singleNote(64, 329.6, -6, 4800, 9600, 48000.0);
    CHECK_FALSE(a.notes[0].velocityLevel.has_value());
    ChainNote lauter = a.notes[0];
    lauter.velocityLevel = 0;
    CHECK_FALSE(lauter == a.notes[0]);
    a.notes[0].velocityLevel = -40;
    CHECK(checkJob(a).empty());
    a.notes[0].velocityLevel = 1;
    CHECK(checkJob(a).size() == 1);
    a.notes[0].velocityLevel = -41;
    CHECK(checkJob(a).size() == 1);

    // der Weg der Hand (aus der App, Stufe 25c): Legato springt am Frame, Slide gleitet 20 ms je Halbton, mit Buenden stufig
    const double rate = 48000.0;
    const HandPath legato(rate, 60, {HandChange{4800, 62, false}}, {}, false, 20.0);
    CHECK(legato.toneAt(4799) == 60.0);
    CHECK(legato.toneAt(4800) == 62.0);
    CHECK_FALSE(legato.isFixed());
    const HandPath slide(rate, 60, {HandChange{4800, 62, true}}, {}, false, 20.0);
    REQUIRE(slide.sections().size() == 1);
    CHECK(slide.sections()[0].start == 4800 - 1920);  // 2 Halbtoene · 20 ms
    CHECK(slide.toneAt(4800 - 1920 + 100) == 60.0);     // auf dem Bund gehalten (43 %)
    CHECK(slide.toneAt(4800) == 62.0);
    const HandPath glatt(rate, 60, {HandChange{4800, 62, true}}, {}, true, 20.0);
    CHECK(glatt.toneAt(4800 - 960) == doctest::Approx(61.0));  // ohne Buende linear
    CHECK(HandPath(rate, 60, {HandChange{9600, 62, true}}, {}, false, 1000.0).sections()[0].start == 9600 - 2 * 2880);  // auf 60 ms
    // Bend und Vibrato
    HandPath bend(rate, 60, {}, {{0, 0.0}, {4800, 2.0}}, false, 20.0);
    CHECK(bend.bendAt(2400) == doctest::Approx(1.0));
    CHECK(bend.semitonesAt(4800) == doctest::Approx(2.0));
    CHECK(bend.ratio(4800) == doctest::Approx(std::exp2(2.0 / 12.0)));
    bend.setLanes(rate, {}, {{0, 50.0}}, 5.0, 0.0);
    CHECK(bend.drivesVibrato());
    CHECK(bend.laneAt(2400) == doctest::Approx(0.5 * std::sin(2.0 * std::numbers::pi * 5.0 * 2400.0 / rate)));
    CHECK(HandPath(rate, 60, {}, {}, false, 20.0).isFixed());
}

TEST_CASE("InstrumentCore 34k-8b Spielweise der Note und Saitensatz des Kerns (ZG2 a)")
{
    // ohne Angabe: Down, nicht gedaempft, gezupft, Teilton 1 — wie bis 0.11.0
    ToneJob a = singleNote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.notes.size() == 1);
    CHECK(a.notes[0].direction == StrokeDirection::Ab);
    CHECK_FALSE(a.notes[0].damped);
    CHECK_FALSE(a.notes[0].tapped);
    CHECK(a.notes[0].partial == 1);
    CHECK(checkJob(a).empty());

    // jedes Feld gehoert zum Vergleich
    ChainNote b = a.notes[0];
    b.direction = StrokeDirection::Up;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.damped = true;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.tapped = true;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.partial = 2;
    CHECK_FALSE(b == a.notes[0]);

    // gueltig: Up, gedaempft, getippt, Teilton bis zur Grenze
    a.notes[0].direction = StrokeDirection::Up;
    a.notes[0].damped = true;
    a.notes[0].tapped = true;
    a.notes[0].partial = kFlageoletPartialMax;
    CHECK(checkJob(a).empty());
    // ungueltig: Teilton unter 1 und ueber der Grenze, eine unbekannte Richtung
    a.notes[0].partial = 0;
    CHECK(checkJob(a).size() == 1);
    a.notes[0].partial = kFlageoletPartialMax + 1;
    a.notes[0].direction = static_cast<StrokeDirection>(2);
    CHECK(checkJob(a).size() == 2);

    // der Saitensatz: Auskunft und `saitensatzAus` gehoeren zusammen
    CHECK_FALSE(CoreStringSet{}.isStringSet());
    CoreType ohne = pruefTyp();
    CHECK_FALSE(ohne.info.stringSet);
    CHECK_FALSE(ohne.stringSetFrom);
    CoreType angekuendigt = pruefTyp();
    angekuendigt.info.stringSet = true;  // ohne Funktion
    CHECK(Factory{}.registerType(angekuendigt).size() == 1);
    CoreType stumm = pruefTyp();
    stumm.stringSetFrom = [](const Values&) { return CoreStringSet{}; };  // Funktion ohne Auskunft
    CHECK(Factory{}.registerType(stumm).size() == 1);
    CoreType mit = pruefTyp();
    mit.info.stringSet = true;
    mit.stringSetFrom = [](const Values&) { return CoreStringSet{{40, 45, 50}, 0.65, 19, false}; };
    Factory fabrik;
    REQUIRE(fabrik.registerType(mit).empty());
    const CoreStringSet s = fabrik.type("testSine")->stringSetFrom(defaults(pruefTafel()));
    CHECK(s.isStringSet());
    CHECK(s.openStrings == std::vector<int>{40, 45, 50});
    CHECK(s.scaleLength == 0.65);
    CHECK(s.frets == 19);
    CHECK_FALSE(s.fretless);
}

TEST_CASE("InstrumentCore 34k-7b der Koerper am Steg")
{
    const Bridge s = pruefSteg();
    CHECK(checkBridge(s).empty());
    REQUIRE(s.pointFor(45) != nullptr);
    CHECK(s.pointFor(45)->form[1] == 0.3);
    CHECK(s.pointFor(44) == nullptr);  // genau gesucht, kein naechster Punkt (KQ22 a)

    // die Dichte nur im Band
    CHECK(s.density.at(4999.0) == 0.0);
    CHECK(s.density.at(5000.0) == 0.02);
    CHECK(s.density.at(15000.0) == doctest::Approx(0.02 + 1e-6 * 10000.0));
    CHECK(s.density.at(20000.0) == 0.0);
    CHECK(Bridge::Density{}.at(1000.0) == 0.0);  // keiner

    Bridge falsch = s;
    falsch.modes[0].hz = 0.0;              // Frequenz
    falsch.modes[1].loss = -0.1;        // Verlust
    falsch.modes[2].angleDegrees = 91.0;     // Winkel
    falsch.modes[2].hz = 90.0;             // nicht aufsteigend
    falsch.points[1].key = 40;           // doppelt
    falsch.points[0].form.pop_back();      // zu wenige Formwerte
    falsch.points[1].spread = -1.0;      // Streuung
    falsch.density.toHz = 1000.0;          // Band leer
    CHECK(checkBridge(falsch).size() == 8);

    // S304 (RG1 a): dieselbe Taste auf einem zweiten Steg ist ein eigener Punkt; auf demselben Steg bleibt sie doppelt
    Bridge zwei = s;
    zwei.points.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(checkBridge(zwei).empty());
    REQUIRE(zwei.pointFor(45, 1) != nullptr);
    CHECK(zwei.pointFor(45, 1)->form[1] == 0.2);
    CHECK(zwei.pointFor(45)->form[1] == 0.3);
    CHECK(zwei.pointFor(40, 1) == nullptr);
    zwei.points.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(checkBridge(zwei).size() == 1);

    // im Auftrag mit „steg: “ davor
    ToneJob a = singleNote(40, 82.4, 0, 4800, 9600, 48000.0);
    a.bridge = std::make_shared<const Bridge>(s);
    CHECK(checkJob(a).empty());
    a.bridge = std::make_shared<const Bridge>(falsch);
    const std::vector<std::string> f = checkJob(a);
    REQUIRE(f.size() == 8);
    for (const std::string& t : f) CHECK(t.rfind("steg: ", 0) == 0);
}

TEST_CASE("InstrumentCore 34k-7b Kraft je Stegpunkt")
{
    // die Vorgabe: ein Kern ohne Steg gibt den fertigen Ton als eine Kraft ohne Stegpunkt, Bit fuer Bit wie `rechne`
    Factory fabrik;
    REQUIRE(fabrik.registerType(pruefTyp()).empty());
    CHECK_FALSE(fabrik.type("testSine")->info.bridgeInJob);
    const std::shared_ptr<const ToneCore> k = fabrik.create("testSine", defaults(pruefTafel()));
    REQUIRE(k);
    ToneJob probe = singleNote(66, 440.0, -6, 24000, 24000, 48000.0);
    std::vector<float> ton;
    k->compute(probe, ton);
    std::vector<BridgeForce> kraefte{BridgeForce{7, {1.0f}}, BridgeForce{}};  // wird ersetzt
    InnerQuantities innere;
    innere.requested = {"envelope"};
    k->computeAtBridge(probe, kraefte, &innere);
    REQUIRE(kraefte.size() == 1);
    CHECK(kraefte[0].key == -1);
    CHECK(kraefte[0].force == ton);
    CHECK(innere.result.size() == 1);  // innere Groessen gehen durch

    // ein Steg im Auftrag aendert an einem Kern, der ihn nicht liest, nichts
    probe.bridge = std::make_shared<const Bridge>(pruefSteg());
    k->computeAtBridge(probe, kraefte);
    REQUIRE(kraefte.size() == 1);
    CHECK(kraefte[0].force == ton);

    // ein Kern mit Steg: je Note die Kraft an ihrem Stegpunkt; eine Taste ohne Punkt gibt keine
    const Stegkern stegkern;
    const ToneCore& sk = stegkern;  // ueber die Schnittstelle, wie die App ihn ruft
    ToneJob zwei = singleNote(40, 82.4, 0, 480, 960, 48000.0);
    zwei.notes.push_back(ChainNote{0, 480, 45, 110.0, Slur::New});
    zwei.notes.push_back(ChainNote{0, 480, 50, 146.8, Slur::New});
    zwei.bridge = std::make_shared<const Bridge>(pruefSteg());
    CHECK(checkJob(zwei).empty());
    sk.computeAtBridge(zwei, kraefte);
    REQUIRE(kraefte.size() == 2);
    CHECK(kraefte[0].key == 40);
    CHECK(kraefte[1].key == 45);
    CHECK(kraefte[1].force.size() == 960);
    CHECK(kraefte[1].force.front() == 0.4f);
}

TEST_CASE("InstrumentCore 34k-7e Umsetzer der Rate (RU1 a)")
{
    using lumi::core_models::resample;
    using lumi::core_models::resampledFrames;
    CHECK(resampledFrames(48000, 48000, 44100) == 44100u);
    CHECK(resampledFrames(1, 48000, 44100) == 1u);
    CHECK(resampledFrames(0, 48000, 44100) == 0u);
    CHECK(resample(std::vector<float>{}, 2, 48000, 44100).empty());
    const std::vector<float> gleich{0.5f, -0.25f, 0.125f, 1.0f};
    CHECK(resample(gleich, 2, 48000, 48000) == gleich);
    CHECK_THROWS_AS(resample(gleich, 0, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(resample(gleich, 3, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(resample(gleich, 2, 0, 44100), std::invalid_argument);

    // ein Sinus kommt mit Betrag und Phase an derselben Zeit an; zwei Kanaele getrennt. Verglichen im eingeschwungenen Teil
    constexpr double kPi2 = 2.0 * 3.14159265358979323846;
    const auto sinus = [&](double hz, int rate, std::size_t n) {
        std::vector<float> x(2 * n);
        for (std::size_t i = 0; i < n; ++i)
        {
            x[2 * i] = static_cast<float>(0.5 * std::sin(kPi2 * hz * static_cast<double>(i) / rate));
            x[2 * i + 1] = static_cast<float>(0.25 * std::cos(kPi2 * hz * static_cast<double>(i) / rate));
        }
        return x;
    };
    const auto fehlerDb = [&](double hz, int von, int nach) {
        const std::vector<float> y = resample(sinus(hz, von, static_cast<std::size_t>(von)), 2, von, nach);
        const std::vector<float> soll = sinus(hz, nach, static_cast<std::size_t>(nach));
        REQUIRE(y.size() == soll.size());
        double f = 0.0;
        for (std::size_t i = static_cast<std::size_t>(nach) / 4; i < y.size() - static_cast<std::size_t>(nach) / 4; ++i)
            f = std::max(f, std::abs(static_cast<double>(y[i]) - static_cast<double>(soll[i])));
        return 20.0 * std::log10(f / 0.5 + 1e-30);
    };
    double schlimmst = -1e300;
    for (const double hz : {20.0, 997.0, 10000.0, 19900.0})
        for (const auto& [von, nach] : {std::pair{48000, 44100}, std::pair{48000, 96000}, std::pair{48000, 192000}, std::pair{48000, 88200}})
        {
            CAPTURE(hz);
            CAPTURE(nach);
            const double db = fehlerDb(hz, von, nach);
            CHECK(db <= -120.0);
            schlimmst = std::max(schlimmst, db);
        }
    for (const double hz : {100.0, 9000.0}) CHECK(fehlerDb(hz, 48000, 22050) <= -120.0);
    // ueber der Sperre kommt nichts an: 23 kHz spiegelte sich bei 44,1 kHz auf 21,1 kHz
    double rest = 0.0;
    const std::vector<float> oben = resample(sinus(23000.0, 48000, 48000), 2, 48000, 44100);
    for (std::size_t i = oben.size() / 4; i < 3 * oben.size() / 4; ++i) rest = std::max(rest, std::abs(static_cast<double>(oben[i])));
    CHECK(20.0 * std::log10(rest / 0.5) <= -120.0);
    MESSAGE("groesster Fehler im Durchlass " << schlimmst << " dB, Rest von 23 kHz " << 20.0 * std::log10(rest / 0.5) << " dB");
}

TEST_CASE("InstrumentCore 34k-7d gestimmte Liste (ZK1 a)")
{
    // die Tafel des Umlauf-Filters ist eine Liste, die ein Werkzeug stimmt: hier ein Eintrag je Taste mit einer Zahl
    ParameterTable t = pruefTafel();
    ParameterSpec tafel;
    tafel.name = "loopTable";
    tafel.title = tafel.name;
    tafel.group = "Tone";
    tafel.art = ValueKind::List;
    tafel.rendering = Rendering::Dialog;
    tafel.fields.push_back(zahlAngabe("radius", "", 0.0, 1.0, 0.5));
    tafel.entriesMin = 1;
    tafel.entriesMax = 200;
    tafel.defaultValue = List{};  // leer vorgegeben wie eine gestimmte Kurve
    tafel.tuned = true;
    tafel.dependsOn = {"t60"};
    t.values.push_back(tafel);
    CHECK(checkTable(t).empty());

    // leer ist beim Richten ein Fehler (IK2-11 a), ein Eintrag genuegt
    Values w = defaults(t);
    std::vector<std::string> fehler = sanitizeValues(t, w);
    REQUIRE(fehler.size() == 1);
    CHECK(fehler.front() == "loopTable: tuned value empty");
    Values eintrag;
    eintrag.set("radius", 0.9);
    w.set("loopTable", List{{eintrag}});
    CHECK(sanitizeValues(t, w).empty());

    // Abdruck und Waechter wie bei einer Kurve: veraltet bis gemerkt, dann wieder bei einer Eingabe
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    w.rememberFingerprint("lengthTuned", inputsFingerprint(t, w, "lengthTuned"));
    w.rememberFingerprint("loopTable", inputsFingerprint(t, w, "loopTable"));
    CHECK(inputsFingerprint(t, w, "loopTable").size() == 64);
    CHECK(staleTunedValues(t, w).empty());
    w.set("t60", 1.5);
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    // die Liste selbst zaehlt nicht zu ihrem Abdruck (sie ist das Ergebnis), wohl aber zum Text
    const std::string vorher = inputsFingerprint(t, w, "loopTable");
    eintrag.set("radius", 0.8);
    w.set("loopTable", List{{eintrag}});
    CHECK(inputsFingerprint(t, w, "loopTable") == vorher);
    CHECK(valueAsText(*w.find("loopTable")) == "l1[{radius:d" + std::string("3fe999999999999a") + ";}]");

    // eine gestimmte Liste darf auch eine Vorgabe tragen
    ParameterTable mitVorgabe = t;
    mitVorgabe.values.back().defaultValue = List{{eintrag}};
    CHECK(checkTable(mitVorgabe).empty());
    // in den Feldern einer Liste ist nichts gestimmt
    ParameterTable innen = t;
    innen.values.back().fields.front().tuned = true;
    const std::vector<std::string> fi = checkTable(innen);
    CHECK(std::find(fi.begin(), fi.end(), "loopTable.radius: tuning inside a list") != fi.end());
    // eine gestimmte Zahl bleibt ein Fehler
    ParameterTable zahl = pruefTafel();
    for (ParameterSpec& a : zahl.values)
        if (a.name == "t60") a.tuned = true;
    const std::vector<std::string> fz = checkTable(zahl);
    CHECK(std::find(fz.begin(), fz.end(), "t60: a tuned value must be a curve or a list") != fz.end());
}
