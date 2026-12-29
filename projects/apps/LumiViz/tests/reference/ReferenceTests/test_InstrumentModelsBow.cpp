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
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BowTuning.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/bow/BowCore.hpp"
#include "InstrumentModels/bow/Section.hpp"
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
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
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

/// The presets, and the violin once more for each of its other two measured bodies (BO39 a): the players of a section.
const std::vector<kb::Preset>& instruments()
{
    static const std::vector<kb::Preset> all = [] {
        std::vector<kb::Preset> v = kb::templates();
        for (const char* name : {"violin_levaggi", "violin_klimke"})
        {
            kb::Preset p = kb::templates().front();
            p.name = name;
            v.push_back(std::move(p));
        }
        return v;
    }();
    return all;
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
    std::erase_if(t.values, [](const ParameterSpec& a) { return !a.tuned && a.name != kb::kBodyChecksum; });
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
        MESSAGE("LUMIVIZ_BOW_PATH_WRITE=<preset>[:<step>],… or all tunes and writes werte/bow_path.json, "
                "with LUMIVIZ_BOW_WAY=tasto|muted|tastoMuted|spiccato one of the other ways (the ordinary one makes them stale)");
        return;
    }
    const QStringList ratios = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_FORCES").split(QLatin1Char(','));
    const QStringList distances = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_DISTANCES").split(QLatin1Char(','));
    const double limit = qEnvironmentVariable("LUMIVIZ_BOW_TUNE_LIMIT", QStringLiteral("1")).toDouble();
    for (kb::Preset p : instruments())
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
        kb::BowPerformance s = p.performance;
        const QString kind = qEnvironmentVariable("LUMIVIZ_BOW_WAY");
        const lumi::measure::BowWay way{kind.startsWith(QLatin1String("tasto")), kind.endsWith(QLatin1String("uted"))};
        const bool spiccato = kind == QLatin1String("spiccato");
        if (way.tasto || way.muted || spiccato)
        {
            // the ways that are there already
            Values w = kb::valuesOf(p);
            const Values tuned = lumi::loop::valuesFromJson(tunedTable(), readPaths(p.name).value(QStringLiteral("instruments")).toObject().value(QString::fromStdString(p.name)).toObject());
            for (const auto& [name, value] : tuned.fields) w.set(name, value);
            s = kb::performanceFrom(w);
            REQUIRE(!s.path.empty());
        }
        const auto write = [&] {
            QJsonObject all = readPaths(p.name);
            QJsonObject instruments = all.value(QStringLiteral("instruments")).toObject();
            instruments[QString::fromStdString(p.name)] = lumi::loop::valuesToJson(tunedTable(), kb::valuesFrom(s));
            all[QStringLiteral("instruments")] = instruments;
            QSaveFile f(pathFile(p.name));
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(all).toJson(QJsonDocument::Indented));
            REQUIRE(f.commit());
        };
        if (spiccato)
        {
            // LUMIVIZ_BOW_SPICCATO=<time>:<share>:<place>:<fall> tries another stroke, for comparing options
            if (const QStringList v = qEnvironmentVariable("LUMIVIZ_BOW_SPICCATO").split(QLatin1Char(':')); v.size() == 4)
                s.spiccatoTime = v[0].toDouble(), s.spiccatoContact = v[1].toDouble(), s.spiccatoPlace = v[2].toDouble(), s.spiccatoForceFall = v[3].toDouble();
            const auto keys = lumi::measure::tuneSpiccatoKeys(s, body->bridge.get(), step);
            s.spiccato = lumi::measure::spiccatoFrom(keys, s.strings.size());
            std::fprintf(stderr, "%s: %d keys in %.0f s, T %.3f, contact %.2f, place %.3f\n", p.name.c_str(), static_cast<int>(keys.size()), seconds(from), s.spiccatoTime, s.spiccatoContact, s.spiccatoPlace);
            const auto print = [&](const char* what, auto value) {
                std::vector<double> v;
                for (const auto& t : keys) v.push_back(value(t));
                std::sort(v.begin(), v.end());
                std::fprintf(stderr, "  %-14s least %.2f, 10 %% %.2f, median %.2f, 90 %% %.2f, most %.2f\n", what, v.front(), v[v.size() / 10], v[v.size() / 2], v[v.size() * 9 / 10], v.back());
            };
            print("one slip, ff", [](const auto& t) { return t.one; });
            print("one slip, -8", [](const auto& t) { return t.soft; });
            print("one slip, -16", [](const auto& t) { return t.softer; });
            print("worst level", [](const auto& t) { return t.worst; });
            print("loudness off", [](const auto& t) { return t.off; });
            print("speed", [](const auto& t) { return t.point.speed; });
            print("force", [](const auto& t) { return t.point.force; });
            print("lag", [](const auto& t) { return t.point.lag; });
            write();
            continue;
        }
        const std::vector<lumi::measure::TunedKey> keys = lumi::measure::tuneBowKeys(s, body->bridge.get(), step, way);
        s.bodyChecksum = kb::bodyChecksum(s, body->bridge.get());
        (way.tasto ? (way.muted ? s.pathTastoMuted : s.pathTasto) : way.muted ? s.pathMuted : s.path) = lumi::measure::pathsFrom(keys, s.strings.size());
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
        write();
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
        for (const kb::Preset& p : instruments())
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

constexpr double kPitchStep = 0.005;  // s

/// The pitch of the fundamental over time from 0.5 to 2.4 s, Hz every `kPitchStep`: phase of the tone against `hz`, 30 ms Hann.
std::vector<double> pitchOver(const std::vector<float>& x, double rate, double hz)
{
    constexpr double kPi = 3.14159265358979323846;
    const auto half = static_cast<std::ptrdiff_t>(0.015 * rate);
    std::vector<double> phase;
    for (double t = 0.5; t < 2.4; t += kPitchStep)
    {
        const auto middle = static_cast<std::ptrdiff_t>(std::llround(t * rate));
        double re = 0.0, im = 0.0;
        for (std::ptrdiff_t i = -half; i <= half; ++i)
        {
            const double w = 0.5 + 0.5 * std::cos(kPi * static_cast<double>(i) / static_cast<double>(half));
            const double a = 2.0 * kPi * hz * static_cast<double>(middle + i) / rate;
            re += w * x[static_cast<std::size_t>(middle + i)] * std::cos(a);
            im -= w * x[static_cast<std::size_t>(middle + i)] * std::sin(a);
        }
        phase.push_back(std::atan2(im, re));
    }
    std::vector<double> f0;
    for (std::size_t i = 1; i < phase.size(); ++i) f0.push_back(hz + std::remainder(phase[i] - phase[i - 1], 2.0 * kPi) / (2.0 * kPi * kPitchStep));
    return f0;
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

TEST_CASE("InstrumentModels 36-9a bowedString: rate and phase of the vibrato per job")
{
    const std::vector<Player> all = players();
    const Player& p = all.front();
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kCent = 20.0;
    ToneJob job = noteOn(p, -1, 71, -4, 2.5);
    job.lanes.push_back({std::string(lane::kVibrato), {{0, kCent}}});
    // without a bow change: its jerk of the pitch lies at the same time for every phase and would be measured with it
    const auto core = withLongBow(p);
    const auto forceOf = [&](const ToneJob& j) {
        std::vector<BridgeForce> f;
        core->computeAtBridge(j, f);
        REQUIRE(f.size() == 1);
        return f[0].force;
    };
    const std::vector<float> plain = forceOf(job);
    // the rate of the instrument, said once more, and a phase without vibrato change no bit
    ToneJob same = job;
    same.vibratoRate = 5.5;
    CHECK(forceOf(same) == plain);
    ToneJob still = noteOn(p, -1, 71, -4, 0.5);
    const std::vector<float> calm = forceOf(still);
    still.vibratoRate = 6.3;
    still.vibratoPhase = 1.0;
    CHECK(forceOf(still) == calm);

    // the pitch of the fundamental over time: phase of the tone against its nominal pitch, 30 ms Hann, every 5 ms
    const double rate = job.rate, hz = job.notes.front().hz;
    constexpr double kStep = kPitchStep;
    const auto pitchOf = [&](const std::vector<float>& x) { return pitchOver(x, rate, hz); };
    // the phase the vibrato had at the start of the note, from the projection on its rate
    const auto startPhase = [&](const std::vector<double>& f0, double vibratoHz) {
        double re = 0.0, im = 0.0;
        for (std::size_t i = 0; i < f0.size(); ++i)
        {
            const double t = 0.5 + (static_cast<double>(i) + 0.5) * kStep;
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(f0.size() - 1));
            const double c = w * 1200.0 * std::log2(f0[i] / hz);
            re += c * std::sin(2.0 * kPi * vibratoHz * t);
            im += c * std::cos(2.0 * kPi * vibratoHz * t);
        }
        return std::atan2(im, re);
    };
    double reference = 0.0;
    for (const auto& [vibratoHz, phase] : {std::pair{5.5, 0.0}, {5.5, 2.0}, {4.7, 0.0}, {5.9, -1.5}})
    {
        CAPTURE(vibratoHz);
        CAPTURE(phase);
        ToneJob j = job;
        j.vibratoRate = vibratoHz;
        j.vibratoPhase = phase;
        const std::vector<double> f0 = pitchOf(forceOf(j));
        const lumi::measure::Vibrato v = lumi::measure::vibrato(f0, {}, kStep);
        MESSAGE("vibrato " << v.rateHz << " Hz, " << v.depthCent << " cents, start phase " << startPhase(f0, vibratoHz));
        CHECK(v.rateHz == doctest::Approx(vibratoHz).epsilon(0.02));
        if (phase == 0.0 && vibratoHz == 5.5) reference = v.depthCent;
        CHECK(v.depthCent == doctest::Approx(reference).epsilon(0.05));
        CHECK(std::abs(std::remainder(startPhase(f0, vibratoHz) - phase, 2.0 * kPi)) < 0.2);
    }
    CHECK(reference == doctest::Approx(kCent).epsilon(0.15));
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
        const std::vector<std::string> ways = {std::string(kb::kBowPath), std::string(kb::kBowPathTasto), std::string(kb::kBowPathMuted), std::string(kb::kBowPathTastoMuted),
                                               std::string(kb::kBowSpiccato)};
        for (const std::string& way : ways) w.rememberFingerprint(way, inputsFingerprint(kb::coreType().table, w, way));
        CHECK(lumi::measure::staleValues(cores(), kb::kCoreName, w).empty());
        kb::setBody(w, nullptr);
        CHECK(lumi::measure::staleValues(cores(), kb::kCoreName, w) == ways);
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

namespace
{

/// Two slurred notes on one string, the first and the second `holdS` long.
ToneJob slurred(const Player& p, int string, int first, int second, Slur slur, int level, double holdS)
{
    ToneJob job = noteOn(p, string, first, level, holdS);
    ChainNote n = job.notes.front();
    n.start = n.end, n.end = 2 * n.start, n.note = second, n.hz = hzOf(second), n.slur = slur;
    job.notes.push_back(n);
    job.frames = n.end;
    return job;
}

struct Change
{
    bool alone = false;    ///< both notes hold when played alone
    bool holds = false;    ///< the second one slips once per period in its second half
    double settled = 0.0;  ///< from the start of the second note until every later period slips once, s
    double above = 0.0, below = 0.0;  ///< level around the change over the louder and under the softer of the two notes, dB
};

Change changeOf(const Player& p, const ToneCore& core, int string, int first, int second, Slur slur, int level)
{
    const double hz = std::min(hzOf(first), hzOf(second)), hold = std::clamp(100.0 / hz, 0.6, 2.4);
    Change c;
    c.alone = true;
    for (const int note : {first, second}) c.alone = c.alone && play(p, core, noteOn(p, string, note, level, hold)).one > 0.9;
    const ToneJob job = slurred(p, string, first, second, slur, level, hold);
    std::vector<BridgeForce> forces;
    InnerQuantities inner;
    inner.requested = {std::string(kb::kInnerSlips)};
    core.computeAtBridge(job, forces, &inner);
    const std::vector<double>& slips = inner.result[0].values;
    const double f = hzOf(second);
    c.holds = lumi::measure::oneSlipPerPeriod(slips, f, 1.5 * hold, 2.0 * hold) > 0.9;
    double last = hold;
    for (std::size_t i = 1; i < slips.size(); ++i)
        if (slips[i - 1] > hold && slips[i] < 1.5 * hold && std::abs((slips[i] - slips[i - 1]) * f - 1.0) >= 0.12) last = slips[i];
    c.settled = last - hold;
    // rms over two periods of the lower note, without the mean
    const std::vector<float>& x = forces.front().force;
    const auto w = static_cast<std::size_t>(2.0 * job.rate / hz);
    const auto rms = [&](double from, std::size_t n) {
        const auto a = static_cast<std::size_t>(from * job.rate);
        double mean = 0.0, square = 0.0;
        for (std::size_t i = a; i < a + n; ++i) mean += x[i];
        mean /= static_cast<double>(n);
        for (std::size_t i = a; i < a + n; ++i) square += (x[i] - mean) * (x[i] - mean);
        return 10.0 * std::log10(square / static_cast<double>(n) + 1e-20);
    };
    const double a = rms(0.6 * hold, static_cast<std::size_t>(0.2 * hold * job.rate)), b = rms(1.6 * hold, static_cast<std::size_t>(0.3 * hold * job.rate));
    c.above = c.below = -200.0;
    for (double t = 0.85 * hold; t < 1.4 * hold; t += 0.004)
    {
        const double l = rms(t, w);
        c.above = std::max(c.above, l - std::max(a, b)), c.below = std::max(c.below, std::min(a, b) - l);
    }
    return c;
}

}  // namespace

TEST_CASE("InstrumentModels 36-8b bowedString: slurred notes speak without a new attack")
{
    // `LUMIVIZ_BOW_SLUR=<slurTime>,<slideTime>` for comparing options
    const QStringList times = qEnvironmentVariable("LUMIVIZ_BOW_SLUR").split(QLatin1Char(','));
    for (const Player& p : players())
    {
        kb::BowPerformance s = p.performance;
        s.bowLength = 100.0;
        if (times.size() == 2) s.slurTime = times[0].toDouble(), s.slideTime = times[1].toDouble();
        const auto core = std::make_shared<const kb::BowCore>(s);
        struct Case { int string, first, second, level; Slur slur; };
        std::vector<Case> cases;
        for (int string = 0; string < 4; ++string)
            for (const auto& [from, to] : {std::pair{0, 2}, {2, 0}, {3, 4}, {4, 3}, {5, 7}, {7, 5}, {2, 7}, {7, 2}, {1, 8}, {9, 4}, {4, 12}, {12, 0}})
                for (const int level : {-2, -8, -14})
                    for (const Slur slur : {Slur::Legato, Slur::Slide})
                    {
                        const int open = s.strings[static_cast<std::size_t>(string)].openKey;
                        cases.push_back({string, open + from, open + to, level, slur});
                    }
        std::vector<Change> r(cases.size());
        parallelPer(r.size(), [&](std::size_t i) { r[i] = changeOf(p, *core, cases[i].string, cases[i].first, cases[i].second, cases[i].slur, cases[i].level); });
        for (const Slur slur : {Slur::Legato, Slur::Slide})
        {
            int all = 0, holds = 0, inTime = 0;
            std::vector<double> settled, above, below;
            std::string bad;
            std::vector<double> dip[2][2];  // over a step or a leap, down or up
            for (std::size_t i = 0; i < r.size(); ++i)
            {
                if (cases[i].slur != slur || !r[i].alone) continue;
                dip[std::abs(cases[i].second - cases[i].first) > 2][cases[i].second > cases[i].first].push_back(r[i].below);
                ++all, holds += r[i].holds;
                inTime += r[i].holds && r[i].settled <= lumi::measure::longestAttack(hzOf(cases[i].second));
                if (!r[i].holds) bad += " " + std::to_string(cases[i].string) + ":" + std::to_string(cases[i].first) + ">" + std::to_string(cases[i].second) + "@" + std::to_string(cases[i].level);
                settled.push_back(1000.0 * r[i].settled), above.push_back(r[i].above), below.push_back(r[i].below);
            }
            const auto at = [](std::vector<double>& v, double q) { std::sort(v.begin(), v.end()); return v[static_cast<std::size_t>(q * static_cast<double>(v.size() - 1))]; };
            std::fprintf(stderr, "%s %s: %d changes, %d hold, %d in time; settled median %.0f ms, 90 %% %.0f; above median %.1f dB, 90 %% %.1f, most %.1f; below median %.1f dB, 90 %% %.1f, most %.1f; not:%s\n",
                         p.name.c_str(), slur == Slur::Legato ? "legato" : "slide", all, holds, inTime, at(settled, 0.5), at(settled, 0.9), at(above, 0.5), at(above, 0.9), at(above, 1.0),
                         at(below, 0.5), at(below, 0.9), at(below, 1.0), bad.c_str());
            std::fprintf(stderr, "   dip median, 90 %%: step down %.1f, %.1f; step up %.1f, %.1f; leap down %.1f, %.1f; leap up %.1f, %.1f dB\n", at(dip[0][0], 0.5), at(dip[0][0], 0.9),
                         at(dip[0][1], 0.5), at(dip[0][1], 0.9), at(dip[1][0], 0.5), at(dip[1][0], 0.9), at(dip[1][1], 0.5), at(dip[1][1], 0.9));
            REQUIRE(all > 60);
            CHECK_MESSAGE(at(above, 1.0) < 3.0, p.name);  // no new attack
            CHECK_MESSAGE(holds >= 0.9 * all, p.name);
        }
    }
}

TEST_CASE("InstrumentModels 36-8b bowedString: a chain is one tone under one bow")
{
    const std::vector<Player> all = players();
    const Player& p = all.front();
    CHECK(kb::coreType().info.computePath == ComputePath::Chain);
    // the string that plays all notes, no open one when the note shakes, or the one asked for
    CHECK(kb::stringFor(p.performance, {69, 71}, -1, false) == 2);
    CHECK(kb::stringFor(p.performance, {69, 71}, -1, true) == 1);
    CHECK(kb::stringFor(p.performance, {76, 74}, -1, false) == 2);
    CHECK(kb::stringFor(p.performance, {69, 71}, 0, false) == 0);
    ToneJob job = slurred(p, -1, 71, 74, Slur::Legato, -8, 0.4);
    CHECK(checkJob(job).empty());
    std::vector<BridgeForce> whole;
    InnerQuantities inner;
    inner.requested = {std::string(kb::kInnerSlips), std::string(kb::kInnerChanges)};
    p.core->computeAtBridge(job, whole, &inner);
    CHECK(inner.result[1].values.empty());  // both notes fit on the bow
    // the first note is that of a single note until the change
    ToneJob single = noteOn(p, 2, 71, -8, 0.8);
    std::vector<BridgeForce> alone;
    p.core->computeAtBridge(single, alone);
    const auto change = static_cast<std::ptrdiff_t>(job.notes[1].start) - 64;
    CHECK(std::equal(whole[0].force.begin(), whole[0].force.begin() + change, alone[0].force.begin()));
    CHECK(whole[0].force != alone[0].force);
    // an up-bow is the same tone with the other sign
    ToneJob up = job;
    up.notes[0].direction = StrokeDirection::Up;
    p.core->computeAtBridge(up, alone);
    CHECK(std::equal(whole[0].force.begin(), whole[0].force.end(), alone[0].force.begin(), [](float a, float b) { return a == -b; }));
    // in pieces
    const auto run = p.core->beginAtBridge(job);
    std::vector<float> pieces;
    for (const Frames n : {Frames{7}, Frames{19000}, Frames{401}, job.frames - 19408})
    {
        std::vector<BridgeForce> piece;
        run->advance(n, piece);
        pieces.insert(pieces.end(), piece[0].force.begin(), piece[0].force.end());
    }
    CHECK(pieces == whole[0].force);
    // a note no string can play is left out
    ToneJob beyond = slurred(p, 2, 71, 40, Slur::Legato, -8, 0.4);
    p.core->computeAtBridge(beyond, alone);
    single.frames = beyond.frames;
    std::vector<BridgeForce> held;
    p.core->computeAtBridge(single, held);
    CHECK(alone[0].force == held[0].force);
    // a slide of an octave at 25 ms per semitone passes the middle 150 ms before the note
    ToneJob slide = slurred(p, 1, 64, 76, Slur::Slide, -8, 0.6);
    p.core->computeAtBridge(slide, whole, &(inner = {inner.requested, {}}));
    const std::vector<double>& slips = inner.result[0].values;
    const auto hzNear = [&](double t) {
        std::vector<double> gaps;
        for (std::size_t i = 1; i < slips.size(); ++i)
            if (slips[i] > t - 0.01 && slips[i] < t + 0.01) gaps.push_back(slips[i] - slips[i - 1]);
        std::sort(gaps.begin(), gaps.end());
        return gaps.empty() ? 0.0 : 1.0 / gaps[gaps.size() / 2];
    };
    CHECK(hzNear(0.25) == doctest::Approx(hzOf(64)).epsilon(0.01));
    CHECK(hzNear(0.45) == doctest::Approx(hzOf(70)).epsilon(0.03));
    CHECK(hzNear(1.0) == doctest::Approx(hzOf(76)).epsilon(0.01));
    // the second note has its own level
    ToneJob soft = slurred(p, -1, 71, 74, Slur::Legato, -4, 0.6);
    soft.notes[1].velocityLevel = -16;
    p.core->computeAtBridge(soft, whole);
    const auto rms = [&](double from) {
        double sum = 0.0;
        for (int i = 0; i < 7200; ++i) sum += std::pow(whole[0].force[static_cast<std::size_t>(from * 48000.0) + static_cast<std::size_t>(i)], 2.0);
        return 10.0 * std::log10(sum / 7200.0);
    };
    CHECK(rms(0.4) - rms(1.0) > 6.0);
}

namespace
{

struct Way
{
    const char* name;
    kb::BowContact contact;
    bool muted;
};
constexpr Way kWays[] = {{"open", kb::BowContact::Ordinary, false},  {"tasto", kb::BowContact::Tasto, false},      {"ponticello", kb::BowContact::Ponticello, false},
                         {"muted", kb::BowContact::Ordinary, true}, {"tastoMuted", kb::BowContact::Tasto, true}, {"ponticelloMuted", kb::BowContact::Ponticello, true}};

/// The job with the switch lanes of the way.
ToneJob inWay(ToneJob job, const Way& way)
{
    job.lanes.push_back({std::string(kb::kLaneContact), {{0, static_cast<double>(way.contact)}}});
    job.lanes.push_back({std::string(kb::kLaneMute), {{0, way.muted ? 1.0 : 0.0}}});
    return job;
}

/// Slips per period in the second half.
double slipsPerPeriod(const std::vector<double>& slips, double hz, double length)
{
    return static_cast<double>(std::count_if(slips.begin(), slips.end(), [&](double t) { return t > 0.5 * length; })) / (0.5 * length * hz);
}

}  // namespace

TEST_CASE("InstrumentModels 36-8c bowedString: contact and mute as switch lanes")
{
    const std::vector<Player> all = players();
    const Player& p = all.front();
    const CoreType& type = kb::coreType();
    CHECK(type.stepNames(kb::valuesFrom(p.performance), kb::kLaneContact).size() == 3);
    CHECK(type.stepNames(kb::valuesFrom(p.performance), kb::kLaneMute).size() == 2);
    const ToneJob job = noteOn(p, 2, 71, -8, 0.6);
    std::vector<BridgeForce> plain, f;
    p.core->computeAtBridge(job, plain);
    // the lanes that say what holds without them change no bit
    p.core->computeAtBridge(inWay(job, kWays[0]), f);
    CHECK(f[0].force == plain[0].force);
    // before its first point a lane does not hold
    ToneJob late = job;
    late.lanes.push_back({std::string(kb::kLaneMute), {{100, 1.0}}});
    p.core->computeAtBridge(late, f);
    CHECK(f[0].force == plain[0].force);
    for (std::size_t i = 1; i < std::size(kWays); ++i)
    {
        p.core->computeAtBridge(inWay(job, kWays[i]), f);
        CHECK(f[0].force != plain[0].force);
    }
    // the value of the instrument instead of a lane
    kb::BowPerformance s = p.performance;
    s.contact = 0, s.mute = 1;
    std::vector<BridgeForce> own;
    kb::BowCore(s).computeAtBridge(job, own);
    p.core->computeAtBridge(inWay(job, kWays[4]), f);
    CHECK(own[0].force == f[0].force);
    // where the bow is and how fast: tasto as far as measured, 3.7 dB softer; ponticello at the speed of the ordinary place with twice the force
    const kb::BowStroke open = kb::strokeFrom(p.performance, job), far = kb::strokeFrom(p.performance, inWay(job, kWays[1])), near = kb::strokeFrom(p.performance, inWay(job, kWays[2]));
    CHECK(far.path.at(0.5).distance == doctest::Approx(p.performance.tasto).epsilon(1e-6));
    CHECK(near.path.at(0.5).distance == p.performance.ponticello);
    CHECK(near.path.at(0.5).speed == open.path.at(0.5).speed);
    CHECK(near.path.at(0.5).force == doctest::Approx(2.0 * open.path.at(0.5).force));
    CHECK(kb::strokeFrom(p.performance, inWay(job, kWays[3])).muteMass == p.performance.muteMass);
    // the contact changes from note to note of a chain
    ToneJob chain = slurred(p, 2, 71, 74, Slur::Legato, -8, 0.4);
    chain.lanes.push_back({std::string(kb::kLaneContact), {{0, 1.0}, {chain.notes[1].start - 1, 1.0}, {chain.notes[1].start, 0.0}}});
    const kb::BowStroke both = kb::strokeFrom(p.performance, chain);
    REQUIRE(both.links.size() == 1);
    CHECK(both.path.at(1.0).distance == open.path.at(1.0).distance);
    CHECK(both.links[0].path.at(1.0).distance == doctest::Approx(p.performance.tasto).epsilon(1e-6));
}

TEST_CASE("InstrumentModels 36-8c bowedString guard: tasto and mute slip once per period, ponticello more often")
{
    // every key at three levels; what does not hold stands in `werte/bow_known_ways.txt`
    const bool writes = qEnvironmentVariableIsSet("LUMIVIZ_BOW_KNOWN_WRITE");
    std::vector<std::string> known, found;
    if (!writes) known = readLines("bow_known_ways.txt");
    constexpr int kThree[] = {-2, -8, -14};
    for (const Player& p : players())
    {
        const auto core = withLongBow(p);
        const auto at = places(p);
        for (const Way& way : kWays)
        {
            if (way.contact == kb::BowContact::Ordinary && !way.muted) continue;
            const bool ponticello = way.contact == kb::BowContact::Ponticello;
            std::vector<Played> r(3 * at.size());
            std::vector<double> slips(r.size());
            parallelPer(r.size(), [&](std::size_t i) {
                const auto [string, note] = at[i / 3];
                const double length = std::clamp(150.0 / hzOf(note), 1.0, 3.0);
                r[i] = play(p, *core, inWay(noteOn(p, string, note, kThree[i % 3], length), way));
                slips[i] = slipsPerPeriod(r[i].slips, hzOf(note), length);
            });
            int holds = 0;
            for (std::size_t i = 0; i < r.size(); ++i)
            {
                const bool good = r[i].one > 0.9 && r[i].level > -20.0;
                holds += good;
                if (!good && !ponticello)
                    found.push_back(p.name + " " + way.name + " " + std::to_string(at[i / 3].first) + " " + std::to_string(at[i / 3].second) + " " + std::to_string(kThree[i % 3]));
            }
            std::sort(slips.begin(), slips.end());
            std::fprintf(stderr, "%s %s: %d of %d hold; slips per period 10 %% %.1f, median %.1f, 90 %% %.1f\n", p.name.c_str(), way.name, holds, static_cast<int>(r.size()),
                         slips[slips.size() / 10], slips[slips.size() / 2], slips[slips.size() * 9 / 10]);
            if (ponticello)
                CHECK_MESSAGE(slips[slips.size() / 2] > 1.5, p.name);  // BO30 a
            else
                CHECK_MESSAGE(holds >= 0.9 * static_cast<double>(r.size()), p.name, " ", way.name);
        }
    }
    if (writes)
    {
        writeLines("bow_known_ways.txt",
                   "# 36-8c: notes with tasto or mute that do not slip once per period (instrument, way, string from the lowest, key, level in dB)\n"
                   "# written by test_InstrumentModelsBow.cpp with LUMIVIZ_BOW_KNOWN_WRITE=1\n",
                   found);
        return;
    }
    for (const std::string& f : found) CHECK_MESSAGE(std::find(known.begin(), known.end(), f) != known.end(), "new: ", f);
    for (const std::string& k : known) CHECK_MESSAGE(std::find(found.begin(), found.end(), k) != found.end(), "holds again: ", k);
}

TEST_CASE("InstrumentModels 36-8c bowedString: measurement case of contact and mute")
{
    // for proben/2026-12-28_S321_stelle_kern.py
    const QString folder = qEnvironmentVariable("LUMIVIZ_36_8C_MEASUREMENT");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_36_8C_MEASUREMENT=<folder> writes notes in every way as WAV with a list");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    std::ofstream list((folder + QStringLiteral("/list.tsv")).toStdString(), std::ios::binary);
    list << "instrument\tstring\tnote\tlevel\tway\tfile\tone\tslips\tspeed\tforce\n";
    constexpr int kThree[] = {0, -8, -14};
    // LUMIVIZ_36_8C_PONTICELLO=<factor of the distance>:<factor of the force> tries another ponticello, without the other ways
    const QStringList tried = qEnvironmentVariable("LUMIVIZ_36_8C_PONTICELLO").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (Player p : players())
    {
        if (tried.size() == 2)
        {
            p.performance.ponticello *= tried[0].toDouble();
            p.performance.ponticelloForce = tried[1].toDouble();
        }
        const auto core = withLongBow(p);
        constexpr std::size_t kNotes = 4;  // open, a third, an octave, near the end
        const std::size_t n = p.performance.strings.size() * kNotes * 3 * std::size(kWays);
        std::vector<std::string> lines(n);
        parallelPer(n, [&](std::size_t i) {
            const Way& way = kWays[i % std::size(kWays)];
            if (tried.size() == 2 && (way.muted || way.contact == kb::BowContact::Tasto)) return;
            const int level = kThree[i / std::size(kWays) % 3];
            const std::size_t k = i / std::size(kWays) / 3, string = k / kNotes;
            const kb::InstrumentString& s = p.performance.strings[string];
            const int notes[kNotes] = {0, 4, 12, s.highest - 3}, note = s.openKey + notes[k % kNotes];
            ToneJob job = inWay(noteOn(p, static_cast<int>(string), note, level, 2.0), way);
            job.seed = static_cast<std::uint32_t>(k + 1);  // with the fluctuation, like in the app
            const Played r = play(p, *core, job);
            const kb::BowStroke stroke = kb::strokeFrom(p.performance, job);
            const kb::BowPoint point = stroke.path.at(stroke.start.strength);
            const lumi::loop::BridgeTone tone = lumi::loop::computeBridgeTone(*core, job, *p.body, 96000, true);
            const std::string file = p.name + "_" + std::to_string(string) + "_" + std::to_string(note) + "_" + std::to_string(-level) + "_" + way.name + ".wav";
            std::ofstream out(folder.toStdString() + "/" + file, std::ios::binary);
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
            char text[256];
            std::snprintf(text, sizeof text, "%s\t%d\t%d\t%d\t%s\t%s\t%.3f\t%.2f\t%.3f\t%.3f\n", p.name.c_str(), static_cast<int>(string), note, level, way.name, file.c_str(), r.one,
                          slipsPerPeriod(r.slips, hzOf(note), 2.0), point.speed, point.force);
            lines[i] = text;
        });
        for (const std::string& l : lines) list << l;
    }
}

namespace
{

ToneJob styled(ToneJob job, BowStyle style)
{
    job.notes.front().bowStyle = style;
    return job;
}

/// The pitch between two times against `hz` in cents: the highest autocorrelation within two semitones.
double centsOff(const std::vector<float>& force, double rate, double hz, double from, double to)
{
    const auto a = static_cast<std::size_t>(from * rate), b = std::min(force.size(), static_cast<std::size_t>(to * rate));
    const double period = rate / hz;
    const int turns = std::max(1, static_cast<int>(std::ceil(200.0 / period)));  // short periods: over several of them
    const auto lo = static_cast<std::size_t>(period * turns / 1.122), hi = static_cast<std::size_t>(std::ceil(period * turns * 1.122));
    double mean = 0.0;
    for (std::size_t i = a; i < b; ++i) mean += force[i];
    mean /= static_cast<double>(b - a);
    std::vector<double> c;
    for (std::size_t lag = lo; lag <= hi; ++lag)
    {
        double s = 0.0, e = 1e-30;
        for (std::size_t i = a; i + lag < b; ++i)
        {
            const double x = force[i] - mean, y = force[i + lag] - mean;
            s += x * y;
            e += 0.5 * (x * x + y * y);
        }
        c.push_back(s / e);
    }
    // of several turns the one next to the pitch
    std::size_t best = 0;
    double most = -2.0;
    for (std::size_t k = 1; k + 1 < c.size(); ++k)
        if (const double away = std::abs(static_cast<double>(lo + k) / period - turns); away < 0.45 && c[k] > most) most = c[k], best = k;
    if (best == 0) return 1200.0;
    const double bend = c[best - 1] - 2.0 * c[best] + c[best + 1], shift = bend < 0.0 ? 0.5 * (c[best - 1] - c[best + 1]) / bend : 0.0;
    return 1200.0 * std::log2(period * turns / (static_cast<double>(lo + best) + shift));
}

double loudnessOf(const std::vector<float>& stereo)
{
    lumi::audio::LoudnessMeasurement m(48000);
    m.feed(stereo.data(), stereo.size() / 2);
    return m.result().momentaryMaxLufs;
}

double levelBetween(const std::vector<float>& force, double from, double to)
{
    double s = 0.0;
    const auto a = static_cast<std::size_t>(from * 48000), b = static_cast<std::size_t>(to * 48000);
    for (std::size_t i = a; i < b; ++i) s += static_cast<double>(force[i]) * force[i];
    return 10.0 * std::log10(s / static_cast<double>(b - a) + 1e-30);
}

double quantile(std::vector<double> v, double q)
{
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, static_cast<std::size_t>(q * static_cast<double>(v.size())))];
}

/// Every key once in a style: what it sounded like. The loudness of every fourth key only: the body takes most of the time.
struct Styled
{
    std::vector<double> lufs, cents, slips, one, rate, fall;
};

Styled playAll(const Player& p, BowStyle style, int level, double hold = 0.6, double length = 1.0)
{
    const auto at = places(p);
    Styled r;
    r.lufs.resize((at.size() + 3) / 4);
    for (std::vector<double>* v : {&r.cents, &r.slips, &r.one, &r.rate, &r.fall}) v->resize(at.size());
    const double contact = p.performance.spiccatoTime * p.performance.spiccatoContact;
    parallelPer(at.size(), [&](std::size_t i) {
        const auto [string, note] = at[i];
        const double hz = hzOf(note);
        ToneJob job = styled(noteOn(p, string, note, level, hold), style);
        job.frames = static_cast<Frames>(length * job.rate);
        std::vector<BridgeForce> f;
        InnerQuantities inner;
        inner.requested = {std::string(kb::kInnerSlips), std::string(kb::kInnerChanges)};
        p.core->computeAtBridge(job, f, &inner);
        const std::vector<float>& force = f[0].force;
        const auto& changes = inner.result[1].values;
        // through the body, as in the recordings; the rest at the bridge
        if (i % 4 == 0) r.lufs[i / 4] = loudnessOf(lumi::loop::computeBridgeTone(*p.core, job, *p.body, job.frames, true).stereo);
        const double from = style == BowStyle::Tremolo ? 0.1 : style == BowStyle::Spiccato ? 0.2 * contact : 0.02;
        r.cents[i] = centsOff(force, job.rate, hz, from, style == BowStyle::Tremolo ? hold : std::max(from + 0.15, from + 8.0 / hz));
        r.slips[i] = static_cast<double>(inner.result[0].values.size());
        r.one[i] = lumi::measure::oneSlipPerPeriod(inner.result[0].values, hz, 0.0, contact);
        r.rate[i] = changes.size() > 1 ? static_cast<double>(changes.size() - 1) / (changes.back() - changes.front()) : 0.0;
        r.fall[i] = levelBetween(force, 0.02, 0.12) - levelBetween(force, 0.42, 0.52);
    });
    return r;
}

}  // namespace

TEST_CASE("InstrumentModels 36-8d bowedString: the way of playing of a note")
{
    const std::vector<Player> all = players();
    const Player& p = all.front();
    const ToneJob job = noteOn(p, 2, 71, -8, 0.6);
    std::vector<BridgeForce> plain, f, again;
    p.core->computeAtBridge(job, plain);
    for (const BowStyle style : {BowStyle::Spiccato, BowStyle::Tremolo, BowStyle::ColLegno, BowStyle::Pizzicato})
    {
        CAPTURE(static_cast<int>(style));
        const ToneJob s = styled(job, style);
        p.core->computeAtBridge(s, f);
        CHECK(f[0].force != plain[0].force);
        CHECK(std::all_of(f[0].force.begin(), f[0].force.end(), [](float x) { return std::isfinite(x); }));
        // in pieces the same bits
        const auto run = p.core->beginAtBridge(s);
        std::vector<float> pieces;
        for (Frames at = 0; at < s.frames; at += 1000)
        {
            run->advance(std::min<Frames>(1000, s.frames - at), again);
            pieces.insert(pieces.end(), again[0].force.begin(), again[0].force.end());
        }
        CHECK(pieces == f[0].force);
        // a push takes its level at the start: expression later changes nothing, the tremolo follows it
        ToneJob late = s;
        late.lanes.push_back({std::string(lane::kExpression), {{0, 1.0}, {4800, 1.0}, {9600, 0.3}}});
        p.core->computeAtBridge(late, again);
        CHECK((again[0].force == f[0].force) == (style != BowStyle::Tremolo));
        CHECK(p.core->tail(s, 480000) >= 1);
    }
}

TEST_CASE("InstrumentModels 36-8d bowedString guard: spiccato slips once per period")
{
    for (const Player& p : players())
    {
        REQUIRE(p.performance.spiccato.size() == p.performance.strings.size());
        const Styled arco = playAll(p, BowStyle::Arco, 0);
        double before = 1e9;
        for (const int level : {0, -8, -16})
        {
            const Styled s = playAll(p, BowStyle::Spiccato, level);
            std::vector<double> cents;
            for (const double c : s.cents) cents.push_back(std::abs(c));
            std::vector<double> against;
            for (std::size_t i = 0; i < s.lufs.size(); ++i) against.push_back(s.lufs[i] - arco.lufs[i]);
            std::fprintf(stderr, "%s spiccato %d dB: one slip per period 10 %% %.2f, median %.2f; LU against arco ff 10 %% %.1f, median %.1f, 90 %% %.1f; pitch off median %.0f, 90 %% %.0f cents\n",
                         p.name.c_str(), level, quantile(s.one, 0.1), quantile(s.one, 0.5), quantile(against, 0.1), quantile(against, 0.5), quantile(against, 0.9), quantile(cents, 0.5), quantile(cents, 0.9));
            CHECK_MESSAGE(quantile(s.one, 0.5) > 0.5, p.name, " ", level);
            CHECK_MESSAGE(quantile(s.one, 0.1) > 0.25, p.name, " ", level);
            CHECK_MESSAGE(quantile(cents, 0.5) < 25.0, p.name, " ", level);
            CHECK_MESSAGE(quantile(against, 0.5) < before - 4.0, p.name, " ", level);
            before = quantile(against, 0.5);
        }
    }
}

TEST_CASE("InstrumentModels 36-8d bowedString guard: tremolo keeps pitch, level and rate")
{
    // BO31 a: the slips are not asked for
    for (const Player& p : players())
    {
        const Styled arco = playAll(p, BowStyle::Arco, 0, 1.0, 1.0);
        for (const int level : {0, -8, -16})
        {
            const Styled s = playAll(p, BowStyle::Tremolo, level, 1.0, 1.0);
            std::vector<double> cents, against;
            for (const double c : s.cents) cents.push_back(std::abs(c));
            for (std::size_t i = 0; i < s.lufs.size(); ++i) against.push_back(s.lufs[i] - arco.lufs[i]);
            std::fprintf(stderr, "%s tremolo %d dB: %.1f strokes per s; LU against arco ff 10 %% %.1f, median %.1f, 90 %% %.1f; pitch off median %.0f, 90 %% %.0f cents\n", p.name.c_str(), level,
                         quantile(s.rate, 0.5), quantile(against, 0.1), quantile(against, 0.5), quantile(against, 0.9), quantile(cents, 0.5), quantile(cents, 0.9));
            for (const double r : s.rate) CHECK(r == doctest::Approx(p.performance.tremoloRate).epsilon(0.02));
            // BO48 a: measured 1 to 4 and 4 to 11 cents; with twice the force 12 to 14 in the median
            CHECK_MESSAGE(quantile(cents, 0.5) < 8.0, p.name, " ", level);
            CHECK_MESSAGE(quantile(cents, 0.9) < 15.0, p.name, " ", level);
            CHECK_MESSAGE(quantile(against, 0.5) > level * 1.5 - 8.0, p.name, " ", level);
            CHECK_MESSAGE(quantile(against, 0.5) < 3.0, p.name, " ", level);
        }
    }
}

TEST_CASE("InstrumentModels 36-8d bowedString: pizzicato and col legno against arco")
{
    // the pizzicato at ff against arco as in the notes of Iowa, same keys and strings (proben/2026-12-28_S321_pizz_pegel.py)
    for (const Player& p : players())
    {
        const Styled arco = playAll(p, BowStyle::Arco, 0);
        const double wanted = p.name.starts_with("violin") ? -6.0 : p.name == "viola" ? -2.9 : p.name == "cello" ? -2.2 : 0.5;
        for (const BowStyle style : {BowStyle::Pizzicato, BowStyle::ColLegno})
        {
            const bool plucked = style == BowStyle::Pizzicato;
            const Styled s = playAll(p, style, 0), soft = playAll(p, style, -20);
            std::vector<double> cents, against, softer;
            for (const double c : s.cents) cents.push_back(std::abs(c));
            for (std::size_t i = 0; i < s.lufs.size(); ++i) against.push_back(s.lufs[i] - arco.lufs[i]), softer.push_back(soft.lufs[i] - s.lufs[i]);
            std::fprintf(stderr, "%s %s: LU against arco ff 10 %% %.1f, median %.1f, 90 %% %.1f; -20 dB gives %.1f; falls %.1f dB in 0.4 s; pitch off median %.0f, 90 %% %.0f cents\n", p.name.c_str(),
                         plucked ? "pizzicato" : "col legno", quantile(against, 0.1), quantile(against, 0.5), quantile(against, 0.9), quantile(softer, 0.5), quantile(s.fall, 0.5), quantile(cents, 0.5),
                         quantile(cents, 0.9));
            for (const double x : s.slips) CHECK(x == 0.0);
            CHECK_MESSAGE(quantile(cents, 0.5) < 15.0, p.name);
            CHECK_MESSAGE(quantile(softer, 0.5) == doctest::Approx(-20.0).epsilon(0.02), p.name);
            CHECK_MESSAGE(quantile(s.fall, 0.5) > 5.0, p.name);
            if (plucked)
                CHECK_MESSAGE(std::abs(quantile(against, 0.5) - wanted) < 2.0, p.name);
            else
                CHECK_MESSAGE(quantile(against, 0.5) < -15.0, p.name);
        }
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
            double best[7] = {1e9, 1e9, 1e9, 1e9, 1e9, 1e9, 1e9};
            for (int round = 0; round < 3; ++round)
                for (int kind = 0; kind < 7; ++kind)
                {
                    ToneJob job = noteOn(p, static_cast<int>(s), p.performance.strings[s].openKey + 1, -4, 2.0);
                    if (kind == 4) job = inWay(job, kWays[5]);  // 36-8c: several slips per period, with the mute
                    if (kind == 5) job = styled(job, BowStyle::Tremolo);
                    if (kind == 6) job = styled(job, BowStyle::Pizzicato);
                    if (kind == 1) job.bridge = nullptr;
                    if (kind == 2)
                    {
                        job.seed = 3;
                        job.lanes.push_back({std::string(lane::kExpression), {{0, 0.5}, {96000, 1.0}}});
                        job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
                    }
                    if (kind == 3)  // 36-8b: 16 slurred notes, every other one a slide
                        for (int i = 1; i < 16; ++i)
                        {
                            ChainNote n = job.notes.front();
                            n.start = i * 6000, n.end = n.start + 6000, n.note += i % 3, n.hz = hzOf(n.note), n.slur = i % 2 ? Slur::Legato : Slur::Slide;
                            job.notes.push_back(n);
                        }
                    std::vector<BridgeForce> f;
                    const auto from = std::chrono::steady_clock::now();
                    p.core->computeAtBridge(job, f);
                    best[kind] = std::min(best[kind], seconds(from) / 2.0);
                }
            std::fprintf(stderr, "%-11s string %d: %.2f %% of real time, rigid bridge %.2f %%, with vibrato, expression and seed %.2f %%, 16 slurred notes %.2f %%, ponticello with mute %.2f %%, tremolo %.2f %%, pizzicato %.2f %%\n", p.name.c_str(),
                         static_cast<int>(s), 100.0 * best[0], 100.0 * best[1], 100.0 * best[2], 100.0 * best[3], 100.0 * best[4], 100.0 * best[5], 100.0 * best[6]);
        }
}

/// Width of the fundamental in the spectrum averaged over 1.5 s, cents between the outermost points `db` below its peak — the
/// measure of Mattheij 2010, who does not name his threshold.
double partialWidth(const std::vector<float>& x, double rate, double hz, double db)
{
    constexpr double kPi = 3.14159265358979323846;
    const auto from = static_cast<std::size_t>(0.5 * rate), count = static_cast<std::size_t>(1.5 * rate);
    std::vector<std::pair<double, double>> line;
    double peak = 0.0;
    for (double cent = -200.0; cent <= 200.0; cent += 2.0)
    {
        const double step = 2.0 * kPi * hz * std::exp2(cent / 1200.0) / rate;
        // a rotating pointer instead of sin and cos per frame
        double re = 0.0, im = 0.0, c = 1.0, s = 0.0;
        const double cs = std::cos(step), sn = std::sin(step);
        for (std::size_t i = 0; i < count; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(count - 1));
            re += w * x[from + i] * c;
            im += w * x[from + i] * s;
            const double n = c * cs - s * sn;
            s = s * cs + c * sn;
            c = n;
        }
        line.emplace_back(cent, std::hypot(re, im));
        peak = std::max(peak, line.back().second);
    }
    double first = 0.0, last = 0.0;
    bool found = false;
    for (const auto& [cent, a] : line)
        if (a >= peak * std::pow(10.0, db / 20.0))
        {
            if (!found) first = cent;
            last = cent;
            found = true;
        }
    return last - first;
}

TEST_CASE("InstrumentModels 36-9b section: one voice is the player, more are their sum")
{
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        ToneJob job = noteOn(p, -1, p.performance.strings[1].openKey + 4, -6, 0.6);
        job.frames = 40000;
        job.seed = 11;
        job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
        kb::SectionValues one;
        one.voices = 1;
        const kb::SectionCore solo(p.core, p.performance.vibratoRate, one);
        std::vector<BridgeForce> player, section;
        p.core->computeAtBridge(job, player);
        solo.computeAtBridge(job, section);
        REQUIRE(section.size() == 1);
        CHECK(section[0].key == player[0].key);
        CHECK(section[0].force == player[0].force);
        CHECK(solo.tail(job, 480000) == p.core->tail(job, 480000));

        kb::SectionValues together;
        together.onsetMs = 0.0;
        const kb::SectionCore eight(p.core, p.performance.vibratoRate, together);
        CHECK(eight.lead(job) == 0);
        const std::vector<ToneJob> voices = eight.voicesOf(job);
        REQUIRE(voices.size() == 8);
        std::vector<float> sum(static_cast<std::size_t>(job.frames), 0.0f);
        for (const ToneJob& v : voices)
        {
            CHECK(checkJob(v).empty());
            std::vector<BridgeForce> f;
            p.core->computeAtBridge(v, f);
            CHECK(f[0].key == player[0].key);  // all on the same string
            for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += f[0].force[i];
        }
        for (float& x : sum) x *= static_cast<float>(1.0 / std::sqrt(8.0));
        eight.computeAtBridge(job, section);
        REQUIRE(section.size() == 1);
        CHECK(section[0].force == sum);
        // the same in pieces and as a tone
        const auto run = eight.beginAtBridge(job);
        std::vector<float> pieces;
        for (const Frames n : {7, 5000, 12345, 22648})
        {
            std::vector<BridgeForce> piece;
            run->advance(n, piece);
            pieces.insert(pieces.end(), piece[0].force.begin(), piece[0].force.end());
        }
        CHECK(pieces == sum);
        std::vector<float> tone;
        eight.compute(job, tone);
        CHECK(tone == sum);
    }
}

TEST_CASE("InstrumentModels 36-9b section: how the players differ")
{
    const auto moments = [](const std::vector<double>& x) {
        double mean = 0.0, square = 0.0;
        for (const double v : x) mean += v / static_cast<double>(x.size());
        for (const double v : x) square += (v - mean) * (v - mean);
        return std::pair{mean, std::sqrt(square / static_cast<double>(x.size() - 1))};
    };
    for (const int count : {2, 3, 8, 16})
    {
        CAPTURE(count);
        kb::SectionValues values;
        values.voices = count;
        const std::vector<kb::Seat> seats = kb::seatsOf(values, 5.5);
        REQUIRE(seats.size() == static_cast<std::size_t>(count));
        std::vector<double> rate, width;
        for (const kb::Seat& s : seats) rate.push_back(s.vibratoRate), width.push_back(s.vibratoWidth);
        const auto [rateMean, rateSd] = moments(rate);
        const auto [widthMean, widthSd] = moments(width);
        CHECK(rateMean == doctest::Approx(5.5));
        CHECK(rateSd == doctest::Approx(0.55));
        CHECK(widthMean == doctest::Approx(1.0));
        CHECK(widthSd == doctest::Approx(0.12));
        double common = 0.0;
        for (std::size_t i = 0; i < rate.size(); ++i) common += (rate[i] - rateMean) * (width[i] - widthMean) / (rateSd * widthSd * (count - 1));
        CHECK(common == doctest::Approx(count > 2 ? 0.9 : 1.0));
    }
    const Player p = players().front();
    const kb::SectionCore section(p.core, p.performance.vibratoRate, {});
    ToneJob job = noteOn(p, -1, 71, -6, 0.5);
    job.lanes.push_back({std::string(lane::kVibrato), {{0, 0.0}}});
    ChainNote slurred = job.notes.front();
    job.notes.front().end = slurred.start = 12000;
    slurred.note = 73, slurred.hz = hzOf(73), slurred.slur = Slur::Legato;
    job.notes.push_back(slurred);
    std::vector<double> first, second, phase;
    const std::vector<ToneJob> before = section.voicesOf(job);
    for (std::uint32_t seed = 1; seed <= 1000; ++seed)
    {
        job.seed = seed;
        const std::vector<ToneJob> voices = section.voicesOf(job);
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            const ToneJob& v = voices[i];
            first.push_back(1200.0 * std::log2(v.notes[0].hz / hzOf(71)));
            second.push_back(1200.0 * std::log2(v.notes[1].hz / hzOf(73)));
            phase.push_back(v.vibratoPhase);
            if (v.seed == 0 || v.vibratoRate != before[i].vibratoRate || v.lanes.back().points[0].value != 0.0) FAIL_CHECK("seed " << seed << ", voice " << i);
        }
    }
    // BO37 a: normal with 10 cents, every note on its own
    for (const std::vector<double>* x : {&first, &second})
    {
        const auto [mean, sd] = moments(*x);
        CHECK(std::abs(mean) < 0.4);
        CHECK(sd == doctest::Approx(10.0).epsilon(0.03));
        const auto within = static_cast<double>(std::count_if(x->begin(), x->end(), [](double c) { return std::abs(c) < 10.0; }));
        CHECK(within / static_cast<double>(x->size()) == doctest::Approx(0.683).epsilon(0.03));
    }
    double common = 0.0;
    for (std::size_t i = 0; i < first.size(); ++i) common += first[i] * second[i] / (100.0 * static_cast<double>(first.size()));
    CHECK(std::abs(common) < 0.05);
    CHECK(moments(phase).first == doctest::Approx(3.1416).epsilon(0.03));
    // without a seed always the same voices, and none fluctuates
    job.seed = 0;
    CHECK(section.voicesOf(job) == before);
    CHECK(before[0].notes[0].hz != before[1].notes[0].hz);
    CHECK(std::all_of(before.begin(), before.end(), [](const ToneJob& v) { return v.seed == 0; }));
}

TEST_CASE("InstrumentModels 36-9b section: the spread in the tone against measured first violins")
{
    // Mattheij 2010: G5 of first violins, width of the partial 36 … 54 cents without and 82 … 149 cents with vibrato
    const Player p = players().front();
    constexpr double kHold = 2.5;
    constexpr int kNotes = 72;
    kb::SectionValues twelve;
    twelve.voices = 12;
    twelve.onsetMs = 0.0;
    const kb::SectionCore section(p.core, p.performance.vibratoRate, twelve);
    const auto jobAt = [&](int i, double cent) {
        ToneJob job = noteOn(p, -1, 79, -6, kHold);
        job.seed = static_cast<std::uint32_t>(i + 1);
        if (cent > 0.0) job.lanes.push_back({std::string(lane::kVibrato), {{0, cent}}});
        return job;
    };
    const auto forceOf = [](const ToneCore& core, const ToneJob& job) {
        std::vector<BridgeForce> f;
        core.computeAtBridge(job, f);
        return f.at(0).force;
    };
    // every voice sounds the pitch of its job
    const std::vector<ToneJob> voices = section.voicesOf(jobAt(0, 0.0));
    std::vector<double> off(voices.size());
    parallelPer(voices.size(), [&](std::size_t i) {
        ToneJob v = voices[i];
        v.seed = 0;
        const std::vector<double> f0 = pitchOver(forceOf(*withLongBow(p), v), v.rate, v.notes.front().hz);
        double mean = 0.0;
        for (const double f : f0) mean += 1200.0 * std::log2(f / v.notes.front().hz) / static_cast<double>(f0.size());
        off[i] = mean;
    });
    for (std::size_t i = 0; i < off.size(); ++i) CHECK_MESSAGE(std::abs(off[i] - off[0]) < 1.0, "voice " << i << ": " << off[i] << " cents beside its job");

    // behind the body: the force carries the steady push of the bow, equal in all voices, which nothing radiates
    const auto energy = [&](const ToneCore& core, const ToneJob& job) {
        const std::vector<float> x = lumi::loop::computeBridgeTone(core, job, *p.body, job.frames, true).stereo;
        double e = 0.0;
        for (std::size_t i = 48000; i < x.size(); ++i) e += static_cast<double>(x[i]) * x[i];
        return e;
    };
    (void)energy(*p.core, jobAt(0, 0.0));  // the response of the body is cached
    std::array<double, 2> width10{}, width15{};
    for (const int k : {0, 1})
    {
        const double cent = k == 0 ? 0.0 : 26.0;
        std::vector<double> at10(kNotes), at15(kNotes), one(kNotes), all(kNotes);
        parallelPer(kNotes, [&](std::size_t i) {
            const ToneJob job = jobAt(static_cast<int>(i), cent);
            const std::vector<float> x = forceOf(section, job);
            at10[i] = partialWidth(x, job.rate, hzOf(79), -10.0);
            at15[i] = partialWidth(x, job.rate, hzOf(79), -15.0);
            all[i] = energy(section, job);
            one[i] = energy(*p.core, job);
        });
        const auto median = [](std::vector<double> x) {
            std::sort(x.begin(), x.end());
            return 0.5 * (x[x.size() / 2 - 1] + x[x.size() / 2]);
        };
        double a = 0.0, b = 0.0;
        for (int i = 0; i < kNotes; ++i) a += all[static_cast<std::size_t>(i)], b += one[static_cast<std::size_t>(i)];
        const double level = 10.0 * std::log10(a / b);
        width10[static_cast<std::size_t>(k)] = median(at10);
        width15[static_cast<std::size_t>(k)] = median(at15);
        MESSAGE("vibrato " << cent << " cents: width " << median(at10) << " cents at -10 dB, " << median(at15) << " at -15 dB; section against one player " << level << " dB");
        CHECK(std::abs(level) < 1.0);
    }
    // what BO37 a was decided on: twelve sines spread the same way (2026-12-29_S322_teiltonbreite_optionen.py)
    CHECK(width10[0] == doctest::Approx(34.0).epsilon(0.15));
    CHECK(width15[0] == doctest::Approx(38.0).epsilon(0.15));
    CHECK(width10[1] == doctest::Approx(74.0).epsilon(0.15));
    CHECK(width15[1] == doctest::Approx(89.0).epsilon(0.15));
}

namespace
{

/// The three violins with their bodies, in the order of the voices (BO39 a).
struct Violins
{
    std::vector<Player> players;
    std::vector<std::shared_ptr<const ToneCore>> cores;
    std::vector<std::shared_ptr<const lumi::loop::SoundboardInSound>> bodies;
};
Violins violins()
{
    Violins v;
    for (const Player& p : players())
        if (p.name.starts_with("violin")) v.players.push_back(p), v.cores.push_back(p.core), v.bodies.push_back(p.body);
    REQUIRE(v.players.size() == 3);
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 36-9c section: onsets around the beat, each voice shifted as a whole")
{
    const Violins v = violins();
    const kb::SectionCore section(v.cores, v.players[0].performance.vibratoRate, {});
    ToneJob job = noteOn(v.players[0], -1, 71, -6, 0.4);
    job.otherBridges = {v.bodies[1]->bridge, v.bodies[2]->bridge};
    job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
    REQUIRE(section.lead(job) == 4800);
    std::vector<double> ms;
    for (std::uint32_t seed = 1; seed <= 1000; ++seed)
    {
        job.seed = seed;
        for (const Frames f : section.onsetsOf(job)) ms.push_back(static_cast<double>(f) / 48.0);
    }
    double mean = 0.0, square = 0.0, most = 0.0;
    for (const double x : ms) mean += x / static_cast<double>(ms.size());
    for (const double x : ms) square += (x - mean) * (x - mean) / static_cast<double>(ms.size()), most = std::max(most, std::abs(x));
    MESSAGE("onsets: mean " << mean << " ms, standard deviation " << std::sqrt(square) << " ms, farthest " << most << " ms");
    CHECK(std::abs(mean) < 1.5);
    CHECK(std::sqrt(square) == doctest::Approx(38.2).epsilon(0.03));  // 40 ms, cut off at 100
    CHECK(most <= 100.0);
    job.seed = 0;
    CHECK(section.onsetsOf(job) == section.onsetsOf(job));
    CHECK(section.onsetsOf(job)[0] != section.onsetsOf(job)[1]);

    // the force of every body is the sum of its voices, each later by lead and onset
    job.seed = 7;
    job.frames = 36000;
    const std::vector<ToneJob> voices = section.voicesOf(job);
    const std::vector<Frames> onsets = section.onsetsOf(job);
    std::vector<BridgeForce> whole;
    section.computeAtBridge(job, whole);
    std::vector<std::vector<float>> sum(3, std::vector<float>(36000, 0.0f));
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        const std::size_t body = i % 3;
        CHECK(section.bodyOf(static_cast<int>(i)) == static_cast<int>(body));
        CHECK(voices[i].bridge == v.bodies[body]->bridge);
        CHECK(checkJob(voices[i]).empty());
        std::vector<BridgeForce> f;
        v.cores[body]->computeAtBridge(voices[i], f);
        REQUIRE(f.size() == 1);
        const auto at = static_cast<std::size_t>(4800 + onsets[i]);
        for (std::size_t k = 0; at + k < 36000; ++k) sum[body][at + k] += f[0].force[k];
    }
    REQUIRE(whole.size() == 3);
    for (std::size_t b = 0; b < 3; ++b)
    {
        for (float& x : sum[b]) x *= static_cast<float>(1.0 / std::sqrt(8.0));
        CHECK(whole[b].body == static_cast<int>(b));
        CHECK(whole[b].force == sum[b]);
    }
    // in pieces, the first ones shorter than the wait of the voices
    const auto run = section.beginAtBridge(job);
    std::vector<std::vector<float>> pieces(3);
    for (const Frames n : {7, 900, 5000, 12345, 17748})
    {
        std::vector<BridgeForce> piece;
        run->advance(n, piece);
        REQUIRE(piece.size() == 3);
        for (std::size_t b = 0; b < 3; ++b) pieces[b].insert(pieces[b].end(), piece[b].force.begin(), piece[b].force.end());
    }
    for (std::size_t b = 0; b < 3; ++b) CHECK(pieces[b] == sum[b]);
}

TEST_CASE("InstrumentModels 36-9c section: every voice sounds through its own body")
{
    const Violins v = violins();
    const kb::SectionCore section(v.cores, v.players[0].performance.vibratoRate, {});
    ToneJob job = noteOn(v.players[0], -1, 71, -6, 0.6);
    job.seed = 5;
    constexpr Frames kAll = 60000, kCompared = 48000;  // before the fade at the end
    const lumi::loop::BridgeTone tone = lumi::loop::computeBridgeTone(section, job, v.bodies, kAll, true);
    CHECK(tone.lead == 4800);
    CHECK(tone.points == 3);
    REQUIRE(tone.stereo.size() == 2 * static_cast<std::size_t>(kAll));
    job.otherBridges = {v.bodies[1]->bridge, v.bodies[2]->bridge};
    const std::vector<ToneJob> voices = section.voicesOf(job);
    const std::vector<Frames> onsets = section.onsetsOf(job);
    std::vector<double> sum(2 * static_cast<std::size_t>(kCompared), 0.0);
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        const std::vector<float> x = lumi::loop::computeBridgeTone(*v.cores[i % 3], voices[i], *v.bodies[i % 3], kAll, true).stereo;
        const auto at = 2 * static_cast<std::size_t>(4800 + onsets[i]);
        for (std::size_t k = 0; at + k < sum.size(); ++k) sum[at + k] += x[k] / std::sqrt(8.0);
    }
    double off = 0.0, all = 0.0;
    for (std::size_t k = 0; k < sum.size(); ++k) off += (tone.stereo[k] - sum[k]) * (tone.stereo[k] - sum[k]), all += sum[k] * sum[k];
    REQUIRE(all > 0.0);
    CHECK(10.0 * std::log10(off / all) < -80.0);

    // the end by the pressure waits for the last player
    ToneJob held = job;
    held.frames = 0;
    const lumi::loop::BridgeTone ended = lumi::loop::computeBridgeTone(section, held, v.bodies, 480000);
    CHECK(ended.silent);
    CHECK(static_cast<Frames>(ended.stereo.size() / 2) > held.notes.back().end + 2 * ended.lead);
}

TEST_CASE("InstrumentModels 36-9c section: the onsets in the tone, and how loud the three violins are")
{
    // With voices of independent phase the mean power of the section over many notes is that of a section together on the
    // beat, spread with the density of the onsets: shift and width of that density are fitted.
    const Violins v = violins();
    constexpr int kNotes = 96;
    constexpr Frames kWindow = 240;  // 5 ms
    constexpr int kWindows = 200;
    kb::SectionValues together;
    together.onsetMs = 0.0;
    const kb::SectionCore spread(v.cores, v.players[0].performance.vibratoRate, {}), tight(v.cores, v.players[0].performance.vibratoRate, together);
    const auto jobAt = [&](std::size_t i) {
        ToneJob job = noteOn(v.players[0], -1, 71, -6, 1.5);
        job.seed = static_cast<std::uint32_t>(i + 1);
        job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
        return job;
    };
    for (const Player& p : v.players) (void)lumi::loop::computeBridgeTone(*p.core, noteOn(p, -1, 71, -6, 0.1), *p.body, 4800, true);
    // the mean power per window from 100 ms before the beat on
    const auto powerOf = [&](const kb::SectionCore& core) {
        std::vector<std::vector<double>> each(kNotes, std::vector<double>(kWindows, 0.0));
        parallelPer(static_cast<std::size_t>(kNotes), [&](std::size_t i) {
            const lumi::loop::BridgeTone t = lumi::loop::computeBridgeTone(core, jobAt(i), v.bodies, kWindow * kWindows + 4800, true);
            const Frames from = 4800 - t.lead;
            for (int w = 0; w < kWindows; ++w)
                for (Frames f = w * kWindow; f < (w + 1) * kWindow; ++f)
                    if (f >= from)
                        for (std::size_t s = 0; s < 2; ++s)
                        {
                            const double x = t.stereo[2 * static_cast<std::size_t>(f - from) + s];
                            each[i][static_cast<std::size_t>(w)] += x * x;
                        }
        });
        std::vector<double> mean(kWindows, 0.0);
        for (const auto& e : each)
            for (std::size_t w = 0; w < mean.size(); ++w) mean[w] += e[w] / kNotes;
        return mean;
    };
    const std::vector<double> group = powerOf(spread), beat = powerOf(tight);
    double bestShift = 0.0, bestWidth = 0.0, least = 1e300;
    for (double width = 0.0; width <= 70.0; width += 1.0)
        for (double shift = -30.0; shift <= 30.0; shift += 1.0)
        {
            std::vector<double> weight;  // over −100 … 100 ms in steps of 5 ms
            double total = 0.0;
            for (int k = -20; k <= 20; ++k)
            {
                const double d = 5.0 * k - shift;
                weight.push_back(width < 1.0 ? std::max(0.0, 1.0 - std::abs(d) / 5.0) : std::exp(-0.5 * d * d / (width * width)));
                total += weight.back();
            }
            double error = 0.0;
            for (int w = 0; w < 100; ++w)  // the first 400 ms after the beat
            {
                double sum = 0.0;
                for (int k = -20; k <= 20; ++k)
                    if (w - k >= 0) sum += weight[static_cast<std::size_t>(k + 20)] / total * beat[static_cast<std::size_t>(w - k)];
                error += (sum - group[static_cast<std::size_t>(w)]) * (sum - group[static_cast<std::size_t>(w)]);
            }
            if (error < least) least = error, bestShift = shift, bestWidth = width;
        }
    MESSAGE("onsets in the tone: " << bestShift << " ms beside the beat, standard deviation " << bestWidth << " ms");
    CHECK(std::abs(bestShift) <= 8.0);
    CHECK(bestWidth == doctest::Approx(38.0).epsilon(0.25));

    // numbers only: the measured violins are not equally loud
    std::array<std::vector<double>, 3> level;
    std::vector<int> keys;
    for (int key = 55; key <= 97; key += 3) keys.push_back(key);
    for (std::size_t b = 0; b < 3; ++b)
    {
        level[b].resize(keys.size());
        parallelPer(keys.size(), [&](std::size_t i) {
            const std::vector<float> x = lumi::loop::computeBridgeTone(*v.cores[b], noteOn(v.players[b], -1, keys[i], -6, 1.0), *v.bodies[b], 48000, true).stereo;
            level[b][i] = loudnessOf(x);
        });
    }
    for (std::size_t b = 1; b < 3; ++b)
    {
        std::vector<double> d(keys.size());
        for (std::size_t i = 0; i < d.size(); ++i) d[i] = level[b][i] - level[0][i];
        std::sort(d.begin(), d.end());
        MESSAGE(v.players[b].name << " against " << v.players[0].name << ": median " << d[d.size() / 2] << " LU, " << d.front() << " to " << d.back());
    }
}

TEST_CASE("InstrumentModels 36-9 ensemble: computing time of eight voices")
{
    if (!qEnvironmentVariableIsSet("LUMIVIZ_36_9_TIME"))
    {
        MESSAGE("LUMIVIZ_36_9_TIME=1 measures one voice against eight (numbers only)");
        return;
    }
    constexpr int kVoices = 8;
    constexpr double kHold = 2.0;
    constexpr auto kFrames = static_cast<Frames>(kHold * kb::kBowRate);
    // The spread is a placeholder with the size of the harvest (±6 cents, 0 to 40 ms, own seed), not a decision.
    const auto voicesAt = [&](const Player& p, int string, int note) {
        std::vector<ToneJob> v;
        for (int i = 0; i < kVoices; ++i)
        {
            ToneJob job = noteOn(p, string, note, -4, kHold);
            job.seed = static_cast<std::uint64_t>(i + 1);
            job.notes.front().hz *= std::exp2((12.0 * i / (kVoices - 1) - 6.0) / 1200.0);
            job.notes.front().start = static_cast<Frames>(0.04 * kb::kBowRate * ((i * 3) % kVoices) / (kVoices - 1));
            job.lanes.push_back({std::string(lane::kExpression), {{0, 0.5}, {96000, 1.0}}});
            job.lanes.push_back({std::string(lane::kVibrato), {{0, 20.0}}});
            v.push_back(std::move(job));
        }
        return v;
    };
    std::fprintf(stderr, "%% of real time, best of 3 | core x1 | core x8 | tone x1 | tone x8, one body | tone x8, own bodies | core x8 on 8 threads\n");
    for (const Player& p : players())
    {
        std::vector<std::pair<int, int>> keys;
        for (std::size_t s = 0; s < p.performance.strings.size(); ++s) keys.emplace_back(static_cast<int>(s), p.performance.strings[s].openKey + 1);
        keys.emplace_back(static_cast<int>(p.performance.strings.size()) - 1, p.performance.strings.back().openKey + 12);
        for (const auto& [string, note] : keys)
        {
            const std::vector<ToneJob> voices = voicesAt(p, string, note);
            const kb::SectionCore section(p.core, p.performance.vibratoRate, {});
            (void)lumi::loop::computeBridgeTone(*p.core, voices.front(), *p.body, 4800, true);  // the response of the body is cached
            const auto core = [&](std::size_t i) {
                std::vector<BridgeForce> f;
                p.core->computeAtBridge(voices[i], f);
            };
            const std::function<void()> kinds[6] = {
                [&] { core(0); },
                [&] { for (std::size_t i = 0; i < voices.size(); ++i) core(i); },
                [&] { (void)lumi::loop::computeBridgeTone(*p.core, voices.front(), *p.body, kFrames, true); },
                [&] { (void)lumi::loop::computeBridgeTone(section, voices.front(), *p.body, kFrames, true); },
                [&] { for (const ToneJob& v : voices) (void)lumi::loop::computeBridgeTone(*p.core, v, *p.body, kFrames, true); },
                [&] { parallelPer(voices.size(), core, kVoices); },
            };
            double best[6] = {1e9, 1e9, 1e9, 1e9, 1e9, 1e9};
            for (int round = 0; round < 3; ++round)
                for (std::size_t k = 0; k < 6; ++k)
                {
                    const auto from = std::chrono::steady_clock::now();
                    kinds[k]();
                    best[k] = std::min(best[k], seconds(from) / kHold);
                }
            std::fprintf(stderr, "%-11s key %3d | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f\n", p.name.c_str(), note, 100.0 * best[0], 100.0 * best[1],
                         100.0 * best[2], 100.0 * best[3], 100.0 * best[4], 100.0 * best[5]);
        }
        // as the app computes: 15 threads (one per core, one stays free), each with a tone of eight voices
        const std::vector<ToneJob> voices = voicesAt(p, 0, p.performance.strings.front().openKey + 1);
        const kb::SectionCore section(p.core, p.performance.vibratoRate, {});
        double best = 1e9;
        for (int round = 0; round < 3; ++round)
        {
            const auto from = std::chrono::steady_clock::now();
            std::vector<std::thread> threads;
            for (int t = 0; t < 15; ++t) threads.emplace_back([&] { (void)lumi::loop::computeBridgeTone(section, voices.front(), *p.body, kFrames, true); });
            for (std::thread& t : threads) t.join();
            best = std::min(best, seconds(from));
        }
        std::fprintf(stderr, "%-11s 15 tones of 2 s with 8 voices on 15 threads: %.3f s, per tone %.2f %% of real time\n", p.name.c_str(), best, 100.0 * best / kHold);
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
        const std::size_t instrument = p.name.starts_with("violin") ? 0 : p.name == "viola" ? 1 : p.name == "cello" ? 2 : 3;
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
