/**
 ****************************************************************************************
 * @file   TagViewPanel.hpp
 * @brief  Tags and cover of the running title (display only)
 *
 * @details
 * Session 86 (Patrik's request): shows what the app reads from the running file
 * — title, artist, album, year, genre, track number, plus file and format —
 * and the cover in a larger preview, since S88 also the lyrics. The text node
 * inserts the same values into its templates (`TextTags.hpp`); the panel is
 * thus also the checking tool for that.
 *
 * The source is `TrackChangedEvent` or, when shown, `IAudioPlayer::
 * currentTrack()`. Editing and online search are ideas
 * (`docs/Offene_Punkte.md`), not built here.
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include "audio/AudioEvents.hpp"

#include <QImage>
#include <QString>

class QLabel;

class TagViewPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit TagViewPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~TagViewPanel() override = default;

    /// Largest edge length of the cover preview in pixels.
    static constexpr int kCoverEdge = 256;

    [[nodiscard]] int preferredArea() const override;

    /// Shows the tags of `track`; an empty `filePath` means "no title".
    void showState(const TrackInfo& track);

    /// S88: shows the lyrics the lyrics node currently carries
    /// (`MultiEffectVisualizer::lyrics()`), with their source. Runs twice per
    /// second in operation — a text fetched online or selected afterwards
    /// arrives later than the title change.
    void showLyrics();

protected:
    void onActivate() override;
    void onDeactivate() override;

private:
    void setupUI();
    QLabel* row(const char* name, const QString& label);

    QLabel* m_cover = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_artist = nullptr;
    QLabel* m_album = nullptr;
    QLabel* m_year = nullptr;
    QLabel* m_genre = nullptr;
    QLabel* m_track = nullptr;
    QLabel* m_file = nullptr;
    QLabel* m_format = nullptr;
    QLabel* m_lyricsSource = nullptr;
    class QPlainTextEdit* m_lyrics = nullptr;
    class QTimer* m_clock = nullptr;  ///< keeps the lyrics up to date (only while shown)
    class QFormLayout* m_form = nullptr;
};
