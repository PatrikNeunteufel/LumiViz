/**
 ****************************************************************************************
 * @file   test_LoopValues.cpp
 * @brief  Loop: the computed values of every bundled instrument and
 *         every example loop, recorded (docs/audio/Loop_Konzept.md §4j,
 *         stage 16b — the evidence before a rebuild of the sound generator)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without the audio engine. Per bundled instrument three
 * tones, per bundled loop (what `asset/Asset.cmake` names, not the
 * working files in the folder) one pass through the sound generator (with the
 * effects of the clips). Recorded per entry are the number of
 * samples, the largest magnitude and the sum of the magnitudes — in
 * `werte/loop_werte.txt` next to this file.
 *
 * - Without an environment variable the case compares with the file: the number of
 *   samples exactly, peak and sum to one thousandth (two compilers
 *   do not round the same).
 * - `LUMIVIZ_LOOP_VALUES_WRITE=1` writes the file anew — after an
 *   intended change to the sound or to the bundled files. Whoever adds an
 *   instrument or a loop sees it reported as "not recorded"
 *   until the file has been written anew.
 * - `LUMIVIZ_LOOP_VALUES_EXACT=<file>`: if the file does not exist, the case stores
 *   a checksum over every sample there per entry; if it exists,
 *   it compares bit for bit. This proves a rebuild that must not change
 *   anything: store before, compare after — one file per compiler.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/Recording.hpp"  // writeWav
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
    std::uint64_t checksum = 0;  ///< FNV-1a over the bytes of all samples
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

/// Three tones per instrument: low and short, in the middle, high and very short.
struct Probe
{
    int height;
    int durationMs;
};
constexpr Probe kProbes[] = {{36, 250}, {60, 500}, {81, 120}};

/// One pass of a loop through the sound generator (with the effects of the clips); empty = cannot be loaded.
/// Planned as in the program — with the info about the strings of the instruments (since S134; until then
/// without, the string planning from stage 23b was missing here). `withoutStrum`: Spread 0 and no deviations of the
/// chords — for listening samples "before Strum" (`LUMIVIZ_LOOP_WAV_WITHOUT_STRUM=1`, stage 24b).
/// `passes` > 1 computes the loop that many times in succession, the way the program repeats it (the
/// tail of one pass lies in the next).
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
    // S259 (GS19 a): in parallel and remembered across the cases — *Loop values* and LV1 a compute the same sounds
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

// the bundled loops according to GS19-1 a (`LoopWithoutEngine.hpp`); reports what has been skipped
QStringList loopsOfValues()
{
    QStringList omitted;
    QStringList loops = looptest::bundledLoopsToCompute(&omitted);
    if (!omitted.isEmpty())
        MESSAGE("whole pieces skipped (GS19-1 a, LUMIVIZ_WHOLE_PIECES=1 computes them): "
                << omitted.join(QStringLiteral(", ")).toStdString());
    return loops;
}

/// `LUMIVIZ_LOOP_VALUES_ONLY=<part of the name>,...` (S302): compute, compare and write only these entries — a new
/// instrument or a whole piece alone; the other lines of the file stay as they are.
QStringList valuesOnly()
{
    return qEnvironmentVariable("LUMIVIZ_LOOP_VALUES_ONLY").split(QLatin1Char(','), Qt::SkipEmptyParts);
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
        looptest::rememberSamplesWithoutEngine(instrument);  // sample layers (S123)
        for (const Probe& probe : kProbes)
            all[QStringLiteral("inst:%1:%2:%3").arg(instrument.name).arg(probe.height).arg(probe.durationMs)] =
                measure(renderTone(instrument, probe.height, probe.durationMs, kRate).data);
    }

    // only the bundled ones (asset/Asset.cmake), no working files (S129, W1 a, W2 a)
    const QDir root(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
    const QStringList loops = loopsOfValues();
    REQUIRE(loops.size() >= 20);
    for (const QString& filePath : loops)
    {
        if (!selected(QStringLiteral("loop:") + root.relativeFilePath(filePath))) continue;
        Loop loop;
        if (!loadLoop(filePath, loop)) continue;
        // through the sound generator: that is where the effects of the clips sit
        all[QStringLiteral("loop:") + root.relativeFilePath(filePath)] = measure(computeLoop(filePath));
    }
    return all;
}

QString valuesFile()
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/loop_werte.txt"));
}

}  // namespace

// Listening samples (S123): `LUMIVIZ_LOOP_WAV=<file.lvloop or folder>` computes the loop — or every `.lvloop`
// in the folder — once and stores it as WAV in `LUMIVIZ_LOOP_WAV_TARGET=<folder>`. Instruments as a
// file next to the loop and the user's own (`user:`) are included; without the variable the case checks nothing.
// `LUMIVIZ_LOOP_WAV_WITHOUT_STRUM=1` computes without strum (Spread 0, no deviations of the chords).
TEST_CASE("Loop values: a loop as WAV (LUMIVIZ_LOOP_WAV)")
{
    const QString source = qEnvironmentVariable("LUMIVIZ_LOOP_WAV");
    if (source.isEmpty())
    {
        MESSAGE("LUMIVIZ_LOOP_WAV not set — no listening samples");
        return;
    }
    const ValuesApp app;
    const QString target = qEnvironmentVariable("LUMIVIZ_LOOP_WAV_TARGET");
    REQUIRE_FALSE(target.isEmpty());
    REQUIRE(QDir().mkpath(target));
    QStringList files;
    if (QFileInfo(source).isDir())
        for (const QString& name : QDir(source).entryList({QStringLiteral("*.lvloop")}, QDir::Files, QDir::Name))
            files << QDir(source).filePath(name);
    else
        files << source;
    REQUIRE_FALSE(files.isEmpty());
    const bool withoutStrum = qEnvironmentVariableIntValue("LUMIVIZ_LOOP_WAV_WITHOUT_STRUM") == 1;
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

    // --- record anew: only on request; without the switch the lines of the whole pieces stay as they are
    if (qEnvironmentVariableIntValue("LUMIVIZ_LOOP_VALUES_WRITE") == 1)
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
        out << "# Loop: gerechnete Werte, festgehalten von test_LoopWerte.cpp (LUMIVIZ_LOOP_VALUES_WRITE=1)\n";
        out << "# Eintrag <Tab> Abtastwerte <Tab> groesster Betrag <Tab> Summe der Betraege\n";
        for (const auto& [name, value] : write)
            out << name << '\t' << value.frames << '\t' << QString::number(value.peak, 'g', 9) << '\t'
                << QString::number(value.sum, 'g', 9) << '\n';
        MESSAGE("recorded: " << write.size() << " entries in " << valuesFile().toStdString());
    }

    // --- the comparison with what was recorded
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

    // --- bit for bit against a separate file: the evidence for a rebuild that must not change anything
    if (const QString precision = qEnvironmentVariable("LUMIVIZ_LOOP_VALUES_EXACT"); !precision.isEmpty())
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

// Guard LV1 a (decision Patrik S185): no bundled loop exceeds −1 dBFS — the limiter at the
// output (ceiling −0.1 dBFS, LL7 a) acts on none, every one sounds bit for bit as the sound generator computes
// it. Measured over two passes (the tail of the first lies in the second, as in the program), without
// limiter. The overall volume of the loops with a core stands as a measured table in
// `asset/loop/loop_volume.py`: `LUMIVIZ_LOOP_PEAKS_FILE=<datei.tsv>` writes the peak per loop, then
// `python asset/loop/loop_volume.py --measurement <file.tsv>`.
TEST_CASE("Loop peak LV1 a: no bundled loop above -1 dBFS")
{
    const ValuesApp app;
    // exceptions with a reason; an exception needs the limiter switched on
    const std::map<QString, const char*> exceptions = {
        {QStringLiteral("modelled_instruments/full/nocturne_demo.lvloop"),
         "NP2 a: Fader +7 dB, der Begrenzer faengt die lauten Stellen"},
    };
    constexpr double kLimitDb = -1.0;
    const QDir root(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
    // S259 (GS-7): `LUMIVIZ_LOOP_PEAKS_ONLY=<part of the path>,...` measures only these loops (a whole piece alone,
    // also without `LUMIVIZ_WHOLE_PIECES`); without the list the loops according to GS19-1 a
    const QStringList only = qEnvironmentVariable("LUMIVIZ_LOOP_PEAKS_ONLY").split(QLatin1Char(','), Qt::SkipEmptyParts);
    QStringList loops = only.isEmpty() ? loopsOfValues() : looptest::bundledLoops();
    REQUIRE(loops.size() >= 20);
    if (localInstruments())  // 36-10e: with LUMIVIZ_LOCAL_INSTRUMENTS=1 also those that are only on this computer
        for (const QString& name : QDir(root.filePath(QStringLiteral("local/loops"))).entryList({QStringLiteral("*.lvloop")}, QDir::Files))
            loops << root.filePath(QStringLiteral("local/loops/") + name);
    if (!only.isEmpty())
    {
        loops.erase(std::remove_if(loops.begin(), loops.end(),
                                   [&](const QString& p) { return std::none_of(only.begin(), only.end(), [&](const QString& n) { return p.contains(n); }); }),
                    loops.end());
        REQUIRE_FALSE(loops.isEmpty());
    }

    QFile table(qEnvironmentVariable("LUMIVIZ_LOOP_PEAKS_FILE"));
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
