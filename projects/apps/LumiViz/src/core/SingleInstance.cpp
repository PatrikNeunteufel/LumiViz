/**
 * @file SingleInstance.cpp
 * @brief One running app per exe file (S101)
 */

#include "core/SingleInstance.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QThread>

#include <BasicLogger.h>

#ifdef Q_OS_WIN
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    include <windows.h>
#endif

namespace lumi::core
{

namespace
{
const QLatin1String kSwitch("--new-instance");
const QByteArray kReceived("ok\n");
}  // namespace

SingleInstance::SingleInstance(QObject* parent) : QObject(parent) {}

SingleInstance::~SingleInstance()
{
    if (m_server != nullptr) m_server->close();
    // QLockFile releases the lock in its destructor
}

QString SingleInstance::nameFor(const QString& exePath)
{
    const QString filePath = QDir::fromNativeSeparators(QDir::cleanPath(exePath)).toLower();
    QString user = qEnvironmentVariable("USERNAME");
    if (user.isEmpty()) user = qEnvironmentVariable("USER");
    const QByteArray hash =
        QCryptographicHash::hash((filePath + QLatin1Char('|') + user.toLower()).toUtf8(),
                                 QCryptographicHash::Sha1);
    return QStringLiteral("LumiViz-") + QString::fromLatin1(hash.toHex().left(16));
}

QString SingleInstance::lockFile(const QString& name)
{
    return QDir::temp().filePath(name + QStringLiteral(".lock"));
}

bool SingleInstance::newInstanceRequested(const QStringList& arguments)
{
    return arguments.mid(1).contains(kSwitch);
}

SingleInstance::Role SingleInstance::start(const QString& name, const QString& file, int patienceMs)
{
    m_lock = std::make_unique<QLockFile>(lockFile(name));
    // Never discard by age: whether the lock is orphaned (the app
    // crashed) is detected by QLockFile from its process no longer being alive.
    m_lock->setStaleLockTime(0);

    QElapsedTimer clock;
    clock.start();
    do
    {
        if (m_lock->tryLock(0))
        {
            m_server = new QLocalServer(this);
            m_server->setSocketOptions(QLocalServer::UserAccessOption);
            QLocalServer::removeServer(name);  // an orphaned socket (not on Windows)
            connect(m_server, &QLocalServer::newConnection, this, &SingleInstance::acceptConnection);
            if (!m_server->listen(name))
                BasicLogger::logWarning("Single instance: cannot listen for further starts: " +
                                        m_server->errorString().toStdString());
            return Role::First;
        }
        if (handOver(name, file, 500))
        {
            m_lock.reset();
            return Role::HandedOver;
        }
        QThread::msleep(100);
    } while (clock.elapsed() < patienceMs);

    m_lock.reset();
    return Role::Alone;
}

bool SingleInstance::handOver(const QString& name, const QString& file, int waitMs)
{
    QLocalSocket channel;
    channel.connectToServer(name);
    if (!channel.waitForConnected(waitMs)) return false;
#ifdef Q_OS_WIN
    // Only the process currently in the foreground may bring a window to the front —
    // that is this start (Explorer has just launched it), not the
    // running app. It passes the right on.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    channel.write(file.toUtf8() + '\n');
    if (!channel.waitForBytesWritten(waitMs)) return false;
    // The reply only confirms: the path has arrived once it is written.
    // An app that is just starting up reads it as soon as its loop runs —
    // a second attempt would open the file twice.
    if (channel.waitForReadyRead(waitMs)) (void)channel.readAll();
    channel.disconnectFromServer();
    return true;
}

void SingleInstance::acceptConnection()
{
    while (QLocalSocket* channel = m_server->nextPendingConnection())
    {
        connect(channel, &QLocalSocket::disconnected, channel, &QObject::deleteLater);
        const auto read = [this, channel]() {
            if (!channel->canReadLine()) return;
            QByteArray row = channel->readLine();
            while (row.endsWith('\n') || row.endsWith('\r')) row.chop(1);
            channel->write(kReceived);
            channel->flush();
            Q_EMIT fileHandedOver(QString::fromUtf8(row));
        };
        connect(channel, &QLocalSocket::readyRead, this, read);
        read();  // the line may already be there
    }
}

}  // namespace lumi::core
