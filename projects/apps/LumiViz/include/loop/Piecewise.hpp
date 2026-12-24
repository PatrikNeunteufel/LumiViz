/**
 * @file Stueckweise.hpp
 * @brief Loop: ein stueckweise linearer Verlauf, der vorwaerts gelesen wird
 *        (Stufe 28c-1a im Rechenkern, seit 28c-2b auch im Ton einer Saite)
 *
 * Ein Verlauf ist eine Liste von Stellen (Abtastwerte) mit Werten, nach der
 * Stelle sortiert; zwei Eintraege an derselben Stelle sind ein Sprung. Der Leser
 * merkt sich das Stueck, in dem er zuletzt war — wer Abtastwert fuer Abtastwert
 * vorwaerts liest, sucht nicht jedes Mal von vorn. Kein Qt, keine Audio-Engine.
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
    /// Der Wert an `x`: vor dem ersten Eintrag der erste, nach dem letzten der letzte,
    /// dazwischen linear; an zwei Eintraegen derselben Stelle gilt der spaetere. Ohne
    /// Eintraege 1.
    double at(std::int64_t x)
    {
        if (m_pieces.empty()) return 1.0;
        if (x < m_pieces[m_i].first) m_i = 0;  // zurueck (ein neuer Schlag)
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
