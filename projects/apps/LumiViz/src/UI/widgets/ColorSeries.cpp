/**
 * @file ColorSeries.cpp
 * @brief The color series of the rows in the axes (S100, S128)
 */

#include "UI/widgets/ColorSeries.hpp"

#include <array>
#include <cstddef>

namespace lumi::ui
{

std::int32_t seriesColor(ColorSeries series, int nr)
{
    // cool — blue (the color CH1 has always had), violet, green,
    // turquoise, magenta, indigo; warm — orange (the shade of all audio clips until
    // S99), red, yellow, pink, red-orange, ocher.
    static constexpr std::array<std::int32_t, kSeriesColors> cool = {0x5785A5, 0x8157A5, 0x57A57E,
                                                                     0x57A5A5, 0xA557A5, 0x5757A5};
    static constexpr std::array<std::int32_t, kSeriesColors> warm = {0x967855, 0x965555, 0x968D55,
                                                                    0x96556B, 0x966755, 0x968555};
    const auto slot = static_cast<std::size_t>(((nr % kSeriesColors) + kSeriesColors) % kSeriesColors);
    return series == ColorSeries::Warm ? warm[slot] : cool[slot];
}

}  // namespace lumi::ui
