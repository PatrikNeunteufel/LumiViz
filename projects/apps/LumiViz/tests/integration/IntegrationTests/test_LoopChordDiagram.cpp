/**
 ****************************************************************************************
 * @file   test_LoopChordDiagram.cpp
 * @brief  Tabs and chords, stage 26e-1: the name from the tones (S-T11 a L), the
 *         shifting on the fretboard (S-T8 a F) and the chord diagram as an image
 *         (S-T8 a D, E) — docs/audio/Saiten_Konzept.md §1
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The names and the position without a Qt application; the image with one. The bundled
 * templates are read from the working folder — start the test exe from the project
 * root. `LUMIVIZ_CHORD_DIAGRAM_IMAGE=<datei.png>` stores a sheet with chord diagrams.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Chord.hpp"
#include "loop/ChordDiagramImage.hpp"

#include "LoopWithoutEngine.hpp"  // repoRoot

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QPainter>
#include <QPalette>

#include <algorithm>
#include <set>
#include <vector>

using namespace lumi::loop;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

const std::vector<int> kGuitar = {40, 45, 50, 55, 59, 64};

Chord grip(std::vector<int> frets, std::vector<int> finger = {}, std::vector<int> barre = {})
{
    Chord a;
    a.emptyStrings = kGuitar;
    a.frets = std::move(frets);
    a.finger = std::move(finger);
    a.barre = std::move(barre);
    sanitizeChord(a);
    return a;
}

std::vector<int> tonesOf(const Chord& a)
{
    StringSet s;
    s.openNote = a.emptyStrings;
    std::vector<int> h;
    if (const auto tones = tonesOfChordDiagram(a, s))
        for (const ChordTone& t : *tones) h.push_back(t.pitch);
    return h;
}

const ChordKind* kindNamed(const QString& name)
{
    for (const ChordKind& kind : chordKinds())
        if (kind.name == name) return &kind;
    return nullptr;
}

int pitchClasses(const std::vector<int>& steps, int rootNote = 0)
{
    int k = 0;
    for (const int s : steps) k |= 1 << ((((s - rootNote) % 12) + 12) % 12);
    return k;
}

}  // namespace

TEST_CASE("Loop chord diagram 26e-1: the name from the tones")
{
    // C major open x32010: C3 E3 G3 C4 E4
    CHECK(detectChord(tonesOf(grip({-1, 3, 2, 0, 1, 0}))) == ChordName{0, QStringLiteral("major"), -1});
    // E-Dur, Am, G7, Dm7
    CHECK(detectChord(tonesOf(grip({0, 2, 2, 1, 0, 0}))) == ChordName{4, QStringLiteral("major"), -1});
    CHECK(detectChord(tonesOf(grip({-1, 0, 2, 2, 1, 0}))) == ChordName{9, QStringLiteral("minor"), -1});
    CHECK(detectChord(tonesOf(grip({3, 2, 0, 0, 0, 1}))) == ChordName{7, QStringLiteral("7"), -1});
    CHECK(detectChord(tonesOf(grip({-1, -1, 0, 2, 1, 1}))) == ChordName{2, QStringLiteral("m7"), -1});
    // C/E: the same tones, E in the bass — and Am/G
    CHECK(detectChord(tonesOf(grip({0, 3, 2, 0, 1, 0}))) == ChordName{0, QStringLiteral("major"), 4});
    CHECK(detectChord(tonesOf(grip({3, 0, 2, 2, 1, 0}))) == ChordName{9, QStringLiteral("minor"), 7});
    // A/G#: the bass does not belong to the chord (chords-db a_over_ab_1, 442255)
    CHECK(detectChord(tonesOf(grip({4, 4, 2, 2, 5, 5}))) == ChordName{9, QStringLiteral("major"), 8});
    // C6 against Am7 — the same sound, the bass decides
    CHECK(detectChord({48, 52, 55, 57}) == ChordName{0, QStringLiteral("6"), -1});
    CHECK(detectChord({45, 48, 52, 55}) == ChordName{9, QStringLiteral("m7"), -1});
    // C-E-A: Am/C, not C6 without the fifth
    CHECK(detectChord({48, 52, 57}) == ChordName{9, QStringLiteral("minor"), 0});
    // C7 without the fifth, Cmaj9 without the fifth
    CHECK(detectChord({48, 52, 58}) == ChordName{0, QStringLiteral("7"), -1});
    CHECK(detectChord({48, 52, 59, 62}) == ChordName{0, QStringLiteral("maj9"), -1});
    // a triad without the fifth is not a chord; two classes are not either (power chord)
    CHECK_FALSE(detectChord({48, 52, 60}).has_value());
    CHECK_FALSE(detectChord({40, 47, 52}).has_value());
    CHECK_FALSE(detectChord({}).has_value());
    // a cluster: nothing
    CHECK_FALSE(detectChord({48, 49, 50, 51}).has_value());

    CHECK(chordSymbol({0, QStringLiteral("major"), -1}) == QStringLiteral("C"));
    CHECK(chordSymbol({9, QStringLiteral("minor"), 7}) == QStringLiteral("Am/G"));
    CHECK(chordSymbol({10, QStringLiteral("7b9"), -1}) == QStringLiteral("Bb7b9"));
    CHECK(chordKindText({0, QStringLiteral("major"), 4}) == QStringLiteral("/E"));
    CHECK(chordKindText({9, QStringLiteral("minor"), 7}) == QStringLiteral("m/G"));
    CHECK(chordKindText({0, QStringLiteral("maj7"), -1}) == QStringLiteral("maj7"));
}

TEST_CASE("Loop chord diagram 26e-1: the file of the kinds (S-T13 a)")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const auto write = [&](const QByteArray& content) {
        const QString filePath = QDir(folder.path()).filePath(QStringLiteral("types.json"));
        QFile file(filePath);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write(content);
        return filePath;
    };
    std::vector<ChordKind> kinds;
    REQUIRE(loadChordKinds(write(R"({"format": "lumiviz-chord-types", "version": 1, "types": [
        {"name": "major", "steps": [0, 4, 7]}, {"name": "9", "steps": [0, 4, 7, 10, 14]}]})"),
                            kinds));
    REQUIRE(kinds.size() == 2);
    CHECK(kinds[1].name == QStringLiteral("9"));
    CHECK(kinds[1].degrees == std::vector<int>{0, 4, 7, 10, 14});
    // not valid — and then what was there stays
    for (const char* wrongButton : {
             R"({"format": "lumiviz-chord", "version": 1, "types": [{"name": "major", "steps": [0, 4, 7]}]})",
             R"({"format": "lumiviz-chord-types", "version": 2, "types": [{"name": "major", "steps": [0, 4, 7]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": []})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "", "steps": [0, 4, 7]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "x", "steps": [4, 7]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "x", "steps": [0, 7, 4]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "x", "steps": [0, 4, 4]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "x", "steps": [0, 60]}]})",
             R"({"format": "lumiviz-chord-types", "version": 1, "types": [{"name": "x", "steps": [0, 4]}, {"name": "x", "steps": [0, 3]}]})",
             "kein JSON"})
    {
        CAPTURE(wrongButton);
        CHECK_FALSE(loadChordKinds(write(wrongButton), kinds));
        CHECK(kinds.size() == 2);
    }
    CHECK_FALSE(loadChordKinds(QDir(folder.path()).filePath(QStringLiteral("fehlt.json")), kinds));

    // the program reads the bundled one: 45 kinds, major and minor first
    REQUIRE(chordKinds().size() == 45);
    CHECK(chordKinds()[0].name == QStringLiteral("major"));
    CHECK(chordKinds()[1].name == QStringLiteral("minor"));
}

TEST_CASE("Loop chord diagram 26e-1: the kinds against the bundled templates")
{
    // each kind once, ascending, with the root note
    std::set<QString> names;
    for (const ChordKind& kind : chordKinds())
    {
        CAPTURE(kind.name.toStdString());
        CHECK(names.insert(kind.name).second);
        REQUIRE(!kind.degrees.empty());
        CHECK(kind.degrees.front() == 0);
        CHECK(std::is_sorted(kind.degrees.begin(), kind.degrees.end()));
    }

    const QDir basis(looptest::repoRoot().filePath(QStringLiteral("asset/loop/chords")));
    // the program knows every kind of the templates — except alt and 7sg (without a common meaning)
    const auto kindWithoutBass = [](const QString& kind) {
        const QString front = kind.section(QLatin1Char('/'), 0, 0);
        return front.isEmpty() ? QStringLiteral("major") : front == QLatin1String("m") ? QStringLiteral("minor") : front;
    };
    int computed = 0;
    int voicings = 0;
    int asSlash = 0;
    int complete = 0;
    int completelyDetected = 0;
    int all = 0;
    int allDetected = 0;
    for (const char* name : {"guitar", "ukulele", "drop_d", "bass", "violin", "voicings"})
    {
        ChordCollection collection;
        REQUIRE(loadChordCollection(basis.filePath(QLatin1String(name) + QLatin1String(kChordCollectionExtension)), collection));
        for (const Chord& a : collection.chords)
        {
            CAPTURE(a.name.toStdString());
            const QString kind = kindWithoutBass(a.kind);
            if (kind == QLatin1String("alt") || kind == QLatin1String("7sg")) continue;
            const ChordKind* known = kindNamed(kind);
            CHECK(known != nullptr);
            if (known == nullptr) continue;

            std::vector<int> h;
            if (a.isChordDiagram())
                h = tonesOf(a);
            else
            {
                // a voicing names its tones above the lowest — which tone of the kind is at the bottom
                // (inversion, drop 2) is not in the file: shift so that the classes form the kind
                int bottom = -1;
                for (int o = 0; o < 12 && bottom < 0; ++o)
                    if (pitchClasses(a.intervals, -o) == pitchClasses(known->degrees)) bottom = o;
                REQUIRE(bottom >= 0);
                if (const auto t = tonesOfVoicing(a, 48 + a.rootNote + bottom))
                    for (const ChordTone& tone : *t) h.push_back(tone.pitch);
            }
            REQUIRE(!h.empty());
            const int bass = *std::min_element(h.begin(), h.end()) % 12;
            const std::optional<ChordName> name = detectChord(h);

            if (a.origin == QLatin1String(kOriginComputed) || !a.isChordDiagram())
            {
                // computed (S-T4 a) and the voicings (26b): from the same intervals — the name is right
                if (bass == a.rootNote)
                {
                    (a.isChordDiagram() ? computed : voicings) += 1;
                    REQUIRE(name.has_value());
                    if (name->bass >= 0)
                    {
                        // without the fifth it is heard as a slash (C-E-A of a C6 is Am/C): the same tones
                        ++asSlash;
                        CHECK(a.isChordDiagram());
                        continue;
                    }
                    CHECK(name == ChordName{a.rootNote, kind, -1});
                }
                else if (kind == QLatin1String("major") || kind == QLatin1String("minor"))
                    CHECK(name == ChordName{a.rootNote, kind, bass});
                continue;
            }
            // chords-db: a complete position with the root note in the bass is named as in the source —
            // unless an earlier kind forms the same classes (7b9#5 and b13b9)
            ++all;
            if (name && name->rootNote == a.rootNote && name->kind == kind) ++allDetected;
            int inGrip = 0;
            for (const int tone : h) inGrip |= 1 << (((tone - a.rootNote) % 12 + 12) % 12);
            if (bass != a.rootNote || inGrip != pitchClasses(known->degrees) || a.kind.contains(QLatin1Char('/'))) continue;
            const ChordKind* first = nullptr;
            for (const ChordKind& other : chordKinds())
                if (pitchClasses(other.degrees) == inGrip)
                {
                    first = &other;
                    break;
                }
            if (first != known) continue;
            ++complete;
            CHECK(name == ChordName{a.rootNote, kind, -1});
            if (name == ChordName{a.rootNote, kind, -1}) ++completelyDetected;
        }
    }
    MESSAGE("computed " << computed << " (of these heard as slash " << asSlash << "), Voicings " << voicings << "; chords-db complete with the root in the bass "
                         << completelyDetected << " / " << complete << ", all placements recognized with their name " << allDetected
                         << " / " << all);
    CHECK(computed > 1000);
    CHECK(voicings >= 19 * 12);
    CHECK(complete > 500);
}

TEST_CASE("Loop chord diagram 26e-1: shifted on the fretboard")
{
    // C major open x32010, two frets higher: x54232 — the open strings are fretted
    const Chord c = grip({-1, 3, 2, 0, 1, 0}, {0, 3, 2, 0, 1, 0});
    const std::optional<Chord> d = shiftedChordDiagram(c, 2);
    REQUIRE(d.has_value());
    CHECK(d->frets == std::vector<int>{-1, 5, 4, 2, 3, 2});
    CHECK(d->finger == c.finger);
    CHECK(tonesOf(*d) == std::vector<int>{50, 54, 57, 62, 66});  // D-Dur
    CHECK(detectChord(tonesOf(*d)) == ChordName{2, QStringLiteral("major"), -1});
    // the barre moves along; not below the nut
    const Chord f = grip({1, 3, 3, 2, 1, 1}, {1, 3, 4, 2, 1, 1}, {1});
    CHECK(shiftedChordDiagram(f, 2)->barre == std::vector<int>{3});
    CHECK_FALSE(shiftedChordDiagram(f, -1).has_value());
    CHECK_FALSE(shiftedChordDiagram(c, kFretsMax).has_value());
    Chord v;
    v.intervals = {0, 4, 7};
    CHECK_FALSE(shiftedChordDiagram(v, 1).has_value());
    // the same rule as in the notes
    StringSet s;
    s.openNote = kGuitar;
    for (int n = 0; n < 6; ++n)
        CHECK(tonesOfChordDiagram(c, s, n).has_value() == shiftedChordDiagram(c, n).has_value());
}

TEST_CASE("Loop chord diagram 26e-1: which frets; where the dots are; what a click hits")
{
    CHECK(chordDiagramWindow(grip({-1, 3, 2, 0, 1, 0})) == ChordDiagramWindow{1, 4});
    CHECK(chordDiagramWindow(grip({-1, -1, -1, -1, -1, -1})) == ChordDiagramWindow{1, 4});
    CHECK(chordDiagramWindow(grip({8, 10, 10, 9, 8, 8})) == ChordDiagramWindow{8, 4});
    CHECK(chordDiagramWindow(grip({-1, 3, 5, 5, 5, 3})) == ChordDiagramWindow{3, 4});
    CHECK(chordDiagramWindow(grip({-1, 7, 0, 0, 12, 0})) == ChordDiagramWindow{7, 6});  // wide: as many as needed

    const ChordDiagramPlacement placement(QRectF(20, 40, 100, 160), 6, ChordDiagramWindow{1, 4});
    CHECK(placement.xOfString(0) == doctest::Approx(20));
    CHECK(placement.xOfString(5) == doctest::Approx(120));
    CHECK(placement.yOfLine(0) == doctest::Approx(40));   // the nut
    CHECK(placement.yOfLine(4) == doctest::Approx(200));
    CHECK(placement.point(1, 3).y() == doctest::Approx(140));  // between the line below the 2nd and the 3rd fret
    for (int stringIndex = 0; stringIndex < 6; ++stringIndex)
        for (int fret = 1; fret <= 4; ++fret)
            CHECK(placement.hits(placement.point(stringIndex, fret)) == ChordDiagramPlacement::Match{stringIndex, fret});
    CHECK(placement.hits(placement.top(2)) == ChordDiagramPlacement::Match{2, 0});
    CHECK_FALSE(placement.hits(QPointF(0, 100)).has_value());
    CHECK_FALSE(placement.hits(QPointF(70, 230)).has_value());
    const ChordDiagramPlacement high(QRectF(0, 0, 100, 100), 6, ChordDiagramWindow{8, 4});
    CHECK(high.hits(high.point(0, 8)) == ChordDiagramPlacement::Match{0, 8});
    CHECK(high.hits(high.point(5, 11)) == ChordDiagramPlacement::Match{5, 11});
}

TEST_CASE("Loop chord diagram 26e-1: the image — dots; barre; × and ○ (LUMIVIZ_CHORD_DIAGRAM_IMAGE)")
{
    Application application;
    QPalette palette;
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Text, Qt::black);
    palette.setColor(QPalette::Highlight, QColor(0x37, 0x8A, 0xDD));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    const auto paint = [&](const Chord& a, ChordDiagramSize g, QSize size) {
        QImage image(size, QImage::Format_ARGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        drawChordDiagram(p, QRectF(QPointF(0, 0), QSizeF(size)), a, g, palette);
        p.end();
        return image;
    };
    const auto blue = [](QRgb color) { return qBlue(color) > 180 && qRed(color) < 120; };

    // C major open: dots on A3, D2, B1, none elsewhere
    const Chord c = grip({-1, 3, 2, 0, 1, 0}, {0, 3, 2, 0, 1, 0});
    for (const ChordDiagramSize g : {ChordDiagramSize::Small, ChordDiagramSize::Large})
    {
        const QSize size = g == ChordDiagramSize::Small ? QSize(56, 64) : QSize(160, 190);
        const QImage image = paint(c, g, size);
        const ChordDiagramPlacement placement = chordDiagramPlacementIn(QRectF(QPointF(0, 0), QSizeF(size)), c, g);
        const auto at = [&](QPointF o) { return image.pixel(o.toPoint()); };
        // inside the dot, beside the center (the finger is shown there in large type)
        const QPointF beside(-placement.radius() * 0.7, 0.0);
        CHECK(blue(at(placement.point(1, 3) + beside)));
        CHECK(blue(at(placement.point(2, 2) + beside)));
        CHECK(blue(at(placement.point(4, 1) + beside)));
        CHECK_FALSE(blue(at(placement.point(3, 1) + beside)));
        CHECK_FALSE(blue(at(placement.point(0, 3) + beside)));
        // × above the low E string: dark in the center; ○ above the G string: bright in the center
        int dark = 255;
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy) dark = std::min(dark, qGray(at(placement.top(0) + QPointF(dx, dy))));
        CHECK(dark < 128);
        CHECK(qGray(at(placement.top(3))) > 200);
        // the nut is dark, between the strings
        CHECK(qGray(at(QPointF((placement.xOfString(2) + placement.xOfString(3)) / 2.0, placement.yOfLine(0)))) < 100);
    }
    // F major with a barre at the 1st fret: the bar fills the space between the strings
    const Chord f = grip({1, 3, 3, 2, 1, 1}, {1, 3, 4, 2, 1, 1}, {1});
    {
        const QSize size(160, 190);
        const QImage image = paint(f, ChordDiagramSize::Large, size);
        const ChordDiagramPlacement placement = chordDiagramPlacementIn(QRectF(QPointF(0, 0), QSizeF(size)), f, ChordDiagramSize::Large);
        const QPointF between((placement.xOfString(3) + placement.xOfString(4)) / 2.0, placement.point(0, 1).y());
        CHECK(blue(image.pixel(between.toPoint())));
    }
    // a voicing draws nothing
    {
        Chord v;
        v.intervals = {0, 4, 7};
        const QImage image = paint(v, ChordDiagramSize::Large, QSize(60, 60));
        CHECK(image.pixel(30, 30) == qRgb(255, 255, 255));
    }

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CHORD_DIAGRAM_IMAGE"); !target.isEmpty())
    {
        // a sheet: the positions of C, Cm, C7, F and Bb of the guitar — small and large
        std::vector<Chord> showWindow;
        for (const Chord& a : bundledChords())
            if (a.name.startsWith(QLatin1String("guitar/")) &&
                (a.name.startsWith(QLatin1String("guitar/c_major_")) || a.name.startsWith(QLatin1String("guitar/c_minor_")) ||
                 a.name.startsWith(QLatin1String("guitar/c_7_")) || a.name.startsWith(QLatin1String("guitar/f_major_")) ||
                 a.name.startsWith(QLatin1String("guitar/bb_major_"))))
                showWindow.push_back(a);
        const int columns = 5;
        const QSize tiny(64, 74);
        const QSize large(170, 200);
        const int rows = (static_cast<int>(showWindow.size()) + columns - 1) / columns;
        QImage sheet(columns * (tiny.width() + 8 + large.width() + 16), rows * (large.height() + 24), QImage::Format_ARGB32);
        sheet.fill(Qt::white);
        QPainter p(&sheet);
        for (std::size_t i = 0; i < showWindow.size(); ++i)
        {
            const int x = static_cast<int>(i % columns) * (tiny.width() + 8 + large.width() + 16);
            const int y = static_cast<int>(i / columns) * (large.height() + 24);
            drawChordDiagram(p, QRectF(x, y + 18, tiny.width(), tiny.height()), showWindow[i], ChordDiagramSize::Small, palette);
            drawChordDiagram(p, QRectF(x + tiny.width() + 8, y + 18, large.width(), large.height()), showWindow[i],
                             ChordDiagramSize::Large, palette);
            p.setPen(Qt::black);
            p.drawText(QPointF(x + 2, y + 14), showWindow[i].title + QStringLiteral(" · ") + showWindow[i].name.section(QLatin1Char('/'), 1));
        }
        p.end();
        CHECK(sheet.save(target));
        MESSAGE("Chord diagrams: " << target.toStdString() << " (" << showWindow.size() << ")");
    }
}
