/**
 ****************************************************************************************
 * @file   test_LoopFreeze.cpp
 * @brief  Loop: Freeze — der Fingerabdruck eines Clips und die Klangfassung
 *         (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30d; Entscheide F1 a, F3 a,
 *         WX5 a, FZ1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster; die mitgelieferten Instrumente brauchen eine
 * `QCoreApplication`, eigene Dateien liegen in einem Wegwerf-Ordner.
 *
 * Der erste Fall haelt die Klangfassung an `werte/loop_werte.txt` fest: in
 * `werte/klangfassung.txt` steht die Fassung und je Eintrag von `loop_werte.txt`
 * ein Fingerabdruck seiner **Eingaben** (Instrument-Datei mit Samples und
 * Zeichnungen, Loop-Datei mit ihren Instrumenten und Klangdateien — aus dem
 * Inhalt, nicht aus Pfad oder Aenderungszeit) mit den Werten. Haben Eingaben
 * denselben Abdruck, aber andere Werte, hat sich der Rechenkern geaendert: dann
 * muss `kKlangfassung` wachsen. Geaenderte oder neue mitgelieferte Dateien
 * verlangen das nicht (das sieht der Abdruck eines Clips selbst).
 * `LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1` schreibt die Datei neu.
 *
 * Seit Stufe 30e auch die Dateien im Ordner `frozen` (in einem Wegwerf-Ordner ueber
 * `setzeFrozenOrdnerFuerTests`, die Einstellungen in `LumiVizTest` / `LoopFreeze`) und
 * die Zeile *Frozen Clips* im Settings-Panel; die Rueckfrage von *Clear frozen clips*
 * beantwortet der Test (`setzeDialogBeobachterFuerTests`).
 *
 * Seit Stufe 30f (FV2 a) die Marke `frozen` am Clip: immer geschrieben, `.lvloop`
 * Fassung 13, ohne sie nicht eingefroren, nur ein Abdruck zaehlt, sie aendert den
 * Abdruck nicht.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPfade.hpp"
#include "LoopOhneEngine.hpp"
#include "UI/panels/SettingsPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "audio/WavFile.hpp"
#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "services/ServiceContainer.hpp"
#include "shape/Contour.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTextStream>

#include <map>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct FreezeApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Eigene Einstellungen (`LumiVizTest` / `LoopFreeze`), leer zu Beginn und am Ende.
struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopFreeze"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString werteOrdner()
{
    return testpfade::qOrdner().filePath(QStringLiteral("werte"));
}

/// Der Inhalt einer Datei, ohne Wagenruecklauf (Git kann die Zeilenenden tauschen).
QByteArray inhalt(const QString& pfad)
{
    QFile datei(pfad);
    if (pfad.isEmpty() || !datei.open(QIODevice::ReadOnly)) return QByteArrayLiteral("-");
    QByteArray roh = datei.readAll();
    roh.replace('\r', QByteArray());
    return roh;
}

/// Die Eingaben eines Instruments: es selbst, seine Aufnahmen und Zeichnungen — aus dem Inhalt.
QByteArray instrumentEingaben(const Instrument& instrument)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QJsonDocument(alsJson(instrument)).toJson(QJsonDocument::Compact));
    for (const Layer& schicht : instrument.layers)
    {
        if (schicht.oscillation == Oscillation::Sample) hash.addData(inhalt(sampleFile(schicht.sample)));
        if (schicht.oscillation == Oscillation::Form)
        {
            lumi::shape::Drawing zeichnung;
            if (lumi::shape::getDrawing(schicht.form, zeichnung))
                hash.addData(QJsonDocument(lumi::shape::alsJson(zeichnung)).toJson(QJsonDocument::Compact));
        }
    }
    return hash.result().toHex();
}

/// Die Eingaben eines Loops: die Datei, ihre Instrumente und Klangdateien — aus dem Inhalt.
QByteArray loopEingaben(const QString& pfad)
{
    Loop loop;
    if (!loadLoop(pfad, loop)) return QByteArrayLiteral("-");
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(inhalt(pfad));
    for (const Pattern& muster : loop.pattern)
    {
        if (muster.art == PatternKind::Instrument)
        {
            Instrument instrument;
            hash.addData(holeInstrument(muster.instrument, instrument) ? instrumentEingaben(instrument) : QByteArrayLiteral("-"));
        }
        for (const Track& spur : muster.lanes) hash.addData(inhalt(soundFile(spur.isPlaying())));
    }
    return hash.result().toHex();
}

struct Eintrag
{
    QByteArray eingaben;
    QString werte;  ///< die Spalten aus loop_werte.txt, wie sie dort stehen
};

/// `loop_werte.txt`: Eintrag -> Werte (als Text).
std::map<QString, QString> liesWerte()
{
    std::map<QString, QString> werte;
    QFile datei(QDir(werteOrdner()).filePath(QStringLiteral("loop_werte.txt")));
    REQUIRE(datei.open(QIODevice::ReadOnly | QIODevice::Text));
    QTextStream ein(&datei);
    while (!ein.atEnd())
    {
        const QString zeile = ein.readLine();
        if (zeile.startsWith(QLatin1Char('#')) || zeile.trimmed().isEmpty()) continue;
        const int tab = zeile.indexOf(QLatin1Char('\t'));
        if (tab > 0) werte[zeile.left(tab)] = zeile.mid(tab + 1);
    }
    return werte;
}

/// Je Eintrag die Eingaben, so wie sie jetzt sind.
std::map<QString, Eintrag> eintraegeJetzt()
{
    std::map<QString, QByteArray> instrumentVon;
    for (const Instrument& instrument : instruments()) instrumentVon[instrument.name] = instrumentEingaben(instrument);
    const QDir loops(looptest::repoWurzel().filePath(QStringLiteral("asset/loop")));
    std::map<QString, Eintrag> alle;
    for (const auto& [name, werte] : liesWerte())
    {
        Eintrag e;
        e.werte = werte;
        if (name.startsWith(QLatin1String("inst:")))
        {
            const QString instrument = name.section(QLatin1Char(':'), 1, 1);
            const auto ort = instrumentVon.find(instrument);
            e.eingaben = ort != instrumentVon.end() ? ort->second : QByteArrayLiteral("-");
        }
        else if (name.startsWith(QLatin1String("loop:")))
            e.eingaben = loopEingaben(loops.filePath(name.mid(5)));
        alle[name] = e;
    }
    return alle;
}

QString klangfassungDatei()
{
    return QDir(werteOrdner()).filePath(QStringLiteral("klangfassung.txt"));
}

Loop probeLoop()
{
    Pattern grund;
    grund.name = QStringLiteral("Grund");
    grund.bars = 1;
    grund.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    grund.rows = {std::vector<double>(16, 0.0)};
    grund.rows[0][0] = 1.0;
    grund.rows[0][8] = 0.7;
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.art = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 1;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Loop loop;
    loop.pattern = {grund, keys};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 2}}},
                    {QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 1, 1}, {QStringLiteral("Keys"), 4, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("Loop Freeze")
{
    TEST_CASE("Loop Freeze 30d: die Klangfassung haelt mit loop_werte.txt Schritt")
    {
        FreezeApp app;
        const std::map<QString, Eintrag> jetzt = eintraegeJetzt();
        REQUIRE(jetzt.size() > 300);
        for (const auto& [name, e] : jetzt)
        {
            CAPTURE(name.toStdString());
            CHECK(e.eingaben != QByteArrayLiteral("-"));
        }

        if (qEnvironmentVariableIntValue("LUMIVIZ_KLANGFASSUNG_SCHREIBEN") == 1)
        {
            QFile datei(klangfassungDatei());
            REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
            QTextStream aus(&datei);
            aus << "# Loop: die Klangfassung (Freeze, Stufe 30d) und je Eintrag aus loop_werte.txt der Abdruck\n";
            aus << "# seiner Eingaben mit seinen Werten — geschrieben von test_LoopFreeze.cpp (LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1)\n";
            aus << "klangfassung\t" << kSoundRevision << "\n";
            for (const auto& [name, e] : jetzt) aus << name << '\t' << QString::fromLatin1(e.eingaben) << '\t' << e.werte << '\n';
            MESSAGE("klangfassung.txt neu geschrieben: Fassung " << kSoundRevision << ", " << jetzt.size() << " Eintraege");
            return;
        }

        QFile datei(klangfassungDatei());
        REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly | QIODevice::Text),
                        "werte/klangfassung.txt fehlt — mit LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1 schreiben");
        QTextStream ein(&datei);
        int fassung = -1;
        std::map<QString, Eintrag> damals;
        while (!ein.atEnd())
        {
            const QStringList teile = ein.readLine().split(QLatin1Char('\t'));
            if (teile.size() == 2 && teile[0] == QLatin1String("klangfassung")) fassung = teile[1].toInt();
            else if (teile.size() >= 3 && !teile[0].startsWith(QLatin1Char('#')))
                damals[teile[0]] = Eintrag{teile[1].toLatin1(), teile.mid(2).join(QLatin1Char('\t'))};
        }
        REQUIRE(fassung > 0);
        REQUIRE_MESSAGE(fassung <= kSoundRevision, "klangfassung.txt nennt eine hoehere Fassung als das Programm");
        REQUIRE_MESSAGE(fassung == kSoundRevision, "kKlangfassung ist gewachsen — klangfassung.txt mit "
                                                  "LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1 neu schreiben");

        // gleiche Eingaben, andere Werte: der Rechenkern hat sich geaendert
        QStringList geaendert;
        int verglichen = 0;
        for (const auto& [name, e] : jetzt)
        {
            const auto ort = damals.find(name);
            if (ort == damals.end() || ort->second.eingaben != e.eingaben) continue;
            ++verglichen;
            if (ort->second.werte != e.werte) geaendert << name;
        }
        MESSAGE(verglichen << " Eintraege mit gleichen Eingaben verglichen, " << geaendert.size() << " anders");
        CHECK(verglichen > 300);  // sonst prueft der Fall nichts
        CHECK_MESSAGE(geaendert.isEmpty(), "loop_werte.txt hat sich bei gleichen Eingaben geaendert ("
                                               << geaendert.mid(0, 5).join(QStringLiteral(", ")).toStdString()
                                               << " …) — kKlangfassung in loop/Freeze.hpp hochzaehlen, dann "
                                                  "LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1");
    }

    TEST_CASE("Loop Freeze 30d: der Abdruck eines Clips — was klingt, aendert ihn, was live bleibt, nicht")
    {
        FreezeApp app;
        const InstrumentLookup saiten = instrumentInfo();
        const Loop loop = probeLoop();
        const ClipPlace keys{1, 1};
        const QByteArray grund = clipFingerprint(loop, keys, kRate, saiten);
        REQUIRE(grund.size() == 40);
        CHECK(clipFingerprint(loop, keys, kRate, saiten) == grund);  // fest
        CHECK(clipFingerprint(loop, ClipPlace{1, 2}, kRate, saiten).isEmpty());  // dort liegt keiner
        CHECK(clipFingerprint(loop, ClipPlace{0, 0}, kRate, saiten) != grund);

        const auto mit = [&](auto aendere, ClipPlace ort = ClipPlace{1, 1}) {
            Loop neu = loop;
            aendere(neu);
            neu.sanitize();
            return clipFingerprint(neu, ort, kRate, saiten);
        };
        SUBCASE("live und ohne Klang: gleicher Abdruck")
        {
            CHECK(mit([](Loop& l) { l.channels[1].gainDb = 6.0; }) == grund);         // Fader
            CHECK(mit([](Loop& l) { l.channels[1].an = false; }) == grund);           // Schalter des Kanals
            CHECK(mit([](Loop& l) { l.loudness = 0.9; }) == grund);                      // Lautstaerke des Loops
            CHECK(mit([](Loop& l) { l.limiter = false; }) == grund);                 // Limiter
            CHECK(mit([](Loop& l) { l.tags.title = QStringLiteral("Neu"); }) == grund);
            CHECK(mit([](Loop& l) { l.channels[1].name = QStringLiteral("Piano"); }) == grund);
            CHECK(mit([](Loop& l) { l.channels[0].clips[0].repeats = 3; }) == grund);  // ein anderer Kanal
            // derselbe Clip an anderer Stelle (der zweite liegt ab Takt 4) und unter anderem Namen
            Loop zwei = loop;
            zwei.channels[1].clips[1].repeats = 1;
            zwei.sanitize();
            CHECK(clipFingerprint(zwei, ClipPlace{1, 4}, kRate, saiten) == grund);
            Loop umbenannt = loop;
            umbenannt.pattern[1].name = QStringLiteral("Akkorde");
            for (LoopClip& c : umbenannt.channels[1].clips) c.pattern = QStringLiteral("Akkorde");
            umbenannt.sanitize();
            CHECK(clipFingerprint(umbenannt, keys, kRate, saiten) == grund);
        }
        SUBCASE("was klingt: anderer Abdruck")
        {
            CHECK(mit([](Loop& l) { l.pattern[1].notes[0].height = 62; }) != grund);
            CHECK(mit([](Loop& l) { l.pattern[1].loudness = 0.5; }) != grund);
            CHECK(mit([](Loop& l) { l.bpm = 100.0; }) != grund);
            CHECK(mit([](Loop& l) { l.swing = 0.4; }) != grund);
            CHECK(mit([](Loop& l) { l.stepsPerBeat = 3; }) != grund);
            CHECK(mit([](Loop& l) { l.pattern[1].instrument = QStringLiteral("organ"); }) != grund);
            CHECK(mit([](Loop& l) { l.channels[1].clips[0].repeats = 2; }) != grund);
            CHECK(mit([](Loop& l) { l.channels[1].clips[0].expression = {LanePoint{0.0, 0.5}}; }) != grund);
            CHECK(mit([](Loop& l) {
                      ClipHall hall;
                      hall.an = true;
                      l.channels[1].clips[0].effects.series = {hall};
                  }) != grund);
            CHECK(clipFingerprint(loop, keys, 48000, saiten) != grund);  // eine andere Rate
        }
    }

    TEST_CASE("Loop Freeze 30d, FZ2 a: eine geaenderte Datei aendert den Abdruck, eine verschobene nicht")
    {
        FreezeApp app;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const InstrumentLookup saiten = instrumentInfo();
        Loop loop = probeLoop();

        // ein eigenes Instrument als Datei
        const QString inst = QDir(tmp.path()).filePath(QStringLiteral("eigenes.lvinst"));
        Instrument instrument;
        instrument.title = QStringLiteral("Eigenes");
        REQUIRE(saveInstrument(instrument, inst));
        loop.pattern[1].instrument = inst;
        const QByteArray vorher = clipFingerprint(loop, ClipPlace{1, 1}, kRate, saiten);
        REQUIRE_FALSE(vorher.isEmpty());
        instrument.loudness = 0.5;
        REQUIRE(saveInstrument(instrument, inst));
        CHECK(clipFingerprint(loop, ClipPlace{1, 1}, kRate, saiten) != vorher);

        // eine Klangdatei fuer die Drum-Spur
        const QString wav = QDir(tmp.path()).filePath(QStringLiteral("klopf.wav"));
        REQUIRE(writeWav(wav, std::vector<float>(200, 0.25f), kRate));
        loop.pattern[0].lanes[0].sound = wav;
        const QByteArray drums = clipFingerprint(loop, ClipPlace{0, 0}, kRate, saiten);
        REQUIRE_FALSE(drums.isEmpty());
        REQUIRE(writeWav(wav, std::vector<float>(400, 0.25f), kRate));
        const QByteArray drumsNeu = clipFingerprint(loop, ClipPlace{0, 0}, kRate, saiten);
        CHECK(drumsNeu != drums);

        // --- FZ2 a: derselbe Inhalt an anderem Ort oder neu geschrieben: derselbe Abdruck
        const QByteArray instNeu = clipFingerprint(loop, ClipPlace{1, 1}, kRate, saiten);
        const QString anderswo = QDir(tmp.path()).filePath(QStringLiteral("anderswo"));
        REQUIRE(QDir().mkpath(anderswo));
        const QString instKopie = QDir(anderswo).filePath(QStringLiteral("kopie.lvinst"));
        const QString wavKopie = QDir(anderswo).filePath(QStringLiteral("kopie.wav"));
        REQUIRE(QFile::copy(inst, instKopie));
        REQUIRE(QFile::copy(wav, wavKopie));
        Loop verschoben = loop;
        verschoben.pattern[1].instrument = instKopie;
        verschoben.pattern[0].lanes[0].sound = wavKopie;
        CHECK(clipFingerprint(verschoben, ClipPlace{1, 1}, kRate, saiten) == instNeu);
        CHECK(clipFingerprint(verschoben, ClipPlace{0, 0}, kRate, saiten) == drumsNeu);
        // dieselben Bytes noch einmal geschrieben (neue Aenderungszeit)
        REQUIRE(writeWav(wav, std::vector<float>(400, 0.25f), kRate));
        CHECK(clipFingerprint(loop, ClipPlace{0, 0}, kRate, saiten) == drumsNeu);
        // eine Datei, die fehlt, gibt einen eigenen Abdruck — und keinen leeren
        Loop fehlt = loop;
        fehlt.pattern[0].lanes[0].sound = QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav"));
        const QByteArray ohne = clipFingerprint(fehlt, ClipPlace{0, 0}, kRate, saiten);
        CHECK(ohne.size() == 40);
        CHECK(ohne != drumsNeu);
    }

    TEST_CASE("Loop Freeze 30e: die Dateien — ablegen, lesen, Stand, Grenze nach letztem Gebrauch, leeren")
    {
        FreezeApp app;
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString ordner = QDir(tmp.path()).filePath(QStringLiteral("frozen"));
        setFrozenFolderForTests(ordner);

        const QByteArray a = QByteArray(40, 'a');
        const QByteArray b = QByteArray(40, 'b');
        const QByteArray c = QByteArray(40, 'c');
        CHECK(frozenFile(QByteArrayLiteral("kein abdruck")).isEmpty());
        CHECK(frozenFile(a) == QDir(ordner).filePath(QString::fromLatin1(a) + QStringLiteral(".wav")));
        CHECK(frozenStatus().files == 0);
        CHECK_FALSE(holeFrozen(a, kRate).has_value());

        // ablegen legt den Ordner an, 32-bit float, jeder Wert genau — auch ueber 0 dB
        const std::vector<float> welle = {0.5f, -0.5f, 1.5f, -2.0f, 0.25f, 0.0f};
        REQUIRE(storeFrozen(a, welle, kRate));
        REQUIRE(storeFrozen(b, std::vector<float>(2000, 0.1f), kRate));
        REQUIRE(storeFrozen(c, std::vector<float>(2000, 0.2f), kRate));
        CHECK(lumi::audio::readWav(frozenFile(a))->depth == lumi::audio::WavDepth::Float32);
        const std::optional<std::vector<float>> gelesen = holeFrozen(a, kRate);
        REQUIRE(gelesen.has_value());
        CHECK(*gelesen == welle);
        CHECK_FALSE(holeFrozen(a, 48000).has_value());  // eine andere Rate passt nicht
        FrozenStatus stand = frozenStatus();
        CHECK(stand.files == 3);
        CHECK(stand.bytes == 3 * 58 + (6 + 2000 + 2000) * 4);

        // eine fremde Datei im Ordner gehoert nicht dazu
        QFile fremd(QDir(ordner).filePath(QStringLiteral("notiz.wav")));
        REQUIRE(fremd.open(QIODevice::WriteOnly));
        fremd.write("x");
        fremd.close();
        CHECK(frozenStatus().files == 3);

        // die Grenze: die am laengsten nicht gespielte geht zuerst (die Zeit ist der letzte Gebrauch)
        const auto setzeZeit = [](const QString& datei, int minutenZurueck) {
            QFile f(datei);
            REQUIRE(f.open(QIODevice::ReadWrite));
            REQUIRE(f.setFileTime(QDateTime::currentDateTime().addSecs(-60 * minutenZurueck), QFileDevice::FileModificationTime));
        };
        setzeZeit(frozenFile(a), 30);
        setzeZeit(frozenFile(b), 20);
        setzeZeit(frozenFile(c), 10);
        (void)holeFrozen(b, kRate);  // b gerade gespielt: jetzt ist a die aelteste, dann c
        enforceFrozenLimit(stand.bytes - 1);
        CHECK_FALSE(QFileInfo::exists(frozenFile(a)));
        CHECK(QFileInfo::exists(frozenFile(b)));
        CHECK(QFileInfo::exists(frozenFile(c)));
        enforceFrozenLimit(58 + 2000 * 4);
        CHECK_FALSE(QFileInfo::exists(frozenFile(c)));
        CHECK(QFileInfo::exists(frozenFile(b)));

        // die Grenze aus den Settings, geklemmt; die Vorgabe steht nicht drin
        CHECK(rememberedFrozenLimitMb() == kFrozenDefaultMb);
        rememberFrozenLimitMb(1);
        CHECK(rememberedFrozenLimitMb() == kFrozenMinMb);
        rememberFrozenLimitMb(kFrozenDefaultMb);
        CHECK_FALSE(QSettings().contains(QStringLiteral("loop/frozenMB")));

        // leeren: nur die eigenen
        REQUIRE(storeFrozen(a, welle, kRate));
        CHECK(clearFrozen() == 2);
        CHECK(frozenStatus().files == 0);
        CHECK(QFileInfo::exists(QDir(ordner).filePath(QStringLiteral("notiz.wav"))));
        setFrozenFolderForTests({});
    }

    TEST_CASE("Loop Freeze 30e, FZ3 a: die Zeile Frozen Clips in den Settings — Grenze, Stand, Clear mit Rueckfrage")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setFrozenFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("frozen")));
        REQUIRE(storeFrozen(QByteArray(40, 'd'), std::vector<float>(2 * 1024 * 128, 0.1f), kRate));  // 1 MB

        int antwort = QMessageBox::Cancel;
        QStringList gefragt;
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
            gefragt << d.objectName();
            return antwort;
        });
        ServiceContainer dienste;
        {
            SettingsPanel settings(dienste);
            auto* grenze = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFrozenLimit"));
            auto* belegt = settings.findChild<QLabel*>(QStringLiteral("loopFrozenOnDisk"));
            auto* leeren = settings.findChild<QPushButton*>(QStringLiteral("loopFrozenClear"));
            REQUIRE(grenze != nullptr);
            REQUIRE(belegt != nullptr);
            REQUIRE(leeren != nullptr);
            CHECK(grenze->value() == doctest::Approx(2.0));
            CHECK(grenze->maximum() == doctest::Approx(256.0));
            CHECK_FALSE(grenze->keyboardTracking());
            CHECK(belegt->text() == QStringLiteral("on disk: 1 MB · 1 clip"));
            CHECK(leeren->text() == QStringLiteral("Clear frozen clips"));
            CHECK(grenze->toolTip().contains(QStringLiteral("not part of Export...")));

            // abgebrochen bleibt alles; mit Yes geht es
            leeren->click();
            CHECK(gefragt == QStringList{QStringLiteral("loopFrozenClearQuestion")});
            CHECK(frozenStatus().files == 1);
            antwort = QMessageBox::Yes;
            leeren->click();
            CHECK(frozenStatus().files == 0);
            CHECK(belegt->text() == QStringLiteral("on disk: 0 MB · 0 clips"));

            grenze->setValue(4.0);
            CHECK(QSettings().value(QStringLiteral("loop/frozenMB")).toInt() == 4096);

            // Stufe 30h (FZ5 a D, FZ7 a): die Zeile Freeze hint — Schwelle und Art, gemerkt
            auto* schwelle = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFreezeHint"));
            auto* art = settings.findChild<QComboBox*>(QStringLiteral("loopFreezeHintKind"));
            REQUIRE(schwelle != nullptr);
            REQUIRE(art != nullptr);
            CHECK(schwelle->value() == doctest::Approx(1.0));
            CHECK(schwelle->minimum() == doctest::Approx(0.1));
            CHECK(schwelle->maximum() == doctest::Approx(60.0));
            CHECK(art->count() == 2);
            CHECK(art->currentText() == QStringLiteral("computing work"));
            schwelle->setValue(2.5);
            art->setCurrentIndex(1);
            CHECK(rememberedFreezeHintS() == doctest::Approx(2.5));
            CHECK(rememberedFreezeHintKind() == FreezeHintKind::Waiting);
        }
        {
            SettingsPanel settings(dienste);
            CHECK(settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFrozenLimit"))->value() == doctest::Approx(4.0));
            CHECK(settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFreezeHint"))->value() == doctest::Approx(2.5));
            CHECK(settings.findChild<QComboBox*>(QStringLiteral("loopFreezeHintKind"))->currentText() ==
                  QStringLiteral("waiting time"));
        }
        lumi::ui::setzeDialogBeobachterFuerTests({});
        setFrozenFolderForTests({});
    }

    TEST_CASE("Loop Freeze 30f, FV2 a: die Marke frozen am Clip — Datei, Fassung 12, richten, Abdruck")
    {
        FreezeApp app;
        const InstrumentLookup saiten = instrumentInfo();
        Loop loop = probeLoop();
        const ClipPlace keys{1, 1};
        const QByteArray abdruck = clipFingerprint(loop, keys, kRate, saiten);
        REQUIRE(abdruck.size() == 40);
        const QString marke = QString::fromLatin1(abdruck);

        // die Marke klingt nicht: das Einfrieren aendert den Abdruck nicht (sonst waere ein
        // eingefrorener Clip sofort „veraendert")
        loop.channels[1].clips[0].frozen = marke;
        CHECK(clipFingerprint(loop, keys, kRate, saiten) == abdruck);
        CHECK(clipFingerprint(loop, ClipPlace{1, 4}, kRate, saiten) == clipFingerprint(probeLoop(), ClipPlace{1, 4}, kRate, saiten));

        const auto clipsVon = [](const QJsonObject& json, int kanal) {
            return json.value(QStringLiteral("channels")).toArray().at(kanal).toObject().value(QStringLiteral("clips")).toArray();
        };

        SUBCASE("immer geschrieben, Fassung 13, ohne Verlust gelesen")
        {
            const QJsonObject json = alsJson(loop);
            CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
            const QJsonArray drums = clipsVon(json, 0);
            const QJsonArray tasten = clipsVon(json, 1);
            REQUIRE(drums.size() == 1);
            REQUIRE(tasten.size() == 2);
            CHECK(drums.at(0).toObject().contains(QStringLiteral("frozen")));  // auch leer (Memory „Datei-Felder immer schreiben")
            CHECK(drums.at(0).toObject().value(QStringLiteral("frozen")).toString().isEmpty());
            CHECK(tasten.at(0).toObject().value(QStringLiteral("frozen")).toString() == marke);
            CHECK(tasten.at(1).toObject().contains(QStringLiteral("frozen")));
            CHECK(tasten.at(1).toObject().value(QStringLiteral("frozen")).toString().isEmpty());

            QTemporaryDir ordner;
            REQUIRE(ordner.isValid());
            const QString pfad = ordner.filePath(QStringLiteral("frozen.lvloop"));
            REQUIRE(saveLoop(loop, pfad));
            Loop wieder;
            QStringList bericht;
            REQUIRE(loadLoop(pfad, wieder, &bericht));
            CHECK(bericht.isEmpty());
            CHECK(wieder.channels[1].clips[0].frozen == marke);
            CHECK(wieder == loop);
        }
        SUBCASE("eine Datei der Fassung 12 ohne das Feld: nicht eingefroren")
        {
            QJsonObject alt = alsJson(loop);
            alt[QStringLiteral("version")] = 12;
            QJsonArray kanaele = alt.value(QStringLiteral("channels")).toArray();
            for (int k = 0; k < kanaele.size(); ++k)
            {
                QJsonObject kanal = kanaele.at(k).toObject();
                QJsonArray clips = kanal.value(QStringLiteral("clips")).toArray();
                for (int c = 0; c < clips.size(); ++c)
                {
                    QJsonObject clip = clips.at(c).toObject();
                    clip.remove(QStringLiteral("frozen"));
                    clips.replace(c, clip);
                }
                kanal[QStringLiteral("clips")] = clips;
                kanaele.replace(k, kanal);
            }
            alt[QStringLiteral("channels")] = kanaele;
            Loop gelesen;
            QStringList bericht;
            REQUIRE(fromJson(alt, gelesen, {}, &bericht));
            CHECK(bericht.isEmpty());
            for (const Channel& kanal : gelesen.channels)
                for (const LoopClip& clip : kanal.clips) CHECK(clip.frozen.isEmpty());
        }
        SUBCASE("richten: nur ein Abdruck zaehlt, sonst nicht eingefroren und eine Zeile im Bericht")
        {
            for (const QString& falsch : {QStringLiteral("frozen"), marke.toUpper(), marke.left(39), marke + QLatin1Char('0'),
                                          marke.left(39) + QLatin1Char('g')})
            {
                CAPTURE(falsch.toStdString());
                Loop l = loop;
                l.channels[1].clips[0].frozen = falsch;
                QStringList bericht;
                l.sanitize(&bericht);
                CHECK(l.channels[1].clips[0].frozen.isEmpty());
                CHECK(bericht.contains(QStringLiteral("Frozen mark not valid: ") + falsch));
            }
            Loop richtig = loop;
            QStringList bericht;
            richtig.sanitize(&bericht);
            CHECK(richtig.channels[1].clips[0].frozen == marke);
            CHECK(bericht.isEmpty());
        }
    }
}
