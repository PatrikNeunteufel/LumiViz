/**
 * @file CoreView.hpp
 * @brief Loop: view and edit a core layer in the creator — boxes *Core* and *Body* (Instrumente_IC_Konzept.md FU3 a, §6a
 *        CK1 a, CK2 a; stage 34d, editing stage 31g)
 *
 * No code per core: everything comes from the parameter table of the core (`core::cores().type(name)->table`).
 * - **Core:** header "Core · <title>" with the name of the core and its key range, the *Unmeasured* mark
 *   (`core::isUnmeasured`), below it the **groups of the parameter table** in their order, foldable. One row per value:
 *   title, value with unit (a curve as a small shape over the key range with its smallest and largest value) and the
 *   mark of the evidence level (*Measured*, *Source*, *Computed*, *Open*); the origin is in the tooltip.
 * - **Body** (FU1 a): the body at the layer that the app convolves with the force of the core — or "none".
 *
 * **Editing** (stage 31g; UF12 a, §6a): one control per kind in the parameter table — number a slider, integer a number
 * field, choice a list, switch a check box, a list of entries (courses, membranes) *Edit...* with a table; a click on a
 * curve opens it in the curve editor (`curveField`, on the right in the creator).
 * A changed value loses its evidence: it reads *Set by you* and carries `kByHand` instead of the sources, a curve
 * also the evidence level *Open*; back at the value of the preset (`setTemplate`) the preset's evidence applies again.
 * Tuned values and the reference of the output are display only: both are set by *Retune*.
 * If tuned values no longer fit their inputs, what has changed is shown above the groups, and *Retune*.
 *
 * Values the parameter table names as adjustable (`ParameterSpec::adjustable`, 34m-10h-4, XB2 a; for brass *Bound notes*):
 * their group is at the top, plus *Defaults*; a value without effect on this instrument (`CoreType::withoutEffect`) is gray
 * with the reason. If a core has such values, the other groups are folded at first.
 *
 * No audio, no audio engine.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "loop/Instrument.hpp"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <optional>

class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;

namespace lumi::loop
{

class CoreCurveEditor;

/// A curve per note as a small shape: over the key range, between its smallest and largest value; own
/// values of single keys as dots.
class CoreCurveImage : public QWidget
{
    Q_OBJECT

public:
    explicit CoreCurveImage(QWidget* parent = nullptr);
    void set(const core_models::Curve& curve, core_models::Scale scale, int noteMin, int noteMax);
    /// The values as drawn: one per note of the key range (for tests).
    [[nodiscard]] const std::vector<double>& values() const { return m_values; }
    /// With a frame: this curve is in the curve editor.
    void setSelected(bool on);
    [[nodiscard]] QSize sizeHint() const override { return {120, 22}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> m_values;
    std::vector<int> m_own;  ///< Slots in `m_values` with an own value
    bool m_selected = false;
};

class CoreView : public QWidget
{
    Q_OBJECT

public:
    /// Which box of the *Signal path* row is selected.
    enum class Part
    {
        Core,     ///< *Core*: the parameter table
        Body,  ///< *Body*: the body at the layer
    };

    explicit CoreView(QWidget* parent = nullptr);

    /// Show this layer (a core layer; otherwise the view stays empty).
    void showState(const Layer& layer, Part part);

    /// What *Reset curve* and the evidence are compared with (31g): the layer as opened or last saved;
    /// without it the defaults of the parameter table.
    void setTemplate(std::optional<Layer> templateValue);
    /// The curve editor with title, origin and *Reset curve*: it is below the view until the creator installs it on the
    /// right; the creator shows it as long as *Core* is visible (`curveOpen`).
    [[nodiscard]] QWidget* curveField() const { return m_curveField; }
    [[nodiscard]] bool curveOpen() const;
    /// *Retune* is running (the button reads *Cancel*), plus a message; empty = the usual one. With a message during
    /// the run the button is gray: *Cancel* has been pressed.
    void setTuning(bool running, const QString& message = {});

    /// The key a value set by hand carries instead of its sources (31g).
    static constexpr const char* kByHand = "user";
    /// Set a value of a core layer by hand: with the evidence *Set by you* — or, if it equals that of the preset, with
    /// the preset's evidence. A key range stays the right way round.
    static void setByHand(Layer& layer, const QString& name, core_models::Value value, const Layer* templateValue);

    // --- the bodies of a layer (UF12 a; since 36-9d several for a section, BO40 a)
    /// Choose another body at place `body` (0 = `Layer::bodyRef`); the core learns it (`core::CoreType::setBody`), so what
    /// was tuned with the one before no longer fits.
    static void setBodyAt(Layer& layer, std::size_t body, const QString& link);
    /// One body more: the first bundled one of the same family (`violin_…`) the layer does not have yet, otherwise the first
    /// once more. Its values begin as those of the first body. Nothing if there is no room or the core knows only one.
    static void addBody(Layer& layer);
    /// Remove the further body `body` (from 1 on; the first stays).
    static void removeBody(Layer& layer, std::size_t body);
    /// So many players play on this body: they take the bodies in turn.
    [[nodiscard]] static int playersOnBody(const Layer& layer, std::size_t body);
    /// The tuned values that do not fit their body or the other values, over all bodies.
    [[nodiscard]] static std::vector<std::string> staleOf(const Layer& layer);

    /// The title of the core (from the parameter table; the name if it does not exist).
    [[nodiscard]] static QString coreTitle(const Layer& layer);
    /// What an evidence level is called in the view: *Measured*, *Source*, *Computed*, *Open*.
    [[nodiscard]] static QString evidenceLevelTitle(core_models::EvidenceLevel evidenceLevel);
    /// Whether a core layer is unmeasured (Z2 a, IK2-9): a value that determines the sound without *Measured*.
    [[nodiscard]] static bool isUnmeasured(const Layer& layer);

    // --- for tests ----------------------------------------------------------
    /// The header as displayed ("Core · Grand piano").
    [[nodiscard]] QString header() const;
    /// The line below it (core and keys; since 34m-9 with the playable keys, NT1 a).
    [[nodiscard]] QString subtitle() const;
    /// Per row "<group> / <title>: <value> [<evidence level>]" in the order of the view.
    [[nodiscard]] const QStringList& rows() const { return m_rows; }
    /// The groups in their order.
    [[nodiscard]] const QStringList& groups() const { return m_groupNames; }
    /// Fold or unfold a group (like a click on its heading).
    void setGroupClosed(const QString& group, bool closed);
    [[nodiscard]] bool groupClosed(const QString& group) const { return m_closed.contains(group); }
    /// Is the *Unmeasured* mark visible?
    [[nodiscard]] bool unmeasuredMarker() const;
    /// Show the *Unmeasured* mark in the header of the view (default: yes). The creator switches it off — there it is
    /// next to *Type* (§6a 2).
    void setMarkerHere(bool on);
    /// 34m-10h-4: the slider of an adjustable value (0 … `kSliderSteps`); `nullptr` = none.
    [[nodiscard]] QSlider* sliderOf(const QString& name) const;
    static constexpr int kSliderSteps = 1000;
    /// 31g: the curve in the curve editor (its name in the parameter table; empty = none) and the field itself.
    void selectCurve(const QString& name);
    [[nodiscard]] const QString& selectedCurve() const { return m_curve; }
    /// CK2 a: a second curve pale behind it (Ctrl+click on its row; the same one again takes it away).
    void compareCurve(const QString& name);
    [[nodiscard]] const QString& comparisonCurve() const { return m_comparison; }
    [[nodiscard]] CoreCurveEditor* curveEditor() const { return m_editor; }
    /// The hint on the tuned values; empty = nothing to say.
    [[nodiscard]] QString tuningHint() const;

Q_SIGNALS:
    /// A control is at a new value (of the kind in the parameter table); *Defaults* reports every value of its group.
    void valueChanged(const QString& name, const lumi::core_models::Value& value);
    /// The body at place `body` (0 = the first) has been selected: `lib:<name>` or empty.
    void bodyChanged(int body, const QString& link);
    /// *+ Add body* has been pressed; *Remove* at the further body `body`.
    void bodyAdded();
    void bodyRemoved(int body);
    /// *Retune* has been pressed — or, as long as it is running, *Cancel*.
    void tuningRequested();
    void tuningCancelRequested();

protected:
    /// The mouse wheel scrolls the view, it changes no control; a click into a row with a curve selects it, with
    /// Ctrl it goes behind for comparison.
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void build();
    /// The values of all rows, without rebuilding (a control that is reporting right now stays).
    void showValues();
    void showHeader();
    void showBody();
    void showCurve();
    void showTuning();
    /// *Edit...* of a list: a table, one row per entry, one column per field.
    void editList(const core_models::ParameterSpec& spec);
    /// The value of the preset or the default of the parameter table.
    [[nodiscard]] const core_models::Value* valueInTemplate(const core_models::ParameterSpec& spec) const;
    struct ControlValue
    {
        QSlider* slider = nullptr;
        QSpinBox* number = nullptr;
        QComboBox* choice = nullptr;
        QCheckBox* checkBox = nullptr;
        CoreCurveImage* image = nullptr;
        QLabel* name = nullptr;
        QLabel* value = nullptr;
        QLabel* marker = nullptr;
        qsizetype row = 0;  ///< in `m_rows`
    };
    QHash<QString, ControlValue> m_controlValues;
    std::optional<Layer> m_template;
    QString m_curve;          ///< the curve in the editor
    QString m_comparison;      ///< the second one, pale behind it; empty = none
    bool m_isTuning = false;
    QString m_tuningMessage;
    QSet<QString> m_folded;  ///< Cores whose other groups have already been folded once

    bool m_markerHere = true;
    Layer m_layer;
    Part m_part = Part::Core;
    QSet<QString> m_closed;  ///< folded groups (applies to every layer as long as the window lives)
    QStringList m_rows;
    QStringList m_groupNames;

    QLabel* m_headPitch = nullptr;
    QLabel* m_subtitle = nullptr;
    QLabel* m_unmeasured = nullptr;
    QLabel* m_hint = nullptr;
    QWidget* m_tuningRow = nullptr;
    QLabel* m_tuningText = nullptr;
    QPushButton* m_tuningButton = nullptr;
    /// One row of the box *Body*.
    struct BodyRow
    {
        QComboBox* choice = nullptr;
        QLabel* players = nullptr;
        QLabel* state = nullptr;
    };
    std::vector<BodyRow> m_bodyRows;
    QLabel* m_bodyPlaces = nullptr;
    QWidget* m_curveField = nullptr;
    QLabel* m_curveTitle = nullptr;
    QLabel* m_curveHelp = nullptr;
    QLabel* m_curveOrigin = nullptr;
    QPushButton* m_curveReset = nullptr;
    CoreCurveEditor* m_editor = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_content = nullptr;
    QGridLayout* m_grid = nullptr;
};

}  // namespace lumi::loop
