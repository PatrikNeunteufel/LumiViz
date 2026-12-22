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
    [[nodiscard]] std::optional<double> abstandVon(const QString& nennung) const;
    /// Ob der Thread noch Abweichungen misst (IP1 a).
    [[nodiscard]] bool misstNoch() const { return m_messung != nullptr; }
    /// Warten, bis die Messung fertig ist, und ihre Werte zeigen (fuer Tests).
    void warteAufAbstaende();

    /// Fuer welches Muster das Fenster gerade waehlt; leer = es ist kein
    /// Instrument-Muster offen, **Use** ist dann aus. Waehlt das Fenster fuer
    /// eine Spur eines Drum-Musters (Stufe 11c), nennt `spur` sie: die Zeile
    /// heisst dann „For track: <Spur> (<Muster>)".
    void setzeZiel(const QString& muster, const QString& spur = {});
    [[nodiscard]] const QString& ziel() const { return m_ziel; }
    /// Die Instrumente neu lesen — die eigenen aendern sich, waehrend das
    /// Programm laeuft (Save im Creator, ein Import). Auch Favoriten und
    /// „Recently used" kommen neu aus den Einstellungen. Was an Abweichungen
    /// nicht gemerkt ist, misst danach der Thread.
    void liesNeu();
    /// Oeffnen bzw. nach vorn holen, die Schreibmarke in der Suche.
    void zeigeVorn();

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    void setzeSuche(const QString& text);
    /// Leer = „All".
    void setzeGenre(const QString& genre);
    /// Ein Instrument waehlen, ohne es anzuspielen. false = es steht nicht im
    /// Fenster (oder ist gerade weggefiltert).
    bool waehle(const QString& nennung);
    /// Das Fenster auf eine Art stellen (Entscheid K3 a: aus einer Drum-Spur
    /// geoeffnet steht es auf „Drums"): ihr Kopf ist aufgeklappt und steht
    /// oben im Baum; die anderen Arten bleiben, wo sie sind. false = unter
    /// dieser Art steht gerade nichts (der Kopf fehlt dann).
    bool zeigeArt(const QString& art);
    /// Das gewaehlte Instrument, wie ein Muster es nennt; leer = keins.
    [[nodiscard]] QString gewaehlt() const;
    /// Die Tonhoehe, mit der angespielt wird.
    [[nodiscard]] int vorhoerHoehe() const;
    void setzeVorhoerHoehe(int hoehe);
    /// Das gewaehlte anspielen. false = keins gewaehlt.
    bool spieleAn();
    /// Das gewaehlte ins Muster setzen und unter „Recently used" merken.
    /// false = keins gewaehlt oder kein Muster offen.
    bool verwende();
    void setzeFavorit(bool an);
    [[nodiscard]] bool istFavorit(const QString& nennung) const;
    /// Das gewaehlte eigene Instrument loeschen (ohne Rueckfrage — die stellt
    /// das Menue). false = es ist kein eigenes.
    bool loescheGewaehltes();
    /// Ctrl+Z bzw. Ctrl+Y im Fenster (Entscheid Z1 a, Patrik S115): den
    /// letzten Schritt am Loop zuruecknehmen bzw. wiederherstellen. Das Fenster
    /// bittet nur (`rueckgaengigVerlangt`) — Undo selbst fuehrt das Panel aus.
    /// In der Suche gehoeren die Tasten weiter dem getippten Text.
    void nimmZurueck();
    void stelleWiederHer();

    /// Was der Baum gerade zeigt, von oben nach unten: je Zeile die Nennung;
    /// die Koepfe als `[Favorites]`, `[Keys]`, … Was der Filter verbirgt, fehlt.
    [[nodiscard]] QStringList zeilen() const;
    /// Die Instrumente unter einem Kopf, wie sie gerade zu sehen sind.
    [[nodiscard]] QStringList unter(const QString& kopf) const;
    [[nodiscard]] QStringList favoriten() const { return m_favoriten; }
    [[nodiscard]] QStringList zuletzt() const { return m_zuletzt; }

    /// Die Tonhoehe, mit der ein Instrument dieser Art zuerst angespielt wird:
    /// ein Bass tief (C2), alles andere C4.
    [[nodiscard]] static int hoeheFuerArt(const QString& art);
    /// So viele stehen hoechstens unter „Recently used".
    static constexpr int kZuletztMax = 8;

Q_SIGNALS:
    /// Dieses Instrument ins Muster setzen.
    void verwenden(const QString& nennung);
    /// Einen Ton dieses Instruments anspielen.
    void tonVerlangt(const QString& nennung, int hoehe);
    /// Den letzten Schritt am Loop zuruecknehmen (false) oder wiederherstellen (true).
    void rueckgaengigVerlangt(bool wiederholen);

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* objekt, QEvent* ereignis) override;

private:
    /// Die Messung der Abweichungen auf ihrem Thread (IP1 a). Der Thread schreibt
    /// `ergebnis` und setzt danach `fertig`; gelesen wird erst nach `fertig`.
    struct Messung
    {
        std::thread faden;
        std::atomic<bool> abbruch{false};
        std::atomic<bool> fertig{false};
        std::vector<std::pair<QString, std::optional<double>>> ergebnis;  ///< Nennung -> Abstand
    };

    /// Lesen; mit `messen` startet danach die Messung, was nicht gemerkt ist.
    void lies(bool messen);
    void starteMessung(std::vector<Instrument> offen);
    /// Abbrechen und auf den Thread warten (hoechstens ein Instrument).
    void beendeMessung();
    /// Den fertigen Thread einsammeln und seine Werte zeigen.
    void uebernimmMessung();
    void merkeAbstand(const QString& nennung, const std::optional<double>& abstand);
    /// Die zweite Spalte: *Deluxe* und die Abweichung.
    void zeigeAbstand(QTreeWidgetItem* eintrag, const QString& nennung);
    void zeigeAbstaende();
    void baueBaum();
    void filtere();
    void zeigeDetail();
    void zeigeMenue(QPoint ort);
    [[nodiscard]] const Instrument* finde(const QString& nennung) const;
    [[nodiscard]] bool passt(const Instrument& instrument) const;
    QTreeWidgetItem* blatt(QTreeWidgetItem* kopf, const Instrument& instrument);
    void merke() const;

    QString m_ziel;
    std::vector<Instrument> m_alle;  ///< mitgelieferte, dann eigene
    /// Eigene, die mehr als `kBezugToleranzDb` vom Bezug abweichen (27f): Nennung -> dB.
    std::map<QString, double> m_abstaende;
    std::unique_ptr<Messung> m_messung;  ///< nullptr = es wird nicht gemessen
    QTimer* m_messTakt = nullptr;        ///< sieht nach, ob die Messung fertig ist
    QStringList m_favoriten;         ///< Nennungen
    QStringList m_zuletzt;           ///< juengstes zuerst

    QLineEdit* m_suche = nullptr;
    QComboBox* m_genre = nullptr;
    QLabel* m_zielZeile = nullptr;
    QTreeWidget* m_baum = nullptr;
    QLabel* m_titel = nullptr;
    QLabel* m_satz = nullptr;
    QComboBox* m_hoehe = nullptr;
    QPushButton* m_play = nullptr;
    QToolButton* m_favorit = nullptr;
    QPushButton* m_use = nullptr;
};

}  // namespace lumi::loop
