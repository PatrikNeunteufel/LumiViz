/**
 ****************************************************************************************
 * @file   LyricsAlternativesDialog.hpp
 * @brief  Search for, compare and apply other versions of lyrics (S87)
 *
 * @details
 * Request Patrik S87: the automatic fetch sometimes gets the wrong
 * version (two versions of a song, titles with additions). The dialog queries
 * `/api/search` of lrclib.net with **freely selectable** title and artist
 * and shows the entries with album, duration (and deviation from the file),
 * number of lines and remark. The version currently shown is in bold.
 *
 * **Comparing:** up to three marked entries stand side by side, as
 * LRC text WITH time markers (highlighted). While the track is running, a bar
 * in each column shows where the song is right now — so one sees which version
 * matches the vocals. Table and texts share the height via a handle.
 *
 * **Applying** replaces the saved version, but does not block the previous
 * one, and leaves the dialog open (keep comparing). Applying a
 * blocked entry lifts the block.
 *
 * **Header line:** title, length of the file and current playing time — the length
 * is the yardstick for the Duration column. **Song change:** if a track other
 * than the one the dialog is open for is running, it says so and offers
 * to change to the running one (like Lyrics Sync: never silently).
 *
 * The search is an explicit action: it sends the two
 * search terms to the service even if the automatic online search is off in the
 * settings. The dialog says so. It is not modal — the player
 * stays usable.
 ****************************************************************************************
 */

#pragma once

#include "audio/LyricsOnline.hpp"

#include <QDialog>
#include <QTimer>

#include <array>
#include <vector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

class LyricsAlternativesDialog : public QDialog
{
    Q_OBJECT

public:
    static constexpr int kColumnCount = 3;  ///< how many versions stand side by side

    /// `currentId` = id of the text currently shown (0 = none/unknown;
    /// then the shown version is recognized by the wording).
    LyricsAlternativesDialog(const TrackInfo& track, qint64 currentId,
                             QWidget* parent = nullptr);

    /// Show candidates — called by the network reply; public for
    /// tests without a network. Sorted by how close the duration is to the file.
    void showCandidates(std::vector<lumi::audio::LyricsCandidate> candidates);

    /// Apply the version in comparison column `column` (its "Use" button).
    void applySelected(int column = 0);

    /// Set the bar to the line at `posMs` (called by the timer;
    /// public for tests).
    void showPosition(std::int64_t posMs);

    /// Update header line (title, length, playing time), bar and track change
    /// — called by the timer; public for tests.
    void refresh();

    /// Change to the track that is running now (button in the hint after a
    /// song change): search terms, list and search start anew.
    void takeRunningTitle();

    /// Replace the user folder (tests — the real one stays untouched).
    void setUserFolder(const QString& folder) { m_folder = folder; }

    /// No search on opening (tests).
    static void setSearchOnOpen(bool on);

private:
    struct Column
    {
        QWidget* frame = nullptr;
        QLabel* header = nullptr;
        QPushButton* useButton = nullptr;
        QPlainTextEdit* text = nullptr;
        int candidate = -1;   ///< index into m_candidates, -1 = empty
        int row = -1;      ///< most recently marked line
    };

    void search();
    void send();
    void showReply(QNetworkReply* reply);
    void selectionChanged();
    void addRemarks();
    [[nodiscard]] bool isCurrent(const lumi::audio::LyricsCandidate& k) const;
    [[nodiscard]] QString folder() const;

    TrackInfo m_track;
    qint64 m_currentId = 0;
    QString m_folder;
    std::vector<lumi::audio::LyricsCandidate> m_candidates;

    QLabel* m_headPitch = nullptr;         ///< title, length and playing time
    QWidget* m_change = nullptr;     ///< hint "a different track is running" + button
    QLabel* m_changeText = nullptr;
    QLineEdit* m_title = nullptr;
    QLineEdit* m_interpret = nullptr;
    QPushButton* m_browse = nullptr;
    QLabel* m_status = nullptr;
    QTableWidget* m_table = nullptr;
    QCheckBox* m_follow = nullptr;
    std::array<Column, kColumnCount> m_columns;

    QNetworkAccessManager* m_net = nullptr;
    QNetworkReply* m_running = nullptr;
    QTimer m_timer;   ///< repeat of the search after 429/503
    QTimer m_marker;   ///< playback position in the texts
    int m_attempt = 0;
};

/// Show the block list and release entries again (Settings → Audio).
void showLyricsBlockList(QWidget* parent, const QString& userFolder = QString());
