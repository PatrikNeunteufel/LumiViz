/**
 ****************************************************************************************
 * @file   test_LoopJetPipe.cpp
 * @brief  Tests: the app and the core `jetPipe` (stage 38-8): flutes, shakuhachi and organ — lungs, ways of playing at the note, lanes, the editor
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * The instruments come from the presets with the tuned curves of `werte/jet_pipe.txt`; the bundled files are written from the same
 * (`LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE=1`) and checked against it.
 * Without a visible window, without sound. `LUMIVIZ_EDITOR_FLUTE_IMAGE=<file.png>` writes the instrument editor with the flute, and beside it
 * `<file>_shakuhachi.png` and `<file>_organ.png`.
 ****************************************************************************************
 */
#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "JetPipeTuned.hpp"
#include "LoopWithoutEngine.hpp"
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
namespace jet = lumi::core_models::woodwind::jet;

namespace
{

constexpr int kRate = 48000;

const Instrument& jetInstrument(const std::string& name)
{
    static std::map<std::string, Instrument> all;
    Instrument& i = all[name];
    if (i.layers.empty() || i.layers.front().coreName.isEmpty())
    {
        i.title = QString::fromStdString(jetpipe::preset(name).title);
        i.layers.resize(1);
        Layer& s = i.layers.front();
        s.coreName = QString::fromLatin1(jet::kCoreName.data(), static_cast<qsizetype>(jet::kCoreName.size()));
        s.coreValues = jetpipe::values(name);
        std::vector<std::string> errors;
        sanitizeLayer(s, &errors);
        CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    }
    return i;
}

Note noteAt(int step, int length, int height, int bits = 0, core_models::Trill trill = {})
{
    Note n{step, length, height};
    n.articulations = bits;
    n.trill = trill;
    return n;
}

/// 60 bpm, four steps per beat; one clip.
Loop loopOf(const QString& instrument, int bars, std::vector<Note> notes, const Lungs& lungs = {})
{
    Loop loop;
    loop.bpm = 60.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.kind = PatternKind::Instrument;
    m.name = QStringLiteral("P");
    m.bars = bars;
    m.instrument = instrument;
    m.notes = std::move(notes);
    m.lungs = lungs;
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    return loop;
}

std::vector<ToneSpec> tonesOf(const Loop& loop, std::size_t note, const InstrumentInfo& a)
{
    const Pattern& m = loop.pattern.front();
    const LoopClip& c = loop.channels.front().clips.front();
    return tonesInClip(loop, m, c.repeats, 0, note, a, {}, c.startBar, seedBaseOf(loop.channels.front(), c), lungsInClip(loop, m, c, a), slursInPattern(loop, m, a));
}

/// The instruments as own files in a throwaway folder: the editor reads them like any file.
struct OwnFiles
{
    OwnFiles()
    {
        REQUIRE(folder.isValid());
        setOwnInstrumentFolderForTests(folder.path());
        for (const char* name : jetpipe::kNames)
            REQUIRE(saveInstrument(jetInstrument(name), folder.filePath(QString::fromLatin1(name) + QStringLiteral(".lvinst"))));
    }
    ~OwnFiles() { setOwnInstrumentFolderForTests(QString()); }
    static QString nameOf(const std::string& name) { return QStringLiteral("user:") + QString::fromStdString(name); }
    QTemporaryDir folder;
};

/// An editor whose changes come back into its loop, like in the program.
struct Editing
{
    Editing(const std::string& instrument, std::vector<Note> notes)
        : a(infoOf(jetInstrument(instrument))), loop(loopOf(OwnFiles::nameOf(instrument), 2, std::move(notes)))
    {
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [this](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("P")));
        grid = editor.grid();
        grid->resize(1300, 700);
        grid->showPitch(74);
    }

    int slotAt(int step) const
    {
        const std::vector<Note>& notes = grid->pattern().notes;
        for (std::size_t i = 0; i < notes.size(); ++i)
            if (notes[i].step == step) return static_cast<int>(i);
        return -1;
    }
    const Note& noteOf(int step) const { return loop.pattern.front().notes[static_cast<std::size_t>(slotAt(step))]; }
    /// Right-click the note at `step`; `take` looks at the menu and says what to choose.
    template <class Take>
    void menuAt(int step, const Take& take)
    {
        const Note n = grid->pattern().notes[static_cast<std::size_t>(slotAt(step))];
        grid->showPitch(n.height);
        grid->mark({{n.step, n.height}});
        lumi::ui::setMenuObserverForTests(take);
        const QPoint place(grid->xFromStep(n.step) + 4, grid->yOfPitch(n.height) + 4);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
        lumi::ui::setMenuObserverForTests({});
    }
    void choose(int step, const QString& entry)
    {
        menuAt(step, [&](QMenu& menu) -> QAction* {
            QAction* x = menu.findChild<QAction*>(entry);
            CHECK_MESSAGE(x != nullptr, entry.toStdString());
            return x;
        });
    }
    ToneSpec toneOf(int step) const
    {
        const std::vector<ToneSpec> t = tonesOf(loop, static_cast<std::size_t>(slotAt(step)), a);
        REQUIRE(t.size() == 1);
        return t.front();
    }
    /// The entries to choose from, and those that only stand there.
    std::pair<QStringList, QStringList> entries(int step)
    {
        std::pair<QStringList, QStringList> e;
        menuAt(step, [&](QMenu& menu) -> QAction* {
            for (QAction* x : menu.actions())
                if (x->isCheckable()) e.first << x->text();
                else if (!x->isEnabled() && !x->isSeparator()) e.second << x->text();
            return nullptr;
        });
        return e;
    }
    QStringList lanes() const
    {
        QStringList names;
        for (const NoteGrid::StripLane& l : grid->offeredLanes()) names << NoteGrid::laneName(l);
        return names;
    }
    /// Shows a lane and sets its first point by the mouse gesture of the program.
    void show(const NoteGrid::StripLane& lane)
    {
        const std::vector<NoteGrid::StripLane> offered = grid->offeredLanes();
        const auto at = std::find(offered.begin(), offered.end(), lane);
        REQUIRE(at != offered.end());
        editor.laneCheckBoxes()[static_cast<std::size_t>(at - offered.begin())]->setChecked(true);
    }
    void grab(const QString& target)
    {
        grid->mark({});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1400, 860);
        editor.show();
        grid->showPitch(76);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }

    InstrumentInfo a;
    Loop loop;
    InstrumentEditor editor;
    NoteGrid* grid = nullptr;
    QStringList reported;
};

NoteGrid::StripLane lineLane(const char* name) { return {ControlLane::Sustain, {}, false, QString::fromLatin1(name)}; }
NoteGrid::StripLane switchLane(const char* name) { return {ControlLane::Sustain, QString::fromLatin1(name), false, {}}; }

}  // namespace

TEST_CASE("Loop jet pipe 38-8: info of flutes, shakuhachi and organ")
{
    for (const char* each : jetpipe::kNames)
    {
        const std::string name = each;
        CAPTURE(name);
        const Instrument& i = jetInstrument(name);
        const InstrumentInfo a = infoOf(i);
        const bool organ = name == "pipe_organ", head = name == "shakuhachi";
        CHECK(a.blownWays == (organ ? 0 : kFall | kDoit | kStaccato | kFlutterTongue));
        CHECK(a.trills == !organ);
        CHECK(a.slurs == !organ);
        CHECK(a.unshaped.isEmpty() == !organ);
        CHECK(a.flow.has_value() == !organ);
        CHECK(a.randomPerOccurrence);
        QStringList lines, switches;
        for (const CoreLineSpec& l : a.lines) lines << l.name;
        for (const CoreSwitch& s : a.switches) switches << s.name;
        CHECK(lines == (organ ? QStringList{QStringLiteral("swell")} : QStringList{QStringLiteral("breath"), head ? QStringLiteral("head") : QStringLiteral("lip")}));
        CHECK(switches == (organ ? QStringList{QStringLiteral("tremulant")} : QStringList{}));
        for (const ControlLane l : {ControlLane::Expression, ControlLane::Pitch, ControlLane::Vibrato}) CHECK(carriesLane(i, l) == !organ);
    }
}

TEST_CASE("Loop jet pipe 38-8: the planning passes on what a flute reads and nothing else")
{
    const InstrumentInfo a = infoOf(jetInstrument("flute"));
    // bits of a reed instrument stay in the file without effect: no slap that starts anew, no subtone, no growl
    const Loop loop = loopOf(QStringLiteral("flute"), 2,
                             {noteAt(0, 4, 72, kFlutterTongue | kGrowl), noteAt(4, 4, 74, kLegato | kSlap | kSubtone, {1, 5.0, 0.0}), noteAt(8, 4, 76, kLegato | kStaccato),
                              noteAt(12, 4, 77, kLegato)});
    CHECK(slursWithReason(loop, loop.pattern.front(), a).previous == std::vector<int>{-1, 0, 1, -1});
    const std::vector<ToneSpec> head = tonesOf(loop, 0, a);
    REQUIRE(head.size() == 1);
    CHECK(head[0].articulations == (kFlutterTongue | kStaccato));
    REQUIRE(head[0].contour.size() == 2);
    CHECK_FALSE(head[0].contour[0].subtone);
    CHECK(head[0].contour[0].trill == core_models::Trill{1, 5.0, 0.0});
    CHECK(loop.pattern.front().notes[1].articulations == (kLegato | kSlap | kSubtone));

    // an organ: every note on its own, without any of it
    const InstrumentInfo organ = infoOf(jetInstrument("pipe_organ"));
    for (std::size_t n = 0; n < 4; ++n)
    {
        const std::vector<ToneSpec> t = tonesOf(loop, n, organ);
        REQUIRE(t.size() == 1);
        CHECK(t[0].articulations == 0);
        CHECK(t[0].trill == core_models::Trill{});
        CHECK(t[0].contour.empty());
        CHECK(t[0].startMs == 0);
    }
}

TEST_CASE("Loop jet pipe 38-8: the tone of the app equals the core sample by sample, with every way of playing")
{
    const Instrument& flute = jetInstrument("flute");
    Loop loop = loopOf(QStringLiteral("flute"), 1,
                       {noteAt(0, 4, 72, kFlutterTongue), noteAt(4, 4, 74, kLegato, {2, 5.0, 0.1}), noteAt(8, 4, 69, kSlide), noteAt(12, 4, 76, kSoft | kStaccato)});
    const std::vector<ToneSpec> tones = tonesOf(loop, 0, infoOf(flute));
    REQUIRE(tones.size() == 1);
    ToneSpec read;  // the player computes from the name
    REQUIRE(parseTone(toneSound(tones[0]), read));
    CHECK(read == tones[0]);
    const Sound sound = renderTone(flute, read, kRate);
    core_models::ToneJob job;
    job.rate = kRate, job.seed = read.seed, job.velocityLevel = read.velocityLevel;
    const core_models::Slur slurs[] = {core_models::Slur::New, core_models::Slur::Legato, core_models::Slur::Slide, core_models::Slur::Soft};
    for (int i = 0; i < 4; ++i)
    {
        core_models::ChainNote n;
        n.start = i * kRate, n.end = (i + 1) * kRate;
        n.note = loop.pattern[0].notes[static_cast<std::size_t>(i)].height;
        n.hz = toneHz(n.note), n.slur = slurs[i];
        if (i > 0) n.velocityLevel = read.velocityLevel;
        job.notes.push_back(n);
    }
    job.notes[0].flutter = true;
    job.notes[1].trill = {2, 5.0, 0.1};
    job.notes[3].staccato = true;
    job.frames = static_cast<core_models::Frames>(sound.data.size() / 2);
    REQUIRE(core_models::checkJob(job).empty());
    std::vector<float> mono;
    toneCoreFor(flute.layers.front())->compute(job, mono);
    const std::size_t from = kRate / 5, to = std::min<std::size_t>(4 * kRate - 100, mono.size());
    REQUIRE(sound.data.size() >= 2 * to);
    double cross = 0.0, square = 0.0, largest = 0.0, rest = 0.0;
    for (std::size_t i = from; i < to; ++i) cross += static_cast<double>(sound.data[2 * i]) * mono[i], square += static_cast<double>(mono[i]) * mono[i];
    for (std::size_t i = from; i < to; ++i)
    {
        largest = std::max(largest, std::abs(static_cast<double>(sound.data[2 * i])));
        rest = std::max(rest, std::abs(sound.data[2 * i] - cross / square * mono[i]));
    }
    CHECK(largest > 0.01);
    CHECK(rest <= 1e-6 * largest);
}

TEST_CASE("Loop jet pipe 38-8d: flutes breathe through their flow law, staccato takes less air, an organ has no lungs")
{
    for (const std::string name : {"flute", "alto_flute", "shakuhachi"})
    {
        CAPTURE(name);
        const Instrument& i = jetInstrument(name);
        const InstrumentInfo a = infoOf(i);
        REQUIRE(a.flow.has_value());
        CHECK(a.flow->breathLine == QStringLiteral("breath"));
        const core_models::FlowLaw law = jet::coreType().flowLawFrom(i.layers.front().coreValues);
        for (const core_models::PlayableKey& k : corePlayableKeys(i)) CHECK((*a.flow->law)(k.note, -9.0, 0.7, 1.0) == law(k.note, -9.0, 0.7, 1.0));
        const auto usedBy = [&](int bits) {
            const Loop loop = loopOf(QString::fromStdString(name), 1, {noteAt(0, 8, 69, bits)}, Lungs{true, 6.0});
            const std::vector<LungsState> s = lungsStatesInClip(loop, loop.pattern[0], loop.channels[0].clips[0], a);
            REQUIRE(s.size() == 1);
            return s[0].previous - s[0].after;
        };
        const double plain = usedBy(0);
        CHECK(plain == doctest::Approx(2.0 * (*a.flow->law)(69, 0.0, 1.0, 1.0)).epsilon(0.01));
        CHECK(usedBy(kStaccato) == doctest::Approx(0.1 * plain).epsilon(1e-6));  // 0.2 of 2 s
        CHECK(usedBy(kFlutterTongue) == doctest::Approx(plain));
    }
    // the supply runs empty: the note ends there, a breath mark fills it
    const InstrumentInfo a = infoOf(jetInstrument("flute"));
    const double ff = (*a.flow->law)(72, 0.0, 1.0, 1.0);
    Loop dry = loopOf(QStringLiteral("flute"), 2, {noteAt(0, 16, 72), noteAt(16, 16, 72)}, Lungs{true, std::max(0.5, 5.0 * ff)});
    REQUIRE(0.5 < 7.5 * ff);
    const auto ends = [&] { return lungsInClip(dry, dry.pattern[0], dry.channels[0].clips[0], a); };
    CHECK(ends()[1] > 0);
    dry.pattern[0].timeLanes.breath = {BreathMark{16.0}};
    dry.sanitize();
    for (const int e : ends()) CHECK(e < 0);
    CHECK(lungsInClip(dry, dry.pattern[0], dry.channels[0].clips[0], infoOf(jetInstrument("pipe_organ"))).empty());
}

TEST_CASE("Loop jet pipe 38-8e: every way of playing of a flute through the instrument editor after the sketch (LUMIVIZ_EDITOR_FLUTE_IMAGE)")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFiles files;
    const int highest = infoOf(jetInstrument("flute")).soundingKeys.back();
    Editing e("flute", {noteAt(0, 4, 72), noteAt(4, 4, 74), noteAt(8, 4, 76), noteAt(12, 4, 79), noteAt(16, 4, 77), noteAt(20, 4, 74), noteAt(24, 4, 72), noteAt(28, 4, highest)});

    // the menu of the sketch: no Slap, no Subtone, no Growl
    const auto [entries, headings] = e.entries(0);
    CHECK(entries == QStringList{QStringLiteral("Tongued (not bound)"), QStringLiteral("Legato"), QStringLiteral("Soft tongue"), QStringLiteral("Slide"),
                                 QStringLiteral("Staccato"), QStringLiteral("Flutter tongue"), QStringLiteral("None"), QStringLiteral("Half step above"),
                                 QStringLiteral("Whole step above"), QStringLiteral("Fall"), QStringLiteral("Doit")});
    for (const char* h : {"Bind to the previous note", "Tongue and sound", "Trill"}) CHECK(headings.contains(QString::fromLatin1(h)));

    // one entry, the note, its sign, the tone the program computes
    struct Way
    {
        const char* entry;
        int bit;
        const char* sign;
        const char* undo;
    };
    const Way ways[] = {{"instrumentReedArticulation", kStaccato, "•", "Staccato on"}, {"instrumentReedArticulation", kFlutterTongue, "Fl", "Flutter tongue on"},
                        {"instrumentBlownArticulation", kFall, "↘", "Fall on"}, {"instrumentBlownArticulation", kDoit, "↗", "Doit on"}};
    const Instrument& flute = jetInstrument("flute");
    const std::vector<float> plain = renderTone(flute, e.toneOf(0), kRate).data;
    for (const Way& w : ways)
    {
        CAPTURE(std::string(w.undo));
        const QString entry = QString::fromLatin1(w.entry) + QString::number(w.bit);
        e.choose(0, entry);
        CHECK(e.noteOf(0).articulations == w.bit);
        CHECK(e.reported.back() == QString::fromUtf8(w.undo));
        CHECK(NoteGrid::reedAbbreviation(e.noteOf(0), true) == QString::fromUtf8(w.sign));
        CHECK(renderTone(flute, e.toneOf(0), kRate).data != plain);
        e.choose(0, entry);
        CHECK(e.noteOf(0).articulations == 0);
    }
    // the binding: three kinds, each a chain of its own sound
    std::vector<std::vector<float>> bound;
    for (const int bit : {kLegato, kSoft, kSlide})
    {
        e.choose(8, QStringLiteral("instrumentBind%1").arg(bit));
        CHECK(e.noteOf(8).articulations == bit);
        CHECK(tonesOf(e.loop, static_cast<std::size_t>(e.slotAt(8)), e.a).empty());
        REQUIRE(e.toneOf(4).contour.size() == 1);
        bound.push_back(renderTone(flute, e.toneOf(4), kRate).data);
    }
    CHECK(bound[0] != bound[1]);
    CHECK(bound[1] != bound[2]);
    CHECK(bound[0] != bound[2]);
    // the trill, its rate and start
    e.choose(16, QStringLiteral("instrumentTrill2"));
    lumi::ui::setDialogObserverForTests([](QDialog& dialog) {
        dialog.findChild<QDoubleSpinBox*>(QStringLiteral("trillRate"))->setValue(7.5);
        return static_cast<int>(QDialog::Accepted);
    });
    e.choose(16, QStringLiteral("instrumentTrillEdit"));
    lumi::ui::setDialogObserverForTests({});
    CHECK(e.toneOf(16).trill.semitones == 2);
    CHECK(e.toneOf(16).trill.rate == 7.5);
    e.choose(28, QStringLiteral("instrumentTrill1"));
    CAPTURE(e.noteOf(28).trill.semitones);
    CAPTURE(e.grid->playingText(e.slotAt(28)).toStdString());
    CHECK(e.grid->playingText(e.slotAt(28)).startsWith(QStringLiteral("The trill has no effect: the instrument does not play ")));
    // what a flute does not know cannot be set by any other way either
    e.grid->markAll();
    for (const int bit : {kSlap, kSubtone, kGrowl}) CHECK_FALSE(e.grid->toggleArticulation(bit));

    // the lanes and the hint line
    const QStringList lanes = e.lanes();
    for (const char* l : {"Expression", "Vibrato", "Pitch", "breath", "lip"}) CHECK(lanes.contains(QString::fromLatin1(l)));
    for (const char* l : {"head", "swell", "tremulant"}) CHECK_FALSE(lanes.contains(QString::fromLatin1(l)));
    auto* hint = e.editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"));
    REQUIRE(hint != nullptr);
    CHECK_FALSE(hint->isHidden());
    CHECK(hint->text().contains(QStringLiteral("Fl flutter tongue")));
    CHECK_FALSE(hint->text().contains(QStringLiteral("Slp")));
    CHECK(hint->text().contains(QStringLiteral("out −1 · as tuned 0 · in +1")));
    e.show(lineLane("lip"));
    CHECK(e.grid->laneRange(lineLane("lip")) == std::pair<double, double>{-1.0, 1.0});

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_FLUTE_IMAGE"); !target.isEmpty())
    {
        e.choose(0, QStringLiteral("instrumentReedArticulation%1").arg(kFlutterTongue));
        e.choose(12, QStringLiteral("instrumentReedArticulation%1").arg(kStaccato));
        e.choose(24, QStringLiteral("instrumentBlownArticulation%1").arg(kFall));
        e.grab(target);
    }
}

TEST_CASE("Loop jet pipe 38-8e: the head of the shakuhachi as a lane in the editor")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFiles files;
    Editing e("shakuhachi", {noteAt(0, 8, 74), noteAt(8, 8, 77)});
    CHECK_FALSE(e.lanes().contains(QStringLiteral("lip")));
    const NoteGrid::StripLane head = lineLane("head");
    e.show(head);
    CHECK(e.grid->laneRange(head) == std::pair<double, double>{-2.0, 0.5});
    CHECK(e.editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->text().contains(QStringLiteral("meri −2 · as tuned 0 · kari +½")));
    CHECK(e.grid->laneValueText(head, -1.5) == QStringLiteral("-1.50 semitones"));

    // a point in the lane: the note sinks by what it says
    e.loop.pattern.front().timeLanes.lines = {LineLane{QStringLiteral("head"), {{0.0, 0.0}, {2.0, -2.0}}}};
    e.loop.sanitize();
    const ToneSpec t = e.toneOf(0);
    REQUIRE(t.switchContour.size() == 1);
    CHECK(t.switchContour.front().name == QStringLiteral("head"));
    ToneSpec flat = t;
    flat.switchContour.clear();
    const auto crossings = [&](const ToneSpec& x) {  // of the left channel, from 1 to 1.9 s
        const std::vector<float> d = renderTone(jetInstrument("shakuhachi"), x, kRate).data;
        std::vector<double> smooth(d.size() / 2);
        double low = 0.0, lower = 0.0;
        for (std::size_t i = 0; i < smooth.size(); ++i) low += 0.05 * (d[2 * i] - low), lower += 0.05 * (low - lower), smooth[i] = lower;
        int n = 0;
        for (std::size_t i = kRate; i < static_cast<std::size_t>(1.9 * kRate); ++i) n += smooth[i - 1] < 0.0 && smooth[i] >= 0.0;
        return n;
    };
    CHECK(1200.0 * std::log2(static_cast<double>(crossings(t)) / crossings(flat)) == doctest::Approx(-200.0).epsilon(0.05));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_FLUTE_IMAGE"); !target.isEmpty())
    {
        e.editor.setLoop(e.loop);
        e.grab(QString(target).replace(QStringLiteral(".png"), QStringLiteral("_shakuhachi.png")));
    }
}

TEST_CASE("Loop jet pipe 38-8e: swell and tremulant of the organ in the editor, for all pipes")
{
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFiles files;
    Editing e("pipe_organ", {noteAt(0, 8, 60), noteAt(3, 8, 64), noteAt(16, 8, 67)});
    // the menu: no ways of playing, and why
    const auto [entries, headings] = e.entries(0);
    CHECK(entries.isEmpty());
    CAPTURE(headings.join(QLatin1Char('|')).toStdString());
    CHECK(headings.contains(QStringLiteral("Each pipe speaks for itself")));
    for (const char* h : {"Bind to the previous note", "Tongue and sound", "Trill"}) CHECK_FALSE(headings.contains(QString::fromLatin1(h)));
    for (const int bit : {kLegato, kStaccato, kFlutterTongue, kFall}) CHECK_FALSE(e.grid->toggleArticulation(bit));
    CHECK_FALSE(e.grid->setTrill(1));
    CHECK(e.editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->isHidden());

    const QStringList lanes = e.lanes();
    CHECK(lanes.contains(QStringLiteral("swell")));
    CHECK(lanes.contains(QStringLiteral("tremulant")));
    for (const char* l : {"Expression", "Vibrato", "Pitch", "breath", "lip", "head"}) CHECK_FALSE(lanes.contains(QString::fromLatin1(l)));
    const NoteGrid::StripLane swell = lineLane("swell"), tremulant = switchLane("tremulant");
    e.show(swell);
    e.show(tremulant);
    CHECK(e.grid->laneValueText(tremulant, 1.0) == QStringLiteral("On"));
    CHECK(e.grid->laneValueText(tremulant, 0.0) == QStringLiteral("Off"));
    CHECK(e.grid->laneRange(tremulant) == std::pair<double, double>{0.0, 1.0});

    // without the tremulant a tone does not say where it starts; with it every tone does, the sound follows both lanes
    const ToneSpec plain = e.toneOf(3);
    CHECK(plain.startMs == 0);
    e.loop.pattern.front().timeLanes.lines = {LineLane{QStringLiteral("swell"), {{0.0, 1.0}, {12.0, 0.2}}}};
    e.loop.pattern.front().timeLanes.switchControl = {SwitchLane{QStringLiteral("tremulant"), {{0.0, 1.0}, {14.0, 0.0}}}};
    e.loop.sanitize();
    const ToneSpec t = e.toneOf(3);
    CHECK(t.startMs == 750);
    ToneSpec read;
    REQUIRE(parseTone(toneSound(t), read));
    CHECK(read.startMs == 750);
    CHECK(toneSound(read) == toneSound(t));
    CHECK(e.toneOf(16).startMs == 0);  // it stands still there
    const auto soundOf = [](const ToneSpec& x) { return renderTone(jetInstrument("pipe_organ"), x, kRate).data; };
    CHECK(soundOf(t) != soundOf(plain));
    ToneSpec elsewhere = t;
    elsewhere.startMs = 850;
    CHECK(soundOf(elsewhere) != soundOf(t));

    // a curve at the clip fades an organ too, although it has no lane Expression
    ToneSpec faded = plain;
    faded.clipExpression = {LevelPoint{0, 500}};
    const std::vector<float> whole = soundOf(plain), quarter = soundOf(faded);
    REQUIRE(whole.size() == quarter.size());
    double most = 0.0;
    for (std::size_t i = 0; i < whole.size(); ++i) most = std::max(most, std::abs(quarter[i] - 0.25 * static_cast<double>(whole[i])));
    CHECK(most < 1e-5);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_FLUTE_IMAGE"); !target.isEmpty())
    {
        e.editor.setLoop(e.loop);
        e.grab(QString(target).replace(QStringLiteral(".png"), QStringLiteral("_organ.png")));
    }
}

// --- 38-9: the bundled files (FL39 a, FL41 a) -----------------------------------------------------------------------

namespace
{

/// The instrument as the program writes it: the preset with its sources, the tuned curves of `werte/jet_pipe.txt`, the reference computed,
/// no pedals (a pipe has no damper; the table carries the key range, KL4 a).
Instrument bundledPipe(const std::string& name)
{
    const core_models::ParameterTable& table = jet::coreType().table;
    core_models::Values values = jetpipe::values(name);
    for (const core_models::ParameterSpec& a : table.values)
    {
        if (!a.tuned) continue;
        core_models::Curve curve = values.curve(a.name);
        curve.evidenceLevel = core_models::EvidenceLevel::Calculation;  // as the tuner gives them
        curve.origin = a.origin;
        curve.sources = {"lumiviz"};
        values.set(a.name, curve);
    }
    // the text file carries no fingerprints; that the curves belong to the preset is checked by a case 38-7e
    for (const core_models::ParameterSpec& a : table.values)
        if (a.tuned) values.rememberFingerprint(a.name, core_models::inputsFingerprint(table, values, a.name));
    std::sort(values.tunedFrom.begin(), values.tunedFrom.end());  // as a file gives them back
    // `werte/jet_pipe.txt` carries six digits; the file gets the reference its own values give, as the guard 34f recomputes it
    values.set(std::string(jet::kReference), core_models::normalizeByTable(core_models::cores(), jet::kCoreName, values));

    Instrument i;
    i.title = QString::fromStdString(jetpipe::preset(name).title);
    i.layers.resize(1);
    Layer& s = i.layers.front();
    s.name = i.title;
    s.coreName = QString::fromLatin1(jet::kCoreName.data(), static_cast<qsizetype>(jet::kCoreName.size()));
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

TEST_CASE("Loop jet pipe 38-9: the four files carry their preset and their tuning (LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE)")
{
    const core_models::ParameterTable& table = jet::coreType().table;
    for (const char* each : jetpipe::kNames)
    {
        const std::string name = each;
        CAPTURE(name);
        const Instrument target = bundledPipe(name);
        const QString path = QStringLiteral("asset/loop/instruments/") + QString::fromStdString(name) + QStringLiteral(".lvinst");
        if (qEnvironmentVariableIntValue("LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE") == 1)
        {
            QFile out(path);
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found - start from the project root");
            REQUIRE(out.write(QJsonDocument(asJson(target)).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(name << ".lvinst written - then instrument_catalog.py and make_instrument_credits.py");
        }
        QFile file(path);
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name << " not found - LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE=1");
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
        CHECK_MESSAGE(core_models::staleTunedValues(table, s.coreValues).empty(), "stale - tune anew, then LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE=1");
        for (const core_models::ParameterSpec& a : table.values)
        {
            CAPTURE(a.name);
            const core_models::Value* is = s.coreValues.find(a.name);
            const core_models::Value* wanted = target.layers.front().coreValues.find(a.name);
            REQUIRE(is != nullptr);
            REQUIRE(wanted != nullptr);
            CHECK_MESSAGE(*is == *wanted, "stale - LUMIVIZ_JET_PIPE_INSTRUMENTS_WRITE=1, then instrument_catalog.py");
        }
    }
}
