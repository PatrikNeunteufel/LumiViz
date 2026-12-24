/**
 * @file LoudnessDialog.hpp
 * @brief Composer: the Match loudness dialog (Composer_Konzept §9g,
 *        decisions Patrik L3 a, L4 a, G5-1 a to G5-4 a)
 *
 * Not modal: the Composer keeps playing, what is set in the dialog is heard
 * immediately (G5-1 a) — through the session's composition, without an undo
 * step. *OK* writes ONE step "Match loudness" (G5-2 a), *Cancel* and closing
 * restore the gains from before. Measuring happens on opening, clip by clip in
 * a thread of its own (G5-3 a); songs are remembered by `SongLoudnesses`, loops
 * are always measured again.
 */
#pragma once

#include "composer/Matching.hpp"
#include "composer/ClipLoudness.hpp"

#include <QDialog>
#include <QPointer>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

class IAudioEngine;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableWidget;

namespace lumi::composer
{

class Session;

class LoudnessDialog : public QDialog
{
    Q_OBJECT

public:
    /// How the panel executes an undo step (`ComposerPanel::edit`).
    using Edit = std::function<void(const Composition& fresh, const QString& what)>;

    /// `engine` may be missing — then the dialog measures nothing (all rows "not readable").
    LoudnessDialog(Session& session, IAudioEngine* engine, Edit edit, QWidget* parent = nullptr);
    ~LoudnessDialog() override;

    /// Right-click "Match loudness to this clip..." (G5-4 a): this clip is the target.
    void setTargetClip(int channel, int clip);
    /// Button next to Gain (G5-4 a): mark the row of this clip, the target stays.
    void mark(int channel, int clip);

    // --- for tests and the buttons --------------------------------------------
    [[nodiscard]] const Matching& matching() const { return m_matching; }
    /// Is a measurement still running or waiting?
    [[nodiscard]] bool isMeasuring() const;
    /// The marked row, -1 = none.
    [[nodiscard]] int marked() const { return m_marked; }
    /// Set the gain of a row in the dialog (like the slider).
    void setGain(int row, double db);
    /// Use suggestions.
    void takeSuggestions();
    /// Listen A/B: `previous` = hear the gains from before the dialog (A).
    void listenBefore(bool previous);
    [[nodiscard]] bool isListeningBefore() const { return m_before; }
    /// ▶ of a row: the middle of the played excerpt, the Composer plays.
    void playRow(int row);
    /// Measure again.
    void remeasure();
    /// The text of the warnings below the table (empty = none).
    [[nodiscard]] QString warnText() const;

    /// The last choice of the target (L3 a) is in the settings under
    /// `composer/matchLoudness/…`: Fixed level with its value, otherwise the loudest clip.
    static constexpr const char* kSettingFixed = "composer/matchLoudness/fixedLevel";
    static constexpr const char* kSettingLufs = "composer/matchLoudness/fixedLufs";

Q_SIGNALS:
    /// All rows are measured (or not readable).
    void measurementDone();

public Q_SLOTS:
    void accept() override;
    void reject() override;

private:
    void buildTable();
    void showRow(int row);
    void showAll();
    void fillTarget();
    void showPreview();
    /// Pass a version to the session, as the dialog (not "from outside").
    void set(const Composition& fresh);
    void whenCompositionEdited();
    void whenCompositionChanged();
    void redo();
    /// Measure the next waiting row (from the cache, otherwise in the thread).
    void measureNext();
    void takeResult(const MatchingRow& what, std::optional<audio::Loudness> result);
    void haltMeasurement();
    void rememberTargetChoice() const;

    QPointer<Session> m_session;
    IAudioEngine* m_engine = nullptr;
    Edit m_edit;
    Matching m_matching;
    SongLoudnesses m_remembered;
    Composition m_applied;          ///< what the dialog last passed to the session
    bool m_settingItself = false;     ///< the dialog itself is currently passing a version to the session
    bool m_before = false;          ///< Listen A/B: A (before)
    bool m_targetByHand = false;     ///< the user has selected a target — no longer "the loudest"
    bool m_done = false;          ///< OK or Cancel is through
    int m_marked = -1;
    int m_rate = 44100;

    // --- Measuring ------------------------------------------------------------
    std::vector<MatchingRow> m_waiting;  ///< what is still being measured (as a clip, not as a row)
    bool m_running = false;
    int m_runId = 0;  ///< counts the measurements — a result of a cancelled one does not count
    std::thread m_thread;
    std::shared_ptr<std::atomic<bool>> m_cancel;
    std::shared_ptr<std::atomic<int>> m_percent;  ///< progress of the running measurement
    MatchingRow m_inProgress;

    // --- User interface -------------------------------------------------------
    QComboBox* m_target = nullptr;
    QDoubleSpinBox* m_fixedLufs = nullptr;
    QPushButton* m_remeasure = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_warning = nullptr;
    QPushButton* m_suggestions = nullptr;
    QPushButton* m_from = nullptr;
    QPushButton* m_ok = nullptr;
    bool m_filling = false;  ///< the user interface is currently being filled — no feedback
};

}  // namespace lumi::composer
