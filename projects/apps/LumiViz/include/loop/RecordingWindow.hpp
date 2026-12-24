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

class CurveImage;
class LatencyWindow;

/// Spielt einen Ausschnitt einer Aufnahme als Quelle im Mixer — einmal oder
/// in Dauerschleife. Der Ausschnitt laesst sich aendern, waehrend sie spielt.
/// An seinen Enden blendet sie wie `schneideAus`, damit zu hoeren ist, was
/// gespeichert wird.
class ExcerptSource : public IAudioGenerator
{
public:
    /// Die Aufnahme und ihre Abtastrate, und die Rate, in der gespielt wird.
    /// Nur setzen, solange die Quelle in keinem Mixer haengt.
    void setData(std::shared_ptr<const std::vector<float>> stereo, int rate, int outputRate);
    void setExcerpt(Excerpt excerpt);
    void setRepeat(bool an) { m_repeat.store(an); }
    /// Mit diesem Faktor wird gespielt (Normalize).
    void setGain(float factor) { m_factor.store(factor); }
    /// An welchen Enden geblendet wird — wie beim Speichern.
    void setFades(Fades fades)
    {
        m_fadeFront.store(fades.front);
        m_fadeBack.store(fades.back);
    }
    /// Von vorn: der naechste Block beginnt am Anfang des Ausschnitts.
    void start();
    /// Die Stelle in der Aufnahme, an der zuletzt gespielt wurde.
    [[nodiscard]] std::int64_t position() const { return m_position.load(); }
    /// Am Ende des Ausschnitts angekommen (ohne Dauerschleife)?
    [[nodiscard]] bool done() const { return m_done.load(); }

    void render(float* out, int frames) override;

private:
    std::shared_ptr<const std::vector<float>> m_data;
    int m_rate = 0;
    double m_step = 1.0;  ///< Abtastwerte der Aufnahme je Abtastwert der Ausgabe
    std::atomic<std::int64_t> m_from{0};
    std::atomic<std::int64_t> m_to{0};
    std::atomic<bool> m_repeat{false};
    std::atomic<float> m_factor{1.0f};
    std::atomic<bool> m_fadeFront{true};
    std::atomic<bool> m_fadeBack{true};
    std::atomic<bool> m_new{false};
    std::atomic<bool> m_done{true};
    std::atomic<std::int64_t> m_position{0};
    double m_playPosition = 0.0;  ///< nur im Ton-Thread
};

class RecordingWindow : public QWidget
{
    Q_OBJECT

public:
    explicit RecordingWindow(QWidget* parent = nullptr);
    ~RecordingWindow() override;

    /// Die Engine, ueber die aufgenommen und gespielt wird; nullptr = keine
    /// (Record und Play sind dann aus). Sie muss das Fenster ueberleben, oder
    /// vorher mit nullptr abgemeldet werden.
    void setEngine(IAudioEngine* engine);
    /// Von vorn: keine Aufnahme, kein Sample, die Eingaenge neu gelesen.
    void begin();

    /// Woher stammt, was im Bild steht?
    enum class Origin
    {
        Recording,      ///< in diesem Fenster aufgenommen, oder noch nichts da
        Own,       ///< ein eigenes Sample (`user:<name>`): Save ersetzt es
        Bundled,  ///< ein Klang des Kits (`kit:<name>`): schreibgeschuetzt
        File,         ///< eine Tondatei an freiem Ort: schreibgeschuetzt
    };
    /// **Edit...:** ein bestehendes Sample oeffnen, wie eine Schicht es nennt,
    /// mit seinen dekodierten Daten. Das ganze Sample steht im Bild, die
    /// Griffe an beiden Enden, Trim silence und Normalize sind aus — oeffnen
    /// und speichern aendert nichts.
    void edit(const QString& soundRef, std::vector<float> stereo, int rate);
    /// Das Sample, das offen ist; leer = keins (eine frische Aufnahme).
    [[nodiscard]] QString soundRef() const { return m_soundRef; }
    [[nodiscard]] Origin origin() const;
    /// Ist im Bild eine Aufnahme aus diesem Fenster (und nicht mehr, was geoeffnet wurde)?
    [[nodiscard]] bool fresh() const { return m_fresh; }
    /// Gibt es etwas zu verlieren: eine frische Aufnahme, ein versetzter Griff, Normalize?
    [[nodiscard]] bool changed() const;

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    /// **Record.** false = keine Engine, kein Eingang, oder er laesst sich nicht oeffnen.
    bool startRecording();
    /// **Stop** (auch: die Aufnahme ist von selbst zu Ende): das Aufgenommene
    /// steht danach im Bild. false = es lief keine.
    bool stopRecording();
    [[nodiscard]] bool isRecording() const { return m_isRecording; }
    /// Eine fertige Aufnahme setzen, als waere sie eben aufgenommen.
    void setRecording(std::vector<float> stereo, int rate);
    [[nodiscard]] std::int64_t frames() const;
    [[nodiscard]] int rate() const { return m_rate; }
    /// Der Ausschnitt, der gespeichert wird.
    [[nodiscard]] Excerpt excerpt() const { return m_excerpt; }
    void setExcerpt(Excerpt excerpt);
    /// **Trim silence at both ends:** an = der Ausschnitt ohne die Stille, aus = die ganze Aufnahme.
    void setWithoutSilence(bool an);
    void setNormalize(bool an);
    void setRepeat(bool an);
    /// **Play:** den Ausschnitt spielen. false = nichts aufgenommen, keine Engine.
    bool play();
    void stop();
    [[nodiscard]] bool isPlaying() const { return m_mixer != INVALID_STREAM; }
    /// Was gespeichert wuerde: der Ausschnitt, geblendet, auf Wunsch normalisiert.
    [[nodiscard]] std::vector<float> result() const;
    /// Wo geblendet wird: nach einer Aufnahme an beiden Enden; an einem
    /// geoeffneten Sample nur dort, wo ein Griff nicht mehr am Rand steht.
    [[nodiscard]] Fades fades() const;
    /// **Save** ohne Rueckfrage: das eigene Sample ersetzen, das offen ist.
    /// Leer = kein eigenes Sample offen (`herkunft`), nichts im Bild, oder
    /// nicht zu schreiben; sonst die Nennung `user:<name>` — sie geht auch als
    /// `gespeichert` hinaus, und das Fenster schliesst.
    QString save();
    /// **Save as...** ohne Dialog: als neues eigenes Sample unter diesem Titel.
    /// Leer = nichts im Bild, aus dem Titel wird kein Name, den Namen gibt es
    /// schon, oder nicht zu schreiben; sonst wie `speichere`.
    QString saveAs(const QString& title);
    /// Was Save as... als Namen vorschlaegt: nach einer Aufnahme „Recording",
    /// „Recording 2", …; fuer ein geoeffnetes Sample „kick 2", „kick 3", …
    [[nodiscard]] QString suggestedTitle() const;
    /// Der Satz, mit dem Save nachfragt: was ersetzt wird, was verloren geht,
    /// und welche eigenen Instrumente das Sample spielen (hoechstens drei beim
    /// Namen, dann „and n more").
    [[nodiscard]] QString replacePrompt() const;
    /// Die Zeile unter dem Namen im Dialog von Save as...: die Datei, die
    /// daraus wird — oder warum es so nicht geht. `geht` sagt, ob Save an ist.
    [[nodiscard]] static QString fileLine(const QString& title, bool* possible = nullptr);
    /// Die Quelle, die den Ausschnitt spielt (fuer Tests).
    [[nodiscard]] ExcerptSource& source() { return m_source; }
    /// Ein Takt des Fensters — sein Zeitgeber ruft ihn, solange aufgenommen
    /// oder gespielt wird: Menge und Pegel der Aufnahme, die Stelle beim
    /// Spielen; eine Aufnahme oder ein Spielen, das von selbst zu Ende ging,
    /// wird hier abgeschlossen.
    void bar();

    // --- Stufe 15k-1 (SK15k-1 a A): Aufnahme in einen Wave-Clip, am laufenden Loop ---------
    /// Was das Loop-Panel fuer eine Aufnahme in einen Wave-Clip mitgibt.
    struct WaveRecording
    {
        Loop loop;               ///< der Loop, wie er ist
        WaveRecordingPlan plan;   ///< die Vorgaben (Starttakt, Einzaehlen, Laenge, Klick)
        QString output;         ///< der Name des Ausgabegeraets (fuer die gemerkte Latenz)
        int rate = 0;            ///< die Rate der Wiedergabe — in ihr wird aufgenommen
        /// Den Loop `fassung` ab `abspielTakt` spielen. false = es geht nicht (der Composer hat den Ton).
        std::function<bool(const Loop& version, int playbackBar)> play;
        /// Spielt er schon hoerbar (die Klaenge sind da)?
        std::function<bool()> ready;
        std::function<void()> stop;
        /// Die Uhr der Wiedergabe (`Spieler::uhr`), im Ton- und im Aufnahme-Thread lesbar.
        std::function<std::int64_t()> clock;
    };
    /// Der Modus fuer Wave-Clips: die Zeile mit Starttakt, Einzaehlen, Laenge, Klick und
    /// Latenz, statt Save **Keep take** und **Discard**. Ein leeres Fenster.
    void beginWaveClip(WaveRecording job);
    [[nodiscard]] bool waveMode() const { return m_wave.has_value(); }
    /// Die Vorgaben, wie sie in der Zeile stehen.
    [[nodiscard]] WaveRecordingPlan plan() const;
    void setPlan(const WaveRecordingPlan& plan);
    [[nodiscard]] double latencyMs() const;
    void setLatencyMs(double ms);
    /// *Measure latency...*: das kleine Fenster oeffnen. `zeigen` false fuellt es nur.
    bool openLatencyMeasurement(bool showWindow = true);
    [[nodiscard]] LatencyWindow* latencyWindow() const;
    /// So viele Takte hat der Take im Bild; 0 = keiner. Ein frei aufgenommener (MH2 a):
    /// sein Ausschnitt, aufgerundet auf ganze Takte.
    [[nodiscard]] int takeBars() const;
    /// Was der Streifen sagt: Einzaehlen, Aufnahme, Ende.
    [[nodiscard]] QString stripText() const;
    /// **Keep take:** als eigenes Sample ablegen, melden (`waveTakeBehalten`), schliessen.
    /// Leer = kein Take im Bild oder nicht zu schreiben; sonst die Nennung `user:<name>`.
    QString keepTake();
    /// **Discard:** den Take verwerfen.
    void discardTake();
    /// LD1 a: die Leuchte neu stellen — ihr Zeitgeber ruft das alle 10 ms, solange etwas laeuft.
    void indicatorLightTick();
    [[nodiscard]] IndicatorLight indicatorLight() const { return m_indicatorLight; }

    /// So lang darf eine Aufnahme hoechstens sein, in Sekunden.
    static constexpr double kMaxSeconds = 30.0;
    /// So lang darf ein Take fuer einen Wave-Clip hoechstens sein (von Claude gesetzt).
    static constexpr double kWaveMaxSeconds = kTakeMaxSeconds;
    /// Kuerzer als das wird ein Ausschnitt nicht, in Millisekunden.
    static constexpr double kExcerptMinMs = 10.0;

Q_SIGNALS:
    /// Das Sample liegt bei den eigenen Samples und heisst so (`user:<name>`).
    /// `vornWegMs`: so viel ist gegenueber dem geoeffneten Sample vorn
    /// weggeschnitten, in Millisekunden — wer dort einen Einsatz stehen hat,
    /// zieht ihn mit (M3 a). Negativ = es ist eine andere Aufnahme.
    void saved(const QString& soundRef, double trimmedFrontMs);
    /// Stufe 15k-1: ein Take ist abgelegt (`user:<name>`) — er gehoert ab `startTakt` in den
    /// Loop, `takte` Takte lang.
    void waveTakeKept(const QString& soundRef, int startBar, int bars);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUI();
    void readInputs();
    void showAll();
    void showImage();
    void askAndSave();
    void askAndSaveAs();
    /// Das Ergebnis unter diesem Namen ablegen, melden, schliessen.
    QString write(const QString& name);
    [[nodiscard]] std::int64_t minFrames() const;

    IAudioEngine* m_engine = nullptr;
    std::shared_ptr<const std::vector<float>> m_data;  ///< was im Bild steht, Stereo
    int m_rate = 0;
    Excerpt m_excerpt;
    bool m_isRecording = false;
    bool m_saved = true;  ///< false = im Bild steht etwas, das so noch nicht gespeichert ist
    QString m_soundRef;        ///< das geoeffnete Sample; leer = keins
    bool m_fresh = false;    ///< im Bild steht eine Aufnahme aus diesem Fenster
    QString m_message;        ///< statt der Zeile „… recorded": warum es nicht ging

    ExcerptSource m_source;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_quellHandle = INVALID_STREAM;

    QComboBox* m_input = nullptr;
    QProgressBar* m_level = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_stop = nullptr;
    QLabel* m_status = nullptr;
    CurveImage* m_image = nullptr;
    QLabel* m_hint = nullptr;
    QPushButton* m_play = nullptr;
    QCheckBox* m_repeat = nullptr;
    QLabel* m_trimmed = nullptr;
    QCheckBox* m_withoutSilence = nullptr;
    QCheckBox* m_normal = nullptr;
    QPushButton* m_saveAs = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_publish = nullptr;
    QTimer* m_tickTimer = nullptr;

    // --- Stufe 15k-1: der Modus fuer Wave-Clips
    enum class WavePhase
    {
        Ready,    ///< nichts laeuft
        Waiting,    ///< der Loop laedt oder zaehlt ein; die Aufnahme beginnt, sobald er hoerbar spielt
        Recording,     ///< es wird aufgenommen
        Ending,     ///< Stop ist gedrueckt: bis zum Ende des Takts (und der Latenz) weiter
    };
    bool startWave();
    void stopWave();
    void tickWave();
    void finishWave();
    /// MH2 a: *Nothing — record right away* — aufnehmen wie ein Sample, nichts spielt.
    bool startFree();
    void stopFree();
    /// Trim silence und Normalize gelten nur frei; im Takt bleibt ein Take, wie er ankam.
    void updateCheckBoxes();
    /// Trim silence — bei einem frei aufgenommenen Take nur hinten: er beginnt auf der Eins (LD1 a).
    [[nodiscard]] Excerpt withoutSilenceHere() const;
    void setIndicatorLight(IndicatorLight indicatorLight);
    void showWave();
    [[nodiscard]] double barFramesNow() const;
    [[nodiscard]] std::int64_t latencyFrames() const;
    std::optional<WaveRecording> m_wave;
    WavePhase m_phase = WavePhase::Ready;
    RecordingVersion m_version;
    std::int64_t m_fromClock = 0;   ///< hier beginnt der Take, in der Uhr
    std::int64_t m_toClock = -1;  ///< hier endet er; −1 = noch offen (bis Stop)
    int m_takeBars = 0;
    bool m_takeFree = false;  ///< der Take im Bild ist frei aufgenommen (MH2 a)
    // frei (LD1 a): Abtastwerte der Aufnahme; das Einzaehlen ist der Anfang, der Take beginnt danach
    std::int64_t m_freeFrom = 0;
    std::int64_t m_freeTo = -1;  ///< −1 = bis Stop; nach Stop das Ende des Takts
    QLabel* m_indicatorLightImage = nullptr;
    QTimer* m_indicatorLightTick = nullptr;
    QElapsedTimer m_time;
    SmoothClock m_smooth;
    IndicatorLight m_indicatorLight = IndicatorLight::Off;
    QPointer<LatencyWindow> m_latencyWindow;
    QWidget* m_waveRow = nullptr;
    QSpinBox* m_startBar = nullptr;
    QComboBox* m_countIn = nullptr;
    QComboBox* m_length = nullptr;
    QComboBox* m_monitor = nullptr;  ///< *Play while recording* (MH1 a)
    QLabel* m_headphones = nullptr;    ///< der Hinweis unter dem Eingang (MH1 a)
    QSpinBox* m_latency = nullptr;
    QLabel* m_latencyStatus = nullptr;
    QLabel* m_strip = nullptr;
    QPushButton* m_keep = nullptr;
    QPushButton* m_discard = nullptr;
};

}  // namespace lumi::loop
