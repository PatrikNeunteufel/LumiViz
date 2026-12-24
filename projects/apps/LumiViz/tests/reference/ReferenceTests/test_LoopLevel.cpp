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

struct PegelApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

double median(std::vector<double> werte)
{
    if (werte.empty()) return 0.0;
    std::sort(werte.begin(), werte.end());
    const std::size_t mitte = werte.size() / 2;
    return werte.size() % 2 == 1 ? werte[mitte] : (werte[mitte - 1] + werte[mitte]) / 2.0;
}

/// Ein Klang des Kits als Schlag: das Instrument auf seiner Note und Laenge,
/// sonst die WAV-Datei; mit dem Volume der Rolle. `kLufsStille`, wenn er fehlt.
double schlagDesKits(const KitSound& k)
{
    Sound klang;
    if (!k.instrument.isEmpty())
    {
        Instrument instrument;
        if (!holeInstrument(k.instrument, instrument)) return lumi::audio::kLufsSilence;
        looptest::merkeSamplesOhneEngine(instrument);
        klang = renderTone(instrument, k.height, k.durationMs, kRate);
    }
    else
    {
        const QString wav = looptest::mitgelieferteWav(k.sound);
        if (wav.isEmpty()) return lumi::audio::kLufsSilence;
        klang = looptest::liesWav(wav);
    }
    const lumi::audio::Loudness l = measureStrike(klang, kRate);
    if (l.momentaryMaxLufs <= lumi::audio::kLufsSilence || k.loudness <= 0.0) return lumi::audio::kLufsSilence;
    return l.momentaryMaxLufs + 20.0 * std::log10(k.loudness);
}

}  // namespace

TEST_SUITE("LoopPegel")
{
    TEST_CASE("Loop Pegel: die Standardprobe — Tonleiter und Akkord, Grundton je Art, vier Takte")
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
        int imAkkord = 0;
        for (const Note& n : m.notes)
            if (n.length == 16) ++imAkkord;
        CHECK(imAkkord == 4);

        const Loop bass = standardProbe(QStringLiteral("bass"), QStringLiteral("bass"));
        CHECK(std::min_element(bass.pattern.front().notes.begin(), bass.pattern.front().notes.end(),
                               [](const Note& a, const Note& b) { return a.height < b.height; })
                  ->height == 36);
    }

    TEST_CASE("Loop Pegel: die Messung folgt der Lautstaerke des Instruments, auch mit Saiten")
    {
        const PegelApp app;
        for (const char* name : {"organ", "clean_guitar"})
        {
            CAPTURE(name);
            Instrument instrument;
            REQUIRE(holeInstrument(QString::fromLatin1(name), instrument));
            instrument.loudness = 1.0;
            const lumi::audio::Loudness voll = measureInstrument(instrument, kRate);
            instrument.loudness = 0.5;
            const lumi::audio::Loudness halb = measureInstrument(instrument, kRate);
            REQUIRE(voll.shortTermMaxLufs > -70.0);
            MESSAGE(name << ": " << voll.shortTermMaxLufs << " LUFS bei Volume 1, " << halb.shortTermMaxLufs << " bei 0,5");
            CHECK(std::abs(voll.shortTermMaxLufs - halb.shortTermMaxLufs - 20.0 * std::log10(2.0)) <= 0.05);
        }
        // eine Probe ist acht Sekunden, Stereo
        Instrument organ;
        REQUIRE(holeInstrument(QStringLiteral("organ"), organ));
        CHECK(computeStandardProbe(organ, kRate).size() == static_cast<std::size_t>(8 * kRate * 2));
    }

    // Stufe 27c (LL2 a): die mitgelieferten Instrumente stehen auf dem Bezug. Wer eines im Klang
    // aendert, misst neu und laesst asset/loop/instrument_pegel.py --messung laufen.
    TEST_CASE("Loop Pegel 27c: jedes mitgelieferte Instrument ausser den Drums liegt auf dem Bezug (±1 LU)")
    {
        const PegelApp app;
        // derselbe Bezug im Programm und im Skript
        QFile skript(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/instrument_pegel.py")));
        REQUIRE(skript.open(QIODevice::ReadOnly));
        const QRegularExpressionMatch treffer =
            QRegularExpression(QStringLiteral("\\nBEZUG_LUFS = (-?[0-9.]+)\\n")).match(QString::fromUtf8(skript.readAll()));
        REQUIRE(treffer.hasMatch());
        CHECK(treffer.captured(1).toDouble() == kInstrumentReferenceLufs);

        int geprueft = 0;
        int ueberEins = 0;
        for (const Instrument& instrument : instruments())
        {
            if (instrument.art == QLatin1String("drums")) continue;
            CAPTURE(instrument.name.toStdString());
            looptest::merkeSamplesOhneEngine(instrument);
            const double wert = measureInstrument(instrument, kRate).shortTermMaxLufs;
            CHECK(std::abs(wert - kInstrumentReferenceLufs) <= 1.0);
            ++geprueft;
            if (instrument.loudness > 1.0) ++ueberEins;
        }
        MESSAGE(geprueft << " Instrumente auf dem Bezug, davon " << ueberEins << " mit Volume ueber 1");
        CHECK(geprueft > 80);
    }

    // S182 (LP3 a): die Standardprobe misst in einer Lage — ein Gefaelle ueber die Tastatur sieht 27c nicht
    // (docs/modellierung/anbindung-ic/2026-11-09_S182_pegel_ueber_den_umfang.md). Je Instrument mit Kern alle 3
    // Halbtoene ueber den Umfang ein Ton (Staerke 0,7, 500 ms), gemessen als Schlag (Momentary-Maximum): die Spanne
    // hoechstens 15 LU. Die bekannten Ausnahmen stehen mit ihrer heutigen Spanne unten; jede muss noch noetig sein —
    // haelt ein Instrument die Grenze von selbst ein, ist der Fall rot, bis die Ausnahme entfernt ist.
    TEST_CASE("Loop Pegel LP3 a: die Lautheit ueber den Umfang — Spanne hoechstens 15 LU je Instrument mit Kern")
    {
        const PegelApp app;
        constexpr double kGrenzeLu = 15.0;
        // Einbruch ganz oben, Ursache noch nicht geprueft: Glockenspiel (Taste 103), Xylophon (Taste 107). Wurlitzer, Kalimba
        // und Clavinet waren bis S182 Ausnahmen (Bauwerte fest ueber den Umfang) — seit S183 (LP2 b: WU1 a, WU2 a, KA1 a, CL1 a)
        // je Taste hergeleitet; Wurlitzer und Kalimba laufen unter der Grenze mit, das Clavinet bleibt Ausnahme (CL2 a): der
        // Diskant steigt ∝ f aus festem Tangentenweg und Geschwindigkeit am Tonabnehmer, Saitenlaengen und Abstaende der
        // Tonabnehmer je Taste sind ohne Quelle (Herleitung docs/modellierung/anbindung-ic/2026-11-09_S183_vorgaben_je_taste.md §6)
        const std::map<QString, QString> ausnahmen = {
            {QStringLiteral("clavinet_modal"),
             QStringLiteral("Diskant ∝ f aus festem Tangentenweg und Geschwindigkeit am Tonabnehmer; Saitenlaengen und Tonabnehmer-Abstaende je Taste "
                            "ohne Quelle (CL2 a, S183)")},
            {QStringLiteral("glockenspiel"), QStringLiteral("Einbruch an Taste 103, offen")},
            {QStringLiteral("grand_piano_glass"), QStringLiteral("Einbruch nur an Taste 108: der dicke Glasboden hat dort wenige Moden (S302)")},
            {QStringLiteral("xylophone"), QStringLiteral("Einbruch an Taste 107, offen")},
            // bis S292 das Alphorn (27,0 LU, LA1-1 a); seit Rechenfassung 4 (S293, 34m-10g-3) 15,9 LU, unter der Grenze 22
        };
        // LA1-1 a (S274): bekannte Abweichungen mit Wert — rot, wenn die Spanne sich um mehr als 0,5 LU aendert
        const std::map<QString, double> spanneMitWert = {{QStringLiteral("grand_piano_glass"), 16.4}};  // S307 (31i-8, bespannter Boden; S302: 19,1)
        // LA1-1 a (S274): langsam ansprechende Instrumente mit laengeren Toenen (das Alphorn: der 2. Naturton in 0,6-0,8 s)
        const std::map<QString, int> dauerJe = {{QStringLiteral("alphorn"), 2000}};
        // eigene Grenze ab einer Taste (LP4 a, S244, nach KQ34 a): die Harfe ab D2 hoechstens 22 LU — gemessen an der
        // reflexionsarmen TU-Harfe ab D2 22,0 LU ueber 32 Mikrofone, an einem 23,6 LU im Median; darunter faellt sie ab wie das
        // Instrument. Die Spanne ueber den vollen Umfang steht in der Meldung.
        struct Grenze
        {
            int ab;
            double lu;
        };
        // LR21 a (S252, Klasse 7): die Blechblaeser hoechstens 22 LU ueber den ganzen Umfang — gemessenes Gefaelle des Pegels,
        // Fletcher & Tarnopolsky 1999 Abb. 1
        const std::map<QString, Grenze> eigeneGrenze = {{QStringLiteral("concert_harp"), Grenze{38, 22.0}},
                                                       {QStringLiteral("trombone"), Grenze{0, 22.0}},
                                                       {QStringLiteral("alphorn"), Grenze{0, 22.0}},
                                                       {QStringLiteral("trumpet"), Grenze{0, 22.0}}};
        const bool jeTaste = qEnvironmentVariableIntValue("LUMIVIZ_LP3_JE_TASTE") == 1;  // die Lautheit jeder gemessenen Taste
        // Messhilfe (LA1 a, S274): die Dauer je Ton in ms (Vorgabe 500), etwa 2000 fuer langsam ansprechende Instrumente
        const int dauerMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DAUER_MS") ? qEnvironmentVariableIntValue("LUMIVIZ_LP3_DAUER_MS") : 500;
        int geprueft = 0;
        std::set<QString> gesehen;
        for (const Instrument& instrument : instruments())
        {
            if (!isCoreLayer(instrument.layers[0])) continue;
            QFile datei(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/instruments/") + instrument.name + QStringLiteral(".lvinst")));
            REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), instrument.name.toStdString());
            const QJsonObject werte = QJsonDocument::fromJson(datei.readAll())
                                          .object()
                                          .value(QStringLiteral("layers"))
                                          .toArray()
                                          .at(0)
                                          .toObject()
                                          .value(QStringLiteral("coreParams"))
                                          .toObject();
            const auto ganz = [&](const char* name) {
                const QJsonValue v = werte.value(QLatin1String(name));
                return static_cast<int>(std::lround(v.isObject() ? v.toObject().value(QStringLiteral("value")).toDouble() : v.toDouble()));
            };
            const int von = ganz("noteMin");
            const int bis = ganz("noteMax");
            if (bis - von < 3) continue;  // eine Trommel mit einer Tonhoehe
            CAPTURE(instrument.name.toStdString());
            Note note;
            note.loudness = 0.7;
            double tiefst = 1e9, hoechst = -1e9;
            int tiefAn = von, hochAn = von;
            const auto eigen = eigeneGrenze.find(instrument.name);
            const int ab = eigen != eigeneGrenze.end() ? std::max(von, eigen->second.ab) : von;
            // NT1 a (34m-9): Tasten, die der Kern nicht spielt (die Luecke der Posaune), misst der Waechter nicht
            const std::vector<lumi::core_models::PlayableKey> spielbar = corePlayableKeys(instrument);
            const double grenze = eigen != eigeneGrenze.end() ? eigen->second.lu : kGrenzeLu;
            double tiefstVoll = 1e9, hoechstVoll = -1e9;
            const int start = ab - 3 * ((ab - von) / 3);  // das Raster trifft die erste gepruefte Taste
            for (int h = start; h <= bis; h += 3)
            {
                if (!keyIsSounding(spielbar, h)) continue;
                ToneSpec t;
                t.instrument = instrument.name;
                t.height = h;
                const auto eigeneDauer = dauerJe.find(instrument.name);
                t.durationMs = qEnvironmentVariableIsSet("LUMIVIZ_LP3_DAUER_MS") || eigeneDauer == dauerJe.end() ? dauerMs : eigeneDauer->second;
                note.height = h;
                t.velocityLevel = velocityLevelOfNote(note, true);
                const double l = measureStrike(renderTone(instrument, t, kRate), kRate).momentaryMaxLufs;
                if (jeTaste) MESSAGE(instrument.name.toStdString() << " Taste " << h << ": " << l << " LUFS (Stufe " << t.velocityLevel << ", " << t.durationMs << " ms)");
                tiefstVoll = std::min(tiefstVoll, l);
                hoechstVoll = std::max(hoechstVoll, l);
                if (h < ab) continue;
                if (l < tiefst) tiefst = l, tiefAn = h;
                if (l > hoechst) hoechst = l, hochAn = h;
            }
            const double spanne = hoechst - tiefst;
            MESSAGE(instrument.name.toStdString() << ": Spanne " << spanne << " LU (" << tiefst << " an " << tiefAn << ", " << hoechst
                                                  << " an " << hochAn << ")"
                                                  << (eigen != eigeneGrenze.end()
                                                          ? " ab Taste " + std::to_string(ab) + ", Grenze " + std::to_string(grenze) +
                                                                " LU (LP4 a); ueber den vollen Umfang " + std::to_string(hoechstVoll - tiefstVoll) + " LU"
                                                          : std::string()));
            if (const auto a = ausnahmen.find(instrument.name); a != ausnahmen.end())
            {
                CHECK_MESSAGE(spanne > grenze, "Ausnahme nicht mehr noetig: " << a->second.toStdString());
                if (const auto w = spanneMitWert.find(instrument.name); w != spanneMitWert.end())
                    CHECK_MESSAGE(std::abs(spanne - w->second) <= 0.5, "bekannte Abweichung mit Wert geaendert (" << w->second << " LU)");
                gesehen.insert(instrument.name);
            }
            else
                CHECK(spanne <= grenze);
            ++geprueft;
        }
        CHECK(gesehen.size() == ausnahmen.size());
        MESSAGE(geprueft << " Instrumente mit Kern ueber den Umfang gemessen");
        CHECK(geprueft >= 14);
    }

    TEST_CASE("Loop Pegel: Messung aller mitgelieferten Instrumente und Kits (meldet nur Zahlen)")
    {
        const PegelApp app;
        struct Zeile
        {
            QString name;
            QString art;
            double wert;  // Short-term-Maximum, bei Drums Momentary-Maximum
            double laut;
        };
        std::vector<Zeile> zeilen;
        for (const Instrument& instrument : instruments())
        {
            looptest::merkeSamplesOhneEngine(instrument);
            const bool drum = instrument.art == QLatin1String("drums");
            const lumi::audio::Loudness l = drum ? measureDrumInstrument(instrument, kRate) : measureInstrument(instrument, kRate);
            zeilen.push_back({instrument.name, instrument.art, drum ? l.momentaryMaxLufs : l.shortTermMaxLufs, instrument.loudness});
        }
        std::sort(zeilen.begin(), zeilen.end(), [](const Zeile& a, const Zeile& b) { return a.wert < b.wert; });
        std::vector<double> ohneDrums;
        for (const Zeile& z : zeilen)
        {
            MESSAGE(z.name.toStdString() << " (" << z.art.toStdString() << ", Volume " << z.laut << "): " << z.wert
                                         << (z.art == QLatin1String("drums") ? " LUFS M max" : " LUFS S max"));
            if (z.art != QLatin1String("drums")) ohneDrums.push_back(z.wert);
        }
        REQUIRE_FALSE(ohneDrums.empty());
        std::vector<double> sortiert = ohneDrums;
        std::sort(sortiert.begin(), sortiert.end());
        MESSAGE("ohne Drums: " << ohneDrums.size() << " Instrumente, " << sortiert.front() << " bis " << sortiert.back()
                               << " LUFS, Median " << median(ohneDrums));
        CHECK(zeilen.size() > 100);

        // die Kits: je Rolle der Schlag mit Volume und der Abstand zur Kick
        struct KitZeile
        {
            QString kit;
            QString rolle;
            QString klang;
            double wert;
        };
        std::vector<KitZeile> kitZeilen;
        std::map<QString, std::vector<double>> abstandJeArt;
        for (const DrumKit& kit : bundledKits())
        {
            double kick = lumi::audio::kLufsSilence;
            for (const KitSound& k : kit.sounds)
                if (k.role.startsWith(QLatin1String("kick")))
                {
                    kick = schlagDesKits(k);
                    break;
                }
            for (const KitSound& k : kit.sounds)
            {
                const double wert = schlagDesKits(k);
                kitZeilen.push_back({kit.name, k.role, k.instrument.isEmpty() ? k.sound : k.instrument, wert});
                const QString art = QString(k.role).remove(QRegularExpression(QStringLiteral(" \\d+$")));
                MESSAGE("Kit " << kit.name.toStdString() << ", " << k.role.toStdString() << " ("
                               << (k.instrument.isEmpty() ? k.sound : k.instrument).toStdString() << ", Volume " << k.loudness
                               << "): " << wert << " LUFS M max, Abstand zur Kick " << (wert - kick));
                if (wert > lumi::audio::kLufsSilence && kick > lumi::audio::kLufsSilence) abstandJeArt[art].push_back(wert - kick);
            }
        }
        for (const auto& [art, abstaende] : abstandJeArt)
            MESSAGE("Abstand zur Kick, " << art.toStdString() << ": Median " << median(abstaende) << " LU ueber "
                                         << abstaende.size() << " Kits");
        CHECK_FALSE(kitZeilen.empty());

        if (const QString datei = qEnvironmentVariable("LUMIVIZ_PEGEL_DATEI"); !datei.isEmpty())
        {
            QFile f(datei);
            REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QTextStream aus(&f);
            aus << "# Loop Pegel (test_LoopPegel.cpp, Stufe 27b): Art <Tab> Name <Tab> Wert LUFS <Tab> Volume bzw. Rolle\n";
            for (const Zeile& z : zeilen)
                aus << "instrument\t" << z.name << '\t' << QString::number(z.wert, 'f', 3) << '\t' << z.laut << '\t' << z.art << '\n';
            for (const KitZeile& k : kitZeilen)
                aus << "kit\t" << k.kit << '\t' << QString::number(k.wert, 'f', 3) << '\t' << k.rolle << '\t' << k.klang << '\n';
            MESSAGE("abgelegt: " << datei.toStdString());
        }
    }
}
