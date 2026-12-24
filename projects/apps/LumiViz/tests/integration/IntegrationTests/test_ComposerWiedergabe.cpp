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
    bool gut = false;

    Gl()
    {
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        if (!ctx.create()) return;
        surface.setFormat(ctx.format());
        surface.create();
        gut = surface.isValid() && ctx.makeCurrent(&surface);
    }
};

/// Preset-Datei, die das Bild einfarbig fuellt.
QString farbPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = farbe;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

/// Preset-Datei mit eigenem Zustand: wandernde Balken und Feedback.
QString balkenPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;
    ChainNode balken;
    balken.params = DebugBarsParams{farbe, -2.5f};
    ChainNode blit;
    blit.params = BlitterFeedbackParams{};
    root.children = {clear, balken, blit};
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

VisualClip clip(const QString& datei, std::int64_t start, std::int64_t ende,
                MixMode art = MixMode::Normal)
{
    VisualClip c;
    c.file = datei;
    c.startMs = start;
    c.endMs = ende;
    c.mixMode = art;
    return c;
}

Channel visualKanal(const QString& name, std::vector<VisualClip> clips)
{
    Channel k;
    k.art = ChannelKind::Visual;
    k.name = name;
    k.clips = std::move(clips);
    return k;
}

int verschieden(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

}  // namespace

TEST_SUITE("ComposerWiedergabe")
{
    // -------------------------------------------------------------------------
    // Modell (ohne GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b Modell: Pegelkurve — ohne Punkte voll, zwischen Punkten nach der Kurvenform, Blenden")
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
        Clip spaet = clip(QStringLiteral("a.lvfx"), 5000, 25000);  // 20 s
        ClipSegment einfahren;
        einfahren.extentMs = 10000;
        einfahren.placement = 0.25;  // Mitte bei 5 s: das Stueck liegt auf [0, 10 s)
        einfahren.form.art = FormArt::Piece;
        einfahren.form.points = {ShapePoint{0.0, 0.0}, ShapePoint{0.6, 0.0}, ShapePoint{1.0, 1.0}};
        einfahren.form.sanitize();
        REQUIRE(einfahren.form.points.size() == 3);
        CHECK(einfahren.form.points.front().y == doctest::Approx(0.0));  // `richte` laesst das Ende unten
        spaet.pieces.push_back(einfahren);
        spaet.out.durationMs = 2000;
        CHECK(spaet.levelAt(0) == doctest::Approx(0.0));      // der Clip laeuft, unsichtbar
        CHECK(spaet.levelAt(3000) == doctest::Approx(0.0));
        CHECK(spaet.levelAt(6000) == doctest::Approx(0.0));
        CHECK(spaet.levelAt(8000) == doctest::Approx(0.5));   // spaeter einblenden
        CHECK(spaet.levelAt(10000) == doctest::Approx(1.0));
        CHECK(spaet.levelAt(15000) == doctest::Approx(1.0));  // oben bleiben
        CHECK(spaet.levelAt(19000) == doctest::Approx(0.5));  // die Ausblendung wie gewohnt
        // die Datei traegt die Form unveraendert
        Composition mitSpaet;
        mitSpaet.channels.push_back(visualKanal(QStringLiteral("CH1"), {spaet}));
        Composition gelesen;
        REQUIRE(fromJson(alsJson(mitSpaet), gelesen));
        REQUIRE(gelesen.channels[0].clips.size() == 1);
        CHECK(gelesen.channels[0].clips[0].levelAt(3000) == doctest::Approx(0.0));
        CHECK(gelesen.channels[0].clips[0].levelAt(8000) == doctest::Approx(0.5));
    }

    TEST_CASE("C1b Modell: richte — sortiert, loest Ueberlappung im Kanal, meldet es; Laenge")
    {
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"),
                                        {clip(QStringLiteral("b.lvfx"), 3000, 6000),
                                         clip(QStringLiteral("a.lvfx"), 0, 4000),
                                         clip(QStringLiteral("c.lvfx"), 9000, 9000)}));
        k.channels[0].clips[0].baseLevel = 2.0;
        k.channels[0].clips[0].in.durationMs = -5;
        k.channels[0].clips[0].out.durationMs = 9999;  // laenger als der Clip: bleibt, wie eingestellt
        k.channels[0].clips[0].pieces = {ClipSegment{3.0, -100, false, LevelShape{}}};
        QStringList bericht;
        k.sanitize(&bericht);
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
        CHECK(bericht.size() == 2);
        CHECK(k.length() == 10000);                     // Ende des letzten Clips
        k.lengthMs = 60000;
        CHECK(k.length() == 60000);
    }

    TEST_CASE("Schleife S99, Modell: Ueberlappung, Umlauf, die zweite Stelle, Blende der ganzen Komposition — und die Datei")
    {
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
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

    TEST_CASE("Kanalfarben S100, Modell: zwei Reihen, die Farbe gehoert dem Kanal — und die Datei")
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
        const std::int32_t zweiterBild = k.channels[2].color;
        REQUIRE(deleteChannel(k, 0));
        CHECK(k.channels[1].color == zweiterBild);
        CHECK(k.colorOf(1) == zweiterBild);
        // und ein neuer bekommt die frei gewordene
        const int neu = insertChannel(k);
        CHECK(k.channels[static_cast<std::size_t>(neu)].color == seriesColor(ChannelKind::Visual, 0));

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
        Composition alt;
        alt.channels.push_back(visualKanal(QStringLiteral("CH1"), {}));
        alt.channels.push_back(visualKanal(QStringLiteral("CH2"), {}));
        Channel ton;
        ton.art = ChannelKind::Audio;
        ton.name = QStringLiteral("A1");
        alt.channels.push_back(ton);
        CHECK_FALSE(alsJson(alt).value(QStringLiteral("channels")).toArray().at(0).toObject().contains(
            QStringLiteral("color")));
        Composition gelesen;
        REQUIRE(fromJson(alsJson(alt), gelesen));
        CHECK(gelesen.channels[0].color == -1);
        CHECK(gelesen.colorOf(0) == seriesColor(ChannelKind::Visual, 0));
        CHECK(gelesen.colorOf(1) == seriesColor(ChannelKind::Visual, 1));
        CHECK(gelesen.colorOf(2) == seriesColor(ChannelKind::Audio, 0));
        gelesen.assignColors();
        CHECK(gelesen.channels[0].color == seriesColor(ChannelKind::Visual, 0));
        CHECK(gelesen.channels[1].color == seriesColor(ChannelKind::Visual, 1));
        CHECK(gelesen.channels[2].color == seriesColor(ChannelKind::Audio, 0));
        // eine gesetzte Farbe bleibt dabei
        gelesen.channels[1].color = 0x123456;
        gelesen.assignColors();
        CHECK(gelesen.channels[1].color == 0x123456);
    }

    TEST_CASE("Kanaele verschieben S100, Modell: die Reihenfolge ist die Mischreihenfolge — Plaetze, Farben, Datei")
    {
        Composition k;
        for (const char* name : {"CH1", "A1", "CH2", "CH3"})
            (void)insertChannel(k, QString::fromLatin1(name),
                                name[0] == 'A' ? ChannelKind::Audio : ChannelKind::Visual);
        const auto namen = [&k] {
            QStringList alle;
            for (const Channel& kanal : k.channels) alle << kanal.name;
            return alle.join(QLatin1Char(' '));
        };
        const std::int32_t farbeCh1 = k.channels[0].color;
        // nach unten: die dazwischen ruecken auf
        REQUIRE(moveChannel(k, 0, 2));
        CHECK(namen() == QStringLiteral("A1 CH2 CH1 CH3"));
        CHECK(k.channels[2].color == farbeCh1);  // die Farbe geht mit dem Kanal
        CHECK(slotAfterMove(0, 0, 2) == 2);
        CHECK(slotAfterMove(1, 0, 2) == 0);
        CHECK(slotAfterMove(2, 0, 2) == 1);
        CHECK(slotAfterMove(3, 0, 2) == 3);
        // nach oben
        REQUIRE(moveChannel(k, 3, 0));
        CHECK(namen() == QStringLiteral("CH3 A1 CH2 CH1"));
        CHECK(slotAfterMove(3, 3, 0) == 0);
        CHECK(slotAfterMove(0, 3, 0) == 1);
        CHECK(slotAfterMove(2, 3, 0) == 3);
        CHECK(slotAfterMove(-1, 3, 0) == -1);  // keine Auswahl bleibt keine
        // was es nicht gibt, aendert nichts
        CHECK_FALSE(moveChannel(k, 1, 1));
        CHECK_FALSE(moveChannel(k, -1, 2));
        CHECK_FALSE(moveChannel(k, 0, 4));
        CHECK(namen() == QStringLiteral("CH3 A1 CH2 CH1"));
        // die Datei traegt die neue Reihenfolge — sie ist der Stapel der Bild-Kanaele, unten zuerst
        Composition g;
        REQUIRE(fromJson(alsJson(k), g));
        REQUIRE(g.channels.size() == 4);
        CHECK(g.channels[0].name == QStringLiteral("CH3"));
        CHECK(g.channels[3].name == QStringLiteral("CH1"));
        CHECK(g.channels[3].color == farbeCh1);

        // nach Art ordnen (Entscheid Patrik S1 a): innerhalb der Art bleibt die Reihenfolge —
        // der Stapel der Bild-Kanaele (CH3, CH2, CH1) aendert sich nicht
        (void)insertChannel(k, QStringLiteral("A2"), ChannelKind::Audio);  // CH3 A1 CH2 CH1 A2
        CHECK_FALSE(isSortedByKind(k, true));
        CHECK_FALSE(isSortedByKind(k, false));
        const std::vector<int> bildVorn = sortByKind(k, true);
        CHECK(namen() == QStringLiteral("CH3 CH2 CH1 A1 A2"));
        CHECK(bildVorn == std::vector<int>{0, 3, 1, 2, 4});  // je altem Platz der neue
        CHECK(isSortedByKind(k, true));
        CHECK(sortByKind(k, true).empty());  // lag schon so
        const std::vector<int> tonVorn = sortByKind(k, false);
        CHECK(namen() == QStringLiteral("A1 A2 CH3 CH2 CH1"));
        CHECK(tonVorn == std::vector<int>{2, 3, 4, 0, 1});
        CHECK(isSortedByKind(k, false));
        // nur eine Art: liegt in beiden Richtungen schon richtig
        Composition nurBild = newComposition();
        (void)insertChannel(nurBild);
        CHECK(isSortedByKind(nurBild, true));
        CHECK(isSortedByKind(nurBild, false));
    }

    TEST_CASE("Kurve der Komposition S100, Modell: Blenden mit Form, Grundpegel, Stuecke an fester Zeit — und die Datei")
    {
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(QStringLiteral("a.lvfx"), 0, 60000)}));
        CHECK_FALSE(k.hasCurve());
        CHECK_FALSE(alsJson(k).contains(QStringLiteral("level")));

        // eine Blende mit Form: derselbe Wert wie die Blende eines Clips
        k.fadeInMs = 4000;
        k.fadeInShape = simpleFade(CurveShape::SCurve);
        Clip vergleich = clip(QStringLiteral("a.lvfx"), 0, 60000);
        vergleich.setFades(4000, 0, CurveShape::SCurve);
        CHECK(k.hasCurve());
        CHECK(k.fadeAt(0) == doctest::Approx(0.0));
        CHECK(k.fadeAt(1000) == doctest::Approx(vergleich.levelAt(1000)));
        CHECK(k.fadeAt(1000) < 0.25);  // nicht mehr linear
        CHECK(k.fadeAt(2000) == doctest::Approx(0.5));
        CHECK(k.fadeAt(4000) == doctest::Approx(1.0));

        // der Grundpegel gilt zwischen den Teilen, die Blende laeuft bis zu ihm
        k.baseLevel = 0.8;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.8));
        CHECK(k.fadeAt(2000) == doctest::Approx(0.4));

        // ein Stueck an fester Zeit: Delle um 30 s, 10 s weit — in der Mitte auf null
        TotalSegment delleBei30;
        delleBei30.centerMs = 30000;
        delleBei30.extentMs = 10000;
        k.totalSegments.push_back(delleBei30);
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
        std::vector<int> herkunft;
        CHECK(k.curveAsClip(&herkunft).pieces.empty());
        CHECK(herkunft.empty());
        // wird sie wieder laenger, ist es wieder da
        k.channels[0].clips[0].endMs = 60000;
        CHECK(k.fadeAt(30000) == doctest::Approx(0.0));

        // als Clip und zurueck: nichts aendert sich — auch ein Stueck hinter dem Ende bleibt
        TotalSegment hinten;
        hinten.centerMs = 90000;
        hinten.extentMs = 4000;
        k.totalSegments.push_back(hinten);
        const Clip alsClip = k.curveAsClip(&herkunft);
        CHECK(alsClip.durationMs() == 60000);
        REQUIRE(alsClip.pieces.size() == 1);
        REQUIRE(herkunft.size() == 1);
        CHECK(herkunft[0] == 0);
        CHECK(alsClip.pieces[0].placement == doctest::Approx(0.5));
        Composition zurueck = k;
        zurueck.setCurveFromClip(alsClip);
        CHECK(zurueck.totalSegments.size() == 2);
        for (const std::int64_t stelle : {0, 1000, 2000, 27000, 30000, 33000, 59000})
            CHECK(zurueck.fadeAt(stelle) == doctest::Approx(k.fadeAt(stelle)));
        // bearbeitet: das Stueck im Clip auf drei Viertel geschoben = 45 s
        Clip bearbeitet = alsClip;
        bearbeitet.pieces[0].placement = 0.75;
        bearbeitet.baseLevel = 1.0;
        zurueck.setCurveFromClip(bearbeitet);
        CHECK(zurueck.baseLevel == doctest::Approx(1.0));
        CHECK(zurueck.fadeAt(45000) == doctest::Approx(0.0));
        CHECK(zurueck.fadeAt(30000) == doctest::Approx(1.0));
        // ganz ans Ende geschoben: die Mitte bleibt vor dem Ende, das Stueck verschwindet nicht
        bearbeitet.pieces[0].placement = 1.0;
        zurueck.setCurveFromClip(bearbeitet);
        CHECK(zurueck.curveAsClip().pieces.size() == 1);

        // die Datei: Formen, Grundpegel und Stuecke (als feste Zeit), Roundtrip
        k.fadeOutMs = 8000;
        const QJsonObject json = alsJson(k);
        const QJsonObject blende = json.value(QStringLiteral("fade")).toObject();
        CHECK(blende.contains(QStringLiteral("inShape")));
        CHECK_FALSE(blende.contains(QStringLiteral("outShape")));  // linear: wie bisher
        const QJsonObject pegel = json.value(QStringLiteral("level")).toObject();
        CHECK(pegel.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.8));
        REQUIRE(pegel.value(QStringLiteral("shapes")).toArray().size() == 2);
        CHECK(pegel.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition g;
        REQUIRE(fromJson(json, g));
        CHECK(alsJson(g) == json);
        for (const std::int64_t stelle : {0, 1000, 30000, 56000, 60000})
            CHECK(g.fadeAt(stelle) == doctest::Approx(k.fadeAt(stelle)));

        // eine Datei aus S99 (nur Dauern): lineare Blenden, kein Grundpegel, keine Stuecke
        QJsonObject alt = alsJson(Composition{});
        QJsonObject nurDauern;
        nurDauern.insert(QStringLiteral("in"), 4000.0);
        nurDauern.insert(QStringLiteral("out"), 8000.0);
        alt.insert(QStringLiteral("fade"), nurDauern);
        Composition a;
        REQUIRE(fromJson(alt, a));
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

    TEST_CASE("Visual- und Audio-Master S101, Modell: je eine Kurve nur fuer Bild und nur fuer Ton, mal MASTER — und die Datei")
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
        TotalSegment durchsage;
        durchsage.centerMs = 30000;
        durchsage.extentMs = 10000;
        k.audioCurve.pieces.push_back(durchsage);
        CHECK(k.audioLevelAt(30000) == doctest::Approx(0.0));
        CHECK(k.audioLevelAt(20000) == doctest::Approx(0.4));
        CHECK(k.visualLevelAt(30000) == doctest::Approx(0.8));

        // als Clip und zurueck — wie die Kurve der Komposition, aber in die eigene Kurve
        std::vector<int> herkunft;
        Clip alsClip = k.curveAsClip(&herkunft, MasterArt::Audio);
        CHECK(alsClip.durationMs() == 60000);
        CHECK(alsClip.baseLevel == doctest::Approx(0.5));
        REQUIRE(alsClip.pieces.size() == 1);
        CHECK(alsClip.pieces[0].placement == doctest::Approx(0.5));
        alsClip.pieces[0].placement = 0.75;
        Composition zurueck = k;
        zurueck.setCurveFromClip(alsClip, MasterArt::Audio);
        REQUIRE(zurueck.audioCurve.pieces.size() == 1);
        CHECK(zurueck.audioCurve.pieces[0].centerMs == 45000);
        CHECK(zurueck.totalSegments.empty());  // MASTER und VISUAL bleiben
        CHECK(zurueck.baseLevel == doctest::Approx(0.8));
        CHECK(zurueck.visualCurve.fadeInMs == 4000);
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
        const QJsonObject bild = json.value(QStringLiteral("visualMaster")).toObject();
        const QJsonObject ton = json.value(QStringLiteral("audioMaster")).toObject();
        CHECK(bild.value(QStringLiteral("in")).toDouble() == 4000);
        CHECK_FALSE(bild.contains(QStringLiteral("inShape")));  // linear: nicht geschrieben
        CHECK_FALSE(bild.contains(QStringLiteral("base")));
        CHECK(ton.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.5));
        REQUIRE(ton.value(QStringLiteral("shapes")).toArray().size() == 1);
        CHECK(ton.value(QStringLiteral("shapes")).toArray().at(0).toObject().value(QStringLiteral("at")).toDouble() ==
              30000);
        Composition gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(alsJson(gelesen) == json);
        for (const std::int64_t stelle : {0, 1000, 20000, 30000, 59000})
        {
            CHECK(gelesen.visualLevelAt(stelle) == doctest::Approx(k.visualLevelAt(stelle)));
            CHECK(gelesen.audioLevelAt(stelle) == doctest::Approx(k.audioLevelAt(stelle)));
        }

        // ohne die zwei Kurven sieht die Datei aus wie bisher — und eine solche Datei liest sich ohne sie
        const QJsonObject ohne = alsJson(Composition{});
        CHECK_FALSE(ohne.contains(QStringLiteral("visualMaster")));
        CHECK_FALSE(ohne.contains(QStringLiteral("audioMaster")));
        Composition alt;
        REQUIRE(fromJson(ohne, alt));
        CHECK_FALSE(alt.hasCurve(MasterArt::Image));
        CHECK_FALSE(alt.hasCurve(MasterArt::Audio));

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

    TEST_CASE("C1b Datei: .lvcomp — Roundtrip aller Felder, relative Pfade, fehlende Datei gemeldet")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("presets")));
        const QString innen = dir.filePath(QStringLiteral("presets/Innen.lvfx"));
        {
            QFile f(innen);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{}");
        }
        const QString aussen = QDir::cleanPath(QDir::tempPath() + QStringLiteral("/gibt-es-nicht/Aussen.avs"));

        Composition k;
        k.lengthMs = 120000;
        k.gridSeconds = 0.5;
        VisualClip a = clip(innen, 1000, 9000, MixMode::Additive);
        a.baseLevel = 0.75;
        a.in = {2000, simpleFade(CurveShape::SCurve)};
        a.out = {12000, simpleFade(CurveShape::Hold)};  // laenger als der Clip: bleibt so in der Datei
        a.pieces = {ClipSegment{0.25, 1500, true, dip()}};
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {a}));
        Channel zwei = visualKanal(QStringLiteral("CH2"), {clip(aussen, 5000, 7000, MixMode::Xor)});
        zwei.an = false;
        k.channels.push_back(zwei);
        Channel audio;
        audio.art = ChannelKind::Audio;
        audio.name = QStringLiteral("Audio");
        // ein Ton-Clip (C5): Start und Ende wie ein Bild-Clip, dazu Einsatz, Song-Laenge und Pegelkurve
        Clip song = clip(innen, 2000, 62000);
        song.onsetMs = 15000;
        song.quellMs = 200000;
        song.out = {4000, simpleFade(CurveShape::EaseOut)};
        audio.clips.push_back(song);
        k.channels.push_back(audio);

        const QString pfad = dir.filePath(QStringLiteral("Programm.lvcomp"));
        REQUIRE(saveComposition(k, pfad));

        // in der Datei: darunter relativ, ausserhalb absolut
        QFile f(pfad);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject wurzel = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(wurzel.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-composition"));
        const QJsonArray kanaele = wurzel.value(QStringLiteral("channels")).toArray();
        REQUIRE(kanaele.size() == 3);
        CHECK(kanaele[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .value(QStringLiteral("file")).toString() == QStringLiteral("presets/Innen.lvfx"));
        CHECK(QFileInfo(kanaele[1].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                            .value(QStringLiteral("file")).toString()).isAbsolute());

        Composition g;
        QStringList bericht;
        REQUIRE(loadComposition(pfad, g, &bericht));
        CHECK(g.lengthMs == 120000);
        CHECK(g.gridSeconds == doctest::Approx(0.5));
        REQUIRE(g.channels.size() == 3);
        REQUIRE(g.channels[0].clips.size() == 1);
        const VisualClip& ga = g.channels[0].clips[0];
        CHECK(QFileInfo(ga.file) == QFileInfo(innen));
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
        CHECK(QFileInfo(g.channels[1].clips[0].file) == QFileInfo(aussen));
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
        CHECK(kanaele[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                  .contains(QStringLiteral("offset")));
        CHECK_FALSE(kanaele[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("offset")));
        CHECK_FALSE(kanaele[2].toObject().value(QStringLiteral("clips")).toArray()[0].toObject()
                        .contains(QStringLiteral("blend")));
        // die fehlende Datei ist gemeldet, der Clip bleibt
        REQUIRE(bericht.size() == 1);
        CHECK(bericht[0].contains(QStringLiteral("Aussen.avs")));

        // etwas anderes ist keine Komposition
        Composition h;
        CHECK_FALSE(fromJson(QJsonObject{{QStringLiteral("format"), QStringLiteral("anders")}}, h));
        CHECK_FALSE(loadComposition(dir.filePath(QStringLiteral("fehlt.lvcomp")), h));
    }

    TEST_CASE("C1b Uhr: Start, Stopp, Sprung, Ende — die Zeit laeuft nur, wenn sie laeuft")
    {
        std::int64_t jetzt = 500000;  // die Zeitquelle des Tests
        Clock uhr([&jetzt] { return jetzt; });
        CHECK_FALSE(uhr.running());
        CHECK(uhr.positionMs() == 0);
        jetzt += 3000;
        CHECK(uhr.positionMs() == 0);  // steht

        uhr.start();
        CHECK(uhr.running());
        jetzt += 1500;
        CHECK(uhr.positionMs() == 1500);
        uhr.stop();
        jetzt += 9000;
        CHECK(uhr.positionMs() == 1500);  // angehalten bleibt die Stelle

        uhr.jumpTo(10000);  // Sprung im Stand
        CHECK(uhr.positionMs() == 10000);
        CHECK_FALSE(uhr.running());
        uhr.start();
        jetzt += 250;
        CHECK(uhr.positionMs() == 10250);
        uhr.jumpTo(2000);  // Sprung im Lauf: laeuft von dort weiter
        CHECK(uhr.running());
        jetzt += 100;
        CHECK(uhr.positionMs() == 2100);
        uhr.jumpTo(-50);
        CHECK(uhr.positionMs() == 0);

        // Ende: die Uhr haelt dort; ein neuer Start beginnt von vorn
        uhr.setLengthMs(5000);
        jetzt += 4000;
        CHECK(uhr.positionMs() == 4000);
        CHECK(uhr.running());
        jetzt += 4000;
        CHECK(uhr.positionMs() == 5000);
        CHECK_FALSE(uhr.running());
        uhr.start();
        CHECK(uhr.running());
        jetzt += 300;
        CHECK(uhr.positionMs() == 300);
        uhr.jumpTo(99999);
        CHECK(uhr.positionMs() == 5000);
        uhr.toStart();
        CHECK(uhr.positionMs() == 0);

        Clock wand;  // die Vorgabe-Zeitquelle: steht, bis man sie startet
        CHECK(wand.positionMs() == 0);
    }

    TEST_CASE("Schleife S99, Uhr: mit Ueberlappung dauert ein Umlauf kuerzer, und im Fenster laufen zwei Stellen")
    {
        std::int64_t jetzt = 1000;
        Clock uhr([&jetzt] { return jetzt; });
        uhr.setLengthMs(60000);
        uhr.setOverlapMs(10000);
        CHECK(uhr.overlapMs() == 10000);
        CHECK(uhr.roundTripMs() == 50000);

        // ohne Schleife wirkt die Ueberlappung nicht: die Uhr laeuft bis ans Ende und haelt
        uhr.start();
        jetzt += 55000;
        CHECK(uhr.positionMs() == 55000);
        CHECK(uhr.secondPositionMs() == -1);
        jetzt += 10000;
        CHECK(uhr.positionMs() == 60000);
        CHECK_FALSE(uhr.running());
        uhr.stop();
        uhr.toStart();

        // Schleife: die erste Runde hat noch kein Ende, das hineinspielt
        uhr.setLoop(true);
        uhr.start();
        jetzt += 4000;
        CHECK(uhr.positionMs() == 4000);
        CHECK(uhr.secondPositionMs() == -1);
        CHECK_FALSE(uhr.wrapped());
        // nach 50 s beginnt der Anfang — das Ende laeuft daneben weiter
        jetzt += 46000;
        CHECK(uhr.positionMs() == 0);
        CHECK(uhr.secondPositionMs() == 50000);
        CHECK(uhr.wrapped());
        jetzt += 9999;
        CHECK(uhr.positionMs() == 9999);
        CHECK(uhr.secondPositionMs() == 59999);
        // hinter dem Fenster nur noch eine Stelle
        jetzt += 1;
        CHECK(uhr.positionMs() == 10000);
        CHECK(uhr.secondPositionMs() == -1);
        // die naechste Runde schlaegt wieder nach 50 s um
        jetzt += 43000;  // 53000 → 3000 im Fenster
        CHECK(uhr.positionMs() == 3000);
        CHECK(uhr.secondPositionMs() == 53000);
        CHECK(uhr.running());

        // Halt im Fenster: beide Stellen bleiben — und laufen nach Play zusammen weiter
        uhr.stop();
        jetzt += 7000;
        CHECK(uhr.positionMs() == 3000);
        CHECK(uhr.secondPositionMs() == 53000);
        CHECK(uhr.returnMs() == 53000);
        uhr.start();
        jetzt += 2000;
        CHECK(uhr.positionMs() == 5000);
        CHECK(uhr.secondPositionMs() == 55000);

        // ein Sprung ins vordere Fenster: kein Ende, das hineinspielt
        uhr.jumpTo(2000);
        CHECK(uhr.positionMs() == 2000);
        CHECK(uhr.secondPositionMs() == -1);
        // ein Sprung ins hintere Fenster: beide
        uhr.jumpTo(56000);
        CHECK(uhr.positionMs() == 6000);
        CHECK(uhr.secondPositionMs() == 56000);
        // ein Sprung dazwischen: eine
        uhr.jumpTo(30000);
        CHECK(uhr.positionMs() == 30000);
        CHECK(uhr.secondPositionMs() == -1);

        // Schleife aus im Fenster: die Komposition spielt ihr Ende aus und haelt
        uhr.jumpTo(57000);
        CHECK(uhr.positionMs() == 7000);
        uhr.setLoop(false);
        CHECK(uhr.running());
        CHECK(uhr.positionMs() == 57000);
        CHECK(uhr.secondPositionMs() == -1);
        jetzt += 5000;
        CHECK(uhr.positionMs() == 60000);
        CHECK_FALSE(uhr.running());

        // Schleife an im hinteren Bereich: der Anfang kommt dazu
        uhr.stop();
        uhr.jumpTo(52000);
        uhr.setLoop(true);
        CHECK_FALSE(uhr.running());
        CHECK(uhr.positionMs() == 2000);
        CHECK(uhr.secondPositionMs() == 52000);

        // die Ueberlappung aendern im Fenster: die hintere Stelle bleibt
        uhr.setOverlapMs(20000);  // Umlauf 40 s
        CHECK(uhr.roundTripMs() == 40000);
        CHECK(uhr.secondPositionMs() == 52000);
        CHECK(uhr.positionMs() == 12000);
        // mehr als die halbe Laenge wirkt nicht
        uhr.setOverlapMs(45000);
        CHECK(uhr.overlapMs() == 30000);
        CHECK(uhr.roundTripMs() == 30000);
        // ohne Ueberlappung ist alles wie bisher
        uhr.setOverlapMs(0);
        CHECK(uhr.roundTripMs() == 60000);
        CHECK(uhr.positionMs() == 52000);
        CHECK(uhr.secondPositionMs() == -1);
    }

    TEST_CASE("C2b Uhr: in der Schleife beginnt sie am Ende von vorn — und haelt wieder, wenn die Schleife aus ist")
    {
        std::int64_t jetzt = 70000;
        Clock uhr([&jetzt] { return jetzt; });
        uhr.setLengthMs(5000);
        uhr.setLoop(true);
        CHECK(uhr.loop());
        CHECK_FALSE(uhr.running());  // die Schleife startet nichts

        uhr.start();
        jetzt += 4000;
        CHECK(uhr.positionMs() == 4000);
        jetzt += 2500;  // ueber das Ende: von vorn
        CHECK(uhr.running());
        CHECK(uhr.positionMs() == 1500);
        jetzt += 12000;  // mehr als zwei Runden weiter
        CHECK(uhr.running());
        CHECK(uhr.positionMs() == 3500);

        // angehalten bleibt die Stelle der Runde, nicht die rohe Zeit
        uhr.stop();
        jetzt += 9000;
        CHECK(uhr.positionMs() == 3500);
        uhr.start();
        jetzt += 500;
        CHECK(uhr.positionMs() == 4000);

        // Sprung im Lauf, dann ueber das Ende
        uhr.jumpTo(4800);
        jetzt += 300;
        CHECK(uhr.positionMs() == 100);

        // Schleife aus, mitten in einer spaeteren Runde: die Stelle bleibt,
        // und am Ende haelt die Uhr wieder
        jetzt += 11000;  // 100 + 11000 = zwei Runden und 1100
        CHECK(uhr.positionMs() == 1100);
        uhr.setLoop(false);
        CHECK(uhr.running());
        CHECK(uhr.positionMs() == 1100);
        jetzt += 2000;
        CHECK(uhr.positionMs() == 3100);
        jetzt += 5000;
        CHECK(uhr.positionMs() == 5000);
        CHECK_FALSE(uhr.running());

        // am Ende stehend die Schleife einschalten: steht weiter; Start von vorn
        uhr.setLoop(true);
        CHECK_FALSE(uhr.running());
        CHECK(uhr.positionMs() == 5000);
        uhr.start();
        jetzt += 200;
        CHECK(uhr.positionMs() == 200);

        // ohne Laenge gibt es kein Ende und keine Schleife
        Clock endlos([&jetzt] { return jetzt; });
        endlos.setLoop(true);
        endlos.start();
        jetzt += 123456;
        CHECK(endlos.positionMs() == 123456);
        CHECK(endlos.running());
    }

    // -------------------------------------------------------------------------
    // Wiedergabe (GL)
    // -------------------------------------------------------------------------
    TEST_CASE("C1b GL: an jeder Stelle zeigt das Bild die erwarteten Clips mit den erwarteten Pegeln — auch nach einem Sprung")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xC00000);    // 192
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x000080);  // 128
        const QString gruen = farbPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize groesse(64, 64);

        // CH1: Rot 0–4 s, 1 s ein, 1 s aus · Luecke · Gruen 6–8 s
        // CH2: Blau 2–5 s additiv, haelt halben Pegel, steigt in der letzten Sekunde auf voll
        Composition k;
        VisualClip cRot = clip(rot, 0, 4000);
        cRot.setFades(1000, 1000);
        VisualClip cBlau = clip(blau, 2000, 5000, MixMode::Additive);
        fromOldPoints(cBlau, {{0, 0.5, CurveShape::Linear}, {2000, 0.5, CurveShape::Linear},
                                {3000, 1.0, CurveShape::Linear}});
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {cRot, clip(gruen, 6000, 8000)}));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), {cBlau}));

        Playback w;
        w.setComposition(k);
        w.setPreRollMs(0);  // hier zaehlt nur das Bild
        const auto bei = [&](std::int64_t stelle) {
            REQUIRE(w.render(stelle, 1.0f / 60.0f, groesse));
            return w.mixer().image().pixelColor(32, 32);
        };
        const auto nah = [](int ist, double soll) { return std::abs(ist - soll) <= 2.0; };

        struct Erwartung
        {
            std::int64_t stelle;
            double r, g, b;
            int clips;
        };
        const std::vector<Erwartung> soll = {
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
        for (const Erwartung& e : soll)
        {
            const QColor c = bei(e.stelle);
            CAPTURE(e.stelle);
            CHECK(nah(c.red(), e.r));
            CHECK(nah(c.green(), e.g));
            CHECK(nah(c.blue(), e.b));
            CHECK(w.mixedClips() == e.clips);
        }
        // --- dieselben Stellen in anderer Reihenfolge (Spruenge): dasselbe Bild
        for (const std::int64_t stelle : {7000, 500, 4500, 2500, 5500, 1500})
        {
            const auto it = std::find_if(soll.begin(), soll.end(),
                                         [&](const Erwartung& e) { return e.stelle == stelle; });
            const QColor c = bei(stelle);
            CAPTURE(stelle);
            CHECK(nah(c.red(), it->r));
            CHECK(nah(c.green(), it->g));
            CHECK(nah(c.blue(), it->b));
        }

        // --- ein ausgeschalteter Kanal faellt weg
        Composition ohne = k;
        ohne.channels[1].an = false;
        w.setComposition(ohne);
        const QColor c = bei(2500);
        CHECK(nah(c.red(), 192));
        CHECK(nah(c.blue(), 0));
        CHECK(w.mixedClips() == 1);

        // --- S101, Visual-Master: wirkt auf das Bild — der Audio-Master nicht
        Composition master = ohne;
        master.audioCurve.baseLevel = 0.1;  // nur der Ton
        w.setComposition(master);
        CHECK(nah(bei(2500).red(), 192));
        master.visualCurve.baseLevel = 0.5;
        w.setComposition(master);
        CHECK(nah(bei(2500).red(), 96));
        master.baseLevel = 0.5;  // MASTER dazu: malgenommen
        w.setComposition(master);
        CHECK(nah(bei(2500).red(), 48));
    }

    TEST_CASE("C1b GL: Vorwaermen und Entladen — Renderer gibt es nur fuer Clips, die laufen oder gleich dran sind")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = farbPreset(dir, QStringLiteral("A.lvfx"), 0xFF0000);
        const QString b = farbPreset(dir, QStringLiteral("B.lvfx"), 0x0000FF);
        const QSize groesse(64, 64);
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(a, 5000, 8000), clip(b, 20000, 22000)}));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"),
                                        {clip(dir.filePath(QStringLiteral("fehlt.lvfx")), 30000, 31000)}));
        Playback w;
        w.setComposition(k);
        CHECK(w.preRollMs() == 2000);
        const auto bei = [&](std::int64_t stelle) { REQUIRE(w.render(stelle, 1.0f / 60.0f, groesse)); };

        bei(0);  // weit vor allem
        CHECK(w.rendererCount() == 0);
        CHECK(w.mixedClips() == 0);
        bei(3500);  // im Vorlauf von A: angelegt, aber nicht gemischt
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        bei(6000);  // A laeuft
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.mixedClips() == 1);
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        bei(9000);  // A vorbei, B noch fern: entladen
        CHECK(w.rendererCount() == 0);
        bei(19000);  // im Vorlauf von B
        CHECK(w.hasRenderer(0, 1));
        CHECK_FALSE(w.hasRenderer(0, 0));
        bei(6000);  // Sprung zurueck: B geht, A kommt frisch
        CHECK(w.hasRenderer(0, 0));
        CHECK_FALSE(w.hasRenderer(0, 1));
        CHECK(w.rendererCount() == 1);

        // eine Datei, die es nicht gibt: gemeldet, schwarz, kein Absturz —
        // und nicht in jedem Bild neu versucht
        CHECK(w.report().isEmpty());
        bei(30500);
        bei(30600);
        CHECK(w.mixedClips() == 0);
        CHECK(w.report().size() == 1);
        CHECK(w.report()[0].contains(QStringLiteral("fehlt.lvfx")));

        w.unloadAll();
        CHECK(w.rendererCount() == 0);
    }

    TEST_CASE("S126 D1 GL: ein ausgeschalteter Clip zeigt nichts und bekommt keinen Renderer — darunter liegt, was darunter ist")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize groesse(64, 64);
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(rot, 0, 10000)}));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), {clip(blau, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        REQUIRE(w.render(5000, 1.0f / 60.0f, groesse));
        CHECK(w.mixer().image().pixelColor(32, 32).blue() > 250);  // CH2 liegt oben

        // CH2 aus: das Rote darunter, und der blaue Clip hat keinen Renderer mehr
        k.channels[1].clips[0].an = false;
        w.setComposition(k);
        REQUIRE(w.render(5033, 1.0f / 60.0f, groesse));
        CHECK(w.mixer().image().pixelColor(32, 32).red() > 250);
        CHECK(w.mixer().image().pixelColor(32, 32).blue() < 5);
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(1, 0));
        // auch nicht im Vorlauf
        REQUIRE(w.render(0, 1.0f / 60.0f, groesse));
        CHECK_FALSE(w.hasRenderer(1, 0));

        // beide aus: schwarz, wie eine Luecke
        k.channels[0].clips[0].an = false;
        w.setComposition(k);
        REQUIRE(w.render(5066, 1.0f / 60.0f, groesse));
        CHECK(w.mixedClips() == 0);
        CHECK(w.mixer().image().pixelColor(32, 32) == QColor(0, 0, 0));
        w.unloadAll();
    }

    TEST_CASE("Schleife S99 GL: im Fenster laufen die Clips beider Stellen, ein Clip in beiden einmal — Vorwaermen ueber den Umschlag")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QString gruen = farbPreset(dir, QStringLiteral("Gruen.lvfx"), 0x00FF00);
        const QSize groesse(64, 64);
        const auto nah = [](int ist, int soll) { return std::abs(ist - soll) <= 3; };

        // Laenge 10 s, Ueberlappung 2 s: Rot blendet am Anfang ein, Blau am Ende aus — im selben Kanal
        VisualClip anfang = clip(rot, 0, 4000);
        anfang.setFades(2000, 0);
        VisualClip ende = clip(blau, 6000, 10000);
        ende.setFades(0, 2000);
        Composition k;
        k.overlapMs = 2000;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {anfang, ende}));
        Playback w;
        w.setComposition(k);
        const auto mitte = [&] { return w.mixer().image().pixelColor(32, 32); };

        // erste Runde, Stelle 1 s: nur der Anfang (halb eingeblendet)
        REQUIRE(w.render(1000, 1.0f / 60.0f, groesse));
        CHECK(w.mixedClips() == 1);
        CHECK(nah(mitte().red(), 128));
        CHECK(mitte().blue() == 0);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // im Fenster: vorn 1 s, hinten 9 s — beide Clips laufen; das Ende liegt unten, der
        // Anfang darueber: Rot 0,5 ueber (Blau 0,5 ueber Schwarz) = Rot 128, Blau 64
        Playback::LoopPlacement fenster;
        fenster.secondMs = k.endPositionFor(1000);
        REQUIRE(fenster.secondMs == 9000);
        REQUIRE(w.render(1000, 1.0f / 60.0f, groesse, false, fenster));
        CHECK(w.mixedClips() == 2);
        CHECK(w.hasRenderer(0, 0));
        CHECK(w.hasRenderer(0, 1));
        CHECK(nah(mitte().red(), 128));
        CHECK(nah(mitte().blue(), 64));
        // hinter dem Fenster wieder einer
        REQUIRE(w.render(2500, 1.0f / 60.0f, groesse));
        CHECK(w.mixedClips() == 1);
        CHECK_FALSE(w.hasRenderer(0, 1));

        // --- Vorwaermen ueber den Umschlag: 1 s vor dem Umschlag (Stelle 7 s, Umlauf 8 s)
        //     bekommt der erste Clip der naechsten Runde seinen Renderer
        REQUIRE(w.render(7000, 1.0f / 60.0f, groesse));
        CHECK_FALSE(w.hasRenderer(0, 0));  // ohne Schleife: der Anfang ist fern
        Playback::LoopPlacement vorUmschlag;
        vorUmschlag.wrapInMs = k.roundTripMs() - 7000;
        REQUIRE(w.render(7000, 1.0f / 60.0f, groesse, false, vorUmschlag));
        CHECK(w.hasRenderer(0, 0));        // angelegt ...
        CHECK(w.mixedClips() == 1);    // ... aber nicht gemischt: es laeuft nur Blau
        CHECK(mitte().red() == 0);
        // weit vor dem Umschlag nicht
        Playback::LoopPlacement fern;
        fern.wrapInMs = 5000;
        REQUIRE(w.render(3000, 1.0f / 60.0f, groesse, false, fern));
        CHECK(w.hasRenderer(0, 0));  // Rot laeuft hier selbst (0–4 s)
        REQUIRE(w.render(5000, 1.0f / 60.0f, groesse, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(w.rendererCount() == 1);  // nur Blau im Vorlauf (ab 6 s), Rot ist entladen
        CHECK(w.hasRenderer(0, 1));

        // --- ein Clip in BEIDEN Fenstern (ueber die ganze Laenge): er laeuft einmal, mit
        //     einem Renderer, und im Fenster gilt der hoehere der zwei Pegel
        VisualClip ganz = clip(gruen, 0, 10000);
        ganz.setFades(2000, 2000);
        Composition g;
        g.overlapMs = 2000;
        g.channels.push_back(visualKanal(QStringLiteral("CH1"), {ganz}));
        Playback v;
        v.setComposition(g);
        Playback::LoopPlacement beide;
        beide.secondMs = g.endPositionFor(500);  // vorn 0,5 s (Pegel 0,25), hinten 8,5 s (Pegel 0,75)
        REQUIRE(beide.secondMs == 8500);
        REQUIRE(v.render(500, 1.0f / 60.0f, groesse, false, beide));
        CHECK(v.mixedClips() == 1);
        CHECK(v.rendererCount() == 1);
        CHECK(nah(v.mixer().image().pixelColor(32, 32).green(), 191));
        beide.secondMs = g.endPositionFor(1500);  // vorn 0,75, hinten 0,25
        REQUIRE(v.render(1500, 1.0f / 60.0f, groesse, false, beide));
        CHECK(nah(v.mixer().image().pixelColor(32, 32).green(), 191));
        // ohne Fenster an derselben Stelle: der Pegel der Einblendung allein
        REQUIRE(v.render(500, 1.0f / 60.0f, groesse));
        CHECK(nah(v.mixer().image().pixelColor(32, 32).green(), 64));

        // --- Visuals overlap themselves: derselbe Clip, im Fenster mit ZWEI Exemplaren
        Composition d = g;
        d.visualsOverlap = true;
        Playback z;
        z.setComposition(d);
        const auto gruenVon = [&] { return z.mixer().image().pixelColor(32, 32).green(); };
        // mitten in der Runde: ein Exemplar
        REQUIRE(z.render(5000, 1.0f / 60.0f, groesse, false, Playback::LoopPlacement{-1, 3000}));
        CHECK(z.rendererCount() == 1);
        MultiEffectVisualizer* const altes = z.rendererOf(0, 0);
        REQUIRE(altes != nullptr);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        // eine halbe Sekunde vor dem Umschlag: das frische ist vorgewaermt, gemischt wird eines
        REQUIRE(z.render(7500, 1.0f / 60.0f, groesse, false, Playback::LoopPlacement{-1, 500}));
        CHECK(z.rendererCount() == 2);
        MultiEffectVisualizer* const frisches = z.secondRendererOf(0, 0);
        REQUIRE(frisches != nullptr);
        CHECK(frisches != altes);
        CHECK(z.rendererOf(0, 0) == altes);
        CHECK(z.mixedClips() == 1);
        CHECK(gruenVon() == 255);
        // im Fenster: beide gemischt — das alte spielt das Ende (hinten 8,5 s, Pegel 0,75), das
        // frische darueber den Anfang (vorn 0,5 s, Pegel 0,25): 0,25 + 0,75 · 0,75 = 0,8125 → 207
        Playback::LoopPlacement imFenster;
        imFenster.secondMs = d.endPositionFor(500);
        imFenster.wrapInMs = d.roundTripMs() - 500;
        REQUIRE(z.render(500, 1.0f / 60.0f, groesse, false, imFenster));
        CHECK(z.mixedClips() == 2);
        CHECK(z.rendererCount() == 2);
        CHECK(z.rendererOf(0, 0) == altes);
        CHECK(z.secondRendererOf(0, 0) == frisches);
        CHECK(nah(gruenVon(), 207));
        // hinter dem Fenster laeuft das FRISCHE weiter, das alte ist weg
        REQUIRE(z.render(2500, 1.0f / 60.0f, groesse, false, Playback::LoopPlacement{-1, 5500}));
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == frisches);
        CHECK(z.secondRendererOf(0, 0) == nullptr);
        CHECK(z.mixedClips() == 1);
        CHECK(gruenVon() == 255);
        // „Loop aus" im Fenster: die Uhr steht dann an der hinteren Stelle — das ALTE laeuft weiter
        REQUIRE(z.render(7500, 1.0f / 60.0f, groesse, false, Playback::LoopPlacement{-1, 500}));
        imFenster.secondMs = d.endPositionFor(600);
        REQUIRE(z.render(600, 1.0f / 60.0f, groesse, false, imFenster));
        REQUIRE(z.rendererCount() == 2);
        MultiEffectVisualizer* const dasAlte = z.rendererOf(0, 0);
        CHECK(dasAlte == frisches);  // was eben nachrueckte, ist jetzt das alte
        REQUIRE(z.render(8700, 1.0f / 60.0f, groesse));  // keine Schleife mehr, Stelle im Ende
        CHECK(z.rendererCount() == 1);
        CHECK(z.rendererOf(0, 0) == dasAlte);
        // ohne Vorwaermen (Sprung mitten ins hintere Fenster): das frische entsteht im Fenster
        Playback y;
        y.setComposition(d);
        imFenster.secondMs = d.endPositionFor(500);
        REQUIRE(y.render(500, 1.0f / 60.0f, groesse, false, imFenster));
        CHECK(y.rendererCount() == 2);
        CHECK(y.mixedClips() == 2);
        // der festgehaltene Clip (Effect Chain haengt an ihm) laeuft immer nur einmal
        Playback x;
        x.setComposition(d);
        x.setPinned(0, 0);
        REQUIRE(x.render(500, 1.0f / 60.0f, groesse, false, imFenster));
        CHECK(x.rendererCount() == 1);
        CHECK(x.mixedClips() == 1);

        // --- die Blende der GANZEN Komposition: Clips auf vollem Pegel, die Komposition
        //     blendet 2 s ein und 2 s aus — auch ohne Schleife
        Composition b;
        b.fadeInMs = 2000;
        b.fadeOutMs = 2000;
        b.overlapMs = 2000;
        b.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(rot, 0, 4000), clip(blau, 6000, 10000)}));
        Playback u;
        u.setComposition(b);
        const auto farbe = [&] { return u.mixer().image().pixelColor(32, 32); };
        REQUIRE(u.render(1000, 1.0f / 60.0f, groesse));
        CHECK(nah(farbe().red(), 128));  // halb eingeblendet
        REQUIRE(u.render(3000, 1.0f / 60.0f, groesse));
        CHECK(farbe().red() == 255);     // dahinter voll
        REQUIRE(u.render(9500, 1.0f / 60.0f, groesse));
        CHECK(nah(farbe().blue(), 64));  // eine halbe Sekunde vor dem Ende: ein Viertel
        // im Fenster der Schleife ergeben beide eine Ueberblendung: vorn 0,5 s (Rot 0,25),
        // hinten 8,5 s (Blau 0,75) — Rot 0,25 ueber Blau 0,75 = Rot 64, Blau 143
        Playback::LoopPlacement kreuz;
        kreuz.secondMs = b.endPositionFor(500);
        REQUIRE(kreuz.secondMs == 8500);
        REQUIRE(u.render(500, 1.0f / 60.0f, groesse, false, kreuz));
        CHECK(u.mixedClips() == 2);
        CHECK(nah(farbe().red(), 64));
        CHECK(nah(farbe().blue(), 143));
    }

    TEST_CASE("C1b GL: ein Clip auf vollem Pegel ist bitgleich mit dem Renderer allein — mit und ohne Vorwaermen")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString preset = balkenPreset(dir, QStringLiteral("Balken.lvfx"), 0x40C0FF);
        const QSize groesse(160, 120);
        constexpr int kFrames = 30;

        MultiEffectVisualizer allein;
        REQUIRE(allein.loadChainFile(preset));
        allein.initialize();
        allein.resize(groesse);
        Canvas lAllein;
        for (int i = 0; i < kFrames; ++i) lAllein.render(allein, 1.0f / 60.0f, groesse);
        const QImage soll = lAllein.image();

        // --- Clip ab Stelle 0: kein Vorwaermen moeglich, dieselben 30 Bilder
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(preset, 0, 60000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < kFrames; ++i) REQUIRE(w.render(i * 1000 / 60, 1.0f / 60.0f, groesse));
        CHECK(verschieden(w.mixer().image(), soll) == 0);

        // --- Clip ab 1 s mit Vorwaermen: hat beim Start ein Bild hinter sich
        Composition spaet;
        spaet.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(preset, 1000, 60000)}));
        Playback v;
        v.setComposition(spaet);
        REQUIRE(v.render(500, 1.0f / 60.0f, groesse));  // vorwaermen
        CHECK(v.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(v.render(1000 + i * 1000 / 60, 1.0f / 60.0f, groesse));
        const int abweichung = verschieden(v.mixer().image(), soll);
        MESSAGE("vorgewaermter Clip nach " << kFrames << " Bildern gegen den Lauf allein: "
                << abweichung << " von " << groesse.width() * groesse.height() << " Pixeln anders");
        // BELEG: das Vorwaerm-Bild (Delta 0) verstellt den Zustand dieses
        // Presets nicht — der Clip beginnt wie ohne Vorwaermen.
        CHECK(abweichung == 0);

        // --- ohne Vorwaermen (Vorlauf 0): wieder bitgleich
        Playback o;
        o.setComposition(spaet);
        o.setPreRollMs(0);
        REQUIRE(o.render(500, 1.0f / 60.0f, groesse));
        CHECK_FALSE(o.hasRenderer(0, 0));
        for (int i = 0; i < kFrames; ++i) REQUIRE(o.render(1000 + i * 1000 / 60, 1.0f / 60.0f, groesse));
        CHECK(verschieden(o.mixer().image(), soll) == 0);
    }

    TEST_CASE("C1b GL: die Karaoke-Ebene liegt einmal ueber dem Gemischten, auch in der Luecke")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        namespace ly = lumi::multieffect::lyrics;
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString a = farbPreset(dir, QStringLiteral("A.lvfx"), 0x203040);
        const QString b = farbPreset(dir, QStringLiteral("B.lvfx"), 0x102010);
        const QSize groesse(320, 240);
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), {clip(a, 0, 4000)}));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), {clip(b, 0, 4000, MixMode::Additive)}));

        // ohne Ebene: das Bild der beiden Clips
        MultiEffectVisualizer::setKaraokeEbene(false);
        Playback ohne;
        ohne.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(ohne.render(1000, 1.0f / 60.0f, groesse));
        CHECK_FALSE(ohne.karaokeOverlaid());
        const QImage bildOhne = ohne.mixer().image();

        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setSongtextTitelVersatz(0);
        MultiEffectVisualizer::setSongtext(ly::leseLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeEbene(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);

        // ein Renderer allein mit demselben Songtext ueber einem der beiden
        // Presets: so viele Pixel Text (ueber der Vorgabe-Kette eines leeren
        // Renderers waeren es andere — der Grund dort ist nicht einfarbig)
        MultiEffectVisualizer allein;
        REQUIRE(allein.loadChainFile(a));
        allein.initialize();
        allein.resize(groesse);
        Canvas lAllein;
        for (int i = 0; i < 5; ++i) lAllein.render(allein, 1.0f / 60.0f, groesse);
        REQUIRE(allein.debugKaraokeGezeichnet());
        const int textAllein = verschieden(lAllein.image().convertToFormat(QImage::Format_ARGB32),
                                           allein.debugGrabRootSurface().convertToFormat(QImage::Format_ARGB32));
        REQUIRE(textAllein > 0);

        Playback mit;
        mit.setComposition(k);
        for (int i = 0; i < 5; ++i) REQUIRE(mit.render(1000, 1.0f / 60.0f, groesse));
        CHECK(mit.karaokeOverlaid());
        const int text = verschieden(mit.mixer().image(), bildOhne);
        MESSAGE("Karaoke ueber zwei Clips: " << text << " Pixel, ein Renderer allein: " << textAllein);
        // einmal, nicht je Clip: genau so viele Pixel wie bei einem Renderer allein
        CHECK(text == textAllein);

        // --- S101, die Zeile KARAOKE (Entscheid Patrik KS1: a): ihr Pegel bestimmt, wie
        //     stark die Ebene aufliegt — VISUAL und MASTER blenden den Songtext nicht mit
        const auto abstand = [&bildOhne](const QImage& bild) {
            const QImage a = bild.convertToFormat(QImage::Format_ARGB32);
            const QImage b = bildOhne.convertToFormat(QImage::Format_ARGB32);
            std::int64_t summe = 0;
            for (int y = 0; y < a.height(); ++y)
                for (int x = 0; x < a.width(); ++x)
                {
                    const QColor p = a.pixelColor(x, y);
                    const QColor q = b.pixelColor(x, y);
                    summe += std::abs(p.red() - q.red()) + std::abs(p.green() - q.green()) +
                             std::abs(p.blue() - q.blue());
                }
            return summe;
        };
        const std::int64_t voll = abstand(mit.mixer().image());
        REQUIRE(voll > 0);
        Composition halb = k;
        halb.karaokeCurve.baseLevel = 0.5;
        halb.visualCurve.baseLevel = 1.0;
        mit.replaceComposition(halb);
        for (int i = 0; i < 3; ++i) REQUIRE(mit.render(1000, 1.0f / 60.0f, groesse));
        CHECK(mit.karaokeOverlaid());
        const std::int64_t halbAbstand = abstand(mit.mixer().image());
        MESSAGE("Karaoke bei Pegel 1: " << voll << ", bei Pegel 0,5: " << halbAbstand);
        CHECK(halbAbstand > 0);
        CHECK(halbAbstand < voll * 0.8);
        CHECK(halbAbstand > voll * 0.2);
        Composition weg = k;
        weg.karaokeCurve.baseLevel = 0.0;
        mit.replaceComposition(weg);
        for (int i = 0; i < 3; ++i) REQUIRE(mit.render(1000, 1.0f / 60.0f, groesse));
        CHECK_FALSE(mit.karaokeOverlaid());
        CHECK(abstand(mit.mixer().image()) == 0);
        mit.replaceComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(mit.render(1000, 1.0f / 60.0f, groesse));
        CHECK(mit.karaokeOverlaid());

        // in der Luecke: schwarz mit Songtext
        for (int i = 0; i < 3; ++i) REQUIRE(mit.render(9000, 1.0f / 60.0f, groesse));
        CHECK(mit.mixedClips() == 0);
        CHECK(mit.karaokeOverlaid());

        // Ebene aus: sofort weg
        MultiEffectVisualizer::setKaraokeEbene(false);
        REQUIRE(mit.render(1000, 1.0f / 60.0f, groesse));
        CHECK_FALSE(mit.karaokeOverlaid());

        MultiEffectVisualizer::setSongtext(ly::Songtext{});
        MultiEffectVisualizer::notifyPlayPosition(0);
    }

    TEST_CASE("C3c GL: beim Bearbeiten behaelt ein Clip seinen Renderer — auch an anderem Platz")
    {
        Gl gl;
        if (!gl.gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString balken = balkenPreset(dir, QStringLiteral("Balken.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QSize groesse(64, 64);

        // CH1: Balken 0–10 s, Blau 20–30 s · CH2: noch einmal Balken 0–10 s
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"),
                                        {clip(balken, 0, 10000), clip(blau, 20000, 30000)}));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), {clip(balken, 0, 10000)}));
        Playback w;
        w.setComposition(k);
        for (int i = 0; i < 3; ++i) REQUIRE(w.render(1000, 1.0f / 60.0f, groesse));
        MultiEffectVisualizer* const unten = w.rendererOf(0, 0);
        MultiEffectVisualizer* const oben = w.rendererOf(1, 0);
        REQUIRE(unten != nullptr);
        REQUIRE(oben != nullptr);
        CHECK(unten != oben);
        CHECK(w.rendererOf(0, 1) == nullptr);  // Blau laeuft noch nicht
        CHECK(w.rendererOf(5, 0) == nullptr);
        CHECK(w.rendererCount() == 2);
        const auto anlaeufe = w.startUps().size();

        // --- ein anderer Clip wird verschoben: beide Renderer bleiben, nichts legt sich neu an
        k.channels[0].clips[1].startMs = 40000;
        k.channels[0].clips[1].endMs = 50000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == unten);
        CHECK(w.rendererOf(1, 0) == oben);
        REQUIRE(w.render(1016, 1.0f / 60.0f, groesse));
        CHECK(w.rendererOf(0, 0) == unten);
        CHECK(w.startUps().size() == anlaeufe);
        CHECK(w.composition().channels[0].clips[1].startMs == 40000);

        // --- der laufende Clip selbst wird laenger: er behaelt seinen Renderer
        k.channels[0].clips[0].endMs = 15000;
        w.replaceComposition(k);
        CHECK(w.rendererOf(0, 0) == unten);

        // --- der Clip aus CH1 zieht nach CH2 um: sein Renderer folgt ihm,
        //     der Clip, der dort schon lag, behaelt den seinen
        Composition umgezogen = k;
        umgezogen.channels[1].clips.push_back(clip(balken, 12000, 27000));
        umgezogen.channels[0].clips.erase(umgezogen.channels[0].clips.begin());
        w.replaceComposition(umgezogen);
        CHECK(w.rendererOf(1, 0) == oben);
        CHECK(w.rendererOf(1, 1) == unten);
        CHECK(w.rendererOf(0, 0) == nullptr);  // dort liegt jetzt Blau, das nicht laeuft
        CHECK(w.rendererCount() == 2);
        CHECK(w.startUps().size() == anlaeufe);

        // --- ein Clip verschwindet: sein Renderer geht
        Composition ohne = umgezogen;
        ohne.channels[1].clips.erase(ohne.channels[1].clips.begin());  // der mit `oben`
        w.replaceComposition(ohne);
        CHECK(w.rendererCount() == 1);
        CHECK(w.rendererOf(1, 0) == unten);  // der verbliebene ist nachgerueckt

        // --- ein Clip bekommt eine andere Datei: der alte Renderer geht, ein neuer legt sich an
        Composition andere = ohne;
        andere.channels[1].clips[0] = clip(blau, 0, 27000);
        w.replaceComposition(andere);
        CHECK(w.rendererCount() == 0);
        REQUIRE(w.render(1050, 1.0f / 60.0f, groesse));
        CHECK(w.rendererOf(1, 0) != nullptr);
        CHECK(w.startUps().size() == anlaeufe + 1);

        // --- eine NEUE Komposition (setKomposition) entlaedt dagegen alles
        w.setComposition(k);
        CHECK(w.rendererCount() == 0);
    }
}
