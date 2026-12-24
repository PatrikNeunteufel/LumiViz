/**
 * @file ClipEffektFenster.hpp
 * @brief Loop: das Fenster „Clip effects" — der Weg des Tons der markierten
 *        Clips als Reihe von Bausteinen: Filter, Distortion, Echo, Reverb
 *        (docs/audio/Loop_Konzept.md §4g, Stufe 12d; §4j, Stufe 16d —
 *        Entscheide Patrik S117: K3 a, K4 a; S118: K5 a)
 *
 * Ein Werkzeugfenster ueber dem Loop-Panel, geoeffnet ueber **Effects...** im
 * Menue eines Clips. Es folgt den Marken im Loop-Panel, solange es offen ist.
 *
 * **Die Zeile Signal path** (`SignalWeg`): fest **Clip**, dann die Bausteine
 * der Reihe, der Knopf **+ Add**, fest **Out**. Ein Klick auf einen Baustein
 * zeigt darunter seinen Haken (an oder uebersprungen) und seine Regler;
 * **← Move**, **Move →** und Ziehen ordnen um, **Remove** entfernt.
 *
 * **Mehrere Clips (K5 a):** haben alle dieselbe Folge von Bausteinen, zeigt
 * das Fenster sie gemeinsam — wo Werte abweichen, steht „mixed", und wer
 * einen Regler bewegt, setzt den Wert fuer alle. Sonst zeigt die Zeile die
 * Reihe EINES Clips, waehlbar unter **Showing**; Regler, Add, Move und Remove
 * gelten fuer alle markierten Clips mit derselben Folge. Ein Hinweis nennt,
 * wie viele das sind und welche bleiben, wie sie sind. **Use this path for
 * all** setzt die gezeigte Reihe mit ihren Werten auf alle markierten Clips.
 * Copy, Paste und Reset gelten immer fuer alle.
 *
 * Das Fenster aendert den Loop nicht selbst: es meldet die neue Fassung mit
 * `bearbeitet`, das Panel fuehrt sie ueber Undo aus und zeigt sie zurueck.
 * Ein Schieber meldet beim Loslassen.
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

    /// Diese Clips dieses Loops zeigen. Ohne Clip ist das Fenster gesperrt
    /// und sagt, was zu tun ist. Andere Clips als bisher: die Zeile zeigt den
    /// ersten, gewaehlt ist sein erster Baustein.
    void showState(const Loop& loop, const std::vector<ClipPlace>& places);
    /// Der Haken **Effects on** (E1 a, S124): der Schalter aller markierten
    /// Clips; verschieden = halb. false = nichts geaendert.
    bool setEffectsOn(bool an);
    /// Der Haken: Qt::Checked, Qt::Unchecked oder Qt::PartiallyChecked.
    [[nodiscard]] Qt::CheckState effectsOnState() const;
    [[nodiscard]] const std::vector<ClipPlace>& places() const { return m_places; }
    /// Die Spitze der Summe, solange der Loop spielt; kleiner als 0 = kein Wert.
    void setPeak(double peak);

    // --- die Zeile Signal path (Stufe 16d) -----------------------------------
    /// Was in der Zeile gewaehlt ist: der feste Kasten Clip, der feste Kasten
    /// Out oder der Platz eines Bausteins in der gezeigten Reihe (ab 0).
    static constexpr int kPositionClip = -1;
    static constexpr int kPositionOut = -2;
    [[nodiscard]] int position() const { return m_position; }
    void selectPosition(int position);
    /// **Showing:** der Clip, dessen Reihe die Zeile zeigt — sein Platz unter
    /// den markierten (`orte()`).
    [[nodiscard]] int showing() const { return m_showing; }
    void showClip(int slot);
    /// Die gezeigte Reihe; leer ohne Clip.
    [[nodiscard]] ClipEffects shownChain() const;
    /// Die Plaetze (in `orte()`) der markierten Clips mit derselben Folge von
    /// Bausteinen wie der gezeigte — fuer sie gelten Regler, Add, Move, Remove.
    [[nodiscard]] std::vector<int> same() const;
    /// **+ Add:** ein neuer Baustein hinter dem gewaehlten (bei Clip vorn, bei
    /// Out hinten), eingeschaltet; er ist danach gewaehlt. false = die Reihe
    /// traegt schon `kBausteineMax`, oder kein Clip ist gezeigt.
    bool newEffectBlock(const ClipEffectBlock& effectBlock);
    /// **← Move / Move →:** den gewaehlten Baustein einen Platz nach vorn (-1)
    /// oder hinten (+1).
    bool shiftEffectBlock(int direction);
    /// Ziehen: den Baustein vom Platz `von` an den Platz `nach` der Reihe.
    bool moveEffectBlock(int from, int to);
    /// **Remove:** den gewaehlten Baustein entfernen.
    bool removeEffectBlock();
    /// **Use this path for all:** die gezeigte Reihe mit ihren Werten auf alle
    /// markierten Clips setzen. false = sie haben sie schon.
    bool match();
    /// Die Zeile selbst (fuer Tests).
    [[nodiscard]] SignalPath* signalPath() const { return m_path; }

    // --- was die Knoepfe ausloesen (auch fuer Tests) -------------------------
    /// Die Effekte des gezeigten Clips merken.
    bool copy();
    /// Die gemerkten Effekte auf alle markierten Clips setzen.
    bool paste();
    /// Alle Effekte der markierten Clips entfernen.
    bool reset();

Q_SIGNALS:
    void edited(const lumi::loop::Loop& fresh, const QString& was);

private:
    /// Ein Schieber mit seiner Anzeige: was er liest und was er setzt.
    struct Control
    {
        QSlider* slider = nullptr;
        QLabel* display = nullptr;
        double factor = 100.0;  ///< Schieberwert = Wert mal Faktor
        std::function<double(const ClipEffects&)> read;
        std::function<void(ClipEffects&, double)> set;
        std::function<QString(double)> text;
    };

    void setupUI();
    void newControl(QVBoxLayout* group, const QString& name, const QString& id, int from, int to, double factor,
                     std::function<double(const ClipEffects&)> read, std::function<void(ClipEffects&, double)> set,
                     std::function<QString(double)> text);
    /// Ein Regler fuer ein Feld des gewaehlten Bausteins dieser Art.
    template <class Art>
    void controlFor(QVBoxLayout* group, const QString& name, const QString& id, int from, int to, double factor,
                    double Art::* field, std::function<QString(double)> text);
    /// Der gewaehlte Baustein dieser Reihe, wenn er von dieser Art ist; sonst nullptr.
    template <class Art>
    [[nodiscard]] const Art* effectBlock(const ClipEffects& e) const
    {
        if (m_position < 0 || m_position >= static_cast<int>(e.series.size())) return nullptr;
        return std::get_if<Art>(&e.series[static_cast<std::size_t>(m_position)]);
    }
    template <class Art>
    [[nodiscard]] Art* effectBlock(ClipEffects& e) const
    {
        if (m_position < 0 || m_position >= static_cast<int>(e.series.size())) return nullptr;
        return std::get_if<Art>(&e.series[static_cast<std::size_t>(m_position)]);
    }
    /// Die Effekte eines markierten Clips; nullptr = den Clip gibt es nicht.
    [[nodiscard]] const ClipEffects* effectsOf(const Loop& loop, int slot) const;
    /// Die Effekte der Clips mit derselben Folge wie der gezeigte.
    [[nodiscard]] std::vector<ClipEffects> sameEffects() const;
    /// Dieselbe Aenderung an allen Clips mit derselben Folge (`gleiche`);
    /// gemeldet wird nur, wenn sich etwas aendert.
    bool change(const std::function<void(ClipEffects&)>& was);
    /// Dieselbe Aenderung an allen markierten Clips.
    bool changeAll(const std::function<void(ClipEffects&)>& was);
    bool notify(const Loop& fresh);
    void fill();
    void showAddMenu(QPoint bottom);
    [[nodiscard]] QString clipName(int slot) const;

    Loop m_loop;
    std::vector<ClipPlace> m_places;
    std::optional<ClipEffects> m_remembered;
    bool m_filling = false;  ///< die Regler werden gerade gesetzt: nichts melden
    int m_showing = 0;                 ///< Showing: der Platz in `m_orte`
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
    QCheckBox* m_an = nullptr;       ///< der Haken des gewaehlten Bausteins, mit seinem Namen
    QCheckBox* m_allOn = nullptr;   ///< „Effects on": der Schalter der Clips (E1 a)
    QPushButton* m_moveEffectBlockLeft = nullptr;
    QPushButton* m_moveEffectBlockRight = nullptr;
    QPushButton* m_removeEffectBlock = nullptr;
    QStackedWidget* m_pages = nullptr;  ///< je Art eine Seite Regler; die erste sagt, was zu tun ist
    QLabel* m_emptyText = nullptr;
    QComboBox* m_filterArt = nullptr;
    QComboBox* m_time = nullptr;
    QLabel* m_timeMs = nullptr;
    /// Sidechain (Stufe 15l): der Kanal (Daten = Kennung, 0 = None) und ob er ein Signal gibt
    QComboBox* m_controlChannel = nullptr;
    QLabel* m_controlHint = nullptr;
    QPushButton* m_copyButton = nullptr;
    QPushButton* m_pasteButton = nullptr;
    QPushButton* m_resetButton = nullptr;
    double m_peakValue = -1.0;
    std::vector<Control> m_controls;
};

}  // namespace lumi::loop
