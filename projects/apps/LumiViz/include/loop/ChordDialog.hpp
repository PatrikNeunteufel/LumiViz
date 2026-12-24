/**
 * @file AkkordDialog.hpp
 * @brief Loop: der Dialog *Edit chord* — ein eigenes Griffbild zeichnen oder ein
 *        vorhandenes bearbeiten (docs/audio/Saiten_Konzept.md S-T11 a I–P; Stufe 26e-3, S138)
 *
 * **I** die Stimmung steht fest (bei *New* die des Instruments, bei *Edit* die des
 * Griffbilds); **J** *First fret* ‹ ›; **K** *Title*, *Root*, *Type*, *Description*;
 * **L** die Toene und ein Vorschlag *sounds like: …* mit **Use name**; **M** die vier
 * Symbole zum Anhoeren (S-T9 a, dieselbe Spielart wie im Fenster); **N** Klick auf einen
 * Bund setzt oder nimmt den Punkt, Klick ueber dem Sattel ○ / ×, Rechtsklick auf einen
 * Punkt waehlt den Finger, einen Punkt ueber Saiten ziehen setzt ein Barre (die Regeln in
 * `Akkord.hpp`, `schaltePunkt` …); **O** Ctrl+Z / Ctrl+Y im Dialog; **P** *Cancel*,
 * *Save* — ein eigenes ersetzt sich, sonst entsteht ein neues `user:<name>`.
 *
 * Gezeigt wird ueber `lumi::ui::fuehreDialogAus` (Tests fangen ihn ab).
 */
#pragma once

#include "loop/Chord.hpp"
#include "loop/ChordDiagramImage.hpp"

#include <QDialog>

#include <optional>
#include <vector>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace lumi::loop
{

/// Das Griffbrett zum Setzen (N): meldet Klicks, Rechtsklicks und gezogene Barres.
class ChordDiagramInput : public ChordDiagramField
{
    Q_OBJECT

public:
    explicit ChordDiagramInput(QWidget* parent = nullptr);
    [[nodiscard]] QSize sizeHint() const override { return {220, 260}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {180, 210}; }
    /// Das Feld unter der Maus (gestrichelt); nichts = keins.
    [[nodiscard]] const std::optional<ChordDiagramPlacement::Match>& cursorHit() const { return m_cursor; }

Q_SIGNALS:
    void fretClicked(int stringIndex, int fret);
    void topClicked(int stringIndex);
    void fingerRequested(int stringIndex, QPoint global);
    void barreDragged(int from, int to, int fret);
    /// Ein Voicing (S-T14 a H): eine Taste der Klaviatur.
    void toneClicked(int pitch);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    std::optional<ChordDiagramPlacement::Match> m_cursor;
    std::optional<ChordDiagramPlacement::Match> m_press;  ///< wo die linke Taste gedrueckt wurde
    std::optional<int> m_cursorTone;  ///< Voicing: die Taste unter der Maus
    std::optional<int> m_pressTone;
};

class ChordDialog : public QDialog
{
    Q_OBJECT

public:
    /// `vorlage`: was bearbeitet wird — ein eigenes (`user:<name>`) ersetzt sich beim
    /// Speichern, alles andere wird ein neues eigenes. `saiten`, `strum`,
    /// `schritteJeSchlag` und `spielart` fuer das Anhoeren (M).
    /// Ein Voicing (S-T14 a H) zeigt eine Klaviatur; `tiefster` ist sein tiefster Ton
    /// (bei einem leeren die Oktave, in der die Klaviatur beginnt).
    ChordDialog(const Chord& chordTemplate, const StringSet& strings, const Strum& strum, int stepsPerBeat,
                 ChordPlayingStyle playingStyle, QWidget* parent = nullptr, int lowest = 48);

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    [[nodiscard]] const Chord& chord() const { return m_chord; }
    void clickFret(int stringIndex, int fret);
    void clickTop(int stringIndex);
    void selectFinger(int stringIndex, int finger);
    void dragBarre(int from, int to, int fret);
    /// H bei einem Voicing: einen Ton setzen oder nehmen.
    void clickTone(int pitch);
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// Bei einem Voicing: ab welchem Ton (einem C) die Klaviatur drei Oktaven zeigt.
    void setKeyboardFrom(int tone);
    [[nodiscard]] int keyboardFrom() const { return m_keyboardFrom; }
    [[nodiscard]] bool isVoicing() const { return !m_chord.isChordDiagram(); }
    /// J: der erste gezeigte Bund (1 … `kBuendeMax`).
    void setFirstFret(int fret);
    [[nodiscard]] int firstFret() const { return m_first; }
    /// O: einen Schritt zurueck oder wieder vor. false = es gibt keinen.
    bool undo();
    bool redo();
    void setTitle(const QString& title);
    void setRootNote(int rootNote);
    void setKind(const QString& art);
    void setDescription(const QString& text);
    /// L: wie die gesetzten Toene klingen; nichts = kein Vorschlag.
    [[nodiscard]] std::optional<ChordName> suggestion() const;
    /// **Use name**: Grundton, Art und Titel aus dem Vorschlag. false = keiner.
    bool applySuggestion();
    bool audition();
    void setPlayingStyle(ChordPlayingStyle art, bool withAudition = false);
    /// P: speichern — false (mit Hinweis im Dialog), wenn keine Saite spielt oder die
    /// Datei nicht zu schreiben ist; sonst schliesst der Dialog angenommen.
    bool save();
    /// Was gespeichert wurde: `user:<name>`; leer = nichts.
    [[nodiscard]] const QString& saved() const { return m_saved; }
    [[nodiscard]] QString hint() const;
    [[nodiscard]] ChordDiagramInput* input() const { return m_input; }
    /// So viele Buende zeigt das Griffbrett (von Claude gesetzt).
    static constexpr int kFretsInDialog = 5;

Q_SIGNALS:
    void previewRequested(const lumi::loop::Pattern& notes);
    /// Die Spielart ist im Dialog gewechselt — das Fenster merkt sie (S-T10 a).
    void playingStyleSelected(lumi::loop::ChordPlayingStyle art);

private:
    /// Eine Aenderung am Griffbild: den Stand vorher fuer Ctrl+Z merken.
    void change(const Chord& fresh, int lowest);
    void showState();
    void askFinger(int stringIndex, QPoint global);

    Chord m_chord;
    QString m_ownName;  ///< ein eigenes, das sich ersetzt; leer = ein neues
    StringSet m_strings;
    Strum m_strum;
    int m_perBeat = 4;
    ChordPlayingStyle m_playingStyle = ChordPlayingStyle::Ab;
    int m_first = 1;
    int m_lowest = 48;     ///< Voicing
    int m_keyboardFrom = 36;  ///< Voicing: der erste Ton der Klaviatur
    std::vector<std::pair<Chord, int>> m_undoStack;  ///< je Schritt das Griffbild und der tiefste Ton
    std::vector<std::pair<Chord, int>> m_before;
    QString m_saved;

    ChordDiagramInput* m_input = nullptr;
    QLabel* m_tuning = nullptr;
    QLabel* m_firstText = nullptr;
    QLabel* m_firstName = nullptr;
    QPushButton* m_play = nullptr;
    QLineEdit* m_title = nullptr;
    QComboBox* m_rootNote = nullptr;
    QComboBox* m_art = nullptr;
    QLineEdit* m_description = nullptr;
    QLabel* m_tones = nullptr;
    QLabel* m_suggestion = nullptr;
    QPushButton* m_takeName = nullptr;
    QButtonGroup* m_playingStyles = nullptr;
    QLabel* m_hint = nullptr;
};

}  // namespace lumi::loop
