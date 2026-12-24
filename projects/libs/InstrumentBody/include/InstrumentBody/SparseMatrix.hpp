/**
 * @file SparseMatrix.hpp
 * @brief A symmetric, sparse matrix (only the upper triangle with the
 *        diagonal, row by row) — the format in which the plate hands over K and M
 *        (decision Patrik S147: BM5-1 a — no type of a third-party library passes
 *        through the interface of the eigensolver)
 *
 * Built in two steps: first the pattern (which entries exist), then the
 * values are added in. This way the build needs no intermediate storage for every
 * element contribution.
 */
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace lumi::body
{

struct SparseMatrix
{
    int n = 0;                         ///< rows and columns
    std::vector<std::int64_t> start;   ///< n + 1 entries: where each row starts
    std::vector<int> columns;          ///< per entry the column (≥ row, ascending)
    std::vector<double> values;

    [[nodiscard]] std::int64_t entries() const { return static_cast<std::int64_t>(values.size()); }

    /// The pattern from the columns per row (≥ row, any order, with duplicates); values 0.
    void setPattern(int size, std::vector<std::vector<int>>& rows)
    {
        n = size;
        start.assign(static_cast<std::size_t>(n) + 1, 0);
        columns.clear();
        for (int i = 0; i < n; ++i)
        {
            auto& z = rows[static_cast<std::size_t>(i)];
            std::sort(z.begin(), z.end());
            z.erase(std::unique(z.begin(), z.end()), z.end());
            columns.insert(columns.end(), z.begin(), z.end());
            start[static_cast<std::size_t>(i) + 1] = static_cast<std::int64_t>(columns.size());
            z.clear();
            z.shrink_to_fit();
        }
        values.assign(columns.size(), 0.0);
    }

    /// The position of (i, j) in the pattern, i ≤ j; −1 = does not exist.
    [[nodiscard]] std::int64_t position(int i, int j) const
    {
        const auto a = columns.begin() + start[static_cast<std::size_t>(i)];
        const auto b = columns.begin() + start[static_cast<std::size_t>(i) + 1];
        const auto it = std::lower_bound(a, b, j);
        return (it != b && *it == j) ? static_cast<std::int64_t>(it - columns.begin()) : -1;
    }

    /// Add to the value (i, j); the side below the diagonal is mapped to the upper one.
    void add(int i, int j, double v)
    {
        if (i > j) std::swap(i, j);
        const std::int64_t k = position(i, j);
        if (k >= 0) values[static_cast<std::size_t>(k)] += v;
    }

    /// The value (i, j), both sides; 0 outside the pattern.
    [[nodiscard]] double value(int i, int j) const
    {
        if (i > j) std::swap(i, j);
        const std::int64_t k = position(i, j);
        return k >= 0 ? values[static_cast<std::size_t>(k)] : 0.0;
    }

    /// y = A x (the whole symmetric matrix).
    [[nodiscard]] std::vector<double> times(const std::vector<double>& x) const
    {
        std::vector<double> y(static_cast<std::size_t>(n), 0.0);
        for (int i = 0; i < n; ++i)
        {
            for (std::int64_t k = start[static_cast<std::size_t>(i)]; k < start[static_cast<std::size_t>(i) + 1]; ++k)
            {
                const int j = columns[static_cast<std::size_t>(k)];
                const double a = values[static_cast<std::size_t>(k)];
                y[static_cast<std::size_t>(i)] += a * x[static_cast<std::size_t>(j)];
                if (j != i) y[static_cast<std::size_t>(j)] += a * x[static_cast<std::size_t>(i)];
            }
        }
        return y;
    }
};

}  // namespace lumi::body
