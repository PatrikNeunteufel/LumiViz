/**
 * @file test_ShapeBelege.cpp
 * @brief Klang aus einer Form: zwei Belege vor dem Bau (docs/audio/
 *        Shape_Konzept.md §7 und §8; Entscheide Patrik S120: D4 b, S1 a)
 *
 * 1. **SVG (S1 a):** Qt Svg gibt die Pfade eines SVG nicht heraus, zeichnet
 *    sie aber. Der Beleg laesst `QSvgRenderer` auf ein eigenes Zeichengeraet
 *    zeichnen, das nichts malt und jeden Aufruf mitschreibt — und prueft, dass
 *    Kurven als Kurven ankommen, an der richtigen Stelle, mit ihrer Farbe.
 *    Faellt er durch, gilt S1 b (die Datei selbst lesen).
 * 2. **Pfade ohne Anwendung (D4 b):** `QPainterPath` traegt Strecken und
 *    Kurven und rechnet sie zu Punkten um, ohne dass eine Qt-Anwendung laeuft
 *    — die Tests des Loop-Kerns laufen ohne.
 *
 * Kein Fenster, kein Ton. Der erste Fall braucht eine `QApplication`.
 */

#include <doctest.h>

#include <QApplication>
#include <QBrush>
#include <QByteArray>
#include <QColor>
#include <QList>
#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QSvgRenderer>
#include <QTransform>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{

/// Ein Aufruf, wie er beim Zeichengeraet ankam — der Pfad schon an seiner Stelle.
struct Drawn
{
    QPainterPath filePath;
    QColor fillColor;  ///< ungueltig = nicht gefuellt
    QColor tick;    ///< ungueltig = ohne Strich
    std::string path;  ///< ueber welchen Aufruf er kam
};

bool hasCurve(const QPainterPath& filePath)
{
    for (int i = 0; i < filePath.elementCount(); ++i)
        if (filePath.elementAt(i).type == QPainterPath::CurveToElement) return true;
    return false;
}

/// Malt nichts: schreibt mit, was gezeichnet werden soll.
class Writer : public QPaintEngine
{
public:
    Writer() : QPaintEngine(QPaintEngine::AllFeatures) {}

    using QPaintEngine::drawEllipse;
    using QPaintEngine::drawPolygon;
    using QPaintEngine::drawRects;

    bool begin(QPaintDevice*) override { return true; }
    bool end() override { return true; }
    Type type() const override { return QPaintEngine::User; }

    void updateState(const QPaintEngineState& status) override
    {
        const QPaintEngine::DirtyFlags was = status.state();
        if (was.testFlag(QPaintEngine::DirtyTransform)) m_placement = status.transform();
        if (was.testFlag(QPaintEngine::DirtyBrush)) m_brush = status.brush();
        if (was.testFlag(QPaintEngine::DirtyPen)) m_pen = status.pen();
    }

    void drawPath(const QPainterPath& path) override { remember(path, "drawPath"); }
    void drawRects(const QRectF* rectangles, int number) override
    {
        for (int i = 0; i < number; ++i)
        {
            QPainterPath filePath;
            filePath.addRect(rectangles[i]);
            remember(filePath, "drawRects");
        }
    }
    void drawEllipse(const QRectF& frame) override
    {
        QPainterPath filePath;
        filePath.addEllipse(frame);
        remember(filePath, "drawEllipse");
    }
    void drawPolygon(const QPointF* points, int number, PolygonDrawMode mode) override
    {
        QPainterPath filePath;
        filePath.addPolygon(QPolygonF(QList<QPointF>(points, points + number)));
        if (mode != QPaintEngine::PolylineMode) filePath.closeSubpath();
        remember(filePath, "drawPolygon");
    }
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) override {}

    std::vector<Drawn> all;

private:
    void remember(const QPainterPath& filePath, const char* path)
    {
        Drawn entry;
        entry.filePath = m_placement.map(filePath);
        if (m_brush.style() != Qt::NoBrush) entry.fillColor = m_brush.color();
        if (m_pen.style() != Qt::NoPen) entry.tick = m_pen.color();
        entry.path = path;
        all.push_back(entry);
    }

    QTransform m_placement;
    QBrush m_brush{Qt::NoBrush};
    QPen m_pen{Qt::NoPen};
};

class Device : public QPaintDevice
{
public:
    QPaintEngine* paintEngine() const override { return &writer; }
    mutable Writer writer;

protected:
    int metric(PaintDeviceMetric mass) const override
    {
        switch (mass)
        {
            case PdmWidth: return 200;
            case PdmHeight: return 100;
            case PdmWidthMM: return 53;
            case PdmHeightMM: return 26;
            case PdmNumColors: return 16777216;
            case PdmDepth: return 32;
            case PdmDpiX:
            case PdmDpiY:
            case PdmPhysicalDpiX:
            case PdmPhysicalDpiY: return 96;
            case PdmDevicePixelRatio: return 1;
            case PdmDevicePixelRatioScaled: return static_cast<int>(QPaintDevice::devicePixelRatioFScale());
            default: return 0;
        }
    }
};

const Drawn* withColor(const std::vector<Drawn>& all, const QColor& color)
{
    for (const Drawn& entry : all)
        if (entry.fillColor == color || (!entry.fillColor.isValid() && entry.tick == color)) return &entry;
    return nullptr;
}

}  // namespace

TEST_CASE("Shape evidence SVG: Qt Svg draws on a recording device — curves; placement and color arrive")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    // ein Pfad mit einer Kurve; ein verschobenes Rechteck; ein Kreis in einer
    // verschobenen und vergroesserten Gruppe; eine offene Linie nur mit Strich
    const QByteArray svg = R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 100">
  <path d="M 10 10 C 40 0, 60 40, 90 10 L 90 50 Z" fill="#ff0000"/>
  <rect x="0" y="0" width="20" height="10" fill="#00ff00" transform="translate(100,20)"/>
  <g transform="translate(150,50) scale(2)"><circle cx="0" cy="0" r="10" fill="#0000ff"/></g>
  <path d="M 10 80 L 60 80 L 60 95" stroke="#ffff00" fill="none"/>
</svg>)svg";

    QSvgRenderer reader(svg);
    REQUIRE(reader.isValid());
    Device device;
    {
        QPainter painter(&device);
        REQUIRE(painter.isActive());
        reader.render(&painter, QRectF(0, 0, 200, 100));
    }
    const std::vector<Drawn>& all = device.writer.all;

    // was ankam, in Zahlen — der Beleg soll es nennen, nicht nur bestehen
    std::map<std::string, int> paths;
    for (const Drawn& entry : all) ++paths[entry.path];
    std::string report = std::to_string(all.size()) + " Aufrufe:";
    for (const auto& [path, number] : paths) report += " " + path + " x" + std::to_string(number);
    MESSAGE(report);
    REQUIRE(all.size() >= 4);

    // der Pfad: seine Kurve ist eine Kurve geblieben, er liegt, wo er steht, und ist geschlossen
    const Drawn* rot = withColor(all, QColor(0xff, 0x00, 0x00));
    REQUIRE(rot != nullptr);
    CHECK(hasCurve(rot->filePath));
    CHECK(rot->filePath.elementCount() <= 8);  // nicht in viele Strecken zerlegt
    CHECK(rot->filePath.elementAt(0).x == doctest::Approx(10.0));
    CHECK(rot->filePath.elementAt(0).y == doctest::Approx(10.0));
    CHECK(rot->filePath.boundingRect().right() == doctest::Approx(90.0).epsilon(0.01));
    CHECK(rot->filePath.boundingRect().bottom() == doctest::Approx(50.0).epsilon(0.01));
    {
        const QPainterPath::Element end = rot->filePath.elementAt(rot->filePath.elementCount() - 1);
        CHECK(end.x == doctest::Approx(10.0));
        CHECK(end.y == doctest::Approx(10.0));
    }
    CHECK_FALSE(rot->tick.isValid());

    // das Rechteck: an seiner verschobenen Stelle
    const Drawn* green = withColor(all, QColor(0x00, 0xff, 0x00));
    REQUIRE(green != nullptr);
    CHECK(green->filePath.boundingRect().left() == doctest::Approx(100.0));
    CHECK(green->filePath.boundingRect().top() == doctest::Approx(20.0));
    CHECK(green->filePath.boundingRect().width() == doctest::Approx(20.0));
    CHECK(green->filePath.boundingRect().height() == doctest::Approx(10.0));

    // der Kreis: Verschiebung und Vergroesserung der Gruppe sind angewandt, und er ist rund
    const Drawn* blue = withColor(all, QColor(0x00, 0x00, 0xff));
    REQUIRE(blue != nullptr);
    CHECK(hasCurve(blue->filePath));
    CHECK(blue->filePath.boundingRect().left() == doctest::Approx(130.0).epsilon(0.01));
    CHECK(blue->filePath.boundingRect().top() == doctest::Approx(30.0).epsilon(0.01));
    CHECK(blue->filePath.boundingRect().width() == doctest::Approx(40.0).epsilon(0.01));
    CHECK(blue->filePath.boundingRect().height() == doctest::Approx(40.0).epsilon(0.01));

    // die offene Linie: ohne Fuellung, mit ihrem Strich, und nicht geschlossen
    const Drawn* yellow = withColor(all, QColor(0xff, 0xff, 0x00));
    REQUIRE(yellow != nullptr);
    CHECK_FALSE(yellow->fillColor.isValid());
    CHECK(yellow->tick == QColor(0xff, 0xff, 0x00));
    {
        const QPainterPath::Element start = yellow->filePath.elementAt(0);
        const QPainterPath::Element end = yellow->filePath.elementAt(yellow->filePath.elementCount() - 1);
        CHECK(start.x == doctest::Approx(10.0));
        CHECK(start.y == doctest::Approx(80.0));
        CHECK(end.x == doctest::Approx(60.0));
        CHECK(end.y == doctest::Approx(95.0));
    }
    for (const Drawn& entry : all)
        MESSAGE(entry.path << ": " << entry.filePath.elementCount() << " elements, curve "
                            << std::string(hasCurve(entry.filePath) ? "yes" : "no") << ", fill "
                            << entry.fillColor.name().toStdString() << ", stroke "
                            << entry.tick.name().toStdString());
}

TEST_CASE("Shape evidence path: QPainterPath carries lines and curves and becomes points without a Qt application")
{
    REQUIRE(QCoreApplication::instance() == nullptr);  // hier laeuft keine

    QPainterPath filePath;
    filePath.moveTo(0.0, 0.0);
    filePath.lineTo(100.0, 0.0);
    filePath.cubicTo(150.0, 0.0, 150.0, 100.0, 100.0, 100.0);  // ein Bogen nach rechts
    filePath.lineTo(0.0, 100.0);
    filePath.closeSubpath();

    // die Stuecke stehen im Pfad, wie sie hineinkamen: so liest und schreibt sie die Datei
    int stretches = 0;
    int curves = 0;
    for (int i = 0; i < filePath.elementCount(); ++i)
    {
        if (filePath.elementAt(i).type == QPainterPath::LineToElement) ++stretches;
        if (filePath.elementAt(i).type == QPainterPath::CurveToElement) ++curves;
    }
    CHECK(stretches == 3);  // zwei eigene und die schliessende
    CHECK(curves == 1);

    // zu Punkten: ein geschlossener Zug, der Bogen in mehrere Strecken zerlegt
    const QList<QPolygonF> tensions = filePath.toSubpathPolygons();
    REQUIRE(tensions.size() == 1);
    CHECK(tensions[0].size() > 6);
    CHECK(tensions[0].isClosed());
    double right = 0.0;
    for (const QPointF& point : tensions[0]) right = std::max(right, point.x());
    CHECK(right == doctest::Approx(137.5).epsilon(0.01));  // der Scheitel des Bogens

    // gleich weit entfernte Punkte entlang des Pfads — die Abtastung nach Bogenlaenge
    const double length = filePath.length();
    CHECK(length > 400.0);  // drei Strecken zu 100 und der Bogen
    CHECK(length < 470.0);
    const QPointF start = filePath.pointAtPercent(0.0);
    const QPointF end = filePath.pointAtPercent(1.0);
    CHECK(start.x() == doctest::Approx(0.0));
    CHECK(start.y() == doctest::Approx(0.0));
    CHECK(end.x() == doctest::Approx(0.0).epsilon(0.001));
    CHECK(end.y() == doctest::Approx(0.0).epsilon(0.001));
    const QPointF afterStretch = filePath.pointAtPercent(filePath.percentAtLength(50.0));
    CHECK(afterStretch.x() == doctest::Approx(50.0).epsilon(0.01));
    CHECK(afterStretch.y() == doctest::Approx(0.0).epsilon(0.01));
}
