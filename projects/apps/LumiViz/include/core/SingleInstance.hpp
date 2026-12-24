/**
 * @file SingleInstance.hpp
 * @brief One running app per exe file; a second start hands its file
 *        over to the running one (S101, decisions Patrik X1: a, X1b: a)
 *
 * Explorer starts the program anew for every double click. So that the
 * file arrives in the running LumiViz instead of opening a second one:
 *
 *  - The first start takes a lock (a lock file in the temp folder) and
 *    listens under a name (local channel, `QLocalServer`).
 *  - Every further start of the same exe does not get the lock, sends the
 *    path of its file (or nothing) to the running app and quits.
 *
 * **Per exe file:** the name depends on the path of the exe and on the user. Two
 * different builds (Debug, Testing, Release) run side by side, the same exe
 * twice does not. The switch `--new-instance` bypasses all of this.
 *
 * **Limit:** if an app holds the lock but does not answer within the
 * patience time (it hangs or is just starting up and not listening yet),
 * the new start runs on by itself (`Role::Alone`) without listening.
 */
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

class QLocalServer;
class QLockFile;

namespace lumi::core
{

class SingleInstance : public QObject
{
    Q_OBJECT

public:
    enum class Role
    {
        First,       ///< this app is the running one and listens
        HandedOver,  ///< another one is running and has received the file — quit
        Alone       ///< another one holds the lock but could not be reached
    };

    explicit SingleInstance(QObject* parent = nullptr);
    ~SingleInstance() override;

    /// The name for this exe and this user. Case and
    /// the kind of separators in the path do not matter.
    [[nodiscard]] static QString nameFor(const QString& exePath);
    /// The lock file for a name (temp folder).
    [[nodiscard]] static QString lockFile(const QString& name);
    /// Is `--new-instance` among the arguments?
    [[nodiscard]] static bool newInstanceRequested(const QStringList& arguments);

    /// Take the lock and listen — or hand `file` (empty = only bring the window
    /// to the front) over to the running app. `patienceMs`: this is how long an
    /// app that holds the lock is tried to be reached.
    Role start(const QString& name, const QString& file, int patienceMs = 3000);

Q_SIGNALS:
    /// A further start has handed over its file (empty = none).
    void fileHandedOver(const QString& file);

private:
    /// true = the running app could be reached and has received the path.
    [[nodiscard]] static bool handOver(const QString& name, const QString& file, int waitMs);
    void acceptConnection();

    std::unique_ptr<QLockFile> m_lock;
    QLocalServer* m_server = nullptr;
};

}  // namespace lumi::core
