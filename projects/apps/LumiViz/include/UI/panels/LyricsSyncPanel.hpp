/**
 ****************************************************************************************
 * @file   LyricsSyncPanel.hpp
 * @brief  Resynchronize lyrics: tap along and adjust the times per line
 *
 * @details
 * Session 87 (idea Patrik S86): make unsynced lyrics synced —
 * or adjust synced ones. The panel works on the text of the running
 * track (the same one the lyrics node shows):
 *
 * - **Tapping along:** "Tap" (button, Enter or T — since S92 in the whole panel
 *   except in input fields) gives the marked line the playback position
 *   and moves on to the next text line.
 * - **Jump bar** (S92): below the waveform, over the whole track.
 * - **Context menu** (S92): in the list and in the word strip, depending on the line.
 * - **Adjusting:** marked lines ±100 ms, "from here" ±100 ms, delete the
 *   time, enter the time by hand (F2 in the Time column).
 * - **Preview:** double-click on a line jumps to shortly before it in the track; the
 *   "▶" button of the line jumps exactly to its time.
 * - **Playing time and waveform:** the playing time runs along at the top; the waveform
 *   shows an excerpt of a few seconds around the playback position (marker
 *   in the center) with the times of the lines as ticks — the onset can be
 *   seen before it can be heard. A click into the waveform jumps there.
 * - **Live preview:** every change goes to the lyrics node immediately — one sees
 *   in the image what one is doing. Nothing is saved by that yet.
 * - **Saving** writes a `.lrc` via `audio::saveLyrics`: beside
 *   the source file (same name), for embedded text according to the
 *   setting "Save fetched lyrics". From then on the search finds it by
 *   itself (`.lrc` before `.txt`).
 *
 * Saving only happens if every text line has a time: the LRC reader
 * discards lines without a time as soon as another one carries one. Empty lines without
 * a time are dropped.
 *
 * If the track changes while there are unsaved times, the
 * work stays (hint in the panel) — it is never discarded silently.
 *
 * - **Track offset** (S88): shifts the whole text of this track without
 *   touching times or file; stored in `offsets.json`, takes effect immediately.
 *
 * - **Undo / Redo** (S88): every step on the times can be
 *   taken back (Ctrl+Z / Ctrl+Y in the list), until loading or saving.
 *
 * Not in this stage: word times, automatic distribution.
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include "audio/AudioEvents.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QString>

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QTimer;

class LyricsSyncPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit LyricsSyncPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~LyricsSyncPanel() override;

    /// Jump to the line: exactly to its time (`preRollMs` = 0, "▶" button of the
    /// line) or shortly before it (double-click). false = the line has no time.
    bool jumpToRow(int firstRow, int preRollMs);

    /// Playing time as text: `1:23.4 / 3:45`.
    [[nodiscard]] static QString playTimeText(std::int64_t posMs, int durationMs);

    [[nodiscard]] int preferredArea() const override;

    /// Pre-roll for the preview: the jump lands this many ms before the line
    /// (default; adjustable since S92, see `setPreRollMs`).
    static constexpr int kPreRollMs = 1500;
    static constexpr int kPreRollMaxMs = 10000;

    /// S92 (request Patrik): set the pre-roll of the double-click — field
    /// "Pre-roll" and submenu in the context menu; remembered across the restart
    /// (QSettings `lyricsSync/prerollMs`). 0 = exactly on the line.
    void setPreRollMs(int ms);
    [[nodiscard]] int preRollMs() const { return m_preRollMs; }

    /// S92: jump to the word `word` of the marked line (`preRollMs` before it).
    /// false = the word has no time.
    bool jumpToWord(int word, int preRollMs);

    /// S92 (request Patrik): context menu of the line list — the entries
    /// depend on the line below the cursor: with a time (jump,
    /// shift, delete time), without a time (to the last line with a time
    /// before it), with word times (Clear word times), text line (Tap, Voice).
    /// Always there: Pre-roll, Words, Follow playback, Undo / Redo. `firstRow` < 0 =
    /// free area (only the general entries).
    void fillLineMenu(class QMenu& menu, int firstRow);
    /// S92: context menu of the word strip for the word `word` of the
    /// marked line (jump, Tap, shift, delete word times).
    void fillWordMenu(class QMenu& menu, int word);
    /// Step of the buttons "−"/"+".
    static constexpr int kStepMs = 100;

    /// Take the text of the track into the list (discards the working copy).
    void load(const TrackInfo& track, const lumi::multieffect::lyrics::Songtext& text);

    /// Give the marked line the position `posMs` and move on to the next
    /// text line. false = no line marked.
    bool tap(std::int64_t posMs);

    /// Shift times: of the marked lines, or (`fromHere`) of all lines
    /// from the first marked one on. Lines without a time stay without one.
    void shiftLines(int deltaMs, bool fromHere);

    /// Delete the time of the marked lines.
    void deleteTime();

    /// S90 (LB5, duet): set the voice of the marked text lines — buttons
    /// "Voice 1 / 2 / Both" and the keys 1 / 2 / 3 in the list. The voice
    /// determines the color of the line; it is saved as a marker at the
    /// start of the line (`v1:`, `v2:`, `v1+v2:`).
    void setVoice(lumi::multieffect::lyrics::Stimme voice);

    /// S90 (LB5-2, decisions L6-1 a / L6-2 a): tap word times. With the
    /// "Words" switch a strip below the list shows the words of the
    /// marked line; `tap` then gives the selected word the time and
    /// moves on to the next — after the last one to the next text line. The
    /// first word carries the time of the line. A line is only saved
    /// with word times if ALL its words have one.
    void setWordMode(bool an);
    [[nodiscard]] bool wordMode() const;
    /// Select the word of the marked line that the next tap hits.
    void selectWord(int index);
    [[nodiscard]] int selectedWord() const { return m_word; }
    /// Lines that have word times, but not for all words.
    [[nodiscard]] int openWordLines() const;
    /// Delete the word times of the marked lines (the time of the line stays).
    void deleteWordTimes();

    /// Working copy as lyrics: only lines with a time, ordered by time.
    [[nodiscard]] lumi::multieffect::lyrics::Songtext asLyrics() const;

    /// Text lines without a time (empty lines do not count).
    [[nodiscard]] int openLines() const;

    /// Where it would be saved; empty = there is nothing to save.
    [[nodiscard]] QString targetPath() const;

    /// Save; false = lines still open, no target or write error.
    bool save();

    [[nodiscard]] bool changed() const { return m_changed; }

    /// S88: undo or redo the last step (tapping, shifting, deleting a time, time by
    /// hand) — buttons and Ctrl+Z /
    /// Ctrl+Y in the list. The history applies to the working copy: loading
    /// and saving clear it. false = nothing to undo.
    bool undo();
    bool repeat();

    /// S88: offset that only applies to the track of the panel (`offsets.json`,
    /// `audio::setLyricsTitleOffset`) — effective and saved immediately,
    /// independent of "Save". Without a track nothing happens.
    void setTitleOffset(int ms);

    /// S91 (LB5-3, decision L6-4 a): play more slowly so that lines
    /// and words can be tapped — `percent` 50..100 goes to the
    /// player as tempo (via the sample rate, the pitch drops). The times remain
    /// time in the track: a tap at half tempo applies just the same at full tempo.
    /// Decision T1 a: the tempo only applies while the panel is visible —
    /// while hidden, the player plays at 100 %, the slider keeps its value
    /// and applies again as soon as the panel is shown. A track change
    /// changes nothing.
    void setTempo(int percent);
    static constexpr int kTempoMin = 50;

    /// Replace the user folder (tests — the real one stays untouched).
    void setUserFolder(const QString& folder) { m_folder = folder; }

protected:
    void onActivate() override;
    void onDeactivate() override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void setupUI();
    void fillList();
    void showRow(int firstRow);
    void showStatus();
    void adjustStatusHeight();  ///< minimum height of the status line for the current width
    void showPosition();
    void preview();
    void adoptRunning(bool forced);
    [[nodiscard]] QList<int> markedRows() const;
    void showTitleOffset();
    void showWords();  ///< fill the word strip from the marked line
    /// Words of the line for the strip: its word entries, otherwise split at
    /// whitespace and without a time (-1).
    [[nodiscard]] static std::vector<lumi::multieffect::lyrics::Wort> wordsOf(
        const lumi::multieffect::lyrics::Zeile& z);
    class QListWidget* m_wordList = nullptr;
    QCheckBox* m_wordsOn = nullptr;
    QPushButton* m_wordClear = nullptr;
    int m_word = 0;  ///< index of the word that the next tap hits
    /// Offset the node computes with: `[offset:]` of the file + that of the track.
    [[nodiscard]] std::int64_t offset() const { return m_text.versatzMs + m_titleOffsetMs; }

    /// A state of the working copy for undo (S88).
    struct Revision
    {
        std::vector<lumi::multieffect::lyrics::Zeile> rows;
        bool changed = false;
        int firstRow = -1;  ///< first marked row — marked again after undoing
    };
    static constexpr std::size_t kHistoryMax = 200;
    [[nodiscard]] Revision currentStatus() const;
    void remember(Revision previous);           ///< record the state BEFORE a change
    void setStatus(const Revision& s);
    std::vector<Revision> m_undoStack;
    std::vector<Revision> m_before;
    lumi::multieffect::lyrics::Songtext m_loaded;  ///< the text as it was loaded
    QPushButton* m_undo = nullptr;
    QPushButton* m_redo = nullptr;

    std::int64_t m_titleOffsetMs = 0;       ///< offset of this track only (S88)
    class QSpinBox* m_offsetField = nullptr;
    class QSlider* m_tempo = nullptr;        ///< playback tempo in percent (S91)
    QLabel* m_tempoText = nullptr;
    int m_preRollMs = kPreRollMs;            ///< pre-roll of the double-click (S92)
    class QDoubleSpinBox* m_preRoll = nullptr;
    class QSlider* m_bar = nullptr;       ///< jump bar over the whole track (S92)
    void applyTempo();  ///< visible: value of the slider to the player; hidden: 100 %
    TrackInfo m_track;
    lumi::multieffect::lyrics::Songtext m_text;  ///< working copy, order of the file
    bool m_changed = false;
    bool m_filling = false;  ///< list is being filled right now (ignore itemChanged)
    int m_running = -1;     ///< row at the playback position
    QString m_folder;

    void loadWaveform(const QString& filePath);

    QLabel* m_headPitch = nullptr;
    QLabel* m_time = nullptr;            ///< running playing time
    class LyricsWaveform* m_waveform = nullptr;  ///< excerpt around the playback position
    QString m_wavePath;                 ///< file whose envelope is loaded / being loaded
    std::thread m_loadThread;             ///< decodes the envelope
    std::shared_ptr<std::atomic<bool>> m_cancel;
    QLabel* m_status = nullptr;
    QTableWidget* m_list = nullptr;
    QPushButton* m_tap = nullptr;
    QPushButton* m_save = nullptr;
    QCheckBox* m_follow = nullptr;
    QTimer* m_clock = nullptr;
};
