/**
 * @file Fitting.cpp
 * @brief The fitting tool (derivation in the header of `Fitting.hpp`; from IC `rechnung/setzen/Fitting.cpp`, bb7e6d6,
 *        journal J24)
 */
#include "InstrumentMeasure/Fitting.hpp"

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/LevenbergMarquardt.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace lumi::measure::fitting
{

using core_models::parallelPer;

namespace
{

double toU(const Parameter& p, double x)
{
    if (p.scale == Scale::Log) return std::log(x / p.bottom) / std::log(p.top / p.bottom);
    return (x - p.bottom) / (p.top - p.bottom);
}

double fromU(const Parameter& p, double u)
{
    u = std::clamp(u, 0.0, 1.0);
    if (p.scale == Scale::Log) return p.bottom * std::pow(p.top / p.bottom, u);
    return p.bottom + u * (p.top - p.bottom);
}

/// The state per group (L8).
struct State
{
    std::vector<double> u;
    std::vector<bool> free;  ///< is being searched
    double lambda = 1e-2;
    double rest = 0.0;
    std::vector<double> r;
    bool done = false;
    int iterations = 0;  ///< number of iterations in which the group was active (like `LmBlockStatus::iterations`)
    std::string end;
    std::vector<std::size_t> withoutEffect;  ///< A3, from the last iteration
};

/// ME3 a: step and end per parameter (0 = from the settings).
double stepOf(const Parameter& p, const Settings& e)
{
    return p.step > 0.0 ? p.step : e.stepH;
}

double endOf(const Parameter& p, const Settings& e)
{
    return p.end > 0.0 ? p.end : e.end;
}

/// In the log the end reasons are written without spaces (read with `>>`).
std::string withoutSpaces(std::string s)
{
    std::replace(s.begin(), s.end(), ' ', '_');
    return s;
}

std::string withSpaces(std::string s)
{
    std::replace(s.begin(), s.end(), '_', ' ');
    return s;
}

std::vector<double> valuesFrom(const Group& g, const std::vector<double>& u)
{
    std::vector<double> w(u.size());
    for (std::size_t j = 0; j < u.size(); ++j) w[j] = fromU(g.parameter[j], u[j]);
    return w;
}

/// Per measured quantity the deviation as in `measurement::compare`: r in the scale of the quantity; if the value is
/// missing (or, for a factor, not positive), it counts with `kMissingRatio`.
std::vector<measure::Deviation> deviationFrom(const Group& g, const std::vector<double>& m)
{
    std::vector<measure::Deviation> out;
    for (std::size_t i = 0; i < g.targets.size(); ++i)
    {
        const MeasuredQuantity& z = g.targets[i];
        measure::Deviation a;
        a.size = z.name;
        a.scale = z.scale;
        a.target = z.target;
        a.tolerance = z.tolerance;
        const bool valid = i < m.size() && std::isfinite(m[i]) && (z.scale != measure::Scale::Factor || (m[i] > 0.0 && z.target > 0.0));
        if (valid)
        {
            a.model = m[i];
            a.residual = (z.scale == measure::Scale::Factor ? std::log(m[i] / z.target) : m[i] - z.target) / z.tolerance;
            a.ratio = std::abs(a.residual);
        }
        else
        {
            a.missing = true;
            a.residual = a.ratio = measure::kMissingRatio;
        }
        a.hit = !a.missing && a.ratio <= 1.0;
        out.push_back(std::move(a));
    }
    return out;
}

std::vector<double> residuals(const Group& g, const std::vector<double>& m)
{
    std::vector<double> r;
    for (const measure::Deviation& a : deviationFrom(g, m)) r.push_back(a.residual);
    return r;
}

int countAudible(const std::vector<measure::Deviation>& quantities, const measure::HearingThresholds* thresholds)
{
    int n = 0;
    for (const measure::Deviation& a : quantities)
        n += (thresholds != nullptr ? measure::audiblyHit(*thresholds, a) : a.hit) ? 1 : 0;
    return n;
}

/// Many evaluations on the pool (L8): per task (group, u) the residual vector.
std::vector<std::vector<double>> evaluateAll(const std::vector<Group>& groups, const Model& model,
                                           const std::vector<std::pair<std::size_t, std::vector<double>>>& tasks, unsigned threads)
{
    std::vector<std::vector<double>> out(tasks.size());
    parallelPer(
        tasks.size(),
        [&](std::size_t k) {
            const Group& g = groups[tasks[k].first];
            out[k] = residuals(g, model(tasks[k].first, valuesFrom(g, tasks[k].second)));
        },
        threads);
    return out;
}

std::string logFile(const std::string& folder, int iteration)
{
    char z[32];
    std::snprintf(z, sizeof z, "iteration_%03d.tsv", iteration);
    return (std::filesystem::path(folder) / z).string();
}

void writeLog(const std::string& folder, int iteration, const std::vector<Group>& groups, const std::vector<State>& z)
{
    if (folder.empty()) return;
    std::filesystem::create_directories(folder);
    std::ofstream out(logFile(folder, iteration));
    out << "# gruppe\tlambda\trest\tfertig\tende\titerationen\tu …\n";
    for (std::size_t g = 0; g < groups.size(); ++g)
    {
        char z0[64];
        std::snprintf(z0, sizeof z0, "%.17g\t%.17g", z[g].lambda, z[g].rest);
        out << groups[g].name << '\t' << z0 << '\t' << (z[g].done ? 1 : 0) << '\t' << (z[g].end.empty() ? "-" : withoutSpaces(z[g].end)) << '\t'
            << z[g].iterations;
        for (const double u : z[g].u)
        {
            char zz[32];
            std::snprintf(zz, sizeof zz, "\t%.17g", u);
            out << zz;
        }
        out << '\n';
    }
}

/// Read the last iteration (L7: resume); 0 if there is none.
int readLog(const std::string& folder, const std::vector<Group>& groups, std::vector<State>& z)
{
    if (folder.empty() || !std::filesystem::exists(folder)) return 0;
    int last = 0;
    for (int i = 1; i < 10000; ++i)
        if (std::filesystem::exists(logFile(folder, i)))
            last = i;
        else
            break;
    if (last == 0) return 0;
    std::ifstream in(logFile(folder, last));
    std::string row;
    std::size_t g = 0;
    while (std::getline(in, row) && g < groups.size())
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream s(row);
        std::string name, end;
        int done = 0;
        s >> name >> z[g].lambda >> z[g].rest >> done >> end >> z[g].iterations;
        // "Iterationen" is not an end: resuming computes on if more are allowed
        end = end == "-" ? "" : withSpaces(end);
        z[g].done = done != 0 && end != "Iterationen";
        z[g].end = z[g].done ? end : "";
        for (double& u : z[g].u) s >> u;
        ++g;
    }
    return last;
}

}  // namespace

Report set(std::vector<Group>& groups, const Model& model, const Settings& e)
{
    Report report;
    const std::size_t ng = groups.size();
    std::vector<State> z(ng);
    for (std::size_t g = 0; g < ng; ++g)
    {
        for (const Parameter& p : groups[g].parameter)
        {
            z[g].u.push_back(std::clamp(toU(p, p.value), 0.0, 1.0));
            z[g].free.push_back(!p.fixed && !p.wavy);
        }
        z[g].lambda = e.lambdaStart;
    }
    report.groups.resize(ng);
    for (std::size_t g = 0; g < ng; ++g) report.groups[g].name = groups[g].name;
    for (std::size_t g = 0; g < ng; ++g)
        report.groups[g].quantitiesStart = deviationFrom(groups[g], model(g, valuesFrom(groups[g], z[g].u)));
    int start = 0;
    if (e.start)
    {
        start = e.start->number;
        for (std::size_t g = 0; g < ng; ++g)
        {
            if (g < e.start->lambda.size()) z[g].lambda = e.start->lambda[g];
            if (g < e.start->iteration.size()) z[g].iterations = e.start->iteration[g];
            if (g < e.start->end.size()) z[g].end = e.start->end[g];
            z[g].done = !z[g].end.empty() && z[g].end != "Iterationen";
            if (!z[g].done) z[g].end.clear();
        }
    }
    else if (e.resume)
        start = readLog(e.logFolder, groups, z);
    report.firstIteration = start;
    // the start: residuals
    {
        std::vector<std::pair<std::size_t, std::vector<double>>> a;
        for (std::size_t g = 0; g < ng; ++g) a.push_back({g, z[g].u});
        const auto r = evaluateAll(groups, model, a, e.threads);
        for (std::size_t g = 0; g < ng; ++g)
        {
            z[g].r = r[g];
            z[g].rest = measure::sumOfSquares(r[g]);
            if (start == 0) report.groups[g].residualStart = z[g].rest;
        }
    }
    const auto jacobi = [&](double factor, const std::vector<std::size_t>& which) {
        // one evaluation per group and free column — all in one pool call (L8)
        std::vector<std::pair<std::size_t, std::vector<double>>> a;
        std::vector<std::pair<std::size_t, std::size_t>> where;
        for (const std::size_t g : which)
            for (std::size_t j = 0; j < z[g].u.size(); ++j)
            {
                if (groups[g].parameter[j].fixed) continue;
                std::vector<double> u = z[g].u;
                const double h = factor * stepOf(groups[g].parameter[j], e);
                u[j] = u[j] + h <= 1.0 ? u[j] + h : u[j] - h;
                a.push_back({g, u});
                where.push_back({g, j});
            }
        const auto r = evaluateAll(groups, model, a, e.threads);
        std::vector<measure::Matrix> jj(ng);
        for (const std::size_t g : which) jj[g] = measure::Matrix(groups[g].targets.size(), z[g].u.size());
        for (std::size_t k = 0; k < a.size(); ++k)
        {
            const auto [g, j] = where[k];
            const double hh = a[k].second[j] - z[g].u[j];
            for (std::size_t i = 0; i < groups[g].targets.size(); ++i) jj[g](i, j) = (r[k][i] - z[g].r[i]) / hh;
        }
        return jj;
    };
    std::vector<std::size_t> all(ng);
    for (std::size_t g = 0; g < ng; ++g) all[g] = g;
    // L9 and L11 before the run (also after resuming — cheap): effect per parameter, noisy columns
    {
        const auto j1 = jacobi(1.0, all);
        const auto j2 = jacobi(0.5, all);
        for (std::size_t g = 0; g < ng; ++g)
        {
            std::vector<double> diag(z[g].u.size(), 0.0);
            double largest = 0.0;
            for (std::size_t j = 0; j < z[g].u.size(); ++j)
            {
                for (std::size_t i = 0; i < groups[g].targets.size(); ++i) diag[j] += j1[g](i, j) * j1[g](i, j);
                largest = std::max(largest, diag[j]);
            }
            for (std::size_t j = 0; j < z[g].u.size(); ++j)
            {
                Parameter& p = groups[g].parameter[j];
                if (p.fixed) continue;
                if (diag[j] <= e.effectMin * largest || diag[j] == 0.0)
                {
                    p.fixed = true;
                    z[g].free[j] = false;
                    report.groups[g].ineffective.push_back(p.name);
                    continue;
                }
                double d = 0.0, n = 0.0;
                for (std::size_t i = 0; i < groups[g].targets.size(); ++i)
                {
                    d += std::pow(j1[g](i, j) - j2[g](i, j), 2);
                    n += std::pow(j1[g](i, j), 2);
                }
                if (std::sqrt(d / std::max(n, 1e-300)) > e.noiseLimit) report.groups[g].noisy.push_back(p.name);
            }
        }
        // L12: wavy quantities first in one dimension (grid, then golden section), per group (not after
        // resuming: they are already set then)
        for (std::size_t g = 0; g < ng && start == 0; ++g)
            for (std::size_t j = 0; j < z[g].u.size(); ++j)
            {
                const Parameter& p = groups[g].parameter[j];
                if (!p.wavy || p.fixed) continue;
                // L16: if another free parameter shares the percept, no staggering alone
                bool shared = false;
                for (std::size_t k = 0; k < z[g].u.size() && !p.carries.empty(); ++k)
                    if (k != j && !groups[g].parameter[k].fixed && groups[g].parameter[k].carries == p.carries) shared = true;
                if (shared)
                {
                    report.groups[g].notStaggered.push_back(p.name);
                    continue;
                }
                std::vector<std::pair<std::size_t, std::vector<double>>> a;
                for (int k = 0; k < e.wavinessGrid; ++k)
                {
                    std::vector<double> u = z[g].u;
                    u[j] = static_cast<double>(k) / (e.wavinessGrid - 1);
                    a.push_back({g, u});
                }
                const auto r = evaluateAll(groups, model, a, e.threads);
                int best = 0;
                for (int k = 1; k < e.wavinessGrid; ++k)
                    if (measure::sumOfSquares(r[static_cast<std::size_t>(k)]) < measure::sumOfSquares(r[static_cast<std::size_t>(best)])) best = k;
                double lo = std::max(0.0, (best - 1.0) / (e.wavinessGrid - 1)), hi = std::min(1.0, (best + 1.0) / (e.wavinessGrid - 1));
                const double phi = 0.5 * (std::sqrt(5.0) - 1.0);
                const auto f = [&](double uu) {
                    std::vector<double> u = z[g].u;
                    u[j] = uu;
                    return measure::sumOfSquares(residuals(groups[g], model(g, valuesFrom(groups[g], u))));
                };
                double x1 = hi - phi * (hi - lo), x2 = lo + phi * (hi - lo), f1 = f(x1), f2 = f(x2);
                for (int it = 0; it < 40; ++it)
                {
                    if (f1 < f2)
                    {
                        hi = x2;
                        x2 = x1;
                        f2 = f1;
                        x1 = hi - phi * (hi - lo);
                        f1 = f(x1);
                    }
                    else
                    {
                        lo = x1;
                        x1 = x2;
                        f1 = f2;
                        x2 = lo + phi * (hi - lo);
                        f2 = f(x2);
                    }
                }
                z[g].u[j] = 0.5 * (lo + hi);
                z[g].r = residuals(groups[g], model(g, valuesFrom(groups[g], z[g].u)));
                z[g].rest = measure::sumOfSquares(z[g].r);
            }
    }
    // LM per group with its own λ (L8) — in LumiViz the LM per block (7.5.12 A2/A3; ME3 a): x holds the u of all groups
    // one after the other, a block the free parameters of a group, the group of the finite difference the k-th free
    // column of every group (at most one parameter per block)
    {
        std::vector<std::size_t> from(ng + 1, 0);
        for (std::size_t g = 0; g < ng; ++g) from[g + 1] = from[g] + z[g].u.size();
        measure::LmSpace space;
        std::vector<double> difference;
        std::vector<double> x0;
        std::vector<measure::LmBlock> blocks(ng);
        std::vector<std::vector<std::size_t>> columns;
        for (std::size_t g = 0; g < ng; ++g)
        {
            std::size_t k = 0;
            for (std::size_t j = 0; j < z[g].u.size(); ++j)
            {
                const Parameter& p = groups[g].parameter[j];
                space.bottom.push_back(0.0);
                space.top.push_back(1.0);
                space.end.push_back(endOf(p, e));
                difference.push_back(stepOf(p, e));
                x0.push_back(z[g].u[j]);
                if (!z[g].free[j]) continue;
                blocks[g].parameter.push_back(from[g] + j);
                if (columns.size() <= k) columns.resize(k + 1);
                columns[k++].push_back(from[g] + j);
            }
        }
        measure::LmStartBlocks lmStart(x0);
        lmStart.index = start;
        for (std::size_t g = 0; g < ng; ++g)
        {
            lmStart.lambda.push_back(z[g].lambda);
            lmStart.iteration.push_back(z[g].iterations);
            // a group without a free parameter has nothing to search
            lmStart.end.push_back(z[g].done ? z[g].end : (blocks[g].parameter.empty() ? std::string("keine freien Parameter") : std::string()));
        }
        const auto uOf = [&](const std::vector<double>& x, std::size_t g) {
            return std::vector<double>(x.begin() + static_cast<std::ptrdiff_t>(from[g]), x.begin() + static_cast<std::ptrdiff_t>(from[g + 1]));
        };
        const measure::LmResidualsBlocks residuals = [&](const std::vector<std::vector<double>>& points, const std::vector<std::size_t>& which) {
            std::vector<std::pair<std::size_t, std::vector<double>>> tasks;
            for (const std::vector<double>& p : points)
                for (const std::size_t g : which) tasks.push_back({g, uOf(p, g)});
            return evaluateAll(groups, model, tasks, e.threads);
        };
        measure::LmSettings lm;
        lm.lambdaStart = e.lambdaStart;
        lm.lambdaFactor = e.lambdaFactor;
        lm.maxIterations = e.maxIterations;
        lm.maxAttempts = e.maxAttempts;
        lm.minEffect = e.minEffect;
        const measure::LmObserverBlocks perIteration = [&](const measure::LmIterationBlocks& it) {
            for (std::size_t g = 0; g < ng; ++g)
            {
                const measure::LmBlockStep& s = it.blocks[g];
                z[g].u = uOf(it.x, g);
                if (!s.active) continue;
                z[g].lambda = s.lambda;
                z[g].rest = s.rest;
                z[g].end = s.end;
                z[g].done = !s.end.empty();
                ++z[g].iterations;
                z[g].withoutEffect.clear();
                for (const std::size_t j : s.withoutEffect) z[g].withoutEffect.push_back(j - from[g]);
            }
            writeLog(e.logFolder, it.index, groups, z);
            if (!e.observer) return;
            Iteration out;
            out.number = it.index;
            out.evaluations = it.evaluations;
            for (std::size_t g = 0; g < ng; ++g)
            {
                const measure::LmBlockStep& s = it.blocks[g];
                GroupStep gs;
                gs.active = s.active;
                gs.accepted = s.accepted;
                gs.residualBefore = s.active ? s.residualBefore : z[g].rest;
                gs.rest = z[g].rest;
                gs.lambdaBefore = s.active ? s.lambdaBefore : z[g].lambda;
                gs.lambda = z[g].lambda;
                gs.attempts = s.attempts;
                gs.discarded = s.discarded;
                gs.iterations = z[g].iterations;
                gs.values = valuesFrom(groups[g], z[g].u);
                gs.diagonal.assign(z[g].u.size(), 0.0);
                for (std::size_t q = 0; q < s.diagonal.size() && q < blocks[g].parameter.size(); ++q)
                    gs.diagonal[blocks[g].parameter[q] - from[g]] = s.diagonal[q];
                gs.withoutEffect = z[g].withoutEffect;
                gs.end = z[g].end;
                out.groups.push_back(std::move(gs));
            }
            e.observer(out);
        };
        const measure::LmResultBlocks result =
            measure::levenbergMarquardtPerBlock(residuals, blocks, columns, difference, lmStart, space, lm, perIteration);
        for (std::size_t g = 0; g < ng; ++g)
        {
            z[g].u = uOf(result.x, g);
            z[g].rest = result.blocks[g].rest;
            z[g].r = result.blocks[g].r;
            z[g].lambda = result.blocks[g].lambda;
            z[g].end = result.blocks[g].end;
            z[g].done = !z[g].end.empty() && z[g].end != "Iterationen";
        }
    }
    // the report (L7, L13, L14): matches and residual, diagonal, limits, audible
    const auto jEnd = jacobi(1.0, all);
    for (std::size_t g = 0; g < ng; ++g)
    {
        GroupReport& b = report.groups[g];
        b.values = valuesFrom(groups[g], z[g].u);
        for (std::size_t j = 0; j < z[g].u.size(); ++j) groups[g].parameter[j].value = b.values[j];
        b.rest = z[g].rest;
        b.iterations = z[g].iterations;
        b.end = z[g].done ? z[g].end : "Iterationen";
        b.lambda = z[g].lambda;
        for (const std::size_t j : z[g].withoutEffect) b.withoutEffect.push_back(groups[g].parameter[j].name);
        b.quantities = deviationFrom(groups[g], model(g, b.values));
        for (const measure::Deviation& a : b.quantities) b.hitCount += a.hit ? 1 : 0;
        b.audiblyHit = countAudible(b.quantities, e.hearingThresholds);
        b.diagonal.assign(z[g].u.size(), 0.0);
        for (std::size_t j = 0; j < z[g].u.size(); ++j)
        {
            for (std::size_t i = 0; i < groups[g].targets.size(); ++i) b.diagonal[j] += jEnd[g](i, j) * jEnd[g](i, j);
            if (!groups[g].parameter[j].fixed && (z[g].u[j] < 1e-3 || z[g].u[j] > 1.0 - 1e-3)) b.atLimit.push_back(groups[g].parameter[j].name);
        }
    }
    return report;
}

std::string Report::text() const
{
    std::ostringstream s;
    s << "Suggestion (L18): set only after a passed probe and by ear\n";
    for (const GroupReport& g : groups)
    {
        s << g.name << ": Rest " << g.residualStart << " → " << g.rest << ", matches " << g.hitCount << ", audibly hit " << g.audiblyHit << ", iterations "
          << g.iterations << " (" << g.end << ")";
        if (!g.ineffective.empty())
        {
            s << "; without effect:";
            for (const auto& n : g.ineffective) s << ' ' << n;
        }
        if (!g.noisy.empty())
        {
            s << "; noisy:";
            for (const auto& n : g.noisy) s << ' ' << n;
        }
        if (!g.notStaggered.empty())
        {
            s << "; not staggered (L16):";
            for (const auto& n : g.notStaggered) s << ' ' << n;
        }
        if (!g.atLimit.empty())
        {
            s << "; at the limit:";
            for (const auto& n : g.atLimit) s << ' ' << n;
        }
        s << '\n';
    }
    return s.str();
}

std::vector<std::pair<double, std::vector<double>>> cut(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points)
{
    std::vector<std::pair<double, std::vector<double>>> out(static_cast<std::size_t>(std::max(2, points)));
    std::vector<double> values;
    for (const Parameter& p : g.parameter) values.push_back(p.value);
    parallelPer(out.size(), [&](std::size_t k) {
        std::vector<double> w = values;
        w[parameter] = fromU(g.parameter[parameter], static_cast<double>(k) / (out.size() - 1));
        out[k] = {w[parameter], model(group, w)};
    });
    return out;
}

std::vector<int> waviness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points)
{
    const auto s = cut(g, group, parameter, model, points);
    std::vector<std::vector<double>> rs;
    for (const auto& [x, m] : s) rs.push_back(residuals(g, m));
    std::vector<int> minima(g.targets.size(), 0);
    for (std::size_t i = 0; i < g.targets.size(); ++i)
    {
        const auto r = [&](std::size_t k) { return std::abs(rs[k][i]); };
        for (std::size_t k = 1; k + 1 < s.size(); ++k)
            if (r(k) < r(k - 1) && r(k) <= r(k + 1)) ++minima[i];
    }
    return minima;
}

std::vector<measure::Deviation> deviations(const Group& g, std::size_t group, const Model& model, const std::vector<double>& values)
{
    return deviationFrom(g, model(group, values));
}

Smoothness smoothness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points)
{
    const auto s = cut(g, group, parameter, model, points);
    std::vector<double> sum;
    for (const auto& [x, m] : s) sum.push_back(measure::sumOfSquares(residuals(g, m)));
    Smoothness gl;
    const std::size_t n = sum.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const bool left = k == 0 || sum[k] < sum[k - 1];
        const bool right = k + 1 == n || sum[k] < sum[k + 1];
        if (left && right) ++gl.minima;
    }
    for (std::size_t k = 0; k + 1 < n; ++k)
    {
        const double d = std::abs(sum[k + 1] - sum[k]);
        gl.meanStep += d;
        gl.largestStep = std::max(gl.largestStep, d);
    }
    gl.meanStep /= static_cast<double>(n - 1);
    return gl;
}

MultiStart fitMultiStart(const std::vector<Group>& groups, const std::vector<std::vector<std::vector<double>>>& starts, const Model& model,
                       const Settings& e)
{
    MultiStart m;
    for (std::size_t s = 0; s < starts.size(); ++s)
    {
        std::vector<Group> gs = groups;
        for (std::size_t g = 0; g < gs.size() && g < starts[s].size(); ++g)
            for (std::size_t j = 0; j < gs[g].parameter.size() && j < starts[s][g].size(); ++j) gs[g].parameter[j].value = starts[s][g][j];
        Settings es = e;
        if (!e.logFolder.empty()) es.logFolder = (std::filesystem::path(e.logFolder) / ("start_" + std::to_string(s))).string();
        m.runs.push_back(set(gs, model, es));
        m.groupsPerRun.push_back(std::move(gs));
    }
    if (m.runs.empty()) return m;
    for (std::size_t g = 0; g < groups.size(); ++g)
    {
        std::size_t best = 0;
        for (std::size_t l = 1; l < m.runs.size(); ++l)
            if (m.runs[l].groups[g].rest < m.runs[best].groups[g].rest) best = l;
        m.origin.push_back(best);
        m.best.push_back(m.groupsPerRun[best][g]);
        m.bestReport.groups.push_back(m.runs[best].groups[g]);
    }
    return m;
}

std::vector<bool> unique(const MultiStart& m, std::size_t group, const measure::HearingThresholds& thresholds)
{
    std::vector<bool> out;
    if (m.runs.empty()) return out;
    for (std::size_t i = 0; i < m.runs.front().groups[group].quantities.size(); ++i)
    {
        std::vector<const measure::Deviation*> perStart;
        for (const Report& b : m.runs) perStart.push_back(&b.groups[group].quantities[i]);
        out.push_back(measure::uniqueByHw2(thresholds, perStart));
    }
    return out;
}

std::vector<measure::KeySum> asKeys(const Report& b, bool atStart)
{
    std::vector<measure::KeySum> keys;
    for (std::size_t g = 0; g < b.groups.size(); ++g)
    {
        measure::KeySum t;
        t.midi = static_cast<int>(g);
        t.quantities = atStart ? b.groups[g].quantitiesStart : b.groups[g].quantities;
        for (const measure::Deviation& a : t.quantities)
        {
            t.sum += a.ratio * a.ratio;
            t.hit += a.hit ? 1 : 0;
            t.missingCount += a.missing ? 1 : 0;
        }
        t.done = !t.quantities.empty() && t.hit == static_cast<int>(t.quantities.size());
        keys.push_back(std::move(t));
    }
    return keys;
}

Probe probe(const std::vector<Group>& defaultValue, const MultiStart& m, const Model& model, const measure::HearingThresholds& thresholds, int smoothPoints)
{
    Probe p;
    for (std::size_t g = 0; g < m.best.size(); ++g)
    {
        const Group& best = m.best[g];
        ++p.groups;
        // (2) smoothness at the best point, all parameters that are not fixed (ineffective ones count as fixed by L9)
        bool smooth = true;
        for (std::size_t j = 0; j < best.parameter.size(); ++j)
            if (!best.parameter[j].fixed && !smoothness(best, g, j, model, smoothPoints).smooth()) smooth = false;
        p.smooth += smooth ? 1 : 0;
        if (!smooth) p.notSmooth.push_back(best.name);
        // (3) unique, without the groups not reachable by ZF1 a
        bool reachable = true;
        for (const std::string& rim : m.bestReport.groups[g].atLimit)
            for (const Parameter& par : best.parameter)
                if (par.name == rim && par.limitSourced) reachable = false;
        if (!reachable)
            p.notReachable.push_back(best.name);
        else
            for (const bool e : unique(m, g, thresholds))
            {
                ++p.measurable;
                p.unique += e ? 1 : 0;
            }
        // better than the defaults
        std::vector<double> values;
        for (const Parameter& par : defaultValue[g].parameter) values.push_back(par.value);
        p.audibleDefault += countAudible(deviations(defaultValue[g], g, model, values), &thresholds);
        p.audibleBest += countAudible(m.bestReport.groups[g].quantities, &thresholds);
    }
    return p;
}

std::string Probe::text() const
{
    std::ostringstream s;
    s << "Probe (HW3 a): " << (passed() ? "passed" : "failed") << "\n  (2) smooth " << smooth << " / " << groups << (smoothnessHolds() ? " — holds" : " — failed");
    if (!notSmooth.empty())
    {
        s << " (not smooth:";
        for (const auto& n : notSmooth) s << ' ' << n;
        s << ')';
    }
    s << "\n  (3) unique " << unique << " / " << measurable << (uniqueEnough() ? " — holds" : " — failed");
    if (!notReachable.empty())
    {
        s << " (not reachable, do not count:";
        for (const auto& n : notReachable) s << ' ' << n;
        s << ')';
    }
    s << "\n  audibly hit at the best point " << audibleBest << ", at the default " << audibleDefault
      << (betterThanDefault() ? " — better" : " — not better") << '\n';
    return s.str();
}

}  // namespace lumi::measure::fitting
