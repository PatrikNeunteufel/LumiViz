/**
 * @file LoudnessDialog.cpp
 * @brief Composer: the Match loudness dialog (§9g, G5)
 */

#include "composer/LoudnessDialog.hpp"

#include "audio/IAudioEngine.hpp"
#include "composer/Editing.hpp"
#include "composer/Session.hpp"
#include "loop/SoundGenerator.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumi::composer
{

namespace
{

enum Column : int
{
    kColumnChannel = 0,
    kColumnClip,
    kColumnLoudness,
    kColumnPeak,
    kColumnGain,
    kColumnSuggestion,
    kColumnPlay,
    kColumnCount
};

/// A value in dB with sign, like the marker in the clip ("+6.0 dB").
QString dbText(double db)
{
    const double rounded = std::round(db * 10.0) / 10.0;
    return (rounded > 0.0 ? QStringLiteral("+") : QString()) + QString::number(rounded, 'f', 1) +
           QStringLiteral(" dB");
}

QIcon colorIcon(std::int32_t color)
{
    QPixmap image(12, 12);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setPen(Qt::NoPen);
    p.setBrush(color >= 0 ? QColor::fromRgb(static_cast<QRgb>(color)) : QColor(Qt::gray));
    p.drawRoundedRect(QRectF(1, 1, 10, 10), 2, 2);
    return QIcon(image);
}

}  // namespace

LoudnessDialog::LoudnessDialog(Session& session, IAudioEngine* engine, Edit edit, QWidget* parent)
    : QDialog(parent),
      m_session(&session),
      m_engine(engine),
      m_edit(std::move(edit)),
      m_matching(session.composition()),
      m_percent(std::make_shared<std::atomic<int>>(0))
{
    setObjectName(QStringLiteral("composerMatchLoudness"));
    setModal(false);
    const QString name = session.file().isEmpty() ? tr("untitled") : QFileInfo(session.file()).completeBaseName();
    setWindowTitle(tr("Match loudness – %1").arg(name));
    if (m_engine != nullptr && m_engine->getSampleRate() > 0) m_rate = m_engine->getSampleRate();
    m_applied = session.composition();

    auto* root = new QVBoxLayout(this);

    // --- top: Target and Measure again
    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel(tr("Target:"), this));
    m_target = new QComboBox(this);
    m_target->setObjectName(QStringLiteral("matchTarget"));
    m_target->setToolTip(tr("What the others are matched to. A clip: it keeps 0 dB, every other clip gets "
                          "the difference of its loudness. Fixed level: every clip is matched to the "
                          "loudness on the right."));
    top->addWidget(m_target, 1);
    m_fixedLufs = new QDoubleSpinBox(this);
    m_fixedLufs->setObjectName(QStringLiteral("matchFixedLufs"));
    m_fixedLufs->setRange(-40.0, -5.0);
    m_fixedLufs->setDecimals(1);
    m_fixedLufs->setSingleStep(0.5);
    m_fixedLufs->setSuffix(tr(" LUFS"));
    m_fixedLufs->setKeyboardTracking(false);
    top->addWidget(m_fixedLufs);
    m_remeasure = new QPushButton(tr("Measure again"), this);
    m_remeasure->setObjectName(QStringLiteral("matchMeasureAgain"));
    m_remeasure->setToolTip(tr("Measure every clip again, also songs LumiViz remembered."));
    top->addWidget(m_remeasure);
    root->addLayout(top);

    // --- the rows
    m_table = new QTableWidget(this);
    m_table->setObjectName(QStringLiteral("matchTable"));
    m_table->setColumnCount(kColumnCount);
    m_table->setHorizontalHeaderLabels(
        {tr("Channel"), tr("Clip"), tr("Loudness"), tr("Peak"), tr("Gain"), tr("Suggested"), QString()});
    m_table->verticalHeader()->hide();
    // the marked row is bold (a selection does not draw cleanly over the sliders)
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    QHeaderView* header = m_table->horizontalHeader();
    for (int s : {kColumnChannel, kColumnLoudness, kColumnPeak, kColumnSuggestion})
        header->setSectionResizeMode(s, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(kColumnClip, QHeaderView::Stretch);
    header->setSectionResizeMode(kColumnGain, QHeaderView::Fixed);
    header->setSectionResizeMode(kColumnPlay, QHeaderView::Fixed);
    m_table->setColumnWidth(kColumnGain, 190);
    m_table->setColumnWidth(kColumnPlay, 36);
    m_table->horizontalHeaderItem(kColumnLoudness)
        ->setToolTip(tr("Loudness of what the clip plays, after EBU R128, without its level curve and gain"));
    m_table->horizontalHeaderItem(kColumnPeak)->setToolTip(tr("Highest sample of what the clip plays"));
    root->addWidget(m_table, 1);
    m_warning = new QLabel(this);
    m_warning->setObjectName(QStringLiteral("matchWarning"));
    m_warning->setWordWrap(true);
    m_warning->setStyleSheet(QStringLiteral("color: #d8b400;"));
    m_warning->hide();
    root->addWidget(m_warning);

    // --- bottom
    auto* bottom = new QHBoxLayout();
    m_suggestions = new QPushButton(tr("Use suggestions"), this);
    m_suggestions->setObjectName(QStringLiteral("matchUseSuggestions"));
    m_suggestions->setToolTip(tr("Set every measured clip to its suggested gain. Nothing is kept before OK."));
    bottom->addWidget(m_suggestions);
    m_from = new QPushButton(this);
    m_from->setObjectName(QStringLiteral("matchListenAB"));
    m_from->setCheckable(true);
    m_from->setToolTip(tr("Switch what you hear while the Composer plays: A = the gains from before this "
                        "dialog, B = the gains in the dialog."));
    bottom->addWidget(m_from);
    bottom->addStretch(1);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("matchCancel"));
    bottom->addWidget(cancel);
    m_ok = new QPushButton(tr("OK"), this);
    m_ok->setObjectName(QStringLiteral("matchOk"));
    m_ok->setDefault(true);
    bottom->addWidget(m_ok);
    root->addLayout(bottom);

    connect(m_ok, &QPushButton::clicked, this, &LoudnessDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &LoudnessDialog::reject);
    connect(m_suggestions, &QPushButton::clicked, this, &LoudnessDialog::takeSuggestions);
    connect(m_from, &QPushButton::toggled, this, [this](bool a) { listenBefore(a); });
    connect(m_remeasure, &QPushButton::clicked, this, &LoudnessDialog::remeasure);
    connect(m_target, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        m_targetByHand = true;
        m_matching.setTarget(index < static_cast<int>(m_matching.rows().size()) ? index : -1);
        rememberTargetChoice();
        showAll();
    });
    connect(m_fixedLufs, &QDoubleSpinBox::valueChanged, this, [this](double lufs) {
        if (m_filling) return;
        m_matching.setFixedLufs(lufs);
        rememberTargetChoice();
        showAll();
    });
    connect(&session, &Session::compositionEdited, this, &LoudnessDialog::whenCompositionEdited);
    connect(&session, &Session::compositionChanged, this, &LoudnessDialog::whenCompositionChanged);

    // progress of the running measurement, ten times per second
    auto* clock = new QTimer(this);
    clock->setInterval(100);
    connect(clock, &QTimer::timeout, this, [this] {
        if (!m_running) return;
        for (std::size_t i = 0; i < m_matching.rows().size(); ++i)
            if (m_matching.rows()[i].isSameClip(m_inProgress) && !m_matching.rows()[i].measurement.has_value())
                showRow(static_cast<int>(i));
    });
    clock->start();

    // the last choice (L3 a): Fixed level with value — otherwise the loudest clip
    const QSettings settings;
    const bool fixed = settings.value(QLatin1String(kSettingFixed), false).toBool();
    m_matching.setFixedLufs(settings.value(QLatin1String(kSettingLufs), kMatchingFixedLufs).toDouble());
    m_matching.setTarget(fixed ? -1 : 0);
    m_targetByHand = fixed;

    buildTable();
    resize(760, std::min(560, 170 + 30 * static_cast<int>(m_matching.rows().size())));

    // measure: everything that has no value yet
    for (const MatchingRow& z : m_matching.rows())
        if (std::none_of(m_waiting.begin(), m_waiting.end(), [&](const MatchingRow& w) { return w.isSameClip(z); }))
            m_waiting.push_back(z);
    QTimer::singleShot(0, this, &LoudnessDialog::measureNext);
}

LoudnessDialog::~LoudnessDialog()
{
    haltMeasurement();
    if (!m_done) redo();  // closed, without OK and without Cancel
    (void)m_remembered.write();
}

// =============================================================================
// User interface
// =============================================================================

void LoudnessDialog::buildTable()
{
    m_filling = true;
    const auto& rows = m_matching.rows();
    m_table->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
    {
        const MatchingRow& z = rows[static_cast<std::size_t>(i)];
        auto* channel = new QTableWidgetItem(colorIcon(z.color), z.channelName);
        auto* clip = new QTableWidgetItem(z.name() + (z.loop ? tr(" (loop)") : QString()));
        clip->setToolTip(QFileInfo(z.file).absoluteFilePath());
        m_table->setItem(i, kColumnChannel, channel);
        m_table->setItem(i, kColumnClip, clip);
        m_table->setItem(i, kColumnLoudness, new QTableWidgetItem);
        m_table->setItem(i, kColumnPeak, new QTableWidgetItem);
        m_table->setItem(i, kColumnSuggestion, new QTableWidgetItem);

        // Gain: slider in tenths, next to it the value
        auto* field = new QWidget(m_table);
        auto* series = new QHBoxLayout(field);
        series->setContentsMargins(4, 0, 4, 0);
        auto* slider = new QSlider(Qt::Horizontal, field);
        slider->setObjectName(QStringLiteral("matchGainSlider"));
        slider->setRange(static_cast<int>(kGainMinDb * 10), static_cast<int>(kGainMaxDb * 10));
        slider->setMinimumWidth(110);
        auto* value = new QLabel(field);
        value->setObjectName(QStringLiteral("matchGainValue"));
        value->setMinimumWidth(62);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        series->addWidget(slider, 1);
        series->addWidget(value);
        connect(slider, &QSlider::valueChanged, this, [this, i](int tenths) {
            if (!m_filling) setGain(i, tenths / 10.0);
        });
        m_table->setCellWidget(i, kColumnGain, field);

        auto* play = new QToolButton(m_table);
        play->setObjectName(QStringLiteral("matchPlay"));
        play->setText(QStringLiteral("▶"));
        play->setToolTip(tr("Play from the middle of this clip"));
        connect(play, &QToolButton::clicked, this, [this, i] { playRow(i); });
        m_table->setCellWidget(i, kColumnPlay, play);
    }
    m_filling = false;
    showAll();
}

void LoudnessDialog::fillTarget()
{
    m_filling = true;
    m_target->clear();
    for (const MatchingRow& z : m_matching.rows())
    {
        QString text = z.channelName + QStringLiteral(" · ") + z.name();
        if (z.measurement.has_value() && !z.measurement->silence)
            text += QStringLiteral(" (%1 LUFS)").arg(QString::number(z.measurement->lufs, 'f', 1));
        m_target->addItem(colorIcon(z.color), text);
    }
    m_target->addItem(tr("Fixed level"));
    const int target = m_matching.target();
    m_target->setCurrentIndex(target >= 0 ? target : m_target->count() - 1);
    m_fixedLufs->setValue(m_matching.fixedLufs());
    m_fixedLufs->setVisible(target < 0);
    m_filling = false;
}

void LoudnessDialog::showRow(int i)
{
    if (i < 0 || i >= m_table->rowCount()) return;
    const MatchingRow& z = m_matching.rows()[static_cast<std::size_t>(i)];
    const bool isWaiting = std::any_of(m_waiting.begin(), m_waiting.end(),
                                    [&](const MatchingRow& w) { return w.isSameClip(z); });
    QString loudness;
    QString peak;
    if (z.measurement.has_value())
    {
        loudness = z.measurement->silence ? tr("silent") : QStringLiteral("%1 LUFS").arg(QString::number(z.measurement->lufs, 'f', 1));
        peak = z.measurement->silence && z.measurement->peakDb <= audio::kLufsSilence ? QStringLiteral("–") : dbText(z.measurement->peakDb);
    }
    else if (z.measurementFailed)
        loudness = tr("not readable");
    else if (m_running && z.isSameClip(m_inProgress))
        loudness = tr("Measuring… %1 %").arg(m_percent->load());
    else if (isWaiting)
        loudness = tr("Waiting…");
    m_table->item(i, kColumnLoudness)->setText(loudness);
    m_table->item(i, kColumnPeak)->setText(peak);

    // the suggestion; yellow with a warning sign if the peak would exceed 0 dB (L4 a)
    QTableWidgetItem* suggestion = m_table->item(i, kColumnSuggestion);
    const std::optional<double> v = m_matching.suggestion(i);
    const std::optional<double> peakAfter = m_matching.peakWithSuggestion(i);
    const bool warns = peakAfter.has_value() && *peakAfter > 0.0;
    QString text = v.has_value() ? dbText(*v) : QString();
    if (v.has_value() && i == m_matching.target()) text += tr(" (target)");
    if (warns) text = QStringLiteral("⚠ ") + text;
    suggestion->setText(text);
    suggestion->setForeground(warns ? QBrush(QColor(0xd8, 0xb4, 0x00)) : QBrush());

    // gray: channel or clip off — it is measured anyway
    const QBrush textBrush = z.isPlaying ? QBrush() : QBrush(palette().color(QPalette::Disabled, QPalette::Text));
    for (int s : {kColumnChannel, kColumnClip, kColumnLoudness, kColumnPeak})
    {
        QTableWidgetItem* cell = m_table->item(i, s);
        cell->setForeground(textBrush);
        QFont f = m_table->font();
        f.setBold(i == m_marked);  // the clip next to whose gain the dialog was opened
        cell->setFont(f);
    }
    m_table->item(i, kColumnClip)->setToolTip(QFileInfo(z.file).absoluteFilePath() +
                                                (z.isPlaying ? QString() : tr("\nThe clip or its channel is off.")));

    if (auto* field = m_table->cellWidget(i, kColumnGain))
    {
        auto* slider = field->findChild<QSlider*>();
        auto* value = field->findChild<QLabel*>();
        const bool wasFilling = m_filling;
        m_filling = true;
        slider->setValue(static_cast<int>(std::lround(z.gainDb * 10.0)));
        m_filling = wasFilling;
        value->setText(dbText(z.gainDb));
        QFont f = value->font();
        f.setBold(z.gainDb != z.gainBeforeDb);  // changed in the dialog
        value->setFont(f);
        value->setToolTip(z.gainDb != z.gainBeforeDb ? tr("Before: %1").arg(dbText(z.gainBeforeDb)) : QString());
    }
}

void LoudnessDialog::showAll()
{
    fillTarget();
    for (int i = 0; i < m_table->rowCount(); ++i) showRow(i);
    const QString warn = warnText();
    m_warning->setText(warn);
    m_warning->setVisible(!warn.isEmpty());
    m_from->setText(m_before ? tr("Hearing: A (before)") : tr("Hearing: B (dialog)"));
    bool suggestionPresent = false;
    for (int i = 0; i < m_table->rowCount(); ++i) suggestionPresent = suggestionPresent || m_matching.suggestion(i).has_value();
    m_suggestions->setEnabled(suggestionPresent);
}

QString LoudnessDialog::warnText() const
{
    QStringList sentences;
    const bool limiter = m_session == nullptr || m_session->composition().limiter;
    for (int i = 0; i < static_cast<int>(m_matching.rows().size()); ++i)
    {
        const std::optional<double> peak = m_matching.peakWithSuggestion(i);
        if (!peak.has_value() || *peak <= 0.0) continue;
        const QString name = m_matching.rows()[static_cast<std::size_t>(i)].name();
        sentences << (limiter ? tr("%1: peak would reach %2 – the limiter keeps it below 0 dB.")
                           : tr("%1: peak would reach %2 – with Limiter off it will clip."))
                      .arg(name, dbText(*peak));
    }
    return sentences.join(QLatin1Char('\n'));
}

// =============================================================================
// Operation
// =============================================================================

void LoudnessDialog::setTargetClip(int channel, int clip)
{
    const int row = m_matching.rowOf(channel, clip);
    if (row < 0) return;
    m_matching.setTarget(row);
    m_targetByHand = true;
    mark(channel, clip);
}

void LoudnessDialog::mark(int channel, int clip)
{
    m_marked = m_matching.rowOf(channel, clip);
    if (m_marked >= 0) m_table->scrollToItem(m_table->item(m_marked, kColumnClip));
    showAll();
}

bool LoudnessDialog::isMeasuring() const
{
    return m_running || !m_waiting.empty();
}

void LoudnessDialog::setGain(int row, double db)
{
    if (row < 0 || row >= static_cast<int>(m_matching.rows().size())) return;
    MatchingRow& z = m_matching.rows()[static_cast<std::size_t>(row)];
    const double fresh = std::clamp(std::round(db * 10.0) / 10.0, kGainMinDb, kGainMaxDb);
    if (fresh == z.gainDb) return;
    z.gainDb = fresh;
    showRow(row);
    showPreview();
}

void LoudnessDialog::takeSuggestions()
{
    if (m_matching.applySuggestions() == 0) return;
    showAll();
    showPreview();
}

void LoudnessDialog::listenBefore(bool previous)
{
    if (m_from->isChecked() != previous)
    {
        const QSignalBlocker silent(m_from);
        m_from->setChecked(previous);
    }
    if (m_before == previous) return;
    m_before = previous;
    showAll();
    showPreview();
}

void LoudnessDialog::playRow(int row)
{
    if (m_session == nullptr || !m_session->loaded()) return;
    if (row < 0 || row >= static_cast<int>(m_matching.rows().size())) return;
    const MatchingRow& z = m_matching.rows()[static_cast<std::size_t>(row)];
    const Composition& k = m_session->composition();
    if (z.channel >= static_cast<int>(k.channels.size())) return;
    const auto& clips = k.channels[static_cast<std::size_t>(z.channel)].clips;
    if (z.clip >= static_cast<int>(clips.size())) return;
    const Clip& clip = clips[static_cast<std::size_t>(z.clip)];
    m_session->jumpTo(clip.startMs + clip.durationMs() / 2);
    if (!m_session->running()) m_session->play();
}

void LoudnessDialog::remeasure()
{
    haltMeasurement();
    m_waiting.clear();
    for (MatchingRow& z : m_matching.rows())
    {
        if (!z.loop) m_remembered.forget(z.file);
        z.measurement.reset();
        z.measurementFailed = false;
        if (std::none_of(m_waiting.begin(), m_waiting.end(), [&](const MatchingRow& w) { return w.isSameClip(z); }))
            m_waiting.push_back(z);
    }
    showAll();
    measureNext();
}

void LoudnessDialog::rememberTargetChoice() const
{
    QSettings settings;
    settings.setValue(QLatin1String(kSettingFixed), m_matching.target() < 0);
    settings.setValue(QLatin1String(kSettingLufs), m_matching.fixedLufs());
}

// =============================================================================
// Preview, OK, Cancel
// =============================================================================

void LoudnessDialog::set(const Composition& fresh)
{
    // the session reports "edited" while the call is still running — that is
    // then the dialog itself, not a change from outside
    m_settingItself = true;
    m_session->applyComposition(fresh);
    m_settingItself = false;
    m_applied = m_session->composition();
}

void LoudnessDialog::showPreview()
{
    if (m_done || m_session == nullptr || !m_session->loaded()) return;
    set(m_matching.withGains(m_session->composition(), !m_before));
}

void LoudnessDialog::redo()
{
    if (m_session == nullptr || !m_session->loaded()) return;
    set(m_matching.withGains(m_session->composition(), false));
}

void LoudnessDialog::whenCompositionEdited()
{
    if (m_settingItself || m_done || m_session == nullptr || same(m_session->composition(), m_applied)) return;
    // from outside (e.g. Ctrl+Z): read the list again (G5-2 a)
    const std::vector<int> fresh = m_matching.reread(m_session->composition());
    for (int i : fresh)
    {
        const MatchingRow& z = m_matching.rows()[static_cast<std::size_t>(i)];
        const bool alreadyPresent = (m_running && z.isSameClip(m_inProgress)) ||
                             std::any_of(m_waiting.begin(), m_waiting.end(),
                                         [&](const MatchingRow& w) { return w.isSameClip(z); });
        if (!alreadyPresent) m_waiting.push_back(z);
    }
    if (m_marked >= static_cast<int>(m_matching.rows().size())) m_marked = -1;
    m_applied = m_session->composition();
    buildTable();
    showPreview();
    if (!m_running) measureNext();
}

void LoudnessDialog::whenCompositionChanged()
{
    // a different composition (or none): this one no longer exists
    m_done = true;
    haltMeasurement();
    QDialog::reject();
}

void LoudnessDialog::accept()
{
    if (m_done) return;
    haltMeasurement();
    rememberTargetChoice();
    if (m_session != nullptr && m_session->loaded())
    {
        // first silently back to before — then ONE step with all gains
        redo();
        m_done = true;
        if (m_matching.changed() && m_edit)
            m_edit(m_matching.withGains(m_session->composition(), true), tr("Match loudness"));
    }
    m_done = true;
    (void)m_remembered.write();
    QDialog::accept();
}

void LoudnessDialog::reject()
{
    if (m_done)
    {
        QDialog::reject();
        return;
    }
    haltMeasurement();
    rememberTargetChoice();
    redo();
    m_done = true;
    (void)m_remembered.write();
    QDialog::reject();
}

// =============================================================================
// Measuring (G5-3 a)
// =============================================================================

void LoudnessDialog::measureNext()
{
    if (m_running || m_done) return;
    while (!m_waiting.empty())
    {
        const MatchingRow what = m_waiting.front();
        m_waiting.erase(m_waiting.begin());
        // a song LumiViz already knows
        if (!what.loop)
            if (const std::optional<audio::Loudness> present = m_remembered.fetch(what.file, what.onsetMs, what.durationMs, m_rate))
            {
                takeResult(what, present);
                continue;
            }
        if (m_engine == nullptr)
        {
            takeResult(what, std::nullopt);
            continue;
        }
        // a loop: prepare in the user interface thread, compute in a thread of its own
        std::shared_ptr<const loop::Program> program;
        if (what.loop)
        {
            program = prepareLoop(what.file, *m_engine, m_rate);
            if (program == nullptr)
            {
                takeResult(what, std::nullopt);
                continue;
            }
        }
        m_inProgress = what;
        m_running = true;
        const int nr = ++m_runId;
        m_percent->store(0);
        m_cancel = std::make_shared<std::atomic<bool>>(false);
        IAudioEngine* engine = m_engine;
        const int rate = m_rate;
        auto cancel = m_cancel;
        auto percent = m_percent;
        m_thread = std::thread([this, nr, what, program, engine, rate, cancel, percent] {
            const MeasurementProgress notify = [cancel, percent](double share) {
                percent->store(static_cast<int>(share * 100.0));
                return !cancel->load();
            };
            std::optional<audio::Loudness> result = what.loop
                                                   ? measureLoop(program, rate, notify)
                                                   : measureSong(*engine, what.file, what.onsetMs, what.durationMs, rate, notify);
            if (cancel->load()) return;
            QMetaObject::invokeMethod(
                this,
                [this, nr, what, result] {
                    // cancelled and a new measurement already under way: does not count
                    if (nr != m_runId || !m_running) return;
                    if (m_thread.joinable()) m_thread.join();
                    m_running = false;
                    takeResult(what, result);
                    measureNext();
                },
                Qt::QueuedConnection);
        });
        showAll();
        return;
    }
    (void)m_remembered.write();
    showAll();
    Q_EMIT measurementDone();
}

void LoudnessDialog::takeResult(const MatchingRow& what, std::optional<audio::Loudness> result)
{
    if (result.has_value() && !what.loop) m_remembered.remember(what.file, what.onsetMs, what.durationMs, m_rate, *result);
    for (MatchingRow& z : m_matching.rows())
    {
        if (!z.isSameClip(what)) continue;
        z.measurement = result;
        z.measurementFailed = !result.has_value();
    }
    // as long as nobody has selected a target, it is the loudest (L3 a)
    if (!m_targetByHand)
    {
        const int loudness = m_matching.loudest();
        if (loudness >= 0) m_matching.setTarget(loudness);
    }
    showAll();
}

void LoudnessDialog::haltMeasurement()
{
    if (m_cancel != nullptr) m_cancel->store(true);
    if (m_thread.joinable()) m_thread.join();
    m_running = false;
    ++m_runId;  // a result that has already been sent no longer counts
}

}  // namespace lumi::composer
