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

QJsonObject musterJson(const QJsonObject& wurzel)
{
    return wurzel.value(QStringLiteral("patterns")).toArray().at(0).toObject();
}

/// Die Schritte der Eintraege, in ihrer Reihenfolge.
std::vector<int> schritteVon(const Pattern& m)
{
    std::vector<int> schritte;
    for (const Stroke& a : m.strokes) schritte.push_back(a.step);
    return schritte;
}

/// Eine Gitarre in Standardstimmung, wie die Planung sie vom Instrument erfaehrt.
StringSet gitarre()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

InstrumentLookup nurGitarre()
{
    return [](const QString& instrument) { return instrument == QLatin1String("guitar") ? gitarre() : StringSet{}; };
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

}  // namespace

TEST_SUITE("LoopSpielweise")
{
    TEST_CASE("Loop Spielweise: die Hand — Stellen, Richtung, Grenzen, Namen")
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
        Strum lang;
        lang.hand = handFromText(QStringLiteral("DDDUDUDU"));
        sanitizeStrum(lang);
        CHECK(handAlsText(lang.hand) == QStringLiteral("DD"));  // ab der dritten Stelle wechselt es ohnehin ab
        Strum abwechselnd;
        abwechselnd.hand = handFromText(QStringLiteral("DUDUDU"));
        sanitizeStrum(abwechselnd);
        CHECK(abwechselnd.hand.empty());
        CHECK(abwechselnd == Strum{});
        Strum zuViel;
        zuViel.hand = handFromText(QStringLiteral("UUUUUUUUUU"));
        sanitizeStrum(zuViel, 4);  // ein Takt hat nur vier Stellen
        CHECK(handAlsText(zuViel.hand) == QStringLiteral("UUU"));  // U U U U — die vierte waere ohnehin Up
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
        for (const HandGrid raster : {HandGrid::Strike, HandGrid::HalfBeat, HandGrid::Step})
            CHECK(handGridFromName(handGridName(raster)) == raster);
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

    TEST_CASE("Loop Spielweise: .lvloop Fassung 9 — Strum, Anschlaege, Artikulationen")
    {
        // --- ohne Spielweisen: Strum steht trotzdem da (S-W11 a), Abweichungen und sechste Werte nicht
        Loop schlicht = probe();
        const QJsonObject ohne = musterJson(alsJson(schlicht));
        CHECK(alsJson(schlicht).value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        CHECK(ohne.value(QStringLiteral("strum")).toObject() ==
              QJsonObject{{QStringLiteral("spread"), kDefaultSpreadMs}, {QStringLiteral("hand"), QStringLiteral("halfBeat")}});
        CHECK_FALSE(ohne.contains(QStringLiteral("strokes")));
        for (const QJsonValue& zeile : ohne.value(QStringLiteral("notes")).toArray()) CHECK(zeile.toArray().size() == 4);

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
        const QJsonObject o = musterJson(json);
        const QJsonObject strum = o.value(QStringLiteral("strum")).toObject();
        CHECK(strum.value(QStringLiteral("spread")).toDouble() == doctest::Approx(35.0));
        CHECK(strum.value(QStringLiteral("hand")).toString() == QStringLiteral("step"));
        CHECK(strum.value(QStringLiteral("pattern")).toString() == QStringLiteral("DDU"));
        const QJsonArray anschlaege = o.value(QStringLiteral("strokes")).toArray();
        REQUIRE(anschlaege.size() == 2);
        CHECK(anschlaege[0].toObject() == QJsonObject{{QStringLiteral("step"), 4}, {QStringLiteral("stroke"), QStringLiteral("up")}});
        CHECK(anschlaege[1].toObject() == QJsonObject{{QStringLiteral("step"), 8},
                                                      {QStringLiteral("stroke"), QStringLiteral("hand")},
                                                      {QStringLiteral("spread"), 80.0}});
        const QJsonArray noten = o.value(QStringLiteral("notes")).toArray();
        CHECK(noten[0].toArray() == QJsonArray{0, 2, 40, 1.0, -1, kPalmMute});  // ohne Saite: −1 als Platzhalter
        CHECK(noten[1].toArray().size() == 4);
        CHECK(noten[8].toArray() == QJsonArray{12, 2, 64, 1.0, 5, kHarmonic | kLetRing});

        // --- und zurueck: dasselbe Modell
        Loop zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck == loop);

        // --- eine Datei der Fassung 8: kein Strum, keine Abweichungen, keine Artikulationen
        QJsonObject alt = json;
        alt[QStringLiteral("version")] = 8;
        QJsonObject altMuster = musterJson(alt);
        altMuster.remove(QStringLiteral("strum"));
        altMuster.remove(QStringLiteral("strokes"));
        QJsonArray altNoten;
        for (const QJsonValue& zeile : altMuster.value(QStringLiteral("notes")).toArray())
        {
            QJsonArray werte = zeile.toArray();
            while (werte.size() > 5) werte.removeLast();
            altNoten.append(werte);
        }
        altMuster[QStringLiteral("notes")] = altNoten;
        alt[QStringLiteral("patterns")] = QJsonArray{altMuster};
        Loop gelesen;
        REQUIRE(fromJson(alt, gelesen));
        CHECK(riff(gelesen).strum == Strum{});
        CHECK(riff(gelesen).strokes.empty());
        for (const Note& note : riff(gelesen).notes) CHECK(note.articulations == 0);

        // --- was dieses Programm nicht kennt oder was nicht passt, richtet `richte`
        QJsonObject wild = json;
        QJsonObject wildMuster = musterJson(wild);
        QJsonArray wildNoten = wildMuster.value(QStringLiteral("notes")).toArray();
        wildNoten[1] = QJsonArray{0, 2, 47, 1.0, -1, 0x1800 | kTapping};  // Bits von morgen (seit S136 sind 16 und 32, seit 34m-8 64, 128, 256, seit 34m-10h-3 512, seit S304 1024 bekannt)
        wildMuster[QStringLiteral("notes")] = wildNoten;
        wildMuster[QStringLiteral("strokes")] = QJsonArray{
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("down")}},
            QJsonObject{{QStringLiteral("step"), 4}, {QStringLiteral("stroke"), QStringLiteral("together")}},
            QJsonObject{{QStringLiteral("step"), 8}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // zweimal: der erste bleibt
            QJsonObject{{QStringLiteral("step"), 6}, {QStringLiteral("stroke"), QStringLiteral("up")}},       // dort schlaegt nichts an
            QJsonObject{{QStringLiteral("step"), 0}, {QStringLiteral("stroke"), QStringLiteral("hand")}},     // weicht nicht ab
            QJsonObject{{QStringLiteral("step"), 12}, {QStringLiteral("stroke"), QStringLiteral("sideways")}, {QStringLiteral("spread"), 9999}}};
        wildMuster[QStringLiteral("strum")] = QJsonObject{{QStringLiteral("spread"), -5},
                                                          {QStringLiteral("hand"), QStringLiteral("halfBeat")},
                                                          {QStringLiteral("pattern"), QStringLiteral("UUUUUUUUUUUU")}};
        wild[QStringLiteral("patterns")] = QJsonArray{wildMuster};
        Loop gerichtet;
        REQUIRE(fromJson(wild, gerichtet));
        const Pattern& g = riff(gerichtet);
        CHECK(g.notes[1].articulations == kTapping);
        CHECK(schritteVon(g) == std::vector<int>{4, 8, 12});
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

    TEST_CASE("Loop Spielweise: .lvinst Fassung 11 — Strum am Instrument, Playing an der Saite, Vorgaben fuer ein Muster")
    {
        Instrument gitarre;
        gitarre.title = QStringLiteral("Strummer");
        gitarre.layers[0].oscillation = Oscillation::String;
        gitarre.layers[0].stringModel = StringModel::Waveguide;
        gitarre.strings.openNote = {40, 45, 50, 55, 59, 64};

        // --- Strum steht auch mit der Vorgabe da (S-W11 a); Playing an jeder Saite Extended KS / Waveguide
        QJsonObject json = alsJson(gitarre);
        CHECK(kInstrumentFormatVersion >= 12);  // die Felder gibt es seit Fassung 12 (S136, Stufe 25c)
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject() == strumAlsJson(Strum{}));
        CHECK_FALSE(alsJson(Instrument{}).contains(QStringLiteral("strings")));  // ohne Saiten kein Block
        const QJsonObject spiel = json.value(QStringLiteral("layers")).toArray().at(0).toObject().value(QStringLiteral("playing")).toObject();
        CHECK(spiel.value(QStringLiteral("upLevel")).toDouble() == doctest::Approx(gitarre.layers[0].upstrokeLevel));
        CHECK(spiel.value(QStringLiteral("mute")).toDouble() == doctest::Approx(gitarre.layers[0].handDamping));
        CHECK(spiel.value(QStringLiteral("tapLevel")).toDouble() == doctest::Approx(gitarre.layers[0].tappingLevel));
        CHECK(spiel.value(QStringLiteral("touch")).toDouble() == doctest::Approx(gitarre.layers[0].nodePressure));

        // --- eine Saite Classic traegt Playing nicht (S-W6 a: dort keine Gruppe)
        Instrument klassisch = gitarre;
        klassisch.layers[0].stringModel = StringModel::Classic;
        CHECK_FALSE(alsJson(klassisch).value(QStringLiteral("layers")).toArray().at(0).toObject().contains(QStringLiteral("playing")));

        // --- gesetzt: hin und zurueck
        gitarre.strings.strum.spreadMs = 12.0;
        gitarre.strings.strum.hand = handFromText(QStringLiteral("DDUUDU"));
        gitarre.layers[0].upstrokeLevel = 0.5;
        gitarre.layers[0].handDamping = 0.9;
        gitarre.layers[0].tappingLevel = 0.4;
        gitarre.layers[0].nodePressure = 0.7;
        // Fassung 12 (Stufe 25c): Fretless immer, Slide time und Legato level in Playing
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("fretless")) == QJsonValue(false));
        CHECK(spiel.value(QStringLiteral("slideTime")).toDouble() == doctest::Approx(kGlideMsDefault));
        CHECK(spiel.value(QStringLiteral("legatoLevel")).toDouble() == doctest::Approx(kLegatoLevelDefault));
        gitarre.strings.fretless = true;
        gitarre.layers[0].glideMsPerSemitone = 35.0;
        gitarre.layers[0].legatoLevel = 0.25;
        sanitizeStrings(gitarre.strings);
        json = alsJson(gitarre);
        CHECK(json.value(QStringLiteral("strings")).toObject().value(QStringLiteral("strum")).toObject().value(QStringLiteral("pattern")).toString() ==
              QStringLiteral("DDU"));  // gerichtet: U D U am Ende wechseln ohnehin ab
        Instrument zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck.strings == gitarre.strings);
        CHECK(zurueck.layers[0] == gitarre.layers[0]);

        // --- Werte ausserhalb der Grenzen; eine Datei der Fassung 10 kennt Playing nicht
        QJsonObject wild = json;
        QJsonArray schichten = wild.value(QStringLiteral("layers")).toArray();
        QJsonObject s = schichten[0].toObject();
        s[QStringLiteral("playing")] = QJsonObject{{QStringLiteral("upLevel"), 7.0},
                                                   {QStringLiteral("mute"), -1.0},
                                                   {QStringLiteral("slideTime"), 500.0},
                                                   {QStringLiteral("legatoLevel"), 3.0}};
        schichten[0] = s;
        wild[QStringLiteral("layers")] = schichten;
        REQUIRE(fromJson(wild, zurueck));
        CHECK(zurueck.layers[0].upstrokeLevel == doctest::Approx(1.0));
        CHECK(zurueck.layers[0].handDamping == doctest::Approx(0.0));
        CHECK(zurueck.layers[0].glideMsPerSemitone == doctest::Approx(kGlideMsMax));
        CHECK(zurueck.layers[0].legatoLevel == doctest::Approx(1.0));
        CHECK(zurueck.strings.fretless);  // aus dem gesetzten Stand
        CHECK(zurueck.layers[0].nodePressure == doctest::Approx(Layer{}.nodePressure));  // fehlt: die Vorgabe
        QJsonObject zehn = alsJson(Instrument{});
        zehn[QStringLiteral("version")] = 10;
        CHECK(fromJson(zehn, zurueck));
        CHECK(zurueck.strings.strum == Strum{});
        QJsonObject morgen = json;
        morgen[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool zuNeu = false;
        CHECK_FALSE(fromJson(morgen, zurueck, &zuNeu));
        CHECK(zuNeu);

        // --- ein Muster bekommt die Vorgaben seines Instruments: String choice und Strum
        gitarre.strings.choice = StringChoice::Hand;
        Pattern m;
        m.art = PatternKind::Instrument;
        applyDefaults(m, gitarre.strings);
        CHECK(m.stringChoice == StringChoice::Hand);
        CHECK(m.strum == gitarre.strings.strum);
        applyDefaults(m, StringSet{});  // ein Instrument ohne Saiten: die Vorgaben des Programms
        CHECK(m.stringChoice == StringChoice::PerSound);
        CHECK(m.strum == Strum{});
    }

    TEST_CASE("Loop Spielweise: die Abweichung eines Akkords wandert mit seinen Noten")
    {
        const auto mitAbweichungen = [] {
            Loop loop = probe();
            setStroke(riff(loop), Stroke{0, StrokeKind::Up});
            setStroke(riff(loop), Stroke{8, StrokeKind::Together, 60.0});
            return loop;
        };
        const auto orteAn = [](const Pattern& m, int schritt) {
            std::vector<NotePlace> orte;
            for (const Note& note : m.notes)
                if (note.step == schritt) orte.push_back({note.step, note.height});
            return orte;
        };
        constexpr int kSchritte = 16;

        SUBCASE("setzen, ersetzen, entfernen")
        {
            Loop loop = mitAbweichungen();
            Pattern& m = riff(loop);
            CHECK(schritteVon(m) == std::vector<int>{0, 8});
            CHECK(strokeAt(m, 0)->art == StrokeKind::Up);
            CHECK(strokeAt(m, 4) == nullptr);
            setStroke(m, Stroke{0, StrokeKind::Ab});  // ersetzt
            CHECK(m.strokes.size() == 2);
            CHECK(strokeAt(m, 0)->art == StrokeKind::Ab);
            setStroke(m, Stroke{0});  // weicht nicht ab: entfernt
            CHECK(schritteVon(m) == std::vector<int>{8});
            setStroke(m, Stroke{6, StrokeKind::Up});  // dort schlaegt nichts an
            CHECK(schritteVon(m) == std::vector<int>{8});
        }

        SUBCASE("kopiereNoten und fuegeNotenEin: die Kopie traegt die Abweichung, einmal je Akkord")
        {
            Loop loop = mitAbweichungen();
            Pattern& m = riff(loop);
            const NoteCopy kopie = copyNotes(m, orteAn(m, 8));
            REQUIRE(kopie.strokes.size() == 1);
            CHECK(kopie.strokes[0] == Stroke{0, StrokeKind::Together, 60.0});  // ab dem Anfang der Kopie
            // eingefuegt an Schritt 4: ersetzt dort die Vorgabe des Akkords
            (void)insertNotes(m, kopie, 4, kSchritte);
            CHECK(*strokeAt(m, 4) == Stroke{4, StrokeKind::Together, 60.0});
            // eine Kopie ohne Abweichung laesst die am Ziel stehen
            const NoteCopy ohne = copyNotes(m, orteAn(m, 12));
            CHECK(ohne.strokes.empty());
            (void)insertNotes(m, ohne, 0, kSchritte);
            CHECK(strokeAt(m, 0)->art == StrokeKind::Up);
            // hinter dem Ende des Musters geht nichts an
            (void)insertNotes(m, kopie, 20, kSchritte);
            CHECK(schritteVon(m) == std::vector<int>{0, 4, 8});
        }

        SUBCASE("loescheNoten: ein Akkord ohne Noten hat keine Abweichung mehr — einer mit Resten behaelt sie")
        {
            Loop loop = mitAbweichungen();
            Pattern& m = riff(loop);
            CHECK(deleteNotes(m, {{8, 43}, {8, 47}}));
            CHECK(strokeAt(m, 8) != nullptr);  // die Note 55 schlaegt noch an
            CHECK(deleteNotes(m, orteAn(m, 8)));
            CHECK(schritteVon(m) == std::vector<int>{0});
        }

        SUBCASE("versetzeNoten: der ganze Akkord nimmt sie mit, ein Teil nimmt sie mit und laesst sie stehen")
        {
            Loop loop = mitAbweichungen();
            Pattern& m = riff(loop);
            std::vector<NotePlace> orte = orteAn(m, 0);
            REQUIRE(shiftNotes(m, orte, 2, 0, kSchritte));
            CHECK(schritteVon(m) == std::vector<int>{2, 8});
            CHECK(strokeAt(m, 2)->art == StrokeKind::Up);
            // zwei der drei Noten an 8 nach 10 (eine Tonhoehe hoeher): beide Schritte tragen sie
            std::vector<NotePlace> teil{{8, 43}, {8, 47}};
            REQUIRE(shiftNotes(m, teil, 2, 1, kSchritte));
            CHECK(schritteVon(m) == std::vector<int>{2, 8, 10});
            CHECK(*strokeAt(m, 10) == Stroke{10, StrokeKind::Together, 60.0});
            // ein Akkord ohne Abweichung, der auf einen mit Abweichung trifft: diese bleibt
            std::vector<NotePlace> zwoelf = orteAn(m, 12);
            REQUIRE(shiftNotes(m, zwoelf, -2, 0, kSchritte));
            CHECK(strokeAt(m, 10)->art == StrokeKind::Together);
            // ein Akkord mit Abweichung, der auf einen trifft: seine ersetzt die dort
            std::vector<NotePlace> zwei = orteAn(m, 2);
            REQUIRE(shiftNotes(m, zwei, 8, 0, kSchritte));
            CHECK(strokeAt(m, 10)->art == StrokeKind::Up);
            CHECK(strokeAt(m, 2) == nullptr);
        }

        SUBCASE("dreheNoten: im Kreis — die Abweichung mit")
        {
            Loop loop = mitAbweichungen();
            Pattern& m = riff(loop);
            std::vector<NotePlace> alle;
            for (const Note& note : m.notes) alle.push_back({note.step, note.height});
            REQUIRE(rotateNotes(m, alle, 6, kSchritte));
            CHECK(schritteVon(m) == std::vector<int>{6, 14});
            CHECK(strokeAt(m, 6)->art == StrokeKind::Up);
            CHECK(strokeAt(m, 14)->art == StrokeKind::Together);
        }

        SUBCASE("setzeMusterTakte mit Repeat when lengthening: die Abweichungen wiederholen sich")
        {
            Loop loop = mitAbweichungen();
            REQUIRE(setPatternBars(loop, QStringLiteral("Strum"), 3, true));
            CHECK(schritteVon(riff(loop)) == std::vector<int>{0, 8, 16, 24, 32, 40});
            CHECK(strokeAt(riff(loop), 40)->art == StrokeKind::Together);
            // ohne Wiederholen: die neuen Takte sind leer, also auch ohne Abweichung
            Loop ohne = mitAbweichungen();
            REQUIRE(setPatternBars(ohne, QStringLiteral("Strum"), 3, false));
            CHECK(schritteVon(riff(ohne)) == std::vector<int>{0, 8});
        }

        SUBCASE("setzeRaster: die Abweichung bleibt an ihrer Stelle im Takt — oder geht mit ihrer Note")
        {
            Loop loop = mitAbweichungen();
            REQUIRE(setGrid(loop, 4, 2));  // Achtel: Schritt 8 (Schlag 3) wird 4
            CHECK(schritteVon(riff(loop)) == std::vector<int>{0, 4});
            Loop drei = mitAbweichungen();
            REQUIRE(setGrid(drei, 2, 4));  // nur zwei Schlaege: Schlag 3 geht mit seinen Noten
            CHECK(schritteVon(riff(drei)) == std::vector<int>{0});
        }

        SUBCASE("das Ziehen einer einzelnen Note im Editor — auch ueber einen anderen Akkord hinweg")
        {
            int argc = 1;
            char arg0[10] = "UnitTests";
            char* argv[2] = {arg0, nullptr};
            QApplication app{argc, argv};

            Loop loop = probe();
            Pattern& m = riff(loop);
            REQUIRE(deleteNotes(m, {{12, 64}}));
            REQUIRE(insertNotes(m, NoteCopy{{Note{0, 1, 60}}, 1, {}}, 12, kSchritte).path == 0);
            setStroke(m, Stroke{12, StrokeKind::Up});
            setStroke(m, Stroke{8, StrokeKind::Together});
            loop.sanitize();

            NoteGrid raster;  // nicht gezeigt: kein Fenster
            raster.resize(NoteGrid::kKeyboardWidth + 16 * NoteGrid::kStepWidth,
                          NoteGrid::kHeaderHeight + 30 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight);
            Pattern gemeldet = riff(loop);
            raster.setPattern(gemeldet, 4, 4);
            QObject::connect(&raster, &NoteGrid::changed, &raster, [&](const Pattern& neu, const QString&) { gemeldet = neu; });
            raster.showPitch(60);
            const auto ort = [&](int schritt, int hoehe) {
                return QPoint(raster.xFromStep(schritt) + 4, raster.yOfPitch(hoehe) + 5);
            };
            // die Note an 12 greifen, ueber den Akkord an 8 hinweg nach 2 ziehen
            maus(raster, QEvent::MouseButtonPress, ort(12, 60), Qt::LeftButton, Qt::LeftButton);
            maus(raster, QEvent::MouseMove, ort(8, 60), Qt::NoButton, Qt::LeftButton);
            CHECK(strokeAt(raster.pattern(), 8)->art == StrokeKind::Up);  // unterwegs: sie bringt ihre mit
            maus(raster, QEvent::MouseMove, ort(2, 60), Qt::NoButton, Qt::LeftButton);
            maus(raster, QEvent::MouseButtonRelease, ort(2, 60), Qt::LeftButton, Qt::NoButton);
            // der Akkord an 8 hat wieder seine eigene; die Note an 2 traegt ihre, an 12 steht keine mehr
            CHECK(schritteVon(gemeldet) == std::vector<int>{2, 8});
            CHECK(strokeAt(gemeldet, 2)->art == StrokeKind::Up);
            CHECK(strokeAt(gemeldet, 8)->art == StrokeKind::Together);
        }
    }

    TEST_CASE("Loop Spielweise 24b: Richtung und Versatz je Akkord — aus der Hand, aus der Abweichung")
    {
        // probe(): Akkorde an 0 (Saiten 0, 1, 2), 4 (1, 2), 8 (0, 1, 3), eine Note an 12 (5).
        // Spread 8 ms je Saite (S-W12 a).
        Loop loop = probe();
        Pattern& m = riff(loop);
        const std::vector<Handle> griffe = gripNotes(m, gitarre());
        REQUIRE(griffe.size() == 9);
        CHECK(griffe[0].stringIndex == 0);
        CHECK(griffe[1].stringIndex == 1);
        CHECK(griffe[2].stringIndex == 2);
        CHECK(griffe[7].stringIndex == 3);
        const auto versatz = [&](const std::vector<StrokePlan>& plan) {
            std::vector<double> ms;
            for (const StrokePlan& a : plan) ms.push_back(a.offsetMs);
            return ms;
        };

        // --- die Vorgabe (S-W10 a): an — 0, 4, 8 sind Stellen der Hand nach unten (1/2 beat, gerade Stellen)
        std::vector<StrokePlan> plan = planStrokes(m, gitarre(), griffe, 4, 4);
        CHECK(versatz(plan) == std::vector<double>{0, 8, 16, 0, 8, 0, 8, 24, 0});  // an 8 ueberspringt die Hand Saite 2
        for (const StrokePlan& a : plan) CHECK(a.direction == Direction::Ab);

        // --- die Abweichungen: Up an 4, Together an 8, an 0 die Hand mit eigenem Spread 50 ms
        setStroke(m, Stroke{4, StrokeKind::Up});
        setStroke(m, Stroke{8, StrokeKind::Together});
        setStroke(m, Stroke{0, StrokeKind::Hand, 50.0});
        plan = planStrokes(m, gitarre(), griffe, 4, 4);
        CHECK(versatz(plan) == std::vector<double>{0, 50, 100, 8, 0, 0, 0, 0, 0});
        CHECK(plan[3].direction == Direction::Up);  // Up: die hohe Saite zuerst
        CHECK(plan[4].direction == Direction::Up);
        CHECK(plan[5].direction == Direction::Ab);   // Together klingt wie Down
        CHECK(plan[0].direction == Direction::Ab);

        // --- das Muster der Hand: Stelle 6 (Schritt 12) nach oben; Spread 0 = zugleich
        Loop zwei = probe();
        Pattern& n = riff(zwei);
        n.strum.hand = handFromText(QStringLiteral("DDDDDDUD"));
        plan = planStrokes(n, gitarre(), griffe, 4, 4);
        CHECK(plan[8].direction == Direction::Up);
        CHECK(plan[0].direction == Direction::Ab);
        n.strum.spreadMs = 0.0;
        plan = planStrokes(n, gitarre(), griffe, 4, 4);
        for (const StrokePlan& a : plan) CHECK(a.offsetMs == doctest::Approx(0.0));
        // im Raster Beat ist Schritt 12 Stelle 3 — abwechselnd Up
        n.strum = Strum{};
        n.strum.grid = HandGrid::Strike;
        plan = planStrokes(n, gitarre(), griffe, 4, 4);
        CHECK(plan[3].direction == Direction::Up);  // Schritt 4 = Schlag 2
        CHECK(plan[8].direction == Direction::Up);

        // --- ohne Saiten: nichts
        plan = planStrokes(m, StringSet{}, std::vector<Handle>(m.notes.size()), 4, 4);
        for (const StrokePlan& a : plan) CHECK(a == StrokePlan{});
    }

    TEST_CASE("Loop Spielweise 24b: Harmonic — natuerliche Flageoletts vor kuenstlichen (S-W7 a)")
    {
        // --- die Teiltoene ueber dem Grundton
        CHECK(partialSemitones(1) == 0);
        CHECK(partialSemitones(2) == 12);
        CHECK(partialSemitones(3) == 19);
        CHECK(partialSemitones(4) == 24);
        CHECK(partialSemitones(5) == 28);
        CHECK(partialSemitones(6) == 31);
        CHECK(flageoletOn(gitarre(), 0, 68) == Flageolet{5, 0, false});  // G#4 auf der tiefen E-Saite
        CHECK(flageoletOn(gitarre(), 1, 61) == Flageolet{2, 4, true});   // C#4: gegriffen im 4. Bund der A-Saite
        CHECK(flageoletOn(gitarre(), 4, 59) == Flageolet{});              // die leere Saite selbst ist kein Flageolett
        CHECK(flageoletOn(gitarre(), 5, 100) == Flageolet{});             // der Knoten laege ueber dem 24. Bund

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
        const std::vector<Handle> griffe = gripNotes(m, gitarre());
        REQUIRE(griffe.size() == 8);
        CHECK(griffe[0] == Handle{0, 0, true, 2});
        CHECK(griffe[1] == Handle{0, 0, true, 3});
        CHECK(griffe[2] == Handle{0, 0, true, 5});
        CHECK(griffe[3] == Handle{2, 0, true, 2});
        CHECK(griffe[4] == Handle{1, 4, true, 2});
        CHECK(griffe[5] == Handle{5, 36, false, 1});  // nicht greifbar: als gewoehnlicher Ton auf der naechstbesten Saite
        CHECK(griffe[6] == Handle{2, 2, true, 1});
        CHECK(griffe[7] == Handle{0, 0, true, 2});
        // gesetzt, wo es eines gibt: es gilt
        m.notes[7].stringIndex = 0;
        CHECK(gripNotes(m, gitarre())[7] == Handle{0, 0, true, 2});
    }

    TEST_CASE("Loop Spielweise 24b: die Toene je Vorkommen — Versatz, Richtung, Artikulationen, Let ring; plane setzt den Versatz")
    {
        Loop loop = probe();
        Pattern& m = riff(loop);
        m.notes.push_back(Note{14, 2, 52, 1.0, -1, kHarmonic});  // Schritt 14: Stelle 7, Up
        m.notes[2].articulations = kLetRing;                     // E3 im ersten Akkord, Saite 2
        m.notes[8].articulations = kPalmMute | kTapping;         // E4 an 12
        loop.sanitize();
        REQUIRE(m.notes.size() == 10);
        REQUIRE(loop.passMs() == 2000.0);

        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, nurGitarre());
        REQUIRE(toene.size() == 1);
        REQUIRE(toene[0].size() == 1);
        const std::vector<PlannedTone>& t = toene[0][0];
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
        ToneSpec zurueck;
        REQUIRE(parseTone(toneSound(t[9]), zurueck));
        CHECK(zurueck == static_cast<const ToneSpec&>(t[9]));
        REQUIRE(parseTone(toneSound(t[8]), zurueck));
        CHECK(zurueck == static_cast<const ToneSpec&>(t[8]));
        REQUIRE(parseTone(QStringLiteral("inst:C:/ich/eigen.lvinst:52:250:s0:h3:u:m:t:e40"), zurueck));
        CHECK(zurueck == ToneSpec{QStringLiteral("C:/ich/eigen.lvinst"), 52, 250, 0, 40, Direction::Up, kPalmMute | kTapping, 3});

        // --- plane: jeder Schlag dort, wo sein Schritt ist, und um seinen Versatz spaeter (8000 Hz: 8 Abtastwerte je ms)
        const Procedure ablauf = plane(loop, 8000, nurGitarre());
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const int klang = static_cast<int>(ablauf.soundNames.indexOf(toneSound(t[i])));
            REQUIRE(klang >= 0);
            const std::int64_t erwartet = std::llround((m.notes[i].step * 125.0 + t[i].offsetMs) * 8.0);
            bool gefunden = false;
            for (const Voice& stimme : ablauf.voices)
                if (stimme.sound == klang)
                    for (const Strike& schlag : stimme.strikes) gefunden = gefunden || schlag.frame == erwartet;
            CAPTURE(i);
            CHECK(gefunden);
        }
        CHECK(ablauf.soundNames == loop.soundNames(nurGitarre()));
    }

    TEST_CASE("Loop Spielweise: die vier Beispiele der Spielweisen (S136, S-W22 a) spielen, was sie zeigen")
    {
        // aus der Datei, mit den Saiten der mitgelieferten Instrumente — wie das Programm sie plant
        const QDir ordner(looptest::repoWurzel().filePath(QStringLiteral("asset/loop")));
        const auto saitenVon = [&ordner](const QString& name) {
            Instrument instrument;
            REQUIRE(loadInstrument(ordner.filePath(QStringLiteral("instruments/%1.lvinst").arg(name)), instrument));
            return instrument.strings;
        };
        const auto lade = [&ordner](const char* datei) {
            Loop loop;
            REQUIRE(loadLoop(ordner.filePath(QString::fromLatin1(datei)), loop));
            CHECK(loop.pattern.size() >= 2);
            return loop;
        };
        const auto muster = [](const Loop& loop, const char* name) -> const Pattern& {
            const auto it = std::find_if(loop.pattern.begin(), loop.pattern.end(),
                                         [name](const Pattern& m) { return m.name == QString::fromLatin1(name); });
            REQUIRE(it != loop.pattern.end());
            return *it;
        };
        const auto zaehle = [](const Pattern& m, int bits) {
            return std::count_if(m.notes.begin(), m.notes.end(), [bits](const Note& n) { return (n.articulations & bits) == bits; });
        };

        // --- strum_demo: Spread der Guitar, Together auf der Eins des vierten Takts, Schluss mit 40 ms
        {
            const Loop loop = lade("strum_demo.lvloop");
            const Pattern& gitarre = muster(loop, "Guitar");
            CHECK(gitarre.strum.spreadMs == doctest::Approx(7.5));
            CHECK(gitarre.strum.hand.empty());  // D D U U D U ist die abwechselnde Hand
            REQUIRE(gitarre.strokes.size() == 2);
            CHECK(gitarre.strokes[0] == Stroke{48, StrokeKind::Together, -1.0});
            CHECK(gitarre.strokes[1] == Stroke{60, StrokeKind::Hand, 40.0});
            const StringSet saiten = saitenVon(gitarre.instrument);
            const auto griffe = gripNotes(gitarre, saiten);
            CHECK(std::all_of(griffe.begin(), griffe.end(), [](const Handle& g) { return g.playable; }));
            const auto plan = planStrokes(gitarre, saiten, griffe, loop.beatsPerBar, loop.stepsPerBeat);
            int auf = 0;
            for (std::size_t i = 0; i < plan.size(); ++i)
                if (plan[i].direction == Direction::Up) ++auf;
            CHECK(auf > 0);  // die Ups der Hand kommen an
        }
        // --- palm_mute_demo: gedaempfte Achtel, nur Downstrokes, der Schluss klingt aus
        {
            const Loop loop = lade("palm_mute_demo.lvloop");
            const Pattern& riff = muster(loop, "Riff");
            CHECK(zaehle(riff, kPalmMute) == 3 * 7 * 2);
            CHECK(zaehle(riff, kLetRing) == 3);
            CHECK(handAlsText(riff.strum.hand) == QStringLiteral("DDDDDDDD"));
            CHECK(zaehle(muster(loop, "Bass"), kPalmMute) == 3 * 7);
            const auto plan = planStrokes(riff, saitenVon(riff.instrument), gripNotes(riff, saitenVon(riff.instrument)),
                                        loop.beatsPerBar, loop.stepsPerBeat);
            CHECK(std::all_of(plan.begin(), plan.end(), [](const StrokePlan& a) { return a.direction == Direction::Ab; }));
        }
        // --- harmonics_demo: jedes Flageolett ist ein natuerliches auf einer leeren Saite
        {
            const Loop loop = lade("harmonics_demo.lvloop");
            const Pattern& glocke = muster(loop, "Harmonics");
            CHECK(zaehle(glocke, kHarmonic | kLetRing) == static_cast<long long>(glocke.notes.size()));
            const auto griffe = gripNotes(glocke, saitenVon(glocke.instrument));
            REQUIRE(griffe.size() == glocke.notes.size());
            for (const Handle& g : griffe)
            {
                CHECK(g.playable);
                CHECK(g.partial >= 2);
                CHECK(g.fret == 0);
            }
            CHECK(zaehle(muster(loop, "Arpeggio"), kLetRing) == 32);
        }
        // --- tapping_demo: der Lauf auf der hohen E-Saite, zwei Takte getippt, zwei gezupft
        {
            const Loop loop = lade("tapping_demo.lvloop");
            const Pattern& lauf = muster(loop, "Tapping");
            CHECK(zaehle(lauf, kTapping) == 32);
            CHECK(lauf.notes.size() == 64);
            const auto griffe = gripNotes(lauf, saitenVon(lauf.instrument));
            CHECK(std::all_of(griffe.begin(), griffe.end(), [](const Handle& g) { return g.playable && g.stringIndex == 5; }));
        }
        // --- tabs_demo (26h): die Begleitung sind Griffbilder der Vorlagen, die Lead-Linie verbindet
        {
            const Loop loop = lade("tabs_demo.lvloop");
            const Pattern& rhythmus = muster(loop, "Rhythm");
            const StringSet gitarre = saitenVon(rhythmus.instrument);
            Chord a7;
            REQUIRE(getChord(QStringLiteral("guitar/a_7_1"), a7));
            std::vector<std::pair<int, int>> soll;
            for (const Note& n : chordNotes(a7, gitarre, 4, 3, 0)) soll.emplace_back(n.height, n.stringIndex);
            std::vector<std::pair<int, int>> ist;
            for (const Note& n : rhythmus.notes)
                if (n.step == 4) ist.emplace_back(n.height, n.stringIndex);
            std::sort(soll.begin(), soll.end());
            std::sort(ist.begin(), ist.end());
            CHECK(ist == soll);  // wie das Fenster Chords sie setzt
            const Pattern& lead = muster(loop, "Lead");
            CHECK(zaehle(lead, kLegato) == 2);  // ein Hammer-on, ein Pull-off
            CHECK(zaehle(lead, kSlide) == 2);
            CHECK(std::count_if(lead.notes.begin(), lead.notes.end(), [](const Note& n) { return !n.bend.empty(); }) == 3);
            const auto griffe = gripNotes(lead, saitenVon(lead.instrument));
            REQUIRE(griffe.size() == lead.notes.size());
            for (std::size_t i = 0; i < griffe.size(); ++i)
            {
                CAPTURE(i);
                CHECK(griffe[i].playable);
                CHECK(griffe[i].stringIndex == lead.notes[i].stringIndex);
                if (lead.notes[i].articulations & kConnected)
                {
                    CHECK(griffe[i].previous >= 0);  // die vorige Note liegt auf derselben Saite
                    CHECK_FALSE(griffe[i].connectionMissing);
                }
            }
        }
        // --- voicings_demo (26h): ii-V-I-vi aus Voicings der Vorlagen, der tiefste Ton nah am vorigen
        {
            const Loop loop = lade("voicings_demo.lvloop");
            const Pattern& keys = muster(loop, "Keys");
            const auto tiefsterIm = [&](int takt) {
                int tief = 999;
                for (const Note& n : keys.notes)
                    if (n.step == 16 * takt) tief = std::min(tief, n.height);
                return tief;
            };
            CHECK(tiefsterIm(0) == 50);
            CHECK(tiefsterIm(1) == 50);
            CHECK(tiefsterIm(2) == 52);
            CHECK(tiefsterIm(3) == 48);
            std::vector<int> dm7;
            for (const Note& n : keys.notes)
                if (n.step == 0) dm7.push_back(n.height);
            std::sort(dm7.begin(), dm7.end());
            CHECK(dm7 == std::vector<int>{50, 53, 57, 60});
            CHECK(detectChord(dm7) == ChordName{2, QStringLiteral("m7"), -1});
        }
    }

    TEST_CASE("Loop Spielweise 25a: Legato, Slide und Bend — das Modell, die Grenzen, .lvloop Fassung 10")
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
        std::vector<BendPoint> flach{{0.0, 0.0}, {1.0, 0.1}};
        sanitizeBend(flach);
        CHECK(flach.empty());
        // hoechstens kBendPunkteMax
        std::vector<BendPoint> viele;
        for (int i = 0; i < 40; ++i) viele.push_back({i / 40.0, 1.0});
        sanitizeBend(viele);
        CHECK(viele.size() == static_cast<std::size_t>(kBendPointsMax));

        // --- die Biegung ueber die Zeit: linear zwischen den Punkten, davor und danach gehalten
        const std::vector<BendPoint> hoch{{0.25, 0.0}, {0.5, 2.0}, {1.0, 2.0}};
        CHECK(bendAt(hoch, 0.0) == 0.0);
        CHECK(bendAt(hoch, 0.375) == doctest::Approx(1.0));
        CHECK(bendAt(hoch, 0.75) == doctest::Approx(2.0));
        CHECK(bendAt({}, 0.5) == 0.0);
        // ein Pre-bend: am Anfang schon gebogen, ein Sprung an derselben Zeit
        const std::vector<BendPoint> vor{{0.0, 2.0}, {0.5, 2.0}, {1.0, 0.0}};
        CHECK(bendAt(vor, 0.0) == 2.0);
        CHECK(bendAt(vor, 0.75) == doctest::Approx(1.0));

        // --- die Datei: Legato und Slide als Bits, der Bend als siebter Wert, hin und zurueck
        Loop loop = probe();
        Pattern& m = loop.pattern[0];
        m.notes.push_back(Note{14, 2, 66, 0.8, -1, kLegato});
        Note gebogen{13, 3, 57, 0.9, 2, kSlide};
        gebogen.bend = {{0.0, 0.0}, {0.3, 2.0}, {1.0, 2.0}};
        m.notes.push_back(gebogen);
        loop.sanitize();
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray noten = json.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool legatoGesehen = false, bendGesehen = false;
        for (const QJsonValue& v : noten)
        {
            const QJsonArray zeile = v.toArray();
            if (zeile[2].toInt() == 66)
            {
                legatoGesehen = true;
                CHECK(zeile.size() == 6);  // ohne Bend: Saite −1 und die Bits
                CHECK(zeile[5].toInt() == kLegato);
            }
            if (zeile[2].toInt() == 57 && zeile[0].toInt() == 13)
            {
                bendGesehen = true;
                REQUIRE(zeile.size() == 7);
                CHECK(zeile[6].toArray().size() == 3);
            }
        }
        CHECK(legatoGesehen);
        CHECK(bendGesehen);
        Loop zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck == loop);

        // --- eine Note nur mit Bend: Saite und Bits stehen trotzdem davor
        Loop nurBend = probe();
        nurBend.pattern[0].notes[8].bend = {{0.0, 0.0}, {1.0, 1.0}};
        const QJsonArray zeilen =
            alsJson(nurBend).value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("notes")).toArray();
        bool gesehen = false;
        for (const QJsonValue& v : zeilen)
            if (v.toArray().size() == 7)
            {
                gesehen = true;
                CHECK(v.toArray()[4].toInt() == -1);
                CHECK(v.toArray()[5].toInt() == 0);
            }
        CHECK(gesehen);

        // --- ein unbekanntes Bit (2048; seit S304 ist 1024 bekannt) faellt weg, ein Bend ohne Biegung auch
        QJsonObject fremd = alsJson(probe());
        QJsonArray muster = fremd.value(QStringLiteral("patterns")).toArray();
        QJsonObject erstes = muster[0].toObject();
        QJsonArray mitFremdem = erstes.value(QStringLiteral("notes")).toArray();
        mitFremdem.append(QJsonArray{2, 1, 50, 1.0, -1, 2048 | kSlide, QJsonArray{QJsonArray{0.0, 0.0}}});
        erstes[QStringLiteral("notes")] = mitFremdem;
        muster[0] = erstes;
        fremd[QStringLiteral("patterns")] = muster;
        Loop gelesen;
        REQUIRE(fromJson(fremd, gelesen));
        const auto it = std::find_if(gelesen.pattern[0].notes.begin(), gelesen.pattern[0].notes.end(),
                                     [](const Note& n) { return n.step == 2 && n.height == 50; });
        REQUIRE(it != gelesen.pattern[0].notes.end());
        CHECK(it->articulations == kSlide);
        CHECK(it->bend.empty());

        // --- der Bend wandert mit seiner Note: verschieben, kopieren und einfuegen, drehen
        Pattern w = probe().pattern[0];
        constexpr int kSchritte = 16;
        w.notes[8].bend = {{0.0, 0.0}, {0.5, 1.0}, {1.0, 1.0}};  // die Note an 12 (E4)
        w.notes[8].articulations = kLegato;
        std::vector<NotePlace> orte{{12, 64}};
        REQUIRE(shiftNotes(w, orte, 1, 2, kSchritte));
        const auto da = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 13; });
        REQUIRE(da != w.notes.end());
        CHECK(da->height == 66);
        CHECK(da->bend.size() == 3);
        CHECK(da->articulations == kLegato);
        const std::vector<BendPoint> erwartet = da->bend;  // `da` gilt nach dem Einfuegen nicht mehr
        const NoteCopy kopie = copyNotes(w, {{13, 66}});
        (void)insertNotes(w, kopie, 2, kSchritte);
        const auto kopiert = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 2 && n.height == 66; });
        REQUIRE(kopiert != w.notes.end());
        CHECK(kopiert->bend == erwartet);
        CHECK(kopiert->articulations == kLegato);
        std::vector<NotePlace> zuDrehen{{2, 66}};
        REQUIRE(rotateNotes(w, zuDrehen, 4, kSchritte));
        const auto gedreht = std::find_if(w.notes.begin(), w.notes.end(), [](const Note& n) { return n.step == 6 && n.height == 66; });
        REQUIRE(gedreht != w.notes.end());
        CHECK(gedreht->bend.size() == 3);
    }

    TEST_CASE("Loop Spielweise 25b: Ketten — die Saite der vorigen Note, der Verlauf, der Bend in ms, der Name")
    {
        StringSet gitarre;
        gitarre.openNote = tuningTemplates()[0].openNote;  // E2 A2 D3 G3 B3 E4
        gitarre.scaleLengthMm = 648.0;
        const auto muster = [](std::vector<Note> noten) {
            Loop loop;  // 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms
            Pattern m;
            m.name = QStringLiteral("Lauf");
            m.art = PatternKind::Instrument;
            m.instrument = QStringLiteral("guitar");
            m.bars = 1;
            m.notes = std::move(noten);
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
            const Loop loop = muster({Note{0, 2, 57}, h, p});
            const Pattern& m = loop.pattern[0];
            const auto griffe = gripNotes(m, gitarre);
            REQUIRE(griffe.size() == 3);
            CHECK(griffe[0].stringIndex == 3);
            CHECK(griffe[1].stringIndex == 3);
            CHECK(griffe[1].fret == 4);
            CHECK(griffe[1].previous == 0);
            CHECK(griffe[2].stringIndex == 3);
            CHECK(griffe[2].previous == 1);
            CHECK_FALSE(griffe[1].connectionMissing);
            // ohne Legato: die leere H-Saite
            const Loop ohne = muster({Note{0, 2, 57}, Note{2, 2, 59}});
            CHECK(gripNotes(ohne.pattern[0], gitarre)[1].stringIndex == 4);

            const auto ketten = chainsInPattern(m, griffe);
            REQUIRE(ketten.size() == 1);
            CHECK(ketten[0] == Chain{0, {1, 2}});
            ToneSpec ton;
            ton.durationMs = loop.noteMs(m.notes[0]);
            setChain(ton, loop, m, ketten[0]);
            CHECK(ton.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
            CHECK(ton.durationMs == 750);  // bis zum Ende der letzten Note
            CHECK(ton.bend.empty());
        }

        // --- ohne vorige Note: die Verbindung fehlt, die Note schlaegt normal an
        {
            Note slide{8, 2, 40};
            slide.articulations = kSlide;  // E2 geht nur auf der E-Saite, dort klang noch nichts
            const Loop loop = muster({Note{0, 2, 64}, slide});
            const auto griffe = gripNotes(loop.pattern[0], gitarre);
            CHECK(griffe[1].connectionMissing);
            CHECK(griffe[1].previous == -1);
            CHECK(griffe[1].playable);
            CHECK(chainsInPattern(loop.pattern[0], griffe).size() == 2);
            // eine gesetzte Saite, auf der vorher nichts klang
            Note gesetzt{4, 2, 64};
            gesetzt.stringIndex = 4;
            gesetzt.articulations = kLegato;
            const Loop zwei = muster({Note{0, 2, 64}, gesetzt});
            CHECK(gripNotes(zwei.pattern[0], gitarre)[1].connectionMissing);
        }

        // --- nach einem Akkord: von der naechsten Tonhoehe — E2 A2 E3, dann ein Hammer-on F#3 auf der D-Saite
        {
            Note hammer{2, 2, 54};
            hammer.articulations = kLegato;
            const Loop loop = muster({Note{0, 4, 40}, Note{0, 4, 45}, Note{0, 4, 52}, hammer});
            const auto griffe = gripNotes(loop.pattern[0], gitarre);
            const auto hier = std::find_if(loop.pattern[0].notes.begin(), loop.pattern[0].notes.end(),
                                           [](const Note& n) { return n.height == 54; }) -
                              loop.pattern[0].notes.begin();
            const auto von = std::find_if(loop.pattern[0].notes.begin(), loop.pattern[0].notes.end(),
                                          [](const Note& n) { return n.height == 52; }) -
                             loop.pattern[0].notes.begin();
            CHECK(griffe[static_cast<std::size_t>(hier)].stringIndex == 2);
            CHECK(griffe[static_cast<std::size_t>(hier)].previous == static_cast<int>(von));
        }

        // --- der Bend in ms: auf der Zeit seiner Note; die naechste Note ohne Bend loest ihn springend
        {
            Note gebogen{0, 2, 57};
            gebogen.bend = {{0.0, 0.0}, {0.5, 2.0}, {1.0, 2.0}};
            Note weiter{2, 2, 59};
            weiter.articulations = kLegato;
            const Loop loop = muster({gebogen, weiter});
            const Pattern& m = loop.pattern[0];
            const auto griffe = gripNotes(m, gitarre);
            ToneSpec ton;
            ton.durationMs = loop.noteMs(m.notes[0]);
            setChain(ton, loop, m, chainsInPattern(m, griffe)[0]);
            CHECK(ton.bend == std::vector<ToneBend>{{0, 0}, {125, 8}, {250, 8}, {250, 0}});
            // eine Note allein: nur ihr Bend, ab 0
            const Loop allein = muster({gebogen});
            ToneSpec einzeln;
            einzeln.durationMs = allein.noteMs(allein.pattern[0].notes[0]);
            setChain(einzeln, allein, allein.pattern[0], Chain{0, {}});
            CHECK(einzeln.bend == std::vector<ToneBend>{{0, 0}, {125, 8}, {250, 8}});
            CHECK(einzeln.contour.empty());
            // ein Bend erst an der zweiten Note: davor ungebogen
            Note erst{0, 2, 57};
            Note dann{2, 2, 59};
            dann.articulations = kSlide;
            dann.bend = {{0.0, 2.0}, {1.0, 0.0}};  // ein Pre-bend, geloest
            const Loop spaet = muster({erst, dann});
            ToneSpec zwei;
            setChain(zwei, spaet, spaet.pattern[0], chainsInPattern(spaet.pattern[0], gripNotes(spaet.pattern[0], gitarre))[0]);
            CHECK(zwei.bend == std::vector<ToneBend>{{0, 0}, {250, 0}, {250, 8}, {500, 0}});
            CHECK(zwei.contour == std::vector<ToneChange>{{250, 59, true}});
        }

        // --- der Name traegt Verlauf und Bend lesbar und liest sich zurueck (S-L6 a)
        {
            ToneSpec ton;
            ton.instrument = QStringLiteral("guitar");
            ton.height = 57;
            ton.durationMs = 750;
            ton.stringIndex = 3;
            ton.contour = {{250, 59, false}, {500, 62, true}};
            ton.bend = {{0, 0}, {90, 8}, {400, 8}};
            ton.endMs = 900;
            const QString name = toneSound(ton);
            CHECK(name == QStringLiteral("inst:guitar:57:750:s3:v250l59,500g62:b0-0,90-8,400-8:e900"));
            ToneSpec zurueck;
            REQUIRE(parseTone(name, zurueck));
            CHECK(zurueck == ton);
            // ohne Verlauf und Bend: derselbe Name wie bisher
            ton.contour.clear();
            ton.bend.clear();
            CHECK(toneSound(ton) == QStringLiteral("inst:guitar:57:750:s3:e900"));
            // kaputt: wird nicht gelesen
            ToneSpec nichts;
            CHECK_FALSE(parseTone(QStringLiteral("inst:guitar:57:750:v250x59"), nichts));
            CHECK_FALSE(parseTone(QStringLiteral("inst:guitar:57:750:b90"), nichts));
        }
    }

    TEST_CASE("Loop Spielweise 25c: die Planung spielt eine Kette als einen Ton der Saite, die uebrigen Schichten je Note")
    {
        StringSet gitarre;
        gitarre.openNote = tuningTemplates()[0].openNote;
        gitarre.scaleLengthMm = 648.0;
        const InstrumentLookup saiten = [gitarre](const QString&) { return gitarre; };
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
        Note gebogen{8, 4, 64};
        gebogen.bend = {{0.0, 0.0}, {0.5, 2.0}};
        m.notes = {Note{0, 2, 57}, h, p, gebogen};
        loop.pattern.push_back(m);
        loop.channels = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
        loop.sanitize();

        const std::vector<ClipTones> toene = tonesInChannel(loop, 0, saiten);
        REQUIRE(toene.size() == 1);
        REQUIRE(toene[0].size() == 1);
        const std::vector<PlannedTone>& runde = toene[0][0];
        REQUIRE(runde.size() == 4);
        // der Kopf: die uebrigen Schichten als eigener Ton, dazu die Saite ueber die Kette
        CHECK(runde[0].part == TonePart::Own);
        REQUIRE(runde[0].extra.size() == 1);
        const ToneSpec& saite = runde[0].extra.front();
        CHECK(saite.part == TonePart::Following);
        CHECK(saite.contour == std::vector<ToneChange>{{250, 59, false}, {500, 57, false}});
        CHECK(saite.stringIndex == 3);
        // das Ende: die naechste Note auf der G-Saite schlaegt erst im naechsten Durchlauf an; die
        // letzte Note traegt Let ring — die Saite klingt bis dorthin
        CHECK(saite.endMs == 2000);
        CHECK(saite.durationMs == 2000);
        // die Glieder: nur ihre uebrigen Schichten, ohne Ende und ohne Strum
        for (const std::size_t i : {std::size_t{1}, std::size_t{2}})
        {
            CHECK(runde[i].part == TonePart::Own);
            CHECK(runde[i].endMs == 0);
            CHECK(runde[i].offsetMs == 0.0);
            CHECK(runde[i].extra.empty());
        }
        // eine Note mit Bend allein: der Bend im Ton selbst, alle Schichten
        CHECK(runde[3].part == TonePart::All);
        CHECK(runde[3].bend == std::vector<ToneBend>{{0, 0}, {250, 8}});
        CHECK(runde[3].extra.empty());

        // die Namen: der Ton der Saite steht unter den Klaengen, mit :p1; die Toene der Noten mit :p2
        const QStringList namen = loop.soundNames(saiten);
        CHECK(namen.contains(toneSound(saite)));
        CHECK(toneSound(saite).contains(QStringLiteral(":p1")));
        CHECK(toneSound(runde[1]).endsWith(QStringLiteral(":p2")));
        ToneSpec zurueck;
        REQUIRE(parseTone(toneSound(saite), zurueck));
        CHECK(zurueck == saite);
    }

    TEST_CASE("Loop Spielweise 25c-4: In a legato je Schicht — Own note, Follow string, in der .lvinst immer")
    {
        Instrument instrument;
        instrument.strings = gitarre();
        Layer saite;
        saite.oscillation = Oscillation::String;
        saite.stringModel = StringModel::Waveguide;
        Layer flaeche;
        flaeche.oscillation = Oscillation::Sawtooth;
        Layer klassisch;
        klassisch.oscillation = Oscillation::String;  // Classic: eine uebrige Schicht wie jede andere
        instrument.layers = {saite, flaeche, klassisch};

        // --- wer folgt: die Saite immer, jede andere nach dem Schalter; Vorgabe Own note
        CHECK(isStringLayer(saite));
        CHECK_FALSE(isStringLayer(klassisch));
        CHECK(layerFollowsString(saite));
        CHECK_FALSE(layerFollowsString(flaeche));
        CHECK_FALSE(layerFollowsString(klassisch));
        flaeche.followsString = true;
        CHECK(layerFollowsString(flaeche));

        // --- die Datei: `inALegato` an jeder Schicht ausser der Saite, auch bei der Vorgabe (S-W11 a)
        instrument.layers[1].followsString = true;
        const QJsonObject json = alsJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste
        const QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(schichten.size() == 3);
        CHECK_FALSE(schichten.at(0).toObject().contains(QStringLiteral("inALegato")));
        CHECK(schichten.at(1).toObject().value(QStringLiteral("inALegato")).toString() == QStringLiteral("followString"));
        CHECK(schichten.at(2).toObject().value(QStringLiteral("inALegato")).toString() == QStringLiteral("ownNote"));
        Instrument zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck.layers[1].followsString);
        CHECK_FALSE(zurueck.layers[2].followsString);
        zurueck.name = instrument.name;
        CHECK(zurueck == instrument);

        // --- fehlt das Feld oder ist es unbekannt: Own note
        QJsonObject alt = json;
        QJsonArray ohne = schichten;
        QJsonObject eine = ohne.at(1).toObject();
        eine.remove(QStringLiteral("inALegato"));
        ohne.replace(1, eine);
        eine[QStringLiteral("inALegato")] = QStringLiteral("sideways");
        ohne.replace(2, eine);
        alt[QStringLiteral("layers")] = ohne;
        Instrument gelesen;
        REQUIRE(fromJson(alt, gelesen));
        CHECK_FALSE(gelesen.layers[1].followsString);
        CHECK_FALSE(gelesen.layers[2].followsString);

        // --- die mitgelieferten Saiteninstrumente: jede Schicht ausser der Saite traegt das Feld
        const QDir ordner(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/instruments")));
        int geprueft = 0;
        for (const QString& name : ordner.entryList({QStringLiteral("*.lvinst")}, QDir::Files))
        {
            QFile datei(ordner.filePath(name));
            REQUIRE(datei.open(QIODevice::ReadOnly));
            const QJsonObject wurzel = QJsonDocument::fromJson(datei.readAll()).object();
            if (wurzel.value(QStringLiteral("version")).toInt() < 12) continue;
            CAPTURE(name);
            for (const QJsonValue& wert : wurzel.value(QStringLiteral("layers")).toArray())
            {
                const QJsonObject s = wert.toObject();
                // die gegriffene Saite (Extended KS, Waveguide) — nicht die Hammer-Saite (`modal`, S157: grand_piano),
                // die wie jede andere Schicht `inALegato` traegt (`istSaitenSchicht`)
                const QString modell = s.value(QStringLiteral("stringModel")).toString();
                const bool saitenSchicht = s.value(QStringLiteral("waveform")).toString() == QStringLiteral("string") &&
                                           (modell == QStringLiteral("extendedKS") || modell == QStringLiteral("waveguide"));
                CHECK(s.contains(QStringLiteral("inALegato")) == !saitenSchicht);
                ++geprueft;
            }
        }
        CHECK(geprueft >= 13);
    }
}
