/**
 ****************************************************************************************
 * @file   test_LoopWerte.cpp
 * @brief  Loop: die gerechneten Werte jedes mitgelieferten Instruments und
 *         jedes Beispiel-Loops, festgehalten (docs/audio/Loop_Konzept.md §4j,
 *         Stufe 16b — der Beleg vor einem Umbau am Klangerzeuger)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine. Je mitgeliefertem Instrument drei
 * Toene, je mitgeliefertem Loop (was `asset/Asset.cmake` nennt, nicht die
 * Arbeitsdateien im Ordner) ein Durchlauf durch den Klangerzeuger (mit den
 * Effekten der Clips). Festgehalten sind je Eintrag die Zahl der
 * Abtastwerte, der groesste Betrag und die Summe der Betraege — in
 * `werte/loop_werte.txt` neben dieser Datei.
 *
 * - Ohne Umgebungsvariable vergleicht der Fall mit der Datei: die Zahl der
 *   Abtastwerte genau, Spitze und Summe auf ein Tausendstel (zwei Compiler
 *   runden nicht gleich).
 * - `LUMIVIZ_LOOP_WERTE_SCHREIBEN=1` schreibt die Datei neu — nach einer
 *   gewollten Aenderung am Klang oder an den mitgelieferten Dateien. Wer ein
 *   Instrument oder einen Loop dazulegt, sieht ihn als „nicht festgehalten“
 *   gemeldet, bis die Datei neu geschrieben ist.
 * - `LUMIVIZ_LOOP_WERTE_GENAU=<datei>`: gibt es die Datei nicht, legt der Fall
 *   dort je Eintrag eine Pruefsumme ueber jeden Abtastwert ab; gibt es sie,
 *   vergleicht er Bit fuer Bit. So belegt man einen Umbau, der nichts aendern
 *   darf: vorher ablegen, nachher vergleichen — je Compiler eine Datei.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopOhneEngine.hpp"
#include "loop/Aufnahme.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/Klangerzeuger.hpp"
#include "loop/Loop.hpp"
#include "loop/Rechenkern.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct WerteApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

struct Wert
{
    std::int64_t frames = 0;
    double spitze = 0.0;
    double summe = 0.0;
    std::uint64_t pruefsumme = 0;  ///< FNV-1a ueber die Bytes aller Abtastwerte
};

Wert messe(const std::vector<float>& daten)
{
    Wert wert;
    wert.frames = static_cast<std::int64_t>(daten.size() / 2);
    std::uint64_t summe = 1469598103934665603ull;
    for (const float abtastwert : daten)
    {
        wert.spitze = std::max(wert.spitze, static_cast<double>(std::abs(abtastwert)));
        wert.summe += std::abs(abtastwert);
        unsigned char bytes[sizeof(float)];
        std::memcpy(bytes, &abtastwert, sizeof(float));
        for (const unsigned char byte : bytes)
        {
            summe ^= byte;
            summe *= 1099511628211ull;
        }
    }
    wert.pruefsumme = summe;
    return wert;
}

/// Je Instrument drei Toene: tief und kurz, in der Mitte, hoch und sehr kurz.
struct Probe
{
    int hoehe;
    int dauerMs;
};
constexpr Probe kProben[] = {{36, 250}, {60, 500}, {81, 120}};

/// Ein Durchlauf eines Loops durch den Klangerzeuger (mit den Effekten der Clips); leer = nicht zu laden.
/// Geplant wie im Programm — mit der Auskunft ueber die Saiten der Instrumente (seit S134; bis dahin
/// ohne, die Saitenplanung aus Stufe 23b fehlte hier). `ohneStrum`: Spread 0 und keine Abweichungen der
/// Akkorde — fuer Hoerproben „vor Strum" (`LUMIVIZ_LOOP_WAV_OHNE_STRUM=1`, Stufe 24b).
/// `durchlaeufe` > 1 rechnet den Loop so oft hintereinander, wie das Programm ihn wiederholt (der
/// Nachklang eines Durchlaufs liegt im naechsten).
std::vector<float> rechneLoop(const QString& pfad, bool ohneStrum = false, int durchlaeufe = 1)
{
    Loop loop;
    if (!ladeLoop(pfad, loop)) return {};
    if (ohneStrum)
        for (Muster& m : loop.muster)
        {
            m.strum.spreadMs = 0.0;
            m.anschlaege.clear();
        }
    const InstrumentVon saiten = instrumentAuskunft();
    const Ablauf ablauf = plane(loop, kRate, saiten);
    // S259 (GS19 a): parallel und ueber die Faelle gemerkt — *Loop Werte* und LV1 a rechnen dieselben Klaenge
    const auto klaenge = std::make_shared<const Klaenge>(looptest::klaengeOhneEngine(ablauf, true));
    Klangerzeuger erzeuger;
    erzeuger.setzeProgramm(baueProgramm(loop, kRate, klaenge, saiten));
    const int frames = static_cast<int>(ablauf.durchlaufFrames) * durchlaeufe;
    std::vector<float> durchlauf(static_cast<std::size_t>(frames) * 2);
    for (int stelle = 0; stelle < frames; stelle += 441)
        erzeuger.render(durchlauf.data() + 2 * static_cast<std::ptrdiff_t>(stelle), std::min(441, frames - stelle));
    return durchlauf;
}

using looptest::ganzeStueckeRechnen;
using looptest::istGanzesStueck;

// die mitgelieferten Loops nach GS19-1 a (`LoopOhneEngine.hpp`); meldet, was ausgelassen ist
QStringList loopsDerWerte()
{
    QStringList ausgelassen;
    QStringList loops = looptest::mitgelieferteLoopsZumRechnen(&ausgelassen);
    if (!ausgelassen.isEmpty())
        MESSAGE("ganze Stuecke ausgelassen (GS19-1 a, LUMIVIZ_GANZE_STUECKE=1 rechnet sie): "
                << ausgelassen.join(QStringLiteral(", ")).toStdString());
    return loops;
}

/// `LUMIVIZ_LOOP_WERTE_NUR=<teil des namens>,...` (S302): nur diese Eintraege rechnen, vergleichen und schreiben — ein neues
/// Instrument oder ein ganzes Stueck allein; die uebrigen Zeilen der Datei bleiben, wie sie sind.
QStringList werteNur()
{
    return qEnvironmentVariable("LUMIVIZ_LOOP_WERTE_NUR").split(QLatin1Char(','), Qt::SkipEmptyParts);
}
bool gewaehlt(const QString& name)
{
    const QStringList nur = werteNur();
    return nur.isEmpty() || std::any_of(nur.begin(), nur.end(), [&](const QString& teil) { return name.contains(teil); });
}

std::map<QString, Wert> rechneAlles()
{
    std::map<QString, Wert> alles;
    for (const Instrument& instrument : instrumente())
    {
        if (!gewaehlt(QStringLiteral("inst:%1:").arg(instrument.name))) continue;
        looptest::merkeSamplesOhneEngine(instrument);  // Sample-Schichten (S123)
        for (const Probe& probe : kProben)
            alles[QStringLiteral("inst:%1:%2:%3").arg(instrument.name).arg(probe.hoehe).arg(probe.dauerMs)] =
                messe(rendereTon(instrument, probe.hoehe, probe.dauerMs, kRate).daten);
    }

    // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W1 a, W2 a)
    const QDir wurzel(looptest::repoWurzel().filePath(QStringLiteral("asset/loop")));
    const QStringList loops = loopsDerWerte();
    REQUIRE(loops.size() >= 20);
    for (const QString& pfad : loops)
    {
        if (!gewaehlt(QStringLiteral("loop:") + wurzel.relativeFilePath(pfad))) continue;
        Loop loop;
        if (!ladeLoop(pfad, loop)) continue;
        // durch den Klangerzeuger: dort sitzen die Effekte der Clips
        alles[QStringLiteral("loop:") + wurzel.relativeFilePath(pfad)] = messe(rechneLoop(pfad));
    }
    return alles;
}

QString werteDatei()
{
    return QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir().filePath(QStringLiteral("werte/loop_werte.txt"));
}

}  // namespace

// Hoerproben (S123): `LUMIVIZ_LOOP_WAV=<datei.lvloop oder Ordner>` rechnet den Loop — oder jeden `.lvloop`
// im Ordner — einmal durch und legt ihn als WAV nach `LUMIVIZ_LOOP_WAV_ZIEL=<Ordner>`. Instrumente als
// Datei neben dem Loop und eigene (`user:`) gehen mit; ohne die Variable prueft der Fall nichts.
// `LUMIVIZ_LOOP_WAV_OHNE_STRUM=1` rechnet ohne Strum (Spread 0, keine Abweichungen der Akkorde).
TEST_CASE("Loop Werte: ein Loop als WAV (LUMIVIZ_LOOP_WAV)")
{
    const QString quelle = qEnvironmentVariable("LUMIVIZ_LOOP_WAV");
    if (quelle.isEmpty())
    {
        MESSAGE("LUMIVIZ_LOOP_WAV nicht gesetzt — keine Hoerproben");
        return;
    }
    const WerteApp app;
    const QString ziel = qEnvironmentVariable("LUMIVIZ_LOOP_WAV_ZIEL");
    REQUIRE_FALSE(ziel.isEmpty());
    REQUIRE(QDir().mkpath(ziel));
    QStringList dateien;
    if (QFileInfo(quelle).isDir())
        for (const QString& name : QDir(quelle).entryList({QStringLiteral("*.lvloop")}, QDir::Files, QDir::Name))
            dateien << QDir(quelle).filePath(name);
    else
        dateien << quelle;
    REQUIRE_FALSE(dateien.isEmpty());
    const bool ohneStrum = qEnvironmentVariableIntValue("LUMIVIZ_LOOP_WAV_OHNE_STRUM") == 1;
    for (const QString& pfad : dateien)
    {
        CAPTURE(pfad.toStdString());
        const std::vector<float> durchlauf = rechneLoop(pfad, ohneStrum);
        REQUIRE_FALSE(durchlauf.empty());
        const QString wav = QDir(ziel).filePath(QFileInfo(pfad).completeBaseName() + QStringLiteral(".wav"));
        CHECK(schreibeWav(wav, durchlauf, kRate));
        MESSAGE(QFileInfo(wav).fileName().toStdString() << ": " << durchlauf.size() / 2 / kRate << " s, groesster Betrag "
                                                       << messe(durchlauf).spitze);
    }
}

TEST_CASE("Loop Werte: jedes mitgelieferte Instrument und jedes Beispiel rechnet, was festgehalten ist")
{
    const WerteApp app;
    const std::map<QString, Wert> alles = rechneAlles();
    REQUIRE(alles.size() > (werteNur().isEmpty() ? 150u : 0u));

    const auto liesFestgehalten = [] {
        std::map<QString, Wert> werte;
        QFile datei(werteDatei());
        REQUIRE(datei.open(QIODevice::ReadOnly));
        QTextStream ein(&datei);
        while (!ein.atEnd())
        {
            const QString zeile = ein.readLine();
            if (zeile.startsWith(QLatin1Char('#')) || zeile.trimmed().isEmpty()) continue;
            const QStringList teile = zeile.split(QLatin1Char('\t'));
            REQUIRE(teile.size() == 4);
            werte[teile[0]] = {teile[1].toLongLong(), teile[2].toDouble(), teile[3].toDouble(), 0};
        }
        return werte;
    };

    // --- neu festhalten: nur auf Wunsch; ohne den Schalter bleiben die Zeilen der ganzen Stuecke, wie sie sind
    if (qEnvironmentVariableIntValue("LUMIVIZ_LOOP_WERTE_SCHREIBEN") == 1)
    {
        std::map<QString, Wert> schreiben = alles;
        if (!ganzeStueckeRechnen())
            for (const auto& [name, wert] : liesFestgehalten())
                if (istGanzesStueck(name)) schreiben.emplace(name, wert);
        if (!werteNur().isEmpty())
            for (const auto& [name, wert] : liesFestgehalten())
                if (!gewaehlt(name)) schreiben.emplace(name, wert);
        REQUIRE(QDir().mkpath(QFileInfo(werteDatei()).absolutePath()));
        QFile datei(werteDatei());
        REQUIRE(datei.open(QIODevice::WriteOnly));
        QTextStream aus(&datei);
        aus << "# Loop: gerechnete Werte, festgehalten von test_LoopWerte.cpp (LUMIVIZ_LOOP_WERTE_SCHREIBEN=1)\n";
        aus << "# Eintrag <Tab> Abtastwerte <Tab> groesster Betrag <Tab> Summe der Betraege\n";
        for (const auto& [name, wert] : schreiben)
            aus << name << '\t' << wert.frames << '\t' << QString::number(wert.spitze, 'g', 9) << '\t'
                << QString::number(wert.summe, 'g', 9) << '\n';
        MESSAGE("festgehalten: " << schreiben.size() << " Eintraege in " << werteDatei().toStdString());
    }

    // --- der Vergleich mit dem Festgehaltenen
    std::map<QString, Wert> festgehalten = liesFestgehalten();
    if (!ganzeStueckeRechnen())
        for (auto it = festgehalten.begin(); it != festgehalten.end();)
            it = istGanzesStueck(it->first) ? festgehalten.erase(it) : std::next(it);
    for (auto it = festgehalten.begin(); it != festgehalten.end();)
        it = gewaehlt(it->first) ? std::next(it) : festgehalten.erase(it);
    int verglichen = 0;
    QStringList neu;
    for (const auto& [name, wert] : alles)
    {
        const auto alt = festgehalten.find(name);
        if (alt == festgehalten.end())
        {
            neu << name;
            continue;
        }
        CAPTURE(name.toStdString());
        CHECK(wert.frames == alt->second.frames);
        CHECK(wert.spitze == doctest::Approx(alt->second.spitze).epsilon(0.001));
        CHECK(wert.summe == doctest::Approx(alt->second.summe).epsilon(0.001));
        ++verglichen;
    }
    QStringList fehlt;
    for (const auto& [name, wert] : festgehalten)
        if (alles.find(name) == alles.end()) fehlt << name;
    MESSAGE(verglichen << " Eintraege verglichen; nicht festgehalten: " << neu.size() << "; festgehalten, aber nicht mehr da: "
                       << fehlt.size());
    if (!neu.isEmpty()) MESSAGE("nicht festgehalten: " << neu.join(QStringLiteral(", ")).toStdString());
    if (!fehlt.isEmpty()) MESSAGE("nicht mehr da: " << fehlt.join(QStringLiteral(", ")).toStdString());
    if (werteNur().isEmpty()) CHECK(verglichen > 150);

    // --- Bit fuer Bit gegen eine eigene Datei: der Beleg fuer einen Umbau, der nichts aendern darf
    if (const QString genau = qEnvironmentVariable("LUMIVIZ_LOOP_WERTE_GENAU"); !genau.isEmpty())
    {
        QFile datei(genau);
        if (!datei.exists())
        {
            REQUIRE(datei.open(QIODevice::WriteOnly));
            QTextStream aus(&datei);
            for (const auto& [name, wert] : alles) aus << name << '\t' << wert.frames << '\t' << wert.pruefsumme << '\n';
            MESSAGE("Pruefsummen abgelegt: " << alles.size() << " Eintraege in " << genau.toStdString());
        }
        else
        {
            REQUIRE(datei.open(QIODevice::ReadOnly));
            QTextStream ein(&datei);
            int gleich = 0;
            QStringList anders;
            while (!ein.atEnd())
            {
                const QStringList teile = ein.readLine().split(QLatin1Char('\t'));
                if (teile.size() != 3) continue;
                if (!ganzeStueckeRechnen() && istGanzesStueck(teile[0])) continue;
                const auto wert = alles.find(teile[0]);
                if (wert != alles.end() && wert->second.frames == teile[1].toLongLong() &&
                    wert->second.pruefsumme == teile[2].toULongLong())
                    ++gleich;
                else
                    anders << teile[0];
            }
            MESSAGE("Bit fuer Bit gleich: " << gleich << " von " << alles.size() << "; anders: " << anders.size());
            if (!anders.isEmpty()) MESSAGE("anders: " << anders.join(QStringLiteral(", ")).toStdString());
            CHECK(anders.isEmpty());
            CHECK(gleich == static_cast<int>(alles.size()));
        }
    }
}

// Wächter LV1 a (Entscheid Patrik S185): kein mitgelieferter Loop kommt über −1 dBFS — der Begrenzer am
// Ausgang (Decke −0,1 dBFS, LL7 a) arbeitet bei keinem, jeder klingt Bit für Bit, wie der Klangerzeuger ihn
// rechnet. Gemessen über zwei Durchläufe (der Nachklang des ersten liegt im zweiten, wie im Programm), ohne
// Begrenzer. Die Gesamtlautstärke der Loops mit Kern steht als gemessene Tafel in
// `asset/loop/loop_lautstaerke.py`: `LUMIVIZ_LOOP_SPITZEN_DATEI=<datei.tsv>` schreibt je Loop die Spitze, dann
// `python asset/loop/loop_lautstaerke.py --messung <datei.tsv>`.
TEST_CASE("Loop Spitze LV1 a: kein mitgelieferter Loop ueber -1 dBFS")
{
    const WerteApp app;
    // Ausnahmen mit Grund; eine Ausnahme braucht den Begrenzer an
    const std::map<QString, const char*> ausnahmen = {
        {QStringLiteral("modelled_instruments/full/nocturne_demo.lvloop"),
         "NP2 a: Fader +7 dB, der Begrenzer faengt die lauten Stellen"},
    };
    constexpr double kGrenzeDb = -1.0;
    const QDir wurzel(looptest::repoWurzel().filePath(QStringLiteral("asset/loop")));
    // S259 (GS-7): `LUMIVIZ_LOOP_SPITZEN_NUR=<teil des pfads>,...` misst nur diese Loops (ein ganzes Stueck allein,
    // auch ohne `LUMIVIZ_GANZE_STUECKE`); ohne die Liste die Loops nach GS19-1 a
    const QStringList nur = qEnvironmentVariable("LUMIVIZ_LOOP_SPITZEN_NUR").split(QLatin1Char(','), Qt::SkipEmptyParts);
    QStringList loops = nur.isEmpty() ? loopsDerWerte() : looptest::mitgelieferteLoops();
    REQUIRE(loops.size() >= 20);
    if (!nur.isEmpty())
    {
        loops.erase(std::remove_if(loops.begin(), loops.end(),
                                   [&](const QString& p) { return std::none_of(nur.begin(), nur.end(), [&](const QString& n) { return p.contains(n); }); }),
                    loops.end());
        REQUIRE_FALSE(loops.isEmpty());
    }

    QFile tafel(qEnvironmentVariable("LUMIVIZ_LOOP_SPITZEN_DATEI"));
    const bool schreiben = !tafel.fileName().isEmpty();
    QTextStream aus;
    if (schreiben)
    {
        REQUIRE(tafel.open(QIODevice::WriteOnly));
        aus.setDevice(&tafel);
        aus << "# Loop <Tab> Spitze in dBFS ueber zwei Durchlaeufe <Tab> Lautstaerke des Loops (test_LoopWerte.cpp)\n";
    }
    int geprueft = 0;
    double hoechste = -1000.0;
    QString lautester;
    for (const QString& pfad : loops)
    {
        const QString name = wurzel.relativeFilePath(pfad);
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(ladeLoop(pfad, loop));
        const Wert wert = messe(rechneLoop(pfad, false, 2));
        const double db = wert.spitze > 0.0 ? 20.0 * std::log10(wert.spitze) : -1000.0;
        if (schreiben) aus << name << '\t' << QString::number(db, 'f', 3) << '\t' << QString::number(loop.laut, 'g', 6) << '\n';
        ++geprueft;
        if (const auto ausnahme = ausnahmen.find(name); ausnahme != ausnahmen.end())
        {
            MESSAGE(name.toStdString() << ": " << db << " dBFS, Ausnahme (" << std::string(ausnahme->second) << ")");
            CHECK(loop.limiter);
            continue;
        }
        if (db > hoechste)
        {
            hoechste = db;
            lautester = name;
        }
        CHECK(db <= kGrenzeDb);
    }
    MESSAGE(geprueft << " Loops; hoechste Spitze " << hoechste << " dBFS (" << lautester.toStdString() << ")");
    CHECK(geprueft == loops.size());
}
