/**
 ****************************************************************************************
 * @file   test_LoopPegel.cpp
 * @brief  Loop, Stufe 27b: die Standardprobe und die Messung der Instrumente und
 *         Drum-Klaenge nach EBU R128 (docs/audio/Loop_Konzept.md §4n, LL2 a, LL4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine; die Instrumente aus dem Repo (die
 * Test-Exe aus dem Projekt-Root starten).
 *
 * - Die Standardprobe: Aufbau, Grundton je Art, Laenge.
 * - Die Messung folgt der Lautstaerke des Instruments (halbe Lautstaerke = 6,02 dB
 *   leiser), auch an einem Saiteninstrument.
 * - Messung (meldet nur Zahlen, prueft nichts ausser, dass gemessen wurde): jedes
 *   mitgelieferte Instrument mit der Standardprobe (Short-term-Maximum), die Drums
 *   mit einem Schlag (Momentary-Maximum), dazu je mitgeliefertem Kit jede Rolle mit
 *   Volume und ihr Abstand zur Kick. `LUMIVIZ_PEGEL_DATEI=<datei.tsv>` legt die Werte
 *   fuer die Skripte von 27c und 27d ab.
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

/// Ein Klang des Kits als Schlag: das Instrument auf seiner Note und Laenge,
/// sonst die WAV-Datei; mit dem Volume der Rolle. `kLufsStille`, wenn er fehlt.
double strikeOfKit(const KitSound& k)
{
    Sound sound;
    if (!k.instrument.isEmpty())
    {
        Instrument instrument;
        if (!holeInstrument(k.instrument, instrument)) return lumi::audio::kLufsSilence;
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
        // der Akkord: vier Noten am selben Schritt, einen Takt lang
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
            REQUIRE(holeInstrument(QString::fromLatin1(name), instrument));
            instrument.loudness = 1.0;
            const lumi::audio::Loudness full = measureInstrument(instrument, kRate);
            instrument.loudness = 0.5;
            const lumi::audio::Loudness half = measureInstrument(instrument, kRate);
            REQUIRE(full.shortTermMaxLufs > -70.0);
            MESSAGE(name << ": " << full.shortTermMaxLufs << " LUFS at Volume 1, " << half.shortTermMaxLufs << " at 0.5");
            CHECK(std::abs(full.shortTermMaxLufs - half.shortTermMaxLufs - 20.0 * std::log10(2.0)) <= 0.05);
        }
        // eine Probe ist acht Sekunden, Stereo
        Instrument organ;
        REQUIRE(holeInstrument(QStringLiteral("organ"), organ));
        CHECK(computeStandardProbe(organ, kRate).size() == static_cast<std::size_t>(8 * kRate * 2));
    }

    // Stufe 27c (LL2 a): die mitgelieferten Instrumente stehen auf dem Bezug. Wer eines im Klang
    // aendert, misst neu und laesst asset/loop/instrument_pegel.py --messung laufen.
    TEST_CASE("Loop level 27c: every bundled instrument except the drums lies on the reference (±1 LU)")
    {
        const LevelApp app;
        // derselbe Bezug im Programm und im Skript
        QFile script(looptest::repoRoot().filePath(QStringLiteral("asset/loop/instrument_pegel.py")));
        REQUIRE(script.open(QIODevice::ReadOnly));
        const QRegularExpressionMatch matches =
            QRegularExpression(QStringLiteral("\\nBEZUG_LUFS = (-?[0-9.]+)\\n")).match(QString::fromUtf8(script.readAll()));
        REQUIRE(matches.hasMatch());
        CHECK(matches.captured(1).toDouble() == kInstrumentReferenceLufs);

        int checked = 0;
        int aboveOne = 0;
        for (const Instrument& instrument : instruments())
        {
            if (instrument.art == QLatin1String("drums")) continue;
            CAPTURE(instrument.name.toStdString());
            looptest::rememberSamplesWithoutEngine(instrument);
            const double value = measureInstrument(instrument, kRate).shortTermMaxLufs;
            CHECK(std::abs(value - kInstrumentReferenceLufs) <= 1.0);
            ++checked;
            if (instrument.loudness > 1.0) ++aboveOne;
        }
        MESSAGE(checked << " instruments on the reference, of these " << aboveOne << " with Volume above 1");
        CHECK(checked > 80);
    }

    // S182 (LP3 a): die Standardprobe misst in einer Lage — ein Gefaelle ueber die Tastatur sieht 27c nicht
    // (docs/modellierung/anbindung-ic/2026-11-09_S182_pegel_ueber_den_umfang.md). Je Instrument mit Kern alle 3
    // Halbtoene ueber den Umfang ein Ton (Staerke 0,7, 500 ms), gemessen als Schlag (Momentary-Maximum): die Spanne
    // hoechstens 15 LU. Die bekannten Ausnahmen stehen mit ihrer heutigen Spanne unten; jede muss noch noetig sein —
    // haelt ein Instrument die Grenze von selbst ein, ist der Fall rot, bis die Ausnahme entfernt ist.
    TEST_CASE("Loop level LP3 a: the loudness over the key range — span at most 15 LU per instrument with a core")
    {
        const LevelApp app;
        constexpr double kLimitLu = 15.0;
        // Einbruch ganz oben, Ursache noch nicht geprueft: Glockenspiel (Taste 103), Xylophon (Taste 107). Wurlitzer, Kalimba
        // und Clavinet waren bis S182 Ausnahmen (Bauwerte fest ueber den Umfang) — seit S183 (LP2 b: WU1 a, WU2 a, KA1 a, CL1 a)
        // je Taste hergeleitet; Wurlitzer und Kalimba laufen unter der Grenze mit, das Clavinet bleibt Ausnahme (CL2 a): der
        // Diskant steigt ∝ f aus festem Tangentenweg und Geschwindigkeit am Tonabnehmer, Saitenlaengen und Abstaende der
        // Tonabnehmer je Taste sind ohne Quelle (Herleitung docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md §6)
        const std::map<QString, QString> exceptions = {
            {QStringLiteral("clavinet_modal"),
             QStringLiteral("Diskant ∝ f aus festem Tangentenweg und Geschwindigkeit am Tonabnehmer; Saitenlaengen und Tonabnehmer-Abstaende je Taste "
                            "ohne Quelle (CL2 a, S183)")},
            {QStringLiteral("glockenspiel"), QStringLiteral("Einbruch an Taste 103, offen")},
            {QStringLiteral("grand_piano_glass"), QStringLiteral("Einbruch nur an Taste 108: der dicke Glasboden hat dort wenige Moden (S302)")},
            {QStringLiteral("xylophone"), QStringLiteral("Einbruch an Taste 107, offen")},
            // bis S292 das Alphorn (27,0 LU, LA1-1 a); seit Rechenfassung 4 (S293, 34m-10g-3) 15,9 LU, unter der Grenze 22
        };
        // LA1-1 a (S274): bekannte Abweichungen mit Wert — rot, wenn die Spanne sich um mehr als 0,5 LU aendert
        const std::map<QString, double> spanWithValue = {{QStringLiteral("grand_piano_glass"), 16.4}};  // S307 (31i-8, bespannter Boden; S302: 19,1)
        // LA1-1 a (S274): langsam ansprechende Instrumente mit laengeren Toenen (das Alphorn: der 2. Naturton in 0,6-0,8 s)
        const std::map<QString, int> durationPer = {{QStringLiteral("alphorn"), 2000}};
        // eigene Grenze ab einer Taste (LP4 a, S244, nach KQ34 a): die Harfe ab D2 hoechstens 22 LU — gemessen an der
        // reflexionsarmen TU-Harfe ab D2 22,0 LU ueber 32 Mikrofone, an einem 23,6 LU im Median; darunter faellt sie ab wie das
        // Instrument. Die Spanne ueber den vollen Umfang steht in der Meldung.
        struct Limit
        {
            int ab;
            double lu;
        };
        // LR21 a (S252, Klasse 7): die Blechblaeser hoechstens 22 LU ueber den ganzen Umfang — gemessenes Gefaelle des Pegels,
        // Fletcher & Tarnopolsky 1999 Abb. 1
        const std::map<QString, Limit> ownLimit = {{QStringLiteral("concert_harp"), Limit{38, 22.0}},
                                                       {QStringLiteral("trombone"), Limit{0, 22.0}},
                                                       {QStringLiteral("alphorn"), Limit{0, 22.0}},
                                                       {QStringLiteral("trumpet"), Limit{0, 22.0}}};
        const bool perKey = qEnvironmentVariableIntValue("LUMIVIZ_LP3_JE_TASTE") == 1;  // die Lautheit jeder gemessenen Taste
        // Messhilfe (LA1 a, S274): die Dauer je Ton in ms (Vorgabe 500), etwa 2000 fuer langsam ansprechende Instrumente
        const int durationMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DAUER_MS") ? qEnvironmentVariableIntValue("LUMIVIZ_LP3_DAUER_MS") : 500;
        int checked = 0;
        std::set<QString> seen;
        for (const Instrument& instrument : instruments())
        {
            if (!isCoreLayer(instrument.layers[0])) continue;
            QFile file(looptest::repoRoot().filePath(QStringLiteral("asset/loop/instruments/") + instrument.name + QStringLiteral(".lvinst")));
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
            if (to - from < 3) continue;  // eine Trommel mit einer Tonhoehe
            CAPTURE(instrument.name.toStdString());
            Note note;
            note.loudness = 0.7;
            double lowest = 1e9, highest = -1e9;
            int lowAt = from, highAt = from;
            const auto own = ownLimit.find(instrument.name);
            const int ab = own != ownLimit.end() ? std::max(from, own->second.ab) : from;
            // NT1 a (34m-9): Tasten, die der Kern nicht spielt (die Luecke der Posaune), misst der Waechter nicht
            const std::vector<lumi::core_models::PlayableKey> playable = corePlayableKeys(instrument);
            const double limit = own != ownLimit.end() ? own->second.lu : kLimitLu;
            double lowestFull = 1e9, highestFull = -1e9;
            const int start = ab - 3 * ((ab - from) / 3);  // das Raster trifft die erste gepruefte Taste
            for (int h = start; h <= to; h += 3)
            {
                if (!keyIsSounding(playable, h)) continue;
                ToneSpec t;
                t.instrument = instrument.name;
                t.height = h;
                const auto ownDuration = durationPer.find(instrument.name);
                t.durationMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DAUER_MS") || ownDuration == durationPer.end() ? durationMs : ownDuration->second;
                note.height = h;
                t.velocityLevel = velocityLevelOfNote(note, true);
                const double l = measureStrike(renderTone(instrument, t, kRate), kRate).momentaryMaxLufs;
                if (perKey) MESSAGE(instrument.name.toStdString() << " key " << h << ": " << l << " LUFS (velocity level " << t.velocityLevel << ", " << t.durationMs << " ms)");
                lowestFull = std::min(lowestFull, l);
                highestFull = std::max(highestFull, l);
                if (h < ab) continue;
                if (l < lowest) lowest = l, lowAt = h;
                if (l > highest) highest = l, highAt = h;
            }
            const double span = highest - lowest;
            MESSAGE(instrument.name.toStdString() << ": span " << span << " LU (" << lowest << " at " << lowAt << ", " << highest
                                                  << " at " << highAt << ")"
                                                  << (own != ownLimit.end()
                                                          ? " from key " + std::to_string(ab) + ", limit " + std::to_string(limit) +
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
        CHECK(seen.size() == exceptions.size());
        MESSAGE(checked << " instruments with a core measured over the key range");
        CHECK(checked >= 14);
    }

    TEST_CASE("Loop level: measurement of all bundled instruments and kits (reports numbers only)")
    {
        const LevelApp app;
        struct Row
        {
            QString name;
            QString art;
            double value;  // Short-term-Maximum, bei Drums Momentary-Maximum
            double loudness;
        };
        std::vector<Row> rows;
        for (const Instrument& instrument : instruments())
        {
            looptest::rememberSamplesWithoutEngine(instrument);
            const bool drum = instrument.art == QLatin1String("drums");
            const lumi::audio::Loudness l = drum ? measureDrumInstrument(instrument, kRate) : measureInstrument(instrument, kRate);
            rows.push_back({instrument.name, instrument.art, drum ? l.momentaryMaxLufs : l.shortTermMaxLufs, instrument.loudness});
        }
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.value < b.value; });
        std::vector<double> withoutDrums;
        for (const Row& z : rows)
        {
            MESSAGE(z.name.toStdString() << " (" << z.art.toStdString() << ", Volume " << z.loudness << "): " << z.value
                                         << (z.art == QLatin1String("drums") ? " LUFS M max" : " LUFS S max"));
            if (z.art != QLatin1String("drums")) withoutDrums.push_back(z.value);
        }
        REQUIRE_FALSE(withoutDrums.empty());
        std::vector<double> sorted = withoutDrums;
        std::sort(sorted.begin(), sorted.end());
        MESSAGE("without drums: " << withoutDrums.size() << " instruments, " << sorted.front() << " to " << sorted.back()
                               << " LUFS, Median " << median(withoutDrums));
        CHECK(rows.size() > 100);

        // die Kits: je Rolle der Schlag mit Volume und der Abstand zur Kick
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
                const QString art = QString(k.role).remove(QRegularExpression(QStringLiteral(" \\d+$")));
                MESSAGE("Kit " << kit.name.toStdString() << ", " << k.role.toStdString() << " ("
                               << (k.instrument.isEmpty() ? k.sound : k.instrument).toStdString() << ", Volume " << k.loudness
                               << "): " << value << " LUFS M max, distance to the kick " << (value - kick));
                if (value > lumi::audio::kLufsSilence && kick > lumi::audio::kLufsSilence) distancePerKind[art].push_back(value - kick);
            }
        }
        for (const auto& [art, distances] : distancePerKind)
            MESSAGE("Distance to the kick, " << art.toStdString() << ": Median " << median(distances) << " LU above "
                                         << distances.size() << " Kits");
        CHECK_FALSE(kitLines.empty());

        if (const QString file = qEnvironmentVariable("LUMIVIZ_PEGEL_DATEI"); !file.isEmpty())
        {
            QFile f(file);
            REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QTextStream out(&f);
            out << "# Loop Pegel (test_LoopPegel.cpp, Stufe 27b): Art <Tab> Name <Tab> Wert LUFS <Tab> Volume bzw. Rolle\n";
            for (const Row& z : rows)
                out << "instrument\t" << z.name << '\t' << QString::number(z.value, 'f', 3) << '\t' << z.loudness << '\t' << z.art << '\n';
            for (const KitRow& k : kitLines)
                out << "kit\t" << k.kit << '\t' << QString::number(k.value, 'f', 3) << '\t' << k.role << '\t' << k.sound << '\n';
            MESSAGE("stored: " << file.toStdString());
        }
    }
}
