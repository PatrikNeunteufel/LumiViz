/**
 ****************************************************************************************
 * @file   test_LoopLevel.cpp
 * @brief  Loop, stage 27b: the standard probe and the measurement of the instruments and
 *         drum sounds after EBU R128 (docs/audio/Loop_Konzept.md §4n, LL2 a, LL4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without the audio engine; the instruments from the repo (start the
 * test exe from the project root).
 *
 * - The standard probe: structure, fundamental per kind, length.
 * - The measurement follows the volume of the instrument (half the volume = 6.02 dB
 *   softer), also on a string instrument.
 * - Measurement (reports only numbers, checks nothing except that it was measured): every
 *   bundled instrument with the standard probe (short-term maximum), the drums
 *   with one strike (momentary maximum), plus per bundled kit every role with
 *   Volume and its distance to the kick. `LUMIVIZ_LEVEL_FILE=<datei.tsv>` stores the values
 *   for the scripts of 27c and 27d.
 * - `LUMIVIZ_LEVEL_ONLY=<name,…>` limits 27c, LP3 a and the measurement to these instruments (while building one; the
 *   full run stays the guard).
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "AudioCore/Loudness.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/Level.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QEventLoop>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QTreeWidget>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct LevelApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

double median(std::vector<double> values)
{
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const std::size_t center = values.size() / 2;
    return values.size() % 2 == 1 ? values[center] : (values[center - 1] + values[center]) / 2.0;
}

/// A sound of the kit as a strike: the instrument on its note and length,
/// otherwise the WAV file; with the Volume of the role. `kLufsSilence` if it is missing.
double strikeOfKit(const KitSound& k)
{
    Sound sound;
    if (!k.instrument.isEmpty())
    {
        Instrument instrument;
        if (!fetchInstrument(k.instrument, instrument)) return lumi::audio::kLufsSilence;
        looptest::rememberSamplesWithoutEngine(instrument);
        sound = renderTone(instrument, k.height, k.durationMs, kRate);
    }
    else
    {
        const QString wav = looptest::bundledWav(k.sound);
        if (wav.isEmpty()) return lumi::audio::kLufsSilence;
        sound = looptest::readWav(wav);
    }
    const lumi::audio::Loudness l = measureStrike(sound, kRate);
    if (l.momentaryMaxLufs <= lumi::audio::kLufsSilence || k.loudness <= 0.0) return lumi::audio::kLufsSilence;
    return l.momentaryMaxLufs + 20.0 * std::log10(k.loudness);
}

}  // namespace

TEST_SUITE("LoopLevel")
{
    TEST_CASE("Loop level: the standard probe — scale and chord; root per kind; four bars")
    {
        const Loop probe = standardProbe(QStringLiteral("piano"), QStringLiteral("keys"));
        REQUIRE(probe.pattern.size() == 1);
        const Pattern& m = probe.pattern.front();
        CHECK(m.instrument == QStringLiteral("piano"));
        CHECK(m.bars == 4);
        CHECK(m.notes.size() == 19);
        CHECK(std::min_element(m.notes.begin(), m.notes.end(), [](const Note& a, const Note& b) {
                  return a.height < b.height;
              })->height == 60);
        CHECK(probe.loudness == 1.0);
        CHECK(probe.passMs() == doctest::Approx(8000.0));
        // the chord: four notes at the same step, one bar long
        int inChord = 0;
        for (const Note& n : m.notes)
            if (n.length == 16) ++inChord;
        CHECK(inChord == 4);

        const Loop bass = standardProbe(QStringLiteral("bass"), QStringLiteral("bass"));
        CHECK(std::min_element(bass.pattern.front().notes.begin(), bass.pattern.front().notes.end(),
                               [](const Note& a, const Note& b) { return a.height < b.height; })
                  ->height == 36);
    }

    TEST_CASE("Loop level: the measurement follows the volume of the instrument — also with strings")
    {
        const LevelApp app;
        for (const char* name : {"organ", "clean_guitar"})
        {
            CAPTURE(name);
            Instrument instrument;
            REQUIRE(fetchInstrument(QString::fromLatin1(name), instrument));
            instrument.loudness = 1.0;
            const lumi::audio::Loudness full = measureInstrument(instrument, kRate);
            instrument.loudness = 0.5;
            const lumi::audio::Loudness half = measureInstrument(instrument, kRate);
            REQUIRE(full.shortTermMaxLufs > -70.0);
            MESSAGE(name << ": " << full.shortTermMaxLufs << " LUFS at Volume 1, " << half.shortTermMaxLufs << " at 0.5");
            CHECK(std::abs(full.shortTermMaxLufs - half.shortTermMaxLufs - 20.0 * std::log10(2.0)) <= 0.05);
        }
        // a probe is eight seconds, stereo
        Instrument organ;
        REQUIRE(fetchInstrument(QStringLiteral("organ"), organ));
        CHECK(computeStandardProbe(organ, kRate).size() == static_cast<std::size_t>(8 * kRate * 2));
    }

    // Stage 27c (LL2 a): the bundled instruments are at the reference. Whoever changes the sound
    // of one measures anew and runs asset/loop/instrument_levels.py --measurement.
    /// `LUMIVIZ_LEVEL_ONLY`: empty = all instruments.
    QStringList onlyThese() { return qEnvironmentVariable("LUMIVIZ_LEVEL_ONLY").split(QLatin1Char(','), Qt::SkipEmptyParts); }
    bool leftOut(const Instrument& instrument)
    {
        const QStringList only = onlyThese();
        return !only.isEmpty() && !only.contains(instrument.name);
    }

    TEST_CASE("Loop level 27c: every bundled instrument except the drums lies on the reference (±1 LU)")
    {
        const LevelApp app;
        // the same reference in the program and in the script
        QFile script(looptest::repoRoot().filePath(QStringLiteral("asset/loop/instrument_levels.py")));
        REQUIRE(script.open(QIODevice::ReadOnly | QIODevice::Text));  // Text: git may check the file out with CRLF
        const QRegularExpressionMatch matches =
            QRegularExpression(QStringLiteral("\\nREFERENCE_LUFS = (-?[0-9.]+)\\n")).match(QString::fromUtf8(script.readAll()));
        REQUIRE(matches.hasMatch());
        CHECK(matches.captured(1).toDouble() == kInstrumentReferenceLufs);

        int checked = 0;
        int aboveOne = 0;
        for (const Instrument& instrument : instruments())
        {
            if (instrument.kind == QLatin1String("drums") || leftOut(instrument)) continue;
            CAPTURE(instrument.name.toStdString());
            looptest::rememberSamplesWithoutEngine(instrument);
            const double value = measureInstrument(instrument, kRate).shortTermMaxLufs;
            CHECK(std::abs(value - kInstrumentReferenceLufs) <= 1.0);
            ++checked;
            if (instrument.loudness > 1.0) ++aboveOne;
        }
        MESSAGE(checked << " instruments on the reference, of these " << aboveOne << " with Volume above 1");
        if (onlyThese().isEmpty()) CHECK(checked > 80);
    }

    // S182 (LP3 a): the standard probe measures in one register — a slope over the keyboard is not seen by 27c
    // (docs/modellierung/anbindung-ic/2026-11-09_S182_pegel_ueber_den_umfang.md). Per instrument with a core one tone
    // every 3 semitones over the key range (strength 0.7, 500 ms), measured as a strike (momentary maximum): the span
    // at most 15 LU. The known exceptions are listed with their present span below; each must still be necessary —
    // if an instrument keeps the limit by itself, the case is red until the exception is removed.
    TEST_CASE("Loop level LP3 a: the loudness over the key range — span at most 15 LU per instrument with a core")
    {
        const LevelApp app;
        constexpr double kLimitLu = 15.0;
        // Dip at the very top, cause not yet checked: glockenspiel (key 103), xylophone (key 107). Wurlitzer, kalimba
        // and clavinet were exceptions until S182 (build values fixed over the key range) — since S183 (LP2 b: WU1 a,
        // WU2 a, KA1 a, CL1 a) derived per key; Wurlitzer and kalimba now run under the limit, the clavinet stays an
        // exception (CL2 a): the treble rises ∝ f from a fixed tangent travel and the velocity at the pickup, string
        // lengths and distances of the pickups per key are without a source (derivation
        // docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md §6)
        const std::map<QString, QString> exceptions = {
            {QStringLiteral("clavinet_modal"),
             QStringLiteral("Diskant ∝ f aus festem Tangentenweg und Geschwindigkeit am Tonabnehmer; Saitenlaengen und Tonabnehmer-Abstaende je Taste "
                            "ohne Quelle (CL2 a, S183)")},
            {QStringLiteral("glockenspiel"), QStringLiteral("Einbruch an Taste 103, offen")},
            {QStringLiteral("grand_piano_glass"), QStringLiteral("Einbruch nur an Taste 108: der dicke Glasboden hat dort wenige Moden (S302)")},
            {QStringLiteral("xylophone"), QStringLiteral("Einbruch an Taste 107, offen")},
            // until S292 the alphorn (27.0 LU, LA1-1 a); since algorithm version 4 (S293, 34m-10g-3) 15.9 LU, below the
            // limit 22
        };
        // LA1-1 a (S274): known deviations with value — red if the span changes by more than 0.5 LU
        const std::map<QString, double> spanWithValue = {{QStringLiteral("grand_piano_glass"), 16.4}};  // S307 (31i-8, strung soundboard; S302: 19.1)
        // LA1-1 a (S274): slowly speaking instruments with longer tones (the alphorn: the 2nd natural tone in 0.6-0.8 s)
        const std::map<QString, int> durationPer = {{QStringLiteral("alphorn"), 2000}};
        // own limit from a key on (LP4 a, S244, after KQ34 a): the harp from D2 at most 22 LU — measured on the
        // TU harp in low-reflection surroundings from D2 22.0 LU over 32 microphones, at a single one 23.6 LU in the
        // median; below that it falls off like the instrument. The span over the full key range is in the message.
        struct Limit
        {
            int begin;
            double lu;
        };
        // LR21 a (S252, family 7): the brass instruments at most 22 LU over the whole key range — measured slope of the
        // level, Fletcher & Tarnopolsky 1999 Fig. 1
        const std::map<QString, Limit> ownLimit = {{QStringLiteral("concert_harp"), Limit{38, 22.0}},
                                                       {QStringLiteral("trombone"), Limit{0, 22.0}},
                                                       {QStringLiteral("alphorn"), Limit{0, 22.0}},
                                                       {QStringLiteral("trumpet"), Limit{0, 22.0}},
                                                       // FL10 a (S327, family 9): measured on recordings 22 to 34 LU
                                                       {QStringLiteral("flute"), Limit{0, 30.0}},
                                                       {QStringLiteral("alto_flute"), Limit{0, 30.0}}};
        const bool perKey = qEnvironmentVariableIntValue("LUMIVIZ_LP3_PER_KEY") == 1;  // the loudness of every measured key
        // Measurement aid (LA1 a, S274): the duration per tone in ms (default 500), about 2000 for slowly speaking
        // instruments
        const int durationMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DURATION_MS") ? qEnvironmentVariableIntValue("LUMIVIZ_LP3_DURATION_MS") : 500;
        int checked = 0;
        std::set<QString> seen;
        for (const Instrument& instrument : instruments())
        {
            if (!isCoreLayer(instrument.layers[0]) || leftOut(instrument)) continue;
            // 36-10d: with LUMIVIZ_LOCAL_INSTRUMENTS=1 also those that are only on this computer
            const QString folder = isLocalInstrument(instrument.name) ? QStringLiteral("asset/loop/local/instruments/") : QStringLiteral("asset/loop/instruments/");
            QFile file(looptest::repoRoot().filePath(folder + instrument.name + QStringLiteral(".lvinst")));
            REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), instrument.name.toStdString());
            const QJsonObject values = QJsonDocument::fromJson(file.readAll())
                                          .object()
                                          .value(QStringLiteral("layers"))
                                          .toArray()
                                          .at(0)
                                          .toObject()
                                          .value(QStringLiteral("coreParams"))
                                          .toObject();
            const auto whole = [&](const char* name) {
                const QJsonValue v = values.value(QLatin1String(name));
                return static_cast<int>(std::lround(v.isObject() ? v.toObject().value(QStringLiteral("value")).toDouble() : v.toDouble()));
            };
            const int from = whole("noteMin");
            const int to = whole("noteMax");
            if (to - from < 3) continue;  // a drum with one pitch
            CAPTURE(instrument.name.toStdString());
            Note note;
            note.loudness = 0.7;
            double lowest = 1e9, highest = -1e9;
            int lowAt = from, highAt = from;
            const auto own = ownLimit.find(instrument.name);
            const int begin = own != ownLimit.end() ? std::max(from, own->second.begin) : from;
            // NT1 a (34m-9): keys that the core does not play (the gap of the trombone) are not measured by the guard
            const std::vector<lumi::core_models::PlayableKey> playable = corePlayableKeys(instrument);
            const double limit = own != ownLimit.end() ? own->second.lu : kLimitLu;
            double lowestFull = 1e9, highestFull = -1e9;
            const int start = begin - 3 * ((begin - from) / 3);  // the grid hits the first checked key
            for (int h = start; h <= to; h += 3)
            {
                if (!keyIsSounding(playable, h)) continue;
                ToneSpec t;
                t.instrument = instrument.name;
                t.height = h;
                const auto ownDuration = durationPer.find(instrument.name);
                t.durationMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DURATION_MS") || ownDuration == durationPer.end() ? durationMs : ownDuration->second;
                note.height = h;
                t.velocityLevel = velocityLevelOfNote(note, true);
                const double l = measureStrike(renderTone(instrument, t, kRate), kRate).momentaryMaxLufs;
                if (perKey) MESSAGE(instrument.name.toStdString() << " key " << h << ": " << l << " LUFS (velocity level " << t.velocityLevel << ", " << t.durationMs << " ms)");
                lowestFull = std::min(lowestFull, l);
                highestFull = std::max(highestFull, l);
                if (h < begin) continue;
                if (l < lowest) lowest = l, lowAt = h;
                if (l > highest) highest = l, highAt = h;
            }
            const double span = highest - lowest;
            MESSAGE(instrument.name.toStdString() << ": span " << span << " LU (" << lowest << " at " << lowAt << ", " << highest
                                                  << " at " << highAt << ")"
                                                  << (own != ownLimit.end()
                                                          ? " from key " + std::to_string(begin) + ", limit " + std::to_string(limit) +
                                                                " LU (LP4 a); over the full key range " + std::to_string(highestFull - lowestFull) + " LU"
                                                          : std::string()));
            if (const auto a = exceptions.find(instrument.name); a != exceptions.end())
            {
                CHECK_MESSAGE(span > limit, "Exception no longer needed: " << a->second.toStdString());
                if (const auto w = spanWithValue.find(instrument.name); w != spanWithValue.end())
                    CHECK_MESSAGE(std::abs(span - w->second) <= 0.5, "known deviation has changed its value (" << w->second << " LU)");
                seen.insert(instrument.name);
            }
            else
                CHECK(span <= limit);
            ++checked;
        }
        if (onlyThese().isEmpty()) CHECK(seen.size() == exceptions.size());
        MESSAGE(checked << " instruments with a core measured over the key range");
        if (onlyThese().isEmpty()) CHECK(checked >= 14);
    }

    TEST_CASE("Loop level: measurement of all bundled instruments and kits (reports numbers only)")
    {
        const LevelApp app;
        struct Row
        {
            QString name;
            QString kind;
            double value;  // Short-term maximum, for drums momentary maximum
            double loudness;
        };
        std::vector<Row> rows;
        for (const Instrument& instrument : instruments())
        {
            if (leftOut(instrument)) continue;
            looptest::rememberSamplesWithoutEngine(instrument);
            const bool drum = instrument.kind == QLatin1String("drums");
            const lumi::audio::Loudness l = drum ? measureDrumInstrument(instrument, kRate) : measureInstrument(instrument, kRate);
            rows.push_back({instrument.name, instrument.kind, drum ? l.momentaryMaxLufs : l.shortTermMaxLufs, instrument.loudness});
        }
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.value < b.value; });
        std::vector<double> withoutDrums;
        for (const Row& z : rows)
        {
            MESSAGE(z.name.toStdString() << " (" << z.kind.toStdString() << ", Volume " << z.loudness << "): " << z.value
                                         << (z.kind == QLatin1String("drums") ? " LUFS M max" : " LUFS S max"));
            if (z.kind != QLatin1String("drums")) withoutDrums.push_back(z.value);
        }
        REQUIRE_FALSE(withoutDrums.empty());
        std::vector<double> sorted = withoutDrums;
        std::sort(sorted.begin(), sorted.end());
        MESSAGE("without drums: " << withoutDrums.size() << " instruments, " << sorted.front() << " to " << sorted.back()
                               << " LUFS, Median " << median(withoutDrums));
        if (onlyThese().isEmpty()) CHECK(rows.size() > 100);

        // the kits: per role the strike with Volume and the distance to the kick
        struct KitRow
        {
            QString kit;
            QString role;
            QString sound;
            double value;
        };
        std::vector<KitRow> kitLines;
        std::map<QString, std::vector<double>> distancePerKind;
        for (const DrumKit& kit : bundledKits())
        {
            if (!onlyThese().isEmpty()) break;
            double kick = lumi::audio::kLufsSilence;
            for (const KitSound& k : kit.sounds)
                if (k.role.startsWith(QLatin1String("kick")))
                {
                    kick = strikeOfKit(k);
                    break;
                }
            for (const KitSound& k : kit.sounds)
            {
                const double value = strikeOfKit(k);
                kitLines.push_back({kit.name, k.role, k.instrument.isEmpty() ? k.sound : k.instrument, value});
                const QString kind = QString(k.role).remove(QRegularExpression(QStringLiteral(" \\d+$")));
                MESSAGE("Kit " << kit.name.toStdString() << ", " << k.role.toStdString() << " ("
                               << (k.instrument.isEmpty() ? k.sound : k.instrument).toStdString() << ", Volume " << k.loudness
                               << "): " << value << " LUFS M max, distance to the kick " << (value - kick));
                if (value > lumi::audio::kLufsSilence && kick > lumi::audio::kLufsSilence) distancePerKind[kind].push_back(value - kick);
            }
        }
        for (const auto& [kind, distances] : distancePerKind)
            MESSAGE("Distance to the kick, " << kind.toStdString() << ": Median " << median(distances) << " LU above "
                                         << distances.size() << " Kits");
        if (onlyThese().isEmpty()) CHECK_FALSE(kitLines.empty());

        if (const QString file = qEnvironmentVariable("LUMIVIZ_LEVEL_FILE"); !file.isEmpty())
        {
            QFile f(file);
            REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QTextStream out(&f);
            out << "# Loop Pegel (test_LoopPegel.cpp, Stufe 27b): Art <Tab> Name <Tab> Wert LUFS <Tab> Volume bzw. Rolle\n";
            for (const Row& z : rows)
                out << "instrument\t" << z.name << '\t' << QString::number(z.value, 'f', 3) << '\t' << z.loudness << '\t' << z.kind << '\n';
            for (const KitRow& k : kitLines)
                out << "kit\t" << k.kit << '\t' << QString::number(k.value, 'f', 3) << '\t' << k.role << '\t' << k.sound << '\n';
            MESSAGE("stored: " << file.toStdString());
        }
    }
}
