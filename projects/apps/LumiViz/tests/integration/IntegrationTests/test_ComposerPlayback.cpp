/**
 ****************************************************************************************
 * @file   test_ComposerWiedergabe.cpp
 * @brief  Composer, Stufe C1b: Datenmodell, Datei `.lvcomp`, Uhr und Wiedergabe
 *         ohne Panel (docs/ui/Composer_Konzept.md §4–§6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Der Kern der Stufe: an einer Stelle der Zeitachse zeigt das Bild die
 * erwarteten Clips mit den erwarteten Pegeln — beim Durchlauf wie nach einem
 * Sprung. Dazu Vorwaermen, Entladen und die Karaoke-Ebene einmal darueber.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Editing.hpp"  // fuegeKanalEin, loescheKanal (Kanalfarben S100)
#include "composer/Composition.hpp"
#include "composer/Clock.hpp"
#include "composer/Playback.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <cmath>

using namespace lumi::multieffect;
using namespace lumi::composer;

namespace
{

struct Gl
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QGuiApplication app{argc, argv};
    QOpenGLContext ctx;
    QOffscreenSurface surface;
    bool good = false;

    Gl()
    {
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        if (!ctx.create()) return;
        surface.setFormat(ctx.format());
        surface.create();
        good = surface.isValid() && ctx.makeCurrent(&surface);
    }
};

/// Preset-Datei, die das Bild einfarbig fuellt.
QString colorPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

/// Preset-Datei mit eigenem Zustand: wandernde Balken und Feedback.
QString barPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;
    ChainNode beam;
    beam.params = DebugBarsParams{color, -2.5f};
    ChainNode blit;
    blit.params = BlitterFeedbackParams{};
    root.children = {clear, beam, blit};
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

VisualClip clip(const QString& file, std::int64_t start, std::int64_t end,
                MixMode art = MixMode::Normal)
{
    VisualClip c;
    c.file = file;
    c.startMs = start;
    c.endMs = end;
    c.mixMode = art;
    return c;
}

Channel visualChannel(const QString& name, std::vector<VisualClip> clips)
{
    Channel k;
    k.art = ChannelKind::Visual;
    k.name = name;
    k.clips = std::move(clips);
    return k;
}

int different(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

}  // namespace

TEST_SUITE("ComposerPlayback")
{
    // -------------------------------------------------------------------------
    // Modell (ohne GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b Model: level curve — full without points; between points by the curve shape; fades")
    {
        VisualClip c = clip(QStringLiteral("x.lvfx"), 1000, 5000);
        CHECK(c.durationMs() == 4000);
        CHECK(c.levelAt(0) == doctest::Approx(1.0));     // keine Kurve = voller Pegel
        CHECK(c.levelAt(2500) == doctest::Approx(1.0));

        // eine Punktliste, wie alte Dateien sie tragen
        fromOldPoints(c, {{1000, 0.2, CurveShape::Linear}, {3000, 0.8, CurveShape::Linear}});
        CHECK(c.levelAt(0) == doctest::Approx(0.2));      // vor dem ersten Punkt: dessen Pegel
        CHECK(c.levelAt(1000) == doctest::Approx(0.2));
        CHECK(c.levelAt(2000) == doctest::Approx(0.5));   // linear in der Mitte
        CHECK(c.levelAt(3000) == doctest::Approx(0.8));
        CHECK(c.levelAt(4000) == doctest::Approx(0.8));   // nach dem letzten: der letzte

        // die Formen: gleiche Endpunkte, anderer Weg
        CHECK(curveValue(CurveShape::Linear, 0.5) == doctest::Approx(0.5));
        CHECK(curveValue(CurveShape::SCurve, 0.5) == doctest::Approx(0.5));
        CHECK(curveValue(CurveShape::SCurve, 0.25) < 0.25);
        CHECK(curveValue(CurveShape::EaseIn, 0.5) == doctest::Approx(0.25));
        CHECK(curveValue(CurveShape::EaseOut, 0.5) == doctest::Approx(0.75));
        CHECK(curveValue(CurveShape::Exponential, 0.5) == doctest::Approx(0.125));
        CHECK(curveValue(CurveShape::Hold, 0.99) == doctest::Approx(0.0));
        CHECK(curveValue(CurveShape::Hold, 1.0) == doctest::Approx(1.0));
        for (int f = 0; f < kCurveShapes; ++f)
        {
            CHECK(curveValue(static_cast<CurveShape>(f), 0.0) == doctest::Approx(0.0));
            CHECK(curveValue(static_cast<CurveShape>(f), 1.0) == doctest::Approx(1.0));
        }
        fromOldPoints(c, {{0, 0.0, CurveShape::EaseIn}, {2000, 1.0, CurveShape::Linear}});
        CHECK(c.in.durationMs == 2000);  // das Muster einer Einblendung
        CHECK(c.levelAt(1000) == doctest::Approx(0.25));

        // Ein- und Ausblenden
        c.setFades(1000, 2000);
        CHECK(c.levelAt(0) == doctest::Approx(0.0));
        CHECK(c.levelAt(500) == doctest::Approx(0.5));
        CHECK(c.levelAt(1000) == doctest::Approx(1.0));
        CHECK(c.levelAt(1500) == doctest::Approx(1.0));
        CHECK(c.levelAt(3000) == doctest::Approx(0.5));
        CHECK(c.levelAt(4000) == doctest::Approx(0.0));
        c.setFades(0, 1000);  // nur ausblenden
        CHECK(c.levelAt(0) == doctest::Approx(1.0));
        CHECK(c.levelAt(3500) == doctest::Approx(0.5));
        c.setFades(3000, 3000);  // laenger als der Clip: treffen sich in der Mitte
        CHECK(c.levelAt(2000) == doctest::Approx(1.0));
        CHECK(c.levelAt(1000) == doctest::Approx(0.5));
        CHECK(c.levelAt(3000) == doctest::Approx(0.5));
        c.setFades(0, 0);
        CHECK(c.isFullLevel());

        // Befund Patrik S99 („unsichtbar einfahren, spaeter einblenden, oben bleiben"),
        // Beleg S100: das geht mit EINEM Stueck am Clip-Anfang, dessen Form unten
        // beginnt — es haelt den Pegel auf null und hebt ihn dann auf den Grundpegel;
        // dahinter gilt der Grundpegel, die Ausblendung wirkt wie gewohnt. Ohne Flipped.
        Clip late = clip(QStringLiteral("a.lvfx"), 5000, 25000);  // 20 s
        ClipSegment moveIn;
        moveIn.extentMs = 10000;
        moveIn.placement = 0.25;  // Mitte bei 5 s: das Stueck liegt auf [0, 10 s)
        moveIn.form.art = FormArt::Piece;
        moveIn.form.points = {ShapePoint{0.0, 0.0}, ShapePoint{0.6, 0.0}, ShapePoint{1.0, 1.0}};
        moveIn.form.sanitize();
        REQUIRE(moveIn.form.points.size() == 3);
        CHECK(moveIn.form.points.front().y == doctest::Approx(0.0));  // `richte` laesst das Ende unten
        late.pieces.push_back(moveIn);
        late.out.durationMs = 2000;
        CHECK(late.levelAt(0) == doctest::Approx(0.0));      // der Clip laeuft, unsichtbar
        CHECK(late.levelAt(3000) == doctest::Approx(0.0));
        CHECK(late.levelAt(6000) == doctest::Approx(0.0));
        CHECK(late.levelAt(8000) == doctest::Approx(0.5));   // spaeter einblenden
        CHECK(late.levelAt(10000) == doctest::Approx(1.0));
        CHECK(late.levelAt(15000) == doctest::Approx(1.0));  // oben bleiben
        CHECK(late.levelAt(19000) == doctest::Approx(0.5));  // die Ausblendung wie gewohnt
        // die Datei traegt die Form unveraendert
        Composition withLate;
        withLate.channels.push_back(visualChannel(QStringLiteral("CH1"), {late}));
        Composition loaded;
        REQUIRE(fromJson(alsJson(withLate), loaded));
        REQUIRE(loaded.channels[0].clips.size() == 1);
        CHECK(loaded.channels[0].clips[0].levelAt(3000) == doctest::Approx(0.0));
        CHECK(loaded.channels[0].clips[0].levelAt(8000) == doctest::Approx(0.5));
    }

    TEST_CASE("C1b Model: sanitize — sorts; resolves overlap in the channel; reports it; length")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"),
                                        {clip(QStringLiteral("b.lvfx"), 3000, 6000),
                                         clip(QStringLiteral("a.lvfx"), 0, 4000),
                                         clip(QStringLiteral("c.lvfx"), 9000, 9000)}));
        k.channels[0].clips[0].baseLevel = 2.0;
        k.channels[0].clips[0].in.durationMs = -5;
        k.channels[0].clips[0].out.durationMs = 9999;  // laenger als der Clip: bleibt, wie eingestellt
        k.channels[0].clips[0].pieces = {ClipSegment{3.0, -100, false, LevelShape{}}};
        QStringList report;
        k.sanitize(&report);
        const auto& v = k.channels[0].clips;
        REQUIRE(v.size() == 3);
        CHECK(v[0].file == QStringLiteral("a.lvfx"));  // nach Start sortiert
        CHECK(v[1].file == QStringLiteral("b.lvfx"));
        CHECK(v[1].startMs == 4000);                    // beginnt, wo a endet
        CHECK(v[1].endMs == 6000);
        CHECK(v[2].endMs == 10000);                    // ohne Laenge: eine Sekunde
        CHECK(v[1].baseLevel == doctest::Approx(1.0));  // geklemmt
        CHECK(v[1].in.durationMs == 0);
        CHECK(v[1].out.durationMs == 9999);
        REQUIRE(v[1].pieces.size() == 1);
        CHECK(v[1].pieces[0].placement == doctest::Approx(1.0));
        CHECK(v[1].pieces[0].extentMs == 0);
        CHECK(v[1].pieces[0].form.art == FormArt::Piece);
        CHECK(v[1].pieces[0].form.points.size() == 2);  // eine leere Form bekommt ihre Enden
        CHECK(report.size() == 2);
        CHECK(k.length() == 10000);                     // Ende des letzten Clips
        k.lengthMs = 60000;
        CHECK(k.length() == 60000);
    }

    TEST_CASE("Loop S99 Model: overlap; round trip; the second position; fade of the whole composition — and the file")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
        // Vorgabe: nichts ueberlappt, nichts blendet
        CHECK(k.overlap() == 0);
        CHECK(k.roundTripMs() == 60000);
        CHECK(k.endPositionFor(0) == -1);
        CHECK(k.fadeAt(0) == doctest::Approx(1.0));
        CHECK(k.fadeAt(60000) == doctest::Approx(1.0));
        CHECK(k.songsOverlap);
        CHECK_FALSE(k.visualsOverlap);
        // ohne die Werte sieht die Datei aus wie bisher
        CHECK_FALSE(alsJson(k).contains(QStringLiteral("loop")));
        CHECK_FALSE(alsJson(k).contains(QStringLiteral("fade")));

        // 10 s Ueberlappung: der Umlauf ist 50 s; die ersten 10 s laufen mit den letzten 10 s
        k.overlapMs = 10000;
        CHECK(k.overlap() == 10000);
        CHECK(k.roundTripMs() == 50000);
        CHECK(k.endPositionFor(0) == 50000);
        CHECK(k.endPositionFor(9999) == 59999);
        CHECK(k.endPositionFor(10000) == -1);  // hinter dem vorderen Fenster
        CHECK(k.endPositionFor(-1) == -1);
        // mehr als die halbe Laenge wirkt nicht: die Fenster beruehren sich, kreuzen sich nie —
        // der eingestellte Wert bleibt
        k.overlapMs = 45000;
        CHECK(k.overlap() == 30000);
        CHECK(k.roundTripMs() == 30000);
        CHECK(k.endPositionFor(29999) == 59999);
        CHECK(k.overlapMs == 45000);
        // ein festes Ende zaehlt als Laenge
        k.lengthMs = 100000;
        CHECK(k.overlap() == 45000);
        CHECK(k.roundTripMs() == 55000);
        k.lengthMs = 0;

        // Blende der ganzen Komposition: linear, am Anfang herauf, am Ende herunter
        k.fadeInMs = 4000;
        k.fadeOutMs = 8000;
        CHECK(k.fadeAt(0) == doctest::Approx(0.0));
        CHECK(k.fadeAt(1000) == doctest::Approx(0.25));
        CHECK(k.fadeAt(4000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(52000) == doctest::Approx(1.0));
        CHECK(k.fadeAt(56000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(60000) == doctest::Approx(0.0));
        // ueberdecken sie sich, teilen sie den Platz wie am Clip (S100; bis S99 galt
        // der kleinere Wert): jede bekommt die halbe Laenge
        k.fadeInMs = 60000;
        k.fadeOutMs = 60000;
        CHECK(k.fadeAt(15000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(45000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));

        // die Datei traegt alle fuenf Werte, und Unsinn wird gerichtet
        k.overlapMs = 7000;
        k.fadeInMs = 1500;
        k.fadeOutMs = 2500;
        k.songsOverlap = false;
        k.visualsOverlap = true;
        const QJsonObject json = alsJson(k);
        CHECK(json.value(QStringLiteral("loop")).toObject().value(QStringLiteral("overlap")).toDouble() == 7000);
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(g.overlapMs == 7000);
        CHECK(g.fadeInMs == 1500);
        CHECK(g.fadeOutMs == 2500);
        CHECK_FALSE(g.songsOverlap);
        CHECK(g.visualsOverlap);
        CHECK(alsJson(k) == alsJson(g));
        Composition h = k;
        h.overlapMs = 7001;
        CHECK_FALSE(alsJson(k) == alsJson(h));  // eine Aenderung zaehlt fuer Undo (`gleich` vergleicht das JSON)
        h.overlapMs = -5;
        h.fadeInMs = -1;
        h.fadeOutMs = -1;
        h.sanitize();
        CHECK(h.overlapMs == 0);
        CHECK(h.fadeInMs == 0);
        CHECK(h.fadeOutMs == 0);
    }

    TEST_CASE("Channel colors S100 Model: two series and the color belongs to the channel — and the file")
    {
        // ein neuer Kanal bekommt die naechste freie Farbe der Reihe seiner Art:
        // Bild kuehl, Ton warm (Entscheid Patrik K1 b)
        Composition k;
        REQUIRE(insertChannel(k) == 0);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertChannel(k) == 2);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 3);
        CHECK(k.channels[0].color == seriesColor(ChannelKind::Visual, 0));
        CHECK(k.channels[1].color == seriesColor(ChannelKind::Audio, 0));
        CHECK(k.channels[2].color == seriesColor(ChannelKind::Visual, 1));
        CHECK(k.channels[3].color == seriesColor(ChannelKind::Audio, 1));
        CHECK(k.channels[0].color == 0x5785A5);  // CH1 wie bisher
        CHECK(k.channels[1].color == 0x967855);  // der Ton aller Audio-Clips bis S99
        // jede Farbe einer Reihe ist eine andere, und die Reihen teilen keine
        for (int a = 0; a < kSeriesColors; ++a)
        {
            for (int b = 0; b < kSeriesColors; ++b)
            {
                if (a != b) CHECK(seriesColor(ChannelKind::Visual, a) != seriesColor(ChannelKind::Visual, b));
                if (a != b) CHECK(seriesColor(ChannelKind::Audio, a) != seriesColor(ChannelKind::Audio, b));
                CHECK(seriesColor(ChannelKind::Visual, a) != seriesColor(ChannelKind::Audio, b));
            }
        }
        CHECK(seriesColor(ChannelKind::Visual, kSeriesColors) == seriesColor(ChannelKind::Visual, 0));  // laeuft um

        // die Farbe gehoert dem Kanal: wird der erste geloescht, behalten die anderen ihre
        const std::int32_t secondImage = k.channels[2].color;
        REQUIRE(deleteChannel(k, 0));
        CHECK(k.channels[1].color == secondImage);
        CHECK(k.colorOf(1) == secondImage);
        // und ein neuer bekommt die frei gewordene
        const int fresh = insertChannel(k);
        CHECK(k.channels[static_cast<std::size_t>(fresh)].color == seriesColor(ChannelKind::Visual, 0));

        // die Datei traegt die Farbe als "#rrggbb"
        k.channels[0].color = 0x0A1B2C;
        const QJsonObject json = alsJson(k);
        CHECK(json.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("color")).toString() ==
              QStringLiteral("#0a1b2c"));
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(g.channels[0].color == 0x0A1B2C);
        CHECK(alsJson(g) == json);

        // eine Datei ohne Farben (bis S99): keine vergeben — gezeichnet wird nach dem Platz
        // unter den Kanaelen der Art, und `vergibFarben` schreibt genau das fest
        Composition old;
        old.channels.push_back(visualChannel(QStringLiteral("CH1"), {}));
        old.channels.push_back(visualChannel(QStringLiteral("CH2"), {}));
        Channel tone;
        tone.art = ChannelKind::Audio;
        tone.name = QStringLiteral("A1");
        old.channels.push_back(tone);
        CHECK_FALSE(alsJson(old).value(QStringLiteral("channels")).toArray().at(0).toObject().contains(
            QStringLiteral("color")));
        Composition loaded;
        REQUIRE(fromJson(alsJson(old), loaded));
        CHECK(loaded.channels[0].color == -1);
        CHECK(loaded.colorOf(0) == seriesColor(ChannelKind::Visual, 0));
        CHECK(loaded.colorOf(1) == seriesColor(ChannelKind::Visual, 1));
        CHECK(loaded.colorOf(2) == seriesColor(ChannelKind::Audio, 0));
        loaded.assignColors();
        CHECK(loaded.channels[0].color == seriesColor(ChannelKind::Visual, 0));
        CHECK(loaded.channels[1].color == seriesColor(ChannelKind::Visual, 1));
        CHECK(loaded.channels[2].color == seriesColor(ChannelKind::Audio, 0));
        // eine gesetzte Farbe bleibt dabei
        loaded.channels[1].color = 0x123456;
        loaded.assignColors();
        CHECK(loaded.channels[1].color == 0x123456);
    }

    TEST_CASE("Moving channels S100 Model: the order is the mixing order — slots; colors; file")
    {
        Composition k;
        for (const char* name : {"CH1", "A1", "CH2", "CH3"})
            (void)insertChannel(k, QString::fromLatin1(name),
                                name[0] == 'A' ? ChannelKind::Audio : ChannelKind::Visual);
        const auto names = [&k] {
            QStringList all;
            for (const Channel& channel : k.channels) all << channel.name;
            return all.join(QLatin1Char(' '));
        };
        const std::int32_t colorCh1 = k.channels[0].color;
        // nach unten: die dazwischen ruecken auf
        REQUIRE(moveChannel(k, 0, 2));
        CHECK(names() == QStringLiteral("A1 CH2 CH1 CH3"));
        CHECK(k.channels[2].color == colorCh1);  // die Farbe geht mit dem Kanal
        CHECK(slotAfterMove(0, 0, 2) == 2);
        CHECK(slotAfterMove(1, 0, 2) == 0);
        CHECK(slotAfterMove(2, 0, 2) == 1);
        CHECK(slotAfterMove(3, 0, 2) == 3);
        // nach oben
        REQUIRE(moveChannel(k, 3, 0));
        CHECK(names() == QStringLiteral("CH3 A1 CH2 CH1"));
        CHECK(slotAfterMove(3, 3, 0) == 0);
        CHECK(slotAfterMove(0, 3, 0) == 1);
        CHECK(slotAfterMove(2, 3, 0) == 3);
        CHECK(slotAfterMove(-1, 3, 0) == -1);  // keine Auswahl bleibt keine
        // was es nicht gibt, aendert nichts
        CHECK_FALSE(moveChannel(k, 1, 1));
        CHECK_FALSE(moveChannel(k, -1, 2));
        CHECK_FALSE(moveChannel(k, 0, 4));
        CHECK(names() == QStringLiteral("CH3 A1 CH2 CH1"));
        // die Datei traegt die neue Reihenfolge — sie ist der Stapel der Bild-Kanaele, unten zuerst
        Composition g;
        REQUIRE(fromJson(alsJson(k), g));
        REQUIRE(g.channels.size() == 4);
        CHECK(g.channels[0].name == QStringLiteral("CH3"));
        CHECK(g.channels[3].name == QStringLiteral("CH1"));
        CHECK(g.channels[3].color == colorCh1);

        // nach Art ordnen (Entscheid Patrik S1 a): innerhalb der Art bleibt die Reihenfolge —
        // der Stapel der Bild-Kanaele (CH3, CH2, CH1) aendert sich nicht
        (void)insertChannel(k, QStringLiteral("A2"), ChannelKind::Audio);  // CH3 A1 CH2 CH1 A2
        CHECK_FALSE(isSortedByKind(k, true));
        CHECK_FALSE(isSortedByKind(k, false));
        const std::vector<int> imageFirst = sortByKind(k, true);
        CHECK(names() == QStringLiteral("CH3 CH2 CH1 A1 A2"));
        CHECK(imageFirst == std::vector<int>{0, 3, 1, 2, 4});  // je altem Platz der neue
        CHECK(isSortedByKind(k, true));
        CHECK(sortByKind(k, true).empty());  // lag schon so
        const std::vector<int> audioFirst = sortByKind(k, false);
        CHECK(names() == QStringLiteral("A1 A2 CH3 CH2 CH1"));
        CHECK(audioFirst == std::vector<int>{2, 3, 4, 0, 1});
        CHECK(isSortedByKind(k, false));
        // nur eine Art: liegt in beiden Richtungen schon richtig
        Composition imageOnly = newComposition();
        (void)insertChannel(imageOnly);
        CHECK(isSortedByKind(imageOnly, true));
        CHECK(isSortedByKind(imageOnly, false));
    }

    TEST_CASE("Curve of the composition S100 Model: fades with shape; base level; segments at a fixed time — and the file")
    {
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
        CHECK_FALSE(k.hasCurve());
        CHECK_FALSE(alsJson(k).contains(QStringLiteral("level")));

        // eine Blende mit Form: derselbe Wert wie die Blende eines Clips
        k.fadeInMs = 4000;
        k.fadeInShape = simpleFade(CurveShape::SCurve);
        Clip comparison = clip(QStringLiteral("a.lvfx"), 0, 60000);
        comparison.setFades(4000, 0, CurveShape::SCurve);
        CHECK(k.hasCurve());
        CHECK(k.fadeAt(0) == doctest::Approx(0.0));
        CHECK(k.fadeAt(1000) == doctest::Approx(comparison.levelAt(1000)));
        CHECK(k.fadeAt(1000) < 0.25);  // nicht mehr linear
        CHECK(k.fadeAt(2000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(4000) == doctest::Approx(1.0));

        // der Grundpegel gilt zwischen den Teilen, die Blende laeuft bis zu ihm
        k.baseLevel = 0.8;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.8));
        CHECK(k.fadeAt(2000) == doctest::Approx(0.4));

        // ein Stueck an fester Zeit: Delle um 30 s, 10 s weit — in der Mitte auf null
        TotalSegment dipAt30;
        dipAt30.centerMs = 30000;
        dipAt30.extentMs = 10000;
        k.totalSegments.push_back(dipAt30);
        CHECK(k.fadeAt(24999) == doctest::Approx(0.8));
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));
        CHECK(k.fadeAt(35001) == doctest::Approx(0.8));
        // gekippt hebt es vom Grundpegel auf voll
        k.totalSegments[0].flipped = true;
        CHECK(k.fadeAt(30000) == doctest::Approx(1.0));
        k.totalSegments[0].flipped = false;

        // die Laenge aendert sich: das Stueck bleibt an seiner Stelle (F7-1 a)
        k.channels[0].clips.push_back(clip(QStringLiteral("b.lvfx"), 60000, 180000));
        CHECK(k.length() == 180000);
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));
        CHECK(k.fadeAt(90000) == doctest::Approx(0.8));  // dort laege es als Anteil
        // kuerzer als seine Stelle: es wirkt nicht — und bleibt gespeichert
        k.channels[0].clips.pop_back();
        k.channels[0].clips[0].endMs = 20000;
        CHECK(k.length() == 20000);
        CHECK(k.fadeAt(10000) == doctest::Approx(0.8));
        CHECK(k.fadeAt(19999) == doctest::Approx(0.8));
        REQUIRE(k.totalSegments.size() == 1);
        std::vector<int> origin;
        CHECK(k.curveAsClip(&origin).pieces.empty());
        CHECK(origin.empty());
        // wird sie wieder laenger, ist es wieder da
        k.channels[0].clips[0].endMs = 60000;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));

        // als Clip und zurueck: nichts aendert sich — auch ein Stueck hinter dem Ende bleibt
        TotalSegment back;
        back.centerMs = 90000;
        back.extentMs = 4000;
        k.totalSegments.push_back(back);
        const Clip alsClip = k.curveAsClip(&origin);
        CHECK(alsClip.durationMs() == 60000);
        REQUIRE(alsClip.pieces.size() == 1);
        REQUIRE(origin.size() == 1);
        CHECK(origin[0] == 0);
        CHECK(alsClip.pieces[0].placement == doctest::Approx(0.5));
        Composition restored = k;
        restored.setCurveFromClip(alsClip);
        CHECK(restored.totalSegments.size() == 2);
        for (const std::int64_t position : {0, 1000, 2000, 27000, 30000, 33000, 59000})
            CHECK(restored.fadeAt(position) == doctest::Approx(k.fadeAt(position)));
        // bearbeitet: das Stueck im Clip auf drei Viertel geschoben = 45 s
        Clip edited = alsClip;
        edited.pieces[0].placement = 0.75;
        edited.baseLevel = 1.0;
        restored.setCurveFromClip(edited);
        CHECK(restored.baseLevel == doctest::Approx(1.0));
        CHECK(restored.fadeAt(45000) == doctest::Approx(0.0));
        CHECK(restored.fadeAt(30000) == doctest::Approx(1.0));
        // ganz ans Ende geschoben: die Mitte bleibt vor dem Ende, das Stueck verschwindet nicht
        edited.pieces[0].placement = 1.0;
        restored.setCurveFromClip(edited);
        CHECK(restored.curveAsClip().pieces.size() == 1);

        // die Datei: Formen, Grundpegel und Stuecke (als feste Zeit), Roundtrip
        k.fadeOutMs = 8000;
        const QJsonObject json = alsJson(k);
        const QJsonObject fade = json.value(QStringLiteral("fade")).toObject();
        CHECK(fade.contains(QStringLiteral("inShape")));
        CHECK_FALSE(fade.contains(QStringLiteral("outShape")));  // linear: wie bisher
        const QJsonObject level = json.value(QStringLiteral("level")).toObject();
        CHECK(level.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.8));
        REQUIRE(level.value(QStringLiteral("shapes")).toArray().size() == 2);
        CHECK(level.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(alsJson(g) == json);
        for (const std::int64_t position : {0, 1000, 30000, 56000, 60000})
            CHECK(g.fadeAt(position) == doctest::Approx(k.fadeAt(position)));

        // eine Datei aus S99 (nur Dauern): lineare Blenden, kein Grundpegel, keine Stuecke
        QJsonObject old = alsJson(Composition{});
        QJsonObject durationsOnly;
        durationsOnly.insert(QStringLiteral("in"), 4000.0);
        durationsOnly.insert(QStringLiteral("out"), 8000.0);
        old.insert(QStringLiteral("fade"), durationsOnly);
        Composition a;
        REQUIRE(fromJson(old, a));
        CHECK(a.fadeInMs == 4000);
        CHECK(same(a.fadeInShape, simpleFade()));
        CHECK(a.baseLevel == doctest::Approx(1.0));
        CHECK(a.totalSegments.empty());

        // Unsinn wird gerichtet
        Composition u = k;
        u.baseLevel = 3.0;
        u.totalSegments[0].centerMs = -5;
        u.totalSegments[0].extentMs = -5;
        u.sanitize();
        CHECK(u.baseLevel == doctest::Approx(1.0));
        CHECK(u.totalSegments[0].centerMs == 0);
        CHECK(u.totalSegments[0].extentMs == 0);
    }

    TEST_CASE("Visual and Audio master S101 Model: one curve each only for the image and only for the audio times MASTER — and the file")
    {
        Composition k;
        k.lengthMs = 60000;
        // ohne Kurven: genau 1 — Bild und Ton wie bisher
        CHECK(k.visualLevelAt(30000) == 1.0);
        CHECK(k.audioLevelAt(30000) == 1.0);
        CHECK_FALSE(k.hasCurve(MasterArt::Image));
        CHECK_FALSE(k.hasCurve(MasterArt::Audio));

        // der Audio-Master auf halbem Grundpegel: nur der Ton
        k.audioCurve.baseLevel = 0.5;
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.5));
        CHECK(k.visualLevelAt(30000) == 1.0);
        CHECK(k.fadeAt(30000) == 1.0);
        CHECK(k.hasCurve(MasterArt::Audio));
        CHECK_FALSE(k.hasCurve());  // die Kurve der Komposition (MASTER) ist eine andere

        // der Visual-Master blendet 4 s ein: nur das Bild
        k.visualCurve.fadeInMs = 4000;
        CHECK(k.visualLevelAt(1000) == doctest::Approx(0.25));
        CHECK(k.audioLevelAt(1000) == doctest::Approx(0.5));

        // MASTER dazu: malgenommen, wie Clip mal MASTER
        k.baseLevel = 0.8;
        CHECK(k.visualLevelAt(1000) == doctest::Approx(0.2));
        CHECK(k.visualLevelAt(30000) == doctest::Approx(0.8));
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.4));

        // ein Stueck im Audio-Master an fester Zeit (eine geplante Durchsage): dort ist der Ton weg
        TotalSegment announcement;
        announcement.centerMs = 30000;
        announcement.extentMs = 10000;
        k.audioCurve.pieces.push_back(announcement);
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.0));
        CHECK(k.audioLevelAt(20000) == doctest::Approx(0.4));
        CHECK(k.visualLevelAt(30000) == doctest::Approx(0.8));

        // als Clip und zurueck — wie die Kurve der Komposition, aber in die eigene Kurve
        std::vector<int> origin;
        Clip alsClip = k.curveAsClip(&origin, MasterArt::Audio);
        CHECK(alsClip.durationMs() == 60000);
        CHECK(alsClip.baseLevel == doctest::Approx(0.5));
        REQUIRE(alsClip.pieces.size() == 1);
        CHECK(alsClip.pieces[0].placement == doctest::Approx(0.5));
        alsClip.pieces[0].placement = 0.75;
        Composition restored = k;
        restored.setCurveFromClip(alsClip, MasterArt::Audio);
        REQUIRE(restored.audioCurve.pieces.size() == 1);
        CHECK(restored.audioCurve.pieces[0].centerMs == 45000);
        CHECK(restored.totalSegments.empty());  // MASTER und VISUAL bleiben
        CHECK(restored.baseLevel == doctest::Approx(0.8));
        CHECK(restored.visualCurve.fadeInMs == 4000);
        CHECK(k.curveAsClip(nullptr, MasterArt::Image).in.durationMs == 4000);

        // die Karaoke-Kurve (Entscheid Patrik KS1: a) steht fuer sich: weder MASTER noch
        // VISUAL nehmen den Songtext mit, und sie laesst Bild und Ton in Ruhe
        CHECK(k.karaokeLevelAt(1000) == 1.0);
        CHECK_FALSE(k.hasCurve(MasterArt::Karaoke));
        k.karaokeCurve.fadeOutMs = 10000;
        CHECK(k.karaokeLevelAt(55000) == doctest::Approx(0.5));
        CHECK(k.karaokeLevelAt(30000) == doctest::Approx(1.0));  // nicht mal MASTER (0,8)
        CHECK(k.visualLevelAt(55000) == doctest::Approx(0.8));
        CHECK(k.curveAsClip(nullptr, MasterArt::Karaoke).out.durationMs == 10000);
        CHECK(alsJson(k).value(QStringLiteral("karaokeMaster")).toObject().value(QStringLiteral("out")).toDouble() ==
              10000);
        CHECK_FALSE(alsJson(Composition{}).contains(QStringLiteral("karaokeMaster")));

        // die Datei: je ein Objekt, Roundtrip
        const QJsonObject json = alsJson(k);
        const QJsonObject image = json.value(QStringLiteral("visualMaster")).toObject();
        const QJsonObject tone = json.value(QStringLiteral("audioMaster")).toObject();
        CHECK(image.value(QStringLiteral("in")).toDouble() == 4000);
        CHECK_FALSE(image.contains(QStringLiteral("inShape")));  // linear: nicht geschrieben
        CHECK_FALSE(image.contains(QStringLiteral("base")));
        CHECK(tone.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.5));
        REQUIRE(tone.value(QStringLiteral("shapes")).toArray().size() == 1);
        CHECK(tone.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(alsJson(loaded) == json);
        for (const std::int64_t position : {0, 1000, 20000, 30000, 59000})
        {
            CHECK(loaded.visualLevelAt(position) == doctest::Approx(k.visualLevelAt(position)));
            CHECK(loaded.audioLevelAt(position) == doctest::Approx(k.audioLevelAt(position)));
        }

        // ohne die zwei Kurven sieht die Datei aus wie bisher — und eine solche Datei liest sich ohne sie
        const QJsonObject without = alsJson(Composition{});
        CHECK_FALSE(without.contains(QStringLiteral("visualMaster")));
        CHECK_FALSE(without.contains(QStringLiteral("audioMaster")));
        Composition old;
        REQUIRE(fromJson(without, old));
        CHECK_FALSE(old.hasCurve(MasterArt::Image));
        CHECK_FALSE(old.hasCurve(MasterArt::Audio));

        // Unsinn wird gerichtet
        Composition u = k;
        u.audioCurve.baseLevel = 3.0;
        u.audioCurve.pieces[0].centerMs = -5;
        u.visualCurve.fadeInMs = -1;
        u.sanitize();
        CHECK(u.audioCurve.baseLevel == doctest::Approx(1.0));
        CHECK(u.audioCurve.pieces[0].centerMs == 0);
        CHECK(u.visualCurve.fadeInMs == 0);
    }

    TEST_CASE("C1b File: .lvcomp — round trip of all fields; relative paths; missing file reported")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("presets")));
        const QString inner = dir.filePath(QStringLiteral("presets/Innen.lvfx"));
        {
            QFile f(inner);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{}");
        }
        const QString outer = QDir::cleanPath(QDir::tempPath() + QStringLiteral("/gibt-es-nicht/Aussen.avs"));

        Composition k;
        k.lengthMs = 120000;
        k.gridSeconds = 0.5;
        VisualClip a = clip(inner, 1000, 9000, MixMode::Additive);
        a.baseLevel = 0.75;
        a.in = {2000, simpleFade(CurveShape::SCurve)};
        a.out = {12000, simpleFade(CurveShape::Hold)};  // laenger als der Clip: bleibt so in der Datei
        a.pieces = {ClipSegment{0.25, 1500, true, dip()}};
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {a}));
        Channel two = visualChannel(QStringLiteral("CH2"), {clip(outer, 5000, 7000, MixMode::Xor)});
        two.an = false;
        k.channels.push_back(two);
        Channel audio;
        audio.art = ChannelKind::Audio;
        audio.name = QStringLiteral("Audio");
        // ein Ton-Clip (C5): Start und Ende wie ein Bild-Clip, dazu Einsatz, Song-Laenge und Pegelkurve
        Clip song = clip(inner, 2000, 62000);
        song.onsetMs = 15000;
        song.quellMs = 200000;
        song.out = {4000, simpleFade(CurveShape::EaseOut)};
        audio.clips.push_back(song);
        k.channels.push_back(audio);

        const QString filePath = dir.filePath(QStringLiteral("Programm.lvcomp"));
        REQUIRE(saveComposition(k, filePath));

        // in der Datei: darunter relativ, ausserhalb absolut
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(root.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-composition"));
        const QJsonArray channels = root.value(QStringLiteral("channels")).toArray();
        REQUIRE(channels.size() == 3);
        CHECK(channels[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .value(QStringLiteral("file")).toString() == QStringLiteral("presets/Innen.lvfx"));
        CHECK(QFileInfo(channels[1].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                            .value(QStringLiteral("file")).toString()).isAbsolute());

        Composition g;
        QStringList report;
        REQUIRE(loadComposition(filePath, g, &report));
        CHECK(g.lengthMs == 120000);
        CHECK(g.gridSeconds == doctest::Approx(0.5));
        REQUIRE(g.channels.size() == 3);
        REQUIRE(g.channels[0].clips.size() == 1);
        const VisualClip& ga = g.channels[0].clips[0];
        CHECK(QFileInfo(ga.file) == QFileInfo(inner));
        CHECK(ga.startMs == 1000);
        CHECK(ga.endMs == 9000);
        CHECK(ga.mixMode == MixMode::Additive);
        CHECK(ga.baseLevel == doctest::Approx(0.75));
        CHECK(ga.in.durationMs == 2000);
        CHECK(ga.in.form.points.front().form == CurveShape::SCurve);
        CHECK(ga.out.durationMs == 12000);  // die eingestellte Dauer, nicht die gestauchte
        CHECK(ga.out.form.points.front().form == CurveShape::Hold);
        REQUIRE(ga.pieces.size() == 1);
        CHECK(ga.pieces[0].placement == doctest::Approx(0.25));
        CHECK(ga.pieces[0].extentMs == 1500);
        CHECK(ga.pieces[0].flipped);
        CHECK(same(ga.pieces[0].form, dip()));
        CHECK_FALSE(g.channels[1].an);
        CHECK(g.channels[1].clips[0].mixMode == MixMode::Xor);
        CHECK(QFileInfo(g.channels[1].clips[0].file) == QFileInfo(outer));
        CHECK(g.channels[2].art == ChannelKind::Audio);
        REQUIRE(g.channels[2].clips.size() == 1);
        CHECK(g.channels[2].clips[0].startMs == 2000);
        CHECK(g.channels[2].clips[0].endMs == 62000);
        CHECK(g.channels[2].clips[0].onsetMs == 15000);
        CHECK(g.channels[2].clips[0].quellMs == 200000);
        CHECK(g.channels[2].clips[0].out.durationMs == 4000);
        CHECK(g.channels[2].clips[0].out.form.points.front().form == CurveShape::EaseOut);
        CHECK(g.channels[2].clips[0].songPosition(1000) == 16000);
        // Einsatz und Song-Laenge gibt es nur am Ton — am Bild stehen sie nicht in der Datei
        CHECK(channels[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .contains(QStringLiteral("offset")));
        CHECK_FALSE(channels[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("offset")));
        CHECK_FALSE(channels[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("blend")));
        // die fehlende Datei ist gemeldet, der Clip bleibt
        REQUIRE(report.size() == 1);
        CHECK(report[0].contains(QStringLiteral("Aussen.avs")));

        // etwas anderes ist keine Komposition
        Composition h;
        CHECK_FALSE(fromJson(QJsonObject{{QStringLiteral("format"), QStringLiteral("anders")}}, h));
        CHECK_FALSE(loadComposition(dir.filePath(QStringLiteral("fehlt.lvcomp")), h));
    }

    TEST_CASE("C1b Clock: start; stop; jump; end — time runs only while it is running")
    {
        std::int64_t now = 500000;  // die Zeitquelle des Tests
        Clock clock([&now] { return now; });
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 0);
        now += 3000;
        CHECK(clock.positionMs() == 0);  // steht

        clock.start();
        CHECK(clock.running());
        now += 1500;
        CHECK(clock.positionMs() == 1500);
        clock.stop();
        now += 9000;
        CHECK(clock.positionMs() == 1500);  // angehalten bleibt die Stelle

        clock.jumpTo(10000);  // Sprung im Stand
        CHECK(clock.positionMs() == 10000);
        CHECK_FALSE(clock.running());
        clock.start();
        now += 250;
        CHECK(clock.positionMs() == 10250);
        clock.jumpTo(2000);  // Sprung im Lauf: laeuft von dort weiter
        CHECK(clock.running());
        now += 100;
        CHECK(clock.positionMs() == 2100);
        clock.jumpTo(-50);
        CHECK(clock.positionMs() == 0);

        // Ende: die Uhr haelt dort; ein neuer Start beginnt von vorn
        clock.setLengthMs(5000);
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        CHECK(clock.running());
        now += 4000;
        CHECK(clock.positionMs() == 5000);
        CHECK_FALSE(clock.running());
        clock.start();
        CHECK(clock.running());
        now += 300;
        CHECK(clock.positionMs() == 300);
        clock.jumpTo(99999);
        CHECK(clock.positionMs() == 5000);
        clock.toStart();
        CHECK(clock.positionMs() == 0);

        Clock wallClock;  // die Vorgabe-Zeitquelle: steht, bis man sie startet
        CHECK(wallClock.positionMs() == 0);
    }

    TEST_CASE("Loop S99 Clock: with overlap a round trip is shorter and inside the window two positions run")
    {
        std::int64_t now = 1000;
        Clock clock([&now] { return now; });
        clock.setLengthMs(60000);
        clock.setOverlapMs(10000);
        CHECK(clock.overlapMs() == 10000);
        CHECK(clock.roundTripMs() == 50000);

        // ohne Schleife wirkt die Ueberlappung nicht: die Uhr laeuft bis ans Ende und haelt
        clock.start();
        now += 55000;
        CHECK(clock.positionMs() == 55000);
        CHECK(clock.secondPositionMs() == -1);
        now += 10000;
        CHECK(clock.positionMs() == 60000);
        CHECK_FALSE(clock.running());
        clock.stop();
        clock.toStart();

        // Schleife: die erste Runde hat noch kein Ende, das hineinspielt
        clock.setLoop(true);
        clock.start();
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        CHECK(clock.secondPositionMs() == -1);
        CHECK_FALSE(clock.wrapped());
        // nach 50 s beginnt der Anfang — das Ende laeuft daneben weiter
        now += 46000;
        CHECK(clock.positionMs() == 0);
        CHECK(clock.secondPositionMs() == 50000);
        CHECK(clock.wrapped());
        now += 9999;
        CHECK(clock.positionMs() == 9999);
        CHECK(clock.secondPositionMs() == 59999);
        // hinter dem Fenster nur noch eine Stelle
        now += 1;
        CHECK(clock.positionMs() == 10000);
        CHECK(clock.secondPositionMs() == -1);
        // die naechste Runde schlaegt wieder nach 50 s um
        now += 43000;  // 53000 → 3000 im Fenster
        CHECK(clock.positionMs() == 3000);
        CHECK(clock.secondPositionMs() == 53000);
        CHECK(clock.running());

        // Halt im Fenster: beide Stellen bleiben — und laufen nach Play zusammen weiter
        clock.stop();
        now += 7000;
        CHECK(clock.positionMs() == 3000);
        CHECK(clock.secondPositionMs() == 53000);
        CHECK(clock.returnMs() == 53000);
        clock.start();
        now += 2000;
        CHECK(clock.positionMs() == 5000);
        CHECK(clock.secondPositionMs() == 55000);

        // ein Sprung ins vordere Fenster: kein Ende, das hineinspielt
        clock.jumpTo(2000);
        CHECK(clock.positionMs() == 2000);
        CHECK(clock.secondPositionMs() == -1);
        // ein Sprung ins hintere Fenster: beide
        clock.jumpTo(56000);
        CHECK(clock.positionMs() == 6000);
        CHECK(clock.secondPositionMs() == 56000);
        // ein Sprung dazwischen: eine
        clock.jumpTo(30000);
        CHECK(clock.positionMs() == 30000);
        CHECK(clock.secondPositionMs() == -1);

        // Schleife aus im Fenster: die Komposition spielt ihr Ende aus und haelt
        clock.jumpTo(57000);
        CHECK(clock.positionMs() == 7000);
        clock.setLoop(false);
        CHECK(clock.running());
        CHECK(clock.positionMs() == 57000);
        CHECK(clock.secondPositionMs() == -1);
        now += 5000;
        CHECK(clock.positionMs() == 60000);
        CHECK_FALSE(clock.running());

        // Schleife an im hinteren Bereich: der Anfang kommt dazu
        clock.stop();
        clock.jumpTo(52000);
        clock.setLoop(true);
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 2000);
        CHECK(clock.secondPositionMs() == 52000);

        // die Ueberlappung aendern im Fenster: die hintere Stelle bleibt
        clock.setOverlapMs(20000);  // Umlauf 40 s
        CHECK(clock.roundTripMs() == 40000);
        CHECK(clock.secondPositionMs() == 52000);
        CHECK(clock.positionMs() == 12000);
        // mehr als die halbe Laenge wirkt nicht
        clock.setOverlapMs(45000);
        CHECK(clock.overlapMs() == 30000);
        CHECK(clock.roundTripMs() == 30000);
        // ohne Ueberlappung ist alles wie bisher
        clock.setOverlapMs(0);
        CHECK(clock.roundTripMs() == 60000);
        CHECK(clock.positionMs() == 52000);
        CHECK(clock.secondPositionMs() == -1);
    }

    TEST_CASE("C2b Clock: in the loop it starts over at the end — and holds again when the loop is off")
    {
        std::int64_t now = 70000;
        Clock clock([&now] { return now; });
        clock.setLengthMs(5000);
        clock.setLoop(true);
        CHECK(clock.loop());
        CHECK_FALSE(clock.running());  // die Schleife startet nichts

        clock.start();
        now += 4000;
        CHECK(clock.positionMs() == 4000);
        now += 2500;  // ueber das Ende: von vorn
        CHECK(clock.running());
        CHECK(clock.positionMs() == 1500);
        now += 12000;  // mehr als zwei Runden weiter
        CHECK(clock.running());
        CHECK(clock.positionMs() == 3500);

        // angehalten bleibt die Stelle der Runde, nicht die rohe Zeit
        clock.stop();
        now += 9000;
        CHECK(clock.positionMs() == 3500);
        clock.start();
        now += 500;
        CHECK(clock.positionMs() == 4000);

        // Sprung im Lauf, dann ueber das Ende
        clock.jumpTo(4800);
        now += 300;
        CHECK(clock.positionMs() == 100);

        // Schleife aus, mitten in einer spaeteren Runde: die Stelle bleibt,
        // und am Ende haelt die Uhr wieder
        now += 11000;  // 100 + 11000 = zwei Runden und 1100
        CHECK(clock.positionMs() == 1100);
        clock.setLoop(false);
        CHECK(clock.running());
        CHECK(clock.positionMs() == 1100);
        now += 2000;
        CHECK(clock.positionMs() == 3100);
        now += 5000;
        CHECK(clock.positionMs() == 5000);
        CHECK_FALSE(clock.running());

        // am Ende stehend die Schleife einschalten: steht weiter; Start von vorn
        clock.setLoop(true);
        CHECK_FALSE(clock.running());
        CHECK(clock.positionMs() == 5000);
        clock.start();
        now += 200;
        CHECK(clock.positionMs() == 200);

        // ohne Laenge gibt es kein Ende und keine Schleife
        Clock endless([&now] { return now; });
        endless.setLoop(true);
        endless.start();
        now += 123456;
        CHECK(endless.positionMs() == 123456);
        CHECK(endless.running());
    }

    // -------------------------------------------------------------------------
    // Wiedergabe (GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b GL: at every position the image shows the expected clips with the expected levels — also after a jump")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xC00000);    // 192
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x000080);  // 128
        const QString green = colorPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize size(64, 64);

        // CH1: Rot 0–4 s, 1 s ein, 1 s aus · Luecke · Gruen 6–8 s
        // CH2: Blau 2–5 s additiv, haelt halben Pegel, steigt in der letzten Sekunde auf voll
        Composition k;
        VisualClip cRed = clip(red, 0, 4000);
        cRed.setFades(1000, 1000);
        VisualClip cBlue = clip(blue, 2000, 5000, MixMode::Additive);
        fromOldPoints(cBlue, {{0, 0.5, CurveShape::Linear}, {2000, 0.5, CurveShape::Linear},
                                {3000, 1.0, CurveShape::Linear}});
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {cRed, clip(green, 6000, 8000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {cBlue}));

        Playback w;
        w.setComposition(k);
        w.setPreRollMs(0);  // hier zaehlt nur das Bild
        const auto at = [&](std::int64_t position) {
            REQUIRE(w.render(position, 1.0f / 60.0f, size));
            return w.mixer().image().pixelColor(32, 32);
        };
        const auto nearest = [](int actual, double target) { return std::abs(actual - target) <= 2.0; };

        struct Expectation
        {
            std::int64_t position;
            double r, g, b;
            int clips;
        };
        const std::vector<Expectation> target = {
            {0, 0, 0, 0, 1},             // Rot beginnt bei Pegel 0
            {500, 96, 0, 0, 1},          // halb eingeblendet
            {1500, 192, 0, 0, 1},        // voll
            {2500, 192, 0, 64, 2},       // + Blau additiv auf halbem Pegel
            {3500, 96, 0, 64, 2},        // Rot blendet aus, Blau haelt
            {4500, 0, 0, 96, 1},         // nur Blau, steigt (0,75 von 128)
            {5500, 0, 0, 0, 0},          // Luecke: schwarz
            {7000, 0, 255, 0, 1},        // Gruen
            {8000, 0, 0, 0, 0},          // Ende ist ausschliesslich
        };
        for (const Expectation& e : target)
        {
            const QColor c = at(e.position);
            CAPTURE(e.position);
            CHECK(nearest(c.red(), e.r));
            CHECK(nearest(c.green(), e.g));
            CHECK(nearest(c.blue(), e.b));
            CHECK(w.mixedClips() == e.clips);
        }
        // --- dieselben Stellen in anderer Reihenfolge (Spruenge): dasselbe Bild
        for (const std::int64_t position : {7000, 500, 4500, 2500, 5500, 1500})
        {
            const auto it = std::find_if(target.begin(), target.end(),
                                         [&](const Expectation& e) { return e.position == position; });
            const QColor c = at(position);
            CAPTURE(position);
            CHECK(nearest(c.red(), it->r));
            CHECK(nearest(c.green(), it->g));
            CHECK(nearest(c.blue(), it->b));
        }

        // --- ein ausgeschalteter Kanal faellt weg
        Composition without = k;
        without.channels[1].an = false;
        w.setComposition(without);
        const QColor c = at(2500);
        CHECK(nearest(c.red(), 192));
        CHECK(nearest(c.blue(), 0));
        CHECK(w.mixedClips() == 1);

        // --- S101, Visual-Master: wirkt auf das Bild — der Audio-Master nicht
        Composition master = without;
        master.audioCurve.baseLevel = 0.1;  // nur der Ton
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 192));
        master.visualCurve.baseLevel = 0.5;
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 96));
        master.baseLevel = 0.5;  // MASTER dazu: malgenommen
        w.setComposition(master);
        CHECK(nearest(at(2500).red(), 48));
    }

    TEST_CASE("C1b GL: warm-up and unloading — renderers exist only for clips that run or are about to")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = colorPreset(dir, QStringLiteral("A.lvfx"), 0xFF0000);
        const QString b = colorPreset(dir, QStringLiteral("B.lvfx"), 0x0000FF);
        const QSize size(64, 64);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(a, 5000, 8000), clip(b, 20000, 22000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"),
                                        {clip(dir.filePath(QStringLiteral("fehlt.lvfx")), 30000, 31000)}));
        Playback w;
        w.setComposition(k);
        CHECK(w.preRollMs() == 2000);
        const auto at = [&](std::int64_t position) { REQUIRE(w.render(position, 1.0f / 60.0f, size)); };

        at(0);  // weit vor allem
        CHECK(w.rendererCount() == 0);
        CHECK(w.mixedClips() == 0);
        at(3500);  // im Vorlauf von A: angelegt, aber nicht gemischt
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        at(6000);  // A laeuft
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 1);
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        at(9000);  // A vorbei, B noch fern: entladen
        CHECK(w.rendererCount() == 0);
        at(19000);  // im Vorlauf von B
        CHECK(w.hasRenderer(0, 1));
        CHECK_FALSE(w.hasRenderer(0, 0));
        at(6000);  // Sprung zurueck: B geht, A kommt frisch
        CHECK(w.hasRenderer(0, 0));
        CHECK_FALSE(w.hasRenderer(0, 1));
        CHECK(w.rendererCount() == 1);

        // eine Datei, die es nicht gibt: gemeldet, schwarz, kein Absturz —
        // und nicht in jedem Bild neu versucht
        CHECK(w.report().isEmpty());
        at(30500);
        at(30600);
        CHECK(w.mixedClips() == 0);
        CHECK(w.report().size() == 1);
        CHECK(w.report()[0].contains(QStringLiteral("fehlt.lvfx")));

        w.unloadAll();
        CHECK(w.rendererCount() == 0);
    }

    TEST_CASE("S126 D1 GL: a clip that is switched off shows nothing and gets no renderer — below it lies what is below it")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize size(64, 64);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(red, 0, 10000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(blue, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        REQUIRE(w.render(5000, 1.0f / 60.0f, size));
        CHECK(w.mixer().image().pixelColor(32, 32).blue() > 250);  // CH2 liegt oben

        // CH2 aus: das Rote darunter, und der blaue Clip hat keinen Renderer mehr
        k.channels[1].clips[0].an = false;
        w.setComposition(k);
        REQUIRE(w.render(5033, 1.0f / 60.0f, size));
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        CHECK(w.mixer().image().pixelColor(32, 32).blue() < 5);
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(1, 0));
        // auch nicht im Vorlauf
        REQUIRE(w.render(0, 1.0f / 60.0f, size));
        CHECK_FALSE(w.hasRenderer(1, 0));

        // beide aus: schwarz, wie eine Luecke
        k.channels[0].clips[0].an = false;
        w.setComposition(k);
        REQUIRE(w.render(5066, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        w.unloadAll();
    }

    TEST_CASE("Loop S99 GL: inside the window the clips of both positions run and a clip in both runs once — warm-up across the wrap")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QString green = colorPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize size(64, 64);
        const auto nearest = [](int actual, int target) { return std::abs(actual - target) <= 3; };

        // Laenge 10 s, Ueberlappung 2 s: Rot blendet am Anfang ein, Blau am Ende aus — im selben Kanal
        VisualClip start = clip(red, 0, 4000);
        start.setFades(2000, 0);
        VisualClip end = clip(blue, 6000, 10000);
        end.setFades(0, 2000);
        Composition k;
        k.overlapMs = 2000;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {start, end}));
        Playback w;
        w.setComposition(k);
        const auto center = [&] { return w.mixer().image().pixelColor(32, 32); };

        // erste Runde, Stelle 1 s: nur der Anfang (halb eingeblendet)
        REQUIRE(w.render(1000, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 1);
        CHECK(nearest(center().red(), 128));
        CHECK(center().blue() == 0);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // im Fenster: vorn 1 s, hinten 9 s — beide Clips laufen; das Ende liegt unten, der
        // Anfang darueber: Rot 0,5 ueber (Blau 0,5 ueber Schwarz) = Rot 128, Blau 64
        Playback::LoopPlacement window;
        window.secondMs = k.endPositionFor(1000);
        REQUIRE(window.secondMs == 9000);
        REQUIRE(w.render(1000, 1.0f / 60.0f, size, false, window));
        CHECK(w.mixedClips() == 2);
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.hasRenderer(0, 1));
        CHECK(nearest(center().red(), 128));
        CHECK(nearest(center().blue(), 64));
        // hinter dem Fenster wieder einer
        REQUIRE(w.render(2500, 1.0f / 60.0f, size));
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // --- Vorwaermen ueber den Umschlag: 1 s vor dem Umschlag (Stelle 7 s, Umlauf 8 s)
        //     bekommt der erste Clip der naechsten Runde seinen Renderer
        REQUIRE(w.render(7000, 1.0f / 60.0f, size));
        CHECK_FALSE(w.hasRenderer(0, 0));  // ohne Schleife: der Anfang ist fern
        Playback::LoopPlacement beforeWrap;
        beforeWrap.wrapInMs = k.roundTripMs() - 7000;
        REQUIRE(w.render(7000, 1.0f / 60.0f, size, false, beforeWrap));
        CHECK(w.hasRenderer(0, 0));        // angelegt ...
        CHECK(w.mixedClips() == 1);    // ... aber nicht gemischt: es laeuft nur Blau
        CHECK(center().red() == 0);
        // weit vor dem Umschlag nicht
        Playback::LoopPlacement farthest;
        farthest.wrapInMs = 5000;
        REQUIRE(w.render(3000, 1.0f / 60.0f, size, false, farthest));
        CHECK(w.hasRenderer(0, 0));  // Rot laeuft hier selbst (0–4 s)
        REQUIRE(w.render(5000, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(w.rendererCount() == 1);  // nur Blau im Vorlauf (ab 6 s), Rot ist entladen
        CHECK(w.hasRenderer(0, 1));

        // --- ein Clip in BEIDEN Fenstern (ueber die ganze Laenge): er laeuft einmal, mit
        //     einem Renderer, und im Fenster gilt der hoehere der zwei Pegel
        VisualClip whole = clip(green, 0, 10000);
        whole.setFades(2000, 2000);
        Composition g;
        g.overlapMs = 2000;
        g.channels.push_back(visualChannel(QStringLiteral("CH1"), {whole}));
        Playback v;
        v.setComposition(g);
        Playback::LoopPlacement both;
        both.secondMs = g.endPositionFor(500);  // vorn 0,5 s (Pegel 0,25), hinten 8,5 s (Pegel 0,75)
        REQUIRE(both.secondMs == 8500);
        REQUIRE(v.render(500, 1.0f / 60.0f, size, false, both));
        CHECK(v.mixedClips() == 1);
        CHECK(v.rendererCount() == 1);
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 191));
        both.secondMs = g.endPositionFor(1500);  // vorn 0,75, hinten 0,25
        REQUIRE(v.render(1500, 1.0f / 60.0f, size, false, both));
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 191));
        // ohne Fenster an derselben Stelle: der Pegel der Einblendung allein
        REQUIRE(v.render(500, 1.0f / 60.0f, size));
        CHECK(nearest(v.mixer().image().pixelColor(32, 32).green(), 64));

        // --- Visuals overlap themselves: derselbe Clip, im Fenster mit ZWEI Exemplaren
        Composition d = g;
        d.visualsOverlap = true;
        Playback z;
        z.setComposition(d);
        const auto greenOf = [&] { return z.mixer().image().pixelColor(32, 32).green(); };
        // mitten in der Runde: ein Exemplar
        REQUIRE(z.render(5000, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(z.rendererCount() == 1);
        MultiEffectVisualizer* const oldRenderer = z.rendererOf(0, 0);
        REQUIRE(oldRenderer != nullptr);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        // eine halbe Sekunde vor dem Umschlag: das frische ist vorgewaermt, gemischt wird eines
        REQUIRE(z.render(7500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 500}));
        CHECK(z.rendererCount() == 2);
        MultiEffectVisualizer* const freshRenderer = z.secondRendererOf(0, 0);
        REQUIRE(freshRenderer != nullptr);
        CHECK(freshRenderer != oldRenderer);
        CHECK(z.rendererOf(0, 0) == oldRenderer);
        CHECK(z.mixedClips() == 1);
        CHECK(greenOf() == 255);
        // im Fenster: beide gemischt — das alte spielt das Ende (hinten 8,5 s, Pegel 0,75), das
        // frische darueber den Anfang (vorn 0,5 s, Pegel 0,25): 0,25 + 0,75 · 0,75 = 0,8125 → 207
        Playback::LoopPlacement inWindow;
        inWindow.secondMs = d.endPositionFor(500);
        inWindow.wrapInMs = d.roundTripMs() - 500;
        REQUIRE(z.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(z.mixedClips() == 2);
        CHECK(z.rendererCount() == 2);
        CHECK(z.rendererOf(0, 0) == oldRenderer);
        CHECK(z.secondRendererOf(0, 0) == freshRenderer);
        CHECK(nearest(greenOf(), 207));
        // hinter dem Fenster laeuft das FRISCHE weiter, das alte ist weg
        REQUIRE(z.render(2500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 5500}));
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == freshRenderer);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        CHECK(z.mixedClips() == 1);
        CHECK(greenOf() == 255);
        // „Loop aus" im Fenster: die Uhr steht dann an der hinteren Stelle — das ALTE laeuft weiter
        REQUIRE(z.render(7500, 1.0f / 60.0f, size, false, Playback::LoopPlacement{-1, 500}));
        inWindow.secondMs = d.endPositionFor(600);
        REQUIRE(z.render(600, 1.0f / 60.0f, size, false, inWindow));
        REQUIRE(z.rendererCount() == 2);
        MultiEffectVisualizer* const theOldOne = z.rendererOf(0, 0);
        CHECK(theOldOne == freshRenderer);  // was eben nachrueckte, ist jetzt das alte
        REQUIRE(z.render(8700, 1.0f / 60.0f, size));  // keine Schleife mehr, Stelle im Ende
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == theOldOne);
        // ohne Vorwaermen (Sprung mitten ins hintere Fenster): das frische entsteht im Fenster
        Playback y;
        y.setComposition(d);
        inWindow.secondMs = d.endPositionFor(500);
        REQUIRE(y.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(y.rendererCount() == 2);
        CHECK(y.mixedClips() == 2);
        // der festgehaltene Clip (Effect Chain haengt an ihm) laeuft immer nur einmal
        Playback x;
        x.setComposition(d);
        x.setPinned(0, 0);
        REQUIRE(x.render(500, 1.0f / 60.0f, size, false, inWindow));
        CHECK(x.rendererCount() == 1);
        CHECK(x.mixedClips() == 1);

        // --- die Blende der GANZEN Komposition: Clips auf vollem Pegel, die Komposition
        //     blendet 2 s ein und 2 s aus — auch ohne Schleife
        Composition b;
        b.fadeInMs = 2000;
        b.fadeOutMs = 2000;
        b.overlapMs = 2000;
        b.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(red, 0, 4000), clip(blue, 6000, 10000)}));
        Playback u;
        u.setComposition(b);
        const auto color = [&] { return u.mixer().image().pixelColor(32, 32); };
        REQUIRE(u.render(1000, 1.0f / 60.0f, size));
        CHECK(nearest(color().red(), 128));  // halb eingeblendet
        REQUIRE(u.render(3000, 1.0f / 60.0f, size));
        CHECK(color().red() == 255);     // dahinter voll
        REQUIRE(u.render(9500, 1.0f / 60.0f, size));
        CHECK(nearest(color().blue(), 64));  // eine halbe Sekunde vor dem Ende: ein Viertel
        // im Fenster der Schleife ergeben beide eine Ueberblendung: vorn 0,5 s (Rot 0,25),
        // hinten 8,5 s (Blau 0,75) — Rot 0,25 ueber Blau 0,75 = Rot 64, Blau 143
        Playback::LoopPlacement cross;
        cross.secondMs = b.endPositionFor(500);
        REQUIRE(cross.secondMs == 8500);
        REQUIRE(u.render(500, 1.0f / 60.0f, size, false, cross));
        CHECK(u.mixedClips() == 2);
        CHECK(nearest(color().red(), 64));
        CHECK(nearest(color().blue(), 143));
    }

    TEST_CASE("C1b GL: a clip at full level is bit-identical to the renderer alone — with and without warm-up")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString preset = barPreset(dir, QStringLiteral("Balken.lvfx"), 0x40C0FF);
        const QSize size(160, 120);
        constexpr int kFrames = 30;

        MultiEffectVisualizer alone;
        REQUIRE(alone.loadChainFile(preset));
        alone.initialize();
        alone.resize(size);
        Canvas lAlone;
        for (int i = 0; i < kFrames; ++i) lAlone.render(alone, 1.0f / 60.0f, size);
        const QImage target = lAlone.image();

        // --- Clip ab Stelle 0: kein Vorwaermen moeglich, dieselben 30 Bilder
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(preset, 0, 60000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < kFrames; ++i) REQUIRE(w.render(i * 1000 / 60, 1.0f / 60.0f, size));
        CHECK(different(w.mixer().image(), target) == 0);

        // --- Clip ab 1 s mit Vorwaermen: hat beim Start ein Bild hinter sich
        Composition late;
        late.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(preset, 1000, 60000)}));
        Playback v;
        v.setComposition(late);
        REQUIRE(v.render(500, 1.0f / 60.0f, size));  // vorwaermen
        CHECK(v.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(v.render(1000 + i * 1000 / 60, 1.0f / 60.0f, size));
        const int deviation = different(v.mixer().image(), target);
        MESSAGE("warmed-up clip after " << kFrames << " frames against the run alone: "
                << deviation << " of " << size.width() * size.height() << " pixels different");
        // BELEG: das Vorwaerm-Bild (Delta 0) verstellt den Zustand dieses
        // Presets nicht — der Clip beginnt wie ohne Vorwaermen.
        CHECK(deviation == 0);

        // --- ohne Vorwaermen (Vorlauf 0): wieder bitgleich
        Playback o;
        o.setComposition(late);
        o.setPreRollMs(0);
        REQUIRE(o.render(500, 1.0f / 60.0f, size));
        CHECK_FALSE(o.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(o.render(1000 + i * 1000 / 60, 1.0f / 60.0f, size));
        CHECK(different(o.mixer().image(), target) == 0);
    }

    TEST_CASE("C1b GL: the karaoke layer lies once above the mix — also in the gap")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        namespace ly = lumi::multieffect::lyrics;
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = colorPreset(dir, QStringLiteral("A.lvfx"), 0x203040);
        const QString b = colorPreset(dir, QStringLiteral("B.lvfx"), 0x102010);
        const QSize size(320, 240);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), {clip(a, 0, 4000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(b, 0, 4000, MixMode::Additive)}));

        // ohne Ebene: das Bild der beiden Clips
        MultiEffectVisualizer::setKaraokeLayer(false);
        Playback without;
        without.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(without.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(without.karaokeOverlaid());
        const QImage imageWithout = without.mixer().image();

        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setLyricsTitleOffset(0);
        MultiEffectVisualizer::setLyrics(ly::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);

        // ein Renderer allein mit demselben Songtext ueber einem der beiden
        // Presets: so viele Pixel Text (ueber der Vorgabe-Kette eines leeren
        // Renderers waeren es andere — der Grund dort ist nicht einfarbig)
        MultiEffectVisualizer alone;
        REQUIRE(alone.loadChainFile(a));
        alone.initialize();
        alone.resize(size);
        Canvas lAlone;
        for (int i = 0; i < 5; ++i) lAlone.render(alone, 1.0f / 60.0f, size);
        REQUIRE(alone.debugKaraokeDrawn());
        const int textAlone = different(lAlone.image().convertToFormat(QImage::Format_ARGB32),
                                           alone.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32));
        REQUIRE(textAlone > 0);

        Playback with;
        with.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());
        const int text = different(with.mixer().image(), imageWithout);
        MESSAGE("Karaoke over two clips: " << text << " pixels, one renderer alone: " << textAlone);
        // einmal, nicht je Clip: genau so viele Pixel wie bei einem Renderer allein
        CHECK(text == textAlone);

        // --- S101, die Zeile KARAOKE (Entscheid Patrik KS1: a): ihr Pegel bestimmt, wie
        //     stark die Ebene aufliegt — VISUAL und MASTER blenden den Songtext nicht mit
        const auto distance = [&imageWithout](const QImage& image) {
            const QImage a = image.convertToFormat(QImage::Format_ARGB32);
            const QImage b = imageWithout.convertToFormat(QImage::Format_ARGB32);
            std::int64_t sum = 0;
            for (int y = 0; y < a.height(); ++y)
                for (int x = 0; x < a.width(); ++x)
                {
                    const QColor p = a.pixelColor(x, y);
                    const QColor q = b.pixelColor(x, y);
                    sum += std::abs(p.red() - q.red()) + std::abs(p.green() - q.green()) +
                             std::abs(p.blue() - q.blue());
                }
            return sum;
        };
        const std::int64_t full = distance(with.mixer().image());
        REQUIRE(full > 0);
        Composition half = k;
        half.karaokeCurve.baseLevel = 0.5;
        half.visualCurve.baseLevel = 1.0;
        with.replaceComposition(half);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());
        const std::int64_t halfDistance = distance(with.mixer().image());
        MESSAGE("Karaoke at level 1: " << full << ", at level 0.5: " << halfDistance);
        CHECK(halfDistance > 0);
        CHECK(halfDistance < full * 0.8);
        CHECK(halfDistance > full * 0.2);
        Composition path = k;
        path.karaokeCurve.baseLevel = 0.0;
        with.replaceComposition(path);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(with.karaokeOverlaid());
        CHECK(distance(with.mixer().image()) == 0);
        with.replaceComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK(with.karaokeOverlaid());

        // in der Luecke: schwarz mit Songtext
        for (int i = 0; i < 3; ++i) REQUIRE(with.render(9000, 1.0f / 60.0f, size));
        CHECK(with.mixedClips() == 0);
        CHECK(with.karaokeOverlaid());

        // Ebene aus: sofort weg
        MultiEffectVisualizer::setKaraokeLayer(false);
        REQUIRE(with.render(1000, 1.0f / 60.0f, size));
        CHECK_FALSE(with.karaokeOverlaid());

        MultiEffectVisualizer::setLyrics(ly::Lyrics{});
        MultiEffectVisualizer::notifyPlayPosition(0);
    }

    TEST_CASE("C3c GL: while editing a clip keeps its renderer — even in another slot")
    {
        Gl gl;
        if (!gl.good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString beam = barPreset(dir, QStringLiteral("Balken.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize size(64, 64);

        // CH1: Balken 0–10 s, Blau 20–30 s · CH2: noch einmal Balken 0–10 s
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"),
                                        {clip(beam, 0, 10000), clip(blue, 20000, 30000)}));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), {clip(beam, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(w.render(1000, 1.0f / 60.0f, size));
        MultiEffectVisualizer* const bottom = w.rendererOf(0, 0);
        MultiEffectVisualizer* const top = w.rendererOf(1, 0);
        REQUIRE(bottom != nullptr);
        REQUIRE(top != nullptr);
        CHECK(bottom != top);
        CHECK(w.rendererOf(0, 1) == nullptr);  // Blau laeuft noch nicht
        CHECK(w.rendererOf(5, 0) == nullptr);
        CHECK(w.rendererCount() == 2);
        const auto startUps = w.startUps().size();

        // --- ein anderer Clip wird verschoben: beide Renderer bleiben, nichts legt sich neu an
        k.channels[0].clips[1].startMs = 40000;
        k.channels[0].clips[1].endMs = 50000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == bottom);
        CHECK(w.rendererOf(1, 0) == top);
        REQUIRE(w.render(1016, 1.0f / 60.0f, size));
        CHECK(w.rendererOf(0, 0) == bottom);
        CHECK(w.startUps().size() == startUps);
        CHECK(w.composition().channels[0].clips[1].startMs == 40000);

        // --- der laufende Clip selbst wird laenger: er behaelt seinen Renderer
        k.channels[0].clips[0].endMs = 15000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == bottom);

        // --- der Clip aus CH1 zieht nach CH2 um: sein Renderer folgt ihm,
        //     der Clip, der dort schon lag, behaelt den seinen
        Composition relocated = k;
        relocated.channels[1].clips.push_back(clip(beam, 12000, 27000));
        relocated.channels[0].clips.erase(relocated.channels[0].clips.begin());
        w.replaceComposition(relocated);
        CHECK(w.rendererOf(1, 0) == top);
        CHECK(w.rendererOf(1, 1) == bottom);
        CHECK(w.rendererOf(0, 0) == nullptr);  // dort liegt jetzt Blau, das nicht laeuft
        CHECK(w.rendererCount() == 2);
        CHECK(w.startUps().size() == startUps);

        // --- ein Clip verschwindet: sein Renderer geht
        Composition without = relocated;
        without.channels[1].clips.erase(without.channels[1].clips.begin());  // der mit `oben`
        w.replaceComposition(without);
        CHECK(w.rendererCount() == 1);
        CHECK(w.rendererOf(1, 0) == bottom);  // der verbliebene ist nachgerueckt

        // --- ein Clip bekommt eine andere Datei: der alte Renderer geht, ein neuer legt sich an
        Composition other = without;
        other.channels[1].clips[0] = clip(blue, 0, 27000);
        w.replaceComposition(other);
        CHECK(w.rendererCount() == 0);
        REQUIRE(w.render(1050, 1.0f / 60.0f, size));
        CHECK(w.rendererOf(1, 0) != nullptr);
        CHECK(w.startUps().size() == startUps + 1);

        // --- eine NEUE Komposition (setKomposition) entlaedt dagegen alles
        w.setComposition(k);
        CHECK(w.rendererCount() == 0);
    }
}
