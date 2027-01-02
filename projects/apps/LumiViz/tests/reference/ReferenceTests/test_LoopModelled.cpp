/**
 ****************************************************************************************
 * @file   test_LoopModelled.cpp
 * @brief  Loop, S182: the loops of the instruments with a core under `asset/loop/modelled_instruments/` (decisions Patrik
 *         IL1 a, IL2 a, IL3 a; script `asset/loop/make_modelled_loops.py`; since S192 also the reeds from 34j)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Reads from the working directory — start the test exe from the project root.
 *
 * - **Structure:** per instrument with a core exactly one loop of the nuances `<instrument>.lvloop`, the ensemble, the
 *   examples per family and `full/nocturne_demo` — all bundled (`asset/Asset.cmake`), readable without a report; every
 *   note within the key range from the table of the instrument.
 * - **Articulations (IL2 a):** the articulations of the instruments are drum tracks with fixed `coreTracks` (TM2 a).
 *   For `bar`, `hammerString`, `struckString` and `freeReed` this path is otherwise unchecked — a name that the core
 *   does not read changes nothing (case "34h-5 articulation in the sound"). Hence here per track the tone with and
 *   without its values, and the difference must be audible: the energy of the difference at least −40 dB below that of
 *   the tone without. The numbers per track are in the output.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/BowPlan.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Articulation.hpp"
#include "loop/TimeLane.hpp"

#include <QCoreApplication>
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

/// The instruments that compute a core — like `ALL` in `make_modelled_loops.py`.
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
    QStringLiteral("violin"),              QStringLiteral("viola"),              QStringLiteral("cello"),  // 36-10e
    QStringLiteral("violin_section"),      QStringLiteral("viola_section"),      QStringLiteral("cello_section"),
    QStringLiteral("clarinet"),            QStringLiteral("soprano_saxophone"),  QStringLiteral("alto_saxophone"),  // 37-9
    QStringLiteral("tenor_saxophone"),     QStringLiteral("oboe"),               QStringLiteral("bassoon"),
    QStringLiteral("flute"),               QStringLiteral("alto_flute"),         QStringLiteral("shakuhachi"),  // 38-9
    QStringLiteral("pipe_organ"),
};

/// 34k-10 (ZL1 a): the plucked instruments with a string set — their pattern *Techniques* is an instrument pattern.
const QStringList kWithStrings = {QStringLiteral("classical_guitar"), QStringLiteral("lute"), QStringLiteral("oud")};

/// A loop made of one pattern, computed via planning (with the information of the instruments) and compute core — as in
/// the program.
std::vector<float> computeAsInProgram(const Pattern& m, double bpm, bool remember = false)
{
    Loop loop;
    loop.bpm = bpm;
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, 48000, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure, remember);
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

/// The key range from the table of the file (`coreParams` `noteMin`/`noteMax`, KL4 a).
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

/// Energy of the difference relative to the energy of `reference`, in dB (both channels, the shorter one extended with
/// silence).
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
             << QStringLiteral("classical_guitar_melody_demo")     // S254 by hand, S260 as an example
             << QStringLiteral("brass_demo")                       // 34m-10 (AL1 a)
             << QStringLiteral("alphorn_demo")                     // 34m-10, S274
             << QStringLiteral("alphorn_breath_demo")              // S283 (A1 a, A2 a): with breathing and lip
             << QStringLiteral("bowed_strings_demo")               // S323 (36-10e)
             << QStringLiteral("woodwinds_demo")                   // S326 (37-9)
             << QStringLiteral("flutes_demo");                     // S331 (38-9)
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
    for (const char* name : {"full/mozart_kv525_1_demo", "full/mozart_kv525_2_demo", "full/mozart_kv525_3_demo",
                             "full/mozart_kv525_4_demo",  // S323 (36-11, BO49 a)
                             "full/mozart_kv498_1_demo", "full/mozart_kv498_2_demo", "full/mozart_kv498_3_demo",  // S326 (37-10, RO31 a)
                             "full/mozart_kv285_1_demo", "full/mozart_kv285_2_demo", "full/mozart_kv285_3_demo"})  // S331 (38-10, FL44 a)
        CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QString::fromLatin1(name) + QStringLiteral(".lvloop")).absoluteFilePath()), name);
    // S283 added `full/kuehreihen_appenzeller_breath_demo`; since 6E-1 a (S284) the piece breathes by itself, the file
    // is dropped S281 (TE2 a): the loops by Patrik — the Kühreihen with several voices and an attempt with breath and lip
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/kuehreihen_appenzeller_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_demo2");
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("trumpet_experiment.lvloop")).absoluteFilePath()),
                  "trumpet_experiment");
    // S284: Patrik's version of the Kühreihen with breathing (since 17 Dec)
    CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QStringLiteral("full/kuehreihen_appenzeller_breath_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_breath_demo2");
    // S286: Patrik's melody on the piano and on the alphorn (with the silent F4, key 65) and the copy with the F4 via
    // the line lip at key 66 — the touchstone for 34m-10g-3 (today the tone jumps there to the lower natural tone)
    // S288: plus Patrik's second version on the alphorn (since 18 Dec)
    for (const char* name : {"piano_PN_edit", "Alphorn_PN_edit", "Alphorn_PN_edit_lip_F4", "Alphorn_PN_edit2"})
        CHECK_MESSAGE(here.contains(QFileInfo(kFolder + QString::fromLatin1(name) + QStringLiteral(".lvloop")).absoluteFilePath()), name);
    CHECK(here.size() == expected.size() + 32);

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
            if (m.kind != PatternKind::Instrument || u == keyRange.end()) continue;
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
            if (m.kind != PatternKind::Drumkit) continue;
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
    // S187 (after HS-3 a): `LUMIVIZ_IL2_PROBE=<instrument>` measures the damper per key and length (numbers only)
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
    // all except the CP-70 (it has only Sustain), the grand piano (una corda with `softFactor` 1 without effect) and the
    // kalimba (plucked) — S182; what the values from IC switch off today is in make_modelled_loops.py. S192 (34j-9): the
    // four reeds with vibrato, accordion and melodica also with the half-closed valve
    CHECK(withArticulation.size() == 22);
    for (const char* without : {"electric_grand_piano", "grand_piano", "kalimba"}) CHECK_MESSAGE(!withArticulation.count(QLatin1String(without)), without);
}

TEST_CASE("Modelled loops 34k-10 articulations of the string instruments (ZL1 a): each one changes the tone against Normal through planning and loop core")
{
    // Pattern *Techniques* of guitar, lute, oud: per articulation half a bar (8 steps), the first *Normal*. Computed is
    // per articulation one loop with only its notes (A) against one with the note *Normal* at the same position (B:
    // Down, without the lane Vibrato) — so no tail of the previous articulation gets into the comparison. Limit as in
    // IL2 a: −40 dB.
    constexpr int kHalf = 8;
    int checked = 0;
    for (const QString& name : kWithStrings)
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(kFolder + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
        REQUIRE(t != loop.pattern.end());
        REQUIRE(t->kind == PatternKind::Instrument);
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
            if (a.notes.empty()) continue;  // a way that the script does not set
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
    // without a string set articulations have no effect (Note::articulations) — *laissez vibrer* is Sustain there
    for (const QString& name : {QStringLiteral("concert_harp"), QStringLiteral("harpsichord")})
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(loadLoop(kFolder + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Notes"); });
        REQUIRE(t != loop.pattern.end());
        // S304: the harpsichord shows its registrations there
        CHECK(std::any_of(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); }) ==
              (name == QStringLiteral("harpsichord")));
        Pattern with = *t;
        with.notes.clear();
        for (const Note& n : t->notes)
            if (n.step >= 48 && n.step < 56) with.notes.push_back(n);  // the arpeggio in bar 4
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
    // Pattern *Techniques*: per registration a triad on half a bar, the first with the default. Computed like the
    // brass: only its notes with the lanes of the pattern against the same triad without lanes and on the lower manual.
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
            CHECK(db < -100.0);  // the default
        else
            CHECK(db > -40.0);
    }
    CHECK(top == 3);
}

TEST_CASE("Modelled loops 34m-10 articulations of the brass (AL1 a): each one changes the tone against Normal through planning and loop core")
{
    // Pattern *Techniques* of trombone and trumpet: per articulation half a bar (8 steps), the first *Normal*. Computed is
    // per articulation one loop with only its notes and the lanes of the pattern (Vibrato, mute, wah) against one with
    // the note *Normal* at the same position without lanes — like 34k-10. Limit as in IL2 a: −40 dB. In addition: every
    // note on a playable key (NT1 a) and the switches `mute` 1 … 3 from the file (SR2 a).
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
        REQUIRE(t->kind == PatternKind::Instrument);
        CHECK(t->bars * 16 / kHalf >= articulationCount);
        if (name == QStringLiteral("trombone"))
        {
            const auto mute = std::find_if(t->timeLanes.switchControl.begin(), t->timeLanes.switchControl.end(),
                                           [](const SwitchLane& s) { return s.kind == QStringLiteral("mute"); });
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
    CHECK(checked == 19);  // S274: plus the alphorn with five against Normal (Fall, Doit, Growl, Legato, Vibrato)
}

TEST_CASE("Modelled loops 36-10e: the bowed instruments play their loops without an obstacle, and each way of the bow changes the tone against Arco")
{
    // Pattern *Techniques*: per way half a bar (8 steps), the first *Arco*. Computed like the brass: only its notes with the
    // lanes of the pattern (contact, mute, vibrato) against the note *Arco* at the same position without lanes; limit as in
    // IL2 a: -40 dB. With LUMIVIZ_LOCAL_INSTRUMENTS=1 also the loops that are only on this computer (36-10d).
    int argc = 1;
    char arg0[] = "ReferenceTests";
    char* argv[] = {arg0, nullptr};
    QCoreApplication app(argc, argv);  // the search for the local folder
    constexpr int kHalf = 8, kWays = 12;
    QStringList files;
    for (const char* name : {"violin", "viola", "cello", "violin_section", "viola_section", "cello_section", "bowed_strings_demo"})
        files << kFolder + QLatin1String(name) + QStringLiteral(".lvloop");
    if (localInstruments())
        for (const char* name : {"double_bass", "double_bass_section"})
            if (const QString file = QStringLiteral("asset/loop/local/loops/") + QLatin1String(name) + QStringLiteral(".lvloop"); QFileInfo::exists(file))
                files << file;
    const InstrumentLookup info = instrumentInfo();
    int checked = 0;
    int planned = 0;
    for (const QString& file : files)
    {
        const std::string name = QFileInfo(file).completeBaseName().toStdString();
        CAPTURE(name);
        Loop loop;
        REQUIRE(loadLoop(file, loop));
        for (const Pattern& m : loop.pattern)
        {
            CAPTURE(m.name.toStdString());
            const BowPlan plan = planBow(loop, m, info(m.instrument));
            REQUIRE(plan.notes.size() == m.notes.size());
            for (std::size_t n = 0; n < plan.notes.size(); ++n)
            {
                CAPTURE(m.notes[n].step);
                CHECK(plan.notes[n].obstacle == BowObstacle::Nothing);
                CHECK(plan.notes[n].slur == SlurObstacle::Nothing);
                ++planned;
            }
        }
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
        if (t == loop.pattern.end()) continue;  // the example of the family
        CHECK(t->bars * 16 == kWays * kHalf);
        const auto inWindow = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->notes)
                if (x.step >= i * kHalf && x.step < (i + 1) * kHalf) n.push_back(x);
            return n;
        };
        const std::vector<Note> arco = inWindow(0);
        REQUIRE(arco.size() == 1);
        const auto energyDb = [](const Sound& s) {
            double e = 0.0;
            for (const float x : s.data) e += static_cast<double>(x) * x;
            return 10.0 * std::log10(std::max(e, 1e-30));
        };
        // way 0 is the counter-check: *Arco* against itself, with the lanes at rest and without them — the random fluctuation
        // of an occurrence alone makes no difference
        for (int i = 0; i < kWays; ++i)
        {
            Pattern a = *t;
            a.notes = inWindow(i);
            REQUIRE_FALSE(a.notes.empty());
            Pattern b = *t;
            Note n = arco.front();
            n.step += i * kHalf;
            b.notes = {n};
            b.timeLanes = TimeLanes{};
            Sound ka, kb;
            ka.data = computeAsInProgram(a, loop.bpm, true);
            kb.data = computeAsInProgram(b, loop.bpm, true);
            const double db = distanceDb(kb, ka);
            const double level = energyDb(ka) - energyDb(kb);
            MESSAGE(name << " way " << i << " (step " << i * kHalf << ", " << a.notes.size() << " notes): difference " << db << " dB, energy "
                         << level << " dB against Arco");
            if (i == 0)
            {
                CHECK(db < -100.0);
                continue;
            }
            CHECK_MESSAGE(db > -40.0, name << " way " << i);
            CHECK_MESSAGE(level > -40.0, name << " way " << i << " is hardly audible");
            ++checked;
        }
    }
    MESSAGE(planned << " notes planned");
    CHECK(checked == (static_cast<int>(files.size()) - 1) * (kWays - 1));
}

/// Every note that wants to is bound, and each articulation changes the tone against *Normal*. Pattern *Techniques*: per articulation
/// half a bar (8 steps), the first *Normal*. Computed like the bowed instruments: only its notes with the lanes of the pattern against the
/// note *Normal* at the same position without lanes; limit as in IL2 a: -40 dB. Returns how many ways it compared.
static int checkWays(const std::vector<const char*>& loops, int ways)
{
    constexpr int kHalf = 8;
    const InstrumentLookup info = instrumentInfo();
    int checked = 0;
    for (const char* each : loops)
    {
        const std::string name = each;
        CAPTURE(name);
        Loop loop;
        REQUIRE(loadLoop(kFolder + QLatin1String(each) + QStringLiteral(".lvloop"), loop));
        for (const Pattern& m : loop.pattern)
        {
            CAPTURE(m.name.toStdString());
            const InstrumentInfo instrument = info(m.instrument);
            const Slurs slurs = slursWithReason(loop, m, instrument);
            for (std::size_t n = 0; n < slurs.obstacle.size(); ++n) CHECK_MESSAGE(slurs.obstacle[n] == SlurObstacle::Nothing, m.notes[n].step);
            for (const Note& n : m.notes)
                if (n.trill.semitones > 0) CHECK(trillOfNote(n, instrument) == n.trill);
        }
        const auto t = std::find_if(loop.pattern.begin(), loop.pattern.end(), [](const Pattern& m) { return m.name == QStringLiteral("Techniques"); });
        if (t == loop.pattern.end()) continue;  // the example of the family
        CHECK(t->bars * 16 == ways * kHalf);
        const auto inWindow = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->notes)
                if (x.step >= i * kHalf && x.step < (i + 1) * kHalf) n.push_back(x);
            return n;
        };
        const std::vector<Note> normal = inWindow(0);
        REQUIRE(normal.size() == 1);
        const auto energyDb = [](const Sound& s) {
            double e = 0.0;
            for (const float x : s.data) e += static_cast<double>(x) * x;
            return 10.0 * std::log10(std::max(e, 1e-30));
        };
        for (int i = 0; i < ways; ++i)  // 0 is the counter-check: the lanes at rest and none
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
            ka.data = computeAsInProgram(a, loop.bpm, true);
            kb.data = computeAsInProgram(b, loop.bpm, true);
            const double db = distanceDb(kb, ka), level = energyDb(ka) - energyDb(kb);
            MESSAGE(name << " way " << i << " (step " << i * kHalf << ", " << a.notes.size() << " notes): difference " << db << " dB, energy " << level
                         << " dB against Normal");
            if (i == 0)
            {
                CHECK(db < -100.0);
                continue;
            }
            CHECK_MESSAGE(db > -40.0, name << " way " << i);
            CHECK_MESSAGE(level > -40.0, name << " way " << i << " is hardly audible");
            ++checked;
        }
    }
    return checked;
}

TEST_CASE("Modelled loops 37-9: the reed instruments bind every note that wants to, and each articulation changes the tone against Normal")
{
    CHECK(checkWays({"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon", "woodwinds_demo"}, 16) == 6 * 15);
}

TEST_CASE("Modelled loops 38-9: flutes and organ bind every note that wants to, and each articulation changes the tone against Normal")
{
    CHECK(checkWays({"flute", "alto_flute", "shakuhachi", "flutes_demo"}, 12) == 3 * 11);
    CHECK(checkWays({"pipe_organ"}, 4) == 3);
}

/// In the whole pieces: every note that wants to is bound, every key sounds (the piano aside).
static void checkBindings(const std::vector<const char*>& loops)
{
    const InstrumentLookup info = instrumentInfo();
    for (const char* each : loops)
    {
        CAPTURE(std::string(each));
        Loop loop;
        REQUIRE(loadLoop(kFolder + QLatin1String(each) + QStringLiteral(".lvloop"), loop));
        int wanting = 0;
        for (const Pattern& m : loop.pattern)
        {
            if (m.instrument == QStringLiteral("grand_piano")) continue;
            CAPTURE(m.name.toStdString());
            const InstrumentInfo instrument = info(m.instrument);
            const Slurs slurs = slursWithReason(loop, m, instrument);
            for (std::size_t n = 0; n < slurs.obstacle.size(); ++n)
            {
                CHECK_MESSAGE(slurs.obstacle[n] == SlurObstacle::Nothing,
                              "step " << m.notes[n].step << " key " << m.notes[n].height << " reason " << static_cast<int>(slurs.obstacle[n]));
                wanting += slurs.previous[n] >= 0 ? 1 : 0;
            }
            if (instrument.soundingKeys.empty()) continue;
            for (const Note& n : m.notes)
                CHECK_MESSAGE(std::binary_search(instrument.soundingKeys.begin(), instrument.soundingKeys.end(), n.height), n.height);
        }
        MESSAGE(std::string(each) << ": " << wanting << " notes bound");
        CHECK(wanting > 0);
    }
}

TEST_CASE("Modelled loops 37-10: the clarinet and the viola of K. 498 bind every note that wants to, no note is silent")
{
    checkBindings({"full/mozart_kv498_1_demo", "full/mozart_kv498_2_demo", "full/mozart_kv498_3_demo"});
}

TEST_CASE("Modelled loops 38-10: flute and strings of K. 285 bind every note that wants to, no note is silent")
{
    checkBindings({"full/mozart_kv285_1_demo", "full/mozart_kv285_2_demo", "full/mozart_kv285_3_demo"});
}
