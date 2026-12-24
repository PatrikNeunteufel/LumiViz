/**
 * @file OpenLoops.hpp
 * @brief Loop: the loop the Loop panel currently has open — for everyone who
 *        plays the same file (docs/audio/Loop_Konzept.md §4e, stage 7)
 *
 * Decision Patrik S108, L7 a: if the loop is used as a clip in the composition,
 * every change in the Loop panel is audible through the Composer. For this the
 * panel reports its version here — also the unsaved one —, and the audio routing
 * of the Composer asks on every tick whether there is a newer one for its file.
 *
 * One store for the whole program, used only in the UI thread: no Qt object,
 * no event bus, no lock.
 */
#pragma once

#include "audio/AudioEvents.hpp"  // TrackInfo
#include "loop/Loop.hpp"

#include <QString>

#include <cstdint>
#include <functional>

namespace lumi::loop
{

/// The Loop panel has this file open with this version. An empty file means: none (nothing loaded, or the loop has never
/// been saved).
void reportOpen(const QString& file, const Loop& loop);
/// Counts every report — whoever remembers it can cheaply see whether anything has happened.
[[nodiscard]] std::uint64_t openVersion();
/// The open version of this file. false = the panel does not have it open; `loop` then stays as it was.
bool getOpenLoop(const QString& file, Loop& loop);

// --- the loop as the running song (S127, decision Patrik 7a) -------------------

/// The loop as a song, as player panel, text templates and karaoke read it (decision Patrik S109): the tags, without a
/// title the file name; the length is one pass. For the loop clip in the Composer and the Loop panel.
[[nodiscard]] TrackInfo loopAlsSong(const Loop& loop, const QString& file, int rate);
/// The Loop panel plays the whole loop on its own and reports it as the running song (`song`), or no longer (nullptr). The
/// player panel then shows "Loop - <title>".
void reportRunningLoop(const TrackInfo* song);
/// The loop the Loop panel currently reports as the running song; nullptr = none.
[[nodiscard]] const TrackInfo* runningLoop();

// --- before the app quits ------------------------------------------------------

/// The Loop panel registers here how it asks about unsaved changes before quitting (`who` = the panel itself). A second
/// panel replaces the first.
void registerQuitPrompt(const void* who, std::function<bool(const QString& title)> prompt);
/// The panel goes away: its question no longer applies. That of another panel stays.
void forgetQuitPrompt(const void* who);
/// May the app quit? true = there is no panel, nothing unsaved, or it has been saved or discarded; false = stay. `title` is
/// the title of the confirmation.
[[nodiscard]] bool mayQuit(const QString& title);

}  // namespace lumi::loop
