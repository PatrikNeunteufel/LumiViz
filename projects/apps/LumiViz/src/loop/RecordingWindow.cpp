/**
 * @file AufnahmeFenster.cpp
 * @brief Loop: das Fenster „Record sample" (Stufe 11b, Schritt 2)
 */

#include "loop/RecordingWindow.hpp"

#include "UI/dialogs/PaketDialoge.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"  // KurvenBild
#include "loop/Kit.hpp"
#include "loop/LatencyWindow.hpp"  // Stufe 15k-1
#include "loop/Loop.hpp"  // istKitKlang
#include "loop/Sample.hpp"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

const char* const kRememberedInput = "loop/recordInput";
const char* const kRememberedMonitor = "loop/recordPlayWhile";  // MH1 a
constexpr int kIntervalMs = 30;

QString seconds(double value, int positions)
{
    return QString::number(value, 'f', positions);
}

}  // namespace

// =============================================================================
// AusschnittQuelle
// =============================================================================

void ExcerptSource::setData(std::shared_ptr<const std::vector<float>> stereo, int rate, int outputRate)
{
    m_data = std::move(stereo);
    m_rate = rate;
    m_step = rate > 0 && outputRate > 0 ? static_cast<double>(rate) / outputRate : 1.0;
    m_done.store(true);
}

void ExcerptSource::setExcerpt(Excerpt excerpt)
{
    m_from.store(excerpt.from);
    m_to.store(excerpt.to);
}

void ExcerptSource::start()
{
    m_done.store(false);
    m_new.store(true);
}

void ExcerptSource::render(float* out, int frames)
{
    std::fill(out, out + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    if (m_data == nullptr || m_rate <= 0 || m_done.load()) return;
    const std::vector<float>& raw = *m_data;
    const auto all = static_cast<std::int64_t>(raw.size() / 2);
    // der Ausschnitt gilt, wie er in diesem Block steht — er darf sich unter dem Spielen aendern
    const auto from = static_cast<double>(std::clamp<std::int64_t>(m_from.load(), 0, all));
    const auto to = static_cast<double>(std::clamp<std::int64_t>(m_to.load(), 0, all));
    if (to - from < 2.0) return;
    if (m_new.exchange(false)) m_playPosition = from;
    const bool repeat = m_repeat.load();
    const double factor = m_factor.load();
    const double fade = std::min(kCutFadeMs * m_rate / 1000.0, (to - from) / 2.0);
    const bool fadeFront = m_fadeFront.load();
    const bool fadeBack = m_fadeBack.load();

    for (int i = 0; i < frames; ++i)
    {
        if (m_playPosition < from) m_playPosition = from;  // der Anfang wurde hinter die Stelle gezogen
        if (m_playPosition >= to - 1.0)
        {
            if (!repeat)
            {
                m_done.store(true);
                break;
            }
            m_playPosition = from;
        }
        const auto f = static_cast<std::size_t>(m_playPosition);
        const double rest = m_playPosition - static_cast<double>(f);
        // an beiden Enden kurz auf null, wie beim Speichern
        const double rim = std::min(fadeFront ? m_playPosition - from : fade, fadeBack ? to - 1.0 - m_playPosition : fade);
        const double g = factor * (fade > 0.0 ? std::min(1.0, rim / fade) : 1.0);
        for (std::size_t side = 0; side < 2; ++side)
        {
            const double a = raw[2 * f + side];
            const double b = raw[2 * f + 2 + side];
            out[2 * i + static_cast<int>(side)] = static_cast<float>((a + (b - a) * rest) * g);
        }
        m_playPosition += m_step;
    }
    m_position.store(static_cast<std::int64_t>(m_playPosition));
}

// =============================================================================
// AufnahmeFenster
// =============================================================================

RecordingWindow::RecordingWindow(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopRecordSample"));
    setWindowTitle(tr("Record sample"));
    setupUI();
    showAll();
}

RecordingWindow::~RecordingWindow()
{
    stop();
    if (m_engine != nullptr && m_isRecording) (void)m_engine->recordStop();
}

void RecordingWindow::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    // --- Input und Pegel
    m_input = new QComboBox(this);
    m_input->setObjectName(QStringLiteral("recordInput"));
    m_input->setToolTip(tr("Where the recording comes from"));
    m_input->setPlaceholderText(tr("(no input found)"));
    m_level = new QProgressBar(this);
    m_level->setObjectName(QStringLiteral("recordLevel"));
    m_level->setRange(0, 100);
    m_level->setTextVisible(false);
    m_level->setFixedWidth(110);
    m_level->setFixedHeight(10);
    m_level->setToolTip(tr("Level of the input while recording"));
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Input"), this));
    top->addWidget(m_input, 1);
    top->addWidget(new QLabel(tr("Level"), this));
    top->addWidget(m_level);
    outer->addLayout(top);

    // --- Stufe 15k-1 (SK15k-1 a A): die Zeile fuer Wave-Clips, nur in diesem Modus
    m_waveRow = new QWidget(this);
    m_waveRow->setObjectName(QStringLiteral("recordWaveRow"));
    {
        auto* columns = new QVBoxLayout(m_waveRow);
        columns->setContentsMargins(0, 0, 0, 0);
        // MH1 a: das Mikrofon hoert die Lautsprecher — direkt unter dem Eingang gesagt
        m_headphones = new QLabel(tr("Without headphones the microphone hears the speakers — then play nothing; "
                                     "with headphones the click or the loop can play along."),
                                  m_waveRow);
        m_headphones->setObjectName(QStringLiteral("recordHeadphonesHint"));
        m_headphones->setWordWrap(true);
        m_headphones->setEnabled(false);
        columns->addWidget(m_headphones);
        auto* row = new QHBoxLayout;
        m_startBar = new QSpinBox(m_waveRow);
        m_startBar->setObjectName(QStringLiteral("recordStartBar"));
        m_startBar->setRange(1, 9999);
        m_startBar->setToolTip(tr("The take begins at this bar"));
        m_countIn = new QComboBox(m_waveRow);
        m_countIn->setObjectName(QStringLiteral("recordCountIn"));
        m_countIn->addItem(tr("none"), 0);
        m_countIn->addItem(tr("1 bar"), 1);
        m_countIn->addItem(tr("2 bars"), 2);
        m_countIn->setToolTip(tr("Bars the loop plays, with a click, before the take begins"));
        m_length = new QComboBox(m_waveRow);
        m_length->setObjectName(QStringLiteral("recordLength"));
        m_length->addItem(tr("until Stop"), 0);
        for (const int bars : {1, 2, 4, 8, 16, 32}) m_length->addItem(bars == 1 ? tr("1 bar") : tr("%1 bars").arg(bars), bars);
        m_length->setToolTip(tr("Until Stop: Stop ends the take at the end of the bar"));
        m_monitor = new QComboBox(m_waveRow);
        m_monitor->setObjectName(QStringLiteral("recordPlayWhile"));
        m_monitor->addItem(tr("Nothing — record right away"), static_cast<int>(Monitor::Free));
        m_monitor->addItem(tr("Click only"), static_cast<int>(Monitor::ClickOnly));
        m_monitor->addItem(tr("Loop and click"), static_cast<int>(Monitor::LoopAndClick));
        m_monitor->setToolTip(tr("Nothing: Record starts at once, like a sample — the take goes to the start bar, "
                                   "rounded up to whole bars. Click only, Loop and click (with headphones): the "
                                   "loop counts in, and the take sits exactly in time"));
        row->addWidget(new QLabel(tr("Starts at bar"), m_waveRow));
        row->addWidget(m_startBar);
        row->addWidget(new QLabel(tr("Count-in"), m_waveRow));
        row->addWidget(m_countIn);
        row->addWidget(new QLabel(tr("Length"), m_waveRow));
        row->addWidget(m_length);
        row->addWidget(new QLabel(tr("Play while recording"), m_waveRow));
        row->addWidget(m_monitor);
        row->addStretch(1);
        columns->addLayout(row);
        auto* latency = new QHBoxLayout;
        m_latency = new QSpinBox(m_waveRow);
        m_latency->setObjectName(QStringLiteral("recordLatency"));
        m_latency->setRange(0, 1000);
        m_latency->setSuffix(tr(" ms"));
        m_latency->setToolTip(tr("How late a sound arrives: from the loop to the speaker, and from the microphone back"));
        m_latencyStatus = new QLabel(m_waveRow);
        m_latencyStatus->setObjectName(QStringLiteral("recordLatencyState"));
        m_latencyStatus->setEnabled(false);
        auto* measureButton = new QPushButton(tr("Measure latency..."), m_waveRow);
        measureButton->setObjectName(QStringLiteral("recordMeasureLatency"));
        latency->addWidget(new QLabel(tr("Latency"), m_waveRow));
        latency->addWidget(m_latency);
        latency->addWidget(m_latencyStatus);
        latency->addWidget(measureButton);
        latency->addStretch(1);
        columns->addLayout(latency);
        m_strip = new QLabel(m_waveRow);
        m_strip->setObjectName(QStringLiteral("recordStrip"));
        m_strip->setFrameShape(QFrame::StyledPanel);
        // LD1 a: die Leuchte — auf jedem Schlag kurz an, auf der Eins hell
        m_indicatorLightImage = new QLabel(m_waveRow);
        m_indicatorLightImage->setObjectName(QStringLiteral("recordBeatLight"));
        m_indicatorLightImage->setFixedSize(18, 18);
        m_indicatorLightImage->setToolTip(tr("Lights on every beat, brightest on the first beat of the bar"));
        auto* stripRow = new QHBoxLayout;
        stripRow->addWidget(m_indicatorLightImage);
        stripRow->addWidget(m_strip, 1);
        columns->addLayout(stripRow);
        m_indicatorLightTick = new QTimer(this);
        m_indicatorLightTick->setInterval(10);
        connect(m_indicatorLightTick, &QTimer::timeout, this, &RecordingWindow::indicatorLightTick);
        m_time.start();
        m_indicatorLight = IndicatorLight::Beat;  // damit setzeLeuchte die Farbe sicher setzt
        setIndicatorLight(IndicatorLight::Off);
        connect(measureButton, &QPushButton::clicked, this, [this] { (void)openLatencyMeasurement(); });
        connect(m_latency, &QSpinBox::valueChanged, this, [this] { showAll(); });
        for (QComboBox* choice : {m_countIn, m_length})
            connect(choice, QOverload<int>::of(&QComboBox::activated), this, [this] { showAll(); });
        connect(m_monitor, QOverload<int>::of(&QComboBox::activated), this, [this] {
            QSettings().setValue(QLatin1String(kRememberedMonitor), m_monitor->currentData().toInt());
            updateCheckBoxes();
            showAll();
        });
        connect(m_startBar, &QSpinBox::valueChanged, this, [this] { showAll(); });
    }
    m_waveRow->hide();
    outer->addWidget(m_waveRow);

    // --- Record, Stop, Stand
    m_record = new QPushButton(tr("● Record"), this);
    m_record->setObjectName(QStringLiteral("recordStart"));
    m_record->setToolTip(tr("Start a new recording — it replaces the one in the picture"));
    m_stop = new QPushButton(tr("Stop"), this);
    m_stop->setObjectName(QStringLiteral("recordStop"));
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("recordState"));
    m_status->setEnabled(false);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_record);
    buttons->addWidget(m_stop);
    buttons->addWidget(m_status, 1);
    outer->addLayout(buttons);

    // --- das Bild der Aufnahme mit den beiden Griffen
    m_image = new CurveImage(this);
    m_image->setObjectName(QStringLiteral("recordPicture"));
    m_image->setMirrored(true);
    m_image->setOutsideGray(true);
    m_image->setMinimumHeight(110);
    outer->addWidget(m_image, 1);
    m_hint = new QLabel(tr("Drag the two handles to trim · grey parts are cut off on save · blue: play position"), this);
    m_hint->setObjectName(QStringLiteral("recordHint"));
    m_hint->setEnabled(false);
    outer->addWidget(m_hint);

    // --- Play, Repeat, der Ausschnitt in Zahlen
    m_play = new QPushButton(tr("▶ Play"), this);
    m_play->setObjectName(QStringLiteral("recordPlay"));
    m_play->setCheckable(true);
    m_play->setToolTip(tr("Play what would be saved"));
    m_repeat = new QCheckBox(tr("Repeat"), this);
    m_repeat->setObjectName(QStringLiteral("recordRepeat"));
    m_repeat->setToolTip(tr("Play the trimmed part again and again — drag the handles while it plays"));
    m_trimmed = new QLabel(this);
    m_trimmed->setObjectName(QStringLiteral("recordTrimmed"));
    m_trimmed->setEnabled(false);
    auto* performance = new QHBoxLayout;
    performance->addWidget(m_play);
    performance->addWidget(m_repeat);
    performance->addWidget(m_trimmed, 1);
    outer->addLayout(performance);

    // --- Trim silence, Normalize
    m_withoutSilence = new QCheckBox(tr("Trim silence at both ends"), this);
    m_withoutSilence->setObjectName(QStringLiteral("recordTrimSilence"));
    m_withoutSilence->setChecked(true);
    m_withoutSilence->setToolTip(tr("Set the handles to where the sound begins and ends"));
    m_normal = new QCheckBox(tr("Normalize level"), this);
    m_normal->setObjectName(QStringLiteral("recordNormalize"));
    m_normal->setToolTip(tr("Make the saved sample as loud as the built-in sounds"));
    auto* checkBox = new QHBoxLayout;
    checkBox->addWidget(m_withoutSilence);
    checkBox->addWidget(m_normal);
    checkBox->addStretch(1);
    outer->addLayout(checkBox);

    // --- Cancel, Save as..., Save (Stufe 17, M2 b und M2b a: kein Namensfeld mehr)
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("recordCancel"));
    m_saveAs = new QPushButton(tr("Save as..."), this);
    m_saveAs->setObjectName(QStringLiteral("recordSaveAs"));
    m_saveAs->setToolTip(tr("Save as a new sample in My samples and use it"));
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("recordSave"));
    m_publish = new QPushButton(tr("Publish..."), this);
    m_publish->setObjectName(QStringLiteral("recordPublish"));
    m_publish->setToolTip(tr("Pass the sample on as one file"));
    // Stufe 15k-1: im Modus fuer Wave-Clips statt Save
    m_discard = new QPushButton(tr("Discard"), this);
    m_discard->setObjectName(QStringLiteral("recordDiscard"));
    m_discard->setToolTip(tr("Throw this take away and record again"));
    m_keep = new QPushButton(tr("Keep take"), this);
    m_keep->setObjectName(QStringLiteral("recordKeepTake"));
    m_keep->setToolTip(tr("Save the take to My samples and put it into the loop as a wave clip"));
    m_discard->hide();
    m_keep->hide();
    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    footer->addWidget(cancel);
    footer->addWidget(m_saveAs);
    footer->addWidget(m_save);
    footer->addWidget(m_publish);
    footer->addWidget(m_discard);
    footer->addWidget(m_keep);
    outer->addLayout(footer);
    connect(m_discard, &QPushButton::clicked, this, &RecordingWindow::discardTake);
    connect(m_keep, &QPushButton::clicked, this, [this] {
        if (keepTake().isEmpty() && takeBars() > 0)
            QMessageBox::warning(this, windowTitle(), tr("Could not write the take to My samples"));
    });

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &RecordingWindow::bar);

    connect(m_record, &QPushButton::clicked, this, [this] { (void)startRecording(); });
    connect(m_stop, &QPushButton::clicked, this, [this] { (void)stopRecording(); });
    connect(m_play, &QPushButton::clicked, this, [this](bool an) {
        if (an)
            (void)play();
        else
            stop();
        showAll();
    });
    connect(m_repeat, &QCheckBox::toggled, this, &RecordingWindow::setRepeat);
    connect(m_withoutSilence, &QCheckBox::toggled, this, &RecordingWindow::setWithoutSilence);
    connect(m_normal, &QCheckBox::toggled, this, &RecordingWindow::setNormalize);
    connect(m_input, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        QSettings().setValue(QLatin1String(kRememberedInput), m_input->itemData(index, Qt::UserRole + 1).toString());
    });
    connect(cancel, &QPushButton::clicked, this, &QWidget::close);
    connect(m_save, &QPushButton::clicked, this, &RecordingWindow::askAndSave);
    connect(m_saveAs, &QPushButton::clicked, this, &RecordingWindow::askAndSaveAs);
    // Publish (Publish_Konzept.md P2 a): das gespeicherte Sample — Save schliesst das Fenster
    connect(m_publish, &QPushButton::clicked, this, [this] {
        lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Sample,
                                            lumi::package::fileOfRef(lumi::package::Art::Sample, m_soundRef, {}),
                                            changed());
    });
    connect(m_image, &CurveImage::handleDragged, this, [this](int which, double position) {
        const auto place = static_cast<std::int64_t>(std::llround(position * static_cast<double>(frames())));
        Excerpt fresh = m_excerpt;
        if (which == CurveImage::HandleFrom) fresh.from = std::min(place, fresh.to - minFrames());
        if (which == CurveImage::HandleTo) fresh.to = std::max(place, fresh.from + minFrames());
        setExcerpt(fresh);
    });
    resize(600, 390);
}

void RecordingWindow::setEngine(IAudioEngine* engine)
{
    if (engine == m_engine) return;
    stop();
    if (m_engine != nullptr && m_isRecording) (void)m_engine->recordStop();
    m_isRecording = false;
    m_engine = engine;
    readInputs();
    showAll();
}

void RecordingWindow::readInputs()
{
    const QSignalBlocker rest(m_input);
    m_input->clear();
    if (m_engine == nullptr) return;
    const QString remembered = QSettings().value(QLatin1String(kRememberedInput)).toString();
    int defaultValue = -1;
    for (const AudioDeviceInfo& input : m_engine->getRecordDevices())
    {
        if (!input.isEnabled) continue;
        // der Mitschnitt nimmt auf, was der Rechner gerade spielt — das soll man der Liste ansehen
        m_input->addItem(input.isLoopback ? tr("%1 — what the computer plays").arg(input.name) : input.name, input.id);
        const int index = m_input->count() - 1;
        m_input->setItemData(index, input.name, Qt::UserRole + 1);
        if (!remembered.isEmpty() && input.name == remembered) defaultValue = index;
        if (defaultValue < 0 && remembered.isEmpty() && input.isDefault && !input.isLoopback) defaultValue = index;
    }
    if (m_input->count() > 0) m_input->setCurrentIndex(std::max(0, defaultValue));
}

void RecordingWindow::begin()
{
    stop();
    if (m_engine != nullptr && m_isRecording) (void)m_engine->recordStop();
    if (m_wave && m_wave->stop && m_phase != WavePhase::Ready) m_wave->stop();
    m_wave.reset();  // Stufe 15k-1: wieder ein Sample
    m_phase = WavePhase::Ready;
    m_takeBars = 0;
    m_isRecording = false;
    m_data.reset();
    m_rate = 0;
    m_excerpt = {};
    m_saved = true;
    m_soundRef.clear();
    m_fresh = false;
    m_message.clear();
    {
        // nach einer Aufnahme stehen die Griffe am Ton — auch wenn vorher ein Sample offen war
        const QSignalBlocker rest(m_withoutSilence);
        m_withoutSilence->setChecked(true);
    }
    readInputs();
    showImage();
    showAll();
}

void RecordingWindow::edit(const QString& soundRef, std::vector<float> stereo, int rate)
{
    stop();
    if (m_engine != nullptr && m_isRecording) (void)m_engine->recordStop();
    m_isRecording = false;
    m_message.clear();
    m_soundRef = soundRef;
    m_fresh = false;
    {
        // oeffnen und speichern aendert nichts: kein Schnitt, kein Anheben
        const QSignalBlocker silenceBlocker(m_withoutSilence);
        const QSignalBlocker normalBlocker(m_normal);
        m_withoutSilence->setChecked(false);
        m_normal->setChecked(false);
    }
    m_data = std::make_shared<const std::vector<float>>(std::move(stereo));
    m_rate = rate;
    m_excerpt = Excerpt{0, frames()};
    m_saved = false;  // ob es etwas zu verlieren gibt, sagt `geaendert`
    m_source.setGain(1.0f);
    readInputs();
    showImage();
    showAll();
}

RecordingWindow::Origin RecordingWindow::origin() const
{
    if (m_soundRef.isEmpty()) return Origin::Recording;
    if (isOwnSample(m_soundRef)) return Origin::Own;
    return isBundledSound(m_soundRef) ? Origin::Bundled : Origin::File;
}

bool RecordingWindow::changed() const
{
    if (frames() <= 0) return false;
    return m_fresh || m_excerpt != Excerpt{0, frames()} || m_normal->isChecked();
}

std::int64_t RecordingWindow::frames() const
{
    return m_data != nullptr ? static_cast<std::int64_t>(m_data->size() / 2) : 0;
}

std::int64_t RecordingWindow::minFrames() const
{
    return std::max<std::int64_t>(2, static_cast<std::int64_t>(kExcerptMinMs * m_rate / 1000.0));
}

bool RecordingWindow::startRecording()
{
    if (m_wave) return plan().monitor == Monitor::Free ? startFree() : startWave();
    if (m_engine == nullptr || m_input->count() == 0 || m_isRecording) return false;
    stop();
    m_message.clear();
    if (!m_engine->recordStart(m_input->currentData().toInt(), kSampleRate, kMaxSeconds))
    {
        // keine Meldung im eigenen Fenster: die Zeile sagt, warum — und was man tun kann
        m_message = tr("Could not open this input. Is the microphone allowed for desktop apps in the Windows privacy settings?");
        showAll();
        return false;
    }
    m_isRecording = true;
    m_tickTimer->start();
    showAll();
    return true;
}

bool RecordingWindow::stopRecording()
{
    if (m_wave)
    {
        if (m_phase == WavePhase::Ready && m_isRecording)
        {
            // frei (LD1 a): beim Einzaehlen nichts behalten; sonst bis zum Ende dieses Takts weiter
            const std::int64_t now = m_engine->recordedFrames();
            const double bar = barFrames(m_wave->loop, m_wave->rate);
            if (now < m_freeFrom || bar <= 0.0)
            {
                (void)m_engine->recordStop();
                m_isRecording = false;
                m_tickTimer->stop();
                m_level->setValue(0);
                showAll();
                return true;
            }
            if (m_freeTo < 0)
            {
                const auto bars = std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil((now - m_freeFrom) / bar)));
                m_freeTo = m_freeFrom + std::llround(static_cast<double>(bars) * bar);
            }
            showAll();
            return true;
        }
        if (m_phase == WavePhase::Ready) return false;
        stopWave();
        return true;
    }
    if (m_engine == nullptr || !m_isRecording) return false;
    m_isRecording = false;
    std::vector<float> data = m_engine->recordStop();
    if (!isPlaying()) m_tickTimer->stop();
    m_level->setValue(0);
    if (data.size() < 4)
    {
        m_message = tr("Nothing arrived from this input.");
        showAll();
        return true;
    }
    setRecording(std::move(data), kSampleRate);
    return true;
}

void RecordingWindow::setRecording(std::vector<float> stereo, int rate)
{
    stop();
    m_message.clear();
    m_data = std::make_shared<const std::vector<float>>(std::move(stereo));
    m_rate = rate;
    m_saved = false;
    if (!m_soundRef.isEmpty() && !m_fresh)
    {
        // die erste Aufnahme ueber einem geoeffneten Sample: Trim silence wie nach jeder Aufnahme
        const QSignalBlocker rest(m_withoutSilence);
        m_withoutSilence->setChecked(true);
    }
    // ueber einem Klang des Kits oder einer Datei aufgenommen: mit ihnen hat das Bild nichts mehr zu tun.
    // Ein eigenes Sample bleibt offen — Save schreibt die Aufnahme unter seinem Namen (M4 a).
    if (origin() != Origin::Own) m_soundRef.clear();
    m_fresh = true;
    m_excerpt = m_withoutSilence->isChecked() ? withoutSilenceHere() : Excerpt{0, frames()};
    showImage();
    showAll();
}

void RecordingWindow::setExcerpt(Excerpt excerpt)
{
    const std::int64_t all = frames();
    if (all <= 0) return;
    excerpt.from = std::clamp<std::int64_t>(excerpt.from, 0, std::max<std::int64_t>(0, all - minFrames()));
    excerpt.to = std::clamp<std::int64_t>(excerpt.to, std::min(all, excerpt.from + minFrames()), all);
    if (excerpt == m_excerpt) return;
    m_excerpt = excerpt;
    // was gerade spielt, folgt sofort
    m_source.setExcerpt(m_excerpt);
    m_source.setFades(fades());
    setNormalize(m_normal->isChecked());
    showAll();
}

void RecordingWindow::setWithoutSilence(bool an)
{
    {
        const QSignalBlocker rest(m_withoutSilence);
        m_withoutSilence->setChecked(an);
    }
    if (m_data != nullptr) setExcerpt(an ? withoutSilenceHere() : Excerpt{0, frames()});
}

void RecordingWindow::setNormalize(bool an)
{
    {
        const QSignalBlocker rest(m_normal);
        m_normal->setChecked(an);
    }
    // auch beim Anhoeren: so laut, wie es gespeichert wuerde
    float factor = 1.0f;
    if (an && m_data != nullptr)
    {
        const float peak = peakIn(*m_data, m_excerpt);
        if (peak > 0.0f) factor = static_cast<float>(kNormalPeak / peak);
    }
    m_source.setGain(factor);
}

void RecordingWindow::setRepeat(bool an)
{
    {
        const QSignalBlocker rest(m_repeat);
        m_repeat->setChecked(an);
    }
    m_source.setRepeat(an);
}

bool RecordingWindow::play()
{
    if (m_engine == nullptr || m_data == nullptr || m_isRecording) return false;
    stop();
    m_source.setData(m_data, m_rate, m_engine->getSampleRate());
    m_source.setExcerpt(m_excerpt);
    m_source.setFades(fades());
    m_source.setRepeat(m_repeat->isChecked());
    setNormalize(m_normal->isChecked());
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
    m_tickTimer->start();
    showAll();
    return true;
}

void RecordingWindow::stop()
{
    if (m_mixer == INVALID_STREAM) return;
    if (m_engine != nullptr)
    {
        m_engine->mixerRemoveSource(m_quellHandle);
        m_engine->freeStream(m_mixer);
    }
    m_mixer = INVALID_STREAM;
    m_quellHandle = INVALID_STREAM;
    if (!m_isRecording) m_tickTimer->stop();
    m_image->setPositionCursor(-1.0);
    showAll();
}

std::vector<float> RecordingWindow::result() const
{
    if (m_data == nullptr) return {};
    // ein Take im Takt bleibt, wie er ankam: Blenden und Gain traegt das Wave-Muster (15c), Normalize
    // und Trim silence sind dann nicht zu sehen; frei aufgenommen gilt, was fuer ein Sample gilt (MH2 a)
    if (m_wave && !m_takeFree) return *m_data;
    return cutOut(*m_data, m_rate, m_excerpt, m_normal->isChecked(), fades());
}

Fades RecordingWindow::fades() const
{
    if (m_fresh || m_soundRef.isEmpty()) return {};
    return {m_excerpt.from > 0, m_excerpt.to < frames()};
}

QString RecordingWindow::write(const QString& name)
{
    const std::vector<float> data = result();
    if (data.empty() || name.isEmpty()) return {};
    stop();
    // eine frische Aufnahme ist ein anderer Klang: dort gibt es keinen Einsatz mitzuziehen
    const double trimmedFrontMs = m_fresh ? -1.0 : 1000.0 * static_cast<double>(m_excerpt.from) / m_rate;
    const QString soundRef = saveRecording(data, m_rate, name);
    if (soundRef.isEmpty()) return {};
    m_saved = true;
    Q_EMIT saved(soundRef, trimmedFrontMs);
    close();
    return soundRef;
}

QString RecordingWindow::save()
{
    if (origin() != Origin::Own) return {};
    return write(m_soundRef.mid(static_cast<int>(qstrlen(kSamplePrefix))));
}

QString RecordingWindow::saveAs(const QString& title)
{
    const QString name = ownName(title);
    // einen vergebenen Namen nimmt Save as... nicht — ersetzen kann nur Save (M2 b)
    if (name.isEmpty() || !ownSampleFile(name).isEmpty()) return {};
    return write(name);
}

QString RecordingWindow::suggestedTitle() const
{
    return m_soundRef.isEmpty() ? suggestRecordingTitle() : suggestCopyTitle(sampleTitle(m_soundRef));
}

QString RecordingWindow::replacePrompt() const
{
    const QString file = QFileInfo(sampleFile(m_soundRef)).fileName();
    QString prompt = m_fresh ? tr("Replace %1 with the new recording?").arg(file)
                             : tr("Replace %1?\nWhat you cut away is gone.").arg(file);
    const QStringList users = ownInstrumentsWithSample(m_soundRef);
    if (!users.isEmpty())
    {
        constexpr int kListedByName = 3;
        QString list = users.mid(0, kListedByName).join(QStringLiteral(", "));
        if (users.size() > kListedByName) list = tr("%1 and %2 more").arg(list).arg(users.size() - kListedByName);
        prompt += QLatin1Char('\n') + tr("Used by: %1 — they will play the new version.").arg(list);
    }
    return prompt;
}

QString RecordingWindow::fileLine(const QString& title, bool* possible)
{
    const QString brief = ownName(title);
    const bool taken = !brief.isEmpty() && !ownSampleFile(brief).isEmpty();
    if (possible != nullptr) *possible = !brief.isEmpty() && !taken;
    if (brief.isEmpty()) return tr("Type a name with letters or digits");
    if (taken) return tr("My samples already holds %1 — choose another name").arg(QFileInfo(ownSampleFile(brief)).fileName());
    return tr("File: My files · samples · %1.wav").arg(brief);
}

void RecordingWindow::askAndSave()
{
    if (origin() != Origin::Own) return;
    const QString file = sampleFile(m_soundRef);
    if (QMessageBox::question(this, windowTitle(), replacePrompt()) != QMessageBox::Yes) return;
    if (save().isEmpty())
        QMessageBox::warning(this, windowTitle(), tr("Could not write %1").arg(QDir::toNativeSeparators(file)));
}

void RecordingWindow::askAndSaveAs()
{
    if (frames() <= 0) return;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("recordSaveAsDialog"));
    dialog.setWindowTitle(tr("Save sample as"));
    auto* outer = new QVBoxLayout(&dialog);
    QString sentenceText = tr("This saves a new sample to My samples and uses it.");
    if (origin() == Origin::Bundled) sentenceText = tr("Built-in sounds stay as they are. This saves a copy to My samples and uses it.");
    if (origin() == Origin::File) sentenceText = tr("The file stays as it is. This saves a copy to My samples and uses it.");
    if (origin() == Origin::Own) sentenceText = tr("%1 stays as it is. This saves a copy to My samples and uses it.").arg(sampleTitle(m_soundRef));
    auto* set = new QLabel(sentenceText, &dialog);
    set->setWordWrap(true);
    set->setEnabled(false);
    outer->addWidget(set);
    auto* name = new QLineEdit(suggestedTitle(), &dialog);
    name->setObjectName(QStringLiteral("recordSaveAsName"));
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Name"), &dialog));
    row->addWidget(name, 1);
    outer->addLayout(row);
    auto* file = new QLabel(&dialog);
    file->setObjectName(QStringLiteral("recordSaveAsFile"));
    file->setEnabled(false);
    outer->addWidget(file);
    auto* cancel = new QPushButton(tr("Cancel"), &dialog);
    auto* save = new QPushButton(tr("Save"), &dialog);
    save->setDefault(true);
    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    footer->addWidget(cancel);
    footer->addWidget(save);
    outer->addLayout(footer);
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
                             tr("Could not write %1")
                                 .arg(QDir::toNativeSeparators(QDir(ownSampleFolder()).filePath(ownName(title) + QStringLiteral(".wav")))));
}

void RecordingWindow::bar()
{
    if (m_engine == nullptr) return;
    if (m_wave && m_phase != WavePhase::Ready)
    {
        tickWave();
        return;
    }
    if (m_wave && m_isRecording)
    {
        // frei (MH2 a, LD1 a): Pegel wie beim Sample; zu Ende am Ende des Takts nach Stop, oder voll
        const float peak = m_engine->recordLevel();
        const double db = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak)) : -100.0;
        m_level->setValue(static_cast<int>(std::clamp((db + 48.0) / 48.0, 0.0, 1.0) * 100.0));
        const auto rest = static_cast<std::int64_t>(0.05 * m_wave->rate);
        if (!m_engine->isRecording() || (m_freeTo >= 0 && m_engine->recordedFrames() >= m_freeTo + rest))
        {
            stopFree();
            return;
        }
        showAll();
        return;
    }
    if (m_isRecording)
    {
        // der Pegel: der groesste Betrag seit dem letzten Takt, in Dezibel auf die Breite gelegt (-48 dB bis 0)
        const float peak = m_engine->recordLevel();
        const double db = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak)) : -100.0;
        m_level->setValue(static_cast<int>(std::clamp((db + 48.0) / 48.0, 0.0, 1.0) * 100.0));
        if (!m_engine->isRecording())
        {
            (void)stopRecording();  // die hoechste Laenge ist erreicht
            return;
        }
        showAll();
    }
    if (isPlaying())
    {
        if (m_source.done())
        {
            stop();
            return;
        }
        const std::int64_t all = frames();
        m_image->setPositionCursor(all > 0 ? static_cast<double>(m_source.position()) / static_cast<double>(all) : -1.0);
    }
}

void RecordingWindow::showImage()
{
    std::vector<float> values;
    if (m_data != nullptr && frames() > 1)
    {
        // je Stueck der groesste Betrag beider Seiten, auf die Spitze bezogen — auch eine leise Aufnahme ist zu sehen
        constexpr std::int64_t kPieces = 600;
        const std::int64_t all = frames();
        values.assign(static_cast<std::size_t>(kPieces), 0.0f);
        float largest = 0.0f;
        for (std::int64_t f = 0; f < all; ++f)
        {
            const auto piece = static_cast<std::size_t>(f * kPieces / all);
            const float value = std::max(std::abs((*m_data)[static_cast<std::size_t>(2 * f)]),
                                        std::abs((*m_data)[static_cast<std::size_t>(2 * f + 1)]));
            values[piece] = std::max(values[piece], value);
            largest = std::max(largest, value);
        }
        if (largest > 0.0f)
            for (float& value : values) value /= largest;
    }
    m_image->setValues(std::move(values), false);
}

void RecordingWindow::showAll()
{
    const bool engineDa = m_engine != nullptr;
    const bool inputPresent = engineDa && m_input->count() > 0;
    const std::int64_t all = frames();
    const bool recordingPresent = all > 0;

    m_input->setEnabled(inputPresent && !m_isRecording);
    m_record->setEnabled(inputPresent && !m_isRecording);
    m_stop->setEnabled(m_isRecording);

    QString status;
    // ein Take fuer einen Wave-Clip darf laenger sein, und er nimmt in der Rate der Wiedergabe auf
    const QString maximum = tr("up to %1 s").arg(seconds(m_wave ? kWaveMaxSeconds : kMaxSeconds, 0));
    const int recordingRate = m_wave && m_wave->rate > 0 ? m_wave->rate : kSampleRate;
    if (!m_message.isEmpty())
        status = m_message;
    else if (m_isRecording)
        status = tr("%1 s recorded · %2").arg(seconds(static_cast<double>(m_engine->recordedFrames()) / recordingRate, 1), maximum);
    else if (recordingPresent && m_fresh)
        status = tr("%1 s recorded").arg(seconds(static_cast<double>(all) / m_rate, 1));
    else if (recordingPresent)
    {
        // ein geoeffnetes Sample: wie lang es ist und woher es kommt
        QString cameFrom = tr("My samples");
        if (origin() == Origin::Bundled) cameFrom = tr("Built-in, read-only");
        if (origin() == Origin::File) cameFrom = tr("File, read-only");
        status = tr("%1 s · %2").arg(seconds(static_cast<double>(all) / m_rate, 2), cameFrom);
    }
    else if (!engineDa)
        status = tr("No audio engine — recording is not available");
    else if (!inputPresent)
        status = tr("No input found");
    else
        status = tr("Press Record — %1").arg(maximum);
    m_status->setText(status);
    m_status->setWordWrap(!m_message.isEmpty());

    // die Griffe und der Ausschnitt in Zahlen
    if (recordingPresent && !m_isRecording)
    {
        m_image->setHandles(-1.0, static_cast<double>(m_excerpt.from) / static_cast<double>(all),
                          static_cast<double>(m_excerpt.to) / static_cast<double>(all));
        m_trimmed->setText(tr("Trimmed: %1 s to %2 s · %3 s")
                               .arg(seconds(static_cast<double>(m_excerpt.from) / m_rate, 2),
                                    seconds(static_cast<double>(m_excerpt.to) / m_rate, 2),
                                    seconds(static_cast<double>(m_excerpt.frames()) / m_rate, 2)));
    }
    else
    {
        m_image->setHandles(-1.0, -1.0, -1.0);
        m_trimmed->clear();
    }
    m_hint->setVisible(recordingPresent && !m_isRecording);
    m_play->setEnabled(engineDa && recordingPresent && !m_isRecording);
    {
        const QSignalBlocker rest(m_play);
        m_play->setChecked(isPlaying());
        m_play->setText(isPlaying() ? tr("■ Stop playing") : tr("▶ Play"));
    }
    m_withoutSilence->setEnabled(recordingPresent && !m_isRecording);
    m_normal->setEnabled(recordingPresent && !m_isRecording);

    // der Titel sagt, was offen ist; Save gibt es nur fuer ein eigenes Sample
    setWindowTitle(m_soundRef.isEmpty() ? tr("Record sample") : tr("Edit sample – %1").arg(sampleTitle(m_soundRef)));
    const bool own = origin() == Origin::Own;
    m_saveAs->setEnabled(recordingPresent && !m_isRecording);
    m_save->setEnabled(recordingPresent && !m_isRecording && own);
    if (own)
        m_save->setToolTip(tr("Replace %1 in My samples").arg(sampleTitle(m_soundRef)));
    else if (origin() == Origin::Recording)
        m_save->setToolTip(tr("A new recording has no name yet — use Save as..."));
    else
        m_save->setToolTip(tr("Built-in sounds and files stay as they are — use Save as..."));
    showWave();
}

void RecordingWindow::closeEvent(QCloseEvent* event)
{
    if (!m_saved && changed() &&
        QMessageBox::question(this, windowTitle(),
                              m_fresh ? tr("The recording is not saved.\nDiscard it?") : tr("Your changes are not saved.\nDiscard them?")) !=
            QMessageBox::Yes)
    {
        event->ignore();
        return;
    }
    stop();
    if (m_engine != nullptr && m_isRecording) (void)m_engine->recordStop();
    if (m_wave && m_phase != WavePhase::Ready)
    {
        // Stufe 15k-1: der Loop spielte zur Aufnahme — er haelt mit dem Fenster
        if (m_engine != nullptr) m_engine->setRecordClock({});
        if (m_wave->stop) m_wave->stop();
        m_phase = WavePhase::Ready;
    }
    m_isRecording = false;
    m_tickTimer->stop();
    m_indicatorLightTick->stop();
    setIndicatorLight(IndicatorLight::Off);
    QWidget::closeEvent(event);
}

// --- Stufe 15k-1: Aufnahme in einen Wave-Clip --------------------------------------------

void RecordingWindow::beginWaveClip(WaveRecording job)
{
    begin();
    WaveRecordingPlan plan = job.plan;
    // MH1 a: was beim letzten Mal waehrend des Takes spielte — ohne Kopfhoerer bleibt es so
    if (const QVariant remembered = QSettings().value(QLatin1String(kRememberedMonitor)); remembered.isValid())
        plan.monitor = static_cast<Monitor>(std::clamp(remembered.toInt(), 0, static_cast<int>(Monitor::Free)));
    m_wave = std::move(job);
    m_takeFree = false;
    setPlan(plan);
    updateCheckBoxes();
    // die gemerkte Latenz fuer dieses Paar aus Eingang und Ausgang (WV10-1 a)
    const std::optional<double> remembered =
        rememberedLatencyMs(m_input->currentData(Qt::UserRole + 1).toString(), m_wave->output);
    setLatencyMs(remembered.value_or(0.0));
    m_latencyStatus->setText(remembered ? tr("measured · %1 → %2").arg(m_input->currentText(), m_wave->output)
                                   : tr("not measured yet"));
    showAll();
}

WaveRecordingPlan RecordingWindow::plan() const
{
    WaveRecordingPlan p;
    p.startBar = m_startBar->value() - 1;
    p.countIn = m_countIn->currentData().toInt();
    p.bars = m_length->currentData().toInt();
    p.monitor = static_cast<Monitor>(m_monitor->currentData().toInt());
    return p;
}

void RecordingWindow::setPlan(const WaveRecordingPlan& plan)
{
    const QSignalBlocker a(m_startBar);
    const QSignalBlocker b(m_countIn);
    const QSignalBlocker c(m_length);
    const QSignalBlocker d(m_monitor);
    m_startBar->setValue(plan.startBar + 1);
    m_countIn->setCurrentIndex(std::max(0, m_countIn->findData(std::clamp(plan.countIn, 0, 2))));
    // eine Laenge, die die Liste nicht kennt (die eines Musters), kommt dazu
    int index = m_length->findData(plan.bars);
    if (index < 0)
    {
        m_length->addItem(plan.bars == 1 ? tr("1 bar") : tr("%1 bars").arg(plan.bars), plan.bars);
        index = m_length->count() - 1;
    }
    m_length->setCurrentIndex(index);
    m_monitor->setCurrentIndex(std::max(0, m_monitor->findData(static_cast<int>(plan.monitor))));
    showAll();
}

double RecordingWindow::latencyMs() const
{
    return m_latency->value();
}

void RecordingWindow::setLatencyMs(double ms)
{
    m_latency->setValue(static_cast<int>(std::lround(ms)));
}

bool RecordingWindow::openLatencyMeasurement(bool showWindow)
{
    if (!m_wave) return false;
    if (m_latencyWindow == nullptr)
    {
        m_latencyWindow = new LatencyWindow(this);
        connect(m_latencyWindow, &LatencyWindow::latencySelected, this, [this](double ms) {
            setLatencyMs(ms);
            m_latencyStatus->setText(tr("measured · %1 → %2").arg(m_input->currentText(), m_wave ? m_wave->output : QString()));
        });
    }
    m_latencyWindow->set(m_engine, m_input->currentData().toInt(), m_input->currentData(Qt::UserRole + 1).toString(),
                           m_wave->output);
    if (showWindow)
    {
        m_latencyWindow->show();
        m_latencyWindow->raise();
        m_latencyWindow->activateWindow();
    }
    return true;
}

LatencyWindow* RecordingWindow::latencyWindow() const
{
    return m_latencyWindow;
}

double RecordingWindow::barFramesNow() const
{
    return m_wave ? barFrames(m_version.loop, m_wave->rate) : 0.0;
}

std::int64_t RecordingWindow::latencyFrames() const
{
    return m_wave ? std::llround(latencyMs() * m_wave->rate / 1000.0) : 0;
}

bool RecordingWindow::startWave()
{
    if (!m_wave || m_engine == nullptr || m_input->count() == 0 || m_phase != WavePhase::Ready) return false;
    if (!m_wave->play || !m_wave->clock || m_wave->rate <= 0) return false;
    stop();
    m_message.clear();
    m_data.reset();
    m_takeBars = 0;
    m_version = recordingVersion(m_wave->loop, plan());
    // die Stelle, an der der Take beginnt — wie der Rechenkern einen Takt rechnet
    const Loop& f = m_version.loop;
    // SPT-3: ueber die Tempoachse; ohne Tempo-Spur `takt * schritteJeTakt * schrittFrames`
    const TempoMap axis = f.timeline();
    m_fromClock = std::llround(axis.frameAt(static_cast<double>(m_version.recordingBar) * f.stepsPerBar(), m_wave->rate));
    const int bars = plan().bars;
    const double steps = static_cast<double>(bars) * f.stepsPerBar();
    m_toClock = bars <= 0      ? -1
               : axis.fixed() ? m_fromClock + std::llround(steps * axis.stepFramesAt(0.0, m_wave->rate))
                              : std::llround(axis.frameAt(static_cast<double>(m_version.recordingBar) * f.stepsPerBar() + steps,
                                                            m_wave->rate));
    if (!m_wave->play(f, m_version.playbackBar))
    {
        m_message = tr("The loop can't play now — the Composer has the audio.");
        showAll();
        return false;
    }
    m_phase = WavePhase::Waiting;
    m_tickTimer->start();
    m_smooth.forget();
    m_indicatorLightTick->start();  // LD1 a
    showAll();
    return true;
}

void RecordingWindow::tickWave()
{
    const std::int64_t clock = m_wave->clock();
    if (m_phase == WavePhase::Waiting)
    {
        // erst wenn der Loop hoerbar spielt: dann laeuft die Uhr, und die Aufnahme haengt an ihr
        if (m_wave->ready && !m_wave->ready()) return;
        m_engine->setRecordClock(m_wave->clock);
        if (!m_engine->recordStart(m_input->currentData().toInt(), m_wave->rate, kWaveMaxSeconds))
        {
            m_engine->setRecordClock({});
            if (m_wave->stop) m_wave->stop();
            m_phase = WavePhase::Ready;
            m_tickTimer->stop();
            m_message = tr("Could not open this input. Is the microphone allowed for desktop apps in the Windows privacy settings?");
            showAll();
            return;
        }
        m_isRecording = true;
        m_phase = WavePhase::Recording;
    }
    // der Pegel wie beim Sample
    const float peak = m_engine->recordLevel();
    const double db = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak)) : -100.0;
    m_level->setValue(static_cast<int>(std::clamp((db + 48.0) / 48.0, 0.0, 1.0) * 100.0));
    // zu Ende: nach dem Ende des Takes und der Latenz, und einem Rest fuer die Bloecke
    const auto rest = static_cast<std::int64_t>(0.1 * m_wave->rate);
    if (m_toClock >= 0 && clock >= m_toClock + latencyFrames() + rest)
    {
        finishWave();
        return;
    }
    if (!m_engine->isRecording())
    {
        // die hoechste Laenge ist erreicht: der Take endet, wo er ist
        if (m_toClock < 0) m_toClock = std::max(m_fromClock + 1, clock - latencyFrames());
        finishWave();
        return;
    }
    showAll();
}

void RecordingWindow::stopWave()
{
    const std::int64_t heard = m_wave->clock() - latencyFrames();
    if (m_phase == WavePhase::Waiting || heard < m_fromClock)
    {
        // noch vor dem Take (beim Einzaehlen): nichts behalten
        if (m_isRecording) (void)m_engine->recordStop();
        m_engine->setRecordClock({});
        m_isRecording = false;
        if (m_wave->stop) m_wave->stop();
        m_phase = WavePhase::Ready;
        m_tickTimer->stop();
        m_level->setValue(0);  // der Pegel blieb sonst stehen (Bild Patrik S169)
        showAll();
        return;
    }
    if (m_phase != WavePhase::Recording) return;
    if (m_toClock < 0)
    {
        // bis Stop: der Take endet am Ende des Takts, in dem Stop gehoert wurde
        const double bar = barFramesNow();
        const auto bars = std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil((heard - m_fromClock) / bar)));
        m_toClock = m_fromClock + std::llround(static_cast<double>(bars) * bar);
    }
    m_phase = WavePhase::Ending;
    showAll();
}

void RecordingWindow::finishWave()
{
    std::vector<float> data = m_engine->recordStop();
    const std::vector<IAudioEngine::RecordClockMark> markers = m_engine->recordClockMarks();
    m_engine->setRecordClock({});
    m_isRecording = false;
    if (m_wave->stop) m_wave->stop();
    m_phase = WavePhase::Ready;
    m_tickTimer->stop();
    m_level->setValue(0);
    const std::optional<std::int64_t> offset = clockOffset(markers);
    if (!offset || data.size() < 4)
    {
        m_message = tr("Nothing arrived from this input.");
        showAll();
        return;
    }
    const double bar = barFramesNow();
    m_takeBars = bar > 0.0 ? std::max(1, static_cast<int>(std::lround(static_cast<double>(m_toClock - m_fromClock) / bar))) : 0;
    m_takeFree = false;
    setRecording(cutTake(data, *offset, latencyFrames(), m_fromClock, m_toClock), m_wave->rate);
    // ein Take wird nicht an der Stille geschnitten: er sitzt im Takt
    m_excerpt = Excerpt{0, frames()};
    showAll();
}

bool RecordingWindow::startFree()
{
    if (m_engine == nullptr || m_input->count() == 0 || m_isRecording || m_wave->rate <= 0) return false;
    stop();
    m_message.clear();
    // LD1 a: die Aufnahme ist die Uhr — erst zaehlt die Leuchte still ein, dann beginnt der Take
    // auf der Eins; mit einer festen Laenge steht sein Ende schon fest
    const double bar = barFrames(m_wave->loop, m_wave->rate);
    const WaveRecordingPlan p = plan();
    m_freeFrom = std::llround(std::clamp(p.countIn, 0, 2) * bar);
    m_freeTo = p.bars > 0 ? m_freeFrom + std::llround(p.bars * bar) : -1;
    if (!m_engine->recordStart(m_input->currentData().toInt(), m_wave->rate, kWaveMaxSeconds))
    {
        m_message = tr("Could not open this input. Is the microphone allowed for desktop apps in the Windows privacy settings?");
        showAll();
        return false;
    }
    m_isRecording = true;
    m_smooth.forget();
    m_tickTimer->start();
    m_indicatorLightTick->start();
    showAll();
    return true;
}

void RecordingWindow::stopFree()
{
    m_isRecording = false;
    std::vector<float> data = m_engine->recordStop();
    m_tickTimer->stop();
    m_level->setValue(0);
    const double bar = barFrames(m_wave->loop, m_wave->rate);
    const auto da = static_cast<std::int64_t>(data.size() / 2);
    if (da <= m_freeFrom + 1 || bar <= 0.0)
    {
        m_message = tr("Nothing arrived from this input.");
        showAll();
        return;
    }
    // voll geworden ohne Stop: bis zum Ende des Takts, der Rest ist still
    const std::int64_t to = m_freeTo >= 0 ? m_freeTo
                                            : m_freeFrom + std::llround(std::ceil((da - m_freeFrom) / bar) * bar);
    m_takeBars = std::max(1, static_cast<int>(std::lround((to - m_freeFrom) / bar)));
    m_takeFree = true;
    // der Take ab der Eins nach dem Einzaehlen; Trim silence wie beim Sample, aber nur hinten
    setRecording(cutTake(data, 0, 0, m_freeFrom, to), m_wave->rate);
}

Excerpt RecordingWindow::withoutSilenceHere() const
{
    Excerpt a = withoutSilence(*m_data, m_rate);
    if (m_wave && m_takeFree) a.from = 0;  // LD1 a: der Take beginnt auf der Eins
    return a;
}

void RecordingWindow::indicatorLightTick()
{
    std::int64_t position = -1;
    const qint64 ms = m_time.elapsed();
    if (m_wave && m_engine != nullptr && m_phase == WavePhase::Ready && m_isRecording)
    {
        // frei: Abtastwert 0 der Aufnahme ist die Eins des ersten Einzaehltakts
        m_smooth.read(m_engine->recordedFrames(), ms);
        position = m_smooth.now(ms, m_wave->rate);
    }
    else if (m_wave && m_wave->clock && m_phase != WavePhase::Ready && !(m_wave->ready && !m_wave->ready()))
    {
        // im Takt: die Uhr der Wiedergabe steht auf Takten des Loops
        m_smooth.read(m_wave->clock(), ms);
        position = m_smooth.now(ms, m_wave->rate);
    }
    else if (m_phase == WavePhase::Ready)
        m_indicatorLightTick->stop();  // nichts laeuft mehr (beim Laden des Loops wartet sie)
    setIndicatorLight(m_wave ? indicatorLightAt(position, m_wave->loop, m_wave->rate) : IndicatorLight::Off);
}

void RecordingWindow::setIndicatorLight(IndicatorLight indicatorLight)
{
    if (indicatorLight == m_indicatorLight) return;
    m_indicatorLight = indicatorLight;
    const char* color = indicatorLight == IndicatorLight::One ? "#ff4d3d" : indicatorLight == IndicatorLight::Beat ? "#c9862b" : "#3c3c3c";
    m_indicatorLightImage->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 9px; border: 1px solid #222;")
                                    .arg(QLatin1String(color)));
}

void RecordingWindow::updateCheckBoxes()
{
    if (!m_wave) return;
    // frei: wie ein Sample, vorn und hinten ohne Stille — im Takt: wie er ankam
    const bool free = plan().monitor == Monitor::Free;
    const QSignalBlocker a(m_withoutSilence);
    const QSignalBlocker b(m_normal);
    m_withoutSilence->setChecked(free);
    m_normal->setChecked(false);
}

int RecordingWindow::takeBars() const
{
    if (!m_wave || !m_takeFree) return m_takeBars;
    const double bar = barFrames(m_wave->loop, m_rate);
    const std::int64_t length = m_excerpt.frames();
    if (bar <= 0.0 || length <= 0) return 0;
    return std::max(1, static_cast<int>(std::ceil(static_cast<double>(length) / bar)));
}

QString RecordingWindow::keepTake()
{
    if (!m_wave || takeBars() <= 0 || frames() <= 0) return {};
    // der erste freie Name „Take 1", „Take 2" …
    QString name;
    for (int n = 1; n < 10000 && name.isEmpty(); ++n)
    {
        const QString candidate = ownName(tr("Take %1").arg(n));
        if (!candidate.isEmpty() && ownSampleFile(candidate).isEmpty()) name = candidate;
    }
    const QString soundRef = name.isEmpty() ? QString() : saveRecording(result(), m_rate, name);
    if (soundRef.isEmpty()) return {};
    m_saved = true;
    Q_EMIT waveTakeKept(soundRef, plan().startBar, takeBars());
    close();
    return soundRef;
}

void RecordingWindow::discardTake()
{
    m_data.reset();
    m_takeBars = 0;
    m_takeFree = false;
    m_saved = true;
    m_excerpt = {};
    showImage();
    showAll();
}

QString RecordingWindow::stripText() const
{
    if (!m_wave) return {};
    const WaveRecordingPlan p = plan();
    const int start = p.startBar + 1;
    QStringList parts;
    if (p.monitor == Monitor::Free && m_phase == WavePhase::Ready)
    {
        // MH2 a, LD1 a: nichts spielt — die Leuchte zaehlt still ein, der Take beginnt auf der Eins
        if (m_isRecording && m_wave->rate > 0)
        {
            const double bar = std::max(1.0, barFrames(m_wave->loop, m_wave->rate));
            const std::int64_t now = m_engine != nullptr ? m_engine->recordedFrames() : 0;
            if (now < m_freeFrom)
                parts << tr("counting in with the light…");
            else
                parts << tr("recording bar %1").arg(start + static_cast<int>((now - m_freeFrom) / bar));
            if (p.bars <= 0 && m_freeTo >= 0) parts << tr("ends at the end of the bar");
        }
        else if (takeBars() > 0)
            parts << tr("take: bar %1 – %2 (%3 bars)").arg(start).arg(start + takeBars() - 1).arg(takeBars());
        else
        {
            if (p.countIn > 0) parts << (p.countIn == 1 ? tr("the light counts in 1 bar") : tr("the light counts in %1 bars").arg(p.countIn));
            parts << (p.bars > 0 ? tr("bar %1 – %2 · recording").arg(start).arg(start + p.bars - 1)
                                  : tr("from bar %1 · recording until Stop, to the end of that bar").arg(start));
        }
        parts << tr("nothing plays");
        return parts.join(QStringLiteral(" | "));
    }
    if (p.countIn > 0) parts << tr("bar %1 · count-in").arg(start - p.countIn < 1 ? QStringLiteral("…") : QString::number(start - p.countIn));
    if (m_phase == WavePhase::Recording || m_phase == WavePhase::Ending)
    {
        const double bar = barFramesNow();
        const std::int64_t heard = m_wave->clock() - latencyFrames();
        if (heard < m_fromClock)
            parts << tr("counting in…");
        else
            parts << tr("recording bar %1").arg(start + static_cast<int>((heard - m_fromClock) / std::max(1.0, bar)));
        if (m_phase == WavePhase::Ending) parts << tr("ends at the end of the bar");
    }
    else if (m_phase == WavePhase::Waiting)
        parts << tr("preparing the loop…");
    else if (takeBars() > 0)
        parts << tr("take: bar %1 – %2 (%3 bars)").arg(start).arg(start + takeBars() - 1).arg(takeBars());
    else
        parts << (p.bars > 0 ? tr("bar %1 – %2 · recording").arg(start).arg(start + p.bars - 1)
                              : tr("from bar %1 · recording until Stop, to the end of that bar").arg(start));
    // MH1 a: was waehrend des Takes spielt, wenn es nicht der Loop ist
    if (p.monitor == Monitor::ClickOnly) parts << tr("only the click plays");
    return parts.join(QStringLiteral(" | "));
}

void RecordingWindow::showWave()
{
    const bool wave = m_wave.has_value();
    m_waveRow->setVisible(wave);
    m_keep->setVisible(wave);
    m_discard->setVisible(wave);
    m_save->setVisible(!wave);
    m_saveAs->setVisible(!wave);
    m_publish->setVisible(!wave);
    // MH2 a: frei aufgenommen gilt, was fuer ein Sample gilt — im Takt sind die Haken nicht zu sehen
    const bool free = wave && (plan().monitor == Monitor::Free || m_takeFree);
    m_withoutSilence->setVisible(!wave || free);
    m_normal->setVisible(!wave || free);
    if (!wave) return;
    setWindowTitle(tr("Record wave clip"));
    const bool running = m_phase != WavePhase::Ready || m_isRecording;
    m_record->setEnabled(m_engine != nullptr && m_input->count() > 0 && !running);
    m_stop->setEnabled(running);
    for (QWidget* field : std::initializer_list<QWidget*>{m_startBar, m_monitor, m_input})
        field->setEnabled(!running);
    for (QWidget* field : std::initializer_list<QWidget*>{m_countIn, m_length}) field->setEnabled(!running);
    // frei spielt nichts: es gibt keinen Weg zum Lautsprecher und zurueck, keine Latenz abzuziehen
    m_latency->setEnabled(!running && plan().monitor != Monitor::Free);
    m_strip->setText(stripText());
    m_keep->setEnabled(!running && takeBars() > 0 && frames() > 0);
    m_discard->setEnabled(!running && frames() > 0);
    if (running) m_status->setText(m_phase == WavePhase::Waiting ? tr("Preparing the loop…") : tr("Recording…"));
}

}  // namespace lumi::loop
