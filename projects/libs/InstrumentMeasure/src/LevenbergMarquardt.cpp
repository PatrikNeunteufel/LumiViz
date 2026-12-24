/**
 * @file   LevenbergMarquardt.cpp
 * @brief  The calculation for `InstrumentMeasure/LevenbergMarquardt.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/LevenbergMarquardt.hpp"

namespace lumi::measure
{

double sumOfSquares(const std::vector<double>& r)
{
    double s = 0.0;
    for (const double v : r) s += v * v;
    return s;
}

std::vector<double> diagonalJtJ(const Matrix& j)
{
    std::vector<double> d(j.columns, 0.0);
    for (std::size_t i = 0; i < j.rows; ++i)
        for (std::size_t k = 0; k < j.columns; ++k) d[k] += j(i, k) * j(i, k);
    return d;
}

std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda)
{
    const std::size_t n = j.columns;
    Matrix a(n, n);
    std::vector<double> g(n, 0.0);
    for (std::size_t i = 0; i < j.rows; ++i)
        for (std::size_t p = 0; p < n; ++p)
        {
            const double jp = j(i, p);
            if (jp == 0.0) continue;
            g[p] -= jp * r[i];
            for (std::size_t q = p; q < n; ++q) a(p, q) += jp * j(i, q);
        }
    double largest = 0.0;
    for (std::size_t p = 0; p < n; ++p)
    {
        for (std::size_t q = 0; q < p; ++q) a(p, q) = a(q, p);
        largest = std::max(largest, a(p, p));
    }
    const double noiseFloor = largest > 0.0 ? largest * 1e-12 : 1e-12;
    for (std::size_t p = 0; p < n; ++p) a(p, p) += lambda * std::max(a(p, p), noiseFloor);
    return solve(std::move(a), std::move(g));
}

std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda, const std::vector<bool>& free)
{
    std::vector<std::size_t> columns;
    for (std::size_t p = 0; p < j.columns; ++p)
        if (free[p]) columns.push_back(p);
    if (columns.size() == j.columns) return lmStep(j, r, lambda);
    std::vector<double> delta(j.columns, 0.0);
    if (columns.empty()) return delta;
    Matrix jf(j.rows, columns.size());
    for (std::size_t i = 0; i < j.rows; ++i)
        for (std::size_t q = 0; q < columns.size(); ++q) jf(i, q) = j(i, columns[q]);
    const std::vector<double> d = lmStep(jf, r, lambda);
    for (std::size_t q = 0; q < columns.size(); ++q) delta[columns[q]] = d[q];
    return delta;
}

std::vector<double> clampInto(const LmSpace& space, std::vector<double> x)
{
    for (std::size_t j = 0; j < x.size(); ++j) x[j] = std::clamp(x[j], space.bottom[j], space.top[j]);
    return x;
}

std::vector<std::size_t> atLimitIn(const LmSpace& space, const std::vector<double>& x)
{
    std::vector<std::size_t> g;
    for (std::size_t j = 0; j < x.size(); ++j)
        if (x[j] <= space.bottom[j] || x[j] >= space.top[j]) g.push_back(j);
    return g;
}

LmResult levenbergMarquardt(const LmResiduals& residuals, const LmJacobi& jacobi, const LmStart& start, const LmSpace& space,
                                     const LmSettings& settings, const LmObserver& observer)
{
    LmResult e;
    e.x = clampInto(space, start.x);
    if (start.r.empty())
    {
        e.r = residuals(e.x);
        ++e.evaluations;
    }
    else
        e.r = start.r;
    e.rest = sumOfSquares(e.r);
    e.lambda = start.lambda;
    e.iterations = start.iteration;
    while (e.end.empty())
    {
        if (e.iterations >= settings.maxIterations)
        {
            e.end = "Iterationen";
            break;
        }
        LmIteration it;
        it.index = ++e.iterations;
        it.residualBefore = e.rest;
        it.lambdaBefore = e.lambda;
        const Matrix j = jacobi(e.x, e.r);
        it.diagonal = diagonalJtJ(j);
        bool tiny = false;
        while (it.attempts < settings.maxAttempts)
        {
            const std::vector<double> delta = lmStep(j, e.r, e.lambda);
            std::vector<double> xn(e.x.size());
            for (std::size_t k = 0; k < xn.size(); ++k) xn[k] = e.x[k] + delta[k];
            xn = clampInto(space, std::move(xn));
            double share = 0.0;
            for (std::size_t k = 0; k < xn.size(); ++k) share = std::max(share, std::abs(xn[k] - e.x[k]) / space.end[k]);
            it.stepShare = share;
            // ME4 a (S177, like IC fitting): the small step is evaluated too — if it lowers the residual, it is taken;
            // then the end
            if (share < 1.0) tiny = true;
            std::vector<double> rn = residuals(xn);
            ++e.evaluations;
            ++it.attempts;
            ++it.residualEvaluations;
            const double newResidual = sumOfSquares(rn);
            if (newResidual < e.rest)
            {
                e.x = std::move(xn);
                e.r = std::move(rn);
                e.rest = newResidual;
                e.lambda /= settings.lambdaFactor;
                it.accepted = true;
                break;
            }
            ++it.discarded;
            if (tiny) break;
            e.lambda *= settings.lambdaFactor;
        }
        if (tiny) e.end = "Schritte klein";
        else if (!it.accepted) e.end = "kein besserer Schritt";
        it.x = e.x;
        it.r = e.r;
        it.rest = e.rest;
        it.lambda = e.lambda;
        it.atLimit = atLimitIn(space, e.x);
        if (e.end.empty() && e.iterations >= settings.maxIterations) e.end = "Iterationen";
        it.end = e.end;
        if (observer) observer(it);
    }
    e.atLimit = atLimitIn(space, e.x);
    return e;
}

std::vector<double> differenceSteps(const LmSpace& space, const std::vector<double>& x, const std::vector<double>& mass)
{
    std::vector<double> h(x.size());
    for (std::size_t j = 0; j < x.size(); ++j) h[j] = x[j] + mass[j] <= space.top[j] ? mass[j] : -mass[j];
    return h;
}

Matrix jacobiPerGroup(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r,
                             const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& h,
                             const std::vector<std::vector<std::size_t>>& rows)
{
    std::vector<std::vector<double>> points;
    for (const std::vector<std::size_t>& g : groups)
    {
        std::vector<double> p = x;
        for (const std::size_t j : g) p[j] += h[j];
        points.push_back(std::move(p));
    }
    const std::vector<std::vector<double>> rs = many(points);
    Matrix jm(r.size(), x.size());
    for (std::size_t gi = 0; gi < groups.size(); ++gi)
        for (const std::size_t j : groups[gi])
            for (const std::size_t i : rows[j]) jm(i, j) = (rs[gi][i] - r[i]) / h[j];
    return jm;
}

Matrix jacobiSingly(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r, const std::vector<double>& h)
{
    std::vector<std::vector<double>> points;
    for (std::size_t j = 0; j < x.size(); ++j)
    {
        std::vector<double> p = x;
        p[j] += h[j];
        points.push_back(std::move(p));
    }
    const std::vector<std::vector<double>> rs = many(points);
    Matrix jm(r.size(), x.size());
    for (std::size_t j = 0; j < x.size(); ++j)
        for (std::size_t i = 0; i < r.size(); ++i) jm(i, j) = (rs[j][i] - r[i]) / h[j];
    return jm;
}

LmResultBlocks levenbergMarquardtPerBlock(const LmResidualsBlocks& residuals, const std::vector<LmBlock>& blocks,
                                                   const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& difference,
                                                   const LmStartBlocks& start, const LmSpace& space, const LmSettings& settings,
                                                   const LmObserverBlocks& observer)
{
    const std::size_t nb = blocks.size();
    LmResultBlocks e;
    e.x = clampInto(space, start.x);
    e.iterations = start.index;
    e.blocks.resize(nb);
    std::vector<std::size_t> blockOf(e.x.size(), nb);
    std::vector<std::size_t> columnOf(e.x.size(), 0);
    for (std::size_t b = 0; b < nb; ++b)
    {
        for (std::size_t q = 0; q < blocks[b].parameter.size(); ++q)
        {
            blockOf[blocks[b].parameter[q]] = b;
            columnOf[blocks[b].parameter[q]] = q;
        }
        LmBlockStatus& st = e.blocks[b];
        st.lambda = start.lambda.empty() ? settings.lambdaStart : start.lambda[b];
        st.iterations = start.iteration.empty() ? 0 : start.iteration[b];
        st.end = start.end.empty() ? std::string() : start.end[b];
    }
    {
        std::vector<std::size_t> all(nb);
        for (std::size_t b = 0; b < nb; ++b) all[b] = b;
        const std::vector<std::vector<double>> rs = residuals({e.x}, all);
        e.evaluations += static_cast<int>(nb);
        for (std::size_t b = 0; b < nb; ++b)
        {
            e.blocks[b].r = rs[b];
            e.blocks[b].rest = sumOfSquares(rs[b]);
            ++e.blocks[b].evaluations;
        }
    }
    while (true)
    {
        std::vector<std::size_t> active;
        std::vector<std::size_t> activeIndex(nb, nb);
        for (std::size_t b = 0; b < nb; ++b)
        {
            LmBlockStatus& st = e.blocks[b];
            if (st.end.empty() && st.iterations >= settings.maxIterations) st.end = "Iterationen";
            if (st.end.empty())
            {
                activeIndex[b] = active.size();
                active.push_back(b);
            }
        }
        if (active.empty()) break;
        LmIterationBlocks it;
        it.index = ++e.iterations;
        it.blocks.resize(nb);
        std::vector<bool> parameterActive(e.x.size(), false);
        for (const std::size_t b : active)
        {
            for (const std::size_t j : blocks[b].parameter) parameterActive[j] = true;
            LmBlockStatus& st = e.blocks[b];
            LmBlockStep& s = it.blocks[b];
            s.active = true;
            s.residualBefore = st.rest;
            s.lambdaBefore = st.lambda;
            ++st.iterations;
        }

        // (1) the Jacobian per active block: one evaluation per group, all groups in one call
        const std::vector<double> h = differenceSteps(space, e.x, difference);
        std::vector<std::vector<double>> points;
        std::vector<std::size_t> groupOf;
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            std::vector<double> p = e.x;
            bool displaced = false;
            for (const std::size_t j : groups[g])
                if (parameterActive[j])
                {
                    p[j] += h[j];
                    displaced = true;
                }
            if (!displaced) continue;
            points.push_back(std::move(p));
            groupOf.push_back(g);
        }
        std::vector<Matrix> jb(nb);
        for (const std::size_t b : active) jb[b] = Matrix(e.blocks[b].r.size(), blocks[b].parameter.size());
        if (!points.empty())
        {
            const std::vector<std::vector<double>> rs = residuals(points, active);
            it.evaluations += static_cast<int>(points.size() * active.size());
            for (std::size_t pi = 0; pi < points.size(); ++pi)
                for (const std::size_t j : groups[groupOf[pi]])
                {
                    if (!parameterActive[j]) continue;
                    const std::size_t b = blockOf[j];
                    const std::vector<double>& rr = rs[pi * active.size() + activeIndex[b]];
                    const std::vector<double>& r0 = e.blocks[b].r;
                    for (std::size_t i = 0; i < r0.size(); ++i) jb[b](i, columnOf[j]) = (rr[i] - r0[i]) / h[j];
                }
        }

        // A3: parameters without effect get no step
        std::vector<std::vector<bool>> free(nb);
        for (const std::size_t b : active)
        {
            LmBlockStep& s = it.blocks[b];
            s.diagonal = diagonalJtJ(jb[b]);
            free[b].assign(blocks[b].parameter.size(), true);
            for (std::size_t q = 0; q < blocks[b].parameter.size(); ++q)
            {
                const std::size_t j = blocks[b].parameter[q];
                if (std::sqrt(s.diagonal[q]) * (space.top[j] - space.bottom[j]) < settings.minEffect)
                {
                    free[b][q] = false;
                    s.withoutEffect.push_back(j);
                }
            }
        }

        // (2) the attempts: every block still undecided with its own λ, all in one common point
        std::vector<bool> decided(nb, false);
        std::vector<bool> tiny(nb, false);
        while (true)
        {
            std::vector<double> xv = e.x;
            std::vector<std::size_t> attempt;
            for (const std::size_t b : active)
            {
                if (decided[b]) continue;
                LmBlockStep& s = it.blocks[b];
                if (s.attempts >= settings.maxAttempts)
                {
                    decided[b] = true;
                    continue;
                }
                const LmBlockStatus& st = e.blocks[b];
                const std::vector<double> delta = lmStep(jb[b], st.r, st.lambda, free[b]);
                double share = 0.0;
                for (std::size_t q = 0; q < delta.size(); ++q)
                {
                    const std::size_t j = blocks[b].parameter[q];
                    xv[j] = std::clamp(e.x[j] + delta[q], space.bottom[j], space.top[j]);
                    share = std::max(share, std::abs(xv[j] - e.x[j]) / space.end[j]);
                }
                s.stepShare = share;
                // ME4 a (S177, like IC fitting): the small step is evaluated too — if it lowers the residual, it is
                // taken; then the end
                if (share < 1.0) tiny[b] = true;
                attempt.push_back(b);
            }
            if (attempt.empty()) break;
            const std::vector<std::vector<double>> rv = residuals({xv}, attempt);
            it.evaluations += static_cast<int>(attempt.size());
            for (std::size_t k = 0; k < attempt.size(); ++k)
            {
                const std::size_t b = attempt[k];
                LmBlockStatus& st = e.blocks[b];
                LmBlockStep& s = it.blocks[b];
                ++st.evaluations;
                ++s.attempts;
                const double newResidual = sumOfSquares(rv[k]);
                if (newResidual < st.rest)
                {
                    for (const std::size_t j : blocks[b].parameter) e.x[j] = xv[j];
                    st.r = rv[k];
                    st.rest = newResidual;
                    st.lambda /= settings.lambdaFactor;
                    s.accepted = true;
                    decided[b] = true;
                    continue;
                }
                ++s.discarded;
                if (tiny[b])
                {
                    decided[b] = true;
                    continue;
                }
                st.lambda *= settings.lambdaFactor;
            }
        }

        // (3) the end per block
        for (const std::size_t b : active)
        {
            LmBlockStatus& st = e.blocks[b];
            LmBlockStep& s = it.blocks[b];
            if (tiny[b]) st.end = "Schritte klein";
            else if (!s.accepted) st.end = "kein besserer Schritt";
            if (st.end.empty() && st.iterations >= settings.maxIterations) st.end = "Iterationen";
            s.rest = st.rest;
            s.lambda = st.lambda;
            s.end = st.end;
            st.diagonal = s.diagonal;
            st.withoutEffect = s.withoutEffect;
        }
        e.evaluations += it.evaluations;
        it.x = e.x;
        if (observer) observer(it);
    }
    e.atLimit = atLimitIn(space, e.x);
    return e;
}

}  // namespace lumi::measure
