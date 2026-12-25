/**
 ****************************************************************************************
 * @file   test_LoopReed.cpp
 * @brief  Stage 34j-7, 34j-8: the core `freeReed` in the tone of the app — running wind and the bundled instruments
 *         `accordion`, `harmonium`, `melodica`, `harmonica` (docs/audio/Instrumente_IC_Konzept.md 34j-7, 34j-8, ZV3 a,
 *         SK4 a, IK2-8 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without engine. Reads from the working directory — start the test exe from
 * the project root.
 *
 * - **Writing** (pattern `test_LoopToneBar.cpp`): `LUMIVIZ_REED_INSTRUMENTS_WRITE=1` writes the four presets as
 *   `asset/loop/instruments/<name>.lvinst` with the writer of the program — without tuned values and reference. Then per
 *   file `InstrumentTuneTool <file> --all --reference` and `python asset/loop/instrument_catalog.py`.
 * - **Guard** (without tuning): every file readable, core `freeReed`, without pedals, its values those of the preset
 *   (except for the tuned ones and the reference), the tuned curves and the reference bit for bit like
 *   `werte/zunge_ic.txt` (written by the tuner, `test_InstrumentModelsReed`), the tone through the core bit for bit
 *   like the fingerprint there.
 * - The cases of the app play the bundled files, like the program.
 *
 * - A core with continuous excitation gets expression, pitch and vibrato of the note as lanes in the job; the
 *   expression does not act as a level behind the tone: an expression of the pattern equals a fixed value of the core's
 *   lane, bit for bit.
 * - A crescendo on the held tone makes it louder and brighter; the lane Pitch lowers the pitch through the valve.
 * - 34j-9: the listening list `zunge_34j` (`LUMIVIZ_34J_WAV=<listening location>`) and the compute time (numbers only).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "ListeningListStore.hpp"
#include "ListeningListLevel.hpp"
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

/// Without pedals (a reed has no damper; the parameter table carries the key range, KL4 a).
Keyboard keyboardOf(const reed::ReedPerformance& s)
{
    Keyboard t;
    t.left = PedalKind::None;
    t.center = PedalKind::None;
    t.right = PedalKind::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// The instrument of a preset as the program writes it — without tuned values and reference (the tool sets those).
Instrument forWriting(const reed::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(reed::kCoreName.data(), static_cast<qsizetype>(reed::kCoreName.size()));
    s.coreValues = reed::valuesOf(v);  // with the sources of the preset (QM1 a)
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // reports the empty tuned ones — the tool tunes them
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

/// The bundled file of a preset as the program reads it.
Instrument readFile(const reed::Preset& v)
{
    QFile file(fileOf(v));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), v.name << " not found — LUMIVIZ_REED_INSTRUMENTS_WRITE=1, then InstrumentTuneTool");
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i),
                    v.name << " not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
    i.name = QString::fromStdString(v.name);
    return i;
}

/// The instrument of a preset from the bundled file (34j-8; until then tuned on the model).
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

/// The reference file of the core (`werte/zunge_ic.txt`): fingerprints, references and the tuned curves per instrument.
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
        std::string kind, name;
        z >> kind >> name;
        if (kind == "abdruck" || kind == "bezugLv")
            z >> (kind == "abdruck" ? r.fingerprint : r.referenceLv)[name];
        else if (kind == "kurve")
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

/// The left channel of a tone.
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

/// The centroid of the spectrum over the first twenty partials (Hann window).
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
    if (qEnvironmentVariableIntValue("LUMIVIZ_REED_INSTRUMENTS_WRITE") == 1)
        for (const reed::Preset& v : reed::templates())
        {
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(forWriting(v))).toJson(QJsonDocument::Indented)) > 0);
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
        CHECK(core_models::sanitizeValues(table, sanitized).empty());  // fully tuned, with reference
        ++checked;

        // the values of the preset (sanitized), without the tuned ones and the reference
        core_models::Values target = reed::valuesOf(v);
        (void)core_models::sanitizeValues(table, target);  // reports the empty tuned ones — the tool tunes them
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.tuned || a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_REED_INSTRUMENTS_WRITE=1, InstrumentTuneTool, instrument_catalog.py");
        }
        // the tuning of the tool equals that of the tuner in the reference file, point for point; likewise the reference
        for (const std::string& n : reed::tunedNames())
        {
            CAPTURE(n);
            CHECK_MESSAGE(s.coreValues.curve(n).points == b.curves.at(v.performance.name).at(n), "stale — InstrumentTuneTool <file> --all --reference");
        }
        CHECK(hexOf(s.coreValues.number(table.referenceValue)) == b.referenceLv.at(v.performance.name));
        // the tone through the core from the values of the file: ff at the middle, held 0.4 s, like the fingerprint `_e1`
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(reed::kCoreName, s.coreValues);
        REQUIRE(k != nullptr);
        const int low = std::max(v.performance.noteMin, v.performance.bassFrom), center = (low + v.performance.noteMax) / 2;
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
    // the expression of the pattern, fixed at 0.5, equals the fixed value of the core's lane — both go into the job as a
    // lane, neither is applied as a level behind the tone
    ToneSpec pattern = tone(69, 800);
    pattern.patternExpression = {{0, 500}};
    ToneSpec fixed = tone(69, 800);
    fixed.coreTracks = {{QStringLiteral("expression"), 0.5}};
    const Sound km = renderTone(a, pattern, kRate), kf = renderTone(a, fixed, kRate);
    REQUIRE_FALSE(km.data.empty());
    CHECK(km.data == kf.data);
    // Pattern times clip: 0.5 times 1 is the same; 0.5 times 0.5 is quieter by e² = −12 dB — since XB1 a (S296) it acts
    // on the velocity level in dB, from bellows and (below the dynamic range) the rest; up to S295 only like the
    // bellows at strength 0.25 (about −4 dB)
    ToneSpec both = pattern;
    both.clipExpression = {{0, 1000}};
    CHECK(renderTone(a, both, kRate).data == km.data);
    both.clipExpression = {{0, 500}};
    const std::vector<double> l05 = left(km), l025 = left(renderTone(a, both, kRate));
    const double difference = rmsDb(l025, 0.4, 0.8) - rmsDb(l05, 0.4, 0.8);
    MESSAGE("Accordion A4: expression 0.25 against 0.5 " << difference << " dB");
    CHECK(difference < -10.5);
    CHECK(difference > -13.5);
    // a layer without continuous excitation keeps the level (SK12 a) — the core `bar` with a bow is not affected
    CHECK_FALSE(core_models::cores().type("bar")->info.continuousExcitation);
}

TEST_CASE("Loop reed 34j-7: a crescendo on the held tone becomes louder and brighter")
{
    const Instrument& m = melodica();
    ToneSpec t = tone(69, 2000);
    t.patternExpression = {{0, 0}, {1500, 1000}};
    const std::vector<double> x = left(renderTone(m, t, kRate));
    const double soft = rmsDb(x, 0.25, 0.45), loudness = rmsDb(x, 1.55, 1.75);
    // ZV14 a (S192): the partials read at the played pitch — it follows the wind (ZV5 a); at the expected frequency
    // the high partials fell out of the window at ff (finding S191 "gets louder, turns darker", ZV12 a)
    const double fSoft = pitchHz(x, 0.25, 0.45), fLoud = pitchHz(x, 1.55, 1.75);
    const double brightSoft = centroidHz(x, 0.25, fSoft), brightLoud = centroidHz(x, 1.55, fLoud);
    MESSAGE("Melodica A4 Crescendo: " << loudness - soft << " dB louder, " << fSoft << " → " << fLoud << " Hz, centroid " << brightSoft << " → "
                                      << brightLoud << " Hz");
    CHECK(loudness - soft > 8.0);
    CHECK(fLoud < fSoft);  // the pitch falls with the pressure (ZV5 a)
    // what is evidenced is the direction (Puranik & Scavone 2023: the reed motion becomes richer in overtones with
    // pressure), not the amount; measured in S192 1.08-fold (the window at 0.25 s lies at an expression of about 0.17;
    // strength 0 → 1 at the core 1.22)
    CHECK(brightLoud > 1.03 * brightSoft);
    // without a contour, fixed at 0 and at 1: the crescendo lies between the two
    ToneSpec pp = tone(69, 2000), ff = tone(69, 2000);
    pp.patternExpression = {{0, 0}};
    ff.patternExpression = {{0, 1000}};
    CHECK(rmsDb(left(renderTone(m, pp, kRate)), 1.55, 1.75) < loudness);
    CHECK(rmsDb(left(renderTone(m, ff, kRate)), 1.55, 1.75) > soft);
}

TEST_CASE("Loop reed 34j-7: the lane Pitch lowers the pitch through the valve and the vibrato goes along")
{
    const Instrument& m = melodica();
    // near the middle pressure, where the tuner measures the curve (ZV8 a) — since XB1 a (S296) at expression 0.75 (−5 dB)
    ToneSpec t = tone(60, 2000);
    t.patternExpression = {{0, 750}};
    t.pitch = {{0, 0}, {600, 0}, {1200, -20}};
    const std::vector<double> x = left(renderTone(m, t, kRate));
    const double previous = pitchHz(x, 0.3, 0.6), after = pitchHz(x, 1.4, 1.9);
    const double cent = 1200.0 * std::log2(after / previous);
    // with full wind (without expression) the same bend gets deeper (ZV7 a)
    ToneSpec ff = t;
    ff.patternExpression.clear();
    const std::vector<double> xf = left(renderTone(m, ff, kRate));
    const double centFf = 1200.0 * std::log2(pitchHz(xf, 1.4, 1.9) / pitchHz(xf, 0.3, 0.6));
    MESSAGE("Melodica C4: Pitch −20 cents through the lane gives " << cent << " cents in the middle, " << centFf << " cents at full wind");
    CHECK(cent < -15.0);
    CHECK(cent > -25.0);
    CHECK(centFf < cent);
    // without the lane Pitch the same tone up to 600 ms (the lane stands at 0 there)
    ToneSpec withoutLane = tone(60, 2000);
    withoutLane.patternExpression = {{0, 750}};
    const std::vector<double> without = left(renderTone(m, withoutLane, kRate));
    CHECK(std::equal(x.begin(), x.begin() + 600 * kRate / 1000, without.begin()));
    // the vibrato as a lane: changes the tone only from where it sets in
    ToneSpec v = withoutLane;
    v.vibrato = {{0, 0}, {1000, 0}, {1001, 30}};
    const std::vector<double> xv = left(renderTone(m, v, kRate));
    CHECK(std::equal(xv.begin(), xv.begin() + kRate, without.begin()));
    CHECK_FALSE(std::equal(xv.begin(), xv.end(), without.begin()));
}

TEST_CASE("Loop reed 34j-9 listening samples (LUMIVIZ_34J_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; wind; musette")
{
    // Tool (partial plan 34j-9, pattern `Loop family 1 34i listening samples`): writes the list in the format of
    // HoerTest_Helper (its concept §11, §12, schema 1) into the folder of the variable — the listening place
    // `…\cmake\hoerproben\LumiViz\zunge_34j` (AU3), list and fingerprints afterwards also under `hoertest/listen/zunge_34j`
    // (AU3-1 a). It replaces IC `10_zunge` (LG1 a). Computed as in the program (renderTone from the file), every sound at
    // a common level (at most −23 LUFS, no peak above 0.89). Per instrument low / middle / high at the
    // velocity levels −18 / −9 / 0 (2 s), a crescendo through the expression (0 → 1 in 2.5 s), vibrato (20 cents, 5
    // Hz); in addition the two open findings from ZV14 a (crescendo on G3 for accordion and melodica), the bellows
    // change on the accordion (through the core, the lane `bellows` comes into the loop with 31g), the bass side, and
    // musette against one rank. Without the variable it reports that and checks nothing. Check: `Hoertest.exe
    // --liste-pruefen <folder>/liste.json`.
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
    // a tone as in the program; `articulation` empty: only register and strength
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
    // three registers and three strengths per instrument
    for (const std::string& name : names)
    {
        const Instrument inst = instrumentOf(name);
        const reed::ReedPerformance& s = templateValue(name).performance;
        for (const int height : {s.noteMin + 5, (s.noteMin + s.noteMax) / 2, s.noteMax - 5})
            for (const Strength& st : strengths)
                single(storeLine(inst, tone(height, kHoldMs), st, QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title));
    }
    // the wind: crescendo and vibrato at the middle; the findings from ZV14 a on G3 (accordion E3–A3, melodica F3–A3 get
    // slightly darker with the wind)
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
    // the bellows change through the core (the loop knows the lane only from 31g on): draw for 1 s, then press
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
    // the bass side (below F3, 8′ + 4′, ZV6 a)
    for (const int height : {41, 48})
        single(storeLine(akk, tone(height, kHoldMs), strengths[1], QStringLiteral("vorgabe")),
               QStringLiteral("Klingt es nach der Bass-Seite eines Akkordeons (Stradella, 8′ + 4′)?"));
    // musette against one rank: the same file, only the first rank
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
                      "--test-case=\"Loop reed 34j-9 listening*\"\n";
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
    // Reports only numbers (like `*34h-6 ComputeTime*`): per tone ff, held 2 s, the best of three runs; in addition the
    // ratio to the grand piano core (A0, velocity level 0, held 4 s, 4.8 s tone). Claude checks the limit of 4.6 % by
    // hand (RZ1-1 a: three times alone after the clock probe, Release-clang) — suspended until the cooling has been
    // replaced (S181).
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
    const auto measureTone = [&](const std::string& name, int note, const std::string& what) {
        const Instrument inst = instrumentOf(name);
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(reed::kCoreName, inst.layers[0].coreValues);
        REQUIRE(k != nullptr);
        core_models::ToneJob a = core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 2 * kRate, 0, kRate);
        a.frames = 2 * kRate + k->tail(a, 4 * kRate);
        const double x = share(*k, a);
        MESSAGE(name << " " << what << " at " << note << ": " << 100.0 * x << " % of real time");
        if (x > heaviest)
        {
            heaviest = x;
            which = name + " " + std::to_string(note);
        }
    };
    measureTone("accordion", 69, "Musette (zwei Choere)");
    measureTone("accordion", 41, "Bass-Seite (8′ + 4′)");
    measureTone("accordion", 29, "tiefster Bass");
    for (const std::string name : {"harmonium", "melodica", "harmonica"})
    {
        const reed::ReedPerformance& s = templateValue(name).performance;
        measureTone(name, (s.noteMin + s.noteMax) / 2, "Mitte");
    }
    const std::shared_ptr<const core_models::ToneCore> f = core_models::cores().create("hammerString", core_models::defaults(core_models::cores().type("hammerString")->table));
    REQUIRE(f != nullptr);
    const double fl = share(*f, core_models::singleNote(21, 27.5, 0, 4 * kRate, static_cast<core_models::Frames>(4.8 * kRate), kRate));
    MESSAGE("heaviest tone: " << which << " " << 100.0 * heaviest << " % of real time, " << heaviest / fl << " x grand piano (A0 " << 100.0 * fl << " %)");
    CHECK(heaviest > 0.0);
    CHECK(fl > 0.0);
}
