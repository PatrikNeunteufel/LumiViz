/**
 ****************************************************************************************
 * @file   test_InstrumentTuning.cpp
 * @brief  Stage 34f-3/34f-4: tuned values and the reference as a tool, and their guard over the bundled
 *         instruments (docs/audio/Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound and without the engine. A test core (`testTuned`: a sine whose frequency is carried by a tuned curve, with
 * a reference `outputReference`) shows tuning, fingerprint, reference and when the guard turns red. The guard itself
 * reads every `asset/loop/instruments/*.lvinst` from the working directory (start the test exe from the project root): no
 * tuned value is stale (via the fingerprint, without computing), the reference equals the newly computed one. Today no
 * bundled instrument carries tuned values or a reference (the families come from 34g on) — then it reports that.
 * Red: `InstrumentTuneTool <file.lvinst> --reference`, then `python asset/loop/instrument_catalog.py`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;
using lumi::measure::TunedValues;
using lumi::measure::Tuner;

namespace
{

/// Raw, the tone has the amplitude 3 — the reference becomes 6.
constexpr double kRaw = 3.0;

class Tuned final : public ToneCore
{
public:
    explicit Tuned(const Values& w) : m_t60(w.number("t60")), m_reference(w.number("outputReference")), m_pitch(w.curve("pitch")) {}

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override
    {
        return std::min<Frames>(maximum, std::llround(m_t60 * job.rate));
    }

    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities*) const override
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        for (const ChainNote& n : job.notes)
        {
            const double hz = valueAtNote(m_pitch, n.note, Scale::Logarithmic);
            for (Frames f = n.start; f < job.frames; ++f)
            {
                const double t = static_cast<double>(f - n.start) / job.rate;
                tone[static_cast<std::size_t>(f)] +=
                    static_cast<float>(kRaw * std::exp(-kLn1000 * t / m_t60) * std::sin(2.0 * std::numbers::pi * hz * t + 0.5) / m_reference);
            }
        }
    }

private:
    double m_t60, m_reference;
    Curve m_pitch;
};

ParameterSpec number(std::string name, double from, double to, double defaultValue, bool definesSound = true)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = "Main";
    a.kind = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.from = from;
    a.to = to;
    a.defaultValue = defaultValue;
    a.evidenceLevel = EvidenceLevel::Source;
    a.definesSound = definesSound;
    a.sources = {"lumiviz"};
    return a;
}

CoreType checkType()
{
    CoreType t;
    t.table.core = "testTuned";
    t.table.title = "Test tuned";
    t.table.noteMin = 48;
    t.table.noteMax = 72;
    t.table.groups = {"Main"};
    t.table.values.push_back(number("t60", 0.1, 10.0, 2.0));
    t.table.values.push_back(number("outputReference", 1e-6, 1e6, 1.0, false));
    ParameterSpec p;
    p.name = "pitch";
    p.title = "Pitch";
    p.group = "Main";
    p.kind = ValueKind::Curve;
    p.rendering = Rendering::Curve;
    p.unit = "Hz";
    p.from = 1.0;
    p.to = 20000.0;
    p.defaultValue = Curve{};
    p.tuned = true;
    t.table.values.push_back(p);
    t.table.referenceValue = "outputReference";
    t.info.computePath = ComputePath::Note;
    t.create = [](const Values& w) { return std::make_shared<const Tuned>(w); };
    return t;
}

/// The tuner of the test core: the pitch per note equal-tempered, higher by t60 cents (so that it depends on t60).
Tuner checkTuner(int* calls = nullptr)
{
    return Tuner{"testTuned", [calls](const Factory&, const Values& w, const std::vector<std::string>&) {
                       if (calls != nullptr) ++*calls;
                       Curve k;
                       k.evidenceLevel = EvidenceLevel::Calculation;
                       k.origin = "tuned by the test tuner";
                       k.sources = {"lumiviz"};
                       for (int n = 48; n <= 72; n += 12) k.points.push_back({n, 440.0 * std::exp2((n - 69 + w.number("t60") / 100.0) / 12.0)});
                       return TunedValues{{"pitch", k}};
                   }};
}

Values start()
{
    Values w;
    w.set("t60", 2.0);
    w.set("outputReference", 1.0);
    w.set("pitch", Curve{});
    return w;
}

}  // namespace

TEST_CASE("Instrument tuning 34f: the table with a reference is valid and the probe lies in the middle at velocity level 0")
{
    const CoreType t = checkType();
    CHECK(checkTable(t.table).empty());
    const ToneJob p = referenceProbe(t.table);
    REQUIRE(p.notes.size() == 1);
    CHECK(p.notes.front().note == 60);
    CHECK(p.notes.front().hz == doctest::Approx(261.6255653).epsilon(1e-9));
    CHECK(p.velocityLevel == 0);
    CHECK(p.frames == 48000);
    // a reference that is not a number makes the table invalid
    CoreType wrongButton = checkType();
    wrongButton.table.referenceValue = "pitch";
    CHECK_FALSE(checkTable(wrongButton.table).empty());
    // the reference does not count toward the fingerprint of the tuned value
    Values a = start(), b = start();
    b.set("outputReference", 7.0);
    CHECK(inputsFingerprint(t.table, a, "pitch") == inputsFingerprint(t.table, b, "pitch"));
    b.set("t60", 3.0);
    CHECK(inputsFingerprint(t.table, a, "pitch") != inputsFingerprint(t.table, b, "pitch"));
}

TEST_CASE("Instrument tuning 34f: tune; remember the fingerprint; set the reference — after that nothing is stale")
{
    Factory factory;
    REQUIRE(factory.registerType(checkType()).empty());
    int calls = 0;
    const std::vector<Tuner> list{checkTuner(&calls)};
    Values w = start();
    CHECK(lumi::measure::staleValues(factory, "testTuned", w) == std::vector<std::string>{"pitch"});

    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(factory, list, "testTuned", w, false, true);
    CHECK(b.errorText.empty());
    CHECK(b.tuned == std::vector<std::string>{"pitch"});
    CHECK(calls == 1);
    REQUIRE(b.withReference);
    CHECK(b.referenceBefore == 1.0);
    CHECK(b.reference == doctest::Approx(kRaw / kNormPeak).epsilon(0.01));
    CHECK(b.changed());
    CHECK(lumi::measure::staleValues(factory, "testTuned", w).empty());
    CHECK_FALSE(lumi::measure::referenceStale(factory, "testTuned", w));

    // a second run does nothing (the reference is the same bit for bit)
    const lumi::measure::TuningReport second = lumi::measure::tuneAndNormalize(factory, list, "testTuned", w, false, true);
    CHECK(second.tuned.empty());
    CHECK(calls == 1);
    CHECK_FALSE(second.changed());
    // with `all` it tunes anyway
    CHECK(lumi::measure::tuneAndNormalize(factory, list, "testTuned", w, true, false).tuned == std::vector<std::string>{"pitch"});
    CHECK(calls == 2);
}

TEST_CASE("Instrument tuning 31g: the signal stops it — in pool tasks and through catch(std::exception) and the values stay; without it the same bit for bit")
{
    Factory factory;
    REQUIRE(factory.registerType(checkType()).empty());
    // with a signal that is never set, the same as without
    Values without = start(), included = start();
    std::atomic<bool> signal{false};
    (void)lumi::measure::tuneAndNormalize(factory, {checkTuner()}, "testTuned", without, true, true);
    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(factory, {checkTuner()}, "testTuned", included, true, true, &signal);
    CHECK_FALSE(b.cancelled);
    CHECK(b.changed());
    CHECK(included == without);
    // the signal comes in the middle of tuning, two pools deep; whoever catches std::exception does not catch the abort
    std::atomic<int> after{0};
    const Tuner longLength{"testTuned", [&](const Factory&, const Values&, const std::vector<std::string>&) -> TunedValues {
                           lumi::measure::parallelCancellable(4, [&](std::size_t) {
                               lumi::measure::parallelCancellable(1000, [&](std::size_t i) {
                                   try
                                   {
                                       if (i == 20) signal = true;
                                       std::this_thread::sleep_for(std::chrono::milliseconds(1));
                                       lumi::measure::checkCancel();
                                   }
                                   catch (const std::exception&)
                                   {
                                   }
                                   ++after;
                               });
                           });
                           return {};
                       }};
    Values w = included;
    w.set("t60", 3.0);
    const Values previous = w;
    const lumi::measure::TuningReport from = lumi::measure::tuneAndNormalize(factory, {longLength}, "testTuned", w, false, true, &signal);
    CHECK(from.cancelled);
    CHECK_FALSE(from.changed());
    CHECK(from.errorText.empty());
    CHECK(w == previous);
    CHECK(after < 4000);
    CHECK(lumi::measure::cancelSignal() == nullptr);  // the section is closed
    CHECK_NOTHROW(lumi::measure::checkCancel());
}

TEST_CASE("Instrument tuning 31g: every built-in tuner ends soon after the signal")
{
    // the vibraphone (bowed), the accordion, the harp (per key), the lute (per string), the trombone — each tuned
    // completely anew
    for (const char* name : {"vibraphone", "accordion", "concert_harp", "lute", "trombone"})
    {
        CAPTURE(name);
        lumi::loop::Instrument inst;
        REQUIRE_MESSAGE(lumi::loop::loadInstrument(QStringLiteral("asset/loop/instruments/%1.lvinst").arg(QLatin1String(name)), inst),
                        "not found — start from the project root");
        const lumi::loop::Layer& layer = inst.layers.front();
        Values w = layer.coreValues;
        std::atomic<bool> signal{false}, done{false};
        lumi::measure::TuningReport b;
        std::thread worker([&] {
            b = lumi::measure::tuneAndNormalize(cores(), lumi::measure::tuners(), layer.coreName.toStdString(), w, true, true, &signal);
            done = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        const bool tooEarly = done;
        const auto t0 = std::chrono::steady_clock::now();
        signal = true;
        worker.join();
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK_FALSE(tooEarly);
        CHECK(b.cancelled);
        CHECK(w == layer.coreValues);
        // checked per computed tone: a bowed tone of the vibraphone takes 4–5 s in the Testing build (MSVC, asserts)
#ifdef NDEBUG
        CHECK(s < 2.0);
#else
        CHECK(s < 10.0);
#endif
        MESSAGE(name << ": stopped after " << s << " s");
    }
}

TEST_CASE("Instrument tuning 34f: the guard turns red with a stale tuning and a stale reference")
{
    Factory factory;
    REQUIRE(factory.registerType(checkType()).empty());
    const std::vector<Tuner> list{checkTuner()};
    Values w = start();
    (void)lumi::measure::tuneAndNormalize(factory, list, "testTuned", w, false, true);
    REQUIRE(lumi::measure::staleValues(factory, "testTuned", w).empty());

    Values tuning = w;
    tuning.set("t60", 3.0);  // an input of the tuning changed
    CHECK(lumi::measure::staleValues(factory, "testTuned", tuning) == std::vector<std::string>{"pitch"});

    Values reference = w;
    reference.set("outputReference", w.number("outputReference") * 1.01);
    double fresh = 0.0;
    CHECK(lumi::measure::referenceStale(factory, "testTuned", reference, 1e-12, &fresh));
    CHECK(fresh == doctest::Approx(w.number("outputReference")).epsilon(1e-12));

    // without a tuner for a core with tuned values: an error, nothing set
    Values without = start();
    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(factory, {}, "testTuned", without, false, true);
    CHECK_FALSE(b.errorText.empty());
    CHECK(b.tuned.empty());
}

TEST_CASE("Instrument tuning 34g: tuned values in order — the later one is retuned with the earlier one (KS2 a)")
{
    // the test core with a second tuned value after `pitch` that depends on it
    CoreType t = checkType();
    ParameterSpec window = t.table.values[2];
    REQUIRE(window.name == "pitch");
    window.name = "pitchWindow";
    window.dependsOn = {"pitch"};
    t.table.values.push_back(window);
    REQUIRE(checkTable(t.table).empty());
    Factory factory;
    REQUIRE(factory.registerType(t).empty());
    int calls = 0;
    const Tuner s{"testTuned", [&calls](const Factory&, const Values& w, const std::vector<std::string>& names) {
                        ++calls;
                        // the tuner computes the chain itself: first `pitch` (or the one in the values), from that
                        // the window
                        const bool pitchNew = std::find(names.begin(), names.end(), "pitch") != names.end();
                        Curve p;
                        p.evidenceLevel = EvidenceLevel::Calculation;
                        if (pitchNew)
                            for (int n = 48; n <= 72; n += 12) p.points.push_back({n, 440.0 * std::exp2((n - 69 + w.number("t60") / 100.0) / 12.0)});
                        else
                            p = w.curve("pitch");
                        Curve f;
                        f.evidenceLevel = EvidenceLevel::Calculation;
                        for (const NoteValue& q : p.points) f.points.push_back({q.note, 1.01 * q.value});
                        TunedValues g;
                        if (pitchNew) g.emplace_back("pitch", p);
                        g.emplace_back("pitchWindow", f);
                        return g;
                    }};
    Values w = start();
    w.set("pitchWindow", Curve{});
    const lumi::measure::TuningReport first = lumi::measure::tuneAndNormalize(factory, {s}, "testTuned", w, false, false);
    CHECK(first.errorText.empty());
    CHECK(first.tuned == std::vector<std::string>{"pitch", "pitchWindow"});
    CHECK(lumi::measure::staleValues(factory, "testTuned", w).empty());

    // only `pitch` stale (its fingerprint no longer fits): the window is tuned along
    w.rememberFingerprint("pitch", "falsch");
    CHECK(lumi::measure::staleValues(factory, "testTuned", w) == std::vector<std::string>{"pitch"});
    const lumi::measure::TuningReport second = lumi::measure::tuneAndNormalize(factory, {s}, "testTuned", w, false, false);
    CHECK(second.tuned == std::vector<std::string>{"pitch", "pitchWindow"});
    CHECK(lumi::measure::staleValues(factory, "testTuned", w).empty());

    // if `pitch` changes by hand, the window becomes stale (it depends on it), `pitch` itself does not
    Curve hand = w.curve("pitch");
    hand.points.front().value *= 1.001;
    w.set("pitch", hand);
    CHECK(lumi::measure::staleValues(factory, "testTuned", w) == std::vector<std::string>{"pitchWindow"});
    const lumi::measure::TuningReport third = lumi::measure::tuneAndNormalize(factory, {s}, "testTuned", w, false, false);
    CHECK(third.tuned == std::vector<std::string>{"pitchWindow"});
    CHECK(calls == 3);
    // the window follows the value set by hand
    CHECK(w.curve("pitchWindow").points.front().value == doctest::Approx(1.01 * hand.points.front().value).epsilon(1e-15));
    CHECK(lumi::measure::staleValues(factory, "testTuned", w).empty());
}

TEST_CASE("Instrument tuning 34f: the guard over the bundled instruments")
{
    const QStringList files = QDir(QStringLiteral("asset/loop/instruments")).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!files.isEmpty(), "asset/loop/instruments not found — start from the project root");
    int checked = 0, withTuning = 0, withReference = 0;
    std::vector<std::string> stale;
    for (const QString& d : files)
    {
        QFile f(QStringLiteral("asset/loop/instruments/") + d);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue& s : o.value(QStringLiteral("layers")).toArray())
        {
            const QJsonObject layer = s.toObject();
            if (!layer.contains(QStringLiteral("core"))) continue;
            const std::string core = layer.value(QStringLiteral("core")).toString().toStdString();
            const CoreType* type = lumi::core_models::cores().type(core);
            REQUIRE_MESSAGE(type != nullptr, d.toStdString() << ": unknown core " << core);
            const Values w = lumi::loop::valuesFromJson(type->table, layer.value(QStringLiteral("coreParams")).toObject());
            ++checked;
            bool tuned = false;
            for (const ParameterSpec& a : type->table.values) tuned = tuned || a.tuned;
            withTuning += tuned ? 1 : 0;
            withReference += type->table.referenceValue.empty() ? 0 : 1;
            for (const std::string& n : lumi::measure::staleValues(lumi::core_models::cores(), core, w)) stale.push_back(d.toStdString() + " " + n);
            if (lumi::measure::referenceStale(lumi::core_models::cores(), core, w)) stale.push_back(d.toStdString() + " " + type->table.referenceValue);
        }
    }
    MESSAGE(checked << " core layers checked, " << withTuning << " with tuned values, " << withReference << " with a reference");
    CHECK(checked >= 1);  // today the grand piano, without both
    std::string text;
    for (const std::string& v : stale) text += "\n  " + v;
    CHECK_MESSAGE(stale.empty(), "stale — InstrumentTuneTool <file> --bezug, then python asset/loop/instrument_catalog.py:" << text);
}

TEST_CASE("Instrument tuning 34k-7d: a tuned list — tune; fingerprint; guard; file (ZK1 a)")
{
    // the test core with a tuned list after `pitch` (like the table of the round-trip filter: entries per key)
    CoreType t = checkType();
    ParameterSpec table;
    table.name = "loopTable";
    table.title = "Loop table";
    table.group = "Main";
    table.kind = ValueKind::List;
    table.rendering = Rendering::Dialog;
    ParameterSpec key;
    key.name = "key";
    key.title = "Key";
    key.kind = ValueKind::Integer;
    key.rendering = Rendering::Control;
    key.from = 0.0;
    key.to = 127.0;
    key.defaultValue = std::int64_t{60};
    table.fields.push_back(key);
    table.fields.push_back(number("radius", 0.0, 1.0, 0.5));
    table.entriesMax = 128;
    table.defaultValue = List{};
    table.tuned = true;
    table.dependsOn = {"t60"};
    t.table.values.push_back(table);
    REQUIRE(checkTable(t.table).empty());
    Factory factory;
    REQUIRE(factory.registerType(t).empty());

    int calls = 0;
    const Tuner s{"testTuned", [&calls](const Factory& f, const Values& w, const std::vector<std::string>& names) {
                        TunedValues g = checkTuner().tune(f, w, names);
                        ++calls;
                        List l;
                        for (std::int64_t n = 48; n <= 72; n += 12)
                        {
                            Values e;
                            e.set("key", n);
                            e.set("radius", 0.9 - w.number("t60") / 100.0);
                            l.entries.push_back(e);
                        }
                        g.emplace_back("loopTable", l);
                        return g;
                    }};
    Values w = start();
    w.set("loopTable", List{});
    CHECK(lumi::measure::staleValues(factory, "testTuned", w) == std::vector<std::string>{"pitch", "loopTable"});
    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(factory, {s}, "testTuned", w, false, true);
    CHECK(b.errorText.empty());
    CHECK(b.tuned == std::vector<std::string>{"pitch", "loopTable"});
    CHECK(calls == 1);
    REQUIRE(w.list("loopTable").entries.size() == 3);
    CHECK(w.list("loopTable").entries[1].integer("key") == 60);
    CHECK(lumi::measure::staleValues(factory, "testTuned", w).empty());

    // through the file (`coreParams` of the .lvinst) and back: values and fingerprints the same, nothing stale
    // (the fingerprints are in the file as an object — they come back sorted by name, hence compared per name)
    const Values back = lumi::loop::valuesFromJson(t.table, lumi::loop::valuesToJson(t.table, w));
    CHECK(back.fields == w.fields);
    CHECK(back.fingerprintOf("pitch") == w.fingerprintOf("pitch"));
    CHECK(back.fingerprintOf("loopTable") == w.fingerprintOf("loopTable"));
    CHECK(back.fingerprintOf("loopTable").size() == 64);
    CHECK(lumi::measure::staleValues(factory, "testTuned", back).empty());

    // an input of the tuning changed: both stale, the list is tuned anew
    Values fresh = w;
    fresh.set("t60", 3.0);
    CHECK(lumi::measure::staleValues(factory, "testTuned", fresh) == std::vector<std::string>{"pitch", "loopTable"});
    (void)lumi::measure::tuneAndNormalize(factory, {s}, "testTuned", fresh, false, false);
    CHECK(fresh.list("loopTable").entries[0].number("radius") == doctest::Approx(0.87).epsilon(1e-12));
    CHECK(lumi::measure::staleValues(factory, "testTuned", fresh).empty());
}
