/**
 ****************************************************************************************
 * @file   AudioBrowserPanel.hpp
 * @brief  Folder browser for audio files ("Audio Browser", S84)
 *
 * @details
 * ## AudioBrowserPanel
 *
 * The counterpart of the Effect Browser for music (plan S84, decisions 1a/2a/3a):
 * - shows a folder: subfolders, then the playable files — which
 *   extensions those are is known to the engine (`IAudioEngine::supportedExtensions`,
 *   with BASS including loaded plugins);
 * - as icon the **album cover** (embedded, otherwise `cover.jpg` or similar in the
 *   folder; `audio/AlbumCover.hpp`), otherwise one icon per format family
 *   (`asset/img/logo/icons/audio_*.svg`);
 * - **double-click** = append to the playlist and play (if the file is already
 *   in there: jump to that entry);
 * - **dragging** = file URL: into the playlist (at the position), onto the player or
 *   the visualization (play), later into the timeline;
 * - plus the **loops** of the folder (`.lvloop`, S109, request Patrik): the
 *   double-click loads one into the Loop panel (`LoadLoopEvent`) — it does not
 *   go into the playlist, it is not a song.
 *
 * The folder is remembered on every change (not only in saveState).
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"
#include "services/IEventBus.hpp"

#include <QDir>
#include <QHash>
#include <QString>

#include <memory>

namespace lumi::audio
{
class CoverLoader;
}

class QListWidget;
class QListWidgetItem;
class QPushButton;
class QLineEdit;
class QLabel;

/**
 * @class AudioBrowserPanel
 * @brief Folder browser for audio files: double-click plays, drag carries files
 */
class AudioBrowserPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit AudioBrowserPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~AudioBrowserPanel() override;

    /// Edge length of the list icons (covers need more than 16 px).
    static constexpr int kIconEdge = 32;

    [[nodiscard]] int preferredArea() const override;

    /// What an entry is (Qt::UserRole+1); the path is in Qt::UserRole.
    enum EntryType
    {
        Type_Up = 0,
        Type_Dir = 1,
        Type_Audio = 2,
        Type_Loop = 3  ///< a `.lvloop` (S109)
    };
    /// The extension of the loop files (lowercase, without the dot).
    static constexpr const char* kLoopExtension = "lvloop";

    /// The running track as reported by the player (empty = none).
    [[nodiscard]] const QString& currentTitle() const { return m_current; }
    /// Folder the browser is currently showing.
    [[nodiscard]] QString folder() const { return m_dir.absolutePath(); }
    /// Change to the folder of the running track and mark it (S93,
    /// button ◎ — as in the Effect Browser). Clears a search text that hides
    /// it. false = no track / file missing.
    bool jumpToCurrentTitle();

protected:
    void onActivate() override;

private Q_SLOTS:
    void onItemDoubleClicked(QListWidgetItem* item);
    void onUpClicked();
    void onBrowseClicked();
    void onPathEntered();
    void onSearchChanged(const QString& text);

private:
    void setupUI();
    void navigateTo(const QString& dirPath);
    void refresh();
    void setStatus(const QString& text);
    /// Adopt the running track (S93, like the Effect Browser does with the
    /// running preset): remember it and, if the list shows it, mark it. The
    /// folder of the browser stays where it is.
    void rememberCurrentTitle(const QString& filePath);
    /// Mark the running track in the list without playing it.
    void markCurrentTitle();
    void updateJumpButton();

    QString m_current;  ///< running track (empty = none)
    /// Permanent: the track is remembered even if the panel was never visible.
    IEventBus::SubscriberHandle m_titleSubscription;

    QLineEdit* m_pPathEdit = nullptr;
    QPushButton* m_pJumpButton = nullptr;  ///< ◎ to the running track (S93)
    QPushButton* m_pUpButton = nullptr;
    QPushButton* m_pBrowseButton = nullptr;
    QLineEdit* m_pSearchEdit = nullptr;
    QListWidget* m_pListWidget = nullptr;
    QLabel* m_pStatusLabel = nullptr;

    QDir m_dir;

    /// Cover as icon (S84): embedded → folder image → type icon. Loaded in the
    /// background; the type icon stays until (and unless) a cover arrives.
    std::unique_ptr<lumi::audio::CoverLoader> m_coverLoader;
    int m_coverJob = 0;
    QHash<QString, QListWidgetItem*> m_entryByPath;  ///< for arriving covers
};
