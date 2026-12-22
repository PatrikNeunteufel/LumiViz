/**
 * @file LoopPanel.hpp
 * @brief Loop: das Panel — das Arrangement eines Loops
 *        (docs/audio/Loop_Konzept.md §4c, Stufe 6a; Entscheide L4 a und L7 a)
 *
 * **Datei-Zeile:** Name mit Stern, New, Load…, Save, Save As…. **Abspiel-Zeile:**
 * Play / Stop, BPM, eine Zeile mit Kanaelen, Takten und Dauer, die Stelle als
 * Bar und Step, Fit. **Achse:** die `Taktachse` mit ihren Rollbalken — Kanaele
 * als Zeilen, Clips als Bloecke. **Clip-Zeile:** Basis, Takte und Kopien des
 * angeklickten Clips.
 *
 * Das Panel haelt den Loop; jede Aenderung laeuft ueber den CommandBus der App
 * (Undo / Redo) und gilt beim Spielen ab dem naechsten Block. Die Editoren der
 * Muster (Stufe 6b) gibt es noch nicht.
 *
 * Play spielt den Loop allein, von vorn, im Kreis; der Player schweigt so
 * lange, die Visuals reagieren auf den Loop. Fuehrt der Composer den Ton, ist
 * Play gesperrt und sagt, warum (L7 a); spielte der Loop gerade, haelt er an.
 */
#pragma once

#include "UI/panels/PanelBase.hpp"
#include "audio/AudioEvents.hpp"  // TrackInfo
#include "loop/Bearbeiten.hpp"  // ClipOrt
#include "loop/Freeze.hpp"      // FrozenZustand (Stufe 30g)
#include "loop/FreezeAuftrag.hpp"
#include "loop/BounceAuftrag.hpp"  // Stufe 15k-2
#include "loop/Loop.hpp"
#include "loop/Spieler.hpp"
#include "services/IEventBus.hpp"

#include <QPointer>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QDoubleSpinBox;
class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTimer;

namespace lumi::loop
{

class ClipEffektFenster;
class DrumEditor;
class InstrumentEditor;
class Taktachse;
class WaveEditor;
class AufnahmeFenster;
class MidiFenster;

/// Die Antwort auf die Rueckfrage bei Ungespeichertem.
enum class Rueckfrage
{
    Speichern,
    Verwerfen,
    Bleiben
};

class LoopPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit LoopPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~LoopPanel() override;

    /// Die Achse rollt selbst (viele Kanaele).
    [[nodiscard]] bool scrollsItself() const override { return true; }
    [[nodiscard]] int preferredArea() const override { return Qt::BottomDockWidgetArea; }
    /// Breit und flach — nicht das hohe Format der uebrigen Panels.
    [[nodiscard]] QSize sizeHint() const override { return {760, 260}; }

    /// Ein leerer Loop mit einem Kanal, noch ohne Datei.
    void neu();
    /// Eine `.lvloop` laden. false = die Datei ist kein Loop; es bleibt alles,
    /// wie es war. Spielt gerade ein Loop, spielt der neue weiter.
    bool lade(const QString& pfad);
    /// Eine `.lvloop` von aussen oeffnen (Doppelklick im Audio Browser,
    /// `LoadLoopEvent`): erst die Rueckfrage zu Ungespeichertem, dann laden —
    /// und das Panel kommt nach vorn. false = abgebrochen oder kein Loop (das
    /// steht dann im Bericht des Panels).
    bool oeffne(const QString& pfad);
    /// Eine MIDI-Datei als neuen Loop oeffnen (Stufe 35d, MI1 a): das Fenster *Import MIDI as new loop*; nach *Import*
    /// steht der Loop im Panel, ungespeichert und ohne Datei. Was offen war, ist dann weg — die Rueckfrage stellt, wer ruft
    /// (*Load...*). false = abgebrochen, oder keine lesbare MIDI-Datei (das steht dann im Bericht des Panels).
    bool ladeMidi(const QString& pfad);
    /// *Import MIDI tracks...*: fragt nach der Datei, zeigt das Fenster und setzt die gewaehlten Spuren ab dem dort
    /// genannten Takt in den offenen Loop — ein Schritt fuer Undo. false = abgebrochen oder nicht zu lesen (mit Meldung).
    bool importiereMidiSpuren(int takt);
    /// Den Loop in die Datei schreiben; sie ist danach die Datei des Panels.
    bool speichere(const QString& pfad);
    [[nodiscard]] const QString& datei() const { return m_datei; }
    [[nodiscard]] bool geladen() const { return m_geladen; }
    /// Gibt es Aenderungen, die nicht in der Datei stehen?
    [[nodiscard]] bool ungespeichert() const { return m_geladen && !(m_loop == m_gespeichert); }
    /// Bevor der Loop des Panels verloren ginge — New, Load, das Beenden der App
    /// (`loop/Offen.hpp`, `darfBeenden`): gibt es Ungespeichertes, fragt das
    /// Panel mit Save, Discard und Cancel, wie der Composer. false = bleiben
    /// (Cancel, oder das Speichern gelang nicht). `frage` ersetzt den Dialog
    /// (fuer Tests ohne Fenster).
    [[nodiscard]] bool darfErsetzen(const QString& titel, const std::function<Rueckfrage()>& frage = {});

    /// Der Loop, den das Panel zeigt und spielt.
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    /// Eine Aenderung ausfuehren — ueber den CommandBus der App (Undo / Redo),
    /// ohne ihn direkt.
    void bearbeite(const Loop& neu, const QString& was);
    /// Die Fassung setzen, ohne Undo (das tun die Befehle des CommandBus).
    void setzeLoop(const Loop& loop);
    /// Die Tags des Loops setzen (Titel, Kuenstler … — dasselbe Schema wie bei
    /// einem Song), ueber Undo.
    void setzeTags(const LoopTags& tags);
    /// Das Raster des ganzen Loops (Stufe 15a, RS1 a: im Kopf neben BPM, bis S168 im
    /// Drum-Editor), ueber Undo; je 1 bis `kRasterMax` (`setzeRaster` in Bearbeiten.hpp).
    void setzeRaster(int schlaegeJeTakt, int schritteJeSchlag);
    /// Der Swing des ganzen Loops, 0 … 1, ueber Undo; ein Muster weicht mit seinem
    /// Swing offset davon ab (RS1-1 a).
    void setzeSwing(double swing);
    /// Zaehlt jedes New und Load: ein Schritt fuer Undo gilt nur fuer die
    /// Ladung, in der er entstand.
    [[nodiscard]] int ladung() const { return m_ladung; }

    /// Den geladenen Loop von vorn spielen. false = nichts geladen, der
    /// Composer hat den Ton, oder es gibt keine Audio-Engine.
    bool spiele();
    void halte();
    [[nodiscard]] const Spieler& spieler() const { return m_spieler; }
    /// Warten, bis die Toene im Hintergrund fertig sind (Stufe 29d) — blockiert. Fuer Tests.
    void warteAufToene()
    {
        m_spieler.warteAufToene();
        zeigeStand();
    }
    [[nodiscard]] Taktachse* taktachse() const { return m_achse; }

    // --- der Drum-Editor (Stufe 6b) -------------------------------------------
    /// Den Editor dieser Basis zeigen (er entsteht beim ersten Mal). Es gibt
    /// ein Editor-Fenster: eine andere Basis wechselt in ihm. false = die
    /// Basis gibt es nicht. `zeigen` false fuellt ihn nur (fuer Tests ohne Fenster).
    bool oeffneEditor(const QString& muster, bool zeigen = true);
    /// Das Fenster des Editors; nullptr, solange noch keine Basis geoeffnet wurde.
    [[nodiscard]] DrumEditor* editor() const;
    /// Das Fenster des Instrument-Editors (Stufe 9b) — `oeffneEditor` waehlt
    /// nach der Art der Basis; nullptr, solange noch kein Instrument-Muster
    /// geoeffnet wurde. Je Art gibt es ein Fenster.
    [[nodiscard]] InstrumentEditor* instrumentEditor() const;
    /// Das Fenster des Wave editors (Stufe 15d/15e); nullptr, solange noch kein
    /// Wave-Muster geoeffnet wurde.
    [[nodiscard]] WaveEditor* waveEditor() const;
    /// Stufe 15k-1 (SK15k-1 a): das Fenster *Record sample* im Modus fuer Wave-Clips oeffnen —
    /// *Record wave clip...* ab `takt` in `kanal`, oder mit `muster` *Record...* im Wave editor
    /// (der Take ersetzt die Datei dieses Musters, ab seinem ersten Clip, so lang wie das
    /// Muster). Der Loop spielt dazu; *Keep take* legt den Clip an (ein Schritt fuer Undo).
    /// false = keine Engine. `zeigen` false fuellt es nur (fuer Tests).
    bool nimmWaveClipAuf(int kanal, int takt, const QString& muster = {}, bool zeigen = true);
    [[nodiscard]] AufnahmeFenster* waveAufnahme() const;
    /// Einen Ton des Instruments dieser Basis anspielen, einen Schlag lang
    /// (ein Klick auf eine Taste des Instrument-Editors). Spielt gerade der
    /// Loop oder ein Muster, geschieht nichts — man hoert es schon. false =
    /// nicht angespielt.
    bool spieleTon(const QString& muster, int hoehe);
    /// Dasselbe mit einem Instrument, das beim Namen oder beim Pfad seiner
    /// Datei genannt wird — so spielt der Instrument-Creator an, was er gerade
    /// einstellt (Stufe 10b).
    /// `klingtMs` groesser als null („Repeat note" im Creator): so lang darf der
    /// Ton im Ganzen klingen, statt einen Schlag und 600 ms.
    bool spieleInstrumentTon(const QString& nennung, int hoehe, int klingtMs = 0);
    /// Dasselbe mit Noten (Stufe 24d, *Play as* im Creator): jede an Schritt 0
    /// und einen Schlag lang, mit Saite, Artikulationen, Strum und Anschlaegen
    /// des Musters — ein Akkord bleibt einer.
    bool spieleInstrumentNoten(const QString& nennung, const Muster& noten, int klingtMs = 0);
    /// Ein Griffbild aus dem Fenster *Chords* anspielen (Stufe 26e-2, S-T9 a): die
    /// Noten an ihren Schritten und in ihrer Laenge — *Down-up* schlaegt zweimal an —,
    /// mit Strum und Anschlaegen des Musters; dazu 600 ms Ausklang.
    bool spieleAkkordVor(const QString& nennung, const Muster& noten);
    /// Was der Creator anspielt: stehen alle Noten an einem Schritt, wie
    /// `spieleInstrumentNoten` (ein Schlag, mit *Repeat note*); stehen sie an
    /// verschiedenen (*Hammer-on*, *Slide* aus *Play as*, Stufe 26g), behalten sie
    /// Schritte und Laengen wie `spieleAkkordVor`.
    bool spieleCreatorNoten(const QString& nennung, const Muster& noten, int klingtMs);
    /// Einen Schlag einer Spur eines Drum-Musters anspielen, mit Lautstaerke
    /// und Panorama der Spur (Play im Feld hinter „…" des Drum-Editors, Stufe
    /// 11c): ihr Klang — oder der Ton ihres Instruments, mit Note und Length.
    /// false = die Spur gibt es nicht, sie spielt nichts, oder der Loop spielt.
    bool spieleSpur(const QString& muster, int spur);
    /// Je Spur einen Schlag, einen Schlag (des Loops) nach dem anderen — mit
    /// Lautstaerke und Panorama der Spuren (▶ und Play all im Fenster Kits,
    /// Stufe 21c). false = keine Spur spielt etwas, oder der Loop spielt.
    bool spieleSchlaege(const std::vector<Spur>& spuren);
    /// B4 (S124): die Stelle, an der Play beginnt, in Schritten; spielt der Loop, springt er dorthin.
    void setzeStartstelle(int schritt);
    /// Der im Loop markierte Clip; leer = keiner (E1 a: der Bezugsclip der Editoren).
    [[nodiscard]] std::optional<ClipOrt> markierterClip() const;
    [[nodiscard]] int startstelle() const { return m_startSchritt; }
    /// Wird gerade ein Ton angespielt?
    [[nodiscard]] bool hoertVor() const { return m_vorhoeren != 0; }
    /// „Play pattern": nur dieses Muster spielen, im Kreis — damit man hoert,
    /// was man gerade aendert. Play im Panel spielt wieder den ganzen Loop.
    bool spieleMuster(const QString& muster);
    /// Das Muster, das gerade allein spielt; leer = keins.
    [[nodiscard]] const QString& soloMuster() const { return m_solo; }
    /// Marke, Stelle und Knoepfe jetzt zeigen — sonst im Takt, solange das
    /// Panel oder ein Editor sichtbar ist (fuer Tests ohne Fenster).
    void zeigeStandJetzt() { zeigeStand(); }

    // --- die Effekte am Clip (Stufe 12d) --------------------------------------
    /// Das Fenster „Clip effects" fuer die markierten Clips zeigen (es
    /// entsteht beim ersten Mal und folgt danach den Marken). false = kein
    /// Loop geladen. `zeigen` false fuellt es nur (fuer Tests ohne Fenster).
    bool oeffneEffekte(bool zeigen = true);
    /// „Export audio..." (Stufe 30c; WX6 a, WX7 a, WX8 a): das Fenster fuer einen Clip
    /// oder — ohne `clip` — den ganzen Loop, modal ueber `lumi::ui::fuehreDialogAus` (ein
    /// Test faengt es mit `setzeDialogBeobachterFuerTests`). false = kein Loop geladen.
    bool oeffneExport(std::optional<ClipOrt> clip = std::nullopt);
    /// *Export MIDI...* bzw. — mit `kanal` — *Export track as MIDI...* (Stufe 35f, ME1 a): fragt ueber
    /// `Taktachse::frageNachDatei` nach der Datei (vorgeschlagen nach ME5 a, im zuletzt fuer MIDI gewaehlten Ordner),
    /// schreibt sie und meldet, was MIDI nicht traegt (`lumi::ui::fuehreDialogAus`). false = kein Loop, abgebrochen,
    /// nichts zu schreiben oder nicht geschrieben.
    bool exportiereMidi(std::optional<int> kanal = std::nullopt);
    /// Der Name, unter dem Export und Speichern vorschlagen (ME5 a): der Name der Loop-Datei, sonst der Titel, sonst der
    /// der geladenen MIDI-Datei, sonst „untitled“.
    [[nodiscard]] QString vorschlagName() const;
    /// Das Fenster; nullptr, solange es noch nie geoeffnet wurde.
    [[nodiscard]] ClipEffektFenster* effektFenster() const;

    // --- Freeze (Stufe 30g; Entscheide F2 a, F5 a, FZ4 a) ---------------------
    /// *Freeze clip* / *Unfreeze clip* fuer die markierten Clips — ein Undo-Schritt;
    /// beim Einfrieren rechnet ein Auftrag sofort im Hintergrund, was fehlt. false =
    /// kein Clip markiert, oder es aendert sich nichts.
    bool friereEin(bool einfrieren);
    /// Rechnet gerade ein Auftrag?
    [[nodiscard]] bool friert() const { return m_freeze != nullptr; }
    /// Warten, bis alle Auftraege fertig sind, und sie uebernehmen — blockiert. Fuer Tests.
    void warteAufFreeze();
    /// Was die Hinweiszeile beim Einfrieren sagt (FZ4 a D); leer = es rechnet nichts.
    [[nodiscard]] QString freezeHinweis() const;

    // --- Bounce (Stufe 15k-2, Entscheid WV7 a) -------------------------------------
    /// *Bounce to wave clip* fuer den Drum- oder Instrument-Clip an `ort`: rechnet im Hintergrund,
    /// legt die Datei als eigenes Sample ab und ersetzt den Clip — ein Undo-Schritt. false = nicht
    /// moeglich, oder es wird schon gebounct.
    bool bounce(ClipOrt ort);
    /// *Bounce again* am Wave-Clip `ort` (mit Herkunft): den Ursprungsclip mit dem jetzigen Muster
    /// neu rechnen; das Wave-Muster nennt danach die neue Datei.
    bool bounceErneut(ClipOrt ort);
    /// *Revert to source*: sofort, ein Undo-Schritt.
    bool quelleZurueck(ClipOrt ort);
    [[nodiscard]] bool bouncet() const { return m_bounce != nullptr; }
    /// Warten, bis der Bounce fertig ist, und ihn uebernehmen — blockiert. Fuer Tests.
    void warteAufBounce();
    /// Was beim letzten Bounce nicht gelang (Klaenge, die fehlten, ein veraenderter Clip); leer = nichts.
    [[nodiscard]] const QStringList& bounceBericht() const { return m_bounceBericht; }

private:
    void starteBounce(Loop rechnung, ClipOrt ort, QString wave);
    void pruefeBounce();
    void setupUI();
    void frageNachDatei();
    void frageNachTags();
    /// Datei und Fassung dem Rest des Programms melden (`loop/Offen.hpp`).
    void meldeStand();
    /// false = abgebrochen oder nicht geschrieben (dann mit Meldung).
    bool speichereMitDialog(bool unter);
    void zeigeDatei();
    void zeigeClip();
    void zeigeStand();
    void beimTakt();
    /// Der ganze Loop spielt allein: als laufenden Song melden — Songwechsel,
    /// „laeuft", Stelle (S127, Entscheid Patrik 7a). Endet das, gilt wieder der
    /// Song des Players (oder der des Composers, der den Ton uebernahm).
    void meldeSong();
    /// Das Anspielen beenden (falls eines laeuft): der Spieler haelt und bekommt den Loop zurueck.
    void beendeVorhoeren();
    /// Das laufende Anspielen nach `dauerMs` beenden (ein neuerer Ton laeuft weiter).
    void beendeVorhoerenNach(int dauerMs);
    /// Einen Ton einen Schlag lang spielen: ein Loop aus einem Muster wie
    /// `vorlage` mit dieser einen Note.
    bool spieleVor(const Muster& vorlage, int hoehe, int klingtMs = 0);
    /// Die Noten von `vorlage` einen Schlag lang spielen, jede an Schritt 0 (Stufe 24d).
    bool spieleVorNoten(const Muster& vorlage, int klingtMs);
    /// Einen Loop aus einem Muster „Preview" einmal anspielen; nach `dauerMs`
    /// haelt der Spieler wieder und bekommt den Loop des Panels zurueck.
    bool spieleAllein(const Muster& muster, int dauerMs);
    /// Dasselbe mit einem ganzen Loop, ab `startSchritt` (Stufe 35d: die ersten Takte einer MIDI-Spur).
    bool spieleAllein(const Loop& allein, int startSchritt, int dauerMs);
    /// Einen Loop ohne Datei zeigen (New, MIDI-Import); `gespeichert` = was als unveraendert gilt.
    void zeigeNeuen(const Loop& loop, const Loop& gespeichert);
    /// Das Fenster *Import MIDI* mit den Wegen des Anspielens; false = Cancel.
    bool fuehreMidiAus(MidiFenster& fenster);
    /// Was der Spieler spielt: der ganze Loop — oder, bei „Play pattern", ein
    /// Loop aus einem Kanal mit einem Clip dieses Musters.
    [[nodiscard]] Loop spielFassung();
    /// Die Rate, in der eingefroren wird: die der Engine (wie der Spieler), sonst 44100.
    [[nodiscard]] int freezeRate();
    /// Einen Auftrag fuer diese Clips starten — rechnet schon einer, kommen sie danach dran.
    void starteFreeze(std::vector<ClipOrt> orte);
    /// Ist der Auftrag fertig: Bericht uebernehmen, den naechsten starten, die Marken neu.
    void pruefeFreeze();
    /// Den Zustand der eingefrorenen Clips neu bestimmen (nach jeder Aenderung); was
    /// fehlt, obwohl unveraendert, wird neu gerechnet (F5 a) — ausser, es misslang gerade
    /// (bis zur naechsten Aenderung, `nachAenderung`).
    void bestimmeFreeze(bool nachAenderung = true);
    /// Die Marken der Achse aus dem Zustand und dem laufenden Auftrag — dazu die Sanduhren
    /// (Stufe 30h) nach Schwelle und Art aus den Settings.
    void zeigeFreezeMarken();
    /// Die Rechenzeit je Clip ohne Marke aus dem Tonspeicher (Stufe 30h, FZ6 a).
    void bestimmeZeiten();

    /// Permanent: ein Loop aus dem Audio Browser kommt auch an, wenn das Panel nie sichtbar war.
    IEventBus::SubscriberHandle m_ladeSubscription;
    IEventBus::SubscriberHandle m_vorhoerSubscription;  ///< ▶ im Dialog Import package (Publish, S125)
    IEventBus::SubscriberHandle m_importSubscription;   ///< nach einem Import neu lesen (S125)
    QPointer<DrumEditor> m_editor;
    QPointer<InstrumentEditor> m_instrumentEditor;
    QPointer<WaveEditor> m_waveEditor;  ///< Stufe 15e
    // --- Stufe 15k-1: Aufnahme in einen Wave-Clip
    QPointer<AufnahmeFenster> m_waveAufnahme;
    int m_aufnahmeKanal = -1;
    QString m_aufnahmeMuster;  ///< leer = ein neuer Clip; sonst das Muster, dessen Datei ersetzt wird
    bool spieleAufnahme(const Loop& fassung, int abspielTakt);
    void halteAufnahme();
    void nimmTake(const QString& nennung, int startTakt, int takte);
    QPointer<ClipEffektFenster> m_effekte;
    QPointer<MidiFenster> m_midi;  ///< solange es offen ist (Stufe 35d)
    int m_vorhoeren = 0;    ///< die Nummer des Tons, der gerade angespielt wird; 0 = keiner
    bool m_meldetSong = false;  ///< der Loop ist als laufender Song gemeldet (7a)
    TrackInfo m_gemeldet;       ///< so, wie er gemeldet ist
    int m_gemeldeteStelle = -1; ///< die zuletzt an den Bus gemeldete Stelle (ms)
    int m_stelleTakte = 0;
    int m_vorhoerNr = 0;
    /// Ein angespielter Ton, dessen Klang noch gerechnet wird (TV6 a): so lange klingt er,
    /// sobald er da ist; 0 = keiner wartet.
    int m_vorhoerDauerMs = 0;
    QString m_solo;       ///< das Muster, das allein spielt; leer = der ganze Loop
    float m_spitze = 0.0f;  ///< der groesste Betrag der Summe seit Play oder der letzten Aenderung

    Spieler m_spieler;
    Loop m_loop;         ///< was das Panel zeigt und spielt
    Loop m_gespeichert;  ///< was in der Datei steht (oder beim New entstand)
    QString m_datei;     ///< leer = noch nie gespeichert
    /// Die MIDI-Datei, aus der der Loop kam (ME5 a): *Save* schlaegt ihren Namen vor; nach dem ersten Speichern oder Laden
    /// einer anderen Datei leer.
    QString m_midiDatei;
    bool m_geladen = false;
    int m_ladung = 0;
    QStringList m_ladeBericht;  ///< was beim Lesen der Datei auffiel

    QLabel* m_dateiIcon = nullptr;  ///< das Datei-Icon der Loops vor dem Namen (S120, A2 a)
    QLabel* m_dateiZeile = nullptr;
    QPushButton* m_neu = nullptr;
    QPushButton* m_laden = nullptr;
    QPushButton* m_speichern = nullptr;
    QPushButton* m_speichernUnter = nullptr;
    QPushButton* m_publish = nullptr;
    QPushButton* m_exportieren = nullptr;  ///< Export audio... (WX8 a)
    QPushButton* m_exportMidi = nullptr;   ///< Export MIDI... (ME1 a)
    QPushButton* m_tags = nullptr;
    QPushButton* m_play = nullptr;
    QDoubleSpinBox* m_bpm = nullptr;
    QSpinBox* m_schlaege = nullptr;   ///< Beats per bar (Stufe 15a, RS1 a)
    QSpinBox* m_jeSchlag = nullptr;   ///< Steps per beat
    QDoubleSpinBox* m_swing = nullptr;
    QLabel* m_info = nullptr;
    QLabel* m_stelle = nullptr;
    QProgressBar* m_tonBalken = nullptr;  ///< LS1 a: Toene rechnen
    QPushButton* m_fit = nullptr;
    QCheckBox* m_mitlaufen = nullptr;  ///< Scroll with playhead (S127, W3 a)
    QCheckBox* m_limiter = nullptr;    ///< der Begrenzer am Ausgang (27e-3, LL7 a), gehoert zum Loop
    Taktachse* m_achse = nullptr;
    QLabel* m_clipZeile = nullptr;
    QLabel* m_hinweis = nullptr;
    QLabel* m_bericht = nullptr;
    QTimer* m_takt = nullptr;
    int m_startSchritt = 0;  ///< B4: wo Play beginnt

    std::unique_ptr<FreezeAuftrag> m_freeze;  ///< rechnet gerade (Stufe 30g); endet vor der Engine
    std::unique_ptr<BounceAuftrag> m_bounce;  ///< rechnet gerade (Stufe 15k-2); endet vor der Engine
    QString m_bounceWave;                     ///< *Bounce again*: dieses Wave-Muster; leer = ein neuer Bounce
    std::optional<Loop> m_bounceVorher;       ///< der Clip, wie er beim Start war (`clipDatei`) — aendert er sich, gilt der Bounce nicht
    QStringList m_bounceBericht;
    std::vector<ClipOrt> m_freezeWarte;       ///< kommen nach dem laufenden Auftrag dran
    std::map<std::pair<int, int>, FrozenZustand> m_freezeZustand;  ///< je eingefrorenem Clip
    QStringList m_freezeBericht;              ///< was beim letzten Einfrieren auffiel
    std::vector<ClipOrt> m_freezeMisslungen;  ///< nicht von selbst neu, bis sich etwas aendert
    std::map<std::pair<int, int>, ClipRechenzeit> m_freezeZeit;  ///< Rechenzeit je Clip, wo bekannt (30h; geschaetzt FZ9 a)
    std::uint64_t m_gelegtGesehen = ~std::uint64_t{0};   ///< `Tonspeicher::stand().gelegt` beim letzten Messen
    int m_zeitTakte = 0;  ///< FZ9 a: Takte seit dem letzten Messen — neu gemessen wird hoechstens etwa jede Sekunde
    int m_hinweisTakte = 0;                              ///< zaehlt Takte bis zum naechsten Blick in die Settings
};

}  // namespace lumi::loop
