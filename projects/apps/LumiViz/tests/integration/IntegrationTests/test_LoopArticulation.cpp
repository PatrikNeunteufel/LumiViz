/**
 ****************************************************************************************
 * @file   test_LoopArticulation.cpp
 * @brief  Articulations, stage 24a: the model: strum on the pattern and on the instrument, the
 *         deviations of the chords (`Pattern::strokes`), the articulations of a note,
 *         Playing on the string; `.lvloop` version 9, `.lvinst` version 11
 *         (docs/audio/Saiten_Konzept.md; decisions Patrik S134: S-W2 a to S-W6 a, S-W9 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Model and files without sound. The evidence of the stage: every place that moves notes takes
 * the deviation of their chord along (S-W4 a), one part below per place; only the last
 * case (dragging a single note in the editor) needs a Qt application, nothing is
 * shown. How it sounds and when it strikes is checked by the stages 24b and 24c.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Chord.hpp"  // 26h: the examples with chord diagrams and voicings
#include "loop/Selection.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Articulation.hpp"

#include "LoopWithoutEngine.hpp"  // repoRoot

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>

#include <vector>

using namespace lumi::loop;

namespace
{

/// A loop with an instrument pattern of three chords and one melody note, one bar
/// of 16 steps: chord at 0 (E major grip), at 4 (two notes), at 8 (three notes),
/// one note at 12.
Loop probe()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Strum");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("guitar");
    m.bars = 1;
    m.notes = {Note{0, 2, 40}, Note{0, 2, 47}, Note{0, 2, 52}, Note{4, 2, 45}, Note{4, 2, 52},
               Note{8, 2, 43}, Note{8, 2, 47}, Note{8, 2, 55}, Note{12, 2, 64}};
    loop.pattern.push_back(m);
    loop.channels = {{QStringLiteral("Guitar"), true, {{m.name, 0, 1}}}};
    loop.sanitize();
    return loop;
}

Pattern& riff(Loop& loop)
{
    return loop.pattern[0];
}

QJsonObject patternJson(const QJsonObject& root)
{
    return root.value(QStringLiteral("patterns")).toArray().at(0).toObject();
}

/// The steps of the entries, in their order.
std::vector<int> stepsOf(const Pattern& m)
{
    std::vector<int> steps;
    for (const Stroke& a : m.strokes) steps.push_back(a.step);
    return steps;
}

/// A guitar in standard tuning, as the planning gets it from the instrument.
StringSet guitar()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

InstrumentLookup guitarOnly()
{
    return [](const QString& instrument) { return instrument == QLatin1String("guitar") ? guitar() : StringSet{}; };
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

}  // namespace

TEST_SUITE("LoopArticulation")
{
    TEST_CASE("Loop articulation: the hand — positions; direction; limits; names")
    {
        // --- this many positions a bar has: 4/4 with sixteenths
        CHECK(handPositions(HandGrid::Strike, 4, 4) == 4);
        CHECK(handPositions(HandGrid::HalfBeat, 4, 4) == 8);
        CHECK(handPositions(HandGrid::Step, 4, 4) == 16);
        CHECK(handPositions(HandGrid::HalfBeat, 3, 3) == 6);

        // --- the position of a step; in between the previous one counts (S-W3 a)
        CHECK(handPositionOf(HandGrid::HalfBeat, 0, 4, 4) == 0);
        CHECK(handPositionOf(HandGrid::HalfBeat, 1, 4, 4) == 0);  // "e" falls on the downstroke
        CHECK(handPositionOf(HandGrid::HalfBeat, 2, 4, 4) == 1);  // "and"
        CHECK(handPositionOf(HandGrid::HalfBeat, 15, 4, 4) == 7);
        CHECK(handPositionOf(HandGrid::HalfBeat, 16, 4, 4) == 0);  // the next bar starts from the front
        CHECK(handPositionOf(HandGrid::Strike, 7, 4, 4) == 1);
        CHECK(handPositionOf(HandGrid::Step, 21, 4, 4) == 5);
        // triplets: the half beat lies between two steps; the second step still belongs to the first half
        CHECK(handPositionOf(HandGrid::HalfBeat, 1, 4, 3) == 0);
        CHECK(handPositionOf(HandGrid::HalfBeat, 2, 4, 3) == 1);

        // --- the direction: set or alternating
        Strum strum;
        CHECK(strum.grid == HandGrid::HalfBeat);  // default: eighths in 4/4
        CHECK(strum.spreadMs == doctest::Approx(kDefaultSpreadMs));
        CHECK(directionAtPosition(strum, 0) == Direction::Down);
        CHECK(directionAtPosition(strum, 1) == Direction::Up);
        CHECK(directionAtPosition(strum, 6) == Direction::Down);
        strum.hand = handFromText(QStringLiteral("DDUU"));
        CHECK(directionAtPosition(strum, 1) == Direction::Down);
        CHECK(directionAtPosition(strum, 2) == Direction::Up);
        CHECK(directionAtPosition(strum, 5) == Direction::Up);  // alternating again after that
        CHECK(handAsText(strum.hand) == QStringLiteral("DDUU"));
        CHECK(handAsText(handFromText(QStringLiteral("dxu?"))) == QStringLiteral("DUUU"));  // unknown: alternating

        // --- sanitizing: one notation; what alternates anyway is dropped at the end
        Strum longLength;
        longLength.hand = handFromText(QStringLiteral("DDDUDUDU"));
        sanitizeStrum(longLength);
        CHECK(handAsText(longLength.hand) == QStringLiteral("DD"));  // from the third position on it alternates anyway
        Strum alternating;
        alternating.hand = handFromText(QStringLiteral("DUDUDU"));
        sanitizeStrum(alternating);
        CHECK(alternating.hand.empty());
        CHECK(alternating == Strum{});
        Strum tooMuch;
        tooMuch.hand = handFromText(QStringLiteral("UUUUUUUUUU"));
        sanitizeStrum(tooMuch, 4);  // a bar has only four positions
        CHECK(handAsText(tooMuch.hand) == QStringLiteral("UUU"));  // U U U U: the fourth would be Up anyway
        Strum wild;
        wild.spreadMs = 9999.0;
        wild.grid = static_cast<HandGrid>(7);
        sanitizeStrum(wild);
        CHECK(wild.spreadMs == doctest::Approx(kSpreadMaxMs));
        CHECK(wild.grid == HandGrid::HalfBeat);
        wild.spreadMs = -3.0;
        sanitizeStrum(wild);
        CHECK(wild.spreadMs == doctest::Approx(0.0));

        // --- the names in the file
        for (const HandGrid grid : {HandGrid::Strike, HandGrid::HalfBeat, HandGrid::Step})
            CHECK(handGridFromName(handGridName(grid)) == grid);
        CHECK(handGridFromName(QStringLiteral("quarter")) == HandGrid::HalfBeat);
        for (const StrokeKind kind : {StrokeKind::Hand, StrokeKind::Down, StrokeKind::Up, StrokeKind::Together})
            CHECK(strokeKindFromName(strokeKindName(kind)) == kind);
        CHECK(strokeKindFromName(QStringLiteral("sideways")) == StrokeKind::Hand);

        // --- a stroke deviates when its direction or its offset does
        CHECK_FALSE(Stroke{}.deviates());
        CHECK(Stroke{0, StrokeKind::Up}.deviates());
        CHECK(Stroke{0, StrokeKind::Hand, 40.0}.deviates());
        CHECK(Stroke{0, StrokeKind::Together}.deviates());
    }

    TEST_CASE("Loop articulation: .lvloop version 9 — Strum; strokes; articulations")
    {
        // --- without articulations: Strum is there all the same (S-W11 a), deviations and sixth values are not
        Loop simple = probe();
        const QJsonObject without = patternJson(asJson(simple));
        CHECK(asJson(simple).value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        CHECK(without.value(QStringLiteral("strum")).toObject() ==
              QJsonObject{{QStringLiteral("spread"), kDefaultSpreadMs}, {QStringLiteral("hand"), QStringLiteral("halfBeat")}});
        CHECK_FALSE(without.contains(QStringLiteral("strokes")));
        for (const QJsonValue& row : without.value(QStringLiteral("notes")).toArray()) CHECK(row.toArray().size() == 4);

        // --- with them: Strum, two deviations, articulations on two notes
        Loop loop = probe();
        Pattern& m = riff(loop);
        m.strum.spreadMs = 35.0;
        m.strum.grid = HandGrid::Step;
        m.strum.hand = handFromText(QStringLiteral("DDU"));
        setStroke(m, Stroke{4, StrokeKind::Up});
        setStroke(m, Stroke{8, StrokeKind::Hand, 80.0});
        m.notes[0].articulations = kPalmMute;
        m.notes[8].articulations = kHarmonic | kLetRing;
        m.notes[8].stringIndex = 5;
        loop.sanitize();

        const QJsonObject json = asJson(loop);
        const QJsonObject o = patternJson(json);
        const QJsonObject strum = o.value(QStringLiteral("strum")).toObject();
        CHECK(strum.value(QStringLiteral("spread")).toDouble() == doctest::Approx(35.0));
        CHECK(strum.value(QStringLiteral("hand")).toString() == QStringLiteral("step"));
        CHECK(strum.value(QStringLiteral("pattern")).toString() == QStringLiteral("DDU"));
        const QJsonArray strokes = o.value(QStringLiteral("strokes")).toArray();
        REQUIRE(strokes.size() == 2);
        CHECK(strokes[0].toObject() == QJsonObject{{QStringLiteral("step"), 4}, {QStringLiteral("stroke"), QStringLiteral("up")}});
        CHECK(strokes[1].toObject() == QJsonObject{{QStringLiteral("step"), 8},
                                                      {QStringLiteral("stroke"), QStringLiteral("hand")},
                                                      {QStringLiteral("spread"), 80.0}});
        const QJsonArray notes = o.value(QStringLiteral("notes")).toArray();
        CHECK(notes[0].toArray() == QJsonArray{0, 2, 40, 1.0, -1, kPalmMute});  // without a string: −1 as a placeholder
        CHECK(notes[1].toArray().size() == 4);
        CHECK(notes[8].toArray() == QJsonArray{12, 2, 64, 1.0, 5, kHarmonic | kLetRing});

        // --- and back: the same model
        Loop back;
        REQUIRE(fromJson(json, back));
        CHECK(back == loop);

        // --- a file of version 8: no strum, no deviations, no articulations
        QJsonObject old = json;
        old[QStringLiteral("version")] = 8;
        QJsonObject oldPattern = patternJson(old);
        oldPattern.remove(QStringLiteral("strum"));
        oldPattern.remove(QStringLiteral("strokes"));
        QJsonArray oldNotes;
        for (const QJsonValue& row : oldPattern.value(QStringLiteral("notes")).toArray())
        {
            QJsonArray values = row.toArray();
            while (values.size() > 5) values.removeLast();
            oldNotes.append(values);
        }
        oldPattern[QStringLiteral("notes")] = oldNotes;
        old[QStringLiteral("patterns")] = QJsonArray{oldPattern};
        Loop loaded;
        REQUIRE(fromJson(old, loaded));
        CHECK(riff(loaded).strum == Strum{});
        CHECK(riff(loaded).strokes.empty());
        for (const Note& note : riff(loaded).notes) CHECK(note.articulations == 0);

        // --- what this program does not know or what does not fit is put right by `sanitize`
        QJsonObject wild = json;
        QJsonObject wildPattern = patternJson(wild);
        QJsonArray wildNotes = wildPattern.value(QStringLiteral("notes")).toArray();
        wildNotes[1] = QJsonArray{0, 2, 47, 1.0, -1, 0x1800 | kTapping};  // bits from tomorrow (16 and 32 are known
                                                                          // since S136, 64, 128, 256 since 34m-8, 512
                                                                          // since 34m-10h-3, 1024 since S304)
        wildPattern[QStringLiteral("notes")] = wildNotes;
        wildPattern[QStringLiteral("strokes")] = QJsonArray{
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("down")}},
            QJsonObject{{QStringLiteral("step"), 4}, {QStringLiteral("stroke"), QStringLiteral("together")}},
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // twice: the first one stays
            QJsonObject{{QStringLiteral("step"), 6}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // nothing is struck there
            QJsonObject{{QStringLiteral("step"), 0}, {QStringLiteral("stroke"), QStringLiteral("hand")}},     // does not deviate
            QJsonObject{{QStringLiteral("step"), 12}, {QStringLiteral("stroke"), QStringLiteral("sideways")}, {QStringLiteral("spread"), 9999}}};
        wildPattern[QStringLiteral("strum")] = QJsonObject{{QStringLiteral("spread"), -5},
                                                          {QStringLiteral("hand"), QStringLiteral("halfBeat")},
                                                          {QStringLiteral("pattern"), QStringLiteral("UUUUUUUUUUUU")}};
        wild[QStringLiteral("patterns")] = QJsonArray{wildPattern};
        Loop sanitized;
        REQUIRE(fromJson(wild, sanitized));
        const Pattern& g = riff(sanitized);
        CHECK(g.notes[1].articulations == kTapping);
        CHECK(stepsOf(g) == std::vector<int>{4, 8, 12});
        CHECK(g.strokes[0].kind == StrokeKind::Together);
        CHECK(g.strokes[1].kind == StrokeKind::Down);
        CHECK(g.strokes[2] == Stroke{12, StrokeKind::Hand, kSpreadMaxMs});
        CHECK(g.strum.spreadMs == doctest::Approx(0.0));
        CHECK(handAsText(g.strum.hand) == QStringLiteral("UUUUUUU"));  // eight positions in 4/4; the eighth alternates
                                                                        // anyway

        // --- a drum kit carries none of it
        Loop drums;
        Pattern d;
        d.name = QStringLiteral("D");
        d.strum.spreadMs = 50.0;
        d.strokes = {Stroke{0, StrokeKind::Up}};
        drums.pattern = {d};
        drums.sanitize();
        CHECK(drums.pattern[0].strum == Strum{});
        CHECK(drums.pattern[0].strokes.empty());
    }

    TEST_CASE("Loop articulation: .lvinst version 11 — Strum on the instrument; Playing on the string; defaults for a pattern")
    {
        Instrument guitar;
        guitar.title = QStringLiteral("Strummer");
        guitar.layers[0].oscillation = Oscillation::String;
        guitar.layers[0].stringModel = StringModel::Waveguide;
        guitar.strings.openNote = {40, 45, 50, 55, 59, 64};

        // --- Strum is there with the default too (S-W11 a); Playing on every Extended KS / Waveguide string
        QJsonObject json = asJson(guitar);
        CHECK(kInstrumentFormatVersion >= 12);  // the fields exist since version 12 (S136, stage 25c)
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // the latest one is written
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject() == strumAsJson(Strum{}));
        CHECK_FALSE(asJson(Instrument{}).contains(QStringLiteral("strings")));  // no block without strings
        const QJsonObject performance = json.value(QStringLiteral("layers")).toArray().at(0).toObject().value(QStringLiteral("playing")).toObject();
        CHECK(performance.value(QStringLiteral("upLevel")).toDouble() == doctest::Approx(guitar.layers[0].upstrokeLevel));
        CHECK(performance.value(QStringLiteral("mute")).toDouble() == doctest::Approx(guitar.layers[0].handDamping));
        CHECK(performance.value(QStringLiteral("tapLevel")).toDouble() == doctest::Approx(guitar.layers[0].tappingLevel));
        CHECK(performance.value(QStringLiteral("touch")).toDouble() == doctest::Approx(guitar.layers[0].nodePressure));

        // --- a Classic string does not carry Playing (S-W6 a: no group there)
        Instrument classic = guitar;
        classic.layers[0].stringModel = StringModel::Classic;
        CHECK_FALSE(asJson(classic).value(QStringLiteral("layers")).toArray().at(0).toObject().contains(QStringLiteral("playing")));

        // --- set: there and back
        guitar.strings.strum.spreadMs = 12.0;
        guitar.strings.strum.hand = handFromText(QStringLiteral("DDUUDU"));
        guitar.layers[0].upstrokeLevel = 0.5;
        guitar.layers[0].handDamping = 0.9;
        guitar.layers[0].tappingLevel = 0.4;
        guitar.layers[0].nodePressure = 0.7;
        // version 12 (stage 25c): Fretless always, Slide time and Legato level in Playing
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("fretless")) == QJsonValue(false));
        CHECK(performance.value(QStringLiteral("slideTime")).toDouble() == doctest::Approx(kGlideMsDefault));
        CHECK(performance.value(QStringLiteral("legatoLevel")).toDouble() == doctest::Approx(kLegatoLevelDefault));
        guitar.strings.fretless = true;
        guitar.layers[0].glideMsPerSemitone = 35.0;
        guitar.layers[0].legatoLevel = 0.25;
        sanitizeStrings(guitar.strings);
        json = asJson(guitar);
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject().value(QStringLiteral("pattern")).toString() ==
              QStringLiteral("DDU"));  // sanitized: U D U at the end alternate anyway
        Instrument back;
        REQUIRE(fromJson(json, back));
        CHECK(back.strings == guitar.strings);
        CHECK(back.layers[0] == guitar.layers[0]);

        // --- values outside the limits; a file of version 10 does not know Playing
        QJsonObject wild = json;
        QJsonArray layers = wild.value(QStringLiteral("layers")).toArray();
        QJsonObject s = layers[0].toObject();
        s[QStringLiteral("playing")] = QJsonObject{{QStringLiteral("upLevel"), 7.0},
                                                   {QStringLiteral("mute"), -1.0},
                                                   {QStringLiteral("slideTime"), 500.0},
                                                   {QStringLiteral("legatoLevel"), 3.0}};
        layers[0] = s;
        wild[QStringLiteral("layers")] = layers;
        REQUIRE(fromJson(wild, back));
        CHECK(back.layers[0].upstrokeLevel == doctest::Approx(1.0));
        CHECK(back.layers[0].handDamping == doctest::Approx(0.0));
        CHECK(back.layers[0].glideMsPerSemitone == doctest::Approx(kGlideMsMax));
        CHECK(back.layers[0].legatoLevel == doctest::Approx(1.0));
        CHECK(back.strings.fretless);  // from the state that was set
        CHECK(back.layers[0].nodePressure == doctest::Approx(Layer{}.nodePressure));  // missing: the default
        QJsonObject ten = asJson(Instrument{});
        ten[QStringLiteral("version")] = 10;
        CHECK(fromJson(ten, back));
        CHECK(back.strings.strum == Strum{});
        QJsonObject tomorrow = json;
        tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool tooNew = false;
        CHECK_FALSE(fromJson(tomorrow, back, &tooNew));
        CHECK(tooNew);

        // --- a pattern gets the defaults of its instrument: String choice and Strum
        guitar.strings.choice = StringChoice::Hand;
        Pattern m;
        m.kind = PatternKind::Instrument;
        applyDefaults(m, guitar.strings);
        CHECK(m.stringChoice == StringChoice::Hand);
        CHECK(m.strum == guitar.strings.strum);
        applyDefaults(m, StringSet{});  // an instrument without strings: the defaults of the program
        CHECK(m.stringChoice == StringChoice::PerSound);
        CHECK(m.strum == Strum{});
    }

    TEST_CASE("Loop articulation: the deviation of a chord moves with its notes")
    {
        const auto withDeviations = [] {
            Loop loop = probe();
            setStroke(riff(loop), Stroke{0, StrokeKind::Up});
            setStroke(riff(loop), Stroke{8, StrokeKind::Together, 60.0});
            return loop;
        };
        const auto placesAt = [](const Pattern& m, int step) {
            std::vector<NotePlace> places;
            for (const Note& note : m.notes)
                if (note.step == step) places.push_back({note.step, note.height});
            return places;
        };
        constexpr int kSteps = 16;

        SUBCASE("set; replace; remove")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            CHECK(stepsOf(m) == std::vector<int>{0, 8});
            CHECK(strokeAt(m, 0)->kind == StrokeKind::Up);
            CHECK(strokeAt(m, 4) == nullptr);
            setStroke(m, Stroke{0, StrokeKind::Down});  // replaced
            CHECK(m.strokes.size() == 2);
            CHECK(strokeAt(m, 0)->kind == StrokeKind::Down);
            setStroke(m, Stroke{0});  // does not deviate: removed
            CHECK(stepsOf(m) == std::vector<int>{8});
            setStroke(m, Stroke{6, StrokeKind::Up});  // nothing is struck there
            CHECK(stepsOf(m) == std::vector<int>{8});
        }

        SUBCASE("copyNotes and insertNotes: the copy carries the deviation once per chord")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            const NoteCopy copy = copyNotes(m, placesAt(m, 8));
            REQUIRE(copy.strokes.size() == 1);
            CHECK(copy.strokes[0] == Stroke{0, StrokeKind::Together, 60.0});  // from the start of the copy
            // inserted at step 4: replaces the default of the chord there
            (void)insertNotes(m, copy, 4, kSteps);
            CHECK(*strokeAt(m, 4) == Stroke{4, StrokeKind::Together, 60.0});
            // a copy without a deviation leaves the one at the target
            const NoteCopy without = copyNotes(m, placesAt(m, 12));
            CHECK(without.strokes.empty());
            (void)insertNotes(m, without, 0, kSteps);
            CHECK(strokeAt(m, 0)->kind == StrokeKind::Up);
            // nothing goes beyond the end of the pattern
            (void)insertNotes(m, copy, 20, kSteps);
            CHECK(stepsOf(m) == std::vector<int>{0, 4, 8});
        }

        SUBCASE("deleteNotes: a chord without notes has no deviation any more — one with remaining notes keeps it")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            CHECK(deleteNotes(m, {{8, 43}, {8, 47}}));
            CHECK(strokeAt(m, 8) != nullptr);  // the note 55 still strikes
            CHECK(deleteNotes(m, placesAt(m, 8)));
            CHECK(stepsOf(m) == std::vector<int>{0});
        }

        SUBCASE("shiftNotes: the whole chord takes it along; a part takes it along and leaves it in place")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            std::vector<NotePlace> places = placesAt(m, 0);
            REQUIRE(shiftNotes(m, places, 2, 0, kSteps));
            CHECK(stepsOf(m) == std::vector<int>{2, 8});
            CHECK(strokeAt(m, 2)->kind == StrokeKind::Up);
            // two of the three notes at 8 to 10 (one pitch higher): both steps carry it
            std::vector<NotePlace> part{{8, 43}, {8, 47}};
            REQUIRE(shiftNotes(m, part, 2, 1, kSteps));
            CHECK(stepsOf(m) == std::vector<int>{2, 8, 10});
            CHECK(*strokeAt(m, 10) == Stroke{10, StrokeKind::Together, 60.0});
            // a chord without a deviation that meets one with a deviation: that one stays
            std::vector<NotePlace> twelve = placesAt(m, 12);
            REQUIRE(shiftNotes(m, twelve, -2, 0, kSteps));
            CHECK(strokeAt(m, 10)->kind == StrokeKind::Together);
            // a chord with a deviation that meets one: its own replaces the one there
            std::vector<NotePlace> two = placesAt(m, 2);
            REQUIRE(shiftNotes(m, two, 8, 0, kSteps));
            CHECK(strokeAt(m, 10)->kind == StrokeKind::Up);
            CHECK(strokeAt(m, 2) == nullptr);
        }

        SUBCASE("rotateNotes: in a circle — the deviation too")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            std::vector<NotePlace> all;
            for (const Note& note : m.notes) all.push_back({note.step, note.height});
            REQUIRE(rotateNotes(m, all, 6, kSteps));
            CHECK(stepsOf(m) == std::vector<int>{6, 14});
            CHECK(strokeAt(m, 6)->kind == StrokeKind::Up);
            CHECK(strokeAt(m, 14)->kind == StrokeKind::Together);
        }

        SUBCASE("setPatternBars with Repeat when lengthening: the deviations repeat")
        {
            Loop loop = withDeviations();
            REQUIRE(setPatternBars(loop, QStringLiteral("Strum"), 3, true));
            CHECK(stepsOf(riff(loop)) == std::vector<int>{0, 8, 16, 24, 32, 40});
            CHECK(strokeAt(riff(loop), 40)->kind == StrokeKind::Together);
            // without repeating: the new bars are empty, hence without a deviation too
            Loop without = withDeviations();
            REQUIRE(setPatternBars(without, QStringLiteral("Strum"), 3, false));
            CHECK(stepsOf(riff(without)) == std::vector<int>{0, 8});
        }

        SUBCASE("setGrid: the deviation stays at its position in the bar — or goes with its note")
        {
            Loop loop = withDeviations();
            REQUIRE(setGrid(loop, 4, 2));  // eighths: step 8 (beat 3) becomes 4
            CHECK(stepsOf(riff(loop)) == std::vector<int>{0, 4});
            Loop three = withDeviations();
            REQUIRE(setGrid(three, 2, 4));  // only two beats: beat 3 goes with its notes
            CHECK(stepsOf(riff(three)) == std::vector<int>{0});
        }

        SUBCASE("dragging a single note in the editor — also across another chord")
        {
            int argc = 1;
            char arg0[10] = "UnitTests";
            char* argv[2] = {arg0, nullptr};
            QApplication app{argc, argv};

            Loop loop = probe();
            Pattern& m = riff(loop);
            REQUIRE(deleteNotes(m, {{12, 64}}));
            REQUIRE(insertNotes(m, NoteCopy{{Note{0, 1, 60}}, 1, {}}, 12, kSteps).path == 0);
            setStroke(m, Stroke{12, StrokeKind::Up});
            setStroke(m, Stroke{8, StrokeKind::Together});
            loop.sanitize();

            NoteGrid grid;  // not shown: no window
            grid.resize(NoteGrid::kKeyboardWidth + 16 * NoteGrid::kStepWidth,
                          NoteGrid::kHeaderHeight + 30 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
            Pattern reported = riff(loop);
            grid.setPattern(reported, 4, 4);
            QObject::connect(&grid, &NoteGrid::changed, &grid, [&](const Pattern& fresh, const QString&) { reported = fresh; });
            grid.showPitch(60);
            const auto place = [&](int step, int height) {
                return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 5);
            };
            // grab the note at 12, drag it past the chord at 8 to 2
            mouse(grid, QEvent::MouseButtonPress, place(12, 60), Qt::LeftButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseMove, place(8, 60), Qt::NoButton, Qt::LeftButton);
            CHECK(strokeAt(grid.pattern(), 8)->kind == StrokeKind::Up);  // on the way: it brings its own along
            mouse(grid, QEvent::MouseMove, place(2, 60), Qt::NoButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseButtonRelease, place(2, 60), Qt::LeftButton, Qt::NoButton);
            // the chord at 8 has its own again; the note at 2 carries its own, there is none at 12 any more
            CHECK(stepsOf(reported) == std::vector<int>{2, 8});
            CHECK(strokeAt(reported, 2)->kind == StrokeKind::Up);
            CHECK(strokeAt(reported, 8)->kind == StrokeKind::Together);
        }
    }

    TEST_CASE("Loop articulation 24b: direction and offset per chord — from the hand; from the deviation")
    {
        // probe(): chords at 0 (strings 0, 1, 2), 4 (1, 2), 8 (0, 1, 3), a note at 12 (5).
        // Spread 8 ms per string (S-W12 a).
        Loop loop = probe();
        Pattern& m = riff(loop);
        const std::vector<Handle> grips = gripNotes(m, guitar());
        REQUIRE(grips.size() == 9);
        CHECK(grips[0].stringIndex == 0);
        CHECK(grips[1].stringIndex == 1);
        CHECK(grips[2].stringIndex == 2);
        CHECK(grips[7].stringIndex == 3);
        const auto offset = [&](const std::vector<StrokePlan>& plan) {
            std::vector<double> ms;
            for (const StrokePlan& a : plan) ms.push_back(a.offsetMs);
            return ms;
        };

        // --- the default (S-W10 a): on; 0, 4, 8 are positions of the hand going down (1/2 beat, even positions)
        std::vector<StrokePlan> plan = planStrokes(m, guitar(), grips, 4, 4);
        CHECK(offset(plan) == std::vector<double>{0, 8, 16, 0, 8, 0, 8, 24, 0});  // at 8 the hand skips string 2
        for (const StrokePlan& a : plan) CHECK(a.direction == Direction::Down);

        // --- the deviations: Up at 4, Together at 8, at 0 the hand with its own spread of 50 ms
        setStroke(m, Stroke{4, StrokeKind::Up});
        setStroke(m, Stroke{8, StrokeKind::Together});
        setStroke(m, Stroke{0, StrokeKind::Hand, 50.0});
        plan = planStrokes(m, guitar(), grips, 4, 4);
        CHECK(offset(plan) == std::vector<double>{0, 50, 100, 8, 0, 0, 0, 0, 0});
        CHECK(plan[3].direction == Direction::Up);  // Up: the high string first
        CHECK(plan[4].direction == Direction::Up);
        CHECK(plan[5].direction == Direction::Down);   // Together sounds like Down
        CHECK(plan[0].direction == Direction::Down);

        // --- the pattern of the hand: position 6 (step 12) upward; Spread 0 = at the same time
        Loop two = probe();
        Pattern& n = riff(two);
        n.strum.hand = handFromText(QStringLiteral("DDDDDDUD"));
        plan = planStrokes(n, guitar(), grips, 4, 4);
        CHECK(plan[8].direction == Direction::Up);
        CHECK(plan[0].direction == Direction::Down);
        n.strum.spreadMs = 0.0;
        plan = planStrokes(n, guitar(), grips, 4, 4);
        for (const StrokePlan& a : plan) CHECK(a.offsetMs == doctest::Approx(0.0));
        // in the grid Beat, step 12 is position 3: alternating, Up
        n.strum = Strum{};
        n.strum.grid = HandGrid::Strike;
        plan = planStrokes(n, guitar(), grips, 4, 4);
        CHECK(plan[3].direction == Direction::Up);  // step 4 = beat 2
        CHECK(plan[8].direction == Direction::Up);

        // --- without strings: nothing
        plan = planStrokes(m, StringSet{}, std::vector<Handle>(m.notes.size()), 4, 4);
        for (const StrokePlan& a : plan) CHECK(a == StrokePlan{});
    }

    TEST_CASE("Loop articulation 24b: Harmonic — natural flageolets before artificial ones (S-W7 a)")
    {
        // --- the partials above the fundamental
        CHECK(partialSemitones(1) == 0);
        CHECK(partialSemitones(2) == 12);
        CHECK(partialSemitones(3) == 19);
        CHECK(partialSemitones(4) == 24);
        CHECK(partialSemitones(5) == 28);
        CHECK(partialSemitones(6) == 31);
        CHECK(flageoletOn(guitar(), 0, 68) == Flageolet{5, 0, false});  // G#4 on the low E string
        CHECK(flageoletOn(guitar(), 1, 61) == Flageolet{2, 4, true});   // C#4: fretted at the 4th fret of the A string
        CHECK(flageoletOn(guitar(), 4, 59) == Flageolet{});              // the open string itself is not a flageolet
        CHECK(flageoletOn(guitar(), 5, 100) == Flageolet{});             // the node would lie above the 24th fret

        // --- the choice of string: each note by itself (different steps)
        Pattern m;
        m.kind = PatternKind::Instrument;
        m.instrument = QStringLiteral("guitar");
        m.notes = {Note{0, 1, 52, 1.0, -1, kHarmonic},   // E3: n = 2 on the low E string
                   Note{2, 1, 59, 1.0, -1, kHarmonic},   // B3: n = 3 on E, before the artificial one on A
                   Note{4, 1, 68, 1.0, -1, kHarmonic},   // G#4: n = 5 on E
                   Note{6, 1, 62, 1.0, -1, kHarmonic},   // D4: n = 2 on the D string
                   Note{8, 1, 61, 1.0, -1, kHarmonic},   // C#4: no natural one: artificial, the lowest hand position
                   Note{10, 1, 100, 1.0, -1, kHarmonic},  // E7: nowhere
                   Note{12, 1, 52},                        // E3 without Harmonic: fretted as before
                   Note{14, 1, 52, 1.0, 1, kHarmonic}};    // set to A, no flageolet there: the choice applies
        const std::vector<Handle> grips = gripNotes(m, guitar());
        REQUIRE(grips.size() == 8);
        CHECK(grips[0] == Handle{0, 0, true, 2});
        CHECK(grips[1] == Handle{0, 0, true, 3});
        CHECK(grips[2] == Handle{0, 0, true, 5});
        CHECK(grips[3] == Handle{2, 0, true, 2});
        CHECK(grips[4] == Handle{1, 4, true, 2});
        CHECK(grips[5] == Handle{5, 36, false, 1});  // not reachable: as an ordinary tone on the next best string
        CHECK(grips[6] == Handle{2, 2, true, 1});
        CHECK(grips[7] == Handle{0, 0, true, 2});
        // set where one exists: it counts
        m.notes[7].stringIndex = 0;
        CHECK(gripNotes(m, guitar())[7] == Handle{0, 0, true, 2});
    }

    TEST_CASE("Loop articulation 24b: the tones per occurrence — offset; direction; articulations; Let ring; plane sets the offset")
    {
        Loop loop = probe();
        Pattern& m = riff(loop);
        m.notes.push_back(Note{14, 2, 52, 1.0, -1, kHarmonic});  // step 14: position 7, Up
        m.notes[2].articulations = kLetRing;                     // E3 in the first chord, string 2
        m.notes[8].articulations = kPalmMute | kTapping;         // E4 an 12
        loop.sanitize();
        REQUIRE(m.notes.size() == 10);
        REQUIRE(loop.passMs() == 2000.0);

        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, guitarOnly());
        REQUIRE(tones.size() == 1);
        REQUIRE(tones[0].size() == 1);
        const std::vector<PlannedTone>& t = tones[0][0];
        CHECK(t[1].offsetMs == doctest::Approx(8.0));
        CHECK(t[2].offsetMs == doctest::Approx(16.0));
        // Let ring: held until the E3 of the chord at 4 strikes the same string (508 ms), 492 ms after its stroke
        CHECK(t[2].endMs == 492);
        CHECK(t[2].durationMs == 492);
        CHECK(t[1].durationMs == 250);  // without Let ring: its length
        // Palm mute and Tapping in the name; Let ring not (it is in the duration)
        CHECK(t[8].articulations == (kPalmMute | kTapping));
        CHECK(t[2].articulations == 0);
        CHECK(toneSound(t[8]).contains(QStringLiteral(":m:t")));
        // the flageolet at 14: E3 as partial 2 of the low E string, struck upward
        CHECK(t[9].partial == 2);
        CHECK(t[9].stringIndex == 0);
        CHECK(t[9].direction == Direction::Up);
        CHECK(toneSound(t[9]) == QStringLiteral("inst:guitar:52:250:s0:h2:u:e250"));

        // --- the name splits back into the same spec
        ToneSpec back;
        REQUIRE(parseTone(toneSound(t[9]), back));
        CHECK(back == static_cast<const ToneSpec&>(t[9]));
        REQUIRE(parseTone(toneSound(t[8]), back));
        CHECK(back == static_cast<const ToneSpec&>(t[8]));
        REQUIRE(parseTone(QStringLiteral("inst:C:/ich/eigen.lvinst:52:250:s0:h3:u:m:t:e40"), back));
        CHECK(back == ToneSpec{QStringLiteral("C:/ich/eigen.lvinst"), 52, 250, 0, 40, Direction::Up, kPalmMute | kTapping, 3});

        // --- plane: each strike where its step is, and later by its offset (8000 Hz: 8 samples per ms)
        const Procedure procedure = plane(loop, 8000, guitarOnly());
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const int sound = static_cast<int>(procedure.soundNames.indexOf(toneSound(t[i])));
            REQUIRE(sound >= 0);
            const std::int64_t expected = std::llround((m.notes[i].step * 125.0 + t[i].offsetMs) * 8.0);
            bool found = false;
            for (const Voice& voice : procedure.voices)
                if (voice.sound == sound)
                    for (const Strike& strike : voice.strikes) found = found || strike.frame == expected;
            CAPTURE(i);
            CHECK(found);
        }
        CHECK(procedure.soundNames == loop.soundNames(guitarOnly()));
    }

    TEST_CASE("Loop articulation: the four examples of the articulations (S136; S-W22 a) play what they show")
    {
        // from the file, with the strings of the bundled instruments, the way the program plans it
        const QDir folder(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
        const auto stringsOf = [&folder](const QString& name) {
            Instrument instrument;
            REQUIRE(loadInstrument(folder.filePath(QStringLiteral("instruments/%1.lvinst").arg(name)), instrument));
            return instrument.strings;
        };
        const auto load = [&folder](const char* file) {
            Loop loop;
            REQUIRE(loadLoop(folder.filePath(QString::fromLatin1(file)), loop));
            CHECK(loop.pattern.size() >= 2);
            return loop;
        };
        const auto pattern = [](const Loop& loop, const char* name) -> const Pattern& {
            const auto it = std::find_if(loop.pattern.begin(), loop.pattern.end(),
                                         [name](const Pattern& m) { return m.name == QString::fromLatin1(name); });
            REQUIRE(it != loop.pattern.end());
            return *it;
        };
        const auto count = [](const Pattern& m, int bits) {
            return std::count_if(m.notes.begin(), m.notes.end(), [bits](const Note& n) { return (n.articulations & bits) == bits; });
        };

        // --- strum_demo: Spread of the Guitar, Together on beat one of the fourth bar, ending with 40 ms
        {
            const Loop loop = load("strum_demo.lvloop");
            const Pattern& guitar = pattern(loop, "Guitar");
            CHECK(guitar.strum.spreadMs == doctest::Approx(7.5));
            CHECK(guitar.strum.hand.empty());  // D D U U D U is the alternating hand
            REQUIRE(guitar.strokes.size() == 2);
            CHECK(guitar.strokes[0] == Stroke{48, StrokeKind::Together, -1.0});
            CHECK(guitar.strokes[1] == Stroke{60, StrokeKind::Hand, 40.0});
            const StringSet strings = stringsOf(guitar.instrument);
            const auto grips = gripNotes(guitar, strings);
            CHECK(std::all_of(grips.begin(), grips.end(), [](const Handle& g) { return g.playable; }));
            const auto plan = planStrokes(guitar, strings, grips, loop.beatsPerBar, loop.stepsPerBeat);
            int upCount = 0;
            for (std::size_t i = 0; i < plan.size(); ++i)
                if (plan[i].direction == Direction::Up) ++upCount;
            CHECK(upCount > 0);  // the Ups of the hand arrive
        }
        // --- palm_mute_demo: muted eighths, only downstrokes, the ending rings out
        {
            const Loop loop = load("palm_mute_demo.lvloop");
            const Pattern& riff = pattern(loop, "Riff");
            CHECK(count(riff, kPalmMute) == 3 * 7 * 2);
            CHECK(count(riff, kLetRing) == 3);
            CHECK(handAsText(riff.strum.hand) == QStringLiteral("DDDDDDDD"));
            CHECK(count(pattern(loop, "Bass"), kPalmMute) == 3 * 7);
            const auto plan = planStrokes(riff, stringsOf(riff.instrument), gripNotes(riff, stringsOf(riff.instrument)),
                                        loop.beatsPerBar, loop.stepsPerBeat);
            CHECK(std::all_of(plan.begin(), plan.end(), [](const StrokePlan& a) { return a.direction == Direction::Down; }));
        }
        // --- harmonics_demo: every flageolet is a natural one on an open string
        {
            const Loop loop = load("harmonics_demo.lvloop");
            const Pattern& harmonicsPattern = pattern(loop, "Harmonics");
            CHECK(count(harmonicsPattern, kHarmonic | kLetRing) == static_cast<long long>(harmonicsPattern.notes.size()));
            const auto grips = gripNotes(harmonicsPattern, stringsOf(harmonicsPattern.instrument));
            REQUIRE(grips.size() == harmonicsPattern.notes.size());
            for (const Handle& g : grips)
            {
                CHECK(g.playable);
                CHECK(g.partial >= 2);
                CHECK(g.fret == 0);
            }
            CHECK(count(pattern(loop, "Arpeggio"), kLetRing) == 32);
        }
        // --- tapping_demo: the run on the high E string, two bars tapped, two plucked
        {
            const Loop loop = load("tapping_demo.lvloop");
            const Pattern& run = pattern(loop, "Tapping");
            CHECK(count(run, kTapping) == 32);
            CHECK(run.notes.size() == 64);
            const auto grips = gripNotes(run, stringsOf(run.instrument));
            CHECK(std::all_of(grips.begin(), grips.end(), [](const Handle& g) { return g.playable && g.stringIndex == 5; }));
        }
        // --- tabs_demo (26h): the accompaniment is chord diagrams of the templates, the lead line connects
        {
            const Loop loop = load("tabs_demo.lvloop");
            const Pattern& rhythm = pattern(loop, "Rhythm");
            const StringSet guitar = stringsOf(rhythm.instrument);
            Chord a7;
            REQUIRE(getChord(QStringLiteral("guitar/a_7_1"), a7));
            std::vector<std::pair<int, int>> target;
            for (const Note& n : chordNotes(a7, guitar, 4, 3, 0)) target.emplace_back(n.height, n.stringIndex);
            std::vector<std::pair<int, int>> actual;
            for (const Note& n : rhythm.notes)
                if (n.step == 4) actual.emplace_back(n.height, n.stringIndex);
            std::sort(target.begin(), target.end());
            std::sort(actual.begin(), actual.end());
            CHECK(actual == target);  // the way the window Chords sets them
            const Pattern& lead = pattern(loop, "Lead");
            CHECK(count(lead, kLegato) == 2);  // one hammer-on, one pull-off
            CHECK(count(lead, kSlide) == 2);
            CHECK(std::count_if(lead.notes.begin(), lead.notes.end(), [](const Note& n) { return !n.bend.empty(); }) == 3);
            const auto grips = gripNotes(lead, stringsOf(lead.instrument));
            REQUIRE(grips.size() == lead.notes.size());
            for (std::size_t i = 0; i < grips.size(); ++i)
            {
                CAPTURE(i);
                CHECK(grips[i].playable);
                CHECK(grips[i].stringIndex == lead.notes[i].stringIndex);
                if (lead.notes[i].articulations & kConnected)
                {
                    CHECK(grips[i].previous >= 0);  // the previous note lies on the same string
                    CHECK_FALSE(grips[i].connectionMissing);
                }
            }
        }
        // --- voicings_demo (26h): ii-V-I-vi from voicings of the templates, the lowest tone close to the previous one
        {
            const Loop loop = load("voicings_demo.lvloop");
            const Pattern& keys = pattern(loop, "Keys");
            const auto lowestIn = [&](int bar) {
                int low = 999;
                for (const Note& n : keys.notes)
                    if (n.step == 16 * bar) low = std::min(low, n.height);
                return low;
            };
            CHECK(lowestIn(0) == 50);
            CHECK(lowestIn(1) == 50);
            CHECK(lowestIn(2) == 52);
            CHECK(lowestIn(3) == 48);
            std::vector<int> dm7;
            for (const Note& n : keys.notes)
                if (n.step == 0) dm7.push_back(n.height);
            std::sort(dm7.begin(), dm7.end());
            CHECK(dm7 == std::vector<int>{50, 53, 57, 60});
            CHECK(detectChord(dm7) == ChordName{2, QStringLiteral("m7"), -1});
        }
    }

    TEST_CASE("Loop articulation 25a: Legato; Slide and Bend — the model; the limits; .lvloop version 10")
    {
        // --- the bits: two new ones, an unknown one is dropped when sanitizing
        CHECK(kAllArticulations == 2047);  // since 34m-8 also Fall, Doit, Growl (64, 128, 256), since 34m-10h-3 Soft
                                           // tongue (512), since S304 the upper manual (1024)
        CHECK(kConnected == (kLegato | kSlide));

        // --- the curve: limits, grid in quarters, sorted, the same time: the later one counts
        std::vector<BendPoint> bend{{0.5, 2.1}, {-0.2, 0.0}, {0.5, 1.9}, {2.0, 9.0}};
        sanitizeBend(bend);
        REQUIRE(bend.size() == 3);
        CHECK(bend[0] == BendPoint{0.0, 0.0});
        CHECK(bend[1] == BendPoint{0.5, 2.0});  // 1.9 on the grid
        CHECK(bend[2] == BendPoint{1.0, kBendSemitonesMax});
        // without bending: no bend
        std::vector<BendPoint> flat{{0.0, 0.0}, {1.0, 0.1}};
        sanitizeBend(flat);
        CHECK(flat.empty());
        // at most kBendPointsMax
        std::vector<BendPoint> many;
        for (int i = 0; i < 40; ++i) many.push_back({i / 40.0, 1.0});
        sanitizeBend(many);
        CHECK(many.size() == static_cast<std::size_t>(kBendPointsMax));

        // --- the bending over time: linear between the points, held before and after
        const std::vector<BendPoint> high{{0.25, 0.0}, {0.5, 2.0}, {1.0, 2.0}};
        CHECK(bendAt(high, 0.0) == 0.0);
        CHECK(bendAt(high, 0.375) == doctest::Approx(1.0));
        CHECK(bendAt(high, 0.75) == doctest::Approx(2.0));
        CHECK(bendAt({}, 0.5) == 0.0);
        // a pre-bend: already bent at the start, a jump at the same time
        const std::vector<BendPoint> before{{0.0, 2.0}, {0.5, 2.0}, {1.0, 0.0}};
        CHECK(bendAt(before, 0.0) == 2.0);
        CHECK(bendAt(before, 0.75) == doctest::Approx(1.0));

        // --- the file: Legato and Slide as bits, the bend as the seventh value, there and back
        Loop loop = probe();
        Pattern& m = loop.pattern[0];
        m.notes.push_back(Note{14, 2, 66, 0.8, -1, kLegato});
        Note bent{13, 3, 57, 0.9, 2, kSlide};
        bent.bend = {{0.0, 0.0}, {0.3, 2.0}, {1.0, 2.0}};
        m.notes.push_back(bent);
        loop.sanitize();
        const QJsonObject json = asJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray notes = json.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool legatoSeen = false, bendSeen = false;
        for (const QJsonValue& v : notes)
        {
            const QJsonArray row = v.toArray();
            if (row[2].toInt() == 66)
            {
                legatoSeen = true;
                CHECK(row.size() == 6);  // without a bend: string −1 and the bits
                CHECK(row[5].toInt() == kLegato);
            }
            if (row[2].toInt() == 57 && row[0].toInt() == 13)
            {
                bendSeen = true;
                REQUIRE(row.size() == 7);
                CHECK(row[6].toArray().size() == 3);
            }
        }
        CHECK(legatoSeen);
        CHECK(bendSeen);
        Loop back;
        REQUIRE(fromJson(json, back));
        CHECK(back == loop);

        // --- a note with only a bend: string and bits still come before it
        Loop bendOnly = probe();
        bendOnly.pattern[0].notes[8].bend = {{0.0, 0.0}, {1.0, 1.0}};
        const QJsonArray rows =
            asJson(bendOnly).value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool seen = false;
        for (const QJsonValue& v : rows)
            if (v.toArray().size() == 7)
            {
                seen = true;
                CHECK(v.toArray()[4].toInt() == -1);
                CHECK(v.toArray()[5].toInt() == 0);
            }
        CHECK(seen);

        // --- an unknown bit (2048; 1024 is known since S304) is dropped, a bend without bending too
        QJsonObject foreign = asJson(probe());
        QJsonArray pattern = foreign.value(QStringLiteral("patterns")).toArray();
        QJsonObject first = pattern[0].toObject();
        QJsonArray withForeign = first.value(QStringLiteral("notes")).toArray();
        withForeign.append(QJsonArray{2, 1, 50, 1.0, -1, 2048 | kSlide, QJsonArray{QJsonArray{0.0, 0.0}}});
        first[QStringLiteral("notes")] = withForeign;
        pattern[0] = first;
        foreign[QStringLiteral("patterns")] = pattern;
        Loop loaded;
        REQUIRE(fromJson(foreign, loaded));
        const auto it = std::find_if(loaded.pattern[0].notes.begin(), loaded.pattern[0].notes.end(),
                                     [](const Note& n) { return n.step == 2 && n.height == 50; });
        REQUIRE(it != loaded.pattern[0].notes.end());
        CHECK(it->articulations == kSlide);
        CHECK(it->bend.empty());

        // --- the bend moves with its note: move, copy and insert, rotate
        Pattern w = probe().pattern[0];
        constexpr int kSteps = 16;
        w.notes[8].bend = {{0.0, 0.0}, {0.5, 1.0}, {1.0, 1.0}};  // die Note an 12 (E4)
        w.notes[8].articulations = kLegato;
        std::vector<NotePlace> places{{12, 64}};
        REQUIRE(shiftNotes(w, places, 1, 2, kSteps));
        const auto present = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 13; });
        REQUIRE(present != w.notes.end());
        CHECK(present->height == 66);
        CHECK(present->bend.size() == 3);
        CHECK(present->articulations == kLegato);
        const std::vector<BendPoint> expected = present->bend;  // `da` is no longer valid after inserting
        const NoteCopy copy = copyNotes(w, {{13, 66}});
        (void)insertNotes(w, copy, 2, kSteps);
        const auto copied = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 2 && n.height == 66; });
        REQUIRE(copied != w.notes.end());
        CHECK(copied->bend == expected);
        CHECK(copied->articulations == kLegato);
        std::vector<NotePlace> toRotate{{2, 66}};
        REQUIRE(rotateNotes(w, toRotate, 4, kSteps));
        const auto rotated = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 6 && n.height == 66; });
        REQUIRE(rotated != w.notes.end());
        CHECK(rotated->bend.size() == 3);
    }

    TEST_CASE("Loop articulation 25b: chains — the string of the previous note; the contour; the bend in ms; the name")
    {
        StringSet guitar;
        guitar.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
        guitar.scaleLengthMm = 648.0;
        const auto pattern = [](std::vector<Note> notes) {
            Loop loop;  // 120 BPM, 4/4, four steps per beat: a step is 125 ms
            Pattern m;
            m.name = QStringLiteral("Lauf");
            m.kind = PatternKind::Instrument;
            m.instrument = QStringLiteral("guitar");
            m.bars = 1;
            m.notes = std::move(notes);
            loop.pattern.push_back(m);
            loop.channels = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
            loop.sanitize();
            return loop;
        };

        // --- 5h7p5 on the G string: A3 alone would lie there (2nd fret), B3 alone on the open B string;
        // with legato the run stays on the G string
        {
            Note h{2, 2, 59};
            h.articulations = kLegato;
            Note p{4, 2, 57};
            p.articulations = kLegato;
            const Loop loop = pattern({Note{0, 2, 57}, h, p});
            const Pattern& m = loop.pattern[0];
            const auto grips = gripNotes(m, guitar);
            REQUIRE(grips.size() == 3);
            CHECK(grips[0].stringIndex == 3);
            CHECK(grips[1].stringIndex == 3);
            CHECK(grips[1].fret == 4);
            CHECK(grips[1].previous == 0);
            CHECK(grips[2].stringIndex == 3);
            CHECK(grips[2].previous == 1);
            CHECK_FALSE(grips[1].connectionMissing);
            // without legato: the open B string
            const Loop without = pattern({Note{0, 2, 57}, Note{2, 2, 59}});
            CHECK(gripNotes(without.pattern[0], guitar)[1].stringIndex == 4);

            const auto chains = chainsInPattern(m, grips);
            REQUIRE(chains.size() == 1);
            CHECK(chains[0] == Chain{0, {1, 2}});
            ToneSpec tone;
            tone.durationMs = loop.noteMs(m.notes[0]);
            setChain(tone, loop, m, chains[0]);
            CHECK(tone.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
            CHECK(tone.durationMs == 750);  // to the end of the last note
            CHECK(tone.bend.empty());
        }

        // --- without a previous note: the connection is missing, the note strikes normally
        {
            Note slide{8, 2, 40};
            slide.articulations = kSlide;  // E2 only works on the E string, nothing had sounded there yet
            const Loop loop = pattern({Note{0, 2, 64}, slide});
            const auto grips = gripNotes(loop.pattern[0], guitar);
            CHECK(grips[1].connectionMissing);
            CHECK(grips[1].previous == -1);
            CHECK(grips[1].playable);
            CHECK(chainsInPattern(loop.pattern[0], grips).size() == 2);
            // a set string on which nothing sounded before
            Note isSet{4, 2, 64};
            isSet.stringIndex = 4;
            isSet.articulations = kLegato;
            const Loop two = pattern({Note{0, 2, 64}, isSet});
            CHECK(gripNotes(two.pattern[0], guitar)[1].connectionMissing);
        }

        // --- after a chord: from the nearest pitch: E2 A2 E3, then a hammer-on F#3 on the D string
        {
            Note hammer{2, 2, 54};
            hammer.articulations = kLegato;
            const Loop loop = pattern({Note{0, 4, 40}, Note{0, 4, 45}, Note{0, 4, 52}, hammer});
            const auto grips = gripNotes(loop.pattern[0], guitar);
            const auto here = std::find_if(loop.pattern[0].notes.begin(), loop.pattern[0].notes.end(),
                                           [](const Note& n) { return n.height == 54; }) -
                              loop.pattern[0].notes.begin();
            const auto from = std::find_if(loop.pattern[0].notes.begin(), loop.pattern[0].notes.end(),
                                          [](const Note& n) { return n.height == 52; }) -
                             loop.pattern[0].notes.begin();
            CHECK(grips[static_cast<std::size_t>(here)].stringIndex == 2);
            CHECK(grips[static_cast<std::size_t>(here)].previous == static_cast<int>(from));
        }

        // --- the bend in ms: on the time of its note; the next note without a bend releases it in a jump
        {
            Note bent{0, 2, 57};
            bent.bend = {{0.0, 0.0}, {0.5, 2.0}, {1.0, 2.0}};
            Note advance{2, 2, 59};
            advance.articulations = kLegato;
            const Loop loop = pattern({bent, advance});
            const Pattern& m = loop.pattern[0];
            const auto grips = gripNotes(m, guitar);
            ToneSpec tone;
            tone.durationMs = loop.noteMs(m.notes[0]);
            setChain(tone, loop, m, chainsInPattern(m, grips)[0]);
            CHECK(tone.bend == std::vector<ToneBend>{{0, 0}, {125, 8}, {250, 8}, {250, 0}});
            // a note alone: only its bend, from 0
            const Loop alone = pattern({bent});
            ToneSpec single;
            single.durationMs = alone.noteMs(alone.pattern[0].notes[0]);
            setChain(single, alone, alone.pattern[0], Chain{0, {}});
            CHECK(single.bend == std::vector<ToneBend>{{0, 0}, {125, 8}, {250, 8}});
            CHECK(single.contour.empty());
            // a bend only on the second note: unbent before that
            Note first{0, 2, 57};
            Note then{2, 2, 59};
            then.articulations = kSlide;
            then.bend = {{0.0, 2.0}, {1.0, 0.0}};  // a pre-bend, released
            const Loop late = pattern({first, then});
            ToneSpec two;
            setChain(two, late, late.pattern[0], chainsInPattern(late.pattern[0], gripNotes(late.pattern[0], guitar))[0]);
            CHECK(two.bend == std::vector<ToneBend>{{0, 0}, {250, 0}, {250, 8}, {500, 0}});
            CHECK(two.contour == std::vector<ToneChange>{{250, 59, true}});
        }

        // --- the name carries contour and bend readably and reads back (S-L6 a)
        {
            ToneSpec tone;
            tone.instrument = QStringLiteral("guitar");
            tone.height = 57;
            tone.durationMs = 750;
            tone.stringIndex = 3;
            tone.contour = {{250, 59, false}, {500, 62, true}};
            tone.bend = {{0, 0}, {90, 8}, {400, 8}};
            tone.endMs = 900;
            const QString name = toneSound(tone);
            CHECK(name == QStringLiteral("inst:guitar:57:750:s3:v250l59,500g62:b0-0,90-8,400-8:e900"));
            ToneSpec back;
            REQUIRE(parseTone(name, back));
            CHECK(back == tone);
            // without contour and bend: the same name as before
            tone.contour.clear();
            tone.bend.clear();
            CHECK(toneSound(tone) == QStringLiteral("inst:guitar:57:750:s3:e900"));
            // broken: is not read
            ToneSpec nothing;
            CHECK_FALSE(parseTone(QStringLiteral("inst:guitar:57:750:v250x59"), nothing));
            CHECK_FALSE(parseTone(QStringLiteral("inst:guitar:57:750:b90"), nothing));
        }
    }

    TEST_CASE("Loop articulation 25c: the planning plays a chain as one tone of the string and the other layers per note")
    {
        StringSet guitar;
        guitar.openNote = tuningTemplates()[0].openNote;
        guitar.scaleLengthMm = 648.0;
        const InstrumentLookup strings = [guitar](const QString&) { return guitar; };
        Loop loop;  // 120 BPM: a step 125 ms, a bar 2 s
        Pattern m;
        m.name = QStringLiteral("Lauf");
        m.kind = PatternKind::Instrument;
        m.instrument = QStringLiteral("guitar");
        m.bars = 1;
        Note h{2, 2, 59};
        h.articulations = kLegato;
        Note p{4, 2, 57};
        p.articulations = kLegato | kLetRing;
        Note bent{8, 4, 64};
        bent.bend = {{0.0, 0.0}, {0.5, 2.0}};
        m.notes = {Note{0, 2, 57}, h, p, bent};
        loop.pattern.push_back(m);
        loop.channels = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
        loop.sanitize();

        const std::vector<ClipTones> tones = tonesInChannel(loop, 0, strings);
        REQUIRE(tones.size() == 1);
        REQUIRE(tones[0].size() == 1);
        const std::vector<PlannedTone>& round = tones[0][0];
        REQUIRE(round.size() == 4);
        // the head: the remaining layers as a tone of their own, plus the string over the chain
        CHECK(round[0].part == TonePart::Own);
        REQUIRE(round[0].extra.size() == 1);
        const ToneSpec& stringIndex = round[0].extra.front();
        CHECK(stringIndex.part == TonePart::Following);
        CHECK(stringIndex.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
        CHECK(stringIndex.stringIndex == 3);
        // the end: the next note on the G string is only struck in the next pass; the
        // last note carries Let ring, so the string sounds until then
        CHECK(stringIndex.endMs == 2000);
        CHECK(stringIndex.durationMs == 2000);
        // the links: only their remaining layers, without an end and without strum
        for (const std::size_t i : {std::size_t{1}, std::size_t{2}})
        {
            CHECK(round[i].part == TonePart::Own);
            CHECK(round[i].endMs == 0);
            CHECK(round[i].offsetMs == 0.0);
            CHECK(round[i].extra.empty());
        }
        // a note with a bend alone: the bend in the tone itself, all layers
        CHECK(round[3].part == TonePart::All);
        CHECK(round[3].bend == std::vector<ToneBend>{{0, 0}, {250, 8}});
        CHECK(round[3].extra.empty());

        // the names: the tone of the string is among the sounds, with :p1; the tones of the notes with :p2
        const QStringList names = loop.soundNames(strings);
        CHECK(names.contains(toneSound(stringIndex)));
        CHECK(toneSound(stringIndex).contains(QStringLiteral(":p1")));
        CHECK(toneSound(round[1]).endsWith(QStringLiteral(":p2")));
        ToneSpec back;
        REQUIRE(parseTone(toneSound(stringIndex), back));
        CHECK(back == stringIndex);
    }

    TEST_CASE("Loop articulation 25c-4: In a legato per layer — Own note; Follow string; always in the .lvinst")
    {
        Instrument instrument;
        instrument.strings = guitar();
        Layer stringIndex;
        stringIndex.oscillation = Oscillation::String;
        stringIndex.stringModel = StringModel::Waveguide;
        Layer area;
        area.oscillation = Oscillation::Sawtooth;
        Layer classic;
        classic.oscillation = Oscillation::String;  // Classic: a remaining layer like any other
        instrument.layers = {stringIndex, area, classic};

        // --- who follows: the string always, any other by its switch; default Own note
        CHECK(isStringLayer(stringIndex));
        CHECK_FALSE(isStringLayer(classic));
        CHECK(layerFollowsString(stringIndex));
        CHECK_FALSE(layerFollowsString(area));
        CHECK_FALSE(layerFollowsString(classic));
        area.followsString = true;
        CHECK(layerFollowsString(area));

        // --- the file: `inALegato` on every layer except the string, with the default too (S-W11 a)
        instrument.layers[1].followsString = true;
        const QJsonObject json = asJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // the latest one is written
        const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(layers.size() == 3);
        CHECK_FALSE(layers.at(0).toObject().contains(QStringLiteral("inALegato")));
        CHECK(layers.at(1).toObject().value(QStringLiteral("inALegato")).toString() == QStringLiteral("followString"));
        CHECK(layers.at(2).toObject().value(QStringLiteral("inALegato")).toString() == QStringLiteral("ownNote"));
        Instrument back;
        REQUIRE(fromJson(json, back));
        CHECK(back.layers[1].followsString);
        CHECK_FALSE(back.layers[2].followsString);
        back.name = instrument.name;
        CHECK(back == instrument);

        // --- if the field is missing or unknown: Own note
        QJsonObject old = json;
        QJsonArray without = layers;
        QJsonObject one = without.at(1).toObject();
        one.remove(QStringLiteral("inALegato"));
        without.replace(1, one);
        one[QStringLiteral("inALegato")] = QStringLiteral("sideways");
        without.replace(2, one);
        old[QStringLiteral("layers")] = without;
        Instrument loaded;
        REQUIRE(fromJson(old, loaded));
        CHECK_FALSE(loaded.layers[1].followsString);
        CHECK_FALSE(loaded.layers[2].followsString);

        // --- the bundled string instruments: every layer except the string carries the field
        const QDir folder(looptest::repoRoot().filePath(QStringLiteral("asset/loop/instruments")));
        int checked = 0;
        for (const QString& name : folder.entryList({QStringLiteral("*.lvinst")}, QDir::Files))
        {
            QFile file(folder.filePath(name));
            REQUIRE(file.open(QIODevice::ReadOnly));
            const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
            if (root.value(QStringLiteral("version")).toInt() < 12) continue;
            CAPTURE(name);
            for (const QJsonValue& value : root.value(QStringLiteral("layers")).toArray())
            {
                const QJsonObject s = value.toObject();
                // the fretted string (Extended KS, Waveguide), not the hammer string (`modal`, S157: grand_piano),
                // which carries `inALegato` like any other layer (`isStringLayer`)
                const QString model = s.value(QStringLiteral("stringModel")).toString();
                const bool stringLayer = s.value(QStringLiteral("waveform")).toString() == QStringLiteral("string") &&
                                           (model == QStringLiteral("extendedKS") || model == QStringLiteral("waveguide"));
                CHECK(s.contains(QStringLiteral("inALegato")) == !stringLayer);
                ++checked;
            }
        }
        CHECK(checked >= 13);
    }
}
