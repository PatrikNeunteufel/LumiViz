/**
 ****************************************************************************************
 * @file   test_LoopZupfInstrumente.cpp
 * @brief  Stufe 34k-9: die mitgelieferten Instrumente des Kerns `pluckedString` — `harpsichord`, `concert_harp`,
 *         `classical_guitar`, `lute`, `oud` (docs/audio/Instrumente_IC_Konzept.md 34k-9, UT1 a)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Schreiben** (Muster `test_LoopZunge.cpp`): `LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1` schreibt die fuenf Vorlagen als
 *   `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des Programms — Kern-Schicht mit den Werten der Vorlage
 *   (mit Quellen, QM1 a), Koerper `lib:<name>`, Cembalo und Harfe mit Tastatur ohne Pedale, Gitarre, Laute, Oud mit dem
 *   Saitensatz des Kerns (nur Capo, Saitenwahl, Strum in der Datei, 34k-8e); ohne die Tafel des Umlauf-Filters und ohne
 *   Bezug. Danach je Datei `InstrumentTuneTool <datei> --all --reference` (UT1 a), dann
 *   `python asset/loop/instrument_katalog.py`.
 * - **Waechter** (ohne zu stimmen): jede Datei lesbar, Kern `pluckedString`, ihr Koerper, ihre Tastatur bzw. ihr
 *   Saitensatz; jeder Wert der Tafel gleich dem des Instruments, das die Tests aus der Vorlage und der Tafel in
 *   `werte/zupf_umlauf.json` bauen (`ZupfInstrument.hpp`) — darin die vom Werkzeug gestimmte Tafel Bit fuer Bit gegen die
 *   der Tests (UT1 a) und der Bezug; kein gestimmter Wert veraltet; ein Ton ueber den Kern aus den Werten der Datei Bit
 *   fuer Bit gleich dem aus den Werten der Tests.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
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

/// Ohne Pedale: das Cembalo hat Daempfer ohne Pedal, die Harfe keine Daempfer; den Umfang traegt die Tafel (KL4 a), die
/// Pedale der Harfe die Gruppe *Pedals* der Tafel (PD1 a).
Keyboard keyboardOf(const pluck::PluckPerformance& s)
{
    Keyboard t;
    t.left = PedalArt::None;
    t.center = PedalArt::None;
    t.right = PedalArt::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt — ohne die Tafel des Umlauf-Filters und Bezug (die setzt
/// das Werkzeug, UT1 a).
Instrument forWriting(const pluck::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(pluck::kCoreName.data(), static_cast<qsizetype>(pluck::kCoreName.size()));
    s.coreValues = pluck::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    s.bodyRef = bodyOf(v);
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // meldet die leere Tafel — die stimmt das Werkzeug
    i.layers[0] = s;
    if (v.performance.perString())
        adoptCoreStrings(i);  // der Satz des Kerns; die Datei traegt nur Capo, Saitenwahl, Strum (34k-8e)
    else
        i.keyboard = keyboardOf(v.performance);
    return i;
}

/// Die mitgelieferte Datei einer Vorlage, wie das Programm sie liest.
Instrument readFile(const pluck::Preset& v)
{
    QFile file(fileOf(v));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), v.name << " not found — LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i),
                    v.name << " not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
    i.name = QString::fromStdString(v.name);
    return i;
}

/// Ein Ton ueber den Kern aus den Werten: Stufe 0 an der Mitte, 0,4 s gehalten, starrer Steg.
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

/// Eine mitgelieferte Datei, wie das Programm sie liest (auch ohne Kern, etwa `nylon_guitar`).
Instrument readBundled(const QString& name)
{
    QFile file(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i));
    i.name = name;
    return i;
}

/// Die Saite fuer einen Einzelton: die hoechste, auf der er greifbar ist (der tiefste Bund); −1 ohne Saitensatz.
int stringFor(const Instrument& inst, int height)
{
    for (int s = static_cast<int>(inst.strings.openNote.size()) - 1; s >= 0; --s)
        if (grabbableOn(inst.strings, s, height)) return s;
    return -1;
}

/// Ein gehaltener Einzelton wie eine Note im Loop: angeschlagen, `dauerMs` gehalten, am Ende abgedaempft.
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

/// Einen Wert der Kern-Schicht setzen.
void setCoreValue(Instrument& inst, const char* name, const core_models::Value& value)
{
    core_models::Value* w = inst.layers[0].coreValues.find(name);
    REQUIRE_MESSAGE(w != nullptr, name);
    *w = value;
}

/// Ein Akkord (ein Takt, 90 BPM, eine halbe Note) ueber Planung und Rechenkern, wie im Programm: (Hoehe, Saite) je Note,
/// der Anschlag Down oder Up. Das Instrument kommt ueber die Auskunft aus `asset/loop/instruments`.
std::vector<float> chordAsInProgram(const QString& instrument, const std::vector<std::pair<int, int>>& grip, StrokeKind art)
{
    Loop loop;
    loop.bpm = 90.0;
    Pattern m;
    m.name = QStringLiteral("Chord");
    m.art = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 1;
    for (const auto& [height, stringIndex] : grip)
    {
        Note n{0, 8, height};
        n.loudness = 0.8;
        n.stringIndex = stringIndex;
        m.notes.push_back(n);
    }
    m.strokes = {Stroke{0, art, -1.0}};
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

// Am auf Gitarre (leer 40 45 50 55 59 64) und Laute (leer 38 41 43 48 53 57 62 67), (Hoehe, Saite ab der tiefsten)
const std::vector<std::pair<int, int>> kAmGuitar = {{45, 1}, {52, 2}, {57, 3}, {60, 4}, {64, 5}};
const std::vector<std::pair<int, int>> kAmLute = {{45, 2}, {52, 3}, {57, 4}, {60, 5}, {64, 6}};
const std::vector<std::pair<int, int>> kEGuitar = {{40, 0}, {47, 1}, {52, 2}, {56, 3}, {59, 4}, {64, 5}};

}  // namespace

TEST_CASE("Loop pluck 34k-9 the bundled plucked instruments carry their preset and their tuning (UT1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN") == 1)
        for (const pluck::Preset& v : pluck::templates())
        {
            if (!v.shipped) continue;
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(alsJson(forWriting(v))).toJson(QJsonDocument::Indented)) > 0);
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
            CHECK(set.strings == actual.strings);  // geladen mit dem Satz des Kerns
            CHECK(actual.strings.isStringInstrument());
        }
        else
        {
            REQUIRE(actual.keyboard.has_value());
            CHECK(*actual.keyboard == keyboardOf(v.performance));
            CHECK_FALSE(actual.strings.isStringInstrument());
        }
        core_models::Values sanitized = s.coreValues;
        CHECK(core_models::sanitizeValues(table, sanitized).empty());               // vollstaendig gestimmt, mit Bezug
        CHECK_MESSAGE(core_models::staleTunedValues(table, s.coreValues).empty(), "stale — InstrumentTuneTool <file> --all --reference");
        ++checked;

        // jeder Wert gleich dem des Instruments der Tests (Vorlage, Tafel aus werte/zupf_umlauf.json, Bezug nach der Tafel)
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
                CHECK_MESSAGE(*wi == *ws, "stale — LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }
        // der Ton ueber den Kern aus den Werten der Datei wie aus denen der Tests
        const int center = (v.performance.noteMin + v.performance.noteMax) / 2;
        CHECK(core_models::fingerprint(toneOf(s.coreValues, center)) == core_models::fingerprint(toneOf(w, center)));
    }
    CHECK(checked == 6);  // GS-4-1 a (S261): dazu die Gitarre in D
}

TEST_CASE("Loop pluck 34k-10 listening samples (LUMIVIZ_34K_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; articulations; sympathetic resonance")
{
    // Werkzeug (Teilplan 34k-10-4, Muster `Loop Zunge 34j-9 Hoerproben`): schreibt die Liste im Format von HoerTest_Helper
    // in den Ordner der Variable — der Hoerort `…\cmake\hoerproben\LumiViz\zupf_34k` (AU3), Liste und Abdruecke
    // danach auch unter `hoertest/listen/zupf_34k` (AU3-1 a). Sie loest IC `02_zupf_saite` ab (LG1 a). Gerechnet wie im
    // Programm (Einzeltoene mit `rendereTon` aus der Datei, Akkorde ueber Planung und Rechenkern), jeder Klang auf einen
    // gemeinsamen Pegel (hoechstens −23 LUFS, ohne Spitze ueber 0,89). Ohne die Variable meldet er das und prueft nichts.
    // Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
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

    // (A) je Instrument drei Lagen und drei Staerken, 2 s gehalten
    for (const std::string& n : names)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = presetOf(n).performance;
        for (const int height : {s.noteMin + 5, (s.noteMin + s.noteMax) / 2, s.noteMax - 5})
            for (const Strength& st : strengths)
                single(storeLine(i, held(i, height, kHoldMs, st.velocityLevel), QString::fromLatin1(st.name), QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(i.title));
    }
    // (B) das Cembalo: Lautenzug an gegen aus, Tastenstoss gegen ohne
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
    // (C) laissez vibrer: kurz angeschlagen, nicht abgedaempft
    for (const std::string& n : names)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = presetOf(n).performance;
        ToneSpec t = held(i, (s.noteMin + s.noteMax) / 2, 300, -9);
        t.endMs = 0;
        single(storeLine(i, t, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("laissez_vibrer")),
               QStringLiteral("Klingt der freie Ausklang von %1 glaubhaft (Dauer, Farbe am Ende)?").arg(i.title));
    }
    // (D) Mitschwingen an gegen aus (Gitarre, Harfe). Die Auswahl der Harfe (PD2 a) gegen alle 46 Saiten steht nicht in der
    // Liste (HA1 a, S244): der Kern kennt kein „alle Saiten“, der Vergleich ist gemessen (proben/2026-11-30_S228_harfe_pedale.txt:
    // hoechstens 0,40 LU, 1,1 dB)
    for (const auto& [n, height] : {std::pair<std::string, int>{"classical_guitar", 57}, std::pair<std::string, int>{"concert_harp", 60}})
    {
        const Instrument& i = inst.at(n);
        Instrument without = withName(i, "_no_sympathetic");
        setCoreValue(without, "sympatheticStrings", core_models::Value{std::string("none")});
        pair(storeLine(i, held(i, height, 800, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("kurz")),
             storeLine(without, held(without, height, 800, -9), QStringLiteral("a-9"), QStringLiteral("ohne_mitschwingen"), QStringLiteral("kurz")),
             QStringLiteral("Welcher klingt natuerlicher (mit mitschwingenden Saiten: ein leiser Nachhall nach dem Abdaempfen)?"));
    }
    // (E) Doppelchor gegen eine Saite: die Laute, Chor 5 (A3, zwei Saiten im Einklang)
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
    // (F) ein Akkord als Strum Down gegen Up (Gitarre, Laute), ueber Planung und Rechenkern
    for (const auto& [n, grip] : {std::pair<std::string, const std::vector<std::pair<int, int>>*>{"classical_guitar", &kAmGuitar},
                                    std::pair<std::string, const std::vector<std::pair<int, int>>*>{"lute", &kAmLute}})
    {
        const Instrument& i = inst.at(n);
        const QString name = QString::fromStdString(n);
        const QString ab = name + QStringLiteral("_Am_strum_down"), isOpen = name + QStringLiteral("_Am_strum_up");
        addEntry(ab, chordAsInProgram(name, *grip, StrokeKind::Ab), axesOf(i, grip->front().first, QStringLiteral("loop"), QStringLiteral("strum_down")),
                  QStringLiteral("vorgabe"));
        addEntry(isOpen, chordAsInProgram(name, *grip, StrokeKind::Up), axesOf(i, grip->front().first, QStringLiteral("loop"), QStringLiteral("strum_up")),
                  QStringLiteral("vorgabe"));
        pair(ab, isOpen, QStringLiteral("Klingen Down und Up glaubhaft verschieden (Up: hohe Saite zuerst, heller)? Welcher klingt natuerlicher?"));
    }
    // (G) Palm mute, Flageolett (12. Bund), Bend um einen Ganzton — an Gitarre, Laute, Oud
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
        bend.bend = {{0, 0}, {300, 4}};  // die Vorlage *Bend*: ein Ganzton im ersten Drittel
        single(storeLine(i, bend, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("bend")),
               QStringLiteral("Klingt der Bend um einen Ganzton an %1 glaubhaft?").arg(i.title));
    }
    // (H) classical_guitar (Kern) gegen nylon_guitar (Saite der App)
    {
        const Instrument& g = inst.at("classical_guitar");
        const Instrument nylon = readBundled(QStringLiteral("nylon_guitar"));
        for (const int height : {50, 57, 69})  // A2 (45) steht schon in (A)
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
                      "--test-case=\"Loop Zupf 34k-10 Hoerproben*\"\n";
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
    // ZD1-1 a (S224): die Harfe folgt der Stufe nur ueber Auslenkung und Abloesetempo, Neigung 0 — auf gleiche Lautheit
    // gebracht klingen ihre Staerken gleich, die Liste behaelt je Lage nur −9 (LV6-1 a)
    QStringList same = cleaned.same;
    same.sort();
    CHECK(same == QStringList{QStringLiteral("concert_harp_30_a-18"), QStringLiteral("concert_harp_30_a0"), QStringLiteral("concert_harp_64_a-18"),
                                QStringLiteral("concert_harp_64_a0"), QStringLiteral("concert_harp_99_a-18"), QStringLiteral("concert_harp_99_a0")});
    CHECK(level.muted.isEmpty());
}

TEST_CASE("Loop pluck 34k-10 compute time: harp with sympathetic resonance; guitar chord with six notes; strum of the lute — share of real time")
{
    // KR1 a: meldet nur Zahlen, ohne Grenze — die Grenze 4,6 % (RZ1-1 a) kommt nach dem Tausch der Kuehlung. Gemessen ueber
    // den Weg der App (Planung, Klaenge, Rechenkern), das Kleinere aus zwei Laeufen (der erste laedt Koerper und Tafel).
    // Daneben auf CCD2 die Taktprobe `.claude/handover/taktprobe.py` (von Hand, nicht in diesem Fall).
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
    const double gx = share([&] { lastTone = chordAsInProgram(QStringLiteral("classical_guitar"), kEGuitar, StrokeKind::Ab); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Guitar E major, six notes, Strum Down, one bar at 90 BPM: " << 100.0 * gx << " % of real time");
    const double lx = share([&] { lastTone = chordAsInProgram(QStringLiteral("lute"), kAmLute, StrokeKind::Ab); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Lute Am, five courses, Strum Down, one bar at 90 BPM: " << 100.0 * lx << " % of real time");
    CHECK(hx > 0.0);
    CHECK(gx > 0.0);
    CHECK(lx > 0.0);
}
