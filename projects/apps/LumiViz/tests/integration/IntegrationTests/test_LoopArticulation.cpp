/**
 ****************************************************************************************
 * @file   test_LoopSpielweise.cpp
 * @brief  Spielweisen, Stufe 24a: das Modell — Strum am Muster und am Instrument, die
 *         Abweichungen der Akkorde (`Muster::anschlaege`), die Artikulationen einer Note,
 *         Playing an der Saite; `.lvloop` Fassung 9, `.lvinst` Fassung 11
 *         (docs/audio/Saiten_Konzept.md; Entscheide Patrik S134: S-W2 a bis S-W6 a, S-W9 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Modell und Dateien ohne Ton. Der Beleg der Stufe: jede Stelle, die Noten bewegt, nimmt
 * die Abweichung ihres Akkords mit (S-W4 a) — je Stelle ein Teil unten; nur der letzte
 * Fall (das Ziehen einer einzelnen Note im Editor) braucht eine Qt-Anwendung, gezeigt wird
 * nichts. Wie es klingt und wann es anschlaegt, pruefen die Stufen 24b und 24c.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Chord.hpp"  // 26h: die Beispiele mit Griffbildern und Voicings
#include "loop/Selection.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Articulation.hpp"

#include "LoopWithoutEngine.hpp"  // repoWurzel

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

/// Ein Loop mit einem Instrument-Muster aus drei Akkorden und einer Melodienote, ein Takt
/// mit 16 Schritten: Akkord an 0 (E-Dur-Griff), an 4 (zwei Noten), an 8 (drei Noten),
/// eine Note an 12.
Loop probe()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Strum");
    m.art = PatternKind::Instrument;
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

/// Die Schritte der Eintraege, in ihrer Reihenfolge.
std::vector<int> stepsOf(const Pattern& m)
{
    std::vector<int> steps;
    for (const Stroke& a : m.strokes) steps.push_back(a.step);
    return steps;
}

/// Eine Gitarre in Standardstimmung, wie die Planung sie vom Instrument erfaehrt.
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

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

}  // namespace

TEST_SUITE("LoopArticulation")
{
    TEST_CASE("Loop articulation: the hand — positions; direction; limits; names")
    {
        // --- so viele Stellen hat ein Takt: 4/4 mit Sechzehnteln
        CHECK(handPositions(HandGrid::Strike, 4, 4) == 4);
        CHECK(handPositions(HandGrid::HalfBeat, 4, 4) == 8);
        CHECK(handPositions(HandGrid::Step, 4, 4) == 16);
        CHECK(handPositions(HandGrid::HalfBeat, 3, 3) == 6);

        // --- die Stelle eines Schritts; dazwischen gilt die vorige (S-W3 a)
        CHECK(handPositionOf(HandGrid::HalfBeat, 0, 4, 4) == 0);
        CHECK(handPositionOf(HandGrid::HalfBeat, 1, 4, 4) == 0);  // „e" faellt auf den Abschlag
        CHECK(handPositionOf(HandGrid::HalfBeat, 2, 4, 4) == 1);  // „und"
        CHECK(handPositionOf(HandGrid::HalfBeat, 15, 4, 4) == 7);
        CHECK(handPositionOf(HandGrid::HalfBeat, 16, 4, 4) == 0);  // der naechste Takt beginnt vorn
        CHECK(handPositionOf(HandGrid::Strike, 7, 4, 4) == 1);
        CHECK(handPositionOf(HandGrid::Step, 21, 4, 4) == 5);
        // Triolen: der halbe Schlag liegt zwischen zwei Schritten — der zweite Schritt gehoert noch zur ersten Haelfte
        CHECK(handPositionOf(HandGrid::HalfBeat, 1, 4, 3) == 0);
        CHECK(handPositionOf(HandGrid::HalfBeat, 2, 4, 3) == 1);

        // --- die Richtung: gesetzt oder abwechselnd
        Strum strum;
        CHECK(strum.grid == HandGrid::HalfBeat);  // Vorgabe: Achtel bei 4/4
        CHECK(strum.spreadMs == doctest::Approx(kDefaultSpreadMs));
        CHECK(directionAtPosition(strum, 0) == Direction::Ab);
        CHECK(directionAtPosition(strum, 1) == Direction::Up);
        CHECK(directionAtPosition(strum, 6) == Direction::Ab);
        strum.hand = handFromText(QStringLiteral("DDUU"));
        CHECK(directionAtPosition(strum, 1) == Direction::Ab);
        CHECK(directionAtPosition(strum, 2) == Direction::Up);
        CHECK(directionAtPosition(strum, 5) == Direction::Up);  // dahinter wieder abwechselnd
        CHECK(handAlsText(strum.hand) == QStringLiteral("DDUU"));
        CHECK(handAlsText(handFromText(QStringLiteral("dxu?"))) == QStringLiteral("DUUU"));  // unbekannt: abwechselnd

        // --- richten: eine Schreibweise — hinten weg, was ohnehin abwechselt
        Strum longLength;
        longLength.hand = handFromText(QStringLiteral("DDDUDUDU"));
        sanitizeStrum(longLength);
        CHECK(handAlsText(longLength.hand) == QStringLiteral("DD"));  // ab der dritten Stelle wechselt es ohnehin ab
        Strum alternating;
        alternating.hand = handFromText(QStringLiteral("DUDUDU"));
        sanitizeStrum(alternating);
        CHECK(alternating.hand.empty());
        CHECK(alternating == Strum{});
        Strum tooMuch;
        tooMuch.hand = handFromText(QStringLiteral("UUUUUUUUUU"));
        sanitizeStrum(tooMuch, 4);  // ein Takt hat nur vier Stellen
        CHECK(handAlsText(tooMuch.hand) == QStringLiteral("UUU"));  // U U U U — die vierte waere ohnehin Up
        Strum wild;
        wild.spreadMs = 9999.0;
        wild.grid = static_cast<HandGrid>(7);
        sanitizeStrum(wild);
        CHECK(wild.spreadMs == doctest::Approx(kSpreadMaxMs));
        CHECK(wild.grid == HandGrid::HalfBeat);
        wild.spreadMs = -3.0;
        sanitizeStrum(wild);
        CHECK(wild.spreadMs == doctest::Approx(0.0));

        // --- die Namen in der Datei
        for (const HandGrid grid : {HandGrid::Strike, HandGrid::HalfBeat, HandGrid::Step})
            CHECK(handGridFromName(handGridName(grid)) == grid);
        CHECK(handGridFromName(QStringLiteral("quarter")) == HandGrid::HalfBeat);
        for (const StrokeKind art : {StrokeKind::Hand, StrokeKind::Ab, StrokeKind::Up, StrokeKind::Together})
            CHECK(strokeKindFromName(strokeKindName(art)) == art);
        CHECK(strokeKindFromName(QStringLiteral("sideways")) == StrokeKind::Hand);

        // --- ein Anschlag weicht ab, wenn Richtung oder Versatz es tun
        CHECK_FALSE(Stroke{}.deviates());
        CHECK(Stroke{0, StrokeKind::Up}.deviates());
        CHECK(Stroke{0, StrokeKind::Hand, 40.0}.deviates());
        CHECK(Stroke{0, StrokeKind::Together}.deviates());
    }

    TEST_CASE("Loop articulation: .lvloop version 9 — Strum; strokes; articulations")
    {
        // --- ohne Spielweisen: Strum steht trotzdem da (S-W11 a), Abweichungen und sechste Werte nicht
        Loop simple = probe();
        const QJsonObject without = patternJson(alsJson(simple));
        CHECK(alsJson(simple).value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        CHECK(without.value(QStringLiteral("strum")).toObject() ==
              QJsonObject{{QStringLiteral("spread"), kDefaultSpreadMs}, {QStringLiteral("hand"), QStringLiteral("halfBeat")}});
        CHECK_FALSE(without.contains(QStringLiteral("strokes")));
        for (const QJsonValue& row : without.value(QStringLiteral("notes")).toArray()) CHECK(row.toArray().size() == 4);

        // --- mit: Strum, zwei Abweichungen, Artikulationen an zwei Noten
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

        const QJsonObject json = alsJson(loop);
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
        CHECK(notes[0].toArray() == QJsonArray{0, 2, 40, 1.0, -1, kPalmMute});  // ohne Saite: −1 als Platzhalter
        CHECK(notes[1].toArray().size() == 4);
        CHECK(notes[8].toArray() == QJsonArray{12, 2, 64, 1.0, 5, kHarmonic | kLetRing});

        // --- und zurueck: dasselbe Modell
        Loop back;
        REQUIRE(fromJson(json, back));
        CHECK(back == loop);

        // --- eine Datei der Fassung 8: kein Strum, keine Abweichungen, keine Artikulationen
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

        // --- was dieses Programm nicht kennt oder was nicht passt, richtet `richte`
        QJsonObject wild = json;
        QJsonObject wildPattern = patternJson(wild);
        QJsonArray wildNotes = wildPattern.value(QStringLiteral("notes")).toArray();
        wildNotes[1] = QJsonArray{0, 2, 47, 1.0, -1, 0x1800 | kTapping};  // Bits von morgen (seit S136 sind 16 und 32, seit 34m-8 64, 128, 256, seit 34m-10h-3 512, seit S304 1024 bekannt)
        wildPattern[QStringLiteral("notes")] = wildNotes;
        wildPattern[QStringLiteral("strokes")] = QJsonArray{
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("down")}},
            QJsonObject{{QStringLiteral("step"), 4}, {QStringLiteral("stroke"), QStringLiteral("together")}},
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // zweimal: der erste bleibt
            QJsonObject{{QStringLiteral("step"), 6}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // dort schlaegt nichts an
            QJsonObject{{QStringLiteral("step"), 0}, {QStringLiteral("stroke"), QStringLiteral("hand")}},     // weicht nicht ab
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
        CHECK(g.strokes[0].art == StrokeKind::Together);
        CHECK(g.strokes[1].art == StrokeKind::Ab);
        CHECK(g.strokes[2] == Stroke{12, StrokeKind::Hand, kSpreadMaxMs});
        CHECK(g.strum.spreadMs == doctest::Approx(0.0));
        CHECK(handAlsText(g.strum.hand) == QStringLiteral("UUUUUUU"));  // acht Stellen bei 4/4; die achte wechselt ohnehin ab

        // --- ein Drumkit traegt nichts davon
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

        // --- Strum steht auch mit der Vorgabe da (S-W11 a); Playing an jeder Saite Extended KS / Waveguide
        QJsonObject json = alsJson(guitar);
        CHECK(kInstrumentFormatVersion >= 12);  // die Felder gibt es seit Fassung 12 (S136, Stufe 25c)
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject() == strumAlsJson(Strum{}));
        CHECK_FALSE(alsJson(Instrument{}).contains(QStringLiteral("strings")));  // ohne Saiten kein Block
        const QJsonObject performance = json.value(QStringLiteral("layers")).toArray().at(0).toObject().value(QStringLiteral("playing")).toObject();
        CHECK(performance.value(QStringLiteral("upLevel")).toDouble() == doctest::Approx(guitar.layers[0].upstrokeLevel));
        CHECK(performance.value(QStringLiteral("mute")).toDouble() == doctest::Approx(guitar.layers[0].handDamping));
        CHECK(performance.value(QStringLiteral("tapLevel")).toDouble() == doctest::Approx(guitar.layers[0].tappingLevel));
        CHECK(performance.value(QStringLiteral("touch")).toDouble() == doctest::Approx(guitar.layers[0].nodePressure));

        // --- eine Saite Classic traegt Playing nicht (S-W6 a: dort keine Gruppe)
        Instrument classic = guitar;
        classic.layers[0].stringModel = StringModel::Classic;
        CHECK_FALSE(alsJson(classic).value(QStringLiteral("layers")).toArray().at(0).toObject().contains(QStringLiteral("playing")));

        // --- gesetzt: hin und zurueck
        guitar.strings.strum.spreadMs = 12.0;
        guitar.strings.strum.hand = handFromText(QStringLiteral("DDUUDU"));
        guitar.layers[0].upstrokeLevel = 0.5;
        guitar.layers[0].handDamping = 0.9;
        guitar.layers[0].tappingLevel = 0.4;
        guitar.layers[0].nodePressure = 0.7;
        // Fassung 12 (Stufe 25c): Fretless immer, Slide time und Legato level in Playing
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("fretless")) == QJsonValue(false));
        CHECK(performance.value(QStringLiteral("slideTime")).toDouble() == doctest::Approx(kGlideMsDefault));
        CHECK(performance.value(QStringLiteral("legatoLevel")).toDouble() == doctest::Approx(kLegatoLevelDefault));
        guitar.strings.fretless = true;
        guitar.layers[0].glideMsPerSemitone = 35.0;
        guitar.layers[0].legatoLevel = 0.25;
        sanitizeStrings(guitar.strings);
        json = alsJson(guitar);
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject().value(QStringLiteral("pattern")).toString() ==
              QStringLiteral("DDU"));  // gerichtet: U D U am Ende wechseln ohnehin ab
        Instrument back;
        REQUIRE(fromJson(json, back));
        CHECK(back.strings == guitar.strings);
        CHECK(back.layers[0] == guitar.layers[0]);

        // --- Werte ausserhalb der Grenzen; eine Datei der Fassung 10 kennt Playing nicht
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
        CHECK(back.strings.fretless);  // aus dem gesetzten Stand
        CHECK(back.layers[0].nodePressure == doctest::Approx(Layer{}.nodePressure));  // fehlt: die Vorgabe
        QJsonObject ten = alsJson(Instrument{});
        ten[QStringLiteral("version")] = 10;
        CHECK(fromJson(ten, back));
        CHECK(back.strings.strum == Strum{});
        QJsonObject tomorrow = json;
        tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool tooNew = false;
        CHECK_FALSE(fromJson(tomorrow, back, &tooNew));
        CHECK(tooNew);

        // --- ein Muster bekommt die Vorgaben seines Instruments: String choice und Strum
        guitar.strings.choice = StringChoice::Hand;
        Pattern m;
        m.art = PatternKind::Instrument;
        applyDefaults(m, guitar.strings);
        CHECK(m.stringChoice == StringChoice::Hand);
        CHECK(m.strum == guitar.strings.strum);
        applyDefaults(m, StringSet{});  // ein Instrument ohne Saiten: die Vorgaben des Programms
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
            CHECK(strokeAt(m, 0)->art == StrokeKind::Up);
            CHECK(strokeAt(m, 4) == nullptr);
            setStroke(m, Stroke{0, StrokeKind::Ab});  // ersetzt
            CHECK(m.strokes.size() == 2);
            CHECK(strokeAt(m, 0)->art == StrokeKind::Ab);
            setStroke(m, Stroke{0});  // weicht nicht ab: entfernt
            CHECK(stepsOf(m) == std::vector<int>{8});
            setStroke(m, Stroke{6, StrokeKind::Up});  // dort schlaegt nichts an
            CHECK(stepsOf(m) == std::vector<int>{8});
        }

        SUBCASE("copyNotes and insertNotes: the copy carries the deviation once per chord")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            const NoteCopy copy = copyNotes(m, placesAt(m, 8));
            REQUIRE(copy.strokes.size() == 1);
            CHECK(copy.strokes[0] == Stroke{0, StrokeKind::Together, 60.0});  // ab dem Anfang der Kopie
            // eingefuegt an Schritt 4: ersetzt dort die Vorgabe des Akkords
            (void)insertNotes(m, copy, 4, kSteps);
            CHECK(*strokeAt(m, 4) == Stroke{4, StrokeKind::Together, 60.0});
            // eine Kopie ohne Abweichung laesst die am Ziel stehen
            const NoteCopy without = copyNotes(m, placesAt(m, 12));
            CHECK(without.strokes.empty());
            (void)insertNotes(m, without, 0, kSteps);
            CHECK(strokeAt(m, 0)->art == StrokeKind::Up);
            // hinter dem Ende des Musters geht nichts an
            (void)insertNotes(m, copy, 20, kSteps);
            CHECK(stepsOf(m) == std::vector<int>{0, 4, 8});
        }

        SUBCASE("deleteNotes: a chord without notes has no deviation any more — one with remaining notes keeps it")
        {
            Loop loop = withDeviations();
            Pattern& m = riff(loop);
            CHECK(deleteNotes(m, {{8, 43}, {8, 47}}));
            CHECK(strokeAt(m, 8) != nullptr);  // die Note 55 schlaegt noch an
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
            CHECK(strokeAt(m, 2)->art == StrokeKind::Up);
            // zwei der drei Noten an 8 nach 10 (eine Tonhoehe hoeher): beide Schritte tragen sie
            std::vector<NotePlace> part{{8, 43}, {8, 47}};
            REQUIRE(shiftNotes(m, part, 2, 1, kSteps));
            CHECK(stepsOf(m) == std::vector<int>{2, 8, 10});
            CHECK(*strokeAt(m, 10) == Stroke{10, StrokeKind::Together, 60.0});
            // ein Akkord ohne Abweichung, der auf einen mit Abweichung trifft: diese bleibt
            std::vector<NotePlace> twelve = placesAt(m, 12);
            REQUIRE(shiftNotes(m, twelve, -2, 0, kSteps));
            CHECK(strokeAt(m, 10)->art == StrokeKind::Together);
            // ein Akkord mit Abweichung, der auf einen trifft: seine ersetzt die dort
            std::vector<NotePlace> two = placesAt(m, 2);
            REQUIRE(shiftNotes(m, two, 8, 0, kSteps));
            CHECK(strokeAt(m, 10)->art == StrokeKind::Up);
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
            CHECK(strokeAt(m, 6)->art == StrokeKind::Up);
            CHECK(strokeAt(m, 14)->art == StrokeKind::Together);
        }

        SUBCASE("setPatternBars with Repeat when lengthening: the deviations repeat")
        {
            Loop loop = withDeviations();
            REQUIRE(setPatternBars(loop, QStringLiteral("Strum"), 3, true));
            CHECK(stepsOf(riff(loop)) == std::vector<int>{0, 8, 16, 24, 32, 40});
            CHECK(strokeAt(riff(loop), 40)->art == StrokeKind::Together);
            // ohne Wiederholen: die neuen Takte sind leer, also auch ohne Abweichung
            Loop without = withDeviations();
            REQUIRE(setPatternBars(without, QStringLiteral("Strum"), 3, false));
            CHECK(stepsOf(riff(without)) == std::vector<int>{0, 8});
        }

        SUBCASE("setGrid: the deviation stays at its position in the bar — or goes with its note")
        {
            Loop loop = withDeviations();
            REQUIRE(setGrid(loop, 4, 2));  // Achtel: Schritt 8 (Schlag 3) wird 4
            CHECK(stepsOf(riff(loop)) == std::vector<int>{0, 4});
            Loop three = withDeviations();
            REQUIRE(setGrid(three, 2, 4));  // nur zwei Schlaege: Schlag 3 geht mit seinen Noten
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

            NoteGrid grid;  // nicht gezeigt: kein Fenster
            grid.resize(NoteGrid::kKeyboardWidth + 16 * NoteGrid::kStepWidth,
                          NoteGrid::kHeaderHeight + 30 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
            Pattern reported = riff(loop);
            grid.setPattern(reported, 4, 4);
            QObject::connect(&grid, &NoteGrid::changed, &grid, [&](const Pattern& fresh, const QString&) { reported = fresh; });
            grid.showPitch(60);
            const auto place = [&](int step, int height) {
                return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 5);
            };
            // die Note an 12 greifen, ueber den Akkord an 8 hinweg nach 2 ziehen
            mouse(grid, QEvent::MouseButtonPress, place(12, 60), Qt::LeftButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseMove, place(8, 60), Qt::NoButton, Qt::LeftButton);
            CHECK(strokeAt(grid.pattern(), 8)->art == StrokeKind::Up);  // unterwegs: sie bringt ihre mit
            mouse(grid, QEvent::MouseMove, place(2, 60), Qt::NoButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseButtonRelease, place(2, 60), Qt::LeftButton, Qt::NoButton);
            // der Akkord an 8 hat wieder seine eigene; die Note an 2 traegt ihre, an 12 steht keine mehr
            CHECK(stepsOf(reported) == std::vector<int>{2, 8});
            CHECK(strokeAt(reported, 2)->art == StrokeKind::Up);
            CHECK(strokeAt(reported, 8)->art == StrokeKind::Together);
        }
    }

    TEST_CASE("Loop articulation 24b: direction and offset per chord — from the hand; from the deviation")
    {
        // probe(): Akkorde an 0 (Saiten 0, 1, 2), 4 (1, 2), 8 (0, 1, 3), eine Note an 12 (5).
        // Spread 8 ms je Saite (S-W12 a).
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

        // --- die Vorgabe (S-W10 a): an — 0, 4, 8 sind Stellen der Hand nach unten (1/2 beat, gerade Stellen)
        std::vector<StrokePlan> plan = planStrokes(m, guitar(), grips, 4, 4);
        CHECK(offset(plan) == std::vector<double>{0, 8, 16, 0, 8, 0, 8, 24, 0});  // an 8 ueberspringt die Hand Saite 2
        for (const StrokePlan& a : plan) CHECK(a.direction == Direction::Ab);

        // --- die Abweichungen: Up an 4, Together an 8, an 0 die Hand mit eigenem Spread 50 ms
        setStroke(m, Stroke{4, StrokeKind::Up});
        setStroke(m, Stroke{8, StrokeKind::Together});
        setStroke(m, Stroke{0, StrokeKind::Hand, 50.0});
        plan = planStrokes(m, guitar(), grips, 4, 4);
        CHECK(offset(plan) == std::vector<double>{0, 50, 100, 8, 0, 0, 0, 0, 0});
        CHECK(plan[3].direction == Direction::Up);  // Up: die hohe Saite zuerst
        CHECK(plan[4].direction == Direction::Up);
        CHECK(plan[5].direction == Direction::Ab);   // Together klingt wie Down
        CHECK(plan[0].direction == Direction::Ab);

        // --- das Muster der Hand: Stelle 6 (Schritt 12) nach oben; Spread 0 = zugleich
        Loop two = probe();
        Pattern& n = riff(two);
        n.strum.hand = handFromText(QStringLiteral("DDDDDDUD"));
        plan = planStrokes(n, guitar(), grips, 4, 4);
        CHECK(plan[8].direction == Direction::Up);
        CHECK(plan[0].direction == Direction::Ab);
        n.strum.spreadMs = 0.0;
        plan = planStrokes(n, guitar(), grips, 4, 4);
        for (const StrokePlan& a : plan) CHECK(a.offsetMs == doctest::Approx(0.0));
        // im Raster Beat ist Schritt 12 Stelle 3 — abwechselnd Up
        n.strum = Strum{};
        n.strum.grid = HandGrid::Strike;
        plan = planStrokes(n, guitar(), grips, 4, 4);
        CHECK(plan[3].direction == Direction::Up);  // Schritt 4 = Schlag 2
        CHECK(plan[8].direction == Direction::Up);

        // --- ohne Saiten: nichts
        plan = planStrokes(m, StringSet{}, std::vector<Handle>(m.notes.size()), 4, 4);
        for (const StrokePlan& a : plan) CHECK(a == StrokePlan{});
    }

    TEST_CASE("Loop articulation 24b: Harmonic — natural flageolets before artificial ones (S-W7 a)")
    {
        // --- die Teiltoene ueber dem Grundton
        CHECK(partialSemitones(1) == 0);
        CHECK(partialSemitones(2) == 12);
        CHECK(partialSemitones(3) == 19);
        CHECK(partialSemitones(4) == 24);
        CHECK(partialSemitones(5) == 28);
        CHECK(partialSemitones(6) == 31);
        CHECK(flageoletOn(guitar(), 0, 68) == Flageolet{5, 0, false});  // G#4 auf der tiefen E-Saite
        CHECK(flageoletOn(guitar(), 1, 61) == Flageolet{2, 4, true});   // C#4: gegriffen im 4. Bund der A-Saite
        CHECK(flageoletOn(guitar(), 4, 59) == Flageolet{});              // die leere Saite selbst ist kein Flageolett
        CHECK(flageoletOn(guitar(), 5, 100) == Flageolet{});             // der Knoten laege ueber dem 24. Bund

        // --- die Wahl der Saite: je Note fuer sich (verschiedene Schritte)
        Pattern m;
        m.art = PatternKind::Instrument;
        m.instrument = QStringLiteral("guitar");
        m.notes = {Note{0, 1, 52, 1.0, -1, kHarmonic},   // E3: n = 2 auf der tiefen E-Saite
                   Note{2, 1, 59, 1.0, -1, kHarmonic},   // B3: n = 3 auf E — vor dem kuenstlichen auf A
                   Note{4, 1, 68, 1.0, -1, kHarmonic},   // G#4: n = 5 auf E
                   Note{6, 1, 62, 1.0, -1, kHarmonic},   // D4: n = 2 auf der D-Saite
                   Note{8, 1, 61, 1.0, -1, kHarmonic},   // C#4: kein natuerliches — kuenstlich, die tiefste Lage
                   Note{10, 1, 100, 1.0, -1, kHarmonic},  // E7: nirgends
                   Note{12, 1, 52},                        // E3 ohne Harmonic: gegriffen wie bisher
                   Note{14, 1, 52, 1.0, 1, kHarmonic}};    // gesetzt auf A, dort kein Flageolett: es gilt die Wahl
        const std::vector<Handle> grips = gripNotes(m, guitar());
        REQUIRE(grips.size() == 8);
        CHECK(grips[0] == Handle{0, 0, true, 2});
        CHECK(grips[1] == Handle{0, 0, true, 3});
        CHECK(grips[2] == Handle{0, 0, true, 5});
        CHECK(grips[3] == Handle{2, 0, true, 2});
        CHECK(grips[4] == Handle{1, 4, true, 2});
        CHECK(grips[5] == Handle{5, 36, false, 1});  // nicht greifbar: als gewoehnlicher Ton auf der naechstbesten Saite
        CHECK(grips[6] == Handle{2, 2, true, 1});
        CHECK(grips[7] == Handle{0, 0, true, 2});
        // gesetzt, wo es eines gibt: es gilt
        m.notes[7].stringIndex = 0;
        CHECK(gripNotes(m, guitar())[7] == Handle{0, 0, true, 2});
    }

    TEST_CASE("Loop articulation 24b: the tones per occurrence — offset; direction; articulations; Let ring; plane sets the offset")
    {
        Loop loop = probe();
        Pattern& m = riff(loop);
        m.notes.push_back(Note{14, 2, 52, 1.0, -1, kHarmonic});  // Schritt 14: Stelle 7, Up
        m.notes[2].articulations = kLetRing;                     // E3 im ersten Akkord, Saite 2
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
        // Let ring: gehalten, bis die E3 des Akkords an 4 dieselbe Saite anschlaegt (508 ms) — 492 ms nach ihrem Anschlag
        CHECK(t[2].endMs == 492);
        CHECK(t[2].durationMs == 492);
        CHECK(t[1].durationMs == 250);  // ohne Let ring: ihre Laenge
        // Palm mute und Tapping im Namen; Let ring nicht (es steckt in der Dauer)
        CHECK(t[8].articulations == (kPalmMute | kTapping));
        CHECK(t[2].articulations == 0);
        CHECK(toneSound(t[8]).contains(QStringLiteral(":m:t")));
        // das Flageolett an 14: E3 als Teilton 2 der tiefen E-Saite, nach oben angeschlagen
        CHECK(t[9].partial == 2);
        CHECK(t[9].stringIndex == 0);
        CHECK(t[9].direction == Direction::Up);
        CHECK(toneSound(t[9]) == QStringLiteral("inst:guitar:52:250:s0:h2:u:e250"));

        // --- der Name zerlegt sich wieder in dieselbe Angabe
        ToneSpec back;
        REQUIRE(parseTone(toneSound(t[9]), back));
        CHECK(back == static_cast<const ToneSpec&>(t[9]));
        REQUIRE(parseTone(toneSound(t[8]), back));
        CHECK(back == static_cast<const ToneSpec&>(t[8]));
        REQUIRE(parseTone(QStringLiteral("inst:C:/ich/eigen.lvinst:52:250:s0:h3:u:m:t:e40"), back));
        CHECK(back == ToneSpec{QStringLiteral("C:/ich/eigen.lvinst"), 52, 250, 0, 40, Direction::Up, kPalmMute | kTapping, 3});

        // --- plane: jeder Schlag dort, wo sein Schritt ist, und um seinen Versatz spaeter (8000 Hz: 8 Abtastwerte je ms)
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
        // aus der Datei, mit den Saiten der mitgelieferten Instrumente — wie das Programm sie plant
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

        // --- strum_demo: Spread der Guitar, Together auf der Eins des vierten Takts, Schluss mit 40 ms
        {
            const Loop loop = load("strum_demo.lvloop");
            const Pattern& guitar = pattern(loop, "Guitar");
            CHECK(guitar.strum.spreadMs == doctest::Approx(7.5));
            CHECK(guitar.strum.hand.empty());  // D D U U D U ist die abwechselnde Hand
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
            CHECK(upCount > 0);  // die Ups der Hand kommen an
        }
        // --- palm_mute_demo: gedaempfte Achtel, nur Downstrokes, der Schluss klingt aus
        {
            const Loop loop = load("palm_mute_demo.lvloop");
            const Pattern& riff = pattern(loop, "Riff");
            CHECK(count(riff, kPalmMute) == 3 * 7 * 2);
            CHECK(count(riff, kLetRing) == 3);
            CHECK(handAlsText(riff.strum.hand) == QStringLiteral("DDDDDDDD"));
            CHECK(count(pattern(loop, "Bass"), kPalmMute) == 3 * 7);
            const auto plan = planStrokes(riff, stringsOf(riff.instrument), gripNotes(riff, stringsOf(riff.instrument)),
                                        loop.beatsPerBar, loop.stepsPerBeat);
            CHECK(std::all_of(plan.begin(), plan.end(), [](const StrokePlan& a) { return a.direction == Direction::Ab; }));
        }
        // --- harmonics_demo: jedes Flageolett ist ein natuerliches auf einer leeren Saite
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
        // --- tapping_demo: der Lauf auf der hohen E-Saite, zwei Takte getippt, zwei gezupft
        {
            const Loop loop = load("tapping_demo.lvloop");
            const Pattern& run = pattern(loop, "Tapping");
            CHECK(count(run, kTapping) == 32);
            CHECK(run.notes.size() == 64);
            const auto grips = gripNotes(run, stringsOf(run.instrument));
            CHECK(std::all_of(grips.begin(), grips.end(), [](const Handle& g) { return g.playable && g.stringIndex == 5; }));
        }
        // --- tabs_demo (26h): die Begleitung sind Griffbilder der Vorlagen, die Lead-Linie verbindet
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
            CHECK(actual == target);  // wie das Fenster Chords sie setzt
            const Pattern& lead = pattern(loop, "Lead");
            CHECK(count(lead, kLegato) == 2);  // ein Hammer-on, ein Pull-off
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
                    CHECK(grips[i].previous >= 0);  // die vorige Note liegt auf derselben Saite
                    CHECK_FALSE(grips[i].connectionMissing);
                }
            }
        }
        // --- voicings_demo (26h): ii-V-I-vi aus Voicings der Vorlagen, der tiefste Ton nah am vorigen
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
        // --- die Bits: zwei neue, ein unbekanntes faellt beim Richten weg
        CHECK(kAllArticulations == 2047);  // seit 34m-8 dazu Fall, Doit, Growl (64, 128, 256), seit 34m-10h-3 Soft tongue (512), seit S304 das obere Manual (1024)
        CHECK(kConnected == (kLegato | kSlide));

        // --- die Kurve: Grenzen, Raster in Vierteln, sortiert, dieselbe Zeit — der spaetere gilt
        std::vector<BendPoint> bend{{0.5, 2.1}, {-0.2, 0.0}, {0.5, 1.9}, {2.0, 9.0}};
        sanitizeBend(bend);
        REQUIRE(bend.size() == 3);
        CHECK(bend[0] == BendPoint{0.0, 0.0});
        CHECK(bend[1] == BendPoint{0.5, 2.0});  // 1,9 im Raster
        CHECK(bend[2] == BendPoint{1.0, kBendSemitonesMax});
        // ohne Biegung: kein Bend
        std::vector<BendPoint> flat{{0.0, 0.0}, {1.0, 0.1}};
        sanitizeBend(flat);
        CHECK(flat.empty());
        // hoechstens kBendPunkteMax
        std::vector<BendPoint> many;
        for (int i = 0; i < 40; ++i) many.push_back({i / 40.0, 1.0});
        sanitizeBend(many);
        CHECK(many.size() == static_cast<std::size_t>(kBendPointsMax));

        // --- die Biegung ueber die Zeit: linear zwischen den Punkten, davor und danach gehalten
        const std::vector<BendPoint> high{{0.25, 0.0}, {0.5, 2.0}, {1.0, 2.0}};
        CHECK(bendAt(high, 0.0) == 0.0);
        CHECK(bendAt(high, 0.375) == doctest::Approx(1.0));
        CHECK(bendAt(high, 0.75) == doctest::Approx(2.0));
        CHECK(bendAt({}, 0.5) == 0.0);
        // ein Pre-bend: am Anfang schon gebogen, ein Sprung an derselben Zeit
        const std::vector<BendPoint> before{{0.0, 2.0}, {0.5, 2.0}, {1.0, 0.0}};
        CHECK(bendAt(before, 0.0) == 2.0);
        CHECK(bendAt(before, 0.75) == doctest::Approx(1.0));

        // --- die Datei: Legato und Slide als Bits, der Bend als siebter Wert, hin und zurueck
        Loop loop = probe();
        Pattern& m = loop.pattern[0];
        m.notes.push_back(Note{14, 2, 66, 0.8, -1, kLegato});
        Note bent{13, 3, 57, 0.9, 2, kSlide};
        bent.bend = {{0.0, 0.0}, {0.3, 2.0}, {1.0, 2.0}};
        m.notes.push_back(bent);
        loop.sanitize();
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray notes = json.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool legatoSeen = false, bendSeen = false;
        for (const QJsonValue& v : notes)
        {
            const QJsonArray row = v.toArray();
            if (row[2].toInt() == 66)
            {
                legatoSeen = true;
                CHECK(row.size() == 6);  // ohne Bend: Saite −1 und die Bits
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

        // --- eine Note nur mit Bend: Saite und Bits stehen trotzdem davor
        Loop bendOnly = probe();
        bendOnly.pattern[0].notes[8].bend = {{0.0, 0.0}, {1.0, 1.0}};
        const QJsonArray rows =
            alsJson(bendOnly).value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool seen = false;
        for (const QJsonValue& v : rows)
            if (v.toArray().size() == 7)
            {
                seen = true;
                CHECK(v.toArray()[4].toInt() == -1);
                CHECK(v.toArray()[5].toInt() == 0);
            }
        CHECK(seen);

        // --- ein unbekanntes Bit (2048; seit S304 ist 1024 bekannt) faellt weg, ein Bend ohne Biegung auch
        QJsonObject foreign = alsJson(probe());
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

        // --- der Bend wandert mit seiner Note: verschieben, kopieren und einfuegen, drehen
        Pattern w = probe().pattern[0];
        constexpr int kSteps = 16;
        w.notes[8].bend = {{0.0, 0.0}, {0.5, 1.0}, {1.0, 1.0}};  // die Note an 12 (E4)
        w.notes[8].articulations = kLegato;
        std::vector<NotePlace> places{{12, 64}};
        REQUIRE(shiftNotes(w, places, 1, 2, kSteps));
        const auto da = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 13; });
        REQUIRE(da != w.notes.end());
        CHECK(da->height == 66);
        CHECK(da->bend.size() == 3);
        CHECK(da->articulations == kLegato);
        const std::vector<BendPoint> expected = da->bend;  // `da` gilt nach dem Einfuegen nicht mehr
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
            Loop loop;  // 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms
            Pattern m;
            m.name = QStringLiteral("Lauf");
            m.art = PatternKind::Instrument;
            m.instrument = QStringLiteral("guitar");
            m.bars = 1;
            m.notes = std::move(notes);
            loop.pattern.push_back(m);
            loop.channels = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
            loop.sanitize();
            return loop;
        };

        // --- 5h7p5 auf der G-Saite: A3 allein laege dort (2. Bund), B3 allein auf der leeren H-Saite —
        // mit Legato bleibt der Lauf auf der G-Saite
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
            // ohne Legato: die leere H-Saite
            const Loop without = pattern({Note{0, 2, 57}, Note{2, 2, 59}});
            CHECK(gripNotes(without.pattern[0], guitar)[1].stringIndex == 4);

            const auto chains = chainsInPattern(m, grips);
            REQUIRE(chains.size() == 1);
            CHECK(chains[0] == Chain{0, {1, 2}});
            ToneSpec tone;
            tone.durationMs = loop.noteMs(m.notes[0]);
            setChain(tone, loop, m, chains[0]);
            CHECK(tone.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
            CHECK(tone.durationMs == 750);  // bis zum Ende der letzten Note
            CHECK(tone.bend.empty());
        }

        // --- ohne vorige Note: die Verbindung fehlt, die Note schlaegt normal an
        {
            Note slide{8, 2, 40};
            slide.articulations = kSlide;  // E2 geht nur auf der E-Saite, dort klang noch nichts
            const Loop loop = pattern({Note{0, 2, 64}, slide});
            const auto grips = gripNotes(loop.pattern[0], guitar);
            CHECK(grips[1].connectionMissing);
            CHECK(grips[1].previous == -1);
            CHECK(grips[1].playable);
            CHECK(chainsInPattern(loop.pattern[0], grips).size() == 2);
            // eine gesetzte Saite, auf der vorher nichts klang
            Note isSet{4, 2, 64};
            isSet.stringIndex = 4;
            isSet.articulations = kLegato;
            const Loop two = pattern({Note{0, 2, 64}, isSet});
            CHECK(gripNotes(two.pattern[0], guitar)[1].connectionMissing);
        }

        // --- nach einem Akkord: von der naechsten Tonhoehe — E2 A2 E3, dann ein Hammer-on F#3 auf der D-Saite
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

        // --- der Bend in ms: auf der Zeit seiner Note; die naechste Note ohne Bend loest ihn springend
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
            // eine Note allein: nur ihr Bend, ab 0
            const Loop alone = pattern({bent});
            ToneSpec single;
            single.durationMs = alone.noteMs(alone.pattern[0].notes[0]);
            setChain(single, alone, alone.pattern[0], Chain{0, {}});
            CHECK(single.bend == std::vector<ToneBend>{{0, 0}, {125, 8}, {250, 8}});
            CHECK(single.contour.empty());
            // ein Bend erst an der zweiten Note: davor ungebogen
            Note first{0, 2, 57};
            Note then{2, 2, 59};
            then.articulations = kSlide;
            then.bend = {{0.0, 2.0}, {1.0, 0.0}};  // ein Pre-bend, geloest
            const Loop late = pattern({first, then});
            ToneSpec two;
            setChain(two, late, late.pattern[0], chainsInPattern(late.pattern[0], gripNotes(late.pattern[0], guitar))[0]);
            CHECK(two.bend == std::vector<ToneBend>{{0, 0}, {250, 0}, {250, 8}, {500, 0}});
            CHECK(two.contour == std::vector<ToneChange>{{250, 59, true}});
        }

        // --- der Name traegt Verlauf und Bend lesbar und liest sich zurueck (S-L6 a)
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
            // ohne Verlauf und Bend: derselbe Name wie bisher
            tone.contour.clear();
            tone.bend.clear();
            CHECK(toneSound(tone) == QStringLiteral("inst:guitar:57:750:s3:e900"));
            // kaputt: wird nicht gelesen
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
        Loop loop;  // 120 BPM: ein Schritt 125 ms, ein Takt 2 s
        Pattern m;
        m.name = QStringLiteral("Lauf");
        m.art = PatternKind::Instrument;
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
        // der Kopf: die uebrigen Schichten als eigener Ton, dazu die Saite ueber die Kette
        CHECK(round[0].part == TonePart::Own);
        REQUIRE(round[0].extra.size() == 1);
        const ToneSpec& stringIndex = round[0].extra.front();
        CHECK(stringIndex.part == TonePart::Following);
        CHECK(stringIndex.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
        CHECK(stringIndex.stringIndex == 3);
        // das Ende: die naechste Note auf der G-Saite schlaegt erst im naechsten Durchlauf an; die
        // letzte Note traegt Let ring — die Saite klingt bis dorthin
        CHECK(stringIndex.endMs == 2000);
        CHECK(stringIndex.durationMs == 2000);
        // die Glieder: nur ihre uebrigen Schichten, ohne Ende und ohne Strum
        for (const std::size_t i : {std::size_t{1}, std::size_t{2}})
        {
            CHECK(round[i].part == TonePart::Own);
            CHECK(round[i].endMs == 0);
            CHECK(round[i].offsetMs == 0.0);
            CHECK(round[i].extra.empty());
        }
        // eine Note mit Bend allein: der Bend im Ton selbst, alle Schichten
        CHECK(round[3].part == TonePart::All);
        CHECK(round[3].bend == std::vector<ToneBend>{{0, 0}, {250, 8}});
        CHECK(round[3].extra.empty());

        // die Namen: der Ton der Saite steht unter den Klaengen, mit :p1; die Toene der Noten mit :p2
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
        classic.oscillation = Oscillation::String;  // Classic: eine uebrige Schicht wie jede andere
        instrument.layers = {stringIndex, area, classic};

        // --- wer folgt: die Saite immer, jede andere nach dem Schalter; Vorgabe Own note
        CHECK(isStringLayer(stringIndex));
        CHECK_FALSE(isStringLayer(classic));
        CHECK(layerFollowsString(stringIndex));
        CHECK_FALSE(layerFollowsString(area));
        CHECK_FALSE(layerFollowsString(classic));
        area.followsString = true;
        CHECK(layerFollowsString(area));

        // --- die Datei: `inALegato` an jeder Schicht ausser der Saite, auch bei der Vorgabe (S-W11 a)
        instrument.layers[1].followsString = true;
        const QJsonObject json = alsJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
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

        // --- fehlt das Feld oder ist es unbekannt: Own note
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

        // --- die mitgelieferten Saiteninstrumente: jede Schicht ausser der Saite traegt das Feld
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
                // die gegriffene Saite (Extended KS, Waveguide) — nicht die Hammer-Saite (`modal`, S157: grand_piano),
                // die wie jede andere Schicht `inALegato` traegt (`istSaitenSchicht`)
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
