/**
 * @file ExportWindow.cpp
 * @brief Loop: the *Export audio* window (stage 30c)
 */

#include "loop/ExportWindow.hpp"

#include <QButtonGroup>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

namespace lumi::loop
{

namespace
{

constexpr char kFormat[] = "loop/exportFormat";
constexpr char kFolder[] = "loop/exportFolder";
constexpr char kEnd[] = "loop/exportEnding";
constexpr char kPasses[] = "loop/exportPasses";
/// The warning color as in the Match loudness dialog (LoudnessDialog) and in the Composer's time field.
constexpr char kWarningColor[] = "color: #d8b400;";

std::function<void(const QString&)>& folderRevealer()
{
    static std::function<void(const QString&)> pointer;
    return pointer;
}

QString timeText(double ms)
{
    const auto seconds = static_cast<qint64>(std::llround(ms / 1000.0));
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

QString secondsText(std::int64_t frames, int rate)
{
    return QString::number(rate > 0 ? static_cast<double>(frames) / rate : 0.0, 'f', 1);
}

QString sizeText(qint64 bytes)
{
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(std::max<qint64>(1, bytes / 1024));
    return QStringLiteral("%1 MB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
}

QString formatKey(audio::WavDepth depth)
{
    switch (depth)
    {
    case audio::WavDepth::Pcm24: return QStringLiteral("pcm24");
    case audio::WavDepth::Pcm16: return QStringLiteral("pcm16");
    case audio::WavDepth::Float32: break;
    }
    return QStringLiteral("float32");
}

}  // namespace

ExportWindow::ExportWindow(ExportRequest initialRequest, QString loopName, QString clipText, Decoder decoder,
                             QWidget* parent)
    : QDialog(parent), m_template(std::move(initialRequest)), m_loopName(std::move(loopName)), m_clipText(std::move(clipText)),
      m_decoder(std::move(decoder))
{
    setObjectName(QStringLiteral("exportAudio"));
    setWindowTitle(tr("Export audio"));
    build();
    showSelection();
}

ExportWindow::~ExportWindow()
{
    m_job.reset();  // cancels and waits before the fields go away
}

void ExportWindow::setFolderRevealerForTests(std::function<void(const QString&)> pointer)
{
    folderRevealer() = std::move(pointer);
}

QString ExportWindow::containedText(const ExportRequest& request)
{
    switch (request.kind)
    {
    case ExportKind::Clip:
        return tr("the clip with its effects, expression and tail — without channel fader and loop volume");
    case ExportKind::Loop:
        return request.loop.limiter ? tr("the whole loop as you hear it here — with faders, loop volume and limiter")
                                   : tr("the whole loop as you hear it here — with faders and loop volume (limiter off)");
    case ExportKind::Excerpt:
        return tr("the loop from %1 for %2, with its faders — without the composition's gain, fades and limiter")
            .arg(timeText(request.offsetMs), timeText(request.lengthMs));
    }
    return {};
}

void ExportWindow::build()
{
    auto* outer = new QVBoxLayout(this);
    m_selection = new QWidget(this);
    auto* form = new QFormLayout(m_selection);
    form->setContentsMargins(0, 0, 0, 0);

    auto* clip = new QLabel(m_clipText, m_selection);
    clip->setObjectName(QStringLiteral("exportClip"));
    form->addRow(tr("Clip:"), clip);
    m_contained = new QLabel(containedText(m_template), m_selection);
    m_contained->setObjectName(QStringLiteral("exportContains"));
    m_contained->setWordWrap(true);
    form->addRow(tr("Contains:"), m_contained);

    // the file: suggestion in the remembered folder
    QSettings settings;
    QString folder = settings.value(QLatin1String(kFolder)).toString();
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) folder = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    auto* fileRow = new QWidget(m_selection);
    auto* fileLayout = new QHBoxLayout(fileRow);
    fileLayout->setContentsMargins(0, 0, 0, 0);
    m_file = new QLineEdit(QDir::toNativeSeparators(QDir(folder).filePath(exportName(m_loopName, m_template))), fileRow);
    m_file->setObjectName(QStringLiteral("exportFile"));
    m_file->setMinimumWidth(320);
    m_select = new QPushButton(tr("Browse..."), fileRow);
    m_select->setObjectName(QStringLiteral("exportBrowse"));
    fileLayout->addWidget(m_file, 1);
    fileLayout->addWidget(m_select);
    form->addRow(tr("File:"), fileRow);
    connect(m_select, &QPushButton::clicked, this, [this] { selectFile(); });
    connect(m_file, &QLineEdit::textChanged, this, [this] { checkFile(); });

    // the format (WX2 a): 32-bit float preselected, the last choice remembered
    auto* formats = new QWidget(m_selection);
    auto* formatLayout = new QVBoxLayout(formats);
    formatLayout->setContentsMargins(0, 0, 0, 0);
    m_float = new QRadioButton(tr("32-bit float"), formats);
    m_float->setObjectName(QStringLiteral("exportFormatFloat"));
    m_float->setToolTip(tr("Keeps every value, also above 0 dB — the best for further work"));
    m_pcm24 = new QRadioButton(tr("24-bit"), formats);
    m_pcm24->setObjectName(QStringLiteral("exportFormat24"));
    m_pcm24->setToolTip(tr("Values above 0 dB are clipped"));
    m_pcm16 = new QRadioButton(tr("16-bit (dither)"), formats);
    m_pcm16->setObjectName(QStringLiteral("exportFormat16"));
    m_pcm16->setToolTip(tr("Like a CD; values above 0 dB are clipped"));
    auto* group = new QButtonGroup(this);
    for (QRadioButton* button : {m_float, m_pcm24, m_pcm16})
    {
        group->addButton(button);
        formatLayout->addWidget(button);
    }
    const QString format = settings.value(QLatin1String(kFormat)).toString();
    (format == QLatin1String("pcm24") ? m_pcm24 : format == QLatin1String("pcm16") ? m_pcm16 : m_float)->setChecked(true);
    form->addRow(tr("Format:"), formats);

    // for the whole loop: Ending and Passes (WX9 a)
    if (m_template.kind == ExportKind::Loop)
    {
        auto* ends = new QWidget(m_selection);
        auto* endLayout = new QVBoxLayout(ends);
        endLayout->setContentsMargins(0, 0, 0, 0);
        m_seamless = new QRadioButton(tr("Seamless loop"), ends);
        m_seamless->setObjectName(QStringLiteral("exportSeamless"));
        m_seamless->setToolTip(tr("One pass as it sounds from the second on — repeats without a gap"));
        m_withTail = new QRadioButton(tr("With tail"), ends);
        m_withTail->setObjectName(QStringLiteral("exportWithTail"));
        m_withTail->setToolTip(tr("Starts from silence and rings out after the end"));
        auto* endGroup = new QButtonGroup(this);
        endGroup->addButton(m_seamless);
        endGroup->addButton(m_withTail);
        endLayout->addWidget(m_seamless);
        endLayout->addWidget(m_withTail);
        (settings.value(QLatin1String(kEnd)).toString() == QLatin1String("tail") ? m_withTail : m_seamless)
            ->setChecked(true);
        form->addRow(tr("Ending:"), ends);
        m_passes = new QSpinBox(m_selection);
        m_passes->setObjectName(QStringLiteral("exportPasses"));
        m_passes->setRange(1, kPassesMax);
        m_passes->setValue(std::clamp(settings.value(QLatin1String(kPasses), 1).toInt(), 1, kPassesMax));
        m_passes->setToolTip(tr("How many times the loop plays in the file"));
        form->addRow(tr("Passes:"), m_passes);
    }
    outer->addWidget(m_selection);

    // progress, result, warning
    m_progressBar = new QProgressBar(this);
    m_progressBar->setObjectName(QStringLiteral("exportProgress"));
    m_progressBar->setRange(0, 100);
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("exportStatus"));
    m_status->setWordWrap(true);
    m_warning = new QLabel(this);
    m_warning->setObjectName(QStringLiteral("exportWarning"));
    m_warning->setWordWrap(true);
    m_warning->setStyleSheet(QLatin1String(kWarningColor));
    outer->addWidget(m_progressBar);
    outer->addWidget(m_status);
    outer->addWidget(m_warning);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    m_folder = new QPushButton(tr("Show in folder"), this);
    m_folder->setObjectName(QStringLiteral("exportShowFolder"));
    m_cancel = new QPushButton(tr("Cancel"), this);
    m_cancel->setObjectName(QStringLiteral("exportCancel"));
    m_export = new QPushButton(tr("Export"), this);
    m_export->setObjectName(QStringLiteral("exportStart"));
    m_export->setDefault(true);
    m_close = new QPushButton(tr("Close"), this);
    m_close->setObjectName(QStringLiteral("exportClose"));
    for (QPushButton* button : {m_folder, m_cancel, m_export, m_close}) buttons->addWidget(button);
    outer->addLayout(buttons);

    connect(m_export, &QPushButton::clicked, this, [this] { (void)start(); });
    connect(m_cancel, &QPushButton::clicked, this, [this] { reject(); });
    connect(m_close, &QPushButton::clicked, this, [this] { accept(); });
    connect(m_folder, &QPushButton::clicked, this, [this] {
        const QString file = m_file->text();
        if (folderRevealer())
            folderRevealer()(file);
        else
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(file).absolutePath()));
    });

    m_clock = new QTimer(this);
    m_clock->setInterval(100);
    connect(m_clock, &QTimer::timeout, this, [this] { showStatus(); });
}

void ExportWindow::showSelection()
{
    m_selection->setEnabled(true);
    m_progressBar->hide();
    m_warning->clear();
    m_warning->hide();
    m_export->show();
    m_cancel->show();
    m_cancel->setText(tr("Cancel"));
    m_folder->hide();
    m_close->hide();
    checkFile();
}

void ExportWindow::checkFile()
{
    if (running()) return;
    const QString file = m_file->text().trimmed();
    m_export->setEnabled(!file.isEmpty());
    m_status->setText(!file.isEmpty() && QFileInfo::exists(file) ? tr("This file exists and will be replaced.") : QString());
}

void ExportWindow::selectFile()
{
    const QString selected = QFileDialog::getSaveFileName(this, tr("Export audio"), m_file->text(), tr("WAV (*.wav)"));
    if (!selected.isEmpty()) m_file->setText(QDir::toNativeSeparators(selected));
}

ExportRequest ExportWindow::requestNow() const
{
    ExportRequest request = m_template;
    QString file = QDir::fromNativeSeparators(m_file->text().trimmed());
    if (!file.endsWith(QLatin1String(".wav"), Qt::CaseInsensitive)) file += QStringLiteral(".wav");
    request.file = file;
    request.depth = m_pcm24->isChecked()   ? audio::WavDepth::Pcm24
                   : m_pcm16->isChecked() ? audio::WavDepth::Pcm16
                                          : audio::WavDepth::Float32;
    if (m_template.kind == ExportKind::Loop)
    {
        request.end = m_withTail->isChecked() ? LoopEnd::Tail : LoopEnd::Seamless;
        request.passes = m_passes->value();
    }
    return request;
}

void ExportWindow::remember() const
{
    const ExportRequest request = requestNow();
    QSettings settings;
    settings.setValue(QLatin1String(kFormat), formatKey(request.depth));
    settings.setValue(QLatin1String(kFolder), QFileInfo(request.file).absolutePath());
    if (m_template.kind == ExportKind::Loop)
    {
        settings.setValue(QLatin1String(kEnd), request.end == LoopEnd::Tail ? QStringLiteral("tail")
                                                                                       : QStringLiteral("seamless"));
        settings.setValue(QLatin1String(kPasses), request.passes);
    }
}

bool ExportWindow::start()
{
    // as long as a job exists — running or not yet shown — no second one starts
    if (m_job != nullptr || m_file->text().trimmed().isEmpty()) return false;
    const ExportRequest request = requestNow();
    m_file->setText(QDir::toNativeSeparators(request.file));
    remember();
    m_result.reset();
    m_job = std::make_unique<ExportJob>(request, m_decoder);
    m_selection->setEnabled(false);
    m_export->hide();
    m_progressBar->setValue(0);
    m_progressBar->show();
    m_warning->hide();
    showStatus();
    m_clock->start();
    return true;
}

void ExportWindow::waitForEnd()
{
    if (m_job == nullptr) return;
    m_job->wait();
    showStatus();
}

void ExportWindow::showStatus()
{
    if (m_job == nullptr) return;
    if (m_job->finished())
    {
        m_clock->stop();
        showEnd();
        return;
    }
    const ExportStatus status = m_job->status();
    switch (status.phase)
    {
    case ExportPhase::Tones:
        m_status->setText(tr("Preparing sounds… %1 / %2").arg(status.tonesDone).arg(status.tonesTotal));
        m_progressBar->setValue(status.tonesTotal > 0 ? 100 * status.tonesDone / status.tonesTotal : 0);
        break;
    case ExportPhase::Computing:
        m_status->setText(tr("Rendering… %1 %").arg(static_cast<int>(std::lround(100.0 * status.share))));
        m_progressBar->setValue(static_cast<int>(std::lround(100.0 * status.share)));
        break;
    case ExportPhase::Writing:
        m_status->setText(tr("Writing the file…"));
        m_progressBar->setValue(100);
        break;
    default:
        break;
    }
}

void ExportWindow::showEnd()
{
    const auto phase = m_job->status().phase;
    m_result = m_job->result();
    m_job.reset();
    if (phase == ExportPhase::Cancelled || !m_result)
    {
        showSelection();
        m_status->setText(tr("Export cancelled — nothing was written."));
        return;
    }
    const ExportResult& e = *m_result;
    if (phase == ExportPhase::Error)
    {
        showSelection();
        m_warning->setText(e.errorText);
        m_warning->show();
        return;
    }

    m_progressBar->hide();
    m_cancel->hide();
    m_folder->show();
    m_close->show();
    m_close->setDefault(true);
    const ExportRequest request = requestNow();
    QString duration = tr("Exported %1 s").arg(secondsText(e.frames, e.rate));
    if (e.frames > e.clipFrames) duration += tr(" (tail %1 s)").arg(secondsText(e.frames - e.clipFrames, e.rate));
    else if (request.kind == ExportKind::Loop && request.passes > 1) duration += tr(" (%1 passes)").arg(request.passes);
    m_status->setText(QStringLiteral("%1 · %2 · %3").arg(duration, depthText(request.depth), sizeText(e.bytes)));

    QStringList warnings;
    if (e.wav.truncated > 0)
        warnings << tr("%1 values above 0 dB were clipped — 32-bit float keeps them").arg(e.wav.truncated);
    if (e.tailTruncated)
        warnings << tr("The tail was cut after %1 s.").arg(kTailMaxMs / 1000);
    if (!e.report.isEmpty()) warnings << tr("Not found, silent: %1").arg(e.report.join(QStringLiteral("; ")));
    m_warning->setText(warnings.join(QLatin1Char('\n')));
    m_warning->setVisible(!warnings.isEmpty());
}

void ExportWindow::reject()
{
    if (running())
    {
        // Cancel during the export cancels it — the window stays
        m_job->abort();
        return;
    }
    QDialog::reject();
}

}  // namespace lumi::loop
