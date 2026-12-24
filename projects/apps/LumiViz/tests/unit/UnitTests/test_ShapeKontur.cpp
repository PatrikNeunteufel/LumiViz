/**
 * @file test_ShapeKontur.cpp
 * @brief Klang aus einer Form, Stufe 19a: die Zeichnung aus Konturen, die Datei
 *        `.lvcontour`, wo sie liegt, und die Reihe (shape/Kontur.hpp;
 *        docs/audio/Shape_Konzept.md §5 und §7)
 *
 * Ohne Fenster und ohne Ton. Die eigenen Zeichnungen liegen in einem
 * Wegwerf-Ordner (`setzeEigenenKonturOrdnerFuerTests`). Nur der Fall zu den
 * mitgelieferten Formen braucht eine `QCoreApplication` — er liest
 * `asset/contours` aus dem Repo.
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "shape/Contour.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QStringList>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

using namespace lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Der Ordner der eigenen Zeichnungen fuer einen Fall; danach wieder der echte.
struct EigenerOrdner
{
    QTemporaryDir tmp;
    QString ordner;
    EigenerOrdner()
    {
        REQUIRE(tmp.isValid());
        ordner = QDir(tmp.path()).filePath(QStringLiteral("contours"));
        setOwnContourFolderForTests(ordner);
    }
    ~EigenerOrdner() { setOwnContourFolderForTests(QString()); }
};

QPainterPath quadrat(double links, double oben, double kante)
{
    QPainterPath pfad;
    pfad.moveTo(links, oben);
    pfad.lineTo(links + kante, oben);
    pfad.lineTo(links + kante, oben + kante);
    pfad.lineTo(links, oben + kante);
    pfad.closeSubpath();
    return pfad;
}

/// Ein Tropfen: eine Strecke, zwei Kurven.
QPainterPath tropfen()
{
    QPainterPath pfad;
    pfad.moveTo(10.5, 20.25);
    pfad.lineTo(60.0, 20.25);
    pfad.cubicTo(90.0, 20.25, 90.0, 80.125, 60.0, 80.125);
    pfad.cubicTo(30.0, 80.125, 0.1, 50.0, 10.5, 20.25);
    pfad.closeSubpath();
    return pfad;
}

/// Ein Kreis aus vielen Strecken, gegen den Uhrzeigersinn gesehen mit y nach oben.
QPainterPath kreisGegenUhr(double cx, double cy, double radius, int ecken)
{
    QPainterPath pfad;
    for (int i = 0; i < ecken; ++i)
    {
        const double winkel = 2.0 * kPi * i / ecken;
        const QPointF punkt(cx + radius * std::cos(winkel), cy - radius * std::sin(winkel));
        if (i == 0)
            pfad.moveTo(punkt);
        else
            pfad.lineTo(punkt);
    }
    pfad.closeSubpath();
    return pfad;
}

/// Die groesste Abweichung der Form mit `harmonische` Teiltoenen von ihren Punkten.
double abweichung(const Series& r, const std::vector<Point>& punkte, double harmonische)
{
    double groesste = 0.0;
    for (std::size_t n = 0; n < punkte.size(); ++n)
        groesste = std::max(groesste, std::abs(value(r, static_cast<double>(n) / static_cast<double>(punkte.size()), harmonische) - punkte[n]));
    return groesste;
}

}  // namespace

TEST_CASE("Shape Kontur: der Pfad als Text — Strecken und Kurven kommen genau zurueck")
{
    const QPainterPath pfad = tropfen();
    const QString text = pathAsText(pfad);
    CHECK(text == QStringLiteral("M 10.5 20.25 L 60 20.25 C 90 20.25 90 80.125 60 80.125 C 30 80.125 0.1 50 10.5 20.25 Z"));
    QPainterPath gelesen;
    REQUIRE(pathFromText(text, gelesen));
    CHECK(gelesen == pfad);
    CHECK(pathAsText(gelesen) == text);

    // ein Vieleck: die schliessende Strecke steht da, dann Z
    const QString eckig = pathAsText(quadrat(0.0, 0.0, 10.0));
    CHECK(eckig == QStringLiteral("M 0 0 L 10 0 L 10 10 L 0 10 L 0 0 Z"));
    REQUIRE(pathFromText(eckig, gelesen));
    CHECK(gelesen == quadrat(0.0, 0.0, 10.0));

    // ein offener Zug bleibt beim Lesen des Texts offen (geschlossen wird er erst als Kontur)
    REQUIRE(pathFromText(QStringLiteral("M 0 0 L 10 0 L 10 10"), gelesen));
    CHECK(pathAsText(gelesen) == QStringLiteral("M 0 0 L 10 0 L 10 10"));
    // Zeilenumbrueche und mehrere Luecken stoeren nicht
    REQUIRE(pathFromText(QStringLiteral("  M 0 0\n L 10   0 \t L 10 10 Z "), gelesen));
    CHECK(gelesen.elementCount() == 4);

    // kein Pfad: `gelesen` bleibt, wie es war
    const QPainterPath vorher = gelesen;
    for (const char* kaputt : {"", "M 0", "L 1 1", "M 0 0 L 1", "M 0 0 X 1 1", "M 0 0 C 1 1 2 2 3", "M a b L 1 1", "M 0 0", "Z",
                               "M 0 0 L nan 1"})
    {
        CAPTURE(kaputt);
        CHECK_FALSE(pathFromText(QString::fromLatin1(kaputt), gelesen));
        CHECK(gelesen == vorher);
    }
}

TEST_CASE("Shape Kontur: die Datei .lvcontour — hin und zurueck, feste Kennungen, Grenzen, eine Fassung von morgen")
{
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());

    // --- eine Zeichnung bauen: drei Konturen, eine davon nicht gewaehlt
    Drawing zeichnung;
    zeichnung.title = QStringLiteral("Probe");
    CHECK(zeichnung.newContour(QPainterPath()) == 0);  // ohne Pfad keine Kontur
    CHECK(zeichnung.newContour(tropfen(), QStringLiteral("Drop")) == 1);
    CHECK(zeichnung.newContour(quadrat(100.0, 10.0, 40.0), QStringLiteral("Box"), QStringLiteral("#123456")) == 2);
    QPainterPath offen;
    offen.moveTo(200.0, 0.0);
    offen.lineTo(240.0, 0.0);
    offen.lineTo(220.0, 30.0);
    CHECK(zeichnung.newContour(offen) == 3);
    REQUIRE(zeichnung.contours.size() == 3);
    CHECK(zeichnung.contours[0].color == contourColor(1));
    CHECK(zeichnung.contours[1].color == QStringLiteral("#123456"));
    CHECK(pathAsText(zeichnung.contours[2].path).endsWith(QStringLiteral(" Z")));  // eine Kontur ist geschlossen
    zeichnung.contours[2].selected = false;
    zeichnung.usage = Usage::OnePath;
    zeichnung.jumps = Jumps::ByHand;
    zeichnung.bridgings.push_back(Bridging{1, QPointF(60.0, 20.25), 2, QPointF(100.0, 10.0)});
    zeichnung.origin.art = OriginKind::Image;
    zeichnung.origin.source = QStringLiteral("foto.png");
    zeichnung.origin.settings = QJsonObject{{QStringLiteral("splitBy"), QStringLiteral("colour")}, {QStringLiteral("levels"), 6}};
    CHECK(zeichnung.nextId == 4);

    // --- als JSON und zurueck
    const QJsonObject json = alsJson(zeichnung);
    CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-contour"));
    CHECK(json.value(QStringLiteral("version")).toInt() == kContourVersion);
    CHECK(kContourVersion == 1);
    CHECK(json.value(QStringLiteral("useAs")).toString() == QStringLiteral("onePath"));
    CHECK(json.value(QStringLiteral("jumps")).toString() == QStringLiteral("byHand"));
    CHECK(json.value(QStringLiteral("nextId")).toInt() == 4);
    REQUIRE(json.value(QStringLiteral("contours")).toArray().size() == 3);
    const QJsonObject erste = json.value(QStringLiteral("contours")).toArray().at(0).toObject();
    CHECK(erste.value(QStringLiteral("id")).toInt() == 1);
    CHECK(erste.value(QStringLiteral("name")).toString() == QStringLiteral("Drop"));
    CHECK(erste.value(QStringLiteral("path")).toString().startsWith(QStringLiteral("M 10.5 20.25 L 60 20.25 C ")));
    CHECK_FALSE(json.contains(QStringLiteral("coefficients")));  // die Reihe steht nicht in der Datei (D4 b)
    CHECK(json.value(QStringLiteral("source")).toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("image"));
    Drawing gelesen;
    gelesen.name = QStringLiteral("bleibt");
    REQUIRE(fromJson(json, gelesen));
    CHECK(gelesen.name == QStringLiteral("bleibt"));
    gelesen.name = zeichnung.name;
    CHECK(gelesen == zeichnung);

    // --- als Datei und zurueck; ohne Titel gilt der Name der Datei
    const QString pfad = QDir(ordner.path()).filePath(QStringLiteral("probe.lvcontour"));
    REQUIRE(saveDrawing(zeichnung, pfad));
    Drawing ausDatei;
    REQUIRE(loadDrawing(pfad, ausDatei));
    CHECK(ausDatei.name == pfad);
    ausDatei.name = zeichnung.name;
    CHECK(ausDatei == zeichnung);
    Drawing ohneTitel = zeichnung;
    ohneTitel.title.clear();
    const QString zweite = QDir(ordner.path()).filePath(QStringLiteral("ohne_titel.lvcontour"));
    REQUIRE(saveDrawing(ohneTitel, zweite));
    REQUIRE(loadDrawing(zweite, ausDatei));
    CHECK(ausDatei.title == QStringLiteral("ohne_titel"));
    CHECK_FALSE(loadDrawing(QDir(ordner.path()).filePath(QStringLiteral("fehlt.lvcontour")), ausDatei));

    // --- die Kennung ist fest: eine Kontur geht, die anderen behalten ihre, und keine wird neu vergeben
    Drawing weniger = zeichnung;
    REQUIRE(weniger.remove(2));
    CHECK_FALSE(weniger.remove(2));
    CHECK(weniger.find(2) == nullptr);
    REQUIRE(weniger.find(3) != nullptr);
    CHECK(weniger.find(3)->path == zeichnung.contours[2].path);
    CHECK(weniger.bridgings.empty());  // die Bruecke hing an ihr
    CHECK(weniger.newContour(quadrat(0.0, 0.0, 5.0)) == 4);
    Drawing nachDatei;
    REQUIRE(fromJson(alsJson(weniger), nachDatei));
    CHECK(nachDatei.nextId == 5);
    CHECK(nachDatei.newContour(quadrat(0.0, 0.0, 5.0)) == 5);

    // --- Grenzen beim Lesen
    QJsonObject wild = json;
    QJsonArray konturen = json.value(QStringLiteral("contours")).toArray();
    QJsonObject doppelt = konturen.at(1).toObject();
    doppelt[QStringLiteral("id")] = 1;  // die Kennung gibt es schon
    konturen.append(doppelt);
    QJsonObject ohnePfad = konturen.at(1).toObject();
    ohnePfad[QStringLiteral("id")] = 9;
    ohnePfad[QStringLiteral("path")] = QStringLiteral("M 0 0");
    konturen.append(ohnePfad);
    QJsonObject ohneKennung = konturen.at(1).toObject();
    ohneKennung.remove(QStringLiteral("id"));
    konturen.append(ohneKennung);
    QJsonObject bunt = konturen.at(1).toObject();
    bunt[QStringLiteral("id")] = 12;
    bunt[QStringLiteral("color")] = QStringLiteral("rot");
    bunt[QStringLiteral("path")] = QStringLiteral("M 0 0 L 10 0 L 10 10");  // offen: wird geschlossen
    konturen.append(bunt);
    wild[QStringLiteral("contours")] = konturen;
    wild[QStringLiteral("nextId")] = 2;  // zu klein
    QJsonArray bruecken = json.value(QStringLiteral("bridges")).toArray();
    bruecken.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("fromPoint"), QJsonArray{0, 0}},
                                {QStringLiteral("to"), 77}, {QStringLiteral("toPoint"), QJsonArray{1, 1}}});  // 77 gibt es nicht
    bruecken.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("fromPoint"), QJsonArray{0, 0}},
                                {QStringLiteral("to"), 1}, {QStringLiteral("toPoint"), QJsonArray{1, 1}}});  // zu sich selbst
    bruecken.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("to"), 2}});  // ohne Punkte
    wild[QStringLiteral("bridges")] = bruecken;
    wild[QStringLiteral("useAs")] = QStringLiteral("etwas");
    Drawing bereinigt;
    REQUIRE(fromJson(wild, bereinigt));
    REQUIRE(bereinigt.contours.size() == 4);  // die drei und die bunte
    CHECK(bereinigt.contours[3].id == 12);
    CHECK(bereinigt.contours[3].color == contourColor(12));
    CHECK(pathAsText(bereinigt.contours[3].path) == QStringLiteral("M 0 0 L 10 0 L 10 10 L 0 0 Z"));
    CHECK(bereinigt.nextId == 13);
    CHECK(bereinigt.bridgings.size() == 1);
    CHECK(bereinigt.usage == Usage::Layers);  // unbekannt: die Vorgabe

    // --- hoechstens 64 Konturen
    QJsonArray viele;
    for (int i = 1; i <= 80; ++i)
    {
        QJsonObject k = konturen.at(1).toObject();
        k[QStringLiteral("id")] = i;
        viele.append(k);
    }
    wild[QStringLiteral("contours")] = viele;
    REQUIRE(fromJson(wild, bereinigt));
    CHECK(bereinigt.contours.size() == static_cast<std::size_t>(kContoursMax));
    CHECK(kContoursMax == 64);
    CHECK(bereinigt.newContour(quadrat(0.0, 0.0, 5.0)) == 0);  // voll

    // --- eine Fassung von morgen liest das Programm nicht — und sagt es; ein anderes Format auch nicht
    QJsonObject morgen = json;
    morgen[QStringLiteral("version")] = kContourVersion + 1;
    bool zuNeu = false;
    Drawing bleibt = zeichnung;
    CHECK_FALSE(fromJson(morgen, bleibt, &zuNeu));
    CHECK(zuNeu);
    CHECK(bleibt == zeichnung);
    QJsonObject fremd = json;
    fremd[QStringLiteral("format")] = QStringLiteral("lumiviz-instrument");
    CHECK_FALSE(fromJson(fremd, bleibt, &zuNeu));
    CHECK_FALSE(zuNeu);
}

TEST_CASE("Shape Kontur: eigene Zeichnungen im Benutzerordner, eine Datei beim Pfad, der Bereich im Export")
{
    const EigenerOrdner eigen;
    CHECK(ownContourFolder() == eigen.ordner);
    CHECK(ownDrawings().empty());  // den Ordner gibt es noch nicht

    // --- der Name: klein, a bis z, Ziffern und _
    CHECK(ownContourName(QStringLiteral(" Mein Herz 2! ")) == QStringLiteral("mein_herz_2"));
    CHECK(ownContourName(QStringLiteral("***")).isEmpty());
    CHECK(ownContourFile(QStringLiteral("mein_herz")) == QDir(eigen.ordner).filePath(QStringLiteral("mein_herz.lvcontour")));
    CHECK(ownContourFile(QStringLiteral("Mein Herz")).isEmpty());
    CHECK(ownContourFile(QStringLiteral("../raus")).isEmpty());  // nichts ausserhalb des Ordners

    // --- speichern legt den Ordner an; die Nennung ist user:<name>
    Drawing herz;
    herz.title = QStringLiteral("Mein Herz");
    REQUIRE(herz.newContour(tropfen(), QStringLiteral("Drop")) == 1);
    CHECK_FALSE(saveOwnDrawing(herz, QStringLiteral("Mein Herz")));
    REQUIRE(saveOwnDrawing(herz, QStringLiteral("mein_herz")));
    CHECK(herz.name == QStringLiteral("user:mein_herz"));
    CHECK(QFileInfo::exists(QDir(eigen.ordner).filePath(QStringLiteral("mein_herz.lvcontour"))));
    CHECK(isOwnDrawing(herz.name));
    CHECK_FALSE(isContourFile(herz.name));

    Drawing geholt;
    REQUIRE(getDrawing(QStringLiteral("user:mein_herz"), geholt));
    CHECK(geholt == herz);
    CHECK_FALSE(getDrawing(QStringLiteral("user:gibt_es_nicht"), geholt));
    CHECK_FALSE(getDrawing(QStringLiteral("user:../raus"), geholt));

    // --- die Liste: nach Titel; was keine Schicht nennen kann, fehlt
    Drawing apfel = herz;
    apfel.title = QStringLiteral("Apfel");
    REQUIRE(saveOwnDrawing(apfel, QStringLiteral("zz_apfel")));
    REQUIRE(saveDrawing(herz, QDir(eigen.ordner).filePath(QStringLiteral("Von Hand.lvcontour"))));
    const std::vector<Drawing> eigene = ownDrawings();
    REQUIRE(eigene.size() == 2);
    CHECK(eigene[0].title == QStringLiteral("Apfel"));
    CHECK(eigene[0].name == QStringLiteral("user:zz_apfel"));
    CHECK(eigene[1].name == QStringLiteral("user:mein_herz"));

    // --- eine Datei an freiem Ort steht beim Pfad
    const QString frei = QDir(eigen.tmp.path()).filePath(QStringLiteral("woanders.lvcontour"));
    REQUIRE(saveDrawing(herz, frei));
    CHECK(isContourFile(frei));
    REQUIRE(getDrawing(frei, geholt));
    CHECK(geholt.name == frei);
    CHECK(geholt.contours == herz.contours);

    // --- loeschen
    REQUIRE(deleteOwnDrawing(QStringLiteral("mein_herz")));
    CHECK_FALSE(deleteOwnDrawing(QStringLiteral("mein_herz")));
    CHECK_FALSE(getDrawing(QStringLiteral("user:mein_herz"), geholt));
    CHECK(ownDrawings().size() == 1);

    // --- eigene Formen gehen in Export und Import der eigenen Daten (D2 a)
    const lumi::core::databackup::Area* bereich = lumi::core::databackup::findArea(QStringLiteral("shapes"));
    REQUIRE(bereich != nullptr);
    CHECK(bereich->title == QStringLiteral("Shapes"));
    CHECK(bereich->folder == QStringList{QStringLiteral("contours")});
    CHECK(QDir(ownContourFolder()).dirName() == QStringLiteral("contours"));
    const auto dateien = lumi::core::databackup::collect(eigen.tmp.path(), *bereich);
    CHECK(dateien.size() == 2);  // zz_apfel und die von Hand hineingelegte
}

TEST_CASE("Shape Kontur: jede mitgelieferte Form laedt, ist geschlossen und ergibt eine Reihe")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    const QCoreApplication app{argc, argv};

    REQUIRE_FALSE(contourFolder().isEmpty());
    CHECK(QDir(contourFolder()).dirName() == QStringLiteral("contours"));
    const std::vector<Drawing>& alle = drawings();
    // wer eine Form dazulegt, traegt sie in asset/contours/make_contours.py ein und stellt die Zahl nach
    REQUIRE(alle.size() == 20);
    QStringList namen;
    for (const Drawing& zeichnung : alle) namen << zeichnung.name;
    namen.sort();
    CHECK(namen == QStringList{QStringLiteral("atom"),     QStringLiteral("bolt"),           QStringLiteral("cat"),
                               QStringLiteral("circle"),   QStringLiteral("cross"),          QStringLiteral("drop"),
                               QStringLiteral("flower"),   QStringLiteral("gear"),           QStringLiteral("heart"),
                               QStringLiteral("heart_and_star"), QStringLiteral("house"),    QStringLiteral("infinity"),
                               QStringLiteral("moon"),     QStringLiteral("note"),           QStringLiteral("rings"),
                               QStringLiteral("smiley"),   QStringLiteral("square"),         QStringLiteral("star"),
                               QStringLiteral("triangle"), QStringLiteral("yin_yang")});
    for (const Drawing& zeichnung : alle)
    {
        CAPTURE(zeichnung.name.toStdString());
        CHECK_FALSE(zeichnung.title.isEmpty());
        REQUIRE_FALSE(zeichnung.contours.empty());
        CHECK(zeichnung.nextId == static_cast<int>(zeichnung.contours.size()) + 1);
        for (const Contour& kontur : zeichnung.contours)
        {
            CHECK(kontur.id > 0);
            CHECK(kontur.selected);
            CHECK(pathAsText(kontur.path).endsWith(QStringLiteral(" Z")));
            const std::vector<Point> punkte = sample(kontur.path);
            REQUIRE(punkte.size() == static_cast<std::size_t>(kSamplePoints));
            const std::vector<Point> mittig = normalized(punkte);
            const Series r = series(mittig, 64);
            REQUIRE(r.harmonics() == 64);
            CHECK(std::abs(r.center) < 1.0e-9);  // kein Gleichanteil
            CHECK(std::max(std::abs(r.plus[0]), std::abs(r.minus[0])) > 0.3);  // der Grundton traegt die Form
            CHECK(abweichung(r, mittig, 64.0) < 0.03);  // mit 64 Teiltoenen ist die Form da
        }
        // schreiben und lesen aendert nichts
        Drawing nochmal;
        nochmal.name = zeichnung.name;
        REQUIRE(fromJson(alsJson(zeichnung), nochmal));
        CHECK(nochmal == zeichnung);
    }

    // `LUMIVIZ_SHAPE_BILD=<datei.png>` legt ein Bild ab: je Kontur eine Zeile, die Form mit
    // 1, 4, 16 und 64 Teiltoenen in ihrer Farbe ueber der Zeichnung in Grau
    if (const QString bild = qEnvironmentVariable("LUMIVIZ_SHAPE_BILD"); !bild.isEmpty())
    {
        const int feld = 180;
        const double stufen[4] = {1.0, 4.0, 16.0, 64.0};
        int zeilen = 0;
        for (const Drawing& zeichnung : alle) zeilen += static_cast<int>(zeichnung.contours.size());
        QImage blatt(4 * feld, zeilen * feld, QImage::Format_ARGB32);
        blatt.fill(QColor(24, 27, 33));
        QPainter maler(&blatt);
        maler.setRenderHint(QPainter::Antialiasing);
        int zeile = 0;
        for (const Drawing& zeichnung : alle)
        {
            for (const Contour& kontur : zeichnung.contours)
            {
                const std::vector<Point> mittig = normalized(sample(kontur.path, 1024));
                const Series r = series(mittig, 64);
                // y zeigt in der Rechnung nach oben, im Bild nach unten
                const auto zug = [&](const std::vector<Point>& punkte, int spalte) {
                    QPolygonF vieleck;
                    for (const Point& p : punkte)
                        vieleck << QPointF(spalte * feld + feld / 2.0 + p.real() * feld * 0.42,
                                           zeile * feld + feld / 2.0 - p.imag() * feld * 0.42);
                    return vieleck;
                };
                for (int spalte = 0; spalte < 4; ++spalte)
                {
                    maler.setPen(QPen(QColor(110, 114, 122), 1.0, Qt::DashLine));
                    maler.drawPolygon(zug(mittig, spalte));
                    maler.setPen(QPen(QColor(kontur.color), 2.0));
                    maler.drawPolygon(zug(outline(r, stufen[spalte], 720), spalte));
                }
                ++zeile;
            }
        }
        maler.end();
        CHECK(blatt.save(bild));
    }

    // eine Schicht nennt sie beim Namen
    Drawing geholt;
    REQUIRE(getDrawing(QStringLiteral("heart_and_star"), geholt));
    CHECK(geholt.title == QStringLiteral("Heart and star"));
    REQUIRE(geholt.contours.size() == 2);
    CHECK(geholt.usage == Usage::OnePath);
    CHECK(geholt.find(2)->name == QStringLiteral("Star"));
    CHECK_FALSE(getDrawing(QStringLiteral("gibt_es_nicht"), geholt));

    // der mitgelieferte Kreis (vier Kurven) ist ein reiner Sinus: ein Koeffizient traegt alles
    REQUIRE(getDrawing(QStringLiteral("circle"), geholt));
    const Series kreis = series(normalized(sample(geholt.contours[0].path)), 32);
    CHECK(std::max(std::abs(kreis.plus[0]), std::abs(kreis.minus[0])) == doctest::Approx(1.0).epsilon(0.002));
    CHECK(std::min(std::abs(kreis.plus[0]), std::abs(kreis.minus[0])) < 0.002);
    for (int k = 2; k <= 32; ++k)
    {
        CAPTURE(k);
        CHECK(std::abs(kreis.plus[static_cast<std::size_t>(k - 1)]) < 0.002);
        CHECK(std::abs(kreis.minus[static_cast<std::size_t>(k - 1)]) < 0.002);
    }
}

TEST_CASE("Shape Reihe: abtasten in gleichen Abstaenden, y nach oben — und ein Kreis ist ein reiner Sinus")
{
    // --- ein Kreis um (100, 100) mit Radius 50, gegen den Uhrzeigersinn
    const std::vector<Point> kreis = sample(kreisGegenUhr(100.0, 100.0, 50.0, 720), 1024);
    REQUIRE(kreis.size() == 1024);
    // der Stift faehrt gleich schnell: jeder Schritt ist gleich lang
    double kleinster = 1.0e30;
    double groesster = 0.0;
    for (std::size_t n = 0; n < kreis.size(); ++n)
    {
        const double schritt = std::abs(kreis[(n + 1) % kreis.size()] - kreis[n]);
        kleinster = std::min(kleinster, schritt);
        groesster = std::max(groesster, schritt);
    }
    CHECK(groesster / kleinster < 1.001);
    CHECK(groesster == doctest::Approx(2.0 * kPi * 50.0 / 1024.0).epsilon(0.001));
    // der erste Punkt ist der Anfang des Pfads; y ist umgedreht
    CHECK(kreis[0].real() == doctest::Approx(150.0));
    CHECK(kreis[0].imag() == doctest::Approx(-100.0));
    CHECK(kreis[256].real() == doctest::Approx(100.0).epsilon(0.001));
    CHECK(kreis[256].imag() == doctest::Approx(-50.0).epsilon(0.001));  // ein Viertel weiter: oben

    // --- die Reihe: die Mitte ist der Schwerpunkt, der erste Koeffizient der Radius, sonst nichts
    const Series roh = series(kreis, 16);
    REQUIRE(roh.harmonics() == 16);
    CHECK(roh.center.real() == doctest::Approx(100.0).epsilon(0.0001));
    CHECK(roh.center.imag() == doctest::Approx(-100.0).epsilon(0.0001));
    CHECK(std::abs(roh.plus[0]) == doctest::Approx(50.0).epsilon(0.0001));  // gegen den Uhrzeigersinn: +1
    CHECK(std::abs(roh.minus[0]) < 0.01);
    for (int k = 2; k <= 16; ++k)
    {
        CAPTURE(k);
        CHECK(std::abs(roh.plus[static_cast<std::size_t>(k - 1)]) < 0.01);
        CHECK(std::abs(roh.minus[static_cast<std::size_t>(k - 1)]) < 0.01);
    }
    // an ihrer Stelle in der Zeichnung — oder um den Nullpunkt
    CHECK(std::abs(value(roh, 0.0, 16.0, true) - Point(150.0, -100.0)) < 0.02);
    CHECK(std::abs(value(roh, 0.0, 16.0) - Point(50.0, 0.0)) < 0.02);
    CHECK(std::abs(value(roh, 0.25, 16.0) - Point(0.0, 50.0)) < 0.02);

    // --- normiert: um den Nullpunkt, der groesste Ausschlag ist 1
    const std::vector<Point> mittig = normalized(kreis);
    double ausschlag = 0.0;
    Point summe{0.0, 0.0};
    for (const Point& p : mittig)
    {
        ausschlag = std::max({ausschlag, std::abs(p.real()), std::abs(p.imag())});
        summe += p;
    }
    CHECK(ausschlag == doctest::Approx(1.0));
    CHECK(std::abs(summe) < 1.0e-9);

    // --- nicht mehr Harmonische, als die Punkte hergeben; zu wenig Punkte: nichts
    CHECK(series(sample(quadrat(0.0, 0.0, 10.0), 9), 512).harmonics() == 4);
    CHECK(series(kreis, 100000).harmonics() == 511);
    CHECK(kHarmonicsMax == 512);
    CHECK(sample(quadrat(0.0, 0.0, 10.0), 2).empty());
    CHECK(sample(QPainterPath(), 64).empty());
    CHECK(series({}, 8).harmonics() == 0);

    // --- eine Kurve wird fein zerlegt, auch wenn die Zeichnung klein ist: ein Kreis mit Radius 0,5
    QPainterPath klein;
    klein.addEllipse(QPointF(0.0, 0.0), 0.5, 0.5);
    const std::vector<Point> winzig = sample(klein, 512);
    REQUIRE(winzig.size() == 512);
    for (const Point& p : winzig) CHECK(std::abs(p) == doctest::Approx(0.5).epsilon(0.001));
}

TEST_CASE("Shape Reihe: Harmonics — mehr Teiltoene, genauere Form; dazwischen weich")
{
    // ein Quadrat: Ecken brauchen viele Teiltoene
    const std::vector<Point> punkte = normalized(sample(quadrat(30.0, 30.0, 140.0), 2048));
    REQUIRE(punkte.size() == 2048);
    const Series r = series(punkte, 256);
    REQUIRE(r.harmonics() == 256);
    CHECK(std::abs(r.center) < 1.0e-9);

    const double mitEinem = abweichung(r, punkte, 1.0);
    const double mitAcht = abweichung(r, punkte, 8.0);
    const double mitVielen = abweichung(r, punkte, 64.0);
    const double mitAllen = abweichung(r, punkte, 256.0);
    MESSAGE("Quadrat, groesste Abweichung: 1 Teilton " << mitEinem << ", 8 " << mitAcht << ", 64 " << mitVielen << ", 256 " << mitAllen);
    CHECK(mitEinem > mitAcht);
    CHECK(mitAcht > mitVielen);
    CHECK(mitVielen > mitAllen);
    CHECK(mitEinem > 0.2);    // ein Teilton: ein Kreis, weit weg von den Ecken
    CHECK(mitVielen < 0.03);
    CHECK(mitAllen < 0.01);

    // das Gewicht: bis zur Stellung voll, die naechste anteilig, darueber nicht
    CHECK(weight(3.4, 1) == 1.0);
    CHECK(weight(3.4, 3) == 1.0);
    CHECK(weight(3.4, 4) == doctest::Approx(0.4));
    CHECK(weight(3.4, 5) == 0.0);
    CHECK(weight(0.0, 1) == 0.0);
    CHECK(weight(1.0, 1) == 1.0);

    // zwischen zwei ganzen Stellungen liegt der Punkt genau dazwischen: keine Stufe
    for (const double umlauf : {0.0, 0.13, 0.5, 0.77})
    {
        CAPTURE(umlauf);
        const Point drei = value(r, umlauf, 3.0);
        const Point vier = value(r, umlauf, 4.0);
        CHECK(std::abs(value(r, umlauf, 3.4) - (0.6 * drei + 0.4 * vier)) < 1.0e-12);
        CHECK(std::abs(value(r, umlauf, 3.0001) - drei) < 1.0e-3);
    }
    CHECK(value(r, 0.3, 0.0) == Point(0.0, 0.0));  // ohne Teilton: Stille
    // mehr verlangt, als die Reihe traegt: sie gibt, was sie hat
    CHECK(std::abs(value(r, 0.3, 5000.0) - value(r, 0.3, 256.0)) < 1.0e-12);

    // der Umriss ist ein geschlossener Zug: nach einem Umlauf wieder am Anfang
    const std::vector<Point> zug = outline(r, 32.0, 200);
    REQUIRE(zug.size() == 200);
    CHECK(std::abs(value(r, 1.0, 32.0) - zug[0]) < 1.0e-9);
    CHECK(outline(r, 32.0, 0).empty());
}
