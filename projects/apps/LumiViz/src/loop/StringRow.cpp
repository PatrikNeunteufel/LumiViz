/**
 * @file StringRow.cpp
 * @brief The Tuning row of the Instrument Creator (stage 23e)
 */
#include "loop/StringRow.hpp"

#include "loop/Instrument.hpp"  // toneName
#include "core/Language.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLayout>
#include <QSignalBlocker>
#include <QStandardItemModel>

#include <algorithm>
#include <cmath>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

/// A layout that places its parts side by side and wraps when the
/// width is not sufficient — the height follows the number of rows.
class FlowLayout : public QLayout
{
public:
    explicit FlowLayout(QWidget* parent) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override
    {
        while (QLayoutItem* part = takeAt(0)) delete part;
    }
    void addItem(QLayoutItem* part) override { m_parts.push_back(part); }
    [[nodiscard]] int count() const override { return static_cast<int>(m_parts.size()); }
    [[nodiscard]] QLayoutItem* itemAt(int slot) const override
    {
        return slot >= 0 && slot < count() ? m_parts[static_cast<std::size_t>(slot)] : nullptr;
    }
    QLayoutItem* takeAt(int slot) override
    {
        if (slot < 0 || slot >= count()) return nullptr;
        QLayoutItem* part = m_parts[static_cast<std::size_t>(slot)];
        m_parts.erase(m_parts.begin() + slot);
        return part;
    }
    [[nodiscard]] Qt::Orientations expandingDirections() const override { return {}; }
    [[nodiscard]] bool hasHeightForWidth() const override { return true; }
    [[nodiscard]] int heightForWidth(int width) const override { return place(QRect(0, 0, width, 0), false); }
    void setGeometry(const QRect& frame) override
    {
        QLayout::setGeometry(frame);
        place(frame, true);
    }
    [[nodiscard]] QSize sizeHint() const override { return minimumSize(); }
    [[nodiscard]] QSize minimumSize() const override
    {
        QSize size;
        for (const QLayoutItem* part : m_parts)
            if (!part->isEmpty()) size = size.expandedTo(part->minimumSize());
        return size;
    }

private:
    /// Place the parts in the frame (`isSetting`) or only compute the height.
    int place(const QRect& frame, bool isSetting) const
    {
        const int distance = spacing() >= 0 ? spacing() : 6;
        int x = frame.x();
        int y = frame.y();
        int rowHeight = 0;
        for (QLayoutItem* part : m_parts)
        {
            if (part->isEmpty()) continue;  // hidden
            const QSize size = part->sizeHint();
            if (x > frame.x() && x + size.width() > frame.right() + 1)
            {
                x = frame.x();
                y += rowHeight + distance;
                rowHeight = 0;
            }
            if (isSetting) part->setGeometry(QRect(QPoint(x, y), size));
            x += size.width() + distance;
            rowHeight = std::max(rowHeight, size.height());
        }
        return y + rowHeight - frame.y();
    }

    std::vector<QLayoutItem*> m_parts;
};

/// A name and its field, which stay together when wrapping.
QWidget* pair(QWidget* parent, QLabel* name, QWidget* field)
{
    auto* both = new QWidget(parent);
    auto* series = new QHBoxLayout(both);
    series->setContentsMargins(0, 0, 0, 0);
    series->addWidget(name);
    series->addWidget(field);
    return both;
}

}  // namespace

// --- ToneField --------------------------------------------------------------

ToneField::ToneField(QWidget* parent) : QSpinBox(parent)
{
    setRange(0, 127);
}

int ToneField::pitchFrom(const QString& text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) return -1;
    bool number = false;
    if (const int value = t.toInt(&number); number) return value >= 0 && value <= 127 ? value : -1;
    static constexpr int kLetterSemitones[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    const QChar letter = t.at(0).toUpper();
    if (letter < QLatin1Char('A') || letter > QLatin1Char('G')) return -1;
    int velocityLevel = kLetterSemitones[letter.unicode() - 'A'];
    qsizetype i = 1;
    if (i < t.size() && t.at(i) == QLatin1Char('#'))
    {
        ++velocityLevel;
        ++i;
    }
    else if (i < t.size() && t.at(i) == QLatin1Char('b'))
    {
        --velocityLevel;
        ++i;
    }
    bool ok = false;
    const int octave = t.mid(i).toInt(&ok);
    if (!ok) return -1;
    const int height = (octave + 1) * 12 + velocityLevel;
    return height >= 0 && height <= 127 ? height : -1;
}

QString ToneField::textFromValue(int value) const
{
    return toneName(value);
}

int ToneField::valueFromText(const QString& text) const
{
    const int height = pitchFrom(text);
    return height >= 0 ? height : value();
}

QValidator::State ToneField::validate(QString& text, int& /*pos*/) const
{
    if (pitchFrom(text) >= 0) return QValidator::Acceptable;
    // what occurs while typing on the way to a name: "C", "C#", "Eb", "-"
    const QString t = text.trimmed();
    if (t.isEmpty() || t.size() <= 3) return QValidator::Intermediate;
    return QValidator::Invalid;
}

// --- StringRow ----------------------------------------------------------

StringRow::StringRow(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorTuningRow"));
    auto* placement = new FlowLayout(this);
    placement->setSpacing(6);

    m_template = new QComboBox(this);
    m_template->setObjectName(QStringLiteral("creatorTuning"));
    m_template->setToolTip(tr("A string instrument: its tuning. None = the instrument has no strings"));
    m_template->addItem(tr("None"), kNone);
    const std::vector<TuningTemplate>& templates = tuningTemplates();
    for (std::size_t i = 0; i < templates.size(); ++i) m_template->addItem(trTable(templates[i].title), static_cast<int>(i));
    m_template->addItem(tr("Custom"), kOwn);
    // Custom cannot be selected: it appears when the tones match no template
    if (auto* model = qobject_cast<QStandardItemModel*>(m_template->model()))
        model->item(m_template->count() - 1)->setEnabled(false);
    placement->addWidget(pair(this, new QLabel(tr("Tuning"), this), m_template));
    // 34k-8f: if the set is in the core, the row names it here instead of the selection
    m_coreField = new QLabel(this);
    m_coreField->setObjectName(QStringLiteral("creatorTuningCore"));
    m_coreField->setEnabled(false);
    m_coreField->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); border-radius: 3px; padding: 1px 6px; }"));
    placement->addWidget(m_coreField);

    m_countName = new QLabel(tr("Strings"), this);
    m_count = new QSpinBox(this);
    m_count->setObjectName(QStringLiteral("creatorStringCount"));
    m_count->setRange(1, kStringsMax);
    m_count->setToolTip(tr("How many strings (up to %1)").arg(kStringsMax));
    // as wide as the content and the arrows — otherwise the row already wraps at 1280 px
    const auto fitting = [](QAbstractSpinBox* field, const QString& longest, int rim = 40) {
        field->setFixedWidth(field->fontMetrics().horizontalAdvance(longest) + rim);
    };
    fitting(m_count, QStringLiteral("12"));
    placement->addWidget(pair(this, m_countName, m_count));

    for (int i = 0; i < kStringsMax; ++i)
    {
        auto* field = new ToneField(this);
        field->setObjectName(QStringLiteral("creatorString%1").arg(i + 1));
        field->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
        fitting(field, QStringLiteral("C#-1"), 34);
        placement->addWidget(field);
        m_tones.push_back(field);
        connect(field, &QSpinBox::valueChanged, this, [this, i](int height) { setTone(i, height); });
    }

    m_capoName = new QLabel(tr("Capo"), this);
    m_capo = new QSpinBox(this);
    m_capo->setObjectName(QStringLiteral("creatorCapo"));
    m_capo->setRange(0, kCapoMax);
    m_capo->setToolTip(tr("Every open string sounds this many frets higher"));
    fitting(m_capo, QStringLiteral("12"));
    placement->addWidget(pair(this, m_capoName, m_capo));

    m_scaleLengthName = new QLabel(tr("Scale"), this);
    m_scaleLength = new QDoubleSpinBox(this);
    m_scaleLength->setObjectName(QStringLiteral("creatorScale"));
    m_scaleLength->setRange(kScaleLengthMinMm, kScaleLengthMaxMm);
    m_scaleLength->setDecimals(0);
    m_scaleLength->setSuffix(tr(" mm"));
    fitting(m_scaleLength, QStringLiteral("1200 mm"));
    m_scaleLength->setToolTip(tr("Scale length: the vibrating length from nut to bridge — pickup positions are measured from the bridge"));
    placement->addWidget(pair(this, m_scaleLengthName, m_scaleLength));

    // 34k-8f: the fret limit of an instrument of the core — display only
    m_fretsName = new QLabel(tr("Frets"), this);
    m_frets = new QSpinBox(this);
    m_frets->setObjectName(QStringLiteral("creatorFrets"));
    m_frets->setRange(0, kFretsMax + kCapoMax);
    m_frets->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_frets->setEnabled(false);
    fitting(m_frets, QStringLiteral("24"), 16);
    placement->addWidget(pair(this, m_fretsName, m_frets));

    m_choiceName = new QLabel(tr("String choice"), this);
    m_selection = new QComboBox(this);
    m_selection->setObjectName(QStringLiteral("creatorStringChoice"));
    m_selection->addItem(tr("Per chord"), static_cast<int>(StringChoice::PerSound));
    m_selection->addItem(tr("Follow hand"), static_cast<int>(StringChoice::Hand));
    m_selection->setToolTip(tr("How a note without its own string finds one — the default for new patterns.\n"
                          "Per chord: notes sounding together on different strings, frets close together.\n"
                          "Follow hand: the same, but staying near where the hand was."));
    placement->addWidget(pair(this, m_choiceName, m_selection));

    // Stage 25c (S-L9 a): without frets a slide glides continuously
    m_fretless = new QCheckBox(tr("Fretless"), this);
    m_fretless->setObjectName(QStringLiteral("creatorFretless"));
    m_fretless->setToolTip(tr("No frets (upright bass, violin): a slide glides smoothly instead of stepping from fret to fret"));
    placement->addWidget(m_fretless);
    connect(m_fretless, &QCheckBox::toggled, this, [this](bool on) { setFretless(on); });

    // Stage 28c-2a (SK11 a): the tremolo arm — how far it lowers and raises
    m_tremoloArm = new QCheckBox(tr("Tremolo arm"), this);
    m_tremoloArm->setObjectName(QStringLiteral("creatorTremoloArm"));
    m_tremoloArm->setToolTip(tr("A tremolo arm (whammy bar): the Pitch lane of a pattern bends the strings within its range.\n"
                           "Without it the strings ignore the Pitch lane"));
    placement->addWidget(m_tremoloArm);
    const auto tremoloArmField = [this](const char* name, const QString& prefix, const QString& tip) {
        auto* field = new QDoubleSpinBox(this);
        field->setObjectName(QLatin1String(name));
        field->setRange(0.0, kTremoloArmMaxHt);
        field->setDecimals(1);
        field->setSingleStep(0.5);
        field->setPrefix(prefix);
        field->setSuffix(tr(" st"));
        field->setToolTip(tip);
        return field;
    };
    m_tremoloArmDown = tremoloArmField("creatorTremoloDown", QStringLiteral("↓ "), tr("How far the arm lowers the pitch, in semitones"));
    m_tremoloArmUp = tremoloArmField("creatorTremoloUp", QStringLiteral("↑ "), tr("How far the arm raises the pitch, in semitones (0 = it only lowers)"));
    placement->addWidget(m_tremoloArmDown);
    placement->addWidget(m_tremoloArmUp);
    connect(m_tremoloArm, &QCheckBox::toggled, this, [this](bool on) { setTremoloArm(on); });
    connect(m_tremoloArmDown, &QDoubleSpinBox::valueChanged, this, [this](double ht) { setTremoloArmDown(ht); });
    connect(m_tremoloArmUp, &QDoubleSpinBox::valueChanged, this, [this](double ht) { setTremoloArmUp(ht); });

    connect(m_template, &QComboBox::activated, this, [this](int index) { selectTemplate(m_template->itemData(index).toInt()); });
    connect(m_count, &QSpinBox::valueChanged, this, [this](int count) { setCount(count); });
    connect(m_capo, &QSpinBox::valueChanged, this, [this](int capo) { setCapo(capo); });
    connect(m_scaleLength, &QDoubleSpinBox::valueChanged, this, [this](double mm) { setScaleLength(mm); });
    connect(m_selection, &QComboBox::activated, this,
            [this](int index) { setChoice(static_cast<StringChoice>(m_selection->itemData(index).toInt())); });

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    showFields();
}

void StringRow::setFromCore(const QString& core)
{
    if (core == m_fromCore) return;
    m_fromCore = core;
    showFields();
}

void StringRow::showState(const StringSet& strings)
{
    if (strings == m_strings) return;
    m_strings = strings;
    showFields();
}

int StringRow::templateSlot() const
{
    if (!m_strings.isStringInstrument()) return kNone;
    const TuningTemplate* templateValue = templateOf(m_strings);
    if (templateValue == nullptr) return kOwn;
    const std::vector<TuningTemplate>& templates = tuningTemplates();
    return static_cast<int>(templateValue - templates.data());
}

void StringRow::selectTemplate(int slot)
{
    if (fromCore()) return;  // 34k-8f: the core provides the tuning
    const std::vector<TuningTemplate>& templates = tuningTemplates();
    if (slot == kNone)
        m_strings.openNote.clear();
    else if (slot >= 0 && slot < static_cast<int>(templates.size()))
    {
        m_strings.openNote = templates[static_cast<std::size_t>(slot)].openNote;
        m_strings.scaleLengthMm = templates[static_cast<std::size_t>(slot)].scaleLengthMm;
        m_strings.fretless = templates[static_cast<std::size_t>(slot)].fretless;
    }
    else
        return;  // Custom cannot be selected
    notify();
}

void StringRow::setCount(int count)
{
    if (!m_strings.isStringInstrument() || fromCore()) return;
    count = std::clamp(count, 1, kStringsMax);
    if (count == m_strings.count()) return;
    while (m_strings.count() < count)
    {
        const int highest = *std::max_element(m_strings.openNote.begin(), m_strings.openNote.end());
        m_strings.openNote.push_back(std::min(127, highest + 5));
    }
    m_strings.openNote.resize(static_cast<std::size_t>(count));
    notify();
}

void StringRow::setTone(int stringIndex, int height)
{
    if (stringIndex < 0 || stringIndex >= m_strings.count() || fromCore()) return;
    height = std::clamp(height, 0, 127);
    if (m_strings.openNote[static_cast<std::size_t>(stringIndex)] == height) return;
    m_strings.openNote[static_cast<std::size_t>(stringIndex)] = height;
    notify();
}

void StringRow::setCapo(int capo)
{
    // 34k-8f: on an instrument with its own limit no higher than its frets
    capo = std::clamp(capo, 0, m_strings.frets > 0 ? std::min(kCapoMax, m_strings.frets) : kCapoMax);
    if (!m_strings.isStringInstrument() || capo == m_strings.capo) return;
    m_strings.capo = capo;
    notify();
}

void StringRow::setScaleLength(double mm)
{
    mm = std::clamp(std::round(mm), kScaleLengthMinMm, kScaleLengthMaxMm);
    if (!m_strings.isStringInstrument() || fromCore() || mm == scaleLengthOf(m_strings)) return;
    m_strings.scaleLengthMm = mm;
    notify();
}

void StringRow::setChoice(StringChoice choice)
{
    if (!m_strings.isStringInstrument() || choice == m_strings.choice) return;
    m_strings.choice = choice;
    notify();
}

void StringRow::setFretless(bool fretless)
{
    if (!m_strings.isStringInstrument() || fromCore() || fretless == m_strings.fretless) return;
    m_strings.fretless = fretless;
    notify();
}

void StringRow::setTremoloArm(bool on)
{
    if (!m_strings.isStringInstrument() || fromCore() || on == m_strings.hasTremoloArm()) return;
    m_strings.tremoloArmDownHt = on ? kTremoloArmDownDefault : 0.0;
    m_strings.tremoloArmUpHt = on ? kTremoloArmUpDefault : 0.0;
    notify();
}

void StringRow::setTremoloArmDown(double ht)
{
    if (!m_strings.isStringInstrument() || fromCore() || ht == m_strings.tremoloArmDownHt) return;
    m_strings.tremoloArmDownHt = ht;
    notify();
}

void StringRow::setTremoloArmUp(double ht)
{
    if (!m_strings.isStringInstrument() || fromCore() || ht == m_strings.tremoloArmUpHt) return;
    m_strings.tremoloArmUpHt = ht;
    notify();
}

void StringRow::notify()
{
    sanitizeStrings(m_strings);
    showFields();
    Q_EMIT changed(m_strings);
}

void StringRow::showFields()
{
    const bool strings = m_strings.isStringInstrument();
    const bool core = fromCore() && strings;
    {
        const QSignalBlocker rest(m_template);
        m_template->setCurrentIndex(m_template->findData(templateSlot()));
    }
    // 34k-8f (sketch approved S240): the set of the core locked, capo and String choice free, no tremolo arm
    const QString fromCoreTip = tr("Set by the core %1: tuning, scale and frets come from its strings. Capo and String choice stay yours.")
                                    .arg(m_fromCore);
    m_template->setVisible(!core);
    m_coreField->setVisible(core);
    m_coreField->setText(tr("From core: %1").arg(m_fromCore));
    m_coreField->setToolTip(fromCoreTip);
    m_fretsName->parentWidget()->setVisible(core);
    {
        const QSignalBlocker rest(m_frets);
        m_frets->setValue(m_strings.frets);
    }
    m_frets->setToolTip(fromCoreTip);
    for (QWidget* locked : {static_cast<QWidget*>(m_count), static_cast<QWidget*>(m_scaleLength), static_cast<QWidget*>(m_fretless)})
    {
        locked->setEnabled(!core);
        if (core) locked->setToolTip(fromCoreTip);
    }
    if (!core)
    {
        m_count->setToolTip(tr("How many strings (up to %1)").arg(kStringsMax));
        m_scaleLength->setToolTip(tr("Scale length: the vibrating length from nut to bridge — pickup positions are measured from the bridge"));
        m_fretless->setToolTip(tr("No frets (upright bass, violin): a slide glides smoothly instead of stepping from fret to fret"));
    }
    {
        const QSignalBlocker rest(m_capo);
        m_capo->setMaximum(m_strings.frets > 0 ? std::min(kCapoMax, m_strings.frets) : kCapoMax);
    }
    for (QWidget* part : {static_cast<QWidget*>(m_countName), static_cast<QWidget*>(m_capoName),
                          static_cast<QWidget*>(m_scaleLengthName), static_cast<QWidget*>(m_choiceName)})
        part->parentWidget()->setVisible(strings);
    m_fretless->setVisible(strings);
    {
        const QSignalBlocker rest(m_fretless);
        m_fretless->setChecked(m_strings.fretless);
    }
    // Stage 28c-2a: the limits of the arm only if there is one
    m_tremoloArm->setVisible(strings && !core);
    m_tremoloArmDown->setVisible(strings && !core && m_strings.hasTremoloArm());
    m_tremoloArmUp->setVisible(strings && !core && m_strings.hasTremoloArm());
    {
        const QSignalBlocker rest(m_tremoloArm);
        const QSignalBlocker downBlocker(m_tremoloArmDown);
        const QSignalBlocker upBlocker(m_tremoloArmUp);
        m_tremoloArm->setChecked(m_strings.hasTremoloArm());
        m_tremoloArmDown->setValue(m_strings.tremoloArmDownHt);
        m_tremoloArmUp->setValue(m_strings.tremoloArmUpHt);
    }
    {
        const QSignalBlocker rest(m_count);
        m_count->setValue(std::max(1, m_strings.count()));
    }
    for (int i = 0; i < kStringsMax; ++i)
    {
        ToneField* field = m_tones[static_cast<std::size_t>(i)];
        const bool present = i < m_strings.count();
        field->setVisible(present);
        if (!present) continue;
        field->setEnabled(!core);
        // counted as on the instrument (S-U2b a): the last in the list is 1
        field->setToolTip(core ? fromCoreTip
                              : tr("String %1 — pitch of the open string: type a name (E2, C#4, Bb3) or use the arrows")
                                    .arg(m_strings.count() - i));
        const QSignalBlocker rest(field);
        field->setValue(m_strings.openNote[static_cast<std::size_t>(i)]);
    }
    {
        const QSignalBlocker rest(m_capo);
        m_capo->setValue(m_strings.capo);
    }
    {
        const QSignalBlocker rest(m_scaleLength);
        m_scaleLength->setValue(scaleLengthOf(m_strings));
    }
    {
        const QSignalBlocker rest(m_selection);
        m_selection->setCurrentIndex(m_selection->findData(static_cast<int>(m_strings.choice)));
    }
    updateGeometry();
}

}  // namespace lumi::loop
