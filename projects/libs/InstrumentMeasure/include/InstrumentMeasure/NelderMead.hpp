/**
 ****************************************************************************************
 * @file   NelderMead.hpp
 * @brief  Nelder–Mead search for setting the hammer string (31d-7 B; SM2 a, SM4 a) —
 *         extracted from `test_LoopSalamanderFitting.cpp` (S155), shared with probe 7.5.4
 *
 * @details
 * Pure C++ without Qt (IK1). Reflection 1, expansion 2, contraction ½, shrink ½; ends after
 * `maxEvaluations` or when the residuals of the simplex differ by less than 10⁻⁴.
 ****************************************************************************************
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

namespace lumi::measure
{

/// The result of a Nelder–Mead search.
struct NelderMead
{
    std::vector<double> x;
    double rest = 0.0;
    int evaluations = 0;
};

/// Nelder–Mead over `f`, from the start `x0` with the initial step per axis.
NelderMead nelderMead(const std::function<double(const std::vector<double>&)>& f, const std::vector<double>& x0,
                             const std::vector<double>& steps, int maxEvaluations);

}  // namespace lumi::measure
