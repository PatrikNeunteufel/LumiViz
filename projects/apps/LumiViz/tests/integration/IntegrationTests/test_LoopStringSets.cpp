/**
 ****************************************************************************************
 * @file   test_LoopStringSets.cpp
 * @brief  String instruments, stage 23a: the model: the strings on the instrument, the
 *         string of a note, String choice on the pattern; `.lvinst` version 10, `.lvloop`
 *         version 8 (docs/audio/Saiten_Konzept.md; decisions Patrik S132: S-M1 a,
 *         S-M2 a, S-M2b, S-M2c a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Model and files only: without sound, without a window, without a Qt application. Which string
 * a note without its own gets is only computed in stage 23b. The evidence of the stage: every
 * bundled `.lvinst` and every bundled loop reads as before, without
 * strings, and writes back to the same model.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"  // velocityLevelOfNote (TE1 a)
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"

#include "LoopWithoutEngine.hpp"  // repoRoot, bundledLoops

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <vector>

using namespace lumi::loop;

namespace
{

using looptest::bundledLoops;
using looptest::repoRoot;

/// A loop with an instrument pattern and a clip of it.
Loop guitarLoop()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Riff");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("guitar");
    m.bars = 1;
    m.notes = {Note{0, 4, 40, 1.0, 0}, Note{0, 4, 47, 0.8, 1}, Note{4, 2, 52, 0.9}, Note{8, 2, 64, 1.0, 5}};
    m.stringChoice = StringChoice::Hand;
    loop.pattern.push_back(m);
    Channel channel;
    channel.name = QStringLiteral("Guitar");
    channel.clips.push_back(LoopClip{});
    channel.clips[0].pattern = m.name;
    loop.channels.push_back(channel);
    loop.sanitize();
    return loop;
}

QJsonArray notesIn(const QJsonObject& root)
{
    return root.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("notes")).toArray();
}

}  // namespace

TEST_CASE("Loop strings: the string set — limits; templates; the rule as a name")
{
    StringSet none;
    CHECK_FALSE(none.isStringInstrument());
    CHECK(none.count() == 0);
    CHECK(templateOf(none) == nullptr);
    CHECK(none.choice == StringChoice::PerSound);  // Standard Per chord (S-M2c a)

    // --- the templates of the Tuning selection (S-U1 a), in this order
    const std::vector<TuningTemplate>& templates = tuningTemplates();
    REQUIRE(templates.size() == 6);
    QStringList title;
    for (const TuningTemplate& v : templates) title << QString::fromLatin1(v.title);
    CHECK(title == QStringList{QStringLiteral("Guitar standard"), QStringLiteral("Drop D"), QStringLiteral("Bass 4"),
                               QStringLiteral("Bass 5"), QStringLiteral("Ukulele"), QStringLiteral("Violin")});
    for (const TuningTemplate& v : templates)
    {
        CAPTURE(v.title);
        CHECK(!v.openNote.empty());
        CHECK(static_cast<int>(v.openNote.size()) <= kStringsMax);
    }
    // the tones as names, so that a typo in the numbers stands out
    const auto names = [](const std::vector<int>& tones) {
        QStringList n;
        for (const int tone : tones) n << toneName(tone);
        return n.join(QLatin1Char(' '));
    };
    CHECK(names(templates[0].openNote) == QStringLiteral("E2 A2 D3 G3 B3 E4"));
    CHECK(names(templates[1].openNote) == QStringLiteral("D2 A2 D3 G3 B3 E4"));
    CHECK(names(templates[2].openNote) == QStringLiteral("E1 A1 D2 G2"));
    CHECK(names(templates[3].openNote) == QStringLiteral("B0 E1 A1 D2 G2"));
    CHECK(names(templates[4].openNote) == QStringLiteral("G4 C4 E4 A4"));  // the G string is high
    CHECK(names(templates[5].openNote) == QStringLiteral("G3 D4 A4 E5"));
    // the scale lengths (S-U3 a, S-K7 a; Saiten_Konzept §6b)
    std::vector<double> scaleLengths;
    for (const TuningTemplate& v : templates) scaleLengths.push_back(v.scaleLengthMm);
    CHECK(scaleLengths == std::vector<double>{648.0, 648.0, 864.0, 864.0, 381.0, 327.0});

    // --- the template follows from the tones, the capo does not count
    StringSet guitar{templates[0].openNote, 3, StringChoice::PerSound};
    REQUIRE(templateOf(guitar) != nullptr);
    CHECK(QString::fromLatin1(templateOf(guitar)->key) == QStringLiteral("guitar"));
    guitar.openNote[0] = 38;
    REQUIRE(templateOf(guitar) != nullptr);
    CHECK(QString::fromLatin1(templateOf(guitar)->key) == QStringLiteral("dropD"));
    guitar.openNote[1] = 44;  // a tuning of its own: Custom
    CHECK(templateOf(guitar) == nullptr);

    // --- limits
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

    // --- the rule as a name in the file
    CHECK(stringChoiceName(StringChoice::PerSound) == QLatin1String("perChord"));
    CHECK(stringChoiceName(StringChoice::Hand) == QLatin1String("followHand"));
    CHECK(stringChoiceFromName(QStringLiteral("followHand")) == StringChoice::Hand);
    CHECK(stringChoiceFromName(QStringLiteral("perChord")) == StringChoice::PerSound);
    CHECK(stringChoiceFromName(QString()) == StringChoice::PerSound);
    CHECK(stringChoiceFromName(QStringLiteral("strum")) == StringChoice::PerSound);
}

TEST_CASE("Loop strings: .lvinst version 10 — the block strings; there and back; an older file")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument instrument;
    instrument.title = QStringLiteral("Twelve");
    instrument.layers[0].oscillation = Oscillation::String;
    instrument.strings = StringSet{tuningTemplates()[0].openNote, 2, StringChoice::Hand};

    const QJsonObject json = asJson(instrument);
    CHECK(kInstrumentFormatVersion >= 10);  // the strings exist since version 10; the latest one is written (S134: 11)
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonObject strings = json.value(QStringLiteral("strings")).toObject();
    CHECK(strings.value(QStringLiteral("open")).toArray() == QJsonArray{40, 45, 50, 55, 59, 64});
    CHECK(strings.value(QStringLiteral("capo")).toInt() == 2);
    CHECK(strings.value(QStringLiteral("stringChoice")).toString() == QStringLiteral("followHand"));

    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == instrument);
    const QString filePath = folder.filePath(QStringLiteral("twelve.lvinst"));
    REQUIRE(saveInstrument(instrument, filePath));
    Instrument fromFile;
    REQUIRE(loadInstrument(filePath, fromFile));
    fromFile.name = instrument.name;
    CHECK(fromFile == instrument);

    // --- without strings the file carries no block
    Instrument piano;
    const QJsonObject without = asJson(piano);
    CHECK_FALSE(without.contains(QStringLiteral("strings")));
    REQUIRE(fromJson(without, loaded));
    CHECK_FALSE(loaded.strings.isStringInstrument());

    // --- a file of version 9 has no strings; a block in it counts all the same (sanitized)
    QJsonObject old = json;
    old[QStringLiteral("version")] = 9;
    old.remove(QStringLiteral("strings"));
    REQUIRE(fromJson(old, loaded));
    CHECK(loaded.strings == StringSet{});
    QJsonObject wild = json;
    wild[QStringLiteral("strings")] =
        QJsonObject{{QStringLiteral("open"), QJsonArray{40, QStringLiteral("x"), 300}}, {QStringLiteral("capo"), 99}};
    REQUIRE(fromJson(wild, loaded));
    CHECK(loaded.strings.openNote == std::vector<int>{40, 127});  // what is not a number is dropped
    CHECK(loaded.strings.capo == kCapoMax);
    CHECK(loaded.strings.choice == StringChoice::PerSound);  // missing: Per chord

    // --- the program does not read a version from tomorrow
    QJsonObject tomorrow = json;
    tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool tooNew = false;
    CHECK_FALSE(fromJson(tomorrow, loaded, &tooNew));
    CHECK(tooNew);
}

TEST_CASE("Loop strings: .lvloop version 8 — the string of a note and String choice on the pattern")
{
    const Loop loop = guitarLoop();
    const QJsonObject json = asJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // since version 8; the latest one is
                                                                                 // written (S134: 9, S136: 10, S139: 11,
                                                                                 // S140: 12, S144: 13)

    // --- the string is the fifth value, only when the note carries one
    const QJsonArray notes = notesIn(json);
    REQUIRE(notes.size() == 4);
    CHECK(notes.at(0).toArray() == QJsonArray{0, 4, 40, 1.0, 0});
    CHECK(notes.at(1).toArray() == QJsonArray{0, 4, 47, 0.8, 1});
    CHECK(notes.at(2).toArray().size() == 4);  // automatic: no string
    CHECK(notes.at(3).toArray().at(4).toInt() == 5);
    const QJsonObject pattern = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
    CHECK(pattern.value(QStringLiteral("stringChoice")).toString() == QStringLiteral("followHand"));

    Loop loaded;
    QStringList report;
    REQUIRE(fromJson(json, loaded, {}, &report));
    CHECK(report.isEmpty());
    CHECK(loaded == loop);
    CHECK(loaded.pattern[0].notes[2].stringIndex == -1);
    CHECK(loaded.pattern[0].stringChoice == StringChoice::Hand);

    // --- Per chord is the default and is not in the file
    Loop perChord = loop;
    perChord.pattern[0].stringChoice = StringChoice::PerSound;
    const QJsonObject without = asJson(perChord);
    CHECK_FALSE(without.value(QStringLiteral("patterns")).toArray().at(0).toObject().contains(QStringLiteral("stringChoice")));
    REQUIRE(fromJson(without, loaded));
    CHECK(loaded.pattern[0].stringChoice == StringChoice::PerSound);

    // --- a file of version 7: four values per note, no rule; everything automatic, Per chord
    QJsonObject old = without;
    old[QStringLiteral("version")] = 7;
    QJsonObject oldPattern = old.value(QStringLiteral("patterns")).toArray().at(0).toObject();
    QJsonArray four;
    for (const QJsonValue& n : notesIn(without))
    {
        QJsonArray row = n.toArray();
        while (row.size() > 4) row.removeLast();
        four.append(row);
    }
    oldPattern[QStringLiteral("notes")] = four;
    old[QStringLiteral("patterns")] = QJsonArray{oldPattern};
    REQUIRE(fromJson(old, loaded, {}, &report));
    CHECK(report.isEmpty());
    for (const Note& note : loaded.pattern[0].notes) CHECK(note.stringIndex == -1);

    // --- limits: a string outside counts as none; a drum kit has no rule
    Loop wild = loop;
    wild.pattern[0].notes[0].stringIndex = kStringsMax;
    wild.pattern[0].notes[1].stringIndex = -7;
    wild.pattern[0].stringChoice = static_cast<StringChoice>(5);
    wild.sanitize();
    CHECK(wild.pattern[0].notes[0].stringIndex == -1);
    CHECK(wild.pattern[0].notes[1].stringIndex == -1);
    CHECK(wild.pattern[0].stringChoice == StringChoice::PerSound);
    Loop drum = loop;
    drum.pattern[0].kind = PatternKind::Drumkit;
    drum.sanitize();
    CHECK(drum.pattern[0].stringChoice == StringChoice::PerSound);
    CHECK(drum.pattern[0].notes.empty());

    // --- as a file
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString filePath = folder.filePath(QStringLiteral("riff.lvloop"));
    REQUIRE(saveLoop(loop, filePath));
    Loop fromFile;
    REQUIRE(loadLoop(filePath, fromFile));
    CHECK(fromFile == loop);
}

namespace
{
/// The bundled instruments with a tuning since stage 23g (S133, S-G1 a; `asset/loop/make_string_instruments.py`; the
/// clavinet has none: one string per key).
const QStringList kWithStrings = {QStringLiteral("guitar.lvinst"),       QStringLiteral("nylon_guitar.lvinst"),
                                QStringLiteral("clean_guitar.lvinst"), QStringLiteral("muted_guitar.lvinst"),
                                QStringLiteral("overdrive_guitar.lvinst"), QStringLiteral("upright_bass.lvinst"),
                                QStringLiteral("slap_bass.lvinst"),
                                // new (S-G3 a)
                                QStringLiteral("jazz_guitar.lvinst"),  QStringLiteral("finger_bass.lvinst"),
                                QStringLiteral("ukulele.lvinst"),      QStringLiteral("drop_d_guitar.lvinst"),
                                QStringLiteral("pizzicato_violin.lvinst"), QStringLiteral("piezo_guitar.lvinst"),
                                // 34k-9 (S243): the string set from the core pluckedString (34k-8e; the file carries capo,
                                // string choice, strum)
                                QStringLiteral("classical_guitar.lvinst"), QStringLiteral("lute.lvinst"), QStringLiteral("oud.lvinst"),
                                QStringLiteral("classical_guitar_6d.lvinst")};  // S262 (GS-4-1 a); violin, viola, cello (36-10b) carry
                                                                              // none: bowed strings have no frets (36-8e)
}  // namespace

TEST_CASE("Loop strings: every bundled file reads and writes the same — strings only those from 23g")
{
    // --- instruments: up to stage 23g none carried strings, since 23g exactly the seven in kWithStrings
    const QDir instruments(repoRoot().filePath(QStringLiteral("asset/loop/instruments")));
    const QStringList files = instruments.entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE(files.size() >= 93);
    for (const QString& file : files)
    {
        CAPTURE(file.toStdString());
        Instrument instrument;
        REQUIRE(loadInstrument(instruments.filePath(file), instrument));
        const bool target = kWithStrings.contains(file);
        CHECK(instrument.strings.isStringInstrument() == target);
        CHECK(asJson(instrument).contains(QStringLiteral("strings")) == target);
        Instrument again;
        again.name = instrument.name;
        REQUIRE(fromJson(asJson(instrument), again));
        CHECK(again == instrument);
    }

    // --- loops: no note carries a string, no pattern a rule, except tapping_demo
    // (S136, S-W22 a): the run lies entirely on the high E string on purpose; and tabs_demo
    // (S138, 26h): chord diagrams and the lead line set their strings (S-M2 a, S-T5 a)
    const QStringList loops = bundledLoops();
    REQUIRE(loops.size() >= 40);
    int notes = 0;
    for (const QString& filePath : loops)
    {
        CAPTURE(filePath.toStdString());
        Loop loop;
        REQUIRE(loadLoop(filePath, loop));
        const QString name = QFileInfo(filePath).fileName();
        const bool tapping = name == QStringLiteral("tapping_demo.lvloop");
        const bool tabs = name == QStringLiteral("tabs_demo.lvloop");
        // 34k-10 (S244, ZL1 a): the articulations of guitar, lute, oud lie on one string, the example of the family
        // sets tabs for lute, guitar, oud
        const bool nuancesWithStrings = filePath.contains(QStringLiteral("/modelled_instruments/")) &&
                                      (name == QStringLiteral("classical_guitar.lvloop") || name == QStringLiteral("lute.lvloop") ||
                                       name == QStringLiteral("oud.lvloop") ||
                                       name == QStringLiteral("classical_guitar_melody_demo.lvloop"));  // S260
        const bool pluckDemo = name == QStringLiteral("plucked_strings_demo.lvloop");
        // S262 (GS-4, CA1 a): the Capricho sets the string where the edition names it or the barre fixes it, otherwise not
        const bool capricho = name == QStringLiteral("capricho_arabe_demo.lvloop");
        for (const Pattern& m : loop.pattern)
        {
            CHECK(m.stringChoice == StringChoice::PerSound);
            const bool highE = tapping && m.name == QStringLiteral("Tapping");
            const bool isSet = (tabs && (m.name == QStringLiteral("Rhythm") || m.name == QStringLiteral("Lead"))) ||
                                 (nuancesWithStrings && m.name == QStringLiteral("Techniques")) ||
                                 (pluckDemo && (m.name == QStringLiteral("Lute") || m.name == QStringLiteral("Guitar") ||
                                               m.name == QStringLiteral("Oud")));
            for (const Note& note : m.notes)
            {
                if (capricho)
                    CHECK(note.stringIndex >= -1);
                else if (isSet)
                    CHECK(note.stringIndex >= 0);
                else
                    CHECK(note.stringIndex == (highE ? 5 : -1));
                ++notes;
            }
        }
        const QString basis = QFileInfo(filePath).absolutePath();
        Loop again;
        REQUIRE(fromJson(asJson(loop, basis), again, basis));
        CHECK(again == loop);
    }
    MESSAGE(files.size() << " instruments, " << loops.size() << " loops with " << notes << " notes checked");
    CHECK(notes > 0);
}

// =============================================================================
// Stage 23b: string choice and damping when planning (S-M2b, S-M3 a, S-A1 a)
// =============================================================================

namespace
{

const StringSet& guitar()
{
    static const StringSet set{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
    return set;
}

/// A pattern made of notes, sanitized in a loop (120 BPM, four steps per beat).
Pattern patternFrom(std::vector<Note> notes, StringChoice choice = StringChoice::PerSound)
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("M");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("gitarre");
    m.bars = 1;
    m.notes = std::move(notes);
    m.stringChoice = choice;
    loop.pattern.push_back(m);
    loop.sanitize();
    return loop.pattern[0];
}

std::vector<int> stringsOf(const std::vector<Handle>& grips)
{
    std::vector<int> s;
    for (const Handle& g : grips) s.push_back(g.stringIndex);
    return s;
}

/// An info that knows only `guitar` with strings.
InstrumentLookup guitarOnly()
{
    return [](const QString& name) { return name == QStringLiteral("gitarre") ? guitar() : StringSet{}; };
}

}  // namespace

TEST_CASE("Loop strings 23b: the name of a tone carries string and end — and can be parsed again")
{
    const ToneSpec without{QStringLiteral("piano"), 60, 500};
    CHECK(toneSound(without) == QStringLiteral("inst:piano:60:500"));  // as up to stage 22
    CHECK(toneSound(without) == toneSound(QStringLiteral("piano"), 60, 500));
    const ToneSpec with{QStringLiteral("C:/eigene/gitarre.lvinst"), 64, 250, 5, 1750};
    CHECK(toneSound(with) == QStringLiteral("inst:C:/eigene/gitarre.lvinst:64:250:s5:e1750"));
    ToneSpec loaded;
    REQUIRE(parseTone(toneSound(with), loaded));
    CHECK(loaded == with);
    REQUIRE(parseTone(toneSound(without), loaded));
    CHECK(loaded == without);
    // string only, end only
    REQUIRE(parseTone(QStringLiteral("inst:user:s3:40:100:s0"), loaded));
    CHECK(loaded == ToneSpec{QStringLiteral("user:s3"), 40, 100, 0, 0});
    REQUIRE(parseTone(QStringLiteral("inst:piano:60:500:e300"), loaded));
    CHECK(loaded == ToneSpec{QStringLiteral("piano"), 60, 500, -1, 300});
    // the old path takes the new name too; string and end are dropped
    QString instrument;
    int height = 0;
    int duration = 0;
    REQUIRE(parseTone(toneSound(with), instrument, height, duration));
    CHECK(instrument == with.instrument);
    CHECK(height == 64);
    CHECK(duration == 250);
    // broken
    CHECK_FALSE(parseTone(QStringLiteral("inst:piano:60:500:sx"), loaded));
    CHECK_FALSE(parseTone(QStringLiteral("kit:kick"), loaded));
}

TEST_CASE("Loop strings 23b: Per chord — open chords; occupied strings; set strings; the limits")
{
    CHECK(fretOn(guitar(), 1, 47) == 2);
    CHECK(grabbableOn(guitar(), 5, 64 + kFretsMax));
    CHECK_FALSE(grabbableOn(guitar(), 5, 64 + kFretsMax + 1));
    CHECK_FALSE(grabbableOn(guitar(), 0, 39));
    CHECK_FALSE(grabbableOn(guitar(), 6, 64));

    // --- E major open: E2 B2 E3 G#3 B3 E4: each string once, frets 0 2 2 1 0 0
    std::vector<Handle> grips = gripNotes(patternFrom({{0, 4, 40}, {0, 4, 47}, {0, 4, 52}, {0, 4, 56}, {0, 4, 59}, {0, 4, 64}}), guitar());
    CHECK(stringsOf(grips) == std::vector<int>{0, 1, 2, 3, 4, 5});
    std::vector<int> frets;
    for (const Handle& g : grips)
    {
        CHECK(g.playable);
        frets.push_back(g.fret);
    }
    CHECK(frets == std::vector<int>{0, 2, 2, 1, 0, 0});
    // --- C major open: C3 E3 G3 C4 E4: on the A to the high E string, frets 3 2 0 1 0
    grips = gripNotes(patternFrom({{0, 4, 48}, {0, 4, 52}, {0, 4, 55}, {0, 4, 60}, {0, 4, 64}}), guitar());
    CHECK(stringsOf(grips) == std::vector<int>{1, 2, 3, 4, 5});

    // --- a held note occupies its string: E4 sounds open, F4 has to go to the B string
    grips = gripNotes(patternFrom({{0, 4, 64}, {1, 1, 65}}), guitar());
    CHECK(stringsOf(grips) == std::vector<int>{5, 4});
    CHECK(grips[1].fret == 6);
    // once it is over, the string is free again
    grips = gripNotes(patternFrom({{0, 1, 64}, {1, 1, 65}}), guitar());
    CHECK(stringsOf(grips) == std::vector<int>{5, 5});

    // --- a set string counts as long as it is reachable (S-M2 a)
    Note isSet{0, 1, 64, 1.0, 3};  // E4 on the G string, fret 9
    grips = gripNotes(patternFrom({isSet}), guitar());
    CHECK(grips[0] == Handle{3, 9, true});
    isSet.height = 30;  // reachable on no string: automatic, and not there either
    grips = gripNotes(patternFrom({isSet}), guitar());
    CHECK_FALSE(grips[0].playable);
    CHECK(grips[0].stringIndex == 0);  // the next best: the low E string
    CHECK(grips[0].fret == 30 - 40);

    // --- more simultaneous notes than strings: a ukulele with five tones: four fretted, one not
    const StringSet ukulele{tuningTemplates()[4].openNote, 0, StringChoice::PerSound};
    grips = gripNotes(patternFrom({{0, 2, 60}, {0, 2, 64}, {0, 2, 67}, {0, 2, 69}, {0, 2, 72}}), ukulele);
    int playable = 0;
    std::vector<bool> used(4, false);
    for (const Handle& g : grips)
        if (g.playable)
        {
            ++playable;
            CHECK_FALSE(used[static_cast<std::size_t>(g.stringIndex)]);  // different strings
            used[static_cast<std::size_t>(g.stringIndex)] = true;
        }
    CHECK(playable == 4);

    // --- the capo raises every open string
    StringSet withCapo = guitar();
    withCapo.capo = 2;
    grips = gripNotes(patternFrom({{0, 1, 42}}), withCapo);  // F#2: the open low E string with capo 2
    CHECK(grips[0] == Handle{0, 0, true});
    grips = gripNotes(patternFrom({{0, 1, 41}}), withCapo);  // F2 lies below that
    CHECK_FALSE(grips[0].playable);

    // --- without strings: nothing but empty grips
    grips = gripNotes(patternFrom({{0, 1, 60}}), StringSet{});
    CHECK(grips == std::vector<Handle>{Handle{}});
}

TEST_CASE("Loop strings 23b: Follow hand stays in position and Per chord takes the lowest")
{
    // C#5 only reachable high up (high E string, fret 9), then F#4: Per chord takes the
    // lowest hand position (high E string, fret 2), Follow hand the one nearest to the hand
    // (B string, fret 7; G string fret 11 is equally near, but higher)
    const std::vector<Note> melody = {{0, 1, 73}, {1, 1, 66}};
    std::vector<Handle> chord = gripNotes(patternFrom(melody, StringChoice::PerSound), guitar());
    CHECK(chord[0] == Handle{5, 9, true});
    CHECK(chord[1] == Handle{5, 2, true});
    std::vector<Handle> hand = gripNotes(patternFrom(melody, StringChoice::Hand), guitar());
    CHECK(hand[0] == Handle{5, 9, true});
    CHECK(hand[1] == Handle{4, 7, true});
    // an open string in between does not move the hand
    hand = gripNotes(patternFrom({{0, 1, 73}, {1, 1, 64}, {2, 1, 66}}, StringChoice::Hand), guitar());
    CHECK(hand[1] == Handle{5, 0, true});
    CHECK(hand[2] == Handle{4, 7, true});
}

TEST_CASE("Loop strings 23b: the tones per occurrence — the end at the next note of the same string")
{
    // two E4 on the high E string (set), 120 BPM, a step 125 ms, a bar 2000 ms
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("Riff");
    m.kind = PatternKind::Instrument;
    m.instrument = QStringLiteral("gitarre");
    m.bars = 1;
    m.notes = {Note{0, 4, 64, 1.0, 5}, Note{2, 2, 64, 1.0, 5}, Note{8, 1, 40, 1.0}};
    loop.pattern.push_back(m);
    Channel channel;
    channel.clips.push_back(LoopClip{});
    channel.clips[0].pattern = m.name;
    channel.clips[0].repeats = 2;
    loop.channels.push_back(channel);
    loop.sanitize();
    REQUIRE(loop.passMs() == 4000.0);

    const std::vector<ClipTones> tones = tonesInChannel(loop, 0, guitarOnly());
    REQUIRE(tones.size() == 1);
    REQUIRE(tones[0].size() == 2);  // two repeats
    // the first E4 ends where the second is struck (250 ms), the second at the first one of the
    // next repeat; after the last repeat at the first one of the next pass
    CHECK(tones[0][0][0] == ToneSpec{QStringLiteral("gitarre"), 64, 500, 5, 250});
    // since stage 24b (S-W10 a, alternate picking): step 2 is an "and": an upstroke
    CHECK(tones[0][0][1] == ToneSpec{QStringLiteral("gitarre"), 64, 250, 5, 1750, Direction::Up});
    CHECK(tones[0][1][0] == tones[0][0][0]);
    CHECK(tones[0][1][1] == tones[0][0][1]);
    // the E2 alone on its string: it ends at the next stroke, one repeat later
    CHECK(tones[0][0][2] == ToneSpec{QStringLiteral("gitarre"), 40, 125, 0, 2000});

    // --- soundNames and plane compute the same
    const QStringList names = loop.soundNames(guitarOnly());
    CHECK(names == QStringList{QStringLiteral("inst:gitarre:64:500:s5:e250"), QStringLiteral("inst:gitarre:64:250:s5:u:e1750"),
                               QStringLiteral("inst:gitarre:40:125:s0:e2000")});
    const Procedure procedure = plane(loop, 8000, guitarOnly());
    CHECK(procedure.soundNames == names);
    REQUIRE(procedure.voices.size() == 3);
    for (const Voice& voice : procedure.voices)
    {
        CHECK(voice.sound >= 0);
        CHECK(voice.strikes.size() == 2);  // one per repeat
    }

    // --- without the info, or an instrument without strings: as up to stage 22
    const QStringList old{QStringLiteral("inst:gitarre:64:500"), QStringLiteral("inst:gitarre:64:250"),
                          QStringLiteral("inst:gitarre:40:125")};
    CHECK(loop.soundNames() == old);
    CHECK(loop.soundNames([](const QString&) { return StringSet{}; }) == old);
    CHECK(plane(loop, 8000).soundNames == old);
    CHECK(tonesInChannel(loop, 0, {})[0].empty());
}

TEST_CASE("Loop strings 23b: a tone with an end is silent there — before it the same bit for bit")
{
    Instrument instrument;
    instrument.layers[0].oscillation = Oscillation::String;
    instrument.layers[0].releaseMs = 400.0;
    instrument.strings = guitar();
    const int rate = 8000;
    const Sound free = renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 0}, rate);
    CHECK(free.data == renderTone(instrument, 64, 500, rate).data);  // without an end, as before
    REQUIRE(free.frames() > rate * 800 / 1000);

    const Sound damped = renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 300}, rate);
    CHECK(damped.frames() == rate * 300 / 1000);
    // the same values up to the fade, softer in the fade, almost silent at the end
    const std::int64_t fade = rate * kDampOutMs / 1000;
    const std::int64_t from = damped.frames() - fade;
    bool same = true;
    for (std::int64_t f = 0; f < 2 * from; ++f)
        if (damped.data[static_cast<std::size_t>(f)] != free.data[static_cast<std::size_t>(f)]) same = false;
    CHECK(same);
    for (std::int64_t f = from; f < damped.frames(); ++f)
        CHECK(std::abs(damped.data[static_cast<std::size_t>(2 * f)]) <=
              std::abs(free.data[static_cast<std::size_t>(2 * f)]) + 1e-9f);
    CHECK(std::abs(damped.data[damped.data.size() - 2]) <= std::abs(free.data[damped.data.size() - 2]) / 4.0f + 1e-9f);
    // an end behind the release tail changes nothing
    CHECK(renderTone(instrument, ToneSpec{QString(), 64, 500, 5, 60000}, rate).data == free.data);
}

TEST_CASE("Loop strings 23b: a bundled loop without a string instrument plans with the info exactly as without")
{
    // a loop whose instruments carry no strings: the info changes nothing: the same names,
    // the same voices, the same beats. Since 23g some guitars and basses play (kWithStrings):
    // there the names of the tones carry their string. Since S157 (31d-8) grand_piano_demo plays the grand piano: the
    // planning learns of the hammer through the info (HT5 a), the names carry the velocity level `:a<velocityLevel>`
    const InstrumentLookup strings = instrumentInfo();
    const QStringList loops = bundledLoops();
    REQUIRE(loops.size() >= 38);
    int withoutStrings = 0;
    int withStrings = 0;
    int withHammer = 0;
    for (const QString& filePath : loops)
    {
        CAPTURE(filePath.toStdString());
        Loop loop;
        REQUIRE(loadLoop(filePath, loop));
        bool playsHammer = false;
        bool softer = false;  // S281 (TE1 a): a note below level 0; only that one carries `:a` in the name
        for (const Pattern& m : loop.pattern)
            if (m.kind == PatternKind::Instrument && strings(m.instrument).velocityLevelInName)
            {
                playsHammer = true;
                for (const Note& n : m.notes)
                    if (velocityLevelOfNote(n, true) < 0) softer = true;
            }
        if (playsHammer)
        {
            ++withHammer;
            bool carriesVelocityLevel = false;
            for (const QString& name : loop.soundNames(strings))
            {
                // split, not searched (S297): `inst:alphorn` already has ":a" in the name of the instrument; in a chain of
                // blown notes (34m-10h-3) the level of a slurred note is at its change
                ToneSpec tone;
                if (!parseTone(name, tone)) continue;
                if (tone.velocityLevel < 0) carriesVelocityLevel = true;
                for (const ToneChange& w : tone.contour)
                    if (w.velocityLevel.value_or(0) < 0) carriesVelocityLevel = true;
            }
            CHECK(carriesVelocityLevel == softer);
            continue;
        }
        bool playsStrings = false;
        for (const Pattern& m : loop.pattern)
            if (m.kind == PatternKind::Instrument && strings(m.instrument).strings.isStringInstrument()) playsStrings = true;
        if (playsStrings)
        {
            ++withStrings;
            bool carriesString = false;
            for (const QString& name : loop.soundNames(strings))
                if (name.contains(QStringLiteral(":s"))) carriesString = true;
            CHECK(carriesString);
            continue;
        }
        ++withoutStrings;
        CHECK(loop.soundNames(strings) == loop.soundNames());
        const Procedure with = plane(loop, 44100, strings);
        const Procedure without = plane(loop, 44100);
        CHECK(with.soundNames == without.soundNames);
        REQUIRE(with.voices.size() == without.voices.size());
        bool same = true;
        for (std::size_t i = 0; i < with.voices.size(); ++i)
        {
            const Voice& a = with.voices[i];
            const Voice& b = without.voices[i];
            if (a.sound != b.sound || a.strikes.size() != b.strikes.size()) same = false;
            for (std::size_t k = 0; same && k < a.strikes.size(); ++k)
                if (a.strikes[k].frame != b.strikes[k].frame || a.strikes[k].left != b.strikes[k].left ||
                    a.strikes[k].right != b.strikes[k].right || a.strikes[k].bus != b.strikes[k].bus)
                    same = false;
        }
        CHECK(same);
    }
    MESSAGE(withoutStrings << " loops without a string instrument same as without the info, " << withStrings << " with strings, " << withHammer
                       << " with hammer");
    CHECK(withoutStrings > 0);
    CHECK(withStrings > 0);
    CHECK(withHammer > 0);
}
