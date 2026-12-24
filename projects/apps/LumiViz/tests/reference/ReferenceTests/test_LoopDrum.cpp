/**
 ****************************************************************************************
 * @file   test_LoopDrum.cpp
 * @brief  Loop, stage 34h: the bundled instruments of the core `membrane` (family 5, membrane)
 *         (docs/audio/Instrumente_IC_Konzept.md 34h-4, TM1 a, TM4 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Reads from the working directory — start the test exe from the project root.
 *
 * - **Writing** (pattern `test_LoopToneBar.cpp`): `LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN=1` writes the seven presets
 *   (TM4 a) as `asset/loop/instruments/<name>.lvinst` with the writer of the program — without reference. Then per file
 *   `InstrumentTuneTool <file> --reference` (sets the reference, two rounds) and `python asset/loop/instrument_catalog.py`.
 * - **Guard**: every file readable, core `membrane`, its values those of the preset (except for the reference), the
 *   keyboard according to the key range, the reference bit for bit like IC `normalize` and the tone from the values of
 *   the file bit for bit like the IC fingerprint (`werte/trommel_ic.txt`: ff at the middle of the key range, through
 *   the core at velocity level 0).
 * - **Articulation** (34h-5, TM2 a): fixed values of the core's lanes on drum track and kit role — in the name of the tone
 *   (`:k…`), in `.lvloop` version 18 and `.lvkit` version 2 (`coreTracks`), in the kit change and in the sound.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"
#include "loop/Recording.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace drum = lumi::core_models::drum;

namespace
{

QString fileOf(const drum::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Without pedals (a drum has no damper; since KL4 a the parameter table carries the key range).
Keyboard keyboardOf(const drum::DrumPerformance& s)
{
    Keyboard t;
    t.left = PedalKind::None;
    t.center = PedalKind::None;
    t.right = PedalKind::None;
    t.bassSustainTo = s.note;
    sanitizeKeyboard(t);
    return t;
}

/// The instrument of a preset as the program writes it.
Instrument instrumentOf(const drum::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = QString::fromStdString(v.title);
    s.coreName = QString::fromUtf8(drum::kCoreName.data(), static_cast<qsizetype>(drum::kCoreName.size()));
    s.coreValues = drum::valuesOf(v);  // with the sources of the preset (QM1 a)
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

std::string hexOf(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

struct IcReference
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::string> reference;
};

IcReference icReference()
{
    IcReference r;
    std::ifstream f(testpaths::folder() / "werte" / "trommel_ic.txt");
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string kind, name, value;
        z >> kind >> name >> value;
        if (kind == "abdruck") r.fingerprint[name] = value;
        if (kind == "bezug") r.reference[name] = value;
    }
    return r;
}

}  // namespace

TEST_CASE("Loop drum 34h the bundled drums carry their preset")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN") == 1)
        for (const drum::Preset& v : drum::templates())
        {
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(instrumentOf(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --reference, then instrument_catalog.py");
        }

    const IcReference ic = icReference();
    REQUIRE_MESSAGE(ic.reference.size() == 7, "werte/trommel_ic.txt missing");
    const core_models::ParameterTable& table = drum::coreType().table;
    int checked = 0;
    for (const drum::Preset& v : drum::templates())
    {
        CAPTURE(v.name);
        QFile file(fileOf(v));
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), "not found — LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
        Instrument actual;
        REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual), "not readable — InstrumentTuneTool <file> --reference");
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("membrane"));
        CHECK(s.bodyRef.isEmpty());
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.performance));
        CHECK(core_models::isUnmeasured(table, s.coreValues));
        ++checked;

        // the values of the preset (sanitized), without the reference
        core_models::Values target = drum::valuesFrom(v.performance);
        CHECK(core_models::sanitizeValues(table, target).empty());
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }

        // the reference bit for bit like IC `normalize`, the tone ff at the middle bit for bit like the IC fingerprint
        CHECK(hexOf(s.coreValues.number(table.referenceValue)) == ic.reference.at(v.performance.name));
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(drum::kCoreName, s.coreValues);
        REQUIRE(k != nullptr);
        const int note = (v.performance.note + v.performance.noteMax) / 2;
        std::vector<float> tone;
        k->compute(core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 12000, 24000, 48000.0), tone);
        CHECK(core_models::fingerprint(tone) == ic.fingerprint.at("trommel_" + v.performance.name + "_ff"));
    }
    CHECK(checked == 7);
}

namespace
{

Instrument readInstrument(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
    i.name = name;
    return i;
}

std::vector<CoreLaneValue> rimshot() { return {CoreLaneValue{QStringLiteral("stroke"), 4.0}}; }

}  // namespace

TEST_CASE("Loop drum 34h-5 articulation: the name of the tone carries the fixed values of the lanes of the core (TM2 a)")
{
    ToneSpec t;
    t.instrument = QStringLiteral("snare_drum");
    t.height = 38;
    t.durationMs = 250;
    const QString without = toneSound(t);
    CHECK(without == QStringLiteral("inst:snare_drum:38:250"));  // without values the same name as before
    t.coreTracks = {CoreLaneValue{QStringLiteral("stroke"), 4.0}, CoreLaneValue{QStringLiteral("roll"), 1.0}};
    t.velocityLevel = -6;
    t.endMs = 900;
    const QString name = toneSound(t);
    CHECK(name == QStringLiteral("inst:snare_drum:38:250:kroll=1,stroke=4:a-6:e900"));  // ordered, before velocity level and end
    ToneSpec back;
    REQUIRE(parseTone(name, back));
    CHECK(back.coreTracks == sanitizeCoreLanes(t.coreTracks));
    CHECK(back.velocityLevel == -6);
    CHECK(back.endMs == 900);
    CHECK(toneSound(back) == name);
    // sanitize: ordered, the last one counts, only letters, only finite numbers
    const std::vector<CoreLaneValue> sanitized = sanitizeCoreLanes({{QStringLiteral("stroke"), 1.0},
                                                                  {QStringLiteral("roll"), 1.0},
                                                                  {QStringLiteral("stroke"), 3.0},
                                                                  {QStringLiteral("bad name"), 1.0},
                                                                  {QStringLiteral("x1"), 1.0},
                                                                  {QStringLiteral("nan"), std::nan("")}});
    CHECK(sanitized == std::vector<CoreLaneValue>{{QStringLiteral("roll"), 1.0}, {QStringLiteral("stroke"), 3.0}});
    // a drum track plays with them
    Track s{QStringLiteral("Rim"), QString(), 0.8, 0.0, false};
    s.instrument = QStringLiteral("snare_drum");
    s.height = 38;
    CHECK(s.isPlaying() == QStringLiteral("inst:snare_drum:38:250"));
    s.coreTracks = rimshot();
    CHECK(s.isPlaying() == QStringLiteral("inst:snare_drum:38:250:kstroke=4"));
}

TEST_CASE("Loop drum 34h-5 articulation in the file: .lvloop version 18 and .lvkit version 2 always written")
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("D");
    Track snare{QStringLiteral("Snare"), QStringLiteral("kit:snare"), 1.0, 0.0, false};
    snare.instrument = QStringLiteral("snare_drum");
    snare.height = 38;
    Track rim = snare;
    rim.name = QStringLiteral("Rim");
    rim.coreTracks = rimshot();
    m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}, snare, rim};
    m.rows = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    const QJsonObject json = asJson(loop, QString());
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    const QJsonArray lanes = json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks")).toArray();
    REQUIRE(lanes.size() == 3);
    CHECK_FALSE(lanes.at(0).toObject().contains(QStringLiteral("coreTracks")));  // not without an instrument
    REQUIRE(lanes.at(1).toObject().value(QStringLiteral("coreTracks")).isObject());  // always with an instrument, even if empty
    CHECK(lanes.at(1).toObject().value(QStringLiteral("coreTracks")).toObject().isEmpty());
    CHECK(lanes.at(2).toObject().value(QStringLiteral("coreTracks")).toObject() == QJsonObject{{QStringLiteral("stroke"), 4.0}});
    Loop loaded;
    REQUIRE(fromJson(json, loaded, QString()));
    CHECK(loaded == loop);
    CHECK(loaded.soundNames().contains(QStringLiteral("inst:snare_drum:38:250:kstroke=4")));

    // the kit
    DrumKit kit;
    kit.title = QStringLiteral("Probe");
    KitSound k;
    k.role = QStringLiteral("rim");
    k.instrument = QStringLiteral("snare_drum");
    k.height = 38;
    k.coreTracks = rimshot();
    KitSound kick;
    kick.role = QStringLiteral("kick");
    kick.sound = QStringLiteral("kit:kick");
    kit.sounds = {kick, k};
    const QJsonObject kj = asJson(kit, QString());
    CHECK(kj.value(QStringLiteral("version")).toInt() == 2);
    const QJsonArray roles = kj.value(QStringLiteral("roles")).toArray();
    CHECK_FALSE(roles.at(0).toObject().contains(QStringLiteral("coreTracks")));
    CHECK(roles.at(1).toObject().value(QStringLiteral("coreTracks")).toObject() == QJsonObject{{QStringLiteral("stroke"), 4.0}});
    DrumKit back;
    REQUIRE(fromJson(kj, back, QString()));
    CHECK(back.sounds == kit.sounds);
    // a file of version 1 (without coreTracks) stays readable: without articulation
    QJsonObject old = kj;
    old[QStringLiteral("version")] = 1;
    QJsonArray without = old.value(QStringLiteral("roles")).toArray();
    QJsonObject r = without.at(1).toObject();
    r.remove(QStringLiteral("coreTracks"));
    without[1] = r;
    old[QStringLiteral("roles")] = without;
    REQUIRE(fromJson(old, back, QString()));
    CHECK(back.sounds[1].coreTracks.empty());
}

TEST_CASE("Loop drum 34h-5 articulation in the kit change: it moves along; deviates and goes back into the kit")
{
    DrumKit kit;
    kit.name = QStringLiteral("probe");
    KitSound k;
    k.role = QStringLiteral("rim");
    k.instrument = QStringLiteral("snare_drum");
    k.height = 38;
    k.coreTracks = rimshot();
    kit.sounds = {k};
    Pattern m;
    m.name = QStringLiteral("D");
    Track rim{QStringLiteral("Rim"), QStringLiteral("kit:snare"), 1.0, 0.0, false};
    rim.role = QStringLiteral("rim");
    m.lanes = {rim};
    m.rows = {{1, 0, 0, 0}};
    (void)applyKit(m, kit);
    REQUIRE(m.lanes.size() == 1);
    CHECK(m.lanes[0].instrument == QStringLiteral("snare_drum"));
    CHECK(m.lanes[0].coreTracks == rimshot());
    CHECK_FALSE(deviates(m, kit));
    m.lanes[0].coreTracks.clear();
    CHECK(deviates(m, kit));
    m.lanes[0].coreTracks = rimshot();
    const DrumKit back = kitFromPattern(m, QStringLiteral("Zurueck"));
    REQUIRE(back.sounds.size() == 1);
    CHECK(back.sounds[0].coreTracks == rimshot());
    CHECK(trackFromKitSound(k).coreTracks == rimshot());
}

TEST_CASE("Loop drum 34h-5 articulation in the sound: the core plays the rim shot and the roll sounds longer")
{
    const Instrument snare = readInstrument(QStringLiteral("snare_drum"));
    ToneSpec t;
    t.instrument = snare.name;
    t.height = 38;
    t.durationMs = 800;
    const Sound normal = renderTone(snare, t, 48000);
    ToneSpec rim = t;
    rim.coreTracks = {CoreLaneValue{QStringLiteral("stroke"), 4.0}};
    const Sound hoop = renderTone(snare, rim, 48000);
    CHECK(hoop.data != normal.data);
    CHECK(renderTone(snare, rim, 48000).data == hoop.data);  // fixed
    // an unknown name changes nothing in the tone (the core does not read it)
    ToneSpec foreign = t;
    foreign.coreTracks = {CoreLaneValue{QStringLiteral("motor"), 3.0}};
    CHECK(renderTone(snare, foreign, 48000).data == normal.data);
    // the roll over the length of the note (0.8 s): longer than the single strike and still loud late on
    ToneSpec roll = t;
    roll.coreTracks = {CoreLaneValue{QStringLiteral("roll"), 1.0}};
    const Sound w = renderTone(snare, roll, 48000);
    CHECK(w.data.size() > normal.data.size());
    double late = 0.0, lateNormal = 0.0;
    for (std::size_t i = 2 * 28800; i < 2 * 33600 && i < w.data.size(); ++i) late += static_cast<double>(w.data[i]) * w.data[i];
    for (std::size_t i = 2 * 28800; i < 2 * 33600 && i < normal.data.size(); ++i)
        lateNormal += static_cast<double>(normal.data[i]) * normal.data[i];
    CHECK(late > 100.0 * lateNormal);
}

TEST_CASE("Loop drum 34h-6 listening samples (LUMIVIZ_34H_WAV) — list for HoerTest_Helper: per drum three strengths; articulations; IC against synth")
{
    // Tool (partial plan 34h-6): writes the list of the drums in the format of HoerTest_Helper (its concept §11, §12,
    // schema 1; pattern `hoertest/listen/stab_34g`) into the folder of the variable — the listening place
    // `…\cmake\hoerproben\LumiViz\membran_34h` (AU3, S182; list and fingerprints afterwards also versioned under
    // `hoertest/listen/membran_34h`, AU3-1 a): `liste.json`, `klaenge/` (gitignored) and `sounds.sha256`. Computed as
    // in the program (renderTone from the file), held 1.5 s; every sound at a common level (at most −23 LUFS, no peak
    // above 0.89). The strengths a-18, a-9, a0 are the velocities pp, mf, ff of IC (TM1 a: tempoFf · 10^(velocity
    // level/20); tempoPp = tempoFf/8).
    const QString folder = qEnvironmentVariable("LUMIVIZ_34H_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34H_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    constexpr int kHoldMs = 1500;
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
    const auto storeLine = [&](const Instrument& inst, const QString& instrument, int height, const Strength& st, const QString& articulation,
                             const std::vector<CoreLaneValue>& values, const QString& version) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(height) + QStringLiteral("_") + QString::fromLatin1(st.name) +
                           (articulation.isEmpty() ? QString() : QStringLiteral("_") + articulation);
        if (ids.contains(id)) return id;
        ids << id;
        ToneSpec t;
        t.instrument = inst.name;
        t.height = height;
        t.durationMs = kHoldMs;
        t.velocityLevel = st.velocityLevel;
        t.coreTracks = values;
        Sound k = renderTone(inst, t, kRate);
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(k.data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(k.data)});
        QJsonObject axes{{QStringLiteral("instrument"), instrument},
                           {QStringLiteral("taste"), height},
                           {QStringLiteral("ton"), toneName(height)},
                           {QStringLiteral("staerke"), QString::fromLatin1(st.name)}};
        if (!articulation.isEmpty()) axes[QStringLiteral("spielweise")] = articulation;
        sounds.append(QJsonObject{{QStringLiteral("id"), id},
                                   {QStringLiteral("datei"), file},
                                   {QStringLiteral("fassung"), version},
                                   {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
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
    for (const drum::Preset& v : drum::templates())
    {
        const Instrument inst = readInstrument(QString::fromStdString(v.name));
        std::vector<int> placements{(v.performance.note + v.performance.noteMax) / 2};
        if (v.performance.tunable) placements = {v.performance.note, (v.performance.note + v.performance.noteMax) / 2, v.performance.noteMax};
        for (const int height : placements)
            for (const Strength& st : strengths)
                single(storeLine(inst, inst.title, height, st, QString(), {}, QStringLiteral("ic")),
                        QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title));
    }
    // the articulations of the snare and the tom (TM2 a) at mf
    const Instrument snare = readInstrument(QStringLiteral("snare_drum"));
    const struct
    {
        const char* name;
        const char* lane;
        double value;
        const char* prompt;
    } articulations[] = {{"center", "stroke", 1, "in der Mitte geschlagen"},  {"edge", "stroke", 2, "nahe am Rand"},
                  {"rimshot", "stroke", 3, "als Randschlag (Rimshot)"}, {"crossstick", "stroke", 4, "als Cross-Stick"},
                  {"muted", "stroke", 5, "gedaempft (Hand auf dem Fell)"}, {"roll", "roll", 1, "als Wirbel"},
                  {"snaresoff", "snaresOff", 1, "ohne Teppich"}};
    for (const auto& w : articulations)
        single(storeLine(snare, snare.title, 38, strengths[1], QString::fromLatin1(w.name), {CoreLaneValue{QString::fromLatin1(w.lane), w.value}},
                        QStringLiteral("ic")),
                QStringLiteral("Klingt die Snare %1 glaubhaft?").arg(QString::fromLatin1(w.prompt)));
    const Instrument tom = readInstrument(QStringLiteral("low_tom"));
    single(storeLine(tom, tom.title, 45, strengths[1], QStringLiteral("muted"), {CoreLaneValue{QStringLiteral("stroke"), 5}}, QStringLiteral("ic")),
            QStringLiteral("Klingt der Tom gedaempft glaubhaft?"));
    // blind: the conga from IC against the replica (IK2-8 a: Patrik decides after listening)
    const Instrument ic = readInstrument(QStringLiteral("conga"));
    const Instrument synth = readInstrument(QStringLiteral("synth_conga"));
    int pairs = 0;
    for (const int height : {60, 63, 67})
    {
        const QString a = storeLine(ic, ic.title, 63, strengths[1], QString(), {}, QStringLiteral("ic"));
        const QString b = storeLine(synth, ic.title, height, strengths[1], QString(), {}, QStringLiteral("synth"));
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach einer Conga?")}});
        ++pairs;
    }
    // the common level, every sound readjusted (in rounds, S179: the bass drum pp), silent ones not in the list
    // (PN1 a, PN2 a, KZ1 a); those without tone and those sounding the same are taken out (LV6-3 a, LV6-1 a — none
    // among the drums)
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    CHECK_MESSAGE(cleaned.withoutTone.isEmpty(), cleaned.withoutTone.join(QStringLiteral(", ")).toStdString());
    CHECK_MESSAGE(cleaned.same.isEmpty(), cleaned.same.join(QStringLiteral(", ")).toStdString());
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    const double target = level.target;
    const QStringList& silence = level.muted;
    hoerliste::withoutSounds(sounds, measuredValues, points, silence);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34h: die Trommeln des Kerns membrane, Spielweisen, gegen die Nachbildung der Conga")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der sieben Trommeln aus IC (ungemessen, Z2 a), ihrer Spielweisen (TM2 a) und welche Conga "
                                                "den Namen behaelt, IC oder Synth (IK2-8 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("ic"), QStringLiteral("die Vorgabe des Kerns membrane aus InstrumentsCalculation (LumiViz Stufe 34h), ungemessen")},
                     {QStringLiteral("synth"), QStringLiteral("die Nachbildung aus Schichten (synth_conga)")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34H_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Trommel 34h-6 Hoerproben*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a: list and fingerprints also versioned under hoertest/listen/<liste>
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs IC against synth) under " << folder.toStdString());
    MESSAGE("Level " << target << " LUFS; " << silence.size() << " silent (below −70 LUFS, not in the list, PN2 a): "
                     << silence.join(QStringLiteral(", ")).toStdString());
    CHECK(pairs == 3);
    CHECK(sounds.size() + silence.size() == 6 * 3 + 3 * 3 + 7 + 1 + 3);  // six fixed drums, the timpani in three
                                                                         // registers, articulations, synth
}

TEST_CASE("Loop drum 34h-6 compute time: per drum the share of real time and the ratio to the grand piano")
{
    // Reports only numbers (like `*34g*` in test_InstrumentModelsStab): per drum ff at the middle, 2 s, the best of three
    // runs; the key figure is the ratio to the grand piano core (A0, velocity level 0, held 4 s, 4.8 s tone, scaled to
    // 2 s). Claude checks the limit of 4.6 % by hand (RZ1-1 a: three times alone after the clock probe, Release-clang).
    const auto share = [](const core_models::ToneCore& k, const core_models::ToneJob& a) {
        std::vector<float> tone;
        double best = 1e9;
        for (int i = 0; i < 3; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            k.compute(a, tone);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / (static_cast<double>(a.frames) / a.rate);
    };
    double heaviest = 0.0;
    std::string which;
    for (const drum::Preset& v : drum::templates())
    {
        const Instrument inst = readInstrument(QString::fromStdString(v.name));
        const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(drum::kCoreName, inst.layers[0].coreValues);
        REQUIRE(k != nullptr);
        const int note = (v.performance.note + v.performance.noteMax) / 2;
        const double a = share(*k, core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 24000, 96000, 48000.0));
        MESSAGE(v.name << " ff at " << note << ": " << 100.0 * a << " % of real time");
        if (a > heaviest)
        {
            heaviest = a;
            which = v.name;
        }
    }
    const std::shared_ptr<const core_models::ToneCore> f = core_models::cores().create("hammerString", core_models::defaults(core_models::cores().type("hammerString")->table));
    REQUIRE(f != nullptr);
    const double fl = share(*f, core_models::singleNote(21, 27.5, 0, 4 * 48000, static_cast<core_models::Frames>(4.8 * 48000), 48000.0));
    MESSAGE("heaviest tone: " << which << " " << 100.0 * heaviest << " % of real time, " << heaviest / fl << " x grand piano (A0 " << 100.0 * fl << " %)");
    CHECK(heaviest > 0.0);
    CHECK(fl > 0.0);
}
