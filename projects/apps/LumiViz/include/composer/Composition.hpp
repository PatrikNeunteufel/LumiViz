/**
 * @file Composition.hpp
 * @brief Composer: the data model of a composition and the file `.lvcomp`
 *        (docs/ui/Composer_Konzept.md §6, stage C1b)
 *
 * A composition is a timeline in milliseconds with channels; the channels hold
 * clips. A clip in a visual channel links to a preset file (`.avs`, `.milk`,
 * `.lvfx`, `.lvfx2`), one in an audio channel to a song (C5) — nothing is
 * embedded (decision Patrik S60). No Qt widget, no GL, no audio engine: a pure
 * model.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Mixer.hpp"
#include "composer/LevelShape.hpp"
#include "UI/widgets/ColorSeries.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace lumi::composer
{

/// A fade on the clip: the configured duration and the shape. The side (start
/// or end) determines the direction.
struct ClipFade
{
    std::int64_t durationMs = 0;  ///< configured; 0 = no fade on this side
    LevelShape shape = simpleFade();
};

/// A segment in the middle of the clip: placement and extent as configured, plus the shape.
struct ClipSegment
{
    double placement = 0.5;         ///< center of the segment as a share of the clip length, from the start of the clip
    std::int64_t extentMs = 0;  ///< configured
    bool flipped = false;      ///< mirrored at the x axis: top and bottom swapped
    LevelShape shape = dip();
};

/// A point of the level curve as `.lvcomp` carried it until S95 (field `levels`):
/// time in the clip, level, shape of the section up to the next point.
struct OldPoint
{
    std::int64_t timeMs = 0;
    double level = 1.0;
    CurveShape shape = CurveShape::Linear;
    BezierHandles bezier = kDefaultBezier;
};

/// Limits of the gain of an audio clip in dB (Composer_Konzept §9g, L1 a).
inline constexpr double kGainMinDb = -24.0;
inline constexpr double kGainMaxDb = 24.0;

/// A clip on the timeline — ONE type for image and audio (decision Patrik S96,
/// C5): both have a start and an end, both the same level curve with the same
/// presets. What it is, is determined by the channel it lies in
/// (`Channel::art`): in a visual channel a preset file whose image is mixed with
/// `mixMode`; in an audio channel a song that plays from `onsetMs` and whose
/// level is the volume.
struct Clip
{
    QString file;  ///< preset or song, absolute (in the file relative to the `.lvcomp` where possible)
    std::int64_t startMs = 0;
    std::int64_t endMs = 0;  ///< exclusive: the clip runs in [start, end)
    MixMode mixMode = MixMode::Normal;  ///< image only
    /// Off (decision Patrik S126, D1 c): the clip stays in the timeline and can be
    /// edited, but does not play — no audio, no image, no running song, no target
    /// for Next / Previous; like a disabled channel.
    bool on = true;

    // --- audio only ------------------------------------------------------------
    /// The clip starts from this position in the song. When the left edge is
    /// dragged, the onset moves along — the rest stays where it was heard.
    std::int64_t onsetMs = 0;
    /// Length of the song; 0 = unknown. The clip cannot be dragged beyond it.
    std::int64_t sourceMs = 0;
    /// Gain of the audio in dB, `kGainMinDb`…`kGainMaxDb` (decision Patrik S126,
    /// L1 a): separate from the level curve, which stays 0…1. What is heard is
    /// file × gain × level curve; 0 = as loud as the file.
    double gainDb = 0.0;
    /// `gainDb` as a factor on the amplitude (0 dB = 1).
    [[nodiscard]] double gainFactor() const;

    // --- Level curve (decisions Patrik S96): all parts are optional ----------
    /// The level between the parts, 0…1. The fades run from zero up to here; a
    /// dip lowers from here toward zero, a bump raises from here toward full.
    double baseLevel = 1.0;
    ClipFade in;
    ClipFade out;
    std::vector<ClipSegment> pieces;

    [[nodiscard]] std::int64_t durationMs() const { return endMs - startMs; }
    /// Where the parts lie at the current clip length — compressed where they
    /// overlap. The configured values stay as they are.
    [[nodiscard]] Distribution distribution() const;
    /// Level at the position `timeInClipMs` (0 = clip start).
    [[nodiscard]] double levelAt(std::int64_t timeInClipMs) const;
    /// Set fade-in and fade-out with a simple shape: from 0 to the base level in
    /// `fadeInMs`, back to 0 in the last `fadeOutMs`. 0 = no fade at this end.
    /// The segments stay.
    void setFades(std::int64_t fadeInMs, std::int64_t fadeOutMs,
                      CurveShape shape = CurveShape::Linear);
    /// Does the clip run at full level throughout — no fade, no segment, base
    /// level 1?
    [[nodiscard]] bool isFullLevel() const;
    /// The position in the song that is heard at `timeInClipMs` (audio only).
    [[nodiscard]] std::int64_t songPosition(std::int64_t timeInClipMs) const { return onsetMs + timeInClipMs; }
};

/// Is the file a loop (`.lvloop`, docs/audio/Loop_Konzept.md §4e)? A loop lies
/// as a clip in the audio channel like a song — but it has no end: it repeats
/// until its clip ends. Its `sourceMs` is therefore always 0, and `onsetMs` is
/// the position in its first pass.
[[nodiscard]] bool isLoop(const QString& file);

/// The names from the time when image and audio were two types.
using VisualClip = Clip;
using AudioClip = Clip;

/// Translate an old point curve into the parts of the clip (replaces fades,
/// segments and base level). The pattern of a simple fade-in / fade-out becomes
/// fades; any other curve becomes ONE segment across the whole clip length —
/// the level contour stays the same.
void fromOldPoints(Clip& clip, std::vector<OldPoint> points);

enum class ChannelKind : int
{
    Visual = 0,
    Audio = 1,
};

/// The color series of the channels (decision Patrik S100, K1 b): image channels
/// get cool hues, audio channels warm ones — the kind stays recognizable by the
/// color. `nr` counts within the series and wraps around. The value is 0xRRGGBB.
/// Since S128 the colors themselves are in `UI/widgets/ColorSeries` (N1 b).
[[nodiscard]] std::int32_t seriesColor(ChannelKind kind, int nr);
/// A series has this many colors.
inline constexpr int kSeriesColors = ui::kSeriesColors;

struct Channel
{
    ChannelKind kind = ChannelKind::Visual;
    QString name;
    bool on = true;
    /// The color of the clips, 0xRRGGBB — it belongs to the channel and is in the
    /// file (S100): the channel keeps it when it is moved or another one is
    /// deleted. -1 = none assigned yet (`Composition::assignColors`).
    std::int32_t color = -1;
    /// Image or audio clips, depending on `art`; sorted by start, without overlaps.
    std::vector<Clip> clips;
};

/// A segment of the level curve of the WHOLE composition (decision Patrik S100,
/// F7 c). Like `ClipSegment`, but at a fixed position of the timeline (F7-1 a):
/// if the length of the composition changes, it stays there. If its center lies
/// beyond the end, it has no effect — and stays saved.
struct TotalSegment
{
    std::int64_t centerMs = 0;  ///< center of the segment, from the start of the composition
    std::int64_t extentMs = 0;  ///< configured
    bool flipped = false;
    LevelShape shape = dip();
};

/// The curves across the whole composition (S101, decision Patrik AM1: a): that
/// of the composition itself acts on image AND audio (row MASTER), plus one only
/// for the image (VISUAL) and one only for the audio (AUDIO).
/// Plus one for the karaoke layer (KARAOKE, decision Patrik KS1: a).
enum class MasterKind
{
    Total,
    Image,
    Audio,
    Karaoke
};

/// A curve across the whole composition: fades with shape, base level and
/// segments at a fixed time — the same parts as the curve of the composition.
struct MasterCurve
{
    std::int64_t fadeInMs = 0;
    std::int64_t fadeOutMs = 0;
    LevelShape fadeInShape = simpleFade();
    LevelShape fadeOutShape = simpleFade();
    double baseLevel = 1.0;
    std::vector<TotalSegment> pieces;

    /// Does it have any effect at all — a fade, a segment, a base level below full?
    [[nodiscard]] bool isEffective() const
    {
        return fadeInMs > 0 || fadeOutMs > 0 || baseLevel < 1.0 || !pieces.empty();
    }
};

/// Returns the length of a song in milliseconds, 0 = unknown. The model knows no
/// audio engine — whoever loads passes the info in.
using SongLength = std::function<std::int64_t(const QString& file)>;

struct Composition
{
    /// Order = stacking order of the visual channels, bottom first.
    std::vector<Channel> channels;
    /// 0 = the end follows the last clip (default); greater = fixed end — the
    /// composition runs up to there, even if there is no clip any more.
    std::int64_t lengthMs = 0;
    double gridSeconds = 1.0;  ///< snapping while dragging (operation)

    // --- Loop and fade of the whole composition (decisions Patrik S99,
    //     concept §4) — all values belong to the composition, default "nothing" ---
    /// Configured: in the loop the start begins this much time before the end; in
    /// the window the last and the first milliseconds run at the same time. How
    /// much of it takes effect is given by `overlap()`.
    std::int64_t overlapMs = 0;
    /// A song that lies in the front AND in the rear window gets a second source
    /// in the window: its end fades out while its start plays.
    bool songsOverlap = true;
    /// The same for an image clip: a second, freshly started instance. Off = it
    /// runs through once, and in the window the higher of the two levels applies.
    bool visualsOverlap = false;
    /// The limiter on the mixer while the Composer controls the audio (decision
    /// Patrik G4b a, S127): catches peaks above 0 dB that the gain of the audio
    /// clips can create. On by default.
    bool limiter = true;
    /// Fade-in and fade-out of the WHOLE composition, image and audio; 0 = none.
    /// Always applies — also at the first start and at the end without a loop.
    std::int64_t fadeInMs = 0;
    std::int64_t fadeOutMs = 0;
    // --- the level curve of the whole composition, as on the clip (decisions
    //     Patrik S100: F7 c, F7-1 a; concept §4) ------------------------------
    /// The shapes of the two fades; linear by default.
    LevelShape fadeInShape = simpleFade();
    LevelShape fadeOutShape = simpleFade();
    /// The level between the parts, 0…1 — image and audio.
    double baseLevel = 1.0;
    /// Segments at fixed positions of the timeline.
    std::vector<TotalSegment> totalSegments;

    /// The curve as a clip over [0, length): base level, fades and the segments
    /// whose center lies before the end, with the placement as a share. With it
    /// `fadeAt`, the timeline and the Curve Editor compute as on a clip.
    /// `origin` (if given): per segment of the clip its index in `totalSegments`.
    /// `art`: which of the three curves (default: that of the composition, MASTER).
    [[nodiscard]] Clip curveAsClip(std::vector<int>* origin = nullptr,
                                    MasterKind kind = MasterKind::Total) const;
    /// Take the curve back from such a clip (after editing): base level, fades and
    /// segments — the placement becomes a fixed time. Segments beyond the end that
    /// the clip did not carry stay.
    void setCurveFromClip(const Clip& clip, MasterKind kind = MasterKind::Total);
    /// Does the composition have a curve at all — a fade, a segment or a base
    /// level below full?
    [[nodiscard]] bool hasCurve(MasterKind kind = MasterKind::Total) const;

    // --- Visual master and audio master (S101, decision Patrik AM1: a) --------
    /// One further curve each only for the image and only for the audio, with
    /// everything the curve of the composition has. Default: no effect.
    MasterCurve visualCurve;
    MasterCurve audioCurve;
    /// The curve of the karaoke layer (S101, decision Patrik KS1: a): how strongly
    /// the lyrics lie on top of the mixed image. It stands on its own — MASTER and
    /// VISUAL do not fade the layer along (as since S99).
    MasterCurve karaokeCurve;
    [[nodiscard]] double karaokeLevelAt(std::int64_t positionMs) const
    {
        return masterAt(MasterKind::Karaoke, positionMs);
    }
    /// The curve of a kind as a value; for `Total` from the fields above.
    [[nodiscard]] MasterCurve masterCurve(MasterKind kind) const;
    void setMasterCurve(MasterKind kind, MasterCurve curve);
    /// Level of one of the three curves alone at the position, 0…1.
    [[nodiscard]] double masterAt(MasterKind kind, std::int64_t positionMs) const;
    /// What acts on the image or the audio: the curve of the composition TIMES that
    /// of the image or the audio — just as a clip multiplies its level by the curve
    /// of the composition.
    [[nodiscard]] double visualLevelAt(std::int64_t positionMs) const;
    [[nodiscard]] double audioLevelAt(std::int64_t positionMs) const;

    /// The overlap that takes effect: at most half the length — the two windows
    /// then touch, they never cross.
    [[nodiscard]] std::int64_t overlap() const;
    /// The duration of one round of the loop: length minus overlap.
    [[nodiscard]] std::int64_t roundTripMs() const;
    /// For a position in the front window the position in the rear one that runs at
    /// the same time in the loop; -1 = `positionMs` is not in the front window.
    [[nodiscard]] std::int64_t endPositionFor(std::int64_t positionMs) const;
    /// Level of the curve of the whole composition at the position, 0…1 — computed
    /// like the level curve of a clip over [0, length): if parts overlap, they are
    /// compressed (until S99: linear, the smaller value applied).
    [[nodiscard]] double fadeAt(std::int64_t positionMs) const;

    // --- Channel colors (S100, decision Patrik K1 b) --------------------------
    /// The first color in the series of this kind that no channel of the kind
    /// carries yet; if all are taken, the series keeps counting from the start.
    [[nodiscard]] std::int32_t freeColor(ChannelKind kind) const;
    /// Give every channel without a color one, in the order of the channels.
    /// Channels with a color stay as they are.
    void assignColors();
    /// The color in which the clips of the channel are drawn: its own — or, as long
    /// as it has none, the one of the series according to its place among the
    /// channels of its kind.
    [[nodiscard]] std::int32_t colorOf(int channel) const;

    /// The length that was set, otherwise the end of the last clip — image or audio.
    [[nodiscard]] std::int64_t length() const;
    /// The end of the last clip, no matter whether a length is set.
    [[nodiscard]] std::int64_t clipEnd() const;
    /// The first enabled audio channel; -1 = none — then the composition does not
    /// control the audio.
    [[nodiscard]] int audioChannel() const;
    /// The audio clips that play at the position `positionMs` — ALL enabled audio
    /// channels count, the songs overlay each other (C5b). Order: the top channel
    /// first. With `preRollMs` also the clips that start within this time. Empty =
    /// there is silence there.
    [[nodiscard]] std::vector<const Clip*> audioClipsAt(std::int64_t positionMs, std::int64_t preRollMs = 0) const;
    /// For audio clips without a known song length, query the length; a clip that is
    /// longer than its song from the onset on is shortened to it.
    void completeAudio(const SongLength& lengthOf);
    /// Sort the clips of each channel by start, fix nonsense (end before start,
    /// overlap within the same channel: the later clip starts where the earlier one
    /// ends), clamp fades and segments. Reports what was fixed.
    void sanitize(QStringList* report = nullptr);
};

/// Overlap in the loop (S99): what image (`Playback::render`) and audio
/// (`AudioRouting::bar`) need to know about the loop besides the position of the
/// clock. In the window the clips of the front AND the rear position run; before
/// the wrap-around the first clips of the next round are prepared.
/// (A structure of its own in the namespace: nested with default member
/// initializers it cannot serve as the default value of a parameter of its
/// class — clang rejects that.)
struct LoopPlacement
{
    /// The position in the rear window that runs at the same time; -1 = none.
    std::int64_t secondMs = -1;
    /// The time until the loop wraps around and the start begins again;
    /// -1 = it does not wrap around (no loop).
    std::int64_t wrapInMs = -1;
};

/// The composition as JSON. `baseFolder` not empty: files below it are written
/// as relative.
[[nodiscard]] QJsonObject asJson(const Composition& composition, const QString& baseFolder = {});
/// Read JSON; relative files are resolved against `baseFolder`. false = not a
/// Composer document. The report names what was fixed and which files are missing
/// (the clips are kept nevertheless).
/// `lengthOf` (optional): the length of the songs — an audio clip without an end
/// in the file (until S95) then reaches to the end of its song.
bool fromJson(const QJsonObject& root, Composition& composition, const QString& baseFolder = {},
             QStringList* report = nullptr, const SongLength& lengthOf = {});

bool saveComposition(const Composition& composition, const QString& filePath);
bool loadComposition(const QString& filePath, Composition& composition, QStringList* report = nullptr,
                     const SongLength& lengthOf = {});

}  // namespace lumi::composer
