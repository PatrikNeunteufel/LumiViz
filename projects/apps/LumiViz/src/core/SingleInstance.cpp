/**
 * @file EinzelInstanz.cpp
 * @brief Eine laufende App je Exe-Datei (S101)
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
    // die Sperre gibt QLockFile im Destruktor frei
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
    // Nie nach Alter verwerfen: ob die Sperre verwaist ist (die App ist
    // abgestuerzt), erkennt QLockFile daran, dass ihr Prozess nicht mehr lebt.
    m_lock->setStaleLockTime(0);

    QElapsedTimer clock;
    clock.start();
    do
    {
        if (m_lock->tryLock(0))
        {
            m_server = new QLocalServer(this);
            m_server->setSocketOptions(QLocalServer::UserAccessOption);
            QLocalServer::removeServer(name);  // ein verwaister Socket (nicht unter Windows)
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
    // Nur wer gerade im Vordergrund ist, darf ein Fenster nach vorn holen —
    // das ist dieser Start (der Explorer hat ihn eben angeworfen), nicht die
    // laufende App. Er gibt das Recht weiter.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    channel.write(file.toUtf8() + '\n');
    if (!channel.waitForBytesWritten(waitMs)) return false;
    // Die Antwort bestaetigt nur: angekommen ist der Pfad mit dem Schreiben.
    // Eine App, die gerade hochfaehrt, liest ihn, sobald ihre Schleife laeuft —
    // ein zweiter Versuch wuerde die Datei doppelt oeffnen.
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
        read();  // die Zeile kann schon da sein
    }
}

}  // namespace lumi::core
