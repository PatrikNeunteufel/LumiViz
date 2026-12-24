/**
 * @file AufnahmeFenster.hpp
 * @brief Loop: das Fenster „Record sample" — ein Sample aufnehmen, in
 *        Dauerschleife anhoeren, zuschneiden und zu den eigenen Samples legen
 *        (docs/audio/Loop_Konzept.md §4h, Stufe 11b; Idee Patrik S115, Skizze
 *        gebilligt)
 *
 * **Oben:** Input (die Eingaenge der Audio-Engine; der Mitschnitt der Ausgabe
 * ist als solcher bezeichnet) und der Pegel. **Record** und **Stop**, daneben
 * wie viel aufgenommen ist („3.2 s recorded · up to 30 s").
 * **Mitte:** die Aufnahme als Bild mit zwei Griffen fuer Anfang und Ende —
 * das Graue faellt beim Speichern weg; eine blaue Linie zeigt, wo gerade
 * gespielt wird. **Play** mit dem Haken **Repeat** spielt den Ausschnitt, auf
 * Wunsch in Dauerschleife — die Griffe lassen sich dabei ziehen.
 * **Unten:** **Trim silence at both ends**, **Normalize level**, **Cancel**,
 * **Save as...** und **Save**.
 *
 * Seit Stufe 17 (§4k; Entscheide M1 a bis M4 a, Patrik S119) oeffnet das
 * Fenster auch ein **bestehendes** Sample (`bearbeite`) und heisst dann „Edit
 * sample – <Name>". **Save** ersetzt ein eigenes Sample nach einer Rueckfrage
 * und ist sonst grau — nach einer frischen Aufnahme, bei einem Klang des Kits,
 * bei einer Datei an freiem Ort. **Save as...** fragt nach einem Namen und
 * legt ein neues eigenes Sample an; einen vergebenen Namen nimmt es nicht.
 *
 * Aufgenommen und gespielt wird ueber die `IAudioEngine`, die das Fenster
 * genannt bekommt (`setEngine`). Gespeichert wird mit `speichereAufnahme`
 * (Aufnahme.hpp) — `gespeichert` nennt das Sample, wie eine Schicht es nennt.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Recording.hpp"
#include "loop/RecordingClock.hpp"  // Stufe 15k-1

#include <QElapsedTimer>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTimer;

namespace lumi::loop
{

class KurvenBild;
class LatenzFenster;

/// Spielt einen Ausschnitt einer Aufnahme als Quelle im Mixer — einmal oder
/// in Dauerschleife. Der Ausschnitt laesst sich aendern, waehrend sie spielt.
/// An seinen Enden blendet sie wie `schneideAus`, damit zu hoeren ist, was
/// gespeichert wird.
class AusschnittQuelle : public IAudioGenerator
{
public:
    /// Die Aufnahme und ihre Abtastrate, und die Rate, in der gespielt wird.
    /// Nur setzen, solange die Quelle in keinem Mixer haengt.
    void setzeDaten(std::shared_ptr<const std::vector<float>> stereo, int rate, int ausgabeRate);
    void setzeAusschnitt(Ausschnitt ausschnitt);
    void setzeWiederholen(bool an) { m_wiederholen.store(an); }
    /// Mit diesem Faktor wird gespielt (Normalize).
    void setzeVerstaerkung(float faktor) { m_faktor.store(faktor); }
    /// An welchen Enden geblendet wird — wie beim Speichern.
    void setzeBlenden(Blenden blenden)
    {
        m_blendeVorn.store(blenden.vorn);
        m_blendeHinten.store(blenden.hinten);
    }
    /// Von vorn: der naechste Block beginnt am Anfang des Ausschnitts.
    void starte();
    /// Die Stelle in der Aufnahme, an der zuletzt gespielt wurde.
    [[nodiscard]] std::int64_t stelle() const { return m_stelle.load(); }
    /// Am Ende des Ausschnitts angekommen (ohne Dauerschleife)?
    [[nodiscard]] bool fertig() const { return m_fertig.load(); }

    void render(float* out, int frames) override;

private:
    std::shared_ptr<const std::vector<float>> m_daten;
    int m_rate = 0;
    double m_schritt = 1.0;  ///< Abtastwerte der Aufnahme je Abtastwert der Ausgabe
    std::atomic<std::int64_t> m_von{0};
    std::atomic<std::int64_t> m_bis{0};
    std::atomic<bool> m_wiederholen{false};
    std::atomic<float> m_faktor{1.0f};
    std::atomic<bool> m_blendeVorn{true};
    std::atomic<bool> m_blendeHinten{true};
    std::atomic<bool> m_neu{false};
    std::atomic<bool> m_fertig{true};
    std::atomic<std::int64_t> m_stelle{0};
    double m_ort = 0.0;  ///< nur im Ton-Thread
};

class AufnahmeFenster : public QWidget
{
    Q_OBJECT

public:
    explicit AufnahmeFenster(QWidget* parent = nullptr);
    ~AufnahmeFenster() override;

    /// Die Engine, ueber die aufgenommen und gespielt wird; nullptr = keine
    /// (Record und Play sind dann aus). Sie muss das Fenster ueberleben, oder
    /// vorher mit nullptr abgemeldet werden.
    void setEngine(IAudioEngine* engine);
    /// Von vorn: keine Aufnahme, kein Sample, die Eingaenge neu gelesen.
    void beginne();

    /// Woher stammt, was im Bild steht?
    enum class Herkunft
    {
        Aufnahme,      ///< in diesem Fenster aufgenommen, oder noch nichts da
        Eigenes,       ///< ein eigenes Sample (`user:<name>`): Save ersetzt es
        Mitgeliefert,  ///< ein Klang des Kits (`kit:<name>`): schreibgeschuetzt
        Datei,         ///< eine Tondatei an freiem Ort: schreibgeschuetzt
    };
    /// **Edit...:** ein bestehendes Sample oeffnen, wie eine Schicht es nennt,
    /// mit seinen dekodierten Daten. Das ganze Sample steht im Bild, die
    /// Griffe an beiden Enden, Trim silence und Normalize sind aus — oeffnen
    /// und speichern aendert nichts.
    void bearbeite(const QString& nennung, std::vector<float> stereo, int rate);
    /// Das Sample, das offen ist; leer = keins (eine frische Aufnahme).
    [[nodiscard]] QString nennung() const { return m_nennung; }
    [[nodiscard]] Herkunft herkunft() const;
    /// Ist im Bild eine Aufnahme aus diesem Fenster (und nicht mehr, was geoeffnet wurde)?
    [[nodiscard]] bool frisch() const { return m_frisch; }
    /// Gibt es etwas zu verlieren: eine frische Aufnahme, ein versetzter Griff, Normalize?
    [[nodiscard]] bool geaendert() const;

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    /// **Record.** false = keine Engine, kein Eingang, oder er laesst sich nicht oeffnen.
    bool starteAufnahme();
    /// **Stop** (auch: die Aufnahme ist von selbst zu Ende): das Aufgenommene
    /// steht danach im Bild. false = es lief keine.
    bool stoppeAufnahme();
    [[nodiscard]] bool nimmtAuf() const { return m_nimmtAuf; }
    /// Eine fertige Aufnahme setzen, als waere sie eben aufgenommen.
    void setzeAufnahme(std::vector<float> stereo, int rate);
    [[nodiscard]] std::int64_t frames() const;
    [[nodiscard]] int rate() const { return m_rate; }
    /// Der Ausschnitt, der gespeichert wird.
    [[nodiscard]] Ausschnitt ausschnitt() const { return m_ausschnitt; }
    void setzeAusschnitt(Ausschnitt ausschnitt);
    /// **Trim silence at both ends:** an = der Ausschnitt ohne die Stille, aus = die ganze Aufnahme.
    void setzeOhneStille(bool an);
    void setzeNormalisieren(bool an);
    void setzeWiederholen(bool an);
    /// **Play:** den Ausschnitt spielen. false = nichts aufgenommen, keine Engine.
    bool spiele();
    void halte();
    [[nodiscard]] bool spielt() const { return m_mixer != INVALID_STREAM; }
    /// Was gespeichert wuerde: der Ausschnitt, geblendet, auf Wunsch normalisiert.
    [[nodiscard]] std::vector<float> ergebnis() const;
    /// Wo geblendet wird: nach einer Aufnahme an beiden Enden; an einem
    /// geoeffneten Sample nur dort, wo ein Griff nicht mehr am Rand steht.
    [[nodiscard]] Blenden blenden() const;
    /// **Save** ohne Rueckfrage: das eigene Sample ersetzen, das offen ist.
    /// Leer = kein eigenes Sample offen (`herkunft`), nichts im Bild, oder
    /// nicht zu schreiben; sonst die Nennung `user:<name>` — sie geht auch als
    /// `gespeichert` hinaus, und das Fenster schliesst.
    QString speichere();
    /// **Save as...** ohne Dialog: als neues eigenes Sample unter diesem Titel.
    /// Leer = nichts im Bild, aus dem Titel wird kein Name, den Namen gibt es
    /// schon, oder nicht zu schreiben; sonst wie `speichere`.
    QString speichereAls(const QString& titel);
    /// Was Save as... als Namen vorschlaegt: nach einer Aufnahme „Recording",
    /// „Recording 2", …; fuer ein geoeffnetes Sample „kick 2", „kick 3", …
    [[nodiscard]] QString vorschlagTitel() const;
    /// Der Satz, mit dem Save nachfragt: was ersetzt wird, was verloren geht,
    /// und welche eigenen Instrumente das Sample spielen (hoechstens drei beim
    /// Namen, dann „and n more").
    [[nodiscard]] QString ersetzenFrage() const;
    /// Die Zeile unter dem Namen im Dialog von Save as...: die Datei, die
    /// daraus wird — oder warum es so nicht geht. `geht` sagt, ob Save an ist.
    [[nodiscard]] static QString dateiZeile(const QString& titel, bool* geht = nullptr);
    /// Die Quelle, die den Ausschnitt spielt (fuer Tests).
    [[nodiscard]] AusschnittQuelle& quelle() { return m_quelle; }
    /// Ein Takt des Fensters — sein Zeitgeber ruft ihn, solange aufgenommen
    /// oder gespielt wird: Menge und Pegel der Aufnahme, die Stelle beim
    /// Spielen; eine Aufnahme oder ein Spielen, das von selbst zu Ende ging,
    /// wird hier abgeschlossen.
    void takt();

    // --- Stufe 15k-1 (SK15k-1 a A): Aufnahme in einen Wave-Clip, am laufenden Loop ---------
    /// Was das Loop-Panel fuer eine Aufnahme in einen Wave-Clip mitgibt.
    struct WaveAufnahme
    {
        Loop loop;               ///< der Loop, wie er ist
        WaveAufnahmePlan plan;   ///< die Vorgaben (Starttakt, Einzaehlen, Laenge, Klick)
        QString ausgang;         ///< der Name des Ausgabegeraets (fuer die gemerkte Latenz)
        int rate = 0;            ///< die Rate der Wiedergabe — in ihr wird aufgenommen
        /// Den Loop `fassung` ab `abspielTakt` spielen. false = es geht nicht (der Composer hat den Ton).
        std::function<bool(const Loop& fassung, int abspielTakt)> spiele;
        /// Spielt er schon hoerbar (die Klaenge sind da)?
        std::function<bool()> bereit;
        std::function<void()> halte;
        /// Die Uhr der Wiedergabe (`Spieler::uhr`), im Ton- und im Aufnahme-Thread lesbar.
        std::function<std::int64_t()> uhr;
    };
    /// Der Modus fuer Wave-Clips: die Zeile mit Starttakt, Einzaehlen, Laenge, Klick und
    /// Latenz, statt Save **Keep take** und **Discard**. Ein leeres Fenster.
    void beginneWaveClip(WaveAufnahme auftrag);
    [[nodiscard]] bool waveModus() const { return m_wave.has_value(); }
    /// Die Vorgaben, wie sie in der Zeile stehen.
    [[nodiscard]] WaveAufnahmePlan plan() const;
    void setzePlan(const WaveAufnahmePlan& plan);
    [[nodiscard]] double latenzMs() const;
    void setzeLatenzMs(double ms);
    /// *Measure latency...*: das kleine Fenster oeffnen. `zeigen` false fuellt es nur.
    bool oeffneLatenzmessung(bool zeigen = true);
    [[nodiscard]] LatenzFenster* latenzFenster() const;
    /// So viele Takte hat der Take im Bild; 0 = keiner. Ein frei aufgenommener (MH2 a):
    /// sein Ausschnitt, aufgerundet auf ganze Takte.
    [[nodiscard]] int takeTakte() const;
    /// Was der Streifen sagt: Einzaehlen, Aufnahme, Ende.
    [[nodiscard]] QString streifenText() const;
    /// **Keep take:** als eigenes Sample ablegen, melden (`waveTakeBehalten`), schliessen.
    /// Leer = kein Take im Bild oder nicht zu schreiben; sonst die Nennung `user:<name>`.
    QString behalteTake();
    /// **Discard:** den Take verwerfen.
    void verwirfTake();
    /// LD1 a: die Leuchte neu stellen — ihr Zeitgeber ruft das alle 10 ms, solange etwas laeuft.
    void leuchtTakt();
    [[nodiscard]] Leuchte leuchte() const { return m_leuchte; }

    /// So lang darf eine Aufnahme hoechstens sein, in Sekunden.
    static constexpr double kHoechstensSekunden = 30.0;
    /// So lang darf ein Take fuer einen Wave-Clip hoechstens sein (von Claude gesetzt).
    static constexpr double kWaveHoechstensSekunden = kTakeHoechstensSekunden;
    /// Kuerzer als das wird ein Ausschnitt nicht, in Millisekunden.
    static constexpr double kAusschnittMinMs = 10.0;

Q_SIGNALS:
    /// Das Sample liegt bei den eigenen Samples und heisst so (`user:<name>`).
    /// `vornWegMs`: so viel ist gegenueber dem geoeffneten Sample vorn
    /// weggeschnitten, in Millisekunden — wer dort einen Einsatz stehen hat,
    /// zieht ihn mit (M3 a). Negativ = es ist eine andere Aufnahme.
    void gespeichert(const QString& nennung, double vornWegMs);
    /// Stufe 15k-1: ein Take ist abgelegt (`user:<name>`) — er gehoert ab `startTakt` in den
    /// Loop, `takte` Takte lang.
    void waveTakeBehalten(const QString& nennung, int startTakt, int takte);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUI();
    void liesEingaenge();
    void zeigeAlles();
    void zeigeBild();
    void frageUndSpeichere();
    void frageUndSpeichereAls();
    /// Das Ergebnis unter diesem Namen ablegen, melden, schliessen.
    QString schreibe(const QString& name);
    [[nodiscard]] std::int64_t minFrames() const;

    IAudioEngine* m_engine = nullptr;
    std::shared_ptr<const std::vector<float>> m_daten;  ///< was im Bild steht, Stereo
    int m_rate = 0;
    Ausschnitt m_ausschnitt;
    bool m_nimmtAuf = false;
    bool m_gesichert = true;  ///< false = im Bild steht etwas, das so noch nicht gespeichert ist
    QString m_nennung;        ///< das geoeffnete Sample; leer = keins
    bool m_frisch = false;    ///< im Bild steht eine Aufnahme aus diesem Fenster
    QString m_meldung;        ///< statt der Zeile „… recorded": warum es nicht ging

    AusschnittQuelle m_quelle;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_quellHandle = INVALID_STREAM;

    QComboBox* m_eingang = nullptr;
    QProgressBar* m_pegel = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_stop = nullptr;
    QLabel* m_stand = nullptr;
    KurvenBild* m_bild = nullptr;
    QLabel* m_hinweis = nullptr;
    QPushButton* m_play = nullptr;
    QCheckBox* m_wiederholen = nullptr;
    QLabel* m_schnitt = nullptr;
    QCheckBox* m_ohneStille = nullptr;
    QCheckBox* m_normal = nullptr;
    QPushButton* m_sichernAls = nullptr;
    QPushButton* m_sichern = nullptr;
    QPushButton* m_publish = nullptr;
    QTimer* m_takt = nullptr;

    // --- Stufe 15k-1: der Modus fuer Wave-Clips
    enum class WavePhase
    {
        Bereit,    ///< nichts laeuft
        Wartet,    ///< der Loop laedt oder zaehlt ein; die Aufnahme beginnt, sobald er hoerbar spielt
        Nimmt,     ///< es wird aufgenommen
        Endet,     ///< Stop ist gedrueckt: bis zum Ende des Takts (und der Latenz) weiter
    };
    bool starteWave();
    void stoppeWave();
    void taktWave();
    void beendeWave();
    /// MH2 a: *Nothing — record right away* — aufnehmen wie ein Sample, nichts spielt.
    bool starteFrei();
    void stoppeFrei();
    /// Trim silence und Normalize gelten nur frei; im Takt bleibt ein Take, wie er ankam.
    void richteHaken();
    /// Trim silence — bei einem frei aufgenommenen Take nur hinten: er beginnt auf der Eins (LD1 a).
    [[nodiscard]] Ausschnitt ohneStilleHier() const;
    void setzeLeuchte(Leuchte leuchte);
    void zeigeWave();
    [[nodiscard]] double taktFramesJetzt() const;
    [[nodiscard]] std::int64_t latenzFrames() const;
    std::optional<WaveAufnahme> m_wave;
    WavePhase m_phase = WavePhase::Bereit;
    Aufnahmefassung m_fassung;
    std::int64_t m_vonUhr = 0;   ///< hier beginnt der Take, in der Uhr
    std::int64_t m_bisUhr = -1;  ///< hier endet er; −1 = noch offen (bis Stop)
    int m_takeTakte = 0;
    bool m_takeFrei = false;  ///< der Take im Bild ist frei aufgenommen (MH2 a)
    // frei (LD1 a): Abtastwerte der Aufnahme; das Einzaehlen ist der Anfang, der Take beginnt danach
    std::int64_t m_freiVon = 0;
    std::int64_t m_freiBis = -1;  ///< −1 = bis Stop; nach Stop das Ende des Takts
    QLabel* m_leuchtBild = nullptr;
    QTimer* m_leuchtTakt = nullptr;
    QElapsedTimer m_zeit;
    GlatteUhr m_glatt;
    Leuchte m_leuchte = Leuchte::Aus;
    QPointer<LatenzFenster> m_latenzFenster;
    QWidget* m_waveZeile = nullptr;
    QSpinBox* m_startTakt = nullptr;
    QComboBox* m_einzaehlen = nullptr;
    QComboBox* m_laenge = nullptr;
    QComboBox* m_mithoeren = nullptr;  ///< *Play while recording* (MH1 a)
    QLabel* m_kopfhoerer = nullptr;    ///< der Hinweis unter dem Eingang (MH1 a)
    QSpinBox* m_latenz = nullptr;
    QLabel* m_latenzStand = nullptr;
    QLabel* m_streifen = nullptr;
    QPushButton* m_behalten = nullptr;
    QPushButton* m_verwerfen = nullptr;
};

}  // namespace lumi::loop
