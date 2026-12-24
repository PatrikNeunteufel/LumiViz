/**
 ****************************************************************************************
 * @file   ScreenshotManager.cpp
 * @brief  ScreenshotManager implementation
 *
 * @author Patrik Neunteufel
 * @date   Juli 2026
 * @version 1.0.0
 ****************************************************************************************
 */

#include "UI/managers/ScreenshotManager.hpp"

#include "UI/widgets/VisualizerWidget.hpp"

#include <BasicLogger.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

namespace {

/// Name of the error file in the folder of the run (one per run, appended to).
constexpr auto kErrorLog = "fehler.log";

/// How far the upward search for the project asset folder goes.
constexpr int kMaxParentLevels = 12;

}  // namespace

// =============================================================================
// Construction
// =============================================================================

ScreenshotManager::ScreenshotManager(const QDateTime& startedAt, QObject* parent)
    : QObject(parent)
    , m_startedAt(startedAt)
{}

// =============================================================================
// Pure rules
// =============================================================================

QString ScreenshotManager::sessionFolderName(const QDateTime& startedAt)
{
    // Colons are forbidden in file names on Windows — hence
    // hyphens in the time. Order large->small, so that the
    // alphabetical order of the folders is also chronological.
    return startedAt.toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
}

QString ScreenshotManager::shotBaseName(const QString& presetPath)
{
    if (presetPath.isEmpty()) return QStringLiteral("visual");

    QString name = QFileInfo(presetPath).fileName();
    if (name.isEmpty()) return QStringLiteral("visual");

    // Keep the extension as part of the name (S45) and replace everything that does
    // not belong in a file name — preset names regularly contain
    // characters such as ':' or '?'.
    name.replace(QLatin1Char('.'), QLatin1Char('_'));
    static const QString kForbidden = QStringLiteral("<>:\"/\\|?*");
    for (QChar& c : name)
    {
        if (kForbidden.contains(c) || c.unicode() < 0x20) c = QLatin1Char('_');
    }
    return name;
}

QString ScreenshotManager::uniqueBaseName(
    const QString& base, const std::function<bool(const QString&)>& exists)
{
    if (!exists(base)) return base;
    for (int i = 2; i < 10000; ++i)
    {
        const QString candidate = base + QStringLiteral("_%1").arg(i);
        if (!exists(candidate)) return candidate;
    }
    return base;  // practically unreachable
}

// =============================================================================
// Store
// =============================================================================

QString ScreenshotManager::resolveBaseDir()
{
    const QString configured =
        QSettings().value(QStringLiteral("screenshot/baseDir")).toString();
    if (!configured.isEmpty()) return configured;

    // Without a setting: look for the asset folder of the project (the same
    // upward search as for the preset icons — the exe is deep inside out/).
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < kMaxParentLevels; ++i)
    {
        const QString candidate = dir.filePath(QStringLiteral("asset/calibration"));
        if (QFileInfo(candidate).isDir())
        {
            return candidate + QStringLiteral("/screenshot");
        }
        if (!dir.cdUp()) break;
    }

    // Outside the project tree (installed app): under "Pictures".
    const QString pictures =
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return (pictures.isEmpty() ? QDir::homePath() : pictures) +
           QStringLiteral("/LumiViz");
}

QString ScreenshotManager::sessionDir()
{
    if (!m_sessionDir.isEmpty()) return m_sessionDir;

    const QString path =
        resolveBaseDir() + QLatin1Char('/') + sessionFolderName(m_startedAt);
    if (!QDir().mkpath(path))
    {
        BasicLogger::logWarning("ScreenshotManager: cannot create " +
                                path.toStdString());
        return {};
    }
    m_sessionDir = path;
    BasicLogger::logInfo("ScreenshotManager: session folder " + path.toStdString());
    return m_sessionDir;
}

// =============================================================================
// Operation
// =============================================================================

void ScreenshotManager::attach(VisualizerWidget* widget)
{
    if (m_widget == widget) return;
    if (m_widget != nullptr) disconnect(m_widget, nullptr, this, nullptr);
    m_widget = widget;
    if (m_widget != nullptr)
    {
        connect(m_widget, &VisualizerWidget::frameCaptured,
                this, &ScreenshotManager::onFrameCaptured);
    }
}

void ScreenshotManager::setCurrentPreset(const QString& absolutePath)
{
    m_presetPath = absolutePath;
}

void ScreenshotManager::requestShot()
{
    if (m_widget == nullptr)
    {
        Q_EMIT shotFailed(tr("No visualizer to capture"));
        return;
    }
    // Record the preset status NOW: by the time the image arrives, the next
    // key press may long have loaded another preset.
    m_pending.enqueue(Pending{m_presetPath});
    m_widget->requestScreenshot();
}

void ScreenshotManager::reportProblem(const QString& context,
                                      const QStringList& problems)
{
    const QString dir = sessionDir();
    if (!dir.isEmpty())
    {
        QFile log(dir + QLatin1Char('/') + QLatin1String(kErrorLog));
        if (log.open(QIODevice::Append | QIODevice::Text))
        {
            QTextStream out(&log);
            out.setEncoding(QStringConverter::Utf8);
            out << QDateTime::currentDateTime().toString(Qt::ISODate) << "  ["
                << context << "]\n";
            out << "  Preset: "
                << (m_presetPath.isEmpty() ? QStringLiteral("(own chain)")
                                           : m_presetPath)
                << '\n';
            for (const QString& line : problems) out << "  " << line << '\n';
            out << '\n';
        }
        else
        {
            BasicLogger::logWarning("ScreenshotManager: cannot append " +
                                    log.fileName().toStdString());
        }
    }

    BasicLogger::logWarning("Problem (" + context.toStdString() + "): " +
                            problems.join(QStringLiteral(" | ")).toStdString());
    // An image along with it, so that it can be seen afterwards what it looked like.
    requestShot();
}

void ScreenshotManager::onFrameCaptured(const QImage& image)
{
    if (m_pending.isEmpty()) return;  // not requested by us
    const Pending pending = m_pending.dequeue();

    if (image.isNull())
    {
        Q_EMIT shotFailed(tr("Captured frame is empty"));
        return;
    }
    const QString dir = sessionDir();
    if (dir.isEmpty())
    {
        Q_EMIT shotFailed(tr("Cannot create the screenshot folder"));
        return;
    }

    const QString base = uniqueBaseName(
        shotBaseName(pending.presetPath), [&dir](const QString& candidate) {
            return QFileInfo::exists(dir + QLatin1Char('/') + candidate +
                                     QStringLiteral(".png"));
        });
    const QString pngPath = dir + QLatin1Char('/') + base + QStringLiteral(".png");

    if (!image.save(pngPath))
    {
        Q_EMIT shotFailed(tr("Cannot write %1").arg(pngPath));
        return;
    }

    // Accompanying note: the absolute path of the preset. Deliberately a file of its own
    // and not just the file name in the image name — when calibrating,
    // presets of the same name exist in different collections.
    QFile note(dir + QLatin1Char('/') + base + QStringLiteral(".txt"));
    if (note.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&note);
        out.setEncoding(QStringConverter::Utf8);
        out << (pending.presetPath.isEmpty()
                    ? QStringLiteral("(own chain, no preset loaded)")
                    : QDir::toNativeSeparators(pending.presetPath))
            << '\n';
    }

    BasicLogger::logInfo("Screenshot: " + pngPath.toStdString());
    Q_EMIT shotWritten(pngPath);
}
