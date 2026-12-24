/**
 * @file Anbindung.cpp
 * @brief Sichttest-Steuerung: Laden der DLL, Anmelden der Aktionen, Pfade
 *        (docs/ui/Composer_Konzept.md §12.2 Naht N20)
 *
 * Die einzige Datei der App, die die Koepfe des Pakets einbindet. Ohne das
 * Paket (kein `SICHTTEST_VORHANDEN`) uebersetzt sie ohne Steuerung: `lade()`
 * liefert dann leer und sagt, warum.
 */

#include "sichttest/Connection.hpp"

#include <BasicLogger.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTimer>

#ifdef SICHTTEST_VORHANDEN
#  include <sichttest_steuerung_qt.hpp>
#endif

namespace lumi::sichttest
{

namespace
{
const QLatin1String kSwitch("--testing");
const QLatin1String kProjectFile(".sichttest/sichttest.projekt.json");
constexpr int kStateIntervalMs = 250;
}  // namespace

bool requested(const QStringList& arguments)
{
    return arguments.mid(1).contains(kSwitch);
}

bool present(const QString& exeFolder)
{
#ifdef SICHTTEST_VORHANDEN
    const QString folder = exeFolder.isEmpty() ? QCoreApplication::applicationDirPath() : exeFolder;
    return QFileInfo(QDir(folder).filePath(QStringLiteral("SichttestSteuerung%1.dll").arg(STS_S_MAJOR)))
        .isFile();
#else
    (void)exeFolder;
    return false;
#endif
}

QString projectRoot(const QString& ab)
{
    QDir folder(ab);
    if (ab.isEmpty() || !folder.exists()) return {};
    for (;;)
    {
        if (QFileInfo(folder.filePath(kProjectFile)).isFile()) return folder.absolutePath();
        if (!folder.cdUp()) return {};
    }
}

QString resolve(const QString& spec, const QString& root)
{
    if (spec.trimmed().isEmpty()) return {};
    const QString filePath = QDir::fromNativeSeparators(spec.trimmed());
    QFileInfo file(filePath);
    if (file.isRelative())
    {
        if (root.isEmpty()) return {};
        file = QFileInfo(QDir(root).filePath(filePath));
    }
    return file.isFile() ? file.absoluteFilePath() : QString();
}

std::optional<bool> onOrOff(const QJsonObject& arguments, const QString& key)
{
    const QString value = arguments.value(key).toString().trimmed().toLower();
    if (value == QLatin1String("an")) return true;
    if (value == QLatin1String("aus")) return false;
    return std::nullopt;
}

std::optional<qint64> timeMs(const QString& spec)
{
    const QString text = spec.trimmed();
    if (text.isEmpty()) return std::nullopt;
    const qsizetype colon = text.indexOf(QLatin1Char(':'));
    bool ok = false;
    if (colon < 0)
    {
        const double seconds = text.toDouble(&ok);
        if (!ok || seconds < 0.0) return std::nullopt;
        return static_cast<qint64>(seconds * 1000.0 + 0.5);
    }
    const int minutes = text.left(colon).toInt(&ok);
    if (!ok || minutes < 0) return std::nullopt;
    const double seconds = text.mid(colon + 1).toDouble(&ok);
    if (!ok || seconds < 0.0 || seconds >= 60.0) return std::nullopt;
    return static_cast<qint64>(minutes) * 60000 + static_cast<qint64>(seconds * 1000.0 + 0.5);
}

QString argument(const QJsonObject& arguments, const QString& key)
{
    const QString value = arguments.value(key).toString().trimmed();
    return !value.isEmpty() ? value : arguments.value(QStringLiteral("wert")).toString().trimmed();
}

struct Connector::Inner
{
    QString root;
    QStringList names;
    QObject context;  ///< fuer den Takt, der den Zustand ins Log schreibt
    int reported = -1;
#ifdef SICHTTEST_VORHANDEN
    std::unique_ptr<::sichttest::Steuerung> steuerung;  // endet zuerst (zuletzt genannt)
#endif
};

Connector::Connector() : m(std::make_unique<Inner>()) {}
Connector::~Connector() = default;

std::unique_ptr<Connector> Connector::load(const QString& version, QString* reason,
                                           const QString& folder)
{
#ifdef SICHTTEST_VORHANDEN
    const QString exeFolder = folder.isEmpty() ? QCoreApplication::applicationDirPath() : folder;
    // Mit vollem Pfad aus dem Ordner der Exe, nie ueber den Suchpfad; die
    // grosse Fassung der Schnittstelle steht im Namen der DLL.
    const QString dll = QDir::toNativeSeparators(
        QDir(exeFolder).filePath(QStringLiteral("SichttestSteuerung%1.dll").arg(STS_S_MAJOR)));
    QString why;
    std::unique_ptr<::sichttest::Steuerung> steuerung =
        ::sichttest::Steuerung::lade(QStringLiteral("LumiViz"), version, &why, dll);
    if (!steuerung)
    {
        if (reason != nullptr) *reason = why;
        return nullptr;
    }
    std::unique_ptr<Connector> fresh(new Connector);
    fresh->m->steuerung = std::move(steuerung);
    BasicLogger::logInfo("Sichttest: control DLL " + fresh->dllVersion().toStdString() + " loaded from " +
                         dll.toStdString());
    fresh->m->root = projectRoot(exeFolder);
    if (fresh->m->root.isEmpty())
    {
        // ohne Projektdatei: relative Dateien gelten ab dem Ordner der Exe
        fresh->m->root = exeFolder;
        BasicLogger::logWarning("Sichttest: no .sichttest/sichttest.projekt.json above " +
                                QDir::toNativeSeparators(exeFolder).toStdString() +
                                " — relative files are looked up next to the exe");
    }
    return fresh;
#else
    (void)version;
    (void)folder;
    if (reason != nullptr)
        *reason = QStringLiteral("LumiViz was built without the Sichttest package.");
    return nullptr;
#endif
}

bool Connector::action(const QString& name, const QString& description, const QString& parameter,
                       Action action, unsigned flags)
{
#ifdef SICHTTEST_VORHANDEN
    const bool angemeldet = m->steuerung->aktion(
        name, description, parameter,
        [name, action = std::move(action)](const QJsonObject& arguments) -> ::sichttest::Ergebnis {
            const Result e = action(arguments);
            const std::string text = e.text.toStdString();
            BasicLogger::logInfo("Sichttest: action " + name.toStdString() +
                                 (e.status == Result::Status::Ok ? " done" : " FAILED") +
                                 (text.empty() ? std::string() : ": " + text));
            switch (e.status)
            {
                case Result::Status::Ok:
                    return ::sichttest::ok(text);
                case Result::Status::Error:
                    return ::sichttest::fehler(text);
                case Result::Status::Invalid:
                    break;
            }
            return ::sichttest::ungueltig(text);
        },
        static_cast<uint32_t>(flags));
    if (angemeldet)
        m->names << name;
    else
        BasicLogger::logWarning("Sichttest: action " + name.toStdString() + " not registered: " +
                                lastError().toStdString());
    return angemeldet;
#else
    (void)name;
    (void)description;
    (void)parameter;
    (void)action;
    (void)flags;
    return false;
#endif
}

QStringList Connector::actions() const
{
    return m->names;
}

bool Connector::connect()
{
#ifdef SICHTTEST_VORHANDEN
    const bool ok = m->steuerung->verbinde();
    if (!ok)
        BasicLogger::logWarning("Sichttest: cannot connect: " + lastError().toStdString());
    // Wie es ausging, steht erst spaeter fest: jeden Wechsel einmal ins Log
    auto* pollTimer = new QTimer(&m->context);
    pollTimer->setInterval(kStateIntervalMs);
    QObject::connect(pollTimer, &QTimer::timeout, &m->context, [this] {
        const int now = static_cast<int>(state());
        if (now == m->reported) return;
        m->reported = now;
        switch (state())
        {
            case State::Connecting:
                BasicLogger::logInfo("Sichttest: connecting to the tester ...");
                break;
            case State::Connected:
                BasicLogger::logInfo("Sichttest: connected to the tester");
                break;
            case State::Rejected:
                BasicLogger::logWarning("Sichttest: the tester refused the connection: " +
                                        lastError().toStdString());
                break;
            case State::Disconnected:
                BasicLogger::logInfo("Sichttest: not connected" +
                                     (lastError().isEmpty()
                                          ? std::string()
                                          : ": " + lastError().toStdString()));
                break;
        }
    });
    pollTimer->start();
    return ok;
#else
    return false;
#endif
}

Connector::State Connector::state() const
{
#ifdef SICHTTEST_VORHANDEN
    switch (m->steuerung->zustand())
    {
        case STS_VERBINDET:
            return State::Connecting;
        case STS_VERBUNDEN:
            return State::Connected;
        case STS_ABGELEHNT:
            return State::Rejected;
        default:
            break;
    }
#endif
    return State::Disconnected;
}

QString Connector::lastError() const
{
#ifdef SICHTTEST_VORHANDEN
    return m->steuerung->letzterFehler();
#else
    return {};
#endif
}

QString Connector::dllVersion() const
{
#ifdef SICHTTEST_VORHANDEN
    const ::sichttest::Fassung f = m->steuerung->fassung();
    return QStringLiteral("%1 (interface S %2.%3, protocol P %4 to %5)")
        .arg(QString::fromStdString(f.produkt))
        .arg(f.sMajor)
        .arg(f.sMinor)
        .arg(f.pMin)
        .arg(f.pMax);
#else
    return {};
#endif
}

const QString& Connector::root() const
{
    return m->root;
}

}  // namespace lumi::sichttest
