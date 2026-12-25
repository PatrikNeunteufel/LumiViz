/**
 * @file ClipEffectWindow.cpp
 * @brief Loop: the window "Clip effects"
 */

#include "loop/ClipEffectWindow.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include "loop/SignalPath.hpp"
#include "core/Language.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

struct TimeEntry
{
    EchoTime time;
    const char* name;
};
// names as in the sketch; "Delay" does not occur (S111 read as Echo)
constexpr TimeEntry kTimes[] = {
    {EchoTime::Sixteenth, "1/16"}, {EchoTime::Eighth, "1/8"}, {EchoTime::DottedEighth, "1/8 dotted"},
    {EchoTime::Quarter, "1/4"},      {EchoTime::Half, "1/2"},
};

/// The pages below the row: one per kind of an effect block, before them the one without controls.
/// The sequence of the kinds is that of `ClipEffectBlock`: page = kind + 1.
constexpr int kPageEmpty = 0;

/// Cutoff: the slider moves evenly in octaves from `kClipFilterHzMin` to `kClipFilterHzMax`.
constexpr int kCutoffSteps = 1000;

double hzOf(double velocityLevel)
{
    return kClipFilterHzMin *
           std::pow(kClipFilterHzMax / kClipFilterHzMin, std::clamp(velocityLevel, 0.0, 1.0 * kCutoffSteps) / kCutoffSteps);
}

double stepOf(double hz)
{
    const double h = std::clamp(hz, kClipFilterHzMin, kClipFilterHzMax);
    return kCutoffSteps * std::log(h / kClipFilterHzMin) / std::log(kClipFilterHzMax / kClipFilterHzMin);
}

QString percent(double value)
{
    return QStringLiteral("%1 %").arg(std::lround(value * 100.0));
}

QString hertz(double hz)
{
    return hz < 1000.0 ? QStringLiteral("%1 Hz").arg(std::lround(hz)) : QStringLiteral("%1 kHz").arg(hz / 1000.0, 0, 'f', 1);
}

QString timeName(EchoTime time)
{
    for (const TimeEntry& entry : kTimes)
        if (entry.time == time) return QLatin1String(entry.name);
    return {};
}

QString kindName(FilterKind kind)
{
    return kind == FilterKind::HighPass   ? ClipEffectWindow::tr("High-pass")
           : kind == FilterKind::Bandpass ? ClipEffectWindow::tr("Band-pass")
                                        : ClipEffectWindow::tr("Low-pass");
}

/// What an effect block is called in the row, its brief value, and where the clips differ.
struct Brief
{
    QString title;
    QString value;
    bool on;
    /// The controls in which the clips with the same sequence differ, as they are called in the window
    /// (also those not shown in the brief value); empty = the same everywhere.
    QStringList different = {};
};

/// Is this field of the effect block at index `slot` the same in all chains? The chains have
/// the same sequence as the one shown — at that index there is the same kind everywhere.
template <class Kind, class Field>
bool everywhere(const std::vector<ClipEffects>& all, std::size_t slot, Field Kind::* field, const Kind& shown)
{
    return std::all_of(all.begin(), all.end(),
                       [&](const ClipEffects& e) { return std::get<Kind>(e.series[slot]).*field == shown.*field; });
}

/// The parts of a brief value: where the clips differ, "mixed" stands instead of the value — if it is
/// all parts, just the one word.
QString join(const QString& separator, std::initializer_list<std::pair<QString, bool>> parts)
{
    const QString mixed = ClipEffectWindow::tr("mixed");
    QStringList texts;
    bool anySame = false;
    for (const auto& [text, same] : parts)
    {
        texts << (same ? text : mixed);
        anySame = anySame || same;
    }
    return anySame ? texts.join(separator) : mixed;
}

/// The channel a sidechain refers to (stage 15l), as the row shows it.
QString channelText(const Loop& loop, int id)
{
    if (id <= 0) return ClipEffectWindow::tr("no channel");
    const int channel = channelWithId(loop, id);
    return channel < 0 ? ClipEffectWindow::tr("channel missing") : loop.channels[static_cast<std::size_t>(channel)].name;
}

QString decibels(double db)
{
    return QStringLiteral("%1 dB").arg(db, 0, 'f', 0);
}

/// The effect block at index `slot` of the chain shown, taking into account all chains of the same sequence.
Brief brief(const ClipEffectBlock& effectBlock, const std::vector<ClipEffects>& all, std::size_t slot, const Loop& loop)
{
    const QString point = QString::fromUtf8(" · ");
    // every field in which a clip differs, by the name of its control — also those the brief value does not show (X5 a)
    QStringList different;
    const auto check = [&](const auto& values, std::initializer_list<std::pair<bool, const char*>> fields) {
        if (!everywhere(all, slot, &std::remove_cvref_t<decltype(values)>::on, values)) different << ClipEffectWindow::tr("On/off");
        for (const auto& [same, name] : fields)
            if (!same) different << ClipEffectWindow::tr(name);
    };
    if (const auto* filter = std::get_if<ClipFilter>(&effectBlock))
    {
        const bool kind = everywhere(all, slot, &ClipFilter::kind, *filter);
        const bool hz = everywhere(all, slot, &ClipFilter::hz, *filter);
        check(*filter, {{kind, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Type")},
                         {hz, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Cutoff")},
                         {everywhere(all, slot, &ClipFilter::resonance, *filter), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Resonance")}});
        return {ClipEffectWindow::tr("Filter"), join(QStringLiteral(" "), {{kindName(filter->kind), kind}, {hertz(filter->hz), hz}}),
                filter->on, different};
    }
    if (const auto* distortion = std::get_if<ClipDistortion>(&effectBlock))
    {
        const bool drive = everywhere(all, slot, &ClipDistortion::drive, *distortion);
        check(*distortion, {{drive, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Drive")},
                             {everywhere(all, slot, &ClipDistortion::tone, *distortion), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Tone")},
                             {everywhere(all, slot, &ClipDistortion::mix, *distortion), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Mix")}});
        return {ClipEffectWindow::tr("Distortion"),
                join(point, {{ClipEffectWindow::tr("Drive %1").arg(percent(distortion->drive)), drive}}), distortion->on, different};
    }
    if (const auto* echo = std::get_if<ClipEcho>(&effectBlock))
    {
        const bool time = everywhere(all, slot, &ClipEcho::time, *echo);
        const bool mix = everywhere(all, slot, &ClipEcho::mix, *echo);
        check(*echo, {{time, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Time")},
                       {everywhere(all, slot, &ClipEcho::feedback, *echo), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Feedback")},
                       {everywhere(all, slot, &ClipEcho::damping, *echo), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Damping")},
                       {mix, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Mix")}});
        return {ClipEffectWindow::tr("Echo"), join(point, {{timeName(echo->time), time}, {percent(echo->mix), mix}}), echo->on,
                different};
    }
    if (const auto* sidechain = std::get_if<ClipSidechain>(&effectBlock))
    {
        const bool channel = everywhere(all, slot, &ClipSidechain::channel, *sidechain);
        const bool depth = everywhere(all, slot, &ClipSidechain::depthDb, *sidechain);
        check(*sidechain, {{channel, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Channel")},
                            {depth, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Depth")},
                            {everywhere(all, slot, &ClipSidechain::attackMs, *sidechain), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Attack")},
                            {everywhere(all, slot, &ClipSidechain::releaseMs, *sidechain), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Release")}});
        return {ClipEffectWindow::tr("Sidechain"),
                join(point, {{channelText(loop, sidechain->channel), channel}, {decibels(-sidechain->depthDb), depth}}), sidechain->on,
                different};
    }
    const auto& hall = std::get<ClipHall>(effectBlock);
    const bool seconds = everywhere(all, slot, &ClipHall::seconds, hall);
    const bool mix = everywhere(all, slot, &ClipHall::mix, hall);
    check(hall, {{everywhere(all, slot, &ClipHall::size, hall), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Size")},
                  {seconds, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Decay")},
                  {everywhere(all, slot, &ClipHall::damping, hall), QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Damping")},
                  {mix, QT_TRANSLATE_NOOP("lumi::loop::ClipEffectWindow", "Mix")}});
    return {ClipEffectWindow::tr("Reverb"),
            join(point, {{QStringLiteral("%1 s").arg(hall.seconds, 0, 'f', 1), seconds}, {percent(hall.mix), mix}}), hall.on,
            different};
}

/// An effect block on its own: its name, and whether it is enabled.
Brief brief(const ClipEffectBlock& effectBlock)
{
    if (const auto* filter = std::get_if<ClipFilter>(&effectBlock))
        return {ClipEffectWindow::tr("Filter"), QStringLiteral("%1 %2").arg(kindName(filter->kind), hertz(filter->hz)), filter->on};
    if (const auto* distortion = std::get_if<ClipDistortion>(&effectBlock))
        return {ClipEffectWindow::tr("Distortion"), ClipEffectWindow::tr("Drive %1").arg(percent(distortion->drive)),
                distortion->on};
    if (const auto* echo = std::get_if<ClipEcho>(&effectBlock))
        return {ClipEffectWindow::tr("Echo"), QString::fromUtf8("%1 · %2").arg(timeName(echo->time), percent(echo->mix)), echo->on};
    if (const auto* sidechain = std::get_if<ClipSidechain>(&effectBlock))
        return {ClipEffectWindow::tr("Sidechain"), decibels(-sidechain->depthDb), sidechain->on};
    const auto& hall = std::get<ClipHall>(effectBlock);
    return {ClipEffectWindow::tr("Reverb"), QString::fromUtf8("%1 s · %2").arg(hall.seconds, 0, 'f', 1).arg(percent(hall.mix)),
            hall.on};
}

/// Do two chains have the same sequence of effect blocks — equally many, the same kind at each index?
bool sameSequence(const ClipEffects& a, const ClipEffects& b)
{
    return a.series.size() == b.series.size() &&
           std::equal(a.series.begin(), a.series.end(), b.series.begin(),
                      [](const ClipEffectBlock& x, const ClipEffectBlock& y) { return x.index() == y.index(); });
}

bool& onFlagOf(ClipEffectBlock& effectBlock)
{
    return std::visit([](auto& values) -> bool& { return values.on; }, effectBlock);
}

}  // namespace

ClipEffectWindow::ClipEffectWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopClipEffects"));
    setWindowTitle(tr("Clip effects"));
    setupUI();
    fill();
}

void ClipEffectWindow::newControl(QVBoxLayout* group, const QString& name, const QString& id, int from, int to,
                                    double factor, std::function<double(const ClipEffects&)> read,
                                    std::function<void(ClipEffects&, double)> set,
                                    std::function<QString(double)> text)
{
    auto* row = new QHBoxLayout;
    auto* nameLabel = new QLabel(name, this);
    nameLabel->setMinimumWidth(72);
    auto* slider = new QSlider(Qt::Horizontal, this);
    slider->setObjectName(id);
    slider->setRange(from, to);
    slider->setMinimumWidth(160);
    auto* display = new QLabel(this);
    display->setObjectName(id + QStringLiteral("Value"));
    display->setMinimumWidth(56);
    row->addWidget(nameLabel);
    row->addWidget(slider, 1);
    row->addWidget(display);
    group->addLayout(row);

    const std::size_t nr = m_controls.size();
    m_controls.push_back({slider, display, factor, std::move(read), std::move(set), std::move(text)});
    const auto notify = [this, nr] {
        if (m_filling) return;
        const Control& control = m_controls[nr];
        const double value = control.slider->value() / control.factor;
        (void)change([&control, value](ClipEffects& e) { control.set(e, value); });
    };
    // during the drag only the display follows; reporting happens on release — and
    // on every change without a drag (keys, mouse wheel, click into the track)
    connect(slider, &QSlider::valueChanged, this, [this, nr, notify](int status) {
        const Control& control = m_controls[nr];
        if (m_filling) return;
        control.display->setText(control.text(status / control.factor));
        if (!control.slider->isSliderDown()) notify();
    });
    connect(slider, &QSlider::sliderReleased, this, notify);
}

template <class Kind>
void ClipEffectWindow::controlFor(QVBoxLayout* group, const QString& name, const QString& id, int from, int to,
                                   double factor, double Kind::* field, std::function<QString(double)> text)
{
    newControl(
        group, name, id, from, to, factor,
        [this, field](const ClipEffects& e) {
            const Kind* values = effectBlock<Kind>(e);
            return values != nullptr ? values->*field : Kind{}.*field;
        },
        [this, field](ClipEffects& e, double value) {
            if (Kind* values = effectBlock<Kind>(e)) values->*field = value;
        },
        std::move(text));
}

void ClipEffectWindow::setupUI()
{
    auto* outer = new QVBoxLayout(this);
    const auto bold = [](QWidget* part) {
        QFont textFont = part->font();
        textFont.setBold(true);
        part->setFont(textFont);
    };
    const auto button = [this](const QString& text, const char* id, const QString& help) {
        auto* k = new QPushButton(text, this);
        k->setObjectName(QLatin1String(id));
        k->setToolTip(help);
        return k;
    };

    // --- the header: how many clips, which ones, and the peak
    auto* header = new QHBoxLayout;
    m_header = new QLabel(this);
    m_header->setObjectName(QStringLiteral("fxHead"));
    bold(m_header);
    m_clips = new QLabel(this);
    m_clips->setObjectName(QStringLiteral("fxClips"));
    m_clips->setEnabled(false);  // gray: information
    // when space gets tight, the list of names shortens — not the number of clips before it
    m_header->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_clips->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_peak = new QLabel(QStringLiteral("–"), this);
    m_peak->setObjectName(QStringLiteral("fxPeak"));
    m_peak->setMinimumWidth(36);
    m_peak->setToolTip(tr("Peak of the mixed loop while it plays, effects included; above 1 it clips"));
    // Showing (K5 a): visible only when the marked clips have different chains
    m_showingName = new QLabel(tr("Showing"), this);
    m_showingSelection = new QComboBox(this);
    m_showingSelection->setObjectName(QStringLiteral("fxShowing"));
    m_showingSelection->setToolTip(tr("The selected clips have different paths — this one is shown"));
    // E1 a (S124): the switch of the whole chain — off, the clips sound dry, the chain stays
    m_allOn = new QCheckBox(tr("Effects on"), this);
    m_allOn->setObjectName(QStringLiteral("fxClipOn"));
    m_allOn->setToolTip(tr("Off: the selected clips play dry; their effects stay as they are and \"fx\" turns pale. "
                            "The drum and instrument editors switch the same"));
    connect(m_allOn, &QCheckBox::clicked, this, [this](bool on) { (void)setEffectsOn(on); });
    header->addWidget(m_header);
    header->addWidget(m_clips, 1);
    header->addWidget(m_allOn);
    header->addWidget(m_showingName);
    header->addWidget(m_showingSelection);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    outer->addLayout(header);
    connect(m_showingSelection, &QComboBox::activated, this, [this](int slot) { showClip(m_showingSelection->itemData(slot).toInt()); });

    // --- the hint for different chains
    auto* hintFrame = new QFrame(this);
    hintFrame->setObjectName(QStringLiteral("fxDifferRow"));
    hintFrame->setFrameShape(QFrame::StyledPanel);
    m_hintRow = hintFrame;
    {
        auto* row = new QHBoxLayout(m_hintRow);
        // two fixed lines, no wrapping: when wrapped, the sentence was cut off in the image from the test
        m_hint = new QLabel(m_hintRow);
        m_hint->setObjectName(QStringLiteral("fxDiffer"));
        m_match = button(QString(), "fxUseForAll",
                             tr("Set the shown path, with its values, on every selected clip — their own effects are replaced"));
        row->addWidget(m_hint, 1);
        row->addWidget(m_match);
    }
    outer->addWidget(m_hintRow);
    connect(m_match, &QPushButton::clicked, this, [this] { (void)match(); });

    // --- the row Signal path
    m_path = new SignalPath(this);
    m_path->setObjectName(QStringLiteral("fxPath"));
    outer->addWidget(m_path);
    connect(m_path, &SignalPath::selectedChanged, this, [this](int slot) {
        const int last = static_cast<int>(m_path->boxes().size()) - 1;
        selectPosition(slot <= 0 ? kPositionClip : slot >= last ? kPositionOut : slot - 1);
    });
    // the indices of the row include the Clip box: the first effect block is at index 1 there
    connect(m_path, &SignalPath::shifted, this, [this](int from, int to) { (void)moveEffectBlock(from - 1, to - 1); });
    connect(m_path, &SignalPath::addRequested, this, &ClipEffectWindow::showAddMenu);

    // --- the selected effect block: its check box, Move and Remove
    {
        auto* row = new QHBoxLayout;
        m_on = new QCheckBox(this);
        m_on->setObjectName(QStringLiteral("fxBlockOn"));
        bold(m_on);
        m_on->setToolTip(tr("On: the block works. Off: it stays in the path and is skipped"));
        auto* hint = new QLabel(tr("click a block · drag to move it"), this);
        hint->setObjectName(QStringLiteral("fxPathHint"));
        hint->setEnabled(false);
        m_moveEffectBlockLeft = button(tr("← Move"), "fxBlockLeft", tr("Move the selected block one place towards Clip"));
        m_moveEffectBlockRight = button(tr("Move →"), "fxBlockRight", tr("Move the selected block one place towards Out"));
        m_removeEffectBlock = button(tr("Remove"), "fxBlockRemove", tr("Remove the selected block from the path"));
        row->addWidget(m_on);
        row->addWidget(hint, 1);
        row->addWidget(m_moveEffectBlockLeft);
        row->addWidget(m_moveEffectBlockRight);
        row->addWidget(m_removeEffectBlock);
        outer->addLayout(row);
        // `clicked`, not `toggled`: only the human reports. A check box that was
        // partly on goes on for all when clicked.
        connect(m_on, &QCheckBox::clicked, this, [this] {
            const bool on = m_on->checkState() != Qt::Unchecked;
            const int slot = m_position;
            (void)change([on, slot](ClipEffects& e) {
                if (slot >= 0 && slot < static_cast<int>(e.series.size())) onFlagOf(e.series[static_cast<std::size_t>(slot)]) = on;
            });
        });
        connect(m_moveEffectBlockLeft, &QPushButton::clicked, this, [this] { (void)shiftEffectBlock(-1); });
        connect(m_moveEffectBlockRight, &QPushButton::clicked, this, [this] { (void)shiftEffectBlock(1); });
        connect(m_removeEffectBlock, &QPushButton::clicked, this, [this] { (void)removeEffectBlock(); });
    }

    // --- the controls: one page per kind; the window is as high as the highest
    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("fxPages"));
    const auto newPage = [this] {
        auto* page = new QWidget(m_pages);
        auto* content = new QVBoxLayout(page);
        content->setContentsMargins(0, 0, 0, 0);
        m_pages->addWidget(page);
        return content;
    };
    {
        QVBoxLayout* empty = newPage();  // kPageEmpty
        m_emptyText = new QLabel(m_pages);
        m_emptyText->setObjectName(QStringLiteral("fxEmpty"));
        m_emptyText->setEnabled(false);
        m_emptyText->setWordWrap(true);
        empty->addWidget(m_emptyText);
        empty->addStretch(1);
    }

    // --- Filter (stage 16d; K3 a): the cutoff in hertz, it follows no pitch
    {
        QVBoxLayout* filter = newPage();
        auto* row = new QHBoxLayout;
        auto* nameLabel = new QLabel(tr("Type"), this);
        nameLabel->setMinimumWidth(72);
        m_filterKind = new QComboBox(this);
        m_filterKind->setObjectName(QStringLiteral("fxFilterType"));
        for (const FilterKind kind : {FilterKind::LowPass, FilterKind::HighPass, FilterKind::Bandpass})
            m_filterKind->addItem(kindName(kind), static_cast<int>(kind));
        m_filterKind->setPlaceholderText(tr("mixed"));
        m_filterKind->setToolTip(
            tr("Low-pass keeps what lies below Cutoff, High-pass what lies above it, Band-pass what lies around it"));
        row->addWidget(nameLabel);
        row->addWidget(m_filterKind, 1);
        filter->addLayout(row);
        connect(m_filterKind, &QComboBox::activated, this, [this](int slot) {
            if (slot < 0) return;
            const auto kind = static_cast<FilterKind>(m_filterKind->itemData(slot).toInt());
            (void)change([this, kind](ClipEffects& e) {
                if (ClipFilter* values = effectBlock<ClipFilter>(e)) values->kind = kind;
            });
        });
        newControl(
            filter, tr("Cutoff"), QStringLiteral("fxFilterCutoff"), 0, kCutoffSteps, 1.0,
            [this](const ClipEffects& e) {
                const ClipFilter* values = effectBlock<ClipFilter>(e);
                return stepOf(values != nullptr ? values->hz : ClipFilter{}.hz);
            },
            [this](ClipEffects& e, double velocityLevel) {
                if (ClipFilter* values = effectBlock<ClipFilter>(e)) values->hz = hzOf(velocityLevel);
            },
            [](double velocityLevel) { return hertz(hzOf(velocityLevel)); });
        controlFor<ClipFilter>(filter, tr("Resonance"), QStringLiteral("fxFilterResonance"), 0, 100, 100.0, &ClipFilter::resonance,
                               percent);
        filter->addStretch(1);
    }

    // --- Distortion
    {
        QVBoxLayout* distortionPage = newPage();
        controlFor<ClipDistortion>(distortionPage, tr("Drive"), QStringLiteral("fxDistDrive"), 0, 100, 100.0, &ClipDistortion::drive,
                                   percent);
        controlFor<ClipDistortion>(distortionPage, tr("Tone"), QStringLiteral("fxDistTone"), 0, 100, 100.0, &ClipDistortion::tone, percent);
        controlFor<ClipDistortion>(distortionPage, tr("Mix"), QStringLiteral("fxDistMix"), 0, 100, 100.0, &ClipDistortion::mix, percent);
        distortionPage->addStretch(1);
    }

    // --- Echo
    {
        QVBoxLayout* echo = newPage();
        auto* row = new QHBoxLayout;
        auto* nameLabel = new QLabel(tr("Time"), this);
        nameLabel->setMinimumWidth(72);
        m_time = new QComboBox(this);
        m_time->setObjectName(QStringLiteral("fxEchoTime"));
        for (const TimeEntry& entry : kTimes)
            m_time->addItem(trTable(entry.name), static_cast<int>(entry.time));
        m_time->setPlaceholderText(tr("mixed"));
        m_time->setToolTip(tr("Time between the repeats, as a note value at the tempo of the loop"));
        m_timeMs = new QLabel(this);
        m_timeMs->setObjectName(QStringLiteral("fxEchoTimeValue"));
        m_timeMs->setMinimumWidth(56);
        row->addWidget(nameLabel);
        row->addWidget(m_time, 1);
        row->addWidget(m_timeMs);
        echo->addLayout(row);
        connect(m_time, &QComboBox::activated, this, [this](int slot) {
            if (slot < 0) return;
            const auto time = static_cast<EchoTime>(m_time->itemData(slot).toInt());
            (void)change([this, time](ClipEffects& e) {
                if (ClipEcho* values = effectBlock<ClipEcho>(e)) values->time = time;
            });
        });
        controlFor<ClipEcho>(echo, tr("Feedback"), QStringLiteral("fxEchoFeedback"), 0,
                             static_cast<int>(std::lround(kEchoFeedbackMax * 100)), 100.0, &ClipEcho::feedback, percent);
        controlFor<ClipEcho>(echo, tr("Damping"), QStringLiteral("fxEchoDamping"), 0, 100, 100.0, &ClipEcho::damping, percent);
        controlFor<ClipEcho>(echo, tr("Mix"), QStringLiteral("fxEchoMix"), 0, 100, 100.0, &ClipEcho::mix, percent);
        echo->addStretch(1);
    }

    // --- Reverb
    {
        QVBoxLayout* hall = newPage();
        controlFor<ClipHall>(hall, tr("Size"), QStringLiteral("fxReverbSize"), 0, 100, 100.0, &ClipHall::size, percent);
        controlFor<ClipHall>(hall, tr("Decay"), QStringLiteral("fxReverbDecay"), static_cast<int>(std::lround(kReverbSecMin * 10)),
                             static_cast<int>(std::lround(kReverbSecMax * 10)), 10.0, &ClipHall::seconds,
                             [](double value) { return QStringLiteral("%1 s").arg(value, 0, 'f', 1); });
        controlFor<ClipHall>(hall, tr("Damping"), QStringLiteral("fxReverbDamping"), 0, 100, 100.0, &ClipHall::damping, percent);
        controlFor<ClipHall>(hall, tr("Mix"), QStringLiteral("fxReverbMix"), 0, 100, 100.0, &ClipHall::mix, percent);
        hall->addStretch(1);
    }

    // --- Sidechain (stage 15l; WV5 a, ST1 a): another channel lowers the clip
    {
        QVBoxLayout* sidechain = newPage();
        auto* row = new QHBoxLayout;
        auto* nameLabel = new QLabel(tr("Channel"), this);
        nameLabel->setMinimumWidth(72);
        m_controlChannel = new QComboBox(this);
        m_controlChannel->setObjectName(QStringLiteral("fxSidechainChannel"));
        m_controlChannel->setPlaceholderText(tr("mixed"));
        m_controlChannel->setToolTip(tr("The clip gets quieter while this channel is loud — taken after the effects of its "
                                     "clips, before its fader and on/off (a channel that is off still controls)"));
        row->addWidget(nameLabel);
        row->addWidget(m_controlChannel, 1);
        sidechain->addLayout(row);
        m_controlHint = new QLabel(this);
        m_controlHint->setObjectName(QStringLiteral("fxSidechainHint"));
        m_controlHint->setEnabled(false);
        m_controlHint->setWordWrap(true);
        sidechain->addWidget(m_controlHint);
        connect(m_controlChannel, &QComboBox::activated, this, [this](int slot) {
            if (slot < 0) return;
            const int id = m_controlChannel->itemData(slot).toInt();
            (void)change([this, id](ClipEffects& e) {
                if (ClipSidechain* values = effectBlock<ClipSidechain>(e)) values->channel = id;
            });
        });
        controlFor<ClipSidechain>(sidechain, tr("Depth"), QStringLiteral("fxSidechainDepth"), 0,
                                  static_cast<int>(kSidechainDepthMaxDb), 1.0, &ClipSidechain::depthDb,
                                  [](double db) { return decibels(-db); });
        controlFor<ClipSidechain>(sidechain, tr("Attack"), QStringLiteral("fxSidechainAttack"),
                                  static_cast<int>(std::lround(kSidechainAttackMinMs * 10)),
                                  static_cast<int>(std::lround(kSidechainAttackMaxMs * 10)), 10.0, &ClipSidechain::attackMs,
                                  [](double ms) { return QStringLiteral("%1 ms").arg(ms, 0, 'f', ms < 10.0 ? 1 : 0); });
        controlFor<ClipSidechain>(sidechain, tr("Release"), QStringLiteral("fxSidechainRelease"),
                                  static_cast<int>(kSidechainReleaseMinMs), static_cast<int>(kSidechainReleaseMaxMs), 1.0,
                                  &ClipSidechain::releaseMs, [](double ms) { return QStringLiteral("%1 ms").arg(std::lround(ms)); });
        sidechain->addStretch(1);
    }
    outer->addWidget(m_pages, 1);

    auto* foot = new QHBoxLayout;
    auto* remark = new QLabel(tr("Mix 0 % leaves the clip as it is"), this);
    remark->setEnabled(false);
    m_copyButton = button(tr("Copy"), "fxCopy", tr("Remember the path of the shown clip"));
    m_pasteButton = button(tr("Paste"), "fxPaste", tr("Set the remembered path on all selected clips"));
    m_resetButton = button(tr("Reset"), "fxReset", tr("Remove all effects of the selected clips"));
    foot->addWidget(remark, 1);
    foot->addWidget(m_copyButton);
    foot->addWidget(m_pasteButton);
    foot->addWidget(m_resetButton);
    outer->addLayout(foot);
    connect(m_copyButton, &QPushButton::clicked, this, [this] { (void)copy(); });
    connect(m_pasteButton, &QPushButton::clicked, this, [this] { (void)paste(); });
    connect(m_resetButton, &QPushButton::clicked, this, [this] { (void)reset(); });
    setMinimumWidth(520);  // Clip, three effect blocks, Add and Out in one row
}

const ClipEffects* ClipEffectWindow::effectsOf(const Loop& loop, int slot) const
{
    if (slot < 0 || slot >= static_cast<int>(m_places.size())) return nullptr;
    const ClipPlace& place = m_places[static_cast<std::size_t>(slot)];
    const int clip = findClip(loop, place);
    if (clip < 0) return nullptr;
    return &loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)].effects;
}

ClipEffects ClipEffectWindow::shownChain() const
{
    const ClipEffects* e = effectsOf(m_loop, m_showing);
    return e != nullptr ? *e : ClipEffects{};
}

std::vector<int> ClipEffectWindow::same() const
{
    std::vector<int> slotList;
    const ClipEffects* shown = effectsOf(m_loop, m_showing);
    if (shown == nullptr) return slotList;
    for (int i = 0; i < static_cast<int>(m_places.size()); ++i)
        if (const ClipEffects* e = effectsOf(m_loop, i); e != nullptr && sameSequence(*e, *shown)) slotList.push_back(i);
    return slotList;
}

std::vector<ClipEffects> ClipEffectWindow::sameEffects() const
{
    std::vector<ClipEffects> all;
    for (const int slot : same()) all.push_back(*effectsOf(m_loop, slot));
    return all;
}

QString ClipEffectWindow::clipName(int slot) const
{
    if (slot < 0 || slot >= static_cast<int>(m_places.size())) return {};
    const ClipPlace& place = m_places[static_cast<std::size_t>(slot)];
    const int clip = findClip(m_loop, place);
    if (clip < 0) return {};
    const LoopClip& entry = m_loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)];
    return tr("%1 (bar %2)").arg(entry.pattern).arg(entry.startBar + 1);
}

void ClipEffectWindow::showState(const Loop& loop, const std::vector<ClipPlace>& places)
{
    m_loop = loop;
    // first collect, then set: `places` may be our own list
    std::vector<ClipPlace> existing;
    for (const ClipPlace& place : places)
        if (findClip(m_loop, place) >= 0) existing.push_back(place);
    const bool other = !(existing == m_places);
    m_places = std::move(existing);
    if (other)
    {
        // different clips: the first one is shown, its first effect block is selected
        m_showing = 0;
        m_position = shownChain().series.empty() ? kPositionClip : 0;
    }
    fill();
}

void ClipEffectWindow::selectPosition(int position)
{
    const int number = static_cast<int>(shownChain().series.size());
    const int fresh = position == kPositionOut || (position >= 0 && position < number) ? position : kPositionClip;
    if (fresh == m_position) return;
    m_position = fresh;
    fill();
}

void ClipEffectWindow::showClip(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(m_places.size()) || slot == m_showing) return;
    m_showing = slot;
    m_position = shownChain().series.empty() ? kPositionClip : 0;
    fill();
}

void ClipEffectWindow::fill()
{
    m_filling = true;
    const bool empty = m_places.empty();
    m_showing = empty ? 0 : std::clamp(m_showing, 0, static_cast<int>(m_places.size()) - 1);
    const ClipEffects shown = shownChain();
    const int number = static_cast<int>(shown.series.size());
    if (m_position >= number || (m_position < 0 && m_position != kPositionOut)) m_position = kPositionClip;
    const std::vector<int> with = same();
    const std::vector<ClipEffects> all = sameEffects();
    const bool different = with.size() < m_places.size();

    m_path->setEnabled(!empty);
    {
        const QSignalBlocker rest(m_allOn);
        m_allOn->setEnabled(!empty);
        m_allOn->setTristate(effectsOnState() == Qt::PartiallyChecked);
        m_allOn->setCheckState(effectsOnState());
    }
    m_copyButton->setEnabled(!empty);
    m_pasteButton->setEnabled(!empty && m_remembered.has_value());
    m_resetButton->setEnabled(!empty);

    // --- the header
    if (empty)
    {
        m_header->setText(tr("No clip selected"));
        m_clips->setText(tr("Select one or more clips in the Loop panel"));
    }
    else
    {
        m_header->setText(m_places.size() == 1 ? tr("Signal path — 1 clip") : tr("Signal path — %1 clips").arg(m_places.size()));
        // which ones: basis and bar, at most three by name
        QStringList names;
        for (int i = 0; i < static_cast<int>(m_places.size()) && i < 3; ++i) names << clipName(i);
        if (m_places.size() > 3) names << tr("+ %1 more").arg(m_places.size() - 3);
        m_clips->setText(names.join(QString::fromUtf8(" · ")));
    }

    // --- Showing and the hint: only for different chains (K5 a)
    m_showingName->setVisible(different);
    m_showingSelection->setVisible(different);
    m_hintRow->setVisible(different);
    {
        const QSignalBlocker rest(m_showingSelection);
        m_showingSelection->clear();
        for (int i = 0; i < static_cast<int>(m_places.size()); ++i) m_showingSelection->addItem(clipName(i), i);
        m_showingSelection->setCurrentIndex(m_showing);
    }
    if (different)
    {
        QStringList other;
        for (int i = 0; i < static_cast<int>(m_places.size()); ++i)
            if (std::find(with.begin(), with.end(), i) == with.end()) other << clipName(i);
        const int total = static_cast<int>(m_places.size());
        const QString which =
            other.size() <= 2 ? other.join(QStringLiteral(", ")) : tr("%1 other clips").arg(other.size());
        m_hint->setText((with.size() == 1 ? tr("1 of %1 clips has this path.").arg(total)
                                            : tr("%1 of %2 clips have this path.").arg(with.size()).arg(total)) +
                           QLatin1Char('\n') + tr("Not changed from here: %1").arg(which));
        m_hint->setToolTip(tr("Controls, Add, Move and Remove apply to the clips with the shown path. The others "
                                 "have a different path and stay as they are"));
        m_match->setText(tr("Use this path for all %1").arg(total));
    }

    // --- the row: Clip, the effect blocks of the clip shown, Add, Out
    {
        std::vector<PathBox> boxes;
        boxes.push_back(PathBox{tr("Clip"), tr("dry"), false, false, tr("The clip as its pattern plays it")});
        for (int i = 0; i < number; ++i)
        {
            const ClipEffectBlock& effectBlock = shown.series[static_cast<std::size_t>(i)];
            // the brief value of the clip shown; where one with the same sequence differs, it says "mixed"
            const Brief k = brief(effectBlock, all, static_cast<std::size_t>(i), m_loop);
            // if any value differs — also one the brief value does not show —, the box says so:
            // "≠" in front, amber, and the tooltip names the controls (finding Patrik S119, X5 a)
            const bool deviates = !k.different.isEmpty();
            QStringList help;
            if (!k.on) help << tr("Switched off: it stays in the path and is skipped");
            if (deviates) help << tr("Differs between the clips: %1").arg(k.different.join(QStringLiteral(", ")));
            boxes.push_back(PathBox{k.title, deviates ? QString::fromUtf8("≠ ") + k.value : k.value, false, !k.on,
                                        help.join(QLatin1Char('\n')), deviates});
        }
        boxes.push_back(
            PathBox{tr("Out"), m_peakValue < 0.0 ? QString::fromUtf8("–") : tr("Peak %1").arg(m_peakValue, 0, 'f', 2), false,
                      false, tr("What goes into the mix of the loop")});
        const bool full = number >= kEffectBlocksMax;
        const int selected = m_position == kPositionOut ? number + 1 : m_position < 0 ? 0 : m_position + 1;
        m_path->setBoxes(std::move(boxes), empty ? -1 : selected, !empty && !full,
                           full ? tr("%1 of %1").arg(kEffectBlocksMax) : tr("+ Add"));
    }

    // --- the selected effect block
    const bool selected = !empty && m_position >= 0;
    m_on->setVisible(selected);
    m_moveEffectBlockLeft->setVisible(selected);
    m_moveEffectBlockRight->setVisible(selected);
    m_removeEffectBlock->setVisible(selected);
    m_moveEffectBlockLeft->setEnabled(selected && m_position > 0);
    m_moveEffectBlockRight->setEnabled(selected && m_position + 1 < number);
    if (selected)
    {
        const auto slot = static_cast<std::size_t>(m_position);
        m_on->setText(brief(shown.series[slot]).title);
        int on = 0;
        for (const ClipEffects& e : all)
            if (brief(e.series[slot]).on) ++on;
        const QSignalBlocker rest(m_on);
        // partly on: the check box shows it; a click then enables all
        m_on->setTristate(on > 0 && on < static_cast<int>(all.size()));
        m_on->setCheckState(on == 0 ? Qt::Unchecked : on == static_cast<int>(all.size()) ? Qt::Checked : Qt::PartiallyChecked);
        m_pages->setCurrentIndex(static_cast<int>(shown.series[slot].index()) + 1);
    }
    else
    {
        m_pages->setCurrentIndex(kPageEmpty);
        m_emptyText->setText(
            empty        ? QString()
            : number == 0 ? tr("No effects on this clip. + Add puts a Filter, Distortion, Echo, Reverb or Sidechain into the path.")
                        : tr("Click a block in the path to see its controls."));
    }

    // --- the controls: the value of the clip shown; if one with the same sequence differs, it says "mixed"
    for (const Control& control : m_controls)
    {
        const double first = control.read(shown);
        const bool same = std::all_of(all.begin(), all.end(), [&](const ClipEffects& e) {
            return std::lround(control.read(e) * control.factor) == std::lround(first * control.factor);
        });
        const QSignalBlocker rest(control.slider);
        control.slider->setValue(static_cast<int>(std::lround(first * control.factor)));
        control.display->setText(empty ? QString() : same ? control.text(first) : tr("mixed"));
    }
    {
        const ClipEcho* echo = effectBlock<ClipEcho>(shown);
        const EchoTime first = echo != nullptr ? echo->time : ClipEcho{}.time;
        const bool same = std::all_of(all.begin(), all.end(), [&](const ClipEffects& e) {
            const ClipEcho* otherOne = effectBlock<ClipEcho>(e);
            return otherOne == nullptr || otherOne->time == first;
        });
        const QSignalBlocker rest(m_time);
        m_time->setCurrentIndex(same ? m_time->findData(static_cast<int>(first)) : -1);
        // the time in milliseconds, at the tempo of the loop
        m_timeMs->setText(empty || !same || m_loop.bpm <= 0.0
                              ? QString()
                              : tr("%1 ms").arg(std::lround(echoBeats(first) * 60000.0 / m_loop.bpm)));
    }
    {
        const ClipFilter* filter = effectBlock<ClipFilter>(shown);
        const FilterKind first = filter != nullptr ? filter->kind : FilterKind::LowPass;
        const bool same = std::all_of(all.begin(), all.end(), [&](const ClipEffects& e) {
            const ClipFilter* other = effectBlock<ClipFilter>(e);
            return other == nullptr || other->kind == first;
        });
        const QSignalBlocker rest(m_filterKind);
        m_filterKind->setCurrentIndex(same ? m_filterKind->findData(static_cast<int>(first)) : -1);
    }
    {
        // Sidechain (15l): None and every channel except that of the clip shown, by name
        const ClipSidechain* sidechain = effectBlock<ClipSidechain>(shown);
        const int first = sidechain != nullptr ? sidechain->channel : 0;
        const bool same = std::all_of(all.begin(), all.end(), [&](const ClipEffects& e) {
            const ClipSidechain* other = effectBlock<ClipSidechain>(e);
            return other == nullptr || other->channel == first;
        });
        const int own = empty ? -1 : m_places[static_cast<std::size_t>(m_showing)].channel;
        const QSignalBlocker rest(m_controlChannel);
        m_controlChannel->clear();
        m_controlChannel->addItem(tr("None"), 0);
        for (std::size_t k = 0; k < m_loop.channels.size(); ++k)
            if (static_cast<int>(k) != own) m_controlChannel->addItem(m_loop.channels[k].name, m_loop.channels[k].id);
        // an id that no longer exists stays visible
        if (first > 0 && channelWithId(m_loop, first) < 0) m_controlChannel->addItem(tr("(channel missing)"), first);
        m_controlChannel->setCurrentIndex(same ? m_controlChannel->findData(first) : -1);
        // whether the clip shown gets a signal — or why not
        QString hint;
        if (sidechain != nullptr && same && first > 0 && own >= 0)
        {
            if (channelWithId(m_loop, first) < 0)
                hint = tr("This channel is not in the loop any more — no signal.");
            else if (controlChannel(m_loop, own, ClipEffectBlock(*sidechain)) < 0)
                hint = tr("No signal: that channel is itself controlled by this one (a loop).");
        }
        m_controlHint->setText(hint);
        m_controlHint->setVisible(!hint.isEmpty());
    }
    m_filling = false;
}

bool ClipEffectWindow::notify(const Loop& fresh)
{
    if (fresh == m_loop)
    {
        fill();  // a control may be set differently from the clips
        return false;
    }
    m_loop = fresh;
    fill();
    Q_EMIT edited(fresh, tr("Clip effects"));
    return true;
}

Qt::CheckState ClipEffectWindow::effectsOnState() const
{
    int on = 0;
    int out = 0;
    for (const ClipPlace& place : m_places)
    {
        const int clip = findClip(m_loop, place);
        if (clip < 0) continue;
        (m_loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)].effectsOn ? on : out) += 1;
    }
    return out == 0 ? Qt::Checked : on == 0 ? Qt::Unchecked : Qt::PartiallyChecked;
}

bool ClipEffectWindow::setEffectsOn(bool on)
{
    if (m_places.empty()) return false;
    Loop fresh = m_loop;
    bool changed = false;
    for (const ClipPlace& place : m_places) changed = lumi::loop::setEffectsOn(fresh, place, on) || changed;
    if (!changed)
    {
        fill();
        return false;
    }
    m_loop = fresh;
    fill();
    Q_EMIT edited(fresh, on ? tr("Effects on") : tr("Effects off"));
    return true;
}

bool ClipEffectWindow::change(const std::function<void(ClipEffects&)>& what)
{
    if (m_places.empty()) return false;
    Loop fresh = m_loop;
    for (const int slot : same())
    {
        const ClipPlace& place = m_places[static_cast<std::size_t>(slot)];
        const int clip = findClip(fresh, place);
        if (clip < 0) continue;
        what(fresh.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)].effects);
    }
    return notify(fresh);
}

bool ClipEffectWindow::changeAll(const std::function<void(ClipEffects&)>& what)
{
    if (m_places.empty()) return false;
    Loop fresh = m_loop;
    for (const ClipPlace& place : m_places)
    {
        const int clip = findClip(fresh, place);
        if (clip < 0) continue;
        what(fresh.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)].effects);
    }
    return notify(fresh);
}

bool ClipEffectWindow::newEffectBlock(const ClipEffectBlock& effectBlock)
{
    if (m_places.empty()) return false;
    const int number = static_cast<int>(shownChain().series.size());
    if (number >= kEffectBlocksMax) return false;
    // after the selected one: with Clip at the front, with Out at the back
    const int slot = m_position == kPositionOut ? number : m_position < 0 ? 0 : std::min(m_position + 1, number);
    ClipEffectBlock fresh = effectBlock;
    onFlagOf(fresh) = true;  // whoever fetches an effect block wants to hear it
    m_position = slot;   // before the change: the display should already show the new one
    return change([&fresh, slot](ClipEffects& e) { e.series.insert(e.series.begin() + slot, fresh); });
}

bool ClipEffectWindow::moveEffectBlock(int from, int to)
{
    const int number = static_cast<int>(shownChain().series.size());
    if (from < 0 || from >= number || to < 0 || to >= number) return false;
    m_position = to;
    if (from == to)
    {
        fill();
        return true;
    }
    (void)change([from, to](ClipEffects& e) {
        const ClipEffectBlock effectBlock = e.series[static_cast<std::size_t>(from)];
        e.series.erase(e.series.begin() + from);
        e.series.insert(e.series.begin() + to, effectBlock);
    });
    return true;
}

bool ClipEffectWindow::shiftEffectBlock(int direction)
{
    if (m_position < 0) return false;
    const int target = m_position + (direction < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(shownChain().series.size())) return false;
    return moveEffectBlock(m_position, target);
}

bool ClipEffectWindow::removeEffectBlock()
{
    const int number = static_cast<int>(shownChain().series.size());
    if (m_position < 0 || m_position >= number) return false;
    const int slot = m_position;
    // afterwards the one that moves into its place is selected — or the one before it, or the Clip box
    m_position = number <= 1 ? kPositionClip : std::min(slot, number - 2);
    return change([slot](ClipEffects& e) { e.series.erase(e.series.begin() + slot); });
}

bool ClipEffectWindow::match()
{
    if (m_places.empty()) return false;
    const ClipEffects shown = shownChain();
    return changeAll([&shown](ClipEffects& e) { e = shown; });
}

void ClipEffectWindow::showAddMenu(QPoint bottom)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("fxAddBlockMenu"));
    connect(menu.addAction(tr("Filter")), &QAction::triggered, this, [this] { (void)newEffectBlock(ClipFilter{}); });
    connect(menu.addAction(tr("Distortion")), &QAction::triggered, this, [this] { (void)newEffectBlock(ClipDistortion{}); });
    connect(menu.addAction(tr("Echo")), &QAction::triggered, this, [this] { (void)newEffectBlock(ClipEcho{}); });
    connect(menu.addAction(tr("Reverb")), &QAction::triggered, this, [this] { (void)newEffectBlock(ClipHall{}); });
    connect(menu.addAction(tr("Sidechain")), &QAction::triggered, this, [this] { (void)newEffectBlock(ClipSidechain{}); });
    lumi::ui::showMenu(menu, m_path->mapToGlobal(bottom));
}

bool ClipEffectWindow::copy()
{
    if (m_places.empty()) return false;
    m_remembered = shownChain();
    m_pasteButton->setEnabled(true);
    return true;
}

bool ClipEffectWindow::paste()
{
    if (!m_remembered.has_value()) return false;
    return changeAll([this](ClipEffects& e) { e = *m_remembered; });
}

bool ClipEffectWindow::reset()
{
    return changeAll([](ClipEffects& e) { e = ClipEffects{}; });
}

void ClipEffectWindow::setPeak(double peak)
{
    const QString text = peak < 0.0 ? QStringLiteral("–") : QString::number(peak, 'f', 2);
    if (text == m_peak->text()) return;
    m_peak->setText(text);
    // above 1 the sum clips (L6 a)
    m_peak->setStyleSheet(peak > 1.0 ? QStringLiteral("color: #e05050; font-weight: bold;") : QString());
    // the Out box shows it too — only its value is set anew: the peak arrives continuously
    // while someone is dragging or has a selection open
    m_peakValue = peak;
    m_path->setBoxValue(static_cast<int>(m_path->boxes().size()) - 1,
                          peak < 0.0 ? QString::fromUtf8("–") : tr("Peak %1").arg(peak, 0, 'f', 2));
}

}  // namespace lumi::loop
