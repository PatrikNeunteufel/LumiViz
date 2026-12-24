/**
 * @file PresetZeile.hpp
 * @brief Preset-Zeile der Panels „Effect Chain" und „Karaoke" (S89)
 *
 * Auftrag Patrik S89: Presets sind nicht nur ueber das Menue File und den
 * Effect Browser lad- und speicherbar, sondern auch im Panel selbst — in
 * beiden Panels gleich:
 *
 *   Preset: [ Name * ▾ ]  ★  Load…  Save  Save As…
 *
 * Das Dropdown zeigt oben das laufende Preset (mit Stern, solange es
 * ungespeicherte Aenderungen traegt), darunter die **Favoriten** und die
 * **zehn zuletzt benutzten** (UI/PresetListen.hpp) — nicht alle Dateien eines
 * Ordners. Eine Auswahl **laedt sofort** (Entscheid 1a); das Mausrad wechselt
 * nichts. ★ macht das laufende Preset zum Favoriten. Einen Loeschknopf gibt
 * es nicht (Entscheid 2a): was fehlt, faellt beim Anklicken aus der Liste.
 *
 * Die Zeile selbst laedt und speichert nichts — sie meldet nur; die Panels
 * haengen die Wege daran.
 */

#pragma once

#include "UI/PresetLists.hpp"

#include <QString>
#include <QWidget>

class QComboBox;
class QHBoxLayout;
class QToolButton;

namespace lumi::ui
{

class PresetRow : public QWidget
{
    Q_OBJECT

public:
    explicit PresetRow(PresetArt art, QWidget* parent = nullptr);

    /// Das laufende Preset (leer = keins / neu). Baut das Dropdown neu.
    void setRunning(const QString& filePath);
    [[nodiscard]] QString running() const { return m_running; }
    /// Ungespeicherte Aenderungen? Zeigt den Stern hinter dem Namen.
    void setChanged(bool changed);
    /// Listen neu lesen (nach PresetListsChangedEvent).
    void refresh();
    /// Bedienbar? (ohne Multi-Effect-Visualizer nicht)
    void setOperable(bool an);
    /// Weitere Knoepfe hinter „Save As…" (z. B. „Default" im Karaoke-Panel).
    void appendButton(QWidget* button);

    /// Text der ersten Zeile, wenn kein Preset laeuft.
    void setNoNameText(const QString& text);

    /// Fester Eintrag „neu anfangen" direkt unter dem laufenden Preset (S93,
    /// Wunsch Patrik) — immer da, auch wenn schon eine neue Kette laeuft.
    /// Ihn zu waehlen meldet `neu()`; leer = kein solcher Eintrag.
    void setNewEntry(const QString& text);

signals:
    void fresh();                           ///< der Eintrag „neu anfangen"
    void loadFile(const QString& filePath);  ///< Auswahl im Dropdown
    void loadDialog();                   ///< „Load…"
    void savePreset(bool saveAs);          ///< „Save" / „Save As…"
    void listsChanged();               ///< ★ geschaltet oder ein fehlender Eintrag entfernt

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildList();

    PresetArt m_art;
    QString m_running;
    QString m_noName;
    QString m_newEntry;  ///< leer = kein Eintrag „neu anfangen"
    bool m_changed = false;
    QComboBox* m_combo = nullptr;
    QToolButton* m_star = nullptr;
    QHBoxLayout* m_layout = nullptr;
};

}  // namespace lumi::ui
