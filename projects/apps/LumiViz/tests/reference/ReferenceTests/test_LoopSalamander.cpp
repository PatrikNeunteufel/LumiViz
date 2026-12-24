/**
 ****************************************************************************************
 * @file   test_LoopSalamander.cpp
 * @brief  Loop, Stufe 31d-3: Salamander messen und je Taste verdichten
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S151/S152: UF1 a,
 *         UF3 a, UF4 a, UF6 a, D1 a, V1 a, WL1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; die Messung selbst ohne Qt (`Fluegelmessung.hpp`, IK1).
 *
 * - Die 30 Tasten von *Salamander* und ihre Dateinamen.
 * - Verdichten je Taste an Messungen von Hand: Mediane, Anteil zweier Stufen, die Steigung der
 *   Helligkeit (V1 a), Pegelumfang, Pegel gegen das Mittel der Tastatur.
 * - Die Datei hin und zurueck, in einem Wegwerf-Ordner.
 * - `werte/salamander_c5.txt` (committet): 30 Tasten, jede mit B und Abklingzeit — liest vom
 *   Arbeitsordner aus (Test-Exe aus dem Projekt-Root starten).
 * - 31d-7 B (7.5.2): `werte/salamander_kurven.txt` — je Taste, Ebene v6–v16, Teilton 1–3 die Kurve nach
 *   Schroeder und die Autokovarianz (K1 a, K2 a, K5 a); das Kanalmittel und die Datei an Zahlen von Hand.
 * - `LUMIVIZ_SALAMANDER=<Ordner>` misst alle 480 Toene beider Kanaele und schreibt die Datei neu (seit 7.5.2
 *   auch `salamander_kurven.txt`);
 *   der Ordner ist `…\Salamander\SalamanderGrandPianoV3_48khz24bit` (README dort). Ohne die
 *   Variable meldet der Fall das und prueft nichts.
 * - 7.5.7 (ZF1 a, ZF2 a, ZF4 a): die Toleranz je Groesse — die Streuung der Aufnahme zwischen benachbarten Ebenen
 *   v6–v16 und zwischen den beiden Kanaelen, die groessere — an Zahlen von Hand (`toleranzen`).
 * - 7.5.8 (ZF3 a): `LUMIVIZ_SALAMANDER` schreibt dazu `werte/salamander_struktur.txt` (Bereich, Knick, Schwebung je
 *   Taste und Teilton) und `werte/salamander_ziel.txt` (Ziel und Toleranz je Groesse, gemessen an dieser Struktur,
 *   `Strukturmessung.hpp`); die Faelle dazu in `test_LoopSalamanderStruktur.cpp`.
 * - Teil 2: der Boden im Vergleich (UF6 a) an Zahlen von Hand; `LUMIVIZ_31D3_MODELL=<Ordner>` misst den
 *   gerechneten Steinway D wie im Programm (Stufen −30 … 0 dB an der Stelle der Ebenen, V1 a) und den
 *   Glasboden, vergleicht mit `werte/salamander_c5.txt` und legt `modell_steinway.txt` und
 *   `vergleich.txt` in den Ordner.
 * - 31d-7 (P8 a 7): `LUMIVIZ_31D7_BILD=<Ordner>` mit `LUMIVIZ_SALAMANDER` legt je Taste ein Bild der
 *   Huellkurven von Teilton 1–3 ab — *Salamander* v12 gegen das Modell an Stufe −8 mit γ und δ von Hand.
 * - 31d-7 (SZ1 a): `LUMIVIZ_31D7_TIEFE=<Ordner>` mit `LUMIVIZ_SALAMANDER` veraendert an MIDI 60, 66, 81 je eine
 *   Groesse (zweite Ebene, Verstimmung, Stoss des Hammers je Saite) und legt die Tiefe der Einbrueche
 *   (`tiefe.txt`) und Bilder ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/CurveDistance.hpp"
#include "ModelMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"

#include "InstrumentBody/Mobility.hpp"
#include "audio/WavFile.hpp"
#include "AudioCore/WavFormat.hpp"
#include "loop/Soundboard.hpp"
#include "InstrumentCore/Fft.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"

#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <thread>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kWerteDatei = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt";
const std::filesystem::path kKurvenDatei = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_kurven.txt";
const std::filesystem::path kStrukturDatei = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kZielDatei = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";

/// Eine Messung von Hand: Teilton 1 bei `pegel`, Teilton 2 bei `pegel − 6 + steigung·(pegel + 40)`.
ChannelMeasurement kanal(double pegel, double steigung, double b, double t60, bool zwei)
{
    ChannelMeasurement m;
    m.detected = true;
    m.f0 = 110.0;
    m.b = b;
    m.levelDb = pegel;
    PartialBrief t1{1, 110.0, pegel, {}, {}, {}};
    t1.decay.detected = true;
    t1.decay.twoStage = zwei;
    t1.decay.t60Early = t60;
    t1.decay.t60Late = zwei ? 3.0 * t60 : t60;
    t1.decay.kinkS = zwei ? 2.0 : 0.0;
    m.partials.push_back(t1);
    m.partials.push_back({2, 220.0, pegel - 6.0 + steigung * (pegel + 40.0), {}, {}, {}});
    for (int k = 3; k <= 5; ++k) m.partials.push_back({k, 110.0 * k, pegel - 10.0 * k, {}, {}, {}});
    return m;
}

}  // namespace

TEST_CASE("Loop Salamander 31d-3 Tasten und Dateien")
{
    const std::vector<SalamanderKey> tasten = salamanderKeys();
    REQUIRE(tasten.size() == 30);
    CHECK(tasten.front().midi == 21);
    CHECK(tasten.front().name == "A0");
    CHECK(tasten[1].name == "C1");
    CHECK(tasten[2].name == "D#1");
    CHECK(tasten[3].name == "F#1");
    CHECK(tasten[13].name == "C4");
    CHECK(tasten[13].midi == 60);
    CHECK(tasten.back().midi == 108);
    CHECK(tasten.back().name == "C8");
    CHECK(salamanderFile("gibt_es_nicht", tasten[2], 16).filename().string() == "D#1v16.wav");
    CHECK(keyFrequency(69) == doctest::Approx(440.0));
    CHECK(keyFrequency(21) == doctest::Approx(27.5));
}

TEST_CASE("Loop Salamander 31d-3 verdichten je Taste")
{
    // 16 Ebenen, Teilton 1 von −40 bis −10 dB; Helligkeit von Teilton 2 waechst links mit 0,5 dB je dB,
    // rechts mit 0,3; B links 2e-4, rechts 4e-4; zwei Stufen nur ab v11
    std::vector<std::array<ChannelMeasurement, 2>> messungen;
    for (int e = 1; e <= kLayers; ++e)
    {
        const double pegel = -40.0 + 2.0 * (e - 1);
        messungen.push_back({kanal(pegel, 0.5, 2e-4, 4.0 + 0.1 * e, e >= 11), kanal(pegel + 1.0, 0.3, 4e-4, 4.0 + 0.1 * e, e >= 11)});
    }
    messungen[0][1].detected = false;  // ein Kanal ohne Messung zaehlt nicht
    // Tiefe der Einbrueche (TB1 a): Teilton 1 mit Schwebung, 10 + Index dB; Teilton 2 nur in v3 (zaehlt nicht,
    // vor v6) und v16 (zaehlt); Teilton 3 ohne erkannte Schwebung
    for (std::size_t e = 0; e < messungen.size(); ++e)
        for (ChannelMeasurement& m : messungen[e])
        {
            m.partials[0].beating = {true, 0.5, 8.0, 10.0 + static_cast<double>(e)};
            if (e == 2) m.partials[1].beating = {true, 1.0, 8.0, 200.0};
            if (e == 15) m.partials[1].beating = {true, 1.0, 8.0, 100.0};
            m.partials[2].beating = {false, 1.5, 0.5, 300.0};
            // Teilton 2 (SM3 a): 3 s, ab v11 zwei Stufen mit 9 s
            m.partials[1].decay.detected = true;
            m.partials[1].decay.twoStage = e >= 10;
            m.partials[1].decay.t60Early = 3.0;
            m.partials[1].decay.t60Late = e >= 10 ? 9.0 : 3.0;
        }
    const KeyValues w = condense(45, messungen);
    CHECK(w.midi == 45);
    CHECK(w.b.count == 31);
    CHECK(w.b.value == doctest::Approx(2e-4).scale(0.0));  // 16 mal 2e-4 gegen 15 mal 4e-4 (eine fehlt)
    // t60 nur ab v6: 11 Ebenen, beide Kanaele
    CHECK(w.t60Early.count == 22);
    CHECK(w.t60Early.value == doctest::Approx(4.0 + 0.1 * 11));
    CHECK(w.twoStageShare.value == doctest::Approx(12.0 / 22.0));
    CHECK(w.t60Late.count == 12);
    CHECK(w.kinkS.value == doctest::Approx(2.0));
    CHECK(w.depthDb.count == 24);  // Teilton 1 in v6–v16 je Kanal (22), Teilton 2 in v16 (2)
    CHECK(w.depthDb.value == doctest::Approx(21.0));
    CHECK(w.depthSoft.count == 10);  // v6–v10: Teilton 1, 15 … 19 dB je Kanal
    CHECK(w.depthSoft.value == doctest::Approx(17.0));
    CHECK(w.depthLoud.count == 12);   // v12–v16: Teilton 1, 21 … 25 dB, dazu Teilton 2 in v16
    CHECK(w.depthLoud.value == doctest::Approx(24.0));
    CHECK(w.t60EarlyK[0].count == 22);  // Teilton 2, v6–v16 je Kanal
    CHECK(w.t60EarlyK[0].value == doctest::Approx(3.0));
    CHECK(w.t60LateK[0].count == 12);  // zwei Stufen nur ab v11
    CHECK(w.t60LateK[0].value == doctest::Approx(9.0));
    CHECK(w.twoStageShareK[0].value == doctest::Approx(12.0 / 22.0));
    CHECK(w.t60EarlyK[1].count == 0);   // Teilton 3 ohne Abklingen
    REQUIRE(w.brightness.size() == 7);
    CHECK(w.brightness[0].count == 2);
    CHECK(w.brightness[0].value == doctest::Approx(0.5).epsilon(1e-9));  // Median aus zweien: der obere
    CHECK(w.levelRange.value == doctest::Approx(30.0));
    CHECK(w.levelRange.count == 1);  // rechts fehlt v1

    // Pegel gegen das Mittel der Tastatur: zwei Tasten, die zweite 6 dB lauter
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> zwei(2);
    for (int e = 1; e <= kLayers; ++e)
    {
        zwei[0].push_back({kanal(-30.0, 0.0, 1e-4, 4.0, false), kanal(-30.0, 0.0, 1e-4, 4.0, false)});
        zwei[1].push_back({kanal(-24.0, 0.0, 1e-4, 4.0, false), kanal(-24.0, 0.0, 1e-4, 4.0, false)});
    }
    std::vector<KeyValues> werte{condense(21, zwei[0]), condense(24, zwei[1])};
    setRelativeLevels(werte, zwei);
    CHECK(werte[0].levelL.value == doctest::Approx(-3.0));
    CHECK(werte[1].levelR.value == doctest::Approx(3.0));
    CHECK(werte[1].levelR.count == kLayers);
}

TEST_CASE("Loop Salamander 31d-3 Datei hin und zurueck")
{
    const std::filesystem::path ordner =
        std::filesystem::temp_directory_path() / ("lumiviz_salamander_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directories(ordner));
    KeyValues w;
    w.midi = 60;
    w.b = {3.5e-4, 31};
    w.t60Early = {6.25, 22};
    w.depthDb = {18.5, 24};
    w.depthSoft = {16.0, 10};
    w.depthLoud = {21.5, 12};
    w.t60EarlyK = {Value{5.5, 22}, Value{4.4, 20}};
    w.t60LateK = {Value{12.0, 10}, Value{}};
    w.brightness = {{0.4, 2}, {0.6, 2}};
    w.thirdOctaveL = {-10.0, -20.5};
    w.thirdOctaveR = {-11.0, -21.5};
    w.phantoms = {{6, -32.5}, {8, -28.0}};
    const std::filesystem::path pfad = ordner / "werte.txt";
    REQUIRE(writeValues(pfad, {w}));
    const std::optional<SalamanderValues> gelesen = readValues(pfad);
    REQUIRE(gelesen.has_value());
    REQUIRE(gelesen->count(60) == 1);
    const auto& t = gelesen->at(60);
    CHECK(std::stod(t.at("B").at(0)) == doctest::Approx(3.5e-4).scale(0.0));
    CHECK(t.at("B").at(1) == "31");
    CHECK(std::stod(t.at("t60_frueh").at(0)) == doctest::Approx(6.25));
    CHECK(std::stod(t.at("helligkeit_3").at(0)) == doctest::Approx(0.6));
    CHECK(t.at("terz_rechts") == std::vector<std::string>{"-11", "-21.5"});
    CHECK(t.at("phantome") == std::vector<std::string>{"6:-32.5", "8:-28"});
    CHECK(t.at("t60_spaet").at(1) == "0");  // nicht gemessen: Anzahl 0

    const std::vector<KeyValues> zurueck = keyValuesFrom(*gelesen);
    REQUIRE(zurueck.size() == 1);
    CHECK(zurueck[0].midi == 60);
    CHECK(zurueck[0].b.count == 31);
    CHECK(zurueck[0].t60Early.value == doctest::Approx(6.25));
    CHECK(zurueck[0].depthDb.value == doctest::Approx(18.5));
    CHECK(zurueck[0].depthDb.count == 24);
    CHECK(zurueck[0].depthSoft.value == doctest::Approx(16.0));
    CHECK(zurueck[0].depthLoud.count == 12);
    CHECK(zurueck[0].t60EarlyK[1].value == doctest::Approx(4.4));
    CHECK(zurueck[0].t60LateK[0].count == 10);
    CHECK(zurueck[0].t60LateK[1].count == 0);
    REQUIRE(zurueck[0].brightness.size() == 7);
    CHECK(zurueck[0].brightness[1].value == doctest::Approx(0.6));
    CHECK(zurueck[0].brightness[2].count == 0);
    CHECK(zurueck[0].thirdOctaveR == std::vector<double>{-11.0, -21.5});
    CHECK(zurueck[0].phantoms == std::vector<std::pair<int, double>>{{6, -32.5}, {8, -28.0}});
    std::filesystem::remove_all(ordner);
}

TEST_CASE("Loop Salamander 31d-7 B Kurven: Kanalmittel und Datei hin und zurueck (7.5.2)")
{
    // zwei Kanaele gleich laut: das Mittel ist derselbe Pegel; einer 10 dB leiser: 10·lg((1 + 0,1)/2) = −2,6 dB
    Partial a;
    a.k = 1;
    a.levelDb = {0.0, -10.0, -20.0, -30.0};
    a.floorDb = {-80.0, -80.0, -80.0, -80.0};
    a.rangeFrom = 1;
    a.rangeTo = 3;
    Partial b = a;
    b.levelDb = {-10.0, -20.0, -30.0};
    b.rangeFrom = 0;
    b.rangeTo = 3;
    const Partial m = channelMean(a, b);
    REQUIRE(m.levelDb.size() == 3);
    CHECK(m.levelDb[0] == doctest::Approx(10.0 * std::log10(0.55)));
    CHECK(m.floorDb[0] == doctest::Approx(-80.0));
    CHECK(m.rangeFrom == 1);
    CHECK(m.rangeTo == 3);
    CHECK(channelMean(a, Partial{}).levelDb == a.levelDb);

    const std::filesystem::path ordner =
        std::filesystem::temp_directory_path() / ("lumiviz_kurven_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directories(ordner));
    CurveReference bezug;
    PartialCurves z;
    z.detected = true;
    z.rangeFrom = 12;
    z.rangeTo = 840;
    z.curve.gridS = 0.05;
    z.curve.firstPoint = 3;
    z.curve.db = {0.0, -1.25, -2.5, -3.75};
    z.curve.validCount = 3;
    z.covariance.gridS = 0.02;
    z.covariance.db2 = {9.25, -7.5, 0.0125};
    bezug[{60, 12, 2}] = z;
    bezug[{60, 12, 3}] = PartialCurves{};  // nicht erkannt: nicht geschrieben
    const std::filesystem::path pfad = ordner / "kurven.txt";
    REQUIRE(writeCurves(pfad, bezug));
    const std::optional<CurveReference> gelesen = readCurves(pfad);
    REQUIRE(gelesen.has_value());
    REQUIRE(gelesen->size() == 1);
    const PartialCurves& g = gelesen->at({60, 12, 2});
    CHECK(g.detected);
    CHECK(g.rangeFrom == 12);
    CHECK(g.rangeTo == 840);
    CHECK(g.curve.firstPoint == 3);
    CHECK(g.curve.validCount == 3);
    CHECK(g.curve.db == std::vector<double>{0.0, -1.25, -2.5, -3.75});
    REQUIRE(g.covariance.db2.size() == 3);
    CHECK(g.covariance.db2[0] == doctest::Approx(9.25));
    CHECK(g.covariance.db2[2] == doctest::Approx(0.0125));
    std::filesystem::remove_all(ordner);
}

TEST_CASE("Loop Salamander 31d-7 B mitgelieferte Kurven (7.5.2)")
{
    // K1 a, K2 a, K5 a: je Taste die Ebenen v6–v16, Teilton 1–3; die Kurve faellt, die Autokovarianz reicht bis 2 s
    const std::optional<CurveReference> bezug = readCurves(kKurvenDatei);
    REQUIRE_MESSAGE(bezug.has_value(), "werte/salamander_kurven.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    std::map<int, int> jeTaste;
    for (const auto& [s, z] : *bezug)
    {
        CAPTURE(s.midi);
        CAPTURE(s.layer);
        CAPTURE(s.k);
        CHECK(s.layer >= kCurvesFromLayer);
        CHECK(s.layer <= kLayers);
        CHECK(s.k >= 1);
        CHECK(s.k <= kCurvePartials);
        REQUIRE(z.detected);
        REQUIRE_FALSE(z.curve.db.empty());
        CHECK(z.curve.db.front() == 0.0);
        CHECK(z.curve.validCount <= z.curve.db.size());
        CHECK(std::is_sorted(z.curve.db.rbegin(), z.curve.db.rend()));  // nicht steigend
        CHECK(z.rangeTo > z.rangeFrom);
        CHECK(z.covariance.db2.size() <= 101);
        ++jeTaste[s.midi];
    }
    CHECK(jeTaste.size() == 30);
    for (const auto& [midi, zahl] : jeTaste)
    {
        CAPTURE(midi);
        CHECK(zahl >= 11);  // mindestens Teilton 1 (oder einer) je Ebene
    }
    MESSAGE(bezug->size() << " Kurven, " << std::filesystem::file_size(kKurvenDatei) / 1024 << " KiB");

    // 7.5.3: der Abstand benachbarter Ebenen derselben Taste — die Groessenordnung, in der *Salamander* sich selbst
    // streut (nur berichtet; die Schwellen der Probe stehen in SW1 a)
    std::vector<double> abklingen;
    std::vector<double> schwebung;
    for (const auto& [s, z] : *bezug)
        if (const auto nachbar = bezug->find({s.midi, s.layer + 1, s.k}); nachbar != bezug->end())
            if (const CurveDistance a = curveDistance(nachbar->second, z); a.valid)
            {
                abklingen.push_back(a.decayDb);
                schwebung.push_back(a.beatingDb);
            }
    REQUIRE_FALSE(abklingen.empty());
    const auto quantil = [](std::vector<double> v, double p) {
        std::sort(v.begin(), v.end());
        return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
    };
    MESSAGE("Benachbarte Ebenen (" << abklingen.size() << " Paare): Abklingen Median " << quantil(abklingen, 0.5) << " dB, 90 % "
                                    << quantil(abklingen, 0.9) << " dB; Schwebung Median " << quantil(schwebung, 0.5) << " dB, 90 % "
                                    << quantil(schwebung, 0.9) << " dB");
}

TEST_CASE("Loop Salamander 7.5.7 Toleranzen aus Ebenen und Kanaelen (ZF4 a)")
{
    // 16 Ebenen von Hand, ab v6 zaehlen sie (kKurvenEbeneAb): Teilton 1 vorwaerts 2 s · 1,1^e in beiden Kanaelen
    // gleich (Kanalmittel wie aus `messeTon`), einzeln links um den Faktor 1,2 laenger; die Tiefe links 10 + 0,5·e dB,
    // rechts 3 dB mehr; der ganze Ton bis −20 dB 5 s · 1,05^e ohne Kanalunterschied; kein Knick, keine spaete Stufe.
    std::vector<std::array<ChannelMeasurement, 2>> messungen, einzeln;
    for (int e = 1; e <= kLayers; ++e)
    {
        const double t60 = 2.0 * std::pow(1.1, e);
        const auto kanal = [&](double vorwaerts, double tiefe) {
            ChannelMeasurement m;
            m.detected = true;
            m.f0 = 110.0;
            PartialBrief t1{1, 110.0, 0.0, {}, {}, {}};
            t1.forward.detected = true;
            t1.forward.t60 = vorwaerts;
            t1.beating.detected = true;
            t1.beating.frequency = 0.5;
            t1.beating.dipDb = tiefe;
            m.partials.push_back(t1);
            m.envelopeS = {5.0 * std::pow(1.05, e), 0.0, 0.0};
            return m;
        };
        const double tiefeL = 10.0 + 0.5 * e;
        messungen.push_back({kanal(t60, tiefeL), kanal(t60, tiefeL + 3.0)});
        einzeln.push_back({kanal(1.2 * t60, tiefeL), kanal(t60, tiefeL + 3.0)});
    }
    const KeyTolerances t = tolerances(messungen, einzeln);
    REQUIRE(t.count("vorwaerts_t60") == 1);
    REQUIRE(t.count("tiefe_db_1") == 1);
    REQUIRE(t.count("schwebung_cent_1") == 1);
    REQUIRE(t.count("huelle_20_s") == 1);
    CHECK(t.count("knick_tiefe_db") == 0);  // nicht erkannt: keine Toleranz
    CHECK(t.count("t60_spaet") == 0);
    CHECK(t.count("vorwaerts_t60_2") == 0);
    CHECK(t.count("huelle_30_s") == 0);
    const Tolerance& v = t.at("vorwaerts_t60");
    CHECK(v.scale == Scale::Factor);
    CHECK(v.layerPairs == kLayers - kCurvesFromLayer);      // v6 … v16: zehn Paare
    CHECK(v.channelPairs == kLayers - kCurvesFromLayer + 1);  // elf Ebenen
    CHECK(v.layers == doctest::Approx(std::log(1.1)));
    CHECK(v.channels == doctest::Approx(std::log(1.2)));
    CHECK(v.value() == doctest::Approx(std::log(1.2)));  // ZF4 a: die groessere
    const Tolerance& tiefe = t.at("tiefe_db_1");
    CHECK(tiefe.scale == Scale::Decibel);
    CHECK(tiefe.layers == doctest::Approx(0.5));  // am Kanalmittel: 0,5 dB je Ebene
    CHECK(tiefe.channels == doctest::Approx(3.0));
    CHECK(tiefe.value() == doctest::Approx(3.0));
    const Tolerance& schwebung = t.at("schwebung_cent_1");
    CHECK(schwebung.scale == Scale::Cent);
    // eine exakte Null: `Approx(0).scale(0)` vergleicht strikt kleiner und liesse sie nicht durch
    const doctest::Approx null = doctest::Approx(0.0).epsilon(1e-12);
    CHECK(schwebung.layers == null);  // ueberall 0,5 Hz an 110 Hz
    CHECK(schwebung.channels == null);
    const Tolerance& huelle = t.at("huelle_20_s");
    CHECK(huelle.layers == doctest::Approx(std::log(1.05)));
    CHECK(huelle.channels == null);
    CHECK(huelle.value() == doctest::Approx(std::log(1.05)));
    // ohne `einzeln` fehlt der Kanalabstand des Kanalmittels, die Groessen je Kanal behalten ihn
    const KeyTolerances ohne = tolerances(messungen);
    CHECK(ohne.at("vorwaerts_t60").channels == null);
    CHECK(ohne.at("tiefe_db_1").channels == doctest::Approx(3.0));

    // das Ziel dazu (ZF3 a): der Median am Kanalmittel ueber die elf Ebenen — vorwaerts 2·1,1^11 (die mittlere Ebene v11)
    const KeyTargets z = targets(detectionQuantities(messungen, einzeln));
    REQUIRE(z.count("vorwaerts_t60") == 1);
    CHECK(z.at("vorwaerts_t60").target.count == kLayers - kCurvesFromLayer + 1);
    CHECK(z.at("vorwaerts_t60").target.value == doctest::Approx(2.0 * std::pow(1.1, 11)));
    CHECK(z.at("vorwaerts_t60").tolerance.value() == doctest::Approx(std::log(1.2)));
    CHECK(z.at("tiefe_db_1").target.value == doctest::Approx(10.0 + 0.5 * 11 + 1.5));  // Kanalmittel: links + 1,5 dB
    CHECK(z.count("knick_tiefe_db") == 0);
}

TEST_CASE("Loop Salamander 31d-3 Boden im Vergleich (UF6 a)")
{
    // drei Tasten; a = b + eine gemeinsame Kurve (Raum, Mikrofon) + bei Taste 2 ein Buckel von 3 dB in einem Band
    const std::vector<int> tasten{21, 60, 96};
    const std::size_t baender = thirdOctaveCenters().size();
    std::vector<std::vector<double>> a(3, std::vector<double>(baender));
    std::vector<std::vector<double>> b(3, std::vector<double>(baender));
    for (std::size_t t = 0; t < 3; ++t)
        for (std::size_t band = 0; band < baender; ++band)
        {
            b[t][band] = -20.0 - static_cast<double>(band) - 5.0 * static_cast<double>(t);
            a[t][band] = b[t][band] + 0.5 * static_cast<double>(band);
        }
    a[1][20] += 3.0;
    const FloorComparison v = compareFloor(tasten, a, b);
    REQUIRE(v.deviationDb.size() == 3);
    // Band 0 (31 Hz) zaehlt nur fuer A0 (27,5 Hz); Band 20 (3,2 kHz) fuer alle drei
    CHECK(v.meanDb[0] == doctest::Approx(0.0));
    CHECK(v.meanDb[20] == doctest::Approx(10.0 + 1.0));
    CHECK(v.meanDb[5] == doctest::Approx(2.5));
    CHECK(v.deviationDb[0] > 0.0);
    CHECK(v.deviationDb[1] > v.deviationDb[0]);  // der Buckel liegt bei Taste 2, das Mittel nimmt ein Drittel davon
}

TEST_CASE("Loop Salamander 31d-3 mitgelieferte Werte")
{
    const std::optional<SalamanderValues> werte = readValues(kWerteDatei);
    REQUIRE_MESSAGE(werte.has_value(), "werte/salamander_c5.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    REQUIRE(werte->size() == 30);
    for (const SalamanderKey& taste : salamanderKeys())
    {
        CAPTURE(taste.midi);
        REQUIRE(werte->count(taste.midi) == 1);
        const auto& t = werte->at(taste.midi);
        REQUIRE(t.count("B") == 1);
        if (taste.midi <= 90) CHECK(std::stoi(t.at("B").at(1)) > 0);
        if (std::stoi(t.at("B").at(1)) > 0)
        {
            const double b = std::stod(t.at("B").at(0));
            CHECK(b > 1e-6);
            CHECK(b < 0.05);
        }
        REQUIRE(t.count("t60_ausgleich") == 1);
        REQUIRE(t.count("t60_frueh") == 1);
        CHECK((std::stoi(t.at("t60_frueh").at(1)) > 0 || std::stoi(t.at("t60_ausgleich").at(1)) > 0));
        REQUIRE(t.count("terz_links") == 1);
        CHECK(t.at("terz_links").size() == thirdOctaveCenters().size());
        // HU2 a (S159): die Huellkurve vorwaerts steht in der Datei
        for (const char* name : {"vorwaerts_t60", "vorwaerts_t60_2", "vorwaerts_t60_3", "knick_tiefe_db", "huelle_20_s", "huelle_30_s", "huelle_40_s"})
        {
            CAPTURE(name);
            REQUIRE(t.count(name) == 1);
        }
        if (taste.midi == 60)
        {
            // Befund HU1 a: an C4 faellt der Grundton vorwaerts mit T60 2,5–2,8 s (nicht 5,4 wie `t60_frueh`), der Knick
            // liegt um −15 dB, der ganze Ton erreicht −40 dB nach rund 11 s
            CHECK(std::stoi(t.at("vorwaerts_t60").at(1)) >= 20);
            CHECK(std::stod(t.at("vorwaerts_t60").at(0)) > 2.0);
            CHECK(std::stod(t.at("vorwaerts_t60").at(0)) < 3.5);
            CHECK(std::stod(t.at("knick_tiefe_db").at(0)) < -10.0);
            CHECK(std::stod(t.at("knick_tiefe_db").at(0)) > -22.0);
            CHECK(std::stod(t.at("huelle_40_s").at(0)) > 6.0);
        }
    }
}

TEST_CASE("Loop Salamander 31d-3 Messung (LUMIVIZ_SALAMANDER)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_SALAMANDER=<Ordner> misst Salamander und schreibt werte/salamander_c5.txt neu");
        return;
    }
    const std::filesystem::path ordner = variable.toStdU16String();
    const std::vector<SalamanderKey> tasten = salamanderKeys();
    for (const SalamanderKey& taste : tasten)
        for (int e = 1; e <= kLayers; ++e)
            REQUIRE_MESSAGE(std::filesystem::exists(salamanderFile(ordner, taste, e)), salamanderFile(ordner, taste, e).string());

    const auto start = std::chrono::steady_clock::now();
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> messungen(tasten.size());
    std::vector<std::vector<ToneCurves>> kurven(tasten.size());  // 7.5.2: je Taste die Ebenen ab `kKurvenEbeneAb`
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> einzeln(tasten.size());  // 7.5.7: jeder Kanal fuer sich
    std::vector<std::vector<ToneEnvelopes>> huellen(tasten.size());                   // 7.5.8: die Huellen ab `kKurvenEbeneAb`
    std::vector<std::string> fehler(tasten.size());
    std::atomic<std::size_t> naechste{0};
    const unsigned zahl = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> arbeiter;
    for (unsigned a = 0; a < zahl; ++a)
        arbeiter.emplace_back([&] {
            for (std::size_t i = naechste++; i < tasten.size(); i = naechste++)
            {
                const SalamanderKey& taste = tasten[i];
                for (int e = 1; e <= kLayers; ++e)
                {
                    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, taste, e));
                    if (!wav || wav->rate != 48000)
                    {
                        fehler[i] = salamanderFile(ordner, taste, e).string() + " nicht zu lesen";
                        break;
                    }
                    const bool phantome = taste.midi <= kPhantomTo && e == kLayers;
                    ToneCurves k;
                    std::array<ChannelMeasurement, 2> jeKanal;
                    ToneEnvelopes h;
                    messungen[i].push_back(measureTone(wav->stereo, wav->rate, keyFrequency(taste.midi), fft, phantome,
                                                    e >= kCurvesFromLayer ? &k : nullptr, &jeKanal, e >= kCurvesFromLayer ? &h : nullptr));
                    einzeln[i].push_back(jeKanal);
                    if (e >= kCurvesFromLayer)
                    {
                        kurven[i].push_back(k);
                        huellen[i].push_back(std::move(h));
                    }
                }
            }
        });
    for (std::thread& t : arbeiter) t.join();
    for (const std::string& f : fehler) REQUIRE_MESSAGE(f.empty(), f);

    std::vector<KeyValues> werte;
    for (std::size_t i = 0; i < tasten.size(); ++i) werte.push_back(condense(tasten[i].midi, messungen[i]));
    setRelativeLevels(werte, messungen);
    const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE(writeValues(kWerteDatei, werte));
    CurveReference bezug;
    for (std::size_t i = 0; i < tasten.size(); ++i)
        for (std::size_t j = 0; j < kurven[i].size(); ++j)
            for (int k = 1; k <= kCurvePartials; ++k)
                bezug[{tasten[i].midi, kCurvesFromLayer + static_cast<int>(j), k}] = kurven[i][j][static_cast<std::size_t>(k - 1)];
    REQUIRE(writeCurves(kKurvenDatei, bezug));
    MESSAGE("Kurven: " << bezug.size() << " geschrieben nach " << kKurvenDatei.string() << ", "
                       << std::filesystem::file_size(kKurvenDatei) / 1024 << " KiB");

    // 7.5.8 (ZF3 a): die Struktur des Ziels je Taste und Teilton aus den Ebenen ab `kKurvenEbeneAb`, daran gemessen
    // Ziel und Toleranz je Groesse (7.5.7, ZF4 a) — der ganze Ton dazu aus den Kanalmessungen
    Structures strukturen;
    Targets zieleAlle;
    std::vector<std::string> groessenNamen;
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        ToneStructure str;
        for (int k = 1; k <= kCurvePartials; ++k)
        {
            std::vector<PartialStructure> jeEbene;
            for (const ToneEnvelopes& h : huellen[i])
                if (const Partial* t = partialK(h.mean, k); t != nullptr) jeEbene.push_back(structureFrom(*t, keyFrequency(tasten[i].midi)));
            str[static_cast<std::size_t>(k - 1)] = condenseStructure(jeEbene);
        }
        strukturen[tasten[i].midi] = str;
        std::vector<QuantityPerLayer> groessen = structureQuantities(huellen[i], str);
        for (QuantityPerLayer& g : envelopeQuantities(messungen[i], einzeln[i])) groessen.push_back(std::move(g));
        if (groessenNamen.empty())
            for (const QuantityPerLayer& g : groessen) groessenNamen.push_back(g.name);
        zieleAlle[tasten[i].midi] = targets(groessen);
    }
    REQUIRE(writeStructure(kStrukturDatei, strukturen));
    REQUIRE(writeTargets(kZielDatei, zieleAlle));
    {
        std::ostringstream tb;
        tb << std::fixed << std::setprecision(3) << "Struktur geschrieben nach " << kStrukturDatei.string() << ", Ziel und Toleranz nach "
           << kZielDatei.string() << "\nStruktur: Taste | je Teilton 1-3: Bereich s, Knick s (Ebenen mit Knick / Ebenen), Schwebung Hz (mit / Ebenen)\n";
        for (const auto& [midi, ton] : strukturen)
        {
            tb << midi;
            for (const PartialStructure& s : ton)
            {
                if (!s.da)
                {
                    tb << " | -";
                    continue;
                }
                tb << " | " << 0.01 * static_cast<double>(s.from) << "-" << 0.01 * static_cast<double>(s.to) << ", " << (s.kink ? s.kinkS : 0.0) << " ("
                   << s.withKink << "/" << s.layers << "), " << (s.isBeating ? s.beatingHz : 0.0) << " (" << s.withBeating << "/" << s.layers << ")";
            }
            tb << '\n';
        }
        tb << "Ziel und Toleranz: Groesse | Skala | Tasten | Median Ziel | Median Toleranz | Median Ebenen | Median Kanaele | Kanaele groesser an\n";
        for (const std::string& name : groessenNamen)
        {
            std::vector<double> ziel, tol, eb, ka;
            int kanaeleMehr = 0;
            const char* skala = "";
            for (const auto& [midi, je] : zieleAlle)
                if (const auto it = je.find(name); it != je.end())
                {
                    skala = scaleName(it->second.scale);
                    ziel.push_back(it->second.target.value);
                    tol.push_back(it->second.tolerance.value());
                    eb.push_back(it->second.tolerance.layers);
                    ka.push_back(it->second.tolerance.channels);
                    kanaeleMehr += it->second.tolerance.channels > it->second.tolerance.layers ? 1 : 0;
                }
            tb << name << " | " << skala << " | " << tol.size() << " | " << detail::medianValue(ziel).value << " | " << detail::medianValue(tol).value
               << " | " << detail::medianValue(eb).value << " | " << detail::medianValue(ka).value << " | " << kanaeleMehr << '\n';
        }
        MESSAGE(tb.str());
    }

    std::ostringstream bericht;
    bericht << std::fixed << std::setprecision(2) << "Salamander gemessen in " << dauer << " s, geschrieben nach "
            << kWerteDatei.string() << "\n"
            << "Taste | B (1e-4) | T60 frueh / spaet s (zwei Stufen) | T60 Ausgleich | highDecay | Schwebung Cent | "
               "Hell. 2 / 4 dB/dB | Umfang dB | Pegel L / R dB | Direkt dB | Phantome\n";
    for (const KeyValues& w : werte)
    {
        bericht << w.midi << " | " << 1e4 * w.b.value << " (" << w.b.count << ") | " << w.t60Early.value << " / " << w.t60Late.value
                << " (" << std::setprecision(0) << 100.0 * w.twoStageShare.value << " %)" << std::setprecision(2) << " | "
                << w.t60LeastSquares.value << " | " << w.highDecay.value << " | " << w.beatingCent.value << " ("
                << w.beatingCent.count << ") | " << w.brightness[0].value << " / " << w.brightness[2].value << " | "
                << w.levelRange.value << " | " << w.levelL.value << " / " << w.levelR.value << " | " << w.direct.value << " |";
        for (const auto& [n, db] : w.phantoms) bericht << ' ' << n << ':' << db;
        bericht << '\n';
    }
    // die Blende am Ende: wie viel jeder Datei gemessen wurde
    std::vector<double> anteile;
    for (const auto& taste : messungen)
        for (const auto& ton : taste) anteile.push_back(ton[0].endS / ton[0].lengthS);
    std::sort(anteile.begin(), anteile.end());
    bericht << "Gemessen bis vor die Blende: Anteil der Datei kleinster " << anteile.front() << ", Median "
            << anteile[anteile.size() / 2] << ", groesster " << anteile.back() << '\n';

    // die Einbrueche (TB1 a, Befund S154): wie viele der gezaehlten Schwebungen haben eine schwache
    // Grundschwingung (unter 2 dB) — ohne zwei Stufen der Verdacht auf eine verfehlte Stufe (C4 v12 links);
    // ein Einbruch ueber dreimal der Grundschwingung ist kein Fehler (scharfe echte Einbrueche, MIDI 81)
    bericht << "Einbrueche, Teiltoene 1-3, v6-v16: Taste | gezaehlt | Grundschw. < 2 dB | davon mit zwei Stufen | "
               "Einbruch > 3 x Grundschw. | tiefe_db alle | ohne Grundschw. < 2 dB (Anzahl)\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        std::vector<double> alle, sauber;
        int schwach = 0, verdacht = 0, verdachtZwei = 0;
        for (std::size_t e = 5; e < messungen[i].size(); ++e)
            for (const ChannelMeasurement& m : messungen[i][e])
                for (int k = 1; k <= 3; ++k)
                    if (const PartialBrief* t = m.partial(k); t != nullptr && t->beating.detected)
                    {
                        alle.push_back(t->beating.dipDb);
                        const bool klein = t->beating.depthDb < 2.0;
                        const bool weit = t->beating.dipDb > 3.0 * t->beating.depthDb;
                        schwach += klein ? 1 : 0;
                        verdacht += weit ? 1 : 0;
                        verdachtZwei += klein && t->decay.twoStage ? 1 : 0;
                        if (!klein) sauber.push_back(t->beating.dipDb);
                    }
        bericht << tasten[i].midi << " | " << alle.size() << " | " << schwach << " | " << verdachtZwei << " | " << verdacht << " | "
                << detail::medianValue(alle).value << " | " << detail::medianValue(sauber).value << " (" << sauber.size() << ")\n";
    }

    // die Tiefe je Stufe (US2, Bank 2000 S. 29: das Verhaeltnis der Saiten aendert sich mit der Staerke) — je Taste
    // der Median ueber Teilton 1–3 und beide Kanaele, in Gruppen zu vier Ebenen
    bericht << "Tiefe je Stufe: Taste | v1-v4 | v5-v8 | v9-v12 | v13-v16 (dB, Anzahl)\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        bericht << tasten[i].midi;
        for (std::size_t gruppe = 0; gruppe < 4; ++gruppe)
        {
            std::vector<double> t;
            for (std::size_t e = 4 * gruppe; e < 4 * gruppe + 4 && e < messungen[i].size(); ++e)
                for (const ChannelMeasurement& m : messungen[i][e])
                    for (int k = 1; k <= 3; ++k)
                        if (const PartialBrief* teil = m.partial(k); teil != nullptr && teil->beating.detected) t.push_back(teil->beating.dipDb);
            const Value w = detail::medianValue(t);
            bericht << " | " << w.value << " (" << w.count << ')';
        }
        bericht << '\n';
    }
    MESSAGE(bericht.str());
    for (const KeyValues& w : werte)
    {
        CAPTURE(w.midi);
        // B aus mindestens fuenf Teiltoenen unter 0,45·fs: bis F#6 (darueber bleibt B bei Rigaud, UF5 a)
        if (w.midi <= 90) CHECK(w.b.count > 0);
        // eine Abklingzeit je Taste: aus Teilton 1 oder aus dem Ausgleich (C8 hat zu wenige Teiltoene dafuer)
        CHECK((w.t60Early.count > 0 || w.t60LeastSquares.count > 0));
    }
}

TEST_CASE("Loop Salamander 31d-3 Modell (LUMIVIZ_31D3_MODELL)")
{
    // Teil 2: dieselbe Messung an den gerechneten Toenen (UF3 a) — der Steinway D wie im Programm
    // (`rendereTon`, Boden lib:steinway_d), die Stufen −30 … 0 dB an der Stelle der Ebenen (V1 a); dazu
    // der Glasboden gleicher Dicke an Stufe −8 fuer den Kipppunkt von UF4 a (unterscheiden sich Boeden
    // im Verhaeltnis zu Salamander?). Schreibt `modell_steinway.txt` und `vergleich.txt` in den Ordner.
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D3_MODELL");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D3_MODELL=<Ordner> misst das Modell und vergleicht es mit werte/salamander_c5.txt");
        return;
    }
    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE_MESSAGE(gelesen.has_value(), "werte/salamander_c5.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);
    REQUIRE(salamander.size() == 30);

    lumi::loop::toneCache().clear();
    const lumi::loop::Instrument holz = modelltest::fluegel(QStringLiteral("lib:steinway_d"));
    const lumi::loop::Instrument glas = modelltest::fluegel(QStringLiteral("lib:steinway_d_glass"));
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    REQUIRE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d_glass")));

    const int rate = modelltest::kRate;
    const std::vector<SalamanderKey> tasten = salamanderKeys();
    std::vector<int> midis;
    for (const SalamanderKey& t : tasten) midis.push_back(t.midi);
    constexpr int kVergleichsEbene = 12;  // v12 bzw. Stufe −8: der Boden (UF6 a)
    const auto start = std::chrono::steady_clock::now();
    const std::vector<std::vector<std::array<ChannelMeasurement, 2>>> messungen = modelltest::messeTasten(holz, midis);
    std::vector<std::array<ChannelMeasurement, 2>> glasMessung;
    for (const int midi : midis) glasMessung.push_back(modelltest::messe(glas, midi, modelltest::stufeVonEbene(kVergleichsEbene)));
    const std::vector<KeyValues> modell = modelltest::verdichteAlle(midis, messungen);
    const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE(writeValues(ziel / "modell_steinway.txt", modell, kModelHeader));

    // der Boden (UF6 a): je Kanal Salamander gegen Holz, Salamander gegen Glas, Holz gegen Glas
    std::array<FloorComparison, 2> gegenHolz;
    std::array<FloorComparison, 2> gegenGlas;
    std::array<FloorComparison, 2> holzGlas;
    for (std::size_t kanal = 0; kanal < 2; ++kanal)
    {
        std::vector<std::vector<double>> sal, h, g;
        for (std::size_t i = 0; i < tasten.size(); ++i)
        {
            sal.push_back(kanal == 0 ? salamander[i].thirdOctaveL : salamander[i].thirdOctaveR);
            h.push_back(messungen[i][kVergleichsEbene - 1][kanal].thirdOctaveDb);
            g.push_back(glasMessung[i][kanal].thirdOctaveDb);
        }
        gegenHolz[kanal] = compareFloor(midis, sal, h);
        gegenGlas[kanal] = compareFloor(midis, sal, g);
        holzGlas[kanal] = compareFloor(midis, h, g);
    }

    std::ostringstream b;
    b << std::fixed << std::setprecision(2) << "Modell gemessen in " << dauer << " s (30 Tasten, je 16 Stufen und ein Glaston)\n"
      << "Je Taste Salamander / Modell. T60 in s, B in 1e-4, Helligkeit in dB je dB, Pegel und Direktschall in dB.\n"
      << "Taste | B | T60 frueh | T60 spaet (Anteil zweistufig) | T60 Ausgleich | highDecay | Schwebung Cent | Hell. 2 | "
         "Hell. 4 | Umfang | Pegel L | Pegel R | Direkt | Boden L/R: Sal.-Holz, Sal.-Glas, Holz-Glas\n";
    const auto paar = [&b](const Value& x, const Value& y, double faktor = 1.0) {
        b << ' ' << (x.count > 0 ? faktor * x.value : 0.0) << " / " << (y.count > 0 ? faktor * y.value : 0.0) << " |";
    };
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        const KeyValues& sa = salamander[i];
        const KeyValues& mo = modell[i];
        b << sa.midi << " |";
        paar(sa.b, mo.b, 1e4);
        paar(sa.t60Early, mo.t60Early);
        b << ' ' << sa.t60Late.value << " (" << std::setprecision(0) << 100.0 * sa.twoStageShare.value << " %) / " << std::setprecision(2)
          << mo.t60Late.value << " (" << std::setprecision(0) << 100.0 * mo.twoStageShare.value << " %) |" << std::setprecision(2);
        paar(sa.t60LeastSquares, mo.t60LeastSquares);
        paar(sa.highDecay, mo.highDecay);
        paar(sa.beatingCent, mo.beatingCent);
        paar(sa.brightness[0], mo.brightness[0]);
        paar(sa.brightness[2], mo.brightness[2]);
        paar(sa.levelRange, mo.levelRange);
        paar(sa.levelL, mo.levelL);
        paar(sa.levelR, mo.levelR);
        paar(sa.direct, mo.direct);
        b << ' ' << gegenHolz[0].deviationDb[i] << '/' << gegenHolz[1].deviationDb[i] << ", " << gegenGlas[0].deviationDb[i] << '/'
          << gegenGlas[1].deviationDb[i] << ", " << holzGlas[0].deviationDb[i] << '/' << holzGlas[1].deviationDb[i] << '\n';
    }
    const auto mittel = [](const std::vector<double>& v) {
        double s = 0.0;
        for (const double x : v) s += x;
        return v.empty() ? 0.0 : s / static_cast<double>(v.size());
    };
    b << "Boden, Abweichung vom Mittel der Tastatur, gemittelt ueber die Tasten (L/R): Salamander gegen Holz "
      << mittel(gegenHolz[0].deviationDb) << '/' << mittel(gegenHolz[1].deviationDb) << " dB, gegen Glas "
      << mittel(gegenGlas[0].deviationDb) << '/' << mittel(gegenGlas[1].deviationDb) << " dB, Holz gegen Glas "
      << mittel(holzGlas[0].deviationDb) << '/' << mittel(holzGlas[1].deviationDb) << " dB\n"
      << "Mittel der Tastatur Salamander gegen Holz je Terzband (L, Raum + Mikrofon + Fluegel):";
    const std::vector<double> mitten = thirdOctaveCenters();
    for (std::size_t band = 0; band < mitten.size(); ++band)
        b << ' ' << std::setprecision(0) << mitten[band] << ':' << std::setprecision(1) << gegenHolz[0].meanDb[band];
    b << std::setprecision(2) << "\nPhantome im Bass (v16 / Stufe 0), n: Salamander / Modell in dB gegen den Querteilton\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        if (tasten[i].midi > kPhantomTo) continue;
        b << tasten[i].midi << ':';
        for (const auto& [n, db] : salamander[i].phantoms)
        {
            b << ' ' << n << ' ' << db << " / ";
            const auto it = std::find_if(modell[i].phantoms.begin(), modell[i].phantoms.end(), [n = n](const auto& p) { return p.first == n; });
            if (it != modell[i].phantoms.end())
                b << it->second;
            else
                b << '-';
            b << ';';
        }
        b << '\n';
    }
    std::ofstream(ziel / "vergleich.txt", std::ios::binary) << b.str();
    MESSAGE(b.str());

    // einige Toene des Modells zum Ansehen und Hoeren (32-bit float, wie gerechnet)
    for (const int midi : {36, 39, 60, 84, 108})
        for (const int stufe : {-30, -8, 0})
        {
            const lumi::loop::Sound k = modelltest::ton(holz, midi, stufe);
            const std::filesystem::path wav = ziel / ("modell_" + std::to_string(midi) + "_" + std::to_string(stufe) + ".wav");
            CHECK(lumi::audio::writeWav(QString::fromStdU16String(wav.u16string()), k.data, rate, lumi::audio::WavDepth::Float32)
                      .written);
        }
    for (const KeyValues& w : modell)
    {
        CAPTURE(w.midi);
        CHECK((w.t60Early.count > 0 || w.t60LeastSquares.count > 0));
    }
}

namespace
{

/// Der linke Kanal eines Tons in Stereo, bis vor die Blende am Ende, gemessen mit den Huellkurven.
Result linksGemessen(std::span<const float> stereo, int rate, int midi)
{
    auto [links, rechts] = separate(stereo);
    std::vector<double> summe(links.size());
    for (std::size_t i = 0; i < summe.size(); ++i) summe[i] = links[i] + rechts[i];
    links.resize(endBeforeFade(summe, rate));
    return miss(links, rate, keyFrequency(midi), lumi::core_models::fft());
}

struct BildKurve
{
    QString name;
    QColor farbe;
    Result messung;
};

/// Ein Bild je Taste: drei Zeilen (Teilton 1–3), jede Kurve auf ihre Spitze zu Beginn bezogen.
QImage huellkurvenBild(int midi, const std::vector<BildKurve>& kurven, double bisS, double kUnten = -90.0)
{
    constexpr int kBreite = 1600;
    constexpr int kZeile = 330;
    constexpr int kRandL = 60;
    constexpr int kRandR = 560;
    constexpr int kRandO = 30;
    QImage bild(kBreite, 3 * kZeile + 10, QImage::Format_ARGB32);
    bild.fill(Qt::white);
    QPainter p(&bild);
    p.setRenderHint(QPainter::Antialiasing);
    const double breite = kBreite - kRandL - kRandR;
    const double hoehe = kZeile - kRandO - 30;
    for (int n = 1; n <= 3; ++n)
    {
        const double oben = (n - 1) * kZeile + kRandO;
        const auto x = [&](double s) { return kRandL + breite * s / bisS; };
        const auto y = [&](double db) { return oben + hoehe * std::clamp(db, kUnten, 0.0) / kUnten; };
        p.setPen(QColor(225, 225, 225));
        for (int s = 0; s <= static_cast<int>(bisS); ++s) p.drawLine(QPointF(x(s), y(0.0)), QPointF(x(s), y(kUnten)));
        for (int db = 0; db >= static_cast<int>(kUnten); db -= 10) p.drawLine(QPointF(x(0.0), y(db)), QPointF(x(bisS), y(db)));
        p.setPen(Qt::black);
        p.drawText(QPointF(kRandL, oben - 8),
                   QStringLiteral("MIDI %1, Teilton %2 — Pegel in dB gegen die Spitze zu Beginn, Raster 1 s / 10 dB").arg(midi).arg(n));
        for (int db = 0; db >= static_cast<int>(kUnten); db -= 20) p.drawText(QPointF(8, y(db) + 4), QString::number(db));
        double legende = oben + 16;
        for (const BildKurve& k : kurven)
        {
            const Partial* t = k.messung.partial(n);
            if (t == nullptr || t->levelDb.empty()) continue;
            double spitze = -300.0;
            const auto anfang = static_cast<std::size_t>(0.1 / k.messung.stepS);
            for (std::size_t i = 0; i < std::min(anfang + 1, t->levelDb.size()); ++i) spitze = std::max(spitze, t->levelDb[i]);
            QPainterPath pfad;
            for (std::size_t i = 0; i < t->levelDb.size(); ++i)
            {
                const double s = static_cast<double>(i) * k.messung.stepS;
                if (s > bisS) break;
                const QPointF punkt(x(s), y(t->levelDb[i] - spitze));
                if (i == 0)
                    pfad.moveTo(punkt);
                else
                    pfad.lineTo(punkt);
            }
            p.setPen(QPen(k.farbe, 1.4));
            p.drawPath(pfad);
            QString text = k.name;
            if (t->decay.detected)
                text += QStringLiteral(": T60 %1").arg(t->decay.t60Early, 0, 'f', 1) +
                        (t->decay.twoStage ? QStringLiteral(" / %1 s, Knick %2 s").arg(t->decay.t60Late, 0, 'f', 1).arg(t->decay.kinkS, 0, 'f', 1)
                                                 : QStringLiteral(" s, eine Stufe")) +
                        QStringLiteral(", gemessen %1–%2 s").arg(t->decay.fromS, 0, 'f', 1).arg(t->decay.toS, 0, 'f', 1);
            else
                text += QStringLiteral(": kein Abklingen");
            QString zweite = t->beating.detected ? QStringLiteral("    Schwebung %1 Hz, Einbruch %2 dB (Grundschwingung %3 dB)")
                                                        .arg(t->beating.frequency, 0, 'f', 2)
                                                        .arg(t->beating.dipDb, 0, 'f', 1)
                                                        .arg(t->beating.depthDb, 0, 'f', 1)
                                                  : QStringLiteral("    keine Schwebung erkannt");
            p.setPen(k.farbe);
            p.drawText(QPointF(kBreite - kRandR + 10, legende), text);
            p.drawText(QPointF(kBreite - kRandR + 10, legende + 16), zweite);
            legende += 40;
        }
    }
    return bild;
}

}  // namespace

TEST_CASE("Loop Salamander 31d-7 Bilder der Huellkurven (LUMIVIZ_31D7_BILD)")
{
    // P8 a 7: vor dem Setzen ansehen, ob die Messung die Einbrueche beider Seiten trifft und wie γ und δ sie
    // formen — Salamander v12 gegen das Modell an Stufe −8 (V1 a), linker Kanal; das Modell mit der
    // Vorgabe (γ = δ = 0) und zwei Einstellungen von Hand
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_BILD");
    const QString salamanderOrdner = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderOrdner.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_BILD=<Ordner> mit LUMIVIZ_SALAMANDER=<Ordner> legt je Taste ein Bild der Huellkurven ab");
        return;
    }
    std::unique_ptr<QGuiApplication> anwendung;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) anwendung = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::filesystem::path ordner = salamanderOrdner.toStdU16String();
    lumi::loop::toneCache().clear();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");

    struct Einstellung
    {
        QString name;
        QColor farbe;
        double gammaGrad;
        double deltaCent;
    };
    const std::vector<Einstellung> einstellungen{{QStringLiteral("Modell γ = 0"), QColor(150, 150, 150), 0.0, 0.0},
                                                 {QStringLiteral("Modell γ = 20°, δ = 2 Cent"), QColor(30, 90, 220), 20.0, 2.0},
                                                 {QStringLiteral("Modell γ = 45°, δ = 2 Cent"), QColor(220, 50, 40), 45.0, 2.0}};
    constexpr int kEbene = 12;
    const std::vector<int> tasten{24, 33, 42, 60, 81};
    for (const int midi : tasten)
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> alle = salamanderKeys();
        const SalamanderKey& st = *std::find_if(alle.begin(), alle.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, st, kEbene));
        REQUIRE(wav.has_value());
        std::vector<BildKurve> kurven{{QStringLiteral("Salamander v%1").arg(kEbene), Qt::black, linksGemessen(wav->stereo, wav->rate, midi)}};
        for (const Einstellung& e : einstellungen)
        {
            lumi::core_models::hammer::HammerString saite = lumi::core_models::hammer::defaultHammerString();
            saite.polarizationAngleDegrees = {{{lumi::core_models::hammer::kKeyMin, e.gammaGrad}, {lumi::core_models::hammer::kKeyMax, e.gammaGrad}}, {}};
            saite.polarizationCent = {{{lumi::core_models::hammer::kKeyMin, e.deltaCent}, {lumi::core_models::hammer::kKeyMax, e.deltaCent}}, {}};
            const lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            const lumi::loop::Sound klang = modelltest::ton(instrument, midi, modelltest::stufeVonEbene(kEbene));
            kurven.push_back({e.name, e.farbe, linksGemessen(klang.data, modelltest::kRate, midi)});
        }
        for (const BildKurve& k : kurven) CHECK(k.messung.detected);
        const QImage bild = huellkurvenBild(midi, kurven, midi <= 72 ? 11.0 : 7.0);
        const std::filesystem::path pfad = ziel / ("huellkurven_" + std::to_string(midi) + ".png");
        CHECK(bild.save(QString::fromStdU16String(pfad.u16string())));
    }
    MESSAGE("Bilder unter " << ziel.string());
}

TEST_CASE("Loop Salamander KQ32 zwei Stufen je Ebene (LUMIVIZ_KQ32_TASTE)")
{
    // S203, KQ32 a: an einer Taste je Ebene Teilton 1 — die zwei Stufen der Messung und die Huellkurve als Text
    // (Zeit, Pegel) nach LUMIVIZ_KQ32_AUS, um die Anpassung gegen ein Bild zu pruefen
    const QString tasteText = qEnvironmentVariable("LUMIVIZ_KQ32_TASTE");
    const QString salamanderOrdner = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    const QString aus = qEnvironmentVariable("LUMIVIZ_KQ32_AUS");
    if (tasteText.isEmpty() || salamanderOrdner.isEmpty())
    {
        MESSAGE("LUMIVIZ_KQ32_TASTE=<midi> mit LUMIVIZ_SALAMANDER=<Ordner> (und LUMIVIZ_KQ32_AUS=<Ordner>) misst je Ebene");
        return;
    }
    const int midi = tasteText.toInt();
    const std::vector<SalamanderKey> alle = salamanderKeys();
    const auto st = std::find_if(alle.begin(), alle.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
    REQUIRE(st != alle.end());
    const std::filesystem::path ordner = salamanderOrdner.toStdU16String();
    for (const int ebene : {6, 12, 16})
    {
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, *st, ebene));
        REQUIRE(wav.has_value());
        const Result e = linksGemessen(wav->stereo, wav->rate, midi);
        REQUIRE(e.detected);
        const Partial* t = e.partial(1);
        REQUIRE(t != nullptr);
        const Decay& a = t->decay;
        MESSAGE("v" << ebene << ": zwei Stufen " << a.twoStage << ", frueh " << a.t60Early << " s, spaet " << a.t60Late
                    << " s, Knick " << a.kinkS << " s, Bereich " << a.fromS << " … " << a.toS << " s, Schritt " << e.stepS);
        if (!aus.isEmpty())
        {
            std::filesystem::create_directories(aus.toStdU16String());
            std::ofstream f(std::filesystem::path(aus.toStdU16String()) / ("kq32_" + std::to_string(midi) + "_v" + std::to_string(ebene) + ".txt"));
            for (std::size_t i = 0; i < t->levelDb.size(); ++i) f << i * e.stepS << '\t' << t->levelDb[i] << '\n';
        }
    }
}

TEST_CASE("Loop Salamander 31d-7 was die Tiefe im Chor bestimmt (LUMIVIZ_31D7_TIEFE)")
{
    // SZ1 a: an Tasten mit drei Saiten bei fester Vorgabe je eine Groesse veraendert — die zweite Ebene, die
    // Verstimmung der Saiten, ein ungleicher Stoss des Hammers (seit 7.2 ueber `stossLeise`/`stossLaut`);
    // je Fall die Tiefe der Einbrueche (Teilton 1–3, linker Kanal, Stufe −8) und Bilder gegen Salamander v12
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_TIEFE");
    const QString salamanderOrdner = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderOrdner.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_TIEFE=<Ordner> mit LUMIVIZ_SALAMANDER=<Ordner> untersucht die Tiefe der Einbrueche im Chor");
        return;
    }
    std::unique_ptr<QGuiApplication> anwendung;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) anwendung = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::filesystem::path ordner = salamanderOrdner.toStdU16String();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE(gelesen.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);

    struct Fall
    {
        QString name;
        QColor farbe;
        int bild;  ///< 0: zweite Ebene und Verstimmung, 1: Stoss des Hammers
        double gammaGrad = 0.0;
        double deltaCent = 0.0;
        double verstimmungFaktor = 1.0;
        double stoss = 0.0;  ///< u (US2 a): 1 + u : 1 : 1 − u
        double spaetFaktor = 1.0;  ///< `lateDecay` der Vorgabe mal so viel (US7: die zweite Stufe an 81)
    };
    const std::vector<Fall> faelle{
        {QStringLiteral("Vorgabe"), QColor(150, 150, 150), 2},
        {QStringLiteral("γ = 20°, δ = 2 Cent"), QColor(30, 90, 220), 0, 20.0, 2.0},
        {QStringLiteral("γ = 20°, δ = 0"), QColor(0, 160, 160), 0, 20.0, 0.0},
        {QStringLiteral("Verstimmung 0"), QColor(220, 50, 40), 0, 0.0, 0.0, 0.0},
        {QStringLiteral("Verstimmung × 0,5"), QColor(230, 140, 20), 0, 0.0, 0.0, 0.5},
        {QStringLiteral("Verstimmung × 2"), QColor(140, 60, 170), 0, 0.0, 0.0, 2.0},
        // u = 0,25 ist der Stoss 1 : 0,8 : 0,6 der ersten Untersuchung (auf das Mittel bezogen)
        {QStringLiteral("Stoss u = 0,25"), QColor(30, 90, 220), 1, 0.0, 0.0, 1.0, 0.25},
        {QStringLiteral("Stoss u = 0,6"), QColor(220, 50, 40), 1, 0.0, 0.0, 1.0, 0.6},
        {QStringLiteral("Stoss u = 0,25, γ = 20°, δ = 2 Cent"), QColor(0, 160, 160), 1, 20.0, 2.0, 1.0, 0.25},
        {QStringLiteral("Stoss u = 0,25, lateDecay × 3"), QColor(230, 140, 20), 1, 0.0, 0.0, 1.0, 0.25, 3.0},
    };
    const auto tiefen = [](const Result& e) {
        std::vector<double> t;
        for (int k = 1; k <= 3; ++k)
            if (const Partial* teil = e.partial(k); teil != nullptr && teil->beating.detected) t.push_back(teil->beating.dipDb);
        return t;
    };
    const auto text = [](const std::vector<double>& t) {
        std::ostringstream s;
        s << std::fixed << std::setprecision(1);
        for (const double x : t) s << x << ' ';
        if (t.empty()) s << "- ";
        return s.str();
    };

    constexpr int kEbene = 12;
    std::ostringstream bericht;
    bericht << "Tiefe der Einbrueche, Teilton 1-3 mit erkannter Schwebung, linker Kanal, v12 / Stufe -8 (dB)\n";
    for (const int midi : {60, 66, 81})
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> alle = salamanderKeys();
        const SalamanderKey& st = *std::find_if(alle.begin(), alle.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, st, kEbene));
        REQUIRE(wav.has_value());
        const BildKurve sal{QStringLiteral("Salamander v%1").arg(kEbene), Qt::black, linksGemessen(wav->stereo, wav->rate, midi)};
        const auto it = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        bericht << "MIDI " << midi << ": Salamander v12 " << text(tiefen(sal.messung)) << "| tiefe_db v6-v16 " << std::fixed
                << std::setprecision(1) << (it != salamander.end() ? it->depthDb.value : 0.0) << '\n';
        std::array<std::vector<BildKurve>, 2> bilder{std::vector<BildKurve>{sal}, std::vector<BildKurve>{sal}};
        for (const Fall& f : faelle)
        {
            lumi::core_models::hammer::HammerString saite = lumi::core_models::hammer::defaultHammerString();
            const auto ueberall = [](double wert) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, wert}, {lumi::core_models::hammer::kKeyMax, wert}}, {}};
            };
            saite.polarizationAngleDegrees = ueberall(f.gammaGrad);
            saite.polarizationCent = ueberall(f.deltaCent);
            for (lumi::core_models::NoteValue& p : saite.detuneCent.points) p.value *= f.verstimmungFaktor;
            for (lumi::core_models::NoteValue& p : saite.decayLateS.points) p.value *= f.spaetFaktor;
            saite.impulseSoft = ueberall(f.stoss);
            saite.impulseLoud = ueberall(f.stoss);
            const lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            const lumi::loop::Sound klang = modelltest::ton(instrument, midi, modelltest::stufeVonEbene(kEbene));
            const BildKurve kurve{f.name, f.farbe, linksGemessen(klang.data, modelltest::kRate, midi)};
            CHECK(kurve.messung.detected);
            bericht << "  " << f.name.toStdString() << ": " << text(tiefen(kurve.messung)) << '\n';
            if (f.bild == 2)
            {
                bilder[0].push_back(kurve);
                bilder[1].push_back(kurve);
            }
            else
                bilder[static_cast<std::size_t>(f.bild)].push_back(kurve);
        }
        for (std::size_t b = 0; b < 2; ++b)
        {
            // bis −160 dB: auch, was unter dem Rauschen von Salamander liegt (US6 a, der Scheinwert an 81)
            const QImage bild = huellkurvenBild(midi, bilder[b], midi <= 72 ? 11.0 : 7.0, -160.0);
            const std::filesystem::path pfad = ziel / ("tiefe_" + std::to_string(midi) + (b == 0 ? "_ebene_verstimmung" : "_stoss") + ".png");
            CHECK(bild.save(QString::fromStdU16String(pfad.u16string())));
        }
    }
    std::ofstream(ziel / "tiefe.txt", std::ios::binary) << bericht.str();
    MESSAGE(bericht.str());
}

TEST_CASE("Loop Salamander 31d-7 Raster aus Stoss und γ (LUMIVIZ_31D7_RASTER)")
{
    // SZ2 a, Kipppunkt: laesst sich der Stoss je Saite getrennt von γ setzen? Je Taste ein Raster, gemessen ueber
    // alle 16 Stufen wie beim Setzen; reagieren Knick und Tiefe verschieden auf beide, sind sie trennbar
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_RASTER");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_RASTER=<Ordner> rechnet ein Raster aus Stoss je Saite und γ an MIDI 60 und 66");
        return;
    }
    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE(gelesen.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);
    const std::vector<int> tasten{60, 66};

    std::ostringstream bericht;
    bericht << std::fixed << std::setprecision(2)
            << "Raster: Stoss 1+u : 1 : 1-u, γ mit δ = 2 Cent; je Taste verdichtet ueber 16 Stufen (wie beim Setzen)\n"
            << "Taste | u | γ | Knick s (Anteil zwei Stufen) | T60 frueh / spaet s | Tiefe dB (Anzahl) | Schwebung Cent\n";
    for (const int midi : tasten)
    {
        const auto it = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(it != salamander.end());
        bericht << midi << " | Salamander | | " << it->kinkS.value << " (" << it->twoStageShare.value << ") | " << it->t60Early.value << " / "
                << it->t60Late.value << " | " << it->depthDb.value << " (" << it->depthDb.count << ") | " << it->beatingCent.value << '\n';
    }
    for (const double u : {0.0, 0.2, 0.4, 0.6})
        for (const double gammaGrad : {0.0, 10.0, 20.0})
        {
            lumi::core_models::hammer::HammerString saite = lumi::core_models::hammer::defaultHammerString();
            const auto ueberall = [](double wert) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, wert}, {lumi::core_models::hammer::kKeyMax, wert}}, {}};
            };
            saite.polarizationAngleDegrees = ueberall(gammaGrad);
            saite.polarizationCent = ueberall(gammaGrad > 0.0 ? 2.0 : 0.0);
            saite.impulseSoft = ueberall(u);
            saite.impulseLoud = ueberall(u);
            const std::vector<KeyValues> m =
                modelltest::verdichteAlle(tasten, modelltest::messeTasten(modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite), tasten));
            lumi::loop::toneCache().clear();
            for (const KeyValues& w : m)
                bericht << w.midi << " | " << u << " | " << gammaGrad << " | " << w.kinkS.value << " (" << w.twoStageShare.value << ") | "
                        << w.t60Early.value << " / " << w.t60Late.value << " | " << w.depthDb.value << " (" << w.depthDb.count << ") | "
                        << w.beatingCent.value << '\n';
        }
    std::ofstream(ziel / "raster.txt", std::ios::binary) << bericht.str();
    MESSAGE(bericht.str());
}

TEST_CASE("Loop Salamander 31d-7 B die zweite Stufe im Diskant (LUMIVIZ_31D7_DISKANT)")
{
    // 7.4 (US7 a): an 75, 81, 84 fehlt dem Modell die zweite Stufe (Befund S154). Je Taste von der Vorgabe aus je ein
    // Schritt mehr hin zu den Werten von Salamander — Stoss, Late decay, Decay, staerkerer Stoss, mehr Verstimmung —
    // gegen Salamander v12 an Stufe −8; Bilder bis −120 dB und ein Bericht je Teilton
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_DISKANT");
    const QString salamanderOrdner = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderOrdner.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_DISKANT=<Ordner> mit LUMIVIZ_SALAMANDER=<Ordner> untersucht die zweite Stufe an 75, 81, 84");
        return;
    }
    std::unique_ptr<QGuiApplication> anwendung;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) anwendung = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::filesystem::path ordner = salamanderOrdner.toStdU16String();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE(gelesen.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);

    struct Fall
    {
        QString name;
        QColor farbe;
        double stoss = 0.0;
        bool spaetWieSalamander = false;
        bool fruehWieSalamander = false;
        double verstimmungFaktor = 1.0;
        bool verstimmungWieSchwebung = false;  ///< die Verstimmung = die Schwebung von Salamander in Cent (RB1-1, S154)
    };
    const std::vector<Fall> faelle{
        {QStringLiteral("Vorgabe"), QColor(150, 150, 150)},
        {QStringLiteral("u = 0,25, Decay, Late decay wie Salamander, Verstimmung = Schwebung Salamander"), QColor(0, 130, 0), 0.25,
         true, true, 1.0, true},
        {QStringLiteral("u = 0,25"), QColor(30, 90, 220), 0.25},
        {QStringLiteral("u = 0,25, Late decay wie Salamander"), QColor(0, 160, 160), 0.25, true},
        {QStringLiteral("u = 0,25, Decay und Late decay wie Salamander"), QColor(220, 50, 40), 0.25, true, true},
        {QStringLiteral("u = 0,6, Decay und Late decay wie Salamander"), QColor(230, 140, 20), 0.6, true, true},
        {QStringLiteral("u = 0,25, Decay, Late decay wie Salamander, Verstimmung × 3"), QColor(140, 60, 170), 0.25, true, true, 3.0},
    };
    constexpr int kEbene = 12;
    std::ostringstream bericht;
    bericht << std::fixed << std::setprecision(2)
            << "Zweite Stufe im Diskant, linker Kanal, v12 / Stufe -8: je Teilton T60 frueh / spaet (zwei Stufen?), Knick, Einbruch\n";
    const auto zeile = [&bericht](const QString& name, const Result& e) {
        bericht << "  " << name.toStdString() << ':';
        for (int n = 1; n <= 3; ++n)
        {
            const Partial* t = e.partial(n);
            bericht << " | T" << n << ' ';
            if (t == nullptr || !t->decay.detected)
            {
                bericht << '-';
                continue;
            }
            bericht << t->decay.t60Early << " / " << t->decay.t60Late << (t->decay.twoStage ? " (2)" : " (1)") << " Knick "
                    << t->decay.kinkS << " Einbruch " << (t->beating.detected ? t->beating.dipDb : 0.0);
        }
        bericht << '\n';
    };
    for (const int midi : {75, 81, 84})
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> alle = salamanderKeys();
        const SalamanderKey& st = *std::find_if(alle.begin(), alle.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, st, kEbene));
        REQUIRE(wav.has_value());
        const auto sw = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(sw != salamander.end());
        bericht << "MIDI " << midi << " (Salamander v6-v16: T60 frueh " << sw->t60Early.value << ", spaet " << sw->t60Late.value << ", Knick "
                << sw->kinkS.value << ")\n";
        std::vector<BildKurve> kurven{{QStringLiteral("Salamander v%1").arg(kEbene), Qt::black, linksGemessen(wav->stereo, wav->rate, midi)}};
        zeile(kurven.front().name, kurven.front().messung);
        for (const Fall& f : faelle)
        {
            lumi::core_models::hammer::HammerString saite = lumi::core_models::hammer::defaultHammerString();
            const auto ueberall = [](double wert) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, wert}, {lumi::core_models::hammer::kKeyMax, wert}}, {}};
            };
            saite.impulseSoft = ueberall(f.stoss);
            saite.impulseLoud = ueberall(f.stoss);
            if (f.spaetWieSalamander) saite.decayLateS.deviations = {{midi, sw->t60Late.value}};
            if (f.fruehWieSalamander) saite.decayS.deviations = {{midi, sw->t60Early.value}};
            const double cent = lumi::core_models::valueAtNote(saite.detuneCent, midi, lumi::core_models::Scale::Linear);
            saite.detuneCent.deviations = {{midi, f.verstimmungWieSchwebung ? sw->beatingCent.value : cent * f.verstimmungFaktor}};
            bericht << "    (" << f.name.toStdString() << ": Verstimmung " << saite.detuneCent.deviations.front().value << " Cent)\n";
            const lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            const lumi::loop::Sound klang = modelltest::ton(instrument, midi, modelltest::stufeVonEbene(kEbene));
            kurven.push_back({f.name, f.farbe, linksGemessen(klang.data, modelltest::kRate, midi)});
            CHECK(kurven.back().messung.detected);
            zeile(f.name, kurven.back().messung);
        }
        const QImage bild = huellkurvenBild(midi, kurven, 7.0, -120.0);
        CHECK(bild.save(QString::fromStdU16String((ziel / ("diskant_" + std::to_string(midi) + ".png")).u16string())));
    }
    std::ofstream(ziel / "diskant.txt", std::ios::binary) << bericht.str();
    MESSAGE(bericht.str());
}

TEST_CASE("Loop Salamander 31d-7 B Blindanteil am Steg aus dem Koerper (LUMIVIZ_31D7_BLIND)")
{
    // RB1 a: der Befund am Koerper vor den Umfangsfragen — je Taste mit Stegpunkt und je Teilton 1–6 der Vorgabe die
    // Mobilitaet Y am Stegpunkt (MAESSTRO Gl. 10, alle Moden des mitgelieferten Steinway D) und das Verhaeltnis
    // Im Y / Re Y; dazu der Median ueber ±2 Tasten. Bild und Tabelle; neben den Tasten von Salamander dessen Anteil
    // zweistufiger Messungen
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_BLIND");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_BLIND=<Ordner> rechnet Im Y / Re Y am Stegpunkt je Taste und Teilton");
        return;
    }
    std::unique_ptr<QGuiApplication> anwendung;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) anwendung = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::shared_ptr<const lumi::loop::SoundboardInSound> boden = lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(boden, "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE(gelesen.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);
    const lumi::core_models::hammer::HammerString& vorgabe = lumi::core_models::hammer::defaultHammerString();

    constexpr int kTeiltoene = 6;
    std::map<int, std::array<std::complex<double>, kTeiltoene>> y;      // je Taste
    std::map<int, std::array<std::complex<double>, kTeiltoene>> terz;   // Mittel von Y ueber das Terzband um den Teilton
    double hoechsteMode = 0.0;
    for (const lumi::body::ModeInBody& m : boden->modes) hoechsteMode = std::max(hoechsteMode, m.frequencyHz);
    for (int midi = lumi::core_models::hammer::kKeyMin; midi <= lumi::core_models::hammer::kKeyMax; ++midi)
    {
        const int stegpunkt = lumi::loop::bridgePointOf(boden->body, midi);
        if (stegpunkt < 0) continue;
        const double b = lumi::core_models::valueAtNote(vorgabe.inharmonicity, midi, lumi::core_models::Scale::Logarithmic);
        const double f0 = keyFrequency(midi) / std::sqrt(1.0 + b);
        std::array<std::complex<double>, kTeiltoene> werte{};
        std::array<std::complex<double>, kTeiltoene> band{};
        for (int k = 1; k <= kTeiltoene; ++k)
        {
            const double fk = k * f0 * std::sqrt(1.0 + b * k * k);
            werte[static_cast<std::size_t>(k - 1)] = lumi::body::mobility(boden->modes, static_cast<std::size_t>(stegpunkt), fk);
            // komplexes Mittel ueber das Terzband (Grenzen fk · 10^(±1/20)), 200 Punkte gleich im Logarithmus
            std::complex<double> summe{0.0, 0.0};
            for (int i = 0; i < 200; ++i)
                summe += lumi::body::mobility(boden->modes, static_cast<std::size_t>(stegpunkt),
                                                   fk * std::pow(10.0, (-0.05 + 0.1 * (i + 0.5) / 200.0)));
            band[static_cast<std::size_t>(k - 1)] = summe / 200.0;
        }
        y[midi] = werte;
        terz[midi] = band;
    }
    REQUIRE(!y.empty());
    const auto verhaeltnis = [](std::complex<double> v) { return v.imag() / v.real(); };
    const auto geglaettet = [&](int midi, std::size_t k) {
        std::vector<double> nah;
        for (int m = midi - 2; m <= midi + 2; ++m)
            if (const auto it = y.find(m); it != y.end()) nah.push_back(verhaeltnis(it->second[k]));
        std::nth_element(nah.begin(), nah.begin() + static_cast<std::ptrdiff_t>(nah.size() / 2), nah.end());
        return nah[nah.size() / 2];
    };

    std::ostringstream bericht;
    bericht << std::fixed << std::setprecision(2)
            << "Im Y / Re Y am Stegpunkt (steinway_d), Teilton 1-6 der Vorgabe; [Median ueber +-2 Tasten]; {aus dem Terzband};"
               " Re Y in 1e-4 s/kg; Salamander: Anteil zweistufig; hoechste Mode des Koerpers "
            << hoechsteMode << " Hz\n";
    int ueberEins = 0;
    int zahl = 0;
    for (const auto& [midi, werte] : y)
    {
        bericht << midi << " |";
        for (std::size_t k = 0; k < werte.size(); ++k)
        {
            const double v = verhaeltnis(werte[k]);
            bericht << ' ' << v << " [" << geglaettet(midi, k) << "] {" << verhaeltnis(terz.at(midi)[k]) << '}';
            ueberEins += std::abs(v) > 1.0 ? 1 : 0;
            ++zahl;
        }
        bericht << " | Re Y T1 " << 1e4 * werte[0].real();
        if (const auto s = std::find_if(salamander.begin(), salamander.end(), [m = midi](const KeyValues& w) { return w.midi == m; });
            s != salamander.end())
            bericht << " | Salamander " << s->twoStageShare.value;
        bericht << '\n';
    }
    bericht << "|Im/Re| > 1 bei " << ueberEins << " von " << zahl << " Teiltoenen\n";
    std::ofstream(ziel / "blindanteil.txt", std::ios::binary) << bericht.str();
    MESSAGE(bericht.str());

    // Bild: Im/Re (auf ±5 begrenzt) ueber der Taste, Teilton 1–3 als Punkte, der Median als Linie
    constexpr int kBreite = 1400;
    constexpr int kHoehe = 600;
    QImage bild(kBreite, kHoehe, QImage::Format_ARGB32);
    bild.fill(Qt::white);
    QPainter p(&bild);
    p.setRenderHint(QPainter::Antialiasing);
    const auto x = [](double midi) { return 60.0 + (kBreite - 280.0) * (midi - 21.0) / 87.0; };
    const auto yy = [](double v) { return 30.0 + (kHoehe - 70.0) * (5.0 - std::clamp(v, -5.0, 5.0)) / 10.0; };
    p.setPen(QColor(225, 225, 225));
    for (int v = -5; v <= 5; ++v) p.drawLine(QPointF(x(21), yy(v)), QPointF(x(108), yy(v)));
    for (int m = 24; m <= 108; m += 12) p.drawLine(QPointF(x(m), yy(5)), QPointF(x(m), yy(-5)));
    p.setPen(Qt::black);
    for (int v = -5; v <= 5; v += 1) p.drawText(QPointF(20, yy(v) + 4), QString::number(v));
    for (int m = 24; m <= 108; m += 12) p.drawText(QPointF(x(m) - 8, kHoehe - 20), QString::number(m));
    p.drawText(QPointF(60, 18), QStringLiteral("Im Y / Re Y am Stegpunkt (steinway_d) je Taste (MIDI), auf ±5 begrenzt — Punkte: am Teilton, Linie: aus dem komplexen Mittel ueber das Terzband"));
    const std::array<QColor, 3> farben{QColor(30, 90, 220), QColor(220, 50, 40), QColor(0, 150, 60)};
    for (std::size_t k = 0; k < 3; ++k)
    {
        QPainterPath linie;
        bool erster = true;
        for (const auto& [midi, werte] : y)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(farben[k]);
            p.drawEllipse(QPointF(x(midi), yy(verhaeltnis(werte[k]))), 3.0, 3.0);
            const QPointF punkt(x(midi), yy(verhaeltnis(terz.at(midi)[k])));
            if (erster)
                linie.moveTo(punkt);
            else
                linie.lineTo(punkt);
            erster = false;
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(farben[k], 1.5));
        p.drawPath(linie);
        p.drawText(QPointF(kBreite - 200, 60 + 20 * static_cast<double>(k)), QStringLiteral("Teilton %1").arg(k + 1));
    }
    CHECK(bild.save(QString::fromStdU16String((ziel / "blindanteil.png").u16string())));
}

TEST_CASE("Loop Salamander 31d-7 B Moden gegen Ton (LUMIVIZ_31D7_MODEN)")
{
    // SZ3 a, die Probe vor den Umfangsfragen: misst die Teiltonmessung an der Summe der Moden (`hammerTeiltonModen`, je
    // Teilton Σ Im(g·e^(λt)), auf 1/k gewichtet) dasselbe wie am gerechneten Ton (Hammerkontakt, Laengskraft, Boden,
    // linker Kanal, Stufe −8)? An sechs Tasten, mit der Vorgabe und mit Werten nahe Salamander (u = 0,25; Decay, Late
    // decay und Verstimmung wie Salamander)
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_MODEN");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_MODEN=<Ordner> vergleicht die Messung an der Summe der Moden mit der am gerechneten Ton");
        return;
    }
    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE(gelesen.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*gelesen);
    constexpr int kStufe = -8;

    const auto zeile = [](std::ostringstream& b, const char* name, const Result& e) {
        b << "  " << name << ':';
        for (int n = 1; n <= 3; ++n)
        {
            const Partial* t = e.partial(n);
            b << " | T" << n << ' ';
            if (t == nullptr || !t->decay.detected)
            {
                b << '-';
                continue;
            }
            b << t->decay.t60Early << " / " << t->decay.t60Late << (t->decay.twoStage ? " (2)" : " (1)") << " Knick "
              << t->decay.kinkS << " Schwebung " << (t->beating.detected ? t->beating.frequency : 0.0) << " Hz Einbruch "
              << (t->beating.detected ? t->beating.dipDb : 0.0);
        }
        b << '\n';
    };

    std::ostringstream bericht;
    bericht << std::fixed << std::setprecision(2)
            << "Moden gegen Ton, Stufe -8: je Teilton T60 frueh / spaet (Stufen), Knick s, Schwebung Hz, Einbruch dB\n";
    for (const int midi : {33, 48, 60, 66, 81, 84})
    {
        CAPTURE(midi);
        const auto sw = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(sw != salamander.end());
        for (const bool nahe : {false, true})
        {
            lumi::core_models::hammer::HammerString saite = lumi::core_models::hammer::defaultHammerString();
            if (nahe)
            {
                const auto ueberall = [](double wert) {
                    return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, wert}, {lumi::core_models::hammer::kKeyMax, wert}}, {}};
                };
                saite.impulseSoft = ueberall(0.25);
                saite.impulseLoud = ueberall(0.25);
                if (sw->t60Early.count > 0) saite.decayS.deviations = {{midi, sw->t60Early.value}};
                if (sw->t60Late.count > 0) saite.decayLateS.deviations = {{midi, sw->t60Late.value}};
                if (sw->beatingCent.count > 0) saite.detuneCent.deviations = {{midi, sw->beatingCent.value}};
            }
            const double dauerS = midi <= 72 ? 12.0 : 8.0;
            const std::vector<double> summe = modelltest::modenTon(saite, midi, kStufe, dauerS, 12);
            const Result ausModen = miss(summe, modelltest::kRate, keyFrequency(midi), lumi::core_models::fft());
            const lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            const lumi::loop::Sound klang = modelltest::ton(instrument, midi, kStufe);
            const Result ausTon = linksGemessen(klang.data, modelltest::kRate, midi);
            CHECK(ausModen.detected);
            CHECK(ausTon.detected);
            bericht << "MIDI " << midi << (nahe ? " nahe Salamander" : " Vorgabe") << '\n';
            zeile(bericht, "Moden", ausModen);
            zeile(bericht, "Ton  ", ausTon);
        }
    }
    std::ofstream(ziel / "moden_gegen_ton.txt", std::ios::binary) << bericht.str();
    MESSAGE(bericht.str());
}

TEST_CASE("Loop Salamander HS-2 Umfang an den Teiltoenen (LUMIVIZ_HS2_SAL_UMFANG)")
{
    // HS-2 a (S187): `pegelumfang` misst das ganze Signal der ersten 0,3 s (v16 gegen v1) — bei v1 im hohen Diskant zaehlen
    // Anschlaggeraeusch, Raum und Rauschen mit. Hier je Taste und Ebene, je Kanal: der Pegel des ganzen Signals (wie
    // `pegelumfang`), die Summe der Teiltoene 1 … 8 zu Beginn (`anfangDb`, nur die Saite), Teilton 1 allein, die Zahl der
    // gefundenen Teiltoene und das Rauschen vor dem Einsatz. Schreibt die Tafel nach `LUMIVIZ_HS2_SAL_UMFANG=<datei.md>`
    // und die Umfaenge je Taste nach `<datei>.txt` (Taste, ganz, Teiltoene, Teilton 1 — Mittel der Kanaele).
    const QString variable = qEnvironmentVariable("LUMIVIZ_HS2_SAL_UMFANG");
    const QString ordnerText = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || ordnerText.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS2_SAL_UMFANG=<datei.md> mit LUMIVIZ_SALAMANDER=<Ordner> misst den Umfang des Tons an den Teiltoenen");
        return;
    }
    const std::filesystem::path ordner = ordnerText.toStdU16String();
    const std::vector<SalamanderKey> tasten = salamanderKeys();
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    struct Ebene
    {
        double ganz[2]{-300, -300}, teile[2]{-300, -300}, t1[2]{-300, -300}, rauschen[2]{-300, -300};
        int zahl[2]{0, 0};
    };
    std::vector<std::vector<Ebene>> alle(tasten.size(), std::vector<Ebene>(kLayers));
    std::vector<std::string> fehler(tasten.size());
    std::atomic<std::size_t> naechste{0};
    std::vector<std::thread> arbeiter;
    for (unsigned a = 0; a < 8; ++a)
        arbeiter.emplace_back([&] {
            for (std::size_t i = naechste++; i < tasten.size(); i = naechste++)
                for (int e = 1; e <= kLayers; ++e)
                {
                    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, tasten[i], e));
                    if (!wav || wav->rate != 48000)
                    {
                        fehler[i] = salamanderFile(ordner, tasten[i], e).string() + " nicht zu lesen";
                        return;
                    }
                    const auto [l, r] = separate(wav->stereo);
                    Ebene& z = alle[i][static_cast<std::size_t>(e - 1)];
                    for (int k = 0; k < 2; ++k)
                    {
                        const std::vector<double>& ton = k == 0 ? l : r;
                        const ChannelMeasurement m = measureChannel(ton, wav->rate, keyFrequency(tasten[i].midi), fft, false);
                        if (!m.detected) continue;
                        z.ganz[k] = m.levelDb;
                        double summe = 0.0;
                        for (const PartialBrief& t : m.partials)
                            if (t.k <= 8)
                            {
                                summe += std::pow(10.0, t.startDb / 10.0);
                                ++z.zahl[k];
                            }
                        if (summe > 0.0) z.teile[k] = 10.0 * std::log10(summe);
                        if (const PartialBrief* t1 = m.partial(1)) z.t1[k] = t1->startDb;
                        // wie `pegelZuBeginn`: 10·log10(2·Mittel der Quadrate), bis 5 ms vor dem Einsatz
                        const auto vor = static_cast<std::size_t>(std::max(0.0, m.onsetS - 0.005) * wav->rate);
                        if (vor >= 240)
                        {
                            double s = 0.0;
                            for (std::size_t j = 0; j < vor; ++j) s += ton[j] * ton[j];
                            z.rauschen[k] = 10.0 * std::log10(std::max(2.0 * s / static_cast<double>(vor), 1e-30));
                        }
                    }
                }
        });
    for (std::thread& t : arbeiter) t.join();
    for (const std::string& f : fehler) REQUIRE_MESSAGE(f.empty(), f);

    const auto mittel2 = [](double a, double b) {
        if (a <= -299.0) return b;
        if (b <= -299.0) return a;
        return 0.5 * (a + b);
    };
    std::ostringstream o, txt;
    o << std::fixed << std::setprecision(1);
    o << "# HS-2 a: Umfang des Tons an *Salamander* — ganzes Signal gegen Teiltoene (S187)\n\n";
    o << "Mittel der Kanaele, dB (willkuerlicher Bezug). v1 und v16: ganz / Summe Teiltoene 1 … 8 (Zahl links + rechts) / "
         "Teilton 1 / Rauschen vor dem Einsatz.\n\n";
    o << "| Taste | Umfang ganz | Umfang Teiltoene | Umfang Teilton 1 | v1 | v16 |\n|---|---|---|---|---|---|\n";
    txt << "# Taste\tganz\tteiltoene\tteilton1 (dB, v16 gegen v1, Mittel der Kanaele)\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        const Ebene& a = alle[i].front();
        const Ebene& b = alle[i].back();
        const double uGanz = mittel2(b.ganz[0] - a.ganz[0], b.ganz[1] - a.ganz[1]);
        const double uTeile = mittel2(b.teile[0] - a.teile[0], b.teile[1] - a.teile[1]);
        const double uT1 = mittel2(b.t1[0] - a.t1[0], b.t1[1] - a.t1[1]);
        o << "| " << tasten[i].midi << " | " << uGanz << " | " << uTeile << " | " << uT1 << " | " << mittel2(a.ganz[0], a.ganz[1]) << " / "
          << mittel2(a.teile[0], a.teile[1]) << " (" << a.zahl[0] + a.zahl[1] << ") / " << mittel2(a.t1[0], a.t1[1]) << " / "
          << mittel2(a.rauschen[0], a.rauschen[1]) << " | " << mittel2(b.ganz[0], b.ganz[1]) << " / " << mittel2(b.teile[0], b.teile[1])
          << " (" << b.zahl[0] + b.zahl[1] << ") / " << mittel2(b.t1[0], b.t1[1]) << " / " << mittel2(b.rauschen[0], b.rauschen[1])
          << " |\n";
        txt << tasten[i].midi << '\t' << uGanz << '\t' << uTeile << '\t' << uT1 << '\n';
    }
    o << "\n## Summe der Teiltoene je Ebene v1 … v16 gegen v16, ab Taste 72\n\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        if (tasten[i].midi < 72) continue;
        const double oben = mittel2(alle[i].back().teile[0], alle[i].back().teile[1]);
        o << tasten[i].midi << ":";
        for (const Ebene& z : alle[i]) o << ' ' << mittel2(z.teile[0], z.teile[1]) - oben;
        o << "\n\n";
    }
    std::ofstream(variable.toStdString(), std::ios::binary) << o.str();
    std::ofstream((variable + QStringLiteral(".txt")).toStdString(), std::ios::binary) << txt.str();
    MESSAGE("Umfang nach " << variable.toStdString());
}

namespace
{

/// Steigung der Ausgleichsgeraden y(x); NaN unter sechs Punkten (wie `verdichte`).
double hs4Steigung(const std::vector<double>& x, const std::vector<double>& y)
{
    if (x.size() < 6) return std::nan("");
    const auto n = static_cast<double>(x.size());
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        sx += x[i];
        sy += y[i];
        sxx += x[i] * x[i];
        sxy += x[i] * y[i];
    }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}

}  // namespace

TEST_CASE("Loop Salamander HS4-1 Helligkeit nachgeprueft (LUMIVIZ_HS4_SAL_HELL)")
{
    // HS4-1 a (S187): die Zielgroesse `helligkeit_n` (V1 a: je Kanal Steigung von Teilton n − 1 je dB Teilton 1 ueber
    // die Ebenen, in denen beide gefunden sind, Median der Kanaele) in vier Fassungen: (A) wie V1 a, (B) je dB der Summe
    // der Teiltoene 1 … 8, (C) wie A, nur Teiltoene in allen 16 Ebenen beider Kanaele, (D) wie A nur ueber v6 … v16.
    // Dazu je Ebene die Pegel der Teiltoene gegen Teilton 1 (Mittel der Kanaele) und die Zahl der gefundenen. Schreibt
    // `<datei.md>` und `<datei>.txt` (Taste, Fassung, Steigungen n = 2 … 8).
    const QString variable = qEnvironmentVariable("LUMIVIZ_HS4_SAL_HELL");
    const QString ordnerText = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || ordnerText.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS4_SAL_HELL=<datei.md> mit LUMIVIZ_SALAMANDER=<Ordner> prueft die Helligkeit je Staerke an Salamander nach");
        return;
    }
    const std::filesystem::path ordner = ordnerText.toStdU16String();
    std::vector<SalamanderKey> tasten;
    for (const SalamanderKey& t : salamanderKeys())
        if (t.midi == 60 || t.midi == 72 || t.midi == 84 || t.midi == 96 || t.midi == 105) tasten.push_back(t);
    REQUIRE(tasten.size() == 5);
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    // je Taste, Ebene, Kanal: Teilton 1 … 8 (NaN = nicht gefunden) und die Summe
    struct Kanal
    {
        std::array<double, 8> t;
        double summe = std::nan("");
    };
    std::vector<std::vector<std::array<Kanal, 2>>> alle(tasten.size(), std::vector<std::array<Kanal, 2>>(kLayers));
    std::vector<std::thread> arbeiter;
    for (std::size_t i = 0; i < tasten.size(); ++i)
        arbeiter.emplace_back([&, i] {
            for (int e = 1; e <= kLayers; ++e)
            {
                const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(ordner, tasten[i], e));
                if (!wav) continue;
                const auto [l, r] = separate(wav->stereo);
                for (int k = 0; k < 2; ++k)
                {
                    Kanal& z = alle[i][static_cast<std::size_t>(e - 1)][static_cast<std::size_t>(k)];
                    z.t.fill(std::nan(""));
                    const ChannelMeasurement m = measureChannel(k == 0 ? l : r, wav->rate, keyFrequency(tasten[i].midi), fft, false);
                    if (!m.detected) continue;
                    double s = 0.0;
                    for (const PartialBrief& t : m.partials)
                        if (t.k >= 1 && t.k <= 8)
                        {
                            z.t[static_cast<std::size_t>(t.k - 1)] = t.startDb;
                            s += std::pow(10.0, t.startDb / 10.0);
                        }
                    if (s > 0.0) z.summe = 10.0 * std::log10(s);
                }
            }
        });
    for (std::thread& t : arbeiter) t.join();

    std::ostringstream o, txt;
    o << std::fixed << std::setprecision(2) << "# HS4-1 a: Helligkeit je Staerke an *Salamander*, nachgeprueft (S187)\n\n";
    for (std::size_t i = 0; i < tasten.size(); ++i)
    {
        const auto& ebenen = alle[i];
        // C: Teiltoene, die in allen Ebenen beider Kanaele gefunden sind
        std::array<bool, 8> ueberall{};
        for (int n = 1; n <= 8; ++n)
        {
            bool ja = true;
            for (const auto& e : ebenen)
                for (const Kanal& k : e) ja = ja && std::isfinite(k.t[static_cast<std::size_t>(n - 1)]);
            ueberall[static_cast<std::size_t>(n - 1)] = ja;
        }
        o << "## Taste " << tasten[i].midi << "\n\n| Fassung | n = 2 … 8 |\n|---|---|\n";
        const char* namen[] = {"A wie V1 a (je dB Teilton 1)", "B je dB Summe der Teiltoene", "C wie A, nur Teiltoene in allen Ebenen",
                               "D wie A, nur v6 … v16"};
        for (int fassung = 0; fassung < 4; ++fassung)
        {
            o << "| " << namen[fassung] << " |";
            txt << tasten[i].midi << '\t' << static_cast<char>('A' + fassung);
            for (int n = 2; n <= 8; ++n)
            {
                std::vector<double> je;
                for (int k = 0; k < 2; ++k)
                {
                    std::vector<double> x, y;
                    for (std::size_t e = 0; e < ebenen.size(); ++e)
                    {
                        if (fassung == 3 && e < 5) continue;
                        const Kanal& z = ebenen[e][static_cast<std::size_t>(k)];
                        const double t1 = z.t[0], tn = z.t[static_cast<std::size_t>(n - 1)];
                        if (!std::isfinite(t1) || !std::isfinite(tn)) continue;
                        x.push_back(fassung == 1 ? z.summe : t1);
                        y.push_back(tn - t1);
                    }
                    if (fassung == 2 && !ueberall[static_cast<std::size_t>(n - 1)]) x.clear();
                    const double s = hs4Steigung(x, y);
                    if (std::isfinite(s)) je.push_back(s);
                }
                double w = std::nan("");
                if (je.size() == 2) w = 0.5 * (je[0] + je[1]);
                if (je.size() == 1) w = je[0];
                o << ' ' << w;
                txt << '\t' << w;
            }
            o << " |\n";
            txt << '\n';
        }
        o << "\nJe Ebene (Mittel der Kanaele): Teilton 1, Summe, Teiltoene 2 … 8 gegen 1 (– = nicht gefunden), Zahl gefunden\n\n";
        for (std::size_t e = 0; e < ebenen.size(); ++e)
        {
            const auto mittel = [&](auto feld) {
                double s = 0;
                int n = 0;
                for (const Kanal& k : ebenen[e])
                    if (const double v = feld(k); std::isfinite(v))
                    {
                        s += v;
                        ++n;
                    }
                return n > 0 ? s / n : std::nan("");
            };
            int gefunden = 0;
            for (const Kanal& k : ebenen[e])
                for (const double v : k.t) gefunden += std::isfinite(v) ? 1 : 0;
            o << "v" << e + 1 << ": " << std::setprecision(1) << mittel([](const Kanal& k) { return k.t[0]; }) << " / "
              << mittel([](const Kanal& k) { return k.summe; }) << " |";
            for (int n = 2; n <= 8; ++n)
            {
                const double v = mittel([n](const Kanal& k) { return k.t[static_cast<std::size_t>(n - 1)] - k.t[0]; });
                if (std::isfinite(v))
                    o << ' ' << v;
                else
                    o << " –";
            }
            o << " | " << gefunden << "\n\n";
        }
        o << std::setprecision(2);
    }
    std::ofstream(variable.toStdString(), std::ios::binary) << o.str();
    std::ofstream((variable + QStringLiteral(".txt")).toStdString(), std::ios::binary) << txt.str();
    MESSAGE("Helligkeit nach " << variable.toStdString());
}
