/**
 ****************************************************************************************
 * @file   test_LoopBowSection.cpp
 * @brief  Tools of stage 36-9e: listening samples of the string section and a piece to measure its loading time
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Both cases only report without their variable; they check the tipping points of BO36 a to BO39 a.
 *
 * - `LUMIVIZ_36_9E_WAV=<…\cmake\hoerproben\LumiViz\ensemble_36>` writes the listening list and places it in the repo (AU3-1 a):
 *   four players against eight as single notes and as a phrase in four parts, the spreads of tuning and onset, one body
 *   against three. `LUMIVIZ_36_9E_RECORDINGS=<…\VSCO-2-CE_Strings>` (CC0) adds recorded sections; the list is complete only
 *   with it.
 * - `LUMIVIZ_36_9E_PIECE=<folder>` writes the phrase as loops of 2 and 32 bars with 1, 4 and 8 players per part, with their
 *   instruments. `test_LoopStart` measures them (`LUMIVIZ_START_MEASUREMENT`, `LUMIVIZ_START_LOOPS`).
 *
 * The phrase is written for this purpose and quotes nothing. Starts from the project root.
 ****************************************************************************************
 */
#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "BowInstrument.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "ListeningListLevel.hpp"
#include "ListeningListStore.hpp"
#include "LoopWithoutEngine.hpp"
#include "audio/WavFile.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;
constexpr double kVibratoCent = 25.0;

/// An instrument with `players` players; the violins with their three bodies (BO39 a).
Instrument section(const QString& name, int players)
{
    if (name == QStringLiteral("violin") && players > 1) return bowtest::violinSection(players);
    Instrument i = bowtest::bowedInstrument(name.toStdString());
    i.layers.front().coreValues.set("sectionPlayers", static_cast<std::int64_t>(players));
    return i;
}

/// Eight bars in G major for violin 1, violin 2, viola and cello, sixteen steps per bar.
std::array<std::vector<Note>, 4> phrase()
{
    std::array<std::vector<Note>, 4> parts;
    const auto add = [&](std::size_t part, int bar, int step, int length, int key, double loudness) {
        parts[part].push_back(Note{16 * bar + step, length, key, loudness});
    };
    struct Tone
    {
        int step, length, key;
    };
    const std::vector<std::vector<Tone>> melody = {
        {{0, 4, 74}, {4, 2, 79}, {6, 2, 83}, {8, 4, 86}, {12, 4, 83}},
        {{0, 4, 81}, {4, 2, 78}, {6, 2, 81}, {8, 8, 84}},
        {{0, 4, 83}, {4, 2, 79}, {6, 2, 83}, {8, 4, 86}, {12, 4, 83}},
        {{0, 6, 88}, {6, 2, 86}, {8, 8, 84}},
        {{0, 2, 84}, {2, 2, 83}, {4, 2, 81}, {6, 2, 83}, {8, 4, 84}, {12, 4, 81}},
        {{0, 2, 81}, {2, 2, 79}, {4, 2, 78}, {6, 2, 76}, {8, 8, 74}},
        {{0, 4, 79}, {4, 4, 83}, {8, 4, 81}, {12, 4, 78}},
        {{0, 16, 79}}};
    // the keys of the two halves of a bar
    constexpr int kSecond[8][2] = {{71, 71}, {72, 72}, {74, 74}, {76, 76}, {76, 76}, {69, 69}, {71, 72}, {71, 71}};
    constexpr int kViola[8][2] = {{62, 62}, {62, 62}, {67, 67}, {67, 67}, {64, 64}, {66, 66}, {62, 66}, {62, 62}};
    constexpr int kCello[8][2] = {{43, 43}, {42, 42}, {43, 43}, {48, 48}, {45, 45}, {50, 50}, {50, 38}, {43, 43}};
    for (int bar = 0; bar < 8; ++bar)
    {
        const auto b = static_cast<std::size_t>(bar);
        for (const Tone& t : melody[b]) add(0, bar, t.step, t.length, t.key, 0.7);
        if (bar == 7)
        {
            add(1, bar, 0, 16, kSecond[bar][0], 0.45);
            add(2, bar, 0, 16, kViola[bar][0], 0.45);
            add(3, bar, 0, 16, kCello[bar][0], 0.6);
            continue;
        }
        for (int eighth = 0; eighth < 8; ++eighth)
        {
            add(1, bar, 2 * eighth, 2, kSecond[bar][eighth / 4], 0.45);
            add(2, bar, 2 * eighth, 2, kViola[bar][eighth / 4], 0.45);
        }
        for (int quarter = 0; quarter < 4; ++quarter) add(3, bar, 4 * quarter, 4, kCello[bar][quarter / 2], 0.6);
    }
    return parts;
}

/// The phrase as a loop; `instrumentOf` names the instrument of `violin`, `viola`, `cello`. One bar of silence in front, so
/// that the first beat has room for its lead.
Loop phraseLoop(const std::function<QString(const QString&)>& instrumentOf, int bars, int repeats)
{
    const std::array<std::vector<Note>, 4> parts = phrase();
    const char* const titles[4] = {"Violin 1", "Violin 2", "Viola", "Cello"};
    const char* const instruments[4] = {"violin", "violin", "viola", "cello"};
    Loop loop;
    loop.bpm = 126.0;
    for (std::size_t p = 0; p < parts.size(); ++p)
    {
        Pattern m;
        m.name = QLatin1String(titles[p]);
        m.kind = PatternKind::Instrument;
        m.instrument = instrumentOf(QLatin1String(instruments[p]));
        m.bars = bars;
        for (const Note& n : parts[p])
            if (n.step < 16 * bars) m.notes.push_back(n);
        m.timeLanes.from(ControlLane::Vibrato) = {{0.0, kVibratoCent}};
        loop.channels.push_back({m.name, true, {{m.name, 1, repeats}}});
        loop.pattern.push_back(std::move(m));
    }
    loop.sanitize();
    return loop;
}

/// `seconds` of a loop from 0.15 s before its second bar, computed as in the program, faded out over 50 ms.
std::vector<float> render(const Loop& loop, double seconds)
{
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    REQUIRE_FALSE(procedure.voices.empty());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    for (const auto& s : sounds) REQUIRE(s != nullptr);
    const double bar = 60.0 / loop.bpm * loop.beatsPerBar;
    const auto from = static_cast<std::size_t>(std::llround((bar - 0.15) * kRate));
    const auto number = static_cast<std::size_t>(std::llround(seconds * kRate));
    std::vector<float> all(2 * (from + number), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(from + number), all.data());
    std::vector<float> out(all.begin() + static_cast<std::ptrdiff_t>(2 * from), all.end());
    constexpr std::size_t kRamp = kRate / 20;
    for (std::size_t i = 0; i < kRamp; ++i)
        for (std::size_t c = 0; c < 2; ++c) out[2 * (number - 1 - i) + c] *= static_cast<float>(i) / static_cast<float>(kRamp);
    return out;
}

/// One note, held for 3 s with vibrato, 4 s in all.
std::vector<float> heldNote(const QString& instrument, int key)
{
    Loop loop;
    loop.bpm = 120.0;  // a step = 125 ms
    Pattern m;
    m.name = QStringLiteral("Note");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 2;
    m.notes = {Note{0, 24, key, 0.6}};
    m.timeLanes.from(ControlLane::Vibrato) = {{0.0, kVibratoCent}};
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 1, 1}}}};
    loop.sanitize();
    return render(loop, 4.0);
}

}  // namespace

TEST_CASE("Loop section 36-9e: a piece in four parts to measure the loading time (LUMIVIZ_36_9E_PIECE)")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_36_9E_PIECE");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_36_9E_PIECE=<folder> writes the loops for test_LoopStart");
        return;
    }
    const QDir folder(target);
    REQUIRE(QDir().mkpath(folder.absolutePath()));
    for (const int players : {1, 4, 8})
    {
        const auto file = [&](const QString& name) { return folder.absoluteFilePath(QStringLiteral("%1_%2.lvinst").arg(name).arg(players)); };
        for (const char* name : {"violin", "viola", "cello"})
            REQUIRE(saveInstrument(section(QLatin1String(name), players), file(QLatin1String(name))));
        CHECK(saveLoop(phraseLoop(file, 2, 1), folder.filePath(QStringLiteral("probe_%1.lvloop").arg(players))));
        CHECK(saveLoop(phraseLoop(file, 8, 4), folder.filePath(QStringLiteral("piece_%1.lvloop").arg(players))));
    }
}

TEST_CASE("Loop section 36-9e: listening samples (LUMIVIZ_36_9E_WAV) - four players against eight; spreads; bodies; recordings")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_36_9E_WAV");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_36_9E_WAV not set — no listening samples");
        return;
    }
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    const QCoreApplication app(argc, argv);
    const QDir dir(target);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));

    // the instruments, each version as own ones: `user:<name>_<version>`
    const QTemporaryDir own;
    REQUIRE(own.isValid());
    setOwnInstrumentFolderForTests(own.path());
    const auto save = [&](const QString& version, int players, const std::function<void(Layer&)>& change = {}) {
        for (const char* name : {"violin", "viola", "cello"})
        {
            Instrument i = section(QLatin1String(name), players);
            if (change) change(i.layers.front());
            REQUIRE(saveInstrument(i, own.filePath(QLatin1String(name) + QLatin1Char('_') + version + QStringLiteral(".lvinst"))));
        }
    };
    save(QStringLiteral("solo"), 1);
    save(QStringLiteral("vier"), 4);
    save(QStringLiteral("acht"), 8);
    save(QStringLiteral("eng"), 8, [](Layer& s) { s.coreValues.set("sectionTuning", 6.0); });
    save(QStringLiteral("weit"), 8, [](Layer& s) { s.coreValues.set("sectionTuning", 14.0); });
    save(QStringLiteral("genau"), 8, [](Layer& s) { s.coreValues.set("sectionOnset", 0.0); });
    save(QStringLiteral("ein_koerper"), 8, [](Layer& s) { s.otherBodies.clear(); });
    const auto user = [](const QString& name, const QString& version) { return QStringLiteral("user:") + name + QLatin1Char('_') + version; };

    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto store = [&](const QString& id, std::vector<float> data, const QString& instrument, const QString& tone, const QString& version) {
        REQUIRE_MESSAGE(!ids.contains(id), "duplicate: " << id.toStdString());
        ids << id;
        const QJsonObject axes{{QStringLiteral("instrument"), instrument}, {QStringLiteral("ton"), tone}, {QStringLiteral("staerke"), QStringLiteral("mf")}};
        const lumi::audio::Loudness before = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version}, {QStringLiteral("achsen"), axes}});
        const QJsonObject value{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                {QStringLiteral("wert"), before.silence ? -300.0 : std::round(before.lufs * 100.0) / 100.0},
                                {QStringLiteral("einheit"), QStringLiteral("LUFS")}};
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes}, {QStringLiteral("fassung"), version}, {QStringLiteral("werte"), QJsonArray{QJsonValue(value)}}});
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

    struct Voice
    {
        QString name, title;
        std::vector<int> keys;
    };
    const std::vector<Voice> voices = {{QStringLiteral("violin"), QStringLiteral("Violinen"), {62, 74, 86}},
                                       {QStringLiteral("viola"), QStringLiteral("Violen"), {50, 62, 74}},
                                       {QStringLiteral("cello"), QStringLiteral("Celli"), {38, 50, 62}}};
    const QString larger = QStringLiteral("Welcher Klang ist die groessere Gruppe?");
    // the phrase: 8 bars of 1.90 s and the tail
    const auto tune = [&](const QString& version, const QString& tone = QStringLiteral("Phrase")) {
        const Loop loop = phraseLoop([&](const QString& name) { return user(name, version); }, 8, 1);
        return store(QStringLiteral("phrase_") + version, render(loop, 16.5), QStringLiteral("Streichorchester ohne Kontrabass"), tone, version);
    };

    // (A) BO36 a: four against eight, and one player as the far end
    const QString phraseEight = tune(QStringLiteral("acht")), phraseFour = tune(QStringLiteral("vier")), phraseSolo = tune(QStringLiteral("solo"));
    pair(phraseEight, phraseFour, larger);
    pair(phraseFour, phraseSolo, larger);
    for (const Voice& v : voices)
        for (const int key : v.keys)
        {
            const auto note = [&](const QString& version) {
                return store(QStringLiteral("%1_%2_%3").arg(v.name).arg(key).arg(version), heldNote(user(v.name, version), key), v.title, toneName(key), version);
            };
            pair(note(QStringLiteral("acht")), note(QStringLiteral("vier")), larger);
        }
    // (B) BO37 a: the spread of the tuning
    const QString tuned = QStringLiteral("Welcher Klang ist der bessere Streicherklang (nicht verstimmt, nicht duenn)?");
    const QString narrow = tune(QStringLiteral("eng")), wide = tune(QStringLiteral("weit"));
    pair(phraseEight, narrow, tuned);
    pair(phraseEight, wide, tuned);
    // (C) BO38 a: the spread of the onsets
    pair(phraseEight, tune(QStringLiteral("genau")), QStringLiteral("Welcher Klang setzt ein wie eine Gruppe von Streichern?"));
    // (D) BO39 a: one violin body against three; one body in viola and cello
    const Voice& violins = voices.front();
    for (const int key : violins.keys)
        pair(QStringLiteral("violin_%1_acht").arg(key),
             store(QStringLiteral("violin_%1_ein_koerper").arg(key), heldNote(user(violins.name, QStringLiteral("ein_koerper")), key), violins.title, toneName(key),
                   QStringLiteral("ein_koerper")),
             QStringLiteral("Welcher Klang klingt mehr nach verschiedenen Instrumenten?"));
    for (std::size_t i = 1; i < voices.size(); ++i)
        for (const int key : voices[i].keys)
            single(QStringLiteral("%1_%2_acht").arg(voices[i].name).arg(key), QStringLiteral("Klingt es nach einer Gruppe (und nicht nach einem vervielfachten Instrument)?"));
    single(phraseEight, QStringLiteral("Klingt es nach einem Streichorchester?"));
    // (E) recorded sections (VSCO 2 CE, CC0); its names count an octave lower than MIDI 60 = C4
    const QString recordings = qEnvironmentVariable("LUMIVIZ_36_9E_RECORDINGS");
    if (recordings.isEmpty()) MESSAGE("LUMIVIZ_36_9E_RECORDINGS not set — the list lacks the recorded sections");
    else
    {
        struct Recording
        {
            const char* file;
            std::size_t voice;
            int key;
        };
        for (const Recording& r : {Recording{"Violin Section/susVib/VlnEns_susVib_D3_v1.wav", 0, 62}, Recording{"Violin Section/susVib/VlnEns_susVib_D5_v1.wav", 0, 86},
                                   Recording{"Viola Section/susvib/ViolaEns_susvib_D2_v1_1.wav", 1, 50}, Recording{"Viola Section/susvib/ViolaEns_susvib_D3_v1_1.wav", 1, 62},
                                   Recording{"Cello Section/susvib/susvib_D2_v1_1.wav", 2, 50}, Recording{"Cello Section/susvib/susvib_D4_v1_1.wav", 2, 74}})
        {
            CAPTURE(std::string(r.file));
            const auto wav = lumi::audio::readWav(QDir(recordings).filePath(QLatin1String(r.file)));
            REQUIRE(wav.has_value());
            std::vector<float> data = lumi::core_models::resample(wav->stereo, 2, wav->rate, kRate);
            constexpr std::size_t kLength = 2 * 4 * kRate;
            data.resize(kLength, 0.0f);
            constexpr std::size_t kRamp = kRate / 2;
            for (std::size_t i = 0; i < kRamp; ++i)
                for (std::size_t c = 0; c < 2; ++c) data[kLength - 2 * (i + 1) + c] *= static_cast<float>(i) / static_cast<float>(kRamp);
            const Voice& v = voices[r.voice];
            const QString id = store(QStringLiteral("%1_%2_aufnahme").arg(v.name).arg(r.key), std::move(data), v.title, toneName(r.key), QStringLiteral("aufnahme"));
            const QString eight = QStringLiteral("%1_%2_acht").arg(v.name).arg(r.key);
            if (!ids.contains(eight)) store(eight, heldNote(user(v.name, QStringLiteral("acht")), r.key), v.title, toneName(r.key), QStringLiteral("acht"));
            // the recordings begin softly and carry little vibrato, so "which is the recording" would answer itself
            pair(eight, id, QStringLiteral("Welche Gruppe klingt schoener, vom weicheren Einsatz abgesehen?"));
        }
    }
    setOwnInstrumentFolderForTests(QString());

    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, -23.0, 0.89);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz Stufe 36: Streicher-Ensemble, vier gegen acht Stimmen")},
        {QStringLiteral("ziel"), QStringLiteral("Kipppunkte von BO36 a bis BO39 a: sind vier Stimmen von acht zu unterscheiden, passt die Streuung von Stimmung und "
                                                "Einsatz, klingen Viola und Cello mit einem Koerper nach einer Gruppe")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("instrument"))}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("acht"), QStringLiteral("acht Stimmen je Gruppe, Vorgaben (BO36 a bis BO39 a)")},
                     {QStringLiteral("vier"), QStringLiteral("vier Stimmen je Gruppe")},
                     {QStringLiteral("solo"), QStringLiteral("eine Stimme je Gruppe")},
                     {QStringLiteral("eng"), QStringLiteral("acht Stimmen, Stimmung streut mit 6 Cent")},
                     {QStringLiteral("weit"), QStringLiteral("acht Stimmen, Stimmung streut mit 14 Cent")},
                     {QStringLiteral("genau"), QStringLiteral("acht Stimmen, alle Einsaetze auf dem Schlag")},
                     {QStringLiteral("ein_koerper"), QStringLiteral("acht Stimmen durch einen Violinkoerper")},
                     {QStringLiteral("aufnahme"), QStringLiteral("Aufnahme einer Gruppe, VSCO 2 CE (CC0)")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_36_9E_WAV=<dieser Ordner> "
                      "LUMIVIZ_36_9E_RECORDINGS=<VSCO-2-CE_Strings> LumiViz.IntegrationTests --test-case=\"Loop section 36-9e*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points, " << level.target << " LUFS; still: " << level.muted.join(QStringLiteral(", ")).toStdString()
                          << "; sounding the same: " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(cleaned.same.isEmpty());
    CHECK(level.muted.isEmpty());
}
