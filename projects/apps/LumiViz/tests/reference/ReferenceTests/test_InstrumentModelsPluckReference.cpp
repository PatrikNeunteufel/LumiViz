/**
 ****************************************************************************************
 * @file   test_InstrumentModelsPluckReference.cpp
 * @brief  Stage 34k-7d: the core `pluckedString` algorithm version 2 against the reference file of the test bench
 *         (`werte/zupf_pruefstand.txt`, written by `docs/modellierung/gezupfte-saite/proben/2026-11-26_S222_bezug_zupf.py`;
 *         docs/audio/Instrumente_IC_Konzept.md step sequence 34k-7d)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound.
 *
 * - 34k-7d-3: the strings of the defaults (`InstrumentModels/zupf/Saiten`) — per case of the reference file the values
 *   of every string and its vibrating length, to 1e-12 relative.
 * - 34k-7d-3: the table of the round-trip filter as a list (`InstrumentModels/zupf/UmlaufTafel`) there and back,
 *   sanitized as a tuned value and through `coreParams`; the filter from it equal to that of the design.
 * - Writer `LUMIVIZ_PLUCK_ROUND_TRIP_WRITE=alle` or `<instrument>[:<from>-<to>],…` (`harpsichord`, `concert_harp`:
 *   keys; `classical_guitar`, `lute`, `oud`: courses from 1, counted from the lowest): designs the table and writes
 *   `werte/zupf_umlauf.json` (per instrument the list as in `coreParams`) after every key or course, one line per
 *   position unbuffered to stderr (S222: a crash of the computer in the middle of the run left nothing behind). All
 *   five about 2 h. The case "Tafel aus werte/zupf_umlauf.json" measures every position from it after UL2 a.
 * - 34k-7d-4 (b): the body at the bridge (`InstrumentBody/KoerperAmSteg`, `bridgeFrom`) for all five plucked bodies —
 *   vertical as in the file, the assumption after Scherrer (SR1 a) at sample modes against the test bench.
 * - 34k-7d-4 (a), (c): the string loop (`InstrumentModels/zupf/Schleife`) on all 22 cases of the reference file including
 *   courses — the body from `asset/loop/instrument_bodies/<koerper>.lvinstbody` through `bridgeFrom`, the note as the core
 *   builds it (`pluckNote` from the preset with the table from `werte/zupf_umlauf.json`; strings, bridge point and
 *   pluck equal to the lines `stringIndex` and `pluck` of the reference); checked are the weights of the damper, the
 *   partials of the vertical bridge force (measured like `partials` of the candidate S200; position, early level, decay
 *   after UL2 a) and their level in the band 20 Hz – 20 kHz (PK1 a, line `forceBand`); the level over the whole band
 *   only as a message. `LUMIVIZ_34K7D4_PARTIALS=1` reports per case the partials and the bands 1–3 s. About 3 s.
 * - 34k-7d-4 (d): listening point and loudness on all 22 cases — the note through the core with the body in the job
 *   (`PluckCore::computeAtBridge`), convolved with the response of the soundboard (`loop::soundboardResponse`) at all
 *   listening points of the body, the momentary maximum and the level 1–2 s against 0–0.4 s. GH1 a (S225): checked
 *   against the reference with
 *   smoothed radiation (|H|² over 1/3 octave, line `hoerortglatt`); the path of the program at the exact listening point against
 *   the exact calculation on the same force; the value at the exact listening point against the reference (line
 *   `listeningPoint`) only as a message.
 * - VL1 a (S224): the pre-roll of the note — the source with 2 ms (`kPreRoll`) against 20 ms of pre-roll per instrument
 *   low, middle, high at level 0 and −40, before the onset ≤ −80 dB (causal since VL2 a, VL5 a, VL7 a: measured ≤
 *   −101.7 dB); `LUMIVIZ_VL1_MEASUREMENT=1` additionally measures the precursors against 0.3 s and the force of a note of
 *   6.5 s per 100 ms.
 * - 34k-7e (S229): block by block bit for bit (NK1 a), linearity of the clip (BZ1 a), capo, the tone at the bridge in
 *   the app (convolution per bridge point, end at the pressure, fixed rate RU1 a, fingerprint of the body).
 * - HM2 a (S229): measurement case `LUMIVIZ_HM2_MEASUREMENT=<ordner>` — tones of the harp in the bass, tail, compute time.
 * - 34k-7f (S230): measurement case `LUMIVIZ_34K_MEASUREMENT=<datei.md>` — the target quantities per key on the built core.
 * - VL3 a (S224): a note longer than the source (12 s) decays without a jump (level in the band per 100 ms from 1 s ≤
 * +3 dB). ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentBody/Response.hpp"
#include "InstrumentBody/BodyAtBridge.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentMeasure/Fundamental.hpp"
#include "InstrumentMeasure/RoundTripDesign.hpp"
#include "InstrumentMeasure/PluckTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/Flageolet.hpp"
#include "InstrumentModels/pluck/Strings.hpp"
#include "InstrumentModels/pluck/ModeStep.hpp"
#include "InstrumentModels/pluck/Loop.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "loop/Soundboard.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"
#include "loop/Body.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/ToneCache.hpp"
#include "PluckInstrument.hpp"  // since 34k-8e: table, performance and instrument of the presets, shared with
                                // test_LoopZupfKern

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <iomanip>
#include <numbers>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <tuple>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>  // LS3 measurement case: the mode step in float as a probe
#endif

namespace
{
namespace kz = lumi::core_models::pluck;

/// A case of the reference file (what 34k-7d-3 reads from it).
struct Case
{
    std::string name, instrument;
    int key = 0, bridgePoint = 0;
    double velocityLevel = 0.0;
    /// per string the fields of the line `stringIndex` (name → number)
    std::vector<std::map<std::string, double>> strings;
    /// the line `pluck` (name → number)
    std::map<std::string, double> pluck;
    /// `damper`: φ_rms vertical and φ² per center
    double spread = 0.0;
    std::vector<double> damper;
    /// per partial (Hz, early level, late level) of the vertical bridge force
    std::vector<std::array<double, 3>> partials;
    /// TL1 a (S231): the same with the filter of the table instead of the exact round trip — lute and oud with two
    /// strings in the course
    std::vector<std::array<double, 3>> partialsFilter;
    /// level of the bridge force 0–0.1 / 0–1 / 1–3 s from the pre-roll on, dB re 1 N
    std::array<double, 3> force{};
    /// the same in the band 20 Hz – 20 kHz (S224, PK1 a)
    std::array<double, 3> forceBand{};
    /// 0.02–0.42 s in the bands 4–8 / 8–12 / 12–20 kHz (S225, ZT1 a)
    std::array<double, 3> forceTop{};
    bool hasForceTop = false;
    /// `listeningPoint`: momentary maximum (LUFS, all listening points of the body) and level 1–2 s against 0–0.4 s
    /// from the pre-roll on (dB)
    std::array<double, 2> listeningPoint{};
    bool hasListeningPoint = false;
    /// the same with smoothed radiation (S225, GH1 a)
    std::array<double, 2> listeningPointSmooth{};
    bool hasListeningPointSmooth = false;
};

std::vector<Case> readReference()
{
    std::ifstream f(testpaths::folder() / "werte" / "zupf_pruefstand.txt");
    REQUIRE(f.good());
    std::vector<Case> cases;
    std::string row;
    while (std::getline(f, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        std::string kind;
        z >> kind;
        if (kind == "fall")
        {
            Case x;
            std::string w;
            z >> x.name >> x.instrument >> w >> x.key >> w >> x.velocityLevel >> w >> x.bridgePoint;
            cases.push_back(x);
        }
        else if (kind == "saite")
        {
            REQUIRE(!cases.empty());
            std::map<std::string, double> m;
            std::string index, name;
            z >> index;
            double value = 0.0;
            while (z >> name >> value) m[name] = value;
            cases.back().strings.push_back(m);
        }
        else if (kind == "zupf")
        {
            REQUIRE(!cases.empty());
            std::string name;
            double value = 0.0;
            while (z >> name >> value) cases.back().pluck[name] = value;
        }
        else if (kind == "daempfer")
        {
            REQUIRE(!cases.empty());
            std::string w;
            z >> w >> cases.back().spread;
            double x = 0.0;
            while (z >> x) cases.back().damper.push_back(x);
        }
        else if (kind == "teilton")
        {
            REQUIRE(!cases.empty());
            int n = 0;
            std::array<double, 3> t{};
            z >> n >> t[0] >> t[1] >> t[2];
            cases.back().partials.push_back(t);
        }
        else if (kind == "teiltonfilter")
        {
            REQUIRE(!cases.empty());
            int n = 0;
            std::array<double, 3> t{};
            z >> n >> t[0] >> t[1] >> t[2];
            cases.back().partialsFilter.push_back(t);
        }
        else if (kind == "kraft")
        {
            REQUIRE(!cases.empty());
            z >> cases.back().force[0] >> cases.back().force[1] >> cases.back().force[2];
        }
        else if (kind == "kraftband")
        {
            REQUIRE(!cases.empty());
            z >> cases.back().forceBand[0] >> cases.back().forceBand[1] >> cases.back().forceBand[2];
        }
        else if (kind == "kraftoben")
        {
            REQUIRE(!cases.empty());
            z >> cases.back().forceTop[0] >> cases.back().forceTop[1] >> cases.back().forceTop[2];
            cases.back().hasForceTop = !z.fail();
        }
        else if (kind == "hoerort")
        {
            REQUIRE(!cases.empty());
            z >> cases.back().listeningPoint[0] >> cases.back().listeningPoint[1];
            cases.back().hasListeningPoint = !z.fail();
        }
        else if (kind == "hoerortglatt")
        {
            REQUIRE(!cases.empty());
            z >> cases.back().listeningPointSmooth[0] >> cases.back().listeningPointSmooth[1];
            cases.back().hasListeningPointSmooth = !z.fail();
        }
    }
    return cases;
}

/// The strings of a case from the defaults: values and vibrating length, in the order of the reference file.
struct StringSpec
{
    kz::StringValues values;
    double length = 0.0;
};

std::vector<StringSpec> stringsOf(const Case& f, int& bridgePoint)
{
    std::vector<StringSpec> out;
    if (f.instrument == "harfe")
    {
        const auto t = kz::harpString(f.key);
        REQUIRE(t);
        out.push_back({t->values, t->length});
        bridgePoint = t->bridgeKey;
    }
    else if (f.instrument == "cembalo")
    {
        const kz::KeyString t = kz::harpsichordString(f.key);
        out.push_back({t.values, t.length});
        bridgePoint = t.bridgeKey;
    }
    else
    {
        const kz::StringSet set = f.instrument == "gitarre" ? kz::guitarStringSet()
                                  : f.instrument == "laute" ? kz::luteStringSet()
                                                            : kz::oudStringSet();
        // without a spec of the string: the highest one whose open key is not above the note (like the test bench)
        std::size_t c = 0;
        for (std::size_t i = 0; i < set.courses.size(); ++i)
            if (set.courses[i].openNote <= f.key) c = i;
        const double length = set.scaleLength * std::exp2(-(f.key - set.courses[c].openNote) / 12.0);
        for (const kz::CourseString& s : set.courses[c].strings) out.push_back({s.values, length * s.lengthFactor});
        bridgePoint = set.courses[c].openNote;
    }
    return out;
}

void same(double actual, double target, const char* what)
{
    CAPTURE(what);
    CHECK(actual == doctest::Approx(target).epsilon(1e-12));
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7d-3 the strings of the defaults against the reference of the test bench")
{
    const std::vector<Case> cases = readReference();
    CHECK(cases.size() == 22);
    for (const Case& f : cases)
    {
        CAPTURE(f.name);
        int bridgePoint = -1;
        const std::vector<StringSpec> strings = stringsOf(f, bridgePoint);
        CHECK(bridgePoint == f.bridgePoint);
        REQUIRE(strings.size() == f.strings.size());
        for (std::size_t i = 0; i < strings.size(); ++i)
        {
            CAPTURE(i);
            const kz::StringValues& s = strings[i].values;
            const std::map<std::string, double>& b = f.strings[i];
            same(strings[i].length, b.at("laenge"), "laenge");
            same(s.tension, b.at("T"), "T");
            same(s.mass, b.at("m"), "m");
            same(s.bendingStiffness, b.at("EI"), "EI");
            same(s.lossBending, b.at("etaB"), "etaB");
            // monofilament (diameter, density) or after Valette (η_F, η_A) — what the reference file does not name is 0
            same(s.diameter, b.count("d") ? b.at("d") : 0.0, "d");
            same(s.density, b.count("rho") ? b.at("rho") : 0.0, "rho");
            same(s.lossInner, b.count("etaF") ? b.at("etaF") : 0.0, "etaF");
            same(s.lossAir, b.count("etaA") ? b.at("etaA") : 0.0, "etaA");
        }
    }
}

namespace
{
namespace ku = lumi::core_models::roundtrip;
namespace mu = lumi::measure::roundtrip;
using lumi::core_models::List;
using lumi::core_models::ParameterTable;
using lumi::core_models::ParameterSpec;
using lumi::core_models::Values;

using plucktest::tableOfList;
using plucktest::roundTripFile;

/// The instruments in the order of the presets: per key (key range) or per string (string set).
struct Instrument
{
    std::string name;
    int from = 0, to = -1;  ///< per key
    std::function<std::optional<kz::KeyString>(int)> stringIndex;
    std::function<kz::StringSet()> set;  ///< per string
};

/// S304: the reference (`werte/zupf_*.txt`) knows only the back 8' — without the sympathetic strings of the silent
/// registers.
kz::PluckPerformance performanceLikeReference(const std::string& name, const QJsonObject& inst)
{
    kz::PluckPerformance s = plucktest::performanceWithTable(name, inst);
    if (s.sympatheticResonance == kz::SympatheticResonance::Register) s.sympatheticResonance = kz::SympatheticResonance::None;
    return s;
}

const std::vector<Instrument>& instruments()
{
    static const std::vector<Instrument> v = {
        {"harpsichord", 29, 89, [](int t) { return std::optional<kz::KeyString>(kz::harpsichordString(t)); }, {}},
        {"harpsichord_four_foot", 29, 89, [](int t) { return std::optional<kz::KeyString>(kz::harpsichordFourFoot(t)); }, {}},  // S304
        {"concert_harp", 25, 104, [](int t) { return kz::harpString(t); }, {}},
        {"concert_harp_pedals", 26, 103, {}, {}},  // PD4 a: the writer only (per white key the positions without a key
                                                   // of their own)
        {"classical_guitar", 0, -1, {}, [] { return kz::guitarStringSet(); }},
        {"classical_guitar_6d", 0, -1, {}, [] { return kz::guitar6DStringSet(); }},  // GS-4-1 a (S261)
        {"lute", 0, -1, {}, [] { return kz::luteStringSet(); }},
        {"oud", 0, -1, {}, [] { return kz::oudStringSet(); }},
    };
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7d-3 table of the round-trip filter as a list: there and back; sanitized; through coreParams")
{
    // per key: two keys of the harp from the design (about one second each)
    const lumi::measure::RoundTripTableDesign e = lumi::measure::designRoundTripPerKey(46, 47, [](int t) { return kz::harpString(t); });
    REQUIRE(e.entries.size() == 2);
    CHECK(e.errorText.empty());
    for (const auto& [name, b] : e.ratings)
    {
        CAPTURE(name);
        CHECK(b.holds());
    }
    // per string: a table by hand (the design per string, minutes, is computed by the writer)
    kz::RoundTripEntry s;
    s.course = 2;
    s.string = 1;
    s.table.degree = 3;
    s.table.radiusSeries = {{0.1, 0.2, -0.3, 0.04}, {-1.5, 0.5, 0.0, 0.25}};
    s.table.angleSeries = {{-2.0, 0.1, 0.02, -0.01}, {-0.5, -0.2, 0.3, 0.0}};
    s.table.lossLevel = {-0.01, 0.002, 0.0, 0.0001};
    s.table.loss = {{{-2.0, 0.1, 0.0, 0.0}, {0.5, 0.02, 0.0, 0.0}, {-2.1, 0.1, 0.01, 0.0}, {0.6, 0.02, 0.0, 0.0}}};
    // in the order of the list (S244, InstrumentModels 0.32.1: key, string key, course, string — per string with key −1
    // first)
    std::vector<kz::RoundTripEntry> entries{s};
    entries.insert(entries.end(), e.entries.begin(), e.entries.end());
    constexpr std::size_t kFirstKey = 1;

    const List l = kz::roundTripTableList(entries);
    CHECK(kz::roundTripTableEntries(l) == entries);
    // passed in another sequence: the same list
    std::vector<kz::RoundTripEntry> reversed(entries.rbegin(), entries.rend());
    CHECK(kz::roundTripTableList(reversed) == l);
    // sanitized as a tuned value (0.8.0: a tuned list)
    const ParameterTable t = tableOfList();
    REQUIRE(lumi::core_models::checkTable(t).empty());
    Values w;
    w.set(std::string(kz::kRoundTripTable), l);
    CHECK(lumi::core_models::sanitizeValues(t, w).empty());
    CHECK(kz::roundTripTableEntries(w.list(kz::kRoundTripTable)) == entries);
    // through `coreParams` of the .lvinst and back
    const Values z = lumi::loop::valuesFromJson(t, lumi::loop::valuesToJson(t, w));
    CHECK(z.fields == w.fields);
    // per key: the core tunes the term from the list — it holds UL2 a as in the design
    for (std::size_t i = 0; i < 2; ++i)
    {
        const auto stringIndex = kz::harpString(46 + static_cast<int>(i));
        REQUIRE(stringIndex);
        ku::RoundTripFilter f = kz::roundTripTableEntries(z.list(kz::kRoundTripTable))[kFirstKey + i].filter;
        REQUIRE(ku::tuneAtFundamental(f, stringIndex->values, stringIndex->length));
        mu::RoundTripFilter g = f;
        const mu::Rating b = mu::rate(stringIndex->values, stringIndex->length, g);
        CHECK(b.holds());
        CHECK(g == f);
        CHECK(b.centLargest == e.ratings[i].second.centLargest);
    }
}

TEST_CASE("InstrumentModels 34k-7d-3 writer of the table (LUMIVIZ_PLUCK_ROUND_TRIP_WRITE)")
{
    const char* what = std::getenv("LUMIVIZ_PLUCK_ROUND_TRIP_WRITE");
    if (what == nullptr || std::string(what).empty())
    {
        MESSAGE("LUMIVIZ_PLUCK_ROUND_TRIP_WRITE=<selection> designs the table of the round-trip filter in werte/zupf_umlauf.json: "
                "alle | <instrument>[:<from>-<to>],... (per key the keys, per string the courses from 1 on starting at the lowest), "
                "written after every key or every course (all five together about 2 h)");
        return;
    }
    // the selection: one range per instrument (per key keys, per string courses from 1); without a range the whole
    // instrument
    struct Piece
    {
        const Instrument* instrument;
        int from, to;
    };
    std::vector<Piece> pieces;
    {
        std::string rest = what;
        while (!rest.empty())
        {
            const std::size_t comma = rest.find(',');
            const std::string part = rest.substr(0, comma);
            rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
            const std::size_t doubled = part.find(':');
            const std::string name = part.substr(0, doubled);
            for (const Instrument& i : instruments())
            {
                if (name != "alle" && name != i.name) continue;
                int from = i.set ? 1 : i.from, to = i.set ? static_cast<int>(i.set().courses.size()) : i.to;
                if (doubled != std::string::npos)
                {
                    const std::string range = part.substr(doubled + 1);
                    const std::size_t tick = range.find('-');
                    from = std::stoi(range.substr(0, tick));
                    to = tick == std::string::npos ? from : std::stoi(range.substr(tick + 1));
                }
                pieces.push_back({&i, from, to});
            }
        }
    }
    REQUIRE_MESSAGE(!pieces.empty(), "unknown selection: " << what);
    // S222: fewer threads against the heat (the computer crashed with 11); the results do not depend on it
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    std::fprintf(stderr, "Threads: at most %u\n", lumi::core_models::poolMax());
    const ParameterTable t = tableOfList();
    const QString filePath = QString::fromStdString(roundTripFile().string());

    // per key or course: design, merge into the table of the instrument (a position replaces the same one), write
    // immediately
    const auto mix = [&](const std::string& instrument, const std::vector<kz::RoundTripEntry>& fresh) {
        QJsonObject all;
        {
            QFile f(filePath);
            if (f.open(QIODevice::ReadOnly)) all = QJsonDocument::fromJson(f.readAll()).object();
        }
        QJsonObject inst = all.value(QStringLiteral("instruments")).toObject();
        std::vector<kz::RoundTripEntry> entries;
        const QString key = QString::fromStdString(instrument);
        if (inst.contains(key))
            entries = kz::roundTripTableEntries(lumi::loop::valuesFromJson(t, inst.value(key).toObject()).list(kz::kRoundTripTable));
        for (const kz::RoundTripEntry& u : fresh)
        {
            std::erase_if(entries, [&](const kz::RoundTripEntry& x) { return x.key == u.key && x.stringKey == u.stringKey && x.course == u.course && x.string == u.string; });
            entries.push_back(u);
        }
        Values w;  // roundTripTableList orders by key, string key, course, string (S244)
        w.set(std::string(kz::kRoundTripTable), kz::roundTripTableList(entries));
        REQUIRE(lumi::core_models::sanitizeValues(t, w).empty());
        inst.insert(key, lumi::loop::valuesToJson(t, w));
        all.insert(QStringLiteral("format"), 2);  // VF1 a (S225): the loss as sections or series
        all.insert(QStringLiteral("written by"),
                    QStringLiteral("test_InstrumentModelsZupfBezug.cpp, LUMIVIZ_PLUCK_ROUND_TRIP_WRITE (34k-7d-3) - do not edit by hand"));
        all.insert(QStringLiteral("instruments"), inst);
        // written completely first, then replaced: a crash leaves the old file in place. S225: the replacing failed
        // once after 42 min (another process briefly held the file open) — up to 20 attempts 0.5 s apart
        const QByteArray text = QJsonDocument(all).toJson(QJsonDocument::Indented);
        bool written = false;
        QString errorText;
        for (int attempt = 0; attempt < 20 && !written; ++attempt)
        {
            if (attempt > 0) std::this_thread::sleep_for(std::chrono::milliseconds(500));
            QSaveFile f(filePath);
            if (!f.open(QIODevice::WriteOnly))
            {
                errorText = f.errorString();
                continue;
            }
            f.write(text);
            written = f.commit();
            if (!written) errorText = f.errorString();
        }
        if (!errorText.isEmpty()) std::fprintf(stderr, "werte/zupf_umlauf.json: %s%s\n", errorText.toStdString().c_str(), written ? " (then written)" : "");
        REQUIRE(written);
    };
    for (const Piece& s : pieces)
        for (int k = s.from; k <= s.to; ++k)
        {
            const Instrument& i = *s.instrument;
            const bool pedals = i.name == "concert_harp_pedals";
            const lumi::measure::RoundTripTableDesign e = pedals ? lumi::measure::designRoundTripPedals(kz::buildDefaultHarp(), k, k)
                                                        : i.set ? lumi::measure::designRoundTripPerString(i.set(), k - 1, k - 1)
                                                                 : lumi::measure::designRoundTripPerKey(k, k, i.stringIndex);
            if (e.entries.empty() && e.errorText.empty()) continue;  // a key without a string
            std::string row = i.name + (i.set ? " Chor " : " T") + std::to_string(k) + ": " + std::to_string(e.seconds) + " s";
            for (const auto& [name, b] : e.ratings)
                row += " | " + name + (b.holds() ? " haelt " : " NICHT ") + std::to_string(b.centLargest) + " Cent " +
                         std::to_string(b.decayLargest) + " %";
            if (!e.errorText.empty()) row += " | OHNE ENTWURF";
            std::fprintf(stderr, "%s\n", row.c_str());  // unbuffered: after a crash it shows how far it got
            std::fflush(stderr);
            CHECK(e.errorText.empty());
            mix(pedals ? std::string("concert_harp") : i.name, e.entries);
        }
    MESSAGE("written: " << roundTripFile().string());
}

TEST_CASE("InstrumentModels 34k-7d-3 table from werte/zupf_umlauf.json: every position keeps UL2 a")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    if (!file.open(QIODevice::ReadOnly))
    {
        MESSAGE("werte/zupf_umlauf.json is still missing - LUMIVIZ_PLUCK_ROUND_TRIP_WRITE=alle writes it");
        return;
    }
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const ParameterTable t = tableOfList();
    for (const Instrument& i : instruments())
    {
        if (i.name == "concert_harp_pedals") continue;  // on the harp
        CAPTURE(i.name);
        if (!inst.contains(QString::fromStdString(i.name)))
        {
            MESSAGE(i.name << ": not yet in the file");
            continue;
        }
        const Values w = lumi::loop::valuesFromJson(t, inst.value(QString::fromStdString(i.name)).toObject());
        const std::vector<kz::RoundTripEntry> entries = kz::roundTripTableEntries(w.list(kz::kRoundTripTable));
        int positions = 0;
        if (!i.set)
        {
            // per key: every key with a string has an entry, and the filter from it holds UL2 a
            for (int key = i.from; key <= i.to; ++key)
            {
                CAPTURE(key);
                const auto stringIndex = i.stringIndex(key);
                if (!stringIndex) continue;
                const auto it = std::find_if(entries.begin(), entries.end(), [&](const kz::RoundTripEntry& u) { return u.key == key && u.stringKey < 0; });
                CHECK_MESSAGE(it != entries.end(), "the key is missing in the table");
                if (it == entries.end()) continue;
                ku::RoundTripFilter f = it->filter;
                REQUIRE(ku::tuneAtFundamental(f, stringIndex->values, stringIndex->length));
                CHECK(mu::rate(stringIndex->values, stringIndex->length, f).holds());
                ++positions;
            }
            // PD4 a: on the harp additionally per string the positions that are not the string of their key
            if (i.name == "concert_harp")
            {
                const kz::PluckPerformance harp = kz::buildDefaultHarp();
                CHECK(kz::pedalPositions(harp).size() == 58u);
                CHECK(entries.size() == 138u);
                for (const kz::HarpString& h : kz::pedalPositions(harp))
                {
                    CAPTURE(h.naturalNote);
                    CAPTURE(h.pedal);
                    const auto stringIndex = kz::keyStringFrom(harp, h);
                    REQUIRE(stringIndex);
                    CHECK(stringIndex->bridgeKey == h.naturalNote);
                    const auto it = std::find_if(entries.begin(), entries.end(), [&](const kz::RoundTripEntry& u) { return u.key == h.key() && u.stringKey == h.naturalNote; });
                    CHECK_MESSAGE(it != entries.end(), "the position is missing in the table");
                    if (it == entries.end()) continue;
                    ku::RoundTripFilter f = it->filter;
                    REQUIRE(ku::tuneAtFundamental(f, stringIndex->values, stringIndex->length));
                    CHECK(mu::rate(stringIndex->values, stringIndex->length, f).holds());
                    ++positions;
                }
            }
        }
        else
        {
            // per string: at every fret and halfway
            const kz::StringSet set = i.set();
            for (const kz::RoundTripEntry& u : entries)
            {
                CAPTURE(u.course);
                CAPTURE(u.string);
                REQUIRE(u.course >= 0);
                REQUIRE(static_cast<std::size_t>(u.course) < set.courses.size());
                ku::StringTable table = u.table;
                table.frets = set.frets;
                table.scaleLength = set.scaleLength;
                const kz::StringValues& values = set.courses[static_cast<std::size_t>(u.course)].strings[static_cast<std::size_t>(u.string)].values;
                for (int k = 0; k <= 2 * set.frets; ++k)
                {
                    const double placement = 0.5 * k;
                    CAPTURE(placement);
                    const std::optional<ku::RoundTripFilter> f = ku::filterAt(table, values, placement);
                    REQUIRE(f);
                    mu::RoundTripFilter g = *f;
                    const mu::Rating b = mu::rate(values, set.scaleLength * std::exp2(-placement / 12.0), g);
                    CHECK(b.holds());  // since SU1 a (96 kHz) without exception; at 48 kHz lute course 8.1 (G4) was off
                                       // by up to 12.3 cents
                    ++positions;
                }
            }
            // every string of the set has a table (in unison that of the first)
            for (std::size_t c = 0; c < set.courses.size(); ++c)
                CHECK(std::any_of(entries.begin(), entries.end(), [&](const kz::RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == 0; }));
        }
        MESSAGE(i.name << ": " << entries.size() << " entries, " << positions << " positions measured");
    }
}

// ---------------------------------------------------------------- 34k-7d-4 (a): the loop against the reference

namespace
{
constexpr double kFs = lumi::core_models::pluck::kCoreRate;      // the rate of the core and of the reference
constexpr double kClockRate = lumi::core_models::pluck::kLoopRate;  // the rate of the loop (SU1 a): source and
                                                                    // round-trip filter
constexpr double kPreRoll = 0.02;                         // the reference starts the tone at 0.02 s (test bench VORLAUF)
constexpr std::size_t kFrames = 180000;                   // 3.75 s like `time` of the test bench (4 s without the last
                                                          // quarter)
/// PK1 a: level of the bridge force in the band 20 Hz – 20 kHz against the reference, 0–0.1 / 0–1 / 1–3 s (per window
/// without the mean with a Hann window, `bandDb`). Measured S224 on all 17 cases ≤ 0.08 / 0.08 / 0.40 dB (oud 62 1–3 s).
constexpr std::array<double, 3> kBandLimitDb = {0.1, 0.1, 0.5};
/// ZT1 a (S225): the bands of the line `forceTop` (Hz) and their limit against the reference, early 0.02–0.42 s;
/// checked where the band in the reference lies at most kTopDistanceDb below the band 20 Hz – 20 kHz (0–1 s).
constexpr std::array<std::array<double, 2>, 3> kTopBands = {{{4000.0, 8000.0}, {8000.0, 12000.0}, {12000.0, 20000.0}}};
constexpr double kTopLimitDb = 0.3;  // S225 at 96 kHz (SU1 a): measured ≤ 0.20 dB (harpsichord 84), with ZT1 a at 48
                                     // kHz 0.6 applied
constexpr double kTopDistanceDb = 60.0;
/// GH1 a (S225): the path of the program (convolution with `soundboardResponse`) against the exact calculation on the
/// same force.
constexpr double kPathLimitLu = 0.005;

std::filesystem::path repoRoot()
{
    std::filesystem::path p = std::filesystem::path(__FILE__).parent_path();  // tests/reference/ReferenceTests
    for (int i = 0; i < 6; ++i) p = p.parent_path();
    return p;
}

/// The body of an instrument of the reference file (like `KOERPER` of the reference).
std::string bodyName(const std::string& instrument)
{
    if (instrument == "gitarre") return "classical_guitar";
    if (instrument == "laute") return "lute";
    if (instrument == "oud") return "oud";
    if (instrument == "harfe") return "concert_harp";
    return "harpsichord";
}

lumi::body::Body loadBodyFile(const std::string& name)
{
    lumi::body::Body k;
    REQUIRE(lumi::loop::loadBody(QString::fromStdString((repoRoot() / "asset" / "loop" / "instrument_bodies" / (name + ".lvinstbody")).string()), k));
    return k;
}

/// np.hanning
std::vector<double> hann(std::size_t m)
{
    std::vector<double> w(m);
    for (std::size_t i = 0; i < m; ++i) w[i] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(m - 1));
    return w;
}

/// Per partial the frequency (Hann spectrum 0.1–1.1 s on 2²⁰ values, peak parabolic in the logarithm) and the level early
/// (0.05–0.45 s) and late (1–2 s) at this frequency — like `partials` of the candidate S200 with which the reference
/// measures.
std::vector<std::array<double, 3>> partials(const std::vector<double>& x, double f0, int count = 12)
{
    const std::size_t a = static_cast<std::size_t>(0.1 * kFs), e = static_cast<std::size_t>(1.1 * kFs), N = std::size_t{1} << 20;
    const std::vector<double> w = hann(e - a);
    std::vector<double> buf(N, 0.0);
    for (std::size_t i = 0; i < e - a; ++i) buf[i] = x[a + i] * w[i];
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    std::vector<double> S(X.size());
    for (std::size_t i = 0; i < X.size(); ++i) S[i] = std::abs(X[i]);
    const double df = kFs / static_cast<double>(N);
    std::vector<std::array<double, 3>> out;
    for (int n = 1; n <= count; ++n)
    {
        if (f0 * n > 12000.0) break;
        std::size_t best = 0;
        double sb = -1.0;
        for (std::size_t i = 0; i < S.size(); ++i)
        {
            const double hz = static_cast<double>(i) * df;
            if (hz > f0 * (n - 0.3) && hz < f0 * (n + 0.3) && S[i] > sb)
            {
                sb = S[i];
                best = i;
            }
        }
        const double y0 = std::log(S[best - 1] + 1e-300), y1 = std::log(S[best] + 1e-300), y2 = std::log(S[best + 1] + 1e-300);
        const double fn = static_cast<double>(best) * df + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2) * df;
        std::array<double, 3> t{fn, 0.0, 0.0};
        int j = 1;
        for (const auto [from, to] : {std::pair{0.05, 0.45}, std::pair{1.0, 2.0}})
        {
            const std::size_t s0 = static_cast<std::size_t>(from * kFs), s1 = static_cast<std::size_t>(to * kFs);
            const std::vector<double> hw = hann(s1 - s0);
            std::complex<double> sum = 0.0;
            for (std::size_t i = s0; i < s1; ++i)
                sum += x[i] * std::polar(1.0, -2.0 * std::numbers::pi * fn * static_cast<double>(i) / kFs) * hw[i - s0];
            t[static_cast<std::size_t>(j++)] = 20.0 * std::log10(std::abs(sum / static_cast<double>(s1 - s0)) + 1e-300);
        }
        out.push_back(t);
    }
    return out;
}

/// The level in the window from … to (s) in the band low … high (default 20 Hz – 20 kHz): the piece without its mean
/// with a Hann window (the power relative to the squared mean of the window), one FFT over the piece, zero
/// outside (like `band_db` of the reference; PK1 a, S224 — the static force and its tails do not count).
double bandDb(const std::vector<double>& x, double from, double to, double bottom = 20.0, double top = 20000.0)
{
    const std::size_t a = static_cast<std::size_t>(from * kFs), e = static_cast<std::size_t>(to * kFs), n = e - a;
    std::vector<double> s(x.begin() + static_cast<std::ptrdiff_t>(a), x.begin() + static_cast<std::ptrdiff_t>(e));
    double mean = 0.0;
    for (double v : s) mean += v;
    mean /= static_cast<double>(n);
    const std::vector<double> w = hann(n);
    double ww = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        s[i] = (s[i] - mean) * w[i];
        ww += w[i] * w[i];
    }
    std::vector<std::complex<double>> X(n / 2 + 1);
    lumi::core_models::fft().forward(s, X);
    for (std::size_t k = 0; k < X.size(); ++k)
    {
        const double hz = static_cast<double>(k) * kFs / static_cast<double>(n);
        if (hz < bottom || hz > top) X[k] = 0.0;
    }
    lumi::core_models::fft().backward(X, s);
    double q = 0.0;
    for (double v : s) q += v * v;
    return 10.0 * std::log10(q / ww + 1e-300);
}

/// The time course only with from ≤ f ≤ to (or < to), through an FFT on 2¹⁸ values (message per band).
std::vector<double> inBand(const std::vector<double>& x, double from = 20.0, double to = 20000.0, bool toOpen = false)
{
    const std::size_t N = std::size_t{1} << 18;
    std::vector<double> buf(N, 0.0);
    std::copy(x.begin(), x.end(), buf.begin());
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    for (std::size_t k = 0; k < X.size(); ++k)
    {
        const double hz = static_cast<double>(k) * kFs / static_cast<double>(N);
        if (hz < from || (toOpen ? hz >= to : hz > to)) X[k] = 0.0;
    }
    lumi::core_models::fft().backward(X, buf);
    buf.resize(x.size());
    return buf;
}

double rmsDb(const std::vector<double>& x, double from, double to)
{
    const std::size_t a = static_cast<std::size_t>(from * kFs), e = static_cast<std::size_t>(to * kFs);
    double s = 0.0;
    for (std::size_t i = a; i < e; ++i) s += x[i] * x[i];
    return 10.0 * std::log10(s / static_cast<double>(e - a) + 1e-300);
}

// --- 34k-7d-4 (d): the pressure at the listening points, measured like the reference ---------------------------------------------

using plucktest::performanceWithTable;

/// The momentary maximum like `momentary_max` of the test bench S199: K filter after BS.1770 with the fixed values for
/// 48 kHz (two sections like `scipy.signal.sosfilt`), the squares of all channels summed, window 0.4 s in steps
/// of 0.1 s from the first value on. Not `AudioCore/Lautheit`: that measures stereo and slides per value (Tech 3341) —
/// the reference measures differently, and the comparison uses the same measurement chain.
double momentaryMaxLikeReference(const std::vector<std::vector<double>>& channels)
{
    struct Section
    {
        double b0, b1, b2, a1, a2;
    };
    constexpr Section kK[2] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585},
                                 {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621}};
    const std::size_t n = channels.front().size();
    std::vector<double> squares(n, 0.0);
    for (const std::vector<double>& x : channels)
    {
        double z[2][2] = {{0.0, 0.0}, {0.0, 0.0}};
        for (std::size_t i = 0; i < n; ++i)
        {
            double y = x[i];
            for (int s = 0; s < 2; ++s)
            {
                const Section& k = kK[s];
                const double out = k.b0 * y + z[s][0];
                z[s][0] = k.b1 * y - k.a1 * out + z[s][1];
                z[s][1] = k.b2 * y - k.a2 * out;
                y = out;
            }
            squares[i] += y * y;
        }
    }
    std::vector<double> c(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i) c[i + 1] = c[i] + squares[i];
    const auto window = static_cast<std::size_t>(0.4 * kFs), step = static_cast<std::size_t>(0.1 * kFs);
    double largest = 0.0;
    for (std::size_t a = 0; a + window <= n; a += step) largest = std::max(largest, (c[a + window] - c[a]) / static_cast<double>(window));
    return -0.691 + 10.0 * std::log10(largest);
}

/// The level over all channels like `rms_db` of the test bench: mean over the values of the sum of the squares, dB.
double rmsDbChannels(const std::vector<std::vector<double>>& channels, double from, double to)
{
    const std::size_t a = static_cast<std::size_t>(from * kFs), e = static_cast<std::size_t>(to * kFs);
    double s = 0.0;
    for (const std::vector<double>& x : channels)
        for (std::size_t i = a; i < e; ++i) s += x[i] * x[i];
    return 10.0 * std::log10(s / static_cast<double>(e - a) + 1e-300);
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-4 bridge from the body file (SR1 a)")
{
    // the assumption after Scherrer against `richtung_von` of the test bench S199 (Python, S224): per body index, f, tan θ
    struct Sample
    {
        const char* body;
        std::size_t n;
        double tan;
    };
    const Sample samplings[] = {{"harpsichord", 0, 0.03},          {"harpsichord", 2, -0.03},          {"harpsichord", 388, -0.4},
                            {"concert_harp", 1, 0.03334454192021048}, {"concert_harp", 2, -0.039690973676496905},
                            {"concert_harp", 3, -0.0562553695605329}, {"concert_harp", 166, -0.4},
                            // the lute since LK6 a (S232): 87 modes, the last index is the last mode of the file
                            {"lute", 1, 0.042686550927442966}, {"lute", 3, -0.0918193934803805}, {"lute", 86, -0.4},
                            {"oud", 2, -0.044893574066026336}, {"oud", 97, -0.4},              {"oud", 193, 0.4}};
    for (const char* name : {"classical_guitar", "lute", "oud", "concert_harp", "harpsichord"})
    {
        CAPTURE(std::string(name));
        const lumi::body::Body k = loadBodyFile(name);
        const lumi::core_models::Bridge s = lumi::body::bridgeFrom(k);
        CHECK(lumi::core_models::checkBridge(s).empty());
        REQUIRE(s.modes.size() == k.modes.size());
        REQUIRE(s.points.size() == k.bridgeKeys.size());
        CHECK(lumi::body::carriesDirection(k) == (std::string(name) == "classical_guitar"));
        CHECK(s.density.density == k.statistics.density);
        CHECK(s.density.fromHz == k.statistics.fromHz);
        for (std::size_t p = 0; p < s.points.size(); ++p)
        {
            CAPTURE(p);
            CHECK(s.points[p].key == k.bridgeKeys[p]);
            // vertical as in the file (the shape value perpendicular to the top plate), parallel φ · tan θ
            for (std::size_t n = 0; n < s.modes.size(); ++n)
            {
                const double w = s.modes[n].angleDegrees * std::numbers::pi / 180.0;
                const double vertical = s.points[p].shape[n] * std::cos(w);
                if (std::abs(k.modes[n].bridgeAngleDegrees) == 90.0) continue;
                CHECK(vertical == doctest::Approx(k.modes[n].verticalAt(p)).epsilon(1e-12));
            }
        }
        if (std::string(name) == "classical_guitar")
        {
            for (std::size_t n = 0; n < s.modes.size(); ++n)
            {
                CHECK(s.modes[n].angleDegrees == k.modes[n].bridgeAngleDegrees);
                CHECK(s.points[0].shape[n] == k.modes[n].atBridgePoint[0]);
            }
        }
        for (const Sample& st : samplings)
        {
            if (std::string(st.body) != name) continue;
            CAPTURE(st.n);
            REQUIRE(st.n < s.modes.size());
            CHECK(std::tan(s.modes[st.n].angleDegrees * std::numbers::pi / 180.0) == doctest::Approx(st.tan).epsilon(1e-12));
        }
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 loop against the reference: all cases")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::map<std::string, lumi::core_models::Bridge> bridges;
    std::map<std::string, kz::PluckPerformance> play;
    int computed = 0;
    for (const Case& f : readReference())
    {
        CAPTURE(f.name);
        const std::string body = bodyName(f.instrument);
        if (!bridges.count(body))
        {
            bridges[body] = lumi::body::bridgeFrom(loadBodyFile(body));
            // the performance of the preset with the tuned table (34k-7d-4 (c): the path of the core, `pluckNote`)
            play[body] = performanceWithTable(body, inst);
        }
        const lumi::core_models::Bridge& bridge = bridges[body];
        const kz::PluckPerformance& performance = play[body];
        int bridgeKey = -1;
        const std::vector<StringSpec> strings = stringsOf(f, bridgeKey);
        REQUIRE(strings.size() == f.strings.size());

        // the note as the core builds it (held over the whole tone: without a damper); its strings, its bridge point
        // and its pluck equal to the inputs of the reference
        const kz::PluckNote note = kz::pluckNote(performance, f.key, -1, static_cast<int>(f.velocityLevel), static_cast<long long>(kFrames), kFs);
        REQUIRE_MESSAGE(note.errorText.empty(), note.errorText);
        REQUIRE(note.strings.size() == strings.size());
        CHECK(note.bridgeKey == bridgeKey);
        CHECK(note.bridgeKey == f.bridgePoint);
        for (std::size_t i = 0; i < strings.size(); ++i)
        {
            CAPTURE(i);
            CHECK(note.strings[i].values == strings[i].values);
            same(note.strings[i].length, strings[i].length, "laenge");
        }
        same(note.pluck.place, f.pluck.at("ort"), "ort");
        same(note.pluck.displacement, f.pluck.at("auslenkung"), "auslenkung");
        same(note.pluck.angleDegrees, f.pluck.at("winkel"), "winkel");
        same(note.pluck.width, f.pluck.at("breite"), "breite");
        same(note.pluck.tempo, f.pluck.at("tempo"), "tempo");
        CHECK(note.pluck.tilt == f.pluck.at("neigung"));
        CHECK(note.pluck.tiltPerLevel == f.pluck.at("kipp"));

        kz::LoopJob a;
        a.strings = note.strings;
        a.pluck = note.pluck;
        double detune = 0.0;  // cents between the strings of a course detuned within its unison
        if (performance.perString() && strings.size() == 2)
        {
            std::size_t c = 0;
            for (std::size_t i = 0; i < performance.stringSet.courses.size(); ++i)
                if (performance.stringSet.courses[i].openNote <= f.key) c = i;
            const kz::StringCourse& course = performance.stringSet.courses[c];
            if (course.strings[1].octave == 0) detune = 1200.0 * std::abs(std::log2(course.strings[1].lengthFactor / course.strings[0].lengthFactor));
        }
        a.bridge = &bridge;
        a.points = {bridge.pointFor(bridgeKey)};
        REQUIRE(a.points.front() != nullptr);
        a.frames = kFrames;
        a.preRoll = kPreRoll;
        const auto t0 = std::chrono::steady_clock::now();
        const kz::LoopForce k = kz::computeLoop(a);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

        // the damper: the same spread and the same weights as the reference (scipy nnls)
        CHECK(k.points.front().damper.spread == doctest::Approx(f.spread).epsilon(1e-12));
        REQUIRE(f.damper.size() == k.points.front().damper.weights.size());
        double largestWeight = 0.0;
        for (double x : f.damper) largestWeight = std::max(largestWeight, x);
        for (std::size_t j = 0; j < f.damper.size(); ++j)
        {
            CAPTURE(j);
            CHECK(std::abs(k.points.front().damper.weights[j] - f.damper[j]) <= 1e-9 * largestWeight);
        }

        // the partials of the vertical bridge force
        const double f0 = 440.0 * std::exp2((f.key - 69) / 12.0);
        const std::vector<std::array<double, 3>> tt = partials(k.points.front().vertical, f0);
        REQUIRE(tt.size() == f.partials.size());
        // Partials are counted down to 60 dB below the strongest (early) — below that lies the noise floor of the
        // measurement (guitar 83: partial 12 at −168 dB, 156 dB below the fundamental).
        // - Position ≤ 1 cent (UL2 a allows 3; measured S224 ≤ 0.91); in a course detuned within its unison plus the
        //   detune: at high partials the measurement separates the two peaks and picks one of them (lute 65 partial 10:
        //   4.36 cents at 4 cents of detune).
        // - Early level down to 40 dB below the strongest ≤ 1 dB, below that ≤ 2 dB (the candidate S200 with the exact
        //   round trip hit the guitar pp at partial 11, 51 dB below, to 1.53 dB).
        // - Decay after UL2 a: the falloff early → late (centers 0.25 / 1.5 s) in relation to the reference within
        //   −30.1 … +26.2 % (HW1 a), where the reference late is not more than 60 dB below early (like
        //   `gegen_zeitschritt` of the reference). Measured S224 at most harpsichord 84 at the high partials (+1.2 …
        // +2.7 dB late, about 6 % slower). TL1 a (S231): where the reference carries the calculation with the filter of
        // the table (lute, oud with two strings in the course), the partials of that calculation apply — the two
        // strings depend on tenths of a cent (laute_39 partial 11: ±0.15 cents move it in the reference by 37 dB); the
        // distance to the exact round trip only as a message
        const bool withFilter = !f.partialsFilter.empty();
        const std::vector<std::array<double, 3>>& bt = withFilter ? f.partialsFilter : f.partials;
        REQUIRE(bt.size() == tt.size());
        double strongest = -1e300;
        for (const auto& t : bt) strongest = std::max(strongest, t[1]);
        double cent = 0.0, early = 0.0, late = 0.0, decay = 0.0, centExact = 0.0, earlyExact = 0.0;
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (bt[n][1] < strongest - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / bt[n][0]));
            const double df = std::abs(tt[n][1] - bt[n][1]);
            CHECK(dc <= 1.0 + detune);
            CHECK(df <= (bt[n][1] >= strongest - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            early = std::max(early, df);
            centExact = std::max(centExact, std::abs(1200.0 * std::log2(tt[n][0] / f.partials[n][0])));
            earlyExact = std::max(earlyExact, std::abs(tt[n][1] - f.partials[n][1]));
            if (bt[n][2] > bt[n][1] - 60.0)
            {
                const double falloffReference = bt[n][1] - bt[n][2], falloff = tt[n][1] - tt[n][2];
                const double percent = 100.0 * (falloff / falloffReference - 1.0);
                CHECK(percent >= mu::kDecayLowerLimit);
                CHECK(percent <= mu::kDecayUpperLimit);
                late = std::max(late, std::abs(tt[n][2] - bt[n][2]));
                decay = std::max(decay, std::abs(percent));
            }
        }
        if (withFilter) MESSAGE(f.name << ": partials against the exact round trip (report only) " << centExact << " cents, early " << earlyExact << " dB");
        // The level of the force (PK1 a, S224): over the whole band it is carried in the reference by the static load
        // below 20 Hz (the straight line ω − i s₀; on the guitar 1–3 s 21–40 dB above the band 20 Hz – 20 kHz), the
        // candidate S200 too was off by 2–13 dB there with equal loudness at the listening point — only as a message.
        // What is checked is the level in the band.
        const double v = kPreRoll;
        const std::array<double, 3> force = {rmsDb(k.points.front().vertical, v, v + 0.1), rmsDb(k.points.front().vertical, v, v + 1.0), rmsDb(k.points.front().vertical, 1.0, 3.0)};
        const std::array<double, 3> forceBand = {bandDb(k.points.front().vertical, v, v + 0.1), bandDb(k.points.front().vertical, v, v + 1.0), bandDb(k.points.front().vertical, 1.0, 3.0)};
        for (std::size_t j = 0; j < 3; ++j)
        {
            CAPTURE(j);
            CHECK(std::abs(forceBand[j] - f.forceBand[j]) <= kBandLimitDb[j]);
        }
        // ZT1 a: above 4 kHz early — there the force with z(ω) in the source and a fixed z at the bridge was off by up
        // to +2 dB
        REQUIRE(f.hasForceTop);
        std::ostringstream top;
        for (std::size_t j = 0; j < kTopBands.size(); ++j)
        {
            CAPTURE(j);
            const double d = bandDb(k.points.front().vertical, v, v + 0.4, kTopBands[j][0], kTopBands[j][1]) - f.forceTop[j];
            const bool counts = f.forceTop[j] >= f.forceBand[1] - kTopDistanceDb;
            if (counts) CHECK(std::abs(d) <= kTopLimitDb);
            top << " " << d << (counts ? "" : " (soft)");
        }
        MESSAGE(f.name << ": " << strings.size() << " string(s), " << tt.size() << " partials, counted largest magnitude " << cent << " cents, level early "
                       << early << " dB, late " << late << " dB, decay " << decay << " % | force in the band against the reference " << forceBand[0] - f.forceBand[0] << " / "
                       << forceBand[1] - f.forceBand[1] << " / " << forceBand[2] - f.forceBand[2] << " dB (whole band "
                       << force[0] - f.force[0] << " / " << force[1] - f.force[1] << " / " << force[2] - f.force[2] << ") | above 4 kHz early"
                       << top.str() << " dB | " << seconds << " s");
        if (std::getenv("LUMIVIZ_34K7D4_PARTIALS") != nullptr)
        {
            std::ostringstream b;
            for (const auto [lo, hi] : {std::pair{20.0, 100.0}, std::pair{100.0, 300.0}, std::pair{300.0, 1000.0}, std::pair{1000.0, 5000.0}, std::pair{5000.0, 20000.0}})
                b << " " << lo << "-" << hi << ": " << rmsDb(inBand(k.points.front().vertical, lo, hi, true), 1.0, 3.0);
            MESSAGE("    1-3 s per band" << b.str() << " dB | mean 1-2 s " << [&] {
                double m = 0.0;
                for (std::size_t i = 48000; i < 96000; ++i) m += k.points.front().vertical[i];
                return m / 48000.0;
            }() << " N, 3-3,75 s " << [&] {
                double m = 0.0;
                for (std::size_t i = 144000; i < kFrames; ++i) m += k.points.front().vertical[i];
                return m / static_cast<double>(kFrames - 144000);
            }() << " N");
            for (std::size_t n = 0; n < tt.size(); ++n)
                MESSAGE("    " << n + 1 << ": " << f.partials[n][0] << " Hz  reference " << f.partials[n][1] << " / " << f.partials[n][2]
                               << " dB  loop " << tt[n][1] - f.partials[n][1] << " / " << tt[n][2] - f.partials[n][2] << " dB, "
                               << 1200.0 * std::log2(tt[n][0] / f.partials[n][0]) << " Cent");
        }
        ++computed;
    }
    CHECK(computed == 22);
}

// ---------------------------------------------------------------- 34k-7d-4 (d): listening point and loudness

TEST_CASE("InstrumentModels 34k-7d-4 listening point and loudness against the reference")
{
    // The path of the program up to the pressure: the core computes the note with the body in the job
    // (`PluckCore::computeAtBridge`, bridge from the body file through `bridgeFrom`), the force is convolved with the
    // response of the soundboard (`loop::allModes`, `loop::soundboardResponse`: all modes including the drawn
    // statistical part, down to −60 dB, with pre-roll VB1 a). The note starts 18 ms after the beginning, so the tone
    // with `kz::kPreRoll` (2 ms) sets in at 20 ms as in the reference. Measured like the reference
    // (`momentaryMaxLikeReference`) at all listening points of the body — the program hears left and right of them (SB1
    // a).
    // GH1 a (S225): additionally the pressure exactly on ω − i s₀ like the reference, once with the radiation of the
    // listening point (against it the path of the program: the same force, so it checks only the response of the
    // soundboard and the convolution) and once with the one smoothed over 1/3 octave (against it the reference: checks
    // the force). At the exact listening point the loudness depends on fractions of a cent — the reference itself
    // changes it on harpsichord 84 by up to 0.95 LU when the string is detuned by 2 cents
    // (`proben/2026-11-28_S225_empfindlichkeit.txt`). `LUMIVIZ_34K7D4_LISTENING_POINT=1` additionally reports the round-trip
    // filter per band.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    struct BodyParts
    {
        std::shared_ptr<const lumi::core_models::Bridge> bridge;
        lumi::body::Body body;
        std::vector<lumi::body::ModeInBody> modes;
        double lengthS = 0.0;
        std::unique_ptr<kz::PluckCore> core;
        double outputReference = 1.0;
    };
    std::map<std::string, BodyParts> parts;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    REQUIRE(offset + std::llround(kz::kPreRoll * kFs) == std::llround(kPreRoll * kFs));  // 864 + 96 = 960 values
    int computed = 0;
    for (const Case& f : readReference())
    {
        CAPTURE(f.name);
        REQUIRE(f.hasListeningPoint);
        REQUIRE(f.hasListeningPointSmooth);
        const std::string name = bodyName(f.instrument);
        if (!parts.count(name))
        {
            BodyParts t;
            t.body = loadBodyFile(name);
            t.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(t.body));
            t.modes = lumi::loop::allModes(t.body);
            t.lengthS = lumi::body::responseLengthS(t.modes);
            kz::PluckPerformance performance = performanceWithTable(name, inst);
            performance.sympatheticResonance = kz::SympatheticResonance::None;  // the reference of these cases computes
                                                                                // the played StringSpec(s) alone
            performance.impulseMomentum = 0.0;                       // without the key impulse (34k-7d-6 checks it
                                                                     // separately)
            t.outputReference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
            t.core = std::make_unique<kz::PluckCore>(performance);
            parts.emplace(name, std::move(t));
        }
        const BodyParts& t = parts.at(name);

        // the note, held over the whole tone (without a damper like the reference)
        lumi::core_models::ToneJob job = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), static_cast<int>(f.velocityLevel),
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        job.notes.front().start = offset;
        job.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
        job.bridge = t.bridge;
        REQUIRE(lumi::core_models::checkJob(job).empty());
        std::vector<lumi::core_models::BridgeForce> forces;
        t.core->computeAtBridge(job, forces, nullptr);
        REQUIRE(forces.size() == 1);
        const int point = lumi::loop::bridgePointOf(t.body, forces.front().key);
        REQUIRE(point >= 0);
        CHECK(forces.front().key == f.bridgePoint);
        std::vector<double> force(forces.front().force.size());
        for (std::size_t i = 0; i < force.size(); ++i) force[i] = static_cast<double>(forces.front().force[i]) * t.outputReference;

        // the pressure per listening point
        std::vector<std::vector<double>> pressure;
        for (std::size_t h = 0; h < t.body.listeningPoints.size(); ++h)
        {
            // the response with its pre-roll (VB1 a): the convolution from the start of the force
            const std::vector<double> response = lumi::loop::soundboardResponse(t.modes, static_cast<std::size_t>(point), h, static_cast<int>(kFs), t.lengthS);
            std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), force, response);
            p.erase(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(lumi::loop::soundboardPreRoll(static_cast<int>(kFs))));
            p.resize(kFrames);
            pressure.push_back(std::move(p));
        }
        if (const char* folder = std::getenv("LUMIVIZ_34K7D4_FORCE"))
        {
            // the bridge force of the core (N, 48 kHz, from the beginning like the reference) as a raw file <fall>.f64
            // for probes in Python
            std::ofstream out(std::filesystem::path(folder) / (f.name + ".f64"), std::ios::binary);
            REQUIRE(out.good());
            out.write(reinterpret_cast<const char*>(force.data()), static_cast<std::streamsize>(force.size() * sizeof(double)));
        }
        // the pressure exactly in the spectrum on the straight line ω − i s₀ (4 s, s₀ = 2 1/s), without a grid and
        // without shortening the response
        std::vector<std::vector<double>> precision, smooth;
        {
            const std::size_t N = static_cast<std::size_t>(4.0 * kFs);
            const double s0 = 2.0;
            std::vector<double> x(N, 0.0);
            for (std::size_t i = 0; i < force.size() && i < N; ++i) x[i] = force[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
            std::vector<std::complex<double>> X(N / 2 + 1);
            lumi::core_models::fft().forward(x, X);
            const auto inverse = [&](std::vector<std::complex<double>>& P) {
                std::vector<double> p(N);
                lumi::core_models::fft().backward(P, p);
                for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
                p.resize(kFrames);
                return p;
            };
            for (std::size_t h = 0; h < t.body.listeningPoints.size(); ++h)
            {
                std::vector<std::complex<double>> H(X.size());
                constexpr std::size_t kBlock = 2048;
                lumi::core_models::parallelPer((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
                    for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
                    {
                        const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                        for (const lumi::body::ModeInBody& m : t.modes)
                        {
                            if (static_cast<std::size_t>(point) >= m.atBridgePoint.size() || h >= m.radiation.size()) continue;
                            const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                            H[k] += m.verticalAt(static_cast<std::size_t>(point)) * m.radiation[h] * (-w * w) /
                                    (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                        }
                    }
                });
                // GH1 a: |H| as a power mean over the values from f · 2^(−1/6) to f · 2^(1/6), zero-phase (like `glatte_abstrahlung`)
                std::vector<double> sum(X.size() + 1, 0.0);
                for (std::size_t k = 0; k < X.size(); ++k) sum[k + 1] = sum[k] + std::norm(H[k]);
                std::vector<std::complex<double>> P(X.size()), G(X.size());
                for (std::size_t k = 0; k < X.size(); ++k)
                {
                    const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                    const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                    P[k] = X[k] * H[k];
                    G[k] = X[k] * std::sqrt(std::max(0.0, sum[i1] - sum[i0]) / static_cast<double>(i1 - i0));
                }
                precision.push_back(inverse(P));
                smooth.push_back(inverse(G));
            }
        }
        if (std::getenv("LUMIVIZ_34K7D4_LISTENING_POINT") != nullptr)
        {
            {
                // the magnitude of the round-trip filter of the first string against the exact round trip, per band: dB
                // per round trip and summed over 0.4 s (f₀ · 0.4 round trips) — positive = the filter loses less
                const kz::PluckNote note = kz::pluckNote(performanceWithTable(name, inst), f.key, -1, static_cast<int>(f.velocityLevel), static_cast<long long>(kFrames), kFs);
                REQUIRE(note.errorText.empty());
                const kz::LoopString& sa = note.strings.front();
                const double f0 = lumi::core_models::roundtrip::fundamentalOfString(sa.values, sa.length);
                std::ostringstream b;
                for (const double hz : {500.0, 1000.0, 2000.0, 4000.0, 6000.0, 8000.0, 10000.0, 12000.0, 16000.0, 20000.0})
                {
                    const double filter = std::abs(sa.filter.response(2.0 * std::numbers::pi * hz / kClockRate));
                    const double target = lumi::core_models::roundtrip::roundTripOfString(sa.values, sa.length, hz).magnitude;
                    const double db = 20.0 * std::log10(filter / target);
                    b << " " << hz << ": " << db << " / " << db * f0 * 0.4;
                }
                MESSAGE("    Round-trip filter against exact (dB per round trip / in 0.4 s), f0 " << f0 << " Hz:" << b.str());
                // per string the loss per round trip at the partials 1-12: filter against exact in percent (positive =
                // loses more)
                for (std::size_t s = 0; s < note.strings.size(); ++s)
                {
                    const kz::LoopString& stringIndex = note.strings[s];
                    const double reason = lumi::core_models::roundtrip::fundamentalOfString(stringIndex.values, stringIndex.length);
                    std::ostringstream v;
                    for (int n = 1; n <= 12; ++n)
                    {
                        const double hz = reason * n;
                        const double filter = std::log(std::abs(stringIndex.filter.response(2.0 * std::numbers::pi * hz / kClockRate)));
                        v << " " << n << ": " << 100.0 * (filter / std::log(lumi::core_models::roundtrip::roundTripOfString(stringIndex.values, stringIndex.length, hz).magnitude) - 1.0);
                    }
                    MESSAGE("    String " << s << ", " << reason << " Hz, loss per round trip against exact (%):" << v.str());
                }
            }
        }
        const auto falloffOf = [](const std::vector<std::vector<double>>& p) { return rmsDbChannels(p, 1.0, 2.0) - rmsDbChannels(p, kPreRoll, kPreRoll + 0.4); };
        const double lufs = momentaryMaxLikeReference(pressure), falloff = falloffOf(pressure);
        const double pathLufs = lufs - momentaryMaxLikeReference(precision), pathFalloff = falloff - falloffOf(precision);
        const double dLufs = momentaryMaxLikeReference(smooth) - f.listeningPointSmooth[0], dFalloff = falloffOf(smooth) - f.listeningPointSmooth[1];
        CHECK(std::abs(pathLufs) <= kPathLimitLu);
        CHECK(std::abs(dLufs) <= (f.instrument == "gitarre" ? 0.01 : 0.05));
        CHECK(std::abs(dFalloff) <= 0.3);
        MESSAGE(f.name << ": " << pressure.size() << " listening point(s), smoothed against the reference " << dLufs << " LU, 1-2 s against 0-0.4 s " << dFalloff
                       << " dB | path of the program against exact " << pathLufs << " LU, " << pathFalloff << " dB | at the listening point " << lufs
                       << " LUFS, against the reference " << lufs - f.listeningPoint[0] << " LU, " << falloff - f.listeningPoint[1] << " dB (report only)");
        ++computed;
    }
    CHECK(computed == 22);
}

// ---------------------------------------------------------------- 34k-7d-5: sympathetic resonance

namespace
{
/// A case of `werte/zupf_mitschwingen.txt` (`proben/2026-11-30_S227_bezug_mitschwingen.py`).
struct SympatheticCase
{
    std::string name, instrument;
    int key = 0, plucked = 0;
    kz::Pedals pedals{0, 0, 0, 0, 0, 0, 0};  ///< only `zupf_pedale.txt`
    struct Free
    {
        int bridgePoint = 0;
        double length = 0.0, tension = 0.0, mass = 0.0;
    };
    std::vector<Free> free;
    struct Point
    {
        int key = 0;
        std::array<double, 2> band{};   ///< 0–1 / 1–3 s
        std::array<double, 3> top{};   ///< 4–8 / 8–12 / 12–20 kHz early
        std::array<double, 2> filter{}; ///< like `band`, with the filter of the table instead of the exact round trip
                                        ///< (`zupf_pedale.txt`)
    };
    bool hasFilter = false;
    std::vector<Point> points;
    std::vector<std::array<double, 3>> partials;
    std::array<double, 2> listeningPoint{}, listeningPointSmooth{};
};

std::vector<SympatheticCase> readSympatheticResonance(const char* name)
{
    std::ifstream f(testpaths::folder() / "werte" / name);
    REQUIRE(f.good());
    std::vector<SympatheticCase> cases;
    std::string row, w;
    while (std::getline(f, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        std::string kind;
        z >> kind;
        if (kind == "fall")
        {
            SympatheticCase x;
            z >> x.name >> x.instrument >> w >> x.key >> w >> x.plucked;
            cases.push_back(x);
            continue;
        }
        REQUIRE(!cases.empty());
        SympatheticCase& m = cases.back();
        if (kind == "pedale")
        {
            for (int& p : m.pedals) z >> p;
        }
        else if (kind == "frei")
        {
            SympatheticCase::Free x;
            z >> w >> x.bridgePoint >> w >> x.length >> w >> x.tension >> w >> x.mass;
            m.free.push_back(x);
        }
        else if (kind == "punkt")
        {
            SympatheticCase::Point p;
            z >> p.key >> p.band[0] >> p.band[1] >> p.top[0] >> p.top[1] >> p.top[2];
            m.points.push_back(p);
        }
        else if (kind == "punktfilter")
        {
            int key = 0;
            std::array<double, 2> x{};
            z >> key >> x[0] >> x[1];
            const auto it = std::find_if(m.points.begin(), m.points.end(), [&](const SympatheticCase::Point& p) { return p.key == key; });
            REQUIRE(it != m.points.end());
            it->filter = x;
            m.hasFilter = true;
        }
        else if (kind == "teilton")
        {
            int n = 0;
            std::array<double, 3> x{};
            z >> n >> x[0] >> x[1] >> x[2];
            m.partials.push_back(x);
        }
        else if (kind == "hoerort") z >> m.listeningPoint[0] >> m.listeningPoint[1];
        else if (kind == "hoerortglatt") z >> m.listeningPointSmooth[0] >> m.listeningPointSmooth[1];
        REQUIRE_FALSE(z.fail());
    }
    return cases;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-5 sympathetic resonance against the reference")
{
    // The path of the program up to the force per bridge point (`PluckCore::computeAtBridge` with the body in the job),
    // against the reference with the same sympathetic strings (GZ3 a, GZ8 a): the selection of the strings, the force
    // at every point, the partials at the played point, the loudness at the listening point with smoothed radiation
    // (GH1 a; one channel per point and listening point). Thresholds as in 7d-4; at the points of the sympathetic
    // strings 0.3 instead of 0.1 dB in 0-1 s (measured S227 ≤ 0.25 dB, harp 72 at point 84, 26 dB below the played one:
    // an open string responds to partials that almost hit its own, there it depends more strongly on position and loss
    // of the round-trip filter); points more than 40 dB below the loudest are only a message.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    int computed = 0;
    std::vector<SympatheticCase> cases = readSympatheticResonance("zupf_mitschwingen.txt");
    REQUIRE(cases.size() == 6u);
    // 34k-7d-6 (PD1 a to PD4 a): additionally the harp with pedal positions (`proben/2026-11-30_S228_bezug_pedale.py`)
    for (SympatheticCase& f : readSympatheticResonance("zupf_pedale.txt")) cases.push_back(std::move(f));
    for (const SympatheticCase& f : cases)
    {
        CAPTURE(f.name);
        const std::string name = bodyName(f.instrument);
        const lumi::body::Body body = loadBodyFile(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
        const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
        kz::PluckPerformance performance = performanceWithTable(name, inst);
        performance.pedals = f.pedals;
        const kz::PluckCore core(performance);
        const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;

        // the selection of the sympathetic strings
        const std::vector<kz::FreeString> free = kz::freeStrings(performance, f.key, -1);
        REQUIRE(free.size() == f.free.size());
        for (std::size_t i = 0; i < free.size(); ++i)
        {
            CAPTURE(i);
            CHECK(free[i].bridgeKey == f.free[i].bridgePoint);
            CHECK_FALSE(free[i].stringIndex.plucked);
            CHECK(free[i].stringIndex.damperStart < 0);  // NF1 a
            same(free[i].stringIndex.length, f.free[i].length, "laenge");
            same(free[i].stringIndex.values.tension, f.free[i].tension, "T");
            same(free[i].stringIndex.values.mass, f.free[i].mass, "m");
        }

        lumi::core_models::ToneJob job = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        job.notes.front().start = offset;
        job.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
        job.bridge = bridge;
        std::vector<lumi::core_models::BridgeForce> forces;
        const auto t0 = std::chrono::steady_clock::now();
        core.computeAtBridge(job, forces, nullptr);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(forces.size() == f.points.size());
        std::vector<std::vector<double>> force;
        for (const lumi::core_models::BridgeForce& k : forces)
        {
            force.emplace_back(k.force.size());
            for (std::size_t i = 0; i < k.force.size(); ++i) force.back()[i] = static_cast<double>(k.force[i]) * reference;
        }

        // the force per bridge point
        double loudest = -1e300;
        for (const SympatheticCase::Point& p : f.points) loudest = std::max(loudest, p.band[0]);
        std::array<double, 2> largest{}, largestFilter{};
        std::array<double, 3> top{};
        const double v = kPreRoll;
        for (std::size_t p = 0; p < force.size(); ++p)
        {
            CAPTURE(p);
            CHECK(forces[p].key == f.points[p].key);
            const std::array<double, 2> d = {bandDb(force[p], v, v + 1.0) - f.points[p].band[0], bandDb(force[p], 1.0, 3.0) - f.points[p].band[1]};
            const bool counts = f.points[p].band[0] >= loudest - 40.0;
            if (counts)
            {
                // S228: with pedals two strings can be coupled in unison — their points move by several dB with tenths
                // of a cent. The deviation from the exact round trip is that of the filter
                // (`proben/2026-11-30_S228_pedale_einklang.txt`); there the loop is checked against the closed
                // calculation with the filter of the table
                if (p == 0 || !f.hasFilter)
                {
                    CHECK(std::abs(d[0]) <= (p == 0 ? kBandLimitDb[1] : 0.3));
                    CHECK(std::abs(d[1]) <= kBandLimitDb[2]);
                }
                if (f.hasFilter)
                {
                    const std::array<double, 2> df = {bandDb(force[p], v, v + 1.0) - f.points[p].filter[0], bandDb(force[p], 1.0, 3.0) - f.points[p].filter[1]};
                    CHECK(std::abs(df[0]) <= 0.1);
                    CHECK(std::abs(df[1]) <= 0.1);
                    for (std::size_t j = 0; j < 2; ++j) largestFilter[j] = std::max(largestFilter[j], std::abs(df[j]));
                }
                for (std::size_t j = 0; j < 2; ++j) largest[j] = std::max(largest[j], std::abs(d[j]));
            }
            if (std::getenv("LUMIVIZ_34K7D5_POINTS") != nullptr)
                MESSAGE("    Point " << forces[p].key << ": " << f.points[p].band[0] << " / " << f.points[p].band[1] << " dB, core " << d[0] << " / " << d[1]
                                     << (counts ? "" : " (soft)"));
            for (std::size_t j = 0; p == 0 && j < kTopBands.size(); ++j)
            {
                top[j] = bandDb(force[p], v, v + 0.4, kTopBands[j][0], kTopBands[j][1]) - f.points[p].top[j];
                if (f.points[p].top[j] >= f.points[p].band[0] - kTopDistanceDb) CHECK(std::abs(top[j]) <= kTopLimitDb);
            }
        }

        // the partials at the played point
        const std::vector<std::array<double, 3>> tt = partials(force.front(), 440.0 * std::exp2((f.key - 69) / 12.0));
        REQUIRE(tt.size() == f.partials.size());
        double strongest = -1e300, cent = 0.0, early = 0.0, late = 0.0;
        for (const auto& t : f.partials) strongest = std::max(strongest, t[1]);
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (f.partials[n][1] < strongest - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.partials[n][0])), df = std::abs(tt[n][1] - f.partials[n][1]);
            CHECK(dc <= 1.0);
            CHECK(df <= (f.partials[n][1] >= strongest - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            early = std::max(early, df);
            if (f.partials[n][2] > f.partials[n][1] - 60.0) late = std::max(late, std::abs(tt[n][2] - f.partials[n][2]));
        }

        // the pressure on ω − i s₀ as in 7d-4 (d): exact (all points together, only a message) and smoothed per point
        constexpr std::size_t N = 192000;
        const double s0 = 2.0;
        const std::size_t places = body.listeningPoints.size();
        std::vector<std::vector<std::complex<double>>> sum(places, std::vector<std::complex<double>>(N / 2 + 1));
        std::vector<std::vector<double>> precision, smooth;
        const auto inverse = [&](std::vector<std::complex<double>>& X) {
            std::vector<double> p(N);
            lumi::core_models::fft().backward(X, p);
            for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p.resize(kFrames);
            return p;
        };
        for (std::size_t p = 0; p < force.size(); ++p)
        {
            const int point = lumi::loop::bridgePointOf(body, forces[p].key);
            REQUIRE(point >= 0);
            std::vector<double> x(N, 0.0);
            for (std::size_t i = 0; i < force[p].size() && i < N; ++i) x[i] = force[p][i] * std::exp(-s0 * static_cast<double>(i) / kFs);
            std::vector<std::complex<double>> X(N / 2 + 1);
            lumi::core_models::fft().forward(x, X);
            std::vector<std::vector<std::complex<double>>> H(places, std::vector<std::complex<double>>(X.size()));
            constexpr std::size_t kBlock = 2048;
            lumi::core_models::parallelPer((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
                for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
                {
                    const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                    for (const lumi::body::ModeInBody& m : modes)
                    {
                        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                        const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(point)) * (-w * w) /
                                                       (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                        for (std::size_t h = 0; h < places; ++h) H[h][k] += c * m.radiation[h];
                    }
                }
            });
            for (std::size_t h = 0; h < places; ++h)
            {
                std::vector<double> cumulative(X.size() + 1, 0.0);
                for (std::size_t k = 0; k < X.size(); ++k) cumulative[k + 1] = cumulative[k] + std::norm(H[h][k]);
                std::vector<std::complex<double>> Gl(X.size());
                for (std::size_t k = 0; k < X.size(); ++k)
                {
                    const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                    const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                    sum[h][k] += X[k] * H[h][k];
                    Gl[k] = X[k] * std::sqrt(std::max(0.0, cumulative[i1] - cumulative[i0]) / static_cast<double>(i1 - i0));
                }
                smooth.push_back(inverse(Gl));
            }
        }
        for (auto& X : sum) precision.push_back(inverse(X));
        const auto falloffOf = [](const std::vector<std::vector<double>>& p) { return rmsDbChannels(p, 1.0, 2.0) - rmsDbChannels(p, kPreRoll, kPreRoll + 0.4); };
        const double dLufs = momentaryMaxLikeReference(smooth) - f.listeningPointSmooth[0], dFalloff = falloffOf(smooth) - f.listeningPointSmooth[1];
        CHECK(std::abs(dLufs) <= (f.instrument == "gitarre" ? 0.01 : 0.05));
        CHECK(std::abs(dFalloff) <= 0.3);
        MESSAGE(f.name << ": " << force.size() << " points, " << free.size() << " free | force per point largest deviation " << largest[0] << " / " << largest[1]
                       << " dB (0-1 / 1-3 s), against the filter of the table " << largestFilter[0] << " / " << largestFilter[1] << " dB, above 4 kHz " << top[0] << " " << top[1] << " " << top[2] << " | partials " << cent << " cents, early " << early
                       << " dB, late " << late << " dB | smoothed " << dLufs << " LU, " << dFalloff << " dB | exact (report only) "
                       << momentaryMaxLikeReference(precision) - f.listeningPoint[0] << " LU, " << falloffOf(precision) - f.listeningPoint[1] << " dB | tail "
                       << static_cast<double>(core.tail(job, 60 * 48000)) / kFs << " s | " << seconds << " s compute time for 3.75 s");
        ++computed;
    }
    CHECK(computed == 11);
}

TEST_CASE("InstrumentModels 34k-7d-5 sympathetic resonance: selection per instrument; without a bridge; end of the note (NF1 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance harp = performanceWithTable("concert_harp", inst), guitar = performanceWithTable("classical_guitar", inst);
    CHECK(kz::freeStrings(performanceWithTable("harpsichord", inst), 60, -1).empty());
    // the harp (PD2 a): at C♯ no string lies in unison, in the fifth or the fourth in C major
    const auto keys = [](const std::vector<kz::FreeString>& f) {
        std::vector<int> t;
        for (const kz::FreeString& x : f) t.push_back(x.bridgeKey);
        return t;
    };
    CHECK(kz::freeStrings(harp, 61, -1).empty());
    CHECK(keys(kz::freeStrings(harp, 60, -1)).size() == 19u);
    for (const int t : keys(kz::freeStrings(harp, 60, -1)))
    {
        CAPTURE(t);
        const int half = (t % 12 + 12) % 12;
        CHECK((half == 0 || half == 5 || half == 7));  // C, F, G
        CHECK(t != 60);
    }
    // the guitar: all strings except the played one, even if the note names another string (ZK2 a)
    CHECK(keys(kz::freeStrings(guitar, 57, -1)) == std::vector<int>{40, 45, 50, 59, 64});
    CHECK(keys(kz::freeStrings(guitar, 57, 2)) == std::vector<int>{40, 45, 55, 59, 64});

    // without a bridge: one force, as without sympathetic resonance; with a bridge: one per point, `compute` gives the sum
    kz::PluckPerformance alone = guitar;
    alone.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore with(guitar), without(alone);
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(57, 220.0, 0, 9600, 48000, kFs);
    std::vector<lumi::core_models::BridgeForce> kWith, kWithout;
    with.computeAtBridge(a, kWith);
    without.computeAtBridge(a, kWithout);
    REQUIRE(kWith.size() == 1u);
    CHECK(kWith.front().force == kWithout.front().force);
    CHECK(with.tail(a, 1 << 22) == without.tail(a, 1 << 22));
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("classical_guitar")));
    a.bridge = bridge;
    with.computeAtBridge(a, kWith);
    without.computeAtBridge(a, kWithout);
    REQUIRE(kWith.size() == 6u);
    REQUIRE(kWithout.size() == 1u);
    CHECK(kWith.front().key == 55);
    std::vector<float> tone;
    with.compute(a, tone);
    std::vector<float> sum(tone.size(), 0.0f);
    for (const lumi::core_models::BridgeForce& k : kWith)
        for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += k.force[i];
    CHECK(tone == sum);
    // NF1 a: after the end of the note (0.2 s, damped in 80 ms) the force of the free strings still carries on, that of
    // the played one falls; the tail reaches further accordingly
    const auto level = [&](const std::vector<float>& k, double from) {
        std::vector<double> d(k.begin(), k.end());
        return bandDb(d, from, from + 0.2);
    };
    double freeLoud = -1e300;
    for (std::size_t p = 1; p < kWith.size(); ++p) freeLoud = std::max(freeLoud, level(kWith[p].force, 0.5));
    MESSAGE("after the end of the note (0.5-0.7 s): played alone " << level(kWithout.front().force, 0.5) << " dB, with " << level(kWith.front().force, 0.5)
                                                               << " dB, loudest free " << freeLoud << " dB; tail "
                                                               << static_cast<double>(with.tail(a, 1 << 22)) / kFs << " s against "
                                                               << static_cast<double>(without.tail(a, 1 << 22)) / kFs << " s");
    CHECK(freeLoud > level(kWithout.front().force, 0.5) + 10.0);
    CHECK(with.tail(a, 1 << 22) > without.tail(a, 1 << 22));
    CHECK(with.tail(a, 24000) == 24000);
}

TEST_CASE("InstrumentModels 34k-7d-6 pedals: played string; sympathetic resonance; table (PD1 a to PD4 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    kz::PluckPerformance harp = performanceWithTable("concert_harp", inst);
    using HS = kz::HarpString;
    CHECK(harp.hasPedals);
    for (const kz::Preset& v : kz::templates()) CHECK(v.performance.hasPedals == (v.name == "concert_harp"));

    // C major: every key plays the string of the key (as before the pedals, KQ22 a)
    for (int t = harp.noteMin; t <= harp.noteMax; ++t)
    {
        CAPTURE(t);
        const HS h = kz::playedHarpString(harp, t);
        CHECK(h == kz::harpStringOfKey(harp, t));
        CHECK(h.key() == t);
        CHECK(kz::isStringOfKey(harp, h));
        const auto a = kz::keyStringFrom(harp, h), b = kz::keyStringFrom(harp, t);
        REQUIRE(a);
        REQUIRE(b);
        CHECK(a->length == b->length);
        CHECK(a->bridgeKey == b->bridgeKey);
        const kz::PluckNote n = kz::pluckNote(harp, t, -1, 0, 1000, kFs);
        CHECK(n.errorText.empty());
        CHECK(n.bridgeKey == t);
    }
    // PD3 a: ♮ before ♯ before ♭; unplayable: the string of the key with its own pedal
    harp.pedals = {-1, -1, -1, -1, -1, -1, -1};
    CHECK(kz::playedHarpString(harp, 59) == HS{60, -1});
    CHECK(kz::playedHarpString(harp, 60) == HS{60, 0});  // not playable in C-flat major
    CHECK(kz::playedHarpString(harp, 61) == HS{62, -1});
    CHECK(kz::pluckNote(harp, 59, -1, 0, 1000, kFs).bridgeKey == 60);
    harp.pedals = {0, 1, -1, 1, -1, 0, 1};
    CHECK(kz::playedHarpString(harp, 63) == HS{62, 1});
    CHECK(kz::playedHarpString(harp, 60) == HS{60, 0});
    // PD2 a: the string in unison (E♭ to D♯) resonates, at its own bridge point
    std::vector<int> points;
    for (const kz::FreeString& f : kz::freeStrings(harp, 63, -1)) points.push_back(f.bridgeKey);
    CHECK(std::find(points.begin(), points.end(), 64) != points.end());
    CHECK(std::find(points.begin(), points.end(), 63) == points.end());

    // every key in each of the 2187 diagrams: the string gives the tone, and the table has its entry
    std::map<std::pair<int, int>, bool> present;
    for (const kz::RoundTripEntry& u : harp.roundTrip) present[{u.key, u.stringKey}] = true;
    int wrongButton = 0, missing = 0;
    for (int code = 0; code < 2187; ++code)
    {
        for (int i = 0, c = code; i < 7; ++i, c /= 3) harp.pedals[static_cast<std::size_t>(i)] = c % 3 - 1;
        for (int t = harp.noteMin; t <= harp.noteMax; ++t)
        {
            const HS h = kz::playedHarpString(harp, t);
            wrongButton += h.key() != t ? 1 : 0;
            missing += present.count({t, kz::isStringOfKey(harp, h) ? -1 : h.naturalNote}) ? 0 : 1;
        }
    }
    CHECK(wrongButton == 0);
    CHECK(missing == 0);

    // the values there and back through the table of the core
    harp.pedals = {-1, 0, 1, 1, 0, -1, 0};
    const kz::PluckPerformance z = kz::performanceFrom(kz::valuesFrom(harp));
    CHECK(z.hasPedals);
    CHECK(z.pedals == harp.pedals);
    // without a mechanism (the others) a diagram has no effect
    kz::PluckPerformance cembalo = performanceWithTable("harpsichord", inst), altered = cembalo;
    altered.pedals = {1, 1, 1, 1, 1, 1, 1};
    const kz::PluckNote a = kz::pluckNote(cembalo, 60, -1, 0, 1000, kFs), b = kz::pluckNote(altered, 60, -1, 0, 1000, kFs);
    REQUIRE(a.strings.size() == 1u);
    REQUIRE(b.strings.size() == 1u);
    CHECK(a.strings.front().length == b.strings.front().length);
    CHECK(a.bridgeKey == b.bridgeKey);
}

TEST_CASE("InstrumentModels GS-5-2 diagram from the job as from the table (GS12 a)")
{
    // The diagram through the lanes `pedalC` … `pedalB` of the job computes bit for bit like the same diagram in the
    // table — on the cases of `zupf_pedale.txt` (harp in E-flat major, C-flat major, diminished, whole tone, C major),
    // with body and sympathetic strings; a lane without points or a missing pedal leaves the position of the table.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance table = performanceWithTable("concert_harp", inst);
    const lumi::body::Body body = loadBodyFile(bodyName("concert_harp"));
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    static constexpr std::array<const char*, 7> kNames = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    const auto frames = static_cast<lumi::core_models::Frames>(kFs / 2);  // 0.5 s: selection and loop, not the tail
    const std::vector<SympatheticCase> cases = readSympatheticResonance("zupf_pedale.txt");
    REQUIRE(cases.size() == 5u);
    for (const SympatheticCase& f : cases)
    {
        CAPTURE(f.name);
        kz::PluckPerformance withTable = table;
        withTable.pedals = f.pedals;
        const kz::PluckCore fromTable(withTable), fromLane(table);  // the second harp is set to C major in the table
        const auto jobOf = [&](bool lanes) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), 0, frames, frames, kFs);
            a.bridge = bridge;
            if (lanes)
                for (std::size_t i = 0; i < kNames.size(); ++i)
                    a.lanes.push_back({kNames[i], {{0, static_cast<double>(f.pedals[i])}}});
            return a;
        };
        const lumi::core_models::ToneJob withLane = jobOf(true);
        CHECK(kz::diagramFrom(table, withLane) == f.pedals);
        CHECK(kz::diagramFrom(withTable, jobOf(false)) == f.pedals);
        std::vector<lumi::core_models::BridgeForce> a, b;
        fromTable.computeAtBridge(jobOf(false), a, nullptr);
        fromLane.computeAtBridge(withLane, b, nullptr);
        REQUIRE(a.size() == b.size());
        for (std::size_t p = 0; p < a.size(); ++p)
        {
            CAPTURE(p);
            CHECK(a[p].key == b[p].key);
            CHECK(a[p].force == b[p].force);
        }
        CHECK(fromTable.tail(jobOf(false), 1'000'000'000) == fromLane.tail(withLane, 1'000'000'000));
    }
    // a missing pedal and a lane without points: the position of the table; values outside to −1 … 1
    kz::PluckPerformance es = table;
    es.pedals = {0, -1, -1, 0, 0, -1, -1};
    lumi::core_models::ToneJob part = lumi::core_models::singleNote(60, 261.6, 0, 100, 100, kFs);
    part.lanes.push_back({"pedalA", {{0, 0.0}}});
    part.lanes.push_back({"pedalF", {{0, 3.0}}});
    part.lanes.push_back({"pedalG", {}});
    CHECK(kz::diagramFrom(es, part) == kz::Pedals{0, -1, -1, 1, 0, 0, -1});
    // without a pedal mechanism (the other instruments of the core) the lanes have no effect
    const kz::PluckPerformance guitar = performanceWithTable("classical_guitar", inst);
    CHECK(kz::diagramFrom(guitar, part) == guitar.pedals);
    // the info names the seven lanes
    const lumi::core_models::CoreType* type = lumi::core_models::cores().type("pluckedString");
    REQUIRE(type != nullptr);
    for (const char* n : kNames) CHECK(std::find(type->info.lanes.begin(), type->info.lanes.end(), n) != type->info.lanes.end());
}

// ---------------------------------------------------------------- 34k-7d-6: key impulse

TEST_CASE("InstrumentModels 34k-7d-6 key impulse against the reference")
{
    // GZ10 a, KQ30 a: the path of the program up to the force at the bridge point, the harpsichord with the key impulse
    // against `werte/zupf_tastenstoss.txt` (`proben/2026-11-30_S228_bezug_tastenstoss.py`): the whole force, the force
    // of the string from the impulse alone (with minus without minus the impulse itself — the loop is linear), the
    // loudness and the band 30-300 Hz with smoothed radiation (GH1 a). Thresholds as in 7d-4, set before the
    // measurement; `back` 0.5 dB.
    struct ImpulseCase
    {
        std::string name;
        int key = 0;
        double velocityLevel = 0.0, momentum = 0.0, width = 0.0, low = 0.0;
        std::array<double, 3> force{};
        std::array<double, 2> back{}, listeningPoint{}, listeningPointSmooth{};
    };
    std::vector<ImpulseCase> cases;
    {
        std::ifstream f(testpaths::folder() / "werte" / "zupf_tastenstoss.txt");
        REQUIRE(f.good());
        std::string row, w;
        while (std::getline(f, row))
        {
            if (row.empty() || row[0] == '#') continue;
            std::istringstream z(row);
            std::string kind;
            z >> kind;
            if (kind == "fall")
            {
                ImpulseCase x;
                z >> x.name >> w >> x.key >> w >> x.velocityLevel >> w >> x.momentum >> w >> x.width;
                cases.push_back(x);
                continue;
            }
            REQUIRE(!cases.empty());
            ImpulseCase& s = cases.back();
            if (kind == "kraft") z >> s.force[0] >> s.force[1] >> s.force[2];
            else if (kind == "rueck") z >> s.back[0] >> s.back[1];
            else if (kind == "hoerort") z >> s.listeningPoint[0] >> s.listeningPoint[1];
            else if (kind == "hoerortglatt") z >> s.listeningPointSmooth[0] >> s.listeningPointSmooth[1];
            else if (kind == "tief") z >> s.low;
            REQUIRE_FALSE(z.fail());
        }
    }
    REQUIRE(cases.size() == 7u);

    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const lumi::body::Body body = loadBodyFile("harpsichord");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    const kz::PluckPerformance performance = performanceLikeReference("harpsichord", inst);
    kz::PluckPerformance silent = performance;
    silent.impulseMomentum = 0.0;
    const kz::PluckCore with(performance), without(silent);
    const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    const std::size_t places = body.listeningPoints.size();

    for (const ImpulseCase& f : cases)
    {
        CAPTURE(f.name);
        const kz::PluckNote note = kz::pluckNote(performance, f.key, -1, static_cast<int>(f.velocityLevel), 48000, kFs);
        REQUIRE(note.errorText.empty());
        same(note.impulseMomentum, f.momentum, "impuls");
        same(performance.impulseWidth, f.width, "breite");
        lumi::core_models::ToneJob job = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), static_cast<int>(f.velocityLevel),
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        job.notes.front().start = offset;
        job.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);

        // no impulse without a body: bit for bit the same force
        std::vector<lumi::core_models::BridgeForce> a, b;
        if (f.velocityLevel < 0.0)
        {
            lumi::core_models::ToneJob brief = job;
            brief.frames = 9600;
            with.computeAtBridge(brief, a);
            without.computeAtBridge(brief, b);
            CHECK(a.front().force == b.front().force);
        }
        job.bridge = bridge;
        with.computeAtBridge(job, a);
        without.computeAtBridge(job, b);
        REQUIRE(a.size() == 1u);
        REQUIRE(b.size() == 1u);
        std::vector<double> force(kFrames), back(kFrames);
        double sum = 0.0;
        for (std::size_t i = 0; i < kFrames; ++i)
        {
            const double x = (static_cast<double>(i) / kFs - kPreRoll) / f.width;
            const double impulse = f.momentum / (f.width * std::sqrt(2.0 * std::numbers::pi)) * std::exp(-0.5 * x * x);
            sum += impulse / kFs;
            force[i] = static_cast<double>(a.front().force[i]) * reference;
            back[i] = force[i] - static_cast<double>(b.front().force[i]) * reference - impulse;
        }
        CHECK(sum == doctest::Approx(f.momentum).epsilon(1e-6));
        const double v = kPreRoll;
        const std::array<double, 3> dK = {bandDb(force, v, v + 0.1) - f.force[0], bandDb(force, v, v + 1.0) - f.force[1], bandDb(force, 1.0, 3.0) - f.force[2]};
        const std::array<double, 2> dR = {bandDb(back, v, v + 0.1) - f.back[0], bandDb(back, v, v + 1.0) - f.back[1]};
        for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(dK[j]) <= kBandLimitDb[j]);
        for (const double d : dR) CHECK(std::abs(d) <= 0.5);

        // the pressure on ω − i s₀, exact (only a message) and smoothed
        constexpr std::size_t N = 192000;
        const double s0 = 2.0;
        const int point = lumi::loop::bridgePointOf(body, a.front().key);
        REQUIRE(point >= 0);
        std::vector<double> x(N, 0.0);
        for (std::size_t i = 0; i < kFrames; ++i) x[i] = force[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
        std::vector<std::complex<double>> X(N / 2 + 1);
        lumi::core_models::fft().forward(x, X);
        std::vector<std::vector<std::complex<double>>> H(places, std::vector<std::complex<double>>(X.size()));
        constexpr std::size_t kBlock = 2048;
        lumi::core_models::parallelPer((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
            for (std::size_t k = block * kBlock; k < std::min(X.size(), (block + 1) * kBlock); ++k)
            {
                const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(k) * kFs / static_cast<double>(N), -s0);
                for (const lumi::body::ModeInBody& m : modes)
                {
                    const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                    const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(point)) * (-w * w) /
                                                   (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                    for (std::size_t h = 0; h < places; ++h) H[h][k] += c * m.radiation[h];
                }
            }
        });
        std::vector<std::vector<double>> precision, smooth;
        const auto inverse = [&](std::vector<std::complex<double>>& S) {
            std::vector<double> p(N);
            lumi::core_models::fft().backward(S, p);
            for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p.resize(kFrames);
            return p;
        };
        for (std::size_t h = 0; h < places; ++h)
        {
            std::vector<double> cumulative(X.size() + 1, 0.0);
            for (std::size_t k = 0; k < X.size(); ++k) cumulative[k + 1] = cumulative[k] + std::norm(H[h][k]);
            std::vector<std::complex<double>> G(X.size()), E(X.size());
            for (std::size_t k = 0; k < X.size(); ++k)
            {
                const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(k) * std::exp2(-1.0 / 6.0)));
                const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(k) * std::exp2(1.0 / 6.0))) + 1);
                E[k] = X[k] * H[h][k];
                G[k] = X[k] * std::sqrt(std::max(0.0, cumulative[i1] - cumulative[i0]) / static_cast<double>(i1 - i0));
            }
            precision.push_back(inverse(E));
            smooth.push_back(inverse(G));
        }
        const auto falloffOf = [](const std::vector<std::vector<double>>& p) { return rmsDbChannels(p, 1.0, 2.0) - rmsDbChannels(p, kPreRoll, kPreRoll + 0.4); };
        double power = 0.0;
        for (const std::vector<double>& p : smooth) power += std::pow(10.0, bandDb(p, v, v + 0.2, 30.0, 300.0) / 10.0);
        const double dLufs = momentaryMaxLikeReference(smooth) - f.listeningPointSmooth[0], dFalloff = falloffOf(smooth) - f.listeningPointSmooth[1];
        const double dLow = 10.0 * std::log10(power / static_cast<double>(smooth.size())) - f.low;
        CHECK(std::abs(dLufs) <= 0.05);
        CHECK(std::abs(dFalloff) <= 0.3);
        CHECK(std::abs(dLow) <= 0.1);
        MESSAGE(f.name << ": force " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB | string from the impulse (" << f.back[1] << " dB) " << dR[0] << " / " << dR[1]
                       << " dB | smoothed " << dLufs << " LU, falloff " << dFalloff << " dB, 30-300 Hz " << dLow << " dB | exact (report only) "
                       << momentaryMaxLikeReference(precision) - f.listeningPoint[0] << " LU");
    }
    // only the harpsichord has a key impulse
    for (const kz::Preset& templateValue : kz::templates())
    {
        CAPTURE(templateValue.name);
        CHECK((templateValue.performance.impulseMomentum > 0.0) == (templateValue.name == "harpsichord"));
    }
}

// ---------------------------------------------------------------- 34k-7d-6: buff stop

namespace
{
/// GH1 a: the pressure at every listening point with smoothed radiation (per third octave of the power, like
/// `glatte_abstrahlung` of the reference) from the force at the bridge point `point`, `kFrames` values. The smoothed
/// radiation carries no phase: its response lies symmetrically around zero and reaches before the impulse (S239, LI1 a)
/// — for levels over the tone, not for windows around a change. `smooth = false` computes with the exact transfer of
/// the modes (causal).
std::vector<std::vector<double>> smoothListeningPoint(const std::vector<double>& force, const std::vector<lumi::body::ModeInBody>& modes, int point,
                                                std::size_t places, bool smooth = true)
{
    constexpr std::size_t N = 192000;
    const double s0 = 2.0;
    std::vector<double> x(N, 0.0);
    for (std::size_t i = 0; i < std::min(kFrames, force.size()); ++i) x[i] = force[i] * std::exp(-s0 * static_cast<double>(i) / kFs);
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(x, X);
    std::vector<std::vector<std::complex<double>>> H(places, std::vector<std::complex<double>>(X.size()));
    constexpr std::size_t kBlock = 2048;
    lumi::core_models::parallelPer((X.size() + kBlock - 1) / kBlock, [&](std::size_t block) {
        for (std::size_t q = block * kBlock; q < std::min(X.size(), (block + 1) * kBlock); ++q)
        {
            const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(q) * kFs / static_cast<double>(N), -s0);
            for (const lumi::body::ModeInBody& m : modes)
            {
                const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(point)) * (-w * w) /
                                               (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                for (std::size_t h = 0; h < places; ++h) H[h][q] += c * m.radiation[h];
            }
        }
    });
    std::vector<std::vector<double>> pressure;
    for (std::size_t h = 0; h < places; ++h)
    {
        std::vector<double> cumulative(X.size() + 1, 0.0);
        for (std::size_t q = 0; q < X.size(); ++q) cumulative[q + 1] = cumulative[q] + std::norm(H[h][q]);
        std::vector<std::complex<double>> G(X.size());
        for (std::size_t q = 0; q < X.size(); ++q)
        {
            if (!smooth)
            {
                G[q] = X[q] * H[h][q];
                continue;
            }
            const auto i0 = static_cast<std::size_t>(std::ceil(static_cast<double>(q) * std::exp2(-1.0 / 6.0)));
            const auto i1 = std::min(X.size(), static_cast<std::size_t>(std::floor(static_cast<double>(q) * std::exp2(1.0 / 6.0))) + 1);
            G[q] = X[q] * std::sqrt(std::max(0.0, cumulative[i1] - cumulative[i0]) / static_cast<double>(i1 - i0));
        }
        std::vector<double> p(N);
        lumi::core_models::fft().backward(G, p);
        for (std::size_t i = 0; i < N; ++i) p[i] *= std::exp(s0 * static_cast<double>(i) / kFs);
        p.resize(kFrames);
        pressure.push_back(std::move(p));
    }
    return pressure;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-7d-6 buff stop against the reference")
{
    // GZ11 a: the path of the program up to the force at the bridge point, the harpsichord with the buff stop (without
    // the key impulse) against `werte/zupf_lautenzug.txt` (`proben/2026-11-30_S228_bezug_lautenzug.py`, the closed-form
    // nut). Thresholds as in 7d-4, set before the measurement.
    struct BuffStopCase
    {
        std::string name;
        int key = 0;
        double resistance = 0.0, distance = 0.0;
        std::array<double, 3> force{}, top{}, counterpart{};
        std::vector<std::array<double, 3>> partials;
        std::array<double, 2> smooth{};
    };
    std::vector<BuffStopCase> cases;
    {
        std::ifstream f(testpaths::folder() / "werte" / "zupf_lautenzug.txt");
        REQUIRE(f.good());
        std::string row, w;
        while (std::getline(f, row))
        {
            if (row.empty() || row[0] == '#') continue;
            std::istringstream z(row);
            std::string kind;
            z >> kind;
            if (kind == "fall")
            {
                BuffStopCase x;
                z >> x.name >> w >> x.key >> w >> x.resistance >> w >> x.distance;
                cases.push_back(x);
                continue;
            }
            REQUIRE(!cases.empty());
            BuffStopCase& s = cases.back();
            if (kind == "kraft") z >> s.force[0] >> s.force[1] >> s.force[2];
            else if (kind == "oben") z >> s.top[0] >> s.top[1] >> s.top[2];
            else if (kind == "gegen") z >> s.counterpart[0] >> s.counterpart[1] >> s.counterpart[2];
            else if (kind == "hoerortglatt") z >> s.smooth[0] >> s.smooth[1];
            else if (kind == "teilton")
            {
                int n = 0;
                std::array<double, 3> x{};
                z >> n >> x[0] >> x[1] >> x[2];
                s.partials.push_back(x);
            }
            REQUIRE_FALSE(z.fail());
        }
    }
    REQUIRE(cases.size() == 5u);

    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const lumi::body::Body body = loadBodyFile("harpsichord");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    kz::PluckPerformance performance = performanceLikeReference("harpsichord", inst);
    CHECK_FALSE(performance.buffStop);  // off until it is pulled
    performance.impulseMomentum = 0.0;
    performance.buffStop = true;
    const kz::PluckCore with(performance);
    const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    const std::size_t places = body.listeningPoints.size();

    for (const BuffStopCase& f : cases)
    {
        CAPTURE(f.name);
        same(performance.feltResistance, f.resistance, "widerstand");
        same(performance.feltDistance, f.distance, "abstand");
        lumi::core_models::ToneJob job = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        job.notes.front().start = offset;
        job.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
        job.bridge = bridge;
        std::vector<lumi::core_models::BridgeForce> k;
        with.computeAtBridge(job, k);
        REQUIRE(k.size() == 1u);
        std::vector<double> force(kFrames);
        for (std::size_t i = 0; i < kFrames; ++i) force[i] = static_cast<double>(k.front().force[i]) * reference;
        const double v = kPreRoll;
        const std::array<double, 3> dK = {bandDb(force, v, v + 0.1) - f.force[0], bandDb(force, v, v + 1.0) - f.force[1], bandDb(force, 1.0, 3.0) - f.force[2]};
        for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(dK[j]) <= kBandLimitDb[j]);
        std::array<double, 3> dO{};
        for (std::size_t j = 0; j < 3; ++j)
        {
            dO[j] = bandDb(force, v, v + 0.4, kTopBands[j][0], kTopBands[j][1]) - f.top[j];
            if (f.top[j] >= f.force[1] - kTopDistanceDb) CHECK(std::abs(dO[j]) <= kTopLimitDb);
        }
        const std::vector<std::array<double, 3>> tt = partials(force, 440.0 * std::exp2((f.key - 69) / 12.0));
        REQUIRE(tt.size() == f.partials.size());
        double strongest = -1e300, cent = 0.0, early = 0.0;
        for (const auto& t : f.partials) strongest = std::max(strongest, t[1]);
        for (std::size_t n = 0; n < tt.size(); ++n)
        {
            if (f.partials[n][1] < strongest - 60.0) continue;
            CAPTURE(n + 1);
            const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.partials[n][0])), df = std::abs(tt[n][1] - f.partials[n][1]);
            CHECK(dc <= 1.0);
            CHECK(df <= (f.partials[n][1] >= strongest - 40.0 ? 1.0 : 2.0));
            cent = std::max(cent, dc);
            early = std::max(early, df);
        }

        // the pressure with smoothed radiation (GH1 a)
        const int point = lumi::loop::bridgePointOf(body, k.front().key);
        REQUIRE(point >= 0);
        const std::vector<std::vector<double>> smooth = smoothListeningPoint(force, modes, point, places);
        const double dLufs = momentaryMaxLikeReference(smooth) - f.smooth[0];
        const double dFalloff = rmsDbChannels(smooth, 1.0, 2.0) - rmsDbChannels(smooth, kPreRoll, kPreRoll + 0.4) - f.smooth[1];
        CHECK(std::abs(dLufs) <= 0.05);
        CHECK(std::abs(dFalloff) <= 0.3);
        MESSAGE(f.name << ": force " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB, above 4 kHz " << dO[0] << " " << dO[1] << " " << dO[2] << " dB | partials " << cent
                       << " cents, early " << early << " dB | smoothed " << dLufs << " LU, falloff " << dFalloff << " dB | against without (reference) " << f.counterpart[0] << " LU, mal "
                       << f.counterpart[1] << ", " << f.counterpart[2] << " Cent");
    }
}

TEST_CASE("InstrumentModels 34k-7d-6 buff stop: passive at every key; stable; without felt as before")
{
    // the tipping point of GZ11 a and ZN1 a: |ρ| ≤ 1 on the unit circle, for all keys and far around the default
    const auto magnitude = [](const kz::NutFilter& f, double omega) {
        const std::complex<double> zi = std::exp(std::complex<double>(0.0, -omega));
        return std::abs((f.b0 + f.b1 * zi) / (1.0 + f.a1 * zi) * (f.g + zi) / (1.0 + f.g * zi));
    };
    double largest = 0.0;
    for (int key = 29; key <= 89; ++key)
        for (const double R : {0.1, 1.0, 40.0, 1000.0})
            for (const double a : {1e-4, 5e-4, 2e-3})
            {
                const kz::NutFilter f = kz::nutFilterFor(kz::harpsichordString(key).values, R, a);
                CHECK(std::abs(f.a1) < 1.0);
                CHECK(std::abs(f.g) < 1.0);
                for (int i = 0; i <= 2000; ++i) largest = std::max(largest, magnitude(f, std::numbers::pi * i / 2000.0));
            }
    CHECK(largest <= 1.0 + 1e-12);

    // without felt the reflection is exactly −1, in the tick close to the closed form
    CHECK(kz::nutAt({1.0, 0.0}, {0.5, 0.0}, 0.0, 5e-4) == std::complex<double>(-1.0, 0.0));

    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("harpsichord")));
    kz::PluckPerformance performance = performanceWithTable("harpsichord", inst);
    const kz::PluckCore without(performance);
    performance.buffStop = true;
    const kz::PluckCore with(performance);
    for (const int key : {29, 60, 89})
    {
        CAPTURE(key);
        // a note that sounds for 1 s and is then damped at the nut (ZN1 a): falls, faster with the buff stop than without
        lumi::core_models::ToneJob job = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, 48000, 144000, kFs);
        job.bridge = bridge;
        std::vector<lumi::core_models::BridgeForce> a, b;
        with.computeAtBridge(job, a);
        without.computeAtBridge(job, b);
        const auto level = [](const std::vector<float>& k, double from) {
            std::vector<double> d(k.begin(), k.end());
            return bandDb(d, from, from + 0.2);
        };
        const double early = level(a.front().force, 0.1), beforeEnd = level(a.front().force, 0.75), to = level(a.front().force, 1.2), late = level(a.front().force, 2.7);
        CHECK(beforeEnd < early);
        CHECK(to < beforeEnd - 20.0);
        CHECK(late <= to);
        CHECK(beforeEnd < level(b.front().force, 0.75));
        MESSAGE("Key " << key << ": 0,1 / 0,75 / 1,2 / 2,7 s " << early << " / " << beforeEnd << " / " << to << " / " << late << " dB");
    }
    for (const kz::Preset& templateValue : kz::templates()) CHECK_FALSE(templateValue.performance.buffStop);
}

// ---------------------------------------------------------------- S304: the registers of the harpsichord on the body

TEST_CASE("InstrumentModels S304 Stops of the harpsichord at the body: second bridge; sympathetic resonance; compute time (GZ8 a; RG1 a)")
{
    // With the body in the job: the 4' at its own bridge point, the silent strings of the lifted jacks resonate
    // and are damped with the note. The case only reports the compute time.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    file.close();
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("harpsichord")));
    kz::PluckPerformance performance = performanceWithTable("harpsichord", inst);
    REQUIRE(performance.hasRegisters);
    REQUIRE(performance.fourRoundTrip.size() == 61u);
    const kz::PluckCore core(performance), alone(performanceLikeReference("harpsichord", inst));
    using Status = std::vector<const char*>;
    const auto compute = [&](const kz::PluckCore& k, int key, const Status& on, const Status& out, double& seconds,
                            lumi::core_models::Manual manual = lumi::core_models::Manual::Bottom) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, 48000, 96000, kFs);
        a.bridge = bridge;
        a.notes.front().manual = manual;
        for (const char* n : on) a.lanes.push_back({n, {{0, 1.0}}});
        for (const char* n : out) a.lanes.push_back({n, {{0, 0.0}}});
        std::vector<lumi::core_models::BridgeForce> forces;
        const auto t0 = std::chrono::steady_clock::now();
        k.computeAtBridge(a, forces);
        seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        return forces;
    };
    const auto level = [](const std::vector<float>& k, double from, double to) {
        const std::vector<double> d(k.begin(), k.end());
        return bandDb(d, from, to);
    };
    for (const int key : {29, 41, 60, 77, 89})
    {
        CAPTURE(key);
        double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0, s4 = 0.0;
        const auto without = compute(alone, key, {}, {}, s0), back = compute(core, key, {}, {}, s1);
        const auto four = compute(core, key, {"fourFoot"}, {"eightBack"}, s2);
        const auto all = compute(core, key, {"eightFront", "fourFoot"}, {}, s3);
        const auto top = compute(core, key, {"eightFront"}, {}, s4, lumi::core_models::Manual::Top);
        CHECK(without.size() == 1u);
        for (const auto* k : {&back, &four, &all})
        {
            REQUIRE(k->size() == 2u);
            CHECK((*k)[0].key == key);
            CHECK((*k)[0].bridge == 0);
            CHECK((*k)[1].key == key);
            CHECK((*k)[1].bridge == 1);
        }
        CHECK(top.size() == 1u);  // the upper manual lifts only the front 8'
        const double p8 = level(back[0].force, 0.0, 0.5), p4 = level(back[1].force, 0.0, 0.5), v8 = level(four[0].force, 0.0, 0.5),
                     v4 = level(four[1].force, 0.0, 0.5);
        CHECK(p4 < p8 - 15.0);  // the silent string resonates, far below the plucked one
        CHECK(v8 < v4 - 5.0);  // key 89 (74 mm): 5.5 dB, otherwise 15 and more
        CHECK(p4 > p8 - 120.0);
        CHECK(std::abs(level(without[0].force, 0.0, 0.5) - p8) < 2.0);  // key 89: 1.5 dB (two equal strings at one
                                                                        // point), otherwise below 1
        // after the release (1 s) the sympathetic ones are damped too
        for (const auto* k : {&back, &four, &all})
            for (const lumi::core_models::BridgeForce& f : *k) CHECK(level(f.force, 1.5, 1.9) < level((*k)[0].force, 0.0, 0.5) - 40.0);
        MESSAGE("Key ", key, ": 8' ", p8, " dB, resonating 4' ", p4, " | 4' plucked ", v4, ", resonating 8' ", v8, " | all ",
                level(all[0].force, 0.0, 0.5), " / ", level(all[1].force, 0.0, 0.5), " dB | compute time for 2 s: one string ", 50.0 * s0,
                " %, back ", 50.0 * s1, " %, all ", 50.0 * s3, " %");
    }
}

TEST_CASE("InstrumentModels S304 Stops of the harpsichord at the listening point against the test bench (RG3 a)")
{
    // The path of the program (core, force per bridge point, convolution with the soundboard) against
    // `proben/2026-12-22_S304_cembalo_register.txt`, which is computed in Python without this core: the loudness
    // against the back 8' alone. The 4' there with −4.9 dB, here likewise.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    file.close();
    const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:harpsichord"));
    REQUIRE(noiseFloor != nullptr);
    REQUIRE(noiseFloor->bridge != nullptr);
    kz::PluckPerformance performance = performanceLikeReference("harpsichord", inst);
    performance.fourForceDb = -4.9;
    kz::PluckPerformance withPerformance = performance;
    withPerformance.sympatheticResonance = kz::SympatheticResonance::Register;
    const kz::PluckCore alone(performance), with(withPerformance);
    struct Row
    {
        int key;
        double bothEight, withFour, all, resonating;  // LU against the back 8' alone
    };
    const Row rows[] = {{29, 3.8, 4.2, 6.1, -0.4}, {41, 4.9, 3.7, 6.5, -0.2}, {53, 4.3, 5.0, 6.8, -0.3},
                            {65, 4.0, 0.6, 4.4, -1.3}, {77, 3.4, 2.8, 4.5, -0.3}, {89, 3.0, 2.2, 4.1, -0.4}};
    double mean[4] = {};
    for (const Row& z : rows)
    {
        const auto loudness = [&](const kz::PluckCore& k, const std::vector<const char*>& on) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(z.key, 440.0 * std::exp2((z.key - 69) / 12.0), 0, 144000, 0, kFs);
            a.bridge = noiseFloor->bridge;
            for (const char* n : on) a.lanes.push_back({n, {{0, 1.0}}});
            const lumi::loop::BridgeTone t = lumi::loop::computeBridgeTone(k, a, *noiseFloor, 144000, true);
            std::vector<std::vector<double>> channels(2);
            for (std::size_t i = 0; i + 1 < t.stereo.size(); i += 2)
                for (std::size_t c = 0; c < 2; ++c) channels[c].push_back(static_cast<double>(t.stereo[i + c]));
            return momentaryMaxLikeReference(channels);
        };
        const double null = loudness(alone, {});
        const double actual[] = {loudness(alone, {"eightFront"}) - null, loudness(alone, {"fourFoot"}) - null,
                              loudness(alone, {"eightFront", "fourFoot"}) - null, loudness(with, {}) - null};
        const double target[] = {z.bothEight, z.withFour, z.all, z.resonating};
        MESSAGE("Key ", z.key, " (LU against 8', core / test bench): 8'+8' ", actual[0], " / ", target[0], ", 8'+4' ", actual[1], " / ", target[1],
                ", all ", actual[2], " / ", target[2], ", resonating ", actual[3], " / ", target[3]);
        for (int i = 0; i < 4; ++i) mean[i] += (actual[i] - target[i]) / std::size(rows);
    }
    for (const double m : mean)
    {
        CAPTURE(m);
        CHECK(std::abs(m) < 0.7);
    }
}

// ---------------------------------------------------------------- 34k-7d-4: pre-roll of the note (VL1 a)

TEST_CASE("InstrumentModels 34k-7d-4 pre-roll of the note (VL1 a)")
{
    // The source from the frequency response is not entirely causal; what lies before the release needs room before the
    // onset (`kPreRoll` 2 ms in the core, 20 ms in the reference). Per instrument low, middle and high, at level 0 and
    // the smallest level: (1) what the source with 20 ms of pre-roll carries earlier than 2 ms before the onset, (2)
    // the largest difference of the source with 2 ms against that with 20 ms (shifted) — both against the peak, ≤ −80
    // dB (VL1 a). Causal since S224: the tilt (VL2 a), the band limit (VL5 a) and the loss of the string (VL7 a);
    // measured S224 at most −101.7 dB before the onset (before VL7 a on lute and oud up to −68.3 dB, before VL2 a at
    // level −40 up to −8 dB).
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    // the source at the rate of the loop (SU1 a)
    const auto offset = static_cast<std::size_t>(std::llround((kPreRoll - kz::kPreRoll) * kClockRate));
    const std::size_t bars = kFrames * kz::kOversampling;
    double worstBefore = -1e300, worstDiff = -1e300;
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        kz::PluckPerformance s = v.performance;
        s.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tableOfList(), inst.value(QString::fromStdString(v.name)).toObject()).list(kz::kRoundTripTable));
        for (const int request : {s.noteMin, (s.noteMin + s.noteMax) / 2, s.noteMax})
            for (const int velocityLevel : {0, lumi::core_models::kVelocityLevelMin})
            {
                // the next playable key downwards (a string set ends at the last fret)
                kz::PluckNote note;
                int key = request;
                for (; key >= s.noteMin; --key)
                {
                    note = kz::pluckNote(s, key, -1, velocityLevel, static_cast<long long>(kFrames), kFs);
                    if (note.errorText.empty()) break;
                }
                REQUIRE(note.errorText.empty());
                if (std::getenv("LUMIVIZ_VL1_MEASUREMENT") != nullptr)
                {
                    // how far the source reaches before the release: against 0.3 s of pre-roll, per pre-roll V the peak
                    // and the energy before −V; plus a note of 6 s (longer than 2¹⁸ values): the peak in the last 50 ms
                    // before 2¹⁸
                    const kz::LoopString& sa = note.strings.front();
                    const std::size_t longLength = static_cast<std::size_t>(6.0 * kClockRate);
                    const std::vector<double> ref = kz::sourceInTick(sa.values, sa.length, note.pluck, longLength, 0.3);
                    double peak = 0.0, energy = 0.0;
                    for (double x : ref)
                    {
                        peak = std::max(peak, std::abs(x));
                        energy += x * x;
                    }
                    std::ostringstream b;
                    for (const double before : {0.002, 0.02, 0.05, 0.1, 0.2})
                    {
                        double s = 0.0, e = 0.0;
                        for (std::size_t t = 0; t < static_cast<std::size_t>((0.3 - before) * kClockRate); ++t)
                        {
                            s = std::max(s, std::abs(ref[t]));
                            e += ref[t] * ref[t];
                        }
                        b << " " << before * 1000.0 << " ms: " << 20.0 * std::log10(s / peak + 1e-300) << " / " << 10.0 * std::log10(e / energy + 1e-300);
                    }
                    const std::vector<double> g6 = kz::sourceInTick(sa.values, sa.length, note.pluck, longLength, kz::kPreRoll);
                    const std::size_t n = kz::kSourceLength / 2;
                    double end = 0.0, s6 = 0.0;
                    for (std::size_t t = 0; t < n; ++t) s6 = std::max(s6, std::abs(g6[t]));
                    for (std::size_t t = n - static_cast<std::size_t>(0.05 * kClockRate); t < n; ++t) end = std::max(end, std::abs(g6[t]));
                    MESSAGE("VL1 " << v.name << " key " << key << " velocity level " << velocityLevel << ": lost before −V (peak / energy dB)" << b.str()
                                   << " | note 6 s: last 50 ms before half the FFT " << 20.0 * std::log10(end / s6 + 1e-300) << " dB");
                    // the force at the bridge of a held note of 6.5 s: level in the band per 100 ms from 4.8 to 6.4 s
                    const lumi::core_models::Bridge bridge = lumi::body::bridgeFrom(loadBodyFile(v.body.empty() ? v.name : v.body));  // GS-4-2 a
                    const kz::PluckNote longNote = kz::pluckNote(s, key, -1, velocityLevel, static_cast<long long>(6.5 * kFs), kFs);
                    kz::LoopJob a;
                    a.strings = longNote.strings;
                    a.pluck = longNote.pluck;
                    a.bridge = &bridge;
                    a.points = {bridge.pointFor(longNote.bridgeKey)};
                    REQUIRE(a.points.front() != nullptr);
                    a.frames = static_cast<std::size_t>(6.5 * kFs);
                    a.preRoll = kz::kPreRoll;
                    const kz::LoopForce k = kz::computeLoop(a);
                    std::ostringstream z;
                    for (double t = 4.8; t < 6.35; t += 0.1) z << " " << bandDb(k.points.front().vertical, t, t + 0.1);
                    MESSAGE("    band per 100 ms from 4.8 s:" << z.str());
                }
                for (const kz::LoopString& sa : note.strings)
                {
                    const std::vector<double> g20 = kz::sourceInTick(sa.values, sa.length, note.pluck, bars, kPreRoll);
                    const std::vector<double> g2 = kz::sourceInTick(sa.values, sa.length, note.pluck, bars, kz::kPreRoll);
                    double peak = 0.0, before = 0.0, diff = 0.0;
                    for (double x : g20) peak = std::max(peak, std::abs(x));
                    REQUIRE(peak > 0.0);
                    for (std::size_t t = 0; t < offset; ++t) before = std::max(before, std::abs(g20[t]));
                    for (std::size_t t = 0; t + offset < bars; ++t) diff = std::max(diff, std::abs(g2[t] - g20[t + offset]));
                    const double previousDb = 20.0 * std::log10(before / peak + 1e-300), diffDb = 20.0 * std::log10(diff / peak + 1e-300);
                    CAPTURE(key);
                    CAPTURE(velocityLevel);
                    CHECK(previousDb <= -80.0);
                    CHECK(diffDb <= -80.0);
                    worstBefore = std::max(worstBefore, previousDb);
                    worstDiff = std::max(worstDiff, diffDb);
                    MESSAGE(v.name << " key " << key << " velocity level " << velocityLevel << ": before the onset " << previousDb << " dB, difference 2 against 20 ms " << diffDb << " dB");
                }
            }
    }
    MESSAGE("VL1 a: at most " << worstBefore << " dB before the onset, " << worstDiff << " dB difference");
}

TEST_CASE("InstrumentModels 34k-7d-4 note longer than the source (VL3 a)")
{
    // Until S224 the FFT of the source spanned the note (at most 2¹⁸ values, s₀ = 2): on a note above 5.4 s it wrapped
    // the part before the release to the end and raised it by e^(s₀ n) ≈ 95 dB — the force jumped by 20–90 dB at 5.4 s.
    // Here per instrument a middle key at level 0 and −40, held for 12 s: the level of the force in the band per 100 ms
    // (`bandDb`) rises from 1 s on nowhere by more than 3 dB against the window before it (beating in the course and at
    // the body).
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const std::size_t frames = static_cast<std::size_t>(12.0 * kFs);
    double largestRise = -1e300;
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        kz::PluckPerformance s = v.performance;
        s.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tableOfList(), inst.value(QString::fromStdString(v.name)).toObject()).list(kz::kRoundTripTable));
        const lumi::core_models::Bridge bridge = lumi::body::bridgeFrom(loadBodyFile(v.body.empty() ? v.name : v.body));  // GS-4-2 a
        for (const int velocityLevel : {0, lumi::core_models::kVelocityLevelMin})
        {
            CAPTURE(velocityLevel);
            const int key = (s.noteMin + s.noteMax) / 2;
            const kz::PluckNote note = kz::pluckNote(s, key, -1, velocityLevel, static_cast<long long>(frames), kFs);
            REQUIRE(note.errorText.empty());
            kz::LoopJob a;
            a.strings = note.strings;
            a.pluck = note.pluck;
            a.bridge = &bridge;
            a.points = {bridge.pointFor(note.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = frames;
            a.preRoll = kz::kPreRoll;
            const kz::LoopForce k = kz::computeLoop(a);
            double previous = bandDb(k.points.front().vertical, 0.9, 1.0), rise = -1e300;
            std::ostringstream z;
            for (double t = 1.0; t + 0.1 <= 12.0 + 1e-9; t += 0.1)
            {
                const double now = bandDb(k.points.front().vertical, t, t + 0.1);
                rise = std::max(rise, now - previous);
                if (std::fmod(t + 1e-9, 1.0) < 0.05) z << " " << now;
                previous = now;
            }
            CHECK(rise <= 3.0);
            largestRise = std::max(largestRise, rise);
            MESSAGE(v.name << " key " << key << " velocity level " << velocityLevel << ": largest rise per 100 ms " << rise << " dB; band per s from 1 s:" << z.str());
        }
    }
    MESSAGE("VL3 a: largest rise per 100 ms from 1 s on " << largestRise << " dB");
}

TEST_CASE("InstrumentModels 34k-7e block by block bit for bit as in one piece (NK1 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    struct F
    {
        const char* name;
        int note;
        bool withBridge;
        lumi::core_models::Frames start;
    };
    for (const F& f : {F{"concert_harp", 48, true, 0}, F{"classical_guitar", 57, true, 700}, F{"harpsichord", 60, true, 0}, F{"lute", 43, false, 0}})
    {
        CAPTURE(f.name);
        const kz::PluckCore core(performanceLikeReference(f.name, inst));
        constexpr lumi::core_models::Frames kLong = 30000;
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.note, 440.0 * std::exp2((f.note - 69) / 12.0), 0, 9600, kLong, kFs);
        a.notes.front().start = f.start;
        a.notes.front().end = f.start + 9600;
        if (f.withBridge) a.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile(f.name)));
        std::vector<lumi::core_models::BridgeForce> whole;
        core.computeAtBridge(a, whole);
        const std::unique_ptr<lumi::core_models::BridgeCalculation> run = core.beginAtBridge(a);
        REQUIRE(run != nullptr);
        std::vector<lumi::core_models::BridgeForce> horizontalSum(whole.size());
        lumi::core_models::Frames present = 0;
        for (const lumi::core_models::Frames piece : {1LL, 479LL, 0LL, 4096LL, 1000LL, 12345LL, 30000LL})
        {
            const lumi::core_models::Frames n = std::min<lumi::core_models::Frames>(piece, kLong - present);
            std::vector<lumi::core_models::BridgeForce> k;
            run->advance(n, k);
            REQUIRE(k.size() == whole.size());
            for (std::size_t p = 0; p < k.size(); ++p)
            {
                CHECK(k[p].key == whole[p].key);
                horizontalSum[p].force.insert(horizontalSum[p].force.end(), k[p].force.begin(), k[p].force.end());
            }
            present += n;
        }
        REQUIRE(present == kLong);
        double peak = 0.0;
        for (std::size_t p = 0; p < whole.size(); ++p)
        {
            CHECK(horizontalSum[p].force == whole[p].force);
            for (const float v : whole[p].force) peak = std::max(peak, std::abs(static_cast<double>(v)));
        }
        CHECK(peak > 0.01);  // two silent runs prove nothing
        CHECK(lumi::core_models::cores().type("pluckedString")->info.fixedRate == kFs);
    }
}

TEST_CASE("InstrumentModels 34k-7e linearity: clip against the sum of the notes (BZ1 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    constexpr std::size_t kLong = 96000;
    const auto f = [](double s) { return static_cast<long long>(s * 48000.0); };
    struct Case
    {
        const char* name;
        std::vector<kz::ClipNote> notes;
    };
    const std::vector<Case> cases = {
        {"concert_harp", {{48, -1, 0, 0, f(0.5)}, {55, -1, -6, f(0.2), f(0.8)}, {60, -1, 0, f(0.4), f(1.0)}, {48, -1, -9, f(0.9), f(1.4)}}},
        {"classical_guitar", {{48, 1, 0, 0, f(0.6)}, {55, 3, -6, f(0.1), f(0.7)}, {64, 5, 0, f(0.25), f(0.8)}}},
        {"lute", {{43, 1, 0, 0, f(0.5)}, {55, 4, 0, f(0.3), f(0.9)}}},
    };
    for (const Case& testCase : cases)
    {
        CAPTURE(testCase.name);
        kz::PluckPerformance performance = performanceLikeReference(testCase.name, inst);
        // S254 (LS3-2-1 a): with the limit a point couples depending on whether a string is plucked there in this job —
        // the notes individually limit other points than the clip; the linearity of the loop holds without the limit
        performance.sympatheticToHz = kz::kSympatheticAllHz;
        const lumi::core_models::Bridge bridge = lumi::body::bridgeFrom(loadBodyFile(testCase.name));
        // without dampers, same string set: the loop is linear
        const kz::PluckClip clip = kz::buildPluckClip(performance, bridge, testCase.notes, false);
        REQUIRE_MESSAGE(clip.errorText.empty(), clip.errorText);
        REQUIRE(clip.noteOfPluck.size() == clip.job.plucks.size());
        const kz::LoopForce full = kz::computePluckClip(clip, kLong);
        std::vector<std::vector<double>> sum(full.points.size(), std::vector<double>(kLong, 0.0));
        for (std::size_t n = 0; n < testCase.notes.size(); ++n)
        {
            kz::PluckClip one = clip;
            one.job.plucks.clear();
            for (std::size_t z = 0; z < clip.job.plucks.size(); ++z)
                if (clip.noteOfPluck[z] == n) one.job.plucks.push_back(clip.job.plucks[z]);
            REQUIRE_FALSE(one.job.plucks.empty());
            const kz::LoopForce k = kz::computePluckClip(one, kLong);
            for (std::size_t p = 0; p < sum.size(); ++p)
                for (std::size_t i = 0; i < kLong; ++i) sum[p][i] += k.points[p].vertical[i];
        }
        double diff = 0.0, whole = 0.0;
        for (std::size_t p = 0; p < sum.size(); ++p)
            for (std::size_t i = 0; i < kLong; ++i)
            {
                diff = std::max(diff, std::abs(full.points[p].vertical[i] - sum[p][i]));
                whole = std::max(whole, std::abs(full.points[p].vertical[i]));
            }
        REQUIRE(whole > 0.1);
        const double db = 20.0 * std::log10(diff / whole + 1e-30);
        CHECK(db <= -120.0);

        // how far the sum of the app (per note its own strings and its end of note) is from the full clip with dampers —
        // report only, the deviation is intended (GZ3 a, NF1 a)
        const kz::PluckClip with = kz::buildPluckClip(performance, bridge, testCase.notes, true);
        const kz::LoopForce clipWith = kz::computePluckClip(with, kLong);
        std::map<int, std::vector<double>> app;
        kz::PluckPerformance raw = performance;
        raw.outputReference = 1.0;
        const kz::PluckCore core(raw);
        for (const kz::ClipNote& n : testCase.notes)
        {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(n.note, 440.0 * std::exp2((n.note - 69) / 12.0), n.velocityLevel, n.end - n.start,
                                                               static_cast<lumi::core_models::Frames>(kLong), kFs);
            a.notes.front().stringIndex = n.stringIndex;
            a.bridge = std::make_shared<const lumi::core_models::Bridge>(bridge);
            std::vector<lumi::core_models::BridgeForce> k;
            core.computeAtBridge(a, k);
            for (const lumi::core_models::BridgeForce& q : k)
            {
                std::vector<double>& target = app[q.key];
                target.resize(kLong, 0.0);
                for (std::size_t i = static_cast<std::size_t>(n.start); i < kLong; ++i) target[i] += static_cast<double>(q.force[i - static_cast<std::size_t>(n.start)]);
            }
        }
        const auto level = [&](auto&& valueAtPoint, double from, double to) {
            double s = 0.0;
            for (std::size_t i = static_cast<std::size_t>(from * 48000.0); i < static_cast<std::size_t>(to * 48000.0); ++i) s += valueAtPoint(i);
            return 10.0 * std::log10(s + 1e-300);
        };
        const auto clipPower = [&](std::size_t i) {
            double s = 0.0;
            for (const auto& p : clipWith.points) s += p.vertical[i] * p.vertical[i];
            return s;
        };
        const auto appPower = [&](std::size_t i) {
            double s = 0.0;
            for (const auto& [key, x] : app) s += x[i] * x[i];
            return s;
        };
        MESSAGE(std::string(testCase.name) << ": " << clip.job.strings.size() << " strings at " << clip.keys.size() << " points, clip minus sum " << db
                          << " dB | sum of the app against the clip with dampers (power of the bridge force): 0-1 s "
                          << level(appPower, 0.0, 1.0) - level(clipPower, 0.0, 1.0) << " dB, 1-2 s "
                          << level(appPower, 1.0, 2.0) - level(clipPower, 1.0, 2.0) << " dB");
    }
}

TEST_CASE("InstrumentModels 34k-7e capo: the open strings resonate with it")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckPerformance guitar = performanceWithTable("classical_guitar", inst), harp = performanceWithTable("concert_harp", inst);
    const auto note = [](int key, int stringIndex, int fret) {
        lumi::core_models::ChainNote n;
        n.note = key;
        n.stringIndex = stringIndex;
        n.fret = fret;
        return n;
    };
    CHECK(kz::capoFrom(guitar, note(52, 2, 2)) == 0);   // D string, second fret, without a capo
    CHECK(kz::capoFrom(guitar, note(55, 2, 2)) == 3);   // the same fingering position with a capo at the third fret
    CHECK(kz::capoFrom(guitar, note(55, -1, -1)) == 0);
    CHECK(kz::capoFrom(guitar, note(55, 2, -1)) == 0);
    CHECK(kz::capoFrom(guitar, note(50, 2, 3)) == 0);   // does not fit
    CHECK(kz::capoFrom(harp, note(48, 0, 0)) == 0);
    const std::vector<kz::FreeString> without = kz::freeStrings(guitar, 55, 2), with = kz::freeStrings(guitar, 55, 2, true, 3);
    REQUIRE(without.size() == 5u);
    REQUIRE(with.size() == 5u);
    for (std::size_t i = 0; i < with.size(); ++i)
    {
        CHECK(with[i].bridgeKey == without[i].bridgeKey);
        CHECK(with[i].stringIndex.length == doctest::Approx(without[i].stringIndex.length * std::exp2(-3.0 / 12.0)).epsilon(1e-12));
    }
    // without a capo everything is as before, with a capo the force of the free strings changes
    const kz::PluckCore core(guitar);
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(55, 196.0, 0, 9600, 24000, kFs);
    a.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("classical_guitar")));
    a.notes.front().stringIndex = 2;
    std::vector<lumi::core_models::BridgeForce> withoutFret, fret5, fret2;
    core.computeAtBridge(a, withoutFret);
    a.notes.front().fret = 5;
    core.computeAtBridge(a, fret5);
    a.notes.front().fret = 2;
    core.computeAtBridge(a, fret2);
    REQUIRE(fret5.size() == withoutFret.size());
    for (std::size_t p = 0; p < fret5.size(); ++p) CHECK(fret5[p].force == withoutFret[p].force);
    REQUIRE(fret2.size() == withoutFret.size());
    CHECK(fret2[1].force != withoutFret[1].force);
}

using plucktest::pluckInstrument;

TEST_CASE("Loop 34k-7e the tone at the bridge: convolution per bridge point; end at the pressure (NK1 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    for (const auto& [name, note] : {std::pair<const char*, int>{"concert_harp", 60}, {"classical_guitar", 57}, {"harpsichord", 60}})
    {
        CAPTURE(name);
        const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:") + QString::fromLatin1(name));
        REQUIRE(noiseFloor != nullptr);
        REQUIRE(noiseFloor->bridge != nullptr);
        const kz::PluckCore core(performanceWithTable(name, inst));
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 24000, 0, kFs);
        a.bridge = noiseFloor->bridge;
        // up to the limit: like the force in one piece, per point with `convolveWithSoundboard` and summed (there from
        // the beginning, without a fade)
        constexpr std::int64_t kLimit = 60000;
        const lumi::loop::BridgeTone whole = lumi::loop::computeBridgeTone(core, a, *noiseFloor, kLimit, true);
        REQUIRE(whole.stereo.size() == static_cast<std::size_t>(2 * kLimit));
        CHECK_FALSE(whole.silent);
        a.frames = kLimit + 4800;
        std::vector<lumi::core_models::BridgeForce> forces;
        core.computeAtBridge(a, forces);
        CHECK(whole.points == static_cast<int>(forces.size()));
        std::vector<double> target(whole.stereo.size(), 0.0);
        for (const lumi::core_models::BridgeForce& k : forces)
        {
            const std::shared_ptr<const lumi::loop::Sound> response = lumi::loop::soundboardResponseFor(*noiseFloor, k.key, 48000, k.bridge);
            REQUIRE(response != nullptr);
            std::vector<float> stereo;
            lumi::loop::convolveWithSoundboard(k.force, *response, 48000, stereo);
            for (std::size_t i = 0; i < target.size() && i < stereo.size(); ++i) target[i] += static_cast<double>(stereo[i]);
        }
        double diff = 0.0, peak = 0.0;
        const std::size_t to = target.size() - static_cast<std::size_t>(2 * 2400);  // nothing fades before it
        for (std::size_t i = 0; i < to; ++i)
        {
            diff = std::max(diff, std::abs(target[i] - static_cast<double>(whole.stereo[i])));
            peak = std::max(peak, std::abs(target[i]));
        }
        REQUIRE(peak > 1e-5);
        CHECK(20.0 * std::log10(diff / peak + 1e-30) <= -110.0);

        // the end at the pressure: against the same tone up to the limit — equal up to the fade, and what is dropped is
        // soft
        constexpr std::int64_t kLong = 30 * 48000;
        const lumi::loop::BridgeTone tone = lumi::loop::computeBridgeTone(core, a, *noiseFloor, kLong);
        CHECK(tone.silent);
        const auto frames = static_cast<std::int64_t>(tone.stereo.size() / 2);
        REQUIRE(frames < kLong);
        const lumi::loop::BridgeTone full = lumi::loop::computeBridgeTone(core, a, *noiseFloor, std::min<std::int64_t>(kLong, frames + 6 * 48000), true);
        bool same = true;
        for (std::int64_t i = 0; i < 2 * (frames - 2400) - 2; ++i) same = same && tone.stereo[static_cast<std::size_t>(i)] == full.stereo[static_cast<std::size_t>(i)];
        CHECK(same);
        CHECK(tone.stereo[tone.stereo.size() - 1] == 0.0f);
        const auto window = [&](const std::vector<float>& x, std::size_t begin) {
            double s = 0.0;
            for (std::size_t i = 2 * begin; i < std::min(x.size(), 2 * (begin + 19200)); ++i) s += static_cast<double>(x[i]) * static_cast<double>(x[i]);
            return s;
        };
        double top = 0.0, after = 0.0;
        const std::size_t end = full.stereo.size() / 2 - 2400 - 19200;
        for (std::size_t i = 0; i <= end; i += 9600)
            (static_cast<std::int64_t>(i) < frames ? top : after) = std::max(static_cast<std::int64_t>(i) < frames ? top : after, window(full.stereo, i));
        const double rest = 10.0 * std::log10(after / top + 1e-30);
        CHECK(rest <= -50.0);
        MESSAGE(std::string(name) << " " << note << ": " << whole.points << " points, against convolveWithSoundboard " << 20.0 * std::log10(diff / peak + 1e-30)
                     << " dB, peak " << peak << "; end after " << static_cast<double>(frames) / 48000.0 << " s, after that at most " << rest << " dB");
    }
}

TEST_CASE("Loop 34k-7e an instrument with pluckedString sounds at every rate (RU1 a; GZ7 a; ZK2 a)")
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    using lumi::loop::Sound;
    const lumi::loop::Instrument guitar = pluckInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    const Sound a = lumi::loop::renderTone(guitar, 57, 500.0, 48000), b = lumi::loop::renderTone(guitar, 57, 500.0, 44100);
    REQUIRE(a.frames() > 24000);
    CHECK(static_cast<double>(b.frames()) == doctest::Approx(static_cast<double>(a.frames()) * 44100.0 / 48000.0).epsilon(1e-3));
    const auto peak = [](const Sound& k) {
        double s = 0.0;
        for (const float v : k.data) s = std::max(s, std::abs(static_cast<double>(v)));
        return s;
    };
    const auto power = [](const Sound& k, int rate) {
        double s = 0.0;
        for (const float v : k.data) s += static_cast<double>(v) * static_cast<double>(v);
        return 10.0 * std::log10(s / rate + 1e-300);
    };
    REQUIRE(peak(a) > 1e-4);
    CHECK(power(b, 44100) == doctest::Approx(power(a, 48000)).epsilon(0.002));
    CHECK(a.data.back() == 0.0f);
    // the same tone at 44.1 kHz is the resampled one
    const std::vector<float> resampled = lumi::core_models::resample(a.data, 2, 48000, 44100);
    double diff = 0.0;
    for (std::size_t i = 0; i < std::min(resampled.size(), b.data.size()) - 2 * 4410; ++i)
        diff = std::max(diff, std::abs(static_cast<double>(resampled[i]) - static_cast<double>(b.data[i])));
    CHECK(20.0 * std::log10(diff / peak(a) + 1e-30) <= -100.0);

    // without a body: the tone of the core, both sides equal; a body that does not exist sounds like that
    const Sound dry = lumi::loop::renderTone(pluckInstrument("classical_guitar", inst, {}), 57, 500.0, 44100);
    REQUIRE(peak(dry) > 0.05);
    bool same = true;
    for (std::size_t i = 0; i + 1 < dry.data.size(); i += 2) same = same && dry.data[i] == dry.data[i + 1];
    CHECK(same);
    CHECK(lumi::loop::renderTone(pluckInstrument("classical_guitar", inst, QStringLiteral("lib:gibt_es_nicht")), 57, 500.0, 44100).data == dry.data);

    // a note of 40 s stays within the limit of a tone
    CHECK(lumi::loop::renderTone(guitar, 57, 40000.0, 8000).frames() <= static_cast<std::int64_t>(lumi::loop::kToneMaxSeconds * 8000));

    // the fingerprint carries the content of the body: the same reference, another file, other fingerprints — here on
    // two bodies
    const QByteArray withGuitar = lumi::loop::instrumentFingerprint(guitar);
    CHECK(withGuitar == lumi::loop::instrumentFingerprint(pluckInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"))));
    CHECK(withGuitar != lumi::loop::instrumentFingerprint(pluckInstrument("classical_guitar", inst, QStringLiteral("lib:lute"))));

    MESSAGE("Guitar 57: " << static_cast<double>(a.frames()) / 48000.0 << " s, peak " << peak(a) << " with body, " << peak(dry) << " without");
    for (const auto& [name, note] : {std::pair<const char*, int>{"concert_harp", 36}, {"concert_harp", 60}, {"harpsichord", 60}, {"lute", 50}, {"oud", 45}})
    {
        const Sound k = lumi::loop::renderTone(pluckInstrument(name, inst, QStringLiteral("lib:") + QString::fromLatin1(name)), note, 500.0, 44100);
        CHECK(peak(k) > 1e-5);
        MESSAGE(std::string(name) << " " << note << ": " << static_cast<double>(k.frames()) / 44100.0 << " s, peak " << peak(k));
    }
}

TEST_CASE("InstrumentModels HM2 a measurement case harp: decay at the tone; tail; compute time (LUMIVIZ_HM2_MEASUREMENT)")
{
    // Writes per key the tone at the first listening point (held for 12 s, all bridge points through the response of
    // the soundboard) as float32 at 48 kHz to <ordner>/harfe_<taste>.f32 — read by
    // `proben/2026-12-01_S229_harfe_metallsaiten/edc.py` like the recordings — and reports per key the tail (NF1 a) and
    // the compute time per second of tone.
    const char* folder = std::getenv("LUMIVIZ_HM2_MEASUREMENT");
    if (folder == nullptr || *folder == '\0')
    {
        MESSAGE("LUMIVIZ_HM2_MEASUREMENT=<folder> writes the tones of the harp in the bass and reports tail and compute time");
        return;
    }
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const kz::PluckCore core(performanceWithTable("concert_harp", inst));
    const lumi::body::Body body = loadBodyFile("concert_harp");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    const double length = lumi::body::responseLengthS(modes);
    constexpr lumi::core_models::Frames kTones = 12 * 48000;
    for (const int key : {28, 31, 33, 35, 36, 38, 40, 41})
    {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, kTones + 48000, kTones, kFs);
        a.bridge = bridge;
        std::vector<lumi::core_models::BridgeForce> forces;
        const auto start = std::chrono::steady_clock::now();
        core.computeAtBridge(a, forces);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::vector<double> pressure(static_cast<std::size_t>(kTones), 0.0);
        for (const lumi::core_models::BridgeForce& k : forces)
        {
            const int point = lumi::loop::bridgePointOf(body, k.key);
            REQUIRE(point >= 0);
            const std::vector<double> h = lumi::loop::soundboardResponse(modes, static_cast<std::size_t>(point), 0, 48000, length);
            const std::vector<double> p = lumi::loop::soundPressure(k.force, h, 48000);
            for (std::size_t i = 0; i < pressure.size() && i < p.size(); ++i) pressure[i] += p[i];
        }
        std::ofstream o(std::filesystem::path(folder) / ("harfe_" + std::to_string(key) + ".f32"), std::ios::binary);
        for (const double v : pressure)
        {
            const auto f = static_cast<float>(v);
            o.write(reinterpret_cast<const char*>(&f), sizeof f);
        }
        CHECK(o.good());
        MESSAGE("Key " << key << ": " << forces.size() << " points, compute time " << seconds << " s for 12 s tone, tail "
                         << static_cast<double>(core.tail(a, 120 * 48000)) / kFs << " s");
    }
    // short notes (0.1 / 0.5 / 2 / 5 s): how the level at the listening point falls afterwards (dB against the loudest
    // window of 0.4 s, window 0.4 s)
    std::vector<std::pair<int, double>> shortTones;
    for (const int key : {28, 36, 41, 43, 48, 52, 55, 60, 64, 72, 84, 96})
        for (const double hold : {0.1, 0.5, 2.0, 5.0}) shortTones.emplace_back(key, hold);
    std::vector<std::string> rows(shortTones.size());
    lumi::core_models::parallelPer(shortTones.size(), [&](std::size_t testCase) {
        const int key = shortTones[testCase].first;
        const double hold = shortTones[testCase].second;
        constexpr lumi::core_models::Frames kLong = 45 * 48000;
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(hold * kFs), kLong, kFs);
        a.bridge = bridge;
        std::vector<lumi::core_models::BridgeForce> forces;
        core.computeAtBridge(a, forces);
        std::vector<double> pressure(static_cast<std::size_t>(kLong), 0.0), forcePower(static_cast<std::size_t>(kLong), 0.0);
        for (const lumi::core_models::BridgeForce& k : forces)
        {
            const std::vector<double> h = lumi::loop::soundboardResponse(modes, static_cast<std::size_t>(lumi::loop::bridgePointOf(body, k.key)), 0, 48000, length);
            const std::vector<double> p = lumi::loop::soundPressure(k.force, h, 48000);
            for (std::size_t i = 0; i < pressure.size() && i < p.size(); ++i) pressure[i] += p[i];
            for (std::size_t i = 0; i < forcePower.size(); ++i) forcePower[i] += static_cast<double>(k.force[i]) * k.force[i];
        }
        const std::size_t f = 19200;
        std::vector<double> db, dbForce;
        for (std::size_t i = 0; i + f <= pressure.size(); i += f / 2)
        {
            double s = 0.0;
            for (std::size_t j = i; j < i + f; ++j) s += pressure[j] * pressure[j];
            db.push_back(10.0 * std::log10(s / static_cast<double>(f) + 1e-300));
            double q = 0.0;  // plus the power of the bridge force over all points
            for (std::size_t j = i; j < i + f; ++j) q += forcePower[j];
            dbForce.push_back(10.0 * std::log10(q / static_cast<double>(f) + 1e-300));
        }
        const double top = *std::max_element(db.begin(), db.end());
        std::ostringstream row;
        for (const double s : {1.0, 2.0, 5.0, 10.0, 15.0, 20.0, 30.0, 40.0})
            row << "  " << s << " s: " << std::lround(db[static_cast<std::size_t>(s * kFs / (f / 2))] - top);
        const double topForce = *std::max_element(dbForce.begin(), dbForce.end());
        const auto untilForce = [&](double low) {
            std::size_t last = 0;
            for (std::size_t i = 0; i < dbForce.size(); ++i)
                if (dbForce[i] > topForce - low) last = i;
            return static_cast<double>(last) * (f / 2) / kFs;
        };
        const auto to = [&](double low) {
            std::size_t last = 0;
            for (std::size_t i = 0; i < db.size(); ++i)
                if (db[i] > top - low) last = i;
            return static_cast<double>(last) * (f / 2) / kFs;
        };
        std::ostringstream out;
        out << "kurze Note " << key << " (" << hold << " s): dB" << row.str() << " | ueber -40 dB bis " << to(40.0) << " s, -50 dB " << to(50.0)
                              << " s, -60 dB " << to(60.0) << " s | Stegkraft -50 dB " << untilForce(50.0) << " s, -60 dB " << untilForce(60.0)
                              << " s, -70 dB " << untilForce(70.0) << " s";
        rows[testCase] = out.str();
    });
    for (const std::string& z : rows) MESSAGE(z);
    std::ostringstream o;
    for (int key = 25; key <= 104; key += 4)
    {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, 24000, 24000, kFs);
        a.bridge = bridge;
        o << " " << key << ": " << static_cast<double>(core.tail(a, 120 * 48000)) / kFs;
    }
    MESSAGE("Tail per key, s (limit 120 s):" << o.str());
}

TEST_CASE("InstrumentModels 34k-7f measurement case: pitch; loudness; decay; compute time per key (LUMIVIZ_34K_MEASUREMENT)")
{
    // The target quantities of the derivation §11 on the built core, per instrument over the whole key range (string as
    // without a spec, level 0, held for 3.75 s like the test bench, with sympathetic resonance, key impulse and table —
    // the path of the program):
    // - Pitch: `fundamentalFromPartials` over 0.1–0.5 s against the equal-tempered tuning — at the rigid bridge, on the
    //   bridge force of the played point and on the pressure of the first listening point (GZ9 a: from the partials,
    //   held tone); plus the string alone (sqrt(T/m)/2L of its values, for a course the first one).
    // - Loudness (KQ34 a, KQ36 a): momentary maximum like the test bench and the TU table (`momentaryMaxLikeReference`)
    //   as a power mean over the points from the second on (test body, 16 points at 2.06 m) or the sum over all
    //   listening points of a body with at most two; `AudioCore` (sliding per value) on the same two channels as a
    //   counter-check.
    // - Decay: level 1–2 s against 0–0.4 s from the onset, over the same points.
    // - Compute time: at five keys alone on one thread: held for 3.75 s, and held for 0.5 s until −60 dB at the
    // pressure (app, NK1 a). `LUMIVIZ_34K_ONLY=<koerper,…>`, `LUMIVIZ_34K_BODY=<ordner>` (test bodies
    // `<name>.lvinstbody`; if one is missing, the bundled one), `LUMIVIZ_POOL_THREADS`. Next to `<datei.md>` per
    // instrument `<file>_<body>.tsv` (key, mean, points …) as `proben/2026-11-19_S207_tu_auswerten.py` reads it (there
    // without the third column, the first point).
    const char* target = std::getenv("LUMIVIZ_34K_MEASUREMENT");
    if (target == nullptr || *target == '\0')
    {
        MESSAGE("LUMIVIZ_34K_MEASUREMENT=<datei.md> measures pitch, loudness, decay and compute time of the five plucked instruments");
        return;
    }
    if (const char* n = std::getenv("LUMIVIZ_POOL_THREADS"); n != nullptr && *n != '\0')
        lumi::core_models::setPoolMax(static_cast<unsigned>(std::stoul(n)));
    const std::string only = std::getenv("LUMIVIZ_34K_ONLY") != nullptr ? std::getenv("LUMIVIZ_34K_ONLY") : "";
    const std::string folder = std::getenv("LUMIVIZ_34K_BODY") != nullptr ? std::getenv("LUMIVIZ_34K_BODY") : "";
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::ofstream md(target, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Zielgrößen am gebauten Kern (34k-7f)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels 34k-7f Messfall` (`LUMIVIZ_34K_MEASUREMENT`), nicht von Hand.\n\n";
    const auto cent = [](double a, double b) { return 1200.0 * std::log2(a / b); };
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        if (!only.empty() && ("," + only + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const auto t0 = std::chrono::steady_clock::now();
        lumi::body::Body body;
        bool testBody = false;
        if (const auto p = std::filesystem::path(folder) / (name + ".lvinstbody"); !folder.empty() && std::filesystem::exists(p))
            testBody = lumi::loop::loadBody(QString::fromStdString(p.string()), body);
        if (!testBody) body = loadBodyFile(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
        const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
        const double lengthS = lumi::body::responseLengthS(modes);
        const kz::PluckPerformance performance = performanceWithTable(name, inst);
        const kz::PluckCore core(performance);
        const std::size_t places = body.listeningPoints.size(), begin = places > 2 ? 1 : 0;
        struct Row
        {
            double stringIndex = 0.0, starr = 0.0, force = 0.0, pressure = 0.0, loudness = 0.0, falloff = 0.0, crossCheck = 0.0;
            double parts = 0.0, reason = 0.0;  // Bridge force: median of partials 2-4, and the fundamental against it
            std::vector<double> perPlace;
            int points = 0;
            std::string errorText;
        };
        std::vector<Row> z(static_cast<std::size_t>(performance.noteMax - performance.noteMin + 1));
        lumi::core_models::parallelPer(z.size(), [&](std::size_t i) {
            Row& y = z[i];
            const int note = performance.noteMin + static_cast<int>(i);
            const double target = 440.0 * std::exp2((note - 69) / 12.0);
            const kz::PluckNote zn = kz::pluckNote(performance, note, -1, 0, 1 << 30, kFs);
            if (!zn.errorText.empty() || zn.strings.empty())
            {
                y.errorText = "still";
                return;
            }
            const auto& s0 = zn.strings.front();
            y.stringIndex = cent(std::sqrt(s0.values.tension / s0.values.mass) / (2.0 * s0.length), target);
            const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, target, 0, static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = offset;
            a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
            const auto pitch = [&](const std::vector<double>& x) {
                const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(x, static_cast<int>(kFs), target);
                return g.found ? cent(g.hz, target) : std::nan("");
            };
            {
                lumi::core_models::ToneJob starr = a;
                starr.frames = 28800;
                std::vector<float> tone;
                core.compute(starr, tone);
                y.starr = pitch(std::vector<double>(tone.begin(), tone.end()));
            }
            a.bridge = bridge;
            std::vector<lumi::core_models::BridgeForce> forces;
            core.computeAtBridge(a, forces);
            y.points = static_cast<int>(forces.size());
            std::vector<std::vector<double>> pressure(places, std::vector<double>(kFrames, 0.0));
            for (const lumi::core_models::BridgeForce& k : forces)
            {
                std::vector<double> force(k.force.begin(), k.force.end());
                for (double& w : force) w *= performance.outputReference;
                if (k.key == zn.bridgeKey)
                {
                    y.force = pitch(force);
                    const double b = std::numbers::pi * std::numbers::pi * s0.values.bendingStiffness / (s0.values.tension * s0.length * s0.length);
                    const std::vector<std::array<double, 3>> tt = partials(force, target, 4);
                    std::vector<double> d;  // against n f (equal-tempered, the first partial of the stiff string on the
                                            // note)
                    for (std::size_t n = 0; n < tt.size(); ++n)
                    {
                        const double k2 = static_cast<double>((n + 1) * (n + 1));
                        d.push_back(cent(tt[n][0], static_cast<double>(n + 1) * target * std::sqrt((1.0 + b * k2) / (1.0 + b))));
                    }
                    std::vector<double> top(d.size() > 1 ? d.begin() + 1 : d.begin(), d.end());
                    std::sort(top.begin(), top.end());
                    y.parts = 0.5 * (top[(top.size() - 1) / 2] + top[top.size() / 2]);
                    y.reason = d.front() - y.parts;
                }
                const int point = lumi::loop::bridgePointOf(body, k.key);
                if (point < 0)
                {
                    y.errorText = "ohne Stegpunkt";
                    return;
                }
                for (std::size_t h = 0; h < places; ++h)
                {
                    const std::vector<double> response = lumi::loop::soundboardResponse(modes, static_cast<std::size_t>(point), h, static_cast<int>(kFs), lengthS);
                    const std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), force, response);
                    const std::size_t before = lumi::loop::soundboardPreRoll(static_cast<int>(kFs));
                    for (std::size_t j = 0; j < kFrames && before + j < p.size(); ++j) pressure[h][j] += p[before + j];
                }
            }
            y.pressure = pitch(pressure.front());
            std::vector<std::vector<double>> measured(pressure.begin() + static_cast<std::ptrdiff_t>(begin), pressure.end());
            for (const std::vector<double>& p : pressure) y.perPlace.push_back(momentaryMaxLikeReference({p}));
            y.loudness = momentaryMaxLikeReference(measured) - (begin > 0 ? 10.0 * std::log10(static_cast<double>(measured.size())) : 0.0);
            y.falloff = rmsDbChannels(measured, kPreRoll + 1.0, kPreRoll + 2.0) - rmsDbChannels(measured, kPreRoll, kPreRoll + 0.4);
            // Cross-check AudioCore at the first two measured points (one: on both sides)
            const std::vector<double>& l = measured.front();
            const std::vector<double>& r = measured.size() > 1 ? measured[1] : l;
            std::vector<float> stereo(2 * kFrames);
            double peak = 1e-30;
            for (std::size_t j = 0; j < kFrames; ++j) peak = std::max({peak, std::abs(l[j]), std::abs(r[j])});
            for (std::size_t j = 0; j < kFrames; ++j)
            {
                stereo[2 * j] = static_cast<float>(0.5 * l[j] / peak);
                stereo[2 * j + 1] = static_cast<float>(0.5 * r[j] / peak);
            }
            y.crossCheck = lumi::audio::measureLoudness(stereo, static_cast<int>(kFs)).momentaryMaxLufs + 20.0 * std::log10(2.0 * peak) -
                           momentaryMaxLikeReference({l, r});
        });
        // the compute time, alone on one thread
        std::ostringstream times;
        std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:") + QString::fromStdString(name));
        REQUIRE(noiseFloor != nullptr);
        for (int q = 0; q < 5; ++q)
        {
            const int note = performance.noteMin + (performance.noteMax - performance.noteMin) * q / 4;
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                             static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.bridge = noiseFloor->bridge;
            double longLength = 1e9, brief = 1e9, shortS = 0.0;
            for (int round = 0; round < 3; ++round)
            {
                std::vector<lumi::core_models::BridgeForce> forces;
                auto s = std::chrono::steady_clock::now();
                core.computeAtBridge(a, forces);
                longLength = std::min(longLength, std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count());
                lumi::core_models::ToneJob b = lumi::core_models::singleNote(note, a.notes.front().hz, 0, 24000, 0, kFs);
                b.bridge = noiseFloor->bridge;
                s = std::chrono::steady_clock::now();
                const lumi::loop::BridgeTone tone = lumi::loop::computeBridgeTone(core, b, *noiseFloor, 30 * 48000);
                brief = std::min(brief, std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count());
                shortS = static_cast<double>(tone.stereo.size() / 2) / kFs;
            }
            times << "| " << note << " | " << longLength << " | " << 100.0 * longLength / 3.75 << " | " << brief << " | " << shortS << " |\n";
        }
        // Key figures
        const int from = name == "concert_harp" ? 38 : performance.noteMin;  // KQ34 a: the harp from D2
        double high = -1e9, low = 1e9, largest = 0.0;
        int largestA = 0, largestB = 0;
        std::vector<double> jumps;
        for (std::size_t i = 0; i < z.size(); ++i)
        {
            const int a = performance.noteMin + static_cast<int>(i);
            if (a < from || !z[i].errorText.empty()) continue;
            high = std::max(high, z[i].loudness);
            low = std::min(low, z[i].loudness);
            for (std::size_t j = i + 1; j < z.size() && j <= i + 4; ++j)
            {
                if (!z[j].errorText.empty()) continue;
                const double d = std::abs(z[i].loudness - z[j].loudness);
                jumps.push_back(d);
                if (d > largest)
                {
                    largest = d;
                    largestA = a;
                    largestB = performance.noteMin + static_cast<int>(j);
                }
            }
        }
        std::sort(jumps.begin(), jumps.end());
        const double meanJump = jumps.empty() ? 0.0 : 0.5 * (jumps[(jumps.size() - 1) / 2] + jumps[jumps.size() / 2]);
        const auto worst = [&](auto&& field) {
            double w = 0.0;
            int where = 0, oversampling = 0, without = 0;
            for (std::size_t i = 0; i < z.size(); ++i)
            {
                if (!z[i].errorText.empty()) continue;
                const double c = field(z[i]);
                if (std::isnan(c))
                {
                    ++without;
                    continue;
                }
                if (std::abs(c) > 10.0) ++oversampling;
                if (std::abs(c) > std::abs(w))
                {
                    w = c;
                    where = performance.noteMin + static_cast<int>(i);
                }
            }
            std::ostringstream o;
            o << std::fixed << std::setprecision(1) << w << " an " << where << ", über 10 Cent " << oversampling << ", ohne Ergebnis " << without;
            return o.str();
        };
        double crossCheck = 0.0;
        for (const Row& y : z) crossCheck = std::max(crossCheck, std::abs(y.crossCheck));
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::ostringstream header;
        header << std::fixed << std::setprecision(1) << "## " << name << "\n\n- Körper: " << (testBody ? "Prüfkörper" : "mitgeliefert") << ", " << modes.size() << " Moden, " << places
             << " Hörorte, Lautheit ab Ort " << begin + 1 << "; " << z.size() << " Tasten, " << seconds << " s\n"
             << "- Lautheit ab Taste " << from << ": Spanne / größter / mittlerer Sprung **" << high - low << " / " << largest << " / " << meanJump << " LU** (" << largestA << " / "
             << largestB << "); gegen `AudioCore` höchstens " << std::setprecision(2) << crossCheck << " LU\n"
             << "- Tonhöhe, schlimmste Taste (Cent): Saite " << worst([](const Row& y) { return y.stringIndex; }) << "; starrer Steg "
             << worst([](const Row& y) { return y.starr; }) << "; Stegkraft " << worst([](const Row& y) { return y.force; }) << "; Druck "
             << worst([](const Row& y) { return y.pressure; }) << "\n- Teiltöne 2–4 der Stegkraft (Median, gegen die gleichstufige Lage; GZ9 a): " << worst([](const Row& y) { return y.parts; })
             << "; Grundton dagegen " << worst([](const Row& y) { return y.reason; }) << "\n";
        MESSAGE(header.str());
        md << header.str() << "\n| Taste | Rechenzeit 3,75 s gehalten (s) | % der Echtzeit | 0,5 s gehalten, bis still (s) | Länge (s) |\n|---|---|---|---|---|\n" << times.str();
        md << "\n| Taste | Saite | starr | Stegkraft | Druck (Cent) | Teiltöne 2–4 | Grundton dagegen | Lautheit | 1–2 s gegen 0–0,4 s (dB) | Punkte |\n|---|---|---|---|---|---|---|---|---|---|\n";
        std::filesystem::path tsvPath(target);
        tsvPath.replace_filename(tsvPath.stem().string() + "_" + name + ".tsv");
        std::ofstream tsv(tsvPath, std::ios::binary);
        for (std::size_t i = 0; i < z.size(); ++i)
        {
            const Row& y = z[i];
            const int note = performance.noteMin + static_cast<int>(i);
            if (!y.errorText.empty())
            {
                md << "| " << note << " | " << y.errorText << " |\n";
                continue;
            }
            md << std::fixed << std::setprecision(1) << "| " << note << " | " << y.stringIndex << " | " << y.starr << " | " << y.force << " | " << y.pressure << " | " << y.parts << " | " << y.reason << " | " << y.loudness << " | " << y.falloff << " | "
               << y.points << " |\n";
            tsv << note << "\t" << std::fixed << std::setprecision(3) << y.loudness;
            for (const double l : y.perPlace) tsv << "\t" << l;
            tsv << "\n";
        }
        md << "\n" << std::flush;
        for (const Row& y : z) CHECK(y.errorText.empty());
    }
}

TEST_CASE("InstrumentModels RK2 a: the modes scalar and with AVX the same bit for bit")
{
    // RK2 a (S232): `ModenSchritt` computes the modes of the loop in scalar code or with AVX. Both paths must compute
    // bit for bit the same, otherwise the sound would depend on the processor. Per instrument the loop of one note with
    // the body (one point, D = 2; the number of modes is a multiple of 4 on no body — the remainder runs along) and the
    // note as in the program (sympathetic resonance: several points), each time the force as double or as the output of
    // the core.
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    if (!kz::modesAvxPossible())
    {
        MESSAGE("this computer has no AVX - only the scalar path is computed");
        CHECK(std::string(kz::modePath().name) == "scalar");
        return;
    }
    struct Restore
    {
        ~Restore() { kz::setModePath(kz::ModeSelection::Automatic); }
    } again;
    CHECK(std::string(kz::modePath().name) == "avx");
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        CAPTURE(name);
        const kz::PluckPerformance performance = performanceWithTable(name, inst);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(
            lumi::body::bridgeFrom(loadBodyFile(v.body.empty() ? v.name : v.body)));  // GS-4-2 a
        CAPTURE(bridge->modes.size());
        const kz::PluckCore core(performance);
        for (const int note : {performance.noteMin, (performance.noteMin + performance.noteMax) / 2})
        {
            CAPTURE(note);
            const kz::PluckNote zn = kz::pluckNote(performance, note, -1, 0, 24000, kFs);
            REQUIRE_MESSAGE(zn.errorText.empty(), zn.errorText);
            kz::LoopJob a;
            a.strings = zn.strings;
            a.pluck = zn.pluck;
            a.bridge = bridge.get();
            a.points = {bridge->pointFor(zn.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = 24000;
            a.preRoll = kz::kPreRoll;
            lumi::core_models::ToneJob b = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 24000, 24000, kFs);
            b.bridge = bridge;
            std::array<kz::LoopForce, 2> loop;
            std::array<std::vector<lumi::core_models::BridgeForce>, 2> program;
            for (int w = 0; w < 2; ++w)
            {
                kz::setModePath(w == 0 ? kz::ModeSelection::Scalar : kz::ModeSelection::Avx);
                CHECK(std::string(kz::modePath().name) == (w == 0 ? "scalar" : "avx"));
                loop[w] = kz::computeLoop(a);
                core.computeAtBridge(b, program[w]);
            }
            REQUIRE(loop[0].points.size() == loop[1].points.size());
            for (std::size_t p = 0; p < loop[0].points.size(); ++p)
            {
                CHECK(loop[0].points[p].vertical == loop[1].points[p].vertical);
                CHECK(loop[0].points[p].parallel == loop[1].points[p].parallel);
            }
            REQUIRE(program[0].size() == program[1].size());
            for (std::size_t p = 0; p < program[0].size(); ++p) CHECK(program[0][p].force == program[1][p].force);
            double peak = 0.0;
            for (const double x : loop[0].points.front().vertical) peak = std::max(peak, std::abs(x));
            CHECK(peak > 0.0);
        }
    }
}

TEST_CASE("InstrumentModels RK1 measurement case: compute time per part — setup; loop; body; sympathetic resonance (LUMIVIZ_RK1_MEASUREMENT)")
{
    // RK1 (S232): where the compute time of a note lies. Per instrument at three keys (lowest, middle, highest), held
    // 3.75 s like the measurement case 34k-7f, one thread, per part the smallest of `LUMIVIZ_RK1_TIMES` runs (default 3):
    // - setup: `beginAtBridge` (note, sources by FFT, pass-through), loop: `advance` over the whole note;
    // - three versions: as in the program (body, sympathetic resonance), body without sympathetic resonance ("one
    //   string", GZ8 a), rigid bridge;
    // - one source alone (`sourceInTick` of the first plucked string);
    // - counters: plucked and sympathetic strings, bridge points, modes of the file in the bridge.
    // Result as a table to `<datei.md>`; `LUMIVIZ_34K_ONLY` selects instruments as in the measurement case 34k-7f.
    const char* target = std::getenv("LUMIVIZ_RK1_MEASUREMENT");
    if (target == nullptr || *target == '\0')
    {
        MESSAGE("LUMIVIZ_RK1_MEASUREMENT=<datei.md> measures the compute time of the plucked string per part");
        return;
    }
    const int round = std::getenv("LUMIVIZ_RK1_TIMES") != nullptr ? std::max(1, std::atoi(std::getenv("LUMIVIZ_RK1_TIMES"))) : 3;
    const std::string only = std::getenv("LUMIVIZ_34K_ONLY") != nullptr ? std::getenv("LUMIVIZ_34K_ONLY") : "";
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    std::ofstream md(target, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Rechenzeit je Teil (RK1)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels RK1 Messfall` (`LUMIVIZ_RK1_MEASUREMENT`), nicht von Hand. 3,75 s gehalten, ein Thread, "
       << "das Kleinste aus " << round << " Läufen; Sekunden, in Klammern % der Echtzeit.\n\n";
    const auto seconds = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    {
        // RK2: one FFT of the length of the source alone (the source computes one forward for the filter and one backward)
        std::vector<double> x(kz::kSourceLength, 0.0);
        x[1] = 1.0;
        std::vector<std::complex<double>> X(kz::kSourceLength / 2 + 1);
        double fv = 1e9, fr = 1e9;
        for (int m = 0; m < round; ++m)
        {
            fv = std::min(fv, seconds([&] { lumi::core_models::fft().forward(x, X); }));
            fr = std::min(fr, seconds([&] { lumi::core_models::fft().backward(X, x); }));
        }
        md << "Eine FFT mit " << kz::kSourceLength << " Werten: vorwärts " << fv << " s, rückwärts " << fr << " s.\n\n";
    }
    md << "| Instrument | Taste | gezupft / mitschwingend / Punkte / Moden / Glieder des Filters | Quelle allein | Merkwerte der Quelle | "
          "Programm: Aufbau | Schleife | ohne Mitschwingen: Aufbau | Schleife | starr: Aufbau | Schleife | halbe Moden: Schleife | "
          "ohne Dämpfer: Schleife |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto cell = [](double s) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(3) << s << " (" << std::setprecision(1) << 100.0 * s / 3.75 << ")";
        return o.str();
    };
    for (const kz::Preset& v : kz::templates())
    {
        const std::string name = v.name;
        if (!only.empty() && ("," + only + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile(name)));
        const kz::PluckPerformance performance = performanceWithTable(name, inst);
        kz::PluckPerformance alone = performance;
        alone.sympatheticResonance = kz::SympatheticResonance::None;
        const kz::PluckCore core(performance), coreAlone(alone);
        for (const int note : {performance.noteMin, (performance.noteMin + performance.noteMax) / 2, performance.noteMax})
        {
            const kz::PluckNote zn = kz::pluckNote(performance, note, -1, 0, 1 << 30, kFs);
            if (!zn.errorText.empty() || zn.strings.empty()) continue;
            const std::size_t free = performance.sympatheticResonance == kz::SympatheticResonance::None ? 0 : kz::freeStrings(performance, note, -1).size();
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                             static_cast<lumi::core_models::Frames>(kFrames), kFs);
            double source = 1e9;
            for (int m = 0; m < round; ++m)
                source = std::min(source, seconds([&] {
                    const auto& s0 = zn.strings.front();
                    (void)kz::sourceInTick(s0.values, s0.length, zn.pluck, kz::kSourceLength / 2, kz::kPreRoll);
                }));
            // RK2: the cached values that `waveAt` fetches per frequency of the source (kSourceLength / 2 + 1 times per
            // string)
            double featureValues = 1e9;
            for (int m = 0; m < round; ++m)
                featureValues = std::min(featureValues, seconds([&] {
                    const auto& s0 = zn.strings.front();
                    double sum = 0.0;
                    for (std::size_t i = 0; i <= kz::kSourceLength / 2; ++i)
                    {
                        sum += lumi::core_models::roundtrip::causallyFitted(s0.values, s0.length).tensionFactor;
                        sum += lumi::core_models::roundtrip::causalLossOn(s0.values, kz::kSourceS0)->step;
                    }
                    CHECK(sum > 0.0);
                }));
            std::size_t points = 0;
            const auto measure = [&](const kz::PluckCore& k, std::shared_ptr<const lumi::core_models::Bridge> s) {
                lumi::core_models::ToneJob b = a;
                b.bridge = std::move(s);
                double construction = 1e9, loop = 1e9;
                for (int m = 0; m < round; ++m)
                {
                    std::unique_ptr<lumi::core_models::BridgeCalculation> r;
                    construction = std::min(construction, seconds([&] { r = k.beginAtBridge(b); }));
                    std::vector<lumi::core_models::BridgeForce> forces;
                    loop = std::min(loop, seconds([&] { r->advance(static_cast<lumi::core_models::Frames>(kFrames), forces); }));
                    if (b.bridge) points = std::max(points, forces.size());
                }
                return std::pair{construction, loop};
            };
            const auto [pa, ps] = measure(core, bridge);
            const auto [aa, as] = measure(coreAlone, bridge);
            const auto [sa, ss] = measure(coreAlone, nullptr);
            // RK2 (S232): the body with the first half of its modes and without the dampers of the statistical part
            auto half = std::make_shared<lumi::core_models::Bridge>(*bridge);
            half->modes.resize(bridge->modes.size() / 2);
            for (lumi::core_models::Bridge::Point& p : half->points) p.shape.resize(half->modes.size());
            auto withoutDamper = std::make_shared<lumi::core_models::Bridge>(*bridge);
            withoutDamper->density = {};
            for (lumi::core_models::Bridge::Point& p : withoutDamper->points) p.spread = 0.0;
            const double hs = measure(coreAlone, half).second, ds = measure(coreAlone, withoutDamper).second;
            md << "| " << name << " | " << note << " | " << zn.strings.size() << " / " << free << " / " << points << " / " << bridge->modes.size() << " / "
               << zn.strings.front().filter.chain.size() << " | " << cell(source) << " | " << cell(featureValues) << " | " << cell(pa) << " | " << cell(ps) << " | " << cell(aa) << " | " << cell(as) << " | " << cell(sa) << " | "
               << cell(ss) << " | " << cell(hs) << " | " << cell(ds) << " |\n"
               << std::flush;
            MESSAGE(name << " " << note << ": program " << pa + ps << " s, without sympathetic resonance " << aa + as << " s, starr " << sa + ss << " s");
        }
    }
}

TEST_CASE("InstrumentModels VL7 a wavenumber causal against the reference")
{
    // Tension and bending stiffness per string and length (`roundTrip::causallyFitted`) against `kausal_angepasst` of
    // the reference (`proben/2026-11-26_S222_bezug_zupf.py`, computed in S224 with Python 3.12, S231 anew after EK1 a):
    // harpsichord T29 (wire, monofilament), harp T46 (gut).
    // VK1 a (S231): what is checked is the effect, not the factors — at harpsichord T29 the fit has a flat valley (at
    // tension ·(1 ± 10⁻¹⁵) the reference jumps by 10⁻⁹ / 10⁻⁷ in the factors, the remainder by 10⁻⁶ cents). The
    // position of partials 1–30 of the stiff string with T′ and EI′ of the core against that with the factors of the
    // reference, and the remainder against that of the reference, each ≤ 10⁻³ cents; the factors are only reported
    auto checkEffect = [](const kz::StringValues& w, double L, const lumi::core_models::roundtrip::CausallyFitted& a, double tension, double stiffness, double rest) {
        auto placement = [&](double zf, double sf, int n) {
            const double T = w.tension * zf, EI = w.bendingStiffness * sf;
            return n * std::sqrt(T / w.mass) / (2.0 * L) * std::sqrt(1.0 + std::numbers::pi * std::numbers::pi * EI / (T * L * L) * n * n);
        };
        double largest = 0.0;
        for (int n = 1; n <= 30; ++n) largest = std::max(largest, std::abs(1200.0 * std::log2(placement(a.tensionFactor, a.stiffnessFactor, n) / placement(tension, stiffness, n))));
        MESSAGE("  Placement of the partials 1-30 against the reference " << largest << " Cent, residual " << a.restCent - rest << " cents; factors against the reference "
                                                              << a.tensionFactor / tension - 1.0 << " / " << a.stiffnessFactor / stiffness - 1.0);
        CHECK(largest <= 1e-3);
        CHECK(std::abs(a.restCent - rest) <= 1e-3);
    };
    struct Sample
    {
        const char* templateValue;
        int key;
        double tension, stiffness, rest;
    };
    for (const Sample& st : {Sample{"harpsichord", 29, 1.0007807199138525, 0.9972206881802084, 0.26822303178496276},
                            Sample{"concert_harp", 46, 1.0252016250026506, 1.068424222291864, 0.5005072822824226}})
    {
        CAPTURE(st.templateValue);
        const kz::Preset* v = nullptr;
        for (const kz::Preset& x : kz::templates())
            if (x.name == st.templateValue) v = &x;
        REQUIRE(v != nullptr);
        const std::optional<kz::KeyString> s = kz::keyStringFrom(v->performance, st.key);
        REQUIRE(s);
        const auto t0 = std::chrono::steady_clock::now();
        const lumi::core_models::roundtrip::CausallyFitted a = lumi::core_models::roundtrip::causallyFitted(s->values, s->length);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE(std::string(st.templateValue) << " T" << st.key << ": T'/T " << std::setprecision(17) << a.tensionFactor << ", EI'/EI " << a.stiffnessFactor << ", residual " << a.restCent << " Cent, " << seconds << " s");
        checkEffect(s->values, s->length, a, st.tension, st.stiffness, st.rest);
        CHECK(std::isfinite(lumi::core_models::roundtrip::wavenumber(s->values, s->length, 2.0 * std::numbers::pi * 1000.0).real()));
    }
    // Lute 38 (course 1, octave string and fundamental string): the strings from the note as in the core
    const std::array<std::array<double, 3>, 2> lute = {std::array{1.0413077123818064, 1.0939958477835081, 2.29005858611776},
                                                        std::array{1.022193464471286, 1.06266389396794, 0.5017354587070623}};
    const kz::Preset* v = nullptr;
    for (const kz::Preset& x : kz::templates())
        if (x.name == "lute") v = &x;
    REQUIRE(v != nullptr);
    kz::PluckPerformance performance = v->performance;
    {
        QFile file(QString::fromStdString(roundTripFile().string()));
        REQUIRE(file.open(QIODevice::ReadOnly));
        const QJsonObject inst = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
        performance.roundTrip = kz::roundTripTableEntries(lumi::loop::valuesFromJson(tableOfList(), inst.value(QStringLiteral("lute")).toObject()).list(kz::kRoundTripTable));
    }
    const kz::PluckNote note = kz::pluckNote(performance, 38, -1, 0, 48000, 48000.0);
    REQUIRE_MESSAGE(note.errorText.empty(), note.errorText);
    REQUIRE(note.strings.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        CAPTURE(i);
        const lumi::core_models::roundtrip::CausallyFitted a = lumi::core_models::roundtrip::causallyFitted(note.strings[i].values, note.strings[i].length);
        const std::complex<double> k = lumi::core_models::roundtrip::wavenumber(note.strings[i].values, note.strings[i].length, 2.0 * std::numbers::pi * 73.3915);
        MESSAGE("lute T38 string " << i << ": L " << note.strings[i].length << ", T'/T " << a.tensionFactor << ", EI'/EI " << a.stiffnessFactor << ", residual "
                                  << a.restCent << " Cent, k(73.39 Hz) " << std::setprecision(17) << k.real() << " " << k.imag());
        checkEffect(note.strings[i].values, note.strings[i].length, a, lute[i][0], lute[i][1], lute[i][2]);
    }
}

// ---------------------------------------------------------------- 34k-8d: articulations

namespace
{
/// One case from `werte/zupf_artikulationen.txt` (`proben/2026-12-03_S235_bezug_artikulationen.py`).
struct ArticulationCase
{
    std::string name;
    int key = 0;
    std::map<std::string, double> specs;               ///< from the line `fall`: name, value
    std::vector<std::pair<std::size_t, double>> points;  ///< Palm mute: ticks, rho
    std::array<double, 3> force{}, top{}, counterpart{};
    std::array<double, 2> smooth{}, area{}, empty{};
    std::array<double, 4> precision{};
    std::vector<std::array<double, 3>> partials;
};

std::vector<ArticulationCase> readArticulations(const std::string& prefix)
{
    std::vector<ArticulationCase> cases;
    std::ifstream f(testpaths::folder() / "werte" / "zupf_artikulationen.txt");
    REQUIRE(f.good());
    std::string row;
    bool included = false;
    while (std::getline(f, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream z(row);
        std::string kind;
        z >> kind;
        if (kind == "fall")
        {
            ArticulationCase x;
            z >> x.name;
            included = x.name.rfind(prefix, 0) == 0;
            if (!included) continue;
            std::string key;
            double value = 0.0;
            while (z >> key >> value) x.specs[key] = value;
            x.key = static_cast<int>(x.specs.at("taste"));
            cases.push_back(x);
            continue;
        }
        if (!included) continue;
        ArticulationCase& s = cases.back();
        if (kind == "kraft") z >> s.force[0] >> s.force[1] >> s.force[2];
        else if (kind == "oben") z >> s.top[0] >> s.top[1] >> s.top[2];
        else if (kind == "gegen") z >> s.counterpart[0] >> s.counterpart[1] >> s.counterpart[2];
        else if (kind == "hoerortglatt") z >> s.smooth[0] >> s.smooth[1];
        else if (kind == "flaeche") z >> s.area[0] >> s.area[1];
        else if (kind == "genau") z >> s.precision[0] >> s.precision[1] >> s.precision[2] >> s.precision[3];
        else if (kind == "leer") z >> s.empty[0] >> s.empty[1];
        else if (kind == "punkte")
        {
            std::size_t t = 0;
            double r = 0.0;
            while (z >> t >> r) s.points.emplace_back(t, r);
            z.clear();
        }
        else if (kind == "teilton")
        {
            int n = 0;
            std::array<double, 3> x{};
            z >> n >> x[0] >> x[1] >> x[2];
            s.partials.push_back(x);
        }
        REQUIRE_FALSE(z.fail());
    }
    return cases;
}

/// How far below the early band (0-0.1 s) the late one (1-3 s) is still checked. Below that lies the floor of the band
/// measurement: the bridge force of the guitar carries a slowly decaying DC component (measured in S235: mean 1.4 in
/// 0-0.1 s, 0.28 in 1-3 s, the same with and without the hand, with body and at the rigid bridge — since 34k-7d,
/// without effect at the listening point, the pressure follows the acceleration), which in the band from 20 Hz leaks as
/// a floor about 97 dB below the beginning. At 80 dB it lies 17 dB below.
constexpr double kLateDistanceDb = 80.0;
/// Partials down to this far below the strongest with at most 1 cent, below that down to 60 dB with at most 3 cents:
/// under palm mute they decay within a few hundred ms, their peak is then several cents wide (S235, key 69 partial 2:
/// −51 dB, 95 dB falloff early → late, 2.1 cents). Set after the first measurement.
constexpr double kCentDistanceDb = 40.0;

/// The force of the core at the bridge point of the note against one case of the reference: bands, above 4 kHz,
/// partials, smoothed listening point — the thresholds as for the buff stop (34k-7d-6), plus `kLateDistanceDb` and
/// `kCentDistanceDb`. `f0`: the fundamental at which the reference measures the partials.
void checkAgainstReference(const ArticulationCase& f, const std::vector<lumi::core_models::BridgeForce>& k, double reference, const lumi::body::Body& body,
                      const std::vector<lumi::body::ModeInBody>& modes, double f0)
{
    REQUIRE_FALSE(k.empty());
    std::vector<double> force(kFrames);
    for (std::size_t i = 0; i < kFrames; ++i) force[i] = static_cast<double>(k.front().force[i]) * reference;
    const double v = kPreRoll;
    const std::array<double, 3> dK = {bandDb(force, v, v + 0.1) - f.force[0], bandDb(force, v, v + 1.0) - f.force[1], bandDb(force, 1.0, 3.0) - f.force[2]};
    for (std::size_t j = 0; j < 3; ++j)
        if (j < 2 || f.force[2] >= f.force[0] - kLateDistanceDb) CHECK(std::abs(dK[j]) <= kBandLimitDb[j]);
    std::array<double, 3> dO{};
    for (std::size_t j = 0; j < 3; ++j)
    {
        dO[j] = bandDb(force, v, v + 0.4, kTopBands[j][0], kTopBands[j][1]) - f.top[j];
        if (f.top[j] >= f.force[1] - kTopDistanceDb) CHECK(std::abs(dO[j]) <= kTopLimitDb);
    }
    const std::vector<std::array<double, 3>> tt = partials(force, f0);
    REQUIRE(tt.size() == f.partials.size());
    double strongest = -1e300, cent = 0.0, early = 0.0;
    for (const auto& t : f.partials) strongest = std::max(strongest, t[1]);
    for (std::size_t n = 0; n < tt.size(); ++n)
    {
        if (f.partials[n][1] < strongest - 60.0) continue;
        CAPTURE(n + 1);
        const double dc = std::abs(1200.0 * std::log2(tt[n][0] / f.partials[n][0])), df = std::abs(tt[n][1] - f.partials[n][1]);
        const bool strong = f.partials[n][1] >= strongest - kCentDistanceDb;
        CHECK(dc <= (strong ? 1.0 : 3.0));
        CHECK(df <= (strong ? 1.0 : 2.0));
        if (strong) cent = std::max(cent, dc);
        early = std::max(early, df);
    }
    const int point = lumi::loop::bridgePointOf(body, k.front().key);
    REQUIRE(point >= 0);
    const std::vector<std::vector<double>> smooth = smoothListeningPoint(force, modes, point, body.listeningPoints.size());
    const double dLufs = momentaryMaxLikeReference(smooth) - f.smooth[0];
    const double dFalloff = rmsDbChannels(smooth, 1.0, 2.0) - rmsDbChannels(smooth, kPreRoll, kPreRoll + 0.4) - f.smooth[1];
    CHECK(std::abs(dLufs) <= 0.05);
    CHECK(std::abs(dFalloff) <= 0.3);
    MESSAGE(f.name << ": force " << dK[0] << " / " << dK[1] << " / " << dK[2] << " dB, above 4 kHz " << dO[0] << " " << dO[1] << " " << dO[2] << " dB | partials " << cent
                   << " cents, early " << early << " dB | smoothed " << dLufs << " LU, falloff " << dFalloff << " dB");
}

QJsonObject roundTripInstruments()
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-1 Palm mute against the reference (ZG7 a)")
{
    // The guitar with body, the hand 20-60 mm from the bridge, Mute 0.6, against `werte/zupf_artikulationen.txt` —
    // there exactly the model of the core (three points on whole ticks, scattering), in closed form per frequency
    const std::vector<ArticulationCase> cases = readArticulations("palmmute_");
    REQUIRE(cases.size() == 5u);
    const QJsonObject inst = roundTripInstruments();
    const lumi::body::Body body = loadBodyFile("classical_guitar");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    const kz::PluckPerformance performance = performanceWithTable("classical_guitar", inst);
    const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    for (const ArticulationCase& f : cases)
    {
        CAPTURE(f.name);
        same(performance.palmMute, f.specs.at("mute"), "mute");
        same(performance.palmMuteFrom, f.specs.at("von"), "von");
        same(performance.palmMuteTo, f.specs.at("bis"), "bis");
        // the points of the core on the string of the note like the reference
        const kz::PluckNote note = kz::pluckNote(performance, f.key, -1, 0, static_cast<long long>(kFrames), kFs);
        REQUIRE(note.errorText.empty());
        REQUIRE(note.strings.size() == 1u);
        const std::vector<kz::RingPoint> points = kz::palmMutePoints(performance, note.strings.front().values);
        REQUIRE(points.size() == f.points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            CHECK(points[i].ticks == f.points[i].first);
            CHECK(points[i].rho == doctest::Approx(f.points[i].second).epsilon(1e-12));
        }
        lumi::core_models::ToneJob job = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), 0,
                                                                static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
        job.notes.front().start = offset;
        job.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
        job.notes.front().damped = true;
        job.bridge = bridge;
        // without the sympathetic strings: the reference computes the played one alone
        kz::PluckPerformance alone = performance;
        alone.sympatheticResonance = kz::SympatheticResonance::None;
        std::vector<lumi::core_models::BridgeForce> k;
        kz::PluckCore(alone).computeAtBridge(job, k);
        REQUIRE(k.size() == 1u);
        checkAgainstReference(f, k, reference, body, modes, 440.0 * std::exp2((f.key - 69) / 12.0));
        MESSAGE(f.name << " (reference): against without the hand " << f.counterpart[0] << " LU, falloff times " << f.counterpart[1] << ", " << f.counterpart[2]
                       << " cents | three points against the area " << f.area[0] << " LU, " << f.area[1] << " Cent");
        CHECK(std::abs(f.area[0]) <= 0.06);  // ZG7 a: three points against the exact area (reference)
        CHECK(std::abs(f.area[1]) <= 0.12);
    }
}

TEST_CASE("InstrumentModels 34k-8d-1 Palm mute: passive with pass-through; points; harp and harpsichord without (ZG7 a)")
{
    const QJsonObject inst = roundTripInstruments();
    SUBCASE("passive: guitar; lute; oud with body; every course open and at the 7th and 12th fret; Mute 0.6 / 1 / 2")
    {
        // the tipping point of ZG7 a: the points in the ring with the pass-through at the bridge over all bridge points
        // (DSP1 a). Per note held 4 s: without sympathetic strings finite and at the end at least 10 dB below 0.25-0.5
        // s; with them in sum not above the tone without the hand, and after 2 s at least 30 dB below — the hand also
        // damps the sympathetic strings (ZG10 a; measured in S235 with all strings −52 … −89 dB, with only the note
        // −0.4 … −42 dB). Measured in the band 20 Hz - 20 kHz (the DC component of the bridge force decays slowly and
        // does not depend on the hand, `kLateDistanceDb`)
        for (const auto& [name, bodyName] : {std::pair<const char*, const char*>{"classical_guitar", "classical_guitar"}, {"lute", "lute"}, {"oud", "oud"}})
        {
            CAPTURE(name);
            const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile(bodyName)));
            const kz::PluckPerformance performance = performanceWithTable(name, inst);
            struct Case
            {
                int note = 0, stringIndex = 0;
                double mute = 0.0;
            };
            std::vector<Case> cases;
            for (std::size_t c = 0; c < performance.stringSet.courses.size(); ++c)
                for (const int fret : {0, 7, 12})
                    for (const double mute : {0.6, 1.0, 2.0}) cases.push_back({performance.stringSet.courses[c].openNote + fret, static_cast<int>(c), mute});
            constexpr lumi::core_models::Frames kLong = 4 * 48000;
            std::vector<std::array<double, 5>> result(cases.size());  // finite, early dB, late dB, sum against without
                                                                      // dB, 2-3.5 s against without dB
            lumi::core_models::parallelPer(cases.size(), [&](std::size_t i) {
                const Case& f = cases[i];
                kz::PluckPerformance s = performance;
                s.palmMute = f.mute;
                kz::PluckPerformance alone = s;
                alone.sympatheticResonance = kz::SympatheticResonance::None;
                lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.note, 440.0 * std::exp2((f.note - 69) / 12.0), 0, kLong, kLong, kFs);
                a.notes.front().stringIndex = f.stringIndex;
                a.bridge = bridge;
                const auto sum = [&](const kz::PluckPerformance& performanceHere, bool damped) {
                    a.notes.front().damped = damped;
                    std::vector<lumi::core_models::BridgeForce> k;
                    kz::PluckCore(performanceHere).computeAtBridge(a, k);
                    std::vector<double> x(static_cast<std::size_t>(kLong), 0.0);
                    for (const lumi::core_models::BridgeForce& p : k)
                        for (std::size_t j = 0; j < x.size(); ++j) x[j] += p.force[j];
                    return x;
                };
                const std::vector<double> with = sum(s, true), without = sum(s, false), single = sum(alone, true);
                const auto isFinite = [](const std::vector<double>& x) { return std::all_of(x.begin(), x.end(), [](double y) { return std::isfinite(y); }); };
                result[i] = {isFinite(with) && isFinite(single) ? 1.0 : 0.0, bandDb(single, 0.25, 0.5), bandDb(single, 3.5, 4.0),
                          bandDb(with, 0.0, 4.0) - bandDb(without, 0.0, 4.0), bandDb(with, 2.0, 3.5) - bandDb(without, 2.0, 3.5)};
            });
            double tightest = -1e9, sum = -1e9, reverbTail = -1e9;
            for (std::size_t i = 0; i < cases.size(); ++i)
            {
                CAPTURE(cases[i].note);
                CAPTURE(cases[i].mute);
                CHECK(result[i][0] == 1.0);
                CHECK(result[i][2] <= result[i][1] - 10.0);
                CHECK(result[i][3] <= 0.1);
                CHECK(result[i][4] <= -30.0);
                tightest = std::max(tightest, result[i][2] - result[i][1]);
                sum = std::max(sum, result[i][3]);
                reverbTail = std::max(reverbTail, result[i][4]);
            }
            MESSAGE(std::string(name) << ": " << cases.size() << " notes, at the end at most " << tightest << " dB against 0.25-0.5 s, energy against without the hand at most " << sum
                                      << " dB, after 2 s at most " << reverbTail << " dB");
        }
    }
    SUBCASE("the points: three centers on whole samples; same samples together; rho as a whole Mute²")
    {
        kz::PluckPerformance s = performanceWithTable("classical_guitar", inst);
        const lumi::core_models::roundtrip::StringValues e4 = s.stringSet.courses[5].strings[0].values;
        const double c0 = std::sqrt(e4.tension / e4.mass);
        const std::vector<kz::RingPoint> p = kz::palmMutePoints(s, e4);
        REQUIRE(p.size() == 3u);
        double rho = 0.0;
        for (std::size_t i = 0; i < 3; ++i)
        {
            const double x = 0.020 + (static_cast<double>(i) + 0.5) * 0.040 / 3.0;
            CHECK(p[i].ticks == static_cast<std::size_t>(std::llround(x * kz::kLoopRate / c0)));
            rho += p[i].rho;
        }
        CHECK(rho == doctest::Approx(0.36).epsilon(1e-12));
        s.palmMuteFrom = 0.0;
        s.palmMuteTo = 1e-5;  // all three on one tick (at least 1)
        const std::vector<kz::RingPoint> q = kz::palmMutePoints(s, e4);
        REQUIRE(q.size() == 1u);
        CHECK(q.front().ticks == 1u);
        CHECK(q.front().rho == doctest::Approx(0.36).epsilon(1e-12));
        s.palmMuteTo = 0.0;
        CHECK(kz::palmMutePoints(s, e4).empty());
    }
    SUBCASE("Harp and harpsichord do not read Palm mute (no string set)")
    {
        for (const char* name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const kz::PluckCore core(performanceWithTable(name, inst));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
            std::vector<lumi::core_models::BridgeForce> without, with;
            core.computeAtBridge(a, without);
            a.notes.front().damped = true;
            core.computeAtBridge(a, with);
            REQUIRE(with.size() == without.size());
            for (std::size_t p = 0; p < with.size(); ++p) CHECK(with[p].force == without[p].force);
        }
    }
    SUBCASE("the loop rejects points that do not fit")
    {
        const kz::PluckPerformance s = performanceWithTable("classical_guitar", inst);
        kz::PluckNote note = kz::pluckNote(s, 64, 5, 0, 4800, kFs);
        REQUIRE(note.errorText.empty());
        lumi::core_models::Bridge starr;
        starr.points.push_back({note.bridgeKey, {}, 0.0});
        kz::LoopJob a;
        a.strings = note.strings;
        a.pluck = note.pluck;
        a.bridge = &starr;
        a.points = {&starr.points.front()};
        a.frames = 480;
        a.preRoll = kz::kPreRoll;
        a.strings.front().points = {{5, 0.1}, {5, 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{0, 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{3, -0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{static_cast<std::size_t>(a.strings.front().filter.delayWhole), 0.1}};
        CHECK_THROWS_AS(kz::Loop{a}, std::invalid_argument);
        a.strings.front().points = {{3, 0.1}, {7, 0.1}};
        CHECK_NOTHROW(kz::Loop{a});
    }
}

namespace
{
/// A flageolet on the guitar: the sounding note, partial `n`, without a string (the core frets like the reference).
lumi::core_models::ToneJob flageoletJob(int sounding, int n, lumi::core_models::Frames offset, std::shared_ptr<const lumi::core_models::Bridge> bridge)
{
    lumi::core_models::ToneJob a = lumi::core_models::singleNote(sounding, 440.0 * std::exp2((sounding - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                      static_cast<lumi::core_models::Frames>(kFrames), kFs);
    a.notes.front().start = offset;
    a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
    a.notes.front().partial = n;
    a.bridge = std::move(bridge);
    return a;
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-2 flageolet against the reference (ZG5 a)")
{
    // The guitar with body, strings 6 / 3 / 1 open, partial 2 / 3 / 5, against `werte/zupf_artikulationen.txt` — there
    // the model of the core in closed form: the images of the plucking force on the string without the finger, the rest
    // on the string with the finger
    const std::vector<ArticulationCase> cases = readArticulations("flageolett_");
    REQUIRE(cases.size() == 9u);
    const QJsonObject inst = roundTripInstruments();
    const lumi::body::Body body = loadBodyFile("classical_guitar");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    kz::PluckPerformance performance = performanceWithTable("classical_guitar", inst);
    performance.sympatheticResonance = kz::SympatheticResonance::None;  // the reference computes the played string alone
    const kz::PluckCore core(performance);
    const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    for (const ArticulationCase& f : cases)
    {
        CAPTURE(f.name);
        same(performance.flageoletPressure, f.specs.at("touch"), "touch");
        same(performance.flageoletFingertipWidth, f.specs.at("kuppe"), "kuppe");
        const int n = static_cast<int>(f.specs.at("teilton"));
        const int fretted = static_cast<int>(f.specs.at("gegriffen"));
        std::vector<lumi::core_models::BridgeForce> k;
        core.computeAtBridge(flageoletJob(f.key, n, offset, bridge), k);
        REQUIRE(k.size() == 1u);
        checkAgainstReference(f, k, reference, body, modes, n * 440.0 * std::exp2((fretted - 69) / 12.0));
        MESSAGE(f.name << " (reference): against the string with a finger without a fingertip " << f.precision[0] << " LU, " << f.precision[1] << " / " << f.precision[2] << " / " << f.precision[3]
                       << " dB | against the open string energy 0.5 s " << f.empty[0] << " dB, " << f.empty[1] << " LU");
        // ZG5 a: the model hits the string with the finger on the held tone; the difference is the fingertip
        // (assumption 10 mm)
        CHECK(std::abs(f.precision[0]) <= 0.5);
    }
}

TEST_CASE("InstrumentModels 34k-8d-2 flageolet: in pieces; partial 1 as so far; harpsichord without (ZG5 a)")
{
    const QJsonObject inst = roundTripInstruments();
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("classical_guitar")));
    const kz::PluckCore guitar(performanceWithTable("classical_guitar", inst));
    SUBCASE("in pieces bit for bit as in one piece (NK1 a): the rest runs across the limits")
    {
        lumi::core_models::ToneJob a = flageoletJob(52, 2, 0, bridge);
        a.frames = 24000;
        std::vector<lumi::core_models::BridgeForce> whole;
        guitar.computeAtBridge(a, whole);
        const std::unique_ptr<lumi::core_models::BridgeCalculation> r = guitar.beginAtBridge(a);
        REQUIRE(r);
        std::vector<std::vector<float>> pieces(whole.size());
        for (lumi::core_models::Frames s = 0; s < a.frames; s += 1777)
        {
            std::vector<lumi::core_models::BridgeForce> part;
            r->advance(std::min<lumi::core_models::Frames>(1777, a.frames - s), part);
            for (std::size_t p = 0; p < part.size(); ++p) pieces[p].insert(pieces[p].end(), part[p].force.begin(), part[p].force.end());
        }
        for (std::size_t p = 0; p < whole.size(); ++p) CHECK(pieces[p] == whole[p].force);
    }
    SUBCASE("Partial 1 is the note without a flageolet — bit for bit")
    {
        lumi::core_models::ToneJob a = flageoletJob(52, 1, 0, bridge);
        a.frames = 9600;
        std::vector<lumi::core_models::BridgeForce> one, without;
        guitar.computeAtBridge(a, one);
        lumi::core_models::ToneJob b = lumi::core_models::singleNote(52, 440.0 * std::exp2((52 - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames), 9600, kFs);
        b.bridge = bridge;
        guitar.computeAtBridge(b, without);
        REQUIRE(one.size() == without.size());
        for (std::size_t p = 0; p < one.size(); ++p) CHECK(one[p].force == without[p].force);
    }
    SUBCASE("The harpsichord does not read the flageolet (no string set and no pedals; the harp since GS-5-4)")
    {
        const kz::PluckCore core(performanceWithTable("harpsichord", inst));
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
        std::vector<lumi::core_models::BridgeForce> without, with;
        core.computeAtBridge(a, without);
        a.notes.front().partial = 2;
        core.computeAtBridge(a, with);
        REQUIRE(with.size() == without.size());
        for (std::size_t p = 0; p < with.size(); ++p) CHECK(with[p].force == without[p].force);
        CHECK(core.tail(a, 1'000'000'000) == core.tail(lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs), 1'000'000'000));
    }
}

namespace
{
/// The magnitude of the bridge force at `hz` in the window `from` … `to` (s), with a Hann window (one bin of the DFT).
double magnitudeAt(const std::vector<float>& x, double hz, double from, double to)
{
    const auto a = static_cast<std::size_t>(from * kFs), b = std::min(x.size(), static_cast<std::size_t>(to * kFs));
    double re = 0.0, im = 0.0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i - a) / static_cast<double>(b - a));
        const double phi = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / kFs;
        re += w * x[i] * std::cos(phi);
        im -= w * x[i] * std::sin(phi);
    }
    return std::hypot(re, im);
}
}  // namespace

TEST_CASE("InstrumentModels GS-5-4 flageolet on the harp (GS13 a)")
{
    // The harp plays the flageolet like guitar and lute (ZG5 a): the note is the sounding pitch, the plucked string is
    // the one an octave lower below the diagram, the ball of the hand lies at its middle. Checked against the outside:
    // the same string (bridge point) as the normal pluck an octave lower, and on it the fundamental against the second
    // partial at least 20 dB lower than in the normal pluck (the node of the second partial lies under the hand, the
    // fundamental has an antinode there).
    const QJsonObject inst = roundTripInstruments();
    const kz::PluckPerformance harp = performanceWithTable("concert_harp", inst);
    REQUIRE(harp.hasPedals);
    const kz::PluckCore core(harp);
    const auto frames = static_cast<lumi::core_models::Frames>(kFs / 2);
    for (const int stringIndex : {48, 60, 67})  // C3, C4, G4: the plucked strings
    {
        CAPTURE(stringIndex);
        const double f1 = 440.0 * std::exp2((stringIndex - 69) / 12.0);
        lumi::core_models::ToneJob normal = lumi::core_models::singleNote(stringIndex, f1, 0, frames, frames, kFs);
        lumi::core_models::ToneJob flag = lumi::core_models::singleNote(stringIndex + 12, 2.0 * f1, 0, frames, frames, kFs);
        flag.notes.front().partial = 2;
        std::vector<lumi::core_models::BridgeForce> n, f;
        core.computeAtBridge(normal, n);
        core.computeAtBridge(flag, f);
        REQUIRE_FALSE(n.empty());
        REQUIRE_FALSE(f.empty());
        CHECK(f.front().key == n.front().key);  // the same string
        const auto distanceDb = [&](const std::vector<float>& x) {
            return 20.0 * std::log10(magnitudeAt(x, f1, 0.1, 0.5) / magnitudeAt(x, 2.0 * f1, 0.1, 0.5));
        };
        const double normalDb = distanceDb(n.front().force), flagDb = distanceDb(f.front().force);
        MESSAGE("Harp string " << stringIndex << ": fundamental against partial 2, normal " << normalDb << " dB, flageolet " << flagDb << " dB");
        CHECK(flagDb <= normalDb - 20.0);
    }
    // On the harp partial 1 computes bit for bit like the note without a partial
    lumi::core_models::ToneJob one = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs), without = one;
    one.notes.front().partial = 1;
    std::vector<lumi::core_models::BridgeForce> a, b;
    core.computeAtBridge(one, a);
    core.computeAtBridge(without, b);
    REQUIRE(a.size() == b.size());
    for (std::size_t p = 0; p < a.size(); ++p) CHECK(a[p].force == b[p].force);
}

TEST_CASE("InstrumentModels 34k-8d-2 setup of the flageolet (numbers only; tipping point ZG5 a)")
{
    // ZG5 a tips to b if the setup of a note with flageolet takes more than about 30 ms longer than without. Each time
    // the smallest of three runs; compare seconds only within the same run
    const QJsonObject inst = roundTripInstruments();
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("classical_guitar")));
    const kz::PluckCore guitar(performanceWithTable("classical_guitar", inst));
    const auto construction = [&](const lumi::core_models::ToneJob& a) {
        double best = 1e9;
        for (int r = 0; r < 3; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<lumi::core_models::BridgeCalculation> s = guitar.beginAtBridge(a);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best;
    };
    double worst = 0.0;
    for (const auto& [fretted, n] : {std::pair{40, 2}, std::pair{40, 5}, std::pair{55, 3}, std::pair{64, 2}, std::pair{64, 5}})
    {
        const int sounding = fretted + static_cast<int>(std::lround(12.0 * std::log2(static_cast<double>(n))));
        const double with = construction(flageoletJob(sounding, n, 0, bridge)), without = construction(flageoletJob(fretted, 1, 0, bridge));
        worst = std::max(worst, with - without);
        MESSAGE("Guitar " << fretted << " partial " << n << ": setup without " << 1000.0 * without << " ms, with flageolet " << 1000.0 * with << " ms, more "
                           << 1000.0 * (with - without) << " ms");
    }
    MESSAGE("at most " << 1000.0 * worst << " ms more (tipping point ZG5 a: about 30 ms)");
    CHECK(worst > 0.0);
}

TEST_CASE("InstrumentModels 34k-8d-3 Tapping and Pull-off against the reference (ZG8 a; ZG9 a)")
{
    // The guitar with body without sympathetic strings, against `werte/zupf_artikulationen.txt`: tapping on the open
    // string (the end of the string by the height above the fret), the source of the pull-off alone (a pluck at the old
    // fret on the new length)
    const QJsonObject inst = roundTripInstruments();
    const lumi::body::Body body = loadBodyFile("classical_guitar");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    kz::PluckPerformance performance = performanceWithTable("classical_guitar", inst);
    performance.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore core(performance);
    const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    SUBCASE("Tapping")
    {
        const std::vector<ArticulationCase> cases = readArticulations("tapping_");
        REQUIRE(cases.size() == 6u);
        for (const ArticulationCase& f : cases)
        {
            CAPTURE(f.name);
            const int course = static_cast<int>(f.specs.at("saite"));
            const int empty = performance.stringSet.courses[static_cast<std::size_t>(course)].openNote;
            same(kz::heightAboveFret(performance, empty, f.key - empty, 0.0), f.specs.at("hoehe"), "hoehe");
            same(performance.tappingTempo, f.specs.at("tempo"), "tempo");
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.key, 440.0 * std::exp2((f.key - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                              static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = offset;
            a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
            a.notes.front().stringIndex = course;
            a.notes.front().tapped = true;
            a.bridge = bridge;
            std::vector<lumi::core_models::BridgeForce> k;
            core.computeAtBridge(a, k);
            REQUIRE(k.size() == 1u);
            checkAgainstReference(f, k, reference, body, modes, 440.0 * std::exp2((f.key - 69) / 12.0));
        }
    }
    SUBCASE("the source of the Pull-off")
    {
        const std::vector<ArticulationCase> cases = readArticulations("pulloff_");
        REQUIRE(cases.size() == 3u);
        for (const ArticulationCase& f : cases)
        {
            CAPTURE(f.name);
            same(performance.pullOffDepth, f.specs.at("tiefe"), "tiefe");
            same(performance.pullOffAngle, f.specs.at("winkel"), "winkel");
            const int course = static_cast<int>(f.specs.at("saite"));
            const int empty = performance.stringSet.courses[static_cast<std::size_t>(course)].openNote;
            const kz::PluckNote note = kz::pluckNote(performance, f.key, course, 0, static_cast<long long>(kFrames), kFs);
            REQUIRE(note.errorText.empty());
            kz::LoopJob a;
            a.strings = note.strings;
            a.pluck = kz::PluckSpec{};
            a.pluck.place = note.strings.front().length * std::exp2(-(f.specs.at("von") - (f.key - empty)) / 12.0);
            a.pluck.displacement = performance.pullOffDepth;
            a.pluck.angleDegrees = performance.pullOffAngle;
            a.pluck.width = performance.width;
            a.bridge = bridge.get();
            a.points = {bridge->pointFor(note.bridgeKey)};
            REQUIRE(a.points.front() != nullptr);
            a.frames = kFrames;
            a.preRoll = kPreRoll;
            const kz::LoopForce s = kz::computeLoop(a);
            lumi::core_models::BridgeForce k;
            k.key = note.bridgeKey;
            k.force.assign(s.points.front().vertical.begin(), s.points.front().vertical.end());
            checkAgainstReference(f, {k}, 1.0, body, modes, 440.0 * std::exp2((f.key - 69) / 12.0));
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-3 jump after Hammer-on and Pull-off against the measurement S136 (ZG8 a)")
{
    // As S136 did on the recordings (Mitsou 2023, distorted, lower bound): the level 0-40 ms after the change against
    // 10 ms before it, the chain on the core with body, plucked at velocity level 0 and −9, the change after 250 ms.
    // Measured hammer-on median +3.3 dB (P10 +0.6, P90 +7.2), pull-off +2.7 dB (+0.9 … +6.9); the test bench S234
    // estimated +3.6 / +2.7 dB using powers. LI2 a (S239): measured at the bridge force in the band from 20 Hz — S136
    // measured electric guitars, that is, at the string. The smoothed listening point (until S238) carries no phase and
    // puts energy of the new source before the change; without any source the jump there scattered on the lute by −14.6
    // … +10.4 dB (`proben/2026-12-04_S239_linke_hand_stegkraft.md`)
    const QJsonObject inst = roundTripInstruments();
    const lumi::body::Body body = loadBodyFile("classical_guitar");
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    kz::PluckPerformance performance = performanceWithTable("classical_guitar", inst);
    performance.sympatheticResonance = kz::SympatheticResonance::None;
    const std::map<int, int> course = {{40, 0}, {45, 1}, {50, 2}, {55, 3}, {59, 4}, {64, 5}};
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kChange = 12000;  // 250 ms
    const auto jumpWith = [&](const kz::PluckCore& core, int empty, int from, int fret, int velocityLevel) {
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = static_cast<lumi::core_models::Frames>(kFrames);
        a.velocityLevel = velocityLevel;
        a.bridge = bridge;
        lumi::core_models::ChainNote n1, n2;
        n1.start = offset, n1.end = offset + kChange, n1.note = empty + from, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0);
        n1.stringIndex = course.at(empty), n1.fret = from;
        n2 = n1;
        n2.start = offset + kChange, n2.end = offset + 3 * kChange, n2.note = empty + fret, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0);
        n2.fret = fret, n2.slur = lumi::core_models::Slur::Legato;
        a.notes = {n1, n2};
        std::vector<lumi::core_models::BridgeForce> k;
        core.computeAtBridge(a, k);
        std::vector<double> force(k.front().force.begin(), k.front().force.end());
        const double t = kPreRoll + static_cast<double>(kChange) / kFs;
        return bandDb(force, t, t + 0.04) - bandDb(force, t - 0.01, t);
    };
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    const std::vector<std::array<int, 3>> hammerCases = {{55, 5, 6}, {55, 5, 7}, {55, 5, 8}, {64, 5, 7}, {40, 5, 7}, {59, 1, 3}, {50, 7, 9}, {55, 0, 2}};
    const std::vector<std::array<int, 3>> pullCases = {{55, 7, 5}, {55, 6, 5}, {55, 8, 5}, {64, 7, 5}, {40, 7, 5}, {55, 2, 0}};
    const auto jumpsOf = [&](const kz::PluckPerformance& s, const std::vector<std::array<int, 3>>& cases) {
        const kz::PluckCore core(s);
        std::vector<double> out;
        for (const auto& [empty, from, fret] : cases)
            for (const int velocityLevel : {0, -9}) out.push_back(jumpWith(core, empty, from, fret, velocityLevel));
        return out;
    };
    // Measurement case (S235): `LUMIVIZ_8D3_FIT=1` — the median at the core over the speed of the hammer-on and
    // the depth of the pull-off
    if (std::getenv("LUMIVIZ_8D3_FIT") != nullptr)
    {
        for (const double v : {2.0, 2.4, 2.5, 2.6, 2.7, 2.8, 3.0, 4.0, 5.0, 6.0, 8.0})
        {
            kz::PluckPerformance s = performance;
            s.legatoTempo = v;
            const std::vector<double> x = jumpsOf(s, hammerCases);
            MESSAGE("Hammer-on " << v << " m/s: Median " << median(x) << " dB (" << *std::min_element(x.begin(), x.end()) << " … "
                                 << *std::max_element(x.begin(), x.end()) << ")");
        }
        for (const double mm : {0.0, 0.5, 1.0, 1.7, 2.5})
        {
            kz::PluckPerformance s = performance;
            s.pullOffDepth = mm / 1000.0;
            const std::vector<double> x = jumpsOf(s, pullCases);
            MESSAGE("Pull-off " << mm << " mm: Median " << median(x) << " dB (" << *std::min_element(x.begin(), x.end()) << " … "
                                << *std::max_element(x.begin(), x.end()) << ")");
        }
    }
    const std::vector<double> hammer = jumpsOf(performance, hammerCases), pull = jumpsOf(performance, pullCases);
    const double mh = median(hammer), mp = median(pull);
    MESSAGE("Hammer-on: Median " << mh << " dB (" << *std::min_element(hammer.begin(), hammer.end()) << " … " << *std::max_element(hammer.begin(), hammer.end())
                                 << "), measured +3.3 (P10 +0.6, P90 +7.2) | Pull-off: median " << mp << " dB (" << *std::min_element(pull.begin(), pull.end())
                                 << " … " << *std::max_element(pull.begin(), pull.end()) << "), measured +2.7 (+0.9 … +6.9)");
    CHECK(mh >= 0.6);
    CHECK(mh <= 7.2);
    CHECK(mp >= 0.9);
    CHECK(mp <= 6.9);
}

TEST_CASE("InstrumentModels 34k-8d-3 rest in the middle of the ring; string action; harp without (ZG8 a; ZG9 a)")
{
    SUBCASE("restIntoCenter: the older samples to the back and zero in between")
    {
        // the ring with 12 slots, written at 10, read 6 behind (at 4): under way are 4 5 6 7 8 9 (oldest first)
        std::vector<double> ring(12);
        for (std::size_t i = 0; i < ring.size(); ++i) ring[i] = static_cast<double>(i);
        kz::restIntoCenter(ring, 10, 6, 9);
        // now read 9 behind (at 1): the three oldest, three zeros, the three newest
        const std::vector<double> target = {4, 5, 6, 0, 0, 0, 7, 8, 9};
        for (std::size_t i = 0; i < target.size(); ++i) CHECK(ring[(1 + i) % 12] == target[i]);
        CHECK_THROWS_AS(kz::restIntoCenter(ring, 10, 9, 9), std::invalid_argument);
        CHECK_THROWS_AS(kz::restIntoCenter(ring, 10, 6, 12), std::invalid_argument);
    }
    const QJsonObject inst = roundTripInstruments();
    SUBCASE("the string action: guitar like the test bench S234; lute at the 9th fret; oud at the nut")
    {
        const kz::PluckPerformance g = performanceWithTable("classical_guitar", inst);
        CHECK(kz::heightAboveFret(g, 55, 12, 0) == doctest::Approx(0.0033).epsilon(1e-12));
        CHECK(kz::heightAboveFret(g, 55, 0, 0) == doctest::Approx(0.00041).epsilon(1e-12));
        // fretted at 5, above fret 7: the straight line from the fret plane at the 5th fret to the height at the bridge
        // (2 · 3.3 − 0.41 mm)
        const double bridge = 2.0 * 0.0033 - 0.00041;
        CHECK(kz::heightAboveFret(g, 55, 7, 5) == doctest::Approx(bridge * (1.0 - std::exp2(-7.0 / 12.0) / std::exp2(-5.0 / 12.0))).epsilon(1e-12));
        const kz::PluckPerformance l = performanceWithTable("lute", inst);
        CHECK(kz::heightAboveFret(l, l.stringSet.courses.front().openNote, 9, 0) == doctest::Approx(0.0045).epsilon(1e-12));
        CHECK(kz::heightAboveFret(l, l.stringSet.courses.back().openNote, 9, 0) == doctest::Approx(0.0028).epsilon(1e-12));
        const kz::PluckPerformance o = performanceWithTable("oud", inst);
        CHECK(kz::heightAboveFret(o, o.stringSet.courses.back().openNote, 0, 0) == doctest::Approx(0.0010).epsilon(1e-12));
        CHECK(kz::heightAboveFret(o, o.stringSet.courses.back().openNote, 7, 0) == doctest::Approx(0.0035).epsilon(1e-12));
        const kz::PluckPerformance h = performanceWithTable("concert_harp", inst);
        CHECK(kz::heightAboveFret(h, 60, 5, 0) == 0.0);
    }
    SUBCASE("Pull-off without a pluck: when lengthening the new piece is at rest (the energy does not jump as in the ring from 34k-8c)")
    {
        // rigid bridge, G string 7 → 5; the test bench S234 (`legato_sprung`): the string against before the jump +0.13
        // … +0.15 dB, the ring from 34k-8c on average 0.2 … 0.3 dB below that
        kz::PluckPerformance s = performanceWithTable("classical_guitar", inst);
        s.sympatheticResonance = kz::SympatheticResonance::None;
        s.pullOffDepth = 0.0;
        const kz::PluckCore core(s);
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = 48000;
        lumi::core_models::ChainNote n1;
        n1.start = 0, n1.end = 12000, n1.note = 62, n1.hz = 440.0 * std::exp2((62 - 69) / 12.0), n1.stringIndex = 3, n1.fret = 7;
        lumi::core_models::ChainNote n2 = n1;
        n2.start = 12000, n2.end = 48000, n2.note = 60, n2.hz = 440.0 * std::exp2((60 - 69) / 12.0), n2.fret = 5;
        n2.slur = lumi::core_models::Slur::Legato;
        a.notes = {n1, n2};
        std::vector<lumi::core_models::BridgeForce> k;
        core.computeAtBridge(a, k);
        std::vector<double> x(k.front().force.begin(), k.front().force.end());
        const double t = kz::kPreRoll + 0.25;
        const double before = bandDb(x, t - 0.05, t), to = bandDb(x, t + 0.01, t + 0.06);
        // S235: with the rest +0.93 dB, without it +0.26 dB — the resting piece gives the wave an edge that carries in
        // the wide band (the probe S234 counts only partials 1-12); the mechanics are checked by `restIntoCenter`
        // above, here only that nothing grows
        MESSAGE("Pull-off without a pluck, G 7 → 5: 50 ms after against 50 ms before the change " << to - before << " dB");
        CHECK(std::isfinite(to - before));
        CHECK(to - before <= 3.0);
    }
    SUBCASE("Harp and harpsichord do not read tapped")
    {
        for (const char* name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const kz::PluckCore core(performanceWithTable(name, inst));
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 261.63, 0, 24000, 24000, kFs);
            std::vector<lumi::core_models::BridgeForce> without, with;
            core.computeAtBridge(a, without);
            a.notes.front().tapped = true;
            core.computeAtBridge(a, with);
            REQUIRE(with.size() == without.size());
            for (std::size_t p = 0; p < with.size(); ++p) CHECK(with[p].force == without[p].force);
        }
    }
}

namespace
{
/// 34k-8d-4 (GW3 a): the level of partial n (fundamental about `f0`) in the window from … to (s), extrapolated to the time
/// `isOpen` — the frequency at the peak of the Hann spectrum over the whole window (2¹⁸ values, parabolic in the
/// logarithm), the level at it in four equal pieces (Hann), a straight line through the four (the decay), evaluated at
/// `isOpen`.
double partialOn(const std::vector<double>& x, double f0, int n, double from, double to, double isOpen)
{
    const auto a = static_cast<std::size_t>(from * kFs), e = static_cast<std::size_t>(to * kFs);
    constexpr std::size_t N = std::size_t{1} << 18;
    const std::vector<double> w = hann(e - a);
    std::vector<double> buf(N, 0.0);
    for (std::size_t i = 0; i < e - a; ++i) buf[i] = x[a + i] * w[i];
    std::vector<std::complex<double>> X(N / 2 + 1);
    lumi::core_models::fft().forward(buf, X);
    const double df = kFs / static_cast<double>(N);
    std::size_t best = 1;
    double sb = -1.0;
    for (std::size_t i = 1; i + 1 < X.size(); ++i)
    {
        const double hz = static_cast<double>(i) * df;
        if (hz > f0 * (n - 0.3) && hz < f0 * (n + 0.3) && std::abs(X[i]) > sb)
        {
            sb = std::abs(X[i]);
            best = i;
        }
    }
    const double y0 = std::log(std::abs(X[best - 1]) + 1e-300), y1 = std::log(std::abs(X[best]) + 1e-300), y2 = std::log(std::abs(X[best + 1]) + 1e-300);
    const double fn = (static_cast<double>(best) + 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2)) * df;
    constexpr int kPieces = 4;
    double st = 0.0, sy = 0.0, stt = 0.0, sty = 0.0;
    const std::size_t length = (e - a) / kPieces;
    const std::vector<double> hw = hann(length);
    for (int k = 0; k < kPieces; ++k)
    {
        const std::size_t s0 = a + static_cast<std::size_t>(k) * length;
        std::complex<double> sum = 0.0;
        for (std::size_t i = 0; i < length; ++i)
            sum += x[s0 + i] * std::polar(1.0, -2.0 * std::numbers::pi * fn * static_cast<double>(s0 + i) / kFs) * hw[i];
        const double t = (static_cast<double>(s0) + 0.5 * static_cast<double>(length)) / kFs;
        const double y = 20.0 * std::log10(std::abs(sum) + 1e-300);
        st += t, sy += y, stt += t * t, sty += t * y;
    }
    const double slope = (kPieces * sty - st * sy) / (kPieces * stt - st * st);
    return (sy - slope * st) / kPieces + slope * isOpen;
}

/// 34k-8d-4: two notes on the same string, the second with `slur` from `changes` frames on; bridge force at the first
/// point.
std::vector<double> chainAtBridge(const kz::PluckCore& core, int course, int empty, int from, int to, lumi::core_models::Slur slur, lumi::core_models::Frames changes,
                                lumi::core_models::Frames frames, std::shared_ptr<const lumi::core_models::Bridge> bridge = nullptr)
{
    lumi::core_models::ToneJob a;
    a.rate = kFs;
    a.frames = frames;
    a.bridge = std::move(bridge);
    lumi::core_models::ChainNote n1;
    n1.start = 0, n1.end = changes, n1.note = empty + from, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = course, n1.fret = from;
    lumi::core_models::ChainNote n2 = n1;
    n2.start = changes, n2.end = frames, n2.note = empty + to, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = to;
    n2.slur = slur;
    a.notes = {n1, n2};
    std::vector<lumi::core_models::BridgeForce> k;
    core.computeAtBridge(a, k);
    REQUIRE(!k.empty());
    return {k.front().force.begin(), k.front().force.end()};
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8d-4 Slide: loss per slide; smooth gliding (ZG8 a; GW1 a)")
{
    // Rigid bridge. The level in the band from 20 Hz (`bandDb`, the bridge force carries a DC component) 20–120 ms
    // after the arrival of the slide against the same path with another value — everything else is the same, the
    // difference is only what 8d-4 adds
    const QJsonObject inst = roundTripInstruments();
    constexpr lumi::core_models::Frames kChange = 12000, kFramesChain = 36000;
    const double arrival = kz::kPreRoll + static_cast<double>(kChange) / kFs;
    const auto after = [&](const std::vector<double>& x) { return bandDb(x, arrival + 0.02, arrival + 0.12); };
    SUBCASE("Guitar: −2 dB per slide against without a loss; over string; extent and glide duration")
    {
        kz::PluckPerformance with = performanceWithTable("classical_guitar", inst);
        with.sympatheticResonance = kz::SympatheticResonance::None;
        REQUIRE(with.slideLossDb == 2.0);
        double largest = 0.0;
        for (const double ms : {5.0, 20.0, 60.0})
        {
            with.glideMsPerSemitone = ms;
            kz::PluckPerformance without = with;
            without.slideLossDb = 0.0;
            const kz::PluckCore km(with), ko(without);
            for (const auto& [course, empty] : {std::pair{5, 64}, std::pair{2, 50}, std::pair{0, 40}})
                for (const int extent : {1, 3, 7})
                {
                    CAPTURE(ms);
                    CAPTURE(empty);
                    CAPTURE(extent);
                    // If the window is shorter than about one round trip, the resistance hits only the part of the wave
                    // that is just passing the end — the loss then depends on the phase of the beginning (S136 scatters
                    // at 5–10 ms by −1.7 … −2.6 dB); what is wanted is the peak at the mean over the phase. Hence the
                    // mean there over eight positions of the beginning within one period
                    const double period = kFs / (440.0 * std::exp2((empty + 2 - 69) / 12.0));
                    const bool brief = ms * extent / 1000.0 < 1.5 * period / kFs;
                    const int placements = brief ? 8 : 1;
                    double sum = 0.0, lo = 1e9, hi = -1e9;
                    for (int j = 0; j < placements; ++j)
                    {
                        const auto w = kChange + static_cast<lumi::core_models::Frames>(std::llround(period * j / placements));
                        const double begin = kz::kPreRoll + static_cast<double>(w) / kFs;
                        const double dj = bandDb(chainAtBridge(km, course, empty, 2, 2 + extent, lumi::core_models::Slur::Slide, w, kFramesChain), begin + 0.02, begin + 0.12) -
                                          bandDb(chainAtBridge(ko, course, empty, 2, 2 + extent, lumi::core_models::Slur::Slide, w, kFramesChain), begin + 0.02, begin + 0.12);
                        sum += dj;
                        lo = std::min(lo, dj);
                        hi = std::max(hi, dj);
                    }
                    const double d = sum / placements;
                    largest = std::max(largest, std::abs(d + 2.0));
                    if (brief) MESSAGE("Guitar " << empty << ", " << extent << " frets, " << ms << " ms: mean over the phase " << d << " dB (" << lo << " … " << hi << ")");
                    else MESSAGE("Guitar " << empty << ", " << extent << " frets, " << ms << " ms: " << d << " dB");
                    // S237 measured after GW5 a (GW6 a): from 20 ms per semitone −2.00 … −2.04 dB, at 5 ms −1.70 …
                    // −2.20 dB (S136 scatters there by −1.7 … −2.6 dB; per phase −1.0 … −3.0 dB, with 32 instead of 8
                    // phases the same mean to 0.003 dB). Until S236 this said 0.2 dB at −1.84 … −2.17 dB — the value
                    // carried the pumping of the round-trip filter (GW4 a)
                    CHECK(std::abs(d + 2.0) <= (ms < 10.0 ? 0.35 : 0.05));
                }
        }
        MESSAGE("Guitar, 27 slides: largest deviation from −2 dB " << largest << " dB");
    }
    SUBCASE("smooth: per partial against L0 / L1 (GW3 a; GW7 a); on the oud −2 dB per slide")
    {
        // GW3 a: per partial on the same tone — the decay 0.24 s before the beginning and 0.24 s after the arrival,
        // each fitted on its own and both extrapolated to the middle of the slide; their distance is what the gliding
        // does, the loss of the string does not occur in it. Slow against the round trip, E / ω stays per partial
        // (Pakarinen et al. 2005), the velocity grows like 1 / L: 20 lg(L0 / L1). The string with a moving end after
        // d'Alembert hits this without loss to 0.015 dB (`proben/2026-12-04_S236_slide_glatt.txt`), a replica of the
        // ring with the factor and without the rest to 0.11 dB. The rest when lengthening together with the factor
        // would count double downward, the factor with the delay of the ring instead of the round trip would act at 70
        // %; a comparison with a held note is off by the different decay of the positions (S236: up to 3.4 dB) Measured
        // on a single string: on the oud the two strings of a course beat, the partials fluctuate within 0.24 s by up
        // to 10 dB and do not carry a straight line (S236). The G string of the guitar, here set without frets —
        // `fretless`, `PlacementRun`
        // and the factor are the same for every string set; the loss per slide in addition on the oud itself
        kz::PluckPerformance smooth = performanceWithTable("classical_guitar", inst);
        smooth.sympatheticResonance = kz::SympatheticResonance::None;
        smooth.stringSet.fretless = true;
        smooth.glideMsPerSemitone = 40.0;
        smooth.slideLossDb = 0.0;
        kz::PluckPerformance loss = performanceWithTable("oud", inst);
        loss.sympatheticResonance = kz::SympatheticResonance::None;
        REQUIRE(loss.stringSet.fretless);
        loss.glideMsPerSemitone = 40.0;
        kz::PluckPerformance lossWithout = loss;
        lossWithout.slideLossDb = 0.0;
        const kz::PluckCore kg(smooth), kv(loss), kvo(lossWithout);
        const std::size_t c = 3;  // G
        const int empty = smooth.stringSet.courses[c].openNote;
        const std::size_t cv = loss.stringSet.courses.size() - 2;
        const int openV = loss.stringSet.courses[cv].openNote;
        constexpr lumi::core_models::Frames kArrival = 43200, kAll = 57600;  // 0,9 s, 1,2 s
        const double arrival = kz::kPreRoll + static_cast<double>(kArrival) / kFs;
        double largest = 0.0;
        for (const auto& [from, to] : {std::pair{2, 3}, std::pair{2, 5}, std::pair{2, 9}, std::pair{3, 2}, std::pair{5, 2}, std::pair{9, 2}})
        {
            CAPTURE(from);
            CAPTURE(to);
            const double start = arrival - std::abs(to - from) * smooth.glideMsPerSemitone / 1000.0, center = 0.5 * (start + arrival);
            const std::vector<double> x = chainAtBridge(kg, static_cast<int>(c), empty, from, to, lumi::core_models::Slur::Slide, kArrival, kAll);
            const double f0 = 440.0 * std::exp2((empty + from - 69) / 12.0), f1 = 440.0 * std::exp2((empty + to - 69) / 12.0);
            const double target = 20.0 * std::log10(std::exp2((to - from) / 12.0));
            // GW4 a (S236 / S237): until S236 even the fundamental was off by up to 3.5 dB, partials 2–6 by up to 25 dB
            // — the round-trip filter kept its state when retuning (transposed direct form II) and gave one impulse per
            // retuning. Measured since GW5 a (direct form I, the term reads in the ring): fundamental <= 0.05 dB,
            // partials 2–6 <= 0.95 dB. GW7 a: fundamental 0.1 dB, partials 2–6 1.2 dB (on partials 37–46 dB below the
            // fundamental even the exact string deviates by up to 2.2 dB, `proben/2026-12-04_S237_slide_je_teilton.txt`)
            std::ostringstream row;
            for (int n = 1; n <= 6; ++n)
            {
                CAPTURE(n);
                const double d = partialOn(x, f1, n, arrival + 0.01, arrival + 0.25, center) - partialOn(x, f0, n, start - 0.25, start - 0.01, center);
                row << " " << n << ": " << d;
                if (n == 1) largest = std::max(largest, std::abs(d - target));
                CHECK(std::abs(d - target) <= (n == 1 ? 0.1 : 1.2));
            }
            MESSAGE("G without frets " << from << " → " << to << ", expected " << target << " dB per partial:" << row.str());
            const double v = after(chainAtBridge(kv, static_cast<int>(cv), openV, from, to, lumi::core_models::Slur::Slide, kChange, kFramesChain)) -
                             after(chainAtBridge(kvo, static_cast<int>(cv), openV, from, to, lumi::core_models::Slur::Slide, kChange, kFramesChain));
            CHECK(std::abs(v + 2.0) <= 0.1);
        }
        MESSAGE("smooth: largest deviation of the fundamental from L0 / L1 " << largest << " dB");
    }
    SUBCASE("without a slide bit for bit: Legato and held note do not read the loss")
    {
        for (const std::string name : {"classical_guitar", "oud"})
        {
            CAPTURE(name);
            kz::PluckPerformance a = performanceWithTable(name, inst);
            a.sympatheticResonance = kz::SympatheticResonance::None;
            kz::PluckPerformance b = a;
            b.slideLossDb = 7.0;
            const kz::PluckCore ka(a), kb(b);
            const int empty = a.stringSet.courses[1].openNote;
            CHECK(chainAtBridge(ka, 1, empty, 2, 5, lumi::core_models::Slur::Legato, kChange, kFramesChain) ==
                  chainAtBridge(kb, 1, empty, 2, 5, lumi::core_models::Slur::Legato, kChange, kFramesChain));
        }
    }
    SUBCASE("passive: with body there and back over an octave and the note does not grow")
    {
        // a slide one octave up and down again (the factor cancels out, twice the loss): the level 1.0–1.2 s lies
        // below that of the held note
        for (const std::string name : {"classical_guitar", "oud"})
        {
            CAPTURE(name);
            const lumi::body::Body body = loadBodyFile(name);
            const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
            kz::PluckPerformance s = performanceWithTable(name, inst);
            s.sympatheticResonance = kz::SympatheticResonance::None;
            const kz::PluckCore core(s);
            const std::size_t c = 1;
            const int empty = s.stringSet.courses[c].openNote;
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = 72000;
            a.bridge = bridge;
            lumi::core_models::ChainNote n1;
            n1.start = 0, n1.end = 12000, n1.note = empty + 1, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = static_cast<int>(c), n1.fret = 1;
            lumi::core_models::ChainNote n2 = n1, n3 = n1;
            n2.start = 12000, n2.end = 36000, n2.note = empty + 13, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = 13;
            n2.slur = lumi::core_models::Slur::Slide;
            n3.start = 36000, n3.end = 72000, n3.slur = lumi::core_models::Slur::Slide;
            a.notes = {n1, n2, n3};
            std::vector<lumi::core_models::BridgeForce> k;
            core.computeAtBridge(a, k);
            REQUIRE(!k.empty());
            const std::vector<double> x(k.front().force.begin(), k.front().force.end());
            lumi::core_models::ToneJob h = a;
            n1.end = 72000;
            h.notes = {n1};
            std::vector<lumi::core_models::BridgeForce> kh;
            core.computeAtBridge(h, kh);
            REQUIRE(!kh.empty());
            const std::vector<double> y(kh.front().force.begin(), kh.front().force.end());
            const double d = bandDb(x, 1.0, 1.2) - bandDb(y, 1.0, 1.2);
            MESSAGE(name << ": there and back against held " << d << " dB");
            for (double v : x) REQUIRE(std::isfinite(v));
            CHECK(d <= -2.0);
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-4 tracking: Bend there and back and Vibrato against the held note (GW4 a; GW5 a)")
{
    // GW4 a (S237): a quantity with a known value at the core. A bend up and back again ends at the same position as the
    // held note — same string, same decay; slow against the round trip, E / ω stays per partial, so there and back
    // 0 dB per partial. What the core shows against that comes from tracking the ring (delay, term, chain, loss), not from
    // the string. A vibrato likewise: on average the same position. Rigid bridge, G of the guitar at the 2nd fret
    // Until S236 (the state of the transposed direct form II stays when retuning): bend 100 / 200 / 400 cents in the
    // band +0.35 / +1.40 / +2.18 dB, partials up to 13 dB, vibrato +6.10 dB. Since GW5 a: band −0.00 / −0.02 / −0.06
    // dB, fundamental <= 0.03 dB, partials 2–6 <= 0.73 dB, vibrato −0.08 dB. Thresholds GW7 a
    const QJsonObject inst = roundTripInstruments();
    kz::PluckPerformance s = performanceWithTable("classical_guitar", inst);
    s.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore core(s);
    const std::size_t c = 3;
    const int empty = s.stringSet.courses[c].openNote;
    constexpr lumi::core_models::Frames kAll = 57600;  // 1,2 s
    const auto compute = [&](std::vector<lumi::core_models::Lane> lanes) {
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = kAll;
        lumi::core_models::ChainNote n;
        n.start = 0, n.end = kAll, n.note = empty + 2, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = 2;
        a.notes = {n};
        a.lanes = std::move(lanes);
        std::vector<lumi::core_models::BridgeForce> k;
        core.computeAtBridge(a, k);
        REQUIRE(!k.empty());
        return std::vector<double>(k.front().force.begin(), k.front().force.end());
    };
    const std::vector<double> held = compute({});
    const double f0 = 440.0 * std::exp2((empty + 2 - 69) / 12.0);
    const double v = kz::kPreRoll;
    const auto notify = [&](const std::string& name, const std::vector<double>& x, double bandLimit, bool partials) {
        CAPTURE(name);
        std::ostringstream row;
        for (int n = 1; n <= 6; ++n)
        {
            CAPTURE(n);
            const double d = partialOn(x, f0, n, v + 0.70, v + 0.94, v + 0.82) - partialOn(held, f0, n, v + 0.70, v + 0.94, v + 0.82);
            row << " " << n << ": " << d;
            if (partials) CHECK(std::abs(d) <= (n == 1 ? 0.1 : 1.0));
        }
        const double band = bandDb(x, v + 0.70, v + 0.94) - bandDb(held, v + 0.70, v + 0.94);
        MESSAGE(name << ": Band 0,7–0,94 s " << band << " dB, per partial:" << row.str());
        CHECK(std::abs(band) <= bandLimit);
    };
    for (const double cent : {100.0, 200.0, 400.0})
    {
        // 40 ms per semitone up from 0.3 s, back again at once
        const auto path = static_cast<lumi::core_models::Frames>(cent / 100.0 * 0.040 * kFs);
        const lumi::core_models::Frames begin = 14400;
        notify("Bend " + std::to_string(static_cast<int>(cent)) + " Cent hin und zurueck",
              compute({lumi::core_models::Lane{std::string(lumi::core_models::lane::kBend), {{begin, 0.0}, {begin + path, cent}, {begin + 2 * path, 0.0}}}}), 0.1, true);
    }
    // Vibrato until 0.6 s, then none: the band; the partials only reported (the vibrato ends at an arbitrary point of
    // its oscillation)
    notify("Vibrato 30 Cent bis 0,6 s", compute({lumi::core_models::Lane{std::string(lumi::core_models::lane::kVibrato), {{0, 30.0}, {28799, 30.0}, {28800, 0.0}}}}),
          0.15, false);
}

TEST_CASE("InstrumentModels 34k-8d-5 Up against the reference (ZG6 a; UD1 a)")
{
    // Guitar, lute, oud with body without sympathetic strings, against `werte/zupf_artikulationen.txt`: Up mirrors the
    // angle of the pluck, *Up level* shifts the velocity level. In addition, per case, the partial with the largest
    // difference Up against Down (velocity level 0) in the reference — the core must show it as well, otherwise the
    // comparison would pass even without mirroring
    const std::vector<ArticulationCase> cases = readArticulations("up_");
    REQUIRE(cases.size() == 8u);
    const QJsonObject inst = roundTripInstruments();
    struct Parts
    {
        lumi::body::Body body;
        std::shared_ptr<const lumi::core_models::Bridge> bridge;
        std::vector<lumi::body::ModeInBody> modes;
        kz::PluckPerformance performance;
    };
    std::map<std::string, Parts> parts;
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    double largestDifference = 0.0;
    for (const ArticulationCase& f : cases)
    {
        CAPTURE(f.name);
        const std::string instrument = f.name.substr(3, f.name.find('_', 3) - 3);
        const std::string name = bodyName(instrument);
        if (!parts.count(name))
        {
            Parts t;
            t.body = loadBodyFile(name);
            t.bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(t.body));
            t.modes = lumi::loop::allModes(t.body);
            t.performance = performanceWithTable(name, inst);
            t.performance.sympatheticResonance = kz::SympatheticResonance::None;
            parts.emplace(name, std::move(t));
        }
        const Parts& t = parts.at(name);
        same(t.performance.angleDegrees, f.specs.at("winkel"), "winkel");
        kz::PluckPerformance performance = t.performance;
        performance.toLevelDb = f.specs.at("uplevel");
        const double reference = performance.outputReference > 0.0 ? performance.outputReference : 1.0;
        const double f0 = 440.0 * std::exp2((f.key - 69) / 12.0);
        const auto compute = [&](lumi::core_models::StrokeDirection r) {
            lumi::core_models::ToneJob a = lumi::core_models::singleNote(f.key, f0, 0, static_cast<lumi::core_models::Frames>(kFrames), static_cast<lumi::core_models::Frames>(kFrames), kFs);
            a.notes.front().start = offset;
            a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
            a.notes.front().direction = r;
            a.bridge = t.bridge;
            REQUIRE(lumi::core_models::checkJob(a).empty());
            std::vector<lumi::core_models::BridgeForce> k;
            kz::PluckCore(performance).computeAtBridge(a, k);
            REQUIRE(k.size() == 1u);
            return k;
        };
        const std::vector<lumi::core_models::BridgeForce> isOpen = compute(lumi::core_models::StrokeDirection::Up);
        checkAgainstReference(f, isOpen, reference, t.body, t.modes, f0);
        // the difference to Down at the partial of the reference
        const auto asForce = [&](const std::vector<lumi::core_models::BridgeForce>& k) {
            std::vector<double> x(kFrames);
            for (std::size_t i = 0; i < kFrames; ++i) x[i] = static_cast<double>(k.front().force[i]) * reference;
            return x;
        };
        performance.toLevelDb = 0.0;  // Down without an offset (the value applies only to Up)
        const std::vector<std::array<double, 3>> tu = partials(asForce(isOpen), f0), td = partials(asForce(compute(lumi::core_models::StrokeDirection::Down)), f0);
        const auto n = static_cast<std::size_t>(f.counterpart[1]) - 1;
        REQUIRE(n < tu.size());
        const double core = tu[n][1] - td[n][1];
        MESSAGE(f.name << ": partial " << n + 1 << " Up against Down core " << core << " dB, reference " << f.counterpart[2] << " dB; listening point (reference) "
                       << f.counterpart[0] << " LU");
        CHECK(std::abs(core - f.counterpart[2]) <= 0.5);
        if (f.specs.at("uplevel") == 0.0) largestDifference = std::max(largestDifference, std::abs(f.counterpart[2]));
    }
    CHECK(largestDifference >= 2.0);  // S234: guitar 57 fundamental −4.7 dB — Up sounds different from Down at
                                      // individual partials
}

TEST_CASE("InstrumentModels 34k-8d-5 Up at the rigid bridge; harp and harpsichord without; as so far without a spec (ZG6 a)")
{
    // At the rigid bridge the vertical force sees only cos(±a): Up and Down bit for bit the same (without *Up level*).
    // Harp and harpsichord read no direction, not even with *Up level*. Up with *Up level* −6 dB at the rigid bridge:
    // the early level −6 dB plus the tilt
    const QJsonObject inst = roundTripInstruments();
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    const auto compute = [&](const kz::PluckPerformance& performance, int key, lumi::core_models::StrokeDirection r, std::shared_ptr<const lumi::core_models::Bridge> bridge) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                          static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.notes.front().start = offset;
        a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
        a.notes.front().direction = r;
        a.bridge = std::move(bridge);
        std::vector<lumi::core_models::BridgeForce> k;
        kz::PluckCore(performance).computeAtBridge(a, k);
        REQUIRE(k.size() == 1u);
        return k.front().force;
    };
    SUBCASE("Guitar at the rigid bridge")
    {
        kz::PluckPerformance performance = performanceWithTable("classical_guitar", inst);
        performance.sympatheticResonance = kz::SympatheticResonance::None;
        const auto begin = compute(performance, 57, lumi::core_models::StrokeDirection::Down, nullptr);
        CHECK(compute(performance, 57, lumi::core_models::StrokeDirection::Up, nullptr) == begin);
        performance.toLevelDb = -6.0;
        CHECK(compute(performance, 57, lumi::core_models::StrokeDirection::Down, nullptr) == begin);  // *Up level* applies only to Up
        const auto softer = compute(performance, 57, lumi::core_models::StrokeDirection::Up, nullptr);
        std::vector<double> x(kFrames), y(kFrames);
        for (std::size_t i = 0; i < kFrames; ++i)
        {
            x[i] = static_cast<double>(begin[i]);
            y[i] = static_cast<double>(softer[i]);
        }
        const double v = kPreRoll;
        // around 1 kHz the tilt has no effect: −6 dB there; above that it adds (−0.96 dB per octave)
        const double center = bandDb(y, v, v + 0.4, 800.0, 1250.0) - bandDb(x, v, v + 0.4, 800.0, 1250.0);
        const double top = bandDb(y, v, v + 0.4, 4000.0, 8000.0) - bandDb(x, v, v + 0.4, 4000.0, 8000.0);
        MESSAGE("Up level −6 dB at the rigid bridge: 0.8–1.25 kHz " << center << " dB, 4–8 kHz " << top << " dB");
        CHECK(std::abs(center + 6.0) <= 0.5);
        CHECK(top < center - 1.0);  // GZ6 a: softer becomes darker (0.16 dB per octave around 1 kHz per dB)
    }
    SUBCASE("Harp and harpsichord read no direction")
    {
        for (const std::string name : {"concert_harp", "harpsichord"})
        {
            CAPTURE(name);
            const lumi::body::Body body = loadBodyFile(name);
            const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
            kz::PluckPerformance performance = performanceWithTable(name, inst);
            performance.toLevelDb = -6.0;
            // with the sympathetic strings: one force per bridge point
            const auto all = [&](lumi::core_models::StrokeDirection r) {
                lumi::core_models::ToneJob a = lumi::core_models::singleNote(60, 440.0 * std::exp2((60 - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                                  static_cast<lumi::core_models::Frames>(kFrames), kFs);
                a.notes.front().start = offset;
                a.notes.front().end = offset + static_cast<lumi::core_models::Frames>(kFrames);
                a.notes.front().direction = r;
                a.bridge = bridge;
                std::vector<lumi::core_models::BridgeForce> k;
                kz::PluckCore(performance).computeAtBridge(a, k);
                REQUIRE_FALSE(k.empty());
                return k;
            };
            const std::vector<lumi::core_models::BridgeForce> isOpen = all(lumi::core_models::StrokeDirection::Up), begin = all(lumi::core_models::StrokeDirection::Down);
            REQUIRE(isOpen.size() == begin.size());
            for (std::size_t i = 0; i < isOpen.size(); ++i)
            {
                CHECK(isOpen[i].key == begin[i].key);
                CHECK(isOpen[i].force == begin[i].force);
            }
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 measurement case: articulations with body; loudness and compute time (LUMIVIZ_8D6_MEASUREMENT)")
{
    // 8d-6 (M8d6 a, S238): all articulations along the path of the program — guitar, lute, oud with body, sympathetic
    // strings and table, velocity level 0, 3.75 s. Per instrument three strings (the lowest, a middle one, the
    // highest), the note at the 2nd fret (chains 2 → 4 or 4 → 2, the change after 250 ms). Per articulation:
    // - loudness: momentary maximum like the reference, power mean over the listening points (from the second on if
    //   there are more than two; like the measurement case 34k-7f), and against Down on the same note (the flageolet
    //   against the open string);
    // - energy 0–0.5 s against the same comparison note (the quantity of the test bench S234 for flageolet and palm mute);
    // - decay: level 1–2 s against 0–0.4 s; for chains the jump 0–40 ms after the change against 10 ms before it (like
    //   S136);
    // - compute time: `beginAtBridge` (setup) and `advance` (loop), the smallest of `LUMIVIZ_8D6_TIMES` runs (default 3).
    // Result as a table to `<datei.md>`; `LUMIVIZ_34K_ONLY` selects instruments. Without the variable only this message.
    const char* target = std::getenv("LUMIVIZ_8D6_MEASUREMENT");
    if (target == nullptr || *target == '\0')
    {
        MESSAGE("LUMIVIZ_8D6_MEASUREMENT=<datei.md> measures all articulations on guitar, lute, oud with body (loudness, decay, compute time)");
        return;
    }
    const int round = std::getenv("LUMIVIZ_8D6_TIMES") != nullptr ? std::max(1, std::atoi(std::getenv("LUMIVIZ_8D6_TIMES"))) : 3;
    const std::string only = std::getenv("LUMIVIZ_34K_ONLY") != nullptr ? std::getenv("LUMIVIZ_34K_ONLY") : "";
    const QJsonObject inst = roundTripInstruments();
    std::ofstream md(target, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Artikulationen am Kern mit Körper (34k-8d-6)\n\n"
          "> Geschrieben vom Testfall `InstrumentModels 34k-8d-6 Messfall` (`LUMIVIZ_8D6_MEASUREMENT`), nicht von Hand. Gitarre, Laute, Oud "
          "wie im Programm (Körper, mitschwingende Saiten, Tafel), Stufe 0, 3,75 s; die Note am 2. Bund, Ketten 2 → 4 bzw. 4 → 2 mit dem "
          "Wechsel nach 250 ms. Lautheit als Leistungsmittel über die Hörorte; *gegen* = gegen Down an derselben Note (Flageolett: gegen "
          "die leere Saite); *E 0,5 s* = Energie am Hörort 0–0,5 s gegen dieselbe; *Abfall* = Pegel 1–2 s gegen 0–0,4 s; *Sprung* = "
          "0–40 ms nach dem Wechsel gegen 10 ms davor an der Stegkraft der Note (LI2 a). Rechenzeit auf einem Thread, das Kleinste aus "
       << round << " Läufen.\n\n";
    md << "| Instrument | Saite (leer) | Artikulation | Lautheit LUFS | gegen LU | E 0,5 s dB | Abfall dB | Sprung dB | Aufbau s | Schleife s (% Echtzeit) |\n"
          "|---|---|---|---|---|---|---|---|---|---|\n";
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kChange = 12000;  // 250 ms
    const auto end = offset + static_cast<lumi::core_models::Frames>(kFrames);
    const auto seconds = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    const auto number = [](double x, int positions) {
        std::ostringstream o;
        if (!std::isfinite(x)) return std::string("—");
        o << std::fixed << std::setprecision(positions) << x;
        return o.str();
    };
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        if (!only.empty() && ("," + only + ",").find("," + name + ",") == std::string::npos) continue;
        CAPTURE(name);
        const lumi::body::Body body = loadBodyFile(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
        const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
        const double lengthS = lumi::body::responseLengthS(modes);
        const kz::PluckPerformance performance = performanceWithTable(name, inst);
        kz::PluckPerformance softer = performance;
        softer.toLevelDb = -6.0;
        const kz::PluckCore core(performance), coreSofter(softer);
        const std::size_t places = body.listeningPoints.size(), begin = places > 2 ? 1 : 0;
        std::map<std::pair<int, std::size_t>, std::vector<double>> responses;  // (bridge point, listening point) →
                                                                               // response of the soundboard
        const auto pressureFrom = [&](const std::vector<lumi::core_models::BridgeForce>& forces) {
            std::vector<std::vector<double>> pressure(places, std::vector<double>(kFrames, 0.0));
            for (const lumi::core_models::BridgeForce& k : forces)
            {
                const int point = lumi::loop::bridgePointOf(body, k.key);
                REQUIRE(point >= 0);
                std::vector<double> force(k.force.begin(), k.force.end());
                for (double& w : force) w *= performance.outputReference;
                for (std::size_t h = 0; h < places; ++h)
                {
                    auto& a = responses[{point, h}];
                    if (a.empty()) a = lumi::loop::soundboardResponse(modes, static_cast<std::size_t>(point), h, static_cast<int>(kFs), lengthS);
                    const std::vector<double> p = lumi::core_models::convolve(lumi::core_models::fft(), force, a);
                    const std::size_t before = lumi::loop::soundboardPreRoll(static_cast<int>(kFs));
                    for (std::size_t j = 0; j < kFrames && before + j < p.size(); ++j) pressure[h][j] += p[before + j];
                }
            }
            return std::vector<std::vector<double>>(pressure.begin() + static_cast<std::ptrdiff_t>(begin), pressure.end());
        };
        struct Result
        {
            double loudness = std::nan(""), energy = std::nan(""), falloff = std::nan(""), jump = std::nan(""), construction = 0.0, loop = 0.0;
        };
        const auto measureTone = [&](const kz::PluckCore& k, const lumi::core_models::ToneJob& a, bool chain) {
            Result e;
            std::vector<lumi::core_models::BridgeForce> forces;
            e.construction = e.loop = 1e9;
            for (int m = 0; m < round; ++m)
            {
                std::unique_ptr<lumi::core_models::BridgeCalculation> r;
                e.construction = std::min(e.construction, seconds([&] { r = k.beginAtBridge(a); }));
                forces.clear();
                e.loop = std::min(e.loop, seconds([&] { r->advance(a.frames, forces); }));
            }
            if (forces.empty()) return e;
            const std::vector<std::vector<double>> p = pressureFrom(forces);
            e.loudness = momentaryMaxLikeReference(p) - (begin > 0 ? 10.0 * std::log10(static_cast<double>(p.size())) : 0.0);
            e.energy = rmsDbChannels(p, kPreRoll, kPreRoll + 0.5);
            e.falloff = rmsDbChannels(p, kPreRoll + 1.0, kPreRoll + 2.0) - rmsDbChannels(p, kPreRoll, kPreRoll + 0.4);
            if (chain)
            {
                // LI2 a (S239): at the bridge force of the note in the band from 20 Hz, not at the listening point
                const double t = kPreRoll + static_cast<double>(kChange) / kFs;
                const std::vector<double> force(forces.front().force.begin(), forces.front().force.end());
                e.jump = bandDb(force, t, t + 0.04) - bandDb(force, t - 0.01, t);
            }
            return e;
        };
        const std::size_t C = performance.stringSet.courses.size();
        for (const std::size_t c : {std::size_t{0}, C / 2, C - 1})
        {
            const int empty = performance.stringSet.courses[c].openNote;
            CAPTURE(empty);
            const auto note = [&](int fret) {
                lumi::core_models::ChainNote n;
                n.start = offset, n.end = end, n.note = empty + fret, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
                n.stringIndex = static_cast<int>(c), n.fret = fret;
                return n;
            };
            const auto job = [&](std::vector<lumi::core_models::ChainNote> notes, std::vector<lumi::core_models::Lane> lanes = {}) {
                lumi::core_models::ToneJob a;
                a.rate = kFs;
                a.frames = static_cast<lumi::core_models::Frames>(kFrames);
                a.notes = std::move(notes);
                a.lanes = std::move(lanes);
                a.bridge = bridge;
                REQUIRE(lumi::core_models::checkJob(a).empty());
                return a;
            };
            const auto chain = [&](int from, int to, lumi::core_models::Slur b) {
                lumi::core_models::ChainNote n1 = note(from), n2 = note(to);
                n1.end = offset + kChange;
                n2.start = offset + kChange;
                n2.slur = b;
                return job({n1, n2});
            };
            const Result down = measureTone(core, job({note(2)}), false);
            const Result open = measureTone(core, job({note(0)}), false);
            struct Case
            {
                std::string what;
                Result e;
                const Result* counterpart;
            };
            std::vector<Case> cases;
            cases.push_back({"Down", down, &down});
            {
                lumi::core_models::ChainNote n = note(2);
                n.direction = lumi::core_models::StrokeDirection::Up;
                cases.push_back({"Up", measureTone(core, job({n}), false), &down});
                cases.push_back({"Up, Up level −6 dB", measureTone(coreSofter, job({n}), false), &down});
            }
            {
                lumi::core_models::ChainNote n = note(2);
                n.damped = true;
                cases.push_back({"Palm mute", measureTone(core, job({n}), false), &down});
            }
            {
                lumi::core_models::ChainNote n = note(0);
                n.partial = 2;
                n.note = empty + 12;
                n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
                cases.push_back({"Flageolett 2 (leere Saite)", measureTone(core, job({n}), false), &open});
            }
            {
                lumi::core_models::ChainNote n = note(2);
                n.tapped = true;
                cases.push_back({"Tapping", measureTone(core, job({n}), false), &down});
            }
            cases.push_back({"Hammer-on 2 → 4", measureTone(core, chain(2, 4, lumi::core_models::Slur::Legato), true), &down});
            cases.push_back({"Pull-off 4 → 2", measureTone(core, chain(4, 2, lumi::core_models::Slur::Legato), true), &down});
            cases.push_back({performance.stringSet.fretless ? "Slide 2 → 4 (glatt)" : "Slide 2 → 4", measureTone(core, chain(2, 4, lumi::core_models::Slur::Slide), true), &down});
            cases.push_back({"Bend 200 Cent ab 250 ms", measureTone(core, job({note(2)}, {lumi::core_models::Lane{std::string(lumi::core_models::lane::kBend), {{offset + kChange, 0.0}, {offset + kChange + 4800, 200.0}}}}), false), &down});
            cases.push_back({"Vibrato 30 Cent", measureTone(core, job({note(2)}, {lumi::core_models::Lane{std::string(lumi::core_models::lane::kVibrato), {{0, 30.0}}}}), false), &down});
            for (const Case& f : cases)
            {
                CHECK(std::isfinite(f.e.loudness));
                md << "| " << name << " | " << c + 1 << " (" << empty << ") | " << f.what << " | " << number(f.e.loudness, 2) << " | " << number(f.e.loudness - f.counterpart->loudness, 2) << " | "
                   << number(f.e.energy - f.counterpart->energy, 2) << " | " << number(f.e.falloff, 1) << " | " << number(f.e.jump, 2) << " | " << number(f.e.construction, 4) << " | "
                   << number(f.e.loop, 3) << " (" << number(100.0 * f.e.loop / 3.75, 1) << ") |\n"
                   << std::flush;
                MESSAGE(name << " " << empty << " " << f.what << ": " << f.e.loudness - f.counterpart->loudness << " LU against, setup " << f.e.construction << " s, loop " << f.e.loop << " s");
            }
            md << "| " << name << " | " << c + 1 << " (" << empty << ") | leere Saite (Bezug des Flageoletts) | " << number(open.loudness, 2) << " | | | " << number(open.falloff, 1)
               << " | | " << number(open.construction, 4) << " | " << number(open.loop, 3) << " (" << number(100.0 * open.loop / 3.75, 1) << ") |\n";
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 left hand per instrument against S136 (LUMIVIZ_8D6_HAND; numbers only)")
{
    // S238: in the measurement case 8d-6 the left hand on lute and oud was far above S136. Like the case 8d-3 (jump
    // 0–40 ms after the change against 10 ms before it at the smoothed listening point, with body, without sympathetic
    // resonance, velocity levels 0 and −9, change after 250 ms), per instrument on three strings: hammer-on 5 → 7, 0 →
    // 2, 7 → 9; pull-off 7 → 5, 2 → 0; plus tapping at the 5th fret against the pluck of the same note (loudness at the
    // smoothed listening point, LU). Varied: the speed of the finger (hammer-on, tapping) and the displacement of the
    // pluck (carried over to lute and oud, 2 mm). S136 (electric guitars, lower bound): hammer-on median +3.3 dB (P10
    // +0.6, P90 +7.2), pull-off +2.7 dB (+0.9 … +6.9)
    if (std::getenv("LUMIVIZ_8D6_HAND") == nullptr)
    {
        MESSAGE("LUMIVIZ_8D6_HAND=1 measures the left hand per instrument against S136");
        return;
    }
    const QJsonObject inst = roundTripInstruments();
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kChange = 12000;
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        const lumi::body::Body body = loadBodyFile(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
        const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
        kz::PluckPerformance basis = performanceWithTable(name, inst);
        basis.sympatheticResonance = kz::SympatheticResonance::None;
        const std::size_t C = basis.stringSet.courses.size();
        const std::vector<std::size_t> courses = {0, C / 2, C - 1};
        const auto pressure = [&](const kz::PluckCore& core, const lumi::core_models::ToneJob& a) {
            std::vector<lumi::core_models::BridgeForce> k;
            core.computeAtBridge(a, k);
            REQUIRE_FALSE(k.empty());
            std::vector<double> force(k.front().force.begin(), k.front().force.end());
            return smoothListeningPoint(force, modes, lumi::loop::bridgePointOf(body, k.front().key), body.listeningPoints.size());
        };
        const auto job = [&](std::size_t c, std::vector<std::pair<int, lumi::core_models::Slur>> frets, int velocityLevel, bool tapped) {
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = static_cast<lumi::core_models::Frames>(kFrames);
            a.velocityLevel = velocityLevel;
            a.bridge = bridge;
            const int empty = basis.stringSet.courses[c].openNote;
            for (std::size_t j = 0; j < frets.size(); ++j)
            {
                lumi::core_models::ChainNote n;
                n.start = offset + static_cast<lumi::core_models::Frames>(j) * kChange;
                n.end = j + 1 < frets.size() ? n.start + kChange : offset + static_cast<lumi::core_models::Frames>(kFrames);
                n.note = empty + frets[j].first, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = frets[j].first;
                n.slur = frets[j].second;
                n.tapped = tapped && j == 0;
                a.notes.push_back(n);
            }
            return a;
        };
        const auto measureTone = [&](const kz::PluckPerformance& s) {
            const kz::PluckCore core(s);
            std::vector<double> hammer, pull, tap;
            const double t = kPreRoll + static_cast<double>(kChange) / kFs;
            for (const std::size_t c : courses)
            {
                for (const auto& [from, to] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                    for (const int velocityLevel : {0, -9})
                    {
                        // LI2 a (S239): the jump at the bridge force in the band from 20 Hz, not at the smoothed
                        // listening point
                        std::vector<lumi::core_models::BridgeForce> k;
                        core.computeAtBridge(job(c, {{from, lumi::core_models::Slur::New}, {to, lumi::core_models::Slur::Legato}}, velocityLevel, false), k);
                        REQUIRE_FALSE(k.empty());
                        const std::vector<double> force(k.front().force.begin(), k.front().force.end());
                        (to > from ? hammer : pull).push_back(bandDb(force, t, t + 0.04) - bandDb(force, t - 0.01, t));
                    }
                tap.push_back(momentaryMaxLikeReference(pressure(core, job(c, {{5, lumi::core_models::Slur::New}}, 0, true))) -
                              momentaryMaxLikeReference(pressure(core, job(c, {{5, lumi::core_models::Slur::New}}, 0, false))));
            }
            std::ostringstream o;
            o << "Hammer-on Median " << median(hammer) << " dB (" << *std::min_element(hammer.begin(), hammer.end()) << " … " << *std::max_element(hammer.begin(), hammer.end())
              << "), Pull-off " << median(pull) << " dB (" << *std::min_element(pull.begin(), pull.end()) << " … " << *std::max_element(pull.begin(), pull.end())
              << "), Tapping gegen Zupf " << median(tap) << " LU (" << *std::min_element(tap.begin(), tap.end()) << " … " << *std::max_element(tap.begin(), tap.end()) << ")";
            return o.str();
        };
        MESSAGE(name << " as given (tempo " << basis.legatoTempo << " m/s, pluck " << basis.displacement * 1000.0 << " mm): " << measureTone(basis));
        // S242 (LI3 new, report 40): `LUMIVIZ_8D6_HAND_MM=<mm,mm,…>` measures only these displacements on lute and oud,
        // `LUMIVIZ_8D6_HAND_FORCE=<N>` adds the pluck with a given force per string (Pluck by force, d = F x (L − x) /
        // (T L))
        const char* mmOnly = std::getenv("LUMIVIZ_8D6_HAND_MM");
        const char* forceOnly = std::getenv("LUMIVIZ_8D6_HAND_FORCE");
        if (mmOnly != nullptr || forceOnly != nullptr)
        {
            if (name == "classical_guitar") continue;
            if (mmOnly != nullptr)
            {
                std::istringstream list(mmOnly);
                for (std::string part; std::getline(list, part, ',');)
                {
                    kz::PluckPerformance s = basis;
                    s.displacement = std::stod(part) / 1000.0;
                    MESSAGE(name << " pluck " << s.displacement * 1000.0 << " mm: " << measureTone(s));
                }
            }
            if (forceOnly != nullptr)
            {
                kz::PluckPerformance s = basis;
                const double F = std::stod(forceOnly);
                s.forceGiven = true;
                s.force = lumi::core_models::Curve{{{s.noteMin, F}, {s.noteMax, F}}, {}, lumi::core_models::EvidenceLevel::Open, "Messfall S242", {}};
                std::ostringstream d;
                for (const std::size_t c : courses)
                {
                    const int empty = s.stringSet.courses[c].openNote;
                    d << " Saite " << c + 1 << " (" << empty << ") " << kz::pluckNote(s, empty + 5, static_cast<int>(c), 0.0, 0, kFs).pluck.displacement * 1000.0 << " mm;";
                }
                MESSAGE(name << " pluck with " << F << " N (at the 5. fret:" << d.str() << "): " << measureTone(s));
            }
            continue;
        }
        for (const double v : {1.0, 2.0, 3.0})
        {
            kz::PluckPerformance s = basis;
            s.legatoTempo = s.tappingTempo = v;
            MESSAGE(name << " Tempo " << v << " m/s: " << measureTone(s));
        }
        if (name != "classical_guitar")
            for (const double mm : {3.0, 4.0})
            {
                kz::PluckPerformance s = basis;
                s.displacement = mm / 1000.0;
                MESSAGE(name << " pluck " << mm << " mm: " << measureTone(s));
            }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 left hand split per string (LUMIVIZ_LI1_MEASUREMENT; numbers only)")
{
    // S239 (LI1 a): the jump of the case `LUMIVIZ_8D6_HAND` split per string, into a file. Per change the height h of
    // the step at the end of the string (hammer-on) or the depth of the pull-off against the displacement d of the
    // pluck, the decay before the change (10 ms before it against the first 40 ms of the note), the jump against 10 ms
    // and against 50 ms before it, the level after the change against the first 40 ms of the same note freshly plucked.
    // Variants: without a source (string action 0, pull-off 0 — what the measure alone shows), on lute and oud the
    // pluck 4 mm, the string action with the height at the bridge of the guitar, both
    const char* target = std::getenv("LUMIVIZ_LI1_MEASUREMENT");
    if (target == nullptr)
    {
        MESSAGE("LUMIVIZ_LI1_MEASUREMENT=<datei.md> splits the left hand per string");
        return;
    }
    std::ofstream md(target);
    REQUIRE(md.good());
    const QJsonObject inst = roundTripInstruments();
    const auto offset = static_cast<lumi::core_models::Frames>(std::llround((kPreRoll - kz::kPreRoll) * kFs));
    constexpr lumi::core_models::Frames kChange = 12000;
    const auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
    };
    const auto number = [](double x, int positions) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(positions) << x;
        return o.str();
    };
    md << "# Linke Hand zerlegt (LI1 a)\n\n> Geschrieben vom Testfall `LUMIVIZ_LI1_MEASUREMENT`. Mit Koerper, ohne Mitschwingen, Wechsel nach 250 ms, am geglaetteten "
          "Hoerort. *h* = Stufe des Saitenendes (Hammer-on) bzw. Tiefe des Pull-off; *d* = Auslenkung des Zupfs bei Stufe 0; *Abkl.* = 10 ms vor dem Wechsel "
          "gegen die ersten 40 ms der Note; *10/50* = 10 ms gegen 50 ms vor dem Wechsel; *Sprung 10* / *Sprung 50* = 0-40 ms nach dem Wechsel gegen 10 / 50 ms "
          "davor; *gegen frisch* = 0-40 ms nach dem Wechsel gegen die ersten 40 ms derselben Note frisch gezupft.\n\n";
    for (const std::string name : {"classical_guitar", "lute", "oud"})
    {
        const lumi::body::Body body = loadBodyFile(name);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
        const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
        kz::PluckPerformance basis = performanceWithTable(name, inst);
        basis.sympatheticResonance = kz::SympatheticResonance::None;
        const std::size_t C = basis.stringSet.courses.size();
        const std::vector<std::size_t> courses = {0, C / 2, C - 1};
        const auto pressure = [&](const kz::PluckCore& core, const lumi::core_models::ToneJob& a) {
            std::vector<lumi::core_models::BridgeForce> k;
            core.computeAtBridge(a, k);
            REQUIRE_FALSE(k.empty());
            std::vector<double> force(k.front().force.begin(), k.front().force.end());
            return smoothListeningPoint(force, modes, lumi::loop::bridgePointOf(body, k.front().key), body.listeningPoints.size());
        };
        const auto job = [&](std::size_t c, std::vector<std::pair<int, lumi::core_models::Slur>> frets, int velocityLevel, bool tapped) {
            lumi::core_models::ToneJob a;
            a.rate = kFs;
            a.frames = static_cast<lumi::core_models::Frames>(kFrames);
            a.velocityLevel = velocityLevel;
            a.bridge = bridge;
            const int empty = basis.stringSet.courses[c].openNote;
            for (std::size_t j = 0; j < frets.size(); ++j)
            {
                lumi::core_models::ChainNote n;
                n.start = offset + static_cast<lumi::core_models::Frames>(j) * kChange;
                n.end = j + 1 < frets.size() ? n.start + kChange : offset + static_cast<lumi::core_models::Frames>(kFrames);
                n.note = empty + frets[j].first, n.hz = 440.0 * std::exp2((n.note - 69) / 12.0), n.stringIndex = static_cast<int>(c), n.fret = frets[j].first;
                n.slur = frets[j].second;
                n.tapped = tapped && j == 0;
                a.notes.push_back(n);
            }
            return a;
        };
        // the string action such that the height at the bridge is `bass` … `treble` (the guitar: 6.99 … 5.39 mm)
        const auto withBridge = [](kz::PluckPerformance s, double bass, double treble) {
            const double xr = std::exp2(-s.stringActionAt / 12.0);
            const int a = s.stringAction.points.front().note, e = s.stringAction.points.back().note;
            for (lumi::core_models::NoteValue& p : s.stringAction.points)
            {
                const double height = e > a ? bass + (treble - bass) * (p.note - a) / static_cast<double>(e - a) : bass;
                p.value = s.stringActionNut + (height - s.stringActionNut) * (1.0 - xr);
            }
            return s;
        };
        if (const char* part = std::getenv("LUMIVIZ_LI1_PART"); part != nullptr && (std::string(part) == "2" || std::string(part) == "3"))
        {
            // Part 2: the jump without the phase of the smoothed radiation — at the bridge force (in the band from 20
            // Hz; S136 measured electric guitars, that is, at the string) and at the exact listening point (causal),
            // per speed of the finger; tapping against the pluck. Part 3: the same on lute and oud with the pluck 4 mm
            // and the height at the bridge of the guitar
            const bool three = std::string(part) == "3";
            if (three && name == "classical_guitar") continue;
            std::vector<std::pair<std::string, kz::PluckPerformance>> parts;
            if (three)
            {
                kz::PluckPerformance s = basis;
                s.displacement = 0.004;
                parts.emplace_back("Zupf 4 mm", s);
                parts.emplace_back("Zupf 4 mm, Steg wie Gitarre", withBridge(s, 0.00699, 0.00539));
                s.pullOffDepth = 0.0017 * 0.5;
                parts.emplace_back("Zupf 4 mm, Steg wie Gitarre, Pull-off 0,85 mm", withBridge(s, 0.00699, 0.00539));
            }
            else
                parts.emplace_back("Vorgabe", basis);
            for (const double v : {2.0, 1.0})
            {
                if (three) break;
                kz::PluckPerformance s = basis;
                s.legatoTempo = s.tappingTempo = v;
                parts.emplace_back("Tempo " + number(v, 0) + " m/s", s);
            }
            if (!three)
            {
                kz::PluckPerformance s = basis;
                for (lumi::core_models::NoteValue& p : s.stringAction.points) p.value = 0.0;
                s.stringActionNut = 0.0;
                s.pullOffDepth = 0.0;
                parts.emplace_back("ohne Quelle", s);
            }
            md << "## " << name << " — Teil 2: Stegkraft und genauer Hoerort\n\n| Variante | Art | Stegkraft 10 | Stegkraft 50 | genau 10 | genau 50 | glatt 10 | glatt 50 |\n"
                  "|---|---|---|---|---|---|---|---|\n";
            const double t0 = kPreRoll, t = kPreRoll + static_cast<double>(kChange) / kFs;
            const auto span = [&](std::vector<double> v) {
                return number(median(v), 1) + " (" + number(*std::min_element(v.begin(), v.end()), 1) + " … " + number(*std::max_element(v.begin(), v.end()), 1) + ")";
            };
            std::ostringstream tappingAll;
            for (const auto& [what, s] : parts)
            {
                const kz::PluckCore core(s);
                std::array<std::array<std::vector<double>, 6>, 2> x;  // [up / down][bridge force 10, 50, exact 10, 50,
                                                                      // smooth 10, 50]
                std::ostringstream tapping;
                const auto forceOf = [&](const lumi::core_models::ToneJob& a, int& key) {
                    std::vector<lumi::core_models::BridgeForce> k;
                    core.computeAtBridge(a, k);
                    REQUIRE_FALSE(k.empty());
                    key = k.front().key;
                    return std::vector<double>(k.front().force.begin(), k.front().force.end());
                };
                for (const std::size_t c : courses)
                {
                    for (const auto& [from, to] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                        for (const int velocityLevel : {0, -9})
                        {
                            int key = 0;
                            const std::vector<double> force = forceOf(job(c, {{from, lumi::core_models::Slur::New}, {to, lumi::core_models::Slur::Legato}}, velocityLevel, false), key);
                            const int point = lumi::loop::bridgePointOf(body, key);
                            const auto precision = smoothListeningPoint(force, modes, point, body.listeningPoints.size(), false);
                            const auto smooth = smoothListeningPoint(force, modes, point, body.listeningPoints.size());
                            auto& z = x[to > from ? 0 : 1];
                            z[0].push_back(bandDb(force, t, t + 0.04) - bandDb(force, t - 0.01, t));
                            z[1].push_back(bandDb(force, t, t + 0.04) - bandDb(force, t - 0.05, t));
                            z[2].push_back(rmsDbChannels(precision, t, t + 0.04) - rmsDbChannels(precision, t - 0.01, t));
                            z[3].push_back(rmsDbChannels(precision, t, t + 0.04) - rmsDbChannels(precision, t - 0.05, t));
                            z[4].push_back(rmsDbChannels(smooth, t, t + 0.04) - rmsDbChannels(smooth, t - 0.01, t));
                            z[5].push_back(rmsDbChannels(smooth, t, t + 0.04) - rmsDbChannels(smooth, t - 0.05, t));
                        }
                    if (kz::heightAboveFret(s, s.stringSet.courses[c].openNote, 5, 0) > 0.0)
                    {
                        int key = 0;
                        const std::vector<double> tap = forceOf(job(c, {{5, lumi::core_models::Slur::New}}, 0, true), key);
                        const std::vector<double> pluck = forceOf(job(c, {{5, lumi::core_models::Slur::New}}, 0, false), key);
                        const int point = lumi::loop::bridgePointOf(body, key);
                        const std::size_t places = body.listeningPoints.size();
                        tapping << "Tapping am 5. Bund, Saite " << c + 1 << " (" << s.stringSet.courses[c].openNote << "), " << what << ": Stegkraft 0-0,4 s "
                                << number(bandDb(tap, t0, t0 + 0.4) - bandDb(pluck, t0, t0 + 0.4), 1) << " dB, genau "
                                << number(momentaryMaxLikeReference(smoothListeningPoint(tap, modes, point, places, false)) - momentaryMaxLikeReference(smoothListeningPoint(pluck, modes, point, places, false)), 1)
                                << " LU, glatt "
                                << number(momentaryMaxLikeReference(smoothListeningPoint(tap, modes, point, places)) - momentaryMaxLikeReference(smoothListeningPoint(pluck, modes, point, places)), 1)
                                << " LU  \n";
                    }
                }
                for (int r = 0; r < 2; ++r)
                {
                    md << "| " << what << " | " << (r == 0 ? "Hammer-on" : "Pull-off");
                    for (const std::vector<double>& v : x[static_cast<std::size_t>(r)]) md << " | " << span(v);
                    md << " |\n";
                }
                md << std::flush;
                tappingAll << tapping.str();
                MESSAGE(name << " " << what << ": bridge force 50 Hammer-on " << median(x[0][1]) << " dB, Pull-off " << median(x[1][1]) << " dB");
            }
            md << "\n" << tappingAll.str() << "\n" << std::flush;
            continue;
        }
        std::vector<std::pair<std::string, kz::PluckPerformance>> variants;
        variants.emplace_back("Vorgabe", basis);
        {
            kz::PluckPerformance s = basis;
            for (lumi::core_models::NoteValue& p : s.stringAction.points) p.value = 0.0;
            s.stringActionNut = 0.0;
            s.pullOffDepth = 0.0;
            variants.emplace_back("ohne Quelle", s);
        }
        if (name != "classical_guitar")
        {
            kz::PluckPerformance s = basis;
            s.displacement = 0.004;
            variants.emplace_back("Zupf 4 mm", s);
            variants.emplace_back("Saitenlage: Steg wie Gitarre", withBridge(basis, 0.00699, 0.00539));
            variants.emplace_back("Zupf 4 mm und Steg wie Gitarre", withBridge(s, 0.00699, 0.00539));
        }
        for (const auto& [what, s] : variants)
        {
            const kz::PluckCore core(s);
            const double t0 = kPreRoll, t = kPreRoll + static_cast<double>(kChange) / kFs;
            md << "## " << name << " — " << what << " (Zupf " << number(s.displacement * 1000.0, 1) << " mm, Tempo " << number(s.legatoTempo, 1) << " m/s)\n\n"
               << "| Saite (leer) | Wechsel | Stufe | h mm | h / d | Abkl. dB | 10/50 dB | Sprung 10 dB | Sprung 50 dB | gegen frisch dB |\n|---|---|---|---|---|---|---|---|---|---|\n";
            std::vector<double> hammer, pull, hammer50, pull50, hammerFresh, pullFresh;
            std::ostringstream tapping;
            for (const std::size_t c : courses)
            {
                const int empty = s.stringSet.courses[c].openNote;
                std::map<std::pair<int, int>, double> fresh;
                for (const auto& [from, to] : {std::pair{5, 7}, std::pair{0, 2}, std::pair{7, 9}, std::pair{7, 5}, std::pair{2, 0}})
                    for (const int velocityLevel : {0, -9})
                    {
                        const auto p = pressure(core, job(c, {{from, lumi::core_models::Slur::New}, {to, lumi::core_models::Slur::Legato}}, velocityLevel, false));
                        if (!fresh.contains({to, velocityLevel}))
                            fresh[{to, velocityLevel}] = rmsDbChannels(pressure(core, job(c, {{to, lumi::core_models::Slur::New}}, velocityLevel, false)), t0, t0 + 0.04);
                        const double start = rmsDbChannels(p, t0, t0 + 0.04), before10 = rmsDbChannels(p, t - 0.01, t), before50 = rmsDbChannels(p, t - 0.05, t);
                        const double after = rmsDbChannels(p, t, t + 0.04);
                        const bool isOpen = to > from;
                        const double h = isOpen ? kz::heightAboveFret(s, empty, to, from) : s.pullOffDepth;
                        (isOpen ? hammer : pull).push_back(after - before10);
                        (isOpen ? hammer50 : pull50).push_back(after - before50);
                        (isOpen ? hammerFresh : pullFresh).push_back(after - fresh[{to, velocityLevel}]);
                        md << "| " << c + 1 << " (" << empty << ") | " << from << " → " << to << " | " << velocityLevel << " | " << number(h * 1000.0, 2) << " | "
                           << number(h / s.displacement, 2) << " | " << number(before10 - start, 1) << " | " << number(before10 - before50, 1) << " | " << number(after - before10, 1) << " | "
                           << number(after - before50, 1) << " | " << number(after - fresh[{to, velocityLevel}], 1) << " |\n"
                           << std::flush;
                    }
                const double h5 = kz::heightAboveFret(s, empty, 5, 0);
                if (h5 > 0.0)
                    tapping << "Tapping am 5. Bund, Saite " << c + 1 << " (" << empty << "): h " << number(h5 * 1000.0, 2) << " mm, h / d " << number(h5 / s.displacement, 2)
                            << ", gegen den Zupf "
                            << number(momentaryMaxLikeReference(pressure(core, job(c, {{5, lumi::core_models::Slur::New}}, 0, true))) -
                                        momentaryMaxLikeReference(pressure(core, job(c, {{5, lumi::core_models::Slur::New}}, 0, false))),
                                    1)
                            << " LU  \n";
            }
            md << "\nHammer-on: Sprung 10 Median " << number(median(hammer), 1) << " dB, Sprung 50 " << number(median(hammer50), 1) << " dB, gegen frisch "
               << number(median(hammerFresh), 1) << " dB  \nPull-off: Sprung 10 Median " << number(median(pull), 1) << " dB, Sprung 50 " << number(median(pull50), 1)
               << " dB, gegen frisch " << number(median(pullFresh), 1) << " dB  \n"
               << tapping.str() << "\n"
               << std::flush;
            MESSAGE(name << " " << what << ": Hammer-on " << median(hammer) << " dB, Pull-off " << median(pull) << " dB");
        }
    }
}

TEST_CASE("InstrumentModels 34k-8d-6 fundamental of the string searched by halving as one after the other")
{
    // Since S238 `fundamentalOfString` finds the first position with delay > 2π by bisection; one after the other (as
    // until S237) must give the same number, bit for bit — on every string of the five instruments (key or open string
    // and twelve positions above it)
    const auto series = [](const lumi::core_models::roundtrip::StringValues& s, double length) {
        using namespace lumi::core_models::roundtrip;
        const double x = 2.0 * std::numbers::pi;
        double before = roundTripOfString(s, length, gridHz(0)).delay;
        if (x <= before) return gridHz(0);
        for (std::size_t i = 1; i < kGrid; ++i)
        {
            const double v = roundTripOfString(s, length, gridHz(i)).delay;
            if (v > x)
            {
                const double d = v - before;
                return d == 0.0 ? gridHz(i) : gridHz(i - 1) + (x - before) * (gridHz(i) - gridHz(i - 1)) / d;
            }
            before = v;
        }
        return before >= x ? gridHz(kGrid - 1) : 0.0;
    };
    int checked = 0;
    const QJsonObject inst = roundTripInstruments();
    for (const kz::Preset& v : kz::templates())
    {
        CAPTURE(v.name);
        const kz::PluckPerformance s = performanceWithTable(v.name, inst);
        for (int key = s.noteMin; key <= s.noteMax; key += 3)
        {
            const kz::PluckNote n = kz::pluckNote(s, key, -1, 0, 48000, kFs);
            if (!n.errorText.empty()) continue;
            for (const kz::LoopString& sa : n.strings)
            {
                CAPTURE(key);
                CHECK(lumi::core_models::roundtrip::fundamentalOfString(sa.values, sa.length) == series(sa.values, sa.length));
                ++checked;
            }
        }
    }
    MESSAGE(checked << " strings checked");
    CHECK(checked > 50);
}

TEST_CASE("InstrumentModels 34k-8d-6 compute time of the slide per part (LUMIVIZ_8D6_TIME; numbers only)")
{
    // S238: in the measurement case 8d-6 the smooth slide of the oud 2 → 4 took up to 156 % of real time (oud 60), the
    // setup of a slide up to 1.8 s. Here one part switched off at a time, rigid bridge, without sympathetic resonance,
    // the smallest of three runs: loss per slide (`slideLoss` 0: no gliding window), frets (smooth against stepped),
    // glide duration, height of the string; guitar fretless for comparison
    if (std::getenv("LUMIVIZ_8D6_TIME") == nullptr)
    {
        MESSAGE("LUMIVIZ_8D6_TIME=1 measures the compute time of the slide per part");
        return;
    }
    const QJsonObject inst = roundTripInstruments();
    constexpr lumi::core_models::Frames kChange = 12000;
    const auto frames = static_cast<lumi::core_models::Frames>(kFrames);
    const auto measureTone = [&](const kz::PluckPerformance& s, std::size_t course, int from, int to, lumi::core_models::Slur b) {
        const kz::PluckCore core(s);
        const int empty = s.stringSet.courses[course].openNote;
        lumi::core_models::ToneJob a;
        a.rate = kFs;
        a.frames = frames;
        lumi::core_models::ChainNote n1;
        n1.start = 0, n1.end = kChange, n1.note = empty + from, n1.hz = 440.0 * std::exp2((n1.note - 69) / 12.0), n1.stringIndex = static_cast<int>(course), n1.fret = from;
        lumi::core_models::ChainNote n2 = n1;
        n2.start = kChange, n2.end = frames, n2.note = empty + to, n2.hz = 440.0 * std::exp2((n2.note - 69) / 12.0), n2.fret = to, n2.slur = b;
        a.notes = b == lumi::core_models::Slur::New ? std::vector<lumi::core_models::ChainNote>{n1} : std::vector<lumi::core_models::ChainNote>{n1, n2};
        if (b == lumi::core_models::Slur::New) a.notes.front().end = frames;
        double construction = 1e9, loop = 1e9;
        for (int m = 0; m < 3; ++m)
        {
            auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<lumi::core_models::BridgeCalculation> r = core.beginAtBridge(a);
            auto t1 = std::chrono::steady_clock::now();
            std::vector<lumi::core_models::BridgeForce> k;
            r->advance(frames, k);
            auto t2 = std::chrono::steady_clock::now();
            construction = std::min(construction, std::chrono::duration<double>(t1 - t0).count());
            loop = std::min(loop, std::chrono::duration<double>(t2 - t1).count());
        }
        return std::pair{construction, loop};
    };
    const auto row = [](const std::string& what, std::pair<double, double> z) {
        MESSAGE(what << ": setup " << z.first << " s, loop " << z.second << " s (" << 100.0 * z.second / 3.75 << " % of real time)");
    };
    kz::PluckPerformance oud = performanceWithTable("oud", inst);
    oud.sympatheticResonance = kz::SympatheticResonance::None;
    const std::size_t c6 = 5, c4 = 3;
    row("Oud 60 gehalten", measureTone(oud, c6, 2, 2, lumi::core_models::Slur::New));
    row("Oud 60 Slide 2 → 4 glatt", measureTone(oud, c6, 2, 4, lumi::core_models::Slur::Slide));
    row("Oud 50 Slide 2 → 4 glatt", measureTone(oud, c4, 2, 4, lumi::core_models::Slur::Slide));
    row("Oud 60 Legato 2 → 4", measureTone(oud, c6, 2, 4, lumi::core_models::Slur::Legato));
    {
        kz::PluckPerformance s = oud;
        s.slideLossDb = 0.0;
        row("Oud 60 Slide glatt, slideLoss 0", measureTone(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    {
        kz::PluckPerformance s = oud;
        s.stringSet.fretless = false;
        row("Oud 60 Slide mit Buenden", measureTone(s, c6, 2, 4, lumi::core_models::Slur::Slide));
        s.slideLossDb = 0.0;
        row("Oud 60 Slide mit Buenden, slideLoss 0", measureTone(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    for (const double ms : {5.0, 80.0})
    {
        kz::PluckPerformance s = oud;
        s.glideMsPerSemitone = ms;
        row("Oud 60 Slide glatt, " + std::to_string(static_cast<int>(ms)) + " ms je Halbton", measureTone(s, c6, 2, 4, lumi::core_models::Slur::Slide));
    }
    row("Oud 60 Slide glatt 2 → 7", measureTone(oud, c6, 2, 7, lumi::core_models::Slur::Slide));
    kz::PluckPerformance guitar = performanceWithTable("classical_guitar", inst);
    guitar.sympatheticResonance = kz::SympatheticResonance::None;
    row("Gitarre 64 Slide 2 → 4", measureTone(guitar, 5, 2, 4, lumi::core_models::Slur::Slide));
    guitar.stringSet.fretless = true;
    row("Gitarre 64 Slide 2 → 4 bundlos", measureTone(guitar, 5, 2, 4, lumi::core_models::Slur::Slide));
}

// ---------------------------------------------------------------- LS3 (S253): ways to the compute time of the harp

namespace
{
#if defined(__x86_64__) || defined(_M_X64)
#if defined(__clang__) || defined(__GNUC__)
#define LS3_AVX2 __attribute__((target("avx2,fma")))
#else
#define LS3_AVX2
#endif
/// Way 4 as a probe: the mode step in float with FMA, eight modes per instruction (otherwise like `pluck/ModeStep.cpp`).
struct ModesFloat
{
    std::vector<float> zR, zI, ef, polR, polI, b0R, b0I, b1R, b1I, e;
    std::size_t N = 0, D = 0;
};
LS3_AVX2 void forwardFloat(ModesFloat& f, float* uf)
{
    const std::size_t N8 = f.N & ~std::size_t{7};
    std::size_t n = 0;
    for (; n < N8; n += 8)
    {
        const __m256 r0 = _mm256_loadu_ps(&f.zR[n]), i0 = _mm256_loadu_ps(&f.zI[n]), e = _mm256_loadu_ps(&f.ef[n]);
        const __m256 pR = _mm256_loadu_ps(&f.polR[n]), pI = _mm256_loadu_ps(&f.polI[n]);
        const __m256 r = _mm256_fmadd_ps(_mm256_loadu_ps(&f.b1R[n]), e, _mm256_fmsub_ps(r0, pR, _mm256_mul_ps(i0, pI)));
        const __m256 i = _mm256_fmadd_ps(_mm256_loadu_ps(&f.b1I[n]), e, _mm256_fmadd_ps(r0, pI, _mm256_mul_ps(i0, pR)));
        _mm256_storeu_ps(&f.zI[n], i);
        _mm256_storeu_ps(&f.zR[n], r);
    }
    for (; n < f.N; ++n)
    {
        const float r = f.zR[n] * f.polR[n] - f.zI[n] * f.polI[n] + f.b1R[n] * f.ef[n];
        f.zI[n] = f.zR[n] * f.polI[n] + f.zI[n] * f.polR[n] + f.b1I[n] * f.ef[n];
        f.zR[n] = r;
    }
    for (std::size_t d = 0; d < f.D; ++d)
    {
        const float* ed = &f.e[d * f.N];
        __m256 s = _mm256_setzero_ps();
        for (std::size_t m = 0; m < N8; m += 8) s = _mm256_fmadd_ps(_mm256_loadu_ps(ed + m), _mm256_loadu_ps(&f.zR[m]), s);
        alignas(32) float b[8];
        _mm256_store_ps(b, s);
        float sum = ((b[0] + b[1]) + (b[2] + b[3])) + ((b[4] + b[5]) + (b[6] + b[7]));
        for (std::size_t m = N8; m < f.N; ++m) sum += ed[m] * f.zR[m];
        uf[d] = sum;
    }
}
LS3_AVX2 void backwardFloat(ModesFloat& f, const float* force)
{
    const std::size_t N8 = f.N & ~std::size_t{7};
    std::size_t n = 0;
    for (; n < N8; n += 8)
    {
        __m256 e = _mm256_setzero_ps();
        for (std::size_t d = 0; d < f.D; ++d) e = _mm256_fmadd_ps(_mm256_loadu_ps(&f.e[d * f.N + n]), _mm256_set1_ps(force[d]), e);
        _mm256_storeu_ps(&f.ef[n], e);
        _mm256_storeu_ps(&f.zR[n], _mm256_fmadd_ps(_mm256_loadu_ps(&f.b0R[n]), e, _mm256_loadu_ps(&f.zR[n])));
        _mm256_storeu_ps(&f.zI[n], _mm256_fmadd_ps(_mm256_loadu_ps(&f.b0I[n]), e, _mm256_loadu_ps(&f.zI[n])));
    }
    for (; n < f.N; ++n)
    {
        float e = 0.0f;
        for (std::size_t d = 0; d < f.D; ++d) e += f.e[d * f.N + n] * force[d];
        f.ef[n] = e;
        f.zR[n] += f.b0R[n] * e;
        f.zI[n] += f.b0I[n] * e;
    }
}
#endif
}  // namespace

TEST_CASE("InstrumentModels LS3 measurement case: ways to the compute time of the harp (LUMIVIZ_LS3_MEASUREMENT)")
{
    // LS3 a (S253, Spielweisen_Konzept.md §4.2): at keys with sympathetic strings the harp computes at about 44 % of
    // real time, almost all of it in the coupling of the bridge points to the modes. Per way the tone against today:
    // - tone: the bridge forces of the core summed via the exact transfer of the modes (causal) at the first two
    //   listening points (the body always whole for the sound; the way changes only the coupling in the core); 3.75 s,
    //   key plucked at velocity level 0;
    // - distance: energy of the difference against the energy today in dB; loudness: momentary maximum (like the
    //   reference) against today; tail: level of the last second against today;
    // - compute time: the loop as in the program, one thread; ways 2 and 3 estimated from the share of the couplings
    //   that remain (the dense mode step skips no zeros): rigid + (today − rigid) · share.
    // Way 2: per bridge point only modes with |shape| ≥ t · largest shape there. Way 3: the sympathetic strings only at modes up to f_g.
    // Way 4: the mode step alone (D and N as at the key) in double as today against float with FMA, time per tick, and the
    // error of the modes in float oscillating freely (one impulse on all points, 3.75 s) against double. Without the
    // variable only a message.
    const char* target = std::getenv("LUMIVIZ_LS3_MEASUREMENT");
    if (target == nullptr || *target == '\0')
    {
        MESSAGE("LUMIVIZ_LS3_MEASUREMENT=<datei.md> computes the ways to the compute time of the harp (LS3 a)");
        return;
    }
    // S254 (LS3-2): plus guitar, lute, oud (there the open strings vibrate along) — `LUMIVIZ_LS3_ONLY=<name,…>` selects;
    // way 2 and way 4 only on the harp
    std::vector<std::string> names = {"concert_harp", "classical_guitar", "lute", "oud"};
    if (const char* only = std::getenv("LUMIVIZ_LS3_ONLY"); only != nullptr && *only != '\0')
    {
        names.clear();
        std::stringstream list(only);
        for (std::string n; std::getline(list, n, ',');)
            if (!n.empty()) names.push_back(n);
    }
    const std::map<std::string, std::vector<int>> keysPer = {{"concert_harp", {38, 45, 52, 64, 76}},
                                                               {"classical_guitar", {40, 45, 52, 59, 64, 71}},
                                                               {"lute", {43, 48, 55, 60, 67}},
                                                               {"oud", {41, 45, 50, 55, 60}}};
    const QJsonObject inst = roundTripInstruments();
    constexpr std::size_t kN = 192000;
    std::ofstream md(target, std::ios::binary);
    REQUIRE(md.good());
    md << "# LS3 — Wege zur Rechenzeit der Zupfinstrumente mit Mitschwingen\n\n"
          "> Geschrieben vom Testfall `InstrumentModels LS3 Messfall` (`LUMIVIZ_LS3_MEASUREMENT`), nicht von Hand. 3,75 s, Stufe 0, ein Thread. "
          "*Abstand* = Energie des Unterschieds gegen heute (dB); *Lautheit* = Momentary-Maximum gegen heute (LU); *Nachklang* = letzte Sekunde gegen heute "
          "(dB); *Schleife* = % der Echtzeit, bei Weg 2 und 3 geschätzt aus dem Anteil der Kopplungen.\n";
    for (const std::string& name : names)
    {
    CAPTURE(name);
    const lumi::body::Body body = loadBodyFile(name);
    const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
    const std::vector<lumi::body::ModeInBody> modes = lumi::loop::allModes(body);
    // S254 (LS3-2-2 a): "today" = all modes; "built" = the limit of the preset, measured (not estimated)
    kz::PluckPerformance performance = performanceWithTable(name, inst);
    const kz::PluckPerformance builtPerformance = performance;
    performance.sympatheticToHz = kz::kSympatheticAllHz;
    kz::PluckPerformance alone = performance;
    alone.sympatheticResonance = kz::SympatheticResonance::None;
    const kz::PluckCore core(performance), coreAlone(alone), coreBuilt(builtPerformance);
    const std::size_t places = std::min<std::size_t>(2, body.listeningPoints.size());
    const double s0 = 2.0;
    const std::size_t Q = kN / 2 + 1;

    // the transfer per bridge point and listening point (causal, like `smoothListeningPoint` with smooth = false), once
    // per point
    std::map<int, std::vector<std::vector<std::complex<double>>>> transfer;
    const auto H = [&](int point) -> const std::vector<std::vector<std::complex<double>>>& {
        auto present = transfer.find(point);
        if (present != transfer.end()) return present->second;
        std::vector<std::vector<std::complex<double>>> h(places, std::vector<std::complex<double>>(Q));
        lumi::core_models::parallelPer((Q + 2047) / 2048, [&](std::size_t block) {
            for (std::size_t q = block * 2048; q < std::min(Q, (block + 1) * 2048); ++q)
            {
                const std::complex<double> w(2.0 * std::numbers::pi * static_cast<double>(q) * kFs / static_cast<double>(kN), -s0);
                for (const lumi::body::ModeInBody& m : modes)
                {
                    const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
                    const std::complex<double> c = m.verticalAt(static_cast<std::size_t>(point)) * (-w * w) /
                                                   (wn * wn - w * w + std::complex<double>(0.0, 1.0) * m.lossFactor * wn * w);
                    for (std::size_t o = 0; o < places; ++o) h[o][q] += c * m.radiation[o];
                }
            }
        });
        return transfer.emplace(point, std::move(h)).first->second;
    };
    // the pressure at the listening points from all bridge forces
    const auto pressure = [&](const std::vector<lumi::core_models::BridgeForce>& forces) {
        std::vector<std::vector<std::complex<double>>> P(places, std::vector<std::complex<double>>(Q));
        std::vector<double> x(kN);
        std::vector<std::complex<double>> X(Q);
        for (const lumi::core_models::BridgeForce& k : forces)
        {
            const int point = lumi::loop::bridgePointOf(body, k.key);
            if (point < 0) continue;
            std::fill(x.begin(), x.end(), 0.0);
            for (std::size_t i = 0; i < std::min(kFrames, k.force.size()); ++i)
                x[i] = static_cast<double>(k.force[i]) * performance.outputReference * std::exp(-s0 * static_cast<double>(i) / kFs);
            lumi::core_models::fft().forward(x, X);
            const auto& h = H(point);
            for (std::size_t o = 0; o < places; ++o)
                for (std::size_t q = 0; q < Q; ++q) P[o][q] += X[q] * h[o][q];
        }
        std::vector<std::vector<double>> p(places, std::vector<double>(kN));
        for (std::size_t o = 0; o < places; ++o)
        {
            lumi::core_models::fft().backward(P[o], p[o]);
            for (std::size_t i = 0; i < kN; ++i) p[o][i] *= std::exp(s0 * static_cast<double>(i) / kFs);
            p[o].resize(kFrames);
        }
        return p;
    };
    const auto seconds = [](auto&& f) {
        const auto s = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
    };
    struct Run
    {
        std::vector<std::vector<double>> p;
        double loop = 0.0;
    };
    const auto compute = [&](const kz::PluckCore& k, std::shared_ptr<const lumi::core_models::Bridge> s, int note) {
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                         static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.bridge = std::move(s);
        Run l;
        std::vector<lumi::core_models::BridgeForce> forces;
        double best = 1e9;
        for (int m = 0; m < 2; ++m)
        {
            std::unique_ptr<lumi::core_models::BridgeCalculation> r = k.beginAtBridge(a);
            forces.clear();
            best = std::min(best, seconds([&] { r->advance(static_cast<lumi::core_models::Frames>(kFrames), forces); }));
        }
        l.loop = best;
        l.p = pressure(forces);
        return l;
    };
    const auto energy = [](const std::vector<std::vector<double>>& p, std::size_t from, std::size_t to) {
        double e = 0.0;
        for (const auto& k : p)
            for (std::size_t i = from; i < std::min(to, k.size()); ++i) e += k[i] * k[i];
        return e;
    };
    const auto distanceDb = [&](const Run& l, const Run& r) {
        double d = 0.0;
        for (std::size_t o = 0; o < places; ++o)
            for (std::size_t i = 0; i < kFrames; ++i) d += (l.p[o][i] - r.p[o][i]) * (l.p[o][i] - r.p[o][i]);
        return 10.0 * std::log10(d / energy(r.p, 0, kFrames) + 1e-300);
    };
    const auto tailDb = [&](const Run& l, const Run& r) {
        const auto from = static_cast<std::size_t>(2.75 * kFs);
        return 10.0 * std::log10(energy(l.p, from, kFrames) / energy(r.p, from, kFrames));
    };
    const auto number = [](double w, int positions = 1) {
        std::ostringstream o;
        o << std::fixed << std::setprecision(positions) << w;
        return o.str();
    };

    md << "\n## " << name << " (" << bridge->modes.size() << " Moden)\n\n"
          "| Taste | mitschwingend | Weg | Anteil der Kopplungen | Schleife % | Abstand dB | Lautheit LU | Nachklang dB |\n|---|---|---|---|---|---|---|---|\n";
    const auto percent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
    for (const int note : keysPer.at(name))
    {
        CAPTURE(note);
        const kz::PluckNote zn = kz::pluckNote(performance, note, -1, 0, 1 << 30, kFs);
        if (!zn.errorText.empty() || zn.strings.empty()) continue;
        const std::size_t free = kz::freeStrings(performance, note, -1).size();
        const Run today = compute(core, bridge, note);
        const Run starr = compute(coreAlone, nullptr, note);
        const double lToday = momentaryMaxLikeReference(today.p);
        const auto row = [&](const std::string& path, double share, double loop, const Run& l) {
            md << "| " << note << " | " << free << " | " << path << " | " << number(share, 3) << " | " << number(percent(loop)) << " | "
               << number(distanceDb(l, today)) << " | " << number(momentaryMaxLikeReference(l.p) - lToday, 2) << " | " << number(tailDb(l, today), 2) << " |\n";
            md.flush();
        };
        std::string freeKeys;
        for (const auto& f : kz::freeStrings(performance, note, -1)) freeKeys += (freeKeys.empty() ? "" : " ") + std::to_string(f.bridgeKey);
        md << "| " << note << " | " << free << " | heute (Stegpunkt " << zn.bridgeKey << "; frei an " << freeKeys << ") | 1.000 | "
           << number(percent(today.loop)) << " | – | – | – |\n";
        {
            const Run without = compute(coreAlone, bridge, note);
            row("ohne Mitschwingen", 0.0, without.loop, without);
        }
        if (builtPerformance.sympatheticToHz < kz::kSympatheticAllHz)
        {
            const Run built = compute(coreBuilt, bridge, note);
            row("gebaut: bis " + number(builtPerformance.sympatheticToHz / 1000.0, 0) + " kHz, Zeit gemessen", std::nan(""), built.loop, built);
        }
        // the couplings today: all points of the tone times all modes
        const auto pointsOfTone = [&](const lumi::core_models::Bridge& s) {
            std::vector<std::size_t> p;
            std::vector<int> keys = {zn.bridgeKey};
            for (const auto& f : kz::freeStrings(performance, note, -1)) keys.push_back(f.bridgeKey);
            for (std::size_t i = 0; i < s.points.size(); ++i)
                if (std::find(keys.begin(), keys.end(), s.points[i].key) != keys.end()) p.push_back(i);
            return p;
        };
        const std::vector<std::size_t> itsPoints = pointsOfTone(*bridge);
        const double all = static_cast<double>(itsPoints.size() * bridge->modes.size());
        // Way 2: thin shapes (only on the harp, LS3-2 a rejects it)
        for (const double t : {0.01, 0.03, 0.1})
        {
            if (name != "concert_harp") break;
            auto s = std::make_shared<lumi::core_models::Bridge>(*bridge);
            double stays = 0.0;
            for (const std::size_t i : itsPoints)
            {
                std::vector<double>& shape = s->points[i].shape;
                double largest = 0.0;
                for (const double w : shape) largest = std::max(largest, std::abs(w));
                for (double& w : shape)
                    if (std::abs(w) < t * largest) w = 0.0;
                    else stays += 1.0;
            }
            const double share = stays / all;
            const Run l = compute(core, s, note);
            row("2: |Form| ≥ " + number(t, 2) + " · größte", share, starr.loop + (today.loop - starr.loop) * share, l);
        }
        // Way 3: the sympathetic strings only at modes up to f_g; S254 in addition: strings in unison (or unison and
        // octaves) with the note at all modes — the key of the bridge point of a free string is its open tone
        enum class Full
        {
            None,
            Unison,
            Octaves
        };
        const auto path3 = [&](double fg, Full full, const std::string& pathName) {
            auto s = std::make_shared<lumi::core_models::Bridge>(*bridge);
            double stays = 0.0;
            for (const std::size_t i : itsPoints)
            {
                const int t = s->points[i].key;
                const bool whole = t == zn.bridgeKey || (full == Full::Unison && t == note) ||
                                  (full == Full::Octaves && (t - note) % 12 == 0);
                std::vector<double>& shape = s->points[i].shape;
                for (std::size_t m = 0; m < shape.size(); ++m)
                    if (!whole && s->modes[m].hz > fg) shape[m] = 0.0;
                    else stays += 1.0;
            }
            const double share = stays / all;
            const Run l = compute(core, s, note);
            row(pathName, share, starr.loop + (today.loop - starr.loop) * share, l);
        };
        for (const double fg : {1000.0, 2000.0, 3000.0, 4000.0}) path3(fg, Full::None, "3: mitschwingend bis " + number(fg / 1000.0, 0) + " kHz");
        path3(2000.0, Full::Unison, "3: bis 2 kHz, Einklang voll");
        path3(2000.0, Full::Octaves, "3: bis 2 kHz, Einklang und Oktaven voll");
    }
    }

#if defined(__x86_64__) || defined(_M_X64)
    // Way 4: the mode step alone, D and N as at key 64 of the harp
    if (std::find(names.begin(), names.end(), "concert_harp") != names.end())
    {
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile("concert_harp")));
        const auto seconds = [](auto&& f) {
            const auto s = std::chrono::steady_clock::now();
            f();
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
        };
        const auto number = [](double w, int positions = 1) {
            std::ostringstream o;
            o << std::fixed << std::setprecision(positions) << w;
            return o.str();
        };
        const auto percent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
        // D: two directions per bridge point (vertical, parallel), at key 64 nineteen points
        const std::size_t N = bridge->modes.size(), D = 38;
        const std::size_t bars = static_cast<std::size_t>(3.75 * kClockRate);
        std::vector<double> zR(N, 0.0), zI(N, 0.0), ef(N, 0.0), polR(N), polI(N), b0R(N), b0I(N), b1R(N), b1I(N), e(D * N), uf(D), force(D, 0.0);
        ModesFloat f;
        f.N = N;
        f.D = D;
        for (auto* v : {&f.zR, &f.zI, &f.ef, &f.polR, &f.polI, &f.b0R, &f.b0I, &f.b1R, &f.b1I}) v->assign(N, 0.0f);
        f.e.assign(D * N, 0.0f);
        const double dt = 1.0 / kClockRate;
        for (std::size_t n = 0; n < N; ++n)
        {
            const double w = 2.0 * std::numbers::pi * bridge->modes[n].hz, eta = std::max(1e-6, bridge->modes[n].loss);
            const std::complex<double> p = std::exp(std::complex<double>(-0.5 * eta * w, w * std::sqrt(std::max(0.0, 1.0 - 0.25 * eta * eta))) * dt);
            polR[n] = p.real(), polI[n] = p.imag();
            b0R[n] = b1R[n] = 0.5 * dt, b0I[n] = b1I[n] = 0.0;
            f.polR[n] = static_cast<float>(polR[n]), f.polI[n] = static_cast<float>(polI[n]);
            f.b0R[n] = f.b1R[n] = static_cast<float>(0.5 * dt);
        }
        const std::vector<std::size_t> itsPoints = [&] {
            std::vector<std::size_t> p;
            for (std::size_t i = 0; i < bridge->points.size() && p.size() < D; ++i) p.push_back(i);
            return p;
        }();
        for (std::size_t d = 0; d < D; ++d)
            for (std::size_t n = 0; n < N; ++n)
            {
                e[d * N + n] = bridge->points[itsPoints[d % itsPoints.size()]].shape[n];
                f.e[d * N + n] = static_cast<float>(e[d * N + n]);
            }
        const kz::ModeFields fields{zR.data(), zI.data(), ef.data(), polR.data(), polI.data(), b0R.data(), b0I.data(), b1R.data(), b1I.data(), e.data(), N, D};
        const kz::ModePath& path = kz::modePath();
        std::vector<float> ufF(D), forceF(D, 0.0f);
        double errorText = 0.0, signal = 0.0;
        const double tDouble = seconds([&] {
            for (std::size_t k = 0; k < bars; ++k)
            {
                for (std::size_t d = 0; d < D; ++d) force[d] = k == 0 ? 1.0 / static_cast<double>(d + 1) : 0.0;
                path.back(fields, force.data());
                path.before(fields, uf.data());
            }
        });
        const double tFloat = seconds([&] {
            for (std::size_t k = 0; k < bars; ++k)
            {
                for (std::size_t d = 0; d < D; ++d) forceF[d] = k == 0 ? 1.0f / static_cast<float>(d + 1) : 0.0f;
                backwardFloat(f, forceF.data());
                forwardFloat(f, ufF.data());
            }
        });
        // the error in float: both once more side by side, compared tick by tick
        std::fill(zR.begin(), zR.end(), 0.0), std::fill(zI.begin(), zI.end(), 0.0), std::fill(ef.begin(), ef.end(), 0.0);
        std::fill(f.zR.begin(), f.zR.end(), 0.0f), std::fill(f.zI.begin(), f.zI.end(), 0.0f), std::fill(f.ef.begin(), f.ef.end(), 0.0f);
        double errorLate = 0.0, signalLate = 0.0;
        for (std::size_t k = 0; k < bars; ++k)
        {
            for (std::size_t d = 0; d < D; ++d)
            {
                force[d] = k == 0 ? 1.0 / static_cast<double>(d + 1) : 0.0;
                forceF[d] = static_cast<float>(force[d]);
            }
            path.back(fields, force.data());
            path.before(fields, uf.data());
            backwardFloat(f, forceF.data());
            forwardFloat(f, ufF.data());
            for (std::size_t d = 0; d < D; ++d)
            {
                const double a = uf[d], b = static_cast<double>(ufF[d]);
                errorText += (a - b) * (a - b), signal += a * a;
                if (k > bars * 3 / 4) errorLate += (a - b) * (a - b), signalLate += a * a;
            }
        }
        md << "\n**Weg 4** (der Modenschritt allein, D " << D << ", N " << N << ", " << bars << " Takte bei " << number(kClockRate / 1000.0, 0)
           << " kHz, Weg heute `" << path.name << "`): double wie heute " << number(percent(tDouble)) << " %, float mit FMA " << number(percent(tFloat))
           << " % der Echtzeit; Fehler der Bewegung an den Punkten in float gegen double " << number(10.0 * std::log10(errorText / signal + 1e-300))
           << " dB über den Ton; im letzten Viertel Fehler gegen das Signal dort " << number(10.0 * std::log10(errorLate / signalLate + 1e-300))
           << " dB, das Signal dort " << number(10.0 * std::log10(signalLate / signal + 1e-300)) << " dB unter dem ganzen (Moden frei schwingend "
           << "nach einem Stoß, Pole aus Frequenz und Verlust, nicht die Felder des Kerns).\n";
    }
#endif
    MESSAGE("LS3: report to " << target);
}

TEST_CASE("InstrumentModels LS3-2 time: all modes against the limit of the preset — alternating (LUMIVIZ_LS3_TIME)")
{
    // S254 (LS3-2 a, tipping point: if the build saves less than 20 % of the loop, c applies): the loop as in the
    // program on one thread, per key "today" (all modes) and "built" (limit of the preset) alternating
    // `LUMIVIZ_LS3_TIME` times (default 7) — so the heat hits both alike; reported are the smallest and the median in %
    // of real time. Without the variable only a message.
    const char* round = std::getenv("LUMIVIZ_LS3_TIME");
    if (round == nullptr || *round == '\0')
    {
        MESSAGE("LUMIVIZ_LS3_TIME=<runs per way> measures the saving of LS3-2 a (harp, lute, oud)");
        return;
    }
    const int runs = std::max(1, std::atoi(round));
    const QJsonObject inst = roundTripInstruments();
    const std::vector<std::pair<std::string, int>> keys = {{"concert_harp", 45}, {"concert_harp", 64}, {"lute", 55}, {"lute", 67}, {"oud", 45}, {"oud", 60}};
    const auto percent = [](double s) { return 100.0 * s / (static_cast<double>(kFrames) / kFs); };
    for (const auto& [name, note] : keys)
    {
        CAPTURE(name);
        CAPTURE(note);
        const auto bridge = std::make_shared<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(loadBodyFile(name)));
        const kz::PluckPerformance builtPerformance = performanceWithTable(name, inst);
        kz::PluckPerformance todayPerformance = builtPerformance;
        todayPerformance.sympatheticToHz = kz::kSympatheticAllHz;
        const kz::PluckCore today(todayPerformance), built(builtPerformance);
        lumi::core_models::ToneJob a = lumi::core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, static_cast<lumi::core_models::Frames>(kFrames),
                                                         static_cast<lumi::core_models::Frames>(kFrames), kFs);
        a.bridge = bridge;
        const auto time = [&](const kz::PluckCore& k) {
            std::vector<lumi::core_models::BridgeForce> forces;
            std::unique_ptr<lumi::core_models::BridgeCalculation> r = k.beginAtBridge(a);
            const auto s = std::chrono::steady_clock::now();
            r->advance(static_cast<lumi::core_models::Frames>(kFrames), forces);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
        };
        std::vector<double> th, tg;
        for (int i = 0; i < runs; ++i)
        {
            th.push_back(time(today));
            tg.push_back(time(built));
        }
        std::sort(th.begin(), th.end());
        std::sort(tg.begin(), tg.end());
        const double mh = th[th.size() / 2], mg = tg[tg.size() / 2];
        MESSAGE("LS3-2 time " << name << " " << note << " to " << builtPerformance.sympatheticToHz << " Hz: today min " << percent(th.front())
                              << " % median " << percent(mh) << " %; built min " << percent(tg.front()) << " % median " << percent(mg)
                              << " %; saving min " << 100.0 * (1.0 - tg.front() / th.front()) << " %, median " << 100.0 * (1.0 - mg / mh) << " %");
    }
}
