/**
 ****************************************************************************************
 * @file   ListeningListLevel.hpp
 * @brief  Tests: bring the sounds of a listening list to a common level (S186, PN1 a, PN2 a, KZ1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Shared by the writers of the listening lists (`test_LoopToneBar`, `test_LoopFamily1`, `test_LoopDrum`):
 * - **KZ1 a:** a sound shorter than 0.4 s is padded with silence at the end to 0.4 s — BS.1770-4 then measures it like
 *   any other.
 * - **PN2 a:** a silent sound (all blocks below the absolute gate, −70 LUFS) does not enter the list; it is
 *   reported (a finding about the model). `withoutSilence` takes it out along with its measured value and the items
 *   that name it.
 * - **PN1 a:** every sound is **readjusted** (apply gain, measure again, until within 0.05 LU) — the integrated
 *   loudness of soft sounds depends on the absolute gate and thus on the scale, so a factor in one step misses (IC was
 *   off by up to 8.8 LU that way, `docs/modellierung/anbindung-ic/2026-11-10_S186_lv5_pegel_der_hoerlisten.md`). If a
 *   peak then exceeds the limit, the common level drops by the excess (S179: the bass drum pp).
 * - **LV6-3 a:** a sound without a tone (less than −80 dB of its energy after the first 20 ms — only a pulse) does not
 *   enter the list; reported as a finding about the model (`clean`).
 * - **LV6-1 a:** sounds that sound the same after matching (residual of the difference below −60 dB) enter the list only
 *   once: per group of equal strengths the middle one, whose question no longer names the strength; per group of equal
 *   instruments the first one (`clean`; finding `docs/modellierung/anbindung-ic/2026-11-10_S186_lv6_gleiche_klaenge.md`).
 *   The ids of the remaining items stay (leaving gaps); a pair that names a removed sound is dropped with it.
 *
 * Measurement: `lumi::audio::measureLoudness` (stereo, interleaved).
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "loop/Recording.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace hoerliste
{

/// A computed sound of the list: stereo, interleaved.
struct Sound
{
    QString id;
    QString file;  ///< relative to the list, `klaenge/<id>.wav`
    std::vector<float> data;
};

/// What `match` has done.
struct Level
{
    double target = 0.0;       ///< the common level in LUFS
    QStringList muted;      ///< taken out (PN2 a)
    QStringList padded; ///< padded to 0.4 s (KZ1 a)
};

inline float peakOf(const std::vector<float>& data)
{
    float s = 0.0f;
    for (const float x : data) s = std::max(s, std::abs(x));
    return s;
}

/// KZ1 a, PN2 a, PN1 a — takes the silent sounds out of `sounds` and adjusts the others to a common
/// level: at most `maxTarget`, and low enough that no peak exceeds `maxPeak`.
inline Level match(std::vector<Sound>& sounds, int rate, double maxTarget, double maxPeak)
{
    Level p;
    const std::size_t brief = static_cast<std::size_t>(std::lround(0.4 * rate)) * 2;  // Stereo
    std::vector<Sound> loudness;
    std::vector<double> previous;
    for (Sound& k : sounds)
    {
        if (k.data.size() < brief)
        {
            k.data.resize(brief, 0.0f);
            p.padded << k.id;
        }
        const lumi::audio::Loudness l = lumi::audio::measureLoudness(k.data, rate);
        if (l.silence)
        {
            p.muted << k.id;
            continue;
        }
        previous.push_back(l.lufs);
        loudness.push_back(std::move(k));
    }
    double target = maxTarget;
    for (std::size_t i = 0; i < loudness.size(); ++i)
    {
        const float s = peakOf(loudness[i].data);
        if (s > 0.0f) target = std::min(target, previous[i] + 20.0 * std::log10(maxPeak / s));
    }
    target = std::floor(target * 10.0) / 10.0;
    const std::vector<Sound> raw = loudness;
    for (int attempt = 0; attempt < 6; ++attempt)
    {
        loudness = raw;
        float highest = 0.0f;
        for (std::size_t i = 0; i < loudness.size(); ++i)
        {
            double actual = previous[i];
            for (int round = 0; round < 8 && std::abs(actual - target) > 0.05; ++round)
            {
                const double factor = std::pow(10.0, (target - actual) / 20.0);
                for (float& x : loudness[i].data) x = static_cast<float>(x * factor);
                actual = lumi::audio::measureLoudness(loudness[i].data, rate).lufs;
            }
            CHECK_MESSAGE(std::abs(actual - target) <= 0.05, loudness[i].file.toStdString() << ": " << actual << " instead of " << target << " LUFS");
            highest = std::max(highest, peakOf(loudness[i].data));
        }
        if (highest <= maxPeak) break;
        target = std::floor((target - 20.0 * std::log10(highest / maxPeak)) * 10.0) / 10.0;
    }
    for (const Sound& k : loudness)
        CHECK_MESSAGE(peakOf(k.data) <= maxPeak, k.file.toStdString() << ": peak " << peakOf(k.data));
    sounds = std::move(loudness);
    p.target = target;
    return p;
}

/// PN2 a, LV6-1 a, LV6-3 a: removes sounds from the list — their entry, their measured value (same axes and version)
/// and every item that names them (single via `sound`, pair via `sounds`).
inline void withoutSounds(QJsonArray& sounds, QJsonArray& measuredValues, QJsonArray& points, const QStringList& muted)
{
    if (muted.isEmpty()) return;
    QJsonArray k2, m2, p2;
    std::vector<std::pair<QJsonValue, QJsonValue>> path;
    for (const QJsonValue& k : sounds)
    {
        const QJsonObject o = k.toObject();
        if (muted.contains(o.value(QStringLiteral("id")).toString()))
            path.emplace_back(o.value(QStringLiteral("achsen")), o.value(QStringLiteral("fassung")));
        else
            k2.append(k);
    }
    for (const QJsonValue& m : measuredValues)
    {
        const QJsonObject o = m.toObject();
        const bool silent = std::any_of(path.begin(), path.end(), [&](const auto& w) {
            return o.value(QStringLiteral("achsen")) == w.first && o.value(QStringLiteral("fassung")) == w.second;
        });
        if (!silent) m2.append(m);
    }
    for (const QJsonValue& pt : points)
    {
        const QJsonObject o = pt.toObject();
        bool names = muted.contains(o.value(QStringLiteral("klang")).toString());
        for (const QJsonValue& id : o.value(QStringLiteral("klaenge")).toArray()) names = names || muted.contains(id.toString());
        if (!names) p2.append(pt);
    }
    sounds = k2;
    measuredValues = m2;
    points = p2;
}

/// What `clean` has taken out (LV6-1 a, LV6-3 a).
struct Cleaned
{
    QStringList withoutTone;    ///< only a pulse, then silent (LV6-3 a)
    QStringList same;     ///< sounds like another sound of the list after matching (LV6-1 a)
    QStringList representatives;  ///< stays on behalf of a group of equal strengths; its question no longer names the
                                  ///< strength
};

inline constexpr double kSameDb = -60.0;    ///< LV6-1 a: residual of the difference after matching
inline constexpr double kWithoutToneDb = -80.0;   ///< LV6-3 a: energy after `kWithoutToneAfterS` against the total
inline constexpr double kWithoutToneAfterS = 0.02;

/// LV6-3 a: less than −80 dB of the energy of the sound after the first 20 ms (stereo, interleaved).
inline bool withoutTone(const std::vector<float>& data, int rate)
{
    const std::size_t from = static_cast<std::size_t>(std::lround(kWithoutToneAfterS * rate)) * 2;
    double total = 0.0, after = 0.0;
    for (std::size_t i = 0; i < data.size(); ++i)
    {
        const double e = static_cast<double>(data[i]) * data[i];
        total += e;
        if (i >= from) after += e;
    }
    return total > 0.0 && after < total * std::pow(10.0, kWithoutToneDb / 10.0);
}

/// The residual of the difference of two sounds, both brought to equal energy, in dB (0 dB if one is silent).
inline double restDb(const std::vector<float>& a, const std::vector<float>& b)
{
    const std::size_t n = std::min(a.size(), b.size());
    double ea = 0.0, eb = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        ea += static_cast<double>(a[i]) * a[i];
        eb += static_cast<double>(b[i]) * b[i];
    }
    if (n == 0 || ea <= 0.0 || eb <= 0.0) return 0.0;
    const double fa = 1.0 / std::sqrt(ea / static_cast<double>(n)), fb = 1.0 / std::sqrt(eb / static_cast<double>(n));
    double d = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = a[i] * fa - b[i] * fb;
        d += x * x;
    }
    return 10.0 * std::log10(d / static_cast<double>(n) + 1e-300);
}

/// The number of a strength: `a-30` → −30, `e50` → 50.
inline int strengthValue(const QString& s)
{
    qsizetype i = 0;
    while (i < s.size() && !s[i].isDigit() && s[i] != QLatin1Char('-')) ++i;
    return s.mid(i).toInt();
}

/// LV6-3 a, LV6-1 a — before `match`: takes the sounds without a tone and those that sound the same out of `computed`
/// and out of the list (entry, measured value, items); two sounds of the same version are compared if their axes differ
/// only in the strength or only in the instrument. The question of a representative of equal strengths loses the
/// sentence about the strength.
inline Cleaned clean(QJsonArray& sounds, QJsonArray& measuredValues, QJsonArray& points, std::vector<Sound>& computed, int rate)
{
    Cleaned b;
    std::map<QString, const Sound*> data;
    for (const Sound& k : computed) data[k.id] = &k;
    for (const Sound& k : computed)
        if (withoutTone(k.data, rate)) b.withoutTone << k.id;

    struct Entry
    {
        QString id;
        QJsonObject axes;
        QJsonValue version;
    };
    std::vector<Entry> e;
    for (const QJsonValue& v : sounds)
    {
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        if (!b.withoutTone.contains(id) && data.count(id) != 0)
            e.push_back({id, o.value(QStringLiteral("achsen")).toObject(), o.value(QStringLiteral("fassung"))});
    }
    std::vector<std::size_t> root(e.size());
    for (std::size_t i = 0; i < e.size(); ++i) root[i] = i;
    const auto find = [&](std::size_t i) {
        while (root[i] != i) i = root[i] = root[root[i]];
        return i;
    };
    for (std::size_t i = 0; i < e.size(); ++i)
        for (std::size_t j = i + 1; j < e.size(); ++j)
        {
            if (e[i].version != e[j].version) continue;
            QStringList different;
            QStringList key = e[i].axes.keys() + e[j].axes.keys();
            key.removeDuplicates();
            for (const QString& s : key)
                if (e[i].axes.value(s) != e[j].axes.value(s)) different << s;
            if (different != QStringList{QStringLiteral("staerke")} && different != QStringList{QStringLiteral("instrument")}) continue;
            if (restDb(data.at(e[i].id)->data, data.at(e[j].id)->data) < kSameDb) root[find(j)] = find(i);
        }
    std::map<std::size_t, std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < e.size(); ++i) groups[find(i)].push_back(i);
    for (const auto& [_, g] : groups)
    {
        if (g.size() < 2) continue;
        const QJsonValue instrument = e[g.front()].axes.value(QStringLiteral("instrument"));
        const bool strengths = std::all_of(g.begin(), g.end(), [&](std::size_t i) { return e[i].axes.value(QStringLiteral("instrument")) == instrument; });
        std::vector<std::size_t> series = g;  // in the order of the list
        if (strengths)
            std::stable_sort(series.begin(), series.end(), [&](std::size_t x, std::size_t y) {
                return strengthValue(e[x].axes.value(QStringLiteral("staerke")).toString()) <
                       strengthValue(e[y].axes.value(QStringLiteral("staerke")).toString());
            });
        const std::size_t stays = strengths ? series[(series.size() - 1) / 2] : series.front();
        if (strengths) b.representatives << e[stays].id;
        for (const std::size_t i : series)
            if (i != stays) b.same << e[i].id;
    }

    const QStringList path = b.withoutTone + b.same;
    std::erase_if(computed, [&](const Sound& k) { return path.contains(k.id); });
    withoutSounds(sounds, measuredValues, points, path);
    for (QJsonValueRef pt : points)
    {
        QJsonObject o = pt.toObject();
        if (!b.representatives.contains(o.value(QStringLiteral("klang")).toString())) continue;
        QString prompt = o.value(QStringLiteral("frage")).toString();
        prompt.remove(QStringLiteral(" Farbe ueber die Staerke glaubhaft?"));
        o[QStringLiteral("frage")] = prompt;
        pt = o;
    }
    return b;
}

/// Writes the sounds as WAV under `place` and returns the line for `klaenge.sha256` per sound. A WAV under
/// `place/klaenge` that is no longer in the list (for instance a sound that became silent) is removed.
inline QStringList writeSounds(const QDir& place, const std::vector<Sound>& sounds, int rate)
{
    QStringList files;
    for (const Sound& k : sounds) files << QDir::cleanPath(k.file);
    const QDir below(place.filePath(QStringLiteral("klaenge")));
    for (const QString& old : below.entryList({QStringLiteral("*.wav")}, QDir::Files))
        if (!files.contains(QStringLiteral("klaenge/") + old)) REQUIRE(QFile::remove(below.filePath(old)));
    QStringList sums;
    for (const Sound& k : sounds)
    {
        REQUIRE(lumi::loop::writeWav(place.filePath(k.file), k.data, rate));
        QFile written(place.filePath(k.file));
        REQUIRE(written.open(QIODevice::ReadOnly));
        const QByteArray bytes = written.readAll();
        sums << QString::fromStdString(lumi::core_models::sha256(std::span<const std::uint8_t>(
                      reinterpret_cast<const std::uint8_t*>(bytes.constData()), static_cast<std::size_t>(bytes.size())))) +
                      QStringLiteral("  ") + k.file;
    }
    return sums;
}

}  // namespace hoerliste
