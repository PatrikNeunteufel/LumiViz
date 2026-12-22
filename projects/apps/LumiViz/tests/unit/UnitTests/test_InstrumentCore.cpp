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

#include "InstrumentCore/Anschlag.hpp"
#include "InstrumentCore/Eigenzerlegung.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Handweg.hpp"
#include "InstrumentCore/Kurve.hpp"
#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/Parametertafel.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Pruefsumme.hpp"
#include "InstrumentCore/Tonauftrag.hpp"
#include "InstrumentCore/Tonkern.hpp"
#include "InstrumentCore/Umsetzer.hpp"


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

using namespace lumi::kern;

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

class Sinuskern final : public Tonkern
{
public:
    explicit Sinuskern(const Werte& w) : m_t60(w.zahl("t60")), m_bezug(w.zahl("outputReference")) {}

    [[nodiscard]] Frames nachklang(const Tonauftrag& auftrag, Frames hoechstens) const override
    {
        return std::min<Frames>(hoechstens, std::llround(m_t60 * auftrag.rate));
    }

    void rechne(const Tonauftrag& auftrag, std::vector<float>& ton, Innere* innere) const override
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        const Spur* expression = findeSpur(auftrag, spur::kExpression);
        std::vector<double> huelle(ton.size(), 0.0);
        for (const KettenNote& n : auftrag.noten)
            for (Frames f = n.beginn; f < auftrag.frames; ++f)
            {
                const double t = static_cast<double>(f - n.beginn) / auftrag.rate;
                const double e = expression != nullptr ? spurWert(*expression, f, 1.0) : 1.0;
                const double a = kRohAmplitude * anschlagFaktor(auftrag.stufe) * e * std::exp(-kLn1000 * t / m_t60);
                huelle[static_cast<std::size_t>(f)] += a;
                ton[static_cast<std::size_t>(f)] += static_cast<float>(a * std::sin(2.0 * std::numbers::pi * n.hz * t) / m_bezug);
            }
        if (innere != nullptr)
            for (const std::string& g : innere->gewuenscht)
                if (g == "envelope") innere->ergebnis.push_back(InnereGroesse{"envelope", "", huelle});
    }

private:
    double m_t60;
    double m_bezug;
};

ParameterAngabe zahlAngabe(std::string name, std::string gruppe, double von, double bis, double vorgabe, Belegkraft b = Belegkraft::Quelle)
{
    ParameterAngabe a;
    a.name = std::move(name);
    a.titel = a.name;
    a.gruppe = std::move(gruppe);
    a.art = WertArt::Zahl;
    a.darstellung = Darstellung::Regler;
    a.von = von;
    a.bis = bis;
    a.vorgabe = vorgabe;
    a.belegkraft = b;
    a.herkunft = "test";
    return a;
}

Parametertafel pruefTafel()
{
    Parametertafel t;
    t.kern = "testSine";
    t.titel = "Test sine";
    t.noteMin = 36;
    t.noteMax = 96;
    t.gruppen = {"Tone", "Voices", "Output"};

    t.werte.push_back(zahlAngabe("t60", "Tone", 0.05, 10.0, 1.0));
    t.werte.back().einheit = "s";

    ParameterAngabe form;
    form.name = "waveform";
    form.gruppe = "Tone";
    form.art = WertArt::Wahl;
    form.darstellung = Darstellung::Auswahl;
    form.wahlen = {"sine", "square"};
    form.vorgabe = std::string("sine");
    form.klangbestimmend = false;
    t.werte.push_back(form);

    ParameterAngabe hell;
    hell.name = "bright";
    hell.gruppe = "Tone";
    hell.art = WertArt::Schalter;
    hell.darstellung = Darstellung::Haken;
    hell.vorgabe = false;
    hell.klangbestimmend = false;
    t.werte.push_back(hell);

    ParameterAngabe gewicht;
    gewicht.name = "weight";
    gewicht.gruppe = "Tone";
    gewicht.art = WertArt::Kurve;
    gewicht.darstellung = Darstellung::Kurve;
    gewicht.skala = Skala::Logarithmisch;
    gewicht.von = 0.1;
    gewicht.bis = 10.0;
    gewicht.vorgabe = kurveAusPunkten({{36, 1.0}, {96, 2.0}}, Belegkraft::Quelle, "test p. 1");
    t.werte.push_back(gewicht);

    ParameterAngabe chor;
    chor.name = "chorus";
    chor.gruppe = "Voices";
    chor.art = WertArt::Liste;
    chor.darstellung = Darstellung::Dialog;
    chor.felder.push_back(zahlAngabe("detune", "", -50.0, 50.0, 0.0));
    chor.eintraegeMin = 1;
    chor.eintraegeMax = 3;
    Werte stimme;
    stimme.setze("detune", 0.0);
    chor.vorgabe = Liste{{stimme}};
    chor.klangbestimmend = false;
    t.werte.push_back(chor);

    ParameterAngabe laenge;
    laenge.name = "lengthTuned";
    laenge.gruppe = "Tone";
    laenge.art = WertArt::Kurve;
    laenge.darstellung = Darstellung::Kurve;
    laenge.von = 0.5;
    laenge.bis = 2.0;
    laenge.vorgabe = kurveKonstant(1.0, Belegkraft::Rechnung, "tuned", 36, 96);
    laenge.gestimmt = true;
    laenge.abhaengigVon = {"t60"};
    t.werte.push_back(laenge);

    ParameterAngabe bezug = zahlAngabe("outputReference", "Output", 1e-6, 1e6, 1.0, Belegkraft::Rechnung);
    bezug.klangbestimmend = false;
    t.werte.push_back(bezug);
    return t;
}

KernTyp pruefTyp()
{
    KernTyp typ;
    typ.tafel = pruefTafel();
    typ.auskunft.spuren = {std::string(spur::kExpression)};
    typ.auskunft.innere = {"envelope"};
    typ.erzeuge = [](const Werte& w) { return std::make_shared<const Sinuskern>(w); };
    return typ;
}

}  // namespace

TEST_CASE("InstrumentCore 34c Fft gegen die direkte DFT")
{
    const std::unique_ptr<Fft> direkt = direkteDft();
    CHECK(direkt->name() == "direct");
    CHECK(fft().name() == "pocketfft 4d865cb");
    REQUIRE(fftUmsetzungen().size() == 1);
    for (const std::size_t n : {1u, 2u, 7u, 8u, 15u, 16u, 64u, 100u})
    {
        CAPTURE(n);
        Zufall z{n};
        std::vector<double> x(n);
        for (double& v : x) v = z();
        std::vector<std::complex<double>> a(n / 2 + 1), b(n / 2 + 1);
        fft().vorwaerts(x, a);
        direkt->vorwaerts(x, b);
        for (std::size_t k = 0; k < a.size(); ++k) CHECK(std::abs(a[k] - b[k]) < 1e-12 * static_cast<double>(n));
        std::vector<double> zurueck(n);
        direkt->rueckwaerts(b, zurueck);
        for (std::size_t t = 0; t < n; ++t) CHECK(std::abs(zurueck[t] - x[t]) < 1e-12);
    }
    // ein zu kurzes Spektrum ist ein Fehler, nicht ein stiller Schreibzugriff
    std::vector<double> x(8, 1.0);
    std::vector<std::complex<double>> kurz(3);
    CHECK_THROWS_AS(fft().vorwaerts(x, kurz), std::invalid_argument);
    CHECK_THROWS_AS(direkt->vorwaerts(x, kurz), std::invalid_argument);
}

TEST_CASE("InstrumentCore 34c Eigenzerlegung meldet Entartung, bis 32")
{
    CHECK(kKleineMatrixMax == 32);
    // diagonal mit zwei gleichen Werten: entartet, Abstand 0
    KleineMatrix d(3);
    d(0, 0) = 1.0;
    d(1, 1) = 1.0;
    d(2, 2) = 2.0;
    const Eigenzerlegung zd = zerlegeKlein(d);
    CHECK(zd.entartet);
    CHECK(zd.kleinsterAbstand == 0.0);
    // eine allgemeine 20 × 20 (ueber der alten Grenze 16): A·v = λ·v
    const int n = 20;
    KleineMatrix a(n);
    Zufall z{2026};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) a(i, j) = std::complex<double>(z(), z());
    const Eigenzerlegung e = zerlegeKlein(a);
    REQUIRE(e.werte.size() == static_cast<std::size_t>(n));
    CHECK(e.vollstaendig);
    CHECK_FALSE(e.entartet);
    double groesse = 0.0;
    for (const auto& w : a.werte) groesse += std::norm(w);
    groesse = std::sqrt(groesse);
    double rest = 0.0;
    for (int m = 0; m < n; ++m)
        for (int i = 0; i < n; ++i)
        {
            std::complex<double> av = 0.0;
            for (int j = 0; j < n; ++j) av += a(i, j) * e.rechts(j, m);
            rest = std::max(rest, std::abs(av - e.werte[static_cast<std::size_t>(m)] * e.rechts(i, m)));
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
        const lumi::kern::SymmetrischeZerlegung z = lumi::kern::zerlegeSymmetrisch(n, a);
        REQUIRE(z.vollstaendig);
        REQUIRE(z.werte.size() == static_cast<std::size_t>(n));
        std::vector<double> soll;
        for (int k = 1; k <= n; ++k) soll.push_back(2.0 + 2.0 * std::cos(k * std::numbers::pi / (n + 1)));
        std::sort(soll.begin(), soll.end());
        double rest = 0.0, ortho = 0.0;
        for (int j = 0; j < n; ++j)
        {
            CHECK(z.werte[static_cast<std::size_t>(j)] == doctest::Approx(soll[static_cast<std::size_t>(j)]).epsilon(1e-12));
            if (j > 0) CHECK(z.werte[static_cast<std::size_t>(j)] >= z.werte[static_cast<std::size_t>(j - 1)]);
            for (int i = 0; i < n; ++i)
            {
                double av = 0.0;
                for (int k = 0; k < n; ++k) av += bei(a, i, k) * z.vektoren[static_cast<std::size_t>(k * n + j)];
                rest = std::max(rest, std::abs(av - z.werte[static_cast<std::size_t>(j)] * z.vektoren[static_cast<std::size_t>(i * n + j)]));
            }
            for (int m = 0; m < n; ++m)
            {
                double s = 0.0;
                for (int i = 0; i < n; ++i) s += z.vektoren[static_cast<std::size_t>(i * n + j)] * z.vektoren[static_cast<std::size_t>(i * n + m)];
                ortho = std::max(ortho, std::abs(s - (j == m ? 1.0 : 0.0)));
            }
        }
        CHECK(rest < 1e-12);
        CHECK(ortho < 1e-12);
    }
    // eine schon diagonale Matrix bleibt, wie sie ist (nur sortiert)
    const lumi::kern::SymmetrischeZerlegung d = lumi::kern::zerlegeSymmetrisch(3, {3.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 2.0});
    REQUIRE(d.vollstaendig);
    CHECK(d.werte == std::vector<double>{1.0, 2.0, 3.0});
    CHECK(d.vektoren == std::vector<double>{0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0});
}

TEST_CASE("InstrumentCore 34c Anschlagstufe")
{
    CHECK(anschlagStufe(1.0) == 0);
    CHECK(anschlagStufe(0.5) == -6);
    CHECK(anschlagStufe(0.0) == kAnschlagStufeMin);
    CHECK(anschlagStufe(1e-4) == kAnschlagStufeMin);
    CHECK(anschlagStufe(2.0) == 0);
    CHECK(anschlagFaktor(0) == 1.0);
    CHECK(anschlagFaktor(-20) == doctest::Approx(0.1).epsilon(1e-15));
    CHECK(anschlagFaktor(-100) == anschlagFaktor(kAnschlagStufeMin));
    for (const double laut : {0.9, 0.31, 0.07})
        CHECK(anschlagRest(laut, anschlagStufe(laut)) * anschlagFaktor(anschlagStufe(laut)) == doctest::Approx(laut).epsilon(1e-14));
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
    for (std::size_t ab = 0; ab < lang.size(); ab += 37) stueck.dazu(std::string_view(lang).substr(ab, 37));
    CHECK(stueck.fertig() == sha256(std::string_view(lang)));
    // der Abdruck eines Tons: die Bytes der floats in Little-Endian
    const std::vector<float> ton{1.0f, -0.5f};
    const std::uint8_t bytes[] = {0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0xbf};
    CHECK(abdruck(ton) == sha256(std::span<const std::uint8_t>(bytes, 8)));
}

TEST_CASE("InstrumentCore 34c Pool")
{
    CHECK(poolThreads() >= 1);
    CHECK(poolThreads() <= kPoolHoechstens);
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
    CHECK(poolHoechstens() == kPoolHoechstens);
    setzePoolHoechstens(2);
    CHECK(poolHoechstens() == 2);
    CHECK(poolThreads() <= 2);
    std::mutex schutz;
    std::set<std::thread::id> threads;
    parallelJe(64, [&](std::size_t) {
        const std::lock_guard<std::mutex> sperre(schutz);
        threads.insert(std::this_thread::get_id());
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }, 8);
    CHECK(threads.size() <= 2);
    setzePoolHoechstens(99);  // hoechstens kPoolHoechstens
    CHECK(poolHoechstens() == kPoolHoechstens);
    setzePoolHoechstens(0);
    CHECK(poolHoechstens() == kPoolHoechstens);
}

TEST_CASE("InstrumentCore 34c Kurve: Grenzen und Ersatz")
{
    // bis 34d lief hier ein Vergleich Bit fuer Bit gegen `Tastenkurve` der App; seit 34d rechnet der Fluegel mit
    // `Kurve` selbst, die Gleichheit belegt der Bezug der Hammer-Toene (test_LoopHammerTon, alle Toene Bit fuer Bit)
    // Grenzen und Ersatz
    Kurve leer;
    richteKurve(leer, 0.0, 1.0, kurveKonstant(0.5, Belegkraft::Quelle, "Ersatz"), 36, 96);
    CHECK(wertAn(leer, 60, Skala::Linear) == 0.5);
    CHECK(leer.herkunft == "Ersatz");
    Kurve weit = kurveAusPunkten({{0, -5.0}, {127, 5.0}});
    richteKurve(weit, 0.0, 1.0, Kurve{}, 36, 96);
    CHECK(weit.punkte.front().note == 36);
    CHECK(weit.punkte.back().note == 96);
    CHECK(weit.punkte.front().wert == 0.0);
    CHECK(weit.punkte.back().wert == 1.0);
    CHECK(kurveAlsText(kurveAusPunkten({{36, 1.0}, {96, 2.5}})) == "36:1 96:2.5");
}

TEST_CASE("InstrumentCore 34c Modal: eine Mode")
{
    const double rate = 48000.0;
    const double hz = 440.0;
    const double t60 = 0.5;
    const double masse = 0.01;
    const Mode m = modeAus(hz, t60, masse, 1.0, 1.0, 1.0);
    const std::vector<double> h = impulsantwort({m}, rate, 4800);
    REQUIRE(h.size() == 4800);
    // h(t) = 1/(m·ω_d) · e^(−σt) · sin(ω_d t), die Mode sieht den Stoss einen Schritt spaeter (Bank 2010 Gl. 10)
    const double sigma = sigmaAusT60(t60);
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
    CHECK(nachklangFrames({m}, rate, 60.0, 1'000'000) == doctest::Approx(t60 * rate).epsilon(1e-3));
    CHECK(nachklangFrames({m}, rate, 60.0, 1000) == 1000);
}

TEST_CASE("InstrumentCore 34c Tonauftrag")
{
    Spur s{std::string(spur::kExpression), {{100, 0.0}, {200, 1.0}}};
    CHECK(spurWert(s, 0, 0.7) == 0.0);
    CHECK(spurWert(s, 150, 0.7) == 0.5);
    CHECK(spurWert(s, 1000, 0.7) == 1.0);
    CHECK(spurWert(Spur{}, 5, 0.7) == 0.7);

    Tonauftrag a = einzelnote(60, 261.6, -6, 4800, 9600, 48000.0);
    CHECK(pruefeAuftrag(a).empty());
    a.spuren.push_back(s);
    CHECK(findeSpur(a, spur::kExpression) != nullptr);
    CHECK(findeSpur(a, spur::kPitch) == nullptr);
    a.spuren.push_back(s);  // doppelt
    a.stufe = 3;
    a.noten.push_back(KettenNote{-10, -20, 200, 0.0, Bindung::Neu});
    const std::vector<std::string> f = pruefeAuftrag(a);
    CHECK(f.size() == 6);  // Stufe; Note 1: ende, note, hz, Reihenfolge; Spur doppelt
}

TEST_CASE("InstrumentCore 34c Parametertafel: Pruefung und Vorgaben")
{
    const Parametertafel t = pruefTafel();
    CHECK(pruefeTafel(t).empty());
    const Werte v = vorgaben(t);
    REQUIRE(v.felder.size() == t.werte.size());
    CHECK(v.zahl("t60") == 1.0);
    CHECK(v.wahl("waveform") == "sine");
    CHECK_FALSE(v.schalter("bright"));
    CHECK(v.liste("chorus").eintraege.size() == 1);
    CHECK_THROWS_AS((void)v.zahl("waveform"), std::out_of_range);
    CHECK_THROWS_AS((void)v.zahl("fehlt"), std::out_of_range);
    CHECK(darstellungZu(WertArt::Liste) == Darstellung::Dialog);

    Parametertafel falsch = t;
    falsch.werte[0].gruppe = "Nirgends";             // Gruppe nicht gelistet
    falsch.werte[1].vorgabe = std::string("saw");    // Wahl nicht unter den Wahlen
    falsch.werte[2].darstellung = Darstellung::Regler;  // Schalter als Regler
    falsch.werte[3].vorgabe = 1.0;                   // Kurve mit Zahl als Vorgabe
    falsch.werte[5].abhaengigVon = {"gibtsNicht"};   // Abhaengigkeit fehlt
    falsch.werte.push_back(falsch.werte[0]);         // Name doppelt (und Gruppe)
    falsch.noteMin = 100;                            // Umfang verkehrt
    const std::vector<std::string> f = pruefeTafel(falsch);
    for (const char* teil : {"group not listed", "default not among the choices", "display does not fit", "default is not a curve",
                             "dependency unknown", "name twice", "key range invalid"})
    {
        CAPTURE(teil);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(teil) != std::string::npos; }));
    }
}

TEST_CASE("InstrumentCore 34c Parametertafel: Werte richten")
{
    const Parametertafel t = pruefTafel();
    Werte w = vorgaben(t);
    w.setze("t60", 99.0);                                                     // geklemmt
    w.setze("weight", kurveAusPunkten({{0, 50.0}, {127, 0.2}}, Belegkraft::Gemessen));  // Noten und Werte geklemmt
    std::vector<std::string> f = richteWerte(t, w);
    CHECK(f.empty());
    CHECK(w.zahl("t60") == 10.0);
    CHECK(w.kurve("weight").punkte.front().note == 36);
    CHECK(w.kurve("weight").punkte.front().wert == 10.0);
    CHECK(w.kurve("weight").belegkraft == Belegkraft::Gemessen);

    // fehlt, unbekannt, falsche Art, unbekannte Wahl, Liste zu lang, gestimmte Kurve leer
    Werte schlecht = vorgaben(t);
    schlecht.felder.erase(schlecht.felder.begin());  // t60 fehlt
    schlecht.setze("extra", 1.0);
    schlecht.setze("bright", 1.0);
    schlecht.setze("waveform", std::string("saw"));
    Werte stimme;
    stimme.setze("detune", 0.0);
    schlecht.setze("chorus", Liste{{stimme, stimme, stimme, stimme}});
    schlecht.setze("lengthTuned", Kurve{});
    f = richteWerte(t, schlecht);
    for (const char* teil : {"t60: missing", "extra: unknown", "bright: is not a switch", "unknown choice saw", "4 entries",
                             "lengthTuned: tuned value empty"})
    {
        CAPTURE(teil);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(teil) != std::string::npos; }));
    }
    CHECK(f.size() == 6);
    // ein Wert mit Fehler bleibt, wie er ist; ein unbekannter faellt weg; ein fehlender wird nicht ersetzt
    CHECK(schlecht.wahl("waveform") == "saw");
    CHECK(schlecht.finde("extra") == nullptr);
    CHECK(schlecht.finde("t60") == nullptr);
    // die Reihenfolge der Tafel
    const Werte vorgabe = vorgaben(t);
    Werte umgekehrt;
    for (auto it = vorgabe.felder.rbegin(); it != vorgabe.felder.rend(); ++it) umgekehrt.setze(it->first, it->second);
    CHECK(richteWerte(t, umgekehrt).empty());
    CHECK(umgekehrt == vorgabe);
}

TEST_CASE("InstrumentCore 34c Parametertafel: gestimmte Werte und ungemessen")
{
    const Parametertafel t = pruefTafel();
    Werte w = vorgaben(t);
    // ohne gemerkten Abdruck: veraltet
    CHECK(veralteteGestimmte(t, w) == std::vector<std::string>{"lengthTuned"});
    const std::string abdruck = eingabenAbdruck(t, w, "lengthTuned");
    CHECK(abdruck.size() == 64);
    CHECK(eingabenAbdruck(t, w, "t60").empty());  // kein gestimmter Wert
    w.merkeAbdruck("lengthTuned", abdruck);
    CHECK(veralteteGestimmte(t, w).empty());
    // eine Aenderung ausserhalb der Abhaengigkeiten aendert nichts ...
    w.setze("weight", kurveKonstant(3.0, Belegkraft::Quelle, "", 36, 96));
    CHECK(veralteteGestimmte(t, w).empty());
    // ... eine an `t60` macht ihn veraltet, auch im letzten Bit
    w.setze("t60", std::nextafter(1.0, 2.0));
    CHECK(veralteteGestimmte(t, w) == std::vector<std::string>{"lengthTuned"});
    // eine neue Fassung der Rechnung ebenso
    Parametertafel neu = t;
    neu.rechenFassung = 2;
    w.setze("t60", 1.0);
    CHECK(eingabenAbdruck(neu, w, "lengthTuned") != abdruck);
    CHECK(eingabenAbdruck(t, w, "lengthTuned") == abdruck);

    // ungemessen, bis jeder klangbestimmende Wert gemessen ist
    CHECK(ungemessen(t, w));
    Parametertafel gemessen = t;
    for (ParameterAngabe& a : gemessen.werte) a.belegkraft = Belegkraft::Gemessen;
    w.setze("weight", kurveKonstant(3.0, Belegkraft::Gemessen, "Messung", 36, 96));
    CHECK(ungemessen(gemessen, w));  // die gestimmte Kurve traegt Rechnung
    Kurve gestimmt = w.kurve("lengthTuned");
    gestimmt.belegkraft = Belegkraft::Gemessen;
    w.setze("lengthTuned", gestimmt);
    CHECK_FALSE(ungemessen(gemessen, w));

    for (const Belegkraft b : {Belegkraft::Quelle, Belegkraft::Rechnung, Belegkraft::Gemessen, Belegkraft::Offen})
    {
        Belegkraft zurueck = Belegkraft::Offen;
        REQUIRE(belegkraftAusName(belegkraftName(b), zurueck));
        CHECK(zurueck == b);
    }
    Belegkraft x = Belegkraft::Quelle;
    CHECK_FALSE(belegkraftAusName("guessed", x));
    CHECK(wertAlsText(1.0) == "d3ff0000000000000");
}

namespace
{

ParameterAngabe tasteAngabe(std::string name, std::int64_t vorgabe)
{
    ParameterAngabe a;
    a.name = std::move(name);
    a.titel = a.name;
    a.gruppe = "Keys";
    a.art = WertArt::Ganzzahl;
    a.darstellung = Darstellung::Regler;
    a.einheit = "MIDI";
    a.von = kNoteMin;
    a.bis = kNoteMax;
    a.vorgabe = vorgabe;
    a.klangbestimmend = false;
    return a;
}

/// Eine Tafel fuer viele Instrumente (KS1 a): moeglich 21–108, das Instrument traegt seinen Umfang.
Parametertafel vieleTafel()
{
    Parametertafel t;
    t.kern = "testMany";
    t.titel = "Test many";
    t.noteMin = kNoteMin;
    t.noteMax = kNoteMax;
    t.gruppen = {"Keys", "Tone"};
    t.werte.push_back(tasteAngabe("noteMin", 48));
    t.werte.push_back(tasteAngabe("noteMax", 72));
    ParameterAngabe k;
    k.name = "weight";
    k.titel = k.name;
    k.gruppe = "Tone";
    k.art = WertArt::Kurve;
    k.darstellung = Darstellung::Kurve;
    k.von = 0.1;
    k.bis = 10.0;
    k.vorgabe = kurveAusPunkten({{48, 1.0}, {72, 2.0}}, Belegkraft::Quelle, "test");
    t.werte.push_back(k);
    t.umfangVon = "noteMin";
    t.umfangBis = "noteMax";
    return t;
}

}  // namespace

TEST_CASE("InstrumentCore 34g Tastenumfang je Instrument (KS1 a)")
{
    const Parametertafel t = vieleTafel();
    CHECK(pruefeTafel(t).empty());
    // ohne Namen gilt der Umfang der Tafel (der Fluegel bleibt, wie er ist)
    CHECK(tastenumfang(pruefTafel(), vorgaben(pruefTafel())) == std::pair<int, int>{36, 96});
    CHECK(tastenumfang(t, Werte{}) == std::pair<int, int>{kNoteMin, kNoteMax});

    Werte w = vorgaben(t);
    CHECK(tastenumfang(t, w) == std::pair<int, int>{48, 72});
    // KL4-1 a (S181): die Kurven richten sich nur nach dem Umfang der Tafel — der Umfang des Instruments verschiebt
    // keine Stuetzpunkte, ein Wert in ihm bleibt Bit fuer Bit der der ungerichteten Kurve
    w.setze("noteMin", std::int64_t{60});
    const Kurve breit = kurveAusPunkten({{40, 1.0}, {50, 1.5}, {100, 3.0}}, Belegkraft::Quelle, "test");
    w.setze("weight", breit);
    CHECK(richteWerte(t, w).empty());
    const Kurve& k = w.kurve("weight");
    CHECK(k.punkte == breit.punkte);
    for (int n = 60; n <= 72; ++n) CHECK(wertAn(k, n, Skala::Linear) == wertAn(breit, n, Skala::Linear));
    // nur ausserhalb der Tafel geklemmt
    w.setze("weight", kurveAusPunkten({{-5, 1.0}, {200, 3.0}}, Belegkraft::Quelle, "test"));
    CHECK(richteWerte(t, w).empty());
    CHECK(w.kurve("weight").punkte == std::vector<NotenWert>{{kNoteMin, 1.0}, {kNoteMax, 3.0}});
    // eine leere Kurve bekommt die Vorgabe der Tafel, mit Herkunft und Quellen (34g); ein zweites Richten aendert nichts
    Werte leer = w;
    Kurve ohne;
    leer.setze("weight", ohne);
    REQUIRE(richteWerte(t, leer).empty());
    CHECK(leer.kurve("weight").punkte == std::vector<NotenWert>{{48, 1.0}, {72, 2.0}});
    CHECK(leer.kurve("weight").herkunft == "test");
    const Werte einmal = leer;
    CHECK(richteWerte(t, leer).empty());
    CHECK(leer == einmal);
    // die Probe des Bezugs an der Mitte des Instruments
    const Tonauftrag p = bezugsProbe(t, w);
    REQUIRE(p.noten.size() == 1);
    CHECK(p.noten.front().note == 66);
    CHECK(bezugsProbe(t).noten.front().note == (kNoteMin + kNoteMax) / 2);
    // ausserhalb der Tafel geklemmt; verkehrt: Fehler, gerichtet auf den der Tafel
    w.setze("noteMax", std::int64_t{200});
    CHECK(tastenumfang(t, w) == std::pair<int, int>{60, kNoteMax});
    w.setze("noteMin", std::int64_t{80});
    w.setze("noteMax", std::int64_t{70});
    CHECK(tastenumfang(t, w) == std::pair<int, int>{kNoteMin, kNoteMax});
    const std::vector<std::string> f = richteWerte(t, w);
    REQUIRE(f.size() == 1);
    CHECK(f.front().find("reversed") != std::string::npos);

    // die Tafel prueft die Namen
    Parametertafel einer = t;
    einer.umfangBis.clear();
    CHECK_FALSE(pruefeTafel(einer).empty());
    Parametertafel keineGanzzahl = t;
    keineGanzzahl.umfangVon = "weight";
    CHECK_FALSE(pruefeTafel(keineGanzzahl).empty());
    Parametertafel verkehrt = t;
    verkehrt.werte[0].vorgabe = std::int64_t{80};
    CHECK_FALSE(pruefeTafel(verkehrt).empty());
    Parametertafel aussen = t;
    aussen.noteMin = 50;
    CHECK_FALSE(pruefeTafel(aussen).empty());
}

TEST_CASE("InstrumentCore 34g gestimmte Werte in Reihenfolge (KS2 a)")
{
    Parametertafel t = pruefTafel();
    t.bezugWert = "outputReference";
    // ein zweiter gestimmter Wert nach `lengthTuned`, ohne genannte Abhaengigkeiten: er haengt an allem davor
    ParameterAngabe zweit = t.werte[5];
    REQUIRE(zweit.name == "lengthTuned");
    zweit.name = "windowTuned";
    zweit.abhaengigVon.clear();
    t.werte.insert(t.werte.begin() + 6, zweit);
    CHECK(pruefeTafel(t).empty());

    Werte w = vorgaben(t);
    const std::string a1 = eingabenAbdruck(t, w, "lengthTuned");
    const std::string b1 = eingabenAbdruck(t, w, "windowTuned");
    // aendert sich der fruehere gestimmte Wert, veraltet der spaetere mit — der fruehere nicht durch den spaeteren
    w.setze("lengthTuned", kurveKonstant(1.5, Belegkraft::Rechnung, "tuned", 36, 96));
    CHECK(eingabenAbdruck(t, w, "lengthTuned") == a1);
    CHECK(eingabenAbdruck(t, w, "windowTuned") != b1);
    const std::string b2 = eingabenAbdruck(t, w, "windowTuned");
    w.setze("windowTuned", kurveKonstant(0.7, Belegkraft::Rechnung, "tuned", 36, 96));
    CHECK(eingabenAbdruck(t, w, "lengthTuned") == a1);
    CHECK(eingabenAbdruck(t, w, "windowTuned") == b2);
    // der Bezug zaehlt weiter nicht
    w.setze("outputReference", 3.0);
    CHECK(eingabenAbdruck(t, w, "windowTuned") == b2);

    // eine Abhaengigkeit auf einen gestimmten Wert nur, wenn er davor steht
    Parametertafel genannt = t;
    genannt.werte[6].abhaengigVon = {"lengthTuned", "t60"};
    CHECK(pruefeTafel(genannt).empty());
    Parametertafel spaeter = t;
    spaeter.werte[5].abhaengigVon = {"windowTuned"};
    CHECK_FALSE(pruefeTafel(spaeter).empty());
    Parametertafel selbst = t;
    selbst.werte[5].abhaengigVon = {"lengthTuned"};
    CHECK_FALSE(pruefeTafel(selbst).empty());
}

TEST_CASE("InstrumentCore 34c Fabrik und normiere")
{
    // die eingebauten Kerne stehen in InstrumentModels (BK1 a, test_InstrumentModels.cpp)
    Fabrik fabrik;
    CHECK(fabrik.registriere(pruefTyp()).empty());
    CHECK_FALSE(fabrik.registriere(pruefTyp()).empty());  // doppelt
    KernTyp ohne = pruefTyp();
    ohne.tafel.kern = "other";
    ohne.erzeuge = nullptr;
    CHECK_FALSE(fabrik.registriere(ohne).empty());
    CHECK(fabrik.namen() == std::vector<std::string>{"testSine"});
    REQUIRE(fabrik.typ("testSine") != nullptr);
    CHECK(fabrik.typ("testSine")->auskunft.rechenweg == Rechenweg::Note);

    std::vector<std::string> fehler;
    CHECK(fabrik.erzeuge("nope", Werte{}, &fehler) == nullptr);
    CHECK(fehler.size() == 1);
    fehler.clear();
    CHECK(fabrik.erzeuge("testSine", Werte{}, &fehler) == nullptr);  // jeder Wert fehlt
    CHECK(fehler.size() == pruefTafel().werte.size());

    const Werte v = vorgaben(pruefTafel());
    const std::shared_ptr<const Tonkern> k = fabrik.erzeuge("testSine", v);
    REQUIRE(k);
    const Tonauftrag probe = einzelnote(66, 440.0, 0, 24000, 24000, 48000.0);
    CHECK(k->nachklang(probe, 1'000'000) == 48000);
    std::vector<float> ton;
    Innere innere;
    innere.gewuenscht = {"envelope", "unknown"};
    k->rechne(probe, ton, &innere);
    CHECK(ton.size() == 24000);
    REQUIRE(innere.ergebnis.size() == 1);
    CHECK(innere.ergebnis[0].werte.front() == doctest::Approx(kRohAmplitude));

    // normiere findet den Bezug, mit dem die Spitze 0,5 ist (roh knapp unter 2: die erste Spitze liegt nach dem Abklingen
    // eines Viertels einer Schwingung)
    const double bezug = normiere(fabrik, "testSine", v, "outputReference", probe, 2);
    CHECK(bezug == doctest::Approx(kRohAmplitude / kNormSpitze).epsilon(0.01));
    Werte mit = v;
    mit.setze("outputReference", bezug);
    fabrik.erzeuge("testSine", mit)->rechne(probe, ton);
    double spitze = 0.0;
    for (const float x : ton) spitze = std::max(spitze, static_cast<double>(std::abs(x)));
    CHECK(spitze == doctest::Approx(kNormSpitze).epsilon(1e-6));
    fehler.clear();
    CHECK(normiere(fabrik, "testSine", v, "waveform", probe, 1, &fehler) == 0.0);
    CHECK(fehler.size() == 1);
}

// --- 34k-7b: Saite und Bund, der Koerper am Steg, die Kraft je Stegpunkt ------------------------------------------------

namespace
{
/// Ein kleiner Steg: drei Moden, zwei Stegpunkte, ein statistischer Teil.
Steg pruefSteg()
{
    Steg s;
    s.moden = {{100.0, 0.02, 0.0}, {250.0, 0.015, 30.0}, {400.0, 0.01, -90.0}};
    s.punkte = {{40, {0.5, -0.2, 0.1}, 0.3}, {45, {0.4, 0.3, -0.05}, 0.25}};
    s.dichte = {5000.0, 20000.0, 0.02, 1e-6};
    return s;
}

/// Ein Kern, der den Steg liest: je Note eine Kraft am Stegpunkt ihrer Taste, so gross wie der Formwert der ersten Mode.
class Stegkern final : public Tonkern
{
public:
    [[nodiscard]] Frames nachklang(const Tonauftrag&, Frames) const override { return 0; }
    void rechne(const Tonauftrag& auftrag, std::vector<float>& ton, Innere*) const override
    {
        ton.assign(static_cast<std::size_t>(auftrag.frames), 0.0f);
    }
    void rechneAmSteg(const Tonauftrag& auftrag, std::vector<Stegkraft>& kraefte, Innere*) const override
    {
        kraefte.clear();
        for (const KettenNote& n : auftrag.noten)
        {
            const Steg::Punkt* p = auftrag.steg ? auftrag.steg->punktZu(n.note) : nullptr;
            if (p == nullptr) continue;
            kraefte.push_back(Stegkraft{p->taste, std::vector<float>(static_cast<std::size_t>(auftrag.frames),
                                                                    static_cast<float>(p->form.front()))});
        }
    }
};
}  // namespace

TEST_CASE("InstrumentCore 34k-7b Saite und Bund in der Note (ZK2 a)")
{
    Tonauftrag a = einzelnote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.noten.size() == 1);
    CHECK(a.noten[0].saite == -1);  // ohne Angabe
    CHECK(a.noten[0].bund == -1);
    CHECK(a.steg == nullptr);
    CHECK(pruefeAuftrag(a).empty());

    a.noten[0].saite = 4;
    a.noten[0].bund = 0;  // leer
    CHECK(pruefeAuftrag(a).empty());
    a.noten[0].bund = 7;
    CHECK(pruefeAuftrag(a).empty());
    KettenNote b = a.noten[0];
    CHECK(b == a.noten[0]);
    b.bund = 8;
    CHECK_FALSE(b == a.noten[0]);  // der Bund gehoert zum Vergleich

    a.noten[0].saite = -1;  // Bund ohne Saite
    CHECK(pruefeAuftrag(a).size() == 1);
    a.noten[0].saite = -2;
    a.noten[0].bund = -3;
    CHECK(pruefeAuftrag(a).size() == 2);
}

TEST_CASE("InstrumentCore 34k-8c Bindung der Note und Weg der Hand (ZG3 b)")
{
    // die Bindung: ohne Angabe neu; gebunden erst ab der zweiten Note
    Tonauftrag a = einzelnote(64, 329.6, 0, 4800, 9600, 48000.0);
    CHECK(a.noten[0].bindung == Bindung::Neu);
    a.noten.push_back(KettenNote{4800, 9600, 66, 370.0, Bindung::Slide});
    CHECK(pruefeAuftrag(a).empty());
    a.noten[1].bindung = Bindung::Legato;
    CHECK(pruefeAuftrag(a).empty());
    a.noten[0].bindung = Bindung::Legato;  // die erste kann nicht gebunden sein
    CHECK(pruefeAuftrag(a).size() == 1);
    a.noten[0].bindung = Bindung::Neu;
    a.noten[1].bindung = Bindung::Weich;  // seit 0.23.0 (34m-10h-2, BH1 a)
    CHECK(pruefeAuftrag(a).empty());
    a.noten[0].bindung = static_cast<Bindung>(4);  // unbekannt
    CHECK(pruefeAuftrag(a).size() == 1);
    CHECK(std::string(spur::kBend) == "bend");
    // seit 0.22.0 (34m-10h-1) die eigene Stufe der Note: ohne Angabe die des Auftrags, sonst im Bereich der Anschlagstufe
    a = einzelnote(64, 329.6, -6, 4800, 9600, 48000.0);
    CHECK_FALSE(a.noten[0].stufe.has_value());
    KettenNote lauter = a.noten[0];
    lauter.stufe = 0;
    CHECK_FALSE(lauter == a.noten[0]);
    a.noten[0].stufe = -40;
    CHECK(pruefeAuftrag(a).empty());
    a.noten[0].stufe = 1;
    CHECK(pruefeAuftrag(a).size() == 1);
    a.noten[0].stufe = -41;
    CHECK(pruefeAuftrag(a).size() == 1);

    // der Weg der Hand (aus der App, Stufe 25c): Legato springt am Frame, Slide gleitet 20 ms je Halbton, mit Buenden stufig
    const double rate = 48000.0;
    const Handweg legato(rate, 60, {HandWechsel{4800, 62, false}}, {}, false, 20.0);
    CHECK(legato.tonBei(4799) == 60.0);
    CHECK(legato.tonBei(4800) == 62.0);
    CHECK_FALSE(legato.fest());
    const Handweg slide(rate, 60, {HandWechsel{4800, 62, true}}, {}, false, 20.0);
    REQUIRE(slide.abschnitte().size() == 1);
    CHECK(slide.abschnitte()[0].start == 4800 - 1920);  // 2 Halbtoene · 20 ms
    CHECK(slide.tonBei(4800 - 1920 + 100) == 60.0);     // auf dem Bund gehalten (43 %)
    CHECK(slide.tonBei(4800) == 62.0);
    const Handweg glatt(rate, 60, {HandWechsel{4800, 62, true}}, {}, true, 20.0);
    CHECK(glatt.tonBei(4800 - 960) == doctest::Approx(61.0));  // ohne Buende linear
    CHECK(Handweg(rate, 60, {HandWechsel{9600, 62, true}}, {}, false, 1000.0).abschnitte()[0].start == 9600 - 2 * 2880);  // auf 60 ms
    // Bend und Vibrato
    Handweg bend(rate, 60, {}, {{0, 0.0}, {4800, 2.0}}, false, 20.0);
    CHECK(bend.biegungBei(2400) == doctest::Approx(1.0));
    CHECK(bend.halbtoeneBei(4800) == doctest::Approx(2.0));
    CHECK(bend.verhaeltnis(4800) == doctest::Approx(std::exp2(2.0 / 12.0)));
    bend.setzeSpuren(rate, {}, {{0, 50.0}}, 5.0, 0.0);
    CHECK(bend.fuehrtVibrato());
    CHECK(bend.spurBei(2400) == doctest::Approx(0.5 * std::sin(2.0 * std::numbers::pi * 5.0 * 2400.0 / rate)));
    CHECK(Handweg(rate, 60, {}, {}, false, 20.0).fest());
}

TEST_CASE("InstrumentCore 34k-8b Spielweise der Note und Saitensatz des Kerns (ZG2 a)")
{
    // ohne Angabe: Down, nicht gedaempft, gezupft, Teilton 1 — wie bis 0.11.0
    Tonauftrag a = einzelnote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.noten.size() == 1);
    CHECK(a.noten[0].richtung == Anschlagrichtung::Ab);
    CHECK_FALSE(a.noten[0].gedaempft);
    CHECK_FALSE(a.noten[0].getippt);
    CHECK(a.noten[0].teilton == 1);
    CHECK(pruefeAuftrag(a).empty());

    // jedes Feld gehoert zum Vergleich
    KettenNote b = a.noten[0];
    b.richtung = Anschlagrichtung::Auf;
    CHECK_FALSE(b == a.noten[0]);
    b = a.noten[0];
    b.gedaempft = true;
    CHECK_FALSE(b == a.noten[0]);
    b = a.noten[0];
    b.getippt = true;
    CHECK_FALSE(b == a.noten[0]);
    b = a.noten[0];
    b.teilton = 2;
    CHECK_FALSE(b == a.noten[0]);

    // gueltig: Up, gedaempft, getippt, Teilton bis zur Grenze
    a.noten[0].richtung = Anschlagrichtung::Auf;
    a.noten[0].gedaempft = true;
    a.noten[0].getippt = true;
    a.noten[0].teilton = kFlageolettTeiltonMax;
    CHECK(pruefeAuftrag(a).empty());
    // ungueltig: Teilton unter 1 und ueber der Grenze, eine unbekannte Richtung
    a.noten[0].teilton = 0;
    CHECK(pruefeAuftrag(a).size() == 1);
    a.noten[0].teilton = kFlageolettTeiltonMax + 1;
    a.noten[0].richtung = static_cast<Anschlagrichtung>(2);
    CHECK(pruefeAuftrag(a).size() == 2);

    // der Saitensatz: Auskunft und `saitensatzAus` gehoeren zusammen
    CHECK_FALSE(KernSaitensatz{}.istSaitensatz());
    KernTyp ohne = pruefTyp();
    CHECK_FALSE(ohne.auskunft.saitensatz);
    CHECK_FALSE(ohne.saitensatzAus);
    KernTyp angekuendigt = pruefTyp();
    angekuendigt.auskunft.saitensatz = true;  // ohne Funktion
    CHECK(Fabrik{}.registriere(angekuendigt).size() == 1);
    KernTyp stumm = pruefTyp();
    stumm.saitensatzAus = [](const Werte&) { return KernSaitensatz{}; };  // Funktion ohne Auskunft
    CHECK(Fabrik{}.registriere(stumm).size() == 1);
    KernTyp mit = pruefTyp();
    mit.auskunft.saitensatz = true;
    mit.saitensatzAus = [](const Werte&) { return KernSaitensatz{{40, 45, 50}, 0.65, 19, false}; };
    Fabrik fabrik;
    REQUIRE(fabrik.registriere(mit).empty());
    const KernSaitensatz s = fabrik.typ("testSine")->saitensatzAus(vorgaben(pruefTafel()));
    CHECK(s.istSaitensatz());
    CHECK(s.leer == std::vector<int>{40, 45, 50});
    CHECK(s.mensur == 0.65);
    CHECK(s.buende == 19);
    CHECK_FALSE(s.bundlos);
}

TEST_CASE("InstrumentCore 34k-7b der Koerper am Steg")
{
    const Steg s = pruefSteg();
    CHECK(pruefeSteg(s).empty());
    REQUIRE(s.punktZu(45) != nullptr);
    CHECK(s.punktZu(45)->form[1] == 0.3);
    CHECK(s.punktZu(44) == nullptr);  // genau gesucht, kein naechster Punkt (KQ22 a)

    // die Dichte nur im Band
    CHECK(s.dichte.bei(4999.0) == 0.0);
    CHECK(s.dichte.bei(5000.0) == 0.02);
    CHECK(s.dichte.bei(15000.0) == doctest::Approx(0.02 + 1e-6 * 10000.0));
    CHECK(s.dichte.bei(20000.0) == 0.0);
    CHECK(Steg::Dichte{}.bei(1000.0) == 0.0);  // keiner

    Steg falsch = s;
    falsch.moden[0].hz = 0.0;              // Frequenz
    falsch.moden[1].verlust = -0.1;        // Verlust
    falsch.moden[2].winkelGrad = 91.0;     // Winkel
    falsch.moden[2].hz = 90.0;             // nicht aufsteigend
    falsch.punkte[1].taste = 40;           // doppelt
    falsch.punkte[0].form.pop_back();      // zu wenige Formwerte
    falsch.punkte[1].streuung = -1.0;      // Streuung
    falsch.dichte.bisHz = 1000.0;          // Band leer
    CHECK(pruefeSteg(falsch).size() == 8);

    // S304 (RG1 a): dieselbe Taste auf einem zweiten Steg ist ein eigener Punkt; auf demselben Steg bleibt sie doppelt
    Steg zwei = s;
    zwei.punkte.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(pruefeSteg(zwei).empty());
    REQUIRE(zwei.punktZu(45, 1) != nullptr);
    CHECK(zwei.punktZu(45, 1)->form[1] == 0.2);
    CHECK(zwei.punktZu(45)->form[1] == 0.3);
    CHECK(zwei.punktZu(40, 1) == nullptr);
    zwei.punkte.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(pruefeSteg(zwei).size() == 1);

    // im Auftrag mit „steg: “ davor
    Tonauftrag a = einzelnote(40, 82.4, 0, 4800, 9600, 48000.0);
    a.steg = std::make_shared<const Steg>(s);
    CHECK(pruefeAuftrag(a).empty());
    a.steg = std::make_shared<const Steg>(falsch);
    const std::vector<std::string> f = pruefeAuftrag(a);
    REQUIRE(f.size() == 8);
    for (const std::string& t : f) CHECK(t.rfind("steg: ", 0) == 0);
}

TEST_CASE("InstrumentCore 34k-7b Kraft je Stegpunkt")
{
    // die Vorgabe: ein Kern ohne Steg gibt den fertigen Ton als eine Kraft ohne Stegpunkt, Bit fuer Bit wie `rechne`
    Fabrik fabrik;
    REQUIRE(fabrik.registriere(pruefTyp()).empty());
    CHECK_FALSE(fabrik.typ("testSine")->auskunft.stegImAuftrag);
    const std::shared_ptr<const Tonkern> k = fabrik.erzeuge("testSine", vorgaben(pruefTafel()));
    REQUIRE(k);
    Tonauftrag probe = einzelnote(66, 440.0, -6, 24000, 24000, 48000.0);
    std::vector<float> ton;
    k->rechne(probe, ton);
    std::vector<Stegkraft> kraefte{Stegkraft{7, {1.0f}}, Stegkraft{}};  // wird ersetzt
    Innere innere;
    innere.gewuenscht = {"envelope"};
    k->rechneAmSteg(probe, kraefte, &innere);
    REQUIRE(kraefte.size() == 1);
    CHECK(kraefte[0].taste == -1);
    CHECK(kraefte[0].kraft == ton);
    CHECK(innere.ergebnis.size() == 1);  // innere Groessen gehen durch

    // ein Steg im Auftrag aendert an einem Kern, der ihn nicht liest, nichts
    probe.steg = std::make_shared<const Steg>(pruefSteg());
    k->rechneAmSteg(probe, kraefte);
    REQUIRE(kraefte.size() == 1);
    CHECK(kraefte[0].kraft == ton);

    // ein Kern mit Steg: je Note die Kraft an ihrem Stegpunkt; eine Taste ohne Punkt gibt keine
    const Stegkern stegkern;
    const Tonkern& sk = stegkern;  // ueber die Schnittstelle, wie die App ihn ruft
    Tonauftrag zwei = einzelnote(40, 82.4, 0, 480, 960, 48000.0);
    zwei.noten.push_back(KettenNote{0, 480, 45, 110.0, Bindung::Neu});
    zwei.noten.push_back(KettenNote{0, 480, 50, 146.8, Bindung::Neu});
    zwei.steg = std::make_shared<const Steg>(pruefSteg());
    CHECK(pruefeAuftrag(zwei).empty());
    sk.rechneAmSteg(zwei, kraefte);
    REQUIRE(kraefte.size() == 2);
    CHECK(kraefte[0].taste == 40);
    CHECK(kraefte[1].taste == 45);
    CHECK(kraefte[1].kraft.size() == 960);
    CHECK(kraefte[1].kraft.front() == 0.4f);
}

TEST_CASE("InstrumentCore 34k-7e Umsetzer der Rate (RU1 a)")
{
    using lumi::kern::setzeUm;
    using lumi::kern::umgesetzteFrames;
    CHECK(umgesetzteFrames(48000, 48000, 44100) == 44100u);
    CHECK(umgesetzteFrames(1, 48000, 44100) == 1u);
    CHECK(umgesetzteFrames(0, 48000, 44100) == 0u);
    CHECK(setzeUm(std::vector<float>{}, 2, 48000, 44100).empty());
    const std::vector<float> gleich{0.5f, -0.25f, 0.125f, 1.0f};
    CHECK(setzeUm(gleich, 2, 48000, 48000) == gleich);
    CHECK_THROWS_AS(setzeUm(gleich, 0, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(setzeUm(gleich, 3, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(setzeUm(gleich, 2, 0, 44100), std::invalid_argument);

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
        const std::vector<float> y = setzeUm(sinus(hz, von, static_cast<std::size_t>(von)), 2, von, nach);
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
    const std::vector<float> oben = setzeUm(sinus(23000.0, 48000, 48000), 2, 48000, 44100);
    for (std::size_t i = oben.size() / 4; i < 3 * oben.size() / 4; ++i) rest = std::max(rest, std::abs(static_cast<double>(oben[i])));
    CHECK(20.0 * std::log10(rest / 0.5) <= -120.0);
    MESSAGE("groesster Fehler im Durchlass " << schlimmst << " dB, Rest von 23 kHz " << 20.0 * std::log10(rest / 0.5) << " dB");
}

TEST_CASE("InstrumentCore 34k-7d gestimmte Liste (ZK1 a)")
{
    // die Tafel des Umlauf-Filters ist eine Liste, die ein Werkzeug stimmt: hier ein Eintrag je Taste mit einer Zahl
    Parametertafel t = pruefTafel();
    ParameterAngabe tafel;
    tafel.name = "loopTable";
    tafel.titel = tafel.name;
    tafel.gruppe = "Tone";
    tafel.art = WertArt::Liste;
    tafel.darstellung = Darstellung::Dialog;
    tafel.felder.push_back(zahlAngabe("radius", "", 0.0, 1.0, 0.5));
    tafel.eintraegeMin = 1;
    tafel.eintraegeMax = 200;
    tafel.vorgabe = Liste{};  // leer vorgegeben wie eine gestimmte Kurve
    tafel.gestimmt = true;
    tafel.abhaengigVon = {"t60"};
    t.werte.push_back(tafel);
    CHECK(pruefeTafel(t).empty());

    // leer ist beim Richten ein Fehler (IK2-11 a), ein Eintrag genuegt
    Werte w = vorgaben(t);
    std::vector<std::string> fehler = richteWerte(t, w);
    REQUIRE(fehler.size() == 1);
    CHECK(fehler.front() == "loopTable: tuned value empty");
    Werte eintrag;
    eintrag.setze("radius", 0.9);
    w.setze("loopTable", Liste{{eintrag}});
    CHECK(richteWerte(t, w).empty());

    // Abdruck und Waechter wie bei einer Kurve: veraltet bis gemerkt, dann wieder bei einer Eingabe
    CHECK(veralteteGestimmte(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    w.merkeAbdruck("lengthTuned", eingabenAbdruck(t, w, "lengthTuned"));
    w.merkeAbdruck("loopTable", eingabenAbdruck(t, w, "loopTable"));
    CHECK(eingabenAbdruck(t, w, "loopTable").size() == 64);
    CHECK(veralteteGestimmte(t, w).empty());
    w.setze("t60", 1.5);
    CHECK(veralteteGestimmte(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    // die Liste selbst zaehlt nicht zu ihrem Abdruck (sie ist das Ergebnis), wohl aber zum Text
    const std::string vorher = eingabenAbdruck(t, w, "loopTable");
    eintrag.setze("radius", 0.8);
    w.setze("loopTable", Liste{{eintrag}});
    CHECK(eingabenAbdruck(t, w, "loopTable") == vorher);
    CHECK(wertAlsText(*w.finde("loopTable")) == "l1[{radius:d" + std::string("3fe999999999999a") + ";}]");

    // eine gestimmte Liste darf auch eine Vorgabe tragen
    Parametertafel mitVorgabe = t;
    mitVorgabe.werte.back().vorgabe = Liste{{eintrag}};
    CHECK(pruefeTafel(mitVorgabe).empty());
    // in den Feldern einer Liste ist nichts gestimmt
    Parametertafel innen = t;
    innen.werte.back().felder.front().gestimmt = true;
    const std::vector<std::string> fi = pruefeTafel(innen);
    CHECK(std::find(fi.begin(), fi.end(), "loopTable.radius: tuning inside a list") != fi.end());
    // eine gestimmte Zahl bleibt ein Fehler
    Parametertafel zahl = pruefTafel();
    for (ParameterAngabe& a : zahl.werte)
        if (a.name == "t60") a.gestimmt = true;
    const std::vector<std::string> fz = pruefeTafel(zahl);
    CHECK(std::find(fz.begin(), fz.end(), "t60: a tuned value must be a curve or a list") != fz.end());
}
