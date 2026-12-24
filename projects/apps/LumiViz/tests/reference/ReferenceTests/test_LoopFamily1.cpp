/**
 ****************************************************************************************
 * @file   test_LoopFamily1.cpp
 * @brief  Loop, stage 34i: the bundled instruments of family 1 without the grand piano — `upright_piano`,
 *         `honky_tonk_piano`, `electric_grand_piano` (core `hammerString`) and `clavinet_modal` (core `struckString`)
 *         (docs/audio/Instrumente_IC_Konzept.md 34i-4, KL1 a, KL2 a, KL4 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Reads from the working directory — start the test exe from the project root.
 *
 * - **Writing** (pattern `test_LoopToneBar.cpp`): `LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1` writes the four
 *   shipped presets as `asset/loop/instruments/<name>.lvinst` with the writer of the program. Then
 *   `InstrumentTuneTool asset/loop/instruments/clavinet_modal.lvinst --reference` (the reference of the clavinet; the core
 *   of the grand piano has none) and `python asset/loop/instrument_catalog.py`.
 * - **Guard** (without tuning): every file readable, its core, its values those of the preset (except for the
 *   reference), the keyboard after IC `tastaturUpright`/`tastaturCp70`, unmeasured; the tone from the values of the
 *   file bit for bit equal to the IC fingerprint (`werte/klasse1_ic.txt`), for the clavinet with the reference of the
 * file equal to the one from IC `normalize`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
#include "TemplateWithoutFile.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace hammer = lumi::core_models::hammer;
namespace struckstring = lumi::core_models::struckstring;

namespace
{

QString fileOf(const std::string& name)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(name) + QStringLiteral(".lvinst");
}

/// The keyboard after IC: the upright (and honky-tonk) left *Soft*, middle *Practice*, right *Sustain* (F-2 a); the
/// CP-70 only *Sustain*; the clavinet without a pedal (the yarn damps, IC `damper = false`).
Keyboard keyboardOf(const std::string& name)
{
    Keyboard t;
    if (name == "upright_piano" || name == "honky_tonk_piano")
    {
        t.left = PedalKind::Soft;
        t.center = PedalKind::Moderator;
        t.right = PedalKind::Sustain;
    }
    else if (name == "electric_grand_piano")
    {
        t.left = PedalKind::None;
        t.center = PedalKind::None;
        t.right = PedalKind::Sustain;
    }
    else
    {
        t.left = PedalKind::None;
        t.center = PedalKind::None;
        t.right = PedalKind::None;
    }
    sanitizeKeyboard(t);
    return t;
}

/// The instrument of a preset, as the program writes it.
Instrument instrumentOf(const std::string& title, std::string_view coreName, const core_models::Values& values, const std::string& name)
{
    Instrument i;
    i.title = QString::fromStdString(title);
    Layer s;
    s.name = QString::fromStdString(title);
    s.coreName = QString::fromUtf8(coreName.data(), static_cast<qsizetype>(coreName.size()));
    s.coreValues = values;  // with the sources of the preset (QM1 a)
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // the reference of the clavinet is still missing — the tool sets it
    i.layers[0] = s;
    i.keyboard = keyboardOf(name);
    return i;
}

std::map<std::string, std::string> icFingerprints()
{
    std::map<std::string, std::string> r;
    std::ifstream f(testpaths::folder() / "werte" / "klasse1_ic.txt");
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string kind, name;
        z >> kind >> name;
        if (kind == "abdruck") z >> r[name];
    }
    return r;
}

/// The reference like IC `SaitenVorgaben.cpp` `normalize` (see test_InstrumentModelsFamily1.cpp).
double icReference(struckstring::StringPerformance s)
{
    s.outputReference = 1.0;
    struckstring::StringStroke a;
    a.note = (s.noteMin + s.noteMax) / 2;
    a.hz = 440.0 * std::exp2((a.note - 69) / 12.0);
    a.velocityLevel = 0;
    a.hold = a.rate / 2;
    std::vector<float> tone;
    struckstring::computeStringTone(s, a, tone, a.rate / 2);
    double sp = 0.0;
    for (const float x : tone) sp = std::max(sp, static_cast<double>(std::abs(x)));
    return sp > 0.0 ? sp / 0.5 : 1.0;
}

Instrument readFile(const std::string& name)
{
    QFile file(fileOf(name));
    Instrument actual;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name << " not found — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                    name << " not readable (without a reference?) — InstrumentTuneTool <file> --reference");
    return actual;
}

}  // namespace

TEST_CASE("Loop family 1 34i the bundled instruments of family 1 carry their preset and the tone is like IC")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN") == 1)
    {
        const auto writeIndex = [](const std::string& name, const Instrument& i) {
            QFile out(fileOf(name));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(i)).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(name << ".lvinst written — then InstrumentTuneTool (clavinet --reference), then instrument_catalog.py");
        };
        for (const hammer::Preset& v : hammer::templates())
            if (v.shipped) writeIndex(v.name, instrumentOf(v.title, hammer::kCoreName, hammer::valuesOf(v), v.name));
        for (const struckstring::Preset& v : struckstring::templates())
            if (v.shipped) writeIndex(v.name, instrumentOf(v.title, struckstring::kCoreName, struckstring::valuesOf(v), v.name));
    }

    const std::map<std::string, std::string> ic = icFingerprints();
    REQUIRE_MESSAGE(ic.size() == 12, "werte/klasse1_ic.txt missing");
    int checked = 0;

    // the three on the core of the grand piano: values like the preset, the tone at key 60 bit for bit like IC
    const std::map<std::string, std::string> hammerNames = {
        {"upright_piano", "klasse1_Upright_m60_a-12"}, {"honky_tonk_piano", "klasse1_Honkytonk_m60_a-12"}, {"electric_grand_piano", "klasse1_CP70_m60_a-12"}};
    const core_models::ParameterTable& hammerTable = hammer::coreType().table;
    for (const hammer::Preset& v : hammer::templates())
    {
        CAPTURE(v.name);
        const Instrument actual = readFile(v.name);
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("hammerString"));
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.name));
        CHECK(core_models::isUnmeasured(hammerTable, s.coreValues));
        core_models::Values target = hammer::valuesOf(v);
        REQUIRE(core_models::sanitizeValues(hammerTable, target).empty());
        for (const core_models::ParameterSpec& a : hammerTable.values)
        {
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, instrument_catalog.py");
        }
        CHECK(core_models::keyRangeOf(hammerTable, s.coreValues) == v.keyRange);
        hammer::HammerStrike a;
        a.key = 60;
        a.hz = 440.0 * std::exp2((60 - 69) / 12.0);
        a.velocityLevel = -12;
        a.hold = 24000;
        a.damped = 60 < hammer::pedalValuesFrom(s.coreValues).undampedFrom;
        std::vector<float> tone;
        hammer::computeHammerTone(hammer::stringFrom(s.coreValues), a, tone, 48000);
        CHECK(core_models::fingerprint(tone) == ic.at(hammerNames.at(v.name)));
        ++checked;
    }

    // the clavinet on `struckString`: the reference of the file equal to IC `normalize`, the tone like IC
    const core_models::ParameterTable& stringTable = struckstring::coreType().table;
    for (const struckstring::Preset& v : struckstring::templates())
    {
        CAPTURE(v.name);
        if (!v.shipped)
        {
            CHECK_FALSE(QFile::exists(fileOf(v.name)));  // KL1 a: hammered dulcimer and cimbalom do not come along
            continue;
        }
        const Instrument actual = readFile(v.name);
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("struckString"));
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.name));
        CHECK(core_models::isUnmeasured(stringTable, s.coreValues));
        core_models::Values target = struckstring::valuesOf(v);
        (void)core_models::sanitizeValues(stringTable, target);
        for (const core_models::ParameterSpec& a : stringTable.values)
        {
            if (a.name == stringTable.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }
        const struckstring::StringPerformance performance = struckstring::performanceFrom(s.coreValues);
        CHECK(performance.outputReference == icReference(v.performance));
        struckstring::StringStroke a;
        a.note = 60;
        a.hz = 440.0 * std::exp2((60 - 69) / 12.0);
        a.velocityLevel = -12;
        a.hold = 24000;
        std::vector<float> tone;
        struckstring::computeStringTone(performance, a, tone, 48000);
        CHECK(core_models::fingerprint(tone) == ic.at("klasse1_Clavinet_m60_a-12"));
        ++checked;
    }
    CHECK(checked == 4);
}

TEST_CASE("Loop family 1 34i listening samples (LUMIVIZ_34I_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; pairs")
{
    // Tool (sub-plan 34i-6, pattern `Loop Stab 34g Hoerproben`): writes the list in the format of HoerTest_Helper
    // (its concept §11, §12, schema 1) into the folder of the variable — the listening location
    // `…\cmake\hoerproben\LumiViz\klasse1_34i` (AU3, S182; list and fingerprints afterwards also versioned under
    // `hoertest/listen/klasse1_34i`, AU3-1 a): `liste.json`, `klaenge/` (gitignored) and `sounds.sha256`. Computed as
    // in the program (renderTone from the file), held 2 s, every sound at one common level (at most −23 LUFS, without a
    // peak above 0.89). Pairs: `clavinet_modal` against `clavinet` (IK2-8 a: the better one keeps the name), the
    // upright against `grand_piano`, Practice on the upright (lane `practice`), the pickups of the clavinet (bridge
    // against middle). Plus hammered dulcimer and cimbalom without a file (Deluxe, LG1 a: the list of LumiViz replaces
    // IC 01). Without the variable it reports that and checks nothing. Checking: `Hoertest.exe --liste-pruefen
    // <ordner>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34I_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34I_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    constexpr int kHoldMs = 2000;
    constexpr double kTargetMax = -23.0;
    constexpr double kPeakMax = 0.89;
    const auto read = [](const QString& name) {
        Instrument i = readFile(name.toStdString());
        i.name = name;
        return i;
    };
    struct Strength
    {
        const char* name;
        int velocityLevel;
    };
    const Strength strengths[] = {{"a-30", -30}, {"a-12", -12}, {"a0", 0}};
    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto addEntry = [&](const QString& id, std::vector<float> data, const QJsonObject& axes, const QString& version) {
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
    const auto storeLine = [&](const Instrument& inst, const QString& instrument, int height, const Strength& st, const QString& version,
                             const QString& extra = {}, const std::vector<CoreLaneValue>& lanes = {}) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(height) + QStringLiteral("_") + QString::fromLatin1(st.name) + extra;
        if (ids.contains(id)) return id;
        ids << id;
        ToneSpec t;
        t.instrument = inst.name;
        t.height = height;
        t.durationMs = kHoldMs;
        t.velocityLevel = st.velocityLevel;
        t.coreTracks = lanes;
        Sound k = renderTone(inst, t, kRate);
        addEntry(id, std::move(k.data),
                  QJsonObject{{QStringLiteral("instrument"), instrument},
                              {QStringLiteral("taste"), height},
                              {QStringLiteral("ton"), toneName(height)},
                              {QStringLiteral("staerke"), QString::fromLatin1(st.name)}},
                  version);
        return id;
    };
    const auto pointId = [&] { return QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto single = [&](const QString& id, const QString& title) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(title)},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    const auto pair = [&](const QString& a, const QString& b, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), prompt}});
    };
    // per instrument three registers and three strengths
    std::map<QString, std::pair<int, int>> keyRange;
    for (const hammer::Preset& v : hammer::templates()) keyRange[QString::fromStdString(v.name)] = v.keyRange;
    for (const struckstring::Preset& v : struckstring::templates())
        if (v.shipped) keyRange[QString::fromStdString(v.name)] = {v.performance.noteMin, v.performance.noteMax};
    for (const QString name : {QStringLiteral("upright_piano"), QStringLiteral("honky_tonk_piano"), QStringLiteral("electric_grand_piano"),
                               QStringLiteral("clavinet_modal")})
    {
        const Instrument inst = read(name);
        const auto [from, to] = keyRange.at(name);
        for (const int height : {from + 5, (from + to) / 2, to - 5})
            for (const Strength& st : strengths) single(storeLine(inst, inst.title, height, st, QStringLiteral("ic")), inst.title);
    }
    int pairs = 0;
    // blind: the clavinet from IC against today's (IK2-8 a) and the upright against the grand piano
    const Instrument modal = read(QStringLiteral("clavinet_modal"));
    const Instrument waveguide = read(QStringLiteral("clavinet"));
    for (const int height : {41, 58, 76})
    {
        pair(storeLine(modal, QStringLiteral("Clavinet"), height, strengths[1], QStringLiteral("ic")),
             storeLine(waveguide, QStringLiteral("Clavinet"), height, strengths[1], QStringLiteral("waveguide")),
             QStringLiteral("Welcher klingt mehr nach einem Clavinet?"));
        ++pairs;
    }
    const Instrument upright = read(QStringLiteral("upright_piano"));
    const Instrument grandPiano = read(QStringLiteral("grand_piano"));
    for (const int height : {33, 60, 84})
    {
        pair(storeLine(upright, QStringLiteral("Piano"), height, strengths[1], QStringLiteral("ic")),
             storeLine(grandPiano, QStringLiteral("Piano"), height, strengths[1], QStringLiteral("grand")),
             QStringLiteral("Welcher klingt mehr nach einem Upright (Klavier) als nach einem Fluegel?"));
        ++pairs;
    }
    // Practice on the upright (the felt of the practice mute) and the pickups of the clavinet
    pair(storeLine(upright, upright.title, 60, strengths[1], QStringLiteral("ic")),
         storeLine(upright, upright.title, 60, strengths[1], QStringLiteral("practice"), QStringLiteral("_practice"),
                 {CoreLaneValue{QStringLiteral("practice"), 1.0}}),
         QStringLiteral("Welcher klingt nach dem Moderator (Practice: gedaempft, dunkler)?"));
    ++pairs;
    pair(storeLine(modal, modal.title, 41, strengths[1], QStringLiteral("steg"), QStringLiteral("_steg"),
                 {CoreLaneValue{QStringLiteral("pickupSelection"), 1.0}}),
         storeLine(modal, modal.title, 41, strengths[1], QStringLiteral("mitte"), QStringLiteral("_mitte"),
                 {CoreLaneValue{QStringLiteral("pickupSelection"), 2.0}}),
         QStringLiteral("Welcher klingt heller (Tonabnehmer am Steg)?"));
    ++pairs;

    // Deluxe (LG1 a, S186): hammered dulcimer and cimbalom do not come along (KL1 a) but are listened to (at the end,
    // so that the IDs of the other items stay) — from the core of LumiViz, tuned as by the tool; plus one sequence each
    // per clip with and without sympathetic resonance of the other courses (like IC `hoerproben.cpp`: C4 E4 G4 C5 at a
    // distance of 0.25 s, velocity level −12, without damper, 4 s)
    int deluxe = 0;
    for (const struckstring::Preset& v : struckstring::templates())
    {
        if (v.shipped) continue;
        const Instrument inst = preset::asFromFile(instrumentOf(v.title, struckstring::kCoreName, struckstring::valuesOf(v), v.name),
                                                        QString::fromStdString(v.name));
        for (const int height : {v.performance.noteMin + 5, (v.performance.noteMin + v.performance.noteMax) / 2, v.performance.noteMax - 5})
            for (const Strength& st : strengths) single(storeLine(inst, inst.title, height, st, QStringLiteral("deluxe")), inst.title);
        const struckstring::StringPerformance performance = struckstring::performanceFrom(inst.layers[0].coreValues);
        std::vector<struckstring::StringClipNote> clip;
        for (const int d : {0, 4, 7, 12})
        {
            struckstring::StringStroke a;
            a.note = 60 + d;
            a.hz = 440.0 * std::exp2((a.note - 69) / 12.0);
            a.velocityLevel = -12;
            a.hold = 4 * kRate;
            a.damped = false;
            clip.push_back({0.25 * d / 4.0, a});
        }
        std::vector<float> with;
        struckstring::computeStringClip(performance, clip, with, 4 * kRate);
        std::vector<double> sum(with.size(), 0.0);
        for (const struckstring::StringClipNote& cn : clip)
        {
            const auto from = static_cast<std::size_t>(std::llround(cn.fromS * kRate));
            std::vector<float> t;
            struckstring::computeStringTone(performance, cn.stroke, t, static_cast<std::int64_t>(with.size() - from));
            for (std::size_t i = 0; i < t.size(); ++i) sum[from + i] += t[i];
        }
        const auto stereo = [](const auto& mono) {
            std::vector<float> s(2 * mono.size());
            for (std::size_t i = 0; i < mono.size(); ++i) s[2 * i] = s[2 * i + 1] = static_cast<float>(mono[i]);
            return s;
        };
        const auto sequence = [&](const char* kind, const auto& mono) {
            const QString id = inst.name + QStringLiteral("_60_folge_clip_") + QString::fromLatin1(kind);
            addEntry(id, stereo(mono),
                      QJsonObject{{QStringLiteral("instrument"), inst.title},
                                  {QStringLiteral("taste"), 60},
                                  {QStringLiteral("ton"), toneName(60)},
                                  {QStringLiteral("staerke"), QStringLiteral("a-12")},
                                  {QStringLiteral("spielweise"), QStringLiteral("folge_clip_") + QString::fromLatin1(kind)}},
                      QStringLiteral("deluxe"));
            return id;
        };
        pair(sequence("mitschwingen", with), sequence("ohne", sum),
             QStringLiteral("Welcher klingt glaubhafter (Mitschwingen der anderen Choere, Kopplung offen)?"));
        ++pairs;
        ++deluxe;
    }
    // LV6-2 a (S186): the honky-tonk also at the first detuned string (MIDI 41, `hammer/Defaults.cpp`) — at its
    // low register 26 it is by default the upright (there it drops out after LV6-1 a); at the end, so that the IDs stay
    {
        const Instrument honky = read(QStringLiteral("honky_tonk_piano"));
        for (const Strength& st : strengths) single(storeLine(honky, honky.title, 41, st, QStringLiteral("ic")), honky.title);
    }

    // the common level, every sound readjusted, silent ones not in the list (like 34g; PN1 a, PN2 a, KZ1 a); before that
    // those without a tone and those sounding the same are taken out (LV6-3 a, LV6-1 a)
    const qsizetype pointsPlanned = points.size();
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    const double target = level.target;
    const QStringList& silence = level.muted;
    hoerliste::withoutSounds(sounds, measuredValues, points, silence);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34i: Klasse 1 ohne Fluegel — Upright, Honky-tonk, CP-70, Clavinet; Deluxe Hackbrett, Cimbalom")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der vier Instrumente aus IC (ungemessen, Z2 a); welches Clavinet den Namen behaelt "
                                                "(IK2-8 a); ob das Upright sich vom Fluegel abhebt; Hackbrett und Cimbalom (nicht ausgeliefert, "
                                                "KL1 a) als Beleg fuer Deluxe (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("ic"), QStringLiteral("die Vorgabe aus InstrumentsCalculation (LumiViz Stufe 34i), ungemessen")},
                     {QStringLiteral("waveguide"), QStringLiteral("das heutige Clavinet (Waveguide-Saite mit zwei Tonabnehmern)")},
                     {QStringLiteral("grand"), QStringLiteral("der Fluegel grand_piano (gemessen an Salamander, mit Boden)")},
                     {QStringLiteral("practice"), QStringLiteral("das Upright mit dem Moderator (Spur practice)")},
                     {QStringLiteral("steg"), QStringLiteral("Clavinet modal, nur der Tonabnehmer am Steg")},
                     {QStringLiteral("mitte"), QStringLiteral("Clavinet modal, nur der mittlere Tonabnehmer")},
                     {QStringLiteral("deluxe"), QStringLiteral("Vorgabe des Kerns struckString ohne mitgelieferte Datei (Deluxe, KL1 a), ungemessen")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34I_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Klasse1 34i Hoerproben*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a: list and fingerprints also versioned under hoertest/listen/<liste>
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs) under " << folder.toStdString());
    MESSAGE("Level " << target << " LUFS; " << silence.size() << " silent (below −70 LUFS, not in the list, PN2 a): "
                     << silence.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without a tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same, not in the list (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(deluxe == 2);
    CHECK(pairs == 8 + 2);
    CHECK(pointsPlanned == 36 + 18 + 8 + 2 + 3);
    // LV6-3 a: until HS-3 a only a pulse came in the treble at a-30 (upright and honky-tonk 103, CP-70 95); with the hammer
    // after Kartofelev & Stulov 2014 (S187) they sound. LV6-1 a: the honky-tonk 26 is the upright 26
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(cleaned.same == QStringList{QStringLiteral("honky_tonk_piano_26_a-30"), QStringLiteral("honky_tonk_piano_26_a-12"),
                                          QStringLiteral("honky_tonk_piano_26_a0")});
}
