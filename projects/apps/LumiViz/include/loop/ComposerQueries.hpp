/**
 * @file ComposerQueries.hpp
 * @brief Loop: what the loop must know about the composer — as an interface with which
 *        the composer registers (S128, decision Patrik N1 b)
 *
 * The composer stands above the loop (decision Patrik S108, L4): if it is in charge of
 * the audio, the Loop panel does not play. Since S127 the panel also shows the position
 * at which the composer plays the loop (W1 a, W2 a), and scrolls with the marker the way
 * it is set for the composer (W3 a).
 *
 * The dependency runs in one direction: the composer knows the loop, the loop does not
 * know the composer. It asks through the three functions here; the composer registers
 * what they answer when the app is built up (`composer::registerLoopQueries`). Without
 * registration — for example in a test without the composer — the following holds: the
 * composer is not in charge, does not play the loop, the marker scrolls continuously.
 *
 * Used only in the UI thread; registration happens once, before a panel asks.
 */
#pragma once

#include <QString>

#include <functional>
#include <vector>

namespace lumi::loop
{

struct ComposerQueries
{
    /// Is the composer currently in charge of the audio?
    std::function<bool()> leadsAudio;
    /// The positions in the pass of the loop `file` as the composer plays it (ms): the
    /// loudest clip first, then the softer ones (S130, W8 a); empty = it does not play it.
    std::function<std::vector<double>(const QString& file)> loopPositionsMs;
    /// Does a timeline scroll with the marker page by page instead of continuously (the setting of the composer)?
    std::function<bool()> followPlayheadPageWise;
};

/// Register the answers of the composer; an empty function counts as not registered.
void setComposerQueries(ComposerQueries queries);

[[nodiscard]] bool composerLeadsAudio();
[[nodiscard]] std::vector<double> composerLoopPositionsMs(const QString& file);
/// The first of them (the loudest clip); -1 = none.
[[nodiscard]] double composerLoopPositionMs(const QString& file);
[[nodiscard]] bool followPlayheadPageWise();

}  // namespace lumi::loop
