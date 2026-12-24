/**
 * @file Piecewise.hpp
 * @brief Loop: a piecewise linear contour that is read forward
 *        (stage 28c-1a in the compute core, since 28c-2b also in the tone of a string)
 *
 * A contour is a list of positions (samples) with values, sorted by
 * position; two entries at the same position are a jump. The reader
 * remembers the piece it was in last — whoever reads forward sample by
 * sample does not search from the start every time. No Qt, no audio engine.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::loop
{

using Pieces = std::vector<std::pair<std::int64_t, double>>;

class PieceReader
{
public:
    explicit PieceReader(const Pieces& pieces) : m_pieces(pieces) {}
    /// The value at `x`: before the first entry the first, after the last the last,
    /// linear in between; with two entries at the same position the later one applies. Without
    /// entries 1.
    double at(std::int64_t x)
    {
        if (m_pieces.empty()) return 1.0;
        if (x < m_pieces[m_i].first) m_i = 0;  // back (a new beat)
        while (m_i + 1 < m_pieces.size() && m_pieces[m_i + 1].first <= x) ++m_i;
        const auto& [xa, wa] = m_pieces[m_i];
        if (x <= xa || m_i + 1 >= m_pieces.size()) return x < xa ? m_pieces.front().second : wa;
        const auto& [xb, wb] = m_pieces[m_i + 1];
        return wa + (wb - wa) * static_cast<double>(x - xa) / static_cast<double>(xb - xa);
    }

private:
    const Pieces& m_pieces;
    std::size_t m_i = 0;
};

}  // namespace lumi::loop
