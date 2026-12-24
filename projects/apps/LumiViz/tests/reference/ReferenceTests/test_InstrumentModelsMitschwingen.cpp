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

double energie(const std::vector<float>& x, std::size_t ab = 0)
{
    double e = 0.0;
    for (std::size_t i = ab; i < x.size(); ++i) e += static_cast<double>(x[i]) * x[i];
    return e;
}

/// Der Koerper des Steinway D, einmal gelesen.
const SympatheticBody& steinway()
{
    static const SympatheticBody k = [] {
        const std::shared_ptr<const lumi::loop::SoundboardInSound> boden = lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d"));
        REQUIRE(boden != nullptr);
        return lumi::loop::sympatheticBodyFrom(*boden);
    }();
    return k;
}

const SympatheticResonance& modell()
{
    static const SympatheticResonance m(defaultHammerString(), kDefaultUndampedFrom, steinway());
    return m;
}

/// Das Szenario des Vergleichs mit dem Prototyp (S302): an, los, gehalten bis (ms), Taste, Lautstaerke; Pedal 0–2000 ms.
struct Szenario
{
    std::vector<SympatheticSource> quellen;
    OpenStrings offen = OpenStrings(88);
    std::int64_t laenge = 0;
};

const Szenario& vierNoten()
{
    static const Szenario s = [] {
        struct N
        {
            double an, los, bis;
            int taste;
            double laut;
        };
        const std::vector<N> noten = {{0, 600, 2000, 48, 0.5}, {0, 600, 2000, 64, 0.5}, {500, 900, 2000, 67, 0.6}, {2500, 3000, 3000, 72, 0.5}};
        const HammerString& saite = defaultHammerString();
        Szenario z;
        for (const N& n : noten)
        {
            HammerStrike a;
            a.key = n.taste;
            a.hz = 440.0 * std::exp2((n.taste - 69) / 12.0);
            a.velocityLevel = velocityLevelOf(n.laut);
            a.hold = std::max<std::int64_t>(1, std::llround(std::round(n.bis - n.an) / 1000.0 * kRate));
            a.damped = n.taste < kDefaultUndampedFrom;
            a.rate = kRate;
            const std::int64_t frames = a.hold + hammerTail(saite, a, 30LL * kRate);
            std::vector<float> kraft;
            computeHammerTone(saite, a, kraft, frames);
            for (float& v : kraft) v *= static_cast<float>(kHammerForceReference);
            SympatheticSource q;
            q.key = n.taste;
            q.start = std::llround(n.an / 1000.0 * kR);
            q.force = resample(kraft, 1, kRate, kR);
            z.laenge = std::max<std::int64_t>(z.laenge, q.start + static_cast<std::int64_t>(q.force.size()));
            z.quellen.push_back(std::move(q));
        }
        for (int j = 0; j < 88; ++j)
        {
            if (21 + j >= kDefaultUndampedFrom) continue;
            std::vector<OpenStretch> roh{{0, 2 * kR}};
            for (const N& n : noten)
                if (n.taste == 21 + j) roh.push_back({std::llround(n.an / 1000.0 * kR), std::llround(n.los / 1000.0 * kR)});
            std::sort(roh.begin(), roh.end(), [](const OpenStretch& a, const OpenStretch& b) { return a.from < b.from; });
            for (const OpenStretch& x : roh)
                if (!z.offen[static_cast<std::size_t>(j)].empty() && x.from <= z.offen[static_cast<std::size_t>(j)].back().to)
                    z.offen[static_cast<std::size_t>(j)].back().to = std::max(z.offen[static_cast<std::size_t>(j)].back().to, x.to);
                else
                    z.offen[static_cast<std::size_t>(j)].push_back(x);
        }
        z.laenge += 4 * kR;
        return z;
    }();
    return s;
}

/// Die Strecken ab `a`, bei 0 abgeschnitten.
OpenStrings ab(const OpenStrings& offen, std::int64_t a)
{
    OpenStrings r(offen.size());
    for (std::size_t j = 0; j < offen.size(); ++j)
        for (const OpenStretch& s : offen[j])
            if (s.to > a) r[j].push_back({std::max<std::int64_t>(0, s.from - a), s.to - a});
    return r;
}

}  // namespace

TEST_CASE("InstrumentModels 31e-2 Mitschwingen: Pegel und Kopplung gegen den Prototyp (MS2 a)")
{
    const SympatheticResonance& m = modell();
    CHECK(m.rate() == kR);
    CHECK(m.bodyModes() == 210);    // Prototyp: 210 Koerpermoden bis 2 kHz
    CHECK(m.stringModes() == 2023);    // … und 2023 Saitenmoden
    REQUIRE(m.coupling().size() == 1143);
    const auto ueber = std::count_if(m.coupling().begin(), m.coupling().end(),
                                     [](const SympatheticCoupling& k) { return k.bridgeLoss > k.curveLoss; });
    CHECK(static_cast<double>(ueber) / 1143.0 == doctest::Approx(0.20).epsilon(0.02));
    for (const SympatheticCoupling& k : m.coupling())
        if (k.key == 57 && k.partial == 1)
        {
            CHECK(k.bridgeLoss == doctest::Approx(1.824).epsilon(0.002));
            CHECK(k.curveLoss == doctest::Approx(1.726).epsilon(0.002));
            CHECK(k.factor == doctest::Approx(1.726 / 1.824).epsilon(0.003));
        }

    const Szenario& s = vierNoten();
    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<float> mit = m.compute(s.quellen, s.offen, s.laenge);
    const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const std::vector<float> trocken = m.throughBody(s.quellen, s.laenge);
    const double db = 10.0 * std::log10(energie(mit) / energie(trocken));
    MESSAGE("Mitschwingen gegen die Kraefte durch den Koerper: " << db << " dB (Prototyp −8,1 dB); "
                                                                  << static_cast<double>(mit.size() / 2) / kR << " s Klang in " << sekunden << " s");
    CHECK(db == doctest::Approx(-8.1).epsilon(0.05));  // ±0,4 dB: Daempfer auf den Takt statt im Raster, Umsetzer
}

TEST_CASE("InstrumentModels 31e-2 Mitschwingen: Fenster summieren sich zum Ganzen (MS1 a)")
{
    const SympatheticResonance& m = modell();
    const Szenario& s = vierNoten();
    // am Stueck bis es still ist (die Fenster rechnen bis zu ihrer Reichweite)
    const std::vector<float> ganz = m.compute(s.quellen, s.offen, s.laenge + 30 * kR);
    REQUIRE(!ganz.empty());
    // drei Fenster, die Grenzen nicht auf dem Pedal: jedes nur mit den Strecken seiner Reichweite
    const std::vector<std::int64_t> grenzen = {0, 7 * kR / 10, 12000, 15000};
    std::vector<float> summe(ganz.size() + 2 * static_cast<std::size_t>(kR), 0.0f);
    for (std::size_t w = 0; w < grenzen.size(); ++w)
    {
        const std::int64_t a = grenzen[w];
        const std::int64_t b = w + 1 < grenzen.size() ? grenzen[w + 1] : std::numeric_limits<std::int64_t>::max();
        std::vector<SympatheticSource> teil;
        std::int64_t kraftEnde = 0;
        for (const SympatheticSource& q : s.quellen)
        {
            const std::int64_t von = std::max(a, q.start), bis = std::min(b, q.start + static_cast<std::int64_t>(q.force.size()));
            if (bis <= von) continue;
            SympatheticSource t{q.key, von - a, std::vector<float>(q.force.begin() + (von - q.start), q.force.begin() + (bis - q.start))};
            kraftEnde = std::max(kraftEnde, bis - a);
            teil.push_back(std::move(t));
        }
        if (teil.empty()) continue;
        const OpenStrings relativ = ab(s.offen, a);
        const SympatheticReach r = m.reach(relativ, kraftEnde);
        // nur die Strecken der Reichweite, je Saite nur, bis sie still ist
        OpenStrings knapp(88);
        std::int64_t spaeteste = 0;
        for (std::size_t i = 0; i < r.keys.size(); ++i)
        {
            spaeteste = std::max(spaeteste, r.to[i]);
            for (const OpenStretch& x : relativ[static_cast<std::size_t>(r.keys[i] - 21)])
                if (x.from < r.to[i]) knapp[static_cast<std::size_t>(r.keys[i] - 21)].push_back({x.from, std::min(x.to, r.to[i])});
        }
        const std::vector<float> fenster = m.compute(teil, knapp, r.end);
        MESSAGE("Fenster " << w << ": " << teil.size() << " Kraefte, " << r.keys.size() << " Saiten mit Daempfer bis "
                           << static_cast<double>(spaeteste) / kR << " s, reicht " << static_cast<double>(r.end) / kR << " s, gerechnet "
                           << static_cast<double>(fenster.size() / 2) / kR << " s");
        for (std::size_t i = 0; i < fenster.size() && 2 * static_cast<std::size_t>(a) + i < summe.size(); ++i)
            summe[2 * static_cast<std::size_t>(a) + i] += fenster[i];
    }
    double fehler = 0.0;
    for (std::size_t i = 0; i < summe.size(); ++i)
    {
        const double d = static_cast<double>(summe[i]) - (i < ganz.size() ? ganz[i] : 0.0f);
        fehler += d * d;
    }
    const double db = 10.0 * std::log10(fehler / energie(ganz) + 1e-30);
    MESSAGE("Summe der Fenster gegen das Ganze: " << db << " dB");
    CHECK(db < -80.0);
}

TEST_CASE("InstrumentModels S306 Mitschwingen mit halbem Pedal: die Saiten klingen je Stufe schneller aus (HP7-4 a)")
{
    const SympatheticResonance& m = modell();
    // ein kurzer Stoss an C3, alle anderen Saiten 6 s auf einer Stufe
    SympatheticSource q{48, 0, vierNoten().quellen.front().force};
    q.force.resize(static_cast<std::size_t>(kR / 2));
    const auto mitStufe = [&](int stufe) {
        OpenStrings offen(88);
        for (int j = 0; j < kDefaultUndampedFrom - 21; ++j)
            if (stufe > 0) offen[static_cast<std::size_t>(j)] = {{0, 6 * kR, stufe}};
        return offen;
    };
    const auto spaet = [&](int stufe) {  // die Energie ab 2 s gegen die der ersten halben Sekunde, dB
        const std::vector<float> x = m.compute({q}, mitStufe(stufe), 4 * kR, 200.0);
        const std::vector<float> vorn(x.begin(), x.begin() + kR);
        return 10.0 * std::log10((energie(x, 4 * static_cast<std::size_t>(kR)) + 1e-30) / energie(vorn));
    };
    double vorige = -1e9;
    std::int64_t vorigeWeite = 0;
    for (const int stufe : {2, 8, 12, 16})
    {
        CAPTURE(stufe);
        const double db = spaet(stufe);
        // je Saite mit Daempfer (`ende` tragen die Saiten ohne Daempfer, die auf keiner Stufe anders klingen)
        const std::vector<std::int64_t> bis = m.reach(mitStufe(stufe), kR / 2).to;
        REQUIRE_FALSE(bis.empty());
        const std::int64_t weite = *std::max_element(bis.begin(), bis.end());
        MESSAGE("Stufe " << stufe << ": ab 2 s " << db << " dB, reicht " << static_cast<double>(weite) / kR << " s");
        CHECK(db > vorige + 1.0);
        CHECK(weite > vorigeWeite);
        vorige = db;
        vorigeWeite = weite;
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
    lumi::loop::SympatheticWindow zurueck;
    REQUIRE(lumi::loop::parseSympatheticSound(name, zurueck));
    CHECK(zurueck == f);
    CHECK_FALSE(lumi::loop::parseSympatheticSound(QStringLiteral("mit:1|probe|100|O60:0-10s17"), zurueck));
}

TEST_CASE("InstrumentModels 31e-2 Mitschwingen: linear, ohne Kraft still, ohne Stegpunkt keine Kopplung")
{
    const SympatheticResonance& m = modell();
    const Szenario& s = vierNoten();
    std::vector<SympatheticSource> doppelt = s.quellen;
    for (SympatheticSource& q : doppelt)
        for (float& v : q.force) v *= 2.0f;
    const std::vector<float> einfach = m.compute(s.quellen, s.offen, 3 * kR);
    const std::vector<float> zwei = m.compute(doppelt, s.offen, 3 * kR);
    REQUIRE(einfach.size() == zwei.size());
    bool gleich = true;
    for (std::size_t i = 0; i < einfach.size(); ++i) gleich = gleich && zwei[i] == 2.0f * einfach[i];
    CHECK(gleich);

    CHECK(m.compute({}, s.offen, kR).empty());

    // ein Koerper ohne Stegpunkt an Taste 60: eine Kraft dort regt nichts an
    SympatheticBody ohne = steinway();
    const auto ort = std::find(ohne.bridgeKeys.begin(), ohne.bridgeKeys.end(), 60);
    REQUIRE(ort != ohne.bridgeKeys.end());
    *ort = 200;  // keine Taste
    const SympatheticResonance m2(defaultHammerString(), kDefaultUndampedFrom, ohne);
    SympatheticSource q{60, 0, std::vector<float>(kR / 10, 1.0f)};
    const std::vector<float> still = m2.compute({q}, s.offen, kR);
    CHECK(energie(still) == 0.0);
}
