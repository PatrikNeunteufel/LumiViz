/**
 * @file ClipEffectWindow.hpp
 * @brief Loop: the window "Clip effects" — the path of the tone of the marked
 *        clips as a chain of effect blocks: Filter, Distortion, Echo, Reverb
 *        (docs/audio/Loop_Konzept.md §4g, stage 12d; §4j, stage 16d —
 *        Patrik's decisions S117: K3 a, K4 a; S118: K5 a)
 *
 * A tool window above the loop panel, opened through **Effects...** in the
 * menu of a clip. It follows the marks in the loop panel as long as it is open.
 *
 * **The row Signal path** (`SignalPath`): fixed **Clip**, then the effect blocks
 * of the chain, the button **+ Add**, fixed **Out**. A click on an effect block
 * shows its check box (on or skipped) and its controls below it;
 * **← Move**, **Move →** and dragging reorder, **Remove** removes.
 *
 * **Several clips (K5 a):** if all have the same sequence of effect blocks, the
 * window shows them together — where values differ, it says "mixed", and moving
 * a control sets the value for all. Otherwise the row shows the chain of ONE
 * clip, selectable under **Showing**; controls, Add, Move and Remove apply to
 * all marked clips with the same sequence. A hint says how many these are and
 * which ones stay as they are. **Use this path for all** sets the chain shown
 * with its values on all marked clips. Copy, Paste and Reset always apply to all.
 *
 * The window does not change the loop itself: it reports the new version with
 * `edited`, the panel carries it out through undo and shows it back.
 * A slider reports on release.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"

#include <QPoint>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>
#include <variant>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class QVBoxLayout;

namespace lumi::loop
{

class SignalPath;

class ClipEffectWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ClipEffectWindow(QWidget* parent = nullptr);

    /// Show these clips of this loop. Without a clip the window is locked and
    /// says what to do. Different clips than before: the row shows the first one,
    /// its first effect block is selected.
    void showState(const Loop& loop, const std::vector<ClipPlace>& places);
    /// The check box **Effects on** (E1 a, S124): the switch of all marked clips;
    /// different = partly on. false = nothing changed.
    bool setEffectsOn(bool on);
    /// The check box: Qt::Checked, Qt::Unchecked or Qt::PartiallyChecked.
    [[nodiscard]] Qt::CheckState effectsOnState() const;
    [[nodiscard]] const std::vector<ClipPlace>& places() const { return m_places; }
    /// The peak of the sum while the loop plays; less than 0 = no value.
    void setPeak(double peak);

    // --- the row Signal path (stage 16d) -------------------------------------
    /// What is selected in the row: the fixed Clip box, the fixed Out box or the
    /// index of an effect block in the chain shown (from 0).
    static constexpr int kPositionClip = -1;
    static constexpr int kPositionOut = -2;
    [[nodiscard]] int position() const { return m_position; }
    void selectPosition(int position);
    /// **Showing:** the clip whose chain the row shows — its index among the
    /// marked ones (`places()`).
    [[nodiscard]] int showing() const { return m_showing; }
    void showClip(int slot);
    /// The chain shown; empty without a clip.
    [[nodiscard]] ClipEffects shownChain() const;
    /// The indices (in `places()`) of the marked clips with the same sequence of
    /// effect blocks as the one shown — controls, Add, Move, Remove apply to them.
    [[nodiscard]] std::vector<int> same() const;
    /// **+ Add:** a new effect block after the selected one (with Clip at the front, with
    /// Out at the back), enabled; it is selected afterwards. false = the chain already
    /// carries `kEffectBlocksMax`, or no clip is shown.
    bool newEffectBlock(const ClipEffectBlock& effectBlock);
    /// **← Move / Move →:** move the selected effect block one place forward (-1)
    /// or back (+1).
    bool shiftEffectBlock(int direction);
    /// Dragging: move the effect block from index `from` to index `to` of the chain.
    bool moveEffectBlock(int from, int to);
    /// **Remove:** remove the selected effect block.
    bool removeEffectBlock();
    /// **Use this path for all:** set the chain shown with its values on all marked
    /// clips. false = they already have it.
    bool match();
    /// The row itself (for tests).
    [[nodiscard]] SignalPath* signalPath() const { return m_path; }

    // --- What the buttons trigger (also for tests) ---------------------------
    /// Remember the effects of the clip shown.
    bool copy();
    /// Set the remembered effects on all marked clips.
    bool paste();
    /// Remove all effects of the marked clips.
    bool reset();

Q_SIGNALS:
    void edited(const lumi::loop::Loop& fresh, const QString& what);

private:
    /// A slider with its display: what it reads and what it sets.
    struct Control
    {
        QSlider* slider = nullptr;
        QLabel* display = nullptr;
        double factor = 100.0;  ///< slider value = value times factor
        std::function<double(const ClipEffects&)> read;
        std::function<void(ClipEffects&, double)> set;
        std::function<QString(double)> text;
    };

    void setupUI();
    void newControl(QVBoxLayout* group, const QString& name, const QString& id, int from, int to, double factor,
                     std::function<double(const ClipEffects&)> read, std::function<void(ClipEffects&, double)> set,
                     std::function<QString(double)> text);
    /// A control for a field of the selected effect block of this kind.
    template <class Kind>
    void controlFor(QVBoxLayout* group, const QString& name, const QString& id, int from, int to, double factor,
                    double Kind::* field, std::function<QString(double)> text);
    /// The selected effect block of this chain if it is of this kind; otherwise nullptr.
    template <class Kind>
    [[nodiscard]] const Kind* effectBlock(const ClipEffects& e) const
    {
        if (m_position < 0 || m_position >= static_cast<int>(e.series.size())) return nullptr;
        return std::get_if<Kind>(&e.series[static_cast<std::size_t>(m_position)]);
    }
    template <class Kind>
    [[nodiscard]] Kind* effectBlock(ClipEffects& e) const
    {
        if (m_position < 0 || m_position >= static_cast<int>(e.series.size())) return nullptr;
        return std::get_if<Kind>(&e.series[static_cast<std::size_t>(m_position)]);
    }
    /// The effects of a marked clip; nullptr = the clip does not exist.
    [[nodiscard]] const ClipEffects* effectsOf(const Loop& loop, int slot) const;
    /// The effects of the clips with the same sequence as the one shown.
    [[nodiscard]] std::vector<ClipEffects> sameEffects() const;
    /// The same change to all clips with the same sequence (`same`);
    /// reported only if something changes.
    bool change(const std::function<void(ClipEffects&)>& what);
    /// The same change to all marked clips.
    bool changeAll(const std::function<void(ClipEffects&)>& what);
    bool notify(const Loop& fresh);
    void fill();
    void showAddMenu(QPoint bottom);
    [[nodiscard]] QString clipName(int slot) const;

    Loop m_loop;
    std::vector<ClipPlace> m_places;
    std::optional<ClipEffects> m_remembered;
    bool m_filling = false;  ///< the controls are being set right now: report nothing
    int m_showing = 0;                 ///< Showing: the index in `m_places`
    int m_position = kPositionClip;

    QLabel* m_header = nullptr;
    QLabel* m_clips = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_showingName = nullptr;   ///< „Showing"
    QComboBox* m_showingSelection = nullptr;
    QWidget* m_hintRow = nullptr;
    QLabel* m_hint = nullptr;     ///< „2 of 3 clips have this path. …"
    QPushButton* m_match = nullptr;
    SignalPath* m_path = nullptr;
    QCheckBox* m_on = nullptr;       ///< the check box of the selected effect block, with its name
    QCheckBox* m_allOn = nullptr;   ///< "Effects on": the switch of the clips (E1 a)
    QPushButton* m_moveEffectBlockLeft = nullptr;
    QPushButton* m_moveEffectBlockRight = nullptr;
    QPushButton* m_removeEffectBlock = nullptr;
    QStackedWidget* m_pages = nullptr;  ///< one page of controls per kind; the first one says what to do
    QLabel* m_emptyText = nullptr;
    QComboBox* m_filterKind = nullptr;
    QComboBox* m_time = nullptr;
    QLabel* m_timeMs = nullptr;
    /// Sidechain (stage 15l): the channel (data = id, 0 = None) and whether it gives a signal
    QComboBox* m_controlChannel = nullptr;
    QLabel* m_controlHint = nullptr;
    QPushButton* m_copyButton = nullptr;
    QPushButton* m_pasteButton = nullptr;
    QPushButton* m_resetButton = nullptr;
    double m_peakValue = -1.0;
    std::vector<Control> m_controls;
};

}  // namespace lumi::loop
