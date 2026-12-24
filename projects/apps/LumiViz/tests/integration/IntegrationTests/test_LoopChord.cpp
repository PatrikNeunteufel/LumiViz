/**
 ****************************************************************************************
 * @file   test_LoopAkkord.cpp
 * @brief  Tabs und Akkorde, Stufe 26a: das Modell — Griffbild oder Voicing, die Datei
 *         `.lvchord`, die Ablage, die Umrechnung in Noten, Datensicherung und Publish
 *         (docs/audio/Saiten_Konzept.md §1; Entscheide Patrik S137: S-T1 a bis S-T7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Fenster und ohne Qt-Anwendung; eigene Akkorde in einem Wegwerf-Ordner
 * (`setzeEigenenAkkordOrdnerFuerTests`). Seit 26b die mitgelieferten Vorlagen aus
 * `asset/loop/chords/make_chords.py` (Zahl je Sammlung `.lvchords`, seit S167 AK1 a; vom
 * Arbeitsordner aus gelesen — die Test-Exe aus dem Projekt-Root starten).
 ****************************************************************************************
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "loop/Chord.hpp"
#include "loop/Instrument.hpp"  // istEigenerName
#include "package/Collector.hpp"

#include "LoopWithoutEngine.hpp"  // repoWurzel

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

/// Gitarre in Standardstimmung, von der tiefen E-Saite an (wie `Saitensatz::leer`).
StringSet gitarre()
{
    StringSet s;
    s.openNote = {40, 45, 50, 55, 59, 64};
    return s;
}

/// C-Dur in der ersten Lage, wie chords-db ihn schreibt: `x32010`, Finger `032010`.
Chord cDur()
{
    Chord a;
    a.title = QStringLiteral("C major");
    a.rootNote = 0;
    a.art = QStringLiteral("major");
    a.emptyStrings = gitarre().openNote;
    a.frets = {-1, 3, 2, 0, 1, 0};
    a.finger = {0, 3, 2, 0, 1, 0};
    return a;
}

Chord voicing(std::vector<int> abstaende)
{
    Chord a;
    a.title = QStringLiteral("C major");
    a.rootNote = 0;
    a.art = QStringLiteral("major");
    a.intervals = std::move(abstaende);
    return a;
}

std::vector<int> hoehen(const std::vector<ChordTone>& toene)
{
    std::vector<int> h;
    for (const ChordTone& t : toene) h.push_back(t.pitch);
    return h;
}

/// Ein Wegwerf-Ordner fuer eigene Akkorde, solange er lebt.
struct EigenerOrdner
{
    QTemporaryDir ordner;
    EigenerOrdner() { setOwnChordFolderForTests(ordner.path() + QStringLiteral("/chords")); }
    ~EigenerOrdner() { setOwnChordFolderForTests({}); }
};

}  // namespace

TEST_SUITE("LoopAkkord")
{
    TEST_CASE("Loop Akkord 26a: Grundtoene — Namen mit # und b, enharmonisch gelesen")
    {
        CHECK(rootNoteNames().size() == 12);
        CHECK(rootNoteNames().at(1) == QStringLiteral("C#"));
        CHECK(rootNoteNames().at(10) == QStringLiteral("Bb"));
        for (int ton = 0; ton < 12; ++ton) CHECK(rootNoteFromName(rootNoteNames().at(ton)) == ton);
        CHECK(rootNoteFromName(QStringLiteral("Db")) == 1);
        CHECK(rootNoteFromName(QStringLiteral("a#")) == 10);
        CHECK(rootNoteFromName(QStringLiteral("Cb")) == 11);
        CHECK(rootNoteFromName(QStringLiteral(" B# ")) == 0);
        CHECK_FALSE(rootNoteFromName(QStringLiteral("H")));
        CHECK_FALSE(rootNoteFromName(QStringLiteral("C##")));
        CHECK_FALSE(rootNoteFromName(QString()));
    }

    TEST_CASE("Loop Akkord 26a: Griffbild — .lvchord Fassung 1, Grenzen, was nicht gilt")
    {
        Chord c = cDur();
        c.barre = {3};
        c.origin = QString::fromLatin1(kOriginComputed);
        c.description = QStringLiteral("Open position");
        const QJsonObject json = alsJson(c);
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-chord"));
        CHECK(json.value(QStringLiteral("version")).toInt() == kChordVersion);
        CHECK(json.value(QStringLiteral("root")).toString() == QStringLiteral("C"));
        CHECK(json.value(QStringLiteral("type")).toString() == QStringLiteral("major"));
        CHECK(json.value(QStringLiteral("origin")).toString() == QStringLiteral("computed"));
        CHECK_FALSE(json.contains(QStringLiteral("voicing")));
        const QJsonObject saiten = json.value(QStringLiteral("strings")).toObject();
        CHECK(saiten.value(QStringLiteral("frets")).toArray() == QJsonArray{-1, 3, 2, 0, 1, 0});
        CHECK(saiten.value(QStringLiteral("open")).toArray() == QJsonArray{40, 45, 50, 55, 59, 64});
        Chord zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck == c);
        CHECK(zurueck.isChordDiagram());

        // ohne Herkunft steht kein `origin` in der Datei
        CHECK_FALSE(alsJson(cDur()).contains(QStringLiteral("origin")));

        // Grenzen: Buende −1 … 24, Finger 0 … 4, fehlende Saiten spielen nicht, Barre richtig
        QJsonObject wild = json;
        QJsonObject s = saiten;
        s[QStringLiteral("frets")] = QJsonArray{-5, 30, 2};
        s[QStringLiteral("fingers")] = QJsonArray{7, -1};
        s[QStringLiteral("barres")] = QJsonArray{5, 0, 3, 5, 40};
        wild[QStringLiteral("strings")] = s;
        Chord gerichtet;
        REQUIRE(fromJson(wild, gerichtet));
        CHECK(gerichtet.frets == std::vector<int>{-1, kFretsMax, 2, -1, -1, -1});
        CHECK(gerichtet.finger == std::vector<int>{4, 0, 0, 0, 0, 0});
        CHECK(gerichtet.barre == std::vector<int>{3, 5});

        // was nicht gilt: falsches Format, Fassung von morgen, ohne Grundton, keine gespielte Saite
        bool zuNeu = true;
        QJsonObject fremd = json;
        fremd[QStringLiteral("format")] = QStringLiteral("lumiviz-kit");
        CHECK_FALSE(fromJson(fremd, gerichtet, &zuNeu));
        CHECK_FALSE(zuNeu);
        QJsonObject morgen = json;
        morgen[QStringLiteral("version")] = kChordVersion + 1;
        CHECK_FALSE(fromJson(morgen, gerichtet, &zuNeu));
        CHECK(zuNeu);
        QJsonObject ohneGrund = json;
        ohneGrund[QStringLiteral("root")] = QStringLiteral("H");
        CHECK_FALSE(fromJson(ohneGrund, gerichtet));
        QJsonObject stumm = json;
        QJsonObject alleAus = saiten;
        alleAus[QStringLiteral("frets")] = QJsonArray{-1, -1, -1, -1, -1, -1};
        stumm[QStringLiteral("strings")] = alleAus;
        CHECK_FALSE(fromJson(stumm, gerichtet));
        CHECK(gerichtet.barre == std::vector<int>{3, 5});  // bleibt, wie es war
    }

    TEST_CASE("Loop Akkord 26a: Voicing — die Abstaende, aufsteigend ab 0, in der Datei")
    {
        const Chord grund = voicing({0, 4, 7});
        const QJsonObject json = alsJson(grund);
        CHECK_FALSE(json.contains(QStringLiteral("strings")));
        CHECK(json.value(QStringLiteral("voicing")).toArray() == QJsonArray{0, 4, 7});
        Chord zurueck;
        REQUIRE(fromJson(json, zurueck));
        CHECK(zurueck == grund);
        CHECK_FALSE(zurueck.isChordDiagram());

        // ungeordnet, doppelt, nicht ab 0: geordnet und auf den tiefsten Ton gerueckt
        Chord a = voicing({16, 7, 4, 7, 60, -2});
        sanitizeChord(a);
        CHECK(a.intervals == std::vector<int>{0, 3, 12});
        // hoechstens zehn Toene
        Chord viele = voicing({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
        sanitizeChord(viele);
        CHECK(viele.intervals.size() == static_cast<std::size_t>(kVoicingTonesMax));
        // ohne Ton gilt es nicht
        QJsonObject leer = json;
        leer[QStringLiteral("voicing")] = QJsonArray{};
        CHECK_FALSE(fromJson(leer, zurueck));
    }

    TEST_CASE("Loop Akkord 26a: die Toene eines Griffbilds — Saiten, Capo, auf dem Griffbrett verschoben")
    {
        const Chord c = cDur();
        StringSet s = gitarre();
        REQUIRE(fitsWith(c, s));
        const auto toene = tonesOfChordDiagram(c, s);
        REQUIRE(toene);
        // A-Saite 3. Bund C3, D 2. E3, G leer G3, H 1. C4, e leer E4
        CHECK(*toene == std::vector<ChordTone>{{48, 1}, {52, 2}, {55, 3}, {60, 4}, {64, 5}});

        // mit Capo im 2. Bund klingt alles zwei Halbtoene hoeher (der Griff zaehlt ab dem Capo)
        s.capo = 2;
        CHECK(hoehen(*tonesOfChordDiagram(c, s)) == std::vector<int>{50, 54, 57, 62, 66});
        s.capo = 0;

        // um zwei Buende verschoben: der Griff wandert, die leeren Saiten werden gegriffen — D-Dur
        const auto d = tonesOfChordDiagram(c, s, 2);
        REQUIRE(d);
        CHECK(hoehen(*d) == std::vector<int>{50, 54, 57, 62, 66});
        for (const ChordTone& t : *d) CHECK((t.pitch % 12 == 2 || t.pitch % 12 == 6 || t.pitch % 12 == 9));
        // ueber den letzten Bund hinaus oder unter den Sattel: nichts
        CHECK_FALSE(tonesOfChordDiagram(c, s, kFretsMax - 1));
        CHECK_FALSE(tonesOfChordDiagram(c, s, -1));

        // eine andere Stimmung passt nicht (Drop D), ein Voicing passt zu keinem Saiteninstrument
        StringSet dropD = gitarre();
        dropD.openNote[0] = 38;
        CHECK_FALSE(fitsWith(c, dropD));
        CHECK_FALSE(tonesOfChordDiagram(c, dropD));
        CHECK_FALSE(fitsWith(voicing({0, 4, 7}), s));
        CHECK(fitsWith(voicing({0, 4, 7}), StringSet{}));
        CHECK_FALSE(fitsWith(c, StringSet{}));
        const std::vector<Chord> alle = {c, voicing({0, 4, 7})};
        CHECK(fittingChords(alle, s).size() == 1);
        CHECK(fittingChords(alle, StringSet{}).front().intervals == std::vector<int>{0, 4, 7});
        CHECK(fittingChords(alle, dropD).empty());
    }

    TEST_CASE("Loop Akkord 26a: die Toene eines Voicings und die Noten fuer ein Muster")
    {
        const Chord erste = voicing({0, 3, 8});  // C-Dur, erste Umkehrung auf E
        CHECK(hoehen(*tonesOfVoicing(erste, 64)) == std::vector<int>{64, 67, 72});
        for (const ChordTone& t : *tonesOfVoicing(erste, 64)) CHECK(t.stringIndex == -1);
        CHECK_FALSE(tonesOfVoicing(erste, kPitchMax - 2));
        CHECK_FALSE(tonesOfVoicing(erste, kPitchMin - 1));
        CHECK_FALSE(tonesOfVoicing(cDur(), 60));      // ein Griffbild ist kein Voicing
        CHECK_FALSE(tonesOfChordDiagram(erste, gitarre()));

        // die Noten: alle am Schritt, so lang, Lautstaerke 1; das Griffbild setzt die Saiten (S-M2 a)
        const std::vector<Note> griff = chordNotes(cDur(), gitarre(), 8, 4, 0);
        REQUIRE(griff.size() == 5);
        for (const Note& n : griff)
        {
            CHECK(n.step == 8);
            CHECK(n.length == 4);
            CHECK(n.loudness == 1.0);
            CHECK(n.stringIndex >= 1);
        }
        CHECK(griff.front().height == 48);
        CHECK(griff.front().stringIndex == 1);
        const std::vector<Note> tasten = chordNotes(erste, StringSet{}, 0, 2, 52);
        REQUIRE(tasten.size() == 3);
        CHECK(tasten[0].height == 52);
        CHECK(tasten[2].stringIndex == -1);
        // nicht zu setzen: leer
        CHECK(chordNotes(cDur(), StringSet{}, 0, 1, 0).empty());
        // Schritt und Laenge in ihren Grenzen
        const std::vector<Note> grenze = chordNotes(erste, StringSet{}, -3, 0, 60);
        CHECK(grenze.front().step == 0);
        CHECK(grenze.front().length == 1);
    }

    TEST_CASE("Loop Akkord 26a: Ablage — eigene als user:<name>, beim Pfad, Titel aus dem Dateinamen")
    {
        EigenerOrdner wegwerf;
        REQUIRE(wegwerf.ordner.isValid());
        CHECK(ownChordFolder().endsWith(QStringLiteral("/chords")));
        CHECK(ownChords().empty());
        CHECK(ownChordFile(QStringLiteral("Mein C")).isEmpty());  // kein gueltiger Name
        const QString datei = ownChordFile(QStringLiteral("mein_c"));
        CHECK(datei.endsWith(QStringLiteral("/chords/mein_c.lvchord")));
        REQUIRE(saveChord(datei, cDur()));
        Chord jazz = voicing({0, 4, 10, 14});
        jazz.title = QStringLiteral("C9 shell");
        jazz.art = QStringLiteral("9");
        REQUIRE(saveChord(ownChordFile(QStringLiteral("c9_shell")), jazz));

        const std::vector<Chord> eigene = ownChords();
        REQUIRE(eigene.size() == 2);
        CHECK(eigene[0].title == QStringLiteral("C major"));  // nach Titel
        CHECK(eigene[0].name == QStringLiteral("user:mein_c"));
        CHECK(eigene[1].name == QStringLiteral("user:c9_shell"));

        Chord geholt;
        REQUIRE(getChord(QStringLiteral("user:c9_shell"), geholt));
        CHECK(geholt.intervals == std::vector<int>{0, 4, 10, 14});
        CHECK(geholt.name == QStringLiteral("user:c9_shell"));
        REQUIRE(getChord(datei, geholt));
        CHECK(geholt.name == datei);
        CHECK_FALSE(getChord(QStringLiteral("user:gibt_es_nicht"), geholt));
        CHECK_FALSE(getChord(QStringLiteral("guitar/gibt_es_nicht"), geholt));

        // ohne Titel in der Datei gilt der Dateiname
        Chord ohneTitel = cDur();
        ohneTitel.title.clear();
        const QString frei = wegwerf.ordner.filePath(QStringLiteral("frei/g_shape.lvchord"));
        REQUIRE(saveChord(frei, ohneTitel));
        REQUIRE(loadChord(frei, geholt));
        CHECK(geholt.title == QStringLiteral("g_shape"));
    }

    TEST_CASE("Loop Akkord 26b: die mitgelieferten Vorlagen — Zahl je Ordner, jede liest sich und klingt ihre Art")
    {
        // die Zahl je Ordner aus `asset/loop/chords/make_chords.py` (wer neu erzeugt, stellt sie nach)
        struct Ordner
        {
            const char* name;
            int zahl;
            std::vector<int> leer;  // leer = Voicings
            bool gerechnet;
        };
        const std::vector<Ordner> ordner = {
            {"guitar", 2069, {40, 45, 50, 55, 59, 64}, false}, {"ukulele", 2114, {67, 60, 64, 69}, false},
            {"drop_d", 468, {38, 45, 50, 55, 59, 64}, true},   {"bass", 426, {28, 33, 38, 43}, true},
            {"violin", 420, {55, 62, 69, 76}, true},           {"voicings", 876, {}, false},
            // seit S240 (34k-8f, GR1 a): Laute und Oud des Kerns, gerechnet bis zum 12. Bund
            {"lute", 468, {38, 41, 43, 48, 53, 57, 62, 67}, true}, {"oud", 468, {36, 41, 45, 50, 55, 60}, true},
        };
        // die Arten der gerechneten Griffbilder (wie ABSTAENDE im Skript; Lehrbuchwissen)
        const std::map<QString, std::vector<int>> abstaende = {
            {QStringLiteral("major"), {0, 4, 7}},  {QStringLiteral("minor"), {0, 3, 7}},    {QStringLiteral("7"), {0, 4, 7, 10}},
            {QStringLiteral("maj7"), {0, 4, 7, 11}}, {QStringLiteral("m7"), {0, 3, 7, 10}}, {QStringLiteral("sus2"), {0, 2, 7}},
            {QStringLiteral("sus4"), {0, 5, 7}},   {QStringLiteral("dim"), {0, 3, 6}},      {QStringLiteral("aug"), {0, 4, 8}},
            {QStringLiteral("m7b5"), {0, 3, 6, 10}}, {QStringLiteral("6"), {0, 4, 7, 9}},   {QStringLiteral("m6"), {0, 3, 7, 9}},
            {QStringLiteral("add9"), {0, 4, 7, 14}},
        };
        const QDir basis(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/chords")));
        // seit S167 (AK1 a) nur Sammlungen, keine Ordner mit einzelnen Dateien mehr
        CHECK(basis.entryList({QStringLiteral("*.lvchords")}, QDir::Files).size() == static_cast<int>(ordner.size()));
        CHECK(basis.entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
        int zusammen = 0;
        for (const Ordner& o : ordner)
        {
            CAPTURE(o.name);
            ChordCollection sammlung;
            REQUIRE(loadChordCollection(basis.filePath(QLatin1String(o.name) + QLatin1String(kChordCollectionExtension)), sammlung));
            CHECK(sammlung.name == QLatin1String(o.name));
            CHECK(sammlung.emptyStrings == o.leer);
            CHECK_FALSE(sammlung.description.isEmpty());
            CHECK(static_cast<int>(sammlung.chords.size()) == o.zahl);
            zusammen += static_cast<int>(sammlung.chords.size());
            StringSet saiten;
            saiten.openNote = o.leer;
            for (const Chord& a : sammlung.chords)
            {
                CAPTURE(a.name.toStdString());
                CHECK(a.name.startsWith(QLatin1String(o.name) + QLatin1Char('/')));
                CHECK(isOwnName(a.name.section(QLatin1Char('/'), 1)));
                CHECK(a.origin == (o.gerechnet ? QString::fromLatin1(kOriginComputed) : QString()));
                if (o.leer.empty())
                {
                    CHECK_FALSE(a.isChordDiagram());
                    CHECK(tonesOfVoicing(a, 48).has_value());
                    continue;
                }
                REQUIRE(a.emptyStrings == o.leer);
                const auto toene = tonesOfChordDiagram(a, saiten);
                REQUIRE(toene.has_value());
                if (!o.gerechnet) continue;
                // gerechnet (S-T4 a): nur Toene der Art, der Grundton im Bass, hoechstens vier Buende
                REQUIRE(abstaende.count(a.art) == 1);
                std::vector<int> stufen;
                for (const int s : abstaende.at(a.art)) stufen.push_back((a.rootNote + s) % 12);
                int tiefster = 1000;
                for (const ChordTone& t : *toene)
                {
                    CHECK(std::find(stufen.begin(), stufen.end(), t.pitch % 12) != stufen.end());
                    tiefster = std::min(tiefster, t.pitch);
                }
                CHECK(tiefster % 12 == a.rootNote);
                int tief = 99;
                int hoch = 0;
                for (const int b : a.frets)
                    if (b > 0)
                    {
                        tief = std::min(tief, b);
                        hoch = std::max(hoch, b);
                    }
                CHECK(hoch - std::min(tief, hoch) <= 3);
            }
        }
        CHECK(zusammen == 7309);

        // bekannte Griffe: C-Dur in der ersten Lage (chords-db x32010), ein Voicing — das Programm
        // findet sie bei der Nennung `<sammlung>/<name>` (vom Arbeitsordner aus)
        Chord c;
        REQUIRE(getChord(QStringLiteral("guitar/c_major_1"), c));
        CHECK(c.frets == std::vector<int>{-1, 3, 2, 0, 1, 0});
        CHECK(c.title == QStringLiteral("C"));
        CHECK(c.description == QStringLiteral("Position 1, open"));
        Chord g7;
        REQUIRE(getChord(QStringLiteral("voicings/g_7_inv1"), g7));
        CHECK(g7.title == QStringLiteral("G7"));
        CHECK(g7.intervals == std::vector<int>{0, 3, 6, 8});  // B D F G
        Chord fehlt;
        CHECK_FALSE(getChord(QStringLiteral("guitar/kein_akkord"), fehlt));
        CHECK_FALSE(getChord(QStringLiteral("keine_sammlung/c_major_1"), fehlt));

        CHECK(static_cast<int>(bundledChords().size()) == zusammen);
        // je Stimmung nur ihre Sammlung — gleich dem Filter ueber alle
        CHECK(bundledChords(gitarre()) == fittingChords(bundledChords(), gitarre()));
        CHECK(bundledChords(gitarre()).size() == 2069);
        CHECK(bundledChords(StringSet{}) == fittingChords(bundledChords(), StringSet{}));
        CHECK(bundledChords(StringSet{}).size() == 876);
        StringSet fremd;
        fremd.openNote = {41, 46, 51, 56, 60, 65};  // eine Stimmung ohne Sammlung
        CHECK(bundledChords(fremd).empty());
    }

    TEST_CASE("Loop Akkord AK1: die Sammlung .lvchords — Kopf, Stimmung, was wegfaellt")
    {
        const QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const auto schreibe = [&](const QString& name, const QByteArray& text) {
            const QString pfad = ordner.filePath(name);
            QFile datei(pfad);
            REQUIRE(datei.open(QIODevice::WriteOnly));
            datei.write(text);
            return pfad;
        };
        const QByteArray griff = R"("format": "lumiviz-chord", "version": 1, "root": "C", "type": "major")";
        const QString pfad = schreibe(QStringLiteral("probe.lvchords"), QByteArray(R"({
    "format": "lumiviz-chord-collection", "version": 1, "description": "Probe", "open": [40, 45, 50, 55, 59, 64],
    "chords": [
        {"name": "c_eins", )") + griff + R"(, "title": "C", "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "c_eins", )" + griff + R"(, "title": "doppelt", "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "andere_stimmung", )" + griff + R"(, "strings": {"open": [38, 45, 50, 55, 59, 64], "frets": [0, 3, 2, 0, 1, 0]}},
        {"name": "voicing_hier", )" + griff + R"(, "voicing": [0, 4, 7]},
        {"name": "Kein Name", )" + griff + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}},
        {"name": "ohne_titel", )" + griff + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}}
    ]
})");
        ChordCollection s;
        REQUIRE(loadChordCollection(pfad, s));
        CHECK(s.name == QStringLiteral("probe"));
        CHECK(s.description == QStringLiteral("Probe"));
        CHECK(s.emptyStrings == std::vector<int>{40, 45, 50, 55, 59, 64});
        // der doppelte, die fremde Stimmung, das Voicing in einer Sammlung mit Stimmung, der Name ohne Nennung: weg
        REQUIRE(s.chords.size() == 2);
        CHECK(s.chords[0].name == QStringLiteral("probe/c_eins"));
        CHECK(s.chords[0].title == QStringLiteral("C"));
        CHECK(s.chords[1].title == QStringLiteral("ohne_titel"));

        // Voicings: ohne `open`, ein Griffbild faellt weg
        REQUIRE(loadChordCollection(schreibe(QStringLiteral("v.lvchords"), QByteArray(R"({"format": "lumiviz-chord-collection", "version": 1,
            "chords": [{"name": "c_root", )") + griff + R"(, "voicing": [0, 4, 7]},
                       {"name": "griff", )" + griff + R"(, "strings": {"open": [40, 45, 50, 55, 59, 64], "frets": [-1, 3, 2, 0, 1, 0]}}]})"),
                                   s));
        CHECK(s.emptyStrings.empty());
        REQUIRE(s.chords.size() == 1);
        CHECK(s.chords[0].intervals == std::vector<int>{0, 4, 7});

        // eine Fassung von morgen, ein fremdes Format, kein JSON
        bool zuNeu = false;
        CHECK_FALSE(loadChordCollection(schreibe(QStringLiteral("neu.lvchords"),
                                                R"({"format": "lumiviz-chord-collection", "version": 2, "chords": []})"),
                                       s, &zuNeu));
        CHECK(zuNeu);
        CHECK_FALSE(loadChordCollection(schreibe(QStringLiteral("fremd.lvchords"), R"({"format": "lumiviz-chord", "version": 1})"), s));
        CHECK_FALSE(loadChordCollection(schreibe(QStringLiteral("kaputt.lvchords"), "{ kein json"), s));
        CHECK(s.name == QStringLiteral("v"));  // bleibt, wenn nichts gelesen wurde
    }

    TEST_CASE("Loop Akkord 26a: Datensicherung und Publish kennen die Akkorde")
    {
        namespace ds = lumi::core::databackup;
        namespace pk = lumi::package;
        const ds::Area* bereich = ds::findArea(QStringLiteral("chords"));
        REQUIRE(bereich != nullptr);
        CHECK(bereich->title == QStringLiteral("Chords"));
        CHECK(bereich->folder == QStringList{QStringLiteral("chords")});
        CHECK(bereich->initiallyOn);

        CHECK(pk::kindOfFile(QStringLiteral("a/b.LVCHORD")) == pk::Art::Chord);
        CHECK(pk::artText(pk::Art::Chord) == QStringLiteral("lvchord"));

        // ein eigener Akkord als Hauptding: er nennt nichts, heisst beim Empfaenger wie hier
        EigenerOrdner wegwerf;
        const QString datei = ownChordFile(QStringLiteral("mein_c"));
        REQUIRE(saveChord(datei, cDur()));
        const pk::FoundItem fund = pk::collect(datei);
        REQUIRE(fund.ok);
        CHECK(fund.art == pk::Art::Chord);
        CHECK(fund.title == QStringLiteral("C major"));
        CHECK(fund.mainName == QStringLiteral("mein_c"));
        CHECK(fund.dependencies.empty());
        CHECK(fund.bundled.empty());
        CHECK(fund.missing.empty());
        // nicht lesbar: kein Fund
        QFile kaputt(wegwerf.ordner.filePath(QStringLiteral("kaputt.lvchord")));
        REQUIRE(kaputt.open(QIODevice::WriteOnly));
        kaputt.write("{");
        kaputt.close();
        CHECK_FALSE(pk::collect(kaputt.fileName()).ok);
    }
}
