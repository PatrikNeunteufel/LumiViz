/**
 * @file ColorSeries.hpp
 * @brief The color series of the rows in the axes: one cool, one warm (S100, S128)
 *
 * Created in the Composer (Patrik's decision, S100, K1 b): image channels get
 * cool shades, audio channels warm ones — the kind stays recognizable by the color. The
 * bar ruler of the Loop panel takes the same colors for its patterns. Since S128
 * (Patrik's decision N1 b) they are located here, next to the shared `Axis`, and
 * the loop no longer depends on the Composer for them.
 */
#pragma once

#include <cstdint>

namespace lumi::ui
{

enum class ColorSeries : int
{
    Cool = 0,  ///< blue, violet, green, turquoise, magenta, indigo
    Warm = 1,   ///< orange, red, yellow, pink, red-orange, ocher
};

/// A series has this many colors.
inline constexpr int kSeriesColors = 6;

/// The color `nr` of the series as 0xRRGGBB; `nr` wraps around (also negative).
[[nodiscard]] std::int32_t seriesColor(ColorSeries series, int nr);

}  // namespace lumi::ui
