/**
 * @file ComposerQueries.cpp
 * @brief Loop: what the loop must know about the composer (S128, N1 b)
 */

#include "loop/ComposerQueries.hpp"

#include <utility>

namespace lumi::loop
{

namespace
{

ComposerQueries& registered()
{
    static ComposerQueries queries;
    return queries;
}

}  // namespace

void setComposerQueries(ComposerQueries queries)
{
    registered() = std::move(queries);
}

bool composerLeadsAudio()
{
    const auto& f = registered().leadsAudio;
    return f ? f() : false;
}

std::vector<double> composerLoopPositionsMs(const QString& file)
{
    const auto& f = registered().loopPositionsMs;
    return f ? f(file) : std::vector<double>{};
}

double composerLoopPositionMs(const QString& file)
{
    const std::vector<double> positions = composerLoopPositionsMs(file);
    return positions.empty() ? -1.0 : positions.front();
}

bool followPlayheadPageWise()
{
    const auto& f = registered().followPlayheadPageWise;
    return f ? f() : false;
}

}  // namespace lumi::loop
