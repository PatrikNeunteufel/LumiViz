/**
 ****************************************************************************************
 * @file   HoerlistePegel.hpp
 * @brief  Tests: die Klaenge einer Hoerliste auf einen gemeinsamen Pegel (S186, PN1 a, PN2 a, KZ1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Gemeinsam fuer die Schreiber der Hoerlisten (`test_LoopStab`, `test_LoopKlasse1`, `test_LoopTrommel`):
 * - **KZ1 a:** ein Klang unter 0,4 s wird hinten mit Stille auf 0,4 s aufgefuellt — BS.1770-4 misst ihn dann wie jeden.
 * - **PN2 a:** ein stiller Klang (alle Bloecke unter dem absoluten Gate, −70 LUFS) kommt nicht in die Liste; er wird
 *   gemeldet (Befund am Modell). `ohneStille` nimmt ihn mit seinem Messwert und den Punkten, die ihn nennen, heraus.
 * - **PN1 a:** jeder Klang wird **nachgeregelt** (verstaerken, neu messen, bis 0,05 LU) — die integrierte Lautheit leiser
 *   Klaenge haengt am absoluten Gate und damit am Massstab, ein Faktor in einem Schritt trifft nicht (IC lag so bis 8,8 LU
 *   daneben, `docs/modellierung/anbindung-ic/2026-11-10_S186_lv5_pegel_der_hoerlisten.md`). Kommt danach eine Spitze ueber
 *   die Grenze, sinkt der gemeinsame Pegel um den Ueberschuss (S179: die Bassdrum pp).
 * - **LV6-3 a:** ein Klang ohne Ton (nach den ersten 20 ms weniger als −80 dB seiner Energie — nur ein Puls) kommt nicht
 *   in die Liste; gemeldet als Befund am Modell (`bereinige`).
 * - **LV6-1 a:** Klaenge, die nach dem Angleichen gleich klingen (Rest der Differenz unter −60 dB), kommen nur einmal in
 *   die Liste: je Gruppe gleicher Staerken die mittlere, deren Frage die Staerke nicht mehr nennt; je Gruppe gleicher
 *   Instrumente der erste (`bereinige`; Befund `docs/modellierung/anbindung-ic/2026-11-10_S186_lv6_gleiche_klaenge.md`).
 *   Die Kennungen der uebrigen Punkte bleiben (Luecken), ein Paar, das einen herausgenommenen Klang nennt, faellt mit.
 *
 * Messung: `lumi::audio::messeLautheit` (Stereo, verschraenkt).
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

/// Ein gerechneter Klang der Liste: Stereo, verschraenkt.
struct Sound
{
    QString id;
    QString file;  ///< relativ zur Liste, `klaenge/<id>.wav`
    std::vector<float> data;
};

/// Was `gleicheAn` getan hat.
struct Level
{
    double target = 0.0;       ///< der gemeinsame Pegel in LUFS
    QStringList muted;      ///< herausgenommen (PN2 a)
    QStringList padded; ///< auf 0,4 s aufgefuellt (KZ1 a)
};

inline float peakOf(const std::vector<float>& data)
{
    float s = 0.0f;
    for (const float x : data) s = std::max(s, std::abs(x));
    return s;
}

/// KZ1 a, PN2 a, PN1 a — nimmt die stillen Klaenge aus `klaenge` heraus und regelt die uebrigen auf einen gemeinsamen
/// Pegel: hoechstens `zielHoechstens`, so tief, dass keine Spitze ueber `spitzeHoechstens` kommt.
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

/// PN2 a, LV6-1 a, LV6-3 a: Klaenge aus der Liste — ihr Eintrag, ihr Messwert (gleiche Achsen und Fassung) und jeder
/// Punkt, der sie nennt (einzel ueber `klang`, paar ueber `klaenge`).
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
        const bool still = std::any_of(path.begin(), path.end(), [&](const auto& w) {
            return o.value(QStringLiteral("achsen")) == w.first && o.value(QStringLiteral("fassung")) == w.second;
        });
        if (!still) m2.append(m);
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

/// Was `bereinige` herausgenommen hat (LV6-1 a, LV6-3 a).
struct Cleaned
{
    QStringList withoutTone;    ///< nur ein Puls, danach still (LV6-3 a)
    QStringList same;     ///< klingt nach dem Angleichen wie ein anderer Klang der Liste (LV6-1 a)
    QStringList representatives;  ///< bleibt fuer eine Gruppe gleicher Staerken; seine Frage nennt die Staerke nicht mehr
};

inline constexpr double kSameDb = -60.0;    ///< LV6-1 a: Rest der Differenz nach dem Angleichen
inline constexpr double kWithoutToneDb = -80.0;   ///< LV6-3 a: Energie nach `kOhneTonNachS` gegen die ganze
inline constexpr double kWithoutToneAfterS = 0.02;

/// LV6-3 a: nach den ersten 20 ms weniger als −80 dB der Energie des Klangs (Stereo, verschraenkt).
inline bool withoutTone(const std::vector<float>& data, int rate)
{
    const std::size_t ab = static_cast<std::size_t>(std::lround(kWithoutToneAfterS * rate)) * 2;
    double total = 0.0, after = 0.0;
    for (std::size_t i = 0; i < data.size(); ++i)
    {
        const double e = static_cast<double>(data[i]) * data[i];
        total += e;
        if (i >= ab) after += e;
    }
    return total > 0.0 && after < total * std::pow(10.0, kWithoutToneDb / 10.0);
}

/// Der Rest der Differenz zweier Klaenge, beide auf gleiche Energie gebracht, in dB (0 dB, wenn einer still ist).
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

/// Die Zahl einer Staerke: `a-30` → −30, `e50` → 50.
inline int strengthValue(const QString& s)
{
    qsizetype i = 0;
    while (i < s.size() && !s[i].isDigit() && s[i] != QLatin1Char('-')) ++i;
    return s.mid(i).toInt();
}

/// LV6-3 a, LV6-1 a — vor `gleicheAn`: nimmt die Klaenge ohne Ton und die gleich klingenden aus `gerechnet` und aus der
/// Liste (Eintrag, Messwert, Punkte); verglichen werden zwei Klaenge gleicher Fassung, deren Achsen sich nur in der
/// Staerke oder nur im Instrument unterscheiden. Die Frage eines Vertreters gleicher Staerken verliert den Satz zur Staerke.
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
        std::vector<std::size_t> series = g;  // in der Reihenfolge der Liste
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

/// Schreibt die Klaenge als WAV unter `ort` und gibt je Klang die Zeile fuer `klaenge.sha256`. Eine WAV unter
/// `ort/klaenge`, die nicht mehr in der Liste steht (etwa ein still gewordener Klang), wird entfernt.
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
