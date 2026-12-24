/**
 * @file KaraokePanel.hpp
 * @brief Panel of the karaoke layer (S89, KE2 — docs/visuals/Karaoke_Ebene_Konzept.md)
 *
 * At the top the main switch of the layer and the preset row (as in the "Effect
 * Chain" panel: running karaoke preset, favorites, recently used, Load…, Save,
 * Save As…, plus Default), tabs below. Tab 1 "Lyrics" is the
 * chain panel in restricted mode (decision K2 a): the same editor as
 * at the lyrics node of a chain, bound to the lyrics node of the layer.
 * Tab 2 "Lyrics Trail" (KE3): switch "Trail on" and the trail list of the
 * layer as a short chain — the palette only shows modules of the roles Transform
 * and Color (decision K1 a), the Lyrics Trail at the end is fixed.
 *
 * Karaoke presets (`.lvkar`) are wherever the user puts them (file dialog,
 * task Patrik S89) — the running layer remains `current.lvkar` in the
 * user folder and writes itself on every edit.
 */

#pragma once

#include "UI/panels/PanelBase.hpp"

#include <QString>
#include <QStringList>

class MultiEffectPanel;
class MultiEffectVisualizer;
class QCheckBox;
class QLabel;
class QMutex;
class QTabWidget;
namespace lumi::ui
{
class PresetRow;
}

class KaraokePanel : public PanelBase
{
    Q_OBJECT

public:
    explicit KaraokePanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~KaraokePanel() override = default;

    /// The embedded editor scrolls itself (like the chain panel, S78).
    [[nodiscard]] bool scrollsItself() const override { return true; }

    /// The ONE path for toggling the layer (panel, menu, shortcut — KE4):
    /// remembers the setting (QSettings `karaoke/enabled`), switches the
    /// renderer and publishes `KaraokeEnabledChangedEvent`. `bus` may be null.
    static void setKaraokeOn(IEventBus* bus, bool on);

    // --- Karaoke presets: state of the whole layer as a file (decision K3 b) ---
    //
    // The paths are static because the window takes them too (double-click on
    // a .lvkar in the Effect Browser) — with the visualizer and the render mutex
    // of the caller.

    /// What loading/saving works on. `bus` and `parent` may be null.
    struct Target
    {
        MultiEffectVisualizer* host = nullptr;
        QMutex* mutex = nullptr;
        IEventBus* bus = nullptr;
        QWidget* parent = nullptr;
    };
    /// Load a karaoke preset into the layer — WITHOUT confirmation and without a dialog.
    /// Writes the store, remembers the preset as the running one and as "recent",
    /// publishes `KaraokeLayerChangedEvent`. false = unreadable / not a karaoke preset.
    static bool loadKaraokeFile(const Target& target, const QString& filePath,
                                 QStringList* report = nullptr);
    /// Like `loadKaraokeFile`, and switches the layer ON if it is off
    /// (S92, decision Patrik 1a) — the path of the double-click in the Effect
    /// Browser: whoever opens a karaoke preset wants to see it. On a
    /// load error the switch stays as it is.
    static bool loadAndShowKaraokeFile(const Target& target, const QString& filePath,
                                         QStringList* report = nullptr);
    /// Save the layer to `filePath` — without a dialog. false = write error
    /// or `filePath` is the store of the running layer itself.
    static bool saveKaraokeTo(const Target& target, const QString& filePath);
    /// "Save" (saveAs = false: into the running karaoke preset, if there is
    /// one) or "Save As…" (always the file dialog). false = cancelled/error.
    static bool saveKaraoke(const Target& target, bool saveAs);
    /// Before replacing the layer (load, Default): if it has unsaved
    /// changes, a dialog asks Save / Discard / Cancel (decision 5a).
    /// true = continue.
    [[nodiscard]] static bool mayReplaceKaraoke(const Target& target, const QString& title);

    /// In the panel: load with confirmation / back to the bundled look.
    bool loadFile(const QString& filePath);
    void applyDefaults();

    /// Extension of the karaoke presets, with the dot.
    static constexpr const char* kExtension = ".lvkar";

    // --- Trail presets (S92, request Patrik): only the trail list of the layer ---
    //
    // Row in the "Lyrics Trail" tab: a dropdown with all bundled
    // and own trail presets by name (`TrailPresetStore`), Save As…,
    // Delete. A selection only replaces the trail list — font, colors and
    // position of the line stay. If the list deviates from the selected preset,
    // "(unsaved) – Name" is at the top of the dropdown.

    /// Load trail preset `name` into the layer — without confirmation. Writes the
    /// store and remembers the name. false = does not exist / unreadable.
    bool loadTrailPreset(const QString& name);
    /// Save the trail list of the layer as an own trail preset — without a
    /// dialog. false = invalid name or write error.
    bool saveTrailPreset(const QString& name);
    /// Delete an own trail preset — without confirmation. false = bundled
    /// or not there.
    bool deleteTrailPreset(const QString& name);
    /// Name of the trail preset the list comes from (empty = none).
    [[nodiscard]] static QString trailPresetName();
    /// Does the trail list of the layer currently match the remembered preset?
    [[nodiscard]] bool trailFitsPreset();

protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setupUI();
    [[nodiscard]] Target target();
    /// Set "Trail on" to the state of the layer (eye of the trail list).
    void syncTrailSwitch();
    /// Refill the dropdown of the trail presets — only if something has changed.
    void fillTrailPresets();
    /// Status line (KE4): "Preset shows its own lyrics" as long as the layer
    /// is on and the running chain shows lyrics itself — and the star of the
    /// preset row. Runs twice per second, only while the panel is visible.
    void updateState();

    QCheckBox* m_switch = nullptr;
    QLabel* m_state = nullptr;
    lumi::ui::PresetRow* m_presetRow = nullptr;
    QTabWidget* m_tabs = nullptr;
    MultiEffectPanel* m_editor = nullptr;  ///< Tab 1: the lyrics node of the layer
    QCheckBox* m_trailSwitch = nullptr;
    MultiEffectPanel* m_trail = nullptr;   ///< Tab 2: the trail list of the layer
    class QComboBox* m_trailPresets = nullptr;
    class QPushButton* m_trailDelete = nullptr;
    QString m_trailStatus;  ///< what the dropdown showed last (name, matches, list)
};
