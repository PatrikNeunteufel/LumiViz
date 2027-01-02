/**
 ****************************************************************************************
 * @file   ListeningListWriter.hpp
 * @brief  Tests: writes a listening list in the format of HoerTest_Helper (S326, 37-9; before in `test_LoopBowListening.cpp`)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * `ListWriter` collects sounds (of the model or recorded), their measured loudness and the points (a question at one sound, or a pair),
 * matches the levels (`ListeningListLevel.hpp`) and places the folder (`ListeningListStore.hpp`). Beside it what such a list
 * needs: the loudness for a velocity level, a fade, notes computed as in the program, a recording brought to the onset and rate of the model.
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "InstrumentCore/Strike.hpp"
#include "ListeningListLevel.hpp"
#include "ListeningListStore.hpp"
#include "LoopWithoutEngine.hpp"
#include "audio/WavFile.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace hoerliste
{

inline constexpr int kRate = 48000;
inline constexpr double kBefore = 0.15;  ///< silence in front of every note, s
inline constexpr double kStepS = 0.125;  ///< a step at 120 bpm

/// The loudness of a note whose velocity level is `level`.
inline double loudnessAt(int level)
{
    double best = 1.0;
    int distance = 1000;
    for (int i = 1; i <= 1000; ++i)
        if (const int d = std::abs(lumi::core_models::velocityLevelOf(i / 1000.0) - level); d < distance)
        {
            distance = d;
            best = i / 1000.0;
        }
    REQUIRE(distance == 0);
    return best;
}

inline void fadeOut(std::vector<float>& data, double seconds)
{
    const std::size_t frames = data.size() / 2, ramp = std::min(frames, static_cast<std::size_t>(seconds * kRate));
    for (std::size_t i = 0; i < ramp; ++i)
        for (std::size_t c = 0; c < 2; ++c) data[2 * (frames - 1 - i) + c] *= static_cast<float>(i) / static_cast<float>(ramp);
}

/// `seconds` of a recording: the onset (2 % of the peak) at `kBefore`, faded out like the note of the model.
inline std::vector<float> recorded(const QDir& folder, const QString& file, double seconds, double fade)
{
    CAPTURE(file.toStdString());
    const auto wav = lumi::audio::readWav(folder.filePath(file));
    REQUIRE(wav.has_value());
    const std::vector<float> data = lumi::core_models::resample(wav->stereo, 2, wav->rate, kRate);
    const float threshold = 0.02f * peakOf(data);
    std::size_t onset = 0;
    while (onset < data.size() && std::abs(data[onset]) <= threshold) ++onset;
    onset /= 2;
    const auto before = static_cast<std::size_t>(kBefore * kRate), number = static_cast<std::size_t>(std::llround(seconds * kRate));
    std::vector<float> out(2 * number, 0.0f);
    for (std::size_t i = 0; i < number; ++i)
    {
        if (i + onset < before) continue;
        const std::size_t q = i + onset - before;
        if (2 * q + 1 >= data.size()) break;
        out[2 * i] = data[2 * q];
        out[2 * i + 1] = data[2 * q + 1];
    }
    fadeOut(out, fade);
    return out;
}

/// `seconds` of the notes as in the program, without vibrato; the first step lies `kBefore` after the start. `lanes` in steps from there.
inline std::vector<float> play(const QString& instrument, std::vector<lumi::loop::Note> notes, const lumi::loop::TimeLanes& lanes, double seconds)
{
    using namespace lumi::loop;
    Loop loop;
    loop.bpm = 120.0;
    Pattern m;
    m.name = QStringLiteral("Note");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 4;
    m.notes = std::move(notes);
    m.timeLanes = lanes;
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 1, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    REQUIRE_FALSE(procedure.voices.empty());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    for (const auto& s : sounds) REQUIRE(s != nullptr);
    const auto from = static_cast<std::size_t>(std::llround((2.0 - kBefore) * kRate));  // one bar = 2 s
    const auto number = static_cast<std::size_t>(std::llround(seconds * kRate));
    std::vector<float> all(2 * (from + number), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(from + number), all.data());
    std::vector<float> out(all.begin() + static_cast<std::ptrdiff_t>(2 * from), all.end());
    fadeOut(out, 0.05);
    return out;
}

/// What a list says about itself.
struct ListText
{
    QString title;
    QString goal;
    QJsonObject versions;  ///< per version of a sound (model, collection) its description
    QByteArray command;    ///< how the list is written
};

/// The list being written: sounds, measured values and points in the format of HoerTest_Helper.
class ListWriter
{
public:
    QString sound(const QString& id, std::vector<float> data, const QString& instrument, int key, const QString& strength, const QString& way, const QString& version)
    {
        REQUIRE_MESSAGE(!m_ids.contains(id), "duplicate: " << id.toStdString());
        m_ids << id;
        QJsonObject axes{{QStringLiteral("instrument"), instrument}, {QStringLiteral("staerke"), strength}, {QStringLiteral("spielweise"), way}};
        if (key > 0) axes[QStringLiteral("ton")] = lumi::loop::toneName(key);
        const lumi::audio::Loudness before = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        m_computed.push_back(Sound{id, file, std::move(data)});
        m_sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version}, {QStringLiteral("achsen"), axes}});
        const QJsonObject value{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                {QStringLiteral("wert"), before.silence ? -300.0 : std::round(before.lufs * 100.0) / 100.0},
                                {QStringLiteral("einheit"), QStringLiteral("LUFS")}};
        m_measured.append(QJsonObject{{QStringLiteral("achsen"), axes}, {QStringLiteral("fassung"), version}, {QStringLiteral("werte"), QJsonArray{QJsonValue(value)}}});
        return id;
    }
    void single(const QString& id, const QString& prompt)
    {
        m_points.append(QJsonObject{{QStringLiteral("id"), pointId()}, {QStringLiteral("art"), QStringLiteral("einzel")}, {QStringLiteral("klang"), id},
                                    {QStringLiteral("frage"), prompt}, {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    }
    void pair(const QString& a, const QString& b, const QString& prompt)
    {
        m_points.append(QJsonObject{{QStringLiteral("id"), pointId()}, {QStringLiteral("art"), QStringLiteral("paar")},
                                    {QStringLiteral("klaenge"), QJsonArray{a, b}}, {QStringLiteral("vorzug"), prompt}});
    }
    /// Matches the levels and writes the folder; `inRepo` places the list in the repo as well.
    void write(const QDir& dir, const ListText& text, bool inRepo)
    {
        REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
        const Cleaned cleaned = clean(m_sounds, m_measured, m_points, m_computed, kRate);
        const Level level = match(m_computed, kRate, -23.0, 0.89);
        withoutSounds(m_sounds, m_measured, m_points, level.muted);
        const QStringList sums = writeSounds(dir, m_computed, kRate);
        const QJsonObject list{
            {QStringLiteral("schema"), 1},
            {QStringLiteral("titel"), text.title},
            {QStringLiteral("ziel"), text.goal},
            {QStringLiteral("katalog"), QJsonValue::Null},
            {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
            {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
            {QStringLiteral("dauer_s"), QJsonValue::Null},
            {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("instrument"))}},
            {QStringLiteral("fassungen"), text.versions},
            {QStringLiteral("klaenge"), m_sounds},
            {QStringLiteral("messwerte"), m_measured},
            {QStringLiteral("punkte"), m_points}};
        QFile out(dir.filePath(QStringLiteral("liste.json")));
        REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
        out.close();
        QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
        REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QByteArray sumText = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: " + text.command + "\n";
        for (const QString& z : sums) sumText += z.toUtf8() + '\n';
        REQUIRE(checksumFile.write(sumText) > 0);
        checksumFile.close();
        if (inRepo) storeInRepo(dir);
        MESSAGE(dir.dirName().toStdString() << ": " << m_sounds.size() << " sounds, " << m_points.size() << " points, " << level.target << " LUFS; still: "
                                            << level.muted.join(QStringLiteral(", ")).toStdString()
                                            << "; sounding the same: " << cleaned.same.join(QStringLiteral(", ")).toStdString());
        CHECK(cleaned.withoutTone.isEmpty());
        CHECK(cleaned.same.isEmpty());
        CHECK(level.muted.isEmpty());
    }

private:
    [[nodiscard]] QString pointId() const { return QStringLiteral("p%1").arg(m_points.size() + 1, 3, 10, QLatin1Char('0')); }

    QStringList m_ids;
    QJsonArray m_sounds, m_measured, m_points;
    std::vector<Sound> m_computed;
};

}  // namespace hoerliste
