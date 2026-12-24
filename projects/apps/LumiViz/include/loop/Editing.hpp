/**
 * @file Editing.hpp
 * @brief Loop: edit the arrangement — create, move, extend, shorten, copy
 *        and delete clips; channels
 *        (docs/audio/Loop_Konzept.md §4c, stage 6a)
 *
 * Pure functions on the model, without a window: the loop panel calls them from
 * its gestures, the tests directly. Each one keeps the rules of the model:
 *
 * - Clips lie on **whole bars** and do not overlap in the channel.
 * - The length of a clip is always a **multiple of its pattern** (at least one).
 * - Copies stay **linked** (decision Patrik S108, L8 a): they refer to the same
 *   pattern, the "basis".
 *
 * After every change the clips of the channel are sorted by start; where a
 * function returns a clip, it is its index afterwards.
 */
#pragma once

#include "loop/Loop.hpp"

#include <optional>
#include <QString>
#include <QStringList>

#include <vector>

namespace lumi::loop
{

/// Are the bars [`startBar`, `startBar + bars`) free in the channel? The clip
/// `except` does not count (the one being moved).
[[nodiscard]] bool isFree(const Loop& loop, int channel, int startBar, int bars, int except = -1);
/// The number of clips of all channels that play this pattern.
[[nodiscard]] int baseUsers(const Loop& loop, const QString& pattern);
/// Where is the basis `name` from `old` in the version `fresh`? Its name if it
/// still exists there; the new name if it was renamed (a basis that `old` does
/// not know, with the same content); empty = it no longer exists.
/// This is how an editor window follows its basis.
[[nodiscard]] QString followBase(const Loop& old, const QString& name, const Loop& fresh);

/// Create an empty drum kit clip (specified by Patrik S108): a new basis
/// "Pattern N", `kBarsMin` bars long, without tracks. If there is already a clip
/// there or not enough room up to the next one: -1, nothing changed.
/// With `PatternKind::Instrument` an empty instrument clip (stage 9): the same
/// length, without notes, the instrument is the first one of the selection.
int newClip(Loop& loop, int channel, int startBar, PatternKind kind = PatternKind::Drumkit);

/// Put the clip into `targetChannel` at `startBar`. If there is no room, it moves
/// to the nearest free position — to the edge of the clip in the way, before or
/// after it, whichever is closer to the request. -1 = no room, nothing changed.
int shiftClip(Loop& loop, int channel, int clip, int targetChannel, int startBar);
/// Drag the right edge: the clip repeats its pattern as many times as makes it end
/// as close as possible to `endBar` — at least once, at most up to the next clip.
int setEnd(Loop& loop, int channel, int clip, int endBar);
/// Drag the left edge: the end stays, the start moves in whole patterns — at most
/// to the clip before it or to bar 0. The expression of the clip stays at its
/// position in the arrangement (SK8 a).
int setStart(Loop& loop, int channel, int clip, int startBar);
/// Put a linked copy after the clip, at the first position where it fits.
/// Returns its index.
int duplicate(Loop& loop, int channel, int clip);
/// Remove the clip. If no clip plays its basis afterwards, the basis goes too
/// (it could not be reached any more).
bool deleteClip(Loop& loop, int channel, int clip);
/// Rename the basis — for all clips that play it. false = the name is empty or
/// already taken.
bool renameBase(Loop& loop, const QString& old, const QString& fresh);

// --- Several clips at once (stage 12c) ---------------------------------------

/// A clip, identified by channel and start bar — unique in the channel, and
/// unlike its index in the list it stays valid when other clips are added or
/// removed.
struct ClipPlace
{
    int channel = -1;
    int startBar = 0;

    [[nodiscard]] bool operator==(const ClipPlace&) const = default;
};

/// The index of the clip in its channel; -1 = it does not exist.
[[nodiscard]] int findClip(const Loop& loop, ClipPlace place);

/// Create a wave clip (stage 15e, WV2 a, WV3 a): a new basis, named after the
/// file (`title`; if it is taken: "titel 1", "titel 2" …), that plays `soundRef` — as many
/// bars as `seconds` need at the tempo of the loop, rounded up (unknown, that is 0:
/// `kBarsNew`); reference tempo = the tempo of the loop. If there is no room for it in the
/// channel from `startBar`, the clip goes into a new channel at the end, named after the basis
/// (like *Import pattern...*). Empty = no such channel or no ref; nothing changed.
std::optional<ClipPlace> newWaveClip(Loop& loop, int channel, int startBar, const QString& soundRef,
                                     const QString& title, double seconds);
/// The clip whose effects an editor uses when playing its pattern
/// (decision E1 a, S124): `marked` if it plays this pattern — otherwise
/// the first clip of the pattern (channels and clips in order). Empty = the
/// pattern has no clip.
[[nodiscard]] std::optional<ClipPlace> referenceClip(const Loop& loop, const QString& pattern, std::optional<ClipPlace> marked);
/// "Drums, bar 5": how a clip is called in texts.
[[nodiscard]] QString clipText(const Loop& loop, ClipPlace place);
/// What "Play pattern" plays: a loop of one channel "Solo" with one clip
/// of this pattern from bar 1 — with the effects and the switch of the
/// reference clip (`referenceClip`, E1 a). Without the pattern: the loop as it is.
[[nodiscard]] Loop soloVersion(const Loop& loop, const QString& pattern, std::optional<ClipPlace> marked);
/// Set the switch of the effects of a clip. false = it does not exist, or it was already set that way.
bool setEffectsOn(Loop& loop, ClipPlace place, bool on);
/// Shift all given clips by the same bars and channels — their placement relative to
/// each other stays. The offset is reduced so far that no clip lands before bar 0
/// or outside the channels. Unlike a single clip the group does not move to a free
/// edge: if another clip lies at one of the targets, nothing happens. true = shifted,
/// `places` names the new positions; false = nothing changed (also for a zero offset).
bool shiftClips(Loop& loop, std::vector<ClipPlace>& places, int channelOffset, int barOffset);
/// Create linked copies of all given clips, shifted back as a group: to the first
/// position after the group where all copies have room. `places` names the copies
/// afterwards. The effects of a clip go along.
bool duplicateClips(Loop& loop, std::vector<ClipPlace>& places);
/// Remove all given clips; bases without a clip go too.
bool deleteClips(Loop& loop, const std::vector<ClipPlace>& places);

// --- Patterns: what the drum editor changes (stage 6b) -----------------------

/// Detach the clip from its basis (decision Patrik S108, L8 a): the pattern is
/// copied under a new name ("<Name> 2", the first free number), the clip plays the
/// copy, the original stays with the others. Returns the new name; empty = the clip
/// does not exist.
QString newBaseFrom(Loop& loop, int channel, int clip);
/// Set the length of the pattern (`kBarsMin` to `kBarsMax`): shorter cuts off the
/// steps at the back, longer appends empty ones — or, with `repeat` (decision
/// B2 a), repeats the existing bars in order in the new ones (1 bar becomes four
/// equal ones, 3 to 4 gives the bars 1, 2, 3, 1): steps with their volume, notes,
/// the lanes over time (stage 28a); a note that would reach beyond the end is
/// shortened. Its clips become longer or shorter with it; a clip behind that one
/// would grow into moves back.
bool setPatternBars(Loop& loop, const QString& pattern, int bars, bool repeat = false);
/// The check box "Repeat when lengthening" of both editors (B2 a): the program
/// remembers it, initially it is on.
[[nodiscard]] bool repeatWhenLengthening();
void setRepeatWhenLengthening(bool on);
/// Set the grid of the whole loop (1 to `kGridMax` each). Every step stays at its
/// position in the bar where the new grid knows it: a beat that no longer exists
/// and a step that falls between two new ones are lost. A point of a lane over time
/// (stage 28a) stays at the same position in the beat, also between two steps; only
/// in a beat that no longer exists does it go.
bool setGrid(Loop& loop, int beatsPerBar, int stepsPerBeat);
/// Set the swing offset of a pattern (stage 15a, RS1-1 a), limited to
/// −`kSwingOffsetMax` … `kSwingOffsetMax`. false = the pattern does not exist, or
/// nothing changes.
bool setSwingOffset(Loop& loop, const QString& pattern, double offset);
/// Append a track to the pattern ("Track N"), with an empty row. Its sound is the
/// first one from `kitSounds` that the pattern does not play yet — if all are taken
/// or the list is empty, it stays without a sound. Returns its index, -1 = the
/// pattern does not exist.
int addTrack(Loop& loop, const QString& pattern, const QStringList& kitSounds);
bool deleteTrack(Loop& loop, const QString& pattern, int lane);
/// Move the track `from` to the index `to`, with its row (S127, decision
/// Patrik 7b a); the others close up. false = does not exist, or nothing to do.
bool moveTrack(Loop& loop, const QString& pattern, int from, int to);
/// Where an index `slot` lies after one was moved from `from` to `to` (for
/// selection and markers that follow their channel or track).
[[nodiscard]] int slotAfterMove(int slot, int from, int to);
/// The pattern for changing it; nullptr = there is none with this name.
[[nodiscard]] Pattern* patternIn(Loop& loop, const QString& name);

/// Append an empty channel ("Channel N"); returns its index.
int addChannel(Loop& loop);
/// Remove the channel with its clips; bases without a clip go too.
bool removeChannel(Loop& loop, int channel);
bool renameChannel(Loop& loop, int channel, const QString& name);
bool setChannelOn(Loop& loop, int channel, bool on);
/// Move the channel `from` to the index `to`, with its clips (S127, 7b a). The
/// sound does not change. false = does not exist, or nothing to do.
bool shiftChannel(Loop& loop, int from, int to);

}  // namespace lumi::loop
