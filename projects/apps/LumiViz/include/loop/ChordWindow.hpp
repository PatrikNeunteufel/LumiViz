/**
 * @file AkkordFenster.hpp
 * @brief Loop: das Fenster *Chords* — Griffbilder suchen, anhoeren und ins Muster
 *        setzen (docs/audio/Saiten_Konzept.md S-T2 a, S-T8 a bis S-T10 a, S-T12 b;
 *        Stufe 26e-2, S138)
 *
 * Nicht modal, wie das Fenster *Instruments*. **A** oben *For:* — Instrument, Muster,
 * Stimmung und Capo; gezeigt wird, was nach `passtZu` dazu passt. **B** *Search* und
 * *Type*. **C** links der Baum der Ordner: ★ *Favorites*, *Recently used*, die zwoelf
 * Grundtoene mit ihren Arten, *Your chords*. **D** rechts die Galerie: ein kleines
 * Griffbild je Lage unter Koepfen nach Art; ein Klick waehlt und spielt an, ein
 * Doppelklick setzt an die Einfuegemarke, ein Bild auf Tab-Linien oder Piano-Roll
 * ziehen setzt dort. **E** unten das gewaehlte gross, mit Lage, Toenen, *computed*
 * (S-T4 a) und *unusual* (S-T12 b); **F** *Move −1 / +1 fret*; **G** vier Symbole
 * zum Anhoeren (S-T9 a — die gewaehlte Spielart bleibt und wird gemerkt, S-T10 a),
 * ★ und **Use**.
 *
 * Das Fenster setzt selbst nichts: **Use** meldet `verwenden`, das Anhoeren
 * `vorhoerenVerlangt` — der Instrument-Editor fuehrt beides aus.
 * Favoriten, *Recently used*, die Spielart und die Lage des Fensters merkt die App
 * (`chordWindow/…`); die Spielart nicht in der Test-Exe (`setzeSpielartMerken`).
 */
#pragma once

#include "loop/Chord.hpp"

#include <QStringList>
#include <QWidget>

#include <optional>
#include <vector>

class QButtonGroup;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class QTreeWidget;

namespace lumi::loop
{

class ChordDiagramField;

/// G (S-T9 a) und M (S-T11 a): die vier Symbole zum Anhoeren ↓ ↑ ↓↑ = in `reihe`,
/// je ein Knopf mit der Spielart als id der Gruppe; Namen `chordPlayDown`, `chordPlayUp`,
/// `chordPlayDownUp`, `chordPlayTogether`.
QButtonGroup* buildPlayingStyleButtons(QWidget* parent, QHBoxLayout* series);

/// Die Galerie (D): kleine Griffbilder in Reihen, unter Koepfen.
class ChordGallery : public QWidget
{
    Q_OBJECT

public:
    struct Group
    {
        QString title;
        std::vector<Chord> chords;
    };
    explicit ChordGallery(QWidget* parent = nullptr);
    void setGroups(std::vector<Group> groups);
    [[nodiscard]] const std::vector<Group>& groups() const { return m_groups; }
    void setSelected(const QString& ref);
    [[nodiscard]] const QString& selected() const { return m_selected; }
    /// Voicings (S-T14 a D): ab welcher Oktave ihr tiefster Ton gezeichnet wird.
    void setOctaveStart(int tone) { m_octave = tone; update(); }
    /// Die Zelle eines Akkords (fuer Tests und das Rollen); leer = nicht zu sehen.
    [[nodiscard]] QRect cell(const QString& ref) const;
    /// Der Akkord unter dem Punkt; leer = keiner.
    [[nodiscard]] QString refAt(QPoint place) const;

    static constexpr int kImageWidth = 62;
    static constexpr int kImageHeight = 72;
    static constexpr int kCellWidth = 78;
    static constexpr int kCellHeight = kImageHeight + 32;  ///< mit zwei Zeilen Schrift
    static constexpr int kHeaderHeight = 24;
    static constexpr int kBorder = 6;

Q_SIGNALS:
    void clicked(const QString& ref);
    void activated(const QString& ref);
    /// Die Maus zieht ein Bild (D: auf Tab-Linien oder Piano-Roll).
    void dragRequested(const QString& ref);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    struct Slot
    {
        QRect rectangle;
        int group = -1;
        int chord = -1;  ///< −1 = der Kopf
    };
    void arrange();
    [[nodiscard]] const Chord* chordOf(const QString& ref) const;

    std::vector<Group> m_groups;
    std::vector<Slot> m_slots;
    QString m_selected;
    int m_octave = 48;
    QPoint m_press;
    QString m_pressRef;
};

class ChordWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ChordWindow(QWidget* parent = nullptr);

    /// Fuer welches Muster das Fenster waehlt: Name, Titel des Instruments, seine
    /// Saiten (die Stimmung entscheidet, was passt), Strum des Musters (Spread beim
    /// Anhoeren) und die Schritte je Schlag (Down-up). Ohne Muster ist **Use** aus.
    /// Ohne Saiten zeigt es die Voicings (S-T14 a); `oktavBeginn` ist dann die Oktave
    /// ihres tiefsten Tons (48 = C3, ein Bass 36).
    void setTarget(const QString& pattern, const QString& instrumentTitle, const StringSet& strings, const Strum& strum,
                   int stepsPerBeat, int octaveStart = 48);
    /// Zeigt das Fenster Voicings (das Instrument hat keine Saiten)?
    [[nodiscard]] bool showsVoicings() const { return !m_strings.isStringInstrument(); }
    /// Die Akkorde neu lesen (eigene aendern sich), dazu Favoriten und Zuletzt.
    void reread();
    void showInFront();

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    void setSearch(const QString& text);
    /// Leer = *All types*.
    void setKind(const QString& art);
    /// Einen Ordner des Baums waehlen: `favorites`, `recent`, `own`, `root:<0…11>`,
    /// `root:<0…11>:<art>`. false = es gibt ihn gerade nicht.
    bool selectFolder(const QString& folder);
    [[nodiscard]] QString folder() const;
    /// Einen Akkord waehlen, ohne ihn anzuspielen; die Verschiebung beginnt bei 0.
    bool select(const QString& ref);
    [[nodiscard]] QString selected() const;
    /// F: die gewaehlte Lage um `buende` verschieben. false = es geht nicht weiter.
    bool shiftFrets(int frets);
    [[nodiscard]] int shift() const { return m_shift; }
    /// F bei Voicings (S-T14 a): um `oktaven` Oktaven. false = es geht nicht weiter.
    bool shiftOctave(int octaves);
    /// Der tiefste Ton des gewaehlten Voicings.
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// Was mit der Lage zu den Noten gehoert (`akkordNoten`): ein Griffbild ist schon
    /// verschoben (0), ein Voicing traegt seinen tiefsten Ton.
    [[nodiscard]] int reference() const { return showsVoicings() ? m_lowest : 0; }
    /// Die gewaehlte Lage mit ihrer Verschiebung; nichts = keine gewaehlt.
    [[nodiscard]] std::optional<Chord> placement() const;
    /// G: die Spielart; `anspielen` spielt gleich (wie ein Klick auf das Symbol).
    void setPlayingStyle(ChordPlayingStyle art, bool withAudition = false);
    [[nodiscard]] ChordPlayingStyle playingStyle() const { return m_playingStyle; }
    bool audition();
    bool useSelected();
    void setFavorite(bool an);
    [[nodiscard]] bool isFavorite(const QString& ref) const;
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    [[nodiscard]] QStringList mostRecent() const { return m_mostRecent; }
    /// Nach einem Ziehen ins Raster: unter *Recently used* merken.
    void rememberUsed(const QString& ref);
    void undo();
    void redo();

    // --- H (Stufe 26e-3, S-T8 a H, S-T11 a): eigene Griffbilder ------------------
    /// *New...*: der Dialog *Edit chord* mit einem leeren Griffbild dieser Stimmung.
    /// true = gespeichert (es steht dann gewaehlt unter *Your chords*).
    bool fresh();
    /// *Edit...*: die gewaehlte Lage (mit Verschiebung) im Dialog — ein eigenes
    /// ersetzt sich, eine Vorlage wird eine eigene Kopie.
    bool edit();
    /// *Duplicate*: die gewaehlte Lage als eigene Kopie, ohne Dialog (`_2` wie *Keep both*).
    bool duplicate();
    /// *Delete*: das gewaehlte eigene nach Rueckfrage loeschen (`chordDeleteQuestion`,
    /// ueber `fuehreDialogAus`). false = kein eigenes oder abgelehnt.
    bool deleteSelected();

    /// Was die Galerie zeigt, von oben nach unten: die Koepfe als `[C major]`,
    /// dazwischen die Nennungen.
    [[nodiscard]] QStringList galleryRows() const;
    /// Die Ordner des Baums, wie sie zu sehen sind: je Zeile `Text` (eingerueckt mit zwei Leerzeichen).
    [[nodiscard]] QStringList treeRows() const;
    /// Was die Leiste ueber die gewaehlte Lage sagt (E).
    [[nodiscard]] QString detailText() const;
    [[nodiscard]] QString unusualText() const;
    [[nodiscard]] ChordGallery* gallery() const { return m_gallery; }
    [[nodiscard]] ChordDiagramField* field() const { return m_field; }

    /// Die Spielart ueber einen Neustart merken (S-T10 a); die Test-Exe schaltet es ab.
    static void setRememberPlayingStyle(bool an);
    static constexpr int kMostRecentMax = 12;
    /// Was ein gezogenes Bild traegt: `<nennung>\n<bezug>` (Griffbild: die
    /// Verschiebung; Voicing: der tiefste Ton, falls es nicht auf einer Zeile landet).
    static constexpr const char* kMimeType = "application/x-lumiviz-chord";

Q_SIGNALS:
    /// Diese Lage (ein Griffbild schon verschoben) an die Einfuegemarke setzen; `bezug`
    /// wie `akkordNoten` (beim Voicing der tiefste Ton).
    void useRequested(const lumi::loop::Chord& placement, int reference);
    /// Diese Noten mit dem Instrument des Musters anspielen.
    void previewRequested(const lumi::loop::Pattern& notes);
    void undoRequested(bool redo);

protected:
    void hideEvent(QHideEvent* event) override;

private:
    void buildTree();
    void showGallery();
    void showDetail();
    void remember() const;
    void startDrag(const QString& ref);
    /// Den Dialog *Edit chord* fuer `vorlage` zeigen; true = gespeichert und gewaehlt.
    bool openDialog(const Chord& chordTemplate);
    /// Nach Speichern oder Loeschen: neu lesen, den eigenen waehlen.
    void showOwn(const QString& ref);
    [[nodiscard]] const Chord* findChord(const QString& ref) const;
    [[nodiscard]] bool fits(const Chord& chord) const;
    /// Die Akkorde eines Ordners als Gruppen der Galerie.
    [[nodiscard]] std::vector<ChordGallery::Group> groupsOf(const QString& folder) const;

    QString m_pattern;
    StringSet m_strings;
    Strum m_strum;
    int m_perBeat = 4;
    std::vector<Chord> m_all;  ///< was zur Stimmung passt: mitgelieferte, dann eigene
    QStringList m_favorites;
    QStringList m_mostRecent;
    int m_shift = 0;
    int m_lowest = 48;     ///< Voicing: der tiefste Ton
    int m_octaveStart = 48;  ///< Voicing: wo er zuerst liegt
    ChordPlayingStyle m_playingStyle = ChordPlayingStyle::Ab;

    QLabel* m_targetRow = nullptr;
    QLineEdit* m_search = nullptr;
    QComboBox* m_art = nullptr;
    QTreeWidget* m_tree = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    ChordGallery* m_gallery = nullptr;
    ChordDiagramField* m_field = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_tones = nullptr;
    QLabel* m_computed = nullptr;
    QLabel* m_unusual = nullptr;
    QPushButton* m_lower = nullptr;
    QPushButton* m_higher = nullptr;
    QLabel* m_shiftText = nullptr;
    QPushButton* m_octaveLower = nullptr;  ///< Voicing: −8va
    QPushButton* m_octaveHigher = nullptr;  ///< Voicing: +8va
    QPushButton* m_play = nullptr;       ///< Voicing: ein Knopf statt der Spielarten
    QButtonGroup* m_playingStyles = nullptr;
    QToolButton* m_favorite = nullptr;
    QPushButton* m_use = nullptr;
    QPushButton* m_new = nullptr;
    QPushButton* m_edit = nullptr;
    QPushButton* m_duplicate = nullptr;
    QPushButton* m_delete = nullptr;
};

}  // namespace lumi::loop
