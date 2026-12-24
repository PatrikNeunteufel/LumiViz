/**
 ****************************************************************************************
 * @file   test_InstrumentStimmen.cpp
 * @brief  Stufe 34f-3/34f-4: gestimmte Werte und der Bezug als Werkzeug, und ihr Waechter ueber die mitgelieferten
 *         Instrumente (docs/audio/Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton und ohne Engine. Ein Pruefkern (`testTuned`: ein Sinus, dessen Frequenz eine gestimmte Kurve traegt, mit
 * einem Bezug `outputReference`) zeigt Stimmen, Abdruck, Bezug und wann der Waechter rot wird. Der Waechter selbst
 * liest jede `asset/loop/instruments/*.lvinst` vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten): kein
 * gestimmter Wert veraltet (ueber den Abdruck, ohne zu rechnen), der Bezug gleich dem neu gerechneten. Heute traegt kein
 * mitgeliefertes Instrument gestimmte Werte oder einen Bezug (die Klassen kommen ab 34g) — dann meldet er das.
 * Rot: `InstrumentTuneTool <datei.lvinst> --bezug`, danach `python asset/loop/instrument_katalog.py`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Instrument.hpp"
#include "loop/KernDatei.hpp"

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
using lumi::messung::GestimmteWerte;
using lumi::messung::Stimmer;

namespace
{

/// Roh hat der Ton die Amplitude 3 — der Bezug wird 6.
constexpr double kRoh = 3.0;

class Gestimmt final : public ToneCore
{
public:
    explicit Gestimmt(const Values& w) : m_t60(w.number("t60")), m_bezug(w.number("outputReference")), m_tonhoehe(w.curve("pitch")) {}

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override
    {
        return std::min<Frames>(maximum, std::llround(m_t60 * job.rate));
    }

    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities*) const override
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        for (const ChainNote& n : job.notes)
        {
            const double hz = valueAtNote(m_tonhoehe, n.note, Scale::Logarithmic);
            for (Frames f = n.start; f < job.frames; ++f)
            {
                const double t = static_cast<double>(f - n.start) / job.rate;
                tone[static_cast<std::size_t>(f)] +=
                    static_cast<float>(kRoh * std::exp(-kLn1000 * t / m_t60) * std::sin(2.0 * std::numbers::pi * hz * t + 0.5) / m_bezug);
            }
        }
    }

private:
    double m_t60, m_bezug;
    Curve m_tonhoehe;
};

ParameterSpec zahl(std::string name, double von, double bis, double vorgabe, bool klangbestimmend = true)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = "Main";
    a.art = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.from = von;
    a.to = bis;
    a.defaultValue = vorgabe;
    a.evidenceLevel = EvidenceLevel::Source;
    a.definesSound = klangbestimmend;
    a.sources = {"lumiviz"};
    return a;
}

CoreType pruefTyp()
{
    CoreType t;
    t.table.core = "testTuned";
    t.table.title = "Test tuned";
    t.table.noteMin = 48;
    t.table.noteMax = 72;
    t.table.groups = {"Main"};
    t.table.values.push_back(zahl("t60", 0.1, 10.0, 2.0));
    t.table.values.push_back(zahl("outputReference", 1e-6, 1e6, 1.0, false));
    ParameterSpec p;
    p.name = "pitch";
    p.title = "Pitch";
    p.group = "Main";
    p.art = ValueKind::Curve;
    p.rendering = Rendering::Curve;
    p.unit = "Hz";
    p.from = 1.0;
    p.to = 20000.0;
    p.defaultValue = Curve{};
    p.tuned = true;
    t.table.values.push_back(p);
    t.table.referenceValue = "outputReference";
    t.info.computePath = ComputePath::Note;
    t.create = [](const Values& w) { return std::make_shared<const Gestimmt>(w); };
    return t;
}

/// Der Stimmer des Pruefkerns: die Tonhoehe je Note gleichstufig, um t60 Cent hoeher (damit sie an t60 haengt).
Stimmer pruefStimmer(int* aufrufe = nullptr)
{
    return Stimmer{"testTuned", [aufrufe](const Factory&, const Values& w, const std::vector<std::string>&) {
                       if (aufrufe != nullptr) ++*aufrufe;
                       Curve k;
                       k.evidenceLevel = EvidenceLevel::Calculation;
                       k.origin = "tuned by the test tuner";
                       k.sources = {"lumiviz"};
                       for (int n = 48; n <= 72; n += 12) k.points.push_back({n, 440.0 * std::exp2((n - 69 + w.number("t60") / 100.0) / 12.0)});
                       return GestimmteWerte{{"pitch", k}};
                   }};
}

Values anfang()
{
    Values w;
    w.set("t60", 2.0);
    w.set("outputReference", 1.0);
    w.set("pitch", Curve{});
    return w;
}

}  // namespace

TEST_CASE("Instrument Stimmen 34f: die Tafel mit Bezug ist gueltig, die Probe liegt in der Mitte bei Stufe 0")
{
    const CoreType t = pruefTyp();
    CHECK(checkTable(t.table).empty());
    const ToneJob p = referenceProbe(t.table);
    REQUIRE(p.notes.size() == 1);
    CHECK(p.notes.front().note == 60);
    CHECK(p.notes.front().hz == doctest::Approx(261.6255653).epsilon(1e-9));
    CHECK(p.velocityLevel == 0);
    CHECK(p.frames == 48000);
    // ein Bezug, der keine Zahl ist, macht die Tafel ungueltig
    CoreType falsch = pruefTyp();
    falsch.table.referenceValue = "pitch";
    CHECK_FALSE(checkTable(falsch.table).empty());
    // der Bezug zaehlt nicht zum Abdruck des gestimmten Werts
    Values a = anfang(), b = anfang();
    b.set("outputReference", 7.0);
    CHECK(inputsFingerprint(t.table, a, "pitch") == inputsFingerprint(t.table, b, "pitch"));
    b.set("t60", 3.0);
    CHECK(inputsFingerprint(t.table, a, "pitch") != inputsFingerprint(t.table, b, "pitch"));
}

TEST_CASE("Instrument Stimmen 34f: stimmen, Abdruck merken, Bezug setzen — danach nichts veraltet")
{
    Factory fabrik;
    REQUIRE(fabrik.registerType(pruefTyp()).empty());
    int aufrufe = 0;
    const std::vector<Stimmer> liste{pruefStimmer(&aufrufe)};
    Values w = anfang();
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w) == std::vector<std::string>{"pitch"});

    const lumi::messung::StimmBericht b = lumi::messung::stimmeUndNormiere(fabrik, liste, "testTuned", w, false, true);
    CHECK(b.fehler.empty());
    CHECK(b.gestimmt == std::vector<std::string>{"pitch"});
    CHECK(aufrufe == 1);
    REQUIRE(b.mitBezug);
    CHECK(b.bezugVorher == 1.0);
    CHECK(b.bezug == doctest::Approx(kRoh / kNormPeak).epsilon(0.01));
    CHECK(b.geaendert());
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());
    CHECK_FALSE(lumi::messung::bezugVeraltet(fabrik, "testTuned", w));

    // ein zweiter Lauf tut nichts (der Bezug ist derselbe Bit fuer Bit)
    const lumi::messung::StimmBericht zweit = lumi::messung::stimmeUndNormiere(fabrik, liste, "testTuned", w, false, true);
    CHECK(zweit.gestimmt.empty());
    CHECK(aufrufe == 1);
    CHECK_FALSE(zweit.geaendert());
    // mit `alle` stimmt er trotzdem
    CHECK(lumi::messung::stimmeUndNormiere(fabrik, liste, "testTuned", w, true, false).gestimmt == std::vector<std::string>{"pitch"});
    CHECK(aufrufe == 2);
}

TEST_CASE("Instrument Stimmen 31g: das Signal haelt an — in Pool-Aufgaben, durch catch(std::exception), die Werte bleiben; ohne es Bit fuer Bit gleich")
{
    Factory fabrik;
    REQUIRE(fabrik.registerType(pruefTyp()).empty());
    // mit einem Signal, das nie steht, dasselbe wie ohne
    Values ohne = anfang(), mit = anfang();
    std::atomic<bool> signal{false};
    (void)lumi::messung::stimmeUndNormiere(fabrik, {pruefStimmer()}, "testTuned", ohne, true, true);
    const lumi::messung::StimmBericht b = lumi::messung::stimmeUndNormiere(fabrik, {pruefStimmer()}, "testTuned", mit, true, true, &signal);
    CHECK_FALSE(b.abgebrochen);
    CHECK(b.geaendert());
    CHECK(mit == ohne);
    // das Signal kommt mitten im Stimmen, zwei Pools tief; wer std::exception faengt, faengt den Abbruch nicht
    std::atomic<int> danach{0};
    const Stimmer lang{"testTuned", [&](const Factory&, const Values&, const std::vector<std::string>&) -> GestimmteWerte {
                           lumi::messung::parallelAbbrechbar(4, [&](std::size_t) {
                               lumi::messung::parallelAbbrechbar(1000, [&](std::size_t i) {
                                   try
                                   {
                                       if (i == 20) signal = true;
                                       std::this_thread::sleep_for(std::chrono::milliseconds(1));
                                       lumi::messung::pruefeAbbruch();
                                   }
                                   catch (const std::exception&)
                                   {
                                   }
                                   ++danach;
                               });
                           });
                           return {};
                       }};
    Values w = mit;
    w.set("t60", 3.0);
    const Values vorher = w;
    const lumi::messung::StimmBericht ab = lumi::messung::stimmeUndNormiere(fabrik, {lang}, "testTuned", w, false, true, &signal);
    CHECK(ab.abgebrochen);
    CHECK_FALSE(ab.geaendert());
    CHECK(ab.fehler.empty());
    CHECK(w == vorher);
    CHECK(danach < 4000);
    CHECK(lumi::messung::abbruchSignal() == nullptr);  // der Bereich ist zu
    CHECK_NOTHROW(lumi::messung::pruefeAbbruch());
}

TEST_CASE("Instrument Stimmen 31g: jeder eingebaute Stimmer endet bald nach dem Signal")
{
    // das Vibraphon (gestrichen), das Akkordeon, die Harfe (je Taste), die Laute (je Saite), die Posaune — jedes ganz neu gestimmt
    for (const char* name : {"vibraphone", "accordion", "concert_harp", "lute", "trombone"})
    {
        CAPTURE(name);
        lumi::loop::Instrument inst;
        REQUIRE_MESSAGE(lumi::loop::ladeInstrument(QStringLiteral("asset/loop/instruments/%1.lvinst").arg(QLatin1String(name)), inst),
                        "nicht gefunden — aus dem Projekt-Root starten");
        const lumi::loop::Schicht& schicht = inst.schichten.front();
        Values w = schicht.kernWerte;
        std::atomic<bool> signal{false}, fertig{false};
        lumi::messung::StimmBericht b;
        std::thread faden([&] {
            b = lumi::messung::stimmeUndNormiere(kerne(), lumi::messung::stimmer(), schicht.kernName.toStdString(), w, true, true, &signal);
            fertig = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        const bool zuFrueh = fertig;
        const auto t0 = std::chrono::steady_clock::now();
        signal = true;
        faden.join();
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK_FALSE(zuFrueh);
        CHECK(b.abgebrochen);
        CHECK(w == schicht.kernWerte);
        // geprueft wird je gerechnetem Ton: ein gestrichener Ton des Vibraphons braucht im Testing-Bau (MSVC, Asserts) 4–5 s
#ifdef NDEBUG
        CHECK(s < 2.0);
#else
        CHECK(s < 10.0);
#endif
        MESSAGE(name << ": angehalten nach " << s << " s");
    }
}

TEST_CASE("Instrument Stimmen 34f: der Waechter wird rot bei veralteter Stimmung und veraltetem Bezug")
{
    Factory fabrik;
    REQUIRE(fabrik.registerType(pruefTyp()).empty());
    const std::vector<Stimmer> liste{pruefStimmer()};
    Values w = anfang();
    (void)lumi::messung::stimmeUndNormiere(fabrik, liste, "testTuned", w, false, true);
    REQUIRE(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());

    Values stimmung = w;
    stimmung.set("t60", 3.0);  // eine Eingabe der Stimmung geaendert
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", stimmung) == std::vector<std::string>{"pitch"});

    Values bezug = w;
    bezug.set("outputReference", w.number("outputReference") * 1.01);
    double neu = 0.0;
    CHECK(lumi::messung::bezugVeraltet(fabrik, "testTuned", bezug, 1e-12, &neu));
    CHECK(neu == doctest::Approx(w.number("outputReference")).epsilon(1e-12));

    // ohne Stimmer fuer einen Kern mit gestimmten Werten: ein Fehler, nichts gesetzt
    Values ohne = anfang();
    const lumi::messung::StimmBericht b = lumi::messung::stimmeUndNormiere(fabrik, {}, "testTuned", ohne, false, true);
    CHECK_FALSE(b.fehler.empty());
    CHECK(b.gestimmt.empty());
}

TEST_CASE("Instrument Stimmen 34g: gestimmte Werte in Reihenfolge — der spaetere wird mit dem frueheren neu gestimmt (KS2 a)")
{
    // der Pruefkern mit einem zweiten gestimmten Wert nach `pitch`, der an ihm haengt
    CoreType t = pruefTyp();
    ParameterSpec fenster = t.table.values[2];
    REQUIRE(fenster.name == "pitch");
    fenster.name = "pitchWindow";
    fenster.dependsOn = {"pitch"};
    t.table.values.push_back(fenster);
    REQUIRE(checkTable(t.table).empty());
    Factory fabrik;
    REQUIRE(fabrik.registerType(t).empty());
    int aufrufe = 0;
    const Stimmer s{"testTuned", [&aufrufe](const Factory&, const Values& w, const std::vector<std::string>& namen) {
                        ++aufrufe;
                        // der Stimmer rechnet die Kette selbst: erst `pitch` (oder der, der in den Werten steht), daraus
                        // das Fenster
                        const bool pitchNeu = std::find(namen.begin(), namen.end(), "pitch") != namen.end();
                        Curve p;
                        p.evidenceLevel = EvidenceLevel::Calculation;
                        if (pitchNeu)
                            for (int n = 48; n <= 72; n += 12) p.points.push_back({n, 440.0 * std::exp2((n - 69 + w.number("t60") / 100.0) / 12.0)});
                        else
                            p = w.curve("pitch");
                        Curve f;
                        f.evidenceLevel = EvidenceLevel::Calculation;
                        for (const NoteValue& q : p.points) f.points.push_back({q.note, 1.01 * q.value});
                        GestimmteWerte g;
                        if (pitchNeu) g.emplace_back("pitch", p);
                        g.emplace_back("pitchWindow", f);
                        return g;
                    }};
    Values w = anfang();
    w.set("pitchWindow", Curve{});
    const lumi::messung::StimmBericht erst = lumi::messung::stimmeUndNormiere(fabrik, {s}, "testTuned", w, false, false);
    CHECK(erst.fehler.empty());
    CHECK(erst.gestimmt == std::vector<std::string>{"pitch", "pitchWindow"});
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());

    // nur `pitch` veraltet (sein Abdruck passt nicht mehr): das Fenster wird mitgestimmt
    w.rememberFingerprint("pitch", "falsch");
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w) == std::vector<std::string>{"pitch"});
    const lumi::messung::StimmBericht zweit = lumi::messung::stimmeUndNormiere(fabrik, {s}, "testTuned", w, false, false);
    CHECK(zweit.gestimmt == std::vector<std::string>{"pitch", "pitchWindow"});
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());

    // aendert sich `pitch` von Hand, veraltet das Fenster (es haengt an ihm), `pitch` selbst nicht
    Curve hand = w.curve("pitch");
    hand.points.front().value *= 1.001;
    w.set("pitch", hand);
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w) == std::vector<std::string>{"pitchWindow"});
    const lumi::messung::StimmBericht dritt = lumi::messung::stimmeUndNormiere(fabrik, {s}, "testTuned", w, false, false);
    CHECK(dritt.gestimmt == std::vector<std::string>{"pitchWindow"});
    CHECK(aufrufe == 3);
    // das Fenster folgt dem Wert von Hand
    CHECK(w.curve("pitchWindow").points.front().value == doctest::Approx(1.01 * hand.points.front().value).epsilon(1e-15));
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());
}

TEST_CASE("Instrument Stimmen 34f: der Waechter ueber die mitgelieferten Instrumente")
{
    const QStringList dateien = QDir(QStringLiteral("asset/loop/instruments")).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!dateien.isEmpty(), "asset/loop/instruments nicht gefunden — aus dem Projekt-Root starten");
    int geprueft = 0, mitStimmung = 0, mitBezug = 0;
    std::vector<std::string> veraltet;
    for (const QString& d : dateien)
    {
        QFile f(QStringLiteral("asset/loop/instruments/") + d);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue& s : o.value(QStringLiteral("layers")).toArray())
        {
            const QJsonObject schicht = s.toObject();
            if (!schicht.contains(QStringLiteral("core"))) continue;
            const std::string kern = schicht.value(QStringLiteral("core")).toString().toStdString();
            const CoreType* typ = lumi::core_models::kerne().type(kern);
            REQUIRE_MESSAGE(typ != nullptr, d.toStdString() << ": unbekannter Kern " << kern);
            const Values w = lumi::loop::werteAusJson(typ->table, schicht.value(QStringLiteral("coreParams")).toObject());
            ++geprueft;
            bool gestimmt = false;
            for (const ParameterSpec& a : typ->table.values) gestimmt = gestimmt || a.tuned;
            mitStimmung += gestimmt ? 1 : 0;
            mitBezug += typ->table.referenceValue.empty() ? 0 : 1;
            for (const std::string& n : lumi::messung::veralteteWerte(lumi::core_models::kerne(), kern, w)) veraltet.push_back(d.toStdString() + " " + n);
            if (lumi::messung::bezugVeraltet(lumi::core_models::kerne(), kern, w)) veraltet.push_back(d.toStdString() + " " + typ->table.referenceValue);
        }
    }
    MESSAGE(geprueft << " Kern-Schichten geprueft, " << mitStimmung << " mit gestimmten Werten, " << mitBezug << " mit Bezug");
    CHECK(geprueft >= 1);  // heute der Fluegel, ohne beides
    std::string text;
    for (const std::string& v : veraltet) text += "\n  " + v;
    CHECK_MESSAGE(veraltet.empty(), "veraltet — InstrumentTuneTool <datei> --bezug, dann python asset/loop/instrument_katalog.py:" << text);
}

TEST_CASE("Instrument Stimmen 34k-7d: eine gestimmte Liste — stimmen, Abdruck, Waechter, Datei (ZK1 a)")
{
    // der Pruefkern mit einer gestimmten Liste nach `pitch` (wie die Tafel des Umlauf-Filters: Eintraege je Taste)
    CoreType t = pruefTyp();
    ParameterSpec tafel;
    tafel.name = "loopTable";
    tafel.title = "Loop table";
    tafel.group = "Main";
    tafel.art = ValueKind::List;
    tafel.rendering = Rendering::Dialog;
    ParameterSpec taste;
    taste.name = "key";
    taste.title = "Key";
    taste.art = ValueKind::Integer;
    taste.rendering = Rendering::Control;
    taste.from = 0.0;
    taste.to = 127.0;
    taste.defaultValue = std::int64_t{60};
    tafel.fields.push_back(taste);
    tafel.fields.push_back(zahl("radius", 0.0, 1.0, 0.5));
    tafel.entriesMax = 128;
    tafel.defaultValue = List{};
    tafel.tuned = true;
    tafel.dependsOn = {"t60"};
    t.table.values.push_back(tafel);
    REQUIRE(checkTable(t.table).empty());
    Factory fabrik;
    REQUIRE(fabrik.registerType(t).empty());

    int aufrufe = 0;
    const Stimmer s{"testTuned", [&aufrufe](const Factory& f, const Values& w, const std::vector<std::string>& namen) {
                        GestimmteWerte g = pruefStimmer().stimme(f, w, namen);
                        ++aufrufe;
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
    Values w = anfang();
    w.set("loopTable", List{});
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w) == std::vector<std::string>{"pitch", "loopTable"});
    const lumi::messung::StimmBericht b = lumi::messung::stimmeUndNormiere(fabrik, {s}, "testTuned", w, false, true);
    CHECK(b.fehler.empty());
    CHECK(b.gestimmt == std::vector<std::string>{"pitch", "loopTable"});
    CHECK(aufrufe == 1);
    REQUIRE(w.list("loopTable").entries.size() == 3);
    CHECK(w.list("loopTable").entries[1].integer("key") == 60);
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", w).empty());

    // durch die Datei (`coreParams` der .lvinst) und zurueck: Werte und Abdruecke gleich, nichts veraltet
    // (die Abdruecke stehen in der Datei als Objekt — sie kommen nach Namen geordnet zurueck, darum je Name verglichen)
    const Values zurueck = lumi::loop::werteAusJson(t.table, lumi::loop::werteAlsJson(t.table, w));
    CHECK(zurueck.fields == w.fields);
    CHECK(zurueck.fingerprintOf("pitch") == w.fingerprintOf("pitch"));
    CHECK(zurueck.fingerprintOf("loopTable") == w.fingerprintOf("loopTable"));
    CHECK(zurueck.fingerprintOf("loopTable").size() == 64);
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", zurueck).empty());

    // eine Eingabe der Stimmung geaendert: beide veraltet, die Liste wird neu gestimmt
    Values neu = w;
    neu.set("t60", 3.0);
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", neu) == std::vector<std::string>{"pitch", "loopTable"});
    (void)lumi::messung::stimmeUndNormiere(fabrik, {s}, "testTuned", neu, false, false);
    CHECK(neu.list("loopTable").entries[0].number("radius") == doctest::Approx(0.87).epsilon(1e-12));
    CHECK(lumi::messung::veralteteWerte(fabrik, "testTuned", neu).empty());
}
