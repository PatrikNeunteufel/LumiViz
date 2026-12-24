/**
 ****************************************************************************************
 * @file   test_InstrumentModelsZupf.cpp
 * @brief  InstrumentModels, Stufe 34k: Klasse 2 (gezupfte Saite) — der Kern `pluckedString` Rechenfassung 2
 *         (docs/audio/Instrumente_IC_Konzept.md Schnittfolge 34k-7d-4 (c), (e); ZB1 a, ZN1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Die gestimmte Tafel des Umlauf-Filters kommt aus `werte/zupf_umlauf.json`
 * (34k-7d-3); den Steg (Koerper) prueft `test_InstrumentModelsZupfBezug`, hier rechnet der Kern ohne `Steg` im Auftrag
 * (starrer Steg).
 *
 * - Tafel, Fabrik, Vorlagen, Werte hin und zurueck; die Saiten der Kurven gleich `zupf/Saiten`.
 * - Staerke aus der Stufe (GZ6 a, GZ10 a, ZD1 a, ZD2 a), Nachklang, Daempfer am Notenende (ZN1 a: in `dampingTime` um
 *   60 dB; der Leitwert gegen die Summe ueber die Umlaeufe).
 * - Der Bezug nach der Tafel; Saite und Bund aus der Note (ZK2 a).
 * - Die Pedale der Harfe (aus IC, ohne das Spiel), Determinismus auf Threads.
 * - Die zweite Tonhoehenmessung (`InstrumentMeasure/Grundton`): an gerechneten Toenen ohne bzw. mit schwachem Grundton auf
 *   ±1 Cent; an den Toenen der fuenf mit Rechenfassung 2 nur Zahlen (die Pruefung ±10 Cent kommt mit 34k-7f).
 * - ZB1 a: die Abdruecke von Rechenfassung 2 in `werte/zupf_ic.txt`, vom Kern geschrieben (`LUMIVIZ_ZUPF_ABDRUCK_SCHREIBEN=1`),
 *   Bit fuer Bit. Bis S224 trug die Datei die Abdruecke der IC-Vorlage (Rechenfassung 1, Beleg der Uebernahme J77).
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
constexpr Frames kFrames = 28800;  // 0,6 s bei 48 kHz

double hzVon(int n) { return 440.0 * std::exp2((n - 69) / 12.0); }

/// Die gestimmte Tafel des Umlauf-Filters je Instrument aus `werte/zupf_umlauf.json` (34k-7d-3).
const std::map<std::string, List>& umlaufTafeln()
{
    static const std::map<std::string, List> m = [] {
        std::map<std::string, List> r;
        QFile f(QString::fromStdString((testpfade::ordner() / "werte" / "zupf_umlauf.json").string()));
        if (!f.open(QIODevice::ReadOnly)) return r;
        const QJsonObject inst = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("instruments")).toObject();
        for (const Preset& v : templates())
        {
            const QJsonObject o = inst.value(QString::fromStdString(v.name)).toObject();
            r[v.name] = lumi::loop::valuesFromJson(coreType().table, o).list(kRoundTripTable);
            // S304 (RG1 a): die Tafel des 4' steht in der Datei als eigenes Instrument
            const QString vier = QString::fromStdString(v.name) + QStringLiteral("_four_foot");
            if (inst.contains(vier))
                r[v.name + "_four_foot"] = lumi::loop::valuesFromJson(coreType().table, inst.value(vier).toObject()).list(kRoundTripTable);
        }
        return r;
    }();
    return m;
}

const Preset& vorlage(std::string_view name)
{
    for (const Preset& v : templates())
        if (v.name == name) return v;
    FAIL("unbekannte Vorlage " << std::string(name));
    return templates().front();
}

/// Die Werte einer Vorlage mit der gestimmten Tafel, gerichtet; mit `mitBezug` der Bezug nach der Tafel.
Values gestimmteWerte(const Preset& v, bool mitBezug = true)
{
    Values w = valuesOf(v);
    REQUIRE(umlaufTafeln().count(v.name) == 1);
    w.set(std::string(kRoundTripTable), umlaufTafeln().at(v.name));
    if (const auto vier = umlaufTafeln().find(v.name + "_four_foot"); vier != umlaufTafeln().end())
        w.set(std::string(kFourFootTable), vier->second);
    REQUIRE(sanitizeValues(coreType().table, w).empty());
    if (mitBezug)
    {
        std::vector<std::string> fehler;
        const double b = normalizeByTable(cores(), kCoreName, w, &fehler);
        REQUIRE(fehler.empty());
        w.set(std::string(kReference), b);
    }
    return w;
}

std::shared_ptr<const ToneCore> kernVon(std::string_view name, bool mitBezug = true)
{
    // S235: ein Kern, den die Fabrik nicht annimmt (etwa eine Kurve ohne Vorgabe), kommt sonst als Absturz an
    std::vector<std::string> fehler;
    std::shared_ptr<const ToneCore> k = cores().create(kCoreName, gestimmteWerte(vorlage(name), mitBezug), &fehler);
    for (const std::string& f : fehler) MESSAGE(f);
    REQUIRE(k != nullptr);
    return k;
}

std::vector<float> ton(const ToneCore& k, int note, int stufe, Frames halten, Frames frames = kFrames, int saite = -1)
{
    ToneJob a = singleNote(note, hzVon(note), stufe, halten, frames, 48000.0);
    a.notes.front().stringIndex = saite;
    std::vector<float> t;
    k.compute(a, t);
    return t;
}

double rmsDb(const std::vector<float>& t, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * 48000.0), e = std::min(t.size(), static_cast<std::size_t>(bis * 48000.0));
    double s = 0.0;
    for (std::size_t i = a; i < e; ++i) s += double(t[i]) * t[i];
    return 10.0 * std::log10(s / std::max<std::size_t>(1, e - a) + 1e-300);
}

std::vector<double> teiltonTon(double f0, double steife, const std::vector<std::pair<int, double>>& teiltoene, double rauschen, double sekunden = 0.6)
{
    const int rate = 48000;
    std::vector<double> t(static_cast<std::size_t>(sekunden * rate), 0.0);
    for (const auto& [k, a] : teiltoene)
    {
        const double f = k * f0 * std::sqrt(1.0 + steife * k * k);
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
        x += rauschen * (double(z >> 11) / double(1ull << 53) * 2.0 - 1.0);
    }
    return t;
}

double centZwischen(double ist, double soll) { return 1200.0 * std::log2(ist / soll); }

/// Die Faelle der Abdruecke: je Vorlage tief / mitte / hoch, Stufe 0 / −9 / −18, 0,4 s gehalten, 0,6 s.
struct AbdruckFall
{
    std::string name;
    std::string vorlage;
    int note, stufe;
};

std::vector<AbdruckFall> abdruckFaelle()
{
    std::vector<AbdruckFall> f;
    for (const Preset& v : templates())
    {
        const int lo = v.performance.noteMin, hi = v.performance.noteMax, mi = (lo + hi) / 2;
        for (const int n : {lo, mi, hi})
            for (const int s : {0, -9, -18})
                f.push_back({"zupf2_" + v.name + "_" + std::to_string(n) + "_s" + std::to_string(-s), v.name, n, s});
    }
    return f;
}

std::filesystem::path abdruckDatei() { return testpfade::ordner() / "werte" / "zupf_ic.txt"; }

}  // namespace

TEST_CASE("InstrumentModels 34k-8b Saitensatz des Kerns pluckedString (ZG2 a)")
{
    const CoreType& typ = coreType();
    CHECK(typ.info.stringSet);
    REQUIRE(typ.stringSetFrom);
    // `fretless` steht in der Gruppe der Saiten, aber nicht in den Abhaengigkeiten der Umlauf-Tafel: er stimmt nichts
    const ParameterSpec* bundlos = nullptr;
    const ParameterSpec* tafel = nullptr;
    for (const ParameterSpec& a : typ.table.values)
    {
        if (a.name == "fretless") bundlos = &a;
        if (a.name == kRoundTripTable) tafel = &a;
    }
    REQUIRE(bundlos != nullptr);
    REQUIRE(tafel != nullptr);
    CHECK(bundlos->group == "Strings");
    CHECK(bundlos->art == ValueKind::Switch);
    CHECK(std::find(tafel->dependsOn.begin(), tafel->dependsOn.end(), "fretless") == tafel->dependsOn.end());
    CHECK(std::find(tafel->dependsOn.begin(), tafel->dependsOn.end(), "stringSet") != tafel->dependsOn.end());

    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const Values g = gestimmteWerte(v, false);
        const CoreStringSet s = typ.stringSetFrom(g);
        CHECK(s == stringSetOf(v.performance));
        if (!v.performance.perString())
        {
            CHECK_FALSE(s.isStringSet());  // Harfe, Cembalo
            continue;
        }
        REQUIRE(s.openStrings.size() == v.performance.stringSet.courses.size());
        for (std::size_t c = 0; c < s.openStrings.size(); ++c) CHECK(s.openStrings[c] == v.performance.stringSet.courses[c].openNote);
        CHECK(s.scaleLength == v.performance.stringSet.scaleLength);
        CHECK(s.frets == v.performance.stringSet.frets);
        CHECK(s.fretless == (v.name == "oud"));  // GZ1-1 a
        // der Schalter geht hin und zurueck
        Values umgestellt = g;
        umgestellt.set("fretless", !s.fretless);
        CHECK(typ.stringSetFrom(umgestellt).fretless == !s.fretless);
        // die Umlauf-Tafel veraltet dabei nicht (ihr Abdruck haengt nicht am Schalter)
        CHECK(inputsFingerprint(typ.table, umgestellt, kRoundTripTable) == inputsFingerprint(typ.table, g, kRoundTripTable));
    }
    CHECK(typ.stringSetFrom(gestimmteWerte(vorlage("classical_guitar"), false)).openStrings == std::vector<int>{40, 45, 50, 55, 59, 64});
}

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: Tafel, Fabrik, Vorlagen, Werte hin und zurueck")
{
    const CoreType& typ = coreType();
    const std::vector<std::string> pruefung = checkTable(typ.table);
    for (const std::string& p : pruefung) MESSAGE(p);
    CHECK(pruefung.empty());
    CHECK(typ.table.algorithmVersion == 2);
    CHECK(typ.info.bridgeInJob);
    REQUIRE(cores().type(kCoreName) != nullptr);
    const ParameterSpec* tafel = nullptr;
    for (const ParameterSpec& a : typ.table.values)
        if (a.name == kRoundTripTable) tafel = &a;
    REQUIRE(tafel != nullptr);
    CHECK(tafel->tuned);
    CHECK(templates().size() == 6u);  // GS-4-1 a (S261): dazu die Gitarre in D
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // GS-4-2 a: der Stegpunkt je Chor kommt hin und zurueck mit (die Gitarre in D: die sechste am Stegpunkt der E-Saite)
        for (const StringCourse& c : v.performance.stringSet.courses)
            CHECK(c.bridgeKey == (v.name == "classical_guitar_6d" && &c == &v.performance.stringSet.courses.front() ? 40 : c.openNote));
        // hin und zurueck
        const Values w = valuesFrom(v.performance);
        CHECK(valuesFrom(performanceFrom(w)) == w);
        // gerichtet (mit Tafel) bleibt das Spiel, und der Kern entsteht
        const Values g = gestimmteWerte(v, false);
        const PluckPerformance s = performanceFrom(g);
        CHECK(s.noteMin == v.performance.noteMin);
        CHECK(s.noteMax == v.performance.noteMax);
        CHECK(s.perString() == v.performance.perString());
        CHECK(!s.roundTrip.empty());
        REQUIRE(cores().create(kCoreName, g) != nullptr);
        // die Saiten der Kurven sind die von `zupf/Saiten`
        if (!s.perString())
            for (int t = s.noteMin; t <= s.noteMax; ++t)
            {
                CAPTURE(t);
                const std::optional<KeyString> soll = v.name == "harpsichord" ? std::optional<KeyString>(harpsichordString(t)) : harpString(t);
                const std::optional<KeyString> ist = keyStringFrom(s, t);
                REQUIRE(soll.has_value() == ist.has_value());
                if (!soll) continue;
                CHECK(ist->values == soll->values);
                CHECK(ist->length == soll->length);
                CHECK(ist->pluckPoint == soll->pluckPoint);
                CHECK(ist->bridgeKey == soll->bridgeKey);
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

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: Staerke aus der Stufe, Saite und Bund, Nachklang")
{
    // GZ6 a: die Gitarre um 10^(Stufe/20) in der Auslenkung, Neigung 0,16; GZ10 a: das Cembalo 1 dB bis pp
    const PluckPerformance g = performanceFrom(gestimmteWerte(vorlage("classical_guitar"), false));
    const PluckNote ff = pluckNote(g, 57, -1, 0, 19200, 48000.0), pp = pluckNote(g, 57, -1, -18, 19200, 48000.0);
    REQUIRE(ff.errorText.empty());
    REQUIRE(pp.errorText.empty());
    CHECK(ff.pluck.displacement == doctest::Approx(0.004).epsilon(1e-12));
    CHECK(pp.pluck.displacement == doctest::Approx(0.004 * std::pow(10.0, -18.0 / 20.0)).epsilon(1e-12));
    CHECK(pp.pluck.tilt == -18.0);
    CHECK(pp.pluck.tiltPerLevel == 0.16);
    CHECK(ff.pluck.place == 0.16);
    const PluckPerformance c = performanceFrom(gestimmteWerte(vorlage("harpsichord"), false));
    const PluckNote cff = pluckNote(c, 60, -1, 0, 19200, 48000.0), cpp = pluckNote(c, 60, -1, -18, 19200, 48000.0);
    REQUIRE(cff.errorText.empty());
    CHECK(20.0 * std::log10(cpp.pluck.displacement / cff.pluck.displacement) == doctest::Approx(-1.0).epsilon(1e-9));
    CHECK(cpp.pluck.tiltPerLevel == 0.0);
    // die Kraft an C4 bei ff 1,07 N (KQ30 a)
    const KeyString c4 = harpsichordString(60);
    CHECK(cff.pluck.displacement * c4.values.tension * c4.length / (c4.pluckPoint * (c4.length - c4.pluckPoint)) == doctest::Approx(1.07).epsilon(1e-9));
    // die Harfe: Auslenkung und Abloesetempo im selben Verhaeltnis, keine Neigung (ZD1-1 a)
    const PluckPerformance h = performanceFrom(gestimmteWerte(vorlage("concert_harp"), false));
    const PluckNote hp = pluckNote(h, 60, -1, -18, 19200, 48000.0);
    REQUIRE(hp.errorText.empty());
    CHECK(hp.pluck.tempo / hp.pluck.displacement == doctest::Approx(2.0 / 0.004).epsilon(1e-12));
    CHECK(hp.pluck.tiltPerLevel == 0.0);
    // Saite und Bund aus der Note (ZK2 a): A3 (57) auf der D-Saite (Index 2, Bund 7) statt der G-Saite
    const PluckNote auf = pluckNote(g, 57, 2, 0, 19200, 48000.0);
    REQUIRE(auf.errorText.empty());
    CHECK(auf.bridgeKey == 50);
    CHECK(ff.bridgeKey == 55);
    CHECK(auf.strings.front().length == doctest::Approx(0.65 * std::exp2(-7.0 / 12.0)).epsilon(1e-12));
    CHECK_FALSE(pluckNote(g, 39, -1, 0, 19200, 48000.0).errorText.empty());  // unter der tiefsten Saite
    CHECK_FALSE(pluckNote(g, 57, 5, 0, 19200, 48000.0).errorText.empty());   // A3 liegt nicht auf der E4-Saite
    CHECK_FALSE(pluckNote(g, 57, -1, 0, 19200, 44100.0).errorText.empty());  // nur 48 kHz
    // der Nachklang: Vorlauf, dampingTime, 20 ms (ohne Steg)
    const auto k = kernVon("classical_guitar", false);
    const ToneJob a = singleNote(57, hzVon(57), 0, 19200, kFrames, 48000.0);
    CHECK(k->tail(a, 1 << 20) == static_cast<Frames>(std::ceil((kPreRoll + 0.08 + 0.02) * 48000.0)));
}

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: der Daempfer am Notenende (ZN1 a)")
{
    // der Leitwert: ueber die Rampe faellt die Saite um 60 dB — f₁ ∫₀^τ 20 lg ρ(t) dt, ρ = (1 − Z₀ G t/τ) / (1 + Z₀ G t/τ),
    // als Summe in 10 000 Schritten gegen −60 dB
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
    // zu wenige Umlaeufe: der staerkste Daempfer
    CHECK(conductanceForDecay(1.0, 30.0, 0.1) == doctest::Approx(0.999));
    // am Ton: nach dem Loslassen in dampingTime um rund 60 dB (die Saite allein klingt in der Zeit kaum ab)
    for (const char* name : {"classical_guitar", "harpsichord", "lute"})
    {
        CAPTURE(std::string(name));
        const auto k = kernVon(name, false);
        const int note = std::string(name) == "harpsichord" ? 60 : 57;
        const double daempfen = vorlage(name).performance.dampS;
        const Frames halten = 24000;  // 0,5 s
        const std::vector<float> t = ton(*k, note, 0, halten, 72000);
        const std::vector<float> frei = ton(*k, note, 0, 70000, 72000);
        const double los = kPreRoll + 0.5;
        const double vorher = rmsDb(t, los - 0.05, los), nachher = rmsDb(t, los + daempfen, los + daempfen + 0.05);
        const double freiAbfall = rmsDb(frei, los - 0.05, los) - rmsDb(frei, los + daempfen, los + daempfen + 0.05);
        MESSAGE(name << ": nach dem Loslassen " << vorher - nachher << " dB in " << daempfen << " s (ohne Daempfer " << freiAbfall << " dB)");
        CHECK(vorher - nachher - freiAbfall > 50.0);
        // vor dem Loslassen Bit fuer Bit wie ungedaempft
        const auto bis = static_cast<std::size_t>(los * 48000.0);
        CHECK(std::equal(t.begin(), t.begin() + static_cast<std::ptrdiff_t>(bis), frei.begin()));
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: der Bezug nach der Tafel, Ton und Kraft am Steg")
{
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const Values w = gestimmteWerte(v, true);
        const double bezug = std::get<double>(*w.find(kReference));
        CHECK(bezug > 0.0);
        // die Probe des Bezugs (Mitte des Umfangs, Stufe 0, 1 s): Spitze 0,5
        const auto k = cores().create(kCoreName, w);
        const ToneJob probe = referenceProbe(coreType().table, w);
        std::vector<float> t;
        k->compute(probe, t);
        float spitze = 0.0f;
        for (const float x : t) spitze = std::max(spitze, std::abs(x));
        CHECK(spitze == doctest::Approx(0.5).epsilon(1e-3));
        // die Kraft am Steg: eine, an der Taste des Stegpunkts, gleich dem Ton
        std::vector<BridgeForce> kr;
        k->computeAtBridge(probe, kr);
        REQUIRE(kr.size() == 1u);
        CHECK(kr.front().force == t);
        CHECK(kr.front().key >= 0);
    }
    // ohne Note still, Taste −1
    const auto k = kernVon("oud", false);
    ToneJob leer;
    leer.frames = 100;
    std::vector<BridgeForce> kr;
    k->computeAtBridge(leer, kr);
    REQUIRE(kr.size() == 1u);
    CHECK(kr.front().key == -1);
    CHECK(std::all_of(kr.front().force.begin(), kr.front().force.end(), [](float x) { return x == 0.0f; }));
}

TEST_CASE("InstrumentModels 34k-7d-4 Harfe Pedale — Diagramm, Vorschlag, Bisbigliando, Glissando, Spur, nicht spielbar")
{
    const Pedals cDur{0, 0, 0, 0, 0, 0, 0};
    const std::vector<int> saiten = harpStrings(24, 103, cDur);
    CHECK(saiten.size() == 47u);
    CHECK(saiten.front() == 24);
    bool ok = false;
    const Pedals d = suggestedPedals({62, 64, 66, 67, 69, 71, 73}, &ok);
    CHECK(ok);
    CHECK(d == Pedals{1, 0, 0, 1, 0, 0, 0});
    const Pedals eis{0, 0, 1, 0, 0, 0, 0};
    CHECK(stringsFor(65, eis).size() == 2u);
    CHECK_FALSE(playable(64, eis));
    const std::vector<int> gl = glissandoNotes(24, 103, 60, 72, cDur);
    CHECK(gl == std::vector<int>{60, 62, 64, 65, 67, 69, 71, 72});
    CHECK(glissandoNotes(24, 103, 72, 60, cDur).front() == 72);
    (void)suggestedPedals({60, 61, 62, 63, 64, 65, 66, 67}, &ok);
    CHECK_FALSE(ok);
    std::vector<PedalNote> chromatisch;
    for (int n = 60; n <= 72; ++n) chromatisch.push_back({0.25 * (n - 60), n});
    const std::vector<PedalPoint> spur = suggestedPedalLane(chromatisch);
    CHECK(spur.size() > 1u);
    for (const PedalNote& cn : chromatisch)
    {
        const PedalPoint* gilt = &spur.front();
        for (const PedalPoint& st : spur)
            if (st.abS <= cn.abS) gilt = &st;
        CAPTURE(cn.note);
        CHECK(playable(cn.note, gilt->pedals));
    }
    const std::vector<int> mitD = harpStrings(24, 103, d);
    CHECK(std::find(mitD.begin(), mitD.end(), 66) != mitD.end());
    CHECK(std::find(mitD.begin(), mitD.end(), 65) == mitD.end());
}

TEST_CASE("InstrumentModels S304 Register des Cembalos: die Saiten des 4' (GZ12 a, RG3 a)")
{
    double vorher = 10.0;
    for (int t = 29; t <= 89; ++t)
    {
        CAPTURE(t);
        const KeyString v = harpsichordFourFoot(t);
        CHECK(v.length < vorher);
        vorher = v.length;
        // eine Oktave ueber der Taste, am starren Steg gestimmt (EK1 a)
        CHECK(std::abs(centZwischen(roundtrip::fundamentalOfString(v.values, v.length), hzVon(t + 12))) < 0.3);  // der kausale Verlust zieht den Ton um bis 0,19 Cent
        const double anteil = 1.0 - v.pluckPoint / v.length;  // vom Sattel
        CHECK(anteil > 0.03);
        CHECK(anteil <= 0.5 + 1e-12);
        CHECK(v.values.diameter <= harpsichordString(t).values.diameter);
    }
    // gegen Taskin 1769 (c 605, c' 337, c'' 163 mm)
    CHECK(harpsichordFourFoot(48).length == doctest::Approx(0.605).epsilon(0.05));
    CHECK(harpsichordFourFoot(60).length == doctest::Approx(0.337).epsilon(0.05));
    CHECK(harpsichordFourFoot(72).length == doctest::Approx(0.163).epsilon(0.05));
}

TEST_CASE("InstrumentModels S304 Register des Cembalos: Schalter, Manuale, Koppel, Lautenzug (RG1 a bis RG3 a)")
{
    const std::shared_ptr<const ToneCore> k = kernVon("harpsichord");
    const CoreType& typ = coreType();
    // nur das Cembalo liest die Schalter
    for (const Preset& v : templates())
        for (const std::string_view name : kRegisterNames) CHECK(typ.readsLane(valuesOf(v), name) == (v.name == "harpsichord"));
    // die Pedale liest nur die Harfe
    for (const Preset& v : templates())
        for (const char* pedal : {"pedalC", "pedalB"}) CHECK(typ.readsLane(valuesOf(v), pedal) == (v.name == "concert_harp"));

    using Stand = std::vector<std::pair<const char*, double>>;
    const auto spiele = [&](int note, const Stand& stand, Manual manual = Manual::Bottom) {
        ToneJob a = singleNote(note, hzVon(note), 0, 19200, kFrames, 48000.0);
        a.notes.front().manual = manual;
        for (const auto& [name, wert] : stand) a.lanes.push_back({name, {{0, wert}}});
        std::vector<float> t;
        k->compute(a, t);
        return t;
    };
    const auto spitze = [](const std::vector<float>& t) {
        float m = 0.0f;
        for (const float x : t) m = std::max(m, std::abs(x));
        return static_cast<double>(m);
    };
    for (const int note : {41, 60, 77})
    {
        CAPTURE(note);
        // ohne Spur das hintere 8' allein
        const std::vector<float> hinten = spiele(note, {});
        CHECK(spitze(hinten) > 0.01);
        CHECK(spiele(note, {{"eightBack", 1.0}, {"eightFront", 0.0}, {"fourFoot", 0.0}}) == hinten);
        // kein Register an = stumm
        CHECK(spitze(spiele(note, {{"eightBack", 0.0}})) == 0.0);

        const std::vector<float> vorn = spiele(note, {{"eightBack", 0.0}, {"eightFront", 1.0}});
        const std::vector<float> vier = spiele(note, {{"eightBack", 0.0}, {"fourFoot", 1.0}});
        CHECK(spitze(vorn) > 0.01);
        CHECK(spitze(vier) > 0.003);
        CHECK(vorn != hinten);
        // die Tonhoehe: vorn dieselbe (−2 Cent), das 4' eine Oktave hoeher
        const auto hz = [&](const std::vector<float>& t, double soll) {
            const std::vector<double> d(t.begin(), t.end());
            const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, soll, 0.03, 0.35);
            return centZwischen(g.hz * std::sqrt(1.0 + g.stiffness), soll);
        };
        const double centHinten = hz(hinten, hzVon(note)), centVorn = hz(vorn, hzVon(note)), centVier = hz(vier, hzVon(note + 12));
        MESSAGE("Taste ", note, ": hinten ", centHinten, ", vorn ", centVorn, ", 4' ", centVier, " Cent; Spitze ", spitze(hinten), " / ",
                spitze(vorn), " / ", spitze(vier));
        CHECK(std::abs(centVorn - centHinten + 2.0) < 1.0);
        CHECK(std::abs(centVier) < 5.0);

        // am starren Steg sind die Register unabhaengig: zusammen klingt die Summe
        const std::vector<float> alle = spiele(note, {{"eightFront", 1.0}, {"fourFoot", 1.0}});
        double rest = 0.0;
        for (std::size_t i = 0; i < alle.size(); ++i) rest = std::max(rest, std::abs(double(alle[i]) - hinten[i] - vorn[i] - vier[i]));
        CHECK(rest < 1e-5);

        // das obere Manual hebt nur das vordere 8'; ohne Koppel spielt das untere es nicht
        CHECK(spitze(spiele(note, {}, Manual::Top)) == 0.0);
        CHECK(spiele(note, {{"eightFront", 1.0}, {"fourFoot", 1.0}}, Manual::Top) == vorn);
        CHECK(spiele(note, {{"eightFront", 1.0}, {"coupler", 0.0}}) == hinten);
        CHECK(spitze(spiele(note, {{"eightBack", 0.0}, {"eightFront", 1.0}, {"coupler", 0.0}})) == 0.0);

        // der Lautenzug wirkt auf das hintere 8', nicht auf die anderen (RG1 a)
        const std::vector<float> laute = spiele(note, {{"buffStop", 1.0}});
        CHECK(laute != hinten);  // wie stark er daempft, prueft 34k-7d-6
        CHECK(spiele(note, {{"eightBack", 0.0}, {"eightFront", 1.0}, {"buffStop", 1.0}}) == vorn);
        CHECK(spiele(note, {{"eightBack", 0.0}, {"fourFoot", 1.0}, {"buffStop", 1.0}}) == vier);
    }
}

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: Determinismus auf Threads")
{
    const auto k = kernVon("classical_guitar", false);
    const std::vector<float> a = ton(*k, 52, 0, 19200);
    std::vector<std::vector<float>> q(2);
    parallelJe(2, [&](std::size_t i) { q[i] = ton(*k, 52, 0, 19200); }, 2);
    CHECK(a == q[0]);
    CHECK(a == q[1]);
}

TEST_CASE("InstrumentModels 34k-7d-4 Kern pluckedString: die Abdruecke in werte/zupf_ic.txt (ZB1 a)")
{
    std::map<std::string, std::shared_ptr<const ToneCore>> kerne_;
    for (const Preset& v : templates()) kerne_[v.name] = kernVon(v.name, true);
    const std::vector<AbdruckFall> faelle = abdruckFaelle();
    std::vector<std::string> ist(faelle.size());
    parallelJe(faelle.size(), [&](std::size_t i) {
        const AbdruckFall& f = faelle[i];
        ist[i] = fingerprint(ton(*kerne_.at(f.vorlage), f.note, f.stufe, 19200));
    });
    if (const char* s = std::getenv("LUMIVIZ_ZUPF_ABDRUCK_SCHREIBEN"); s != nullptr && std::string(s) == "1")
    {
        std::ofstream o(abdruckDatei(), std::ios::binary);
        o << "# Abdruecke des Kerns pluckedString, Rechenfassung 2 (34k-7d-4, S224; ZB1 a) - vom Kern geschrieben, nicht von Hand\n"
             "# aendern: LUMIVIZ_ZUPF_ABDRUCK_SCHREIBEN=1 im Fall \"die Abdruecke in werte/zupf_ic.txt\" (test_InstrumentModelsZupf.cpp)\n"
             "# VERMERK: bis S224 trug diese Datei die Abdruecke der IC-Vorlage (Rechenfassung 1, InstrumentsCalculation 4409088,\n"
             "#   docs/modellierung/anbindung-ic/abdruck_zupf.cpp) - Beleg der Uebernahme J77, abgeschlossen; Rechenfassung 2 ersetzt\n"
             "#   sie (ZB1 a, Journal J81)\n"
             "# VERMERK: S229 die Harfe neu (HM2 a, Journal J82: Verlust der Metallsaiten)\n"
             "# VERMERK: S231 alle neu (EK1 a, Journal J83: jede Saite ueber ihren Zug auf den Grundton am starren Steg gestimmt)\n"
             "# VERMERK: S260 die Oud neu (GS7-3-1 a, Journal J94: 16 Buende, Tafel neu, Faelle an 36 / 56 / 76)\n"
             "# abdruck <name> <sha256>: je Vorlage tief / mitte / hoch, Stufe 0 / -9 / -18 (_s<betrag>), 0,4 s gehalten, 28800 Frames\n"
             "#   bei 48 kHz, ohne Steg im Auftrag (starrer Steg), mit der Tafel aus werte/zupf_umlauf.json und dem Bezug nach der Tafel\n";
        for (std::size_t i = 0; i < faelle.size(); ++i) o << "abdruck " << faelle[i].name << " " << ist[i] << "\n";
        MESSAGE("geschrieben: " << abdruckDatei().string());
        return;
    }
    std::map<std::string, std::string> soll;
    std::ifstream f(abdruckDatei());
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, name, wert;
        if (z >> art >> name >> wert && art == "abdruck") soll[name] = wert;
    }
    REQUIRE_MESSAGE(soll.size() == faelle.size(), "werte/zupf_ic.txt passt nicht - LUMIVIZ_ZUPF_ABDRUCK_SCHREIBEN=1 schreibt sie neu");
    for (std::size_t i = 0; i < faelle.size(); ++i)
    {
        CAPTURE(faelle[i].name);
        CHECK(ist[i] == soll[faelle[i].name]);
    }
}

TEST_CASE("InstrumentModels 34k-3 zweite Tonhoehenmessung: Grundton aus den Teiltoenen ohne und mit schwachem Grundton")
{
    using lumi::measure::fundamentalFromPartials;
    // (1) ohne Grundton: G2 + 13,7 Cent, Teiltoene 2 … 10, Rauschen −80 dB
    {
        const double f0 = hzVon(43) * std::exp2(13.7 / 1200.0);
        std::vector<std::pair<int, double>> tt;
        for (int k = 2; k <= 10; ++k) tt.emplace_back(k, 1.0 / k);
        const std::vector<double> t = teiltonTon(f0, 0.0, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, hzVon(43));
        REQUIRE(g.found);
        MESSAGE("ohne Grundton: " << centZwischen(g.hz, f0) << " Cent daneben aus " << g.partials << " Teiltoenen, B = " << g.stiffness);
        CHECK(std::abs(centZwischen(g.hz, f0)) < 1.0);
        CHECK(g.partials == 9);
        // YIN (B2) als Median der stimmhaften Rahmen (nur Zahl)
        const lumi::measure::Pitch y = lumi::measure::pitch(t, 48000, 30.0, 3000.0);
        std::vector<double> hz;
        for (const double x : y.hz)
            if (x > 0.0) hz.push_back(x);
        if (!hz.empty())
        {
            std::nth_element(hz.begin(), hz.begin() + hz.size() / 2, hz.end());
            MESSAGE("YIN am selben Ton: " << centZwischen(hz[hz.size() / 2], f0) << " Cent (Median)");
        }
    }
    // (2) schwacher Grundton (−40 dB) an einer steifen Saite: A1 − 21,3 Cent, B = 3·10⁻⁴, Teiltoene 1 … 12
    {
        const double f0 = hzVon(33) * std::exp2(-21.3 / 1200.0);
        std::vector<std::pair<int, double>> tt = {{1, 0.01}};
        for (int k = 2; k <= 12; ++k) tt.emplace_back(k, 1.0 / k);
        const std::vector<double> t = teiltonTon(f0, 3e-4, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, hzVon(33));
        REQUIRE(g.found);
        MESSAGE("schwacher Grundton, steif: " << centZwischen(g.hz, f0) << " Cent daneben aus " << g.partials << " Teiltoenen, B = " << g.stiffness);
        CHECK(std::abs(centZwischen(g.hz, f0)) < 1.0);
        CHECK(g.stiffness == doctest::Approx(3e-4).epsilon(0.1));
    }
    // (3) die Schaetzung 40 Cent daneben: der zweite Durchgang findet den Ton
    {
        const double f0 = hzVon(57);
        std::vector<std::pair<int, double>> tt;
        for (int k = 2; k <= 8; ++k) tt.emplace_back(k, 1.0);
        const std::vector<double> t = teiltonTon(f0, 0.0, tt, 1e-4);
        const lumi::measure::Fundamental g = fundamentalFromPartials(t, 48000, f0 * std::exp2(40.0 / 1200.0));
        REQUIRE(g.found);
        CHECK(std::abs(centZwischen(g.hz, f0)) < 1.0);
    }
    // (4) ohne Signal nichts
    CHECK_FALSE(fundamentalFromPartials(std::vector<double>(28800, 0.0), 48000, 110.0).found);
    CHECK_FALSE(fundamentalFromPartials(std::vector<double>(2000, 0.0), 48000, 110.0).found);
}

TEST_CASE("InstrumentModels 34k-7d-4 zweite Tonhoehenmessung an den Toenen der fuenf (nur Zahlen)")
{
    // die Pruefung ±10 Cent an jeder Taste kommt mit 34k-7f; hier, wie weit Rechenfassung 2 mit starrem Steg liegt
    for (const Preset& v : templates())
    {
        const auto k = kernVon(v.name, false);
        const int n = v.performance.noteMax - v.performance.noteMin + 1;
        std::vector<double> cent(static_cast<std::size_t>(n), 0.0);
        parallelJe(static_cast<std::size_t>(n), [&](std::size_t i) {
            const int note = v.performance.noteMin + static_cast<int>(i);
            const std::vector<float> t = ton(*k, note, 0, 28800);
            const std::vector<double> d(t.begin(), t.end());
            const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, hzVon(note));
            cent[i] = g.found ? centZwischen(g.hz, hzVon(note)) : 1e9;
        });
        double schlimmste = 0.0;
        int wo = v.performance.noteMin, ueber10 = 0, ohne = 0;
        for (int i = 0; i < n; ++i)
        {
            const double c = cent[static_cast<std::size_t>(i)];
            if (c > 1e8)
            {
                ++ohne;
                continue;
            }
            if (std::abs(c) > 10.0) ++ueber10;
            if (std::abs(c) > std::abs(schlimmste))
            {
                schlimmste = c;
                wo = v.performance.noteMin + i;
            }
        }
        MESSAGE(v.name << ": " << n << " Tasten, schlimmste " << schlimmste << " Cent an " << wo << ", ueber 10 Cent " << ueber10
                       << ", ohne Ergebnis " << ohne);
        CHECK(ohne == 0);
    }
}

namespace
{
constexpr Frames kS = 48000;  // eine Sekunde im Takt des Kerns

ChainNote kettenNote(Frames beginn, Frames ende, int note, int saite, int bund, Slur bindung = Slur::New)
{
    ChainNote n;
    n.start = beginn;
    n.end = ende;
    n.note = note;
    n.hz = hzVon(note);
    n.stringIndex = saite;
    n.fret = bund;
    n.slur = bindung;
    return n;
}

ToneJob ketteAuftrag(std::vector<ChainNote> noten, Frames frames, std::vector<Lane> spuren = {})
{
    ToneJob a;
    a.rate = 48000.0;
    a.frames = frames;
    a.notes = std::move(noten);
    a.lanes = std::move(spuren);
    return a;
}

std::vector<float> tonVon(const ToneCore& k, const ToneJob& a)
{
    std::vector<float> t;
    k.compute(a, t);
    return t;
}

/// Die Tonhoehe gegen `note` in Cent, aus den Teiltoenen im Ausschnitt ab `ab` fuer `dauer` Sekunden.
double centAm(const std::vector<float>& t, double ab, double dauer, int note)
{
    const std::vector<double> d(t.begin(), t.end());
    const lumi::measure::Fundamental g = lumi::measure::fundamentalFromPartials(d, 48000, hzVon(note), ab, dauer);
    REQUIRE(g.found);
    return centZwischen(g.hz, hzVon(note));
}
}  // namespace

TEST_CASE("InstrumentModels 34k-8c Lagelauf: der Verzug des Glieds zwischen den Stellen des Rasters")
{
    // Gitarre Saite 1 (Chor 5, E4): ein Bend von Bund 5 um einen Halbton laeuft ueber das Raster 5 … 6; zwischen den Stellen
    // gegen `filterAn` an der genauen Lage
    const PluckPerformance s = performanceFrom(gestimmteWerte(vorlage("classical_guitar"), false));
    const auto e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(), [](const RoundTripEntry& u) { return u.course == 5 && u.string == 0; });
    REQUIRE(e != s.roundTrip.end());
    roundtrip::StringTable tafel = e->table;
    tafel.frets = s.stringSet.frets;
    tafel.scaleLength = s.stringSet.scaleLength;
    const roundtrip::StringValues& werte = s.stringSet.courses[5].strings[0].values;
    const HandPath weg(48000.0, 69, {}, {{0, 0.0}, {kS, 1.0}}, false, 20.0);
    const PlacementRun lauf(tafel, werte, 5.0, weg, 96);
    REQUIRE(lauf.valid());
    CHECK(lauf.placementAt(0) == doctest::Approx(5.0));
    CHECK(lauf.placementAt((96 + kS) * 2) == doctest::Approx(6.0));
    double schlimmste = 0.0;
    for (const double lage : {5.0, 5.03, 5.0625, 5.37, 5.5, 5.81, 5.99})
    {
        CAPTURE(lage);
        const std::optional<roundtrip::RoundTripFilter> ist = lauf.filterAn(lage);
        const std::optional<roundtrip::RoundTripFilter> soll = roundtrip::filterAn(tafel, werte, lage);
        REQUIRE(ist.has_value());
        REQUIRE(soll.has_value());
        CHECK(ist->chain == soll->chain);
        CHECK(ist->loss == soll->loss);
        // der Unterschied im Verzug des Glieds gegen die Periode des Grundtons, in Cent
        const double periode = roundtrip::kRate / roundtrip::fundamentalOfString(werte, lauf.lengthAt(lage));
        const double d = (ist->delayWhole + ist->termDelay) - (soll->delayWhole + soll->termDelay);
        const double cent = 1200.0 / std::numbers::ln2 * d / periode;
        schlimmste = std::max(schlimmste, std::abs(cent));
        CHECK(std::abs(cent) < 0.01);
    }
    MESSAGE("Raster " << kPlacementGrid << " Halbton: groesster Unterschied " << schlimmste << " Cent");
}

TEST_CASE("InstrumentModels 34k-8c Kette am Kern: Bend, Slide, Legato, Vibrato am starren Steg (GZ9 a, ZG3 b)")
{
    const auto k = kernVon("classical_guitar", false);
    const Frames lang = 16 * kS / 10;  // 1,6 s

    SUBCASE("Bend um zwei Halbtoene: am Ziel ±10 Cent")
    {
        // Saite 1 (Chor 5, E4), Bund 7 (B4), Bend 0,3 … 0,6 s auf +200 Cent
        const ToneJob a = ketteAuftrag({kettenNote(0, 15 * kS / 10, 71, 5, 7)}, lang,
                                          {Lane{std::string(lane::kBend), {{3 * kS / 10, 0.0}, {6 * kS / 10, 200.0}}}});
        CHECK(checkJob(a).empty());
        const std::vector<float> t = tonVon(*k, a);
        const double vorher = centAm(t, 0.05, 0.2, 71), ziel = centAm(t, 0.9, 0.5, 73);
        const double frisch = centAm(ton(*k, 73, 0, 15 * kS / 10, lang, 5), 0.9, 0.5, 73);
        MESSAGE("Bend: vorher " << vorher << " Cent an 71, am Ziel " << ziel << " Cent an 73, frisch angeschlagen " << frisch);
        CHECK(std::abs(vorher) <= 10.0);
        CHECK(std::abs(ziel) <= 10.0);
        CHECK(std::abs(ziel - frisch) <= 1.0);  // am starren Steg wie die gegriffene Hoehe (S200: 0,1 Cent)
    }
    SUBCASE("Slide ueber fuenf Buende: am Ziel ±10 Cent")
    {
        // Saite 3 (Chor 3, G3), Bund 2 → 7
        const ToneJob a = ketteAuftrag({kettenNote(0, 3 * kS / 10, 57, 3, 2), kettenNote(3 * kS / 10, 15 * kS / 10, 62, 3, 7, Slur::Slide)}, lang);
        CHECK(checkJob(a).empty());
        const std::vector<float> t = tonVon(*k, a);
        const double vorher = centAm(t, 0.03, 0.15, 57), ziel = centAm(t, 0.8, 0.6, 62);
        const double frisch = centAm(ton(*k, 62, 0, 15 * kS / 10, lang, 3), 0.8, 0.6, 62);
        MESSAGE("Slide: vorher " << vorher << " Cent an 57, am Ziel " << ziel << " Cent an 62, frisch angeschlagen " << frisch);
        CHECK(std::abs(vorher) <= 10.0);
        CHECK(std::abs(ziel) <= 10.0);
        CHECK(std::abs(ziel - frisch) <= 1.0);
    }
    SUBCASE("Legato: die Hand springt, am Ziel ±10 Cent")
    {
        const ToneJob a = ketteAuftrag({kettenNote(0, 3 * kS / 10, 69, 5, 5), kettenNote(3 * kS / 10, 15 * kS / 10, 71, 5, 7, Slur::Legato)}, lang);
        const std::vector<float> t = tonVon(*k, a);
        const double ziel = centAm(t, 0.5, 0.6, 71);
        const double frisch = centAm(ton(*k, 71, 0, 15 * kS / 10, lang, 5), 0.5, 0.6, 71);
        MESSAGE("Legato: am Ziel " << ziel << " Cent an 71, frisch angeschlagen " << frisch);
        CHECK(std::abs(ziel) <= 10.0);
        CHECK(std::abs(ziel - frisch) <= 1.0);
    }
    SUBCASE("Vibrato: die Hoehe schwingt um die Note")
    {
        const ToneJob a = ketteAuftrag({kettenNote(0, 15 * kS / 10, 69, 5, 5)}, lang, {Lane{std::string(lane::kVibrato), {{0, 30.0}}}});
        const std::vector<float> t = tonVon(*k, a);
        const double mitte = centAm(t, 0.2, 1.0, 69);
        double tief = 1e9, hoch = -1e9;
        for (double ab = 0.2; ab < 1.2; ab += 0.02)
        {
            const double c = centAm(t, ab, 0.06, 69);
            tief = std::min(tief, c);
            hoch = std::max(hoch, c);
        }
        MESSAGE("Vibrato 30 Cent: im Mittel " << mitte << " Cent, in 60 ms von " << tief << " bis " << hoch);
        CHECK(std::abs(mitte) <= 10.0);
        CHECK(hoch - tief >= 15.0);
    }
    SUBCASE("ohne Bewegung Bit fuer Bit wie die einzelne Note; eine Spur ohne Punkte bewegt nichts")
    {
        const std::vector<float> einzeln = ton(*k, 69, 0, kS / 2, kS, 5);
        CHECK(tonVon(*k, ketteAuftrag({kettenNote(0, kS / 2, 69, 5, 5)}, kS, {Lane{std::string(lane::kBend), {}}})) == einzeln);
        // eine neu angeschlagene zweite Note gehoert nicht zur Kette (der Kern rechnet die erste)
        CHECK(tonVon(*k, ketteAuftrag({kettenNote(0, kS / 2, 69, 5, 5), kettenNote(kS / 4, kS / 2, 71, 5, 7)}, kS)) == einzeln);
    }
    SUBCASE("eine gebundene Note auf einer anderen Saite: still")
    {
        const std::vector<float> t =
            tonVon(*k, ketteAuftrag({kettenNote(0, 3 * kS / 10, 69, 5, 5), kettenNote(3 * kS / 10, kS, 71, 4, 12, Slur::Legato)}, kS));
        CHECK(std::all_of(t.begin(), t.end(), [](float x) { return x == 0.0f; }));
    }
    SUBCASE("in Stuecken Bit fuer Bit wie am Stueck (NK1 a)")
    {
        const ToneJob a = ketteAuftrag({kettenNote(0, 3 * kS / 10, 57, 3, 2), kettenNote(3 * kS / 10, kS, 62, 3, 7, Slur::Slide)}, kS,
                                          {Lane{std::string(lane::kVibrato), {{0, 20.0}}}});
        std::vector<BridgeForce> ganz;
        k->computeAtBridge(a, ganz);
        const std::unique_ptr<BridgeCalculation> r = k->beginAtBridge(a);
        REQUIRE(r);
        std::vector<float> stuecke;
        for (Frames f = 0; f < a.frames; f += 1000)
        {
            std::vector<BridgeForce> teil;
            r->advance(std::min<Frames>(1000, a.frames - f), teil);
            stuecke.insert(stuecke.end(), teil.front().force.begin(), teil.front().force.end());
        }
        CHECK(stuecke == ganz.front().force);
    }
}

TEST_CASE("InstrumentModels 34k-8c Kette am Kern: Laute mit Chor, Oud ohne Buende, Harfe ohne Satz")
{
    const Frames lang = 16 * kS / 10;
    SUBCASE("Laute: Bend an einem Chor aus zwei Saiten")
    {
        const PluckPerformance& s = vorlage("lute").performance;
        std::size_t c = 0;
        while (c < s.stringSet.courses.size() && s.stringSet.courses[c].strings.size() < 2) ++c;
        REQUIRE(c < s.stringSet.courses.size());
        const int note = s.stringSet.courses[c].openNote + 5;
        CAPTURE(c);
        const auto k = kernVon("lute", false);
        const ToneJob a = ketteAuftrag({kettenNote(0, 15 * kS / 10, note, static_cast<int>(c), 5)}, lang,
                                          {Lane{std::string(lane::kBend), {{3 * kS / 10, 0.0}, {5 * kS / 10, 100.0}}}});
        const std::vector<float> t = tonVon(*k, a);
        const double ziel = centAm(t, 0.8, 0.6, note + 1);
        const double frisch = centAm(ton(*k, note + 1, 0, 15 * kS / 10, lang, static_cast<int>(c)), 0.8, 0.6, note + 1);
        MESSAGE("Laute Chor " << c << ": am Ziel " << ziel << " Cent, frisch angeschlagen " << frisch);
        CHECK(std::abs(ziel) <= 10.0);
        CHECK(std::abs(ziel - frisch) <= 1.0);
    }
    SUBCASE("Oud: ein Slide ohne Buende, am Ziel ±10 Cent")
    {
        const PluckPerformance& s = vorlage("oud").performance;
        REQUIRE(s.stringSet.fretless);
        const int c = 3;
        const int note = s.stringSet.courses[3].openNote + 2;
        const auto k = kernVon("oud", false);
        const ToneJob a = ketteAuftrag({kettenNote(0, 3 * kS / 10, note, c, 2), kettenNote(6 * kS / 10, lang, note + 4, c, 6, Slur::Slide)}, lang);
        const std::vector<float> t = tonVon(*k, a);
        const double ziel = centAm(t, 0.9, 0.6, note + 4);
        MESSAGE("Oud: am Ziel " << ziel << " Cent");
        CHECK(std::abs(ziel) <= 10.0);
    }
    SUBCASE("Harfe: gebundene Noten aendern nichts (kein Saitensatz)")
    {
        const auto k = kernVon("concert_harp", false);
        const std::vector<float> einzeln = tonVon(*k, ketteAuftrag({kettenNote(0, kS / 2, 60, -1, -1)}, kS));
        CHECK(tonVon(*k, ketteAuftrag({kettenNote(0, kS / 2, 60, -1, -1), kettenNote(kS / 4, kS, 62, -1, -1, Slur::Legato)}, kS,
                                      {Lane{std::string(lane::kBend), {{0, 100.0}}}})) == einzeln);
    }
}

TEST_CASE("InstrumentModels 34k-8c Rechenzeit der Kette (nur Zahlen)")
{
    const auto k = kernVon("classical_guitar", false);
    const Frames lang = 2 * kS;
    // je drei Laeufe, das kleinste; Aufbau (beginneAmSteg) und Schleife getrennt — Sekunden nur im selben Lauf vergleichen
    const auto zeit = [&](const ToneJob& a) {
        std::pair<double, double> best{1e9, 1e9};
        for (int r = 0; r < 3; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            const std::unique_ptr<BridgeCalculation> s = k->beginAtBridge(a);
            const auto t1 = std::chrono::steady_clock::now();
            std::vector<BridgeForce> kraft;
            s->advance(a.frames, kraft);
            const auto t2 = std::chrono::steady_clock::now();
            best.first = std::min(best.first, std::chrono::duration<double>(t1 - t0).count());
            best.second = std::min(best.second, std::chrono::duration<double>(t2 - t1).count());
        }
        return best;
    };
    const auto fest = zeit(ketteAuftrag({kettenNote(0, lang, 69, 5, 5)}, lang));
    const auto bend = zeit(ketteAuftrag({kettenNote(0, lang, 69, 5, 5)}, lang, {Lane{std::string(lane::kBend), {{kS / 4, 0.0}, {kS / 2, 200.0}}}}));
    const auto vibrato = zeit(ketteAuftrag({kettenNote(0, lang, 69, 5, 5)}, lang, {Lane{std::string(lane::kVibrato), {{0, 30.0}}}}));
    const auto zeile = [&](const std::string& was, std::pair<double, double> z) {
        MESSAGE(was << ": Aufbau " << z.first << " s, Schleife " << z.second << " s = " << 100.0 * z.second / 2.0 << " % der Echtzeit");
    };
    MESSAGE("Gitarre 69 auf Saite 1, 2 s am starren Steg, je das kleinste aus drei Laeufen:");
    zeile("fest", fest);
    zeile("Bend 0,25 … 0,5 s", bend);
    zeile("Vibrato 30 Cent", vibrato);
    CHECK(vibrato.second > 0.0);
}
