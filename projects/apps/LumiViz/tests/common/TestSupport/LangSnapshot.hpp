/**
 * @file LangSnapshot.hpp
 * @brief Snapshot of what the program shows and writes, to compare it before
 * and after the conversion of the code to English (Englische_Codebasis_Plan.md
 * §3.2, V1 to V3)
 *
 * The cases of the suite "Lang snapshot" write text files into the folder
 * `LUMIVIZ_LANG_SNAPSHOT`; without the variable they only say so.
 * `tools/lang/snapshot_diff.py` compares two folders. One line is
 * "key<tab>value"; a key is the path of a widget, a file or an identifier. What
 * depends on the machine (folders) is replaced by a placeholder, the day and the
 * width of its processor by those of the reference.
 */
#pragma once

#include <doctest.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <utility>
#include <vector>

namespace langsnapshot
{

/// Where the snapshot goes; empty = not wanted.
inline QString folder() { return qEnvironmentVariable("LUMIVIZ_LANG_SNAPSHOT"); }

/// True when a snapshot is wanted. Says so otherwise: the case checks nothing then.
inline bool wanted()
{
    if (!folder().isEmpty()) return true;
    MESSAGE("LUMIVIZ_LANG_SNAPSHOT is not set: nothing written, nothing checked");
    return false;
}

/// The root of the repository, from the place of this file.
inline QString repository()
{
    return QDir::cleanPath(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() +
                           QStringLiteral("/../../../../../.."));
}

inline QString sha256(const QByteArray& bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

/// One text file of the snapshot.
class Writer
{
public:
    explicit Writer(QString name) : m_name(std::move(name))
    {
        const QString temp = QDir::cleanPath(QDir::tempPath());
        hide(repository(), QStringLiteral("<repo>"));
        hide(QCoreApplication::instance() != nullptr ? QCoreApplication::applicationDirPath() : QString(),
             QStringLiteral("<exe>"));
        hide(temp, QStringLiteral("<temp>"));
        hide(QDir::homePath(), QStringLiteral("<home>"));
        // The reference was taken on this day and on a processor with this width: what the program shows as today,
        // and the name of the software renderer, are written as there. Any other day or name stays a difference.
        hide(QDate::currentDate().toString(Qt::ISODate), QStringLiteral("2026-12-24"));
        hide(QStringLiteral("llvmpipe (LLVM 3.6, 256 bits)"), QStringLiteral("llvmpipe (LLVM 3.6, 128 bits)"));
    }
    ~Writer()
    {
        QDir().mkpath(folder());
        QFile file(QDir(folder()).filePath(m_name));
        const bool open = file.open(QIODevice::WriteOnly);
        CHECK_MESSAGE(open, file.fileName().toStdString());
        if (open) file.write(m_text);
    }
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    /// `path` is written as `placeholder` from now on (a temporary folder of the case).
    void hide(const QString& path, const QString& placeholder)
    {
        if (path.size() < 4) return;
        // The longest path first: the repository lies in the home folder, the program in the repository.
        const auto place = std::find_if(m_hidden.begin(), m_hidden.end(),
                                        [&path](const auto& known) { return known.first.size() < path.size(); });
        m_hidden.insert(
            place, {{QDir::fromNativeSeparators(path), placeholder}, {QDir::toNativeSeparators(path), placeholder}});
    }

    void line(const QString& key, const QString& value)
    {
        m_text += (clean(key) + QLatin1Char('\t') + clean(value) + QLatin1Char('\n')).toUtf8();
        ++m_lines;
    }
    [[nodiscard]] int lines() const { return m_lines; }

private:
    [[nodiscard]] QString clean(QString text) const
    {
        for (const auto& [path, placeholder] : m_hidden) text.replace(path, placeholder, Qt::CaseInsensitive);
        text.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        text.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
        text.replace(QLatin1Char('\r'), QStringLiteral("\\r"));
        text.replace(QLatin1Char('\t'), QStringLiteral("\\t"));
        return text;
    }

    QString m_name;
    QByteArray m_text;
    int m_lines = 0;
    std::vector<std::pair<QString, QString>> m_hidden;
};

/// Own settings and an own, empty user folder: nothing of the user's program gets into the snapshot, nor the other way.
class OwnUser
{
public:
    explicit OwnUser(const QString& name)
        : m_organization(QCoreApplication::organizationName()), m_application(QCoreApplication::applicationName())
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LangSnapshot") + name);
        clear();
    }
    ~OwnUser()
    {
        clear();
        QCoreApplication::setOrganizationName(m_organization);
        QCoreApplication::setApplicationName(m_application);
    }
    OwnUser(const OwnUser&) = delete;
    OwnUser& operator=(const OwnUser&) = delete;

private:
    static void clear()
    {
        QSettings().clear();
        const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        // Only ever the folder of this test: <AppData>/LumiVizTest/LangSnapshot<name>
        if (data.contains(QStringLiteral("LumiVizTest/LangSnapshot"))) QDir(data).removeRecursively();
    }

    QString m_organization;
    QString m_application;
};

} // namespace langsnapshot
