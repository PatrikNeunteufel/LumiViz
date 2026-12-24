/**
 ****************************************************************************************
 * @file   test_LoopChord.cpp
 * @brief  Tabs and chords, stage 26a: the model — chord diagram or voicing, the file
 *         `.lvchord`, the store, the conversion to notes, data backup and publish
 *         (docs/audio/Saiten_Konzept.md §1; decisions Patrik S137: S-T1 a to S-T7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without a window and without a Qt application; own chords in a throwaway folder
 * (`setOwnChordFolderForTests`). Since 26b the bundled templates from
 * `asset/loop/chords/make_chords.py` (count per collection `.lvchords`, since S167 AK1 a; read
 * from the working folder — start the test exe from the project root).
 ****************************************************************************************
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "loop/Chord.hpp"
#include "loop/Instrument.hpp"  // isOwnName
#include "package/Collector.hpp"

#include "LoopWithoutEngine.hpp"  // repoRoot

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <map>
#include <vector>

using namespace lumi::loop;

namespace
{

/// Guitar in standard tuning, starting at the low E string (like `StringSet::empty`).
StringSet guitar()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

/// C major in first position, as chords-db writes it: `x32010`, fingers `032010`.
Chord cDur()
{
    Chord a;
    a.title = QStringLiteral("C major");
    a.rootNote = 0;
    a.kind = QStringLiteral("major");
    a.emptyStrings = guitar().openNote;
    a.frets = {-1, 3, 2, 0, 1, 0};
    a.finger = {0, 3, 2, 0, 1, 0};
    return a;
}

Chord voicing(std::vector<int> intervals)
{
    Chord a;
    a.title = QStringLiteral("C major");
    a.rootNote = 0;
    a.kind = QStringLiteral("major");
    a.intervals = std::move(intervals);
    return a;
}

std::vector<int> pitches(const std::vector<ChordTone>& tones)
{
    std::vector<int> h;
    for (const ChordTone& t : tones) h.push_back(t.pitch);
    return h;
}

/// A throwaway folder for own chords, for as long as it lives.
struct OwnFolder
{
    QTemporaryDir folder;
    OwnFolder() { setOwnChordFolderForTests(folder.path() + QStringLiteral("/chords")); }
    ~OwnFolder() { setOwnChordFolderForTests({}); }
};

}  // namespace

TEST_SUITE("LoopChord")
{
    TEST_CASE("Loop chord 26a: roots — names with # and b read enharmonically")
    {
        CHECK(rootNoteNames().size() == 12);
        CHECK(rootNoteNames().at(1) == QStringLiteral("C#"));
        CHECK(rootNoteNames().at(10) == QStringLiteral("Bb"));
        for (int tone = 0; tone < 12; ++tone) CHECK(rootNoteFromName(rootNoteNames().at(tone)) == tone);
        CHECK(rootNoteFromName(QStringLiteral("Db")) == 1);
        CHECK(rootNoteFromName(QStringLiteral("a#")) == 10);
        CHECK(rootNoteFromName(QStringLiteral("Cb")) == 11);
        CHECK(rootNoteFromName(QStringLiteral(" B# ")) == 0);
        CHECK_FALSE(rootNoteFromName(QStringLiteral("H")));
        CHECK_FALSE(rootNoteFromName(QStringLiteral("C##")));
        CHECK_FALSE(rootNoteFromName(QString()));
    }

    TEST_CASE("Loop chord 26a: chord diagram — .lvchord version 1; limits; what is not valid")
    {
        Chord c = cDur();
        c.barre = {3};
        c.origin = QString::fromLatin1(kOriginComputed);
        c.description = QStringLiteral("Open position");
        const QJsonObject json = asJson(c);
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-chord"));
        CHECK(json.value(QStringLiteral("version")).toInt() == kChordVersion);
        CHECK(json.value(QStringLiteral("root")).toString() == QStringLiteral("C"));
        CHECK(json.value(QStringLiteral("type")).toString() == QStringLiteral("major"));
        CHECK(json.value(QStringLiteral("origin")).toString() == QStringLiteral("computed"));
        CHECK_FALSE(json.contains(QStringLiteral("voicing")));
        const QJsonObject strings = json.value(QStringLiteral("strings")).toObject();
        CHECK(strings.value(QStringLiteral("frets")).toArray() == QJsonArray{-1, 3, 2, 0, 1, 0});
        CHECK(strings.value(QStringLiteral("open")).toArray() == QJsonArray{40, 45, 50, 55, 59, 64});
        Chord back;
        REQUIRE(fromJson(json, back));
        CHECK(back == c);
        CHECK(back.isChordDiagram());

        // without an origin there is no `origin` in the file
        CHECK_FALSE(asJson(cDur()).contains(QStringLiteral("origin")));

        // Limits: frets −1 … 24, fingers 0 … 4, missing strings do not play, barre correct
        QJsonObject wild = json;
        QJsonObject s = strings;
        s[QStringLiteral("frets")] = QJsonArray{-5, 30, 2};
        s[QStringLiteral("fingers")] = QJsonArray{7, -1};
        s[QStringLiteral("barres")] = QJsonArray{5, 0, 3, 5, 40};
        wild[QStringLiteral("strings")] = s;
        Chord sanitized;
        REQUIRE(fromJson(wild, sanitized));
        CHECK(sanitized.frets == std::vector<int>{-1, kFretsMax, 2, -1, -1, -1});
        CHECK(sanitized.finger == std::vector<int>{4, 0, 0, 0, 0, 0});
        CHECK(sanitized.barre == std::vector<int>{3, 5});

        // what is not valid: wrong format, a version from tomorrow, no root note, no played string
        bool tooNew = true;
        QJsonObject foreign = json;
        foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-kit");
        CHECK_FALSE(fromJson(foreign, sanitized, &tooNew));
        CHECK_FALSE(tooNew);
        QJsonObject tomorrow = json;
        tomorrow[QStringLiteral("version")] = kChordVersion + 1;
        CHECK_FALSE(fromJson(tomorrow, sanitized, &tooNew));
        CHECK(tooNew);
        QJsonObject withoutRoot = json;
        withoutRoot[QStringLiteral("root")] = QStringLiteral("H");
        CHECK_FALSE(fromJson(withoutRoot, sanitized));
        QJsonObject muted = json;
        QJsonObject allOff = strings;
        allOff[QStringLiteral("frets")] = QJsonArray{-1, -1, -1, -1, -1, -1};
        muted[QStringLiteral("strings")] = allOff;
        CHECK_FALSE(fromJson(muted, sanitized));
        CHECK(sanitized.barre == std::vector<int>{3, 5});  // stays as it was
    }

    TEST_CASE("Loop chord 26a: voicing — the intervals ascending from 0 in the file")
    {
        const Chord reason = voicing({0, 4, 7});
        const QJsonObject json = asJson(reason);
        CHECK_FALSE(json.contains(QStringLiteral("strings")));
        CHECK(json.value(QStringLiteral("voicing")).toArray() == QJsonArray{0, 4, 7});
        Chord back;
        REQUIRE(fromJson(json, back));
        CHECK(back == reason);
        CHECK_FALSE(back.isChordDiagram());

        // unordered, duplicate, not starting at 0: sorted and moved to the lowest tone
        Chord a = voicing({16, 7, 4, 7, 60, -2});
        sanitizeChord(a);
        CHECK(a.intervals == std::vector<int>{0, 3, 12});
        // at most ten tones
        Chord many = voicing({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
        sanitizeChord(many);
        CHECK(many.intervals.size() == static_cast<std::size_t>(kVoicingTonesMax));
        // without a tone it is not valid
        QJsonObject empty = json;
        empty[QStringLiteral("voicing")] = QJsonArray{};
        CHECK_FALSE(fromJson(empty, back));
    }

    TEST_CASE("Loop chord 26a: the tones of a chord diagram — strings; capo; shifted on the fretboard")
    {
        const Chord c = cDur();
        StringSet s = guitar();
        REQUIRE(fitsWith(c, s));
        const auto tones = tonesOfChordDiagram(c, s);
        REQUIRE(tones);
        // A string 3rd fret C3, D 2nd E3, G open G3, B 1st C4, e open E4
        CHECK(*tones == std::vector<ChordTone>{{48, 1}, {52, 2}, {55, 3}, {60, 4}, {64, 5}});

        // with a capo at the 2nd fret everything sounds two semitones higher (the grip counts from the capo)
        s.capo = 2;
        CHECK(pitches(*tonesOfChordDiagram(c, s)) == std::vector<int>{50, 54, 57, 62, 66});
        s.capo = 0;

        // shifted by two frets: the grip moves, the open strings are fretted — D major
        const auto d = tonesOfChordDiagram(c, s, 2);
        REQUIRE(d);
        CHECK(pitches(*d) == std::vector<int>{50, 54, 57, 62, 66});
        for (const ChordTone& t : *d) CHECK((t.pitch % 12 == 2 || t.pitch % 12 == 6 || t.pitch % 12 == 9));
        // beyond the last fret or below the nut: nothing
        CHECK_FALSE(tonesOfChordDiagram(c, s, kFretsMax - 1));
        CHECK_FALSE(tonesOfChordDiagram(c, s, -1));

        // a different tuning does not fit (Drop D), a voicing fits no string instrument
        StringSet dropD = guitar();
        dropD.openNote[0] = 38;
        CHECK_FALSE(fitsWith(c, dropD));
        CHECK_FALSE(tonesOfChordDiagram(c, dropD));
        CHECK_FALSE(fitsWith(voicing({0, 4, 7}), s));
        CHECK(fitsWith(voicing({0, 4, 7}), StringSet{}));
        CHECK_FALSE(fitsWith(c, StringSet{}));
        const std::vector<Chord> all = {c, voicing({0, 4, 7})};
        CHECK(fittingChords(all, s).size() == 1);
        CHECK(fittingChords(all, StringSet{}).front().intervals == std::vector<int>{0, 4, 7});
        CHECK(fittingChords(all, dropD).empty());
    }

    TEST_CASE("Loop chord 26a: the tones of a voicing and the notes for a pattern")
    {
        const Chord first = voicing({0, 3, 8});  // C major, first inversion on E
        CHECK(pitches(*tonesOfVoicing(first, 64)) == std::vector<int>{64, 67, 72});
        for (const ChordTone& t : *tonesOfVoicing(first, 64)) CHECK(t.stringIndex == -1);
        CHECK_FALSE(tonesOfVoicing(first, kPitchMax - 2));
        CHECK_FALSE(tonesOfVoicing(first, kPitchMin - 1));
        CHECK_FALSE(tonesOfVoicing(cDur(), 60));      // a chord diagram is not a voicing
        CHECK_FALSE(tonesOfChordDiagram(first, guitar()));

        // the notes: all at the step, equally long, volume 1; the chord diagram sets the strings (S-M2 a)
        const std::vector<Note> grip = chordNotes(cDur(), guitar(), 8, 4, 0);
        REQUIRE(grip.size() == 5);
        for (const Note& n : grip)
        {
            CHECK(n.step == 8);
            CHECK(n.length == 4);
            CHECK(n.loudness == 1.0);
            CHECK(n.stringIndex >= 1);
        }
        CHECK(grip.front().height == 48);
        CHECK(grip.front().stringIndex == 1);
        const std::vector<Note> keys = chordNotes(first, StringSet{}, 0, 2, 52);
        REQUIRE(keys.size() == 3);
        CHECK(keys[0].height == 52);
        CHECK(keys[2].stringIndex == -1);
        // cannot be placed: empty
        CHECK(chordNotes(cDur(), StringSet{}, 0, 1, 0).empty());
        // Step and length within their limits
        const std::vector<Note> limit = chordNotes(first, StringSet{}, -3, 0, 60);
        CHECK(limit.front().step == 0);
        CHECK(limit.front().length == 1);
    }

    TEST_CASE("Loop chord 26a: store — own ones as user:<name>; by path; title from the file name")
    {
        OwnFolder throwaway;
        REQUIRE(throwaway.folder.isValid());
        CHECK(ownChordFolder().endsWith(QStringLiteral("/chords")));
        CHECK(ownChords().empty());
        CHECK(ownChordFile(QStringLiteral("Mein C")).isEmpty());  // not a valid name
        const QString file = ownChordFile(QStringLiteral("mein_c"));
        CHECK(file.endsWith(QStringLiteral("/chords/mein_c.lvchord")));
        REQUIRE(saveChord(file, cDur()));
        Chord jazz = voicing({0, 4, 10, 14});
        jazz.title = QStringLiteral("C9 shell");
        jazz.kind = QStringLiteral("9");
        REQUIRE(saveChord(ownChordFile(QStringLiteral("c9_shell")), jazz));

        const std::vector<Chord> own = ownChords();
        REQUIRE(own.size() == 2);
        CHECK(own[0].title == QStringLiteral("C major"));  // by title
        CHECK(own[0].name == QStringLiteral("user:mein_c"));
        CHECK(own[1].name == QStringLiteral("user:c9_shell"));

        Chord fetched;
        REQUIRE(getChord(QStringLiteral("user:c9_shell"), fetched));
        CHECK(fetched.intervals == std::vector<int>{0, 4, 10, 14});
        CHECK(fetched.name == QStringLiteral("user:c9_shell"));
        REQUIRE(getChord(file, fetched));
        CHECK(fetched.name == file);
        CHECK_FALSE(getChord(QStringLiteral("user:gibt_es_nicht"), fetched));
        CHECK_FALSE(getChord(QStringLiteral("guitar/gibt_es_nicht"), fetched));

        // without a title in the file the file name applies
        Chord withoutTitle = cDur();
        withoutTitle.title.clear();
        const QString free = throwaway.folder.filePath(QStringLiteral("frei/g_shape.lvchord"));
        REQUIRE(saveChord(free, withoutTitle));
        REQUIRE(loadChord(free, fetched));
        CHECK(fetched.title == QStringLiteral("g_shape"));
    }

    TEST_CASE("Loop chord 26b: the bundled templates — number per folder; each one reads and sounds its kind")
    {
        // the count per folder from `asset/loop/chords/make_chords.py` (whoever regenerates, updates it)
        struct Folder
        {
            const char* name;
            int number;
            std::vector<int> empty;  // empty = voicings
            bool computed;
        };
        const std::vector<Folder> folder = {
            {"guitar", 2069, {40, 45, 50, 55, 59, 64}, false}, {"ukulele", 2114, {67, 60, 64, 69}, false},
            {"drop_d", 468, {38, 45, 50, 55, 59, 64}, true},   {"bass", 426, {28, 33, 38, 43}, true},
            {"violin", 420, {55, 62, 69, 76}, true},           {"voicings", 876, {}, false},
            // since S240 (34k-8f, GR1 a): lute and oud of the core, computed up to the 12th fret
            {"lute", 468, {38, 41, 43, 48, 53, 57, 62, 67}, true}, {"oud", 468, {36, 41, 45, 50, 55, 60}, true},
        };
        // the kinds of the computed chord diagrams (like ABSTAENDE in the script; textbook knowledge)
        const std::map<QString, std::vector<int>> intervals = {
            {QStringLiteral("major"), {0, 4, 7}},  {QStringLiteral("minor"), {0, 3, 7}},    {QStringLiteral("7"), {0, 4, 7, 10}},
            {QStringLiteral("maj7"), {0, 4, 7, 11}}, {QStringLiteral("m7"), {0, 3, 7, 10}}, {QStringLiteral("sus2"), {0, 2, 7}},
            {QStringLiteral("sus4"), {0, 5, 7}},   {QStringLiteral("dim"), {0, 3, 6}},      {QStringLiteral("aug"), {0, 4, 8}},
            {QStringLiteral("m7b5"), {0, 3, 6, 10}}, {QStringLiteral("6"), {0, 4, 7, 9}},   {QStringLiteral("m6"), {0, 3, 7, 9}},
            {QStringLiteral("add9"), {0, 4, 7, 14}},
        };
        const QDir basis(looptest::repoRoot().filePath(QStringLiteral("asset/loop/chords")));
        // since S167 (AK1 a) only collections, no more folders with single files
        CHECK(basis.entryList({QStringLiteral("*.lvchords")}, QDir::Files).size() == static_cast<int>(folder.size()));
        CHECK(basis.entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
        int togetherCount = 0;
        for (const Folder& o : folder)
        {
            CAPTURE(o.name);
            ChordCollection collection;
            REQUIRE(loadChordCollection(basis.filePath(QLatin1String(o.name) + QLatin1String(kChordCollectionExtension)), collection));
            CHECK(collection.name == QLatin1String(o.name));
            CHECK(collection.emptyStrings == o.empty);
            CHECK_FALSE(collection.description.isEmpty());
            CHECK(static_cast<int>(collection.chords.size()) == o.number);
            togetherCount += static_cast<int>(collection.chords.size());
            StringSet strings;
            strings.openNote = o.empty;
            for (const Chord& a : collection.chords)
            {
                CAPTURE(a.name.toStdString());
                CHECK(a.name.startsWith(QLatin1String(o.name) + QLatin1Char('/')));
                CHECK(isOwnName(a.name.section(QLatin1Char('/'), 1)));
                CHECK(a.origin == (o.computed ? QString::fromLatin1(kOriginComputed) : QString()));
                if (o.empty.empty())
                {
                    CHECK_FALSE(a.isChordDiagram());
                    CHECK(tonesOfVoicing(a, 48).has_value());
                    continue;
                }
                REQUIRE(a.emptyStrings == o.empty);
                const auto tones = tonesOfChordDiagram(a, strings);
                REQUIRE(tones.has_value());
                if (!o.computed) continue;
                // computed (S-T4 a): only tones of the kind, the root note in the bass, at most four frets
                REQUIRE(intervals.count(a.kind) == 1);
                std::vector<int> steps;
                for (const int s : intervals.at(a.kind)) steps.push_back((a.rootNote + s) % 12);
                int lowest = 1000;
                for (const ChordTone& t : *tones)
                {
                    CHECK(std::find(steps.begin(), steps.end(), t.pitch % 12) != steps.end());
                    lowest = std::min(lowest, t.pitch);
                }
                CHECK(lowest % 12 == a.rootNote);
                int low = 99;
                int high = 0;
                for (const int b : a.frets)
                    if (b > 0)
                    {
                        low = std::min(low, b);
                        high = std::max(high, b);
                    }
                CHECK(high - std::min(low, high) <= 3);
            }
        }
        CHECK(togetherCount == 7309);

        // known grips: C major in first position (chords-db x32010), a voicing — the program
        // finds them by the ref `<collection>/<name>` (from the working folder)
        Chord c;
        REQUIRE(getChord(QStringLiteral("guitar/c_major_1"), c));
        CHECK(c.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
        CHECK(c.title == QStringLiteral("C"));
        CHECK(c.description == QStringLiteral("Position 1, open"));
        Chord g7;
        REQUIRE(getChord(QStringLiteral("voicings/g_7_inv1"), g7));
        CHECK(g7.title == QStringLiteral("G7"));
        CHECK(g7.intervals == std::vector<int>{0, 3, 6, 8});  // B D F G
        Chord missing;
        CHECK_FALSE(getChord(QStringLiteral("guitar/kein_akkord"), missing));
        CHECK_FALSE(getChord(QStringLiteral("keine_sammlung/c_major_1"), missing));

        CHECK(static_cast<int>(bundledChords().size()) == togetherCount);
        // per tuning only its collection — the same as the filter over all
        CHECK(bundledChords(guitar()) == fittingChords(bundledChords(), guitar()));
        CHECK(bundledChords(guitar()).size() == 2069);
        CHECK(bundledChords(StringSet{}) == fittingChords(bundledChords(), StringSet{}));
        CHECK(bundledChords(StringSet{}).size() == 876);
        StringSet foreign;
        foreign.openNote = {41, 46, 51, 56, 60, 65};  // a tuning without a collection
        CHECK(bundledChords(foreign).empty());
    }

    TEST_CASE("Loop chord AK1: the collection .lvchords — header; tuning; what is dropped")
    {
        const QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const auto write = [&](const QString& name, const QByteArray& text) {
            const QString filePath = folder.filePath(name);
            QFile file(filePath);
            REQUIRE(file.open(QIODevice::WriteOnly));
            file.write(text);
            return filePath;
        };
        const QByteArray grip = R"("format": "lumiviz-chord", "version": 1, "root": "C", "type": "major")";
        const QString filePath = write(QStringLiteral("probe.lvchords"), QByteArray(R"({
    "format": "lumiviz-chord-collection", "version": 1, "description": "Probe", "open": [40, 45, 50, 55, 59, 64],
    "chords": [
        {"name": "c_eins", )") + grip + R"(, "title": "C", "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "c_eins", )" + grip + R"(, "title": "doppelt", "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "andere_stimmung", )" + grip + R"(, "strings": {"open": [38, 45, 50, 55, 59, 64], "frets": [0, 3, 2, 0, 1, 0]}},
        {"name": "voicing_hier", )" + grip + R"(, "voicing": [0, 4, 7]},
        {"name": "Kein Name", )" + grip + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "ohne_titel", )" + grip + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}}
    ]
})");
        ChordCollection s;
        REQUIRE(loadChordCollection(filePath, s));
        CHECK(s.name == QStringLiteral("probe"));
        CHECK(s.description == QStringLiteral("Probe"));
        CHECK(s.emptyStrings == std::vector<int>{40, 45, 50, 55, 59, 64});
        // the duplicate, the foreign tuning, the voicing in a collection with a tuning, the name without a ref: gone
        REQUIRE(s.chords.size() == 2);
        CHECK(s.chords[0].name == QStringLiteral("probe/c_eins"));
        CHECK(s.chords[0].title == QStringLiteral("C"));
        CHECK(s.chords[1].title == QStringLiteral("ohne_titel"));

        // Voicings: without `open`, a chord diagram is dropped
        REQUIRE(loadChordCollection(write(QStringLiteral("v.lvchords"), QByteArray(R"({"format": "lumiviz-chord-collection", "version": 1,
            "chords": [{"name": "c_root", )") + grip + R"(, "voicing": [0, 4, 7]},
                       {"name": "griff", )" + grip + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}}]})"),
                                   s));
        CHECK(s.emptyStrings.empty());
        REQUIRE(s.chords.size() == 1);
        CHECK(s.chords[0].intervals == std::vector<int>{0, 4, 7});

        // a version from tomorrow, a foreign format, no JSON
        bool tooNew = false;
        CHECK_FALSE(loadChordCollection(write(QStringLiteral("neu.lvchords"),
                                                R"({"format": "lumiviz-chord-collection", "version": 2, "chords": []})"),
                                       s, &tooNew));
        CHECK(tooNew);
        CHECK_FALSE(loadChordCollection(write(QStringLiteral("fremd.lvchords"), R"({"format": "lumiviz-chord", "version": 1})"), s));
        CHECK_FALSE(loadChordCollection(write(QStringLiteral("kaputt.lvchords"), "{ kein json"), s));
        CHECK(s.name == QStringLiteral("v"));  // stays if nothing was read
    }

    TEST_CASE("Loop chord 26a: data backup and Publish know the chords")
    {
        namespace ds = lumi::core::databackup;
        namespace pk = lumi::package;
        const ds::Area* range = ds::findArea(QStringLiteral("chords"));
        REQUIRE(range != nullptr);
        CHECK(range->title == QStringLiteral("Chords"));
        CHECK(range->folder == QStringList{QStringLiteral("chords")});
        CHECK(range->initiallyOn);

        CHECK(pk::kindOfFile(QStringLiteral("a/b.LVCHORD")) == pk::Kind::Chord);
        CHECK(pk::kindText(pk::Kind::Chord) == QStringLiteral("lvchord"));

        // an own chord as the main item: it refers to nothing and has the same name at the receiver as here
        OwnFolder throwaway;
        const QString file = ownChordFile(QStringLiteral("mein_c"));
        REQUIRE(saveChord(file, cDur()));
        const pk::FoundItem foundItem = pk::collect(file);
        REQUIRE(foundItem.ok);
        CHECK(foundItem.kind == pk::Kind::Chord);
        CHECK(foundItem.title == QStringLiteral("C major"));
        CHECK(foundItem.mainName == QStringLiteral("mein_c"));
        CHECK(foundItem.dependencies.empty());
        CHECK(foundItem.bundled.empty());
        CHECK(foundItem.missing.empty());
        // not readable: no match
        QFile broken(throwaway.folder.filePath(QStringLiteral("kaputt.lvchord")));
        REQUIRE(broken.open(QIODevice::WriteOnly));
        broken.write("{");
        broken.close();
        CHECK_FALSE(pk::collect(broken.fileName()).ok);
    }
}
