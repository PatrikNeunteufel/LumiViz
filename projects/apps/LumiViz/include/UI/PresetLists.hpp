/**
 * @file PresetLists.hpp
 * @brief Favorites and "recently used" for preset files (S89)
 *
 * Task Patrik S89: the preset row in the effect chain panel and in the
 * karaoke panel does not show all files of a folder, but **favorites**
 * and the **ten most recently used** — one list each for the effect chain
 * (`.avs`, `.milk`, `.lvfx`, `.lvfx2`) and for karaoke presets (`.lvkar`).
 *
 * Stored in the QSettings (`presets/<art>/favorites|recent`) as absolute
 * paths. Compared case-insensitively (Windows). Header-only, without
 * UI — whoever changes a list publishes `PresetListsChangedEvent`.
 */

#pragma once

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QString>
#include <QStringList>

namespace lumi::ui
{

enum class PresetKind
{
    Chain,   ///< everything that is loaded as a visual
    Karaoke  ///< Karaoke-Presets (.lvkar)
};

/// Which load path belongs to a preset file (S91) — the extension
/// decides, case-insensitively; anything unknown is a chain.
enum class PresetFileKind
{
    Chain,  ///< .lvfx / .lvfx2 (and anything unknown) -> LoadEffectChainEvent
    Avs,    ///< .avs  -> ImportAvsPresetEvent
    Milk    ///< .milk -> ImportMilkPresetEvent
};

[[nodiscard]] inline PresetFileKind presetFileKind(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension == QLatin1String("avs")) return PresetFileKind::Avs;
    if (extension == QLatin1String("milk")) return PresetFileKind::Milk;
    return PresetFileKind::Chain;
}

class PresetLists
{
public:
    static constexpr int kMostRecentMax = 10;

    /// Favorites in the order in which they were set.
    [[nodiscard]] static QStringList favorites(PresetKind kind)
    {
        return QSettings().value(key(kind, "favorites")).toStringList();
    }

    /// Recently used, latest first (at most kMostRecentMax).
    [[nodiscard]] static QStringList mostRecent(PresetKind kind)
    {
        return QSettings().value(key(kind, "recent")).toStringList();
    }

    [[nodiscard]] static bool isFavorite(PresetKind kind, const QString& filePath)
    {
        return position(favorites(kind), filePath) >= 0;
    }

    /// Set or unset a favorite. Empty path = nothing.
    static void setFavorite(PresetKind kind, const QString& filePath, bool on)
    {
        if (filePath.isEmpty()) return;
        QStringList list = favorites(kind);
        const int i = position(list, filePath);
        if (on && i < 0) list.append(normal(filePath));
        if (!on && i >= 0) list.removeAt(i);
        QSettings().setValue(key(kind, "favorites"), list);
    }

    /// Loaded or saved: to the top of "recent".
    static void rememberUsed(PresetKind kind, const QString& filePath)
    {
        if (filePath.isEmpty()) return;
        QStringList list = mostRecent(kind);
        if (const int i = position(list, filePath); i >= 0) list.removeAt(i);
        list.prepend(normal(filePath));
        while (list.size() > kMostRecentMax) list.removeLast();
        QSettings().setValue(key(kind, "recent"), list);
    }

    /// Remove from both lists (the file no longer exists).
    static void forget(PresetKind kind, const QString& filePath)
    {
        setFavorite(kind, filePath, false);
        QStringList list = mostRecent(kind);
        if (const int i = position(list, filePath); i >= 0)
        {
            list.removeAt(i);
            QSettings().setValue(key(kind, "recent"), list);
        }
    }

    /// The running preset of the chain as last reported by the window
    /// (empty = new chain). In memory only and only from the UI thread:
    /// this way a panel opened later knows the state without
    /// having seen the CurrentPresetChangedEvent.
    [[nodiscard]] static QString runningChainPreset() { return runningStorage(); }
    static void setRunningChainPreset(const QString& filePath) { runningStorage() = filePath; }

    /// The karaoke preset most recently loaded/saved under a name
    /// (empty = none, e.g. after "Default"). Survives the restart — so does the
    /// layer itself (`current.lvkar`).
    [[nodiscard]] static QString runningKaraokePreset()
    {
        return QSettings().value(QStringLiteral("karaoke/currentPreset")).toString();
    }
    static void setRunningKaraokePreset(const QString& filePath)
    {
        QSettings().setValue(QStringLiteral("karaoke/currentPreset"),
                             filePath.isEmpty() ? QString() : normal(filePath));
    }

    /// Uniform notation of a path in the lists.
    [[nodiscard]] static QString normal(const QString& filePath)
    {
        return QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    }

    /// Position of `filePath` in `list` (case-insensitive), -1 = missing.
    [[nodiscard]] static int position(const QStringList& list, const QString& filePath)
    {
        const QString p = normal(filePath);
        for (int i = 0; i < list.size(); ++i)
            if (list.at(i).compare(p, Qt::CaseInsensitive) == 0) return i;
        return -1;
    }

private:
    [[nodiscard]] static QString& runningStorage()
    {
        static QString filePath;
        return filePath;
    }

    [[nodiscard]] static QString key(PresetKind kind, const char* list)
    {
        return QStringLiteral("presets/") +
               (kind == PresetKind::Chain ? QStringLiteral("chain/") : QStringLiteral("karaoke/")) +
               QLatin1String(list);
    }
};

}  // namespace lumi::ui
