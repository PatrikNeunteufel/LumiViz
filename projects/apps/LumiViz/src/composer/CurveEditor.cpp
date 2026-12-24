/**
 * @file KurvenEditor.cpp
 * @brief Composer: das Fenster Curve Editor (Stufe C4 Teil 2)
 */

#include "composer/CurveEditor.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include "composer/FormPresets.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumi::composer
{

namespace
{
const QColor kHandleColor(255, 220, 120);

/// Die Form des Teils im Clip; nullptr = der Clip hat das Teil nicht.
LevelShape* shapeOf(VisualClip& clip, Part part)
{
    if (!hasPart(clip, part)) return nullptr;
    if (part.art == PartKind::In) return &clip.in.form;
    if (part.art == PartKind::Off) return &clip.out.form;
    return &clip.pieces[static_cast<std::size_t>(part.piece)].form;
}

double seconds(std::int64_t ms)
{
    return static_cast<double>(ms) / 1000.0;
}

std::int64_t millis(double s)
{
    return static_cast<std::int64_t>(std::llround(s * 1000.0));
}
}  // namespace

// =============================================================================
// Formflaeche
// =============================================================================

ShapeCanvas::ShapeCanvas(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("composerFormflaeche"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setFocusPolicy(Qt::StrongFocus);  // Entf nimmt den gewaehlten Punkt weg
    m_form = simpleFade();
}

void ShapeCanvas::setForm(const LevelShape& form)
{
    m_form = form;
    m_drag = Drag::None;
    if (m_selected >= static_cast<int>(m_form.points.size())) m_selected = -1;
    update();
}

void ShapeCanvas::setEditable(bool an)
{
    if (an == m_editable) return;
    m_editable = an;
    m_drag = Drag::None;
    update();
}

QRect ShapeCanvas::field() const
{
    return rect().adjusted(14, 12, -14, -12);
}

void ShapeCanvas::setView(bool backward, bool flipped)
{
    if (backward == m_backward && flipped == m_flipped) return;
    m_backward = backward;
    m_flipped = flipped;
    m_drag = Drag::None;
    update();
}

// Die Ansicht sitzt allein in diesen drei Funktionen: alles andere rechnet in
// den Anteilen der Form.
QPoint ShapeCanvas::placeOf(double x, double y) const
{
    const QRect f = field();
    if (m_backward) x = 1.0 - x;
    if (m_flipped) y = 1.0 - y;
    return {f.left() + static_cast<int>(std::lround(x * (f.width() - 1))),
            f.bottom() - static_cast<int>(std::lround(y * (f.height() - 1)))};
}

double ShapeCanvas::xOf(int px) const
{
    const QRect f = field();
    const double x = std::clamp(static_cast<double>(px - f.left()) / std::max(1, f.width() - 1), 0.0, 1.0);
    return m_backward ? 1.0 - x : x;
}

double ShapeCanvas::yOf(int py) const
{
    const QRect f = field();
    const double y = std::clamp(static_cast<double>(f.bottom() - py) / std::max(1, f.height() - 1), 0.0, 1.0);
    return m_flipped ? 1.0 - y : y;
}

QPoint ShapeCanvas::pointPlace(int point) const
{
    if (point < 0 || point >= static_cast<int>(m_form.points.size())) return {-1, -1};
    const ShapePoint& p = m_form.points[static_cast<std::size_t>(point)];
    return placeOf(p.x, p.y);
}

QPoint ShapeCanvas::handlePlace(int point, int nr) const
{
    if (point < 0 || point + 1 >= static_cast<int>(m_form.points.size())) return {-1, -1};
    const ShapePoint& a = m_form.points[static_cast<std::size_t>(point)];
    const ShapePoint& b = m_form.points[static_cast<std::size_t>(point) + 1];
    if (a.form != CurveShape::Bezier) return {-1, -1};
    const double gx = a.bezier[static_cast<std::size_t>(nr * 2)];
    const double gy = a.bezier[static_cast<std::size_t>(nr * 2 + 1)];
    return placeOf(a.x + gx * (b.x - a.x), a.y + gy * (b.y - a.y));
}

int ShapeCanvas::pointAt(QPoint place) const
{
    for (int i = 0; i < static_cast<int>(m_form.points.size()); ++i)
        if ((pointPlace(i) - place).manhattanLength() <= 8) return i;
    return -1;
}

int ShapeCanvas::sectionAt(double x) const
{
    const int last = static_cast<int>(m_form.points.size()) - 2;
    int i = 0;
    while (i < last && m_form.points[static_cast<std::size_t>(i) + 1].x <= x) ++i;
    return std::max(0, i);
}

bool ShapeCanvas::isFixedX(int point) const
{
    return point <= 0 || point >= static_cast<int>(m_form.points.size()) - 1;
}

bool ShapeCanvas::isFixedY(int point) const
{
    // eine Blende laeuft von (0,0) nach (1,1); die Enden eines Stuecks duerfen in der Hoehe wandern
    return m_form.art == FormArt::Fade && isFixedX(point);
}

void ShapeCanvas::insertPoint(double x, double y)
{
    if (!m_editable || m_form.points.size() < 2) return;
    x = std::clamp(x, 0.0, 1.0);
    y = std::clamp(y, 0.0, 1.0);
    const int i = sectionAt(x);
    const ShapePoint& before = m_form.points[static_cast<std::size_t>(i)];
    m_form.points.insert(m_form.points.begin() + i + 1, ShapePoint{x, y, before.form, before.bezier});
    m_selected = i + 1;
    m_drag = Drag::None;
    update();
    Q_EMIT changed(m_form, tr("Add curve point"));
}

void ShapeCanvas::deletePoint(int point)
{
    if (!m_editable || isFixedX(point)) return;
    m_form.points.erase(m_form.points.begin() + point);
    m_selected = -1;
    m_drag = Drag::None;
    update();
    Q_EMIT changed(m_form, tr("Delete curve point"));
}

void ShapeCanvas::setSectionShape(int point, CurveShape form)
{
    if (!m_editable || point < 0 || point + 1 >= static_cast<int>(m_form.points.size())) return;
    ShapePoint& p = m_form.points[static_cast<std::size_t>(point)];
    if (p.form == form) return;
    p.form = form;
    update();
    Q_EMIT changed(m_form, tr("Change curve shape"));
}

void ShapeCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPalette pal = palette();
    const QRect f = field();
    p.fillRect(rect(), pal.color(QPalette::Base));

    // Raster: Viertel in beiden Richtungen
    QColor grid = pal.color(QPalette::Mid);
    grid.setAlpha(110);
    p.setPen(QPen(grid, 1.0));
    for (int i = 0; i <= 4; ++i)
    {
        const QPoint bottom = placeOf(i / 4.0, 0.0);
        const QPoint left = placeOf(0.0, i / 4.0);
        p.drawLine(bottom.x(), f.top(), bottom.x(), f.bottom());
        p.drawLine(f.left(), left.y(), f.right(), left.y());
    }
    if (m_form.points.size() < 2) return;

    // die Kurve, Pixel fuer Pixel
    QPainterPath curve;
    for (int px = f.left(); px <= f.right(); ++px)
    {
        const double level = m_form.value(xOf(px));
        const QPointF place(px, f.bottom() - (m_flipped ? 1.0 - level : level) * (f.height() - 1));
        if (px == f.left())
            curve.moveTo(place);
        else
            curve.lineTo(place);
    }
    QColor line = pal.color(QPalette::Text);
    if (!m_editable) line.setAlpha(140);
    p.setPen(QPen(line, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPath(curve);
    if (!m_editable) return;

    // Bézier-Abschnitte: zwei Anfasser mit Hebeln zu ihren Punkten
    for (int i = 0; i + 1 < static_cast<int>(m_form.points.size()); ++i)
    {
        const QPoint a1 = handlePlace(i, 0);
        if (a1.x() < 0) continue;
        const QPoint a2 = handlePlace(i, 1);
        p.setPen(QPen(kHandleColor, 1.0));
        p.drawLine(pointPlace(i), a1);
        p.drawLine(pointPlace(i + 1), a2);
        p.setBrush(kHandleColor);
        p.drawEllipse(a1, 4, 4);
        p.drawEllipse(a2, 4, 4);
    }
    // die Punkte
    p.setRenderHint(QPainter::Antialiasing, false);
    for (int i = 0; i < static_cast<int>(m_form.points.size()); ++i)
    {
        const QPoint o = pointPlace(i);
        p.setPen(QPen(QColor(30, 30, 30), 1.0));
        p.setBrush(i == m_selected ? pal.color(QPalette::Highlight) : QColor(Qt::white));
        p.drawRect(QRect(o.x() - 3, o.y() - 3, 7, 7));
    }
}

void ShapeCanvas::mousePressEvent(QMouseEvent* event)
{
    if (!m_editable || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    setFocus(Qt::MouseFocusReason);
    m_drag = Drag::None;
    m_moved = false;
    m_beforeDrag = m_form;
    // zuerst die Anfasser — sie liegen oft dicht an ihren Punkten
    for (int i = 0; i + 1 < static_cast<int>(m_form.points.size()); ++i)
        for (int nr = 0; nr < 2; ++nr)
        {
            const QPoint a = handlePlace(i, nr);
            if (a.x() < 0 || (a - place).manhattanLength() > 8) continue;
            m_drag = Drag::Handle;
            m_dragPoint = i;
            m_dragHandleIndex = nr;
            return;
        }
    m_selected = pointAt(place);
    if (m_selected >= 0 && !(isFixedX(m_selected) && isFixedY(m_selected)))
    {
        m_drag = Drag::Point;
        m_dragPoint = m_selected;
    }
    update();
}

void ShapeCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (m_drag == Drag::None || !(event->buttons() & Qt::LeftButton)) return;
    const QPoint place = event->position().toPoint();
    const auto i = static_cast<std::size_t>(m_dragPoint);
    if (m_drag == Drag::Point)
    {
        ShapePoint& point = m_form.points[i];
        // ein Punkt bleibt zwischen seinen Nachbarn
        if (!isFixedX(m_dragPoint))
            point.x = std::clamp(xOf(place.x()), m_form.points[i - 1].x, m_form.points[i + 1].x);
        if (!isFixedY(m_dragPoint)) point.y = yOf(place.y());
    }
    else
    {
        // ein Anfasser: seine Lage im Rechteck des Abschnitts, je 0…1
        ShapePoint& a = m_form.points[i];
        const ShapePoint& b = m_form.points[i + 1];
        const auto nr = static_cast<std::size_t>(m_dragHandleIndex);
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        a.bezier[nr * 2] = dx > 1e-9 ? std::clamp((xOf(place.x()) - a.x) / dx, 0.0, 1.0) : 0.0;
        // ein waagrechter Abschnitt hat keine Hoehe, in der der Anfasser wandern koennte
        if (std::abs(dy) > 1e-9) a.bezier[nr * 2 + 1] = std::clamp((yOf(place.y()) - a.y) / dy, 0.0, 1.0);
    }
    m_moved = true;
    update();
}

void ShapeCanvas::mouseReleaseEvent(QMouseEvent*)
{
    if (m_drag == Drag::None) return;
    const Drag tension = m_drag;
    m_drag = Drag::None;
    if (!m_moved || same(m_form, m_beforeDrag)) return;
    Q_EMIT changed(m_form, tension == Drag::Point ? tr("Move curve point") : tr("Change curve handle"));
}

void ShapeCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!m_editable || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    m_drag = Drag::None;
    const int point = pointAt(place);
    if (point >= 0)
        deletePoint(point);  // die Enden bleiben
    else
        insertPoint(xOf(place.x()), yOf(place.y()));
}

void ShapeCanvas::contextMenuEvent(QContextMenuEvent* event)
{
    if (!m_editable || m_form.points.size() < 2) return;
    const QPoint place = event->pos();
    const int point = pointAt(place);
    const int last = static_cast<int>(m_form.points.size()) - 1;
    // der Abschnitt, der am Punkt beginnt — sonst der unter der Maus
    const int section = point >= 0 && point < last ? point : sectionAt(xOf(place.x()));

    QMenu menu(this);
    QMenu* shapes = menu.addMenu(tr("Segment shape"));
    for (int f = 0; f < kCurveShapes; ++f)
    {
        const auto form = static_cast<CurveShape>(f);
        QAction* a = shapes->addAction(QString::fromLatin1(curveShapeName(form)));
        a->setCheckable(true);
        a->setChecked(m_form.points[static_cast<std::size_t>(section)].form == form);
        connect(a, &QAction::triggered, this, [this, section, form] { setSectionShape(section, form); });
    }
    menu.addSeparator();
    if (point < 0)
        menu.addAction(tr("Add point here"), this,
                       [this, place] { insertPoint(xOf(place.x()), yOf(place.y())); });
    else if (!isFixedX(point))
        menu.addAction(tr("Delete point"), this, [this, point] { deletePoint(point); });
    lumi::ui::showMenu(menu, event->globalPos());
}

void ShapeCanvas::keyPressEvent(QKeyEvent* event)
{
    if (m_editable && m_selected >= 0 &&
        (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace))
    {
        deletePoint(m_selected);
        return;
    }
    QWidget::keyPressEvent(event);
}

// =============================================================================
// KurvenFenster
// =============================================================================

CurveWindow::CurveWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("composerCurveEditor"));
    setWindowTitle(tr("Curve Editor"));
    setupUI();
    resize(460, 420);
    showState(nullptr, {}, {}, false);
}

FormArt CurveWindow::art() const
{
    return m_part.art == PartKind::Segment ? FormArt::Piece : FormArt::Fade;
}

LevelShape* CurveWindow::form()
{
    return shapeOf(m_clip, m_part);
}

template <typename Tu>
void CurveWindow::changeValue(const QString& was, Tu tu)
{
    if (!m_hasValue || !m_editable) return;
    VisualClip fresh = m_clip;
    bakeLength(fresh);
    tu(fresh);
    Q_EMIT clipChanged(fresh, was);
}

void CurveWindow::setupUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("curveTitle"));
    root->addWidget(m_title);

    // --- Preset-Zeile
    auto* row = new QHBoxLayout();
    row->addWidget(new QLabel(tr("Preset:"), this));
    m_presets = new QComboBox(this);
    m_presets->setObjectName(QStringLiteral("curvePreset"));
    m_presets->setToolTip(tr("Curve presets of this kind — fades for a fade in or fade out, shapes "
                             "for a shape inside the clip. Choosing one replaces the curve; "
                             "duration, width and position stay.\n\n"
                             "A fade preset fits both ends: as a fade out it plays backwards."));
    row->addWidget(m_presets, 1);
    m_save = new QPushButton(tr("Save..."), this);
    m_save->setObjectName(QStringLiteral("curveSave"));
    m_save->setToolTip(tr("Save this curve as a preset of your own"));
    row->addWidget(m_save);
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setObjectName(QStringLiteral("curveDelete"));
    m_delete->setToolTip(tr("Delete the chosen preset — only your own; the built-in ones stay"));
    row->addWidget(m_delete);
    root->addLayout(row);

    // --- die Form
    m_canvas = new ShapeCanvas(this);
    m_canvas->setToolTip(
        tr("The curve, without time: left to right is the duration or width, bottom to top the "
           "level.\n\n"
           "Drag a point to move it\n"
           "Double-click the empty area — a new point\n"
           "Double-click a point, or Del — remove it\n"
           "Right-click — the shape of that segment (Bezier shows two handles)\n\n"
           "The curve is shown as it acts on the clip: a fade in rises from left to right, a "
           "fade out falls; a shape lowers the level and, flipped, raises it."));
    root->addWidget(m_canvas, 1);
    m_hint = new QLabel(tr("No curve selected.\n\nIn the Composer, with Edit on: double-click a "
                              "fade or a shape of a clip — or right-click the clip."),
                           this);
    m_hint->setObjectName(QStringLiteral("curveHint"));
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setWordWrap(true);
    root->addWidget(m_hint, 1);
    m_view = new QLabel(this);
    m_view->setObjectName(QStringLiteral("curveView"));
    m_view->setWordWrap(true);
    root->addWidget(m_view);

    // --- das Teil am Clip
    const auto timeField = [this](const char* name) {
        auto* field = new QDoubleSpinBox(this);
        field->setObjectName(QLatin1String(name));
        field->setDecimals(2);
        field->setSingleStep(0.1);
        field->setRange(0.0, 86400.0);
        field->setSuffix(tr(" s"));
        field->setKeyboardTracking(false);
        return field;
    };
    row = new QHBoxLayout();
    m_durationTitle = new QLabel(this);
    row->addWidget(m_durationTitle);
    m_duration = timeField("curveDuration");
    m_duration->setMinimum(0.05);
    row->addWidget(m_duration);
    m_now = new QLabel(this);
    m_now->setObjectName(QStringLiteral("curveNow"));
    m_now->setToolTip(tr("The clip is too short for its fades and shapes: those that touch are "
                           "squeezed. The value on the left is the one you set — it comes back "
                           "when the clip gets longer. Change it here and what you see now "
                           "becomes the set value."));
    row->addWidget(m_now);
    row->addSpacing(10);
    m_placementTitle = new QLabel(tr("Position:"), this);
    row->addWidget(m_placementTitle);
    m_placement = timeField("curvePosition");
    m_placement->setToolTip(tr("Where the middle of the shape lies, counted from the start of the "
                          "clip. When the clip changes its length, the shape keeps its share of it."));
    row->addWidget(m_placement);
    m_flipped = new QCheckBox(tr("Flipped"), this);
    m_flipped->setObjectName(QStringLiteral("curveFlipped"));
    m_flipped->setToolTip(tr("Off: the shape lowers the level, from the base level towards "
                             "nothing (a dip).\n"
                             "On: top and bottom swap — the shape raises the level, from the base "
                             "level towards full (a bump)."));
    row->addWidget(m_flipped);
    row->addStretch(1);
    root->addLayout(row);

    row = new QHBoxLayout();
    row->addWidget(new QLabel(tr("Base level of the clip:"), this));
    m_base = new QDoubleSpinBox(this);
    m_base->setObjectName(QStringLiteral("curveBase"));
    m_base->setDecimals(0);
    m_base->setRange(0.0, 100.0);
    m_base->setSingleStep(5.0);
    m_base->setSuffix(tr(" %"));
    m_base->setKeyboardTracking(false);
    m_base->setToolTip(tr("The level of the clip between its fades and shapes. Fades run from "
                           "nothing up to it; a shape lowers from it or, flipped, raises from it.\n\n"
                           "At 0 % the clip shows only inside its flipped shapes."));
    row->addWidget(m_base);
    row->addStretch(1);
    root->addLayout(row);

    connect(m_canvas, &ShapeCanvas::changed, this, [this](const LevelShape& newShape, const QString& was) {
        if (!m_hasValue) return;
        VisualClip fresh = m_clip;
        if (LevelShape* target = shapeOf(fresh, m_part)) *target = newShape;
        Q_EMIT clipChanged(fresh, was);
    });
    connect(m_duration, &QDoubleSpinBox::valueChanged, this, [this](double s) {
        const Part part = m_part;
        changeValue(part.art == PartKind::Segment ? tr("Change shape width") : tr("Change fade duration"),
                    [part, s](VisualClip& c) {
                        if (part.art == PartKind::In)
                            c.in.durationMs = millis(s);
                        else if (part.art == PartKind::Off)
                            c.out.durationMs = millis(s);
                        else
                            c.pieces[static_cast<std::size_t>(part.piece)].extentMs = millis(s);
                    });
    });
    connect(m_placement, &QDoubleSpinBox::valueChanged, this, [this](double s) {
        const Part part = m_part;
        if (part.art != PartKind::Segment) return;
        changeValue(tr("Move shape"), [part, s](VisualClip& c) {
            const double duration = std::max(1.0, static_cast<double>(c.durationMs()));
            c.pieces[static_cast<std::size_t>(part.piece)].placement = std::clamp(s * 1000.0 / duration, 0.0, 1.0);
        });
    });
    connect(m_flipped, &QCheckBox::clicked, this, [this](bool an) {
        if (!m_hasValue || !m_editable || m_part.art != PartKind::Segment) return;
        VisualClip fresh = m_clip;
        fresh.pieces[static_cast<std::size_t>(m_part.piece)].flipped = an;
        Q_EMIT clipChanged(fresh, tr("Flip shape"));
    });
    connect(m_base, &QDoubleSpinBox::valueChanged, this, [this](double percent) {
        if (!m_hasValue || !m_editable) return;
        VisualClip fresh = m_clip;
        fresh.baseLevel = std::clamp(percent / 100.0, 0.0, 1.0);
        Q_EMIT clipChanged(fresh, tr("Change base level"));
    });
    connect(m_presets, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        const QString name = m_presets->itemData(index).toString();
        if (name.isEmpty() || !loadPreset(name)) showPresets();  // zurueck auf das, was gilt
    });
    connect(m_save, &QPushButton::clicked, this, [this] {
        if (!m_hasValue) return;
        // der Name eines eigenen Presets als Vorschlag: so laesst es sich ueberschreiben
        const bool own = !m_presets->currentData(Qt::UserRole + 1).toBool();
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, tr("Save Curve Preset"), tr("Name:"), QLineEdit::Normal,
            own ? m_presets->currentData().toString() : QString(), &ok);
        if (!ok) return;
        if (!savePreset(name))
            QMessageBox::warning(this, tr("Save Curve Preset"),
                                 tr("The preset could not be saved. Use letters, digits, spaces, "
                                    "- and _ for the name."));
    });
    connect(m_delete, &QPushButton::clicked, this, [this] {
        const QString name = m_presets->currentData().toString();
        if (name.isEmpty()) return;
        if (QMessageBox::question(this, tr("Delete Curve Preset"),
                                  tr("Delete the preset \"%1\"?").arg(name)) == QMessageBox::Yes)
            (void)deletePreset(name);
    });
}

void CurveWindow::showState(const VisualClip* clip, Part part, const QString& name, bool editable)
{
    m_hasValue = clip != nullptr && hasPart(*clip, part);
    m_clip = clip != nullptr ? *clip : VisualClip{};
    m_part = part;
    m_editable = m_hasValue && editable;

    QString title = tr("No curve selected");
    if (m_hasValue)
    {
        const QString was = part.art == PartKind::In   ? tr("Fade in")
                            : part.art == PartKind::Off ? tr("Fade out")
                                                       : tr("Shape %1").arg(part.piece + 1);
        title = QStringLiteral("%1 — %2").arg(was, name);
        if (!m_editable) title += tr("  (Edit is off)");
    }
    m_title->setText(title);

    // Die Flaeche zeigt die Wirkung am Clip (Entscheid Patrik S96): eine
    // Ausblendung faellt, ein gekipptes Stueck hebt.
    const bool backward = m_hasValue && part.art == PartKind::Off;
    const bool flipped =
        m_hasValue && part.art == PartKind::Segment && m_clip.pieces[static_cast<std::size_t>(part.piece)].flipped;
    m_canvas->setView(backward, flipped);
    m_view->setText(backward ? tr("Shown as it plays: a fade out is the same curve as a fade in, "
                                        "backwards. Saved as a preset it fits both ends.")
                       : flipped   ? tr("Shown as it plays: flipped, the shape raises the level. "
                                        "Saved as a preset it is the same curve, unflipped.")
                                   : QString());
    m_view->setVisible(backward || flipped);

    m_canvas->setVisible(m_hasValue);
    m_hint->setVisible(!m_hasValue);
    if (m_hasValue) m_canvas->setForm(*form());
    m_canvas->setEditable(m_editable);
    m_presets->setEnabled(m_editable);
    m_save->setEnabled(m_hasValue);
    for (QWidget* w : {static_cast<QWidget*>(m_duration), static_cast<QWidget*>(m_placement),
                       static_cast<QWidget*>(m_flipped), static_cast<QWidget*>(m_base)})
        w->setEnabled(m_editable);
    showValues();
    showPresets();
}

void CurveWindow::showValues()
{
    const bool piece = m_hasValue && m_part.art == PartKind::Segment;
    m_durationTitle->setText(piece ? tr("Width:") : tr("Duration:"));
    m_placementTitle->setVisible(piece);
    m_placement->setVisible(piece);
    m_flipped->setVisible(piece);

    const QSignalBlocker blockDuration(m_duration);
    const QSignalBlocker blockPlacement(m_placement);
    const QSignalBlocker blockBase(m_base);
    m_base->setValue(m_clip.baseLevel * 100.0);
    if (!m_hasValue)
    {
        m_duration->setValue(m_duration->minimum());
        m_now->clear();
        return;
    }
    const std::int64_t configured =
        m_part.art == PartKind::In   ? m_clip.in.durationMs
        : m_part.art == PartKind::Off ? m_clip.out.durationMs
                                     : m_clip.pieces[static_cast<std::size_t>(m_part.piece)].extentMs;
    m_duration->setValue(seconds(configured));
    // beide Zahlen, wenn das Teil gestaucht ist (Entscheid Patrik S96)
    const Area range = rangeOf(m_clip, m_part);
    m_now->setText(range.compressed ? tr("(now %1 s)").arg(seconds(range.extentMs()), 0, 'f', 2)
                                       : QString());
    if (piece)
    {
        const ClipSegment& s = m_clip.pieces[static_cast<std::size_t>(m_part.piece)];
        m_placement->setMaximum(std::max(0.0, seconds(m_clip.durationMs())));
        m_placement->setValue(s.placement * seconds(m_clip.durationMs()));
        m_flipped->setChecked(s.flipped);
    }
}

void CurveWindow::showPresets()
{
    const QSignalBlocker rest(m_presets);
    m_presets->clear();
    m_presets->addItem(tr("(custom)"), QString());
    int sameEntry = 0;
    if (m_hasValue)
    {
        const LevelShape* now = form();
        for (const formpresets::Entry& e : formpresets::list(art()))
        {
            m_presets->addItem(e.name, e.name);
            m_presets->setItemData(m_presets->count() - 1, e.bundled, Qt::UserRole + 1);
            LevelShape f;
            if (sameEntry == 0 && formpresets::load(e.filePath, art(), f) && same(f, *now))
                sameEntry = m_presets->count() - 1;
        }
    }
    m_presets->setCurrentIndex(sameEntry);
    // loeschen laesst sich nur ein eigenes
    m_delete->setEnabled(sameEntry > 0 && !m_presets->itemData(sameEntry, Qt::UserRole + 1).toBool());
}

bool CurveWindow::loadPreset(const QString& name)
{
    if (!m_hasValue || !m_editable) return false;
    const formpresets::Entry e = formpresets::find(art(), name);
    LevelShape loaded;
    if (e.filePath.isEmpty() || !formpresets::load(e.filePath, art(), loaded)) return false;
    VisualClip fresh = m_clip;
    *shapeOf(fresh, m_part) = loaded;
    Q_EMIT clipChanged(fresh, tr("Load curve preset"));
    return true;
}

bool CurveWindow::savePreset(const QString& name)
{
    if (!m_hasValue) return false;
    const bool ok = formpresets::save(name, *form());
    showPresets();
    return ok;
}

bool CurveWindow::deletePreset(const QString& name)
{
    const bool ok = formpresets::deleteEntry(art(), formpresets::find(art(), name));
    showPresets();
    return ok;
}

}  // namespace lumi::composer
