/**
 * @file InstrumentPalette.hpp
 * @brief Loop: das Fenster „Instruments" — ein Instrument suchen, anhoeren und
 *        ins Muster setzen (docs/audio/Loop_Konzept.md §4h, Stufe 14c;
 *        Entscheid P1 a, Skizze gebilligt, Patrik S114)
 *
 * Ersetzt die Dropdown-Liste im Instrument-Editor: neunundvierzig Instrumente
 * in einer flachen Liste liessen sich weder suchen noch nach Genre sichten.
 * Vorbild ist das Palettenfenster der Effektkette (`EffectPaletteWindow`).
 *
 * Das Fenster ist nicht modal und bleibt offen. Oben **Search** und **Genre**,
 * darunter „For pattern: <Muster>". Der Baum: **★ Favorites**, **Recently used**,
 * die acht Arten mit ihrer Zahl, **My files** (die eigenen aus dem
 * Benutzerordner, `user:<name>`). Unten Titel, Art und Genres, ein Satz
 * Beschreibung, **Preview note**, **Play**, **★** (Favorit) und **Use**.
 *
 *  - ein Klick spielt einen Ton (`tonVerlangt`);
 *  - Doppelklick, Enter oder **Use** setzt das Instrument ins Muster
 *    (`verwenden`) — das Setzen selbst macht der Instrument-Editor.
 *
 * Favoriten und „Recently used" merkt die App (`instrumentPalette/…`), als
 * Namen, wie ein Muster sie nennt — sie gelten auch auf einem anderen Rechner.
 *
 * Die Abweichung der eigenen Instrumente vom Bezug (27f) misst ein eigener
 * Thread (Entscheid Patrik IP1 a, S149): das Fenster oeffnet sofort, die zweite
 * Spalte fuellt sich, sobald die Werte da sind; gemerkt wird jeder Wert
 * (`abstandZumBezugGemerkt`). Der Destruktor bricht die Messung ab und wartet
 * auf den Thread (hoechstens ein Instrument).
 *
 * Dieselbe Spalte traegt vor der Abweichung die Marke **Deluxe** (UF16 a, Stufe
 * 31h-2, `loop/Deluxe.hpp`): das Instrument rechnet viel. Sie steht auch unten
 * hinter Art und Genres; der Tooltip sagt, was gerechnet wird, und die Suche
 * findet sie.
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

    /// Wie weit ein eigenes Instrument vom Bezug abweicht (Stufe 27f, LL14 a), in dB;
    /// leer = es weicht nicht mehr als `kBezugToleranzDb` ab, ist nicht zu messen, kein
    /// eigenes — oder noch nicht gemessen (`misstNoch`).
    [[nodiscard]] std::optional<double> distanceOf(const QString& soundRef) const;
    /// Ob der Thread noch Abweichungen misst (IP1 a).
    [[nodiscard]] bool isStillMeasuring() const { return m_measurement != nullptr; }
    /// Warten, bis die Messung fertig ist, und ihre Werte zeigen (fuer Tests).
    void waitForDistances();

    /// Fuer welches Muster das Fenster gerade waehlt; leer = es ist kein
    /// Instrument-Muster offen, **Use** ist dann aus. Waehlt das Fenster fuer
    /// eine Spur eines Drum-Musters (Stufe 11c), nennt `spur` sie: die Zeile
    /// heisst dann „For track: <Spur> (<Muster>)".
    void setTarget(const QString& pattern, const QString& lane = {});
    [[nodiscard]] const QString& target() const { return m_target; }
    /// Die Instrumente neu lesen — die eigenen aendern sich, waehrend das
    /// Programm laeuft (Save im Creator, ein Import). Auch Favoriten und
    /// „Recently used" kommen neu aus den Einstellungen. Was an Abweichungen
    /// nicht gemerkt ist, misst danach der Thread.
    void reread();
    /// Oeffnen bzw. nach vorn holen, die Schreibmarke in der Suche.
    void showInFront();

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    void setSearch(const QString& text);
    /// Leer = „All".
    void setGenre(const QString& genre);
    /// Ein Instrument waehlen, ohne es anzuspielen. false = es steht nicht im
    /// Fenster (oder ist gerade weggefiltert).
    bool select(const QString& soundRef);
    /// Das Fenster auf eine Art stellen (Entscheid K3 a: aus einer Drum-Spur
    /// geoeffnet steht es auf „Drums"): ihr Kopf ist aufgeklappt und steht
    /// oben im Baum; die anderen Arten bleiben, wo sie sind. false = unter
    /// dieser Art steht gerade nichts (der Kopf fehlt dann).
    bool showKind(const QString& art);
    /// Das gewaehlte Instrument, wie ein Muster es nennt; leer = keins.
    [[nodiscard]] QString selected() const;
    /// Die Tonhoehe, mit der angespielt wird.
    [[nodiscard]] int previewPitch() const;
    void setPreviewPitch(int height);
    /// Das gewaehlte anspielen. false = keins gewaehlt.
    bool audition();
    /// Das gewaehlte ins Muster setzen und unter „Recently used" merken.
    /// false = keins gewaehlt oder kein Muster offen.
    bool useSelected();
    void setFavorite(bool an);
    [[nodiscard]] bool isFavorite(const QString& soundRef) const;
    /// Das gewaehlte eigene Instrument loeschen (ohne Rueckfrage — die stellt
    /// das Menue). false = es ist kein eigenes.
    bool deleteSelected();
    /// Ctrl+Z bzw. Ctrl+Y im Fenster (Entscheid Z1 a, Patrik S115): den
    /// letzten Schritt am Loop zuruecknehmen bzw. wiederherstellen. Das Fenster
    /// bittet nur (`rueckgaengigVerlangt`) — Undo selbst fuehrt das Panel aus.
    /// In der Suche gehoeren die Tasten weiter dem getippten Text.
    void undo();
    void redo();

    /// Was der Baum gerade zeigt, von oben nach unten: je Zeile die Nennung;
    /// die Koepfe als `[Favorites]`, `[Keys]`, … Was der Filter verbirgt, fehlt.
    [[nodiscard]] QStringList rows() const;
    /// Die Instrumente unter einem Kopf, wie sie gerade zu sehen sind.
    [[nodiscard]] QStringList below(const QString& header) const;
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    [[nodiscard]] QStringList mostRecent() const { return m_mostRecent; }

    /// Die Tonhoehe, mit der ein Instrument dieser Art zuerst angespielt wird:
    /// ein Bass tief (C2), alles andere C4.
    [[nodiscard]] static int pitchForKind(const QString& art);
    /// So viele stehen hoechstens unter „Recently used".
    static constexpr int kMostRecentMax = 8;

Q_SIGNALS:
    /// Dieses Instrument ins Muster setzen.
    void useRequested(const QString& soundRef);
    /// Einen Ton dieses Instruments anspielen.
    void toneRequested(const QString& soundRef, int height);
    /// Den letzten Schritt am Loop zuruecknehmen (false) oder wiederherstellen (true).
    void undoRequested(bool repeat);

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    /// Die Messung der Abweichungen auf ihrem Thread (IP1 a). Der Thread schreibt
    /// `ergebnis` und setzt danach `fertig`; gelesen wird erst nach `fertig`.
    struct Measurement
    {
        std::thread thread;
        std::atomic<bool> cancel{false};
        std::atomic<bool> done{false};
        std::vector<std::pair<QString, std::optional<double>>> result;  ///< Nennung -> Abstand
    };

    /// Lesen; mit `messen` startet danach die Messung, was nicht gemerkt ist.
    void read(bool measure);
    void startMeasurement(std::vector<Instrument> open);
    /// Abbrechen und auf den Thread warten (hoechstens ein Instrument).
    void finishMeasurement();
    /// Den fertigen Thread einsammeln und seine Werte zeigen.
    void applyMeasurement();
    void rememberDistance(const QString& soundRef, const std::optional<double>& distance);
    /// Die zweite Spalte: *Deluxe* und die Abweichung.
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
    std::vector<Instrument> m_all;  ///< mitgelieferte, dann eigene
    /// Eigene, die mehr als `kBezugToleranzDb` vom Bezug abweichen (27f): Nennung -> dB.
    std::map<QString, double> m_distances;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = es wird nicht gemessen
    QTimer* m_measurementTimer = nullptr;        ///< sieht nach, ob die Messung fertig ist
    QStringList m_favorites;         ///< Nennungen
    QStringList m_mostRecent;           ///< juengstes zuerst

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
