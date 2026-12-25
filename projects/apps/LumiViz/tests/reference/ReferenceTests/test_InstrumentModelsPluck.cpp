/**
 ****************************************************************************************
 * @file   test_InstrumentModelsPluck.cpp
 * @brief  InstrumentModels, stage 34k: class 2 (plucked string) — the core `pluckedString` algorithm version 2
 *         (docs/audio/Instrumente_IC_Konzept.md step sequence 34k-7d-4 (c), (e); ZB1 a, ZN1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine. The tuned table of the round-trip filter comes from
 * `werte/zupf_umlauf.json` (34k-7d-3); the bridge (body) is checked by `test_InstrumentModelsPluckReference`, here the
 * core computes without a `Bridge` in the job (rigid bridge).
 *
 * - Table, factory, presets, values there and back; the strings of the curves equal to `pluck/Strings`.
 * - Strength from the level (GZ6 a, GZ10 a, ZD1 a, ZD2 a), tail, damper at the end of the note (ZN1 a: by 60 dB in
 *   `dampingTime`; the conductance against the sum over the round trips).
 * - The reference by the table; string and fret from the note (ZK2 a).
 * - The pedals of the harp (from IC, without the performance), determinism on threads.
 * - The second pitch measurement (`InstrumentMeasure/Fundamental`): on computed tones without or with a weak fundamental to
 *   ±1 cent; on the tones of the five with algorithm version 2 numbers only (the check ±10 cents comes with
 *   34k-7f).
 * - ZB1 a: the fingerprints of algorithm version 2 in `werte/zupf_ic.txt`, written by the core
 *   (`LUMIVIZ_PLUCK_FINGERPRINT_WRITE=1`), bit for bit. Until S224 the file carried the fingerprints of the IC template
 * (algorithm version 1, evidence of the takeover J77).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/Fundamental.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/Pedals.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "loop/CoreFile.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::pluck;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr Frames kFrames = 28800;  // 0.6 s at 48 kHz

double hzOf(int n) { return 440.0 * std::exp2((n - 69) / 12.0); }

/// The tuned table of the round-trip filter per instrument from `werte/zupf_umlauf.json` (34k-7d-3).
const std::map<std::string, List>& roundTripTables()
{
    static const std::map<std::string, List> m = [] {
        std::map<std::string, List> r;
        QFile f(QString::fromStdString((testpaths::folder() / "werte" / "zupf_umlauf.json").string()));
        if (!f.open(QIODevice::ReadOnly)) return r;
        const QJsonObject inst = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("instruments")).toObject();
        for (const Preset& v : templates())
        {
            const QJsonObject o = inst.value(QString::fromStdString(v.name)).toObject();
            r[v.name] = lumi::loop::valuesFromJson(coreType().table, o).list(kRoundTripTable);
            // S304 (RG1 a): the table of the 4' is in the file as an instrument of its own
            const QString four = QString::fromStdString(v.name) + QStringLiteral("_four_foot");
            if (inst.contains(four))
                r[v.name + "_four_foot"] = lumi::loop::valuesFromJson(coreType().table, inst.value(four).toObject()).list(kRoundTripTable);
        }
        return r;
    }();
    return m;
}

const Preset& templateValue(std::string_view name)
{
    for (const Preset& v : templates())
        if (v.name == name) return v;
    FAIL("unknown preset " << std::string(name));
    return templates().front();
}

/// The values of a preset with the tuned table, sanitized; with `withReference` the reference by the table.
Values tunedValues(const Preset& v, bool withReference = true)
{
    Values w = valuesOf(v);
    REQUIRE(roundTripTables().count(v.name) == 1);
    w.set(std::string(kRoundTripTable), roundTripTables().at(v.name));
    if (const auto four = roundTripTables().find(v.name + "_four_foot"); four != roundTripTables().end())
        w.set(std::string(kFourFootTable), four->second);
    REQUIRE(sanitizeValues(coreType().table, w).empty());
    if (withReference)
    {
        std::vector<std::string> errorText;
        const double b = normalizeByTable(cores(), kCoreName, w, &errorText);
        REQUIRE(errorText.empty());
        w.set(std::string(kReference), b);
    }
    return w;
}

std::shared_ptr<const ToneCore> coreOf(std::string_view name, bool withReference = true)
{
    // S235: a core that the factory does not accept (for example a curve without a default) otherwise shows up as a crash
    std::vector<std::string> errorText;
    std::shared_ptr<const ToneCore> k = cores().create(kCoreName, tunedValues(templateValue(name), withReference), &errorText);
    for (const std::string& f : errorText) MESSAGE(f);
    REQUIRE(k != nullptr);
    return k;
}

std::vector<float> tone(const ToneCore& k, int note, int velocityLevel, Frames hold, Frames frames = kFrames, int stringIndex = -1)
{
    ToneJob a = singleNote(note, hzOf(note), velocityLevel, hold, frames, 48000.0);
    a.notes.front().stringIndex = stringIndex;
    std::vector<float> t;
    k.compute(a, t);
    return t;
}

double rmsDb(const std::vector<float>& t, double from, double to)
{
    const auto a = static_cast<std::size_t>(from * 48000.0), e = std::min(t.size(), static_cast<std::size_t>(to * 48000.0));
    double s = 0.0;
    for (std::size_t i = a; i < e; ++i) s += double(t[i]) * t[i];
    return 10.0 * std::log10(s / std::max<std::size_t>(1, e - a) + 1e-300);
}

std::vector<double> partialTone(double f0, double stiffness, const std::vector<std::pair<int, double>>& partials, double whiteNoise, double seconds = 0.6)
{
    const int rate = 48000;
    std::vector<double> t(static_cast<std::size_t>(seconds * rate), 0.0);
    for (const auto& [k, a] : partials)
    {
        const double f = k * f0 * std::sqrt(1.0 + stiffness * k * k);
        const double tau = 1.5 / std::sqrt(double(k));
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const double s = double(i) / rate;
            t[i] += a * std::exp(-s / tau) * std::sin(2.0 * kPi * f * s + 0.7 * k);
        }
    }
    std::uint64_t z = 0x9e3779b97f4a7c15ull;
    for (double& x : t)
    {
        z = z * 6364136223846793005ull + 1442695040888963407ull;
        x += whiteNoise * (double(z >> 11) / double(1ull << 53) * 2.0 - 1.0);
    }
    return t;
}

double centBetween(double actual, double target) { return 1200.0 * std::log2(actual / target); }

/// The cases of the fingerprints: per preset low / middle / high, level 0 / −9 / −18, held for 0.4 s, 0.6 s.
struct FingerprintCase
{
    std::string name;
    std::string templateValue;
    int note, velocityLevel;
};

std::vector<FingerprintCase> fingerprintCases()
{
    std::vector<FingerprintCase> f;
    for (const Preset& v : templates())
    {
        const int lo = v.performance.noteMin, hi = v.performance.noteMax, mi = (lo + hi) / 2;
        for (const int n : {lo, mi, hi})
            for (const int s : {0, -9, -18})
                f.push_back({"zupf2_" + v.name + "_" + std::to_string(n) + "_s" + std::to_string(-s), v.name, n, s});
    }
    return f;
}

std::filesystem::path fingerprintFile() { return testpaths::folder() / "werte" / "zupf_ic.txt"; }

}  // namespace

TEST_CASE("InstrumentModels 34k-8b string set of the core pluckedString (ZG2 a)")
{
    const CoreType& type = coreType();
    CHECK(type.info.stringSet);
    REQUIRE(type.stringSetFrom);
    // `fretless` is in the group of the strings, but not in the dependencies of the round-trip table: it tunes nothing
    const ParameterSpec* fretless = nullptr;
    const ParameterSpec* table = nullptr;
    for (const ParameterSpec& a : type.table.values)
    {
        if (a.name == "fretless") fretless = &a;
        if (a.name == kRoundTripTable) table = &a;
    }
    REQUIRE(fretless != nullptr);
    REQUIRE(table != nullptr);
    CHECK(fretless->group == "Strings");
    CHECK(fretless->kind == ValueKind::Switch);
    CHECK(std::find(table->dependsOn.begin(), table->dependsOn.end(), "fretless") == table->dependsOn.end());
    CHECK(std::find(table->dependsOn.begin(), table->dependsOn.end(), "stringSet") != table->dependsOn.end());

    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const Values g = tunedValues(v, false);
        const CoreStringSet s = type.stringSetFrom(g);
        CHECK(s == stringSetOf(v.performance));
        if (!v.performance.perString())
        {
            CHECK_FALSE(s.isStringSet());  // harp, harpsichord
            continue;
        }
        REQUIRE(s.openStrings.size() == v.performance.stringSet.courses.size());
        for (std::size_t c = 0; c < s.openStrings.size(); ++c) CHECK(s.openStrings[c] == v.performance.stringSet.courses[c].openNote);
        CHECK(s.scaleLength == v.performance.stringSet.scaleLength);
        CHECK(s.frets == v.performance.stringSet.frets);
        CHECK(s.fretless == (v.name == "oud"));  // GZ1-1 a
        // the switch goes there and back
        Values switchedOver = g;
        switchedOver.set("fretless", !s.fretless);
        CHECK(type.stringSetFrom(switchedOver).fretless == !s.fretless);
        // the round-trip table does not become stale by this (its fingerprint does not depend on the switch)
        CHECK(inputsFingerprint(type.table, switchedOver, kRoundTripTable) == inputsFingerprint(type.table, g, kRoundTripTable));
    }
    CHECK(type.stringSetFrom(tunedValues(templateValue("classical_guitar"), false)).openStrings == std::vector<int>{40, 45, 50, 55, 59, 64});
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: table; factory; presets; values there and back")
{
    const CoreType& type = coreType();
    const std::vector<std::string> checkResult = checkTable(type.table);
    for (const std::string& p : checkResult) MESSAGE(p);
    CHECK(checkResult.empty());
    CHECK(type.table.algorithmVersion == 2);
    CHECK(type.info.bridgeInJob);
    REQUIRE(cores().type(kCoreName) != nullptr);
    const ParameterSpec* table = nullptr;
    for (const ParameterSpec& a : type.table.values)
        if (a.name == kRoundTripTable) table = &a;
    REQUIRE(table != nullptr);
    CHECK(table->tuned);
    CHECK(templates().size() == 6u);  // GS-4-1 a (S261): additionally the guitar in D
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // GS-4-2 a: the bridge point per course goes there and back too (the guitar in D: the sixth at the bridge point
        // of the E string)
        for (const StringCourse& c : v.performance.stringSet.courses)
            CHECK(c.bridgeKey == (v.name == "classical_guitar_6d" && &c == &v.performance.stringSet.courses.front() ? 40 : c.openNote));
        // there and back
        const Values w = valuesFrom(v.performance);
        CHECK(valuesFrom(performanceFrom(w)) == w);
        // sanitized (with a table) the performance stays, and the core is created
        const Values g = tunedValues(v, false);
        const PluckPerformance s = performanceFrom(g);
        CHECK(s.noteMin == v.performance.noteMin);
        CHECK(s.noteMax == v.performance.noteMax);
        CHECK(s.perString() == v.performance.perString());
        CHECK(!s.roundTrip.empty());
        REQUIRE(cores().create(kCoreName, g) != nullptr);
        // the strings of the curves are those of `pluck/Strings`
        if (!s.perString())
            for (int t = s.noteMin; t <= s.noteMax; ++t)
            {
                CAPTURE(t);
                const std::optional<KeyString> target = v.name == "harpsichord" ? std::optional<KeyString>(harpsichordString(t)) : harpString(t);
                const std::optional<KeyString> actual = keyStringFrom(s, t);
                REQUIRE(target.has_value() == actual.has_value());
                if (!target) continue;
                CHECK(actual->values == target->values);
                CHECK(actual->length == target->length);
                CHECK(actual->pluckPoint == target->pluckPoint);
                CHECK(actual->bridgeKey == target->bridgeKey);
            }
        else
        {
            REQUIRE(s.stringSet.courses.size() == v.performance.stringSet.courses.size());
            for (std::size_t c = 0; c < s.stringSet.courses.size(); ++c)
            {
                CHECK(s.stringSet.courses[c].openNote == v.performance.stringSet.courses[c].openNote);
                REQUIRE(s.stringSet.courses[c].strings.size() == v.performance.stringSet.courses[c].strings.size());
                for (std::size_t i = 0; i < s.stringSet.courses[c].strings.size(); ++i)
                {
                    CHECK(s.stringSet.courses[c].strings[i].values == v.performance.stringSet.courses[c].strings[i].values);
                    CHECK(s.stringSet.courses[c].strings[i].octave == v.performance.stringSet.courses[c].strings[i].octave);
                    CHECK(s.stringSet.courses[c].strings[i].lengthFactor == v.performance.stringSet.courses[c].strings[i].lengthFactor);
                }
            }
            CHECK(s.stringSet.scaleLength == v.performance.stringSet.scaleLength);
            CHECK(s.stringSet.frets == v.performance.stringSet.frets);
        }
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: strength from the velocity level; string and fret; tail")
{
    // GZ6 a: the guitar by 10^(level/20) in the displacement, tilt 0.16; GZ10 a: the harpsichord 1 dB down to pp
    const PluckPerformance g = performanceFrom(tunedValues(templateValue("classical_guitar"), false));
    const PluckNote ff = pluckNote(g, 57, -1, 0, 19200, 48000.0), pp = pluckNote(g, 57, -1, -18, 19200, 48000.0);
    REQUIRE(ff.errorText.empty());
    REQUIRE(pp.errorText.empty());
    CHECK(ff.pluck.displacement == doctest::Approx(0.004).epsilon(1e-12));
    CHECK(pp.pluck.displacement == doctest::Approx(0.004 * std::pow(10.0, -18.0 / 20.0)).epsilon(1e-12));
    CHECK(pp.pluck.tilt == -18.0);
    CHECK(pp.pluck.tiltPerLevel == 0.16);
    CHECK(ff.pluck.place == 0.16);
    const PluckPerformance c = performanceFrom(tunedValues(templateValue("harpsichord"), false));
    const PluckNote cff = pluckNote(c, 60, -1, 0, 19200, 48000.0), cpp = pluckNote(c, 60, -1, -18, 19200, 48000.0);
    REQUIRE(cff.errorText.empty());
    CHECK(20.0 * std::log10(cpp.pluck.displacement / cff.pluck.displacement) == doctest::Approx(-1.0).epsilon(1e-9));
    CHECK(cpp.pluck.tiltPerLevel == 0.0);
    // the force at C4 at ff 1.07 N (KQ30 a)
    const KeyString c4 = harpsichordString(60);
    CHECK(cff.pluck.displacement * c4.values.tension * c4.length / (c4.pluckPoint * (c4.length - c4.pluckPoint)) == doctest::Approx(1.07).epsilon(1e-9));
    // the harp: displacement and release velocity in the same ratio, no tilt (ZD1-1 a)
    const PluckPerformance h = performanceFrom(tunedValues(templateValue("concert_harp"), false));
    const PluckNote hp = pluckNote(h, 60, -1, -18, 19200, 48000.0);
    REQUIRE(hp.errorText.empty());
    CHECK(hp.pluck.tempo / hp.pluck.displacement == doctest::Approx(2.0 / 0.004).epsilon(1e-12));
    CHECK(hp.pluck.tiltPerLevel == 0.0);
    // string and fret from the note (ZK2 a): A3 (57) on the D string (index 2, fret 7) instead of the G string
    const PluckNote isOpen = pluckNote(g, 57, 2, 0, 19200, 48000.0);
    REQUIRE(isOpen.errorText.empty());
    CHECK(isOpen.bridgeKey == 50);
    CHECK(ff.bridgeKey == 55);
    CHECK(isOpen.strings.front().length == doctest::Approx(0.65 * std::exp2(-7.0 / 12.0)).epsilon(1e-12));
    CHECK_FALSE(pluckNote(g, 39, -1, 0, 19200, 48000.0).errorText.empty());  // below the lowest string
    CHECK_FALSE(pluckNote(g, 57, 5, 0, 19200, 48000.0).errorText.empty());   // A3 does not lie on the E4 string
    CHECK_FALSE(pluckNote(g, 57, -1, 0, 19200, 44100.0).errorText.empty());  // 48 kHz only
    // the tail: pre-roll, dampingTime, 20 ms (without a bridge)
    const auto k = coreOf("classical_guitar", false);
    const ToneJob a = singleNote(57, hzOf(57), 0, 19200, kFrames, 48000.0);
    CHECK(k->tail(a, 1 << 20) == static_cast<Frames>(std::ceil((kPreRoll + 0.08 + 0.02) * 48000.0)));
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: the damper at the end of the note (ZN1 a)")
{
    // the conductance: over the ramp the string falls by 60 dB — f₁ ∫₀^τ 20 lg ρ(t) dt, ρ = (1 − Z₀ G t/τ) / (1 + Z₀ G
    // t/τ), as a sum in 10,000 steps against −60 dB
    for (const auto [z0, f1, tau] : {std::tuple{0.6, 110.0, 0.08}, std::tuple{0.3, 440.0, 0.06}, std::tuple{1.2, 70.0, 0.15}})
    {
        const double G = conductanceForDecay(z0, f1, tau);
        const int n = 10000;
        double db = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double zg = z0 * G * (i + 0.5) / n;
            db += f1 * (tau / n) * 20.0 * std::log10((1.0 - zg) / (1.0 + zg));
        }
        CAPTURE(f1);
        CHECK(db == doctest::Approx(-60.0).epsilon(0.02));
    }
    // too few round trips: the strongest damper
    CHECK(conductanceForDecay(1.0, 30.0, 0.1) == doctest::Approx(0.999));
    // on the tone: after the release by about 60 dB in dampingTime (the string alone hardly decays in that time)
    for (const char* name : {"classical_guitar", "harpsichord", "lute"})
    {
        CAPTURE(std::string(name));
        const auto k = coreOf(name, false);
        const int note = std::string(name) == "harpsichord" ? 60 : 57;
        const double dampSeconds = templateValue(name).performance.dampS;
        const Frames hold = 24000;  // 0,5 s
        const std::vector<float> t = tone(*k, note, 0, hold, 72000);
        const std::vector<float> free = tone(*k, note, 0, 70000, 72000);
        const double release = kPreRoll + 0.5;
        const double previous = rmsDb(t, release - 0.05, release), after = rmsDb(t, release + dampSeconds, release + dampSeconds + 0.05);
        const double freeFalloff = rmsDb(free, release - 0.05, release) - rmsDb(free, release + dampSeconds, release + dampSeconds + 0.05);
        MESSAGE(name << ": after the release " << previous - after << " dB in " << dampSeconds << " s (without damper " << freeFalloff << " dB)");
        CHECK(previous - after - freeFalloff > 50.0);
        // before the release bit for bit as undamped
        const auto to = static_cast<std::size_t>(release * 48000.0);
        CHECK(std::equal(t.begin(), t.begin() + static_cast<std::ptrdiff_t>(to), free.begin()));
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: the reference after the table; tone and force at the bridge")
{
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const Values w = tunedValues(v, true);
        const double reference = std::get<double>(*w.find(kReference));
        CHECK(reference > 0.0);
        // the probe of the reference (middle of the key range, level 0, 1 s): peak 0.5
        const auto k = cores().create(kCoreName, w);
        const ToneJob probe = referenceProbe(coreType().table, w);
        std::vector<float> t;
        k->compute(probe, t);
        float peak = 0.0f;
        for (const float x : t) peak = std::max(peak, std::abs(x));
        CHECK(peak == doctest::Approx(0.5).epsilon(1e-3));
        // the force at the bridge: one, at the key of the bridge point, equal to the tone
        std::vector<BridgeForce> kr;
        k->computeAtBridge(probe, kr);
        REQUIRE(kr.size() == 1u);
        CHECK(kr.front().force == t);
        CHECK(kr.front().key >= 0);
    }
    // silent without a note, key −1
    const auto k = coreOf("oud", false);
    ToneJob empty;
    empty.frames = 100;
    std::vector<BridgeForce> kr;
    k->computeAtBridge(empty, kr);
    REQUIRE(kr.size() == 1u);
    CHECK(kr.front().key == -1);
    CHECK(std::all_of(kr.front().force.begin(), kr.front().force.end(), [](float x) { return x == 0.0f; }));
}

TEST_CASE("InstrumentModels 34k-7d-4 harp pedals — diagram; suggestion; bisbigliando; glissando; lane; not playable")
{
    const Pedals cDur{0, 0, 0, 0, 0, 0, 0};
    const std::vector<int> strings = harpStrings(24, 103, cDur);
    CHECK(strings.size() == 47u);
    CHECK(strings.front() == 24);
    bool ok = false;
    const Pedals d = suggestedPedals({62, 64, 66, 67, 69, 71, 73}, &ok);
    CHECK(ok);
    CHECK(d == Pedals{1, 0, 0, 1, 0, 0, 0});
    const Pedals frozen{0, 0, 1, 0, 0, 0, 0};
    CHECK(stringsFor(65, frozen).size() == 2u);
    CHECK_FALSE(playable(64, frozen));
    const std::vector<int> gl = glissandoNotes(24, 103, 60, 72, cDur);
    CHECK(gl == std::vector<int>{60, 62, 64, 65, 67, 69, 71, 72});
    CHECK(glissandoNotes(24, 103, 72, 60, cDur).front() == 72);
    (void)suggestedPedals({60, 61, 62, 63, 64, 65, 66, 67}, &ok);
    CHECK_FALSE(ok);
    std::vector<PedalNote> chromatic;
    for (int n = 60; n <= 72; ++n) chromatic.push_back({0.25 * (n - 60), n});
    const std::vector<PedalPoint> lane = suggestedPedalLane(chromatic);
    CHECK(lane.size() > 1u);
    for (const PedalNote& cn : chromatic)
    {
        const PedalPoint* valid = &lane.front();
        for (const PedalPoint& st : lane)
            if (st.fromS <= cn.fromS) valid = &st;
        CAPTURE(cn.note);
        CHECK(playable(cn.note, valid->pedals));
    }
    const std::vector<int> withD = harpStrings(24, 103, d);
    CHECK(std::find(withD.begin(), withD.end(), 66) != withD.end());
    CHECK(std::find(withD.begin(), withD.end(), 65) == withD.end());
}

TEST_CASE("InstrumentModels S304 Stops of the harpsichord: the strings of the 4' (GZ12 a; RG3 a)")
{
    double previous = 10.0;
    for (int t = 29; t <= 89; ++t)
    {
        CAPTURE(t);
        const KeyString v = harpsichordFourFoot(t);
        CHECK(v.length < previous);
        previous = v.length;
        // an octave above the key, tuned at the rigid bridge (EK1 a)
        CHECK(std::abs(centBetween(roundtrip::fundamentalOfString(v.values, v.length), hzOf(t + 12))) < 0.3);  // the causal loss pulls the tone by up to
                                                                                                               // 0.19 cents
        const double share = 1.0 - v.pluckPoint / v.length;  // from the nut
        CHECK(share > 0.03);
        CHECK(share <= 0.5 + 1e-12);
        CHECK(v.values.diameter <= harpsichordString(t).values.diameter);
    }
    // against Taskin 1769 (c 605, c' 337, c'' 163 mm)
    CHECK(harpsichordFourFoot(48).length == doctest::Approx(0.605).epsilon(0.05));
    CHECK(harpsichordFourFoot(60).length == doctest::Approx(0.337).epsilon(0.05));
    CHECK(harpsichordFourFoot(72).length == doctest::Approx(0.163).epsilon(0.05));
}

TEST_CASE("InstrumentModels S304 Stops of the harpsichord: switches; manuals; coupler; buff stop (RG1 a to RG3 a)")
{
    const std::shared_ptr<const ToneCore> k = coreOf("harpsichord");
    const CoreType& type = coreType();
    // only the harpsichord reads the switches
    for (const Preset& v : templates())
        for (const std::string_view name : kRegisterNames) CHECK(type.readsLane(valuesOf(v), name) == (v.name == "harpsichord"));
    // only the harp reads the pedals
    for (const Preset& v : templates())
        for (const char* pedal : {"pedalC", "pedalB"}) CHECK(type.readsLane(valuesOf(v), pedal) == (v.name == "concert_harp"));

    using Status = std::vector<std::pair<const char*, double>>;
    const auto play = [&](int note, const Status& status, Manual manual = Manual::Bottom) {
        ToneJob a = singleNote(note, hzOf(note), 0, 19200, kFrames, 48000.0);
        a.notes.front().manual = manual;
        for (const auto& [name, value] : status) a.lanes.push_back({name, {{0, value}}});
        std::vector<float> t;
        k->compute(a, t);
        return t;
    };
    const auto peak = [](const std::vector<float>& t) {
        float m = 0.0f;
        for (const float x : t) m = std::max(m, std::abs(x));
        return static_cast<double>(m);
    };
    for (const int note : {41, 60, 77})
    {
        CAPTURE(note);
        // without a lane the back 8' alone
        const std::vector<float> back = play(note, {});
        CHECK(peak(back) > 0.01);
        CHECK(play(note, {{"eightBack", 1.0}, {"eightFront", 0.0}, {"fourFoot", 0.0}}) == back);
        // no register on = silent
        CHECK(peak(play(note, {{"eightBack", 0.0}})) == 0.0);

        const std::vector<float> front = play(note, {{"eightBack", 0.0}, {"eightFront", 1.0}});
        const std::vector<float> four = play(note, {{"eightBack", 0.0}, {"fourFoot", 1.0}});
        CHECK(peak(front) > 0.01);
        CHECK(peak(four) > 0.003);
        CHECK(front != back);
        // the pitch: the same at the front (−2 cents), the 4' an octave higher
        const auto hz = [&](const std::vector<float>& t, double target) {
            const std::vector<double> d(t.begin(), t.end());
            const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, target, 0.03, 0.35);
            return centBetween(g.hz * std::sqrt(1.0 + g.stiffness), target);
        };
        const double centBack = hz(back, hzOf(note)), centFront = hz(front, hzOf(note)), centFourFoot = hz(four, hzOf(note + 12));
        MESSAGE("Key ", note, ": back ", centBack, ", front ", centFront, ", 4' ", centFourFoot, " cents; peak ", peak(back), " / ",
                peak(front), " / ", peak(four));
        CHECK(std::abs(centFront - centBack + 2.0) < 1.0);
        CHECK(std::abs(centFourFoot) < 5.0);

        // at the rigid bridge the registers are independent: together the sum sounds
        const std::vector<float> all = play(note, {{"eightFront", 1.0}, {"fourFoot", 1.0}});
        double rest = 0.0;
        for (std::size_t i = 0; i < all.size(); ++i) rest = std::max(rest, std::abs(double(all[i]) - back[i] - front[i] - four[i]));
        CHECK(rest < 1e-5);

        // the upper manual lifts only the front 8'; without the coupler the lower one does not play it
        CHECK(peak(play(note, {}, Manual::Top)) == 0.0);
        CHECK(play(note, {{"eightFront", 1.0}, {"fourFoot", 1.0}}, Manual::Top) == front);
        CHECK(play(note, {{"eightFront", 1.0}, {"coupler", 0.0}}) == back);
        CHECK(peak(play(note, {{"eightBack", 0.0}, {"eightFront", 1.0}, {"coupler", 0.0}})) == 0.0);

        // the buff stop acts on the back 8', not on the others (RG1 a)
        const std::vector<float> lute = play(note, {{"buffStop", 1.0}});
        CHECK(lute != back);  // how strongly it damps is checked by 34k-7d-6
        CHECK(play(note, {{"eightBack", 0.0}, {"eightFront", 1.0}, {"buffStop", 1.0}}) == front);
        CHECK(play(note, {{"eightBack", 0.0}, {"fourFoot", 1.0}, {"buffStop", 1.0}}) == four);
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: determinism on threads")
{
    const auto k = coreOf("classical_guitar", false);
    const std::vector<float> a = tone(*k, 52, 0, 19200);
    std::vector<std::vector<float>> q(2);
    parallelPer(2, [&](std::size_t i) { q[i] = tone(*k, 52, 0, 19200); }, 2);
    CHECK(a == q[0]);
    CHECK(a == q[1]);
}

TEST_CASE("InstrumentModels 34k-7d-4 core pluckedString: the fingerprints in werte/zupf_ic.txt (ZB1 a)")
{
    std::map<std::string, std::shared_ptr<const ToneCore>> cores_;
    for (const Preset& v : templates()) cores_[v.name] = coreOf(v.name, true);
    const std::vector<FingerprintCase> cases = fingerprintCases();
    std::vector<std::string> actual(cases.size());
    parallelPer(cases.size(), [&](std::size_t i) {
        const FingerprintCase& f = cases[i];
        actual[i] = fingerprint(tone(*cores_.at(f.templateValue), f.note, f.velocityLevel, 19200));
    });
    if (const char* s = std::getenv("LUMIVIZ_PLUCK_FINGERPRINT_WRITE"); s != nullptr && std::string(s) == "1")
    {
        std::ofstream o(fingerprintFile(), std::ios::binary);
        o << "# Abdruecke des Kerns pluckedString, Rechenfassung 2 (34k-7d-4, S224; ZB1 a) - vom Kern geschrieben, nicht von Hand\n"
             "# aendern: LUMIVIZ_PLUCK_FINGERPRINT_WRITE=1 im Fall \"die Abdruecke in werte/zupf_ic.txt\" (test_InstrumentModelsZupf.cpp)\n"
             "# VERMERK: bis S224 trug diese Datei die Abdruecke der IC-Vorlage (Rechenfassung 1, InstrumentsCalculation 4409088,\n"
             "#   docs/modellierung/anbindung-ic/abdruck_zupf.cpp) - Beleg der Uebernahme J77, abgeschlossen; Rechenfassung 2 ersetzt\n"
             "#   sie (ZB1 a, Journal J81)\n"
             "# VERMERK: S229 die Harfe neu (HM2 a, Journal J82: Verlust der Metallsaiten)\n"
             "# VERMERK: S231 alle neu (EK1 a, Journal J83: jede Saite ueber ihren Zug auf den Grundton am starren Steg gestimmt)\n"
             "# VERMERK: S260 die Oud neu (GS7-3-1 a, Journal J94: 16 Buende, Tafel neu, Faelle an 36 / 56 / 76)\n"
             "# abdruck <name> <sha256>: je Vorlage tief / mitte / hoch, Stufe 0 / -9 / -18 (_s<betrag>), 0,4 s gehalten, 28800 Frames\n"
             "#   bei 48 kHz, ohne Steg im Auftrag (starrer Steg), mit der Tafel aus werte/zupf_umlauf.json und dem Bezug nach der Tafel\n";
        for (std::size_t i = 0; i < cases.size(); ++i) o << "abdruck " << cases[i].name << " " << actual[i] << "\n";
        MESSAGE("written: " << fingerprintFile().string());
        return;
    }
    std::map<std::string, std::string> target;
    std::ifstream f(fingerprintFile());
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string kind, name, value;
        if (z >> kind >> name >> value && kind == "abdruck") target[name] = value;
    }
    REQUIRE_MESSAGE(target.size() == cases.size(), "werte/zupf_ic.txt does not fit - LUMIVIZ_PLUCK_FINGERPRINT_WRITE=1 writes it anew");
    for (std::size_t i = 0; i < cases.size(); ++i)
    {
        CAPTURE(cases[i].name);
        CHECK(actual[i] == target[cases[i].name]);
    }
}

TEST_CASE("InstrumentModels 34k-3 second pitch measurement: fundamental from the partials without and with a weak fundamental")
{
    using lumi::measure::fundamentalFromPartials;
    // (1) without a fundamental: G2 + 13.7 cents, partials 2 … 10, noise −80 dB
    {
        const double f0 = hzOf(43) * std::exp2(13.7 / 1200.0);
        std::vector<std::pair<int, double>> tt;
        for (int k = 2; k <= 10; ++k) tt.emplace_back(k, 1.0 / k);
        const std::vector<double> t = partialTone(f0, 0.0, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, hzOf(43));
        REQUIRE(g.found);
        MESSAGE("without fundamental: " << centBetween(g.hz, f0) << " cents off from " << g.partials << " partials, B = " << g.stiffness);
        CHECK(std::abs(centBetween(g.hz, f0)) < 1.0);
        CHECK(g.partials == 9);
        // YIN (B2) as the median of the voiced frames (number only)
        const lumi::measure::Pitch y = lumi::measure::pitch(t, 48000, 30.0, 3000.0);
        std::vector<double> hz;
        for (const double x : y.hz)
            if (x > 0.0) hz.push_back(x);
        if (!hz.empty())
        {
            std::nth_element(hz.begin(), hz.begin() + hz.size() / 2, hz.end());
            MESSAGE("YIN on the same tone: " << centBetween(hz[hz.size() / 2], f0) << " Cent (Median)");
        }
    }
    // (2) weak fundamental (−40 dB) on a stiff string: A1 − 21.3 cents, B = 3·10⁻⁴, partials 1 … 12
    {
        const double f0 = hzOf(33) * std::exp2(-21.3 / 1200.0);
        std::vector<std::pair<int, double>> tt = {{1, 0.01}};
        for (int k = 2; k <= 12; ++k) tt.emplace_back(k, 1.0 / k);
        const std::vector<double> t = partialTone(f0, 3e-4, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, hzOf(33));
        REQUIRE(g.found);
        MESSAGE("weak fundamental, stiff: " << centBetween(g.hz, f0) << " cents off from " << g.partials << " partials, B = " << g.stiffness);
        CHECK(std::abs(centBetween(g.hz, f0)) < 1.0);
        CHECK(g.stiffness == doctest::Approx(3e-4).epsilon(0.1));
    }
    // (3) the estimate off by 40 cents: the second pass finds the tone
    {
        const double f0 = hzOf(57);
        std::vector<std::pair<int, double>> tt;
        for (int k = 2; k <= 8; ++k) tt.emplace_back(k, 1.0);
        const std::vector<double> t = partialTone(f0, 0.0, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, f0 * std::exp2(40.0 / 1200.0));
        REQUIRE(g.found);
        CHECK(std::abs(centBetween(g.hz, f0)) < 1.0);
    }
    // (4) nothing without a signal
    CHECK_FALSE(fundamentalFromPartials(std::vector<double>(28800, 0.0), 48000, 110.0).found);
    CHECK_FALSE(fundamentalFromPartials(std::vector<double>(2000, 0.0), 48000, 110.0).found);
}

TEST_CASE("InstrumentModels 34k-7d-4 second pitch measurement on the tones of the five (numbers only)")
{
    // the check ±10 cents at every key comes with 34k-7f; here, how far off algorithm version 2 is with a rigid bridge
    for (const Preset& v : templates())
    {
        const auto k = coreOf(v.name, false);
        const int n = v.performance.noteMax - v.performance.noteMin + 1;
        std::vector<double> cent(static_cast<std::size_t>(n), 0.0);
        parallelPer(static_cast<std::size_t>(n), [&](std::size_t i) {
            const int note = v.performance.noteMin + static_cast<int>(i);
            const std::vector<float> t = tone(*k, note, 0, 28800);
            const std::vector<double> d(t.begin(), t.end());
            const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, hzOf(note));
            cent[i] = g.found ? centBetween(g.hz, hzOf(note)) : 1e9;
        });
        double worst = 0.0;
        int where = v.performance.noteMin, above10 = 0, without = 0;
        for (int i = 0; i < n; ++i)
        {
            const double c = cent[static_cast<std::size_t>(i)];
            if (c > 1e8)
            {
                ++without;
                continue;
            }
            if (std::abs(c) > 10.0) ++above10;
            if (std::abs(c) > std::abs(worst))
            {
                worst = c;
                where = v.performance.noteMin + i;
            }
        }
        MESSAGE(v.name << ": " << n << " keys, worst " << worst << " Cent at " << where << ", above 10 cents " << above10
                       << ", without a result " << without);
        CHECK(without == 0);
    }
}

namespace
{
constexpr Frames kS = 48000;  // one second at the rate of the core

ChainNote chainNote(Frames start, Frames end, int note, int stringIndex, int fret, Slur slur = Slur::New)
{
    ChainNote n;
    n.start = start;
    n.end = end;
    n.note = note;
    n.hz = hzOf(note);
    n.stringIndex = stringIndex;
    n.fret = fret;
    n.slur = slur;
    return n;
}

ToneJob chainJob(std::vector<ChainNote> notes, Frames frames, std::vector<Lane> lanes = {})
{
    ToneJob a;
    a.rate = 48000.0;
    a.frames = frames;
    a.notes = std::move(notes);
    a.lanes = std::move(lanes);
    return a;
}

std::vector<float> toneOf(const ToneCore& k, const ToneJob& a)
{
    std::vector<float> t;
    k.compute(a, t);
    return t;
}

/// The pitch against `note` in cents, from the partials in the excerpt from `ab` on for `duration` seconds.
double centAt(const std::vector<float>& t, double from, double duration, int note)
{
    const std::vector<double> d(t.begin(), t.end());
    const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, hzOf(note), from, duration);
    REQUIRE(g.found);
    return centBetween(g.hz, hzOf(note));
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8c placement run: the delay of the term between the positions of the grid")
{
    // Guitar string 1 (course 5, E4): a bend from fret 5 by one semitone runs over the grid 5 … 6; between the positions
    // against `filterAn` at the exact placement
    const PluckPerformance s = performanceFrom(tunedValues(templateValue("classical_guitar"), false));
    const auto e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(), [](const RoundTripEntry& u) { return u.course == 5 && u.string == 0; });
    REQUIRE(e != s.roundTrip.end());
    roundtrip::StringTable table = e->table;
    table.frets = s.stringSet.frets;
    table.scaleLength = s.stringSet.scaleLength;
    const roundtrip::StringValues& values = s.stringSet.courses[5].strings[0].values;
    const HandPath path(48000.0, 69, {}, {{0, 0.0}, {kS, 1.0}}, false, 20.0);
    const PlacementRun run(table, values, 5.0, path, 96);
    REQUIRE(run.valid());
    CHECK(run.placementAt(0) == doctest::Approx(5.0));
    CHECK(run.placementAt((96 + kS) * 2) == doctest::Approx(6.0));
    double worst = 0.0;
    for (const double placement : {5.0, 5.03, 5.0625, 5.37, 5.5, 5.81, 5.99})
    {
        CAPTURE(placement);
        const std::optional<roundtrip::RoundTripFilter> actual = run.filterAt(placement);
        const std::optional<roundtrip::RoundTripFilter> target = roundtrip::filterAt(table, values, placement);
        REQUIRE(actual.has_value());
        REQUIRE(target.has_value());
        CHECK(actual->chain == target->chain);
        CHECK(actual->loss == target->loss);
        // the difference in the delay of the term against the period of the fundamental, in cents
        const double period = roundtrip::kRate / roundtrip::fundamentalOfString(values, run.lengthAt(placement));
        const double d = (actual->delayWhole + actual->termDelay) - (target->delayWhole + target->termDelay);
        const double cent = 1200.0 / std::numbers::ln2 * d / period;
        worst = std::max(worst, std::abs(cent));
        CHECK(std::abs(cent) < 0.01);
    }
    MESSAGE("Grid " << kPlacementGrid << " semitone: largest difference " << worst << " Cent");
}

TEST_CASE("InstrumentModels 34k-8c chain at the core: Bend; Slide; Legato; Vibrato at the rigid bridge (GZ9 a; ZG3 b)")
{
    const auto k = coreOf("classical_guitar", false);
    const Frames longLength = 16 * kS / 10;  // 1,6 s

    SUBCASE("Bend by two semitones: at the target ±10 cents")
    {
        // string 1 (course 5, E4), fret 7 (B4), bend 0.3 … 0.6 s to +200 cents
        const ToneJob a = chainJob({chainNote(0, 15 * kS / 10, 71, 5, 7)}, longLength,
                                          {Lane{std::string(lane::kBend), {{3 * kS / 10, 0.0}, {6 * kS / 10, 200.0}}}});
        CHECK(checkJob(a).empty());
        const std::vector<float> t = toneOf(*k, a);
        const double previous = centAt(t, 0.05, 0.2, 71), target = centAt(t, 0.9, 0.5, 73);
        const double fresh = centAt(tone(*k, 73, 0, 15 * kS / 10, longLength, 5), 0.9, 0.5, 73);
        MESSAGE("Bend: before " << previous << " cents at 71, at the target " << target << " cents at 73, freshly plucked " << fresh);
        CHECK(std::abs(previous) <= 10.0);
        CHECK(std::abs(target) <= 10.0);
        CHECK(std::abs(target - fresh) <= 1.0);  // at the rigid bridge like the fretted pitch (S200: 0.1 cent)
    }
    SUBCASE("Slide over five frets: at the target ±10 cents")
    {
        // string 3 (course 3, G3), fret 2 → 7
        const ToneJob a = chainJob({chainNote(0, 3 * kS / 10, 57, 3, 2), chainNote(3 * kS / 10, 15 * kS / 10, 62, 3, 7, Slur::Slide)}, longLength);
        CHECK(checkJob(a).empty());
        const std::vector<float> t = toneOf(*k, a);
        const double previous = centAt(t, 0.03, 0.15, 57), target = centAt(t, 0.8, 0.6, 62);
        const double fresh = centAt(tone(*k, 62, 0, 15 * kS / 10, longLength, 3), 0.8, 0.6, 62);
        MESSAGE("Slide: before " << previous << " cents at 57, at the target " << target << " cents at 62, freshly plucked " << fresh);
        CHECK(std::abs(previous) <= 10.0);
        CHECK(std::abs(target) <= 10.0);
        CHECK(std::abs(target - fresh) <= 1.0);
    }
    SUBCASE("Legato: the hand jumps and at the target ±10 cents")
    {
        const ToneJob a = chainJob({chainNote(0, 3 * kS / 10, 69, 5, 5), chainNote(3 * kS / 10, 15 * kS / 10, 71, 5, 7, Slur::Legato)}, longLength);
        const std::vector<float> t = toneOf(*k, a);
        const double target = centAt(t, 0.5, 0.6, 71);
        const double fresh = centAt(tone(*k, 71, 0, 15 * kS / 10, longLength, 5), 0.5, 0.6, 71);
        MESSAGE("Legato: at the target " << target << " cents at 71, freshly plucked " << fresh);
        CHECK(std::abs(target) <= 10.0);
        CHECK(std::abs(target - fresh) <= 1.0);
    }
    SUBCASE("Vibrato: the pitch oscillates around the note")
    {
        const ToneJob a = chainJob({chainNote(0, 15 * kS / 10, 69, 5, 5)}, longLength, {Lane{std::string(lane::kVibrato), {{0, 30.0}}}});
        const std::vector<float> t = toneOf(*k, a);
        const double center = centAt(t, 0.2, 1.0, 69);
        double low = 1e9, high = -1e9;
        for (double from = 0.2; from < 1.2; from += 0.02)
        {
            const double c = centAt(t, from, 0.06, 69);
            low = std::min(low, c);
            high = std::max(high, c);
        }
        MESSAGE("Vibrato 30 cents: on average " << center << " cents, within 60 ms from " << low << " to " << high);
        CHECK(std::abs(center) <= 10.0);
        CHECK(high - low >= 15.0);
    }
    SUBCASE("without motion bit for bit like the single note; a lane without points moves nothing")
    {
        const std::vector<float> single = tone(*k, 69, 0, kS / 2, kS, 5);
        CHECK(toneOf(*k, chainJob({chainNote(0, kS / 2, 69, 5, 5)}, kS, {Lane{std::string(lane::kBend), {}}})) == single);
        // a newly plucked second note does not belong to the chain (the core computes the first)
        CHECK(toneOf(*k, chainJob({chainNote(0, kS / 2, 69, 5, 5), chainNote(kS / 4, kS / 2, 71, 5, 7)}, kS)) == single);
    }
    SUBCASE("a slurred note on another string: silent")
    {
        const std::vector<float> t =
            toneOf(*k, chainJob({chainNote(0, 3 * kS / 10, 69, 5, 5), chainNote(3 * kS / 10, kS, 71, 4, 12, Slur::Legato)}, kS));
        CHECK(std::all_of(t.begin(), t.end(), [](float x) { return x == 0.0f; }));
    }
    SUBCASE("in pieces bit for bit as in one piece (NK1 a)")
    {
        const ToneJob a = chainJob({chainNote(0, 3 * kS / 10, 57, 3, 2), chainNote(3 * kS / 10, kS, 62, 3, 7, Slur::Slide)}, kS,
                                          {Lane{std::string(lane::kVibrato), {{0, 20.0}}}});
        std::vector<BridgeForce> whole;
        k->computeAtBridge(a, whole);
        const std::unique_ptr<BridgeCalculation> r = k->beginAtBridge(a);
        REQUIRE(r);
        std::vector<float> pieces;
        for (Frames f = 0; f < a.frames; f += 1000)
        {
            std::vector<BridgeForce> part;
            r->advance(std::min<Frames>(1000, a.frames - f), part);
            pieces.insert(pieces.end(), part.front().force.begin(), part.front().force.end());
        }
        CHECK(pieces == whole.front().force);
    }
}

TEST_CASE("InstrumentModels 34k-8c chain at the core: lute with a course; oud without frets; harp without a set")
{
    const Frames longLength = 16 * kS / 10;
    SUBCASE("Lute: Bend on a course of two strings")
    {
        const PluckPerformance& s = templateValue("lute").performance;
        std::size_t c = 0;
        while (c < s.stringSet.courses.size() && s.stringSet.courses[c].strings.size() < 2) ++c;
        REQUIRE(c < s.stringSet.courses.size());
        const int note = s.stringSet.courses[c].openNote + 5;
        CAPTURE(c);
        const auto k = coreOf("lute", false);
        const ToneJob a = chainJob({chainNote(0, 15 * kS / 10, note, static_cast<int>(c), 5)}, longLength,
                                          {Lane{std::string(lane::kBend), {{3 * kS / 10, 0.0}, {5 * kS / 10, 100.0}}}});
        const std::vector<float> t = toneOf(*k, a);
        const double target = centAt(t, 0.8, 0.6, note + 1);
        const double fresh = centAt(tone(*k, note + 1, 0, 15 * kS / 10, longLength, static_cast<int>(c)), 0.8, 0.6, note + 1);
        MESSAGE("Lute course " << c << ": at the target " << target << " cents, freshly plucked " << fresh);
        CHECK(std::abs(target) <= 10.0);
        CHECK(std::abs(target - fresh) <= 1.0);
    }
    SUBCASE("Oud: a slide without frets and at the target ±10 cents")
    {
        const PluckPerformance& s = templateValue("oud").performance;
        REQUIRE(s.stringSet.fretless);
        const int c = 3;
        const int note = s.stringSet.courses[3].openNote + 2;
        const auto k = coreOf("oud", false);
        const ToneJob a = chainJob({chainNote(0, 3 * kS / 10, note, c, 2), chainNote(6 * kS / 10, longLength, note + 4, c, 6, Slur::Slide)}, longLength);
        const std::vector<float> t = toneOf(*k, a);
        const double target = centAt(t, 0.9, 0.6, note + 4);
        MESSAGE("Oud: at the target " << target << " Cent");
        CHECK(std::abs(target) <= 10.0);
    }
    SUBCASE("Harp: slurred notes change nothing (no string set)")
    {
        const auto k = coreOf("concert_harp", false);
        const std::vector<float> single = toneOf(*k, chainJob({chainNote(0, kS / 2, 60, -1, -1)}, kS));
        CHECK(toneOf(*k, chainJob({chainNote(0, kS / 2, 60, -1, -1), chainNote(kS / 4, kS, 62, -1, -1, Slur::Legato)}, kS,
                                      {Lane{std::string(lane::kBend), {{0, 100.0}}}})) == single);
    }
}

TEST_CASE("InstrumentModels 34k-8c compute time of the chain (numbers only)")
{
    const auto k = coreOf("classical_guitar", false);
    const Frames longLength = 2 * kS;
    // three runs each, the smallest; setup (beginAtBridge) and loop separately — compare seconds only within the same run
    const auto time = [&](const ToneJob& a) {
        std::pair<double, double> best{1e9, 1e9};
        for (int r = 0; r < 3; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<BridgeCalculation> s = k->beginAtBridge(a);
            const auto t1 = std::chrono::steady_clock::now();
            std::vector<BridgeForce> force;
            s->advance(a.frames, force);
            const auto t2 = std::chrono::steady_clock::now();
            best.first = std::min(best.first, std::chrono::duration<double>(t1 - t0).count());
            best.second = std::min(best.second, std::chrono::duration<double>(t2 - t1).count());
        }
        return best;
    };
    const auto fixed = time(chainJob({chainNote(0, longLength, 69, 5, 5)}, longLength));
    const auto bend = time(chainJob({chainNote(0, longLength, 69, 5, 5)}, longLength, {Lane{std::string(lane::kBend), {{kS / 4, 0.0}, {kS / 2, 200.0}}}}));
    const auto vibrato = time(chainJob({chainNote(0, longLength, 69, 5, 5)}, longLength, {Lane{std::string(lane::kVibrato), {{0, 30.0}}}}));
    const auto row = [&](const std::string& what, std::pair<double, double> z) {
        MESSAGE(what << ": setup " << z.first << " s, loop " << z.second << " s = " << 100.0 * z.second / 2.0 << " % of real time");
    };
    MESSAGE("Guitar 69 on string 1, 2 s at the rigid bridge, each the smallest of three runs:");
    row("fest", fixed);
    row("Bend 0,25 … 0,5 s", bend);
    row("Vibrato 30 Cent", vibrato);
    CHECK(vibrato.second > 0.0);
}
