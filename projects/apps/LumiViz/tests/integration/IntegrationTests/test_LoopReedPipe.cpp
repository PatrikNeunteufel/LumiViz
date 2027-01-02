/**
 ****************************************************************************************
 * @file   test_LoopReedPipe.cpp
 * @brief  Tests: the app and the core `reedPipe` (stage 37-8): air flow and lungs, tongue, sound and trill at the note, the editor
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * The instruments come from the presets with the tuned curves of `werte/reed_pipe.txt`; the bundled files are written from the same
 * (`LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1`) and checked against it.
 * Without a visible window, without sound. `LUMIVIZ_EDITOR_REED_IMAGE=<file.png>` writes the instrument editor.
 ****************************************************************************************
 */
#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "LoopWithoutEngine.hpp"
#include "ReedPipeTuned.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/Articulation.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Keyboard.hpp"
#include "loop/PedalPlan.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QPixmap>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

constexpr int kRate = 48000;

Instrument reedInstrument(const std::string& name)
{
    Instrument i;
    i.layers.resize(1);
    Layer& s = i.layers.front();
    s.coreName = QString::fromLatin1(wood::kCoreName.data(), static_cast<qsizetype>(wood::kCoreName.size()));
    s.coreValues = reedpipe::values(name);
    std::vector<std::string> errors;
    sanitizeLayer(s, &errors);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    return i;
}

/// 60 bpm, four steps per beat; the notes at their velocity, one clip.
Loop loopOf(const std::string& instrument, int bars, std::vector<Note> notes, const Lungs& lungs)
{
    Loop loop;
    loop.bpm = 60.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.kind = PatternKind::Instrument;
    m.name = QStringLiteral("P");
    m.bars = bars;
    m.instrument = QString::fromStdString(instrument);
    m.notes = std::move(notes);
    m.lungs = lungs;
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    return loop;
}

std::vector<int> ends(const Loop& loop, const InstrumentInfo& a) { return lungsInClip(loop, loop.pattern[0], loop.channels[0].clips[0], a); }

}  // namespace

TEST_CASE("Loop reed pipe 37-8d: every reed instrument breathes through its flow law and the line breath")
{
    for (const char* name : reedpipe::kNames)
    {
        CAPTURE(std::string(name));
        const Instrument i = reedInstrument(name);
        const InstrumentInfo a = infoOf(i);
        REQUIRE(a.flow.has_value());
        CHECK(a.flow->breathLine == QStringLiteral("breath"));
        const core_models::FlowLaw target = wood::coreType().flowLawFrom(i.layers.front().coreValues);
        REQUIRE(target);
        for (const core_models::PlayableKey& k : corePlayableKeys(i)) CHECK((*a.flow->law)(k.note, -9.0, 0.7, 1.0) == target(k.note, -9.0, 0.7, 1.0));
    }
}

TEST_CASE("Loop reed pipe 37-8d: the supply runs empty, breath marks and Breathe from notes fill it, without lungs nothing changes")
{
    const Instrument alto = reedInstrument("alto_saxophone");
    const InstrumentInfo a = infoOf(alto);
    const int key = 57;
    const double ff = (*a.flow->law)(key, 0.0, 1.0, 1.0);  // l/s
    REQUIRE(ff > 0.1);

    // four seconds of ff on air for two
    const std::vector<Note> twoLong = {Note{0, 16, key}, Note{16, 16, key}};
    const Loop dry = loopOf("alto_saxophone", 2, twoLong, Lungs{true, 0.5});
    const double lastsMs = 500.0 / ff;
    REQUIRE(lastsMs < 3900.0);
    const std::vector<int> end = ends(dry, a);
    REQUIRE(end.size() == 2);
    CHECK(std::abs(end[0] - lastsMs) < 15.0);
    CHECK(end[1] == end[0]);  // the rest of the first note is a gap long enough to breathe
    // the tone is planned that short, and it ends there
    const ToneSpec t = toneInClip(dry, dry.pattern[0], 1, 0, 0, a, {}, 0, 0, &end);
    CHECK(t.durationMs == end[0]);
    const std::vector<float> tone = renderTone(alto, t, kRate).data;
    REQUIRE(!tone.empty());
    const std::size_t channels = 2, stop = static_cast<std::size_t>(end[0] + 400) * kRate / 1000 * channels;
    float before = 0.0f, after = 0.0f;
    for (std::size_t n = 0; n < tone.size(); ++n) (n < stop ? before : after) = std::max(n < stop ? before : after, std::abs(tone[n]));
    CHECK(before > 0.05f);
    CHECK(after < 0.02f * before);

    // breathed at half the line the player blows softer and the air lasts longer
    Loop soft = dry;
    soft.pattern[0].timeLanes.lines = {LineLane{QStringLiteral("breath"), {{0.0, 0.3}}}};
    soft.sanitize();
    CHECK((ends(soft, a)[0] < 0 || ends(soft, a)[0] > end[0] + 200));

    // four bound seconds with air for a little more than half: a breath mark in the middle is enough, and the command finds that place itself
    const std::vector<Note> phrase = {Note{0, 8, key}, Note{8, 8, key}};
    const double supply = std::max(0.5, 2.6 * ff);
    REQUIRE(supply < 4.0 * ff);
    Loop held = loopOf("alto_saxophone", 1, phrase, Lungs{true, supply});
    CHECK(ends(held, a)[0] < 0);
    CHECK(ends(held, a)[1] > 0);
    const BreathPrefill found = breathFromNotes(held, QStringLiteral("P"), a);
    CHECK(found.inPhrases == 1);
    CHECK(found.withoutRemedy == 0);
    REQUIRE(!found.breath.empty());
    CHECK(std::any_of(found.breath.begin(), found.breath.end(), [](const BreathMark& b) { return b.position == 8.0; }));
    held.pattern[0].timeLanes.breath = found.breath;
    held.sanitize();
    for (const int e : ends(held, a)) CHECK(e < 0);

    // off: as if there were no lungs
    Loop off = dry;
    off.pattern[0].lungs.on = false;
    off.sanitize();
    CHECK(ends(off, a).empty());
    CHECK(toneInClip(off, off.pattern[0], 1, 0, 0, a).durationMs == 4000);
}

TEST_CASE("Loop reed pipe 37-8d: the oboe holds a phrase many times as long as the saxophone on the same air")
{
    const InstrumentInfo oboe = infoOf(reedInstrument("oboe")), tenor = infoOf(reedInstrument("tenor_saxophone"));
    const std::vector<Note> notes = {Note{0, 16, 62}, Note{16, 16, 62}, Note{32, 16, 62}, Note{48, 16, 62}};  // 16 s
    const Loop loop = loopOf("oboe", 4, notes, Lungs{true, 2.0});
    for (const int e : ends(loop, oboe)) CHECK(e < 0);
    const std::vector<int> t = ends(loop, tenor);
    CHECK(std::any_of(t.begin(), t.end(), [](int e) { return e > 0; }));
}

// --- 37-8e: tongue, sound and trill in the app -----------------------------------------------------------------------------------------

namespace
{

const Instrument& theAlto()
{
    static const Instrument i = reedInstrument("alto_saxophone");
    return i;
}

Note reedNote(int step, int length, int height, int bits = 0, core_models::Trill trill = {})
{
    Note n{step, length, height};
    n.articulations = bits;
    n.trill = trill;
    return n;
}

std::vector<ToneSpec> tonesOf(const Loop& loop, std::size_t note, const InstrumentInfo& a)
{
    const Pattern& m = loop.pattern.front();
    const LoopClip& c = loop.channels.front().clips.front();
    return tonesInClip(loop, m, c.repeats, 0, note, a, {}, c.startBar, seedBaseOf(loop.channels.front(), c), lungsInClip(loop, m, c, a), slursInPattern(loop, m, a));
}

/// The alto as an own instrument in a throwaway folder: the editor reads it like any file.
struct OwnAlto
{
    OwnAlto()
    {
        REQUIRE(folder.isValid());
        setOwnInstrumentFolderForTests(folder.path());
        REQUIRE(saveInstrument(theAlto(), folder.filePath(QStringLiteral("alto.lvinst"))));
    }
    ~OwnAlto() { setOwnInstrumentFolderForTests(QString()); }
    QTemporaryDir folder;
    QString name = QStringLiteral("user:alto");
};

}  // namespace

TEST_CASE("Loop reed pipe 37-8e: info, file and name of the tone")
{
    const InstrumentInfo a = infoOf(theAlto());
    CHECK(a.blownWays == (kBlown | kReedArticulations));
    CHECK(a.trills);
    CHECK(a.slurs);
    CHECK_FALSE(a.spread.has_value());  // no measured intonation spread for reeds

    // the file: every bit, the trill within its limits, an older line without one
    Loop loop = loopOf("alto_saxophone", 2,
                       {reedNote(0, 2, 60, kStaccato), reedNote(2, 2, 62, kSlap), reedNote(4, 2, 64, kFlutterTongue), reedNote(6, 2, 65, kSubtone),
                        reedNote(8, 8, 67, kSubtone | kGrowl, {2, 6.254, 0.1004}), reedNote(16, 4, 60, 0, {9, 99.0, -1.0}), reedNote(20, 4, 60, 0, {0, 7.0, 0.5})},
                       {});
    const std::vector<Note>& n = loop.pattern.front().notes;
    CHECK(n[4].trill == core_models::Trill{2, 6.25, 0.1});
    CHECK(n[5].trill == core_models::Trill{core_models::kTrillSemitonesMax, core_models::kTrillRateMax, 0.0});
    CHECK(n[6].trill == core_models::Trill{});
    const QJsonObject json = asJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    Loop back;
    REQUIRE(fromJson(json, back));
    back.sanitize();
    CHECK(back.pattern.front().notes == n);
    const QJsonArray rows = json.value(QStringLiteral("patterns")).toArray().first().toObject().value(QStringLiteral("notes")).toArray();
    REQUIRE(rows.size() == 7);
    CHECK(rows[0].toArray().size() == 6);  // without a trill the line ends as before
    CHECK(rows[4].toArray().size() == 11);

    // the name: each on its own, all together, and on the links of a chain
    ToneSpec tone;
    tone.instrument = QStringLiteral("C:/own/c:s.lvinst");
    tone.height = 60;
    tone.durationMs = 500;
    const QString plain = toneSound(tone);
    const auto same = [](const ToneSpec& t) {
        ToneSpec read;
        const bool ok = parseTone(toneSound(t), read);
        return ok && read == t;
    };
    CHECK(same(tone));
    for (const int bit : {+kStaccato, +kSlap, +kFlutterTongue, +kSubtone, kReedArticulations})
    {
        tone.articulations = bit;
        CHECK(same(tone));
        CHECK(toneSound(tone) != plain);
    }
    tone.articulations |= kFall | kGrowl;
    tone.trill = {1, 5.5, 0.25};
    tone.velocityLevel = -7;
    tone.seed = 77;
    ToneChange link{250, 62};
    link.velocityLevel = -6;
    for (int k = 0; k < 16; ++k)
    {
        link.ms += 10;
        link.growl = (k & 1) != 0, link.flutter = (k & 2) != 0, link.subtone = (k & 4) != 0;
        link.trill = (k & 8) != 0 ? core_models::Trill{2, 0.75, 1.5} : core_models::Trill{};
        tone.contour.push_back(link);
    }
    CHECK(same(tone));
    ToneSpec bad;
    CHECK_FALSE(parseTone(QStringLiteral("inst:x:60:500:j9/5/0"), bad));
    CHECK_FALSE(parseTone(QStringLiteral("inst:x:60:500:j1/5"), bad));
}

TEST_CASE("Loop reed pipe 37-8e: the planning breaks a chain before a slap and after staccato and leaves out a trill without its key")
{
    const InstrumentInfo a = infoOf(theAlto());
    Loop loop = loopOf("alto_saxophone", 2,
                       {reedNote(0, 4, 60, kFlutterTongue), reedNote(4, 4, 62, kLegato | kSubtone, {1, 5.0, 0.0}), reedNote(8, 4, 64, kLegato | kStaccato),
                        reedNote(12, 4, 65, kLegato), reedNote(16, 4, 67, kLegato | kSlap), reedNote(20, 4, 65, kSlide | kGrowl)},
                       {});
    const Pattern& m = loop.pattern.front();
    const Slurs s = slursWithReason(loop, m, a);
    CHECK(s.previous == std::vector<int>{-1, 0, 1, -1, -1, 4});
    CHECK(s.obstacle[3] == SlurObstacle::Staccato);
    CHECK(s.obstacle[4] == SlurObstacle::Slap);
    // the first chain: flutter tongue at its head, subtone and trill at the link, staccato of the last note at the tone
    const std::vector<ToneSpec> head = tonesOf(loop, 0, a);
    REQUIRE(head.size() == 1);
    CHECK(head[0].articulations == (kFlutterTongue | kStaccato));
    REQUIRE(head[0].contour.size() == 2);
    CHECK(head[0].contour[0].subtone);
    CHECK(head[0].contour[0].trill == core_models::Trill{1, 5.0, 0.0});
    CHECK_FALSE(head[0].contour[0].flutter);
    CHECK(tonesOf(loop, 1, a).empty());
    const std::vector<ToneSpec> second = tonesOf(loop, 4, a);
    REQUIRE(second.size() == 1);
    CHECK(second[0].articulations == kSlap);
    CHECK(second[0].contour.at(0).growl);

    // the highest key has no upper one: no trill in the tone
    const int highest = a.soundingKeys.back();
    CHECK(trillOfNote(reedNote(0, 4, highest, 0, {1, 5.0, 0.0}), a) == core_models::Trill{});
    CHECK(trillOfNote(reedNote(0, 4, highest - 1, 0, {1, 5.0, 0.0}), a).semitones == 1);

    // on a trumpet all of it stays without effect
    Instrument trumpet;
    REQUIRE(fetchInstrument(QStringLiteral("trumpet"), trumpet));
    const InstrumentInfo brass = infoOf(trumpet);
    CHECK(brass.blownWays == kBlown);
    CHECK_FALSE(brass.trills);
    CHECK(slursWithReason(loop, m, brass).previous == std::vector<int>{-1, 0, 1, 2, 3, 4});
    for (const ToneSpec& t : tonesOf(loop, 0, brass))
    {
        CHECK((t.articulations & kReedArticulations) == 0);
        CHECK(t.trill == core_models::Trill{});
        for (const ToneChange& w : t.contour) CHECK((!w.flutter && !w.subtone && w.trill.semitones == 0));
    }
}

TEST_CASE("Loop reed pipe 37-8e: the tone of the app equals the core sample by sample, with every way of playing")
{
    const Instrument& alto = theAlto();
    const InstrumentInfo a = infoOf(alto);
    const Loop loop = loopOf("alto_saxophone", 1,
                             {reedNote(0, 4, 60, kSlap | kFlutterTongue), reedNote(4, 4, 62, kLegato | kSubtone, {2, 5.0, 0.1}), reedNote(8, 4, 57, kSlide | kGrowl),
                              reedNote(12, 4, 64, kSoft | kStaccato)},
                             {});  // 60 bpm: a second each
    const std::vector<ToneSpec> tones = tonesOf(loop, 0, a);
    REQUIRE(tones.size() == 1);
    ToneSpec read;  // the player computes from the name
    REQUIRE(parseTone(toneSound(tones[0]), read));
    const Sound sound = renderTone(alto, read, kRate);
    core_models::ToneJob job;
    job.rate = kRate;
    job.seed = read.seed;
    job.velocityLevel = read.velocityLevel;
    for (int i = 0; i < 4; ++i)
    {
        core_models::ChainNote n;
        n.start = i * kRate, n.end = (i + 1) * kRate;
        n.note = loop.pattern[0].notes[static_cast<std::size_t>(i)].height;
        n.hz = toneHz(n.note);
        n.slur = i == 0 ? core_models::Slur::New : i == 1 ? core_models::Slur::Legato : i == 2 ? core_models::Slur::Slide : core_models::Slur::Soft;
        if (i > 0) n.velocityLevel = read.velocityLevel;
        job.notes.push_back(n);
    }
    job.notes[0].slap = job.notes[0].flutter = true;
    job.notes[1].subtone = true;
    job.notes[1].trill = {2, 5.0, 0.1};
    job.notes[2].growl = true;
    job.notes[3].staccato = true;
    job.frames = static_cast<core_models::Frames>(sound.data.size() / 2);
    REQUIRE(core_models::checkJob(job).empty());
    std::vector<float> mono;
    toneCoreFor(alto.layers.front())->compute(job, mono);
    const std::size_t from = kRate / 5, to = std::min<std::size_t>(4 * kRate - 100, mono.size());
    REQUIRE(sound.data.size() >= 2 * to);
    double cross = 0.0, square = 0.0, largest = 0.0, rest = 0.0;
    for (std::size_t i = from; i < to; ++i) cross += static_cast<double>(sound.data[2 * i]) * mono[i], square += static_cast<double>(mono[i]) * mono[i];
    const double factor = cross / square;
    for (std::size_t i = from; i < to; ++i)
    {
        largest = std::max(largest, std::abs(static_cast<double>(sound.data[2 * i])));
        rest = std::max(rest, std::abs(sound.data[2 * i] - factor * mono[i]));
    }
    CHECK(largest > 0.01);
    CHECK(rest <= 1e-6 * largest);
}

TEST_CASE("Loop reed pipe 37-8e: a subtone and a staccato note take their own air")
{
    // the flow of a subtone at ff against the plain note, measured at the core over all keys (probe S326, the flow of the ways of playing): the median
    const std::map<std::string, double> measured = {{"clarinet", 1.14}, {"soprano_saxophone", 0.37}, {"alto_saxophone", 0.40},
                                                    {"tenor_saxophone", 0.36}, {"oboe", 0.37}, {"bassoon", 0.43}};
    for (const char* name : reedpipe::kNames)
    {
        CAPTURE(std::string(name));
        const InstrumentInfo a = infoOf(reedInstrument(name));
        REQUIRE(a.flow->reed);
        std::vector<double> part;
        for (const int key : a.soundingKeys) part.push_back(a.flow->reed->subtone(key, 0.0, 1.0, 1.0) / (*a.flow->law)(key, 0.0, 1.0, 1.0));
        std::nth_element(part.begin(), part.begin() + static_cast<std::ptrdiff_t>(part.size() / 2), part.end());
        const double median = part[part.size() / 2];
        CHECK(median == doctest::Approx(measured.at(name)).epsilon(0.12));
    }
    const InstrumentInfo a = infoOf(theAlto());
    CHECK(a.flow->reed->staccatoS(0.2) == doctest::Approx(0.1));
    CHECK(a.flow->reed->staccatoS(4.0) == doctest::Approx(0.2));
    const auto usedBy = [&](int bits) {
        const Loop loop = loopOf("alto_saxophone", 1, {reedNote(0, 8, 57, bits)}, Lungs{true, 4.0});
        const std::vector<LungsState> s = lungsStatesInClip(loop, loop.pattern[0], loop.channels[0].clips[0], a);
        REQUIRE(s.size() == 1);
        return s[0].previous - s[0].after;
    };
    const double plain = usedBy(0);
    CHECK(usedBy(kStaccato) == doctest::Approx(0.1 * plain).epsilon(1e-6));  // 0.2 of 2 s
    CHECK(usedBy(kSubtone) < plain);
    CHECK(usedBy(kGrowl) == doctest::Approx(plain));
}

TEST_CASE("Loop reed pipe 37-8e: every way of playing through the instrument editor after the sketch RO24 a (LUMIVIZ_EDITOR_REED_IMAGE)")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnAlto own;
    const InstrumentInfo a = infoOf(theAlto());
    const int highest = a.soundingKeys.back();
    Loop loop = loopOf("x", 2,
                       {reedNote(0, 3, 64), reedNote(4, 3, 65), reedNote(8, 3, 67), reedNote(12, 3, 69), reedNote(16, 3, 72), reedNote(20, 3, 71), reedNote(24, 3, 69),
                        reedNote(28, 3, highest)},
                       {});
    loop.pattern.front().instrument = own.name;
    loop.sanitize();
    const QString name = loop.pattern.front().name;
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
        reported << what;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    NoteGrid* grid = editor.grid();
    REQUIRE(grid->playsTrills());
    REQUIRE(grid->isSlurring());
    grid->resize(1300, 700);
    grid->showPitch(68);
    const auto slotAt = [&](int step) {
        const std::vector<Note>& notes = grid->pattern().notes;
        for (std::size_t i = 0; i < notes.size(); ++i)
            if (notes[i].step == step) return static_cast<int>(i);
        return -1;
    };
    const auto noteOf = [&](int step) -> const Note& { return loop.findPattern(name)->notes[static_cast<std::size_t>(slotAt(step))]; };
    const auto mark = [&](std::vector<int> steps) {
        std::vector<NotePlace> markers;
        for (const int s : steps) markers.push_back({s, grid->pattern().notes[static_cast<std::size_t>(slotAt(s))].height});
        grid->mark(markers);
    };
    /// Right-click the note and take the entry with this object name.
    const auto choose = [&](int step, const QString& entry) {
        mark({step});
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            QAction* a = menu.findChild<QAction*>(entry);
            CHECK(a != nullptr);
            return a;
        });
        const Note& n = grid->pattern().notes[static_cast<std::size_t>(slotAt(step))];
        const QPoint place(grid->xFromStep(n.step) + 4, grid->yOfPitch(n.height) + 4);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
        lumi::ui::setMenuObserverForTests({});
    };
    const auto toneOf = [&](int step) {
        const std::vector<ToneSpec> t = tonesOf(loop, static_cast<std::size_t>(slotAt(step)), a);
        REQUIRE(t.size() == 1);
        return t.front();
    };
    const auto shown = [&](int step) { return NoteGrid::reedAbbreviation(noteOf(step), true); };

    // the menu: its entries in the order of the sketch, the headings are not to be chosen
    QStringList entries, headings;
    mark({0});
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* x : menu.actions())
        {
            if (x->isCheckable()) entries << x->text() + (x->isChecked() ? QStringLiteral(" [x]") : QString());
            else if (!x->isEnabled() && !x->isSeparator()) headings << x->text();
        }
        return nullptr;
    });
    {
        const QPoint place(grid->xFromStep(0) + 4, grid->yOfPitch(64) + 4);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
    }
    CHECK(entries == QStringList{QStringLiteral("Tongued (not bound) [x]"), QStringLiteral("Legato"), QStringLiteral("Soft tongue"), QStringLiteral("Slide"),
                                 QStringLiteral("Staccato"), QStringLiteral("Slap"), QStringLiteral("Flutter tongue"), QStringLiteral("Subtone"),
                                 QStringLiteral("None [x]"), QStringLiteral("Half step above"), QStringLiteral("Whole step above"), QStringLiteral("Fall"),
                                 QStringLiteral("Doit"), QStringLiteral("Growl")});
    CHECK(headings.contains(QStringLiteral("Bind to the previous note")));
    CHECK(headings.contains(QStringLiteral("Tongue and sound")));
    CHECK(headings.contains(QStringLiteral("Trill")));
    CHECK(headings.contains(QStringLiteral("Edit trill...")));  // without a trill there is nothing to edit

    // tongue, sound, growl, fall, doit: one entry, the note, its sign, the tone the program computes
    struct Way
    {
        const char* entry;
        int bit;
        const char* sign;
        const char* undo;
    };
    const Way ways[] = {{"instrumentReedArticulation", kStaccato, "•", "Staccato on"}, {"instrumentReedArticulation", kSlap, "Slp", "Slap on"},
                        {"instrumentReedArticulation", kFlutterTongue, "Fl", "Flutter tongue on"}, {"instrumentReedArticulation", kSubtone, "Sub", "Subtone on"},
                        {"instrumentBlownArticulation", kGrowl, "Gr", "Growl on"}, {"instrumentBlownArticulation", kFall, "↘", "Fall on"},
                        {"instrumentBlownArticulation", kDoit, "↗", "Doit on"}};
    const std::vector<float> plain = renderTone(theAlto(), toneOf(0), kRate).data;
    for (const Way& w : ways)
    {
        CAPTURE(std::string(w.undo));
        const QString entry = QString::fromLatin1(w.entry) + QString::number(w.bit);
        choose(0, entry);
        CHECK(noteOf(0).articulations == w.bit);
        CHECK(reported.back() == QString::fromUtf8(w.undo));
        CHECK(shown(0) == QString::fromUtf8(w.sign));
        CHECK((toneOf(0).articulations & w.bit) != 0);
        CHECK(renderTone(theAlto(), toneOf(0), kRate).data != plain);
        choose(0, entry);
        CHECK(noteOf(0).articulations == 0);
    }
    // the binding: menu and keys
    for (const int bit : {kLegato, kSoft, kSlide})
    {
        choose(8, QStringLiteral("instrumentBind%1").arg(bit));
        CHECK(noteOf(8).articulations == bit);
    }
    CHECK(shown(8) == QStringLiteral("SL"));
    Loop held = loop;
    held.pattern.front().notes[1].length = 4;
    CHECK(tonesOf(held, 1, a).at(0).contour.at(0).glides);

    // the trill: half, whole, its rate and start; the note keeps them when the interval changes
    choose(16, QStringLiteral("instrumentTrill1"));
    CHECK(noteOf(16).trill.semitones == 1);
    CHECK(shown(16) == QString::fromUtf8("tr ½"));
    lumi::ui::setDialogObserverForTests([](QDialog& dialog) {
        CHECK(dialog.objectName() == QStringLiteral("trillDialog"));
        dialog.findChild<QDoubleSpinBox*>(QStringLiteral("trillRate"))->setValue(7.5);
        dialog.findChild<QDoubleSpinBox*>(QStringLiteral("trillStart"))->setValue(0.12);
        return static_cast<int>(QDialog::Accepted);
    });
    choose(16, QStringLiteral("instrumentTrillEdit"));
    lumi::ui::setDialogObserverForTests({});
    CHECK(noteOf(16).trill == core_models::Trill{1, 7.5, 0.12});
    CHECK(reported.back() == QStringLiteral("Edit trill"));
    choose(16, QStringLiteral("instrumentTrill2"));
    CHECK(noteOf(16).trill == core_models::Trill{2, 7.5, 0.12});
    CHECK(shown(16) == QStringLiteral("tr 1"));
    CHECK(toneOf(16).trill == core_models::Trill{2, 7.5, 0.12});
    choose(16, QStringLiteral("instrumentTrill0"));
    CHECK(noteOf(16).trill == core_models::Trill{});
    CHECK(reported.back() == QStringLiteral("No trill"));
    choose(16, QStringLiteral("instrumentTrill2"));

    // what does not work says why
    choose(28, QStringLiteral("instrumentTrill1"));
    CHECK(grid->playingText(slotAt(28)).startsWith(QStringLiteral("The trill has no effect: the instrument does not play ")));
    CHECK(toneOf(28).trill.semitones == 0);
    choose(12, QStringLiteral("instrumentBind%1").arg(kLegato));
    choose(12, QStringLiteral("instrumentReedArticulation%1").arg(kSlap));
    CHECK(grid->playingText(slotAt(12)) == QStringLiteral("Legato has no effect: a slap always starts anew — it starts with the tongue"));
    choose(16, QStringLiteral("instrumentReedArticulation%1").arg(kStaccato));
    choose(20, QStringLiteral("instrumentBind%1").arg(kLegato));
    CHECK(grid->playingText(slotAt(20)) == QStringLiteral("Legato has no effect: the tongue ends the staccato note before — it starts with the tongue"));

    // the hint line and the lane lip
    auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"));
    REQUIRE(hint != nullptr);
    CHECK_FALSE(hint->isHidden());
    CHECK(hint->text().contains(QStringLiteral("Slp slap")));
    const NoteGrid::StripLane lip{ControlLane::Sustain, {}, false, QStringLiteral("lip")};
    const std::vector<NoteGrid::StripLane> offered = grid->offeredLanes();
    const auto at = std::find(offered.begin(), offered.end(), lip);
    REQUIRE(at != offered.end());
    editor.laneCheckBoxes()[static_cast<std::size_t>(at - offered.begin())]->setChecked(true);
    CHECK(grid->laneRange(lip) == std::pair<double, double>{-1.0, 1.0});
    CHECK(grid->laneGesture(QPoint(grid->xOfPosition(4.0) + 3, grid->yOfValue(0, 0.5))).contains(QStringLiteral("loose −1 · as tuned 0 · firm +1")));
    CHECK(editor.findChild<QCheckBox*>(QStringLiteral("editorSpread"))->isHidden());

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_REED_IMAGE"); !target.isEmpty())
    {
        choose(4, QStringLiteral("instrumentReedArticulation%1").arg(kSubtone));
        choose(24, QStringLiteral("instrumentReedArticulation%1").arg(kFlutterTongue));
        grid->mark({});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1400, 860);
        editor.show();
        grid->showPitch(70);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }

    // the brass keeps its menu
    Loop trumpet = loop;
    trumpet.pattern.front().instrument = QStringLiteral("trumpet");
    InstrumentEditor other;
    REQUIRE(other.showState(trumpet, name));
    CHECK_FALSE(other.grid()->playsTrills());
    CHECK_FALSE(other.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->text().contains(QStringLiteral("Slp")));
    other.grid()->markAll();
    CHECK_FALSE(other.grid()->toggleArticulation(kSlap));
    CHECK_FALSE(other.grid()->setTrill(1));
    lumi::ui::setMenuObserverForTests([](QMenu& menu) -> QAction* {
        CHECK(menu.findChild<QAction*>(QStringLiteral("instrumentTrill1")) == nullptr);
        CHECK(menu.findChild<QAction*>(QStringLiteral("instrumentBlownArticulation%1").arg(kGrowl)) != nullptr);
        return nullptr;
    });
    QContextMenuEvent right(QContextMenuEvent::Mouse, QPoint(200, 200), other.grid()->mapToGlobal(QPoint(200, 200)));
    QCoreApplication::sendEvent(other.grid(), &right);
    lumi::ui::setMenuObserverForTests({});
}

// --- 37-9: the bundled files (RO28 a) -------------------------------------------------------------------------------

namespace
{

/// The instrument as the program writes it: the preset with its sources, the tuned curves of `werte/reed_pipe.txt`, the reference computed,
/// no pedals (a reed instrument has no damper; the table carries the key range, KL4 a).
Instrument bundledReed(const std::string& name)
{
    const core_models::ParameterTable& table = wood::coreType().table;
    core_models::Values values = reedpipe::values(name);
    for (const core_models::ParameterSpec& a : table.values)
    {
        if (!a.tuned) continue;
        core_models::Curve curve = values.curve(a.name);
        curve.evidenceLevel = core_models::EvidenceLevel::Calculation;  // as the tuner gives them
        curve.origin = a.origin;
        curve.sources = {"lumiviz"};
        values.set(a.name, curve);
    }
    // the text file carries no fingerprints; that the curves belong to the preset is checked by the case 37-7f
    for (const core_models::ParameterSpec& a : table.values)
        if (a.tuned) values.rememberFingerprint(a.name, core_models::inputsFingerprint(table, values, a.name));
    std::sort(values.tunedFrom.begin(), values.tunedFrom.end());  // as a file gives them back
    // `werte/reed_pipe.txt` carries six digits; the file gets the reference its own values give, as the guard 34f recomputes it
    values.set(std::string(wood::kReference), core_models::normalizeByTable(core_models::cores(), wood::kCoreName, values));

    Instrument i;
    i.title = QString::fromStdString(reedpipe::preset(name).title);
    i.layers.resize(1);
    Layer& s = i.layers.front();
    s.name = i.title;
    s.coreName = QString::fromLatin1(wood::kCoreName.data(), static_cast<qsizetype>(wood::kCoreName.size()));
    s.coreValues = values;
    std::vector<std::string> errors;
    sanitizeLayer(s, &errors);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    Keyboard k;
    k.left = PedalKind::None;
    k.center = PedalKind::None;
    k.right = PedalKind::None;
    k.bassSustainTo = static_cast<int>(values.integer("noteMin"));
    sanitizeKeyboard(k);
    i.keyboard = k;
    return i;
}

}  // namespace

TEST_CASE("Loop reed pipe 37-9: the six files carry their preset and their tuning (LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE)")
{
    const core_models::ParameterTable& table = wood::coreType().table;
    for (const char* each : reedpipe::kNames)
    {
        const std::string name = each;
        CAPTURE(name);
        const Instrument target = bundledReed(name);
        const QString path = QStringLiteral("asset/loop/instruments/") + QString::fromStdString(name) + QStringLiteral(".lvinst");
        if (qEnvironmentVariableIntValue("LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE") == 1)
        {
            QFile out(path);
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found - start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(target)).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(name << ".lvinst written - then instrument_catalog.py and make_instrument_credits.py");
        }
        QFile file(path);
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name << " not found - LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1");
        Instrument actual;
        REQUIRE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual));
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers.front();
        CHECK(actual.title == target.title);
        CHECK(s.name == target.title);
        CHECK(s.coreName == target.layers.front().coreName);
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == *target.keyboard);
        core_models::Values sanitized = s.coreValues;
        CHECK(core_models::sanitizeValues(table, sanitized).empty());  // completely tuned, with reference
        CHECK_MESSAGE(core_models::staleTunedValues(table, s.coreValues).empty(), "stale - tune anew, then LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1");
        for (const core_models::ParameterSpec& a : table.values)
        {
            CAPTURE(a.name);
            const core_models::Value* is = s.coreValues.find(a.name);
            const core_models::Value* wanted = target.layers.front().coreValues.find(a.name);
            REQUIRE(is != nullptr);
            REQUIRE(wanted != nullptr);
            CHECK_MESSAGE(*is == *wanted, "stale - LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1, then instrument_catalog.py");
        }
    }
}
