/**
 ****************************************************************************************
 * @file   test_LoopToneBar.cpp
 * @brief  Loop, stage 34g: the bundled instruments of the core `bar` (family 4, plate and bar)
 *         (docs/audio/Instrumente_IC_Konzept.md 34g-5, KS1 a–KS4 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Reads from the working directory — start the test exe from the project root.
 *
 * - **Writing** (pattern `grand_piano`, `test_LoopHammerString.cpp`): `LUMIVIZ_TONE_BAR_INSTRUMENTS_WRITE=1` writes
 *   the nine shipped presets (KS4 a) as `asset/loop/instruments/<name>.lvinst` with the writer of the
 *   program — without tuned values and reference. Then per file `InstrumentTuneTool <file> --all --reference`
 *   (tunes the level of the partner and the windows of the bow, sets the reference) and `python
 *   asset/loop/instrument_catalog.py`.
 * - **Guard** (without tuning): every file readable, core `bar`, its values those of the preset (except for the tuned
 *   ones and the reference), the keyboard after the key range; the windows of the vibraphone equal to those from IC
 *   (`werte/stab_ic.txt`) and the tone from the values of the file bit for bit equal to the IC fingerprint. Whether the
 *   tuned values and the reference fit the values is checked by `*Instrument tuning*` (fingerprint) and the reference
 *   there.
 * - **Listening samples** for HoerTest_Helper: `LUMIVIZ_34G_WAV=hoertest/listen/stab_34g` writes there `liste.json`,
 *   `klaenge/` and `klaenge.sha256` (concept of the helper §11, §12).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "ListeningListStore.hpp"
#include "ListeningListLevel.hpp"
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
#include <filesystem>
#include <fstream>
#include <map>
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace tonebar = lumi::core_models::tonebar;

namespace
{

QString fileOf(const tonebar::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// A pedal on the right (Sustain) only for instruments with a damper (since KL4 a the table carries the key range).
Keyboard keyboardOf(const tonebar::ToneBarPerformance& s)
{
    Keyboard t;
    t.left = PedalKind::None;
    t.center = PedalKind::None;
    t.right = s.damper != tonebar::DamperKind::None ? PedalKind::Sustain : PedalKind::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// The instrument of a preset, as the program writes it (the tuned values as the preset carries them).
Instrument instrumentOf(const tonebar::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = QString::fromStdString(v.title);
    s.coreName = QString::fromUtf8(tonebar::kCoreName.data(), static_cast<qsizetype>(tonebar::kCoreName.size()));
    s.coreValues = tonebar::valuesOf(v);  // with the sources of the preset (QM1 a)
    // sanitized as the program writes (an empty curve gets the default of the table within the key range of the
    // instrument); the tuned ones are still empty — the sanitizing reports that, the tool tunes them afterwards
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

/// The references from IC (`werte/stab_ic.txt`): fingerprints of the tones and the windows of the bow.
struct IcReference
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::vector<core_models::NoteValue>> window;
};

IcReference icReference()
{
    IcReference r;
    std::ifstream f(testpaths::folder() / "werte" / "stab_ic.txt");
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string kind, name;
        z >> kind >> name;
        if (kind == "abdruck")
            z >> r.fingerprint[name];
        else if (kind == "fenster")
        {
            std::string pair;
            while (z >> pair)
            {
                const auto same = pair.find('=');
                r.window[name].push_back({std::stoi(pair.substr(0, same)), std::strtod(pair.c_str() + same + 1, nullptr)});
            }
        }
    }
    return r;
}

}  // namespace

TEST_CASE("Loop tone bar 34g the bundled bar instruments carry their preset")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_TONE_BAR_INSTRUMENTS_WRITE") == 1)
        for (const tonebar::Preset& v : tonebar::templates())
        {
            if (!v.shipped) continue;
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(instrumentOf(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --all --reference, then instrument_catalog.py");
        }

    const IcReference icb = icReference();
    const std::map<std::string, std::string>& ic = icb.fingerprint;
    REQUIRE_MESSAGE(ic.size() == 11, "werte/stab_ic.txt missing");
    REQUIRE(icb.window.size() == 6);
    const core_models::ParameterTable& table = tonebar::coreType().table;
    int checked = 0;
    for (const tonebar::Preset& v : tonebar::templates())
    {
        CAPTURE(v.name);
        QFile file(fileOf(v));
        if (!v.shipped)
        {
            CHECK_FALSE(file.exists());  // KS4 a: the steel drum does not come along
            continue;
        }
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), "not found — LUMIVIZ_TONE_BAR_INSTRUMENTS_WRITE=1, then InstrumentTuneTool");
        Instrument actual;
        REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                        "not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("bar"));
        CHECK(s.bodyRef.isEmpty());
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.performance));
        CHECK(core_models::isUnmeasured(table, s.coreValues));
        ++checked;

        // the values of the preset (sanitized), without the tuned ones and the reference
        core_models::Values target = tonebar::valuesFrom(v.performance);
        (void)core_models::sanitizeValues(table, target);  // reports the empty tuned ones — the tool tunes them
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.tuned || a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_TONE_BAR_INSTRUMENTS_WRITE=1, InstrumentTuneTool, instrument_catalog.py");
        }

        // the windows of the bow, tuned by the tool on the model, bit for bit like IC `Tuning.inc` (KS3 a)
        const tonebar::ToneBarPerformance performance = tonebar::performanceFrom(s.coreValues);
        if (performance.bow)
            for (const auto& [name, points] : icb.window)
            {
                CAPTURE(name);
                CHECK(s.coreValues.curve(name).points == points);
            }

        // the tone from the values of the file bit for bit like IC (like test_InstrumentModelsToneBar: middle, velocity
        // level −12)
        tonebar::ToneBarStroke n;
        n.note = (performance.noteMin + performance.noteMax) / 2;
        n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
        n.velocityLevel = -12;
        if (performance.motor) n.motor = {{0.0, 3.0}};
        std::vector<float> tone;
        tonebar::computeToneBarTone(performance, n, tone, tonebar::toneBarTail(performance, n, 48000 * 3));
        CHECK(core_models::fingerprint(tone) == ic.at("stab_" + v.performance.name + "_mitte_a-12"));
    }
    CHECK(checked == 9);
}

TEST_CASE("Loop tone bar 34g listening samples (LUMIVIZ_34G_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; IC against synth")
{
    // Tool (sub-plan 34g-6): writes the list of the bar instruments in the format of HoerTest_Helper (its concept §11,
    // §12, schema 1; pattern of the IC list `hoertest/listen/ic/04_platte_stab`) into the folder of the variable — the
    // listening location `…\cmake\hoerproben\LumiViz\stab_34g` (AU3, S182): `liste.json`, `klaenge/` and `klaenge.sha256`;
    // the list and the fingerprints afterwards also go versioned to `hoertest/listen/stab_34g` (AU3-1 a). Computed as
    // in the program (renderTone from the file), held 2 s, every sound at one common level (at most −23 LUFS, without a
    // peak above 0.89; BS.1770-4, `AudioCore/Loudness`;
    // the loudness before that is given as the measured value `lufs_before`). Without the variable it reports that and
    // checks nothing. Checking: `Hoertest.exe --liste-pruefen <folder>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34G_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34G_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    constexpr int kHoldMs = 2000;
    // the common level: at most −23 LUFS (like pv1), low enough that no peak exceeds 0.89 (−1 dBFS; short
    // strokes have a large peak for their loudness — IC therefore chose −29.4)
    constexpr double kTargetMax = -23.0;
    constexpr double kPeakMax = 0.89;
    const auto read = [](const QString& name) {
        QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
        Instrument i;
        REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString());
        REQUIRE(fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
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
    const auto storeLine = [&](const Instrument& inst, const QString& instrument, int height, const Strength& st, const QString& version) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(height) + QStringLiteral("_") + QString::fromLatin1(st.name);
        if (ids.contains(id)) return id;  // the same sound from the series of registers and from a comparison
        ids << id;
        ToneSpec t;
        t.instrument = inst.name;
        t.height = height;
        t.durationMs = kHoldMs;
        t.velocityLevel = st.velocityLevel;
        Sound k = renderTone(inst, t, kRate);
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(k.data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(k.data)});
        const QJsonObject axes{{QStringLiteral("instrument"), instrument},
                                 {QStringLiteral("taste"), height},
                                 {QStringLiteral("ton"), toneName(height)},
                                 {QStringLiteral("staerke"), QString::fromLatin1(st.name)}};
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
    // three registers and three strengths per instrument; the steel drum is not shipped (KS4 a) but is listened to —
    // from the core of LumiViz, tuned as by the tool (Deluxe, LG1 a: the list of LumiViz replaces IC 04). Its items come
    // at the end, so that the ids of the others stay, which answers already refer to
    const auto placementsAndStrengths = [&](const tonebar::Preset& v, const Instrument& inst, const QString& version) {
        const int placements[] = {v.performance.noteMin + 5, (v.performance.noteMin + v.performance.noteMax) / 2, v.performance.noteMax - 5};
        for (const int height : placements)
            for (const Strength& st : strengths)
            {
                const QString id = storeLine(inst, inst.title, height, st, version);
                points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                          {QStringLiteral("art"), QStringLiteral("einzel")},
                                          {QStringLiteral("klang"), id},
                                          {QStringLiteral("frage"), QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title)},
                                          {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
            }
    };
    for (const tonebar::Preset& v : tonebar::templates())
        if (v.shipped) placementsAndStrengths(v, read(QString::fromStdString(v.name)), QStringLiteral("ic"));
    // blind: the model from IC against the replica of the same name (IK2-8 a: Patrik decides after listening)
    int pairs = 0;
    for (const char* name : {"marimba", "vibraphone", "kalimba"})
    {
        const Instrument ic = read(QString::fromLatin1(name));
        const Instrument synth = read(QStringLiteral("synth_") + QString::fromLatin1(name));
        const tonebar::ToneBarPerformance s = tonebar::performanceFrom(ic.layers[0].coreValues);
        for (const int height : {s.noteMin + 12, (s.noteMin + s.noteMax) / 2, s.noteMax - 12})
        {
            const QString a = storeLine(ic, ic.title, height, strengths[1], QStringLiteral("ic"));
            const QString b = storeLine(synth, ic.title, height, strengths[1], QStringLiteral("synth"));
            points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                      {QStringLiteral("art"), QStringLiteral("paar")},
                                      {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                      {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach %1?").arg(ic.title)}});
            ++pairs;
        }
    }
    int deluxe = 0;
    for (const tonebar::Preset& v : tonebar::templates())
        if (!v.shipped)
        {
            const QString name = QString::fromStdString(v.name);
            placementsAndStrengths(v, preset::asFromFile(instrumentOf(v), name), QStringLiteral("deluxe"));
            ++deluxe;
        }
    // the common level, every sound readjusted; silent ones do not enter the list (PN2 a, S186 — a finding of the
    // unmeasured defaults: at high pitches the strike is too weak at small strength); before that, those without tone
    // and those sounding the same are taken out (LV6-3 a, LV6-1 a: the kalimba is plucked linearly, its strengths sound
    // the same)
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    const double target = level.target;
    const QStringList& silence = level.muted;
    hoerliste::withoutSounds(sounds, measuredValues, points, silence);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34g: die Stabspiele des Kerns bar, gegen die Nachbildungen; Deluxe Steeldrum")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der neun Stabspiele aus IC (ungemessen, Z2 a) und welches den Namen behaelt, IC oder "
                                                "Synth (IK2-8 a); die Steeldrum (nicht ausgeliefert, KS4 a; Tonfelder Platzhalter) als Beleg "
                                                "fuer Deluxe (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("ic"), QStringLiteral("die Vorgabe des Kerns bar aus InstrumentsCalculation (LumiViz Stufe 34g), ungemessen")},
                     {QStringLiteral("synth"), QStringLiteral("die Nachbildung aus Schichten (synth_<name>)")},
                     {QStringLiteral("deluxe"), QStringLiteral("Vorgabe des Kerns bar ohne mitgelieferte Datei (Deluxe, KS4 a), ungemessen")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34G_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop tone bar 34g listening*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a: list and fingerprints also versioned under hoertest/listen/<list>
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs IC against synth) under " << folder.toStdString());
    MESSAGE("Level " << target << " LUFS; " << silence.size() << " silent (below −70 LUFS, not in the list, PN2 a): "
                     << silence.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without a tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same, not in the list (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(deluxe == 1);
    CHECK(pairs == 9);
    // the middle notes of the pairs are already in the series of registers
    CHECK(sounds.size() + silence.size() + cleaned.withoutTone.size() + cleaned.same.size() == 81 + 9 + 9 + 6);
    // LV6-1 a: of the kalimba only a-12 stays per tone (it is plucked linearly, KA1 a — finding on the model)
    CHECK(cleaned.same.size() == 6);
    CHECK(std::all_of(cleaned.same.begin(), cleaned.same.end(), [](const QString& id) { return id.startsWith(QStringLiteral("kalimba_")); }));
    CHECK(cleaned.withoutTone.isEmpty());
}
