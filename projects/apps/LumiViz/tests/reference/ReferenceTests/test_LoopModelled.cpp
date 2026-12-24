/**
 ****************************************************************************************
 * @file   test_LoopModelled.cpp
 * @brief  Loop, S182: die Loops der Instrumente mit Kern unter `asset/loop/modelled_instruments/` (Entscheide Patrik
 *         IL1 a, IL2 a, IL3 a; Skript `asset/loop/make_modelled_loops.py`; seit S192 auch die Zungen aus 34j)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Aufbau:** je Instrument mit Kern genau ein Loop der Nuancen `<instrument>.lvloop`, das Ensemble, die Beispiele je
 *   Klasse und `full/nocturne_demo` — alle mitgeliefert (`asset/Asset.cmake`), lesbar ohne Bericht; jede Note im Umfang
 *   aus der Tafel des Instruments.
 * - **Spielweisen (IL2 a):** die Spielweisen der Instrumente stehen als Drum-Spuren mit festem `coreTracks` (TM2 a).
 *   Fuer `bar`, `hammerString`, `struckString` und `freeReed` ist dieser Weg sonst ungeprueft — ein Name, den der Kern nicht liest,
 *   aendert nichts (Fall „34h-5 Spielweise im Klang“). Deshalb hier je Spur der Ton mit und ohne ihre Werte, und der
 *   Unterschied muss hoerbar sein: die Energie der Differenz mindestens −40 dB unter der des Tons ohne. Die Zahlen je
 *   Spur stehen in der Ausgabe.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Articulation.hpp"
#include "loop/TimeLane.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

using namespace lumi::loop;

namespace
{

const QString kFolder = QStringLiteral("asset/loop/modelled_instruments/");

/// Die Instrumente, die einen Kern rechnen — wie `ALLE` in `make_modelled_loops.py`.
const QStringList kWithCore = {
    QStringLiteral("grand_piano"),         QStringLiteral("upright_piano"),      QStringLiteral("honky_tonk_piano"),
    QStringLiteral("electric_grand_piano"), QStringLiteral("marimba"),           QStringLiteral("vibraphone"),
    QStringLiteral("xylophone"),           QStringLiteral("glockenspiel"),       QStringLiteral("tubular_bells"),
    QStringLiteral("celesta"),             QStringLiteral("kalimba"),            QStringLiteral("tine_electric_piano"),
    QStringLiteral("reed_electric_piano"), QStringLiteral("bass_drum"),          QStringLiteral("snare_drum"),
    QStringLiteral("low_tom"),             QStringLiteral("conga"),              QStringLiteral("bongo"),
    QStringLiteral("tabla"),               QStringLiteral("timpani"),            QStringLiteral("clavinet_modal"),
    QStringLiteral("accordion"),           QStringLiteral("harmonium"),          QStringLiteral("melodica"),
    QStringLiteral("harmonica"),           QStringLiteral("harpsichord"),        QStringLiteral("concert_harp"),
    QStringLiteral("classical_guitar"),    QStringLiteral("lute"),               QStringLiteral("oud"),
    QStringLiteral("trombone"),            QStringLiteral("trumpet"),  // 34m-10 (AL1 a)
    QStringLiteral("alphorn"),  // 34m-10, S274 (LR11-2 a)
};

/// 34k-10 (ZL1 a): die Zupfinstrumente mit Saitensatz — ihr Muster *Techniques* ist ein Instrument-Muster.
const QStringList kWithStrings = {QStringLiteral("classical_guitar"), QStringLiteral("lute"), QStringLiteral("oud")};

/// Ein Loop aus einem Muster, ueber Planung (mit der Auskunft der Instrumente) und Rechenkern gerechnet — wie im Programm.
std::vector<float> computeAsInProgram(const Pattern& m, double bpm)
{
    Loop loop;
    loop.bpm = bpm;
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, 48000, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

Instrument readInstrument(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
    i.name = name;
    return i;
}

/// Der Umfang aus der Tafel der Datei (`coreParams` `noteMin`/`noteMax`, KL4 a).
std::pair<int, int> keyRangeFrom(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    REQUIRE(f.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue& s : root.value(QStringLiteral("layers")).toArray())
    {
        const QJsonObject values = s.toObject().value(QStringLiteral("coreParams")).toObject();
        if (values.isEmpty()) continue;
        auto value = [&](const char* k) {
            const QJsonValue v = values.value(QLatin1String(k));
            return static_cast<int>(std::lround(v.isObject() ? v.toObject().value(QStringLiteral("value")).toDouble() : v.toDouble()));
        };
        return {value("noteMin"), value("noteMax")};
    }
    FAIL("no core layer: " << name.toStdString());
    return {0, 0};
}

/// Energie der Differenz zur Energie von `bezug`, in dB (beide Kanaele, der kuerzere mit Stille verlaengert).
double distanceDb(const Sound& reference, const Sound& different)
{
    const std::size_t n = std::max(reference.data.size(), different.data.size());
    double e = 0.0, d = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double a = i < reference.data.size() ? reference.data[i] : 0.0;
        const double b = i < different.data.size() ? different.data[i] : 0.0;
        e += a * a;
        d += (a - b) * (a - b);
    }
    if (d <= 0.0) return -1000.0;
    return 10.0 * std::log10(d / std::max(e, 1e-30));
}

}  // namespace

TEST_CASE("Modelled loops S182 structure: one loop of the nuances per instrument with a core; all bundled and readable")
{
    const QStringList delivered = looptest::bundledLoops();
    QStringList here;
    for (const QString& p : delivered)
        if (p.contains(QStringLiteral("/modelled_instruments/"))) here << QFileInfo(p).absoluteFilePath();

    QStringList expected;
    for (const QString& name : kWithCore) expected << name;
    expected << QStringLiteral("modelled_ensemble") << QStringLiteral("grand_piano_demo") << QStringLiteral("bars_demo")
             << QStringLiteral("membrane_demo") << QStringLiteral("keys_demo") << QStringLiteral("free_reeds_demo")
             << QStringLiteral("half_pedal_demo")                  // S306 (HP7-3 a)
             << QStringLiteral("plucked_strings_demo")             // 34k-10
             << QStringLiteral("classical_guitar_melody_demo")     // S254 von Hand, S260 als Beispiel
             << QStringLiteral("brass_demo")                       // 34m-10 (AL1 a)
             << QStringLiteral("alphorn_demo")                     // 34m-10, S274
             << QStringLiteral("alphorn_breath_demo");             // S283 (A1 a, A2 a): mit Atmung und Lippe
    for (const QString& name : expected)
        CHECK_MESSAGE(here.contains(QFileInfo(kFolder + name + QStringLiteral(".lvloop")).absoluteFilePath()), name.toStdString());
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/nocturne_demo.lvloop")).absoluteFilePath()),
                  "full/nocturne_demo");
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/impromptu_op86_demo.lvloop")).absoluteFilePath()),
                  "full/impromptu_op86_demo");  // S259 (GS-5-9)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/touchiat_remel_maia_demo.lvloop")).absoluteFilePath()),
                  "full/touchiat_remel_maia_demo");  // S260 (GS-6)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/maple_leaf_rag_demo.lvloop")).absoluteFilePath()),
                  "full/maple_leaf_rag_demo");  // S261 (GS-3)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/entertainer_demo.lvloop")).absoluteFilePath()),
                  "full/entertainer_demo");  // S261 (GS-3)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/capricho_arabe_demo.lvloop")).absoluteFilePath()),
                  "full/capricho_arabe_demo");  // S262 (GS-4)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/etude_op10_4_demo.lvloop")).absoluteFilePath()),
                  "full/etude_op10_4_demo");  // S264 (CH3 a, ET1 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/nihavend_pesrev_demo.lvloop")).absoluteFilePath()),
                  "full/nihavend_pesrev_demo");  // S264 (GS-6, PS1-1 a, PS2-1 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/prelude_op28_4_demo.lvloop")).absoluteFilePath()),
                  "full/prelude_op28_4_demo");  // S264 (CH5 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/prelude_op28_15_demo.lvloop")).absoluteFilePath()),
                  "full/prelude_op28_15_demo");  // S264 (CH5 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/nocturne_cis_moll_demo.lvloop")).absoluteFilePath()),
                  "full/nocturne_cis_moll_demo");  // S268 (BA1 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/ballade_op23_demo.lvloop")).absoluteFilePath()),
                  "full/ballade_op23_demo");  // S268 (BA1 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/guilmant_morceau_op88_demo.lvloop")).absoluteFilePath()),
                  "full/guilmant_morceau_op88_demo");  // S276 (34m-10b, GSB3 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/arban_fantaisie_brillante_demo.lvloop")).absoluteFilePath()),
                  "full/arban_fantaisie_brillante_demo");  // S276 (34m-10b, GSB2 a)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/kuehreihen_appenzeller_demo.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_demo");  // S277 (34m-10b, GSB4 a, KH1 a)
    // S283 kam `full/kuehreihen_appenzeller_breath_demo` dazu; seit 6E-1 a (S284) atmet das Stueck selbst, die Datei entfaellt
    // S281 (TE2 a): die Loops von Patrik — der Kühreihen mit mehreren Stimmen und ein Versuch mit Atem und Lippe
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/kuehreihen_appenzeller_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_demo2");
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("trumpet_experiment.lvloop")).absoluteFilePath()),
                  "trumpet_experiment");
    // S284: Patriks Fassung des Kühreihen mit Atmung (seit 17.12.)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/kuehreihen_appenzeller_breath_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_breath_demo2");
    // S286: Patriks Melodie am Klavier und am Alphorn (mit dem stummen F4, Taste 65) und die Kopie mit dem F4 ueber die Linie
    // lip an Taste 66 — der Pruefstein fuer 34m-10g-3 (heute springt der Ton dort auf den tieferen Naturton)
    // S288: dazu Patriks zweite Fassung am Alphorn (seit 18.12.)
    for (const char* name : {"piano_PN_edit", "Alphorn_PN_edit", "Alphorn_PN_edit_lip_F4", "Alphorn_PN_edit2"})
        CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QString::fromLatin1(name) + QStringLiteral(".lvloop")).absoluteFilePath()), name);
    CHECK(here.size() == expected.size() + 22);

    std::map<QString, std::pair<int, int>> keyRange;
    for (const QString& name : kWithCore) keyRange[name] = keyRangeFrom(name);
    for (const QString& filePath : here)
    {
        CAPTURE(filePath.toStdString());
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK_MESSAGE(report.isEmpty(), report.join(QStringLiteral("; ")).toStdString());
        for (const Pattern& m : loop.pattern)
        {
            const auto u = keyRange.find(m.instrument);
            if (m.art != PatternKind::Instrument || u == keyRange.end()) continue;
            for (const Note& n : m.notes)
            {
                CHECK_MESSAGE(n.height >= u->second.first, m.name.toStdString() << " " << n.height);
                CHECK_MESSAGE(n.height <= u->second.second, m.name.toStdString() << " " << n.height);
            }
        }
    }
}

TEST_CASE("Modelled loops S182 articulations (IL2 a): every drum track with coreTracks changes the tone audibly")
{
    std::map<QString, Instrument> instruments;
    int checked = 0;
    std::set<QString> withArticulation;
    for (const QString& name : kWithCore)
    {
        const QString filePath = kFolder + name + QStringLiteral(".lvloop");
        Loop loop;
        REQUIRE_MESSAGE(loadLoop(filePath, loop), filePath.toStdString());
        for (const Pattern& m : loop.pattern)
        {
            if (m.art != PatternKind::Drumkit) continue;
            for (const Track& s : m.lanes)
            {
                if (s.coreTracks.empty()) continue;
                REQUIRE(s.instrument == name);
                if (!instruments.count(name)) instruments.emplace(name, readInstrument(name));
                const Instrument& inst = instruments.at(name);
                ToneSpec without;
                without.instrument = inst.name;
                without.height = s.height;
                without.durationMs = s.durationMs;
                ToneSpec with = without;
                with.coreTracks = s.coreTracks;
                const double db = distanceDb(renderTone(inst, without, 48000), renderTone(inst, with, 48000));
                MESSAGE(name.toStdString() << " / " << s.name.toStdString() << ": difference " << db << " dB");
                CHECK_MESSAGE(db > -40.0, name.toStdString() << " / " << s.name.toStdString());
                ++checked;
                withArticulation.insert(name);
            }
        }
    }
    MESSAGE(checked << " articulations on " << withArticulation.size() << " instruments");
    // S187 (nach HS-3 a): `LUMIVIZ_IL2_PROBE=<instrument>` misst den Daempfer je Taste und Laenge (nur Zahlen)
    if (const QString probe = qEnvironmentVariable("LUMIVIZ_IL2_PROBE"); !probe.isEmpty())
    {
        const Instrument inst = readInstrument(probe);
        for (const double pressure : {0.5, 0.0})
            for (const int height : {60, 72, 84, 96})
                for (const int duration : {150, 300, 600})
                {
                    ToneSpec without;
                    without.instrument = inst.name;
                    without.height = height;
                    without.durationMs = duration;
                    ToneSpec with = without;
                    with.coreTracks = coreLanesFromJson(QJsonObject{{QStringLiteral("damperPressure"), pressure}});
                    MESSAGE(probe.toStdString() << " damperPressure " << pressure << " key " << height << " " << duration << " ms: "
                                                << distanceDb(renderTone(inst, without, 48000), renderTone(inst, with, 48000)) << " dB");
                }
    }
    // alle ausser dem CP-70 (er hat nur Sustain), dem Fluegel (una corda mit `softFactor` 1 ohne Wirkung) und der
    // Kalimba (gezupft) — S182; was die Werte aus IC heute abschalten, steht in make_modelled_loops.py. S192 (34j-9): die
    // vier Zungen mit Vibrato, Akkordeon und Melodica dazu mit dem halb geschlossenen Ventil
    CHECK(withArticulation.size() == 22);
    for (const char* without : {"electric_grand_piano", "grand_piano", "kalimba"}) CHECK_MESSAGE(!withArticulation.count(QLatin1String(without)), without);
}

TEST_CASE("Modelled loops 34k-10 articulations of the string instruments (ZL1 a): each one changes the tone against Normal through planning and loop core")
{
    // Muster *Techniques* von Gitarre, Laute, Oud: je Spielweise ein halber Takt (8 Schritte), der erste *Normal*. Gerechnet
    // wird je Spielweise ein Loop mit nur ihren Noten (A) gegen einen mit der Note *Normal* an derselben Stelle (B: Down, ohne
    // die Spur Vibrato) — so traegt kein Nachklang der vorigen Spielweise in den Vergleich. Grenze wie IL2 a: −40 dB.
    constexpr int kHalf = 8;
    int checked = 0;
    for (const QString& name : kWithStrings)
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(kFolder + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
        REQUIRE(t != loop.pattern.end());
        REQUIRE(t->art == PatternKind::Instrument);
        const int articulationCount = t->bars * 16 / kHalf;
        CHECK(articulationCount == 10);
        const auto inWindow = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->notes)
                if (x.step >= i * kHalf && x.step < (i + 1) * kHalf) n.push_back(x);
            return n;
        };
        const std::vector<Note> normal = inWindow(0);
        REQUIRE(normal.size() == 1);
        const Stroke* bottom = strokeAt(*t, 0);
        for (int i = 1; i < articulationCount; ++i)
        {
            Pattern a = *t;
            a.notes = inWindow(i);
            if (a.notes.empty()) continue;  // eine Weise, die das Skript nicht setzt
            Pattern b = *t;
            Note n = normal.front();
            n.step += i * kHalf;
            b.notes = {n};
            b.timeLanes = TimeLanes{};
            b.strokes.clear();
            if (bottom != nullptr)
            {
                Stroke u = *bottom;
                u.step = n.step;
                b.strokes.push_back(u);
            }
            const std::vector<float> ta = computeAsInProgram(a, loop.bpm);
            const std::vector<float> tb = computeAsInProgram(b, loop.bpm);
            Sound ka, kb;
            ka.data = ta;
            kb.data = tb;
            const double db = distanceDb(kb, ka);
            MESSAGE(name.toStdString() << " Weise " << i << " (step " << i * kHalf << ", " << a.notes.size() << " notes): difference " << db << " dB");
            CHECK_MESSAGE(db > -40.0, name.toStdString() << " Weise " << i);
            ++checked;
        }
    }
    CHECK(checked == 27);
}

TEST_CASE("Modelled loops 34k-10 harp and harpsichord: Sustain in bar 4 lets them ring (laissez vibrer)")
{
    // ohne Saitensatz wirken Artikulationen nicht (Note::artikulationen) — *laissez vibrer* ist dort Sustain
    for (const QString& name : {QStringLiteral("concert_harp"), QStringLiteral("harpsichord")})
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(kFolder + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Notes"); });
        REQUIRE(t != loop.pattern.end());
        // S304: das Cembalo zeigt dort seine Registrierungen
        CHECK(std::any_of(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); }) ==
              (name == QStringLiteral("harpsichord")));
        Pattern with = *t;
        with.notes.clear();
        for (const Note& n : t->notes)
            if (n.step >= 48 && n.step < 56) with.notes.push_back(n);  // das Arpeggio in Takt 4
        REQUIRE(with.notes.size() == 4);
        REQUIRE_FALSE(with.timeLanes.from(ControlLane::Sustain).empty());
        CHECK(with.timeLanes.from(ControlLane::Expression).empty());  // EX1 a
        Pattern without = with;
        without.timeLanes = TimeLanes{};
        Sound ka, kb;
        ka.data = computeAsInProgram(with, loop.bpm);
        kb.data = computeAsInProgram(without, loop.bpm);
        const double db = distanceDb(kb, ka);
        MESSAGE(name.toStdString() << " Sustain against without: difference " << db << " dB");
        CHECK(db > -40.0);
    }
}

TEST_CASE("Modelled loops S304 registrations of the harpsichord (RG1 a; RG2 a): each one changes the tone against 8' back through planning and loop core")
{
    // Muster *Techniques*: je Registrierung ein Dreiklang auf einem halben Takt, der erste mit der Vorgabe. Gerechnet wie das
    // Blech: nur seine Noten mit den Spuren des Musters gegen denselben Dreiklang ohne Spuren und auf dem unteren Manual.
    constexpr int kHalf = 8;
    Loop loop;
    REQUIRE(loadLoop(kFolder + QStringLiteral("harpsichord.lvloop"), loop));
    const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
    REQUIRE(t != loop.pattern.end());
    REQUIRE(t->bars * 16 / kHalf == 8);
    int top = 0;
    for (int i = 0; i < 8; ++i)
    {
        CAPTURE(i);
        Pattern a = *t;
        a.notes.clear();
        for (const Note& n : t->notes)
            if (n.step >= i * kHalf && n.step < (i + 1) * kHalf) a.notes.push_back(n);
        REQUIRE(a.notes.size() == 3);
        Pattern b = a;
        b.timeLanes = TimeLanes{};
        for (Note& n : b.notes)
        {
            top += (n.articulations & kUpperManual) != 0 ? 1 : 0;
            n.articulations = 0;
        }
        Sound ka, kb;
        ka.data = computeAsInProgram(a, loop.bpm);
        kb.data = computeAsInProgram(b, loop.bpm);
        const double db = distanceDb(kb, ka);
        MESSAGE("Registration " << i << ": difference " << db << " dB");
        if (i == 0)
            CHECK(db < -100.0);  // die Vorgabe
        else
            CHECK(db > -40.0);
    }
    CHECK(top == 3);
}

TEST_CASE("Modelled loops 34m-10 articulations of the brass (AL1 a): each one changes the tone against Normal through planning and loop core")
{
    // Muster *Techniques* von Posaune und Trompete: je Spielweise ein halber Takt (8 Schritte), der erste *Normal*. Gerechnet
    // wird je Spielweise ein Loop mit nur ihren Noten und den Spuren des Musters (Vibrato, mute, wah) gegen einen mit der Note
    // *Normal* an derselben Stelle ohne Spuren — wie 34k-10. Grenze wie IL2 a: −40 dB. Dazu: jede Note auf einer spielbaren
    // Taste (NT1 a) und die Schalter `mute` 1 … 3 aus der Datei (SR2 a).
    constexpr int kHalf = 8;
    const std::map<QString, int> articulationCountPer = {{QStringLiteral("alphorn"), 6}, {QStringLiteral("trombone"), 10}, {QStringLiteral("trumpet"), 6}};
    int checked = 0;
    for (const auto& [name, articulationCount] : articulationCountPer)
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(kFolder + name + QStringLiteral(".lvloop"), loop));
        const std::vector<lumi::core_models::PlayableKey> playable = corePlayableKeys(readInstrument(name));
        REQUIRE_FALSE(playable.empty());
        for (const Pattern& m : loop.pattern)
            for (const Note& n : m.notes) CHECK_MESSAGE(keyIsSounding(playable, n.height), m.name.toStdString() << " " << n.height);
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
        REQUIRE(t != loop.pattern.end());
        REQUIRE(t->art == PatternKind::Instrument);
        CHECK(t->bars * 16 / kHalf >= articulationCount);
        if (name == QStringLiteral("trombone"))
        {
            const auto mute = std::find_if(t->timeLanes.switchControl.begin(), t->timeLanes.switchControl.end(),
                                           [](const SwitchLane& s) { return s.art == QStringLiteral("mute"); });
            REQUIRE(mute != t->timeLanes.switchControl.end());
            CHECK(mute->points == std::vector<LanePoint>{{48.0, 1.0}, {56.0, 2.0}, {64.0, 3.0}});
        }
        const auto inWindow = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->notes)
                if (x.step >= i * kHalf && x.step < (i + 1) * kHalf) n.push_back(x);
            return n;
        };
        const std::vector<Note> normal = inWindow(0);
        REQUIRE(normal.size() == 1);
        for (int i = 1; i < articulationCount; ++i)
        {
            Pattern a = *t;
            a.notes = inWindow(i);
            REQUIRE_FALSE(a.notes.empty());
            Pattern b = *t;
            Note n = normal.front();
            n.step += i * kHalf;
            b.notes = {n};
            b.timeLanes = TimeLanes{};
            Sound ka, kb;
            ka.data = computeAsInProgram(a, loop.bpm);
            kb.data = computeAsInProgram(b, loop.bpm);
            const double db = distanceDb(kb, ka);
            MESSAGE(name.toStdString() << " Weise " << i << " (step " << i * kHalf << ", " << a.notes.size() << " notes): difference " << db << " dB");
            CHECK_MESSAGE(db > -40.0, name.toStdString() << " Weise " << i);
            ++checked;
        }
    }
    CHECK(checked == 19);  // S274: dazu das Alphorn mit fuenf gegen Normal (Fall, Doit, Growl, Legato, Vibrato)
}
