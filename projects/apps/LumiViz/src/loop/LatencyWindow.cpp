/**
 * @file LatencyWindow.cpp
 * @brief Loop: the Measure latency window (stage 15k-1, S169)
 */

#include "loop/LatencyWindow.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace lumi::loop
{

namespace
{

constexpr int kIntervalMs = 30;

}  // namespace

LatencyWindow::LatencyWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopMeasureLatency"));
    setWindowTitle(tr("Measure latency"));
    auto* outer = new QVBoxLayout(this);
    auto* instructions = new QLabel(tr("Hold the microphone near a speaker (or connect the output to the input), then "
                                    "Measure. Five clicks are played and found again in the recording."),
                                 this);
    instructions->setWordWrap(true);
    outer->addWidget(instructions);
    m_text = new QLabel(this);
    m_text->setObjectName(QStringLiteral("latencyResult"));
    m_text->setWordWrap(true);
    outer->addWidget(m_text);
    m_measure = new QPushButton(tr("Measure"), this);
    m_measure->setObjectName(QStringLiteral("latencyMeasure"));
    m_take = new QPushButton(tr("Use"), this);
    m_take->setObjectName(QStringLiteral("latencyUse"));
    m_take->setToolTip(tr("Remember this latency for this input and output, and use it"));
    auto* cancel = new QPushButton(tr("Cancel"), this);
    auto* foot = new QHBoxLayout;
    foot->addWidget(m_measure);
    foot->addStretch(1);
    foot->addWidget(m_take);
    foot->addWidget(cancel);
    outer->addLayout(foot);
    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &LatencyWindow::bar);
    connect(m_measure, &QPushButton::clicked, this, [this] { (void)startMeasurement(); });
    connect(m_take, &QPushButton::clicked, this, [this] { (void)take(); });
    connect(cancel, &QPushButton::clicked, this, &QWidget::close);
    resize(420, 160);
    showState();
}

LatencyWindow::~LatencyWindow()
{
    if (isMeasuring()) finish();
}

void LatencyWindow::set(IAudioEngine* engine, int input, const QString& inputName, const QString& output)
{
    if (isMeasuring()) finish();
    m_engine = engine;
    m_input = input;
    m_inputName = inputName;
    m_output = output;
    m_result = {};
    m_message.clear();
    showState();
}

bool LatencyWindow::startMeasurement()
{
    if (m_engine == nullptr || isMeasuring()) return false;
    m_result = {};
    m_message.clear();
    const int rate = m_engine->getSampleRate();
    auto provider = std::make_unique<ClickProvider>(rate);
    const AudioStreamHandle mixer = m_engine->createMixer();
    if (mixer == INVALID_STREAM)
    {
        m_message = tr("Could not open the output.");
        showState();
        return false;
    }
    const AudioStreamHandle source = m_engine->mixerAddGenerator(mixer, provider.get());
    if (source == INVALID_STREAM)
    {
        m_engine->freeStream(mixer);
        m_message = tr("Could not open the output.");
        showState();
        return false;
    }
    // first the input, then the clicks: the clock is the position of the click provider
    ClickProvider* clock = provider.get();
    m_engine->setRecordClock([clock] { return clock->clock(); });
    const double seconds = static_cast<double>(measurementFrames(rate)) / rate + 1.0;
    if (!m_engine->recordStart(m_input, rate, seconds))
    {
        m_engine->setRecordClock({});
        m_engine->mixerRemoveSource(source);
        m_engine->freeStream(mixer);
        m_message = tr("Could not open this input.");
        showState();
        return false;
    }
    m_provider = std::move(provider);
    m_mixer = mixer;
    m_source = source;
    m_engine->setSourcePaused(m_source, false);
    m_engine->play(m_mixer);
    m_tickTimer->start();
    showState();
    return true;
}

void LatencyWindow::bar()
{
    if (!isMeasuring()) return;
    if (m_provider->done()) finish();
}

void LatencyWindow::finish()
{
    m_tickTimer->stop();
    std::vector<float> recording;
    std::vector<IAudioEngine::RecordClockMark> markers;
    int rate = m_provider != nullptr ? m_provider->rate() : 0;
    if (m_engine != nullptr)
    {
        recording = m_engine->recordStop();
        markers = m_engine->recordClockMarks();
        m_engine->setRecordClock({});
        m_engine->mixerRemoveSource(m_source);
        m_engine->freeStream(m_mixer);
    }
    m_mixer = INVALID_STREAM;
    m_source = INVALID_STREAM;
    m_provider.reset();
    const std::optional<std::int64_t> offset = clockOffset(markers);
    if (!offset || recording.empty())
        m_message = tr("Nothing arrived from this input.");
    else
        m_result = measureLatency(recording, *offset, clickPositions(rate), rate);
    showState();
}

QString LatencyWindow::resultText() const
{
    if (!m_message.isEmpty()) return m_message;
    if (isMeasuring()) return tr("Measuring…");
    if (m_result.ms)
        return tr("Result: %1 ms (%2 of %3 clicks found, spread %4 ms)")
            .arg(*m_result.ms, 0, 'f', 0)
            .arg(m_result.found)
            .arg(m_result.expected)
            .arg(m_result.spreadMs, 0, 'f', 0);
    if (m_result.expected > 0)
        return tr("Only %1 of %2 clicks found — hold the microphone closer, or turn the output up.")
            .arg(m_result.found)
            .arg(m_result.expected);
    if (m_engine == nullptr) return tr("No audio engine — measuring is not available");
    return tr("Input: %1 · Output: %2").arg(m_inputName, m_output);
}

bool LatencyWindow::take()
{
    if (!m_result.ms) return false;
    rememberLatencyMs(m_inputName, m_output, *m_result.ms);
    Q_EMIT latencySelected(*m_result.ms);
    close();
    return true;
}

void LatencyWindow::showState()
{
    m_text->setText(resultText());
    m_measure->setEnabled(m_engine != nullptr && !isMeasuring());
    m_take->setEnabled(m_result.ms.has_value() && !isMeasuring());
}

}  // namespace lumi::loop
