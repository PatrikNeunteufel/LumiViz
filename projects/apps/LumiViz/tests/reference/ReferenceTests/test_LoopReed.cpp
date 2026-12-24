/**
 ****************************************************************************************
 * @file   test_LoopZunge.cpp
 * @brief  Stufe 34j-7, 34j-8: der Kern `freeReed` im Ton der App — laufender Wind und die mitgelieferten Instrumente
 *         `accordion`, `harmonium`, `melodica`, `harmonica` (docs/audio/Instrumente_IC_Konzept.md 34j-7, 34j-8, ZV3 a,
 *         SK4 a, IK2-8 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Schreiben** (Muster `test_LoopStab.cpp`): `LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN=1` schreibt die vier Vorlagen als
 *   `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des Programms — ohne gestimmte Werte und Bezug. Danach je
 *   Datei `InstrumentTuneTool <datei> --all --reference` und `python asset/loop/instrument_katalog.py`.
 * - **Waechter** (ohne zu stimmen): jede Datei lesbar, Kern `freeReed`, ohne Pedale, ihre Werte die der Vorlage (bis auf
 *   die gestimmten und den Bezug), die gestimmten Kurven und der Bezug Bit fuer Bit wie `werte/zunge_ic.txt` (die
 *   schreibt der Stimmer, `test_InstrumentModelsZunge`), der Ton ueber den Kern Bit fuer Bit wie der Abdruck dort.
 * - Die Faelle der App spielen die mitgelieferten Dateien, wie das Programm.
 *
 * - Ein Kern mit dauernder Anregung bekommt Expression, Pitch und Vibrato der Note als Spuren in den Auftrag; die
 *   Expression wirkt nicht als Pegel hinter dem Ton: eine Expression des Musters gleich einem festen Wert der Spur des
 *   Kerns, Bit fuer Bit.
 * - Ein Crescendo am gehaltenen Ton macht ihn lauter und heller; die Spur Pitch senkt die Tonhoehe ueber das Ventil.
 * - 34j-9: die Hoerliste `zunge_34j` (`LUMIVIZ_34J_WAV=<Hoerort>`) und die Rechenzeit (nur Zahlen).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/ReedTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace reed = lumi::core_models::reed;

namespace
{

constexpr int kRate = 48000;

const reed::Preset& templateValue(std::string_view name)
{
    for (const reed::Preset& v : reed::templates())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return reed::templates().front();
}

QString fileOf(const reed::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Ohne Pedale (eine Zunge hat keinen Daempfer; den Umfang traegt die Tafel, KL4 a).
Keyboard keyboardOf(const reed::ReedPerformance& s)
{
    Keyboard t;
    t.left = PedalArt::None;
    t.center = PedalArt::None;
    t.right = PedalArt::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt — ohne gestimmte Werte und Bezug (die setzt das Werkzeug).
Instrument forWriting(const reed::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(reed::kCoreName.data(), static_cast<qsizetype>(reed::kCoreName.size()));
    s.coreValues = reed::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // meldet die leeren gestimmten — die stimmt das Werkzeug
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

/// Die mitgelieferte Datei einer Vorlage, wie das Programm sie liest.
Instrument readFile(const reed::Preset& v)
{
    QFile file(fileOf(v));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), v.name << " not found — LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i),
                    v.name << " not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
    i.name = QString::fromStdString(v.name);
    return i;
}

/// Das Instrument einer Vorlage aus der mitgelieferten Datei (34j-8; bis dahin am Modell gestimmt).
Instrument instrumentOf(std::string_view name)
{
    return readFile(templateValue(name));
}

double fromHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

std::string hexOf(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

/// Die Bezugsdatei des Kerns (`werte/zunge_ic.txt`): Abdruecke, Bezuege und die gestimmten Kurven je Instrument.
struct Evidence
{
    std::map<std::string, std::string> fingerprint, referenceLv;
    std::map<std::string, std::map<std::string, std::vector<core_models::NoteValue>>> curves;
};

Evidence readEvidence()
{
    Evidence r;
    std::ifstream f(testpaths::folder() / "werte" / "zunge_ic.txt");
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string art, name;
        z >> art >> name;
        if (art == "abdruck" || art == "bezugLv")
            z >> (art == "abdruck" ? r.fingerprint : r.referenceLv)[name];
        else if (art == "kurve")
        {
            std::string which, hex;
            int note = 0;
            z >> which >> note >> hex;
            r.curves[name][which].push_back(core_models::NoteValue{note, fromHex(hex)});
        }
    }
    return r;
}

const Instrument& accordion()
{
    static const Instrument i = instrumentOf("accordion");
    return i;
}

const Instrument& melodica()
{
    static const Instrument i = instrumentOf("melodica");
    return i;
}

/// Der linke Kanal eines Tons.
std::vector<double> left(const Sound& k)
{
    std::vector<double> m;
    for (std::size_t i = 0; i + 1 < k.data.size(); i += 2) m.push_back(k.data[i]);
    return m;
}

double rmsDb(const std::vector<double>& x, double fromS, double toS)
{
    const auto a = static_cast<std::size_t>(fromS * kRate), b = std::min(x.size(), static_cast<std::size_t>(toS * kRate));
    double s = 0.0;
    for (std::size_t i = a; i < b; ++i) s += x[i] * x[i];
    return 10.0 * std::log10(s / static_cast<double>(std::max<std::size_t>(1, b - a)) + 1e-30);
}

/// Der Schwerpunkt des Spektrums ueber die ersten zwanzig Teiltoene (Fenster nach Hann).
double centroidHz(const std::vector<double>& x, double fromS, double f0)
{
    const auto a = static_cast<std::size_t>(fromS * kRate);
    const std::size_t n = 9600;
    double sum = 0.0, weight = 0.0;
    for (int k = 1; k <= 20; ++k)
    {
        std::complex<double> s(0.0, 0.0);
        for (std::size_t i = 0; i < n && a + i < x.size(); ++i)
            s += (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / n)) * x[a + i] *
                 std::exp(std::complex<double>(0.0, -2.0 * std::numbers::pi * k * f0 * static_cast<double>(i) / kRate));
        sum += k * f0 * std::abs(s);
        weight += std::abs(s);
    }
    return sum / weight;
}

double pitchHz(const std::vector<double>& x, double fromS, double toS)
{
    const std::vector<double> piece(x.begin() + static_cast<std::ptrdiff_t>(fromS * kRate), x.begin() + static_cast<std::ptrdiff_t>(toS * kRate));
    const lumi::measure::Pitch th = lumi::measure::pitch(piece, kRate, 30.0, 3000.0);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    REQUIRE_FALSE(hz.empty());
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return hz[hz.size() / 2];
}

ToneSpec tone(int height, int durationMs)
{
    ToneSpec t;
    t.height = height;
    t.durationMs = durationMs;
    return t;
}

}  // namespace

TEST_CASE("Loop reed 34j-8 the bundled reed instruments carry their preset and their tuning")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN") == 1)
        for (const reed::Preset& v : reed::templates())
        {
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(alsJson(forWriting(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --all --reference, then instrument_catalog.py");
        }

    const Evidence b = readEvidence();
    REQUIRE_MESSAGE(b.referenceLv.size() == 4, "werte/zunge_ic.txt missing");
    const core_models::ParameterTable& table = reed::coreType().table;
    int checked = 0;
    for (const reed::Preset& v : reed::templates())
    {
        CAPTURE(v.name);
        const Instrument actual = readFile(v);
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("freeReed"));
        CHECK(s.bodyRef.isEmpty());
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.performance));
        CHECK(core_models::isUnmeasured(table, s.coreValues));
        core_models::Values sanitized = s.coreValues;
        CHECK(core_models::sanitizeValues(table, sanitized).empty());  // vollstaendig gestimmt, mit Bezug
        ++checked;

        // die Werte der Vorlage (gerichtet), ohne die gestimmten und den Bezug
        core_models::Values target = reed::valuesOf(v);
        (void)core_models::sanitizeValues(table, target);  // meldet die leeren gestimmten — die stimmt das Werkzeug
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.tuned || a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }
        // die Stimmung des Werkzeugs gleich der des Stimmers in der Bezugsdatei, Punkt fuer Punkt; der Bezug ebenso
        for (const std::string& n : reed::tunedNames())
        {
            CAPTURE(n);
            CHECK_MESSAGE(s.coreValues.curve(n).points == b.curves.at(v.performance.name).at(n), "stale — InstrumentTuneTool <file> --all --reference");
        }
        CHECK(hexOf(s.coreValues.number(table.referenceValue)) == b.referenceLv.at(v.performance.name));
        // der Ton ueber den Kern aus den Werten der Datei: ff an der Mitte, 0,4 s gehalten, wie der Abdruck `_e1`
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(reed::kCoreName, s.coreValues);
        REQUIRE(k != nullptr);
        const int low = std::max(v.performance.noteMin, v.performance.bassAb), center = (low + v.performance.noteMax) / 2;
        std::vector<float> tone;
        k->compute(core_models::singleNote(center, 440.0 * std::exp2((center - 69) / 12.0), 0, 19200, 28800, 48000.0), tone);
        CHECK(core_models::fingerprint(tone) == b.fingerprint.at("zunge_" + v.performance.name + "_m" + std::to_string(center) + "_e1"));
    }
    CHECK(checked == 4);
}

TEST_CASE("Loop reed 34j-7: the expression is the wind and not a level (ZV3 a; SK4 a)")
{
    const Instrument& a = accordion();
    REQUIRE(continuousExcitation(a.layers[0]));
    // die Expression des Musters, fest 0,5, gleich dem festen Wert der Spur des Kerns — beide gehen als Spur in den
    // Auftrag, keine wird als Pegel hinter den Ton gelegt
    ToneSpec pattern = tone(69, 800);
    pattern.patternExpression = {{0, 500}};
    ToneSpec fixed = tone(69, 800);
    fixed.coreTracks = {{QStringLiteral("expression"), 0.5}};
    const Sound km = renderTone(a, pattern, kRate), kf = renderTone(a, fixed, kRate);
    REQUIRE_FALSE(km.data.empty());
    CHECK(km.data == kf.data);
    // Muster mal Clip: 0,5 mal 1 ist dasselbe; 0,5 mal 0,5 ist um e² = −12 dB leiser — seit XB1 a (S296) wirkt sie auf der Stufe
    // in dB, aus Balg und (unter der Dynamik) Rest; bis S295 nur wie der Balg bei der Staerke 0,25 (rund −4 dB)
    ToneSpec both = pattern;
    both.clipExpression = {{0, 1000}};
    CHECK(renderTone(a, both, kRate).data == km.data);
    both.clipExpression = {{0, 500}};
    const std::vector<double> l05 = left(km), l025 = left(renderTone(a, both, kRate));
    const double difference = rmsDb(l025, 0.4, 0.8) - rmsDb(l05, 0.4, 0.8);
    MESSAGE("Accordion A4: expression 0.25 against 0.5 " << difference << " dB");
    CHECK(difference < -10.5);
    CHECK(difference > -13.5);
    // eine Schicht ohne dauernde Anregung behaelt den Pegel (SK12 a) — der Kern `bar` mit Bogen ist nicht betroffen
    CHECK_FALSE(core_models::cores().type("bar")->info.continuousExcitation);
}

TEST_CASE("Loop reed 34j-7: a crescendo on the held tone becomes louder and brighter")
{
    const Instrument& m = melodica();
    ToneSpec t = tone(69, 2000);
    t.patternExpression = {{0, 0}, {1500, 1000}};
    const std::vector<double> x = left(renderTone(m, t, kRate));
    const double soft = rmsDb(x, 0.25, 0.45), loudness = rmsDb(x, 1.55, 1.75);
    // ZV14 a (S192): die Teiltoene an der gespielten Tonhoehe gelesen — sie folgt dem Wind (ZV5 a); an der Sollfrequenz
    // fielen bei ff die hohen Teiltoene aus dem Fenster (Befund S191 „lauter wird dunkler“, ZV12 a)
    const double fSoft = pitchHz(x, 0.25, 0.45), fLoud = pitchHz(x, 1.55, 1.75);
    const double brightSoft = centroidHz(x, 0.25, fSoft), brightLoud = centroidHz(x, 1.55, fLoud);
    MESSAGE("Melodica A4 Crescendo: " << loudness - soft << " dB louder, " << fSoft << " → " << fLoud << " Hz, centroid " << brightSoft << " → "
                                      << brightLoud << " Hz");
    CHECK(loudness - soft > 8.0);
    CHECK(fLoud < fSoft);  // die Tonhoehe faellt mit dem Druck (ZV5 a)
    // belegt ist die Richtung (Puranik & Scavone 2023: die Zungenbewegung wird mit dem Druck obertonreicher), nicht das
    // Mass; gemessen S192 1,08-fach (das Fenster bei 0,25 s liegt bei Expression rund 0,17; Staerke 0 → 1 am Kern 1,22)
    CHECK(brightLoud > 1.03 * brightSoft);
    // ohne Verlauf, fest bei 0 und bei 1: das Crescendo liegt zwischen beiden
    ToneSpec pp = tone(69, 2000), ff = tone(69, 2000);
    pp.patternExpression = {{0, 0}};
    ff.patternExpression = {{0, 1000}};
    CHECK(rmsDb(left(renderTone(m, pp, kRate)), 1.55, 1.75) < loudness);
    CHECK(rmsDb(left(renderTone(m, ff, kRate)), 1.55, 1.75) > soft);
}

TEST_CASE("Loop reed 34j-7: the lane Pitch lowers the pitch through the valve and the vibrato goes along")
{
    const Instrument& m = melodica();
    // nahe am mittleren Druck, wo der Stimmer die Kurve misst (ZV8 a) — seit XB1 a (S296) bei Expression 0,75 (−5 dB)
    ToneSpec t = tone(60, 2000);
    t.patternExpression = {{0, 750}};
    t.pitch = {{0, 0}, {600, 0}, {1200, -20}};
    const std::vector<double> x = left(renderTone(m, t, kRate));
    const double previous = pitchHz(x, 0.3, 0.6), after = pitchHz(x, 1.4, 1.9);
    const double cent = 1200.0 * std::log2(after / previous);
    // mit vollem Wind (ohne Expression) wird derselbe Bend tiefer (ZV7 a)
    ToneSpec ff = t;
    ff.patternExpression.clear();
    const std::vector<double> xf = left(renderTone(m, ff, kRate));
    const double centFf = 1200.0 * std::log2(pitchHz(xf, 1.4, 1.9) / pitchHz(xf, 0.3, 0.6));
    MESSAGE("Melodica C4: Pitch −20 cents through the lane gives " << cent << " cents in the middle, " << centFf << " cents at full wind");
    CHECK(cent < -15.0);
    CHECK(cent > -25.0);
    CHECK(centFf < cent);
    // ohne Spur Pitch derselbe Ton bis 600 ms (die Spur steht dort bei 0)
    ToneSpec withoutLane = tone(60, 2000);
    withoutLane.patternExpression = {{0, 750}};
    const std::vector<double> without = left(renderTone(m, withoutLane, kRate));
    CHECK(std::equal(x.begin(), x.begin() + 600 * kRate / 1000, without.begin()));
    // das Vibrato als Spur: aendert den Ton erst, wo es einsetzt
    ToneSpec v = withoutLane;
    v.vibrato = {{0, 0}, {1000, 0}, {1001, 30}};
    const std::vector<double> xv = left(renderTone(m, v, kRate));
    CHECK(std::equal(xv.begin(), xv.begin() + kRate, without.begin()));
    CHECK_FALSE(std::equal(xv.begin(), xv.end(), without.begin()));
}

TEST_CASE("Loop reed 34j-9 listening samples (LUMIVIZ_34J_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; wind; musette")
{
    // Werkzeug (Teilplan 34j-9, Muster `Loop Klasse1 34i Hoerproben`): schreibt die Liste im Format von HoerTest_Helper
    // (dessen Konzept §11, §12, Schema 1) in den Ordner der Variable — der Hoerort
    // `…\cmake\hoerproben\LumiViz\zunge_34j` (AU3), Liste und Abdruecke danach auch unter `hoertest/listen/zunge_34j`
    // (AU3-1 a). Sie loest IC `10_zunge` ab (LG1 a). Gerechnet wie im Programm (rendereTon aus der Datei), jeder Klang auf
    // einen gemeinsamen Pegel (hoechstens −23 LUFS, ohne Spitze ueber 0,89). Je Instrument tief / mitte / hoch bei den
    // Stufen −18 / −9 / 0 (2 s), ein Crescendo ueber die Expression (0 → 1 in 2,5 s), Vibrato (20 Cent, 5 Hz); dazu die
    // zwei offenen Befunde aus ZV14 a (Crescendo an G3 bei Akkordeon und Melodica), der Balgwechsel am Akkordeon (ueber den
    // Kern, die Spur `bellows` kommt mit 31g in den Loop), die Bass-Seite und Musette gegen einen Chor. Ohne die Variable
    // meldet er das und prueft nichts. Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34J_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34J_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kHoldMs = 2000;
    constexpr double kTargetMax = -23.0;
    constexpr double kPeakMax = 0.89;
    struct Strength
    {
        const char* name;
        int velocityLevel;
    };
    const Strength strengths[] = {{"a-18", -18}, {"a-9", -9}, {"a0", 0}};
    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto addEntry = [&](const QString& id, std::vector<float> data, const QJsonObject& axes, const QString& version) {
        REQUIRE_FALSE(ids.contains(id));
        ids << id;
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version},
                                   {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
    };
    const auto axesOf = [](const Instrument& inst, int height, const QString& strength, const QString& articulation) {
        QJsonObject a{{QStringLiteral("instrument"), inst.title}, {QStringLiteral("taste"), height}, {QStringLiteral("ton"), toneName(height)},
                      {QStringLiteral("staerke"), strength}};
        if (!articulation.isEmpty()) a[QStringLiteral("spielweise")] = articulation;
        return a;
    };
    // ein Ton wie im Programm; `spielweise` leer: nur Lage und Staerke
    const auto storeLine = [&](const Instrument& inst, const ToneSpec& t, const Strength& st, const QString& version, const QString& articulation = {}) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(t.height) + QStringLiteral("_") + QString::fromLatin1(st.name) +
                           (articulation.isEmpty() ? QString() : QStringLiteral("_") + articulation);
        ToneSpec a = t;
        a.instrument = inst.name;
        a.velocityLevel = st.velocityLevel;
        addEntry(id, renderTone(inst, a, kRate).data, axesOf(inst, t.height, QString::fromLatin1(st.name), articulation), version);
        return id;
    };
    const auto pointId = [&] { return QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto single = [&](const QString& id, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), prompt},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    const auto pair = [&](const QString& a, const QString& b, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), prompt}});
    };
    const std::string names[] = {"accordion", "harmonium", "melodica", "harmonica"};
    // je Instrument drei Lagen und drei Staerken
    for (const std::string& name : names)
    {
        const Instrument inst = instrumentOf(name);
        const reed::ReedPerformance& s = templateValue(name).performance;
        for (const int height : {s.noteMin + 5, (s.noteMin + s.noteMax) / 2, s.noteMax - 5})
            for (const Strength& st : strengths)
                single(storeLine(inst, tone(height, kHoldMs), st, QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title));
    }
    // der Wind: Crescendo und Vibrato an der Mitte; die Befunde aus ZV14 a an G3 (Akkordeon E3–A3, Melodica F3–A3 werden
    // mit dem Wind leicht dunkler)
    for (const std::string& name : names)
    {
        const Instrument inst = instrumentOf(name);
        const reed::ReedPerformance& s = templateValue(name).performance;
        const int center = (s.noteMin + s.noteMax) / 2;
        std::vector<int> keys{center};
        if (name == "accordion" || name == "melodica") keys.push_back(55);
        for (const int height : keys)
        {
            ToneSpec t = tone(height, 3000);
            t.patternExpression = {{0, 0}, {2500, 1000}};
            single(storeLine(inst, t, strengths[2], QStringLiteral("wind"), QStringLiteral("crescendo")),
                   height == center ? QStringLiteral("Waechst der Ton glaubhaft mit dem Wind (lauter, heller)?")
                                  : QStringLiteral("Waechst der Ton glaubhaft mit dem Wind? (Befund ZV14 a: hier wird er leicht dunkler)"));
        }
        ToneSpec v = tone(center, kHoldMs);
        v.vibrato = {{0, 20}};
        single(storeLine(inst, v, strengths[1], QStringLiteral("wind"), QStringLiteral("vibrato")),
               QStringLiteral("Klingt das Vibrato (Wind, 5 Hz) glaubhaft?"));
    }
    const Instrument& akk = accordion();
    // der Balgwechsel ueber den Kern (der Loop kennt die Spur erst mit 31g): 1 s ziehen, dann schieben
    {
        const int height = 69;
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(reed::kCoreName, akk.layers[0].coreValues);
        REQUIRE(k != nullptr);
        core_models::ToneJob a = core_models::singleNote(height, 440.0, -9, 2 * kRate, 0, kRate);
        a.frames = 2 * kRate + k->tail(a, 4 * kRate);
        a.lanes.push_back(core_models::Lane{std::string(reed::kLaneBellows), {{0, 0.0}, {kRate - 1, 0.0}, {kRate, 1.0}}});
        std::vector<float> mono;
        k->compute(a, mono);
        std::vector<float> stereo(2 * mono.size());
        for (std::size_t i = 0; i < mono.size(); ++i) stereo[2 * i] = stereo[2 * i + 1] = mono[i];
        const QString id = akk.name + QStringLiteral("_69_a-9_balgwechsel");
        addEntry(id, std::move(stereo), axesOf(akk, height, QStringLiteral("a-9"), QStringLiteral("balgwechsel")), QStringLiteral("wind"));
        single(id, QStringLiteral("Klingt der Balgwechsel nach 1 s glaubhaft (kurzer Einbruch des Drucks)?"));
    }
    // die Bass-Seite (unter F3, 8′ + 4′, ZV6 a)
    for (const int height : {41, 48})
        single(storeLine(akk, tone(height, kHoldMs), strengths[1], QStringLiteral("vorgabe")),
               QStringLiteral("Klingt es nach der Bass-Seite eines Akkordeons (Stradella, 8′ + 4′)?"));
    // Musette gegen einen Chor: dieselbe Datei, nur der erste Chor
    Instrument oneRank = akk;
    oneRank.name = QStringLiteral("accordion_ein_chor");
    {
        core_models::Value* w = oneRank.layers[0].coreValues.find("ranks");
        REQUIRE(w != nullptr);
        auto* list = std::get_if<core_models::List>(w);
        REQUIRE(list != nullptr);
        REQUIRE(list->entries.size() == 2);
        list->entries.resize(1);
    }
    int pairs = 0;
    for (const int height : {57, 69})
    {
        const QString musette = storeLine(akk, tone(height, kHoldMs), strengths[1], QStringLiteral("musette"), QStringLiteral("musette"));
        const QString id = oneRank.name + QStringLiteral("_") + QString::number(height) + QStringLiteral("_a-9");
        ToneSpec t = tone(height, kHoldMs);
        t.instrument = oneRank.name;
        t.velocityLevel = -9;
        addEntry(id, renderTone(oneRank, t, kRate).data, axesOf(akk, height, QStringLiteral("a-9"), QStringLiteral("ein_chor")),
                  QStringLiteral("ein_chor"));
        pair(musette, id, QStringLiteral("Welcher klingt mehr nach einem Akkordeon (Musette: zwei Choere, schwebend)?"));
        ++pairs;
    }

    const qsizetype pointsPlanned = points.size();
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34j: Klasse 10 durchschlagende Zunge — Akkordeon, Harmonium, Melodica, Mundharmonika")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der vier Instrumente des Kerns freeReed (ungemessen, Z2 a): Lage und Staerke, der "
                                                "Wind (Crescendo, Vibrato, Balgwechsel), die Bass-Seite und Musette; die offenen Befunde aus "
                                                "ZV14 a (unterer Diskant mit dem Wind dunkler). Loest IC 10_zunge ab (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("die mitgelieferte Datei (Kern freeReed, Vorgaben je Taste S190, gestimmt), ungemessen")},
                     {QStringLiteral("wind"), QStringLiteral("dieselbe Datei mit Wind ueber der Zeit (Expression, Vibrato, Balg; ZV3 a)")},
                     {QStringLiteral("musette"), QStringLiteral("das Akkordeon, wie geliefert: zwei Choere 8′ gegeneinander verstimmt (Musette)")},
                     {QStringLiteral("ein_chor"), QStringLiteral("das Akkordeon mit nur dem ersten Chor")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34J_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Zunge 34j-9 Hoerproben*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs) under " << folder.toStdString());
    MESSAGE("Level " << level.target << " LUFS; " << level.muted.size() << " still: " << level.muted.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without a tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(pairs == 2);
    CHECK(pointsPlanned == 36 + (4 + 2) + 4 + 1 + 2 + 2);
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(level.muted.isEmpty());
}

TEST_CASE("Loop reed 34j-9 compute time: accordion (musette and bass side) and the three others — share of real time")
{
    // Meldet nur Zahlen (wie `*34h-6 Rechenzeit*`): je Ton ff, 2 s gehalten, das Beste aus drei Laeufen; dazu das Verhaeltnis
    // zum Fluegel-Kern (A0, Stufe 0, 4 s gehalten, 4,8 s Ton). Die Grenze von 4,6 % prueft Claude von Hand (RZ1-1 a: dreimal
    // allein nach der Taktprobe, Release-clang) — ausgesetzt, bis die Kuehlung getauscht ist (S181).
    const auto share = [](const core_models::ToneCore& k, const core_models::ToneJob& a) {
        std::vector<float> t;
        double best = 1e9;
        for (int i = 0; i < 3; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            k.compute(a, t);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / (static_cast<double>(a.frames) / a.rate);
    };
    double heaviest = 0.0;
    std::string which;
    const auto miss = [&](const std::string& name, int note, const std::string& was) {
        const Instrument inst = instrumentOf(name);
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(reed::kCoreName, inst.layers[0].coreValues);
        REQUIRE(k != nullptr);
        core_models::ToneJob a = core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 2 * kRate, 0, kRate);
        a.frames = 2 * kRate + k->tail(a, 4 * kRate);
        const double x = share(*k, a);
        MESSAGE(name << " " << was << " at " << note << ": " << 100.0 * x << " % of real time");
        if (x > heaviest)
        {
            heaviest = x;
            which = name + " " + std::to_string(note);
        }
    };
    miss("accordion", 69, "Musette (zwei Choere)");
    miss("accordion", 41, "Bass-Seite (8′ + 4′)");
    miss("accordion", 29, "tiefster Bass");
    for (const std::string name : {"harmonium", "melodica", "harmonica"})
    {
        const reed::ReedPerformance& s = templateValue(name).performance;
        miss(name, (s.noteMin + s.noteMax) / 2, "Mitte");
    }
    const std::shared_ptr<const core_models::ToneCore> f = core_models::cores().create("hammerString", core_models::defaults(core_models::cores().type("hammerString")->table));
    REQUIRE(f != nullptr);
    const double fl = share(*f, core_models::singleNote(21, 27.5, 0, 4 * kRate, static_cast<core_models::Frames>(4.8 * kRate), kRate));
    MESSAGE("heaviest tone: " << which << " " << 100.0 * heaviest << " % of real time, " << heaviest / fl << " x grand piano (A0 " << 100.0 * fl << " %)");
    CHECK(heaviest > 0.0);
    CHECK(fl > 0.0);
}
