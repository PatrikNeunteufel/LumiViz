/**
 ****************************************************************************************
 * @file   test_LoopPluckInstruments.cpp
 * @brief  Stage 34k-9: the bundled instruments of the core `pluckedString` — `harpsichord`, `concert_harp`,
 *         `classical_guitar`, `lute`, `oud` (docs/audio/Instrumente_IC_Konzept.md 34k-9, UT1 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound, without engine. Reads from the working directory — start the test exe from
 * the project root.
 *
 * - **Writing** (pattern `test_LoopReed.cpp`): `LUMIVIZ_PLUCK_INSTRUMENTS_WRITE=1` writes the five presets as
 *   `asset/loop/instruments/<name>.lvinst` with the writer of the program — core layer with the values of the preset
 *   (with sources, QM1 a), body `lib:<name>`, harpsichord and harp with a keyboard without pedals, guitar, lute, oud
 *   with the string set of the core (only capo, string choice, strum in the file, 34k-8e); without the table of the
 *   round-trip filter and without reference. Then per file `InstrumentTuneTool <file> --all --reference` (UT1 a), then
 *   `python asset/loop/instrument_catalog.py`.
 * - **Guard** (without tuning): every file readable, core `pluckedString`, its body, its keyboard or its
 *   string set; every value of the parameter table equal to that of the instrument the tests build from the preset and
 *   the table in `werte/zupf_umlauf.json` (`PluckInstrument.hpp`) — including the table tuned by the tool, bit for bit
 *   against that of the tests (UT1 a), and the reference; no tuned value outdated; a tone through the core from the
 *   values of the file bit for bit equal to that from the values of the tests.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "ListeningListStore.hpp"
#include "ListeningListLevel.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "LoopWithoutEngine.hpp"
#include "PluckInstrument.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/Articulation.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace pluck = lumi::core_models::pluck;

namespace
{

QString fileOf(const pluck::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

QString bodyOf(const pluck::Preset& v)
{
    return QStringLiteral("lib:") + QString::fromStdString(v.body.empty() ? v.name : v.body);  // GS-4-2 a
}

/// Without pedals: the harpsichord has dampers without a pedal, the harp no dampers; the parameter table carries the
/// key range (KL4 a), the group *Pedals* of the table the pedals of the harp (PD1 a).
Keyboard keyboardOf(const pluck::PluckPerformance& s)
{
    Keyboard t;
    t.left = PedalKind::None;
    t.center = PedalKind::None;
    t.right = PedalKind::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// The instrument of a preset as the program writes it — without the table of the round-trip filter and reference (the
/// tool sets those, UT1 a).
Instrument forWriting(const pluck::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(pluck::kCoreName.data(), static_cast<qsizetype>(pluck::kCoreName.size()));
    s.coreValues = pluck::valuesOf(v);  // with the sources of the preset (QM1 a)
    s.bodyRef = bodyOf(v);
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // reports the empty table — the tool tunes it
    i.layers[0] = s;
    if (v.performance.perString())
        adoptCoreStrings(i);  // the set of the core; the file carries only capo, string choice, strum (34k-8e)
    else
        i.keyboard = keyboardOf(v.performance);
    return i;
}

/// The bundled file of a preset as the program reads it.
Instrument readFile(const pluck::Preset& v)
{
    QFile file(fileOf(v));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), v.name << " not found — LUMIVIZ_PLUCK_INSTRUMENTS_WRITE=1, then InstrumentTuneTool");
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i),
                    v.name << " not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
    i.name = QString::fromStdString(v.name);
    return i;
}

/// A tone through the core from the values: velocity level 0 at the middle, held 0.4 s, rigid bridge.
std::vector<float> toneOf(const core_models::Values& values, int note)
{
    const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(pluck::kCoreName, values);
    REQUIRE(k != nullptr);
    std::vector<float> tone;
    k->compute(core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 19200, 28800, 48000.0), tone);
    return tone;
}

constexpr int kRate = 48000;

const pluck::Preset& presetOf(std::string_view name)
{
    for (const pluck::Preset& v : pluck::templates())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return pluck::templates().front();
}

/// A bundled file as the program reads it (also without a core, such as `nylon_guitar`).
Instrument readBundled(const QString& name)
{
    QFile file(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i));
    i.name = name;
    return i;
}

/// The string for a single tone: the highest on which it can be fretted (the lowest fret); −1 without a string set.
int stringFor(const Instrument& inst, int height)
{
    for (int s = static_cast<int>(inst.strings.openNote.size()) - 1; s >= 0; --s)
        if (grabbableOn(inst.strings, s, height)) return s;
    return -1;
}

/// A held single tone like a note in the loop: plucked, held for `durationMs`, damped at the end.
ToneSpec held(const Instrument& inst, int height, int durationMs, int velocityLevel)
{
    ToneSpec t;
    t.instrument = inst.name;
    t.height = height;
    t.durationMs = durationMs;
    t.endMs = durationMs;
    t.velocityLevel = velocityLevel;
    t.stringIndex = stringFor(inst, height);
    return t;
}

/// Set a value of the core layer.
void setCoreValue(Instrument& inst, const char* name, const core_models::Value& value)
{
    core_models::Value* w = inst.layers[0].coreValues.find(name);
    REQUIRE_MESSAGE(w != nullptr, name);
    *w = value;
}

/// A chord (one bar, 90 BPM, a half note) through planning and compute core, as in the program: (pitch, string) per note,
/// the stroke Down or Up. The instrument comes through the info from `asset/loop/instruments`.
std::vector<float> chordAsInProgram(const QString& instrument, const std::vector<std::pair<int, int>>& grip, StrokeKind kind)
{
    Loop loop;
    loop.bpm = 90.0;
    Pattern m;
    m.name = QStringLiteral("Chord");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 1;
    for (const auto& [height, stringIndex] : grip)
    {
        Note n{0, 8, height};
        n.loudness = 0.8;
        n.stringIndex = stringIndex;
        m.notes.push_back(n);
    }
    m.strokes = {Stroke{0, kind, -1.0}};
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

// Am on guitar (open 40 45 50 55 59 64) and lute (open 38 41 43 48 53 57 62 67), (pitch, string counted from the lowest)
const std::vector<std::pair<int, int>> kAtGuitar = {{45, 1}, {52, 2}, {57, 3}, {60, 4}, {64, 5}};
const std::vector<std::pair<int, int>> kAtLute = {{45, 2}, {52, 3}, {57, 4}, {60, 5}, {64, 6}};
const std::vector<std::pair<int, int>> kEGuitar = {{40, 0}, {47, 1}, {52, 2}, {56, 3}, {59, 4}, {64, 5}};

}  // namespace

TEST_CASE("Loop pluck 34k-9 the bundled plucked instruments carry their preset and their tuning (UT1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_PLUCK_INSTRUMENTS_WRITE") == 1)
        for (const pluck::Preset& v : pluck::templates())
        {
            if (!v.shipped) continue;
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(forWriting(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --all --reference, then instrument_catalog.py");
        }

    const QJsonObject tuned = plucktest::tunedInstruments();
    const core_models::ParameterTable& table = pluck::coreType().table;
    int checked = 0;
    for (const pluck::Preset& v : pluck::templates())
    {
        if (!v.shipped) continue;
        CAPTURE(v.name);
        const Instrument actual = readFile(v);
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("pluckedString"));
        CHECK(s.bodyRef == bodyOf(v));
        if (v.performance.perString())
        {
            CHECK_FALSE(actual.keyboard.has_value());
            Instrument set = actual;
            adoptCoreStrings(set);
            CHECK(set.strings == actual.strings);  // loaded with the set of the core
            CHECK(actual.strings.isStringInstrument());
        }
        else
        {
            REQUIRE(actual.keyboard.has_value());
            CHECK(*actual.keyboard == keyboardOf(v.performance));
            CHECK_FALSE(actual.strings.isStringInstrument());
        }
        core_models::Values sanitized = s.coreValues;
        CHECK(core_models::sanitizeValues(table, sanitized).empty());               // fully tuned, with reference
        CHECK_MESSAGE(core_models::staleTunedValues(table, s.coreValues).empty(), "stale — InstrumentTuneTool <file> --all --reference");
        ++checked;

        // every value equal to that of the tests' instrument (preset, table from werte/zupf_umlauf.json, reference
        // according to the table)
        const Instrument target = plucktest::pluckInstrument(v.name, tuned, bodyOf(v));
        const core_models::Values& w = target.layers.front().coreValues;
        for (const core_models::ParameterSpec& a : table.values)
        {
            CAPTURE(a.name);
            const core_models::Value* ws = w.find(a.name);
            const core_models::Value* wi = s.coreValues.find(a.name);
            REQUIRE(ws != nullptr);
            REQUIRE(wi != nullptr);
            if (a.name == pluck::kRoundTripTable || a.name == pluck::kFourFootTable)
                CHECK_MESSAGE(*wi == *ws, "the table of the tool deviates from werte/zupf_umlauf.json (UT1 a) — find out the cause");
            else if (a.name == table.referenceValue)
                CHECK_MESSAGE(*wi == *ws, "reference stale — InstrumentTuneTool <file> --reference");
            else
                CHECK_MESSAGE(*wi == *ws, "stale — LUMIVIZ_PLUCK_INSTRUMENTS_WRITE=1, InstrumentTuneTool, instrument_catalog.py");
        }
        // the tone through the core from the values of the file as from those of the tests
        const int center = (v.performance.noteMin + v.performance.noteMax) / 2;
        CHECK(core_models::fingerprint(toneOf(s.coreValues, center)) == core_models::fingerprint(toneOf(w, center)));
    }
    CHECK(checked == 6);  // GS-4-1 a (S261): in addition the guitar in D
}

TEST_CASE("Loop pluck 34k-10 listening samples (LUMIVIZ_34K_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; articulations; sympathetic resonance")
{
    // Tool (partial plan 34k-10-4, pattern `Loop reed 34j-9 listening samples`): writes the list in the format of
    // HoerTest_Helper into the folder of the variable — the listening place `…\cmake\hoerproben\LumiViz\zupf_34k`
    // (AU3), list and fingerprints afterwards also under `hoertest/listen/zupf_34k` (AU3-1 a). It replaces IC
    // `02_zupf_saite` (LG1 a). Computed as in the program (single tones with `renderTone` from the file, chords through
    // planning and compute core), every sound at a common level (at most −23 LUFS, no peak above 0.89). Without the
    // variable it reports that and checks nothing. Check: `Hoertest.exe --liste-pruefen <folder>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34K_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34K_WAV not set — no listening samples");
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
        REQUIRE_MESSAGE(!ids.contains(id), "duplicate: " << id.toStdString());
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
    const auto storeLine = [&](const Instrument& inst, const ToneSpec& t, const QString& strength, const QString& version, const QString& articulation = {}) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(t.height) + QStringLiteral("_") + strength +
                           (articulation.isEmpty() ? QString() : QStringLiteral("_") + articulation);
        addEntry(id, renderTone(inst, t, kRate).data, axesOf(inst, t.height, strength, articulation), version);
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
    int pairs = 0;
    const auto pair = [&](const QString& a, const QString& b, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), prompt}});
        ++pairs;
    };
    const std::string names[] = {"harpsichord", "concert_harp", "classical_guitar", "lute", "oud"};
    std::map<std::string, Instrument> inst;
    for (const std::string& n : names) inst.emplace(n, readFile(presetOf(n)));
    const auto withName = [](Instrument i, const char* extra) {
        i.name += QString::fromLatin1(extra);
        return i;
    };

    // (A) three registers and three strengths per instrument, held 2 s
    for (const std::string& n : names)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = presetOf(n).performance;
        for (const int height : {s.noteMin + 5, (s.noteMin + s.noteMax) / 2, s.noteMax - 5})
            for (const Strength& st : strengths)
                single(storeLine(i, held(i, height, kHoldMs, st.velocityLevel), QString::fromLatin1(st.name), QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(i.title));
    }
    // (B) the harpsichord: buff stop on against off, key impact against without
    {
        const Instrument& c = inst.at("harpsichord");
        Instrument buffStop = withName(c, "_buff_stop");
        setCoreValue(buffStop, "buffStop", core_models::Value{std::string("on")});
        for (const int height : {48, 65})
            pair(storeLine(buffStop, held(buffStop, height, kHoldMs, -9), QStringLiteral("a-9"), QStringLiteral("lautenzug"), QStringLiteral("lautenzug")),
                 storeLine(c, held(c, height, kHoldMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe")),
                 QStringLiteral("Welcher klingt nach einem Cembalo mit Lautenzug (gedaempft, kurz, wie gezupft)?"));
        Instrument withoutImpulse = withName(c, "_no_knock");
        setCoreValue(withoutImpulse, "knockImpulse", core_models::Value{0.0});
        pair(storeLine(c, held(c, 60, 600, 0), QStringLiteral("a0"), QStringLiteral("vorgabe"), QStringLiteral("kurz")),
             storeLine(withoutImpulse, held(withoutImpulse, 60, 600, 0), QStringLiteral("a0"), QStringLiteral("ohne_stoss"), QStringLiteral("kurz")),
             QStringLiteral("Welcher klingt mehr nach einem echten Cembalo (mit Tastenstoss: ein dumpfer Schlag beim Anschlag)?"));
    }
    // (C) laissez vibrer: plucked briefly, not damped
    for (const std::string& n : names)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = presetOf(n).performance;
        ToneSpec t = held(i, (s.noteMin + s.noteMax) / 2, 300, -9);
        t.endMs = 0;
        single(storeLine(i, t, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("laissez_vibrer")),
               QStringLiteral("Klingt der freie Ausklang von %1 glaubhaft (Dauer, Farbe am Ende)?").arg(i.title));
    }
    // (D) sympathetic resonance on against off (guitar, harp). The selection of the harp (PD2 a) against all 46 strings
    // is not in the list (HA1 a, S244): the core knows no "all strings", the comparison has been measured
    // (proben/2026-11-30_S228_harfe_pedale.txt: at most 0.40 LU, 1.1 dB)
    for (const auto& [n, height] : {std::pair<std::string, int>{"classical_guitar", 57}, std::pair<std::string, int>{"concert_harp", 60}})
    {
        const Instrument& i = inst.at(n);
        Instrument without = withName(i, "_no_sympathetic");
        setCoreValue(without, "sympatheticStrings", core_models::Value{std::string("none")});
        pair(storeLine(i, held(i, height, 800, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("kurz")),
             storeLine(without, held(without, height, 800, -9), QStringLiteral("a-9"), QStringLiteral("ohne_mitschwingen"), QStringLiteral("kurz")),
             QStringLiteral("Welcher klingt natuerlicher (mit mitschwingenden Saiten: ein leiser Nachhall nach dem Abdaempfen)?"));
    }
    // (E) double course against one string: the lute, course 5 (A3, two strings in unison)
    {
        const Instrument& l = inst.at("lute");
        Instrument one = withName(l, "_single_course");
        core_models::Value* w = one.layers[0].coreValues.find("stringSet");
        REQUIRE(w != nullptr);
        auto* list = std::get_if<core_models::List>(w);
        REQUIRE(list != nullptr);
        bool first = false;
        const auto previous = list->entries.size();
        std::erase_if(list->entries, [&](const core_models::Values& e) {
            const core_models::Value* c = e.find("course");
            const auto* course = c != nullptr ? std::get_if<std::int64_t>(c) : nullptr;
            if (course == nullptr || *course != 5) return false;
            if (!first)
            {
                first = true;
                return false;
            }
            return true;
        });
        REQUIRE(list->entries.size() == previous - 1);
        adoptCoreStrings(one);
        pair(storeLine(l, held(l, 57, kHoldMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("doppelchor")),
             storeLine(one, held(one, 57, kHoldMs, -9), QStringLiteral("a-9"), QStringLiteral("eine_saite"), QStringLiteral("eine_saite")),
             QStringLiteral("Welcher klingt mehr nach einer Laute (Doppelchor: zwei Saiten im Einklang, leicht schwebend)?"));
    }
    // (F) a chord as strum Down against Up (guitar, lute), through planning and compute core
    for (const auto& [n, grip] : {std::pair<std::string, const std::vector<std::pair<int, int>>*>{"classical_guitar", &kAtGuitar},
                                    std::pair<std::string, const std::vector<std::pair<int, int>>*>{"lute", &kAtLute}})
    {
        const Instrument& i = inst.at(n);
        const QString name = QString::fromStdString(n);
        const QString from = name + QStringLiteral("_Am_strum_down"), isOpen = name + QStringLiteral("_Am_strum_up");
        addEntry(from, chordAsInProgram(name, *grip, StrokeKind::Down), axesOf(i, grip->front().first, QStringLiteral("loop"), QStringLiteral("strum_down")),
                  QStringLiteral("vorgabe"));
        addEntry(isOpen, chordAsInProgram(name, *grip, StrokeKind::Up), axesOf(i, grip->front().first, QStringLiteral("loop"), QStringLiteral("strum_up")),
                  QStringLiteral("vorgabe"));
        pair(from, isOpen, QStringLiteral("Klingen Down und Up glaubhaft verschieden (Up: hohe Saite zuerst, heller)? Welcher klingt natuerlicher?"));
    }
    // (G) palm mute, flageolet (12th fret), bend by a whole tone — on guitar, lute, oud
    for (const auto& [n, stringIndex, empty] : {std::tuple<std::string, int, int>{"classical_guitar", 3, 55}, std::tuple<std::string, int, int>{"lute", 5, 57},
                                         std::tuple<std::string, int, int>{"oud", 4, 55}})
    {
        const Instrument& i = inst.at(n);
        ToneSpec pm = held(i, empty + 5, 800, -9);
        pm.stringIndex = stringIndex;
        pm.articulations = kPalmMute;
        single(storeLine(i, pm, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("palm_mute")),
               QStringLiteral("Klingt Palm mute an %1 glaubhaft (gedaempft am Steg, kurz)?").arg(i.title));
        ToneSpec fl = held(i, empty + 12, kHoldMs, -9);
        fl.stringIndex = stringIndex;
        fl.partial = 2;
        single(storeLine(i, fl, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("flageolett")),
               QStringLiteral("Klingt das Flageolett am 12. Bund von %1 glaubhaft (glockig, ohne Grundton)?").arg(i.title));
        ToneSpec bend = held(i, empty + 5, kHoldMs, -9);
        bend.stringIndex = stringIndex;
        bend.bend = {{0, 0}, {300, 4}};  // the template *Bend*: a whole tone in the first third
        single(storeLine(i, bend, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("bend")),
               QStringLiteral("Klingt der Bend um einen Ganzton an %1 glaubhaft?").arg(i.title));
    }
    // (H) classical_guitar (core) against nylon_guitar (string of the app)
    {
        const Instrument& g = inst.at("classical_guitar");
        const Instrument nylon = readBundled(QStringLiteral("nylon_guitar"));
        for (const int height : {50, 57, 69})  // A2 (45) is already in (A)
        {
            ToneSpec tn = held(nylon, height, kHoldMs, 0);
            pair(storeLine(g, held(g, height, kHoldMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe")),
                 storeLine(nylon, tn, QStringLiteral("app"), QStringLiteral("nylon_guitar")),
                 QStringLiteral("Welche klingt mehr nach einer klassischen Gitarre?"));
        }
    }

    const qsizetype pointsPlanned = points.size();
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34k: Klasse 2 gezupfte Saite — Cembalo, Konzertharfe, Gitarre, Laute, Oud")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der fuenf Instrumente des Kerns pluckedString (ungemessen): Lage und Staerke, "
                                                "Lautenzug und Tastenstoss des Cembalos, laissez vibrer, Mitschwingen an / aus (die Auswahl der "
                                                "Harfe gegen alle 46 Saiten ist gemessen, HA1 a), Doppelchor der Laute, Strum Down / Up, Palm mute, Flageolett, Bend; classical_guitar "
                                                "gegen nylon_guitar. Loest IC 02_zupf_saite ab (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("die mitgelieferte Datei (Kern pluckedString, gestimmt, Pegel auf dem Bezug), ungemessen")},
                     {QStringLiteral("lautenzug"), QStringLiteral("das Cembalo mit Lautenzug (buffStop on)")},
                     {QStringLiteral("ohne_stoss"), QStringLiteral("das Cembalo ohne Tastenstoss (knockImpulse 0)")},
                     {QStringLiteral("ohne_mitschwingen"), QStringLiteral("dieselbe Datei ohne mitschwingende Saiten (sympatheticStrings none)")},
                     {QStringLiteral("eine_saite"), QStringLiteral("die Laute mit nur einer Saite in Chor 5")},
                     {QStringLiteral("nylon_guitar"), QStringLiteral("nylon_guitar: die Saite der App (S133), zum Vergleich")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34K_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop pluck 34k-10 listening*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs) under " << folder.toStdString());
    MESSAGE("Level " << level.target << " LUFS; " << level.muted.size() << " still: " << level.muted.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without a tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(pairs == 11);
    CHECK(pointsPlanned == 45 + 3 + 5 + 2 + 1 + 2 + 9 + 3);
    CHECK(cleaned.withoutTone.isEmpty());
    // ZD1-1 a (S224): the harp follows the velocity level only through displacement and release speed, tilt 0 — brought
    // to the same loudness its strengths sound the same, the list keeps only −9 per register (LV6-1 a)
    QStringList same = cleaned.same;
    same.sort();
    CHECK(same == QStringList{QStringLiteral("concert_harp_30_a-18"), QStringLiteral("concert_harp_30_a0"), QStringLiteral("concert_harp_64_a-18"),
                                QStringLiteral("concert_harp_64_a0"), QStringLiteral("concert_harp_99_a-18"), QStringLiteral("concert_harp_99_a0")});
    CHECK(level.muted.isEmpty());
}

TEST_CASE("Loop pluck 34k-10 compute time: harp with sympathetic resonance; guitar chord with six notes; strum of the lute — share of real time")
{
    // KR1 a: reports only numbers, without a limit — the limit 4.6 % (RZ1-1 a) comes after the cooling has been
    // replaced. Measured along the path of the app (planning, sounds, compute core), the smaller of two runs (the first
    // loads body and table). Alongside it, on CCD2, the clock probe `.claude/handover/taktprobe.py` (by hand, not in
    // this case).
    const auto share = [](const auto& compute, double seconds) {
        double best = 1e9;
        for (int i = 0; i < 2; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            compute();
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / seconds;
    };
    const Instrument harp = readFile(presetOf("concert_harp"));
    std::vector<float> lastTone;
    const ToneSpec t = held(harp, 60, 2000, 0);
    const double hx = share([&] { lastTone = renderTone(harp, t, kRate).data; }, 2.0);
    const double hs = static_cast<double>(lastTone.size() / 2) / kRate;
    MESSAGE("Harp C4 with sympathetic resonance, 2 s held (tone " << hs << " s): " << 100.0 * hx << " % of 2 s");
    const double gx = share([&] { lastTone = chordAsInProgram(QStringLiteral("classical_guitar"), kEGuitar, StrokeKind::Down); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Guitar E major, six notes, Strum Down, one bar at 90 BPM: " << 100.0 * gx << " % of real time");
    const double lx = share([&] { lastTone = chordAsInProgram(QStringLiteral("lute"), kAtLute, StrokeKind::Down); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Lute Am, five courses, Strum Down, one bar at 90 BPM: " << 100.0 * lx << " % of real time");
    CHECK(hx > 0.0);
    CHECK(gx > 0.0);
    CHECK(lx > 0.0);
}
