/**
 * @file Taktachse.hpp
 * @brief Loop: die Achse des Loop-Panels — Lineal in Takten, Kanaele als
 *        Zeilen, Clips als Bloecke (docs/audio/Loop_Konzept.md §4c, Stufe 6a)
 *
 * Massstab, Zoom, Rollen, Mausrad, Schwenken und Mitlaufen kommen aus der
 * Basis `lumi::ui::Achse` — dieselbe Bedienung wie in der Zeitachse des
 * Composers (Entscheid Patrik S109, W1 b). Die Einheit der Basis ist hier ein
 * **Tick**, der 960. Teil eines Takts: Clips liegen auf ganzen Takten, die
 * Abspielmarke laeuft dazwischen.
 *
 * Bearbeitet wird immer (kein Schalter Edit): ein Clip laesst sich
 * verschieben — auch in einen anderen Kanal — und an beiden Kanten in ganzen
 * Mustern verlaengern und kuerzen; der Rechtsklick legt Clips und Kanaele an.
 * Nur die Kurven am Clip haben einen eigenen Zustand, die Ueberlagerung (Stufe 28g).
 * Die Achse aendert den Loop nicht selbst: sie meldet die neue Fassung mit
 * `bearbeitet`, das Panel fuehrt sie ueber Undo aus und zeigt sie zurueck.
 */
#pragma once

#include "UI/widgets/Achse.hpp"
#include "loop/Exchange.hpp"
#include "loop/Editing.hpp"
#include "loop/ClipCurve.hpp"  // Stufe 28g: die Kurven der Ueberlagerungen
#include "loop/Freeze.hpp"
#include "loop/Loop.hpp"
#include "loop/TempoRow.hpp"  // TempoBereich (SPT-5)
#include "loop/WaveEditor.hpp"  // WaveBild, Dekodierer (Stufe 15e)

#include <QColor>
#include <QPoint>
#include <QRect>
#include <QString>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

class QPainter;

namespace lumi::loop
{

/// Wie ein Clip zu Freeze steht, fuer die Marke (Stufe 30g, FZ4 a A) — das Panel rechnet es aus.
struct FreezeMarker
{
    FrozenState state = FrozenState::Off;
    bool isComputing = false;  ///< ein Auftrag friert ihn gerade ein: „computing… n %“
    double share = 0.0;   ///< dabei: 0 … 1
    // --- die Sanduhr (Stufe 30h; F4 a, FZ5 a bis FZ7 a) ---
    bool showTime = false;  ///< ueber der Schwelle und nicht eingefroren
    double workMs = 0.0;   ///< die Rechenzeit, die Arbeit auf einem Kern (FZ6 a)
    int threads = 1;         ///< so viele rechnen — die Wartezeit ist `arbeitMs / threads`
    bool waiting = false;     ///< die Sanduhr zeigt die Wartezeit statt der Arbeit (FZ7 a)
    bool estimated = false; ///< FZ9 a: noch nicht jeder Klang gemessen — „~“ vor der Zahl

    [[nodiscard]] double shownS() const { return (waiting ? workMs / std::max(1, threads) : workMs) / 1000.0; }
    [[nodiscard]] bool operator==(const FreezeMarker&) const = default;
};

class BarRuler : public lumi::ui::Achse
{
    Q_OBJECT

public:
    explicit BarRuler(QWidget* parent = nullptr);

    /// So viele Ticks hat ein Takt.
    static constexpr std::int64_t kTicksPerBar = 960;
    /// Die Spalte der Kanalnamen ist hier breiter als in der Basis: rechts steht
    /// der Fader des Kanals (Stufe 27e-2, Entscheid Patrik LL12 a).
    static constexpr int kLoopHeaderWidth = 150;
    [[nodiscard]] int headerWidth() const override { return kLoopHeaderWidth; }
    /// Der feinste Massstab: vier Ticks je Pixel, ein Takt ist dann 240 Pixel breit.
    static constexpr double kFinestTicksPerPixel = 4.0;

    /// Einen anderen Loop zeigen (`geladen` false = der Hinweis „kein Loop"):
    /// die Auswahl faellt, der Zoom beginnt von vorn.
    void setLoop(const Loop& loop, bool loaded);
    /// Die bearbeitete Fassung desselben Loops zeigen (auch nach Undo): Zoom,
    /// Rollen und — wo es den Clip noch gibt — die Auswahl bleiben.
    void showEdited(const Loop& loop);
    [[nodiscard]] const Loop& loop() const { return m_loop; }

    /// Die Abspielmarke: gezeichnet wird sie nur, solange der Loop spielt.
    void setPlaying(bool isPlaying);
    /// Steht die Abspielmarke (das Panel spielt, oder der Composer spielt diesen Loop)?
    [[nodiscard]] bool isPlaying() const { return m_playing; }
    /// Die Stelle im Durchlauf, in Schritten (wie `Spieler::stelleSchritte`).
    void setPositionSteps(double steps);
    /// Weitere Stellen, an denen der Composer diesen Loop zugleich spielt — die
    /// leiseren Clips, blasser gezeichnet (S130, Entscheid Patrik W8 a). Leer = keine.
    void setSecondaryPositionSteps(std::vector<double> steps);
    [[nodiscard]] const std::vector<double>& secondaryPositionSteps() const { return m_secondarySteps; }
    /// Wo Play beginnt (Entscheid Patrik B4, S124), in Schritten; gezeichnet im
    /// Lineal, solange der Loop nicht spielt und sie nicht am Anfang steht.
    void setStartMarker(double steps);
    [[nodiscard]] double startMarker() const { return m_startSteps; }
    /// Die Stelle unter `x`, in ganzen Schritten des Durchlaufs (fuer das Lineal).
    [[nodiscard]] int stepAtX(int x) const;

    [[nodiscard]] int selectedChannel() const { return m_channel; }
    [[nodiscard]] int selectedClip() const { return m_clip; }
    /// Der angeklickte Clip, nullptr = keiner.
    [[nodiscard]] const LoopClip* selection() const;
    /// Genau diesen Clip markieren (-1, -1 = keinen).
    void select(int channel, int clip);

    // --- Mehrere Clips markieren (Stufe 12c) --------------------------------
    // Markiert wird mit Klick (einer), Ctrl+Klick (dazu oder heraus) und einem
    // Rahmen auf freier Flaeche. Der zuletzt angeklickte ist der Clip, den
    // `auswahl` nennt — fuer ihn gelten Edit base und Rename base.
    /// Alle markierten Clips; der angeklickte ist darunter.
    [[nodiscard]] const std::vector<ClipPlace>& marked() const { return m_group; }
    [[nodiscard]] bool isMarked(int channel, int clip) const;
    /// Den Clip dazunehmen oder herausnehmen (Ctrl+Klick).
    void toggleMark(int channel, int clip);
    /// Genau diese Clips markieren; der erste wird der angeklickte.
    void mark(const std::vector<ClipPlace>& places);
    void markAll();
    /// Die Clips, die der Rahmen beruehrt (in Fensterpunkten).
    [[nodiscard]] std::vector<ClipPlace> clipsIm(const QRect& frame) const;

    // --- Bearbeiten: was Rechtsklick und Tasten ausloesen (auch fuer Tests) ---
    /// Einen leeren Clip (4 Takte) an den Takt legen — ein Drumkit oder, mit
    /// `MusterArt::Instrument`, ein Instrument. false = kein Platz.
    bool newClip(int channel, int bar, PatternKind art = PatternKind::Drumkit);
    /// *New wave clip...* (Stufe 15e, WV2 a): fragt nach einer Tondatei (`Dateiwahl`), dann
    /// wie bei einer Sample-Schicht, ob sie zu den eigenen Samples kommt (S2 a), und legt den
    /// Clip an (`setzeWaveClipEin`). false = abgebrochen oder nicht zu kopieren.
    bool newWaveClip(int channel, int bar);
    /// Einen Wave-Clip fuer `nennung` an den Takt legen (`neuerWaveClip` in Bearbeiten.hpp):
    /// die Laenge aus der Datei, ohne Platz ein neuer Kanal. false = nicht moeglich.
    bool insertWaveClip(int channel, int bar, const QString& soundRef);
    /// Womit die Taktachse Wave-Dateien liest — fuer ihre Laenge und die Welle am Clip. Ohne
    /// ihn zeigt ein Wave-Clip keine Welle, und ein neuer ist `kTakteNeu` lang.
    void setDecoder(Decoder decoder);
    /// Das Bild einer Wave-Datei (gemerkt je Datei und Stand); leer = nicht zu lesen.
    [[nodiscard]] const WaveImage& waveImage(const QString& soundRef) const;
    /// Was die Marke eines Wave-Clips sagt: „~“ (*Follow tempo* an), „♪“ (Autotune hat
    /// Abschnitte), beides oder leer.
    [[nodiscard]] static QString waveMarker(const Pattern& basis);
    /// Dasselbe, und nach *Bounce* „source changed“, wenn das Muster der Herkunft im Loop nicht mehr
    /// so ist (Stufe 15k-2, WV7 a).
    [[nodiscard]] static QString waveMarker(const Pattern& basis, const Loop& loop);
    /// Eine verbundene Kopie hinter den angeklickten Clip legen — sind mehrere
    /// markiert, Kopien von allen, als Gruppe dahinter.
    bool duplicateSelection();
    /// Den angeklickten Clip loeschen — oder alle markierten.
    bool deleteSelection();
    /// Die Basis des angeklickten Clips umbenennen (fuer alle seine Kopien).
    bool renameBase(const QString& name);
    /// „Edit base": den Editor der Basis des angeklickten Clips verlangen
    /// (auch der Doppelklick auf einen Clip).
    bool editBase();
    /// „Make new base and edit" (Entscheid Patrik S108, L8 a): den angeklickten
    /// Clip von seiner Basis loesen — er spielt eine Kopie unter neuem Namen —
    /// und deren Editor verlangen.
    bool newBaseAndEdit();
    /// „Effects...": das Fenster der Effekte fuer die markierten Clips
    /// verlangen (Stufe 12d). false = kein Clip markiert.
    bool requestEffects();
    /// „Export audio..." (Stufe 30c, WX6 a): den Export des angeklickten Clips verlangen.
    /// false = keiner oder mehrere markiert.
    bool requestExport();
    /// *Freeze clip* / *Unfreeze clip* (Stufe 30g, FZ4 a B) fuer die markierten Clips verlangen.
    /// false = keiner markiert.
    bool requestFreeze(bool shouldFreeze);

    // --- Stufe 33 (Loop_Konzept §4o, PE1, LC1 a): Muster, Clips und Spuren als Dateien ---
    /// Wie die Menues nach einer Datei fragen: `speichern` = Speichern-Dialog; der Pfad
    /// oder leer (abgebrochen). Ohne Ersatz `QFileDialog`; in Tests ersetzbar.
    using FileChoice =
        std::function<QString(bool saving, const QString& title, const QString& suggestion, const QString& filter)>;
    static void setFileChoiceForTests(FileChoice choice);
    /// Nach einer Datei fragen, ueber denselben Weg (auch das Panel, *Load...*). Leer = abgebrochen.
    [[nodiscard]] static QString askForFilePath(QWidget* parent, bool saving, const QString& title, const QString& suggestion,
                                                const QString& filter);
    /// *Export pattern...* (die Basis des Clips), *Export clip...*, *Export track...*: fragt
    /// nach der Datei — vorgeschlagen im Benutzerordner — und schreibt sie. false =
    /// abgebrochen oder nicht geschrieben (dann mit Meldung).
    bool exportPatternToFile(int channel, int clip);
    bool exportClipToFile(int channel, int clip);
    bool exportChannelToFile(int channel);
    /// *Import pattern...* und *Import clip...* ab `takt` in `kanal`, *Import track...* als
    /// neuer Kanal: fragt nach der Datei, setzt ein (mit Undo) und meldet, was dabei
    /// geschah (umgerechnet, umbenannt, neuer Kanal, fehlende Dateien). false = abgebrochen
    /// oder keine solche Datei (dann mit Meldung).
    bool importData(ExchangeKind art, int channel = -1, int bar = 0);

    /// Die Marken (FZ4 a A), je Clip — Kanal, Starttakt —; ein Clip ohne Eintrag hat keine.
    void setFreezeMarkers(std::map<std::pair<int, int>, FreezeMarker> markers);
    [[nodiscard]] FreezeMarker freezeMarker(int channel, int startBar) const;
    /// Was die Marke sagt: „❄ frozen“, „computing… 40 %“, „❄ frozen · changed“; leer = keine.
    [[nodiscard]] static QString freezeText(const FreezeMarker& marker);
    /// Der Tooltip dazu, mit Erklaerung — an der Sanduhr beide Zahlen (FZ7 a).
    [[nodiscard]] static QString freezeTooltip(const FreezeMarker& marker);
    /// Was die Sanduhr sagt: „⏳ 3.2 s“; leer = keine.
    [[nodiscard]] static QString timeText(const FreezeMarker& marker);
    void addChannel();
    void removeChannel(int channel);
    void renameChannel(int channel, const QString& name);
    void setChannelOn(int channel, bool an);
    /// Den Fader des Kanals stellen (Stufe 27e-2): begrenzt auf `kKanalGainMinDb` …
    /// `kKanalGainMaxDb`, ein Undo-Schritt. Auch Ziehen, Rad, Doppelklick und Ctrl+Klick am Feld.
    void setChannelGain(int channel, double db);
    /// Das Feld des Faders im Kopf eines Kanals; leer = es gibt den Kanal nicht
    /// oder seine Zeile ist zu niedrig fuer Schrift.
    [[nodiscard]] QRect faderField(int channel) const;
    /// Der Kanal, dessen Fader gerade gezogen wird (-1 = keiner).
    [[nodiscard]] int draggedFader() const { return m_faderDrag; }
    /// Wie der Fader im Kopf steht: „+4.0 dB", „0.0 dB", „−6.5 dB", „−∞ dB".
    [[nodiscard]] static QString faderText(double db);
    /// Was die Statuszeile ueber dem Fader sagt.
    [[nodiscard]] static QString faderHint();
    /// Den Kanal an einen anderen Platz legen (S127, Entscheid Patrik 7b a) —
    /// auch durch Ziehen am Namen oder Rechtsklick „Move channel up/down".
    /// Clips, Marken und Auswahl gehen mit; ein Undo-Schritt.
    void shiftChannel(int from, int to);
    /// Der Kanal, der gerade am Namen gezogen wird, und wo er landete (-1 = keiner).
    [[nodiscard]] int draggedChannel() const { return m_channelDrag; }
    [[nodiscard]] int channelTarget() const { return m_channelTarget; }

    // --- Geometrie (auch fuer Tests) ----------------------------------------
    [[nodiscard]] int xOfBar(int bar) const { return xVon(bar * kTicksPerBar); }
    /// Der Takt, in dem `x` liegt (0 = der erste).
    [[nodiscard]] int barAt(int x) const;
    /// Der Kanal der Zeile unter `y`; -1 = keine (Lineal, die Zeile fuer einen
    /// neuen Kanal, freie Flaeche).
    [[nodiscard]] int channelAt(int y) const;
    /// Das Rechteck eines Clips im Fenster; leer = es gibt ihn nicht.
    [[nodiscard]] QRect clipRectangle(int channel, int clip) const;
    /// So viele Takte zeigt die Achse fuer diesen Loop: seine Laenge und Luft
    /// dahinter, damit sich ueber das Ende hinaus ziehen laesst.
    [[nodiscard]] static int displayBars(const Loop& loop);
    /// Die Farbe der Clips einer Basis: je Basis ein eigener Ton, damit man
    /// verbundene Kopien erkennt (S109). `an` false = Kanal aus, grau.
    [[nodiscard]] QColor baseColor(const QString& pattern, bool an) const;

    // --- Kurven am Clip in Ueberlagerungen (Stufe 28e, 28g; Ü1 a, Ü2 a — loest SK13 a ab) ---
    // Jeder Clip mit Kurve zeichnet sie blass ueber seine ganze Laenge; bearbeitet wird sie
    // nur in einer **Ueberlagerung** (Befund S280: der Griff an der Linie lag dort, wo man
    // den Clip zum Verschieben greift). Eine Taste ohne Modifier (Expression: E) oder ihr
    // Knopf im Kopf schaltet sie ein; dieselbe Taste, der Knopf oder Esc wieder aus. In der
    // Ueberlagerung zeigen alle Clips ihre Kurve kraeftig mit Punkten, ohne Kurve eine
    // gestrichelte Linie bei der Vorgabe („Expression 1"); ein Klick in einen Clip setzt einen
    // Punkt und zieht ihn (in Sechzehnteln eines Takts, mit Alt frei), ein Punkt laesst sich
    // ziehen, ein Doppelklick nimmt ihn weg, im Menue *Delete point* und *Clear …*. Clips
    // lassen sich dann nicht verschieben, in der Laenge aendern oder markieren. Punkte hinter
    // dem Ende des Clips sind blass (SK8 a). Ein Clip, dessen Expression ueberall 0 ist,
    // traegt „silent“ am Namen.
    /// Die Ueberlagerung einschalten (Kennung aus `clipKurven()`) oder ausschalten (leer).
    void setOverlay(const QString& id);
    /// Die Kennung der Ueberlagerung; leer = keine.
    [[nodiscard]] const QString& overlay() const { return m_overlay; }
    /// Die Kurve der Ueberlagerung; nullptr = keine.
    [[nodiscard]] const ClipCurve* activeCurve() const;
    /// Der Knopf der Kurve `nr` (aus `clipKurven()`) im Kopf; leer = kein Platz.
    [[nodiscard]] QRect overlayButton(int nr) const;
    /// Die Hoehe eines Anteils 0 … 1 im Rechteck eines Clips (1 oben, 0 unten).
    [[nodiscard]] static int yOfExpression(const QRect& clip, double value);
    /// Der Anteil unter `y` im Rechteck eines Clips, auf Hundertstel.
    [[nodiscard]] static double expressionAt(const QRect& clip, int y);
    /// Die Stelle unter `x` in Takten ab dem Anfang des Clips: auf Sechzehntel eines
    /// Takts, `frei` auf Hundertstel.
    [[nodiscard]] double clipPositionAt(const LoopClip& clip, int x, bool free) const;
    [[nodiscard]] int xOfClipPosition(const LoopClip& clip, double position) const;
    /// Bearbeitet die Maus die Kurve dieses Clips — eine Ueberlagerung ist an, es gibt ihn?
    [[nodiscard]] bool curveGrabbable(int channel, int clip) const;
    /// Der Punkt der Kurve unter dem Ort (bis 5 Pixel daneben); -1 = keiner.
    [[nodiscard]] int expressionPointAt(int channel, int clip, QPoint place) const;
    /// Setzt ein Klick am Ort einen Punkt — die Ueberlagerung ist an, der Ort im Clip?
    [[nodiscard]] bool onExpression(int channel, int clip, QPoint place) const;
    // Die drei Aenderungen gelten der Kurve der Ueberlagerung, ohne sie der Expression.
    /// Einen Punkt setzen (an derselben Stelle ersetzt er den alten) — ein Undo-Schritt.
    bool setExpressionPoint(int channel, int clip, LanePoint point);
    bool deleteExpressionPoint(int channel, int clip, int index);
    /// *Clear expression*. false = der Clip hat keine Kurve.
    bool clearExpression(int channel, int clip);

    // --- SPT-5 (Loop_Konzept §4q, SK-T1 a, TP1-3 a): die Tempo-Zeile -----------------
    //
    // Die Kopfzeile unter dem Lineal, ueber allen Kanaelen, rollt und zoomt mit der
    // Achse; so hoch wie zwei Kanalzeilen (TP1-3 a rechnet mit rund 64 px). Bis zum
    // ersten Punkt gilt das Feld BPM (grau gestrichelt), Punkte durch die Rampen nach
    // Friberg & Sundberg verbunden, ein Sprung als senkrechter Strich, nach dem letzten
    // gepunktet. Bedienung wie die Spuren im Instrument-Editor (SV2 a); die Kruemmung q
    // einer Rampe im Menue am Punkt, an dem sie beginnt. Jede Aenderung ein Undo-Schritt.
    /// Die Hoehe der Tempo-Zeile in Prozent einer Kanalzeile.
    static constexpr int kTempoShare = 200;
    /// Die Tempo-Zeile rechts der Namensspalte, im Fenster.
    [[nodiscard]] QRect tempoRectangle() const;
    /// Der Wertebereich der Zeile jetzt (TP1-3 a).
    [[nodiscard]] TempoRange currentTempoRange() const;
    [[nodiscard]] int yOfTempo(double bpm) const;
    /// Das Tempo unter `y`, auf ganze BPM, im Wertebereich.
    [[nodiscard]] double tempoAtY(int y) const;
    /// Die Stelle unter `x` in Schritten des Arrangements: auf Schritte, `frei` auf Hundertstel.
    [[nodiscard]] double tempoPositionAt(int x, bool free) const;
    [[nodiscard]] int xOfTempoPosition(double step) const;
    /// Der Punkt unter dem Ort (bis 5 Pixel daneben); -1 = keiner.
    [[nodiscard]] int tempoPointAt(QPoint place) const;
    /// Der Strich eines Sprungs unter dem Ort (ohne die Griffe): der erste der beiden Punkte; -1 = keiner.
    [[nodiscard]] int tempoLineAt(QPoint place) const;
    /// Was die Maus am Ort tun kann (die Statuszeile); leer = nicht in der Tempo-Zeile.
    [[nodiscard]] QString tempoGesture(QPoint place) const;
    /// Einen Punkt setzen (an derselben Stelle nimmt der alte das Tempo) — ein Undo-Schritt.
    bool setTempoPoint(TempoPoint point);
    /// Aus dem Punkt `index` einen Sprung auf `bpm` machen.
    bool setTempoJump(int index, double bpm);
    bool setTempoValue(int index, double bpm);
    /// Die Kruemmung der Rampe, die am Punkt `index` beginnt (TP1-1 a: 1, 2, 3).
    bool setTempoShape(int index, int q);
    bool deleteTempoPoint(int index);
    /// *Clear tempo*. false = die Spur ist leer.
    bool clearTempo();

Q_SIGNALS:
    /// Ein Clip wurde angeklickt — oder die freie Flaeche (dann -1, -1).
    void selectionChanged();
    /// Eine Aenderung ist fertig: die neue Fassung und ein Wort dazu fuer Undo.
    void edited(const lumi::loop::Loop& fresh, const QString& was);
    /// Der Editor dieser Basis soll sich oeffnen.
    void editorRequested(const QString& pattern);
    /// *Record wave clip...* (Stufe 15k-1): ab diesem Takt in diesem Kanal aufnehmen.
    void waveRecordingRequested(int channel, int bar);
    /// *Import MIDI tracks...* (Stufe 35d, MI1 a): Spuren einer MIDI-Datei ab diesem Takt.
    void midiRequested(int bar);
    /// *Export track as MIDI...* (Stufe 35f, ME1 a): diesen Kanal als MIDI-Datei.
    void midiExportRequested(int channel);
    /// Das Fenster „Clip effects" soll sich fuer die markierten Clips oeffnen.
    void effectsRequested();
    /// Das Fenster „Export audio" soll sich fuer diesen Clip oeffnen (Stufe 30c).
    void exportRequested(int channel, int startBar);
    /// Die markierten Clips sollen einfrieren (`true`) oder ihre Marke verlieren (Stufe 30g).
    void freezeRequested(bool shouldFreeze);
    /// Stufe 15k-2 (WV7 a): *Bounce to wave clip* (`erneut` false) oder *Bounce again* fuer diesen Clip.
    void bounceRequested(int channel, int startBar, bool again);
    /// *Revert to source* fuer diesen Wave-Clip.
    void sourceRequested(int channel, int startBar);
    /// Ein Klick oder Zug im Lineal (B4): dorthin springen, oder dort beginnen.
    void positionSelected(int step);
    /// Ein Hinweis zur Bedienung unter der Maus (Stufe 27e-2: am Fader, auch sein
    /// Wert waehrend des Ziehens); leer = keiner mehr.
    void hint(const QString& text);
    /// Stufe 28g: die Ueberlagerung ist eine andere (leer = keine).
    void overlayChanged(const QString& id);

protected:
    bool event(QEvent* event) override;  ///< der Tooltip der Marke Freeze
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    [[nodiscard]] bool isLoaded() const override { return m_loaded; }
    /// Die Kanaele und eine Zeile mehr: die Flaeche, auf der ein neuer Kanal entsteht.
    [[nodiscard]] int rowCount() const override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    /// Der Kanal, auf dessen Fader `ort` zeigt; -1 = keiner.
    [[nodiscard]] int faderAt(QPoint place) const;
    /// Die Maus steht ueber dem Fader von `kanal` (-1 = ueber keinem): Hervorhebung und Hinweis.
    void setFaderUnderMouse(int channel);
    /// Ein Zug an einem Clip.
    enum class Handle
    {
        None,
        Move,
        EdgeLeft,
        EdgeRight,
        Frame,  ///< auf freier Flaeche: ein Rahmen, der Clips markiert
        Expression,  ///< Stufe 28e: ein Punkt der Expression am angeklickten Clip
        Tempo,         ///< SPT-5: ein Punkt der Tempo-Spur, in Stelle und Wert
        TempoHandle,    ///< SPT-5: ein Griff eines Sprungs, nur senkrecht
        TempoLine,   ///< SPT-5: der Strich eines Sprungs, beide Punkte waagrecht
    };
    /// SPT-5: ein Druck in die Tempo-Zeile — einen Punkt greifen, einen Sprung legen
    /// (Shift) oder einen neuen Punkt mit dem Tempo der Linie setzen (Alt: frei).
    void pressTempo(QPoint place, Qt::KeyboardModifiers keys);
    /// SPT-5: den gegriffenen Punkt (oder Sprung) an den Ort ziehen — zwischen seinen Nachbarn.
    void dragTempo(QPoint place, bool free);
    /// SPT-5: die Tempo-Zeile zeichnen (aus `paintEvent`).
    void drawTempo(QPainter& p);
    /// SPT-5: Doppelklick auf einen Punkt — das Feld fuer sein Tempo.
    void askTempoValue(int index);
    /// SPT-5: das Menue in der Tempo-Zeile; false = der Ort liegt nicht dort.
    bool tempoMenu(const QContextMenuEvent& event);
    /// SPT-5: eine geaenderte Spur richten und als Undo-Schritt melden; false = nichts geaendert.
    bool reportTempo(Loop fresh, const QString& was);
    int m_tempoIndex = -1;        ///< der gegriffene Punkt der Tempo-Spur
    bool m_tempoNew = false;      ///< der Zug begann mit einem neuen Punkt
    bool m_tempoJumpNew = false;  ///< der Zug begann mit Shift+Klick (ein neuer Sprung)
    bool m_hintTempo = false;  ///< der Hinweis spricht gerade von der Tempo-Zeile
    /// Die Kurve, die die Aenderungen treffen: die der Ueberlagerung, ohne sie die Expression.
    [[nodiscard]] const ClipCurve& curveToEdit() const;
    /// Einen Punkt in die Kurve legen, ohne zu melden; sein Platz, -1 = nicht moeglich.
    int placeExpressionPoint(LoopClip& clip, LanePoint point) const;
    /// Stufe 28g: das Menue in der Ueberlagerung; false = der Ort trifft keinen Clip.
    bool overlayMenu(const QContextMenuEvent& event);
    QString m_overlay;  ///< Stufe 28g: die Kennung der Ueberlagerung, leer = keine
    /// Den gegriffenen Punkt an diese Stelle ziehen: zwischen seinen Nachbarn, im Clip.
    void dragExpression(QPoint place, bool free);
    /// Die Kurve eines Clips zeichnen (aus `paintEvent`).
    void drawExpression(QPainter& p, int channel, int clip, const QRect& r);
    /// Stufe 15e: die Welle eines Wave-Clips zeichnen, je Wiederholung (aus `paintEvent`).
    void drawWave(QPainter& p, const Pattern& basis, const LoopClip& clip, const QRect& r);
    Decoder m_decoder;                        ///< Stufe 15e: womit Wave-Dateien gezeigt werden
    mutable std::map<QString, WaveImage> m_images;  ///< je Datei und Stand das Bild
    int m_expressionIndex = -1;    ///< der gegriffene Punkt
    bool m_expressionNew = false;  ///< der Zug begann mit einem neuen Punkt
    bool m_hintExpression = false;  ///< der Hinweis spricht gerade von der Kurve
    /// Die Marken in Ordnung bringen, nachdem sich der Loop oder der
    /// angeklickte Clip geaendert hat: was es nicht mehr gibt, faellt heraus;
    /// der angeklickte gehoert immer dazu.
    void sanitizeGroup();
    [[nodiscard]] ClipPlace placeOf(int channel, int clip) const;
    [[nodiscard]] Handle gripAt(QPoint place, int* channel, int* clip) const;
    void dragTo(QPoint place);
    void abortDrag();
    /// Eine selbst erzeugte Fassung zeigen, die Auswahl setzen und sie melden.
    void apply(const Loop& fresh, int channel, int clip, const QString& was);

    Loop m_loop;
    bool m_loaded = false;
    bool m_playing = false;
    int m_channel = -1;
    int m_clip = -1;

    Handle m_handle = Handle::None;
    bool m_dragRunning = false;  ///< die Maus hat sich seit dem Druck weit genug bewegt
    QPoint m_dragStart;
    std::int64_t m_dragOffset = 0;  ///< Abstand Maus – Clip-Start beim Druck, in Ticks
    int m_dragChannel = -1;            ///< Kanal und
    int m_dragClip = -1;             ///< Platz des Clips in `m_vorZug`
    Loop m_beforeDrag;                  ///< der Stand beim Druck

    std::vector<ClipPlace> m_group;     ///< alle markierten Clips
    std::map<std::pair<int, int>, FreezeMarker> m_freeze;  ///< die Marken Freeze (Stufe 30g)
    std::vector<ClipPlace> m_groupBefore;  ///< die Marken beim Druck
    /// Der Druck traf einen von mehreren markierten Clips: wird nicht gezogen,
    /// bleibt beim Loslassen nur er markiert.
    bool m_clickCollects = false;
    int m_goodChannel = 0;  ///< der letzte Versatz der Gruppe, an dem Platz war
    int m_goodBar = 0;
    QRect m_frame;      ///< der Rahmen, solange er gezogen wird
    double m_startSteps = 0.0;  ///< B4: wo Play beginnt
    std::vector<double> m_secondarySteps;  ///< W8 a: die blasseren Marken der leiseren Clips
    bool m_inRuler = false;       ///< die Maus zieht im Lineal
    int m_channelDrag = -1;           ///< der Kanal, der am Namen gezogen wird (7b)
    int m_channelTarget = -1;          ///< der Platz, auf den er fiele
    QPoint m_channelDragStart;
    int m_faderDrag = -1;         ///< der Kanal, dessen Fader gezogen wird (27e-2)
    int m_faderStartY = 0;
    double m_faderStartDb = 0.0;
    int m_faderUnderMouse = -1;   ///< hervorgehoben, solange die Maus darueber steht
    int m_faderRadRest = 0;      ///< ein feines Rad sammelt bis zur Raste
};

}  // namespace lumi::loop
