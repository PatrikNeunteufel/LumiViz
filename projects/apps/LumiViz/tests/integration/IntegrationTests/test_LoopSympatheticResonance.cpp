/**
 ****************************************************************************************
 * @file   test_LoopMitschwingen.cpp
 * @brief  Loop, Stufe 31e-2: das Mitschwingen des Fluegels als Klang je Pedalfenster in Planung, Tonspeicher und Rechenkern
 *         (docs/audio/Spielweisen_Konzept.md §4.1, UF8 a, MS1 a, MS2 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Engine; die Instrumente aus `asset/loop/instruments` (die Test-Exe aus dem Projekt-Root starten).
 *
 * - Der Name eines Fensters hin und zurueck.
 * - Die Planung: je Treten des Sustain-Pedals ein Fenster, dieselben Namen in `klangNamen` und `plane`, eine Stimme, die
 *   sich nicht schneidet, ihr Schlag auf dem Raster; die Toene bleiben, wie sie waren.
 * - Ein Instrument ohne Koerper (Upright) oder ohne Kern plant keine Fenster.
 * - Die Summe der Fensterklaenge gleicht einem Fenster ueber alles (MS1 a: exakt trotz Fenstern), bei 48 kHz.
 * - Die Tempo-Spur: die Fenster folgen `Loop::zeitachse()`.
 * - Messfall `LUMIVIZ_MITSCHWINGEN_MESSUNG=<datei.md>` am `nocturne_demo` (nur Zahlen): Rechenzeit je Sekunde Klang,
 *   Speicher, Zeit bis zum ersten Ton, Pegel, wie viele Fenster eine Bearbeitung neu rechnet. `LUMIVIZ_MITSCHWINGEN_LOOP`
 *   nimmt einen anderen Loop, `LUMIVIZ_MITSCHWINGEN_THREADS` (Vorgabe 4) die Threads.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/hammer/HammerCore.hpp"
#include "loop/Info.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"

#include "LoopWithoutEngine.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <thread>
#include <vector>

using namespace lumi::loop;
namespace km = lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;
constexpr int kR = km::kSympatheticRate;

struct MitApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Zwei Takte (32 Schritte zu 125 ms) des Instruments mit diesen Noten; Sustain getreten in den Schritten 0–6 und 8–14.
Loop klavierLoop(const QString& instrument, std::vector<Note> noten)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = 2;
    m.instrument = instrument;
    m.notes = std::move(noten);
    std::vector<LanePoint> pedal = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}, {8.0, 0.0}, {8.0, 1.0}, {14.0, 1.0}, {14.0, 0.0}};
    m.timeLanes.from(ControlLane::Sustain) = pedal;
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    return loop;
}

std::vector<Note> akkorde()
{
    return {Note{0, 4, 48, 0.6}, Note{0, 4, 64, 0.5}, Note{2, 3, 67, 0.7}, Note{9, 2, 72, 0.5}, Note{10, 6, 55, 0.6}, Note{20, 4, 60, 0.4}};
}

std::vector<QString> mitNamen(const QStringList& namen)
{
    std::vector<QString> mit;
    for (const QString& n : namen)
        if (isSympatheticSound(n)) mit.push_back(n);
    return mit;
}

double energie(const std::vector<float>& x)
{
    double e = 0.0;
    for (float v : x) e += static_cast<double>(v) * v;
    return e;
}

}  // namespace

TEST_SUITE("LoopMitschwingen")
{
    TEST_CASE("Loop Mitschwingen 31e-2: der Name eines Fensters hin und zurueck")
    {
        SympatheticWindow f;
        f.instrument = QStringLiteral("grand_piano");
        f.end = 54321;
        f.tones = {{QStringLiteral("inst:grand_piano:60:500:a-8"), -120, 3000, 0.731},
                   {QStringLiteral("inst:C:/weg;mit;strich/x.lvinst:62:250"), 40, 900, 1.0}};
        f.open = {{48, {{0, 600}, {1200, 54321}}}, {60, {{3, 4}}}};
        const QString name = sympatheticSound(f);
        CHECK(isSympatheticSound(name));
        CHECK_FALSE(isTone(name));
        SympatheticWindow zurueck;
        REQUIRE(parseSympatheticSound(name, zurueck));
        CHECK(zurueck == f);
        CHECK_FALSE(parseSympatheticSound(QStringLiteral("inst:grand_piano:60:500"), zurueck));
        CHECK_FALSE(parseSympatheticSound(QStringLiteral("mit:9|grand_piano|1"), zurueck));  // eine fremde Fassung
    }

    TEST_CASE("Loop Mitschwingen 31e-2: je Treten ein Fenster, dieselben Namen in klangNamen und plane, die Toene unveraendert")
    {
        MitApp app;
        const Loop loop = klavierLoop(QStringLiteral("grand_piano"), akkorde());
        const InstrumentLookup saiten = instrumentInfo();
        const InstrumentInfo auskunft = saiten(QStringLiteral("grand_piano"));
        REQUIRE(auskunft.sympatheticResonance.has_value());
        CHECK(auskunft.sympatheticResonance->model->undampedFrom() == km::kDefaultUndampedFrom);

        const QStringList namen = loop.soundNames(saiten);
        const std::vector<QString> mit = mitNamen(namen);
        REQUIRE(mit.size() == 2);  // Treten bei Schritt 0 und 8
        const Procedure ablauf = plane(loop, kRate, saiten);
        CHECK(ablauf.soundNames == namen);
        int fenster = 0;
        std::set<std::int64_t> anfaenge;
        for (const Voice& s : ablauf.voices)
            if (s.sound >= 0 && isSympatheticSound(ablauf.soundNames[s.sound]))
            {
                ++fenster;
                CHECK_FALSE(s.cuts);
                REQUIRE(s.strikes.size() == 1);
                anfaenge.insert(s.strikes.front().frame);
            }
        CHECK(fenster == 2);
        CHECK(anfaenge == std::set<std::int64_t>{0, 48000});  // Schritt 8 = 1 s

        // das erste Fenster: die Toene ab dem Anfang, die Saiten mit Daempfer bis zu seinem Ende; die Taste 72 ist im ersten
        // Fenster nicht angeschlagen
        SympatheticWindow erstes;
        REQUIRE(parseSympatheticSound(mit.front(), erstes));
        CHECK(erstes.instrument == QStringLiteral("grand_piano"));
        CHECK(std::all_of(erstes.tones.begin(), erstes.tones.end(), [](const SympatheticTone& t) { return t.ab >= 0 && t.to <= kR; }));
        CHECK(erstes.tones.size() == 3);
        CHECK(erstes.end > kR);

        // ohne das Mitschwingen in der Auskunft: dieselben Toene, dieselben Schlaege — nur die Fenster fehlen
        const InstrumentLookup ohne = [saiten](const QString& n) {
            InstrumentInfo a = saiten(n);
            a.sympatheticResonance.reset();
            return a;
        };
        const Procedure vorher = plane(loop, kRate, ohne);
        CHECK(mitNamen(vorher.soundNames).empty());
        QStringList toene = namen;
        toene.removeIf([](const QString& n) { return isSympatheticSound(n); });
        CHECK(vorher.soundNames == toene);
        REQUIRE(vorher.voices.size() + 2 == ablauf.voices.size());
        for (std::size_t i = 0; i < vorher.voices.size(); ++i)
        {
            CHECK(vorher.voices[i].sound == ablauf.voices[i].sound);
            REQUIRE(vorher.voices[i].strikes.size() == ablauf.voices[i].strikes.size());
            for (std::size_t k = 0; k < vorher.voices[i].strikes.size(); ++k)
            {
                CHECK(vorher.voices[i].strikes[k].frame == ablauf.voices[i].strikes[k].frame);
                CHECK(vorher.voices[i].strikes[k].left == ablauf.voices[i].strikes[k].left);
            }
        }
    }

    TEST_CASE("Loop Mitschwingen 31e-2: ohne Koerper oder ohne Kern keine Fenster")
    {
        MitApp app;
        const InstrumentLookup saiten = instrumentInfo();
        for (const char* name : {"upright_piano", "honky_tonk_piano", "electric_grand_piano", "house_piano"})
        {
            CAPTURE(name);
            CHECK_FALSE(saiten(QLatin1String(name)).sympatheticResonance.has_value());
            const Loop loop = klavierLoop(QLatin1String(name), akkorde());
            CHECK(mitNamen(loop.soundNames(saiten)).empty());
        }
        for (const char* name : {"grand_piano_glass", "grand_piano_glass_thin"})
        {
            CAPTURE(name);
            CHECK(saiten(QLatin1String(name)).sympatheticResonance.has_value());
        }
    }

    TEST_CASE("Loop Mitschwingen 31e-2: die Fenster summieren sich zum Klang eines Fensters ueber alles (MS1 a)")
    {
        MitApp app;
        toneCache().clear();
        const Loop loop = klavierLoop(QStringLiteral("grand_piano"), akkorde());
        const InstrumentLookup saiten = instrumentInfo();
        Instrument klavier;
        REQUIRE(holeInstrument(QStringLiteral("grand_piano"), klavier));
        const QByteArray abdruck = instrumentFingerprint(klavier);
        const Procedure ablauf = plane(loop, kRate, saiten);

        // die Fenster, wie geplant, und eines ueber alles: jeder Ton einmal ganz, die Strecken vereinigt
        SympatheticWindow ganz;
        ganz.instrument = QStringLiteral("grand_piano");
        std::map<QString, SympatheticTone> toene;
        std::map<int, std::vector<km::OpenStretch>> offen;
        std::vector<float> summe;
        const auto t0 = std::chrono::steady_clock::now();
        double nurFenster = 0.0;
        for (const Voice& s : ablauf.voices)
        {
            if (s.sound < 0 || !isSympatheticSound(ablauf.soundNames[s.sound])) continue;
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(ablauf.soundNames[s.sound], f));
            const std::int64_t takt = s.strikes.front().frame * kR / kRate;
            for (const SympatheticTone& t : f.tones)
            {
                const QString schluessel = t.tone + QLatin1Char('@') + QString::number(t.ab + takt);
                auto [ort, neu] = toene.try_emplace(schluessel, SympatheticTone{t.tone, t.ab + takt, t.to + takt, t.factor});
                if (!neu) ort->second.to = std::max(ort->second.to, t.to + takt);
            }
            for (const auto& [taste, strecken] : f.open)
                for (const km::OpenStretch& x : strecken) offen[taste].push_back({x.from + takt, x.to + takt});
            ganz.end = std::max(ganz.end, f.end + takt);
            const auto f0 = std::chrono::steady_clock::now();
            const Sound klang = renderSympatheticResonance(klavier, abdruck, f, kRate);
            nurFenster += std::chrono::duration<double>(std::chrono::steady_clock::now() - f0).count();
            REQUIRE(!klang.data.empty());
            const auto ab = static_cast<std::size_t>(2 * s.strikes.front().frame);
            if (summe.size() < ab + klang.data.size()) summe.resize(ab + klang.data.size(), 0.0f);
            for (std::size_t i = 0; i < klang.data.size(); ++i) summe[ab + i] += klang.data[i];
        }
        const double alles = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        for (auto& [schluessel, t] : toene) ganz.tones.push_back(t);
        for (auto& [taste, strecken] : offen)
        {
            std::sort(strecken.begin(), strecken.end(), [](const km::OpenStretch& a, const km::OpenStretch& b) { return a.from < b.from; });
            std::vector<km::OpenStretch> zusammen;
            for (const km::OpenStretch& x : strecken)
                if (!zusammen.empty() && x.from <= zusammen.back().to)
                    zusammen.back().to = std::max(zusammen.back().to, x.to);
                else
                    zusammen.push_back(x);
            ganz.open.emplace_back(taste, std::move(zusammen));
        }
        const Sound einer = renderSympatheticResonance(klavier, abdruck, ganz, kRate);
        REQUIRE(!einer.data.empty());
        double fehler = 0.0;
        for (std::size_t i = 0; i < std::max(summe.size(), einer.data.size()); ++i)
        {
            const double d = (i < summe.size() ? summe[i] : 0.0f) - (i < einer.data.size() ? einer.data[i] : 0.0f);
            fehler += d * d;
        }
        const double db = 10.0 * std::log10(fehler / energie(einer.data) + 1e-30);
        MESSAGE("Summe der Fenster gegen eines ueber alles: " << db << " dB; Fenster " << nurFenster << " s, mit den Toenen " << alles
                                                              << " s; Spitze " << *std::max_element(einer.data.begin(), einer.data.end()));
        CHECK(db < -60.0);

        // im Ablauf: der Klang der Fenster gegen den der Toene (Energie ueber den Durchlauf und seinen Nachklang)
        const Sounds klaenge = looptest::klaengeOhneEngine(ablauf);
        Procedure nurToene = ablauf, nurMit = ablauf;
        std::erase_if(nurToene.voices, [&](const Voice& s) { return s.sound >= 0 && isSympatheticSound(ablauf.soundNames[s.sound]); });
        std::erase_if(nurMit.voices, [&](const Voice& s) { return s.sound < 0 || !isSympatheticSound(ablauf.soundNames[s.sound]); });
        const int frames = static_cast<int>(ablauf.passFrames) * 2;
        std::vector<float> a(static_cast<std::size_t>(2 * frames)), b(static_cast<std::size_t>(2 * frames));
        compute(nurToene, klaenge, 0, frames, a.data());
        compute(nurMit, klaenge, 0, frames, b.data());
        const double pegel = 10.0 * std::log10(energie(b) / energie(a));
        MESSAGE("Mitschwingen gegen die Toene ueber zwei Durchlaeufe: " << pegel << " dB");
        CHECK(pegel < -3.0);
        CHECK(pegel > -30.0);
    }

    TEST_CASE("Loop Mitschwingen 31e-2: die Fenster folgen der Tempo-Spur")
    {
        MitApp app;
        Loop loop = klavierLoop(QStringLiteral("grand_piano"), akkorde());
        loop.tempo = {TempoPoint{4.0, 120.0, 3}, TempoPoint{12.0, 60.0, 3}};
        loop.sanitize();
        const InstrumentLookup saiten = instrumentInfo();
        // ohne die Grenze aus MS1-4 a: mit 60 BPM dauert das zweite Fenster ueber 4 s
        const std::vector<PlannedSympatheticResonance> plan = sympatheticResonanceInChannel(loop, 0, saiten, {}, km::kSympatheticThresholdDb, 0.0);
        REQUIRE(plan.size() == 2);
        const TempoMap achse = loop.timeline();
        const auto aufRaster = [](double takt) { return (std::llround(takt) + kSympatheticGrid / 2) / kSympatheticGrid * kSympatheticGrid; };
        CHECK(plan[0].bar == 0);
        CHECK(plan[1].bar == aufRaster(achse.frameAt(8.0, kR)));
        // der Ton auf Schritt 10 (Taste 55) liegt im zweiten Fenster an seiner Stelle auf der Achse
        SympatheticWindow f;
        REQUIRE(parseSympatheticSound(plan[1].name, f));
        const auto ton = std::find_if(f.tones.begin(), f.tones.end(), [](const SympatheticTone& t) { return t.tone.contains(QStringLiteral(":55:")); });
        REQUIRE(ton != f.tones.end());
        CHECK(ton->ab == std::llround(achse.frameAt(10.0, kR)) - plan[1].bar);
        // ohne Tempo-Spur andere Namen
        const Loop fest = klavierLoop(QStringLiteral("grand_piano"), akkorde());
        CHECK(sympatheticResonanceInChannel(fest, 0, saiten)[1].name != plan[1].name);
    }

    TEST_CASE("Loop Mitschwingen MS1-4 a: eine lange Strecke ohne Treten zerfaellt in Stuecke, die ueberblenden")
    {
        MitApp app;
        toneCache().clear();
        Loop loop = klavierLoop(QStringLiteral("grand_piano"), akkorde());
        loop.pattern[0].bars = 4;  // 8 s; Treten bei 0 und 1 s, danach 7 s ohne
        // ein Ton, der ueber die Teilung klingt, und einer mitten in der Ueberblendung
        loop.pattern[0].notes.push_back(Note{33, 8, 43, 0.7});
        loop.pattern[0].notes.push_back(Note{39, 6, 67, 0.6});
        loop.sanitize();
        const InstrumentLookup saiten = instrumentInfo();
        const std::vector<PlannedSympatheticResonance> plan = sympatheticResonanceInChannel(loop, 0, saiten);
        const std::vector<PlannedSympatheticResonance> ohne = sympatheticResonanceInChannel(loop, 0, saiten, {}, km::kSympatheticThresholdDb, 0.0);
        REQUIRE(ohne.size() == 2);
        REQUIRE(plan.size() == 3);
        CHECK(plan[0].name == ohne[0].name);  // eine kurze Strecke bleibt, wie sie war
        CHECK(plan[1].bar == kR);
        CHECK(plan[2].bar == kR + 7 * kR / 2);  // die Haelfte von 7 s, auf dem Raster
        CHECK(plan[2].bar % kSympatheticGrid == 0);
        SympatheticWindow vorn, hinten;
        REQUIRE(parseSympatheticSound(plan[1].name, vorn));
        REQUIRE(parseSympatheticSound(plan[2].name, hinten));
        CHECK(sympatheticSound(vorn) == plan[1].name);
        CHECK(vorn.fadeIn == 0);  // am Treten hart
        CHECK(vorn.fadeOutFrom == plan[2].bar - plan[1].bar);
        CHECK(vorn.fadeOut == std::llround(kSympatheticFadeS * kR));
        CHECK(hinten.fadeIn == vorn.fadeOut);
        CHECK(hinten.fadeOut == 0);
        CHECK(std::all_of(vorn.tones.begin(), vorn.tones.end(), [&](const SympatheticTone& t) { return t.to <= vorn.fadeOutFrom + vorn.fadeOut; }));

        // die Summe der zwei Stuecke ist das Fenster ohne Grenze
        Instrument klavier;
        REQUIRE(holeInstrument(QStringLiteral("grand_piano"), klavier));
        const QByteArray abdruck = instrumentFingerprint(klavier);
        const auto klangVon = [&](const PlannedSympatheticResonance& g) {
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(g.name, f));
            return renderSympatheticResonance(klavier, abdruck, f, kRate);
        };
        const Sound ganz = klangVon(ohne[1]);
        REQUIRE(!ganz.data.empty());
        std::vector<float> rest = ganz.data;
        for (const PlannedSympatheticResonance& g : {plan[1], plan[2]})
        {
            const Sound k = klangVon(g);
            REQUIRE(!k.data.empty());
            const auto ab = static_cast<std::size_t>(2 * (g.bar - plan[1].bar) * kRate / kR);
            if (rest.size() < ab + k.data.size()) rest.resize(ab + k.data.size(), 0.0f);
            for (std::size_t i = 0; i < k.data.size(); ++i) rest[ab + i] -= k.data[i];
        }
        const double db = 10.0 * std::log10(energie(rest) / energie(ganz.data) + 1e-30);
        MESSAGE("zwei Stuecke mit Ueberblendung gegen ein Fenster: " << db << " dB");
        CHECK(db < -70.0);
        toneCache().clear();
    }

    TEST_CASE("Loop Mitschwingen S304 Messfall: kuerzere Fenster gegen je Treten eines (nur Zahlen)")
    {
        // LUMIVIZ_MIT_KURZ=<Loop>: die Summe aller Fenster je Laenge gegen die ohne Grenze (Klang, Rechenzeit, Speicher)
        const QString pfad = qEnvironmentVariable("LUMIVIZ_MIT_KURZ");
        if (pfad.isEmpty())
        {
            MESSAGE("LUMIVIZ_MIT_KURZ=<datei.lvloop> misst kuerzere Fenster");
            return;
        }
        MitApp app;
        toneCache().clear();
        toneCache().setLimit(std::size_t{16} << 30);
        Loop loop;
        REQUIRE(loadLoop(pfad, loop));
        const InstrumentLookup saiten = instrumentInfo();
        std::vector<std::int64_t> naehte;  // Anfaenge der Fenster des letzten Laufs, Frames
        const auto summe = [&](double hoechstens) {
            std::vector<PlannedSympatheticResonance> plan;
            for (std::size_t k = 0; k < loop.channels.size(); ++k)
                for (PlannedSympatheticResonance& g : sympatheticResonanceInChannel(loop, k, saiten, {}, km::kSympatheticThresholdDb, hoechstens)) plan.push_back(std::move(g));
            naehte.clear();
            for (const PlannedSympatheticResonance& g : plan) naehte.push_back(g.bar * kRate / kR);
            std::vector<Sound> klang(plan.size());
            std::vector<double> zeit(plan.size(), 0.0);
            std::atomic<std::size_t> naechster{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 12; ++t)
                threads.emplace_back([&] {
                    for (std::size_t i = naechster++; i < plan.size(); i = naechster++)
                    {
                        SympatheticWindow f;
                        Instrument klavier;
                        if (!parseSympatheticSound(plan[i].name, f) || !holeInstrument(f.instrument, klavier)) continue;
                        const auto t0 = std::chrono::steady_clock::now();
                        klang[i] = renderSympatheticResonance(klavier, instrumentFingerprint(klavier), f, kRate);
                        zeit[i] = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                    }
                });
            for (std::thread& t : threads) t.join();
            std::vector<double> s;
            std::size_t bytes = 0;
            for (std::size_t i = 0; i < plan.size(); ++i)
            {
                bytes += klang[i].data.size() * sizeof(float);
                const auto ab = static_cast<std::size_t>(2 * plan[i].bar * kRate / kR);
                if (s.size() < ab + klang[i].data.size()) s.resize(ab + klang[i].data.size(), 0.0);
                for (std::size_t j = 0; j < klang[i].data.size(); ++j) s[ab + j] += klang[i].data[j];
            }
            MESSAGE("hoechstens " << hoechstens << " s (0 = ohne Grenze): " << plan.size() << " Fenster, zusammen " << std::accumulate(zeit.begin(), zeit.end(), 0.0)
                                  << " s Rechnung, das laengste " << *std::max_element(zeit.begin(), zeit.end()) << " s, " << bytes / 1048576 << " MB");
            return s;
        };
        (void)summe(0.0);  // die Kraefte in den Speicher, damit die Zeiten nur die Fenster zaehlen
        const std::vector<double> ganz = summe(0.0);
        double e = 0.0;
        for (const double v : ganz) e += v * v;
        const std::vector<std::int64_t> tritte = naehte;
        for (const double h : {8.0, kSympatheticMaxS, 2.0})
        {
            const std::vector<double> kurz = summe(h);
            // an den neuen Naehten: der groesste Unterschied in ±50 ms gegen die Spitze des Mitschwingens dort
            double naht = 0.0;
            for (const std::int64_t n : naehte)
            {
                if (std::find(tritte.begin(), tritte.end(), n) != tritte.end()) continue;
                double d = 0.0, s = 0.0;
                for (std::int64_t i = std::max<std::int64_t>(0, 2 * (n - 2400)); i < std::min<std::int64_t>(2 * (n + 2400), static_cast<std::int64_t>(std::min(ganz.size(), kurz.size()))); ++i)
                {
                    d = std::max(d, std::abs(ganz[i] - kurz[i]));
                    s = std::max(s, std::abs(ganz[i]));
                }
                if (s > 0.0) naht = std::max(naht, d / s);
            }
            MESSAGE("hoechstens " << h << " s: groesster Unterschied an einer Naht " << 20.0 * std::log10(naht + 1e-15) << " dB gegen die Spitze dort");
            double fehler = 0.0;
            for (std::size_t i = 0; i < std::max(ganz.size(), kurz.size()); ++i)
            {
                const double d = (i < ganz.size() ? ganz[i] : 0.0) - (i < kurz.size() ? kurz[i] : 0.0);
                fehler += d * d;
            }
            MESSAGE("hoechstens " << h << " s: Unterschied " << 10.0 * std::log10(fehler / e + 1e-30) << " dB gegen das Mitschwingen");
        }
        toneCache().clear();
    }

    TEST_CASE("Loop Mitschwingen 31e-2 Messfall: nocturne_demo (nur Zahlen)")
    {
        const QByteArray ziel = qgetenv("LUMIVIZ_MITSCHWINGEN_MESSUNG");
        if (ziel.isEmpty())
        {
            MESSAGE("LUMIVIZ_MITSCHWINGEN_MESSUNG=<datei.md> misst das Mitschwingen am nocturne_demo");
            return;
        }
        MitApp app;
        toneCache().clear();
        const std::size_t grenze = toneCache().limit();
        toneCache().setLimit(std::size_t{4} << 30);  // das ganze Stueck passt nicht in die Vorgabe (1 GB)
        const QString pfad = qEnvironmentVariableIsSet("LUMIVIZ_MITSCHWINGEN_LOOP")
                                 ? qEnvironmentVariable("LUMIVIZ_MITSCHWINGEN_LOOP")
                                 : QStringLiteral("asset/loop/modelled_instruments/full/nocturne_demo.lvloop");
        const int threads = qEnvironmentVariableIsSet("LUMIVIZ_MITSCHWINGEN_THREADS") ? qEnvironmentVariableIntValue("LUMIVIZ_MITSCHWINGEN_THREADS") : 4;
        Loop loop;
        REQUIRE(loadLoop(pfad, loop));
        const InstrumentLookup saiten = instrumentInfo();
        using Uhr = std::chrono::steady_clock;
        const auto sek = [](Uhr::time_point a) { return std::chrono::duration<double>(Uhr::now() - a).count(); };
        auto t = Uhr::now();
        const Procedure ablauf = plane(loop, kRate, saiten);
        const double planS = sek(t);
        const std::vector<QString> mit = mitNamen(ablauf.soundNames);
        const double klangS = static_cast<double>(ablauf.passFrames) / kRate;
        QStringList zeilen;
        zeilen << QStringLiteral("# Mitschwingen 31e-2, Messfall") << QString()
               << QStringLiteral("Loop `%1`, %2 s, %3 Toene, %4 Fenster; Planung %5 s; %6 Threads.")
                      .arg(pfad)
                      .arg(klangS, 0, 'f', 1)
                      .arg(ablauf.soundNames.size() - static_cast<qsizetype>(mit.size()))
                      .arg(mit.size())
                      .arg(planS, 0, 'f', 2)
                      .arg(threads)
               << QString();

        // die Fenster: Laenge der Rechnung (Kraefte und Nachklang) gegen das Stueck — die Ersparnis von MS1 a
        double gerechnetS = 0.0, kraftS = 0.0;
        std::size_t laengsterName = 0;
        for (const QString& n : mit)
        {
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(n, f));
            std::int64_t k = 0;
            for (const SympatheticTone& x : f.tones) k = std::max(k, x.to);
            kraftS += static_cast<double>(k) / kR;
            gerechnetS += static_cast<double>(f.end) / kR;
            laengsterName = std::max<std::size_t>(laengsterName, static_cast<std::size_t>(n.size()));
        }
        zeilen << QStringLiteral("Fenster: Kraefte zusammen %1 s, gerechnet bis zur Reichweite zusammen %2 s (%3-fach das Stueck); "
                                 "laengster Name %4 Zeichen.")
                      .arg(kraftS, 0, 'f', 1)
                      .arg(gerechnetS, 0, 'f', 1)
                      .arg(gerechnetS / klangS, 0, 'f', 2)
                      .arg(laengsterName);

        // wie im Programm: ein Auftrag auf `threads` Threads in der Folge des ersten Einsatzes
        const auto einsaetze = [](const Procedure& a) {
            std::vector<double> e(static_cast<std::size_t>(a.soundNames.size()), std::numeric_limits<double>::infinity());
            for (const Voice& s : a.voices)
                if (s.sound >= 0 && !s.strikes.empty())
                    e[static_cast<std::size_t>(s.sound)] = std::min(e[static_cast<std::size_t>(s.sound)], static_cast<double>(s.strikes.front().frame));
            return e;
        };
        const std::vector<double> einsatz = einsaetze(ablauf);
        // zuerst wie bis 31e-1: derselbe Auftrag ohne Fenster, in einem leeren Tonspeicher
        double ohneS = 0.0, ohneErsterS = -1.0;
        {
            const InstrumentLookup ohne = [saiten](const QString& n) {
                InstrumentInfo a = saiten(n);
                a.sympatheticResonance.reset();
                return a;
            };
            const Procedure vorher = plane(loop, kRate, ohne);
            t = Uhr::now();
            ToneJob a0(vorher.soundNames, kRate, {});
            a0.setSequence(einsaetze(vorher));
            a0.start(threads);
            while (!a0.done())
            {
                const Sounds bisher = a0.soundsSoFar();
                if (ohneErsterS < 0.0 && std::any_of(bisher.begin(), bisher.end(), [](const auto& k) { return k != nullptr; })) ohneErsterS = sek(t);
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            a0.wait();
            ohneS = sek(t);
            toneCache().clear();
        }
        zeilen << QStringLiteral("Ohne Mitschwingen (wie bis 31e-1): Auftrag %1 s, erster Klang nach %2 s.").arg(ohneS, 0, 'f', 1).arg(ohneErsterS, 0, 'f', 2);
        t = Uhr::now();
        ToneJob auftrag(ablauf.soundNames, kRate, {});
        auftrag.setSequence(einsatz);
        auftrag.start(threads);
        // bis zum ersten Ton: das erste Fenster und die Toene, die vor seinem Ende anschlagen, sind da
        double erstesFensterS = -1.0, ersterTonS = -1.0;
        const qsizetype erstes = ablauf.soundNames.indexOf(mit.empty() ? QString() : mit.front());
        while (!auftrag.done())
        {
            const Sounds bisher = auftrag.soundsSoFar();
            if (ersterTonS < 0.0 && std::any_of(bisher.begin(), bisher.end(), [](const auto& k) { return k != nullptr; })) ersterTonS = sek(t);
            if (erstesFensterS < 0.0 && erstes >= 0 && bisher[static_cast<std::size_t>(erstes)] != nullptr) erstesFensterS = sek(t);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        auftrag.wait();
        const double auftragS = sek(t);
        if (erstesFensterS < 0.0) erstesFensterS = auftragS;
        const Sounds klaenge = auftrag.sounds();
        std::size_t bytesToene = 0, bytesMit = 0;
        for (qsizetype i = 0; i < ablauf.soundNames.size(); ++i)
        {
            const auto& k = klaenge[static_cast<std::size_t>(i)];
            if (k == nullptr) continue;
            (isSympatheticSound(ablauf.soundNames[i]) ? bytesMit : bytesToene) += k->data.size() * sizeof(float);
        }
        const ToneCacheStatus stand = toneCache().status();
        // die Rechenzeit der Fenster allein: noch einmal, die Kraefte liegen im Speicher
        t = Uhr::now();
        Instrument klavier;
        SympatheticWindow f0;
        REQUIRE(parseSympatheticSound(mit.front(), f0));
        REQUIRE(holeInstrument(f0.instrument, klavier));
        const QByteArray abdruck = instrumentFingerprint(klavier);
        std::vector<std::shared_ptr<const Sound>> fensterKlaenge;
        for (const QString& n : mit)
        {
            SympatheticWindow f;
            (void)parseSympatheticSound(n, f);
            fensterKlaenge.push_back(std::make_shared<const Sound>(renderSympatheticResonance(klavier, abdruck, f, kRate)));
        }
        const double fensterS = sek(t);
        zeilen << QStringLiteral("Auftrag (Toene und Fenster): %1 s; erster Klang nach %2 s, erstes Fenster nach %3 s.")
                      .arg(auftragS, 0, 'f', 1)
                      .arg(ersterTonS, 0, 'f', 2)
                      .arg(erstesFensterS, 0, 'f', 2)
               << QStringLiteral("Fenster allein (Kraefte im Speicher, ein Thread): %1 s = %2 s je s Klang.")
                      .arg(fensterS, 0, 'f', 2)
                      .arg(fensterS / klangS, 0, 'f', 4)
               << QStringLiteral("Speicher: Toene %1 MB, Fenster %2 MB (%3 %); im Tonspeicher %4 MB in %5 Eintraegen (mit den Kraeften).")
                      .arg(static_cast<double>(bytesToene) / 1048576.0, 0, 'f', 1)
                      .arg(static_cast<double>(bytesMit) / 1048576.0, 0, 'f', 1)
                      .arg(100.0 * static_cast<double>(bytesMit) / std::max<double>(1.0, static_cast<double>(bytesToene)), 0, 'f', 1)
                      .arg(static_cast<double>(stand.bytes) / 1048576.0, 0, 'f', 1)
                      .arg(stand.tones);

        // der Pegel ueber den Durchlauf
        Procedure nurToene = ablauf, nurMit = ablauf;
        std::erase_if(nurToene.voices, [&](const Voice& s) { return s.sound >= 0 && isSympatheticSound(ablauf.soundNames[s.sound]); });
        std::erase_if(nurMit.voices, [&](const Voice& s) { return s.sound < 0 || !isSympatheticSound(ablauf.soundNames[s.sound]); });
        const auto frames = static_cast<int>(ablauf.passFrames);
        std::vector<float> a(static_cast<std::size_t>(2 * frames)), b(static_cast<std::size_t>(2 * frames)), c(static_cast<std::size_t>(2 * frames));
        compute(nurToene, klaenge, 0, frames, a.data());
        compute(nurMit, klaenge, 0, frames, b.data());
        compute(ablauf, klaenge, 0, frames, c.data());
        float spitze = 0.0f, spitzeOhne = 0.0f;
        for (float v : c) spitze = std::max(spitze, std::abs(v));
        for (float v : a) spitzeOhne = std::max(spitzeOhne, std::abs(v));
        zeilen << QStringLiteral("Pegel: Mitschwingen gegen die Toene %1 dB (Energie ueber den Durchlauf); beide zusammen gegen die Toene "
                                 "allein %4 dB; Spitze mit %2 dBFS, ohne %3 dBFS (vor Fader und Lautstaerke des Loops: der Ablauf traegt sie).")
                      .arg(10.0 * std::log10(energie(b) / energie(a)), 0, 'f', 2)
                      .arg(20.0 * std::log10(spitze), 0, 'f', 2)
                      .arg(20.0 * std::log10(spitzeOhne), 0, 'f', 2)
                      .arg(10.0 * std::log10(energie(c) / energie(a)), 0, 'f', 2);

        // Bearbeitungen: wie viele Fenster aendern ihren Namen (und werden neu gerechnet)? Je Horizont der Strecken im Namen
        const Pattern* muster = nullptr;
        std::size_t kanalNr = 0;
        for (const Pattern& m : loop.pattern)
            if (m.art == PatternKind::Instrument && saiten(m.instrument).sympatheticResonance) muster = &m;
        REQUIRE(muster != nullptr);
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            for (const LoopClip& c : loop.channels[k].clips)
                if (c.pattern == muster->name) kanalNr = k;
        const auto namenBei = [&](const Loop& l, double horizont) {
            std::set<QString> n;
            for (const PlannedSympatheticResonance& g : sympatheticResonanceInChannel(l, kanalNr, saiten, {}, horizont)) n.insert(g.name);
            return n;
        };
        const auto zaehle = [&](double horizont, const std::function<void(Pattern&, std::size_t)>& aendere, std::size_t faelle, std::size_t von) {
            const std::set<QString> vorher = namenBei(loop, horizont);
            std::vector<int> neu;
            const std::size_t schritt = std::max<std::size_t>(1, von / faelle);
            for (std::size_t i = 0; i < von; i += schritt)
            {
                Loop anders = loop;
                for (Pattern& m : anders.pattern)
                    if (m.name == muster->name) aendere(m, i);
                anders.sanitize();
                int geaendert = 0;
                for (const QString& n : namenBei(anders, horizont))
                    if (!vorher.contains(n)) ++geaendert;
                neu.push_back(geaendert);
            }
            std::sort(neu.begin(), neu.end());
            return QStringLiteral("Median %1, hoechstens %2 von %3 (%4 Faelle)").arg(neu[neu.size() / 2]).arg(neu.back()).arg(vorher.size()).arg(neu.size());
        };
        const std::vector<LanePoint>& pedal = muster->timeLanes.from(ControlLane::Sustain);
        for (const double horizont : {120.0, 60.0})
        {
            zeilen << QStringLiteral("Bearbeitung, Strecken im Namen bis %1 dB:").arg(-horizont)
                   << QStringLiteral("- eine Note eine Stufe lauter: ") +
                          zaehle(horizont, [](Pattern& m, std::size_t i) { m.notes[i].loudness = std::min(1.0, m.notes[i].loudness + 0.1); }, 30,
                                 muster->notes.size())
                   << QStringLiteral("- eine Note einen Schritt laenger: ") +
                          zaehle(horizont, [](Pattern& m, std::size_t i) { m.notes[i].length += 1; }, 30, muster->notes.size())
                   << QStringLiteral("- ein Punkt des Pedals einen Schritt spaeter: ") +
                          zaehle(horizont, [](Pattern& m, std::size_t i) { m.timeLanes.from(ControlLane::Sustain)[i].position += 1.0; }, 20,
                                 pedal.size());
        }
        // der Klang mit dem Horizont −60 dB gegen −120 dB (die Fenster am Stueck summiert)
        {
            const std::vector<PlannedSympatheticResonance> genau = sympatheticResonanceInChannel(loop, kanalNr, saiten);
            const std::vector<PlannedSympatheticResonance> knapp = sympatheticResonanceInChannel(loop, kanalNr, saiten, {}, 60.0);
            const auto summe = [&](const std::vector<PlannedSympatheticResonance>& plan, double stilleDb, std::size_t& bytes) {
                std::vector<float> s;
                bytes = 0;
                for (const PlannedSympatheticResonance& g : plan)
                {
                    SympatheticWindow f;
                    (void)parseSympatheticSound(g.name, f);
                    const Sound k = renderSympatheticResonance(klavier, abdruck, f, kRate, stilleDb);
                    bytes += k.data.size() * sizeof(float);
                    const auto ab = static_cast<std::size_t>(2 * g.bar * kRate / kR);
                    if (s.size() < ab + k.data.size()) s.resize(ab + k.data.size(), 0.0f);
                    for (std::size_t i = 0; i < k.data.size(); ++i) s[ab + i] += k.data[i];
                }
                return s;
            };
            const auto abstandDb = [&](const std::vector<float>& x, const std::vector<float>& y) {
                double fehler = 0.0;
                for (std::size_t i = 0; i < std::max(x.size(), y.size()); ++i)
                {
                    const double d = (i < x.size() ? x[i] : 0.0f) - (i < y.size() ? y[i] : 0.0f);
                    fehler += d * d;
                }
                return 10.0 * std::log10(fehler / energie(x) + 1e-30);
            };
            std::size_t bytes120 = 0, bytes60 = 0, bytesStill80 = 0, bytesStill60 = 0;
            t = Uhr::now();
            const std::vector<float> s120 = summe(genau, km::kSympatheticThresholdDb, bytes120);
            const double zeit120 = sek(t);
            t = Uhr::now();
            const std::vector<float> s60 = summe(knapp, km::kSympatheticThresholdDb, bytes60);
            const double zeit60 = sek(t);
            zeilen << QStringLiteral("Horizont −60 dB gegen −120 dB: Unterschied %1 dB gegen das Mitschwingen; Fenster %2 s gegen %3 s (ein Thread).")
                          .arg(abstandDb(s120, s60), 0, 'f', 1)
                          .arg(zeit60, 0, 'f', 2)
                          .arg(zeit120, 0, 'f', 2);
            // ein Fenster endet frueher: still bei −80 und −60 dB unter seiner Spitze statt −120 dB
            for (const double stille : {80.0, 60.0})
            {
                std::size_t& bytes = stille > 70.0 ? bytesStill80 : bytesStill60;
                t = Uhr::now();
                const std::vector<float> s = summe(genau, stille, bytes);
                const double zeit = sek(t);
                zeilen << QStringLiteral("Fenster still bei −%1 dB: %2 s (ein Thread), %3 MB gegen %4 MB; Unterschied %5 dB gegen das Mitschwingen.")
                              .arg(stille, 0, 'f', 0)
                              .arg(zeit, 0, 'f', 2)
                              .arg(static_cast<double>(bytes) / 1048576.0, 0, 'f', 1)
                              .arg(static_cast<double>(bytes120) / 1048576.0, 0, 'f', 1)
                              .arg(abstandDb(s120, s), 0, 'f', 1);
            }
            // dasselbe in einem Zug (die Summe von 31e-1): jeder Ton einmal ganz, die Strecken vereinigt
            SympatheticWindow ganz;
            ganz.instrument = f0.instrument;
            std::map<QString, SympatheticTone> toene;
            std::map<int, std::vector<km::OpenStretch>> offen;
            for (const PlannedSympatheticResonance& g : genau)
            {
                SympatheticWindow f;
                (void)parseSympatheticSound(g.name, f);
                for (const SympatheticTone& x : f.tones)
                {
                    auto [ort, neu] = toene.try_emplace(x.tone + QLatin1Char('@') + QString::number(x.ab + g.bar),
                                                        SympatheticTone{x.tone, x.ab + g.bar, x.to + g.bar, x.factor});
                    if (!neu) ort->second.to = std::max(ort->second.to, x.to + g.bar);
                }
                for (const auto& [taste, strecken] : f.open)
                    for (const km::OpenStretch& x : strecken) offen[taste].push_back({x.from + g.bar, x.to + g.bar});
                ganz.end = std::max(ganz.end, f.end + g.bar);
            }
            for (auto& [s, x] : toene) ganz.tones.push_back(x);
            for (auto& [taste, strecken] : offen)
            {
                std::sort(strecken.begin(), strecken.end(), [](const km::OpenStretch& a, const km::OpenStretch& b) { return a.from < b.from; });
                std::vector<km::OpenStretch> zusammen;
                for (const km::OpenStretch& x : strecken)
                    if (!zusammen.empty() && x.from <= zusammen.back().to)
                        zusammen.back().to = std::max(zusammen.back().to, x.to);
                    else
                        zusammen.push_back(x);
                ganz.open.emplace_back(taste, std::move(zusammen));
            }
            t = Uhr::now();
            const Sound einer = renderSympatheticResonance(klavier, abdruck, ganz, kRate);
            const double zugS = sek(t);
            double abweichung = 0.0;
            for (std::size_t i = 0; i < std::max(s120.size(), einer.data.size()); ++i)
            {
                const double d = (i < s120.size() ? s120[i] : 0.0f) - (i < einer.data.size() ? einer.data[i] : 0.0f);
                abweichung += d * d;
            }
            zeilen << QStringLiteral("In einem Zug (Summe wie 31e-1, ein Thread): %1 s = %2 s je s Klang, %3 MB; gegen die Summe der Fenster %4 dB.")
                          .arg(zugS, 0, 'f', 2)
                          .arg(zugS / klangS, 0, 'f', 4)
                          .arg(static_cast<double>(einer.data.size() * sizeof(float)) / 1048576.0, 0, 'f', 1)
                          .arg(10.0 * std::log10(abweichung / energie(s120) + 1e-30), 0, 'f', 1);
        }
        QFile datei(QString::fromLocal8Bit(ziel));
        REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream(&datei) << zeilen.join(QLatin1Char('\n')) << '\n';
        for (const QString& z : zeilen) MESSAGE(z.toStdString());
        toneCache().clear();
        toneCache().setLimit(grenze);
    }
}
