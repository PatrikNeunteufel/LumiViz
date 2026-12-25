/**
 * @file InstrumentPalette.hpp
 * @brief Loop: the "Instruments" window — find an instrument, listen to it and
 *        set it in the pattern (docs/audio/Loop_Konzept.md §4h, stage 14c;
 *        decision P1 a, sketch approved, Patrik S114)
 *
 * Replaces the drop-down list in the instrument editor: forty-nine instruments
 * in a flat list could neither be searched nor browsed by genre.
 * The model is the palette window of the effect chain (`EffectPaletteWindow`).
 *
 * The window is not modal and stays open. At the top **Search** and **Genre**,
 * below them "For pattern: <pattern>". The tree: **★ Favorites**, **Recently used**,
 * the eight kinds with their number, **My files** (the own ones from the
 * user folder, `user:<name>`). At the bottom title, kind and genres, a sentence of
 * description, **Preview note**, **Play**, **★** (favourite) and **Use**.
 *
 *  - a click plays a tone (`toneRequested`);
 *  - double click, Enter or **Use** sets the instrument in the pattern
 *    (`useRequested`) — the setting itself is done by the instrument editor.
 *
 * Favourites and "Recently used" are remembered by the app (`instrumentPalette/…`), as
 * names the way a pattern refers to them — they also apply on another computer.
 *
 * The deviation of the own instruments from the reference (27f) is measured by a
 * thread of its own (decision Patrik IP1 a, S149): the window opens at once, the second
 * column fills as soon as the values are there; every value is remembered
 * (`rememberedDistanceToReference`). The destructor cancels the measurement and waits
 * for the thread (one instrument at most).
 *
 * The same column carries the **Deluxe** mark before the deviation (UF16 a, stage
 * 31h-2, `loop/Deluxe.hpp`): the instrument computes a lot. It is also shown at the bottom
 * after kind and genres; the tooltip says what is computed, and the search
 * finds it.
 */
#pragma once

#include "loop/Instrument.hpp"

#include <QStringList>
#include <QWidget>

#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace lumi::loop
{

class InstrumentPalette : public QWidget
{
    Q_OBJECT

public:
    explicit InstrumentPalette(QWidget* parent = nullptr);
    ~InstrumentPalette() override;

    /// How far an own instrument deviates from the reference (stage 27f, LL14 a), in dB;
    /// empty = it deviates by no more than `kReferenceToleranceDb`, cannot be measured, is not an
    /// own one — or has not been measured yet (`isStillMeasuring`).
    [[nodiscard]] std::optional<double> distanceOf(const QString& soundRef) const;
    /// Whether the thread is still measuring deviations (IP1 a).
    [[nodiscard]] bool isStillMeasuring() const { return m_measurement != nullptr; }
    /// Wait until the measurement is done, and show its values (for tests).
    void waitForDistances();

    /// The pattern the window currently selects for; empty = no
    /// instrument pattern is open, **Use** is then off. If the window selects for
    /// a track of a drum pattern (stage 11c), `lane` names it: the line
    /// then reads "For track: <track> (<pattern>)".
    void setTarget(const QString& pattern, const QString& lane = {});
    [[nodiscard]] const QString& target() const { return m_target; }
    /// Read the instruments again — the own ones change while the
    /// program is running (Save in the creator, an import). Favourites and
    /// "Recently used" also come afresh from the settings. Deviations that are
    /// not remembered are then measured by the thread.
    void reread();
    /// Open or bring to the front, the text cursor in the search.
    void showInFront();

    // --- what the controls trigger (also for tests) -------------------
    void setSearch(const QString& text);
    /// Empty = "All".
    void setGenre(const QString& genre);
    /// Select an instrument without auditioning it. false = it is not in the
    /// window (or is filtered out right now).
    bool select(const QString& soundRef);
    /// Set the window to a kind (decision K3 a: opened from a drum track
    /// it is set to "Drums"): its header is unfolded and is at the
    /// top of the tree; the other kinds stay where they are. false = there is
    /// nothing under this kind right now (the header is then missing).
    bool showKind(const QString& kind);
    /// The selected instrument as a pattern refers to it; empty = none.
    [[nodiscard]] QString selected() const;
    /// The pitch used for auditioning.
    [[nodiscard]] int previewPitch() const;
    void setPreviewPitch(int height);
    /// Audition the selected one. false = none selected.
    bool audition();
    /// Set the selected one in the pattern and remember it under "Recently used".
    /// false = none selected or no pattern open.
    bool useSelected();
    void setFavorite(bool on);
    [[nodiscard]] bool isFavorite(const QString& soundRef) const;
    /// Delete the selected own instrument (without confirmation — the menu asks
    /// for that). false = it is not an own one.
    bool deleteSelected();
    /// Ctrl+Z or Ctrl+Y in the window (decision Z1 a, Patrik S115): undo or redo
    /// the last step on the loop. The window only
    /// asks (`undoRequested`) — Undo itself is executed by the panel.
    /// In the search the keys still belong to the typed text.
    void undo();
    void redo();

    /// What the tree currently shows, from top to bottom: the reference per row;
    /// the headers as `[Favorites]`, `[Keys]`, … What the filter hides is missing.
    [[nodiscard]] QStringList rows() const;
    /// The instruments under a header as they are currently visible.
    [[nodiscard]] QStringList below(const QString& header) const;
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    [[nodiscard]] QStringList mostRecent() const { return m_mostRecent; }

    /// The pitch at which an instrument of this kind is first auditioned:
    /// a bass low (C2), everything else C4.
    [[nodiscard]] static int pitchForKind(const QString& kind);
    /// The maximum number listed under "Recently used".
    static constexpr int kMostRecentMax = 8;

Q_SIGNALS:
    /// Set this instrument in the pattern.
    void useRequested(const QString& soundRef);
    /// Audition a tone of this instrument.
    void toneRequested(const QString& soundRef, int height);
    /// Undo (false) or redo (true) the last step on the loop.
    void undoRequested(bool repeat);

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    /// The measurement of the deviations on its thread (IP1 a). The thread writes
    /// `result` and sets `done` afterwards; reading happens only after `done`.
    struct Measurement
    {
        std::thread thread;
        std::atomic<bool> cancel{false};
        std::atomic<bool> done{false};
        std::vector<std::pair<QString, std::optional<double>>> result;  ///< Reference -> distance
    };

    /// Read; with `measure`, whatever is not remembered then starts the measurement.
    void read(bool measure);
    void startMeasurement(std::vector<Instrument> open);
    /// Cancel and wait for the thread (one instrument at most).
    void finishMeasurement();
    /// Collect the finished thread and show its values.
    void applyMeasurement();
    void rememberDistance(const QString& soundRef, const std::optional<double>& distance);
    /// The second column: *Deluxe* and the deviation.
    void showDistance(QTreeWidgetItem* entry, const QString& soundRef);
    void showDistances();
    void buildTree();
    void applyFilter();
    void showDetail();
    void showMenu(QPoint place);
    [[nodiscard]] const Instrument* findInstrument(const QString& soundRef) const;
    [[nodiscard]] bool fits(const Instrument& instrument) const;
    QTreeWidgetItem* leaf(QTreeWidgetItem* header, const Instrument& instrument);
    void remember() const;

    QString m_target;
    std::vector<Instrument> m_all;  ///< bundled ones, then own ones
    /// Own ones that deviate from the reference by more than `kReferenceToleranceDb` (27f): sound reference -> dB.
    std::map<QString, double> m_distances;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = no measurement is running
    QTimer* m_measurementTimer = nullptr;        ///< checks whether the measurement is done
    QStringList m_favorites;         ///< Sound references
    QStringList m_mostRecent;           ///< most recent first

    QLineEdit* m_search = nullptr;
    QComboBox* m_genre = nullptr;
    QLabel* m_targetRow = nullptr;
    QTreeWidget* m_tree = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_sentence = nullptr;
    QComboBox* m_pitch = nullptr;
    QPushButton* m_play = nullptr;
    QToolButton* m_favorite = nullptr;
    QPushButton* m_use = nullptr;
};

}  // namespace lumi::loop
