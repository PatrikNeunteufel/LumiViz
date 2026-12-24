/**
 * @file ComposerPanel.hpp
 * @brief Composer: das Panel zum Ansehen (docs/ui/Composer_Konzept.md §7, Stufe C2b)
 *
 * **Kopf:** Schalter Composer on, Play / Pause, Stopp, Loop, Resume after
 * restart, die Stelle als Zeit, der Name der Datei. **Zeitachse:** Lineal mit
 * Abspielmarke (Klick und Ziehen springen), die Kanaele als Zeilen, die Clips
 * als Bloecke mit ihrer Pegelkurve. **Clip-Zeile:** Datei, Start, Ende und
 * Mischart des angeklickten Clips.
 *
 * Bearbeitet wird hier noch nichts (C3). Das Panel bedient nur die
 * `composer/Sitzung` des Fensters — dieselbe, ueber die Menue und Start gehen.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`; die
 * Anmeldung in `PanelAutoReg.cpp` ist Naht N8.
 */
#pragma once

#include "UI/panels/PanelBase.hpp"
#include "UI/widgets/Axis.hpp"
#include "composer/Editing.hpp"
#include "composer/Composition.hpp"

#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

class QCheckBox;
class QMenu;
class QMimeData;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QScrollBar;
class VisualizerWidget;

namespace lumi::composer
{

class Session;

/// Die Zeitachse: Lineal, Abspielmarke, Kanaele und Clips. Zeigt die ganze
/// Laenge der Komposition auf ihrer Breite — oder, in die Zeit hineingezoomt,
/// einen Ausschnitt (S102, Konzept §7). Sie rollt selbst: das Lineal bleibt
/// oben stehen, die Spalte der Kanalnamen links.
///
/// Massstab, Zoom, Rollen, Mausrad, Schwenken und Mitlaufen kommen seit S109
/// aus der Basis `lumi::ui::Achse` (dieselbe Bedienung bekommt das
/// Loop-Panel); die Einheit der Basis ist hier die Millisekunde. Die Namen
/// mit „Ms" und „master" unten sind die der Basis, fuer diese Achse benannt.
class Timeline : public lumi::ui::Axis
{
    Q_OBJECT

public:
    explicit Timeline(QWidget* parent = nullptr);

    /// Was gezeigt wird; `geladen` false = der Hinweis „keine Komposition".
    void setComposition(const Composition& composition, bool loaded);
    /// Die Stelle, an der die Abspielmarke gerade gezeichnet ist.
    [[nodiscard]] std::int64_t positionMs() const { return position(); }
    /// Ueberlappung in der Schleife (S99, Entscheid Patrik: beide Fenster
    /// zeigen). `schleife`: Loop ist an — dann sind die ersten und die letzten
    /// Sekunden der Komposition getoent, so weit ihre Ueberlappung reicht.
    /// `zweiteMs`: die Stelle im hinteren Fenster, die gerade mitlaeuft — eine
    /// zweite, blassere Marke; -1 = keine.
    void setLoop(bool loop, std::int64_t secondMs);
    [[nodiscard]] bool loop() const { return m_loop; }
    [[nodiscard]] std::int64_t secondPositionMs() const { return m_secondMs; }
    /// Der Composer ist aus: die Clips blasser, die Marke gestrichelt.
    void setAn(bool an);
    /// Bearbeiten (C3a, Schalter Edit): Clips lassen sich verschieben, an den
    /// Kanten ziehen und mit Entf loeschen. Aus = nur ansehen und anklicken.
    void setEditing(bool an);
    [[nodiscard]] bool edit() const { return m_edit; }
    /// Die bearbeitete Fassung derselben Komposition zeigen (auch nach Undo);
    /// Stelle und — wo es den Clip noch gibt — Auswahl bleiben.
    void showEdited(const Composition& composition);
    /// Eine Zeit beim Ziehen einrasten: auf Kanten anderer Clips und die
    /// Abspielmarke, sonst auf das Raster der Datei. `ausser` = der gezogene
    /// Clip (Kanal, Clip) in `in`.
    [[nodiscard]] std::int64_t snap(std::int64_t timeMs, const Composition& in, int exceptChannel,
                                     int exceptClip) const;

    // --- Neues hinein (C3b) — alles nur im Bearbeiten -----------------------
    /// Preset-Dateien an der Stelle `ort` fallen lassen: in die Zeile darunter
    /// als neue Clips hintereinander; unterhalb der letzten Zeile entsteht ein
    /// neuer Kanal. `tasten` wie beim Ziehen (Ctrl kuerzen, Ctrl+Shift
    /// schieben, Alt frei). false = nichts eingefuegt.
    bool dropFiles(QPoint place, const QStringList& files,
                     Qt::KeyboardModifiers keys = Qt::NoModifier);
    /// Einen leeren Kanal anhaengen.
    void addChannel();

    // --- Audiokanal (C5) — Songs als Clips -----------------------------------
    //
    // Songs fallen nur in Audio-Kanaele, Presets nur in Visual-Kanaele; unter
    // der letzten Zeile entsteht ein Kanal der Art der ersten Datei. Die
    // Zeitachse kennt keine Audio-Engine: Endungen, Song-Laengen und
    // Huellkurven reicht das Panel herein.

    /// Einen leeren Audio-Kanal anhaengen (heisst A1, A2 ...).
    void addAudioChannel();
    /// Welche Endungen als Song gelten (klein, ohne Punkt).
    void setAudioExtensions(const QStringList& extensions) { m_audioExtensions = extensions; }
    /// Woher die Laenge eines Songs kommt; ohne Auskunft ist ein neuer Ton-Clip 20 s lang.
    void setSongLength(SongLength lengthOf) { m_songLength = std::move(lengthOf); }
    /// Die Huellkurve eines Songs (je `msProWert` Millisekunden ein Wert 0…1)
    /// — die Wellenform im Ton-Clip. Leer = nicht lesbar; auch das wird gemerkt.
    void setEnvelope(const QString& file, std::vector<float> envelope, int msPerValue);
    [[nodiscard]] bool hasEnvelope(const QString& file) const { return m_envelopes.contains(file); }
    /// Die Dateien, die in einem Drag als Clips in Frage kommen: Presets und Songs.
    [[nodiscard]] QStringList dropFileList(const QMimeData* data) const;
    /// Wo die Dateien eines Drags an `ort` landen wuerden — je Datei Kanal,
    /// Anfang und Ende. Daraus zeichnet die Achse beim Hineinziehen den
    /// Schatten der Clips (Wunsch Patrik S98). Leer = dort faellt nichts
    /// (Lineal, Zeile der anderen Art, kein Bearbeiten). Ein Kanal gleich der
    /// Zahl der Kanaele heisst: unter der letzten Zeile entstuende ein neuer.
    struct Shadow
    {
        int channel = -1;
        std::int64_t startMs = 0;
        std::int64_t endMs = 0;
    };
    [[nodiscard]] std::vector<Shadow> dropShadows(QPoint place, const QStringList& files,
                                                     Qt::KeyboardModifiers keys = Qt::NoModifier) const;

    // --- Einfuegemarke, Kopieren / Ausschneiden / Einfuegen (S98) ------------
    //
    // Entscheid Patrik S98 (a): ein Klick auf eine freie Stelle einer
    // Kanalzeile setzt dort die Einfuegemarke — Kanal und Stelle. „Einfuegen"
    // legt den Clip aus der Ablage mit seinem ANFANG an die Marke; die
    // Abspielmarke bleibt, wo sie ist. Die Ablage gilt fuer alle Zeitachsen
    // des Programms und traegt einen Clip samt Kurve, Mischart und Einsatz.

    /// Kanal der Einfuegemarke, -1 = es gibt keine.
    [[nodiscard]] int markerChannel() const { return m_markerChannel; }
    [[nodiscard]] std::int64_t markerMs() const { return m_markerMs; }
    /// Die Marke setzen (`kanal` -1 = wegnehmen). Nur im Bearbeiten.
    void setMarker(int channel, std::int64_t positionMs);
    /// Den angeklickten Clip in die Ablage legen. false = keiner angeklickt.
    bool copy();
    /// Kopieren und den Clip entfernen (nur im Bearbeiten).
    bool cutOut();
    /// Den Clip aus der Ablage an die Einfuegemarke legen — nur in einen Kanal
    /// seiner Art; liegt dort schon ein Clip, in die naechste Luecke, in die
    /// er passt. Danach steht die Marke hinter ihm. Ohne Marke: hinter den
    /// angeklickten Clip, in dessen Kanal. false = nichts eingefuegt.
    bool paste();
    /// Liegt ein Clip in der Ablage — und ist es ein Song (`ton`)?
    [[nodiscard]] static bool isStoreFull(bool* tone = nullptr);
    static void clearStore();

    void removeChannel(int channel);
    void renameChannel(int channel, const QString& name);
    void setChannelOn(int channel, bool an);
    /// Den Kanal an einen anderen Platz der Liste legen (S100, Entscheid
    /// Patrik V1 a): die Reihenfolge ist die Mischreihenfolge der Bild-Kanaele,
    /// CH oben liegt im Bild zuunterst. Auswahl und Einfuegemarke folgen ihrem
    /// Kanal. Auch durch Ziehen am Kanalnamen in der linken Spalte.
    void shiftChannel(int from, int to);
    /// Die Kanaele nach ihrer Art ordnen (S100, Entscheid Patrik S1 a): Bild
    /// zuerst oder Ton zuerst; innerhalb der Art bleibt die Reihenfolge, das
    /// Bild aendert sich nicht. Auswahl und Einfuegemarke folgen ihrem Kanal.
    void sortChannels(bool visualFirst);
    /// Die Farbe des Kanals setzen (0xRRGGBB; S100, Entscheid Patrik K1 b).
    /// Unter null: zurueck auf die Reihe seiner Art — die erste Farbe, die
    /// kein anderer Kanal der Art traegt. Nur im Bearbeiten, ueber Undo.
    void colorChannel(int channel, std::int32_t color);
    /// Der Kanal der Zeile unter `y`, -1 = keine Zeile (Lineal, freie Flaeche).
    [[nodiscard]] int channelAt(int y) const;

    // --- Ein- und Ausblenden (C4) — nur im Bearbeiten ------------------------
    /// Mitte des Blenden-Griffs oben im Clip: am Ende der Einblendung
    /// (`ein`) bzw. am Anfang der Ausblendung. (-1,-1) = der Clip hat keine
    /// Griffe (es gibt ihn nicht, oder seine Kurve ist keine einfache Blende).
    [[nodiscard]] QPoint fadeHandle(int channel, int clip, bool fadeIn) const;
    /// Mitte eines der zwei Bézier-Anfasser (`nr` 0 oder 1) einer Blende.
    [[nodiscard]] QPoint bezierHandle(int channel, int clip, bool fadeIn, int nr) const;
    /// Die Form einer Blende setzen (Rechtsklick). Eine Blende der Laenge
    /// null wird dabei zwei Sekunden lang — sonst saehe man die Wahl nicht.
    void setFadeShape(int channel, int clip, bool fadeIn, CurveShape form);

    /// Die Form einer Blende aus einem Blenden-Preset setzen (Rechtsklick);
    /// Dauer und die andere Seite bleiben. Eine Blende der Laenge null wird
    /// dabei zwei Sekunden lang. Ein Name, den es nicht gibt, aendert nichts.
    void setFadePreset(int channel, int clip, bool fadeIn, const QString& name);
    /// Die Form eines Stuecks aus einem Stueck-Preset setzen; Lage, Weite
    /// und „Flipped" bleiben.
    void setSegmentPreset(int channel, int clip, int piece, const QString& name);

    // --- Teile der Pegelkurve (C4 Teil 2) ------------------------------------
    /// Die Kurve eines Teils oeffnen: der Clip wird angeklickt, `kurveOeffnen`
    /// gemeldet. Eine Blende ohne Dauer bekommt im Bearbeiten zwei Sekunden.
    void openCurve(int channel, int clip, Part part);
    /// Ein Stueck mit der Mitte bei `zeitImClipMs` in den Clip legen und
    /// seine Kurve oeffnen (nur im Bearbeiten).
    void addSegment(int channel, int clip, std::int64_t timeInClipMs);
    void removeSegment(int channel, int clip, int piece);
    /// Das Gain eines Ton-Clips auf 0 dB (Rechtsklick „Reset gain", S126, G2).
    void resetGain(int channel, int clip);
    /// Einen Clip ein- oder ausschalten (Rechtsklick „Clip enabled", Ctrl+E;
    /// S126, D1 c). Nur im Bearbeiten, wie „Channel enabled".
    void toggleClip(int channel, int clip, bool an);
    /// Das Teil, an dem der Curve Editor haengt — am angeklickten Clip markiert.
    void setPart(Part part);
    /// Mitte eines Griffs des Stuecks oben im Clip: `welcher` 0 = die Raute in
    /// der Mitte (verschieben), -1 / +1 = der Strich an der linken / rechten
    /// Kante (Weite). (-1,-1) = keinen — das Stueck gibt es nicht, oder es ist
    /// fuer Kanten-Griffe zu schmal.
    [[nodiscard]] QPoint segmentHandle(int channel, int clip, int piece, int which) const;

    /// Die Fassung, die die Achse gerade zeigt.
    [[nodiscard]] const Composition& composition() const { return m_composition; }
    [[nodiscard]] int selectedChannel() const { return m_channel; }
    [[nodiscard]] int selectedClip() const { return m_clip; }
    /// Der angeklickte Clip, nullptr = keiner.
    [[nodiscard]] const VisualClip* selection() const;

    // --- Geometrie (auch fuer Tests) ----------------------------------------
    //
    // `xVon`, `stelleVon`, `yVonZeile`, `zeileOben`, `zeileHoch`, `zeileBei`,
    // Zoom und Rollen: siehe `lumi::ui::Achse`.

    /// Kanal einer Zeile: die Reihenfolge der Datei, der erste Kanal zuoberst
    /// (Entscheid Patrik S95) — im Bild liegt er zuunterst, spaetere darueber.
    [[nodiscard]] int channelOfRow(int row) const;

    /// Hier beginnt die Zeile des ersten Kanals: unter dem Lineal liegt die
    /// Zeile der Pegelkurve der ganzen Komposition (S100).
    /// Die Zeile MASTER ist niedriger als ein Kanal: 60 % (Urteil Patrik,
    /// Sichttest S100 M17 — gilt auch fuer kuenftige Master-Zeilen).
    static constexpr int kMasterHeight = kRowHeight * 60 / 100;
    /// Vier Master-Zeilen (S101, Entscheide Patrik AM1: a, KS1: a): MASTER,
    /// VISUAL, AUDIO, KARAOKE — die Kopfzeilen der Basis, als Zeilen -4
    /// (MASTER) bis -1 (KARAOKE), siehe `zeileVon`.
    static constexpr int kMasterRows = 4;
    static constexpr int kChannelsTop = kRulerHeight + kMasterRows * kMasterHeight;

    // --- Hoehen-Zoom (S102, Entscheide Patrik ZO1: a, ZO2: a, ZO3: a, ZO9: a) --
    //
    // Die Hoehe der Zeilen in Prozent der Normalhoehe, 50 bis 300 — auch
    // kleiner als bisher, um mehr Kanaele zu sehen (Zusatz Patrik). Die
    // Master-Zeilen sind immer 60 % so hoch wie ein Kanal. Ein Name, der nicht
    // mehr in seine Zeile passt, wird nicht gezeichnet (der Tooltip nennt ihn).
    // Sind die Kanaele niedriger als 24 Pixel (unter 70 %), lassen sich die
    // Punkte der Pegelkurve nicht ziehen — in keiner Zeile; verschieben und an
    // den Kanten ziehen geht weiter. Die Hoehe merkt die App (das Panel).

    /// Die Hoehe einer Master-Zeile in Pixeln.
    [[nodiscard]] int masterHeight() const { return headerRowHeight(); }
    /// Lassen sich die Punkte der Pegelkurve (Blenden, Anfasser, Stuecke) ziehen?
    [[nodiscard]] bool curvePointsDraggable() const { return channelHeight() >= 24; }

    // --- Zeit-Zoom (S102, Entscheide Patrik ZO1: a, ZO5: a, ZO9: a) -----------
    //
    // Gemerkt wird der Zeit-Zoom nicht: eine geladene Komposition beginnt ganz.

    /// Der feinste Massstab: eine Millisekunde je Pixel (von mir gesetzt).
    static constexpr double kFinestMsPerPixel = 1.0;
    /// Der Massstab, der gerade gilt.
    [[nodiscard]] double msJePixel() const { return unitsPerPixel(); }

    // --- die Pegelkurve der ganzen Komposition (S100, Entscheid Patrik F7 c) --
    //
    // Sie liegt als EIN Clip ueber die ganze Laenge in einer eigenen Zeile unter
    // dem Lineal („MASTER") und laesst sich anklicken wie ein Clip: Griffe,
    // Rechtsklick und Curve Editor gehen dieselben Wege. Ihr „Kanal" ist
    // `kMaster`, ihr Clip 0 — ueberall, wo die Achse Kanal und Clip nimmt
    // (`blendenGriff`, `stueckGriff`, `oeffneKurve`, `stueckHinzu` …).
    // Verschieben, Kanten, Kopieren und Loeschen gibt es an ihr nicht.
    //
    // S101 (Entscheid Patrik AM1: a): darunter zwei weitere solche Zeilen,
    // VISUAL (nur das Bild) und AUDIO (nur der Ton) — dieselben Wege, eigene
    // „Kanaele". Das feste Ende zieht man nur an der Zeile MASTER.
    static constexpr int kMaster = -2;
    static constexpr int kMasterVisual = -3;
    static constexpr int kMasterAudio = -4;
    /// KARAOKE (Entscheid Patrik KS1: a): wie stark die Karaoke-Ebene aufliegt.
    static constexpr int kMasterKaraoke = -5;
    [[nodiscard]] static constexpr bool isMaster(int channel)
    {
        return channel <= kMaster && channel >= kMasterKaraoke;
    }
    [[nodiscard]] static constexpr MasterArt masterArt(int channel)
    {
        return channel == kMasterVisual      ? MasterArt::Image
               : channel == kMasterAudio     ? MasterArt::Audio
               : channel == kMasterKaraoke ? MasterArt::Karaoke
                                         : MasterArt::Total;
    }
    /// Die Zeile eines Kanals: CH1 in 0; MASTER in -4, VISUAL in -3, AUDIO
    /// in -2, KARAOKE in -1 (unter dem Lineal).
    [[nodiscard]] static constexpr int rowOf(int channel)
    {
        return isMaster(channel) ? kMaster - channel - kMasterRows : channel;
    }
    /// Der „Kanal" einer Master-Zeile (negativ).
    [[nodiscard]] static constexpr int masterOfRow(int row)
    {
        return kMaster - (row + kMasterRows);
    }
    /// Ist eine der drei Master-Zeilen angeklickt — und welche?
    [[nodiscard]] bool isTotalSelected() const { return isMaster(m_channel); }
    [[nodiscard]] MasterArt selectedMasterKind() const { return masterArt(m_channel); }
    /// Die Kurve der Komposition anklicken (wie ein Klick in ihre Zeile).
    void selectTotal();

Q_SIGNALS:
    /// Klick oder Ziehen im Lineal.
    void jump(qint64 positionMs);
    /// Ein Clip wurde angeklickt — oder die freie Flaeche (dann -1, -1).
    void selectionChanged();
    /// Ein Zug ist losgelassen oder ein Clip geloescht: die neue Fassung und
    /// ein Wort dazu fuer Undo („Move clip").
    void edited(const lumi::composer::Composition& fresh, const QString& was);
    /// Diese Dateien wurden gerade als Clips eingefuegt.
    void filesDraggedIn(const QStringList& files);
    /// Die Kurve dieses Teils des angeklickten Clips soll in den Curve Editor.
    void openCurveRequested(lumi::composer::Part part);
    /// Rechtsklick „Match loudness to this clip..." (S127, G5-4 a).
    void matchLoudness(int channel, int clip);
    /// Rechtsklick „Open in Loop panel" auf einem Loop-Clip (S130, Wunsch
    /// Patrik) — auch ohne Edit; das Panel Loop fragt nach Ungespeichertem.
    void openLoopInPanel(const QString& file);
    /// Rechtsklick „Export audio..." auf einem Loop-Clip (Stufe 30c) — auch ohne Edit.
    void exportLoop(int channel, int clip);

protected:
    [[nodiscard]] bool isLoaded() const override { return m_loaded; }
    /// Die Kanaele — im Bearbeiten eine Zeile mehr (die Flaeche, auf der ein
    /// neuer Kanal entsteht), mindestens zwei.
    [[nodiscard]] int rowCount() const override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;

public:
    /// So viel Zeit zeigt die Achse fuer diese Komposition: ihre Laenge und
    /// etwas Luft dahinter, damit sich ueber das Ende hinaus ziehen laesst.
    [[nodiscard]] static std::int64_t displayLength(const Composition& composition);

private:
    void deleteSelection();
    /// Eine selbst erzeugte Fassung zeigen und die Auswahl setzen.
    void apply(const Composition& fresh, int channel, int clip);
    /// Der Name, der an `ort` stuende, aber nicht gezeichnet ist (fuer den Tooltip); leer = keiner.
    [[nodiscard]] QString hiddenName(QPoint place) const;
    [[nodiscard]] QRect clipRectangle(int row, const VisualClip& clip) const;
    /// Der Clip an (Kanal, Clip) in `in`, nullptr = gibt es nicht. Fuer
    /// `kMaster` die Kurve der Komposition als Clip — sie wird dafuer in
    /// `ablage` gelegt.
    [[nodiscard]] static const Clip* clipIn(const Composition& in, int channel, int clip, Clip& store);
    /// Den (bearbeiteten) Clip an seinen Platz in `in` zurueckschreiben.
    static void writeClip(Composition& in, int channel, int clip, const Clip& fresh);
    mutable Clip m_total;  ///< die Kurve der Komposition als Clip, fuer `auswahl`

    Composition m_composition;
    bool m_loaded = false;
    bool m_an = false;
    bool m_loop = false;        ///< Loop ist an: die Fenster der Ueberlappung zeigen
    std::int64_t m_secondMs = -1;    ///< die Stelle im hinteren Fenster, -1 = keine
    int m_channel = -1;
    int m_clip = -1;
    bool m_isDragging = false;  ///< Maus im Lineal gedrueckt
    bool m_edit = false;

    /// Ein Zug an einem Clip (nur im Bearbeiten).
    enum class Handle
    {
        None,
        Move,
        EdgeLeft,
        EdgeRight,
        FadeIn,   ///< Laenge der Einblendung
        FadeOut,
        BezierIn1,  ///< die zwei Anfasser der Einblendung
        BezierIn2,
        BezierOut1,
        BezierOut2,
        SegmentPlacement,   ///< ein Stueck verschieben
        SegmentLeft,  ///< seine Weite, an der linken
        SegmentRight, ///< oder rechten Kante gezogen
    };
    /// Der Zeitbereich einer Blende des Clips in Pixeln; false = keine.
    [[nodiscard]] bool fadeRange(int channel, int clip, bool fadeIn, QRect* clipRect, int* x0,
                                      int* x1, Fades* fades) const;
    [[nodiscard]] Handle gripAt(QPoint place, int* channel, int* clip, int* piece = nullptr) const;
    void dragTo(QPoint place, Qt::KeyboardModifiers keys);
    void abortDrag();

    Handle m_handle = Handle::None;
    bool m_dragRunning = false;        ///< die Maus hat sich seit dem Druck weit genug bewegt
    QPoint m_dragStart;
    std::int64_t m_dragOffsetMs = 0; ///< Abstand Maus – Clip-Start beim Druck
    int m_dragChannel = -1;             ///< Kanal und
    int m_dragClip = -1;              ///< Platz des Clips in `m_vorZug`
    int m_dragSegment = -1;            ///< das gezogene Stueck (Griffe der Stuecke)
    Composition m_beforeDrag;            ///< der Stand beim Druck
    QPoint m_dropPlace{-1, -1};        ///< wohin ein Drag von aussen gerade zeigt (-1 = keiner)
    bool m_dropAudio = false;          ///< der Drag traegt nur Songs
    QStringList m_dropFiles;       ///< was der Drag traegt
    Qt::KeyboardModifiers m_dropModifiers = Qt::NoModifier;
    int m_channelDrag = -1;             ///< der Kanal, der am Namen gezogen wird (-1 = keiner)
    int m_channelTarget = -1;            ///< der Platz, auf den er fiele
    QPoint m_channelDragStart;
    int m_markerChannel = -1;           ///< die Einfuegemarke: Kanal (-1 = keine)
    std::int64_t m_markerMs = 0;      ///< und Stelle

    /// Die Dateien an `ort` in `neu` legen — fuer das Fallenlassen und, auf
    /// einer Kopie, fuer den Schatten. false = dort faellt nichts.
    bool placeFiles(Composition& fresh, QPoint place, const QStringList& files,
                     Qt::KeyboardModifiers keys, int* channel, int* slot, QStringList* fitting,
                     std::vector<Shadow>* placed) const;
    [[nodiscard]] std::int64_t songLength(const QString& file) const;
    mutable QHash<QString, std::int64_t> m_songLengths;  ///< schon erfragt (der Schatten fragt je Bewegung)
    Part m_part;                     ///< das Teil im Curve Editor (markiert)

    /// Die Huellkurve eines Songs, wie die Audio-Engine sie liefert.
    struct Envelope
    {
        std::vector<float> values;
        int msPerValue = 0;
    };
    QStringList m_audioExtensions;
    SongLength m_songLength;
    QHash<QString, Envelope> m_envelopes;
};

/// Die Zeitachse mit ihren Rollbalken (S102, Entscheid Patrik ZO4: a) — der
/// `lumi::ui::AchsenRahmen` mit den Objektnamen des Composers.
class TimelineFrame : public lumi::ui::AxisFrame
{
    Q_OBJECT

public:
    explicit TimelineFrame(Timeline* axis, QWidget* parent = nullptr);
};

class CurveWindow;
class LoudnessDialog;

class ComposerPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit ComposerPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~ComposerPanel() override;

    /// Die Zeitachse scrollt selbst (viele Kanaele).
    [[nodiscard]] bool scrollsItself() const override { return true; }
    [[nodiscard]] int preferredArea() const override { return Qt::BottomDockWidgetArea; }
    /// Breit und flach — nicht das hohe Format der uebrigen Panels.
    [[nodiscard]] QSize sizeHint() const override { return {900, 300}; }

    /// Das Fenster, dessen Komposition das Panel zeigt. Ohne Aufruf sucht das
    /// Panel es beim Zeigen selbst.
    void setVisualizerWindow(VisualizerWidget* window);
    [[nodiscard]] Session* session() const;
    [[nodiscard]] Timeline* timeline() const { return m_timeline; }
    /// Das Fenster Curve Editor; nullptr, solange noch keine Kurve geoeffnet wurde.
    [[nodiscard]] CurveWindow* curveWindow() const;
    /// Der Schalter Edit — setzen wie ein Klick auf den Haken (S105, fuer die
    /// Aktion `edit` der Sichttest-Steuerung).
    void setEditing(bool an);
    [[nodiscard]] bool edit() const;

    /// Eine Stelle als Text: Minuten, Sekunden, Zehntel („1:23.4").
    [[nodiscard]] static QString timeText(std::int64_t ms);
    /// Das Gain eines Ton-Clips als Text, mit Vorzeichen („+12.0 dB", S126).
    [[nodiscard]] static QString gainText(double db);
    /// Das Feld Gain der Fusszeile (S126, G2) — fuer Tests.
    [[nodiscard]] QDoubleSpinBox* gainField() const { return m_gain; }
    /// Den Dialog Match loudness oeffnen (S127, G5) — oder den offenen nach
    /// vorn holen. `alsZiel`: der Clip ist das Ziel (Rechtsklick), sonst wird
    /// seine Zeile nur markiert (Knopf neben Gain). Nur mit Edit; solange er
    /// offen ist, ist Edit grau (G5-2 a). nullptr = nicht moeglich.
    LoudnessDialog* openMatching(int channel, int clip, bool asTarget);
    /// Rechtsklick „Export audio..." auf einem Loop-Clip (Stufe 30c; WX3 a, WX6 a), auch
    /// ohne Edit: das Fenster *Export audio* fuer den Loop ueber Versatz und Laenge des
    /// Clips, modal ueber `lumi::ui::fuehreDialogAus`. false = kein Loop-Clip dort.
    bool openLoopExport(int channel, int clip);
    /// Der offene Dialog Match loudness, nullptr = keiner.
    [[nodiscard]] LoudnessDialog* matchingDialog() const;
    /// Enthaelt die Kettendatei einen Host Switcher? Dann wechseln im Composer
    /// zwei Wechsler — davor warnt das Panel beim Hinzufuegen (Entscheid S88).
    [[nodiscard]] static bool hasHostSwitcher(const QString& filePath);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void setupUI();
    void findWindow();
    /// Alles neu: eine andere Komposition (oder keine).
    void showComposition();
    /// Schalter, Knoepfe, Stelle — bei jeder Aenderung und im Takt.
    void showStatus();
    /// Dateiname mit Stern und die Knoepfe Save / Save As.
    void showFile();
    void showClip();
    /// Der Schalter „Fixed end" und seine Zeit.
    void showEnd();
    /// Der Knopf Match loudness...: da mit einer Komposition, waehlbar mit Edit und einem Ton-Clip.
    void showMatchingButton();
    /// Eine Aenderung ausfuehren — ueber den CommandBus der App (Undo / Redo),
    /// ohne ihn direkt.
    void applyEdit(const Composition& fresh, const QString& was);
    /// Den Curve Editor zeigen (er entsteht beim ersten Mal) und an `teil` haengen.
    void openCurve(Part part);
    /// Dem Curve Editor den Stand des angeklickten Clips geben.
    void showCurve();
    /// Fuer jeden Song der Komposition, dessen Wellenform noch fehlt, die
    /// Huellkurve holen — einen nach dem anderen, in einem eigenen Thread (die
    /// Engine dekodiert dafuer die ganze Datei).
    void loadEnvelopes();
    void startEnvelope();

    QStringList m_envelopesPending;                         ///< Songs, deren Huellkurve noch aussteht
    QString m_envelopeRunning;                             ///< der, an dem der Thread arbeitet
    std::thread m_envelopeThread;
    std::shared_ptr<std::atomic<bool>> m_envelopeCancel;

    QPointer<VisualizerWidget> m_window;
    QPointer<Session> m_session;
    QPointer<CurveWindow> m_curves;
    Part m_curvesPart;

    QCheckBox* m_an = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_stop = nullptr;
    QPushButton* m_loop = nullptr;
    QPushButton* m_resume = nullptr;
    QLabel* m_time = nullptr;
    QLabel* m_fileIcon = nullptr;  ///< das Datei-Icon der Komposition vor dem Namen (S100)
    QLabel* m_file = nullptr;
    Timeline* m_timeline = nullptr;
    QLabel* m_clipRow = nullptr;
    QCheckBox* m_edit = nullptr;
    QCheckBox* m_sync = nullptr;
    QCheckBox* m_karaoke = nullptr;  ///< gekoppelt mit „Karaoke on" des Panels Karaoke (S101)
    QCheckBox* m_followPlayhead = nullptr;  ///< Scroll with playhead (S102, Entscheid Patrik ZO6)
    QPushButton* m_new = nullptr;
    QPushButton* m_load = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_saveAs = nullptr;
    QLabel* m_mixTitle = nullptr;
    QComboBox* m_mixMode = nullptr;
    QLabel* m_gainTitle = nullptr;
    QDoubleSpinBox* m_gain = nullptr;  ///< Gain des angeklickten Ton-Clips, statt Blend (S126, G2)
    QPushButton* m_matchingButton = nullptr;   ///< Match loudness... neben Gain (S127, G5-4 a)
    QPointer<LoudnessDialog> m_matching;     ///< der offene Dialog Match loudness
    QCheckBox* m_endFixed = nullptr;
    QDoubleSpinBox* m_endTime = nullptr;
    QDoubleSpinBox* m_overlap = nullptr;  ///< Loop overlap (S99)
    QCheckBox* m_songsOverlap = nullptr;       ///< Songs overlap themselves (S99)
    QCheckBox* m_visualsOverlap = nullptr;      ///< Visuals overlap themselves (S99)
    QCheckBox* m_limiter = nullptr;            ///< Limiter am Mixer (G4b a, S127)
    QDoubleSpinBox* m_fadeIn = nullptr;    ///< Fade in der ganzen Komposition (S99)
    QDoubleSpinBox* m_fadeOut = nullptr;     ///< Fade out der ganzen Komposition (S99)
    int m_shown = -1;  ///< was Schalter und Knoepfe zuletzt zeigten
    /// was der Knopf Resume zuletzt zeigte (−1: noch nichts) — nicht `isChecked`,
    /// das schaltet der Klick schon vorher um (Sichttest 11, S130)
    int m_resumeShown = -1;
};

}  // namespace lumi::composer
