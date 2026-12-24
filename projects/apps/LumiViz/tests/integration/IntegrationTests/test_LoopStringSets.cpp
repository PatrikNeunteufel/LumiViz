/**
 ****************************************************************************************
 * @file   test_LoopSaiten.cpp
 * @brief  Saiteninstrumente, Stufe 23a: das Modell — die Saiten am Instrument, die
 *         Saite einer Note, String choice am Muster; `.lvinst` Fassung 10, `.lvloop`
 *         Fassung 8 (docs/audio/Saiten_Konzept.md; Entscheide Patrik S132: S-M1 a,
 *         S-M2 a, S-M2b, S-M2c a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Nur Modell und Dateien: ohne Ton, ohne Fenster, ohne Qt-Anwendung. Welche Saite eine
 * Note ohne eigene bekommt, rechnet erst Stufe 23b. Der Beleg der Stufe: jede
 * mitgelieferte `.lvinst` und jeder mitgelieferte Loop liest sich wie vorher — ohne
 * Saiten — und schreibt sich zu demselben Modell zurueck.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"  // stufeDerNote (TE1 a)
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"

#include "LoopWithoutEngine.hpp"  // repoWurzel, mitgelieferteLoops

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <vector>

using namespace lumi::loop;

namespace
{

using looptest::mitgelieferteLoops;
using looptest::repoWurzel;

/// Ein Loop mit einem Instrument-Muster und einem Clip davon.
Loop gitarrenLoop()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Riff");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("guitar");
    m.bars = 1;
    m.notes = {Note{0, 4, 40, 1.0, 0}, Note{0, 4, 47, 0.8, 1}, Note{4, 2, 52, 0.9}, Note{8, 2, 64, 1.0, 5}};
    m.stringChoice = StringChoice::Hand;
    loop.pattern.push_back(m);
    Channel kanal;
    kanal.name = QStringLiteral("Guitar");
    kanal.clips.push_back(LoopClip{});
    kanal.clips[0].pattern = m.name;
    loop.channels.push_back(kanal);
    loop.sanitize();
    return loop;
}

QJsonArray notenIn(const QJsonObject& wurzel)
{
    return wurzel.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("notes")).toArray();
}

}  // namespace

TEST_CASE("Loop Saiten: der Saitensatz — Grenzen, Vorlagen, die Regel als Name")
{
    StringSet keiner;
    CHECK_FALSE(keiner.isStringInstrument());
    CHECK(keiner.count() == 0);
    CHECK(templateOf(keiner) == nullptr);
    CHECK(keiner.choice == StringChoice::PerSound);  // Standard Per chord (S-M2c a)

    // --- die Vorlagen der Auswahl Tuning (S-U1 a), in dieser Reihenfolge
    const std::vector<TuningTemplate>& vorlagen = tuningTemplates();
    REQUIRE(vorlagen.size() == 6);
    QStringList titel;
    for (const TuningTemplate& v : vorlagen) titel << QString::fromLatin1(v.title);
    CHECK(titel == QStringList{QStringLiteral("Guitar standard"), QStringLiteral("Drop D"), QStringLiteral("Bass 4"),
                               QStringLiteral("Bass 5"), QStringLiteral("Ukulele"), QStringLiteral("Violin")});
    for (const TuningTemplate& v : vorlagen)
    {
        CAPTURE(v.title);
        CHECK(!v.openNote.empty());
        CHECK(static_cast<int>(v.openNote.size()) <= kStringsMax);
    }
    // die Toene als Namen, damit ein Tippfehler in den Nummern auffaellt
    const auto namen = [](const std::vector<int>& toene) {
        QStringList n;
        for (const int ton : toene) n << toneName(ton);
        return n.join(QLatin1Char(' '));
    };
    CHECK(namen(vorlagen[0].openNote) == QStringLiteral("E2 A2 D3 G3 B3 E4"));
    CHECK(namen(vorlagen[1].openNote) == QStringLiteral("D2 A2 D3 G3 B3 E4"));
    CHECK(namen(vorlagen[2].openNote) == QStringLiteral("E1 A1 D2 G2"));
    CHECK(namen(vorlagen[3].openNote) == QStringLiteral("B0 E1 A1 D2 G2"));
    CHECK(namen(vorlagen[4].openNote) == QStringLiteral("G4 C4 E4 A4"));  // die G-Saite ist hoch
    CHECK(namen(vorlagen[5].openNote) == QStringLiteral("G3 D4 A4 E5"));
    // die Mensuren (S-U3 a, S-K7 a; Saiten_Konzept §6b)
    std::vector<double> mensuren;
    for (const TuningTemplate& v : vorlagen) mensuren.push_back(v.scaleLengthMm);
    CHECK(mensuren == std::vector<double>{648.0, 648.0, 864.0, 864.0, 381.0, 327.0});

    // --- die Vorlage folgt aus den Toenen, das Capo zaehlt nicht
    StringSet gitarre{vorlagen[0].openNote, 3, StringChoice::PerSound};
    REQUIRE(templateOf(gitarre) != nullptr);
    CHECK(QString::fromLatin1(templateOf(gitarre)->key) == QStringLiteral("guitar"));
    gitarre.openNote[0] = 38;
    REQUIRE(templateOf(gitarre) != nullptr);
    CHECK(QString::fromLatin1(templateOf(gitarre)->key) == QStringLiteral("dropD"));
    gitarre.openNote[1] = 44;  // eine eigene Stimmung: Custom
    CHECK(templateOf(gitarre) == nullptr);

    // --- Grenzen
    StringSet wild;
    for (int i = 0; i < 15; ++i) wild.openNote.push_back(i == 0 ? -5 : 200);
    wild.capo = 40;
    wild.choice = static_cast<StringChoice>(7);
    sanitizeStrings(wild);
    CHECK(wild.count() == kStringsMax);
    CHECK(wild.openNote.front() == 0);
    CHECK(wild.openNote.back() == 127);
    CHECK(wild.capo == kCapoMax);
    CHECK(wild.choice == StringChoice::PerSound);
    wild.capo = -2;
    sanitizeStrings(wild);
    CHECK(wild.capo == 0);

    // --- die Regel als Name in der Datei
    CHECK(stringChoiceName(StringChoice::PerSound) == QLatin1String("perChord"));
    CHECK(stringChoiceName(StringChoice::Hand) == QLatin1String("followHand"));
    CHECK(stringChoiceFromName(QStringLiteral("followHand")) == StringChoice::Hand);
    CHECK(stringChoiceFromName(QStringLiteral("perChord")) == StringChoice::PerSound);
    CHECK(stringChoiceFromName(QString()) == StringChoice::PerSound);
    CHECK(stringChoiceFromName(QStringLiteral("strum")) == StringChoice::PerSound);
}

TEST_CASE("Loop Saiten: .lvinst Fassung 10 — der Block strings, hin und zurueck, eine aeltere Datei")
{
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument instrument;
    instrument.title = QStringLiteral("Twelve");
    instrument.layers[0].oscillation = Oscillation::String;
    instrument.strings = StringSet{tuningTemplates()[0].openNote, 2, StringChoice::Hand};

    const QJsonObject json = alsJson(instrument);
    CHECK(kInstrumentFormatVersion >= 10);  // die Saiten gibt es seit Fassung 10; geschrieben wird die juengste (S134: 11)
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonObject saiten = json.value(QStringLiteral("strings")).toObject();
    CHECK(saiten.value(QStringLiteral("open")).toArray() == QJsonArray{40, 45, 50, 55, 59, 64});
    CHECK(saiten.value(QStringLiteral("capo")).toInt() == 2);
    CHECK(saiten.value(QStringLiteral("stringChoice")).toString() == QStringLiteral("followHand"));

    Instrument gelesen;
    REQUIRE(fromJson(json, gelesen));
    CHECK(gelesen == instrument);
    const QString pfad = ordner.filePath(QStringLiteral("twelve.lvinst"));
    REQUIRE(saveInstrument(instrument, pfad));
    Instrument ausDatei;
    REQUIRE(loadInstrument(pfad, ausDatei));
    ausDatei.name = instrument.name;
    CHECK(ausDatei == instrument);

    // --- ohne Saiten traegt die Datei keinen Block
    Instrument piano;
    const QJsonObject ohne = alsJson(piano);
    CHECK_FALSE(ohne.contains(QStringLiteral("strings")));
    REQUIRE(fromJson(ohne, gelesen));
    CHECK_FALSE(gelesen.strings.isStringInstrument());

    // --- eine Datei der Fassung 9 hat keine Saiten; ein Block darin zaehlt trotzdem (gerichtet)
    QJsonObject alt = json;
    alt[QStringLiteral("version")] = 9;
    alt.remove(QStringLiteral("strings"));
    REQUIRE(fromJson(alt, gelesen));
    CHECK(gelesen.strings == StringSet{});
    QJsonObject wild = json;
    wild[QStringLiteral("strings")] =
        QJsonObject{{QStringLiteral("open"), QJsonArray{40, QStringLiteral("x"), 300}}, {QStringLiteral("capo"), 99}};
    REQUIRE(fromJson(wild, gelesen));
    CHECK(gelesen.strings.openNote == std::vector<int>{40, 127});  // was keine Zahl ist, faellt weg
    CHECK(gelesen.strings.capo == kCapoMax);
    CHECK(gelesen.strings.choice == StringChoice::PerSound);  // fehlt: Per chord

    // --- eine Fassung von morgen liest das Programm nicht
    QJsonObject morgen = json;
    morgen[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool zuNeu = false;
    CHECK_FALSE(fromJson(morgen, gelesen, &zuNeu));
    CHECK(zuNeu);
}

TEST_CASE("Loop Saiten: .lvloop Fassung 8 — die Saite einer Note und String choice am Muster")
{
    const Loop loop = gitarrenLoop();
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // seit Fassung 8; geschrieben wird die juengste (S134: 9, S136: 10, S139: 11, S140: 12, S144: 13)

    // --- die Saite steht als fuenfter Wert, nur wenn die Note eine traegt
    const QJsonArray noten = notenIn(json);
    REQUIRE(noten.size() == 4);
    CHECK(noten.at(0).toArray() == QJsonArray{0, 4, 40, 1.0, 0});
    CHECK(noten.at(1).toArray() == QJsonArray{0, 4, 47, 0.8, 1});
    CHECK(noten.at(2).toArray().size() == 4);  // automatisch: keine Saite
    CHECK(noten.at(3).toArray().at(4).toInt() == 5);
    const QJsonObject muster = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
    CHECK(muster.value(QStringLiteral("stringChoice")).toString() == QStringLiteral("followHand"));

    Loop gelesen;
    QStringList bericht;
    REQUIRE(fromJson(json, gelesen, {}, &bericht));
    CHECK(bericht.isEmpty());
    CHECK(gelesen == loop);
    CHECK(gelesen.pattern[0].notes[2].stringIndex == -1);
    CHECK(gelesen.pattern[0].stringChoice == StringChoice::Hand);

    // --- Per chord ist die Vorgabe und steht nicht in der Datei
    Loop proAkkord = loop;
    proAkkord.pattern[0].stringChoice = StringChoice::PerSound;
    const QJsonObject ohne = alsJson(proAkkord);
    CHECK_FALSE(ohne.value(QStringLiteral("patterns")).toArray().at(0).toObject().contains(QStringLiteral("stringChoice")));
    REQUIRE(fromJson(ohne, gelesen));
    CHECK(gelesen.pattern[0].stringChoice == StringChoice::PerSound);

    // --- eine Datei der Fassung 7: vier Werte je Note, keine Regel — alles automatisch, Per chord
    QJsonObject alt = ohne;
    alt[QStringLiteral("version")] = 7;
    QJsonObject altMuster = alt.value(QStringLiteral("patterns")).toArray().at(0).toObject();
    QJsonArray vier;
    for (const QJsonValue& n : notenIn(ohne))
    {
        QJsonArray zeile = n.toArray();
        while (zeile.size() > 4) zeile.removeLast();
        vier.append(zeile);
    }
    altMuster[QStringLiteral("notes")] = vier;
    alt[QStringLiteral("patterns")] = QJsonArray{altMuster};
    REQUIRE(fromJson(alt, gelesen, {}, &bericht));
    CHECK(bericht.isEmpty());
    for (const Note& note : gelesen.pattern[0].notes) CHECK(note.stringIndex == -1);

    // --- Grenzen: eine Saite ausserhalb gilt als keine; ein Drumkit hat keine Regel
    Loop wild = loop;
    wild.pattern[0].notes[0].stringIndex = kStringsMax;
    wild.pattern[0].notes[1].stringIndex = -7;
    wild.pattern[0].stringChoice = static_cast<StringChoice>(5);
    wild.sanitize();
    CHECK(wild.pattern[0].notes[0].stringIndex == -1);
    CHECK(wild.pattern[0].notes[1].stringIndex == -1);
    CHECK(wild.pattern[0].stringChoice == StringChoice::PerSound);
    Loop trommel = loop;
    trommel.pattern[0].art = PatternKind::Drumkit;
    trommel.sanitize();
    CHECK(trommel.pattern[0].stringChoice == StringChoice::PerSound);
    CHECK(trommel.pattern[0].notes.empty());

    // --- als Datei
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QString pfad = ordner.filePath(QStringLiteral("riff.lvloop"));
    REQUIRE(saveLoop(loop, pfad));
    Loop ausDatei;
    REQUIRE(loadLoop(pfad, ausDatei));
    CHECK(ausDatei == loop);
}

namespace
{
/// Die mitgelieferten Instrumente mit Tuning seit Stufe 23g (S133, S-G1 a; `asset/loop/make_saiten_instrumente.py` — das Clavinet hat keine: eine Saite je Taste).
const QStringList kMitSaiten = {QStringLiteral("guitar.lvinst"),       QStringLiteral("nylon_guitar.lvinst"),
                                QStringLiteral("clean_guitar.lvinst"), QStringLiteral("muted_guitar.lvinst"),
                                QStringLiteral("overdrive_guitar.lvinst"), QStringLiteral("upright_bass.lvinst"),
                                QStringLiteral("slap_bass.lvinst"),
                                // neu (S-G3 a)
                                QStringLiteral("jazz_guitar.lvinst"),  QStringLiteral("finger_bass.lvinst"),
                                QStringLiteral("ukulele.lvinst"),      QStringLiteral("drop_d_guitar.lvinst"),
                                QStringLiteral("pizzicato_violin.lvinst"), QStringLiteral("piezo_guitar.lvinst"),
                                // 34k-9 (S243): der Saitensatz aus dem Kern pluckedString (34k-8e; die Datei traegt Capo,
                                // Saitenwahl, Strum)
                                QStringLiteral("classical_guitar.lvinst"), QStringLiteral("lute.lvinst"), QStringLiteral("oud.lvinst"),
                                QStringLiteral("classical_guitar_6d.lvinst")};  // S262 (GS-4-1 a)
}  // namespace

TEST_CASE("Loop Saiten: jede mitgelieferte Datei liest sich und schreibt sich gleich — Saiten nur die aus 23g")
{
    // --- Instrumente: bis Stufe 23g trug keines Saiten, seit 23g genau die sieben in kMitSaiten
    const QDir instrumente(repoWurzel().filePath(QStringLiteral("asset/loop/instruments")));
    const QStringList dateien = instrumente.entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE(dateien.size() >= 93);
    for (const QString& datei : dateien)
    {
        CAPTURE(datei.toStdString());
        Instrument instrument;
        REQUIRE(loadInstrument(instrumente.filePath(datei), instrument));
        const bool soll = kMitSaiten.contains(datei);
        CHECK(instrument.strings.isStringInstrument() == soll);
        CHECK(alsJson(instrument).contains(QStringLiteral("strings")) == soll);
        Instrument nochmal;
        nochmal.name = instrument.name;
        REQUIRE(fromJson(alsJson(instrument), nochmal));
        CHECK(nochmal == instrument);
    }

    // --- Loops: keine Note traegt eine Saite, kein Muster eine Regel — ausser tapping_demo
    // (S136, S-W22 a): der Lauf liegt mit Absicht ganz auf der hohen E-Saite; und tabs_demo
    // (S138, 26h): Griffbilder und die Lead-Linie setzen ihre Saiten (S-M2 a, S-T5 a)
    const QStringList loops = mitgelieferteLoops();
    REQUIRE(loops.size() >= 40);
    int noten = 0;
    for (const QString& pfad : loops)
    {
        CAPTURE(pfad.toStdString());
        Loop loop;
        REQUIRE(loadLoop(pfad, loop));
        const QString name = QFileInfo(pfad).fileName();
        const bool tapping = name == QStringLiteral("tapping_demo.lvloop");
        const bool tabs = name == QStringLiteral("tabs_demo.lvloop");
        // 34k-10 (S244, ZL1 a): die Spielweisen von Gitarre, Laute, Oud liegen auf einer Saite, das Beispiel der Klasse
        // setzt Tabs fuer Laute, Gitarre, Oud
        const bool nuancenMitSaiten = pfad.contains(QStringLiteral("/modelled_instruments/")) &&
                                      (name == QStringLiteral("classical_guitar.lvloop") || name == QStringLiteral("lute.lvloop") ||
                                       name == QStringLiteral("oud.lvloop") ||
                                       name == QStringLiteral("classical_guitar_melody_demo.lvloop"));  // S260
        const bool zupfDemo = name == QStringLiteral("plucked_strings_demo.lvloop");
        // S262 (GS-4, CA1 a): der Capricho setzt die Saite, wo die Ausgabe sie nennt oder das Barre sie festlegt, sonst nicht
        const bool capricho = name == QStringLiteral("capricho_arabe_demo.lvloop");
        for (const Pattern& m : loop.pattern)
        {
            CHECK(m.stringChoice == StringChoice::PerSound);
            const bool hoheE = tapping && m.name == QStringLiteral("Tapping");
            const bool gesetzt = (tabs && (m.name == QStringLiteral("Rhythm") || m.name == QStringLiteral("Lead"))) ||
                                 (nuancenMitSaiten && m.name == QStringLiteral("Techniques")) ||
                                 (zupfDemo && (m.name == QStringLiteral("Lute") || m.name == QStringLiteral("Guitar") ||
                                               m.name == QStringLiteral("Oud")));
            for (const Note& note : m.notes)
            {
                if (capricho)
                    CHECK(note.stringIndex >= -1);
                else if (gesetzt)
                    CHECK(note.stringIndex >= 0);
                else
                    CHECK(note.stringIndex == (hoheE ? 5 : -1));
                ++noten;
            }
        }
        const QString basis = QFileInfo(pfad).absolutePath();
        Loop nochmal;
        REQUIRE(fromJson(alsJson(loop, basis), nochmal, basis));
        CHECK(nochmal == loop);
    }
    MESSAGE(dateien.size() << " Instrumente, " << loops.size() << " Loops mit " << noten << " Noten geprueft");
    CHECK(noten > 0);
}

// =============================================================================
// Stufe 23b — Saitenwahl und Abdaempfen beim Planen (S-M2b, S-M3 a, S-A1 a)
// =============================================================================

namespace
{

const StringSet& gitarre()
{
    static const StringSet satz{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
    return satz;
}

/// Ein Muster aus Noten, gerichtet in einem Loop (120 BPM, vier Schritte je Schlag).
Pattern musterAus(std::vector<Note> noten, StringChoice wahl = StringChoice::PerSound)
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("M");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("gitarre");
    m.bars = 1;
    m.notes = std::move(noten);
    m.stringChoice = wahl;
    loop.pattern.push_back(m);
    loop.sanitize();
    return loop.pattern[0];
}

std::vector<int> saitenVon(const std::vector<Handle>& griffe)
{
    std::vector<int> s;
    for (const Handle& g : griffe) s.push_back(g.stringIndex);
    return s;
}

/// Eine Auskunft, die nur `gitarre` mit Saiten kennt.
InstrumentLookup nurGitarre()
{
    return [](const QString& name) { return name == QStringLiteral("gitarre") ? gitarre() : StringSet{}; };
}

}  // namespace

TEST_CASE("Loop Saiten 23b: der Name eines Tons traegt Saite und Ende — und zerlegt sich wieder")
{
    const ToneSpec ohne{QStringLiteral("piano"), 60, 500};
    CHECK(toneSound(ohne) == QStringLiteral("inst:piano:60:500"));  // wie bis Stufe 22
    CHECK(toneSound(ohne) == toneSound(QStringLiteral("piano"), 60, 500));
    const ToneSpec mit{QStringLiteral("C:/eigene/gitarre.lvinst"), 64, 250, 5, 1750};
    CHECK(toneSound(mit) == QStringLiteral("inst:C:/eigene/gitarre.lvinst:64:250:s5:e1750"));
    ToneSpec gelesen;
    REQUIRE(parseTone(toneSound(mit), gelesen));
    CHECK(gelesen == mit);
    REQUIRE(parseTone(toneSound(ohne), gelesen));
    CHECK(gelesen == ohne);
    // nur Saite, nur Ende
    REQUIRE(parseTone(QStringLiteral("inst:user:s3:40:100:s0"), gelesen));
    CHECK(gelesen == ToneSpec{QStringLiteral("user:s3"), 40, 100, 0, 0});
    REQUIRE(parseTone(QStringLiteral("inst:piano:60:500:e300"), gelesen));
    CHECK(gelesen == ToneSpec{QStringLiteral("piano"), 60, 500, -1, 300});
    // der alte Weg nimmt den neuen Namen auch — Saite und Ende fallen weg
    QString instrument;
    int hoehe = 0;
    int dauer = 0;
    REQUIRE(parseTone(toneSound(mit), instrument, hoehe, dauer));
    CHECK(instrument == mit.instrument);
    CHECK(hoehe == 64);
    CHECK(dauer == 250);
    // kaputt
    CHECK_FALSE(parseTone(QStringLiteral("inst:piano:60:500:sx"), gelesen));
    CHECK_FALSE(parseTone(QStringLiteral("kit:kick"), gelesen));
}

TEST_CASE("Loop Saiten 23b: Per chord — offene Akkorde, belegte Saiten, gesetzte Saiten, die Grenzen")
{
    CHECK(fretOn(gitarre(), 1, 47) == 2);
    CHECK(grabbableOn(gitarre(), 5, 64 + kFretsMax));
    CHECK_FALSE(grabbableOn(gitarre(), 5, 64 + kFretsMax + 1));
    CHECK_FALSE(grabbableOn(gitarre(), 0, 39));
    CHECK_FALSE(grabbableOn(gitarre(), 6, 64));

    // --- E-Dur offen: E2 B2 E3 G#3 B3 E4 — jede Saite einmal, Buende 0 2 2 1 0 0
    std::vector<Handle> griffe = gripNotes(musterAus({{0, 4, 40}, {0, 4, 47}, {0, 4, 52}, {0, 4, 56}, {0, 4, 59}, {0, 4, 64}}), gitarre());
    CHECK(saitenVon(griffe) == std::vector<int>{0, 1, 2, 3, 4, 5});
    std::vector<int> buende;
    for (const Handle& g : griffe)
    {
        CHECK(g.playable);
        buende.push_back(g.fret);
    }
    CHECK(buende == std::vector<int>{0, 2, 2, 1, 0, 0});
    // --- C-Dur offen: C3 E3 G3 C4 E4 — auf der A- bis zur hohen E-Saite, Buende 3 2 0 1 0
    griffe = gripNotes(musterAus({{0, 4, 48}, {0, 4, 52}, {0, 4, 55}, {0, 4, 60}, {0, 4, 64}}), gitarre());
    CHECK(saitenVon(griffe) == std::vector<int>{1, 2, 3, 4, 5});

    // --- eine gehaltene Note belegt ihre Saite: E4 offen klingt, F4 muss auf die H-Saite
    griffe = gripNotes(musterAus({{0, 4, 64}, {1, 1, 65}}), gitarre());
    CHECK(saitenVon(griffe) == std::vector<int>{5, 4});
    CHECK(griffe[1].fret == 6);
    // ist sie vorbei, ist die Saite wieder frei
    griffe = gripNotes(musterAus({{0, 1, 64}, {1, 1, 65}}), gitarre());
    CHECK(saitenVon(griffe) == std::vector<int>{5, 5});

    // --- eine gesetzte Saite gilt, solange sie greifbar ist (S-M2 a)
    Note gesetzt{0, 1, 64, 1.0, 3};  // E4 auf der G-Saite, Bund 9
    griffe = gripNotes(musterAus({gesetzt}), gitarre());
    CHECK(griffe[0] == Handle{3, 9, true});
    gesetzt.height = 30;  // auf keiner Saite greifbar: automatisch, und auch dort nicht
    griffe = gripNotes(musterAus({gesetzt}), gitarre());
    CHECK_FALSE(griffe[0].playable);
    CHECK(griffe[0].stringIndex == 0);  // die naechstbeste: die tiefe E-Saite
    CHECK(griffe[0].fret == 30 - 40);

    // --- mehr Noten zugleich als Saiten: eine Ukulele mit fuenf Toenen — vier gegriffen, einer nicht
    const StringSet ukulele{tuningTemplates()[4].openNote, 0, StringChoice::PerSound};
    griffe = gripNotes(musterAus({{0, 2, 60}, {0, 2, 64}, {0, 2, 67}, {0, 2, 69}, {0, 2, 72}}), ukulele);
    int greifbar = 0;
    std::vector<bool> benutzt(4, false);
    for (const Handle& g : griffe)
        if (g.playable)
        {
            ++greifbar;
            CHECK_FALSE(benutzt[static_cast<std::size_t>(g.stringIndex)]);  // verschiedene Saiten
            benutzt[static_cast<std::size_t>(g.stringIndex)] = true;
        }
    CHECK(greifbar == 4);

    // --- das Capo hebt jede leere Saite
    StringSet mitCapo = gitarre();
    mitCapo.capo = 2;
    griffe = gripNotes(musterAus({{0, 1, 42}}), mitCapo);  // F#2: die leere tiefe E-Saite mit Capo 2
    CHECK(griffe[0] == Handle{0, 0, true});
    griffe = gripNotes(musterAus({{0, 1, 41}}), mitCapo);  // F2 liegt darunter
    CHECK_FALSE(griffe[0].playable);

    // --- ohne Saiten: lauter leere Griffe
    griffe = gripNotes(musterAus({{0, 1, 60}}), StringSet{});
    CHECK(griffe == std::vector<Handle>{Handle{}});
}

TEST_CASE("Loop Saiten 23b: Follow hand bleibt in der Lage, Per chord nimmt die tiefste")
{
    // C#5 nur hoch greifbar (hohe E-Saite, Bund 9), dann F#4: Per chord nimmt die
    // tiefste Lage (hohe E-Saite, Bund 2), Follow hand die naechste zur Hand
    // (H-Saite, Bund 7 — G-Saite Bund 11 ist gleich nah, aber hoeher)
    const std::vector<Note> melodie = {{0, 1, 73}, {1, 1, 66}};
    std::vector<Handle> akkord = gripNotes(musterAus(melodie, StringChoice::PerSound), gitarre());
    CHECK(akkord[0] == Handle{5, 9, true});
    CHECK(akkord[1] == Handle{5, 2, true});
    std::vector<Handle> hand = gripNotes(musterAus(melodie, StringChoice::Hand), gitarre());
    CHECK(hand[0] == Handle{5, 9, true});
    CHECK(hand[1] == Handle{4, 7, true});
    // eine leere Saite dazwischen bewegt die Hand nicht
    hand = gripNotes(musterAus({{0, 1, 73}, {1, 1, 64}, {2, 1, 66}}, StringChoice::Hand), gitarre());
    CHECK(hand[1] == Handle{5, 0, true});
    CHECK(hand[2] == Handle{4, 7, true});
}

TEST_CASE("Loop Saiten 23b: die Toene je Vorkommen — das Ende an der naechsten Note derselben Saite")
{
    // zwei E4 auf der hohen E-Saite (gesetzt), 120 BPM, ein Schritt 125 ms, ein Takt 2000 ms
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Riff");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("gitarre");
    m.bars = 1;
    m.notes = {Note{0, 4, 64, 1.0, 5}, Note{2, 2, 64, 1.0, 5}, Note{8, 1, 40, 1.0}};
    loop.pattern.push_back(m);
    Channel kanal;
    kanal.clips.push_back(LoopClip{});
    kanal.clips[0].pattern = m.name;
    kanal.clips[0].repeats = 2;
    loop.channels.push_back(kanal);
    loop.sanitize();
    REQUIRE(loop.passMs() == 4000.0);

    const std::vector<ClipTones> toene = tonesInChannel(loop, 0, nurGitarre());
    REQUIRE(toene.size() == 1);
    REQUIRE(toene[0].size() == 2);  // zwei Wiederholungen
    // die erste E4 endet, wo die zweite anschlaegt (250 ms), die zweite an der ersten der
    // naechsten Wiederholung — nach der letzten an der ersten des naechsten Durchlaufs
    CHECK(toene[0][0][0] == ToneSpec{QStringLiteral("gitarre"), 64, 500, 5, 250});
    // seit Stufe 24b (S-W10 a, Wechselschlag): Schritt 2 ist „und" — ein Upstroke
    CHECK(toene[0][0][1] == ToneSpec{QStringLiteral("gitarre"), 64, 250, 5, 1750, Direction::Up});
    CHECK(toene[0][1][0] == toene[0][0][0]);
    CHECK(toene[0][1][1] == toene[0][0][1]);
    // die E2 allein auf ihrer Saite: sie endet am naechsten Anschlag, eine Wiederholung spaeter
    CHECK(toene[0][0][2] == ToneSpec{QStringLiteral("gitarre"), 40, 125, 0, 2000});

    // --- klangNamen und plane rechnen dasselbe
    const QStringList namen = loop.soundNames(nurGitarre());
    CHECK(namen == QStringList{QStringLiteral("inst:gitarre:64:500:s5:e250"), QStringLiteral("inst:gitarre:64:250:s5:u:e1750"),
                               QStringLiteral("inst:gitarre:40:125:s0:e2000")});
    const Procedure ablauf = plane(loop, 8000, nurGitarre());
    CHECK(ablauf.soundNames == namen);
    REQUIRE(ablauf.voices.size() == 3);
    for (const Voice& stimme : ablauf.voices)
    {
        CHECK(stimme.sound >= 0);
        CHECK(stimme.strikes.size() == 2);  // je Wiederholung einer
    }

    // --- ohne Auskunft, oder ein Instrument ohne Saiten: wie bis Stufe 22
    const QStringList alt{QStringLiteral("inst:gitarre:64:500"), QStringLiteral("inst:gitarre:64:250"),
                          QStringLiteral("inst:gitarre:40:125")};
    CHECK(loop.soundNames() == alt);
    CHECK(loop.soundNames([](const QString&) { return StringSet{}; }) == alt);
    CHECK(plane(loop, 8000).soundNames == alt);
    CHECK(tonesInChannel(loop, 0, {})[0].empty());
}

TEST_CASE("Loop Saiten 23b: ein Ton mit Ende ist dort still — vorher Bit fuer Bit derselbe")
{
    Instrument instrument;
    instrument.layers[0].oscillation = Oscillation::String;
    instrument.layers[0].releaseMs = 400.0;
    instrument.strings = gitarre();
    const int rate = 8000;
    const Sound frei = renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 0}, rate);
    CHECK(frei.data == renderTone(instrument, 64, 500, rate).data);  // ohne Ende wie bisher
    REQUIRE(frei.frames() > rate * 800 / 1000);

    const Sound gedaempft = renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 300}, rate);
    CHECK(gedaempft.frames() == rate * 300 / 1000);
    // bis zur Blende dieselben Werte, in der Blende leiser, am Ende fast still
    const std::int64_t blende = rate * kDampOutMs / 1000;
    const std::int64_t ab = gedaempft.frames() - blende;
    bool gleich = true;
    for (std::int64_t f = 0; f < 2 * ab; ++f)
        if (gedaempft.data[static_cast<std::size_t>(f)] != frei.data[static_cast<std::size_t>(f)]) gleich = false;
    CHECK(gleich);
    for (std::int64_t f = ab; f < gedaempft.frames(); ++f)
        CHECK(std::abs(gedaempft.data[static_cast<std::size_t>(2 * f)]) <=
              std::abs(frei.data[static_cast<std::size_t>(2 * f)]) + 1e-9f);
    CHECK(std::abs(gedaempft.data[gedaempft.data.size() - 2]) <= std::abs(frei.data[gedaempft.data.size() - 2]) / 4.0f + 1e-9f);
    // ein Ende hinter dem Ausklang aendert nichts
    CHECK(renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 60000}, rate).data == frei.data);
}

TEST_CASE("Loop Saiten 23b: ein mitgelieferter Loop ohne Saiteninstrument plant mit der Auskunft genau wie ohne")
{
    // ein Loop, dessen Instrumente keine Saiten tragen: die Auskunft aendert nichts — dieselben Namen,
    // dieselben Stimmen, dieselben Schlaege. Seit 23g spielen einige Gitarren und Baesse (kMitSaiten):
    // dort tragen die Namen der Toene ihre Saite. Seit S157 (31d-8) spielt grand_piano_demo den Fluegel: die
    // Planung erfaehrt den Hammer ueber die Auskunft (HT5 a), die Namen tragen die Anschlagstufe `:a<stufe>`
    const InstrumentLookup saiten = instrumentInfo();
    const QStringList loops = mitgelieferteLoops();
    REQUIRE(loops.size() >= 38);
    int ohneSaiten = 0;
    int mitSaiten = 0;
    int mitHammer = 0;
    for (const QString& pfad : loops)
    {
        CAPTURE(pfad.toStdString());
        Loop loop;
        REQUIRE(loadLoop(pfad, loop));
        bool spieltHammer = false;
        bool leiser = false;  // S281 (TE1 a): eine Note unter Stufe 0 — nur sie traegt `:a` im Namen
        for (const Pattern& m : loop.pattern)
            if (m.art == PatternKind::Instrument && saiten(m.instrument).velocityLevelInName)
            {
                spieltHammer = true;
                for (const Note& n : m.notes)
                    if (velocityLevelOfNote(n, true) < 0) leiser = true;
            }
        if (spieltHammer)
        {
            ++mitHammer;
            bool traegtStufe = false;
            for (const QString& name : loop.soundNames(saiten))
            {
                // zerlegt, nicht gesucht (S297): `inst:alphorn` traegt „:a“ schon im Namen des Instruments; in einer Kette
                // geblasener Noten (34m-10h-3) steht die Stufe einer gebundenen Note an ihrem Wechsel
                ToneSpec ton;
                if (!parseTone(name, ton)) continue;
                if (ton.velocityLevel < 0) traegtStufe = true;
                for (const ToneChange& w : ton.contour)
                    if (w.velocityLevel.value_or(0) < 0) traegtStufe = true;
            }
            CHECK(traegtStufe == leiser);
            continue;
        }
        bool spieltSaiten = false;
        for (const Pattern& m : loop.pattern)
            if (m.art == PatternKind::Instrument && saiten(m.instrument).strings.isStringInstrument()) spieltSaiten = true;
        if (spieltSaiten)
        {
            ++mitSaiten;
            bool traegtSaite = false;
            for (const QString& name : loop.soundNames(saiten))
                if (name.contains(QStringLiteral(":s"))) traegtSaite = true;
            CHECK(traegtSaite);
            continue;
        }
        ++ohneSaiten;
        CHECK(loop.soundNames(saiten) == loop.soundNames());
        const Procedure mit = plane(loop, 44100, saiten);
        const Procedure ohne = plane(loop, 44100);
        CHECK(mit.soundNames == ohne.soundNames);
        REQUIRE(mit.voices.size() == ohne.voices.size());
        bool gleich = true;
        for (std::size_t i = 0; i < mit.voices.size(); ++i)
        {
            const Voice& a = mit.voices[i];
            const Voice& b = ohne.voices[i];
            if (a.sound != b.sound || a.strikes.size() != b.strikes.size()) gleich = false;
            for (std::size_t k = 0; gleich && k < a.strikes.size(); ++k)
                if (a.strikes[k].frame != b.strikes[k].frame || a.strikes[k].left != b.strikes[k].left ||
                    a.strikes[k].right != b.strikes[k].right || a.strikes[k].bus != b.strikes[k].bus)
                    gleich = false;
        }
        CHECK(gleich);
    }
    MESSAGE(ohneSaiten << " Loops ohne Saiteninstrument wie ohne Auskunft, " << mitSaiten << " mit Saiten, " << mitHammer
                       << " mit Hammer");
    CHECK(ohneSaiten > 0);
    CHECK(mitSaiten > 0);
    CHECK(mitHammer > 0);
}
