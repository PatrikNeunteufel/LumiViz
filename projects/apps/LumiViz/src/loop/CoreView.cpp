/**
 * @file CoreView.cpp
 * @brief Loop: view and edit a core layer in the creator (FU3 a, stage 34d; UF12 a, stage 31g)
 */

#include "loop/CoreView.hpp"

#include "InstrumentModels/Cores.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/Soundboard.hpp"
#include "loop/CoreCurveEditor.hpp"
#include "loop/BodyBuildPlan.hpp"
#include "core/Language.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFont>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <variant>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

const core_models::CoreType* typeOf(const Layer& layer)
{
    return isCoreLayer(layer) ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
}

QString qs(const std::string& text)
{
    return QString::fromStdString(text);
}

/// A number in short form: three significant digits, without an exponent between 0.001 and 99 999.
QString numberText(double value)
{
    const double magnitude = std::abs(value);
    if (magnitude != 0.0 && (magnitude < 1e-3 || magnitude >= 1e5)) return QString::number(value, 'g', 3);
    if (magnitude >= 1000.0) return QString::number(value, 'f', 0);  // 9600, not 9599.69 and not 9.6e+03
    return QString::number(value, 'g', 3);
}

QString withUnit(const QString& value, const std::string& unit)
{
    return unit.empty() ? value : value + QLatin1Char(' ') + qs(unit);
}

/// The colour of a mark of the evidence level: measured green, source blue, calculation gray, open amber.
QColor evidenceColor(core_models::EvidenceLevel b, const QPalette& colors)
{
    const bool dark = colors.color(QPalette::Window).lightness() < 128;
    switch (b)
    {
    case core_models::EvidenceLevel::Measured: return dark ? QColor(110, 200, 120) : QColor(30, 130, 50);
    case core_models::EvidenceLevel::Source: return dark ? QColor(120, 170, 240) : QColor(30, 90, 190);
    case core_models::EvidenceLevel::Calculation: return colors.color(QPalette::PlaceholderText);
    case core_models::EvidenceLevel::Open: return dark ? QColor(240, 180, 80) : QColor(170, 100, 0);
    }
    return colors.color(QPalette::WindowText);
}

/// Clear a layout: delete its widgets and those of nested layouts.
void clear(QLayout* layout)
{
    while (QLayoutItem* part = layout->takeAt(0))
    {
        if (QLayout* inner = part->layout()) clear(inner);
        delete part->widget();
        delete part;
    }
}

/// The value of a control as text (34m-10h-4): a share 0 … 1 in percent, times in ms, otherwise with the unit from the
/// parameter table.
QString controlText(double value, const core_models::ParameterSpec& a)
{
    if (a.unit.empty() && a.from == 0.0 && a.to == 1.0) return QStringLiteral("%1 %").arg(std::lround(100.0 * value));
    if (a.unit.empty() && a.to <= 1.0) return QStringLiteral("%1 %").arg(numberText(std::round(1000.0 * value) / 10.0));  // e.g. of the string
    if (a.unit == "s") return QStringLiteral("%1 ms").arg(std::lround(1000.0 * value));
    if (a.unit == "kg") return withUnit(numberText(1000.0 * value), "g");
    return withUnit(numberText(value), a.unit);
}

/// The position of a value on its control and back, on the scale of the parameter table.
int positionOf(double value, const core_models::ParameterSpec& a)
{
    const double w = std::clamp(value, a.from, a.to);
    const double u = a.scale == core_models::Scale::Logarithmic && a.from > 0.0 ? std::log(w / a.from) / std::log(a.to / a.from) : (w - a.from) / (a.to - a.from);
    return static_cast<int>(std::lround(u * CoreView::kSliderSteps));
}

double valueAtPosition(int position, const core_models::ParameterSpec& a)
{
    const double u = static_cast<double>(position) / CoreView::kSliderSteps;
    const double w = a.scale == core_models::Scale::Logarithmic && a.from > 0.0 ? a.from * std::pow(a.to / a.from, u) : a.from + u * (a.to - a.from);
    // to three significant digits, as it is displayed
    return std::clamp(QString::number(w, 'g', 3).toDouble(), a.from, a.to);
}

double numberOf(const core_models::Value* w, double fallback)
{
    const auto* d = w != nullptr ? std::get_if<double>(w) : nullptr;
    return d != nullptr ? *d : fallback;
}

bool hasAdjustable(const core_models::ParameterTable& table, const std::string& group)
{
    return std::any_of(table.values.begin(), table.values.end(), [&](const core_models::ParameterSpec& a) { return a.adjustable && a.group == group; });
}

QString keyText(int note)
{
    return QStringLiteral("%1 (%2)").arg(toneName(note)).arg(note);
}

/// A number field for a key: "F6 (89)", the number is what is typed.
class KeyNumber final : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;

protected:
    QString textFromValue(int value) const override { return keyText(value); }
    int valueFromText(const QString& text) const override
    {
        const qsizetype bracket = text.indexOf(QLatin1Char('('));
        return (bracket < 0 ? text : text.mid(bracket + 1).chopped(text.endsWith(QLatin1Char(')')) ? 1 : 0)).trimmed().toInt();
    }
    QValidator::State validate(QString& /*text*/, int& /*position*/) const override { return QValidator::Acceptable; }
};

/// Is this value set by a human? Not the tuned ones and the reference (both are set by *Retune*).
bool settableByHand(const core_models::ParameterTable& table, const core_models::ParameterSpec& a)
{
    return !a.tuned && a.name != table.referenceValue && (a.adjustable || !table.onlyAdjustable);
}

/// Does it already carry the set-by-hand key?
bool isByHand(const core_models::CoreType& type, const core_models::Values& values, const core_models::ParameterSpec& a)
{
    const auto carries = [](const std::vector<std::string>& q) { return std::find(q.begin(), q.end(), CoreView::kByHand) != q.end(); };
    const core_models::Value* w = values.find(a.name);
    if (w == nullptr) return false;
    if (const auto* k = std::get_if<core_models::Curve>(w)) return carries(k->sources);
    if (a.adjustable) return *w != core_models::defaultOf(type, values, a);  // XB2 a: measured at the default
    const std::vector<std::string>* q = values.sourcesOf(a.name);
    return q != nullptr && carries(*q);
}

/// A field of an entry as a cell of the table: switches a check box, a choice a list, numbers as text; what cannot be
/// written this way (a curve, a list inside the entry) only as a short form.
void setCell(QTableWidget& table, int row, int column, const core_models::Value& value, const core_models::ParameterSpec& field)
{
    auto* cell = new QTableWidgetItem;
    table.setItem(row, column, cell);
    if (const auto* d = std::get_if<double>(&value))
        cell->setText(QString::number(*d, 'g', 12));
    else if (const auto* g = std::get_if<std::int64_t>(&value))
        cell->setText(QString::number(*g));
    else if (const auto* b = std::get_if<bool>(&value))
    {
        cell->setFlags((cell->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
        cell->setCheckState(*b ? Qt::Checked : Qt::Unchecked);
    }
    else if (const auto* t = std::get_if<std::string>(&value))
    {
        auto* choice = new QComboBox(&table);
        for (const std::string& w : field.choices) choice->addItem(trTable(w), qs(w));
        choice->setCurrentIndex(choice->findData(qs(*t)));
        table.setCellWidget(row, column, choice);
    }
    else
    {
        const auto* l = std::get_if<core_models::List>(&value);
        cell->setText(l != nullptr ? CoreView::tr("%1 entries").arg(l->entries.size()) : CoreView::tr("curve"));
        cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
    }
}

/// The cell back into the value (`value` carries the old one and its kind); what is not a number leaves it as it is. A
/// number is brought within the limits of the field — unchanged text leaves it bit for bit.
void readCell(const QTableWidget& table, int row, int column, core_models::Value& value, const core_models::ParameterSpec& field)
{
    const QTableWidgetItem* cell = table.item(row, column);
    if (cell == nullptr) return;
    bool ok = false;
    const double number = QString(cell->text()).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    ok = ok && std::isfinite(number);
    if (auto* d = std::get_if<double>(&value))
    {
        if (ok && cell->text() != QString::number(*d, 'g', 12)) *d = std::clamp(number, field.from, field.to);
    }
    else if (auto* g = std::get_if<std::int64_t>(&value))
    {
        if (ok) *g = std::llround(std::clamp(number, field.from, field.to));
    }
    else if (auto* b = std::get_if<bool>(&value))
        *b = cell->checkState() == Qt::Checked;
    else if (auto* t = std::get_if<std::string>(&value))
    {
        if (const auto* choice = qobject_cast<const QComboBox*>(table.cellWidget(row, column)); choice != nullptr && choice->currentIndex() >= 0)
            *t = choice->currentData().toString().toStdString();
    }
}

constexpr const char* kCurveName = "kernKurve";  ///< Property of the parts of a row with a curve: its name

}  // namespace

// =============================================================================
// CoreCurveImage
// =============================================================================

CoreCurveImage::CoreCurveImage(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(90, 18);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void CoreCurveImage::set(const core_models::Curve& curve, core_models::Scale scale, int noteMin, int noteMax)
{
    m_values.clear();
    m_own.clear();
    for (int note = noteMin; note <= noteMax; ++note)
    {
        m_values.push_back(core_models::valueAtNote(curve, note, scale));
        if (std::any_of(curve.deviations.begin(), curve.deviations.end(), [note](const core_models::NoteValue& a) { return a.note == note; }))
            m_own.push_back(note - noteMin);
    }
    update();
}

void CoreCurveImage::setSelected(bool on)
{
    if (on == m_selected) return;
    m_selected = on;
    update();
}

void CoreCurveImage::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    if (m_selected)
    {
        QColor reason = palette().color(QPalette::Highlight);
        reason.setAlpha(50);
        p.fillRect(rect(), reason);
    }
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF field = QRectF(rect()).adjusted(1.5, 2.5, -1.5, -2.5);
    p.setPen(QPen(palette().color(QPalette::Mid), 1.0));
    p.drawLine(field.bottomLeft(), field.bottomRight());
    if (m_values.size() < 2) return;
    const auto [tiny, large] = std::minmax_element(m_values.begin(), m_values.end());
    const double span = *large - *tiny;
    const auto point = [&](std::size_t i) {
        const double x = field.left() + field.width() * static_cast<double>(i) / static_cast<double>(m_values.size() - 1);
        const double share = span > 0.0 ? (m_values[i] - *tiny) / span : 0.5;
        return QPointF(x, field.bottom() - share * field.height());
    };
    QPainterPath path(point(0));
    for (std::size_t i = 1; i < m_values.size(); ++i) path.lineTo(point(i));
    p.setPen(QPen(palette().color(QPalette::Highlight), 1.4));
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(palette().color(QPalette::WindowText));
    for (const int i : m_own) p.drawEllipse(point(static_cast<std::size_t>(i)), 2.0, 2.0);
}

// =============================================================================
// CoreView
// =============================================================================

CoreView::CoreView(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorCoreView"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* headerRow = new QHBoxLayout;
    m_headPitch = new QLabel(this);
    m_headPitch->setObjectName(QStringLiteral("creatorCoreTitle"));
    QFont bold = m_headPitch->font();
    bold.setBold(true);
    m_headPitch->setFont(bold);
    m_unmeasured = new QLabel(tr("Unmeasured"), this);
    m_unmeasured->setObjectName(QStringLiteral("creatorCoreUnmeasured"));
    m_unmeasured->setToolTip(tr("At least one value that shapes the sound has not been measured on a recording yet — "
                                "it comes from a source, a calculation, or is open"));
    m_unmeasured->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); border-radius: 3px; padding: 0 4px; }"));
    headerRow->addWidget(m_headPitch);
    headerRow->addWidget(m_unmeasured);
    headerRow->addStretch(1);
    outer->addLayout(headerRow);
    m_subtitle = new QLabel(this);
    m_subtitle->setObjectName(QStringLiteral("creatorCoreInfo"));
    m_subtitle->setEnabled(false);
    m_subtitle->setWordWrap(true);
    outer->addWidget(m_subtitle);
    m_hint = new QLabel(tr("Click a curve to edit it. A value you change is marked \"Set by you\""), this);
    m_hint->setObjectName(QStringLiteral("creatorCoreHint"));
    m_hint->setEnabled(false);
    m_hint->setWordWrap(true);
    outer->addWidget(m_hint);
    // §6a 6: if tuned values no longer fit, what has changed, and Retune
    m_tuningRow = new QWidget(this);
    auto* tuningLayout = new QHBoxLayout(m_tuningRow);
    tuningLayout->setContentsMargins(0, 0, 0, 0);
    m_tuningText = new QLabel(m_tuningRow);
    m_tuningText->setObjectName(QStringLiteral("creatorCoreTuned"));
    m_tuningText->setWordWrap(true);
    m_tuningButton = new QPushButton(tr("Retune"), m_tuningRow);
    m_tuningButton->setObjectName(QStringLiteral("creatorCoreRetune"));
    m_tuningButton->setToolTip(tr("Calculate the tuned values and the output reference again from the values as they are now.\n"
                                "Runs in the background: seconds for a bar, minutes for a reed, a brass or a bowed instrument,\n"
                                "up to more than an hour for a plucked instrument"));
    connect(m_tuningButton, &QPushButton::clicked, this, [this] {
        if (m_isTuning)
            Q_EMIT tuningCancelRequested();
        else
            Q_EMIT tuningRequested();
    });
    tuningLayout->addWidget(m_tuningText, 1);
    tuningLayout->addWidget(m_tuningButton);
    m_tuningRow->setVisible(false);
    outer->addWidget(m_tuningRow);

    m_content = new QWidget;
    m_content->setObjectName(QStringLiteral("creatorCoreValues"));
    m_grid = new QGridLayout(m_content);
    m_grid->setContentsMargins(0, 0, 6, 0);
    m_grid->setColumnStretch(1, 1);
    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setObjectName(QStringLiteral("creatorCoreScroll"));
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setWidget(m_content);
    m_scrollArea->viewport()->setAutoFillBackground(false);
    m_content->setAutoFillBackground(false);
    outer->addWidget(m_scrollArea, 1);

    // --- the curve editor (§6a 5): one curve, the selected one
    m_curveField = new QWidget(this);
    m_curveField->setObjectName(QStringLiteral("creatorCoreCurveField"));
    auto* field = new QVBoxLayout(m_curveField);
    field->setContentsMargins(0, 0, 0, 0);
    auto* titleRow = new QHBoxLayout;
    m_curveTitle = new QLabel(m_curveField);
    m_curveTitle->setObjectName(QStringLiteral("creatorCoreCurveTitle"));
    m_curveTitle->setFont(bold);
    m_curveReset = new QPushButton(tr("Reset curve"), m_curveField);
    m_curveReset->setObjectName(QStringLiteral("creatorCoreCurveReset"));
    m_curveReset->setToolTip(tr("Back to the curve as the instrument was opened or last saved"));
    titleRow->addWidget(m_curveTitle, 1);
    titleRow->addWidget(m_curveReset);
    field->addLayout(titleRow);
    m_editor = new CoreCurveEditor(m_curveField);
    field->addWidget(m_editor, 1);
    m_curveHelp = new QLabel(m_curveField);
    m_curveHelp->setObjectName(QStringLiteral("creatorCoreCurveHint"));
    m_curveHelp->setEnabled(false);
    m_curveHelp->setWordWrap(true);
    field->addWidget(m_curveHelp);
    m_curveOrigin = new QLabel(m_curveField);
    m_curveOrigin->setObjectName(QStringLiteral("creatorCoreCurveOrigin"));
    m_curveOrigin->setWordWrap(true);
    m_curveOrigin->setTextInteractionFlags(Qt::TextSelectableByMouse);
    field->addWidget(m_curveOrigin);
    m_curveField->setVisible(false);
    outer->addWidget(m_curveField);
    connect(m_editor, &CoreCurveEditor::curveChanged, this, [this](const core_models::Curve& curve) {
        if (!m_curve.isEmpty()) Q_EMIT valueChanged(QString(m_curve), core_models::Value(curve));
    });
    connect(m_curveReset, &QPushButton::clicked, this, [this] {
        const core_models::CoreType* type = typeOf(m_layer);
        const core_models::ParameterSpec* a = type != nullptr ? core_models::findSpec(type->table, m_curve.toStdString()) : nullptr;
        if (a == nullptr) return;
        if (const core_models::Value* w = valueInTemplate(*a)) Q_EMIT valueChanged(QString(m_curve), core_models::Value(*w));
    });
}

QString CoreView::coreTitle(const Layer& layer)
{
    if (const core_models::CoreType* type = typeOf(layer)) return trTable(type->table.title);
    return layer.coreName;
}

QString CoreView::evidenceLevelTitle(core_models::EvidenceLevel evidenceLevel)
{
    switch (evidenceLevel)
    {
    case core_models::EvidenceLevel::Measured: return tr("Measured");
    case core_models::EvidenceLevel::Source: return tr("Source");
    case core_models::EvidenceLevel::Calculation: return tr("Computed");
    case core_models::EvidenceLevel::Open: return tr("Open");
    }
    return tr("Open");
}

bool CoreView::isUnmeasured(const Layer& layer)
{
    const core_models::CoreType* type = typeOf(layer);
    return type != nullptr && core_models::isUnmeasured(type->table, layer.coreValues);
}

QString CoreView::header() const
{
    return m_headPitch->text();
}

QString CoreView::subtitle() const
{
    return m_subtitle->text();
}

bool CoreView::unmeasuredMarker() const
{
    return !m_unmeasured->isHidden();
}

void CoreView::setMarkerHere(bool on)
{
    m_markerHere = on;
    build();
}

void CoreView::setGroupClosed(const QString& group, bool closed)
{
    if (closed)
        m_closed.insert(group);
    else
        m_closed.remove(group);
    build();
}

QSlider* CoreView::sliderOf(const QString& name) const
{
    return m_controlValues.value(name).slider;
}

bool CoreView::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Wheel && !object->property(kCurveName).isValid())
    {
        event->ignore();  // passed on to the area that scrolls
        return true;
    }
    if (event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
    {
        if (const QVariant name = object->property(kCurveName); name.isValid())
        {
            if (static_cast<QMouseEvent*>(event)->modifiers() & Qt::ControlModifier)
                compareCurve(name.toString());
            else
                selectCurve(name.toString());
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

void CoreView::selectCurve(const QString& name)
{
    m_curve = name;
    if (m_comparison == name) m_comparison.clear();
    for (auto it = m_controlValues.cbegin(); it != m_controlValues.cend(); ++it)
        if (it->image != nullptr) it->image->setSelected(it.key() == m_curve);
    showCurve();
}

void CoreView::compareCurve(const QString& name)
{
    m_comparison = name == m_comparison || name == m_curve ? QString() : name;
    showCurve();
}

bool CoreView::curveOpen() const
{
    return m_part == Part::Core && typeOf(m_layer) != nullptr;
}

void CoreView::setTemplate(std::optional<Layer> templateValue)
{
    m_template = std::move(templateValue);
}

const core_models::Value* CoreView::valueInTemplate(const core_models::ParameterSpec& spec) const
{
    if (m_template && m_template->coreName == m_layer.coreName)
        if (const core_models::Value* w = m_template->coreValues.find(spec.name)) return w;
    return &spec.defaultValue;
}

void CoreView::setByHand(Layer& layer, const QString& name, core_models::Value value, const Layer* templateValue)
{
    const core_models::CoreType* type = typeOf(layer);
    const std::string key = name.toStdString();
    const core_models::ParameterSpec* a = type != nullptr ? core_models::findSpec(type->table, key) : nullptr;
    if (a == nullptr) return;
    // a key range stays the right way round: one end does not push the other, it stops before it
    if (auto* g = std::get_if<std::int64_t>(&value))
    {
        const auto otherOne = [&](const std::string& n) { return std::get_if<std::int64_t>(layer.coreValues.find(n)); };
        if (key == type->table.keyRangeFrom)
            if (const auto* to = otherOne(type->table.keyRangeTo)) *g = std::min(*g, *to);
        if (key == type->table.keyRangeTo)
            if (const auto* from = otherOne(type->table.keyRangeFrom)) *g = std::max(*g, *from);
    }
    const core_models::Value* old = templateValue != nullptr && templateValue->coreName == layer.coreName ? templateValue->coreValues.find(key) : nullptr;
    if (old != nullptr && *old == value)
    {
        // as in the preset again: including its evidence
        layer.coreValues.set(key, *old);
        if (const std::vector<std::string>* q = templateValue->coreValues.sourcesOf(key)) layer.coreValues.setSources(key, *q);
        return;
    }
    if (auto* k = std::get_if<core_models::Curve>(&value))
    {
        k->evidenceLevel = core_models::EvidenceLevel::Open;
        k->origin = "set by hand in the Instrument Creator";
        k->sources = {kByHand};
        layer.coreValues.set(key, std::move(value));
        return;
    }
    layer.coreValues.set(key, std::move(value));
    if (!a->adjustable) layer.coreValues.setSources(key, {kByHand});
}

void CoreView::setTuning(bool running, const QString& message)
{
    m_isTuning = running;
    m_tuningMessage = message;
    showTuning();
}

QString CoreView::tuningHint() const
{
    return m_tuningRow->isHidden() ? QString() : m_tuningText->text();
}

void CoreView::showTuning()
{
    const core_models::CoreType* type = typeOf(m_layer);
    // with the body only where the core is tuned with it (36-8g)
    if (type == nullptr || (m_part == Part::Body && !type->setBody))
    {
        m_tuningRow->setVisible(false);
        return;
    }
    QStringList stale;
    for (const std::string& n : core_models::staleTunedValues(type->table, m_layer.coreValues))
        if (const core_models::ParameterSpec* a = core_models::findSpec(type->table, n)) stale << trTable(a->title);
    QString text = m_tuningMessage;
    if (m_isTuning)
    {
        if (text.isEmpty()) text = tr("Retuning in the background — closing the window cancels it");
    }
    else if (!stale.isEmpty())
    {
        QStringList changed;
        for (const core_models::ParameterSpec& a : type->table.values)
        {
            if (a.tuned || !a.inFingerprint || a.name == type->table.referenceValue) continue;
            const core_models::Value* w = m_layer.coreValues.find(a.name);
            const core_models::Value* v = valueInTemplate(a);
            if (w != nullptr && v != nullptr && *w != *v) changed << trTable(a.title);
        }
        text = changed.isEmpty() ? tr("The tuned values no longer fit: %1").arg(stale.join(QStringLiteral(", ")))
                                   : tr("%1 changed — the tuned values no longer fit: %2").arg(changed.join(QStringLiteral(", ")), stale.join(QStringLiteral(", ")));
        if (!m_tuningMessage.isEmpty()) text = m_tuningMessage + QLatin1Char('\n') + text;
    }
    m_tuningText->setText(text);
    m_tuningButton->setVisible(m_isTuning || !stale.isEmpty());
    m_tuningButton->setText(m_isTuning ? tr("Cancel") : tr("Retune"));
    m_tuningButton->setEnabled(!m_isTuning || m_tuningMessage.isEmpty());
    m_tuningRow->setVisible(!text.isEmpty());
}

void CoreView::editList(const core_models::ParameterSpec& spec)
{
    const core_models::Value* w = m_layer.coreValues.find(spec.name);
    const auto* list = w != nullptr ? std::get_if<core_models::List>(w) : nullptr;
    if (list == nullptr) return;
    core_models::List fresh = *list;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("creatorCoreListDialog"));
    dialog.setWindowTitle(tr("Edit %1").arg(trTable(spec.title)));
    auto* boxLayout = new QVBoxLayout(&dialog);
    auto* table = new QTableWidget(&dialog);
    table->setObjectName(QStringLiteral("creatorCoreListTable"));
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    const int columns = static_cast<int>(spec.fields.size());
    table->setColumnCount(columns);
    for (int s = 0; s < columns; ++s)
    {
        const core_models::ParameterSpec& field = spec.fields[static_cast<std::size_t>(s)];
        auto* header = new QTableWidgetItem(field.unit.empty() ? trTable(field.title) : QStringLiteral("%1 (%2)").arg(trTable(field.title), qs(field.unit)));
        if (field.kind == core_models::ValueKind::Number || field.kind == core_models::ValueKind::Integer)
            header->setToolTip(tr("%1 to %2").arg(numberText(field.from), numberText(field.to)));
        table->setHorizontalHeaderItem(s, header);
    }
    const auto fill = [&] {
        table->setRowCount(0);
        table->setRowCount(static_cast<int>(fresh.entries.size()));
        for (int z = 0; z < table->rowCount(); ++z)
            for (int s = 0; s < columns; ++s)
                if (const core_models::ParameterSpec& field = spec.fields[static_cast<std::size_t>(s)]; const core_models::Value* v = fresh.entries[static_cast<std::size_t>(z)].find(field.name))
                    setCell(*table, z, s, *v, field);
    };
    const auto read = [&] {
        for (int z = 0; z < table->rowCount(); ++z)
            for (int s = 0; s < columns; ++s)
                if (const core_models::ParameterSpec& field = spec.fields[static_cast<std::size_t>(s)]; core_models::Value* v = fresh.entries[static_cast<std::size_t>(z)].find(field.name))
                    readCell(*table, z, s, *v, field);
    };
    fill();
    boxLayout->addWidget(table, 1);

    auto* series = new QHBoxLayout;
    auto* add = new QPushButton(tr("Add"), &dialog);
    add->setObjectName(QStringLiteral("creatorCoreListAdd"));
    add->setToolTip(tr("A copy of the selected entry, behind it"));
    auto* path = new QPushButton(tr("Remove"), &dialog);
    path->setObjectName(QStringLiteral("creatorCoreListRemove"));
    const auto buttons = [&] {
        add->setEnabled(fresh.entries.size() < spec.entriesMax);
        path->setEnabled(fresh.entries.size() > spec.entriesMin);
    };
    const auto selected = [&] { return table->currentRow() >= 0 ? table->currentRow() : table->rowCount() - 1; };
    connect(add, &QPushButton::clicked, &dialog, [&] {
        read();
        const int z = selected();
        core_models::Values entry;
        if (z >= 0)
            entry = fresh.entries[static_cast<std::size_t>(z)];
        else
            for (const core_models::ParameterSpec& field : spec.fields) entry.set(field.name, field.defaultValue);
        fresh.entries.insert(fresh.entries.begin() + (z + 1), std::move(entry));
        fill();
        table->setCurrentCell(z + 1, 0);
        buttons();
    });
    connect(path, &QPushButton::clicked, &dialog, [&] {
        const int z = selected();
        if (z < 0) return;
        read();
        fresh.entries.erase(fresh.entries.begin() + z);
        fill();
        buttons();
    });
    buttons();
    series->addWidget(add);
    series->addWidget(path);
    series->addStretch(1);
    auto* done = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(done, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(done, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    series->addWidget(done);
    boxLayout->addLayout(series);
    table->resizeColumnsToContents();
    dialog.resize(std::clamp(table->horizontalHeader()->length() + 80, 420, 1100), 360);

    if (lumi::ui::executeDialog(dialog) != QDialog::Accepted) return;
    read();
    if (!(fresh == *list)) Q_EMIT valueChanged(qs(spec.name), core_models::Value(std::move(fresh)));
}

void CoreView::showCurve()
{
    const core_models::CoreType* type = typeOf(m_layer);
    if (type == nullptr || m_part != Part::Core) return;
    const core_models::ParameterSpec* a = core_models::findSpec(type->table, m_curve.toStdString());
    const core_models::Value* w = a != nullptr ? m_layer.coreValues.find(a->name) : nullptr;
    const auto* k = w != nullptr ? std::get_if<core_models::Curve>(w) : nullptr;
    m_editor->setVisible(k != nullptr);
    m_curveReset->setVisible(k != nullptr);
    m_curveHelp->setVisible(k != nullptr);
    m_curveOrigin->setVisible(k != nullptr);
    if (k == nullptr)
    {
        m_curveTitle->setText(tr("One sound for the whole instrument"));
        return;
    }
    const bool free = settableByHand(type->table, *a);
    const auto [from, to] = core_models::keyRangeOf(type->table, m_layer.coreValues);
    m_curveTitle->setText(a->unit.empty() ? trTable(a->title) : QStringLiteral("%1 (%2)").arg(trTable(a->title), qs(a->unit)));
    m_editor->set(*k, CoreCurveEditor::Spec{qs(a->unit), a->from, a->to, a->scale, from, to, free});
    const core_models::ParameterSpec* second = m_comparison.isEmpty() ? nullptr : core_models::findSpec(type->table, m_comparison.toStdString());
    const core_models::Value* z = second != nullptr ? m_layer.coreValues.find(second->name) : nullptr;
    const auto* zk = z != nullptr ? std::get_if<core_models::Curve>(z) : nullptr;
    m_editor->setComparison(zk != nullptr ? *zk : core_models::Curve{}, second != nullptr ? second->scale : core_models::Scale::Linear,
                             second != nullptr ? trTable(second->title) : QString());
    m_curveHelp->setText(free ? tr("Drag a point · double-click adds one · right-click a key to give it its own value · Ctrl+click another curve to compare")
                                : tr("Tuned by the program — Retune calculates it from the other values · Ctrl+click another curve to compare"));
    const core_models::Value* v = valueInTemplate(*a);
    m_curveReset->setEnabled(free && v != nullptr && *v != *w && !std::get<core_models::Curve>(*v).points.empty());
    const QString evidence = evidenceLevelTitle(k->evidenceLevel);
    m_curveOrigin->setText(k->origin.empty() ? evidence : evidence + QStringLiteral(": ") + trTable(k->origin));
}

void CoreView::showValues()
{
    const core_models::CoreType* type = typeOf(m_layer);
    if (type == nullptr) return;
    const auto [noteMin, noteMax] = core_models::keyRangeOf(type->table, m_layer.coreValues);
    for (const core_models::ParameterSpec& a : type->table.values)
    {
        const auto place = m_controlValues.constFind(qs(a.name));
        if (place == m_controlValues.constEnd()) continue;
        const ControlValue& controlValue = *place;
        const core_models::Value* w = m_layer.coreValues.find(a.name);
        const std::string reason = a.adjustable && type->withoutEffect ? type->withoutEffect(m_layer.coreValues, a.name) : std::string();
        const bool own = isByHand(*type, m_layer.coreValues, a);
        QString text = tr("missing");
        core_models::EvidenceLevel evidence = a.evidenceLevel;
        QString origin = trTable(a.origin);
        if (a.adjustable)
        {
            const double value = numberOf(w, numberOf(&a.defaultValue, a.from));
            text = reason.empty() ? controlText(value, a) : trTable(reason);
            if (controlValue.slider != nullptr)
            {
                const QSignalBlocker rest(controlValue.slider);
                if (!controlValue.slider->isSliderDown()) controlValue.slider->setValue(positionOf(value, a));
                controlValue.slider->setEnabled(reason.empty());
                controlValue.value->setEnabled(reason.empty());
            }
        }
        else if (w != nullptr)
        {
            if (const auto* k = std::get_if<core_models::Curve>(w))
            {
                evidence = k->evidenceLevel;
                origin = trTable(k->origin);
                double tiny = 0.0;
                double large = 0.0;
                for (int note = noteMin; note <= noteMax; ++note)
                {
                    const double v = core_models::valueAtNote(*k, note, a.scale);
                    tiny = note == noteMin ? v : std::min(tiny, v);
                    large = note == noteMin ? v : std::max(large, v);
                }
                text = tiny == large ? withUnit(numberText(tiny), a.unit)
                                      : withUnit(QStringLiteral("%1 … %2").arg(numberText(tiny), numberText(large)), a.unit);
                if (!k->deviations.empty()) text += tr(" · %1 own").arg(k->deviations.size());
                if (controlValue.image != nullptr) controlValue.image->set(*k, a.scale, noteMin, noteMax);
            }
            else if (const auto* d = std::get_if<double>(w))
            {
                text = withUnit(numberText(*d), a.unit);
                if (controlValue.slider != nullptr && !controlValue.slider->isSliderDown())
                {
                    const QSignalBlocker rest(controlValue.slider);
                    controlValue.slider->setValue(positionOf(*d, a));
                }
            }
            else if (const auto* g = std::get_if<std::int64_t>(w))
            {
                text = a.unit == "MIDI" ? keyText(static_cast<int>(*g)) : withUnit(QString::number(*g), a.unit);
                if (controlValue.number != nullptr)
                {
                    const QSignalBlocker rest(controlValue.number);
                    controlValue.number->setValue(static_cast<int>(*g));
                }
            }
            else if (const auto* b = std::get_if<bool>(w))
            {
                text = *b ? tr("on") : tr("off");
                if (controlValue.checkBox != nullptr)
                {
                    const QSignalBlocker rest(controlValue.checkBox);
                    controlValue.checkBox->setChecked(*b);
                }
            }
            else if (const auto* t = std::get_if<std::string>(w))
            {
                text = trTable(*t);
                if (controlValue.choice != nullptr)
                {
                    const QSignalBlocker rest(controlValue.choice);
                    controlValue.choice->setCurrentIndex(controlValue.choice->findData(qs(*t)));
                }
            }
            else if (const auto* l = std::get_if<core_models::List>(w))
                text = tr("%1 entries").arg(l->entries.size());
        }
        const QString evidenceText = !reason.empty() ? QString() : own ? tr("Set by you") : evidenceLevelTitle(evidence);
        // the tooltip of a number set by hand still names where its default comes from
        const QString help = origin.isEmpty() ? evidenceLevelTitle(evidence) : evidenceLevelTitle(evidence) + QStringLiteral(": ") + origin;
        if (controlValue.value != nullptr) controlValue.value->setText(text);
        if (controlValue.marker != nullptr)
        {
            controlValue.marker->setText(evidenceText);
            QPalette colors = controlValue.marker->palette();
            colors.setColor(QPalette::WindowText, own ? palette().color(QPalette::WindowText) : evidenceColor(evidence, palette()));
            controlValue.marker->setPalette(colors);
            for (QLabel* part : {controlValue.name, controlValue.value, controlValue.marker})
                if (part != nullptr) part->setToolTip(help);
        }
        if (controlValue.row < m_rows.size())
            m_rows[controlValue.row] = QStringLiteral("%1 / %2: %3 [%4]").arg(trTable(a.group), trTable(a.title), text, evidenceText);
    }
}

void CoreView::showState(const Layer& layer, Part part)
{
    // the same core and the same box: build nothing anew, only update — a control may be reporting right now
    if (typeOf(layer) != nullptr && part == m_part && m_layer.coreName == layer.coreName &&
        (part == Part::Body ? m_bodySelection != nullptr : !m_controlValues.isEmpty()))
    {
        m_layer = layer;
        showHeader();
        if (part == Part::Body)
        {
            showBody();
            showTuning();
            return;
        }
        showValues();
        showCurve();
        showTuning();
        return;
    }
    if (m_layer.coreName != layer.coreName) m_tuningMessage.clear();
    // if the core has values to adjust, they are at the top, and the other groups are folded at first
    if (const core_models::CoreType* type = typeOf(layer); type != nullptr && !m_folded.contains(layer.coreName) &&
                                                    std::any_of(type->table.groups.begin(), type->table.groups.end(),
                                                                [&](const std::string& g) { return hasAdjustable(type->table, g); }))
    {
        m_folded.insert(layer.coreName);
        for (const std::string& g : type->table.groups)
            if (!hasAdjustable(type->table, g)) m_closed.insert(qs(g));
    }
    m_layer = layer;
    m_part = part;
    build();
}

void CoreView::showBody()
{
    const QString& link = m_layer.bodyRef;
    const std::shared_ptr<const SoundboardInSound> noiseFloor = link.isEmpty() ? nullptr : soundboardOf(link);
    QString value = tr("none — the force at the bridge, both sides alike");
    if (!link.isEmpty()) value = noiseFloor ? link : tr("%1 (not found)").arg(link);
    m_rows = QStringList{QStringLiteral("Body: %1").arg(value)};
    if (m_bodySelection == nullptr) return;
    const QSignalBlocker rest(m_bodySelection);
    int slot = m_bodySelection->findData(link);
    if (slot < 0)
    {
        m_bodySelection->addItem(noiseFloor ? link : value, link);
        slot = m_bodySelection->count() - 1;
    }
    m_bodySelection->setCurrentIndex(slot);
    if (noiseFloor == nullptr)
    {
        m_bodyPlaces->setText(tr("—"));
        return;
    }
    const std::vector<std::string>& places = noiseFloor->body.listeningPoints;
    const auto place = [&places](int i) { return i >= 0 && i < static_cast<int>(places.size()) ? trTable(places[static_cast<std::size_t>(i)]) : QString(); };
    m_bodyPlaces->setText(noiseFloor->left == noiseFloor->right ? place(noiseFloor->left) : tr("%1 · %2").arg(place(noiseFloor->left), place(noiseFloor->right)));
}

void CoreView::showHeader()
{
    const core_models::CoreType* type = typeOf(m_layer);
    if (type == nullptr) return;
    const core_models::ParameterTable& table = type->table;
    // the mark is next to Type in the creator (§6a 2); here only where the view stands alone
    m_unmeasured->setVisible(m_markerHere && m_part == Part::Core && core_models::isUnmeasured(table, m_layer.coreValues));
    if (m_part == Part::Body)
    {
        // FU1 a: the body at the layer — the app convolves the force of the core with its response
        m_headPitch->setText(tr("Body"));
        m_subtitle->setText(tr("The resonance body the force of the core sounds through, heard at two places above it"));
        return;
    }
    m_headPitch->setText(tr("Core · %1").arg(trTable(table.title)));
    // KS1 a: the key range of the instrument where the core serves many (otherwise that of the parameter table)
    const auto [noteMin, noteMax] = core_models::keyRangeOf(table, m_layer.coreValues);
    // NT1 a (sketch S273): if the core names its keys, the number of playable ones, for the alphorn with the natural tones
    const std::vector<core_models::PlayableKey> playable = core_models::playableKeys(*type, m_layer.coreValues);
    const bool gaps = static_cast<int>(playable.size()) != noteMax - noteMin + 1;
    if (!gaps)
        m_subtitle->setText(tr("Core %1 · keys %2 to %3").arg(qs(table.core), keyText(noteMin), keyText(noteMax)));
    else if (!playable.empty() && playable.front().naturalTone > 0 && playable.back().naturalTone > 0)
        m_subtitle->setText(tr("Core %1 · natural tones %2–%3 on keys %4 to %5 · %6 playable keys")
                                  .arg(qs(table.core))
                                  .arg(playable.front().naturalTone)
                                  .arg(playable.back().naturalTone)
                                  .arg(keyText(noteMin), keyText(noteMax))
                                  .arg(static_cast<int>(playable.size())));
    else
        m_subtitle->setText(tr("Core %1 · keys %2 to %3 · %4 playable keys")
                                  .arg(qs(table.core), keyText(noteMin), keyText(noteMax))
                                  .arg(static_cast<int>(playable.size())));
}

void CoreView::build()
{
    // the grid layout from scratch: a parameter table has a few dozen rows (a row with a curve is a layout of its own)
    clear(m_grid);
    m_rows.clear();
    m_groupNames.clear();
    m_controlValues.clear();
    m_bodySelection = nullptr;
    m_bodyPlaces = nullptr;
    const core_models::CoreType* type = typeOf(m_layer);
    const Layer& s = m_layer;

    if (type == nullptr)
    {
        m_headPitch->setText(tr("Core · %1").arg(s.coreName));
        m_subtitle->setText(tr("This program does not know the core \"%1\"").arg(s.coreName));
        m_unmeasured->setVisible(false);
        m_hint->setVisible(false);
        m_tuningRow->setVisible(false);
        return;
    }
    const core_models::ParameterTable& table = type->table;
    showHeader();
    m_hint->setVisible(m_part == Part::Core);
    m_hint->setText(table.onlyAdjustable ? tr("Only the group at the top can be edited. A value you change is marked \"Set by you\"")
                                         : tr("Click a curve to edit it. A value you change is marked \"Set by you\""));
    // 34m-10h-4 (XB2 a): the groups to adjust first
    std::vector<std::string> groups = table.groups;
    std::stable_partition(groups.begin(), groups.end(), [&](const std::string& g) { return hasAdjustable(table, g); });

    if (m_part == Part::Body)
    {
        // UF12 a: the body from the list of bundled ones or "none"; the listening point belongs to it and is only named
        m_bodySelection = new QComboBox(m_content);
        m_bodySelection->setObjectName(QStringLiteral("creatorCoreBody"));
        m_bodySelection->setToolTip(tr("The bodies that come with the program. A key without a point on the bridge of the body plays without it"));
        m_bodySelection->installEventFilter(this);
        m_bodySelection->addItem(tr("none"), QString());
        for (const QString& file : QDir(bundledBodyFolder()).entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name))
        {
            const QString name = file.chopped(static_cast<qsizetype>(std::string_view(".lvinstbody").size()));
            m_bodySelection->addItem(name, QStringLiteral("lib:") + name);
        }
        m_bodyPlaces = new QLabel(m_content);
        m_bodyPlaces->setObjectName(QStringLiteral("creatorCoreBodyPlaces"));
        m_bodyPlaces->setToolTip(tr("Where the body is heard, left and right — part of the body, not a setting"));
        connect(m_bodySelection, &QComboBox::currentIndexChanged, this,
                [this](int slot) { Q_EMIT bodyChanged(m_bodySelection->itemData(slot).toString()); });
        m_grid->addWidget(new QLabel(tr("Body"), m_content), 0, 0);
        m_grid->addWidget(m_bodySelection, 0, 1);
        m_grid->addWidget(new QLabel(tr("Heard at"), m_content), 1, 0);
        m_grid->addWidget(m_bodyPlaces, 1, 1, 1, 2);
        m_grid->setRowStretch(2, 1);
        showBody();
        showTuning();
        return;
    }
    // there is always a curve in the editor: the selected one, otherwise the first that can be changed
    if (const core_models::ParameterSpec* a = core_models::findSpec(table, m_curve.toStdString()); a == nullptr || a->kind != core_models::ValueKind::Curve)
    {
        m_curve.clear();
        for (const core_models::ParameterSpec& w : table.values)
            if (w.kind == core_models::ValueKind::Curve && (m_curve.isEmpty() || (settableByHand(table, w) && !settableByHand(table, *core_models::findSpec(table, m_curve.toStdString())))))
                m_curve = qs(w.name);
    }

    int row = 0;
    for (const std::string& groupStd : groups)
    {
        const QString group = qs(groupStd);
        m_groupNames << group;
        const bool closed = m_closed.contains(group);
        auto* header = new QToolButton(m_content);
        header->setObjectName(QStringLiteral("creatorCoreGroup_") + group);
        header->setText(trTable(group));
        header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->setArrowType(closed ? Qt::RightArrow : Qt::DownArrow);
        header->setAutoRaise(true);
        header->setCursor(Qt::PointingHandCursor);
        header->setToolTip(tr("Click to fold or unfold this group"));
        QFont bold = header->font();
        bold.setBold(true);
        header->setFont(bold);
        // delayed: rebuilding deletes the button that is reporting right now
        connect(header, &QToolButton::clicked, this, [this, group] { setGroupClosed(group, !groupClosed(group)); }, Qt::QueuedConnection);
        m_grid->addWidget(header, row, 0, 1, 2, Qt::AlignLeft);
        if (hasAdjustable(table, groupStd) && !closed)
        {
            auto* defaults = new QPushButton(tr("Defaults"), m_content);
            defaults->setObjectName(QStringLiteral("creatorCoreDefaults"));
            defaults->setToolTip(tr("Set the values of this group back to those of the core"));
            connect(defaults, &QPushButton::clicked, this, [this, groupStd, type] {
                for (const core_models::ParameterSpec& a : type->table.values)
                    if (a.adjustable && a.group == groupStd) Q_EMIT valueChanged(qs(a.name), core_models::defaultOf(*type, m_layer.coreValues, a));
            });
            m_grid->addWidget(defaults, row, 2, Qt::AlignRight);
        }
        ++row;
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.group != groupStd) continue;
            // text, mark and state are set by `showValues`
            ControlValue controlValue;
            controlValue.row = m_rows.size();
            m_rows << QString();
            if (closed)
            {
                m_controlValues.insert(qs(a.name), controlValue);
                continue;
            }
            const std::string& name = a.name;
            controlValue.name = new QLabel(trTable(a.title), m_content);
            controlValue.value = new QLabel(m_content);
            controlValue.value->setObjectName(QStringLiteral("creatorCoreValue_") + qs(name));
            controlValue.marker = new QLabel(m_content);
            controlValue.marker->setObjectName(QStringLiteral("creatorCoreEvidence_") + qs(name));
            QWidget* part = nullptr;  // what can be operated
            if (a.kind == core_models::ValueKind::Curve)
            {
                controlValue.image = new CoreCurveImage(m_content);
                controlValue.image->setObjectName(QStringLiteral("creatorCoreCurve_") + qs(name));
                controlValue.image->setSelected(qs(name) == m_curve);
                for (QWidget* w : {static_cast<QWidget*>(controlValue.name), static_cast<QWidget*>(controlValue.image), static_cast<QWidget*>(controlValue.value)})
                {
                    w->setProperty(kCurveName, qs(name));
                    w->setCursor(Qt::PointingHandCursor);
                    w->installEventFilter(this);
                }
                part = controlValue.image;
            }
            else if (!settableByHand(table, a))
            {
                // text only: the reference of the output, tuned lists
            }
            else if (a.kind == core_models::ValueKind::List)
            {
                auto* button = new QPushButton(tr("Edit..."), m_content);
                button->setObjectName(QStringLiteral("creatorCoreList_") + qs(name));
                connect(button, &QPushButton::clicked, this, [this, spec = &a] { editList(*spec); });
                part = button;
            }
            else if (a.kind == core_models::ValueKind::Number)
            {
                controlValue.slider = new QSlider(Qt::Horizontal, m_content);
                controlValue.slider->setObjectName(QStringLiteral("creatorCoreSlider_") + qs(name));
                controlValue.slider->setRange(0, kSliderSteps);
                controlValue.slider->setPageStep(kSliderSteps / 20);
                controlValue.slider->setMinimumWidth(120);
                controlValue.slider->setToolTip(a.origin.empty() ? evidenceLevelTitle(a.evidenceLevel) : evidenceLevelTitle(a.evidenceLevel) + QStringLiteral(": ") + trTable(a.origin));
                // values that determine the sound recompute images and level: reported on release, the text runs along
                controlValue.slider->setTracking(a.adjustable);
                connect(controlValue.slider, &QSlider::sliderMoved, this, [this, spec = &a](int position) {
                    if (QLabel* text = m_controlValues.value(qs(spec->name)).value) text->setText(controlText(valueAtPosition(position, *spec), *spec));
                });
                connect(controlValue.slider, &QSlider::valueChanged, this,
                        [this, spec = &a](int position) { Q_EMIT valueChanged(qs(spec->name), core_models::Value(valueAtPosition(position, *spec))); });
                controlValue.value->setMinimumWidth(controlValue.value->fontMetrics().horizontalAdvance(QStringLiteral("0000 m/s²")));
                part = controlValue.slider;
            }
            else if (a.kind == core_models::ValueKind::Integer)
            {
                controlValue.number = a.unit == "MIDI" ? new KeyNumber(m_content) : new QSpinBox(m_content);
                controlValue.number->setObjectName(QStringLiteral("creatorCoreNumber_") + qs(name));
                controlValue.number->setRange(static_cast<int>(a.from), static_cast<int>(a.to));
                controlValue.number->setKeyboardTracking(false);
                if (a.unit != "MIDI" && !a.unit.empty()) controlValue.number->setSuffix(QLatin1Char(' ') + qs(a.unit));
                connect(controlValue.number, &QSpinBox::valueChanged, this, [this, spec = &a](int value) {
                    Q_EMIT valueChanged(qs(spec->name), core_models::Value(static_cast<std::int64_t>(value)));
                    showValues();  // if a key range stopped before its other end, the field would otherwise be off
                });
                part = controlValue.number;
            }
            else if (a.kind == core_models::ValueKind::Switch)
            {
                controlValue.checkBox = new QCheckBox(m_content);
                controlValue.checkBox->setObjectName(QStringLiteral("creatorCoreCheck_") + qs(name));
                connect(controlValue.checkBox, &QCheckBox::toggled, this, [this, spec = &a](bool on) { Q_EMIT valueChanged(qs(spec->name), core_models::Value(on)); });
                part = controlValue.checkBox;
            }
            else
            {
                controlValue.choice = new QComboBox(m_content);
                controlValue.choice->setObjectName(QStringLiteral("creatorCoreChoice_") + qs(name));
                for (const std::string& w : a.choices) controlValue.choice->addItem(trTable(w), qs(w));
                connect(controlValue.choice, &QComboBox::currentIndexChanged, this, [this, spec = &a](int slot) {
                    if (slot >= 0 && slot < static_cast<int>(spec->choices.size()))
                        Q_EMIT valueChanged(qs(spec->name), core_models::Value(spec->choices[static_cast<std::size_t>(slot)]));
                });
                part = controlValue.choice;
            }
            if (part != nullptr && controlValue.image == nullptr) part->installEventFilter(this);
            m_grid->addWidget(controlValue.name, row, 0);
            if (part != nullptr)
            {
                auto* column = new QHBoxLayout;
                // number field, check box and selection show their value themselves
                const bool names = controlValue.slider != nullptr || controlValue.image != nullptr || a.kind == core_models::ValueKind::List;
                column->addWidget(part, controlValue.slider != nullptr || controlValue.image != nullptr ? 1 : 0);
                column->addWidget(controlValue.value);
                if (!names)
                {
                    controlValue.value->setVisible(false);
                    column->addStretch(1);
                }
                m_grid->addLayout(column, row, 1);
            }
            else
                m_grid->addWidget(controlValue.value, row, 1);
            m_grid->addWidget(controlValue.marker, row, 2);
            m_controlValues.insert(qs(name), controlValue);
            ++row;
        }
    }
    m_grid->setRowStretch(row, 1);
    showValues();
    showCurve();
    showTuning();
}

}  // namespace lumi::loop
