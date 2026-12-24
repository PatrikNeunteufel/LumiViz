/**
 * @file FormFenster.cpp
 * @brief Klang aus einer Form: das Fenster „Edit shape" (Stufe 20a)
 */

#include "loop/ShapeWindow.hpp"

#include "UI/dialogs/PaketDialoge.hpp"
#include "loop/Instrument.hpp"  // eigeneInstrumenteMitForm, zaehleInstrumentFassung
#include "shape/ImageContours.hpp"
#include "shape/ToneShape.hpp"  // sprungLinien, brueckeErlaubt
#include "shape/SvgContours.hpp"
#include "shape/Drawing.hpp"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImageReader>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLineF>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QSpinBox>
#include <QToolButton>
#include <QTransform>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// So viele Schritte merkt Undo.
constexpr std::size_t kStepsMax = 100;
/// So gross ist eine leere Zeichnung — wie die mitgelieferten Formen (rund 200 Einheiten).
const QRectF kEmptyView(0.0, 0.0, 200.0, 200.0);
/// Mit diesem Pegel spielt Play (der fernste Punkt der Form hat den Abstand 1).
constexpr float kPlayLevel = 0.4f;
/// Hier merkt sich Open SVG... den Ordner der letzten Datei.
const char* const kLastSvgFolder = "shape/lastSvgFolder";
/// Und Open image... den seinen.
const char* const kLastImageFolder = "shape/lastImageFolder";
/// Hier merkt sich das Programm den Haken Apply live (R2 a).
const char* const kImageLive = "shape/imageApplyLive";
/// So lange nach der letzten Bewegung eines Reglers wird erkannt.
constexpr int kImagePauseMs = 150;
/// So deckend steht das Bild hinter den Konturen.
constexpr double kImageOpacity = 0.35;

/// „1 contour", „3 contours" — ohne Uebersetzungsdatei setzt tr() mit %n keine Mehrzahl ein.
QString numberWith(int number, const char* one, const char* more)
{
    return QStringLiteral("%1 %2").arg(number).arg(number == 1 ? ShapeWindow::tr(one) : ShapeWindow::tr(more));
}

QString contourTitle(const shape::Contour& contour, int slot)
{
    return QStringLiteral("%1 %2").arg(slot + 1).arg(contour.name.isEmpty() ? ShapeWindow::tr("Contour") : contour.name);
}

/// Ein Farbpunkt fuer die Liste.
QIcon colorDot(const QString& color)
{
    QPixmap image(12, 12);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(color));
    p.drawEllipse(QRectF(1.0, 1.0, 10.0, 10.0));
    return QIcon(image);
}

}  // namespace

// =============================================================================
// FormFlaeche — die Zeichenflaeche
// =============================================================================

ShapeCanvas::ShapeCanvas(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(280, 240);
    setCursor(Qt::CrossCursor);
}

void ShapeCanvas::setDrawing(const shape::Drawing* drawing)
{
    m_drawing = drawing;
    update();
}

void ShapeCanvas::setView(const QRectF& view)
{
    if (view.width() > 0.0 && view.height() > 0.0) m_view = view;
    update();
}

void ShapeCanvas::setTool(Tool tool)
{
    if (tool == m_tool) return;
    // wer Pen verlaesst, behaelt, was sich schliessen laesst; der Rest ist zu wenig fuer eine Kontur
    if (!m_started.isEmpty() && !closePath()) discard();
    m_tool = tool;
    m_pressed = false;
    m_dragAnchor = -1;
    setCursor(tool == Tool::Pen ? Qt::CrossCursor : tool == Tool::Bridging ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void ShapeCanvas::setHighlighted(int id)
{
    m_highlighted = id;
    update();
}

void ShapeCanvas::setImage(const QImage* image, const QTransform& placement, bool visible)
{
    m_image = image;
    m_imagePlacement = placement;
    m_showImage = visible;
    update();
}

void ShapeCanvas::setPreview(std::vector<QPainterPath> preview)
{
    m_preview = std::move(preview);
    update();
}

void ShapeCanvas::setJumps(std::vector<std::pair<QPointF, QPointF>> jumps)
{
    m_jumps = std::move(jumps);
    update();
}

void ShapeCanvas::setBridgingStart(std::optional<QPointF> point)
{
    m_bridgingStart = point;
    update();
}

double ShapeCanvas::mass() const
{
    const double sx = width() / m_view.width();
    const double sy = height() / m_view.height();
    return std::max(1e-9, std::min(sx, sy));
}

QPointF ShapeCanvas::inImage(QPointF point) const
{
    return QPointF(width() / 2.0, height() / 2.0) + (point - m_view.center()) * mass();
}

QPointF ShapeCanvas::inDrawing(QPointF place) const
{
    return m_view.center() + (place - QPointF(width() / 2.0, height() / 2.0)) / mass();
}

double ShapeCanvas::unitPerPoint() const
{
    return 1.0 / mass();
}

void ShapeCanvas::click(QPointF point)
{
    // auf dem ersten Punkt: schliessen
    const std::vector<QPointF> anchor = shape::anchorPoints(m_started);
    if (!anchor.empty() && QLineF(inImage(anchor.front()), inImage(point)).length() <= kSnapRadius && closePath()) return;
    if (shape::appendCorner(m_started, point))
    {
        update();
        Q_EMIT startedChanged();
    }
}

void ShapeCanvas::drag(const std::vector<QPointF>& tension)
{
    if (tension.empty()) return;
    (void)shape::appendFreehand(m_started, tension, kSmoothing * unitPerPoint());
    // ein Zug, der am ersten Punkt endet, schliesst die Kontur
    const std::vector<QPointF> anchor = shape::anchorPoints(m_started);
    if (anchor.size() > 1 && QLineF(inImage(anchor.front()), inImage(tension.back())).length() <= kSnapRadius && closePath()) return;
    update();
    Q_EMIT startedChanged();
}

bool ShapeCanvas::closePath()
{
    if (!shape::canBeClosed(m_started)) return false;
    QPainterPath filePath = m_started;
    filePath.closeSubpath();
    m_started = QPainterPath();
    update();
    Q_EMIT contourDone(filePath);
    Q_EMIT startedChanged();
    return true;
}

void ShapeCanvas::discard()
{
    if (m_started.isEmpty()) return;
    m_started = QPainterPath();
    update();
    Q_EMIT startedChanged();
}

std::pair<int, int> ShapeCanvas::anchorAt(QPointF place) const
{
    if (m_drawing == nullptr) return {0, -1};
    const QPointF point = inDrawing(place);
    const double radius = kSnapRadius * unitPerPoint();
    // die zuletzt gezeichnete liegt oben
    for (auto it = m_drawing->contours.rbegin(); it != m_drawing->contours.rend(); ++it)
        if (const int anchor = shape::nearestAnchor(it->path, point, radius); anchor >= 0) return {it->id, anchor};
    return {0, -1};
}

void ShapeCanvas::updateCursor(QPointF place)
{
    if (m_tool == Tool::Pen)
        setCursor(Qt::CrossCursor);
    else if (m_tool == Tool::Bridging)
        setCursor(Qt::PointingHandCursor);
    else if (m_dragAnchor >= 0)
        setCursor(Qt::ClosedHandCursor);
    else
        setCursor(anchorAt(place).second >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void ShapeCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
    {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus();
    if (m_tool == Tool::Bridging)
    {
        Q_EMIT bridgingClicked(inDrawing(event->position()));
        return;
    }
    m_pressed = true;
    m_pressPlace = event->position();
    m_isDrag = false;
    if (m_tool == Tool::Pen)
    {
        m_drag = {inDrawing(m_pressPlace)};
    }
    else
    {
        const auto [id, anchor] = anchorAt(m_pressPlace);
        m_dragId = id;
        m_dragAnchor = anchor;
        updateCursor(m_pressPlace);
    }
}

void ShapeCanvas::mouseMoveEvent(QMouseEvent* event)
{
    m_mouse = event->position();
    if (m_pressed && m_tool == Tool::Pen)
    {
        if (!m_isDrag && QLineF(m_pressPlace, m_mouse).length() > kDragThreshold) m_isDrag = true;
        if (m_isDrag) m_drag.push_back(inDrawing(m_mouse));
    }
    else if (m_pressed && m_dragAnchor >= 0)
    {
        Q_EMIT anchorDragged(m_dragId, m_dragAnchor, inDrawing(m_mouse));
    }
    else
    {
        updateCursor(m_mouse);
    }
    update();
}

void ShapeCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_pressed)
    {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    m_pressed = false;
    if (m_tool == Tool::Pen)
    {
        std::vector<QPointF> tension;
        tension.swap(m_drag);
        if (m_isDrag)
            drag(tension);
        else
            click(inDrawing(m_pressPlace));
    }
    else if (m_dragAnchor >= 0)
    {
        m_dragAnchor = -1;
        Q_EMIT anchorReleased();
    }
    m_isDrag = false;
    updateCursor(event->position());
    update();
}

void ShapeCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    // der erste Klick hat seinen Punkt schon gesetzt; der zweite schliesst
    if (event->button() == Qt::LeftButton && m_tool == Tool::Pen)
    {
        (void)closePath();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void ShapeCanvas::keyPressEvent(QKeyEvent* event)
{
    if (m_tool == Tool::Bridging && event->key() == Qt::Key_Escape && m_bridgingStart.has_value())
    {
        Q_EMIT bridgingDiscarded();
        return;
    }
    if (m_tool == Tool::Pen && !m_started.isEmpty())
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        {
            (void)closePath();
            return;
        }
        if (event->key() == Qt::Key_Escape)
        {
            discard();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

void ShapeCanvas::leaveEvent(QEvent* event)
{
    m_mouse = QPointF(-1.0, -1.0);
    update();
    QWidget::leaveEvent(event);
}

void ShapeCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(60);
    p.setPen(soft);
    p.drawRect(rect().adjusted(0, 0, -1, -1));

    QTransform image;
    image.translate(width() / 2.0, height() / 2.0);
    image.scale(mass(), mass());
    image.translate(-m_view.center().x(), -m_view.center().y());

    // das Bild blass dahinter (Show image)
    if (m_image != nullptr && !m_image->isNull() && m_showImage)
    {
        p.save();
        p.setOpacity(kImageOpacity);
        p.setTransform(m_imagePlacement * image, true);
        p.drawImage(QPointF(0.0, 0.0), *m_image);
        p.restore();
    }
    // was From image ohne Apply live vorschlaegt: duenn und grau
    if (!m_preview.empty())
    {
        QColor gray = pal.color(QPalette::Text);
        gray.setAlpha(150);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(gray, 1.2));
        for (const QPainterPath& v : m_preview) p.drawPath(image.map(v));
    }

    const bool empty = (m_drawing == nullptr || m_drawing->contours.empty()) && m_started.isEmpty() && m_drag.empty() &&
                      (m_image == nullptr || m_image->isNull());
    if (empty)
    {
        QColor hint = pal.color(QPalette::Text);
        hint.setAlpha(110);
        p.setPen(hint);
        p.drawText(rect(), Qt::AlignCenter, tr("Drag or click to draw a contour"));
    }

    if (m_drawing != nullptr)
    {
        for (const shape::Contour& k : m_drawing->contours)
        {
            const QColor color(k.color);
            const QPainterPath tension = image.map(k.path);
            p.setBrush(Qt::NoBrush);
            if (k.selected)
                p.setPen(QPen(color, k.id == m_highlighted ? 3.2 : 2.0));
            else
                p.setPen(QPen(color, k.id == m_highlighted ? 2.0 : 1.0, Qt::DashLine));
            p.drawPath(tension);
            const std::vector<QPointF> anchor = shape::anchorPoints(k.path);
            if (anchor.empty()) continue;
            // der Startpunkt gefuellt; bei Move point jeder Punkt als Griff
            if (m_tool == Tool::Move)
            {
                p.setPen(QPen(color, 1.2));
                p.setBrush(pal.color(QPalette::Base));
                for (const QPointF& a : anchor) p.drawRect(QRectF(inImage(a) - QPointF(3.5, 3.5), QSizeF(7.0, 7.0)));
            }
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(inImage(anchor.front()), 4.0, 4.0);
        }
    }

    // die Spruenge des Stifts (One path): grau gestrichelt, an beiden Enden ein Punkt
    if (!m_jumps.empty())
    {
        QColor gray = pal.color(QPalette::Text);
        gray.setAlpha(140);
        for (const auto& [from, to] : m_jumps)
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(gray, 1.3, Qt::DashLine));
            p.drawLine(inImage(from), inImage(to));
            p.setPen(Qt::NoPen);
            p.setBrush(gray);
            p.drawEllipse(inImage(from), 2.8, 2.8);
            p.drawEllipse(inImage(to), 2.8, 2.8);
        }
    }
    // Bridge: der erste Punkt einer Bruecke, die gerade entsteht, und die Linie zur Maus
    if (m_bridgingStart.has_value())
    {
        const QColor choice = pal.color(QPalette::Highlight);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(choice, 1.6));
        p.drawEllipse(inImage(*m_bridgingStart), kSnapRadius, kSnapRadius);
        if (m_mouse.x() >= 0.0)
        {
            p.setPen(QPen(choice, 1.2, Qt::DashLine));
            p.drawLine(inImage(*m_bridgingStart), m_mouse);
        }
    }

    // was Pen gerade zeichnet
    const QColor pen = pal.color(QPalette::Highlight);
    if (!m_started.isEmpty())
    {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(pen, 2.0));
        p.drawPath(image.map(m_started));
        const std::vector<QPointF> anchor = shape::anchorPoints(m_started);
        p.setPen(Qt::NoPen);
        p.setBrush(pen);
        for (const QPointF& a : anchor) p.drawEllipse(inImage(a), 2.5, 2.5);
        // der erste Punkt als Ring: dort schliesst ein Klick
        if (!anchor.empty())
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(pen, 1.5));
            p.drawEllipse(inImage(anchor.front()), kSnapRadius, kSnapRadius);
        }
        // die Strecke, die der naechste Klick setzen wuerde
        if (!m_pressed && m_mouse.x() >= 0.0 && m_tool == Tool::Pen)
        {
            QColor rubberBand = pen;
            rubberBand.setAlpha(140);
            p.setPen(QPen(rubberBand, 1.0, Qt::DashLine));
            p.drawLine(inImage(m_started.currentPosition()), m_mouse);
        }
    }
    if (m_isDrag && m_drag.size() > 1)
    {
        QPolygonF tension;
        for (const QPointF& z : m_drag) tension << inImage(z);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(pen, 1.5));
        p.drawPolyline(tension);
    }
}

// =============================================================================
// FormVerlauf — Preview
// =============================================================================

ShapeCourse::ShapeCourse(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(70);
}

void ShapeCourse::setForm(const std::shared_ptr<const shape::ToneShape>& form, double harmonics)
{
    m_left.clear();
    m_right.clear();
    m_limits.clear();
    if (form != nullptr && !form->empty())
    {
        constexpr int kPoints = 400;
        m_left.reserve(kPoints + 1);
        m_right.reserve(kPoints + 1);
        for (int n = 0; n <= kPoints; ++n)
        {
            const shape::Point point = shape::toneValue(*form, static_cast<double>(n % kPoints) / kPoints, harmonics);
            m_left.push_back(point.real());
            m_right.push_back(point.imag());
        }
        if (form->contours.size() > 1)
        {
            double position = 0.0;
            for (std::size_t i = 0; i + 1 < form->contours.size(); ++i)
            {
                position += form->contours[i].share + form->jump;
                m_limits.push_back(position);
            }
        }
    }
    update();
}

void ShapeCourse::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(60);
    p.setPen(soft);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    const double center = height() / 2.0;
    p.drawLine(QPointF(0.0, center), QPointF(width(), center));
    if (m_left.size() < 2)
    {
        soft.setAlpha(110);
        p.setPen(soft);
        p.drawText(rect(), Qt::AlignCenter, tr("Tick a contour to hear it"));
        return;
    }
    QColor limit = pal.color(QPalette::Text);
    limit.setAlpha(120);
    p.setPen(QPen(limit, 1.0, Qt::DashLine));
    for (const double g : m_limits) p.drawLine(QPointF(g * width(), 2.0), QPointF(g * width(), height() - 2.0));
    const double half = height() / 2.0 - 4.0;
    const auto curve = [&](const std::vector<double>& values) {
        QPolygonF tension;
        const double step = static_cast<double>(width()) / static_cast<double>(values.size() - 1);
        for (std::size_t i = 0; i < values.size(); ++i) tension << QPointF(i * step, center - values[i] * half);
        return tension;
    };
    const QColor left = pal.color(QPalette::Highlight);
    // R in der Textfarbe: keine Farbe einer Kontur, damit die Kurve keiner zu gehoeren scheint
    const QColor right = pal.color(QPalette::Text);
    p.setPen(QPen(left, 1.5));
    p.drawPolyline(curve(m_left));
    p.setPen(QPen(right, 1.5));
    p.drawPolyline(curve(m_right));
    p.setPen(left);
    p.drawText(QPointF(6.0, 13.0), tr("L"));
    p.setPen(right);
    p.drawText(QPointF(18.0, 13.0), tr("R"));
}

// =============================================================================
// FormFenster
// =============================================================================

ShapeWindow::ShapeWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopEditShape"));
    setupUI();
    beginNew();
}

ShapeWindow::~ShapeWindow()
{
    stop();
    // die Kinder werden nach diesem Rumpf geloescht; was sie dabei melden (die Liste
    // ihre aktuelle Zeile), traefe ein halb abgebautes Fenster
    for (QObject* kind : findChildren<QObject*>()) kind->blockSignals(true);
}

void ShapeWindow::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    // --- Kopf: der Ort, die Wege von aussen (Z2 a: kein Draw)
    m_position = new QLabel(this);
    m_position->setObjectName(QStringLiteral("shapeLocation"));
    m_position->setEnabled(false);
    m_svg = new QPushButton(tr("Open SVG..."), this);
    m_svg->setObjectName(QStringLiteral("shapeOpenSvg"));
    m_svg->setToolTip(tr("Take the contours of an SVG file — every closed or open path becomes a contour"));
    m_image = new QPushButton(tr("Open image..."), this);
    m_image->setObjectName(QStringLiteral("shapeOpenImage"));
    m_image->setToolTip(tr("Find contours in a picture (PNG, JPEG, ...) — the picture is split into areas, the edge of each area is a contour"));
    auto* header = new QHBoxLayout;
    header->addWidget(m_position, 1);
    header->addWidget(m_svg);
    header->addWidget(m_image);
    outer->addLayout(header);

    // --- Mitte: die Zeichenflaeche links, die Liste rechts
    auto* center = new QHBoxLayout;
    auto* left = new QVBoxLayout;
    m_canvas = new ShapeCanvas(this);
    m_canvas->setObjectName(QStringLiteral("shapeCanvas"));
    m_canvas->setDrawing(&m_drawing);
    left->addWidget(m_canvas, 1);
    const auto tool = [this](const QString& text, const char* id, const QString& tip) {
        auto* button = new QToolButton(this);
        button->setText(text);
        button->setObjectName(QLatin1String(id));
        button->setCheckable(true);
        button->setAutoExclusive(true);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setToolTip(tip);
        return button;
    };
    m_pen = tool(tr("Pen"), "shapePen", tr("Draw a contour: drag to draw freehand, click to set corners"));
    m_move = tool(tr("Move point"), "shapeMovePoint", tr("Drag a point of a contour to move it"));
    m_bridging = tool(tr("Bridge"), "shapeBridge",
                         tr("Set a jump by hand: click a point on one contour, then one on another — click a bridge to remove it"));
    m_showImage = new QCheckBox(tr("Show image"), this);
    m_showImage->setObjectName(QStringLiteral("shapeShowImage"));
    m_showImage->setChecked(true);
    m_showImage->setToolTip(tr("Show the picture faintly behind the contours"));
    auto* tools = new QHBoxLayout;
    tools->addWidget(m_pen);
    tools->addWidget(m_move);
    tools->addWidget(m_bridging);
    tools->addStretch(1);
    tools->addWidget(m_showImage);
    left->addLayout(tools);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("shapeHint"));
    m_hint->setEnabled(false);
    m_hint->setWordWrap(true);
    left->addWidget(m_hint);
    center->addLayout(left, 3);

    auto* right = new QVBoxLayout;
    m_listHeader = new QLabel(this);
    m_listHeader->setObjectName(QStringLiteral("shapeContoursTitle"));
    right->addWidget(m_listHeader);
    m_list = new QTreeWidget(this);
    m_list->setObjectName(QStringLiteral("shapeContours"));
    m_list->setColumnCount(2);
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->setToolTip(tr("Ticked contours make up the shape; the share is how much of one round of the pen each one takes"));
    right->addWidget(m_list, 1);
    m_rename = new QPushButton(tr("Rename"), this);
    m_rename->setObjectName(QStringLiteral("shapeRename"));
    m_removeButton = new QPushButton(tr("Remove"), this);
    m_removeButton->setObjectName(QStringLiteral("shapeRemove"));
    m_up = new QPushButton(QStringLiteral("↑"), this);
    m_up->setObjectName(QStringLiteral("shapeUp"));
    m_up->setToolTip(tr("Move up — the order in which the pen plays the contours"));
    m_down = new QPushButton(QStringLiteral("↓"), this);
    m_down->setObjectName(QStringLiteral("shapeDown"));
    m_down->setToolTip(tr("Move down — the order in which the pen plays the contours"));
    for (QPushButton* button : {m_up, m_down}) button->setFixedWidth(30);
    auto* listButtons = new QHBoxLayout;
    listButtons->addWidget(m_rename);
    listButtons->addWidget(m_removeButton);
    listButtons->addStretch(1);
    listButtons->addWidget(m_up);
    listButtons->addWidget(m_down);
    right->addLayout(listButtons);
    m_droppedLine = new QLabel(this);
    m_droppedLine->setObjectName(QStringLiteral("shapeLeftOut"));
    m_droppedLine->setEnabled(false);
    m_droppedLine->setToolTip(tr("A shape holds at most %1 contours: the longest ones are kept").arg(shape::kContoursMax));
    right->addWidget(m_droppedLine);
    center->addLayout(right, 2);
    outer->addLayout(center, 1);

    // --- drei Gruppen: From image und Use as kommen mit 20c und 20d, Preview gilt
    auto* groups = new QHBoxLayout;
    {
        m_fromImage = new QGroupBox(tr("From image"), this);
        m_fromImage->setObjectName(QStringLiteral("shapeFromImage"));
        auto* g = new QGridLayout(m_fromImage);
        // die Reihenfolge wie shape::Teilung
        m_division = new QComboBox(m_fromImage);
        m_division->setObjectName(QStringLiteral("shapeSplitBy"));
        m_division->addItems({tr("Colour"), tr("Brightness"), tr("Transparency")});
        m_division->setToolTip(tr("Split the picture into areas by colour, by brightness, or by how opaque it is (for a cut-out PNG)"));
        g->addWidget(new QLabel(tr("Split by"), m_fromImage), 0, 0);
        g->addWidget(m_division, 0, 1, 1, 2);
        const auto control = [this, g](int row, const QString& name, const char* id, int from, int to, const QString& tip,
                                      QSlider*& slider, QLabel*& value) {
            slider = new QSlider(Qt::Horizontal, m_fromImage);
            slider->setObjectName(QLatin1String(id));
            slider->setRange(from, to);
            slider->setToolTip(tip);
            value = new QLabel(m_fromImage);
            value->setMinimumWidth(36);
            g->addWidget(new QLabel(name, m_fromImage), row, 0);
            g->addWidget(slider, row, 1);
            g->addWidget(value, row, 2);
        };
        control(1, tr("Levels"), "shapeLevels", 2, 8, tr("How many brightness steps, colours or steps of transparency"), m_steps, m_stepsValue);
        control(2, tr("Smooth"), "shapeSmooth", 0, 10, tr("Blur the picture before splitting it: smoother edges, fewer high partials"),
               m_smoothing, m_smoothingValue);
        control(3, tr("Min size"), "shapeMinSize", 0, 50, tr("Areas smaller than this share of the picture merge into their largest neighbour"),
               m_minimum, m_minimumValue);
        control(4, tr("Detail"), "shapeDetail", 0, 100, tr("How closely the edge is followed: more detail, more high partials"), m_detail,
               m_detailValue);
        m_liveCheckBox = new QCheckBox(tr("Apply live"), m_fromImage);
        m_liveCheckBox->setObjectName(QStringLiteral("shapeApplyLive"));
        m_liveCheckBox->setToolTip(tr("On: every change finds the contours again and replaces those from the picture. "
                                   "Off: the contours are only proposed in grey, Take contours takes them"));
        m_take = new QPushButton(tr("Take contours"), m_fromImage);
        m_take->setObjectName(QStringLiteral("shapeTakeContours"));
        m_take->setToolTip(tr("Take the proposed contours into the shape"));
        g->addWidget(m_liveCheckBox, 5, 0, 1, 2);
        g->addWidget(m_take, 5, 2);
        groups->addWidget(m_fromImage, 1);
    }
    {
        auto* usage = new QGroupBox(tr("Use as"), this);
        usage->setObjectName(QStringLiteral("shapeUseAs"));
        auto* g = new QVBoxLayout(usage);
        // grau, aber mit dem, was in der Datei steht (die Reihenfolge wie `shape::Nutzung`, `shape::Spruenge`)
        m_usageLayers = new QRadioButton(tr("Layers, one per contour"), usage);
        m_usageLayers->setToolTip(tr("Saved from the Instrument Creator, every ticked contour gets a layer of its own"));
        m_usageLayers->setObjectName(QStringLiteral("shapeUseAsLayers"));
        m_usagePath = new QRadioButton(tr("One path"), usage);
        m_usagePath->setObjectName(QStringLiteral("shapeUseAsOnePath"));
        m_usagePath->setToolTip(tr("Saved from the Instrument Creator, the layer plays all ticked contours one after the other "
                                     "in one round of the pen"));
        g->addWidget(m_usageLayers);
        g->addWidget(m_usagePath);
        m_jumps = new QComboBox(usage);
        m_jumps->setObjectName(QStringLiteral("shapeJumps"));
        m_jumps->addItems({tr("In list order"), tr("Shortest"), tr("Drawn by hand")});
        m_jumps->setToolTip(tr("Where the pen jumps from one contour to the next: in the order of the list, on the "
                                  "shortest ways, or along bridges drawn with Bridge"));
        auto* row = new QHBoxLayout;
        row->addWidget(new QLabel(tr("Jumps"), usage));
        row->addWidget(m_jumps, 1);
        g->addLayout(row);
        m_numbers = new QLabel(usage);
        m_numbers->setObjectName(QStringLiteral("shapeUseAsCount"));
        m_numbers->setEnabled(false);
        m_numbers->setWordWrap(true);
        g->addWidget(m_numbers);
        g->addStretch(1);
        groups->addWidget(usage, 1);
    }
    {
        auto* preview = new QGroupBox(tr("Preview"), this);
        preview->setObjectName(QStringLiteral("shapePreview"));
        auto* g = new QVBoxLayout(preview);
        m_course = new ShapeCourse(preview);
        m_course->setObjectName(QStringLiteral("shapePreviewWave"));
        m_course->setToolTip(tr("One round of the pen over time: L is its sideways movement, R its up-and-down movement; "
                                 "a dashed line marks where the next contour begins"));
        g->addWidget(m_course, 1);
        m_harmonicsControl = new QSlider(Qt::Horizontal, preview);
        m_harmonicsControl->setObjectName(QStringLiteral("shapeHarmonics"));
        m_harmonicsControl->setRange(0, 360);  // wie im Creator: 40 Schritte je Verdopplung
        m_harmonicsControl->setToolTip(tr("How many partials draw the shape — only for trying it out here"));
        m_harmonicsValue = new QLabel(preview);
        m_harmonicsValue->setMinimumWidth(32);
        m_play = new QPushButton(tr("▶ Play"), preview);
        m_play->setObjectName(QStringLiteral("shapePlay"));
        m_play->setCheckable(true);
        m_play->setToolTip(tr("Play the shape at A3, left sideways and right up-and-down — again and again"));
        auto* row = new QHBoxLayout;
        row->addWidget(new QLabel(tr("Harmonics"), preview));
        row->addWidget(m_harmonicsControl, 1);
        row->addWidget(m_harmonicsValue);
        g->addLayout(row);
        g->addWidget(m_play);
        groups->addWidget(preview, 1);
    }
    outer->addLayout(groups);

    // --- Fuss: wer die Form spielt, Cancel, Save as..., Save
    m_users = new QLabel(this);
    m_users->setObjectName(QStringLiteral("shapeUsedBy"));
    m_users->setEnabled(false);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("shapeCancel"));
    m_saveAs = new QPushButton(tr("Save as..."), this);
    m_saveAs->setObjectName(QStringLiteral("shapeSaveAs"));
    m_saveAs->setToolTip(tr("Save as a new shape in My shapes and use it"));
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("shapeSave"));
    m_publish = new QPushButton(tr("Publish..."), this);
    m_publish->setObjectName(QStringLiteral("shapePublish"));
    m_publish->setToolTip(tr("Pass the shape on as one file"));
    auto* foot = new QHBoxLayout;
    foot->addWidget(m_users, 1);
    foot->addWidget(cancel);
    foot->addWidget(m_saveAs);
    foot->addWidget(m_save);
    foot->addWidget(m_publish);
    outer->addLayout(foot);

    connect(m_pen, &QToolButton::clicked, this, [this] { setTool(ShapeCanvas::Tool::Pen); });
    connect(m_move, &QToolButton::clicked, this, [this] { setTool(ShapeCanvas::Tool::Move); });
    connect(m_canvas, &ShapeCanvas::contourDone, this, [this](const QPainterPath& filePath) { (void)addContour(filePath); });
    connect(m_canvas, &ShapeCanvas::startedChanged, this, &ShapeWindow::showButtons);
    connect(m_canvas, &ShapeCanvas::anchorDragged, this, [this](int id, int anchor, QPointF target) {
        // waehrend des Ziehens nur das Bild; gemerkt wird einmal, gerechnet beim Loslassen
        if (!m_isMoving)
        {
            remember();
            m_isMoving = true;
        }
        for (shape::Contour& k : m_drawing.contours)
            if (k.id == id) (void)shape::moveAnchor(k.path, anchor, target);
        m_canvas->update();
    });
    connect(m_canvas, &ShapeCanvas::anchorReleased, this, [this] {
        if (!m_isMoving) return;
        m_isMoving = false;
        changedNow();
    });
    connect(m_list, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* row, int column) {
        if (column != 0) return;
        setSelected(row->data(0, Qt::UserRole).toInt(), row->checkState(0) == Qt::Checked);
    });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this] {
        m_canvas->setHighlighted(current());
        showButtons();
    });
    const auto rename = [this] {
        const int id = current();
        const shape::Contour* k = m_drawing.find(id);
        if (k == nullptr) return;
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Rename contour"), tr("Name"), QLineEdit::Normal, k->name, &ok);
        if (ok) renameTo(id, name);
    };
    connect(m_rename, &QPushButton::clicked, this, rename);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, rename);
    connect(m_removeButton, &QPushButton::clicked, this, [this] { (void)remove(current()); });
    connect(m_up, &QPushButton::clicked, this, [this] { (void)slide(current(), -1); });
    connect(m_down, &QPushButton::clicked, this, [this] { (void)slide(current(), +1); });
    connect(m_harmonicsControl, &QSlider::valueChanged, this, [this](int w) { setHarmonics(std::exp2(w / 40.0)); });
    connect(m_play, &QPushButton::clicked, this, [this](bool an) {
        if (an)
            (void)play();
        else
            stop();
        showButtons();
    });
    connect(cancel, &QPushButton::clicked, this, &QWidget::close);
    connect(m_svg, &QPushButton::clicked, this, &ShapeWindow::askForSvg);
    connect(m_image, &QPushButton::clicked, this, &ShapeWindow::askForImage);
    connect(m_bridging, &QToolButton::clicked, this, [this] { setTool(ShapeCanvas::Tool::Bridging); });
    connect(m_canvas, &ShapeCanvas::bridgingClicked, this, &ShapeWindow::bridgingClick);
    connect(m_canvas, &ShapeCanvas::bridgingDiscarded, this, [this] {
        m_bridgingStart.reset();
        m_bridgingMessage.clear();
        m_canvas->setBridgingStart(std::nullopt);
        showButtons();
    });
    connect(m_usageLayers, &QRadioButton::clicked, this, [this] { setUsage(shape::Usage::Layers); });
    connect(m_usagePath, &QRadioButton::clicked, this, [this] { setUsage(shape::Usage::OnePath); });
    connect(m_jumps, QOverload<int>::of(&QComboBox::activated), this,
            [this](int index) { setJumps(static_cast<shape::Jumps>(index)); });
    connect(m_showImage, &QCheckBox::toggled, this, [this](bool an) { m_canvas->setImage(&m_imageData, m_imagePlacement, an); });
    m_imageTimer = new QTimer(this);
    m_imageTimer->setSingleShot(true);
    m_imageTimer->setInterval(kImagePauseMs);
    connect(m_imageTimer, &QTimer::timeout, this, &ShapeWindow::detectAgain);
    const auto controlMoved = [this] {
        m_imageSettings.division = static_cast<shape::Division>(m_division->currentIndex());
        m_imageSettings.levels = m_steps->value();
        m_imageSettings.smooth = m_smoothing->value();
        m_imageSettings.minPercent = m_minimum->value() / 10.0;
        m_imageSettings.detail = m_detail->value();
        showImageControls();
        m_imageTimer->start();
    };
    connect(m_division, QOverload<int>::of(&QComboBox::currentIndexChanged), this, controlMoved);
    for (QSlider* s : {m_steps, m_smoothing, m_minimum, m_detail}) connect(s, &QSlider::valueChanged, this, controlMoved);
    connect(m_liveCheckBox, &QCheckBox::clicked, this, [this](bool an) {
        QSettings().setValue(QLatin1String(kImageLive), an);
        setLive(an);
    });
    connect(m_take, &QPushButton::clicked, this, [this] {
        InsertMode art = InsertMode::Replace;
        if (!m_drawing.contours.empty())
        {
            QMessageBox prompt(QMessageBox::Question, windowTitle(),
                              tr("The shape already holds %1. Replace them with the contours from the picture, or add those?")
                                  .arg(numberWith(static_cast<int>(m_drawing.contours.size()), "contour", "contours")),
                              QMessageBox::NoButton, this);
            QPushButton* replace = prompt.addButton(tr("Replace"), QMessageBox::DestructiveRole);
            QPushButton* add = prompt.addButton(tr("Add"), QMessageBox::AcceptRole);
            prompt.addButton(QMessageBox::Cancel);
            prompt.setDefaultButton(add);
            prompt.exec();
            if (prompt.clickedButton() == add)
                art = InsertMode::Add;
            else if (prompt.clickedButton() != replace)
                return;
        }
        (void)applyPreview(art);
    });
    m_live = QSettings().value(QLatin1String(kImageLive), true).toBool();
    connect(m_save, &QPushButton::clicked, this, &ShapeWindow::askAndSave);
    connect(m_saveAs, &QPushButton::clicked, this, &ShapeWindow::askAndSaveAs);
    // Publish (Publish_Konzept.md P2 a): die gespeicherte Form — Save schliesst das Fenster, darum
    // fragt Publish nur, ob die gespeicherte Fassung gehen soll
    connect(m_publish, &QPushButton::clicked, this, [this] {
        lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Contour,
                                            lumi::package::fileOfRef(lumi::package::Art::Contour, m_soundRef, {}),
                                            changed());
    });
    auto* back = new QShortcut(QKeySequence::Undo, this);
    back->setContext(Qt::WidgetWithChildrenShortcut);
    connect(back, &QShortcut::activated, this, [this] { (void)undo(); });
    auto* before = new QShortcut(QKeySequence::Redo, this);
    before->setContext(Qt::WidgetWithChildrenShortcut);
    connect(before, &QShortcut::activated, this, [this] { (void)redo(); });

    {
        const QSignalBlocker rest(m_harmonicsControl);
        m_harmonicsControl->setValue(static_cast<int>(std::lround(40.0 * std::log2(m_harmonics))));
    }
    // seit 20d tragen Hinweis und Use as mehrere Zeilen: bei 820 × 600 ueberdeckte die Werkzeugzeile die Flaeche
    resize(900, 720);
}

void ShapeWindow::setEngine(IAudioEngine* engine)
{
    if (engine == m_engine) return;
    stop();
    m_engine = engine;
    showButtons();
}

void ShapeWindow::beginNew()
{
    stop();
    m_canvas->discard();
    m_drawing = shape::Drawing{};
    m_template = m_drawing;
    m_soundRef.clear();
    m_undoStack.clear();
    m_before.clear();
    m_dropped = 0;
    m_imageData = QImage();
    m_imageIds.clear();
    m_borderIds.clear();
    m_previewContours = {};
    m_saved = true;
    fitView();
    setTool(ShapeCanvas::Tool::Pen);
    showAll();
}

bool ShapeWindow::edit(const QString& soundRef)
{
    shape::Drawing fresh;
    if (soundRef.isEmpty() || !shape::getDrawing(soundRef, fresh)) return false;
    stop();
    m_canvas->discard();
    m_drawing = std::move(fresh);
    m_template = m_drawing;
    m_soundRef = soundRef;
    m_undoStack.clear();
    m_before.clear();
    m_dropped = 0;
    m_imageData = QImage();
    m_imageIds.clear();
    m_borderIds.clear();
    m_previewContours = {};
    m_saved = true;
    fitView();
    setTool(ShapeCanvas::Tool::Pen);
    showAll();
    if (!m_drawing.contours.empty()) select(m_drawing.contours.front().id);
    return true;
}

ShapeWindow::Origin ShapeWindow::origin() const
{
    if (m_soundRef.isEmpty()) return Origin::New;
    if (shape::isOwnDrawing(m_soundRef)) return Origin::Own;
    if (shape::isContourFile(m_soundRef)) return Origin::File;
    return Origin::Bundled;
}

void ShapeWindow::fitView()
{
    QRectF all;
    for (const shape::Contour& k : m_drawing.contours) all = all.isNull() ? k.path.boundingRect() : all.united(k.path.boundingRect());
    if (hasImage())
    {
        const QRectF image = m_imagePlacement.mapRect(QRectF(QPointF(0.0, 0.0), QSizeF(m_imageData.size())));
        all = all.isNull() ? image : all.united(image);
    }
    if (all.width() <= 0.0 && all.height() <= 0.0)
    {
        m_canvas->setView(kEmptyView);
        return;
    }
    // mit Rand, und nie schmaler als ein Viertel der laengeren Seite (eine Linie bleibt zeichenbar)
    const double side = std::max(all.width(), all.height());
    const double rim = 0.25 * side;
    const double width = std::max(all.width(), 0.25 * side) + 2.0 * rim;
    const double height = std::max(all.height(), 0.25 * side) + 2.0 * rim;
    m_canvas->setView(QRectF(all.center().x() - width / 2.0, all.center().y() - height / 2.0, width, height));
}

void ShapeWindow::setTool(ShapeCanvas::Tool tool)
{
    m_canvas->setTool(tool);
    (tool == ShapeCanvas::Tool::Pen ? m_pen : tool == ShapeCanvas::Tool::Bridging ? m_bridging : m_move)->setChecked(true);
    if (tool != ShapeCanvas::Tool::Bridging)
    {
        m_bridgingStart.reset();
        m_canvas->setBridgingStart(std::nullopt);
    }
    m_bridgingMessage.clear();
    showButtons();
}

void ShapeWindow::remember()
{
    m_undoStack.push_back({m_drawing, m_imageIds, m_borderIds});
    if (m_undoStack.size() > kStepsMax) m_undoStack.erase(m_undoStack.begin());
    m_before.clear();
}

void ShapeWindow::applyRevision(Revision status)
{
    m_drawing = std::move(status.drawing);
    m_imageIds = std::move(status.imageIds);
    m_borderIds = std::move(status.borderIds);
}

bool ShapeWindow::undo()
{
    if (m_undoStack.empty()) return false;
    m_before.push_back({m_drawing, m_imageIds, m_borderIds});
    applyRevision(std::move(m_undoStack.back()));
    m_undoStack.pop_back();
    changedNow();
    return true;
}

bool ShapeWindow::redo()
{
    if (m_before.empty()) return false;
    m_undoStack.push_back({m_drawing, m_imageIds, m_borderIds});
    applyRevision(std::move(m_before.back()));
    m_before.pop_back();
    changedNow();
    return true;
}

int ShapeWindow::addContour(const QPainterPath& filePath)
{
    if (filePath.isEmpty() || m_drawing.contours.size() >= static_cast<std::size_t>(shape::kContoursMax)) return 0;
    remember();
    const int id = m_drawing.newContour(filePath);
    if (id == 0)
    {
        m_undoStack.pop_back();
        return 0;
    }
    changedNow();
    select(id);
    return id;
}

void ShapeWindow::setSelected(int id, bool an)
{
    for (shape::Contour& k : m_drawing.contours)
        if (k.id == id && k.selected != an)
        {
            remember();
            k.selected = an;
            changedNow();
            return;
        }
}

void ShapeWindow::renameTo(int id, const QString& name)
{
    for (shape::Contour& k : m_drawing.contours)
        if (k.id == id && k.name != name.trimmed())
        {
            remember();
            k.name = name.trimmed();
            changedNow();
            return;
        }
}

bool ShapeWindow::remove(int id)
{
    if (m_drawing.find(id) == nullptr) return false;
    const auto& all = m_drawing.contours;
    const auto slot = std::find_if(all.begin(), all.end(), [id](const shape::Contour& k) { return k.id == id; }) - all.begin();
    remember();
    (void)m_drawing.remove(id);
    changedNow();
    // die naechste in der Liste ist danach gewaehlt
    if (!m_drawing.contours.empty())
        select(m_drawing.contours[std::min(static_cast<std::size_t>(slot), m_drawing.contours.size() - 1)].id);
    return true;
}

bool ShapeWindow::slide(int id, int direction)
{
    auto& all = m_drawing.contours;
    const auto it = std::find_if(all.begin(), all.end(), [id](const shape::Contour& k) { return k.id == id; });
    if (it == all.end() || direction == 0) return false;
    const auto slot = it - all.begin();
    const auto target = slot + (direction < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<std::ptrdiff_t>(all.size())) return false;
    remember();
    std::swap(all[static_cast<std::size_t>(slot)], all[static_cast<std::size_t>(target)]);
    changedNow();
    select(id);
    return true;
}

bool ShapeWindow::moveAnchor(int id, int anchor, QPointF target)
{
    for (shape::Contour& k : m_drawing.contours)
    {
        if (k.id != id) continue;
        QPainterPath fresh = k.path;
        if (!shape::moveAnchor(fresh, anchor, target)) return false;
        remember();
        k.path = fresh;
        changedNow();
        return true;
    }
    return false;
}

int ShapeWindow::current() const
{
    const QTreeWidgetItem* row = m_list->currentItem();
    return row == nullptr ? 0 : row->data(0, Qt::UserRole).toInt();
}

QTreeWidgetItem* ShapeWindow::rowOf(int id) const
{
    for (int i = 0; i < m_list->topLevelItemCount(); ++i)
        if (m_list->topLevelItem(i)->data(0, Qt::UserRole).toInt() == id) return m_list->topLevelItem(i);
    return nullptr;
}

void ShapeWindow::select(int id)
{
    if (QTreeWidgetItem* row = rowOf(id)) m_list->setCurrentItem(row);
}

void ShapeWindow::setHarmonics(double harmonics)
{
    m_harmonics = std::clamp(harmonics, 1.0, static_cast<double>(shape::kHarmonicsMax));
    showHarmonics();
    m_course->setForm(m_form, m_harmonics);
    if (isPlaying())
    {
        stop();
        (void)play();
    }
}

void ShapeWindow::showHarmonics()
{
    {
        const QSignalBlocker rest(m_harmonicsControl);
        m_harmonicsControl->setValue(static_cast<int>(std::lround(40.0 * std::log2(m_harmonics))));
    }
    m_harmonicsValue->setText(m_harmonics < 10.0 ? QString::number(m_harmonics, 'f', 1)
                                                    : QString::number(std::lround(m_harmonics)));
}

void ShapeWindow::computeShape()
{
    shape::ToneShape form = shape::toneShape(m_drawing, 0);
    m_form = form.empty() ? nullptr : std::make_shared<const shape::ToneShape>(std::move(form));
    m_course->setForm(m_form, m_harmonics);
}

double ShapeWindow::share(int id) const
{
    if (m_form == nullptr) return -1.0;
    // die Form enthaelt die Konturen mit Haken, in der Reihenfolge der Liste
    std::size_t slot = 0;
    for (const shape::Contour& k : m_drawing.contours)
    {
        if (!k.selected) continue;
        if (k.id == id) return slot < m_form->contours.size() ? m_form->contours[slot].share : -1.0;
        ++slot;
    }
    return -1.0;
}

std::vector<float> ShapeWindow::sound() const
{
    std::vector<float> stereo;
    if (m_form == nullptr) return stereo;
    stereo.resize(static_cast<std::size_t>(2 * kPlayRate));
    for (int n = 0; n < kPlayRate; ++n)
    {
        const double roundTrip = static_cast<double>(static_cast<long long>(n) * kPlayHz % kPlayRate) / kPlayRate;
        const shape::Point point = shape::toneValue(*m_form, roundTrip, m_harmonics);
        stereo[static_cast<std::size_t>(2 * n)] = kPlayLevel * static_cast<float>(point.real());
        stereo[static_cast<std::size_t>(2 * n + 1)] = kPlayLevel * static_cast<float>(point.imag());
    }
    return stereo;
}

bool ShapeWindow::play()
{
    if (m_engine == nullptr || m_form == nullptr) return false;
    stop();
    m_source.setData(std::make_shared<const std::vector<float>>(sound()), kPlayRate, m_engine->getSampleRate());
    m_source.setExcerpt(Excerpt{0, kPlayRate});
    m_source.setFades(Fades{false, false});  // eine Sekunde aus ganzen Umlaeufen: sie wiederholt ohne Naht
    m_source.setRepeat(true);
    const AudioStreamHandle mixer = m_engine->createMixer();
    if (mixer == INVALID_STREAM) return false;
    const AudioStreamHandle source = m_engine->mixerAddGenerator(mixer, &m_source);
    if (source == INVALID_STREAM)
    {
        m_engine->freeStream(mixer);
        return false;
    }
    m_mixer = mixer;
    m_quellHandle = source;
    m_source.start();
    m_engine->setSourcePaused(m_quellHandle, false);
    m_engine->play(m_mixer);
    showButtons();
    return true;
}

void ShapeWindow::stop()
{
    if (m_mixer == INVALID_STREAM) return;
    if (m_engine != nullptr)
    {
        m_engine->mixerRemoveSource(m_quellHandle);
        m_engine->freeStream(m_mixer);
    }
    m_mixer = INVALID_STREAM;
    m_quellHandle = INVALID_STREAM;
    showButtons();
}

void ShapeWindow::changedNow()
{
    m_saved = false;
    showAll();
    if (isPlaying())
    {
        stop();
        (void)play();
    }
}

void ShapeWindow::showAll()
{
    computeShape();
    showHarmonics();
    showList();
    m_canvas->setHighlighted(current());
    m_canvas->update();
    const QString title = origin() == Origin::New && m_drawing.title.isEmpty() ? tr("New shape") : m_drawing.title;
    setWindowTitle(tr("Edit shape – %1").arg(title));
    QString place = tr("My shapes");
    if (origin() == Origin::New) place = tr("Not saved yet");
    if (origin() == Origin::Bundled) place = tr("Built-in, read-only");
    if (origin() == Origin::File) place = tr("File, read-only: %1").arg(QDir::toNativeSeparators(m_soundRef));
    m_position->setText(place);
    m_users->setText(userLine());
    m_canvas->setImage(&m_imageData, m_imagePlacement, m_showImage->isChecked());
    if (!hasImage()) m_canvas->setPreview({});
    showImageControls();
    (m_drawing.usage == shape::Usage::OnePath ? m_usagePath : m_usageLayers)->setChecked(true);
    m_jumps->setCurrentIndex(static_cast<int>(m_drawing.jumps));
    m_jumps->setEnabled(m_drawing.usage == shape::Usage::OnePath);
    m_numbers->setText(numbersLine());
    m_canvas->setJumps(m_drawing.usage == shape::Usage::OnePath ? shape::jumpLines(m_drawing)
                                                                           : std::vector<std::pair<QPointF, QPointF>>{});
    showButtons();
}

void ShapeWindow::showList()
{
    const int previous = current();
    const QSignalBlocker rest(m_list);
    // Dieselben Konturen in derselben Reihenfolge: die Zeilen an Ort und Stelle
    // nachstellen. Neu gebaut wird nur, wenn sich Zahl oder Reihenfolge aendert —
    // ein Haken meldet sich aus `setData` der Zeile; wer sie dort loescht, loescht
    // sie unter dem laufenden Aufruf weg.
    bool same = m_list->topLevelItemCount() == static_cast<int>(m_drawing.contours.size());
    for (int n = 0; same && n < m_list->topLevelItemCount(); ++n)
        same = m_list->topLevelItem(n)->data(0, Qt::UserRole).toInt() == m_drawing.contours[static_cast<std::size_t>(n)].id;
    if (!same) m_list->clear();
    int selected = 0;
    for (std::size_t n = 0; n < m_drawing.contours.size(); ++n)
    {
        const shape::Contour& k = m_drawing.contours[n];
        QTreeWidgetItem* row = same ? m_list->topLevelItem(static_cast<int>(n)) : new QTreeWidgetItem(m_list);
        row->setText(0, contourTitle(k, static_cast<int>(n)));
        row->setIcon(0, colorDot(k.color));
        row->setData(0, Qt::UserRole, k.id);
        row->setFlags(row->flags() | Qt::ItemIsUserCheckable);
        row->setCheckState(0, k.selected ? Qt::Checked : Qt::Unchecked);
        const double a = share(k.id);
        row->setText(1, atBorder(k.id) ? tr("edge") : a < 0.0 ? QString::fromUtf8("–") : QStringLiteral("%1 %").arg(std::lround(100.0 * a)));
        row->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        if (k.selected) ++selected;
    }
    m_listHeader->setText(tr("Contours — %1 of %2 ticked").arg(selected).arg(m_drawing.contours.size()));
    m_droppedLine->setText(m_dropped > 0 ? tr("%1 smaller ones left out").arg(m_dropped) : QString());
    m_droppedLine->setVisible(m_dropped > 0);
    if (QTreeWidgetItem* row = rowOf(previous)) m_list->setCurrentItem(row);
}

void ShapeWindow::showButtons()
{
    const bool pen = m_canvas->tool() == ShapeCanvas::Tool::Pen;
    if (m_canvas->tool() == ShapeCanvas::Tool::Bridging)
        m_hint->setText(!m_bridgingMessage.isEmpty() ? m_bridgingMessage
                                                        : tr("Click a point on one contour, then one on another · click a bridge to remove it"));
    else if (!pen)
        m_hint->setText(tr("Drag a point to move it · Ctrl+Z undoes"));
    else if (!m_canvas->started().isEmpty())
        m_hint->setText(tr("Go on drawing · click the first point, double-click or press Enter to close · Esc discards"));
    else
        m_hint->setText(tr("Drag to draw freehand · click to set corners · both mix in one contour"));

    const int id = current();
    const auto& all = m_drawing.contours;
    const auto it = std::find_if(all.begin(), all.end(), [id](const shape::Contour& k) { return k.id == id; });
    const bool one = it != all.end();
    m_rename->setEnabled(one);
    m_removeButton->setEnabled(one);
    m_up->setEnabled(one && it != all.begin());
    m_down->setEnabled(one && it + 1 != all.end());

    m_play->setEnabled(m_engine != nullptr && m_form != nullptr);
    {
        const QSignalBlocker rest(m_play);
        m_play->setChecked(isPlaying());
        m_play->setText(isPlaying() ? tr("■ Stop playing") : tr("▶ Play"));
    }
    if (m_engine == nullptr) m_play->setToolTip(tr("No audio engine — Play is not available"));

    // From image (R1 a, R2 a): nur mit einem Bild; Take contours nur ohne Apply live
    m_fromImage->setEnabled(hasImage());
    m_fromImage->setToolTip(hasImage() ? QString() : tr("Open a picture with Open image... — the picture is not kept in the shape file"));
    m_showImage->setEnabled(hasImage());
    {
        const QSignalBlocker rest(m_liveCheckBox);
        m_liveCheckBox->setChecked(m_live);
    }
    m_take->setVisible(!m_live);
    m_take->setEnabled(hasImage() && !m_previewContours.contours.empty());

    const bool anything = !all.empty();
    const bool own = origin() == Origin::Own;
    m_saveAs->setEnabled(anything);
    m_save->setEnabled(anything && own);
    if (own)
        m_save->setToolTip(tr("Replace %1 in My shapes").arg(m_template.title));
    else if (origin() == Origin::New)
        m_save->setToolTip(tr("A new shape has no name yet — use Save as..."));
    else
        m_save->setToolTip(tr("Built-in shapes and files stay as they are — use Save as..."));
}

int ShapeWindow::takeSvg(const QString& file, InsertMode art)
{
    const shape::SvgContours svg = shape::readSvgContours(file);
    if (!svg.loaded) return -1;
    if (svg.parts.empty()) return 0;
    remember();
    const bool replace = art == InsertMode::Replace || m_drawing.contours.empty();
    QTransform placement;
    int path = svg.dropped;
    if (replace)
    {
        // wie eine leere Zeichnung: die Kennungen laufen weiter, damit keine Schicht eine neue Kontur fuer eine alte haelt
        m_drawing.contours.clear();
        m_drawing.bridgings.clear();
        m_drawing.origin = shape::Origin{shape::OriginKind::Svg, QFileInfo(file).fileName(), {}};
    }
    else
    {
        // Add: das SVG fuellt den Ausschnitt ohne seinen Rand (O1 a), mit gleichem Mass in x und y
        QRectF source;
        for (const shape::SvgPart& t : svg.parts) source = source.isNull() ? t.path.boundingRect() : source.united(t.path.boundingRect());
        const QRectF view = m_canvas->view();
        const QSizeF inner = view.size() / 1.5;  // passeAnsichtAn legt ein Viertel der laengeren Seite je Seite als Rand dazu
        const double mass = std::min(inner.width() / std::max(source.width(), 1e-9), inner.height() / std::max(source.height(), 1e-9));
        placement.translate(view.center().x(), view.center().y());
        placement.scale(mass, mass);
        placement.translate(-source.center().x(), -source.center().y());
    }
    int add = 0;
    int first = 0;
    for (const shape::SvgPart& t : svg.parts)
    {
        const int id = m_drawing.newContour(placement.map(t.path), QString(), t.color);
        if (id == 0)
        {
            ++path;  // die Zeichnung ist voll
            continue;
        }
        m_drawing.contours.back().selected = t.selected;
        if (first == 0) first = id;
        ++add;
    }
    m_dropped = replace ? path : m_dropped + path;
    fitView();
    changedNow();
    if (first != 0) select(first);
    return add;
}

void ShapeWindow::askForSvg()
{
    QSettings settings;
    const QString file = QFileDialog::getOpenFileName(this, tr("Open SVG"), settings.value(QLatin1String(kLastSvgFolder)).toString(),
                                                       tr("SVG files (*.svg)"));
    if (file.isEmpty()) return;
    settings.setValue(QLatin1String(kLastSvgFolder), QFileInfo(file).absolutePath());
    InsertMode art = InsertMode::Replace;
    if (!m_drawing.contours.empty())
    {
        // O1 a: stehen schon Konturen da, entscheidet der Nutzer
        QMessageBox prompt(QMessageBox::Question, windowTitle(),
                          tr("The shape already holds %1. Replace them with the contours of %2, or add those?")
                              .arg(numberWith(static_cast<int>(m_drawing.contours.size()), "contour", "contours"), QFileInfo(file).fileName()),
                          QMessageBox::NoButton, this);
        QPushButton* replace = prompt.addButton(tr("Replace"), QMessageBox::DestructiveRole);
        QPushButton* add = prompt.addButton(tr("Add"), QMessageBox::AcceptRole);
        prompt.addButton(QMessageBox::Cancel);
        prompt.setDefaultButton(add);
        prompt.exec();
        if (prompt.clickedButton() == replace)
            art = InsertMode::Replace;
        else if (prompt.clickedButton() == add)
            art = InsertMode::Add;
        else
            return;
    }
    const int add = takeSvg(file, art);
    if (add < 0)
        QMessageBox::warning(this, windowTitle(), tr("Could not read %1 as an SVG file").arg(QDir::toNativeSeparators(file)));
    else if (add == 0)
        QMessageBox::information(this, windowTitle(), tr("%1 holds no visible path").arg(QFileInfo(file).fileName()));
}

// =============================================================================
// Open image... und From image (Stufe 20c)
// =============================================================================

bool ShapeWindow::fromImage(int id) const
{
    return std::find(m_imageIds.begin(), m_imageIds.end(), id) != m_imageIds.end();
}

bool ShapeWindow::atBorder(int id) const
{
    return std::find(m_borderIds.begin(), m_borderIds.end(), id) != m_borderIds.end();
}

int ShapeWindow::takeImage(const QString& file, InsertMode art)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);  // ein Foto steht, wie es aufgenommen ist
    const QImage image = reader.read();
    if (image.isNull()) return -1;
    return takeImage(image, QFileInfo(file).fileName(), art);
}

int ShapeWindow::takeImage(const QImage& image, const QString& name, InsertMode art)
{
    const QImage prepared = shape::imageForDetection(image);
    if (prepared.isNull()) return -1;
    const bool replace = art == InsertMode::Replace || m_drawing.contours.empty();
    m_imageData = prepared;
    m_imageName = name;
    m_imagePlacement = QTransform();
    if (!replace)
    {
        // Add: das Bild fuellt den Ausschnitt ohne seinen Rand, wie ein SVG (O1 a)
        const QRectF view = m_canvas->view();
        const QSizeF inner = view.size() / 1.5;
        const double mass = std::min(inner.width() / m_imageData.width(), inner.height() / m_imageData.height());
        m_imagePlacement.translate(view.center().x(), view.center().y());
        m_imagePlacement.scale(mass, mass);
        m_imagePlacement.translate(-m_imageData.width() / 2.0, -m_imageData.height() / 2.0);
    }
    m_canvas->setImage(&m_imageData, m_imagePlacement, m_showImage->isChecked());
    if (!m_live)
    {
        // R2 a: nur vorschlagen — uebernommen wird mit Take contours
        m_imageIds.clear();
        computePreview();
        if (replace) fitView();
        showAll();
        return static_cast<int>(m_previewContours.contours.size());
    }
    remember();
    if (replace)
    {
        m_drawing.contours.clear();
        m_drawing.bridgings.clear();
        m_borderIds.clear();
        m_drawing.origin = shape::Origin{shape::OriginKind::Image, name, m_imageSettings.alsJson()};
    }
    m_imageIds.clear();  // was aus einem frueheren Bild kam, bleibt, wie es ist
    const int add = setImageContours();
    fitView();
    changedNow();
    if (!m_imageIds.empty()) select(m_imageIds.front());
    return add;
}

int ShapeWindow::setImageContours()
{
    const shape::ImageContours found = shape::imageContours(m_imageData, m_imageSettings);
    int path = found.dropped;
    int add = 0;
    for (const shape::ImageContour& k : found.contours)
    {
        const int id = m_drawing.newContour(m_imagePlacement.map(k.path));
        if (id == 0)
        {
            ++path;  // die Zeichnung ist voll
            continue;
        }
        m_drawing.contours.back().selected = k.selected;
        m_imageIds.push_back(id);
        if (k.rim) m_borderIds.push_back(id);
        ++add;
    }
    m_dropped = path;
    // die Herkunft traegt die Regler, solange sie dieses Bild nennt
    if (m_drawing.origin.art == shape::OriginKind::Image && m_drawing.origin.source == m_imageName)
        m_drawing.origin.settings = m_imageSettings.alsJson();
    return add;
}

void ShapeWindow::detectAgain()
{
    m_imageTimer->stop();
    if (!hasImage()) return;
    if (!m_live)
    {
        computePreview();
        return;
    }
    // R1 a: genau die Konturen aus dem Bild ersetzen; gezeichnete und SVG-Konturen bleiben
    remember();
    for (const int id : m_imageIds)
    {
        (void)m_drawing.remove(id);
        std::erase(m_borderIds, id);
    }
    m_imageIds.clear();
    (void)setImageContours();
    changedNow();
}

void ShapeWindow::computePreview()
{
    m_previewContours = m_live || !hasImage() ? shape::ImageContours{} : shape::imageContours(m_imageData, m_imageSettings);
    std::vector<QPainterPath> tensions;
    for (const shape::ImageContour& k : m_previewContours.contours) tensions.push_back(m_imagePlacement.map(k.path));
    m_canvas->setPreview(std::move(tensions));
    showButtons();
}

int ShapeWindow::applyPreview(InsertMode art)
{
    if (!hasImage() || m_live) return 0;
    remember();
    if (art == InsertMode::Replace || m_drawing.contours.empty())
    {
        m_drawing.contours.clear();
        m_drawing.bridgings.clear();
        m_borderIds.clear();
        m_drawing.origin = shape::Origin{shape::OriginKind::Image, m_imageName, m_imageSettings.alsJson()};
    }
    m_imageIds.clear();
    const int add = setImageContours();
    fitView();
    changedNow();
    if (!m_imageIds.empty()) select(m_imageIds.front());
    return add;
}

void ShapeWindow::setImageSettings(const shape::ImageSettings& settings)
{
    m_imageSettings = settings;
    m_imageSettings.fromJson(settings.alsJson());  // in die Grenzen
    showImageControls();
    detectAgain();
}

void ShapeWindow::setLive(bool an)
{
    m_live = an;
    {
        const QSignalBlocker rest(m_liveCheckBox);
        m_liveCheckBox->setChecked(an);
    }
    computePreview();  // aus: vorschlagen; an: die Vorschau verschwindet
}

void ShapeWindow::showImageControls()
{
    const shape::ImageSettings& e = m_imageSettings;
    for (QWidget* w : std::initializer_list<QWidget*>{m_division, m_steps, m_smoothing, m_minimum, m_detail}) w->blockSignals(true);
    m_division->setCurrentIndex(static_cast<int>(e.division));
    m_steps->setValue(e.levels);
    m_smoothing->setValue(e.smooth);
    m_minimum->setValue(static_cast<int>(std::lround(e.minPercent * 10.0)));
    m_detail->setValue(e.detail);
    for (QWidget* w : std::initializer_list<QWidget*>{m_division, m_steps, m_smoothing, m_minimum, m_detail}) w->blockSignals(false);
    m_stepsValue->setText(QString::number(e.levels));
    m_smoothingValue->setText(e.smooth == 0 ? tr("off") : QString::number(e.smooth));
    m_minimumValue->setText(QStringLiteral("%1 %").arg(e.minPercent, 0, 'f', 1));
    m_detailValue->setText(QStringLiteral("%1 %").arg(e.detail));
}

void ShapeWindow::askForImage()
{
    QSettings settings;
    const QString file = QFileDialog::getOpenFileName(this, tr("Open image"), settings.value(QLatin1String(kLastImageFolder)).toString(),
                                                       tr("Pictures (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
    if (file.isEmpty()) return;
    settings.setValue(QLatin1String(kLastImageFolder), QFileInfo(file).absolutePath());
    InsertMode art = InsertMode::Replace;
    if (m_live && !m_drawing.contours.empty())
    {
        // O1 a: stehen schon Konturen da, entscheidet der Nutzer (ohne Apply live erst bei Take contours)
        QMessageBox prompt(QMessageBox::Question, windowTitle(),
                          tr("The shape already holds %1. Replace them with the contours of %2, or add those?")
                              .arg(numberWith(static_cast<int>(m_drawing.contours.size()), "contour", "contours"), QFileInfo(file).fileName()),
                          QMessageBox::NoButton, this);
        QPushButton* replace = prompt.addButton(tr("Replace"), QMessageBox::DestructiveRole);
        QPushButton* add = prompt.addButton(tr("Add"), QMessageBox::AcceptRole);
        prompt.addButton(QMessageBox::Cancel);
        prompt.setDefaultButton(add);
        prompt.exec();
        if (prompt.clickedButton() == add)
            art = InsertMode::Add;
        else if (prompt.clickedButton() != replace)
            return;
    }
    else if (!m_drawing.contours.empty())
    {
        art = InsertMode::Add;  // ohne Apply live: das Bild liegt eingepasst neben den Konturen, Take contours fragt
    }
    if (takeImage(file, art) < 0)
        QMessageBox::warning(this, windowTitle(), tr("Could not read %1 as a picture").arg(QDir::toNativeSeparators(file)));
}

// =============================================================================
// Use as und Bridge (Stufe 20d)
// =============================================================================

void ShapeWindow::setUsage(shape::Usage usage)
{
    if (m_drawing.usage == usage) return;
    remember();
    m_drawing.usage = usage;
    changedNow();
}

void ShapeWindow::setJumps(shape::Jumps jumps)
{
    if (m_drawing.jumps == jumps) return;
    remember();
    m_drawing.jumps = jumps;
    changedNow();
}

bool ShapeWindow::setBridging(int from, QPointF fromPoint, int to, QPointF toPoint)
{
    if (!shape::bridgingAllowed(m_drawing, from, to)) return false;
    remember();
    m_drawing.bridgings.push_back(shape::Bridging{from, fromPoint, to, toPoint});
    // eine Bruecke wirkt nur bei One path mit Drawn by hand — wer eine setzt, meint das
    m_drawing.usage = shape::Usage::OnePath;
    m_drawing.jumps = shape::Jumps::ByHand;
    changedNow();
    return true;
}

bool ShapeWindow::removeBridging(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(m_drawing.bridgings.size())) return false;
    remember();
    m_drawing.bridgings.erase(m_drawing.bridgings.begin() + slot);
    changedNow();
    return true;
}

std::pair<int, QPointF> ShapeWindow::contourAt(QPointF point) const
{
    const double radius = ShapeCanvas::kSnapRadius * m_canvas->unitPerPoint();
    int best = 0;
    QPointF place;
    double nearest = radius;
    for (const shape::Contour& k : m_drawing.contours)
        for (const shape::Point& p : shape::sample(k.path, 512))
        {
            const QPointF here(p.real(), -p.imag());  // abtasten dreht y nach oben
            if (const double d = QLineF(here, point).length(); d <= nearest)
            {
                nearest = d;
                best = k.id;
                place = here;
            }
        }
    return {best, place};
}

void ShapeWindow::bridgingClick(QPointF point)
{
    const double radius = ShapeCanvas::kSnapRadius * m_canvas->unitPerPoint();
    // ein Klick auf eine bestehende Bruecke entfernt sie
    if (!m_bridgingStart.has_value())
        for (std::size_t i = 0; i < m_drawing.bridgings.size(); ++i)
        {
            const shape::Bridging& b = m_drawing.bridgings[i];
            const QLineF line(b.fromPoint, b.toPoint);
            const double length2 = line.dx() * line.dx() + line.dy() * line.dy();
            const double t = length2 > 0.0 ? std::clamp(((point.x() - b.fromPoint.x()) * line.dx() + (point.y() - b.fromPoint.y()) * line.dy()) / length2, 0.0, 1.0) : 0.0;
            const QPointF foot = b.fromPoint + t * (b.toPoint - b.fromPoint);
            // nicht an ihren Enden: dort beginnt eher eine neue
            if (QLineF(foot, point).length() <= radius && t > 0.1 && t < 0.9)
            {
                (void)removeBridging(static_cast<int>(i));
                m_bridgingMessage = tr("Bridge removed");
                showButtons();
                return;
            }
        }
    const auto [id, place] = contourAt(point);
    if (id == 0)
    {
        m_bridgingMessage = tr("Click on a contour");
    }
    else if (!m_bridgingStart.has_value())
    {
        m_bridgingStart = std::make_pair(id, place);
        m_bridgingMessage = tr("Now click a point on another contour · Esc cancels");
    }
    else if (m_bridgingStart->first == id)
    {
        m_bridgingMessage = tr("A bridge joins two different contours — click on another one");
    }
    else
    {
        const auto start = *m_bridgingStart;
        m_bridgingStart.reset();
        m_bridgingMessage = setBridging(start.first, start.second, id, place)
                                ? tr("Bridge set")
                                : tr("This bridge would close a ring — the two contours are already joined, so it is not taken");
    }
    m_canvas->setBridgingStart(m_bridgingStart.has_value() ? std::optional<QPointF>(m_bridgingStart->second) : std::nullopt);
    showButtons();
}

QString ShapeWindow::numbersLine() const
{
    int checked = 0;
    for (const shape::Contour& k : m_drawing.contours) checked += k.selected ? 1 : 0;
    if (m_drawing.usage == shape::Usage::Layers)
        return tr("%1 · one layer each").arg(numberWith(checked, "ticked contour", "ticked contours"));
    const auto jumps = shape::jumpLines(m_drawing);
    QString row = numberWith(checked, "contour", "contours") + QStringLiteral(" · ") +
                    numberWith(static_cast<int>(jumps.size()), "jump", "jumps");
    if (m_drawing.jumps == shape::Jumps::ByHand && checked > 1)
    {
        // wie viele keine Bruecke erreicht (G2 a): die kommen in Reihenfolge der Liste dazu
        std::vector<int> reached;
        for (const shape::Bridging& b : m_drawing.bridgings)
        {
            const shape::Contour* from = m_drawing.find(b.from);
            const shape::Contour* to = m_drawing.find(b.to);
            if (from == nullptr || to == nullptr || !from->selected || !to->selected) continue;
            reached.push_back(b.from);
            reached.push_back(b.to);
        }
        std::sort(reached.begin(), reached.end());
        reached.erase(std::unique(reached.begin(), reached.end()), reached.end());
        const int without = checked - static_cast<int>(reached.size());
        if (reached.empty())
            row += QStringLiteral("\n") + tr("No bridges yet — set them with Bridge; until then in list order");
        else if (without > 0)
            row += QStringLiteral("\n") + tr("%1 not reached by a bridge — added in list order").arg(without);
    }
    return row;
}

QString ShapeWindow::userLine() const
{
    if (m_soundRef.isEmpty()) return {};
    const QStringList users = ownInstrumentsWithShape(m_soundRef);
    if (users.isEmpty()) return tr("Not used by any of your instruments");
    constexpr int kListedByName = 3;
    QString list = users.mid(0, kListedByName).join(QStringLiteral(", "));
    if (users.size() > kListedByName) list = tr("%1 and %2 more").arg(list).arg(users.size() - kListedByName);
    return tr("Used by: %1").arg(list);
}

QString ShapeWindow::replacePrompt() const
{
    QString prompt = tr("Replace %1 in My shapes?").arg(m_template.title);
    const QStringList users = ownInstrumentsWithShape(m_soundRef);
    if (!users.isEmpty())
    {
        constexpr int kListedByName = 3;
        QString list = users.mid(0, kListedByName).join(QStringLiteral(", "));
        if (users.size() > kListedByName) list = tr("%1 and %2 more").arg(list).arg(users.size() - kListedByName);
        prompt += QLatin1Char('\n') + tr("Used by: %1 — they will play the new version.").arg(list);
    }
    return prompt;
}

QString ShapeWindow::fileLine(const QString& title, bool* possible)
{
    const QString brief = shape::ownContourName(title);
    const QString file = brief.isEmpty() ? QString() : shape::ownContourFile(brief);
    const bool taken = !file.isEmpty() && QFileInfo::exists(file);
    if (possible != nullptr) *possible = !brief.isEmpty() && !file.isEmpty() && !taken;
    if (brief.isEmpty()) return tr("Type a name with letters or digits");
    if (taken) return tr("My shapes already holds %1 — choose another name").arg(QFileInfo(file).fileName());
    return tr("File: My files · contours · %1%2").arg(brief, QLatin1String(shape::kContourExtension));
}

QString ShapeWindow::suggestedTitle() const
{
    const QString basis = m_soundRef.isEmpty() ? tr("My shape") : m_template.title;
    const auto free = [](const QString& title) {
        const QString file = shape::ownContourFile(shape::ownContourName(title));
        return !file.isEmpty() && !QFileInfo::exists(file);
    };
    if (m_soundRef.isEmpty() && free(basis)) return basis;
    for (int n = 2; n < 1000; ++n)
    {
        const QString title = QStringLiteral("%1 %2").arg(basis).arg(n);
        if (free(title)) return title;
    }
    return basis;
}

QString ShapeWindow::write(const QString& name)
{
    if (m_drawing.contours.empty() || name.isEmpty()) return {};
    stop();
    shape::Drawing fresh = m_drawing;
    if (!shape::saveOwnDrawing(fresh, name)) return {};
    countInstrumentRevision();  // wer Toene mit dieser Form gerechnet hat, rechnet neu
    m_drawing = fresh;
    m_template = fresh;
    m_soundRef = fresh.name;
    m_saved = true;
    showAll();
    Q_EMIT saved(m_soundRef);
    close();
    return m_soundRef;
}

QString ShapeWindow::save()
{
    if (origin() != Origin::Own) return {};
    return write(m_soundRef.mid(static_cast<int>(qstrlen(shape::kOwnPrefix))));
}

QString ShapeWindow::saveAs(const QString& title)
{
    bool possible = false;
    (void)fileLine(title, &possible);
    if (!possible || m_drawing.contours.empty()) return {};
    const QString previous = m_drawing.title;
    m_drawing.title = title.trimmed();
    const QString soundRef = write(shape::ownContourName(title));
    if (soundRef.isEmpty()) m_drawing.title = previous;
    return soundRef;
}

void ShapeWindow::askAndSave()
{
    if (origin() != Origin::Own) return;
    if (QMessageBox::question(this, windowTitle(), replacePrompt()) != QMessageBox::Yes) return;
    if (save().isEmpty())
        QMessageBox::warning(this, windowTitle(),
                             tr("Could not write %1").arg(QDir::toNativeSeparators(shape::ownContourFile(
                                 m_soundRef.mid(static_cast<int>(qstrlen(shape::kOwnPrefix)))))));
}

void ShapeWindow::askAndSaveAs()
{
    if (m_drawing.contours.empty()) return;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("shapeSaveAsDialog"));
    dialog.setWindowTitle(tr("Save shape as"));
    auto* outer = new QVBoxLayout(&dialog);
    QString sentenceText = tr("This saves a new shape to My shapes and uses it.");
    if (origin() == Origin::Bundled) sentenceText = tr("Built-in shapes stay as they are. This saves a copy to My shapes and uses it.");
    if (origin() == Origin::File) sentenceText = tr("The file stays as it is. This saves a copy to My shapes and uses it.");
    if (origin() == Origin::Own) sentenceText = tr("%1 stays as it is. This saves a copy to My shapes and uses it.").arg(m_template.title);
    auto* set = new QLabel(sentenceText, &dialog);
    set->setWordWrap(true);
    set->setEnabled(false);
    outer->addWidget(set);
    auto* name = new QLineEdit(suggestedTitle(), &dialog);
    name->setObjectName(QStringLiteral("shapeSaveAsName"));
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Name"), &dialog));
    row->addWidget(name, 1);
    outer->addLayout(row);
    auto* file = new QLabel(&dialog);
    file->setObjectName(QStringLiteral("shapeSaveAsFile"));
    file->setEnabled(false);
    outer->addWidget(file);
    auto* cancel = new QPushButton(tr("Cancel"), &dialog);
    auto* save = new QPushButton(tr("Save"), &dialog);
    save->setDefault(true);
    auto* foot = new QHBoxLayout;
    foot->addStretch(1);
    foot->addWidget(cancel);
    foot->addWidget(save);
    outer->addLayout(foot);
    const auto showState = [name, file, save] {
        bool possible = false;
        file->setText(fileLine(name->text(), &possible));
        save->setEnabled(possible);
    };
    connect(name, &QLineEdit::textChanged, &dialog, showState);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dialog, &QDialog::accept);
    showState();
    dialog.resize(420, dialog.sizeHint().height());
    if (dialog.exec() != QDialog::Accepted) return;

    const QString title = name->text().trimmed();
    if (saveAs(title).isEmpty())
        QMessageBox::warning(this, windowTitle(),
                             tr("Could not write %1").arg(QDir::toNativeSeparators(shape::ownContourFile(shape::ownContourName(title)))));
}

void ShapeWindow::closeEvent(QCloseEvent* event)
{
    if (!m_saved && changed() &&
        QMessageBox::question(this, windowTitle(), tr("Your changes to the shape are not saved.\nDiscard them?")) != QMessageBox::Yes)
    {
        event->ignore();
        return;
    }
    stop();
    QWidget::closeEvent(event);
}

}  // namespace lumi::loop
