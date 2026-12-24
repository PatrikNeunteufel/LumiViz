/**
 * @file test_AchseBilder.cpp
 * @brief Die Zeitachse des Composers in vielen Zustaenden als Bild — der Beleg
 *        fuer einen Umbau ohne Verhaltensaenderung (S109: die gemeinsame Basis
 *        `Achse` wird aus der `Zeitachse` herausgezogen).
 *
 * Der Fall zeichnet die Achse ohne Fenster (`grab`) und prueft selbst nur, dass
 * jedes Bild entsteht. Mit `LUMIVIZ_ACHSE_BILDER=<Ordner>` legt er je Zustand
 * ein PNG und in `zustand.txt` die Zahlen der Geometrie ab. Verglichen wird von
 * aussen: ein Lauf vor dem Umbau, einer danach, die Dateien muessen bytegleich
 * sein. Feste Vergleichsbilder liegen nicht im Repo — sie haengen an Schrift
 * und Skalierung des Rechners.
 */

#include <doctest.h>

#include "composer/Editing.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Composition.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QMouseEvent>
#include <QPixmap>
#include <QScrollBar>
#include <QTextStream>
#include <QWheelEvent>

#include <cmath>
#include <functional>
#include <memory>
#include <vector>

using namespace lumi::composer;

namespace
{

Clip clipVon(const QString& name, std::int64_t start, std::int64_t ende)
{
    Clip c;
    c.file = QStringLiteral("C:/lumiviz-test/") + name;
    c.startMs = start;
    c.endMs = ende;
    return c;
}

/// Zehn Kanaele (Bild, Ton, einer aus), Blenden, Stuecke, alle vier
/// Master-Kurven, eine Ueberlappung fuer die Schleife.
Composition probe()
{
    Composition k;
    Channel ch1;
    ch1.name = QStringLiteral("CH1");
    ch1.clips = {clipVon(QStringLiteral("Rot.lvfx"), 0, 20000), clipVon(QStringLiteral("Blau.lvfx"), 30000, 60000)};
    ch1.clips[0].setFades(3000, 5000);
    ClipSegment stueck;
    stueck.placement = 0.5;
    stueck.extentMs = 6000;
    ch1.clips[1].pieces.push_back(stueck);
    ch1.clips[1].baseLevel = 0.8;

    Channel ch2;
    ch2.name = QStringLiteral("CH2");
    ch2.clips = {clipVon(QStringLiteral("Ein langer Name fuer ein Preset.milk"), 15000, 35000)};
    ch2.clips[0].mixMode = MixMode::Additive;

    Channel a1;
    a1.art = ChannelKind::Audio;
    a1.name = QStringLiteral("A1");
    a1.clips = {clipVon(QStringLiteral("Song.mp3"), 5000, 50000)};
    a1.clips[0].onsetMs = 2000;
    a1.clips[0].quellMs = 60000;
    a1.clips[0].setFades(2000, 8000);

    Channel ch3;
    ch3.name = QStringLiteral("CH3");
    ch3.an = false;
    ch3.clips = {clipVon(QStringLiteral("Aus.avs"), 10000, 25000)};

    k.channels = {ch1, ch2, a1, ch3};
    for (int i = 4; i < 10; ++i)
    {
        Channel weiter;
        weiter.name = QStringLiteral("CH%1").arg(i);
        weiter.clips = {clipVon(QStringLiteral("Nr%1.lvfx").arg(i), i * 3000, i * 3000 + 12000)};
        k.channels.push_back(weiter);
    }
    k.assignColors();

    k.fadeInMs = 4000;
    k.fadeOutMs = 6000;
    TotalSegment gesamt;
    gesamt.centerMs = 20000;
    gesamt.extentMs = 5000;
    k.totalSegments.push_back(gesamt);
    k.visualCurve.baseLevel = 0.7;
    k.audioCurve.fadeInMs = 2000;
    TotalSegment karaoke;
    karaoke.centerMs = 40000;
    karaoke.extentMs = 8000;
    k.karaokeCurve.pieces.push_back(karaoke);
    k.overlapMs = 8000;
    return k;
}

/// Eine gerechnete Huellkurve fuer den Song (60 s, ein Wert je 50 ms).
std::vector<float> huelle()
{
    std::vector<float> werte(1200);
    for (std::size_t i = 0; i < werte.size(); ++i)
        werte[i] = 0.15f + 0.8f * static_cast<float>(std::abs(std::sin(static_cast<double>(i) * 0.037)));
    return werte;
}

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
}

void rad(QWidget& ziel, QPoint ort, int raster, Qt::KeyboardModifiers tasten, bool quer = false)
{
    QWheelEvent ereignis(QPointF(ort), QPointF(ziel.mapToGlobal(ort)), QPoint(),
                         quer ? QPoint(raster, 0) : QPoint(0, raster), Qt::NoButton, tasten, Qt::NoScrollPhase,
                         false);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

struct Zustand
{
    const char* name;
    std::function<void(Timeline&)> stelleEin;
};

}  // namespace

TEST_SUITE("Achse")
{
    TEST_CASE("Zeitachse des Composers: jeder Zustand ergibt ein Bild (Beleg fuer den Umbau auf die Basis)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        const Composition k = probe();
        const QString ordner = qEnvironmentVariable("LUMIVIZ_ACHSE_BILDER");
        if (!ordner.isEmpty()) REQUIRE(QDir().mkpath(ordner));
        QString zahlen;
        QTextStream text(&zahlen);

        const auto frisch = [&](int breit = 900, int hoch = 320) {
            auto achse = std::make_unique<Timeline>();
            achse->resize(breit, hoch);
            achse->setEnvelope(k.channels[2].clips[0].file, huelle(), 50);
            achse->setComposition(k, true);
            achse->setAn(true);
            achse->setPosition(12000);
            (void)achse->grab();  // ohne Fenster kommt das erste resizeEvent erst hier
            return achse;
        };

        const auto halteFest = [&](const char* name, Timeline& achse, QWidget& bild) {
            const QImage gezeichnet = bild.grab().toImage();
            CHECK_FALSE(gezeichnet.isNull());
            text << name << ": rollX " << achse.rollX() << " / " << achse.rollXMax() << ", rollY " << achse.rollY()
                 << " / " << achse.rollYMax() << ", msJePixel " << QString::number(achse.msJePixel(), 'g', 12)
                 << ", ganz " << achse.showsWholeTime() << ", prozent " << achse.rowPercent() << ", verstellt "
                 << achse.zoomChanged() << ", inhalt " << achse.contentHeight() << ", kanalHoch "
                 << achse.channelHeight() << ", masterHoch " << achse.masterHeight() << ", xVon";
            for (const std::int64_t ms : {std::int64_t{0}, std::int64_t{8000}, std::int64_t{30000}, std::int64_t{60000}})
                text << ' ' << achse.xOf(ms);
            text << ", stelleVon";
            for (const int x : {0, Timeline::kHeaderWidth, 300, 600, 899}) text << ' ' << achse.positionOf(x);
            text << ", zeileBei";
            for (const int y : {5, 30, 60, 100, 150, 250, 319}) text << ' ' << achse.rowAt(y);
            text << ", zeileOben";
            for (const int zeile : {-4, -1, 0, 3, 9}) text << ' ' << achse.rowTop(zeile);
            text << ", yVonZeile " << achse.yOfRow(0) << ' ' << achse.yOfRow(5) << ", kanalBei "
                 << achse.channelAt(150) << ", auswahl " << achse.selectedChannel() << ' ' << achse.selectedClip()
                 << ", stelle " << achse.positionMs() << '\n';
            if (!ordner.isEmpty())
                CHECK(gezeichnet.save(QDir(ordner).filePath(QString::fromLatin1(name) + QStringLiteral(".png"))));
        };

        const std::vector<Zustand> zustaende = {
            {"01_ganz", [](Timeline&) {}},
            {"02_composer_aus", [](Timeline& a) { a.setAn(false); }},
            {"03_zoom4", [](Timeline& a) { a.zoomTime(4.0, a.xOf(8000)); }},
            {"04_zoom_gerollt",
             [](Timeline& a) {
                 a.zoomTime(6.0, a.xOf(8000));
                 a.setRollX(400);
             }},
            {"05_feinster", [](Timeline& a) { a.zoomTime(1e9, a.xOf(8000)); }},
            {"06_rollY", [](Timeline& a) { a.setRollY(90); }},
            {"07_rollY_anschlag", [](Timeline& a) { a.setRollY(99999); }},
            {"08_hoehe50", [](Timeline& a) { a.setRowPercent(50); }},
            {"09_hoehe300_fest", [](Timeline& a) { a.setRowPercent(300, 200); }},
            {"10_hoehe60_zoom",
             [](Timeline& a) {
                 a.setRowPercent(60, 120);
                 a.zoomTime(3.0, 500);
             }},
            {"11_bearbeiten", [](Timeline& a) { a.setEditing(true); }},
            {"12_bearbeiten_gewaehlt",
             [](Timeline& a) {
                 a.setEditing(true);
                 klick(a, QPoint(a.xOf(45000), a.yOfRow(0)));
                 a.setPart(Part{PartKind::Segment, 0});
             }},
            {"13_master_gewaehlt",
             [](Timeline& a) {
                 a.setEditing(true);
                 a.selectTotal();
             }},
            {"14_marke",
             [](Timeline& a) {
                 a.setEditing(true);
                 a.setMarker(1, 40000);
             }},
            {"15_schleife",
             [](Timeline& a) {
                 a.setPosition(3000);
                 a.setLoop(true, 55000);
             }},
            {"16_mitlaufen_stetig",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::Continuous);
                 a.setPosition(30000);
             }},
            {"17_mitlaufen_seitenweise",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::PageWise);
                 a.setPosition(30000);
             }},
            {"18_mitlaufen_gehalten",
             [](Timeline& a) {
                 a.zoomTime(8.0, a.xOf(0));
                 a.setFollowPlayhead(Timeline::FollowPlayhead::Continuous);
                 a.holdFollowPlayhead(true);
                 a.setPosition(30000);
             }},
            {"19_rad_ctrl_alt", [](Timeline& a) { rad(a, QPoint(400, 150), 240, Qt::ControlModifier | Qt::AltModifier); }},
            {"20_rad_ctrl", [](Timeline& a) { rad(a, QPoint(620, 150), 360, Qt::ControlModifier); }},
            {"21_rad_alt", [](Timeline& a) { rad(a, QPoint(400, 200), -240, Qt::AltModifier); }},
            {"22_rad_rollen",
             [](Timeline& a) {
                 a.zoomTime(4.0, a.xOf(0));
                 rad(a, QPoint(400, 150), -240, Qt::ShiftModifier);
                 rad(a, QPoint(400, 150), -120, Qt::NoModifier, true);
                 rad(a, QPoint(400, 150), -120, Qt::NoModifier);
             }},
            {"23_schwenken",
             [](Timeline& a) {
                 a.zoomTime(4.0, a.xOf(0));
                 a.setRollX(200);
                 maus(a, QEvent::MouseButtonPress, QPoint(500, 150), Qt::MiddleButton, Qt::MiddleButton);
                 maus(a, QEvent::MouseMove, QPoint(430, 120), Qt::NoButton, Qt::MiddleButton);
                 maus(a, QEvent::MouseButtonRelease, QPoint(430, 120), Qt::MiddleButton, Qt::NoButton);
             }},
            {"24_fit_nach_zoom",
             [](Timeline& a) {
                 a.zoomTime(5.0, 400);
                 a.setRowPercent(180);
                 a.resetZoom();
             }},
            {"25_sprung_im_lineal",
             [](Timeline& a) {
                 QObject::connect(&a, &Timeline::jump, &a, [&a](qint64 ms) { a.setPosition(ms); });
                 a.zoomTime(3.0, 500);
                 klick(a, QPoint(640, 10));
             }},
        };
        for (const Zustand& zustand : zustaende)
        {
            auto achse = frisch();
            zustand.stelleEin(*achse);
            halteFest(zustand.name, *achse, *achse);
        }

        // --- andere Kompositionen und Groessen
        {
            auto achse = frisch();
            Composition fest = k;
            fest.lengthMs = 80000;
            achse->setComposition(fest, true);
            achse->setAn(true);
            halteFest("30_festes_ende", *achse, *achse);
        }
        {
            auto achse = frisch();
            achse->setComposition({}, false);
            halteFest("31_nichts_geladen", *achse, *achse);
        }
        {
            auto achse = frisch();
            achse->setComposition({}, true);
            achse->setEditing(true);
            halteFest("32_leer_bearbeiten", *achse, *achse);
        }
        {
            auto achse = frisch(420, 200);
            achse->zoomTime(2.0, 200);
            halteFest("33_schmal", *achse, *achse);
        }
        {
            // hineingezoomt, dann breiter: passt wieder alles, ist sie wieder ganz
            auto achse = frisch(600, 320);
            achse->zoomTime(1.2, achse->xOf(5000));
            achse->resize(1100, 320);
            halteFest("34_breiter", *achse, *achse);
        }
        {
            // am Anschlag gerollt, dann hoeher: das Rollen kommt in seine neuen Grenzen
            auto achse = frisch(900, 320);
            achse->setRollY(99999);
            achse->resize(900, 420);
            halteFest("35_hoeher", *achse, *achse);
        }

        // --- der Rahmen mit den Rollbalken
        {
            auto* achse = frisch().release();  // der Rahmen uebernimmt sie
            TimelineFrame rahmen(achse);
            rahmen.resize(900, 320);
            (void)rahmen.grab();
            achse->zoomTime(4.0, achse->xOf(8000));
            achse->setRollY(40);
            halteFest("40_rahmen", *achse, rahmen);
            text << "40_rahmen: senkrecht " << rahmen.verticalBar()->maximum() << ' '
                 << rahmen.verticalBar()->value() << ' ' << rahmen.verticalBar()->pageStep()
                 << ", waagrecht " << rahmen.horizontalBar()->maximum() << ' ' << rahmen.horizontalBar()->value()
                 << ' ' << rahmen.horizontalBar()->pageStep() << '\n';
            rahmen.horizontalBar()->setValue(120);
            rahmen.verticalBar()->setValue(10);
            halteFest("41_rahmen_balken", *achse, rahmen);
        }

        text.flush();
        if (!ordner.isEmpty())
        {
            QFile datei(QDir(ordner).filePath(QStringLiteral("zustand.txt")));
            REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Truncate));
            datei.write(zahlen.toUtf8());
            MESSAGE("Bilder der Achse abgelegt in " << ordner.toStdString());
        }
    }
}
