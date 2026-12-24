/**
 * @file KitFenster.hpp
 * @brief Loop: das Fenster **Kits** — Kits ansehen, kopieren, bearbeiten
 *        (docs/audio/Loop_Konzept.md §4l, Entscheide K7 a, K8 a, Patrik S123;
 *        Stufe 21c)
 *
 * Geoeffnet mit **Edit kits...** im Menue des Knopfs Kit im Drum-Editor.
 *
 * - **Kopf:** „Kits", rechts **Undo** und **Redo** (Ctrl+Z, Ctrl+Y) — sie
 *   gelten den Aenderungen am offenen Kit, bis es gespeichert oder ein anderes
 *   gewaehlt ist.
 * - **Links die Liste:** *Built-in kits* (mit Schloss) und *My kits*; darunter
 *   **Duplicate** (eine eigene Kopie, sofort geschrieben), **Rename** und
 *   **Delete** (nur eigene, sofort geschrieben). Rename aendert den Titel, die
 *   Datei behaelt ihren Namen — Loops, die das Kit nennen, finden es weiter.
 * - **Rechts das gewaehlte Kit:** Titel; bei einem mitgelieferten der Satz
 *   „Built-in, read-only — Duplicate makes your own copy". Die Tabelle: je
 *   Rolle **Role**, **Sound** (die Auswahl aus `KlangAuswahl`), **Volume**,
 *   **Pan**, ▶. Darunter **Add role ▾**, **Remove role**, rechts **Play all**.
 * - **Fuss:** „Used by: …" (die mitgelieferten Loops, die zuletzt geoeffneten
 *   und der offene), **Close**, **Save**.
 *
 * Das Fenster spielt nicht selbst: es bittet mit `anspielenVerlangt`, und wer
 * den Loop spielt, laesst die Schlaege hoeren.
 */
#pragma once

#include "loop/DrumKit.hpp"
#include "loop/Loop.hpp"

#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <vector>

class QLabel;
class QMenu;
class QPushButton;
class QSlider;
class QTableWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace lumi::loop
{

class InstrumentPalette;
class SoundSelection;

class KitWindow : public QWidget
{
    Q_OBJECT

public:
    explicit KitWindow(QWidget* parent = nullptr);

    /// Die Liste neu lesen (eigene Kits koennen sich geaendert haben) und
    /// dieses Kit oeffnen; gibt es es nicht, das erste der Liste.
    void openFile(const QString& soundRef);
    /// Nur die Liste neu lesen (nach einem Import, S125); das offene Kit und
    /// seine ungesicherten Aenderungen bleiben.
    void reloadList();
    /// Die Klaenge des Kits fuer die Auswahl Sound (`kit:<Name>`).
    void setKitSounds(const QStringList& sounds);
    /// Der Loop, der gerade offen ist — er zaehlt bei „Used by" mit.
    void setOpenLoop(const Loop& loop);

    // --- die Liste ------------------------------------------------------------
    /// Ein anderes Kit oeffnen; ungesicherte Aenderungen fallen weg (die Frage
    /// danach stellt die Liste). false = es gibt es nicht.
    bool select(const QString& soundRef);
    /// Die Liste von oben nach unten: `[Built-in kits]`, `[My kits]`, je Kit
    /// seine Nennung, das offene mit `*` davor.
    [[nodiscard]] QStringList listRows() const;
    /// **Duplicate:** das offene Kit, wie es dasteht, als eigenes Kit „<Titel>
    /// copy" schreiben und oeffnen. Leer = nicht geschrieben; sonst die Nennung.
    QString duplicate();
    /// **Rename:** den Titel eines eigenen Kits aendern und gleich schreiben.
    /// false = kein eigenes offen, oder der Titel ist leer.
    bool renameTo(const QString& title);
    /// **Delete:** das offene eigene Kit loeschen und das erste der Liste
    /// oeffnen. false = kein eigenes offen.
    bool deleteKit();

    // --- das offene Kit -------------------------------------------------------
    [[nodiscard]] const DrumKit& kit() const { return m_kit; }
    [[nodiscard]] const QString& soundRef() const { return m_kit.name; }
    /// Mitgeliefert: nichts zu aendern (Duplicate macht eine eigene Kopie).
    [[nodiscard]] bool isWriteProtected() const;
    /// Weicht es von dem ab, was geoeffnet oder zuletzt gespeichert wurde?
    [[nodiscard]] bool changed() const { return !(m_kit == m_template); }
    /// Die Zeile der Tabelle, die gewaehlt ist; -1 = keine.
    [[nodiscard]] int row() const;
    void selectRow(int row);

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    // Jede Aenderung ist ein Schritt fuer Undo; an einem mitgelieferten Kit geschieht nichts.
    /// Die Rolle in dieser Zeile spielt diesen Klang (wie `DrumEditor::setzeKlang`).
    bool setSound(int row, const QString& sound);
    /// Die Rolle spielt dieses Instrument; Note nach seiner Art, Length 250 ms,
    /// wenn sie vorher keins spielte.
    bool setInstrument(int row, const QString& soundRef);
    bool setLoudness(int row, double loudness);
    bool setPan(int row, double pan);
    /// Was **Add role ▾** anbietet: je Art die Nummer hinter der hoechsten
    /// vergebenen (K5 a) — „kick", wenn es keinen gibt, sonst „kick 2".
    [[nodiscard]] QStringList freeRoles() const;
    /// Eine Rolle ohne Klang dazu, an ihren Platz in der Reihenfolge der
    /// Rollen; sie ist danach gewaehlt. -1 = schon da, unbekannt oder schreibgeschuetzt.
    int addRole(const QString& role);
    /// **Remove role.** false = keine solche Zeile, oder schreibgeschuetzt.
    bool removeRole(int row);
    bool undo();
    bool redo();
    [[nodiscard]] bool canUndo() const { return !m_undoStack.empty(); }
    [[nodiscard]] bool canRedo() const { return !m_before.empty(); }
    /// **Save:** das eigene Kit schreiben. Leer = schreibgeschuetzt oder nicht
    /// zu schreiben; sonst die Nennung, die auch als `gespeichert` hinausgeht.
    QString save();

    /// ▶ einer Zeile: ihre Rolle einmal anspielen. false = sie spielt nichts.
    bool playRole(int row);
    /// **Play all:** die Rollen nacheinander, je Schlag eine. false = keine spielt etwas.
    bool playAll();

    /// Die Auswahl Sound einer Zeile, wie `KlangAuswahl::zeilen`.
    [[nodiscard]] QStringList soundLines(int row) const;
    /// Die Auswahl selbst (fuer Tests); nullptr = keine solche Zeile.
    [[nodiscard]] SoundSelection* soundSelection(int row) const;
    /// Die Zeile links im Fuss: „Used by: …".
    [[nodiscard]] QString userLine() const { return m_userText; }
    /// Die Zeile unter dem Titel: leer bei einem eigenen Kit.
    [[nodiscard]] QString hintLine() const;
    [[nodiscard]] QTreeWidget* list() const { return m_list; }
    [[nodiscard]] QTableWidget* table() const { return m_table; }
    /// Das Fenster Instruments, das Instrument... oeffnet; nullptr = noch nie.
    [[nodiscard]] InstrumentPalette* instrumentWindow() const { return m_palette; }
    /// **Instrument...** in der Auswahl einer Zeile: das Fenster Instruments
    /// fuer diese Rolle oeffnen. `zeigen` false fuellt es nur (fuer Tests).
    bool openPalette(int row, bool showWindow = true);
    /// **Sample file...** ohne Dialog: kopiert (`user:<name>`) oder am Ort.
    bool takeSampleFile(int row, const QString& filePath, bool copy);

Q_SIGNALS:
    /// Diese Schlaege anspielen: je Spur einen, einen Schlag nach dem anderen.
    void auditionRequested(const std::vector<lumi::loop::Track>& lanes);
    /// Ein Ton eines Instruments (aus dem Fenster Instruments).
    void instrumentToneRequested(const QString& soundRef, int height);
    /// Ein eigenes Kit ist geschrieben (Save, Rename) — wer es nennt, zeigt es neu.
    void saved(const QString& soundRef);
    /// Eigene Kits sind dazugekommen oder weggefallen (Duplicate, Delete).
    void kitsChanged();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    /// Eine Zeile der Tabelle.
    struct Row
    {
        QLabel* role = nullptr;
        SoundSelection* sound = nullptr;
        QSlider* loudness = nullptr;
        QSlider* pan = nullptr;
        QToolButton* play = nullptr;
    };
    void setupUI();
    void buildList();
    /// Titel, Hinweis, Tabelle, Knoepfe aus `m_kit`.
    void showAll();
    void showTable();
    void showButtons();
    /// Eine Aenderung am offenen Kit: merken fuer Undo, ausfuehren, zeigen.
    bool change(const std::function<void(DrumKit&)>& tu);
    bool changeRow(int row, const std::function<void(KitSound&)>& tu);
    void soundSelected(int row, const QString& choice);
    void askForSampleFile(int row);
    void computeUsers();
    /// Vor dem Wechsel: ungesicherte Aenderungen speichern, verwerfen oder bleiben? false = bleiben.
    bool mayLeave();
    void askAndRename();
    void askAndDelete();
    /// Das Menue von Add role: beim Aufklappen gefuellt, mit den Rollen aus `freieRollen`.
    void fillRoleMenu(QMenu* menu);
    /// Eine Rolle als Schlag einer Spur.
    [[nodiscard]] static Track asTrack(const KitSound& sound);

    DrumKit m_kit;
    DrumKit m_template;  ///< wie geoeffnet oder zuletzt gespeichert
    std::vector<DrumKit> m_undoStack;
    std::vector<DrumKit> m_before;
    QStringList m_kitSounds;
    Loop m_open;
    bool m_hasOpen = false;
    QString m_userText;
    std::vector<Row> m_rows;
    QPointer<InstrumentPalette> m_palette;
    int m_paletteRow = -1;

    QToolButton* m_undo = nullptr;
    QToolButton* m_redo = nullptr;
    QTreeWidget* m_list = nullptr;
    QPushButton* m_duplicate = nullptr;
    QPushButton* m_rename = nullptr;
    QPushButton* m_delete = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_hint = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_newRole = nullptr;
    QPushButton* m_removeRole = nullptr;
    QPushButton* m_all = nullptr;
    QLabel* m_users = nullptr;
    QPushButton* m_close = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_publish = nullptr;
};

}  // namespace lumi::loop
