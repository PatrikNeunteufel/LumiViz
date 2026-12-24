/**
 * @file AppConnection.hpp
 * @brief Composer: switch a composition on and off in the app
 *        (docs/ui/Composer_Konzept.md §12.2 seam N8, stage C2a)
 *
 * The File menu switches the Composer: **Open composition…** loads a
 * `.lvcomp`, puts the image source in the place of the renderer of the chain (seam
 * R3) and starts the clock; **Close composition** takes it away again — the
 * chain continues as before.
 *
 * The menu only reports the two events; the main window passes them on to
 * the functions here. Since C2b `composer/Sitzung` manages the loaded
 * composition, the switch Composer on and the transport; the functions here
 * are the way of the menu and of the startup to it.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "services/events/Event.hpp"

#include <QString>
#include <QStringList>

#include <string>

class QWidget;
class ServiceContainer;
class VisualizerWidget;

namespace lumi::composer
{

/// Menu File → Open composition… (`path` empty = file dialog).
struct OpenCompositionEvent : public Event
{
    EVENT_TYPE_NAME("OpenCompositionEvent")

    std::string path;

    OpenCompositionEvent() = default;
    explicit OpenCompositionEvent(std::string p) : path(std::move(p)) {}
};

/// Menu File → Close composition.
struct CloseCompositionEvent : public Event
{
    EVENT_TYPE_NAME("CloseCompositionEvent")
};

/// Is a composition currently supplying the image of this window?
[[nodiscard]] bool isCompositionRunning(const VisualizerWidget& widget);

/// Load a `.lvcomp`, switch the Composer on and play (unless the
/// setting "pauses at the start" is set). A composition already loaded
/// is replaced. false = the file is not a composition; everything stays as
/// it was. `report` names what was repaired and which files are missing.
bool startComposition(VisualizerWidget& widget, const QString& filePath,
                       QStringList* report = nullptr);

/// Composer off and the composition out of the panel — the renderer of the chain
/// supplies the image again.
void closeComposition(VisualizerWidget& widget);

/// Before replacing, closing or quitting (seam N10): if the loaded
/// composition has unsaved changes, a dialog asks Save / Discard /
/// Cancel (rule S89). true = continue. Without changes nothing is asked.
[[nodiscard]] bool mayReplaceComposition(VisualizerWidget& widget, QWidget* parent,
                                           const QString& title);

/// Save with a message on errors (C3b): to the loaded file — or, with
/// `alwaysAsk` or for a new composition without a file, after a
/// file dialog. false = cancelled or not written.
bool saveWithDialog(VisualizerWidget& widget, QWidget* parent, bool alwaysAsk);

/// Put a new, empty composition into the panel (C3b) — after the confirmation about
/// unsaved changes. false = cancelled.
bool beginComposition(VisualizerWidget& widget, QWidget* parent);

/// Is Effect Chain currently attached to a clip of the composition (Sync on Effect
/// Chain)? Then "Save Effect Chain" belongs to the Composer (seam N11).
[[nodiscard]] bool isClipChainBound(const VisualizerWidget& widget);

/// Save the chain of the clip to which Effect Chain is attached (seam N11,
/// Patrik's decision, S95): always with a file dialog and never over the original;
/// the clip then points to the new file. If further clips use the old
/// preset, a list with check boxes asks which ones change along. false =
/// cancelled or not written.
bool saveClipChain(VisualizerWidget& widget, QWidget* parent);

/// At the start of the app (seam N4): put the most recently loaded composition back into the
/// panel; with "Resume after restart" its state as well (concept §8). false = there
/// was none.
bool restoreComposition(VisualizerWidget& widget);

/// The measurement of the running composition as lines (times, renderers,
/// graphics memory); empty if none is running. The same lines are written
/// to the log by `closeComposition` before the image source goes.
[[nodiscard]] QStringList measurementOfComposition(VisualizerWidget& widget);

/// A transport command of the player panel, a hotkey or the menu (seam
/// N5, Patrik's decision, S96): if an audio channel of the Composer leads the player,
/// the command controls the whole Composer — Play / Pause, Stop (to the start),
/// Next / Previous (to the start of the next or previous song). true = the
/// Composer has taken it. false = it does not lead, or it is volume
/// or mute — then the command goes to the player as always.
[[nodiscard]] bool transport(TransportCommandEvent::Action action);

/// The mixer in which the songs of the composition run (seam N13, Patrik's
/// decision, S97: the visuals see the sum with the levels): if the
/// Composer leads audio, spectrum and waveform read it instead of the stream of the
/// player. `INVALID_STREAM` = the Composer leads no audio — then, as always,
/// the stream of the player.
[[nodiscard]] AudioStreamHandle audioMixer();

// --- The player panel while the Composer leads (seam N5, display; Patrik's
//     decision, S98): it shows the running song as "Composer - <Song>". It gets title,
//     position and "playing" via the events it listens to
//     anyway — the session sends them for the running song.

/// Does the Composer currently lead the audio?
[[nodiscard]] bool leadsAudio();
/// The positions in the pass of the loop `file` as the Composer is currently
/// playing it (ms) — for the markers in the Loop panel and in the editors (S127,
/// Patrik's decisions W1 a, W2 a): the loudest clip first, then the softer ones
/// (S130, W8 a). Empty = it is not playing it.
[[nodiscard]] std::vector<double> loopPositionsMs(const QString& file);
/// Does an axis scroll with the marker page-wise instead of continuously? The setting
/// of the Composer (S102), also for the Loop panel (S127, W3 a).
[[nodiscard]] bool followPlayheadPageWise();
/// Register with the loop what it needs to know from the Composer — the three questions
/// above (`loop/ComposerAbfragen`; S128, Patrik's decision N1 b: the loop
/// does not depend on the Composer). Once when the app is built up, before the panels.
void registerLoopQueries();
/// The running song and its state, for a panel that only becomes visible
/// now. `isLeading` false = the Composer leads no audio; then the player applies.
struct AudioState
{
    bool isLeading = false;
    bool running = false;   ///< the composition is running
    bool hasSong = false;  ///< a running song has already been reported
    TrackInfo song;
    int positionMs = 0;      ///< the position in it
    bool hasDisabled = false;   ///< there is only a switched-off clip at the position (S130, C1 c)
    TrackInfo out;         ///< dieser Clip
    int disabledPositionMs = 0;   ///< the position in it
};
/// For the player panel (S130, Patrik's decision C1 c): no song can be heard at the
/// position, but a switched-off audio clip lies there — the
/// panel shows it like the timeline with "(off)", the bar runs through it.
/// An event of its own, not a `TrackChangedEvent`: Tag View, karaoke,
/// lyrics and the position of the visuals stay with the last song played.
/// Arrives about ten times per second with the position; `clip.filePath` empty = there is
/// no longer one there, the panel shows again what was there before.
struct DisabledClipEvent : public Event
{
    EVENT_TYPE_NAME("ComposerAusgeschalteterClipEvent")

    TrackInfo clip;    ///< Title, artist, length as for a song
    int positionMs = 0;  ///< the position in it
};
[[nodiscard]] AudioState audioState();
/// A click into the bar of the player panel: in the running song to the
/// `share` (0…1) of its length — the Composer jumps to the position of the
/// composition at which this can be heard. true = the Composer leads the audio
/// and has taken the click (even if there was no song yet). false = it
/// does not lead; the click goes to the player as always.
[[nodiscard]] bool seekInSong(double share);

/// The mute button for the Player panel (seam N18, Patrik's decision, S101,
/// AM2: c): a finished button that toggles the mute of the app according to the
/// selected mute profile — the same as in the Composer panel. The caller puts
/// it into its layout.
[[nodiscard]] QWidget* createMuteButton(ServiceContainer& services, QWidget* parent);

/// The factor with which spectrum and waveform go to the visualizers (seam
/// N13 / N17, S101): below 1 only as long as the mute for announcements lowers the audio
/// AND its profile carries "Visuals follow". Otherwise exactly 1.
[[nodiscard]] float muteFactorForVisuals();

/// Is the Composer currently reporting what Effect Chain is attached to (seam N16, S101)?
/// True only while the session is sending a `VisualizerChangedEvent` — to a
/// clip, to nothing or back to the chain. The editors of the
/// karaoke layer ignore such messages: the layer belongs to the app.
[[nodiscard]] bool isReportingBinding();

/// The way of the menu: if the path is empty, ask for the file (last folder
/// under `composer/lastDir`), load, show messages. false = cancelled
/// or not loaded.
bool openComposition(VisualizerWidget& widget, QWidget* parent, const QString& filePath = {});

}  // namespace lumi::composer
