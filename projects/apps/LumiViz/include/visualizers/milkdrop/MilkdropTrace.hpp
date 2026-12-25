/**
 ****************************************************************************************
 * @file   MilkdropTrace.hpp
 * @brief  Diagnostic trace for the MilkDrop host (Session 41, C1/C2 finding):
 *         writes decisions of the load and render path with time stamps to a
 *         log file, so that the complete way of a preset (parse →
 *         classification → transpile → GL program → render branch)
 *         can be retraced
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * - File: `<TEMP>/lumiviz_milkdrop_trace.log` — cleared at the FIRST log entry
 *   of the process (one run = one log); it starts with a
 *   header line (exe path + PID) for verifying the binary.
 * - Thread-safe (mutex) and deliberately WITHOUT BasicLogger: the render path
 *   entries come from the render thread (BasicLogger is off limits there).
 * - The callers log only EVENTS and STATE CHANGES (no
 *   per-frame spam) — the file stays small, the log always stays on.
 * - `LUMIVIZ_MILKDROP_TRACE=0` (environment variable) switches the trace off;
 *   `setEcho(true)` additionally mirrors entries to stderr (standalone).
 ****************************************************************************************
 */

#pragma once

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QString>
#include <QThread>

#include <atomic>
#include <cstdio>

namespace lumi::milkdrop::trace {

/// @brief Path of the trace file (fixed in the temp directory, one log per run)
[[nodiscard]] inline QString filePath()
{
    return QDir::tempPath() + QStringLiteral("/lumiviz_milkdrop_trace.log");
}

namespace detail {
inline std::atomic<bool>& echoFlag()
{
    static std::atomic<bool> echo{false};
    return echo;
}
} // namespace detail

/// @brief Additionally mirror entries to stderr (standalone console)
inline void setEcho(bool on)
{
    detail::echoFlag().store(on, std::memory_order_relaxed);
}

/// @brief Trace active? (environment variable LUMIVIZ_MILKDROP_TRACE=0 → off)
[[nodiscard]] inline bool enabled()
{
    static const bool on = qgetenv("LUMIVIZ_MILKDROP_TRACE") != QByteArrayLiteral("0");
    return on;
}

/**
 * @brief Write one trace line (time stamp + thread ID)
 *
 * Opens the file in append mode for each entry (no open handle, every
 * entry is on disk immediately — important if the app crashes afterwards).
 */
inline void log(const QString& message)
{
    if (!enabled()) return;

    static QMutex mutex;
    QMutexLocker lock(&mutex);

    static bool firstEntry = true;
    QFile file(filePath());
    const QIODevice::OpenMode mode =
        firstEntry ? (QIODevice::WriteOnly | QIODevice::Truncate)
                   : (QIODevice::WriteOnly | QIODevice::Append);
    if (!file.open(mode)) return;
    if (firstEntry)
    {
        firstEntry = false;
        const QString exe = (QCoreApplication::instance() != nullptr)
                                ? QCoreApplication::applicationFilePath()
                                : QStringLiteral("<keine QCoreApplication>");
        const QString head = QStringLiteral("==== LumiViz Milkdrop-Trace ==== %1 | exe=%2 | pid=%3\n")
                                 .arg(QDateTime::currentDateTime().toString(Qt::ISODate))
                                 .arg(exe)
                                 .arg(QCoreApplication::applicationPid());
        file.write(head.toUtf8());
    }

    const QString line =
        QStringLiteral("[%1|T%2] %3\n")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")))
            .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16)
            .arg(message);
    file.write(line.toUtf8());
    file.close();

    if (detail::echoFlag().load(std::memory_order_relaxed))
    {
        std::fputs(qPrintable(line), stderr);
        std::fflush(stderr);
    }
}

} // namespace lumi::milkdrop::trace
