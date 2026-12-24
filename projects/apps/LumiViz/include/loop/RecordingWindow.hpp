/**
 * @file RecordingWindow.hpp
 * @brief Loop: the window "Record sample" — record a sample, listen to it on
 *        repeat, trim it and put it with the user samples
 *        (docs/audio/Loop_Konzept.md §4h, stage 11b; idea Patrik S115, sketch
 *        approved)
 *
 * **Top:** Input (the inputs of the audio engine; the loopback of the output is
 * labeled as such) and the level. **Record** and **Stop**, next to them how much
 * has been recorded ("3.2 s recorded · up to 30 s").
 * **Middle:** the recording as an image with two handles for start and end —
 * the gray part is dropped when saving; a blue line shows where playback currently
 * is. **Play** with the check box **Repeat** plays the section, on repeat if
 * wanted — the handles can be dragged meanwhile.
 * **Bottom:** **Trim silence at both ends**, **Normalize level**, **Cancel**,
 * **Save as...** and **Save**.
 *
 * Since stage 17 (§4k; decisions M1 a to M4 a, Patrik S119) the window also opens
 * an **existing** sample (`edit`) and is then called "Edit
 * sample – <Name>". **Save** replaces a user sample after a confirmation and is
 * otherwise gray — after a fresh recording, for a kit sound, for a file in
 * a free location. **Save as...** asks for a name and creates a new user sample;
 * it does not take a name in use.
 *
 * Recording and playing go through the `IAudioEngine` the window is given
 * (`setEngine`). Saving uses `saveRecording` (Recording.hpp) — `saved` names the
 * sample the way a layer refers to it.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Recording.hpp"
#include "loop/RecordingClock.hpp"  // Stage 15k-1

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

/// Plays a section of a recording as a source in the mixer — once or on repeat.
/// The section can be changed while it plays. At its ends it fades like `cutOut`,
/// so that what is heard is what will be saved.
class ExcerptSource : public IAudioGenerator
{
public:
    /// The recording and its sample rate, and the rate at which it is played.
    /// Only set while the source is not attached to any mixer.
    void setData(std::shared_ptr<const std::vector<float>> stereo, int rate, int outputRate);
    void setExcerpt(Excerpt excerpt);
    void setRepeat(bool on) { m_repeat.store(on); }
    /// Playback uses this factor (Normalize).
    void setGain(float factor) { m_factor.store(factor); }
    /// The ends at which to fade — as when saving.
    void setFades(Fades fades)
    {
        m_fadeFront.store(fades.front);
        m_fadeBack.store(fades.back);
    }
    /// From the start: the next block begins at the start of the section.
    void start();
    /// The position in the recording that was played last.
    [[nodiscard]] std::int64_t position() const { return m_position.load(); }
    /// Has the end of the section been reached (without repeat)?
    [[nodiscard]] bool done() const { return m_done.load(); }

    void render(float* out, int frames) override;

private:
    std::shared_ptr<const std::vector<float>> m_data;
    int m_rate = 0;
    double m_step = 1.0;  ///< samples of the recording per sample of the output
    std::atomic<std::int64_t> m_from{0};
    std::atomic<std::int64_t> m_to{0};
    std::atomic<bool> m_repeat{false};
    std::atomic<float> m_factor{1.0f};
    std::atomic<bool> m_fadeFront{true};
    std::atomic<bool> m_fadeBack{true};
    std::atomic<bool> m_new{false};
    std::atomic<bool> m_done{true};
    std::atomic<std::int64_t> m_position{0};
    double m_playPosition = 0.0;  ///< only in the audio thread
};

class RecordingWindow : public QWidget
{
    Q_OBJECT

public:
    explicit RecordingWindow(QWidget* parent = nullptr);
    ~RecordingWindow() override;

    /// The engine used for recording and playing; nullptr = none
    /// (Record and Play are off then). It must outlive the window, or be
    /// detached with nullptr beforehand.
    void setEngine(IAudioEngine* engine);
    /// From scratch: no recording, no sample, the inputs read again.
    void begin();

    /// Where does the content of the image come from?
    enum class Origin
    {
        Recording,      ///< recorded in this window, or nothing there yet
        Own,       ///< a user sample (`user:<name>`): Save replaces it
        Bundled,  ///< a kit sound (`kit:<name>`): write-protected
        File,         ///< an audio file in a free location: write-protected
    };
    /// **Edit...:** open an existing sample, referred to the way a layer does,
    /// with its decoded data. The whole sample is in the image, the handles at both
    /// ends, Trim silence and Normalize are off — opening and saving changes nothing.
    void edit(const QString& soundRef, std::vector<float> stereo, int rate);
    /// The sample that is open; empty = none (a fresh recording).
    [[nodiscard]] QString soundRef() const { return m_soundRef; }
    [[nodiscard]] Origin origin() const;
    /// Is a recording from this window in the image (and no longer what was opened)?
    [[nodiscard]] bool fresh() const { return m_fresh; }
    /// Is there something to lose: a fresh recording, a moved handle, Normalize?
    [[nodiscard]] bool changed() const;

    // --- What the controls trigger (also for tests) ---------------------------
    /// **Record.** false = no engine, no input, or it cannot be opened.
    bool startRecording();
    /// **Stop** (also: the recording ended by itself): what was recorded
    /// is in the image afterwards. false = none was running.
    bool stopRecording();
    [[nodiscard]] bool isRecording() const { return m_isRecording; }
    /// Set a finished recording as if it had just been recorded.
    void setRecording(std::vector<float> stereo, int rate);
    [[nodiscard]] std::int64_t frames() const;
    [[nodiscard]] int rate() const { return m_rate; }
    /// The section that will be saved.
    [[nodiscard]] Excerpt excerpt() const { return m_excerpt; }
    void setExcerpt(Excerpt excerpt);
    /// **Trim silence at both ends:** on = the section without the silence, off = the whole recording.
    void setWithoutSilence(bool on);
    void setNormalize(bool on);
    void setRepeat(bool on);
    /// **Play:** play the section. false = nothing recorded, no engine.
    bool play();
    void stop();
    [[nodiscard]] bool isPlaying() const { return m_mixer != INVALID_STREAM; }
    /// What would be saved: the section, faded, normalized if wanted.
    [[nodiscard]] std::vector<float> result() const;
    /// Where to fade: after a recording at both ends; for an opened sample
    /// only where a handle is no longer at the edge.
    [[nodiscard]] Fades fades() const;
    /// **Save** without confirmation: replace the user sample that is open.
    /// Empty = no user sample open (`origin`), nothing in the image, or
    /// cannot be written; otherwise the ref `user:<name>` — it is also emitted
    /// as `saved`, and the window closes.
    QString save();
    /// **Save as...** without a dialog: as a new user sample under this title.
    /// Empty = nothing in the image, the title does not yield a name, the name
    /// exists already, or cannot be written; otherwise like `save`.
    QString saveAs(const QString& title);
    /// What Save as... suggests as a name: after a recording "Recording",
    /// "Recording 2", …; for an opened sample "kick 2", "kick 3", …
    [[nodiscard]] QString suggestedTitle() const;
    /// The sentence with which Save asks: what is replaced, what is lost, and
    /// which user instruments play the sample (at most three by name, then
    /// "and n more").
    [[nodiscard]] QString replacePrompt() const;
    /// The line below the name in the dialog of Save as...: the file that will
    /// result — or why it does not work this way. `possible` says whether Save is on.
    [[nodiscard]] static QString fileLine(const QString& title, bool* possible = nullptr);
    /// The source that plays the section (for tests).
    [[nodiscard]] ExcerptSource& source() { return m_source; }
    /// One tick of the window — its timer calls it while recording or playing:
    /// amount and level of the recording, the position while playing; a recording
    /// or a playback that ended by itself is completed here.
    void bar();

    // --- Stage 15k-1 (SK15k-1 a A): recording into a wave clip, along with the running loop ---
    /// What the loop panel passes along for a recording into a wave clip.
    struct WaveRecording
    {
        Loop loop;               ///< the loop as it is
        WaveRecordingPlan plan;   ///< the defaults (start bar, count-in, length, click)
        QString output;         ///< the name of the output device (for the remembered latency)
        int rate = 0;            ///< the rate of the playback — recording uses it
        /// Play the loop `version` from `playbackBar`. false = not possible (the composer has the audio).
        std::function<bool(const Loop& version, int playbackBar)> play;
        /// Is it already playing audibly (the sounds are there)?
        std::function<bool()> ready;
        std::function<void()> stop;
        /// The clock of the playback (`LoopPlayer::clock`), readable in the audio and in the recording thread.
        std::function<std::int64_t()> clock;
    };
    /// The mode for wave clips: the row with start bar, count-in, length, click and
    /// latency, **Keep take** and **Discard** instead of Save. An empty window.
    void beginWaveClip(WaveRecording job);
    [[nodiscard]] bool waveMode() const { return m_wave.has_value(); }
    /// The defaults as they are in the row.
    [[nodiscard]] WaveRecordingPlan plan() const;
    void setPlan(const WaveRecordingPlan& plan);
    [[nodiscard]] double latencyMs() const;
    void setLatencyMs(double ms);
    /// *Measure latency...*: open the small window. `showWindow` false only fills it.
    bool openLatencyMeasurement(bool showWindow = true);
    [[nodiscard]] LatencyWindow* latencyWindow() const;
    /// The number of bars of the take in the image; 0 = none. A freely recorded one (MH2 a):
    /// its section, rounded up to whole bars.
    [[nodiscard]] int takeBars() const;
    /// What the strip says: count-in, recording, end.
    [[nodiscard]] QString stripText() const;
    /// **Keep take:** store as a user sample, report (`waveTakeKept`), close.
    /// Empty = no take in the image or cannot be written; otherwise the ref `user:<name>`.
    QString keepTake();
    /// **Discard:** discard the take.
    void discardTake();
    /// LD1 a: update the light — its timer calls this every 10 ms while something is running.
    void indicatorLightTick();
    [[nodiscard]] IndicatorLight indicatorLight() const { return m_indicatorLight; }

    /// The maximum length of a recording, in seconds.
    static constexpr double kMaxSeconds = 30.0;
    /// The maximum length of a take for a wave clip (set by Claude).
    static constexpr double kWaveMaxSeconds = kTakeMaxSeconds;
    /// A section never becomes shorter than this, in milliseconds.
    static constexpr double kExcerptMinMs = 10.0;

Q_SIGNALS:
    /// The sample is with the user samples and has this name (`user:<name>`).
    /// `trimmedFrontMs`: how much was cut off at the front compared with the opened
    /// sample, in milliseconds — whoever has an onset there moves it along (M3 a).
    /// Negative = it is a different recording.
    void saved(const QString& soundRef, double trimmedFrontMs);
    /// Stage 15k-1: a take has been stored (`user:<name>`) — it belongs into the loop from
    /// `startBar`, `bars` bars long.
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
    /// Store the result under this name, report, close.
    QString write(const QString& name);
    [[nodiscard]] std::int64_t minFrames() const;

    IAudioEngine* m_engine = nullptr;
    std::shared_ptr<const std::vector<float>> m_data;  ///< what is in the image, stereo
    int m_rate = 0;
    Excerpt m_excerpt;
    bool m_isRecording = false;
    bool m_saved = true;  ///< false = the image holds something that has not been saved this way yet
    QString m_soundRef;        ///< the opened sample; empty = none
    bool m_fresh = false;    ///< the image holds a recording from this window
    QString m_message;        ///< instead of the line "… recorded": why it did not work

    ExcerptSource m_source;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_sourceHandle = INVALID_STREAM;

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

    // --- Stage 15k-1: the mode for wave clips
    enum class WavePhase
    {
        Ready,    ///< nothing is running
        Waiting,    ///< the loop is loading or counting in; the recording starts as soon as it plays audibly
        Recording,     ///< recording is in progress
        Ending,     ///< Stop has been pressed: continue to the end of the bar (and of the latency)
    };
    bool startWave();
    void stopWave();
    void tickWave();
    void finishWave();
    /// MH2 a: *Nothing — record right away* — record like a sample, nothing plays.
    bool startFree();
    void stopFree();
    /// Trim silence and Normalize apply only to free recording; in time a take stays as it arrived.
    void updateCheckBoxes();
    /// Trim silence — for a freely recorded take only at the end: it starts on beat one (LD1 a).
    [[nodiscard]] Excerpt withoutSilenceHere() const;
    void setIndicatorLight(IndicatorLight indicatorLight);
    void showWave();
    [[nodiscard]] double barFramesNow() const;
    [[nodiscard]] std::int64_t latencyFrames() const;
    std::optional<WaveRecording> m_wave;
    WavePhase m_phase = WavePhase::Ready;
    RecordingVersion m_version;
    std::int64_t m_fromClock = 0;   ///< the take starts here, in the clock
    std::int64_t m_toClock = -1;  ///< it ends here; −1 = still open (until Stop)
    int m_takeBars = 0;
    bool m_takeFree = false;  ///< the take in the image was recorded freely (MH2 a)
    // free (LD1 a): samples of the recording; the count-in is the beginning, the take starts after it
    std::int64_t m_freeFrom = 0;
    std::int64_t m_freeTo = -1;  ///< −1 = until Stop; after Stop the end of the bar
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
    QLabel* m_headphones = nullptr;    ///< the hint below the input (MH1 a)
    QSpinBox* m_latency = nullptr;
    QLabel* m_latencyStatus = nullptr;
    QLabel* m_strip = nullptr;
    QPushButton* m_keep = nullptr;
    QPushButton* m_discard = nullptr;
};

}  // namespace lumi::loop
