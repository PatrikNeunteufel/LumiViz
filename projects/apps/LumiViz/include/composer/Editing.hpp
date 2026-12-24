/**
 * @file Editing.hpp
 * @brief Composer: move clips of a composition, drag them at the edges,
 *        delete them (docs/ui/Composer_Konzept.md §6, stage C3a)
 *
 * Pure operations on the model — no widget, no GL. Each one observes the
 * rule "clips of a channel do not overlap"; what happens when the
 * dragged clip meets a neighbor is determined by `Collision` (Patrik's decision,
 * S95): hold, shorten the neighbor or push the neighbors.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"

#include <cstdint>

namespace lumi::composer
{

/// What happens when the dragged clip meets a neighbor in the same channel.
enum class Collision : int
{
    Hold = 0,    ///< the dragged clip stops at the neighbor (without a key)
    Shorten = 1,   ///< the dragged clip wins, the neighbor is shortened (Ctrl)
    Move = 2,  ///< the neighbors move along, their length stays (Ctrl+Shift)
};

/// No clip is dragged shorter than this; a neighbor that would fall below it
/// when shortened disappears.
inline constexpr std::int64_t kMinClipMs = 100;

/// Move the clip to `newStartMs`; its length and curve stay.
/// Returns the slot of the clip in the channel afterwards (it can change), -1 =
/// the clip does not exist.
int moveClip(Composition& composition, int channel, int clip, std::int64_t newStartMs,
                   Collision impulse = Collision::Hold);

/// Like `moveClip`, and the clip changes into the channel `toChannel` in the process
/// — only into one of its kind (image to image, audio to audio). Returns its slot
/// in the target channel, -1 = clip or target channel does not exist or it is of the
/// other kind — then everything stays as it was.
int shiftClip(Composition& composition, int fromChannel, int clip, int toChannel,
                 std::int64_t newStartMs, Collision impulse = Collision::Hold);

/// Drag the left (`left` = true) or right edge of the clip to `timeMs`.
/// The fades stay at their edges, the segments at their share; all
/// keep their set extent. Audio clip: the left edge changes the
/// onset in the song (what remains is heard at the same position), and the
/// clip never extends beyond the start or end of the song. Returns the
/// slot of the clip afterwards, -1 = does not exist.
int dragEdge(Composition& composition, int channel, int clip, bool left, std::int64_t timeMs,
               Collision impulse = Collision::Hold);

/// Remove the clip. false = it does not exist.
bool deleteClip(Composition& composition, int channel, int clip);

// --- Adding new things (C3b) -------------------------------------------------------

/// Length of a clip dragged in, if nothing is in the way.
inline constexpr std::int64_t kNewClipMs = 20000;

/// Put a new clip with full level into the channel. With `Collision::Hold`
/// it adapts to the gap it falls into: it reaches at most to the
/// next clip; if it falls onto a clip, it ends up in the next gap.
/// Shortening and pushing as when moving. Returns its slot, -1 = the
/// channel does not exist (or it is not a visual channel).
int insertClip(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t durationMs = kNewClipMs, Collision impulse = Collision::Hold);

/// Put a song into an audio channel as an audio clip (C5): as long as the
/// song (`songMs`; 0 = unknown, then `kNewClipMs`), onset at the start of the
/// song, full level. At the neighbor like `insertClip`. Returns its slot,
/// -1 = the channel does not exist (or it is not an audio channel).
int insertSong(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t songMs, Collision impulse = Collision::Hold);

/// Put the copy of a clip into the channel (copy / paste, S98): with
/// everything it carries — length, level curve, blend mode, onset in the song —, its
/// **start** at `startMs`. Unlike a new clip it does not adapt to any
/// gap: with `Collision::Hold` it ends up in the next gap into which it
/// fits completely. `art` is the kind of the clip (image or audio); it only goes into
/// a channel of this kind. Returns its slot, -1 = the channel does not exist
/// or it is of the other kind.
int insertCopy(Composition& composition, int channel, ChannelKind kind, const Clip& templateValue,
                  std::int64_t startMs, Collision impulse = Collision::Hold);

/// Append an empty channel; without a name a visual channel is called "CH<n>",
/// an audio channel "A<n>", each with the smallest free number. Returns its
/// slot.
int insertChannel(Composition& composition, const QString& name = {}, ChannelKind kind = ChannelKind::Visual);

/// Remove the channel together with its clips. false = it does not exist.
bool deleteChannel(Composition& composition, int channel);

/// Move the channel `from` to the slot `to`; the channels in between move
/// by one slot (S100, Patrik's decision V1 a). The order is the
/// blending order of the image channels (bottom first) — so moving an
/// image channel changes the image. false = one of the slots does not exist,
/// or they are the same.
bool moveChannel(Composition& composition, int from, int to);
/// Where the channel `channel` lies after `moveChannel(from, to)`.
[[nodiscard]] int slotAfterMove(int channel, int from, int to);

/// Arrange the channels by kind (S100, Patrik's decision S1 a): first all
/// image channels, then all audio channels (`visualFirst`), or the other way round.
/// Within each kind the order stays — the stack of the image channels
/// and thus the image do not change. Returns the new slot for each old one;
/// empty = the channels were already in this order.
std::vector<int> sortByKind(Composition& composition, bool visualFirst);
/// Are the channels already in this order?
[[nodiscard]] bool isSortedByKind(const Composition& composition, bool visualFirst);

/// A new, empty composition: one channel "CH1", the end follows the clips.
[[nodiscard]] Composition newComposition();

/// Change start and end of a clip. Fades and segments keep their
/// set values.
void setLimits(VisualClip& clip, std::int64_t startMs, std::int64_t endMs);

// --- Fading in and out (C4) -------------------------------------------------

/// Fade-in and fade-out of a clip: length, shape and — for Bézier — handles.
struct Fades
{
    std::int64_t fadeInMs = 0;  ///< 0 = no fade-in
    std::int64_t fadeOutMs = 0;
    CurveShape fadeInShape = CurveShape::Linear;
    CurveShape fadeOutShape = CurveShape::Linear;
    BezierHandles fadeInBezier = kDefaultBezier;
    BezierHandles fadeOutBezier = kDefaultBezier;
};

/// Read the fades of the clip — the set durations, not the
/// compressed ones. false = a fade carries a shape with points of its own (from
/// the Curve Editor or a preset) — then the timeline offers no
/// handles for shape and control points.
[[nodiscard]] bool readFades(const VisualClip& clip, Fades& fades);

/// Set both fades of the clip, each with a simple shape. The durations
/// apply as set, even if together they are longer than the clip
/// (compression happens when computing). Segments and base level stay.
void setFades(VisualClip& clip, const Fades& fades);

/// Commit the visible state (Patrik's decision, S96): every
/// compressed part gets as its set value what it currently occupies —
/// duration or extent, a segment also its position. Parts that are not compressed
/// stay. Intended for the moment before a compressed part is changed by
/// hand: afterwards only what is touched moves.
void bakeLength(VisualClip& clip);

// --- Parts of the level curve (C4 part 2) -----------------------------------------

enum class PartKind : int
{
    None = 0,
    In = 1,     ///< the fade-in
    Off = 2,     ///< the fade-out
    Segment = 3,  ///< a segment in the middle of the clip
};

/// A part of the level curve of a clip — what the Curve Editor is attached to.
struct Part
{
    PartKind kind = PartKind::None;
    int piece = -1;  ///< only for `Segment`: its slot in `VisualClip::pieces`

    [[nodiscard]] bool operator==(const Part& o) const { return kind == o.kind && piece == o.piece; }
};

/// Does the part exist on the clip — a fade with a duration, or the segment?
[[nodiscard]] bool hasPart(const VisualClip& clip, Part part);
/// The part that lies at the position `timeInClipMs` (according to the current
/// distribution); `None` = only the base level applies there.
[[nodiscard]] Part partAt(const VisualClip& clip, std::int64_t timeInClipMs);
/// Where the part currently lies; an empty range if the part does not exist.
[[nodiscard]] Area rangeOf(const VisualClip& clip, Part part);

/// Extent of a new segment if the clip is long enough.
inline constexpr std::int64_t kNewSegmentMs = 2000;

/// Put a segment (a soft dip) with its center at `centerMs` into the
/// clip; its extent is `kNewSegmentMs`, at most a quarter of the clip.
/// Returns its slot in `pieces`.
int insertSegment(VisualClip& clip, std::int64_t centerMs);
/// Remove the segment. false = it does not exist.
bool deleteSegment(VisualClip& clip, int piece);

/// No segment is dragged narrower than this.
inline constexpr std::int64_t kMinSegmentMs = 100;

/// The room a segment may occupy without touching another
/// part: from the end of the part before it to the start of the part behind it (according to
/// the current distribution; without neighbors the edges of the clip).
[[nodiscard]] Area clearanceOf(const VisualClip& clip, int piece);

/// Move the segment with its center to `centerMs` (handle on the
/// timeline). First the visible state is committed; then the
/// segment stops at its neighbors — like a clip at its neighbor —, so it is never
/// compressed by moving. false = it does not exist.
bool moveSegment(VisualClip& clip, int piece, std::int64_t centerMs);

/// Set the extent of the segment, its center stays. First the visible
/// state is committed; it does not get wider than up to its neighbors.
bool setSegmentExtent(VisualClip& clip, int piece, std::int64_t extentMs);

/// Name of the curve shape for the interface (English, like the app).
[[nodiscard]] const char* curveShapeName(CurveShape shape);

/// Are two compositions equal (channels, clips, curves, length, grid)?
[[nodiscard]] bool same(const Composition& a, const Composition& b);

}  // namespace lumi::composer
