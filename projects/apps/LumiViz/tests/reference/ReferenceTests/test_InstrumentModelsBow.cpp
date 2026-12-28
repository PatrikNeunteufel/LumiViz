/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBow.cpp
 * @brief  Stage 36-7: the core `bowedString` — table, friction, the tuned way of the strength, the guard "one slip per
 *         period", fingerprints and the measurement case
 *         (docs/audio/Instrumente_IC_Konzept.md stage 36-7)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound.
 *
 * - The tuned way per instrument is in `werte/bow_path.json` (as in `coreParams`: `bodyChecksum`, `bowPath`). Writer
 *   `LUMIVIZ_BOW_PATH_WRITE=<preset>[:<step>],…` or `all` with `LUMIVIZ_BOW_PATH_FILE=<file>` for another file; a step above 1
 *   tunes every n-th key. `LUMIVIZ_BOW_TUNE_FORCES=<pp>,…,<ff>` (force over the least one) and `LUMIVIZ_BOW_TUNE_DISTANCES=…`
 *   (string length over distance) tune another way, `LUMIVIZ_BOW_TUNE_LIMIT=<factor>` with another greatest force, for
 *   comparing options.
 * - The double bass has no body in the repo (BO16 a): `LUMIVIZ_EXTRA_BODIES=<folder>` names the folder of
 *   `double_bass.lvinstbody`; without it the cases skip the instrument and say so. Everything computed with that body
 *   (tuned way, known deviations, fingerprints) lies beside it in files of the same names, not in the repo.
 * - `LUMIVIZ_BOW_FORCES=<pp>,<p>,<mf>,<f>,<ff>` and `LUMIVIZ_BOW_DISTANCES=…` multiply the tuned way: for comparing
 *   options in the measurement case and the guard, never for a reference file.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BowTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/bow/BowCore.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/CoreFile.hpp"
#include "loop/Soundboard.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace lumi::core_models;
namespace kb = lumi::core_models::bow;

namespace
{

/// A file with reference values: in the repo, for the double bass beside its body (BO16 a).
QString referenceFile(const char* name, const std::string& preset)
{
    if (preset == "double_bass") return QDir(qEnvironmentVariable("LUMIVIZ_EXTRA_BODIES")).absoluteFilePath(QString::fromLatin1(name));
    return QString::fromStdString((testpaths::folder() / "werte" / name).string());
}

QString pathFile(const std::string& preset)
{
    const QString other = qEnvironmentVariable("LUMIVIZ_BOW_PATH_FILE");
    return other.isEmpty() ? referenceFile("bow_path.json", preset) : other;
}

/// The body each instrument is tuned with.
std::shared_ptr<const lumi::loop::SoundboardInSound> bodyOf(const std::string& preset)
{
    if (preset == "violin") return lumi::loop::soundboardOf(QStringLiteral("lib:violin_stoppani"));
    if (preset != "double_bass") return lumi::loop::soundboardOf(QStringLiteral("lib:") + QString::fromStdString(preset));
    const QString extra = qEnvironmentVariable("LUMIVIZ_EXTRA_BODIES");
    if (extra.isEmpty()) return nullptr;
    const QDir folder = QFileInfo(lumi::loop::soundboardFile(QStringLiteral("lib:cello"))).dir();
    return lumi::loop::soundboardOf(QStringLiteral("lib:") + folder.relativeFilePath(QDir(extra).absoluteFilePath(QStringLiteral("double_bass"))));
}

/// The table with only the tuned values: what `werte/bow_path.json` carries.
ParameterTable tunedTable()
{
    ParameterTable t = kb::coreType().table;
    std::erase_if(t.values, [](const ParameterSpec& a) { return a.name != kb::kBowPath && a.name != kb::kBodyChecksum; });
    return t;
}

QJsonObject readPaths(const std::string& preset)
{
    QFile f(pathFile(preset));
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject{};
}

double seconds(std::chrono::steady_clock::time_point from) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); }

}  // namespace

TEST_CASE("InstrumentModels 36-7 bowedString: core in the factory, table and values")
{
    const CoreType* type = cores().type(kb::kCoreName);
    REQUIRE(type != nullptr);
    CHECK(checkTable(type->table).empty());
    CHECK(type->info.bridgeInJob);
    CHECK(type->info.continuousExcitation);
    CHECK(type->info.fixedRate == 48000.0);
    REQUIRE(kb::templates().size() == 4);
    for (const kb::Preset& p : kb::templates())
    {
        CAPTURE(p.name);
        const Values w = kb::valuesOf(p);
        CHECK(kb::valuesFrom(kb::performanceFrom(w)) == w);
        CHECK(p.performance.strings.size() == 4);
        CHECK(p.performance.noteMin == p.performance.strings.front().openKey);
        // the highest string that can play the note; an open string gives way to a stopped one when the note shakes
        const int open = p.performance.strings[1].openKey;
        CHECK(kb::stringFor(p.performance, open) == 1);
        CHECK(kb::stringFor(p.performance, open, -1, true) == 0);
        CHECK(kb::stringFor(p.performance, open, 0) == 0);
        CHECK(kb::stringFor(p.performance, p.performance.noteMin, -1, true) == 0);
        CHECK(kb::stringFor(p.performance, p.performance.noteMax + 1) == -1);
    }
}

TEST_CASE("InstrumentModels 36-7 bowedString: write the tuned way")
{
    const QString wanted = qEnvironmentVariable("LUMIVIZ_BOW_PATH_WRITE");
    if (wanted.isEmpty())
    {
        MESSAGE("LUMIVIZ_BOW_PATH_WRITE=<preset>[:<step>],… or all tunes and writes werte/bow_path.json");
        return;
    }
    const QStringList ratios = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_FORCES").split(QLatin1Char(','));
    const QStringList distances = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_DISTANCES").split(QLatin1Char(','));
    const double limit = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_LIMIT", QStringLiteral("1")).toDouble();
    for (kb::Preset p : kb::templates())
    {
        p.performance.forceLimit *= limit;
        for (std::size_t k = 0; k < kb::kStrengths; ++k)
        {
            if (ratios.size() == static_cast<qsizetype>(kb::kStrengths)) p.performance.forceOverLeast[k] = ratios[static_cast<qsizetype>(k)].toDouble();
            if (distances.size() == static_cast<qsizetype>(kb::kStrengths)) p.performance.distance[k] = 1.0 / distances[static_cast<qsizetype>(k)].toDouble();
        }
        int step = 0;
        for (const QString& w : wanted.split(QLatin1Char(',')))
            if (const QStringList parts = w.split(QLatin1Char(':')); parts[0] == QLatin1String("all") || parts[0].toStdString() == p.name)
                step = parts.size() > 1 ? parts[1].toInt() : 1;
        if (step <= 0) continue;
        const auto body = bodyOf(p.name);
        REQUIRE_MESSAGE(body != nullptr, p.name, ": body missing (LUMIVIZ_EXTRA_BODIES)");
        const auto from = std::chrono::steady_clock::now();
        const std::vector<lumi::measure::TunedKey> keys = lumi::measure::tuneBowKeys(p.performance, body->bridge.get(), step);
        kb::BowPerformance s = p.performance;
        s.bodyChecksum = kb::bodyChecksum(s, body->bridge.get());
        s.path = lumi::measure::pathsFrom(keys, s.strings.size());
        const double took = seconds(from);
        static const char* names[] = {"pp", "p", "mf", "f", "ff"};
        std::fprintf(stderr, "\n%s: %d keys in %.0f s\n", p.name.c_str(), static_cast<int>(keys.size()), took);
        for (std::size_t k = 0; k < kb::kStrengths; ++k)
        {
            int holds = 0, speaks = 0;
            std::string silent;
            for (const auto& t : keys)
            {
                holds += t.holds[k], speaks += t.speaks[k];
                if (!t.speaks[k] || !t.joined[k]) silent += " " + std::to_string(t.string) + "/" + std::to_string(t.note) + (!t.holds[k] ? "!" : t.speaks[k] ? "~" : "");
            }
            std::fprintf(stderr, "  %-2s holds %d, speaks %d; not:%s\n", names[k], holds, speaks, silent.c_str());
        }
        std::vector<double> loud, range;
        for (const auto& t : keys) loud.push_back(t.loudest), range.push_back(-t.level[0]);
        std::sort(loud.begin(), loud.end()), std::sort(range.begin(), range.end());
        std::fprintf(stderr, "  ff v/beta: least %.1f, median %.1f; pp to ff: 10 %% %.1f, median %.1f, 90 %% %.1f LU\n", loud.front(), loud[loud.size() / 2],
                     range[range.size() / 10], range[range.size() / 2], range[range.size() * 9 / 10]);
        QJsonObject all = readPaths(p.name);
        QJsonObject instruments = all.value(QStringLiteral("instruments")).toObject();
        instruments[QString::fromStdString(p.name)] = lumi::loop::valuesToJson(tunedTable(), kb::valuesFrom(s));
        all[QStringLiteral("instruments")] = instruments;
        QSaveFile f(pathFile(p.name));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(all).toJson(QJsonDocument::Indented));
        REQUIRE(f.commit());
    }
}

namespace
{

/// An instrument of the core with its tuned way from `werte/bow_path.json` and its body.
struct Player
{
    std::string name;
    kb::BowPerformance performance;
    std::shared_ptr<const lumi::loop::SoundboardInSound> body;
    std::shared_ptr<const ToneCore> core;
};

std::vector<Player> players()
{
    static const std::vector<Player> all = [] {
        std::vector<Player> v;
        for (const kb::Preset& p : kb::templates())
        {
            const auto body = bodyOf(p.name);
            if (body == nullptr)
            {
                MESSAGE(p.name, " skipped: its body is not in the repo (BO16 a), LUMIVIZ_EXTRA_BODIES names the folder");
                continue;
            }
            const QJsonObject o = readPaths(p.name).value(QStringLiteral("instruments")).toObject().value(QString::fromStdString(p.name)).toObject();
            REQUIRE_MESSAGE(!o.isEmpty(), p.name, " missing in werte/bow_path.json");
            Values w = kb::valuesOf(p);
            const Values tuned = lumi::loop::valuesFromJson(tunedTable(), o);
            for (const auto& [name, value] : tuned.fields) w.set(name, value);
            kb::BowPerformance s = kb::performanceFrom(w);
            const QStringList forces = qEnvironmentVariable("LUMIVIZ_BOW_FORCES").split(QLatin1Char(','));
            const QStringList distances = qEnvironmentVariable("LUMIVIZ_BOW_DISTANCES").split(QLatin1Char(','));
            for (kb::StringPath& path : s.path)
                for (std::size_t k = 0; k < kb::kStrengths; ++k)
                {
                    if (forces.size() == static_cast<qsizetype>(kb::kStrengths))
                        for (NoteValue& n : path.force[k].points) n.value = std::min(n.value * forces[static_cast<qsizetype>(k)].toDouble(), s.forceLimit);
                    if (distances.size() == static_cast<qsizetype>(kb::kStrengths))
                        for (NoteValue& n : path.distance[k].points) n.value *= distances[static_cast<qsizetype>(k)].toDouble();
                }
            if (forces.size() > 1 || distances.size() > 1) w = kb::valuesFrom(s);
            Player x;
            x.name = p.name;
            x.body = body;
            std::vector<std::string> errors;
            x.core = cores().create(kb::kCoreName, w, &errors);
            REQUIRE_MESSAGE(x.core != nullptr, (errors.empty() ? std::string() : errors.front()));
            x.performance = kb::performanceFrom(w);
            v.push_back(std::move(x));
        }
        return v;
    }();
    return all;
}

/// The lines of a reference file for the instruments that are played, without its head.
std::vector<std::string> readLines(const char* name)
{
    std::vector<std::string> v;
    for (const Player& p : players())
    {
        std::ifstream in(referenceFile(name, p.name).toStdString());
        REQUIRE_MESSAGE(in.good(), referenceFile(name, p.name).toStdString());
        for (std::string line; std::getline(in, line);)
            if (line.starts_with(p.name + " ")) v.push_back(line);
    }
    return v;
}

/// Writes the lines that begin with the name of an instrument, into the repo and beside the body of the double bass.
void writeLines(const char* name, const char* head, const std::vector<std::string>& lines)
{
    std::vector<QString> files;
    for (const Player& p : players())
        if (const QString file = referenceFile(name, p.name); std::find(files.begin(), files.end(), file) == files.end()) files.push_back(file);
    for (const QString& file : files)
    {
        std::ofstream out(file.toStdString(), std::ios::binary);
        out << head;
        for (const Player& p : players())
            if (referenceFile(name, p.name) == file)
                for (const std::string& l : lines)
                    if (l.starts_with(p.name + " ")) out << l << "\n";
    }
}

double hzOf(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

ToneJob noteOn(const Player& p, int string, int note, int level, double holdS, double rate = kb::kBowRate)
{
    const auto hold = static_cast<Frames>(holdS * rate);
    ToneJob job = singleNote(note, hzOf(note), level, hold, hold, rate);
    job.notes.front().stringIndex = string;
    job.bridge = p.body->bridge;
    return job;
}

/// Every key the way was tuned for: string and note; `LUMIVIZ_BOW_STEP=<n>` takes every n-th.
std::vector<std::pair<int, int>> places(const Player& p)
{
    std::vector<std::pair<int, int>> v;
    for (std::size_t s = 0; s < p.performance.path.size(); ++s)
        for (const NoteValue& n : p.performance.path[s].loudest.points) v.emplace_back(static_cast<int>(s), n.note);
    const std::size_t step = static_cast<std::size_t>(std::max(1, qEnvironmentVariableIntValue("LUMIVIZ_BOW_STEP")));
    for (std::size_t i = 0; i * step < v.size(); ++i) v[i] = v[i * step];
    v.resize((v.size() + step - 1) / step);
    return v;
}

/// The core without the bow change: a bow that is long enough.
std::shared_ptr<const ToneCore> withLongBow(const Player& p)
{
    kb::BowPerformance s = p.performance;
    s.bowLength = 100.0;
    return std::make_shared<const kb::BowCore>(s);
}

struct Played
{
    double one = 0.0;    ///< share of the second half with one slip per period
    double level = 0.0;  ///< bridge force against an ideal Helmholtz motion of this strength, dB
    double tone = -1.0;  ///< until the pitch stands, s
    std::vector<double> slips, changes;
};

Played play(const Player& p, const ToneCore& core, const ToneJob& job)
{
    std::vector<BridgeForce> forces;
    InnerQuantities inner;
    inner.requested = {std::string(kb::kInnerSlips), std::string(kb::kInnerChanges)};
    core.computeAtBridge(job, forces, &inner);
    Played r;
    REQUIRE(inner.result.size() == 2);
    r.slips = inner.result[0].values;
    r.changes = inner.result[1].values;
    const double hz = job.notes.front().hz, length = static_cast<double>(job.frames) / job.rate;
    r.one = lumi::measure::oneSlipPerPeriod(r.slips, hz, 0.5 * length, length);
    const std::vector<double> force(forces.front().force.begin(), forces.front().force.end());
    double mean = 0.0, square = 0.0;
    const std::size_t half = force.size() / 2;
    for (std::size_t i = half; i < force.size(); ++i) mean += force[i];
    mean /= static_cast<double>(force.size() - half);
    for (std::size_t i = half; i < force.size(); ++i) square += (force[i] - mean) * (force[i] - mean);
    const kb::BowStroke stroke = kb::strokeFrom(p.performance, job);
    const kb::BowPoint point = stroke.path.at(stroke.start.strength);
    const auto& s = p.performance.strings[static_cast<std::size_t>(stroke.string)].values;
    const double ideal = std::sqrt(s.tension * s.mass) * point.speed / point.distance / std::sqrt(12.0) * stroke.start.level / p.performance.outputReference;
    r.level = 10.0 * std::log10(square / static_cast<double>(force.size() - half) / (ideal * ideal) + 1e-20);
    r.tone = lumi::measure::timeToPitch(force, job.rate, hz, 0.5 * length);
    return r;
}

constexpr int kLevels[] = {0, -4, -8, -12, -16, -20};

}  // namespace

TEST_CASE("InstrumentModels 36-7 rosin: steady sliding, sticking and lifting")
{
    const kb::FrictionValues f;
    const auto steady = std::make_shared<const kb::SteadyFriction>(f);
    double slope = 0.0;
    CHECK(steady->at(0.0, slope) == doctest::Approx(f.muStatic).epsilon(1e-3));
    CHECK(slope < 0.0);
    CHECK(steady->at(1e9, slope) == doctest::Approx(f.muDynamic).epsilon(1e-2));
    // a string that does not give way: the force settles on the steady friction of its speed
    for (const double normal : {0.2, 1.0, 5.0})
        for (const double v : {0.05, 0.3, 1.0})
        {
            CAPTURE(normal);
            CAPTURE(v);
            kb::ThermalFriction friction(f, steady, 48000.0);
            double force = 0.0;
            for (int i = 0; i < 48000; ++i) force = friction.step(v, 0.0, 0.0, normal);
            // heat in = heat out, and the friction of the temperature that comes of it (Eq. (11), (18))
            const double conductance = f.heatByMotion * std::sqrt(v / (normal / f.hairWidth)) + f.heatLoss;
            CHECK(friction.temperature() * conductance == doctest::Approx(force / normal * v).epsilon(1e-3));
            const double s = std::pow(friction.temperature() / f.softening, 2.0);
            CHECK(force / normal == doctest::Approx((f.muStatic + f.muDynamic * f.shearFloor * s) / (1.0 + s)).epsilon(1e-3));
            CHECK(steady->at(v / conductance, slope) * (1.0 + f.shearFloor * s) / (1.0 + s) == doctest::Approx(force / normal).epsilon(1e-3));
            CHECK(friction.relative() == doctest::Approx(v).epsilon(1e-6));
            // the bow comes back as new
            CHECK(friction.step(v, 0.0, 0.0, 0.0) == 0.0);
            CHECK(friction.temperature() == 0.0);
        }
    // a light string sticks: it moves with the bow
    kb::ThermalFriction friction(f, steady, 48000.0);
    for (int i = 0; i < 4800; ++i) (void)friction.step(0.1, 0.0, 1.0, 1.0);
    CHECK(std::abs(friction.relative()) < 1e-3);
}

TEST_CASE("InstrumentModels 36-7 bowedString: in pieces, silent before the note, body and lanes")
{
    const std::vector<Player> all = players();
    const Player& p = all.front();
    ToneJob job = noteOn(p, -1, 69, 0, 0.5);
    job.notes.front().start += 1000, job.notes.front().end += 1000;
    job.frames = 40000;
    std::vector<BridgeForce> whole;
    p.core->computeAtBridge(job, whole);
    REQUIRE(whole.size() == 1);
    CHECK(whole[0].key == 69);  // the open A string
    CHECK(std::all_of(whole[0].force.begin(), whole[0].force.begin() + 1000, [](float x) { return x == 0.0f; }));
    const auto run = p.core->beginAtBridge(job);
    std::vector<float> pieces;
    for (const Frames n : {7, 5000, 12345, 22648})
    {
        std::vector<BridgeForce> piece;
        run->advance(n, piece);
        pieces.insert(pieces.end(), piece[0].force.begin(), piece[0].force.end());
    }
    CHECK(pieces == whole[0].force);
    // a lane that says what holds without it changes no bit
    ToneJob same = job;
    for (const auto& [name, value] : {std::pair{lane::kExpression, 1.0}, {lane::kPitch, 0.0}, {lane::kVibrato, 0.0}})
        same.lanes.push_back({std::string(name), {{0, value}}});
    std::vector<BridgeForce> again;
    p.core->computeAtBridge(same, again);
    CHECK(again[0].force == whole[0].force);
    // vibrato takes the note to the D string
    same.lanes.back().points[0].value = 15.0;
    p.core->computeAtBridge(same, again);
    CHECK(again[0].key == 62);
    // a seed changes the tone, the same seed gives the same one
    ToneJob seeded = noteOn(p, -1, 71, -8, 0.5);
    std::vector<BridgeForce> a, b, c;
    p.core->computeAtBridge(seeded, a);
    seeded.seed = 7;
    p.core->computeAtBridge(seeded, b);
    p.core->computeAtBridge(seeded, c);
    CHECK(b[0].force != a[0].force);
    CHECK(b[0].force == c[0].force);
    // the tail ends
    const Frames tail = p.core->tail(job, 48000 * 30);
    CHECK(tail > 2400);
    CHECK(tail < 48000 * 30);
}

TEST_CASE("InstrumentModels 36-7 bowedString: the tuned way belongs to the body")
{
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        CHECK(p.performance.bodyChecksum == kb::bodyChecksum(p.performance, p.body->bridge.get()));
        CHECK(p.performance.bodyChecksum != 0);
        // another body makes it stale
        Values w = kb::valuesFrom(p.performance);
        w.rememberFingerprint(std::string(kb::kBowPath), inputsFingerprint(kb::coreType().table, w, kb::kBowPath));
        CHECK(lumi::measure::staleValues(cores(), kb::kCoreName, w).empty());
        kb::setBody(w, nullptr);
        CHECK(lumi::measure::staleValues(cores(), kb::kCoreName, w) == std::vector<std::string>{std::string(kb::kBowPath)});
        // the tuner refuses a body the values do not name
        const auto report = lumi::measure::tuneAndNormalize(cores(), lumi::measure::tuners(), kb::kCoreName, w, false, false, nullptr, p.body->bridge.get());
        CHECK(report.tuned.empty());
        CHECK_FALSE(report.errorText.empty());
        for (const kb::StringPath& path : p.performance.path)
            for (const NoteValue& n : path.loudest.points)
            {
                const auto level = [&](std::size_t k) { return valueAtNote(path.level[k], n.note, Scale::Linear); };
                CHECK(level(0) < level(1));
                CHECK(level(1) < level(2));
                CHECK(level(2) < level(3));
                CHECK(level(3) < 0.0);
            }
    }
}

TEST_CASE("InstrumentModels 36-7 bowedString: the tuner tunes with the body, the same way again, and stops on the signal")
{
    const Player p = players().front();
    // one key anew gives what stands in the file
    const auto steady = std::make_shared<const kb::SteadyFriction>(p.performance.friction);
    const auto [string, note] = places(p)[places(p).size() / 2];
    const lumi::measure::TunedKey key = lumi::measure::tuneBowKey(p.performance, steady, string, note, p.body->bridge.get());
    const kb::StringPath& path = p.performance.path[static_cast<std::size_t>(string)];
    CHECK(key.loudest == doctest::Approx(valueAtNote(path.loudest, note, Scale::Logarithmic)).epsilon(1e-6));
    for (std::size_t k = 0; k < kb::kStrengths; ++k)
    {
        CHECK(key.holds[k]);
        CHECK(key.point[k].force == doctest::Approx(valueAtNote(path.force[k], note, Scale::Logarithmic)).epsilon(1e-6));
        if (k + 1 < kb::kStrengths) CHECK(key.level[k] == doctest::Approx(valueAtNote(path.level[k], note, Scale::Linear)).epsilon(0.02));
    }
    // the whole instrument through the way of the program, stopped after a second: the values stay
    Values w = kb::valuesFrom(p.performance);
    kb::setBody(w, p.body->bridge.get());
    const Values before = w;
    std::atomic<bool> signal{false};
    lumi::measure::TuningReport report;
    std::thread worker([&] { report = lumi::measure::tuneAndNormalize(cores(), lumi::measure::tuners(), kb::kCoreName, w, true, true, &signal, p.body->bridge.get()); });
    std::this_thread::sleep_for(std::chrono::seconds(1));
    signal = true;
    const auto from = std::chrono::steady_clock::now();
    worker.join();
    CHECK(seconds(from) < 10.0);
    CHECK(report.cancelled);
    CHECK(w == before);
}

TEST_CASE("InstrumentModels 36-7 bowedString guard: one slip per period at every key")
{
    // every key of every string at the levels the app plays, also between the tuned strengths. What does not hold stands in
    // `werte/bow_known.txt`; a new one is an error, and so is one that holds again.
    const bool writes = qEnvironmentVariableIsSet("LUMIVIZ_BOW_KNOWN_WRITE");
    std::vector<std::string> known, found;
    if (!writes) known = readLines("bow_known.txt");
    for (const Player& p : players())
    {
        const auto core = withLongBow(p);
        const auto at = places(p);
        constexpr std::size_t n = std::size(kLevels);
        std::vector<Played> r(at.size() * n);
        parallelPer(r.size(), [&](std::size_t i) {
            const auto [string, note] = at[i / n];
            r[i] = play(p, *core, noteOn(p, string, note, kLevels[i % n], std::clamp(150.0 / hzOf(note), 1.0, 3.0)));
        });
        int holds = 0, speaks = 0;
        for (std::size_t i = 0; i < r.size(); ++i)
        {
            const auto [string, note] = at[i / n];
            const bool good = r[i].one > 0.9 && r[i].level > -20.0;
            const bool inTime = good && r[i].tone >= 0.0 && r[i].tone <= lumi::measure::longestAttack(hzOf(note));
            holds += good, speaks += inTime;
            if (!good) found.push_back(p.name + " " + std::to_string(string) + " " + std::to_string(note) + " " + std::to_string(kLevels[i % n]));
        }
        std::fprintf(stderr, "%s: %d of %d hold, %d speak in time\n", p.name.c_str(), holds, static_cast<int>(r.size()), speaks);
        // BO4 a: the pitch stands in time at 85 % of the notes
        CHECK_MESSAGE(speaks >= 0.85 * static_cast<double>(r.size()), p.name);
    }
    if (writes)
    {
        writeLines("bow_known.txt",
                   "# 36-7: notes of the core bowedString that do not slip once per period (instrument, string from the lowest, key, level in dB)\n"
                   "# written by test_InstrumentModelsBow.cpp with LUMIVIZ_BOW_KNOWN_WRITE=1\n",
                   found);
        return;
    }
    for (const std::string& f : found) CHECK_MESSAGE(std::find(known.begin(), known.end(), f) != known.end(), "new: ", f);
    for (const std::string& k : known) CHECK_MESSAGE(std::find(found.begin(), found.end(), k) != found.end(), "holds again: ", k);
}

TEST_CASE("InstrumentModels 36-7 bowedString: the bow change")
{
    for (const Player& p : players())
    {
        // a third of the keys, long enough for one change with the bow of the instrument
        auto at = places(p);
        std::vector<std::pair<int, int>> some;
        for (std::size_t i = 0; i < at.size(); i += 3) some.push_back(at[i]);
        std::vector<Played> r(some.size());
        std::vector<double> length(some.size());
        parallelPer(r.size(), [&](std::size_t i) {
            const auto [string, note] = some[i];
            ToneJob job = noteOn(p, string, note, -8, 1.0);
            const kb::BowStroke stroke = kb::strokeFrom(p.performance, job);
            length[i] = 1.2 * p.performance.bowLength / stroke.path.at(stroke.start.strength).speed;
            job = noteOn(p, string, note, -8, length[i]);
            r[i] = play(p, *p.core, job);
        });
        int again = 0;
        for (std::size_t i = 0; i < r.size(); ++i)
        {
            const double hz = hzOf(some[i].second);
            CHECK(r[i].changes.size() == 1);
            CHECK(r[i].changes.front() == doctest::Approx(0.5 * length[i]).epsilon(0.05));
            const double from = r[i].changes.front() + 0.4 * (length[i] - r[i].changes.front());
            again += lumi::measure::oneSlipPerPeriod(r[i].slips, hz, from, length[i]) > 0.9;
        }
        std::fprintf(stderr, "%s: %d of %d notes find back after the bow change\n", p.name.c_str(), again, static_cast<int>(r.size()));
        CHECK_MESSAGE(again >= 0.8 * static_cast<double>(r.size()), p.name);  // S319: 84 to 90 %, the double bass 64 %
    }
}

TEST_CASE("InstrumentModels 36-7 bowedString: 44.1, 48 and 96 kHz")
{
    // the app computes at 48 kHz and resamples (`fixedRate`); the string itself must not hang on the rate
    for (const Player& p : players())
    {
        const auto core = withLongBow(p);
        auto at = places(p);
        std::vector<std::pair<int, int>> some;
        for (std::size_t i = 0; i < at.size(); i += 4) some.push_back(at[i]);
        constexpr double kRates[] = {44100.0, 48000.0, 96000.0};
        std::vector<Played> r(3 * some.size());
        parallelPer(r.size(), [&](std::size_t i) {
            const auto [string, note] = some[i / 3];
            r[i] = play(p, *core, noteOn(p, string, note, -8, std::clamp(150.0 / hzOf(note), 1.0, 3.0), kRates[i % 3]));
        });
        int holds[3] = {};
        std::vector<double> off;
        for (std::size_t i = 0; i < r.size(); ++i)
        {
            holds[i % 3] += r[i].one > 0.9;
            if (r[i].one > 0.9 && r[i - i % 3 + 1].one > 0.9) off.push_back(std::abs(r[i].level - r[i - i % 3 + 1].level));
        }
        std::sort(off.begin(), off.end());
        std::fprintf(stderr, "%s: of %d keys hold at 44.1 / 48 / 96 kHz %d / %d / %d; level against 48 kHz median %.2f, largest %.2f dB\n", p.name.c_str(),
                     static_cast<int>(some.size()), holds[0], holds[1], holds[2], off[off.size() / 2], off.back());
        for (const int h : holds) CHECK_MESSAGE(h >= 0.9 * static_cast<double>(some.size()), p.name);
        CHECK_MESSAGE(off[off.size() / 2] < 0.5, p.name);
    }
}

TEST_CASE("InstrumentModels 36-7 bowedString: fingerprints")
{
    // three notes per instrument with lanes and seed; the sum over the bits of the bridge force and its level per 100 ms
    std::vector<std::string> lines;
    for (const Player& p : players())
        for (const int part : {0, 1, 2})
        {
            const int note = p.performance.noteMin + part * (p.performance.noteMax - p.performance.noteMin) / 3 + 1;
            ToneJob job = noteOn(p, -1, note, -4 * part, 0.8);
            job.frames = 48000;
            if (part > 0) job.lanes.push_back({std::string(lane::kExpression), {{0, 0.6}, {24000, 1.0}}});
            if (part == 1) job.lanes.push_back({std::string(lane::kVibrato), {{0, 0.0}, {24000, 20.0}}});
            if (part == 2) job.seed = 11;
            std::vector<BridgeForce> f;
            p.core->computeAtBridge(job, f);
            std::uint64_t h = 1469598103934665603ULL;
            std::string levels;
            double square = 0.0;
            for (std::size_t i = 0; i < f[0].force.size(); ++i)
            {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &f[0].force[i], sizeof bits);
                h = (h ^ bits) * 1099511628211ULL;
                square += static_cast<double>(f[0].force[i]) * f[0].force[i];
                if (i % 4800 != 4799) continue;
                char text[32];
                std::snprintf(text, sizeof text, " %.3f", 10.0 * std::log10(square / 4800.0 + 1e-20));
                levels += text;
                square = 0.0;
            }
            char head[96];
            std::snprintf(head, sizeof head, "%s %d %016llx", p.name.c_str(), note, static_cast<unsigned long long>(h));
            lines.push_back(head + levels);
        }
    if (qEnvironmentVariableIsSet("LUMIVIZ_BOW_FINGERPRINT_WRITE"))
    {
        writeLines("bow_core.txt",
                   "# 36-7: the core bowedString - instrument, key, sum over the bits of the bridge force, level per 100 ms in dB\n"
                   "# written by test_InstrumentModelsBow.cpp with LUMIVIZ_BOW_FINGERPRINT_WRITE=1\n",
                   lines);
        return;
    }
    const std::vector<std::string> expected = readLines("bow_core.txt");
    CHECK(expected.size() == lines.size());
    for (const std::string& l : lines) CHECK_MESSAGE(std::find(expected.begin(), expected.end(), l) != expected.end(), l);
}

TEST_CASE("InstrumentModels 36-7 bowedString: computing time")
{
    if (!qEnvironmentVariableIsSet("LUMIVIZ_36_7_TIME"))
    {
        MESSAGE("LUMIVIZ_36_7_TIME=1 measures the computing time of the core on one thread");
        return;
    }
    for (const Player& p : players())
        for (std::size_t s = 0; s < p.performance.strings.size(); ++s)
        {
            double best[3] = {1e9, 1e9, 1e9};
            for (int round = 0; round < 3; ++round)
                for (int kind = 0; kind < 3; ++kind)
                {
                    ToneJob job = noteOn(p, static_cast<int>(s), p.performance.strings[s].openKey + 1, -4, 2.0);
                    if (kind == 1) job.bridge = nullptr;
                    if (kind == 2)
                    {
                        job.seed = 3;
                        job.lanes.push_back({std::string(lane::kExpression), {{0, 0.5}, {96000, 1.0}}});
                        job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
                    }
                    std::vector<BridgeForce> f;
                    const auto from = std::chrono::steady_clock::now();
                    p.core->computeAtBridge(job, f);
                    best[kind] = std::min(best[kind], seconds(from) / 2.0);
                }
            std::fprintf(stderr, "%-11s string %d: %.2f %% of real time, rigid bridge %.2f %%, with vibrato, expression and seed %.2f %%\n", p.name.c_str(),
                         static_cast<int>(s), 100.0 * best[0], 100.0 * best[1], 100.0 * best[2]);
        }
}

TEST_CASE("InstrumentModels 36-7 bowedString: measurement case")
{
    // the notes as the app plays them, for the chain that measured the recordings (2026-12-26_S311_ziele_messung.cpp)
    const QString folder = qEnvironmentVariable("LUMIVIZ_36_7_MEASUREMENT");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_36_7_MEASUREMENT=<folder> writes every key as WAV with the list for ziele_messung");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    static const char* const kStringNames[4][4] = {{"G", "D", "A", "E"}, {"C", "G", "D", "A"}, {"C", "G", "D", "A"}, {"E", "A", "D", "G"}};
    std::ofstream list((folder + QStringLiteral("/list.tsv")).toStdString(), std::ios::binary);
    for (const Player& p : players())
    {
        const std::size_t instrument = p.name == "violin" ? 0 : p.name == "viola" ? 1 : p.name == "cello" ? 2 : 3;
        const auto at = places(p);
        static const char* const names[] = {"pp", "soft", "mf", "ff"};
        std::vector<std::string> lines(4 * at.size());
        parallelPer(lines.size(), [&](std::size_t i) {
            const auto [string, note] = at[i / 4];
            const kb::KeyPath path = kb::keyPath(p.performance, string, note);
            const int level = i % 4 == 0 ? static_cast<int>(std::ceil(path.level[0])) : i % 4 == 1 ? -18 : i % 4 == 2 ? -9 : 0;
            ToneJob job = noteOn(p, string, note, level, 2.4);
            job.seed = static_cast<std::uint32_t>(1000 * instrument + i + 1);
            const lumi::loop::BridgeTone tone = lumi::loop::computeBridgeTone(*p.core, job, *p.body, static_cast<Frames>(48000 * 2.6), true);
            const std::string wav = folder.toStdString() + "/" + p.name + "_" + kStringNames[instrument][string] + "_" + std::to_string(note) + "_" + names[i % 4] + ".wav";
            std::ofstream out(wav, std::ios::binary);
            const auto bytes = static_cast<std::uint32_t>(4 * tone.stereo.size());
            const auto put = [&](const char* id, std::initializer_list<std::uint32_t> words) {
                out.write(id, 4);
                for (const std::uint32_t x : words) out.write(reinterpret_cast<const char*>(&x), 4);
            };
            put("RIFF", {36 + bytes});
            put("WAVE", {});
            put("fmt ", {16, 3U | (2U << 16), 48000, 48000 * 8, 8U | (32U << 16)});
            put("data", {bytes});
            out.write(reinterpret_cast<const char*>(tone.stereo.data()), bytes);
            lines[i] = "core\t" + (p.name == "double_bass" ? std::string("bass") : p.name) + "\tarco\t" + names[i % 4] + "\t" + kStringNames[instrument][string] + "\t" + wav +
                       "\t" + std::to_string(note) + "\t" + std::to_string(note) + "\n";
        });
        for (const std::string& l : lines) list << l;
    }
}
