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

#include "TestPaths.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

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

struct ValuesApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

struct Value
{
    std::int64_t frames = 0;
    double peak = 0.0;
    double sum = 0.0;
    std::uint64_t checksum = 0;  ///< FNV-1a ueber die Bytes aller Abtastwerte
};

Value measure(const std::vector<float>& data)
{
    Value value;
    value.frames = static_cast<std::int64_t>(data.size() / 2);
    std::uint64_t sum = 1469598103934665603ull;
    for (const float sampleValue : data)
    {
        value.peak = std::max(value.peak, static_cast<double>(std::abs(sampleValue)));
        value.sum += std::abs(sampleValue);
        unsigned char bytes[sizeof(float)];
        std::memcpy(bytes, &sampleValue, sizeof(float));
        for (const unsigned char byte : bytes)
        {
            sum ^= byte;
            sum *= 1099511628211ull;
        }
    }
    value.checksum = sum;
    return value;
}

/// Je Instrument drei Toene: tief und kurz, in der Mitte, hoch und sehr kurz.
struct Probe
{
    int height;
    int durationMs;
};
constexpr Probe kProbes[] = {{36, 250}, {60, 500}, {81, 120}};

/// Ein Durchlauf eines Loops durch den Klangerzeuger (mit den Effekten der Clips); leer = nicht zu laden.
/// Geplant wie im Programm — mit der Auskunft ueber die Saiten der Instrumente (seit S134; bis dahin
/// ohne, die Saitenplanung aus Stufe 23b fehlte hier). `ohneStrum`: Spread 0 und keine Abweichungen der
/// Akkorde — fuer Hoerproben „vor Strum" (`LUMIVIZ_LOOP_WAV_OHNE_STRUM=1`, Stufe 24b).
/// `durchlaeufe` > 1 rechnet den Loop so oft hintereinander, wie das Programm ihn wiederholt (der
/// Nachklang eines Durchlaufs liegt im naechsten).
std::vector<float> computeLoop(const QString& filePath, bool withoutStrum = false, int passes = 1)
{
    Loop loop;
    if (!loadLoop(filePath, loop)) return {};
    if (withoutStrum)
        for (Pattern& m : loop.pattern)
        {
            m.strum.spreadMs = 0.0;
            m.strokes.clear();
        }
    const InstrumentLookup strings = instrumentInfo();
    const Procedure procedure = plane(loop, kRate, strings);
    // S259 (GS19 a): parallel und ueber die Faelle gemerkt — *Loop Werte* und LV1 a rechnen dieselben Klaenge
    const auto sounds = std::make_shared<const Sounds>(looptest::soundsWithoutEngine(procedure, true));
    SoundGenerator generator;
    generator.setProgram(buildProgram(loop, kRate, sounds, strings));
    const int frames = static_cast<int>(procedure.passFrames) * passes;
    std::vector<float> pass(static_cast<std::size_t>(frames) * 2);
    for (int position = 0; position < frames; position += 441)
        generator.render(pass.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(441, frames - position));
    return pass;
}

using looptest::computeWholePieces;
using looptest::isWholePiece;

// die mitgelieferten Loops nach GS19-1 a (`LoopOhneEngine.hpp`); meldet, was ausgelassen ist
QStringList loopsOfValues()
{
    QStringList omitted;
    QStringList loops = looptest::bundledLoopsToCompute(&omitted);
    if (!omitted.isEmpty())
        MESSAGE("whole pieces skipped (GS19-1 a, LUMIVIZ_GANZE_STUECKE=1 computes them): "
                << omitted.join(QStringLiteral(", ")).toStdString());
    return loops;
}

/// `LUMIVIZ_LOOP_WERTE_NUR=<teil des namens>,...` (S302): nur diese Eintraege rechnen, vergleichen und schreiben — ein neues
/// Instrument oder ein ganzes Stueck allein; die uebrigen Zeilen der Datei bleiben, wie sie sind.
QStringList valuesOnly()
{
    return qEnvironmentVariable("LUMIVIZ_LOOP_WERTE_NUR").split(QLatin1Char(','), Qt::SkipEmptyParts);
}
bool selected(const QString& name)
{
    const QStringList only = valuesOnly();
    return only.isEmpty() || std::any_of(only.begin(), only.end(), [&](const QString& part) { return name.contains(part); });
}

std::map<QString, Value> computeAll()
{
    std::map<QString, Value> all;
    for (const Instrument& instrument : instruments())
    {
        if (!selected(QStringLiteral("inst:%1:").arg(instrument.name))) continue;
        looptest::rememberSamplesWithoutEngine(instrument);  // Sample-Schichten (S123)
        for (const Probe& probe : kProbes)
            all[QStringLiteral("inst:%1:%2:%3").arg(instrument.name).arg(probe.height).arg(probe.durationMs)] =
                measure(renderTone(instrument, probe.height, probe.durationMs, kRate).data);
    }

    // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W1 a, W2 a)
    const QDir root(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
    const QStringList loops = loopsOfValues();
    REQUIRE(loops.size() >= 20);
    for (const QString& filePath : loops)
    {
        if (!selected(QStringLiteral("loop:") + root.relativeFilePath(filePath))) continue;
        Loop loop;
        if (!loadLoop(filePath, loop)) continue;
        // durch den Klangerzeuger: dort sitzen die Effekte der Clips
        all[QStringLiteral("loop:") + root.relativeFilePath(filePath)] = measure(computeLoop(filePath));
    }
    return all;
}

QString valuesFile()
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/loop_werte.txt"));
}

}  // namespace

// Hoerproben (S123): `LUMIVIZ_LOOP_WAV=<datei.lvloop oder Ordner>` rechnet den Loop — oder jeden `.lvloop`
// im Ordner — einmal durch und legt ihn als WAV nach `LUMIVIZ_LOOP_WAV_ZIEL=<Ordner>`. Instrumente als
// Datei neben dem Loop und eigene (`user:`) gehen mit; ohne die Variable prueft der Fall nichts.
// `LUMIVIZ_LOOP_WAV_OHNE_STRUM=1` rechnet ohne Strum (Spread 0, keine Abweichungen der Akkorde).
TEST_CASE("Loop values: a loop as WAV (LUMIVIZ_LOOP_WAV)")
{
    const QString source = qEnvironmentVariable("LUMIVIZ_LOOP_WAV");
    if (source.isEmpty())
    {
        MESSAGE("LUMIVIZ_LOOP_WAV not set — no listening samples");
        return;
    }
    const ValuesApp app;
    const QString target = qEnvironmentVariable("LUMIVIZ_LOOP_WAV_ZIEL");
    REQUIRE_FALSE(target.isEmpty());
    REQUIRE(QDir().mkpath(target));
    QStringList files;
    if (QFileInfo(source).isDir())
        for (const QString& name : QDir(source).entryList({QStringLiteral("*.lvloop")}, QDir::Files, QDir::Name))
            files << QDir(source).filePath(name);
    else
        files << source;
    REQUIRE_FALSE(files.isEmpty());
    const bool withoutStrum = qEnvironmentVariableIntValue("LUMIVIZ_LOOP_WAV_OHNE_STRUM") == 1;
    for (const QString& filePath : files)
    {
        CAPTURE(filePath.toStdString());
        const std::vector<float> pass = computeLoop(filePath, withoutStrum);
        REQUIRE_FALSE(pass.empty());
        const QString wav = QDir(target).filePath(QFileInfo(filePath).completeBaseName() + QStringLiteral(".wav"));
        CHECK(writeWav(wav, pass, kRate));
        MESSAGE(QFileInfo(wav).fileName().toStdString() << ": " << pass.size() / 2 / kRate << " s, largest magnitude "
                                                       << measure(pass).peak);
    }
}

TEST_CASE("Loop values: every bundled instrument and every example computes what is recorded")
{
    const ValuesApp app;
    const std::map<QString, Value> all = computeAll();
    REQUIRE(all.size() > (valuesOnly().isEmpty() ? 150u : 0u));

    const auto readRecorded = [] {
        std::map<QString, Value> values;
        QFile file(valuesFile());
        REQUIRE(file.open(QIODevice::ReadOnly));
        QTextStream in(&file);
        while (!in.atEnd())
        {
            const QString row = in.readLine();
            if (row.startsWith(QLatin1Char('#')) || row.trimmed().isEmpty()) continue;
            const QStringList parts = row.split(QLatin1Char('\t'));
            REQUIRE(parts.size() == 4);
            values[parts[0]] = {parts[1].toLongLong(), parts[2].toDouble(), parts[3].toDouble(), 0};
        }
        return values;
    };

    // --- neu festhalten: nur auf Wunsch; ohne den Schalter bleiben die Zeilen der ganzen Stuecke, wie sie sind
    if (qEnvironmentVariableIntValue("LUMIVIZ_LOOP_WERTE_SCHREIBEN") == 1)
    {
        std::map<QString, Value> write = all;
        if (!computeWholePieces())
            for (const auto& [name, value] : readRecorded())
                if (isWholePiece(name)) write.emplace(name, value);
        if (!valuesOnly().isEmpty())
            for (const auto& [name, value] : readRecorded())
                if (!selected(name)) write.emplace(name, value);
        REQUIRE(QDir().mkpath(QFileInfo(valuesFile()).absolutePath()));
        QFile file(valuesFile());
        REQUIRE(file.open(QIODevice::WriteOnly));
        QTextStream out(&file);
        out << "# Loop: gerechnete Werte, festgehalten von test_LoopWerte.cpp (LUMIVIZ_LOOP_WERTE_SCHREIBEN=1)\n";
        out << "# Eintrag <Tab> Abtastwerte <Tab> groesster Betrag <Tab> Summe der Betraege\n";
        for (const auto& [name, value] : write)
            out << name << '\t' << value.frames << '\t' << QString::number(value.peak, 'g', 9) << '\t'
                << QString::number(value.sum, 'g', 9) << '\n';
        MESSAGE("recorded: " << write.size() << " entries in " << valuesFile().toStdString());
    }

    // --- der Vergleich mit dem Festgehaltenen
    std::map<QString, Value> recorded = readRecorded();
    if (!computeWholePieces())
        for (auto it = recorded.begin(); it != recorded.end();)
            it = isWholePiece(it->first) ? recorded.erase(it) : std::next(it);
    for (auto it = recorded.begin(); it != recorded.end();)
        it = selected(it->first) ? std::next(it) : recorded.erase(it);
    int compared = 0;
    QStringList fresh;
    for (const auto& [name, value] : all)
    {
        const auto old = recorded.find(name);
        if (old == recorded.end())
        {
            fresh << name;
            continue;
        }
        CAPTURE(name.toStdString());
        CHECK(value.frames == old->second.frames);
        CHECK(value.peak == doctest::Approx(old->second.peak).epsilon(0.001));
        CHECK(value.sum == doctest::Approx(old->second.sum).epsilon(0.001));
        ++compared;
    }
    QStringList missing;
    for (const auto& [name, value] : recorded)
        if (all.find(name) == all.end()) missing << name;
    MESSAGE(compared << " entries compared; not recorded: " << fresh.size() << "; recorded but no longer there: "
                       << missing.size());
    if (!fresh.isEmpty()) MESSAGE("not recorded: " << fresh.join(QStringLiteral(", ")).toStdString());
    if (!missing.isEmpty()) MESSAGE("no longer there: " << missing.join(QStringLiteral(", ")).toStdString());
    if (valuesOnly().isEmpty()) CHECK(compared > 150);

    // --- Bit fuer Bit gegen eine eigene Datei: der Beleg fuer einen Umbau, der nichts aendern darf
    if (const QString precision = qEnvironmentVariable("LUMIVIZ_LOOP_WERTE_GENAU"); !precision.isEmpty())
    {
        QFile file(precision);
        if (!file.exists())
        {
            REQUIRE(file.open(QIODevice::WriteOnly));
            QTextStream out(&file);
            for (const auto& [name, value] : all) out << name << '\t' << value.frames << '\t' << value.checksum << '\n';
            MESSAGE("Checksums stored: " << all.size() << " entries in " << precision.toStdString());
        }
        else
        {
            REQUIRE(file.open(QIODevice::ReadOnly));
            QTextStream in(&file);
            int same = 0;
            QStringList different;
            while (!in.atEnd())
            {
                const QStringList parts = in.readLine().split(QLatin1Char('\t'));
                if (parts.size() != 3) continue;
                if (!computeWholePieces() && isWholePiece(parts[0])) continue;
                const auto value = all.find(parts[0]);
                if (value != all.end() && value->second.frames == parts[1].toLongLong() &&
                    value->second.checksum == parts[2].toULongLong())
                    ++same;
                else
                    different << parts[0];
            }
            MESSAGE("Bit for bit the same: " << same << " of " << all.size() << "; different: " << different.size());
            if (!different.isEmpty()) MESSAGE("different: " << different.join(QStringLiteral(", ")).toStdString());
            CHECK(different.isEmpty());
            CHECK(same == static_cast<int>(all.size()));
        }
    }
}

// Wächter LV1 a (Entscheid Patrik S185): kein mitgelieferter Loop kommt über −1 dBFS — der Begrenzer am
// Ausgang (Decke −0,1 dBFS, LL7 a) arbeitet bei keinem, jeder klingt Bit für Bit, wie der Klangerzeuger ihn
// rechnet. Gemessen über zwei Durchläufe (der Nachklang des ersten liegt im zweiten, wie im Programm), ohne
// Begrenzer. Die Gesamtlautstärke der Loops mit Kern steht als gemessene Tafel in
// `asset/loop/loop_lautstaerke.py`: `LUMIVIZ_LOOP_SPITZEN_DATEI=<datei.tsv>` schreibt je Loop die Spitze, dann
// `python asset/loop/loop_lautstaerke.py --messung <datei.tsv>`.
TEST_CASE("Loop peak LV1 a: no bundled loop above -1 dBFS")
{
    const ValuesApp app;
    // Ausnahmen mit Grund; eine Ausnahme braucht den Begrenzer an
    const std::map<QString, const char*> exceptions = {
        {QStringLiteral("modelled_instruments/full/nocturne_demo.lvloop"),
         "NP2 a: Fader +7 dB, der Begrenzer faengt die lauten Stellen"},
    };
    constexpr double kLimitDb = -1.0;
    const QDir root(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
    // S259 (GS-7): `LUMIVIZ_LOOP_SPITZEN_NUR=<teil des pfads>,...` misst nur diese Loops (ein ganzes Stueck allein,
    // auch ohne `LUMIVIZ_GANZE_STUECKE`); ohne die Liste die Loops nach GS19-1 a
    const QStringList only = qEnvironmentVariable("LUMIVIZ_LOOP_SPITZEN_NUR").split(QLatin1Char(','), Qt::SkipEmptyParts);
    QStringList loops = only.isEmpty() ? loopsOfValues() : looptest::bundledLoops();
    REQUIRE(loops.size() >= 20);
    if (!only.isEmpty())
    {
        loops.erase(std::remove_if(loops.begin(), loops.end(),
                                   [&](const QString& p) { return std::none_of(only.begin(), only.end(), [&](const QString& n) { return p.contains(n); }); }),
                    loops.end());
        REQUIRE_FALSE(loops.isEmpty());
    }

    QFile table(qEnvironmentVariable("LUMIVIZ_LOOP_SPITZEN_DATEI"));
    const bool write = !table.fileName().isEmpty();
    QTextStream out;
    if (write)
    {
        REQUIRE(table.open(QIODevice::WriteOnly));
        out.setDevice(&table);
        out << "# Loop <Tab> Spitze in dBFS ueber zwei Durchlaeufe <Tab> Lautstaerke des Loops (test_LoopWerte.cpp)\n";
    }
    int checked = 0;
    double highest = -1000.0;
    QString loudest;
    for (const QString& filePath : loops)
    {
        const QString name = root.relativeFilePath(filePath);
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(filePath, loop));
        const Value value = measure(computeLoop(filePath, false, 2));
        const double db = value.peak > 0.0 ? 20.0 * std::log10(value.peak) : -1000.0;
        if (write) out << name << '\t' << QString::number(db, 'f', 3) << '\t' << QString::number(loop.loudness, 'g', 6) << '\n';
        ++checked;
        if (const auto exception = exceptions.find(name); exception != exceptions.end())
        {
            MESSAGE(name.toStdString() << ": " << db << " dBFS, exception (" << std::string(exception->second) << ")");
            CHECK(loop.limiter);
            continue;
        }
        if (db > highest)
        {
            highest = db;
            loudest = name;
        }
        CHECK(db <= kLimitDb);
    }
    MESSAGE(checked << " loops; highest peak " << highest << " dBFS (" << loudest.toStdString() << ")");
    CHECK(checked == loops.size());
}
