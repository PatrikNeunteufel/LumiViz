/**
 ****************************************************************************************
 * @file   test_InstrumentModelsMitschwingen.cpp
 * @brief  Kern `hammerString`, Stufe 31e-2: das Mitschwingen der ungedaempften Saiten ueber den Koerper
 *         (docs/audio/Spielweisen_Konzept.md §4.1, UF8 a, UF9 a, MS1 a, MS2 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Engine; der Koerper ist der Steinway D (`lib:steinway_d`, vom Arbeitsordner aus gelesen).
 *
 * - Pegel gegen den Prototyp (`proben/2026-12-21_S302_mitschwingen_probe.cpp`, Aufruf `probe <ordner> 4 8 2000 - kappe` an
 *   vier Noten mit Pedal 0–2 s, S302): das Mitschwingen −8,1 dB gegen die Kraefte durch den Koerper bis 2 kHz; die Kopplung
 *   je Teilton (1143 Teiltoene, 20 % ueber dem Verlust der Kurven, Taste 57 1,824 gegen 1,726 1/s).
 * - Exakt in Fenstern (MS1 a): die Antworten auf die Kraefte je Zeitabschnitt summieren sich zum Ganzen, auch wenn jedes
 *   Fenster nur die Strecken seiner `reichweite` kennt.
 * - Linear: doppelte Kraft gibt Bit fuer Bit den doppelten Druck.
 * - Halb getreten (S306, HP7-4 a): die Saiten klingen schneller aus als frei, langsamer als zu, und kein Fenster endet zu frueh.
 * - Ohne Kraft kein Druck; eine Taste ohne Stegpunkt regt nichts an.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/hammer/SympatheticResonance.hpp"
#include "loop/Soundboard.hpp"
#include "loop/SympatheticResonance.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;
constexpr int kR = kSympatheticRate;

double energy(const std::vector<float>& x, std::size_t ab = 0)
{
    double e = 0.0;
    for (std::size_t i = ab; i < x.size(); ++i) e += static_cast<double>(x[i]) * x[i];
    return e;
}

/// Der Koerper des Steinway D, einmal gelesen.
const SympatheticBody& steinway()
{
    static const SympatheticBody k = [] {
        const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d"));
        REQUIRE(noiseFloor != nullptr);
        return lumi::loop::sympatheticBodyFrom(*noiseFloor);
    }();
    return k;
}

const SympatheticResonance& model()
{
    static const SympatheticResonance m(defaultHammerString(), kDefaultUndampedFrom, steinway());
    return m;
}

/// Das Szenario des Vergleichs mit dem Prototyp (S302): an, los, gehalten bis (ms), Taste, Lautstaerke; Pedal 0–2000 ms.
struct Scenario
{
    std::vector<SympatheticSource> sources;
    OpenStrings open = OpenStrings(88);
    std::int64_t length = 0;
};

const Scenario& fourNotes()
{
    static const Scenario s = [] {
        struct N
        {
            double an, los, to;
            int key;
            double loudness;
        };
        const std::vector<N> notes = {{0, 600, 2000, 48, 0.5}, {0, 600, 2000, 64, 0.5}, {500, 900, 2000, 67, 0.6}, {2500, 3000, 3000, 72, 0.5}};
        const HammerString& stringIndex = defaultHammerString();
        Scenario z;
        for (const N& n : notes)
        {
            HammerStrike a;
            a.key = n.key;
            a.hz = 440.0 * std::exp2((n.key - 69) / 12.0);
            a.velocityLevel = velocityLevelOf(n.loudness);
            a.hold = std::max<std::int64_t>(1, std::llround(std::round(n.to - n.an) / 1000.0 * kRate));
            a.damped = n.key < kDefaultUndampedFrom;
            a.rate = kRate;
            const std::int64_t frames = a.hold + hammerTail(stringIndex, a, 30LL * kRate);
            std::vector<float> force;
            computeHammerTone(stringIndex, a, force, frames);
            for (float& v : force) v *= static_cast<float>(kHammerForceReference);
            SympatheticSource q;
            q.key = n.key;
            q.start = std::llround(n.an / 1000.0 * kR);
            q.force = resample(force, 1, kRate, kR);
            z.length = std::max<std::int64_t>(z.length, q.start + static_cast<std::int64_t>(q.force.size()));
            z.sources.push_back(std::move(q));
        }
        for (int j = 0; j < 88; ++j)
        {
            if (21 + j >= kDefaultUndampedFrom) continue;
            std::vector<OpenStretch> raw{{0, 2 * kR}};
            for (const N& n : notes)
                if (n.key == 21 + j) raw.push_back({std::llround(n.an / 1000.0 * kR), std::llround(n.los / 1000.0 * kR)});
            std::sort(raw.begin(), raw.end(), [](const OpenStretch& a, const OpenStretch& b) { return a.from < b.from; });
            for (const OpenStretch& x : raw)
                if (!z.open[static_cast<std::size_t>(j)].empty() && x.from <= z.open[static_cast<std::size_t>(j)].back().to)
                    z.open[static_cast<std::size_t>(j)].back().to = std::max(z.open[static_cast<std::size_t>(j)].back().to, x.to);
                else
                    z.open[static_cast<std::size_t>(j)].push_back(x);
        }
        z.length += 4 * kR;
        return z;
    }();
    return s;
}

/// Die Strecken ab `a`, bei 0 abgeschnitten.
OpenStrings ab(const OpenStrings& open, std::int64_t a)
{
    OpenStrings r(open.size());
    for (std::size_t j = 0; j < open.size(); ++j)
        for (const OpenStretch& s : open[j])
            if (s.to > a) r[j].push_back({std::max<std::int64_t>(0, s.from - a), s.to - a});
    return r;
}

}  // namespace

TEST_CASE("InstrumentModels 31e-2 sympathetic resonance: level and coupling against the prototype (MS2 a)")
{
    const SympatheticResonance& m = model();
    CHECK(m.rate() == kR);
    CHECK(m.bodyModes() == 210);    // Prototyp: 210 Koerpermoden bis 2 kHz
    CHECK(m.stringModes() == 2023);    // … und 2023 Saitenmoden
    REQUIRE(m.coupling().size() == 1143);
    const auto oversampling = std::count_if(m.coupling().begin(), m.coupling().end(),
                                     [](const SympatheticCoupling& k) { return k.bridgeLoss > k.curveLoss; });
    CHECK(static_cast<double>(oversampling) / 1143.0 == doctest::Approx(0.20).epsilon(0.02));
    for (const SympatheticCoupling& k : m.coupling())
        if (k.key == 57 && k.partial == 1)
        {
            CHECK(k.bridgeLoss == doctest::Approx(1.824).epsilon(0.002));
            CHECK(k.curveLoss == doctest::Approx(1.726).epsilon(0.002));
            CHECK(k.factor == doctest::Approx(1.726 / 1.824).epsilon(0.003));
        }

    const Scenario& s = fourNotes();
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<float> with = m.compute(s.sources, s.open, s.length);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const std::vector<float> dry = m.throughBody(s.sources, s.length);
    const double db = 10.0 * std::log10(energy(with) / energy(dry));
    MESSAGE("Sympathetic resonance against the forces through the body: " << db << " dB (prototype −8.1 dB); "
                                                                  << static_cast<double>(with.size() / 2) / kR << " s of sound in " << seconds << " s");
    CHECK(db == doctest::Approx(-8.1).epsilon(0.05));  // ±0,4 dB: Daempfer auf den Takt statt im Raster, Umsetzer
}

TEST_CASE("InstrumentModels 31e-2 sympathetic resonance: windows add up to the whole (MS1 a)")
{
    const SympatheticResonance& m = model();
    const Scenario& s = fourNotes();
    // am Stueck bis es still ist (die Fenster rechnen bis zu ihrer Reichweite)
    const std::vector<float> whole = m.compute(s.sources, s.open, s.length + 30 * kR);
    REQUIRE(!whole.empty());
    // drei Fenster, die Grenzen nicht auf dem Pedal: jedes nur mit den Strecken seiner Reichweite
    const std::vector<std::int64_t> limits = {0, 7 * kR / 10, 12000, 15000};
    std::vector<float> sum(whole.size() + 2 * static_cast<std::size_t>(kR), 0.0f);
    for (std::size_t w = 0; w < limits.size(); ++w)
    {
        const std::int64_t a = limits[w];
        const std::int64_t b = w + 1 < limits.size() ? limits[w + 1] : std::numeric_limits<std::int64_t>::max();
        std::vector<SympatheticSource> part;
        std::int64_t forceEnd = 0;
        for (const SympatheticSource& q : s.sources)
        {
            const std::int64_t from = std::max(a, q.start), to = std::min(b, q.start + static_cast<std::int64_t>(q.force.size()));
            if (to <= from) continue;
            SympatheticSource t{q.key, from - a, std::vector<float>(q.force.begin() + (from - q.start), q.force.begin() + (to - q.start))};
            forceEnd = std::max(forceEnd, to - a);
            part.push_back(std::move(t));
        }
        if (part.empty()) continue;
        const OpenStrings relative = ab(s.open, a);
        const SympatheticReach r = m.reach(relative, forceEnd);
        // nur die Strecken der Reichweite, je Saite nur, bis sie still ist
        OpenStrings tight(88);
        std::int64_t latest = 0;
        for (std::size_t i = 0; i < r.keys.size(); ++i)
        {
            latest = std::max(latest, r.to[i]);
            for (const OpenStretch& x : relative[static_cast<std::size_t>(r.keys[i] - 21)])
                if (x.from < r.to[i]) tight[static_cast<std::size_t>(r.keys[i] - 21)].push_back({x.from, std::min(x.to, r.to[i])});
        }
        const std::vector<float> window = m.compute(part, tight, r.end);
        MESSAGE("Window " << w << ": " << part.size() << " forces, " << r.keys.size() << " strings with dampers up to "
                           << static_cast<double>(latest) / kR << " s, reaches " << static_cast<double>(r.end) / kR << " s, computed "
                           << static_cast<double>(window.size() / 2) / kR << " s");
        for (std::size_t i = 0; i < window.size() && 2 * static_cast<std::size_t>(a) + i < sum.size(); ++i)
            sum[2 * static_cast<std::size_t>(a) + i] += window[i];
    }
    double errorText = 0.0;
    for (std::size_t i = 0; i < sum.size(); ++i)
    {
        const double d = static_cast<double>(sum[i]) - (i < whole.size() ? whole[i] : 0.0f);
        errorText += d * d;
    }
    const double db = 10.0 * std::log10(errorText / energy(whole) + 1e-30);
    MESSAGE("Sum of the windows against the whole: " << db << " dB");
    CHECK(db < -80.0);
}

TEST_CASE("InstrumentModels S306 sympathetic resonance with half pedal: the strings die away faster per step (HP7-4 a)")
{
    const SympatheticResonance& m = model();
    // ein kurzer Stoss an C3, alle anderen Saiten 6 s auf einer Stufe
    SympatheticSource q{48, 0, fourNotes().sources.front().force};
    q.force.resize(static_cast<std::size_t>(kR / 2));
    const auto withVelocityLevel = [&](int velocityLevel) {
        OpenStrings open(88);
        for (int j = 0; j < kDefaultUndampedFrom - 21; ++j)
            if (velocityLevel > 0) open[static_cast<std::size_t>(j)] = {{0, 6 * kR, velocityLevel}};
        return open;
    };
    const auto late = [&](int velocityLevel) {  // die Energie ab 2 s gegen die der ersten halben Sekunde, dB
        const std::vector<float> x = m.compute({q}, withVelocityLevel(velocityLevel), 4 * kR, 200.0);
        const std::vector<float> front(x.begin(), x.begin() + kR);
        return 10.0 * std::log10((energy(x, 4 * static_cast<std::size_t>(kR)) + 1e-30) / energy(front));
    };
    double previous = -1e9;
    std::int64_t previousExtent = 0;
    for (const int velocityLevel : {2, 8, 12, 16})
    {
        CAPTURE(velocityLevel);
        const double db = late(velocityLevel);
        // je Saite mit Daempfer (`ende` tragen die Saiten ohne Daempfer, die auf keiner Stufe anders klingen)
        const std::vector<std::int64_t> to = m.reach(withVelocityLevel(velocityLevel), kR / 2).to;
        REQUIRE_FALSE(to.empty());
        const std::int64_t extent = *std::max_element(to.begin(), to.end());
        MESSAGE("Step " << velocityLevel << ": from 2 s " << db << " dB, reaches " << static_cast<double>(extent) / kR << " s");
        CHECK(db > previous + 1.0);
        CHECK(extent > previousExtent);
        previous = db;
        previousExtent = extent;
    }
    // die Stufe steht nur in den Strecken: ohne Angabe ist eine frei
    CHECK(OpenStretch{0, 10} == OpenStretch{0, 10, kDamperSteps});
    // der Name eines Fensters traegt die Stufe nur halb getreten
    lumi::loop::SympatheticWindow f;
    f.instrument = QStringLiteral("probe");
    f.end = 100;
    f.tones = {{QStringLiteral("inst:probe:60:500"), 0, 50, 1.0}};
    f.open = {{60, {{0, 10}, {10, 40, 8}}}};
    const QString name = lumi::loop::sympatheticSound(f);
    CHECK(name.endsWith(QStringLiteral("|O60:0-10,10-40s8")));
    lumi::loop::SympatheticWindow back;
    REQUIRE(lumi::loop::parseSympatheticSound(name, back));
    CHECK(back == f);
    CHECK_FALSE(lumi::loop::parseSympatheticSound(QStringLiteral("mit:1|probe|100|O60:0-10s17"), back));
}

TEST_CASE("InstrumentModels 31e-2 sympathetic resonance: linear; silent without force; no coupling without a bridge point")
{
    const SympatheticResonance& m = model();
    const Scenario& s = fourNotes();
    std::vector<SympatheticSource> doubled = s.sources;
    for (SympatheticSource& q : doubled)
        for (float& v : q.force) v *= 2.0f;
    const std::vector<float> simple = m.compute(s.sources, s.open, 3 * kR);
    const std::vector<float> two = m.compute(doubled, s.open, 3 * kR);
    REQUIRE(simple.size() == two.size());
    bool same = true;
    for (std::size_t i = 0; i < simple.size(); ++i) same = same && two[i] == 2.0f * simple[i];
    CHECK(same);

    CHECK(m.compute({}, s.open, kR).empty());

    // ein Koerper ohne Stegpunkt an Taste 60: eine Kraft dort regt nichts an
    SympatheticBody without = steinway();
    const auto place = std::find(without.bridgeKeys.begin(), without.bridgeKeys.end(), 60);
    REQUIRE(place != without.bridgeKeys.end());
    *place = 200;  // keine Taste
    const SympatheticResonance m2(defaultHammerString(), kDefaultUndampedFrom, without);
    SympatheticSource q{60, 0, std::vector<float>(kR / 10, 1.0f)};
    const std::vector<float> still = m2.compute({q}, s.open, kR);
    CHECK(energy(still) == 0.0);
}
