/**
 * @file Fitting.hpp
 * @note Taken over from IC `rechnung/setzen/Fitting.hpp` (bb7e6d6, IC session 5; Instrumente_IC_Konzept.md 34e-4,
 *       ME3 a, journal J24). Changed: namespace `lumi::measurement::fitting`; inside, LumiViz's LM per block
 *       (`levenbergMarquardtJeBlock`, 7.5.12 A2/A3) instead of its own LM per group; plus step and end per
 *       parameter, an observer per iteration and a start state for resuming (ME3 a).
 * @brief The fitting tool (AUFTRAG_BAU §6, step 5): Levenberg–Marquardt with limits, modelled on
 *        `messung/LevenbergMarquardt.hpp`, but **with the lessons L8–L15** (`VORBILD_FLUEGEL.md`)
 *
 * - **L8** — independent groups (per note): each group has its own λ, its own acceptance, its own end; the evaluation
 *   of all groups (Jacobian columns, trial steps) in **one** pool call each. In LumiViz the LM per block does the work
 *   (`InstrumentMeasure/LevenbergMarquardt.hpp`, one group = one block) — with **A3**: a parameter whose effect
 *   √diag(JᵀJ) in normalized space is below `Settings::minEffect` tolerances gets
 *   no step in this iteration (decided anew in each iteration; L9 fixes the completely ineffective ones beforehand).
 * - **L9** — the effect per parameter before the run (diagonal of JᵀJ): ineffective ones stay fixed and are listed in
 *   the report.
 * - **L11** — noisy columns (the Jacobian column differs with h and h/2) as a warning.
 * - **L12** — wavy quantities first in one dimension through the model (grid, then golden section), the rest afterwards.
 * - **L16** (corrects L12) — if two free parameters carry the same percept (`carries`, e.g. the beating from
 *   course detuning and polarization), neither of them is staggered alone; they are listed in the report as "not
 *   staggered". The smoothness of the **target** per parameter is checked by `waviness` before the plan.
 * - **L18** — the result is a suggestion; only what has passed the probe and has been listened to counts as set.
 * - **L7, L14** — report with matches **and** residual, diagonal, limit finding; one file per iteration, resuming
 *   reads the last one; the cut per parameter and the LM per group alone as tools.
 * - **L13 with HW1 a/HW2 a** (IC-A2) — the hearing thresholds are listed per quantity name in `werte/hoerschwellen.txt`
 *   (`messung/HearingThresholds.hpp`, scales factor, dB, Ewert, asymmetric); "audibly matched" means |d| ≤ max(τ, S).
 * - **HW2 a to HW4 a** (IC-A3) — several starting points, the best one per group (A5), uniqueness over the starting points,
 *   the smoothness per parameter (ZF8 a (2)), the probe (HW3 a) and systematic quantities (`messung/Probe.hpp`).
 *
 * The search runs in normalized space u ∈ [0, 1] per parameter (linear or logarithmic between the limits); the residual
 * is r_i = (measurement_i − target_i)/tolerance_i, on the factor scale ln(measurement_i/target_i)/tolerance_i (like
 * `Zielsumme`). Deterministic: the order of groups and columns is fixed, the pool only changes the distribution
 * (`parallelJe`).
 */
#pragma once

#include "InstrumentMeasure/HearingThresholds.hpp"
#include "InstrumentMeasure/Probe.hpp"

#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace lumi::measure::fitting
{

enum class Scale
{
    Linear,
    Log,
};

struct Parameter
{
    std::string name;
    double value = 0.0;
    double bottom = 0.0, top = 1.0;
    Scale scale = Scale::Linear;
    bool wavy = false;  ///< L12: first in one dimension
    bool fixed = false;    ///< not searched (by hand or by L9)
    std::string carries{}; ///< L16: the percept it carries (empty = no shared one)
    bool limitSourced = false;  ///< HW3 a (3): the limits have a source; if it ends there, the group is not reachable
    double step = 0.0;       ///< ME3 a: difference of the Jacobian in normalized space (0 = `Settings::stepH`)
    double end = 0.0;          ///< ME3 a: step in normalized space below which it is small (0 = `Settings::end`)
};

struct MeasuredQuantity
{
    std::string name;  ///< also the key in `werte/hoerschwellen.txt` (longest matching prefix)
    double target = 0.0;
    double tolerance = 1.0;  ///< in the scale: for a factor in ln, otherwise in the unit of the quantity
    measure::Scale scale = measure::Scale::Decibel;  ///< factor: r = ln(m/z)/τ; decibels and cents: r = (m − z)/τ
};

/// An independent group (one note): its parameters only affect its measured quantities.
struct Group
{
    std::string name;
    std::vector<Parameter> parameter;
    std::vector<MeasuredQuantity> targets;
};

/// The model: the measured quantities of the group `group` at the values `values` (in parameter units).
using Model = std::function<std::vector<double>(std::size_t group, const std::vector<double>& values)>;

/// ME3 a: what an iteration has done per group (for the caller's files).
struct GroupStep
{
    bool active = false;  ///< computed in this iteration
    bool accepted = false;
    double residualBefore = 0.0, rest = 0.0;  ///< Σ r²
    double lambdaBefore = 0.0, lambda = 0.0;
    int attempts = 0, discarded = 0;
    int iterations = 0;                ///< number of iterations in which the group was active
    std::vector<double> values;          ///< after the iteration, in parameter units
    std::vector<double> diagonal;      ///< of JᵀJ in normalized space per parameter (0: not free), before the step
    std::vector<std::size_t> withoutEffect;  ///< A3: parameters (index in the group) without a step
    std::string end;                   ///< empty as long as the group goes on
};

struct Iteration
{
    int number = 0;
    std::vector<GroupStep> groups;
    int evaluations = 0;  ///< evaluations of the model (group × point) in this iteration
};

using Observer = std::function<void(const Iteration&)>;

/// ME3 a: where the search resumes (the values are in the groups); empty lists mean λ start, 0 iterations,
/// active. Takes precedence over `Settings::logFolder`.
struct Start
{
    int number = 0;  ///< iterations already done
    std::vector<double> lambda;
    std::vector<int> iteration;
    std::vector<std::string> end;
};

struct Settings
{
    int maxIterations = 40;
    int maxAttempts = 8;
    double lambdaStart = 1e-2;
    double lambdaFactor = 10.0;
    double end = 0.001;          ///< step in normalized space (per parameter) below which it is done
    double stepH = 1e-3;       ///< difference for the Jacobian (normalized)
    double effectMin = 1e-8;     ///< L9: diagonal below effectMin·max — ineffective
    double noiseLimit = 0.3;    ///< L11: relative deviation of the column with h and h/2
    double minEffect = 0.1;  ///< A3 (LumiViz 7.5.12, SP3 a): below this no step in this iteration (tolerances)
    int wavinessGrid = 41;        ///< L12
    std::string logFolder;        ///< L7: folder for the files per iteration (empty = none)
    bool resume = true;
    unsigned threads = 0;
    const measure::HearingThresholds* hearingThresholds = nullptr;  ///< HW1 a; without: audibly matched = matched
    Observer observer{};      ///< ME3 a: after each iteration
    std::optional<Start> start{}; ///< ME3 a: resume by the caller
};

struct GroupReport
{
    std::string name;
    std::vector<double> values;
    double residualStart = 0.0, rest = 0.0;  ///< Σ r²
    int hitCount = 0;                      ///< |r| ≤ 1 (ZF1 a)
    int audiblyHit = 0;             ///< HW2 a: |d| ≤ max(τ, S)
    std::vector<measure::Deviation> quantitiesStart, quantities;  ///< per measured quantity at the start and at the end
    std::vector<double> diagonal;        ///< of JᵀJ at the end
    std::vector<std::string> atLimit, ineffective, noisy, notStaggered;  ///< notStaggered: L16
    std::vector<std::string> withoutEffect;  ///< A3: without a step in the last iteration
    double lambda = 0.0;                   ///< am Ende
    int iterations = 0;
    std::string end;
};

struct Report
{
    std::vector<GroupReport> groups;
    int firstIteration = 0;  ///< > 0: from resuming
    [[nodiscard]] std::string text() const;
};

/// Fits all groups (the values are in `groups` afterwards).
Report set(std::vector<Group>& groups, const Model& model, const Settings& e = {});

/// L14: the cut per parameter — `points` values over the range, the measured quantities for each value.
[[nodiscard]] std::vector<std::pair<double, std::vector<double>>> cut(const Group& g, std::size_t group, std::size_t parameter,
                                                                          const Model& model, int points = 15);

/// L16: the smoothness of the target in one parameter — per measured quantity the number of inner minima of |r| on the cut
/// (`points` values). More than one: the target is wavy in this parameter; then change the measured quantity, not the
/// search.
[[nodiscard]] std::vector<int> waviness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points = 41);

/// Per measured quantity of the group: model, target and r at the values `values` (parameter units) — like `Zielsumme`.
[[nodiscard]] std::vector<measure::Deviation> deviations(const Group& g, std::size_t group, const Model& model,
                                                            const std::vector<double>& values);

/// ZF8 a (2), HW3 a (2): the smoothness of Σ r² in one parameter — a cut with `points` values over its range, the
/// others at their values in `g`. Smooth: at most one minimum (the edges count too) and no step above
/// three times the mean one (like LumiViz `test_LoopSalamanderSearch.cpp`, tool `…_SCHNITT_X`).
struct Smoothness
{
    int minima = 0;
    double largestStep = 0.0, meanStep = 0.0;
    [[nodiscard]] bool smooth() const { return minima <= 1 && largestStep <= 3.0 * meanStep; }
};
[[nodiscard]] Smoothness smoothness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points = 15);

/// HW2 a, A5: the same groups fitted from several starting points (`starts[s][g]`: the values of group g at start s;
/// a separate subfolder `start_<s>` per start for the log), plus the best run per group (smallest Σ r², on
/// a tie the earlier one).
struct MultiStart
{
    std::vector<Report> runs;
    std::vector<std::vector<Group>> groupsPerRun;
    std::vector<std::size_t> origin;  ///< per group the index of the best run
    std::vector<Group> best;
    Report bestReport;
};
[[nodiscard]] MultiStart fitMultiStart(const std::vector<Group>& groups, const std::vector<std::vector<std::vector<double>>>& starts,
                                     const Model& model, const Settings& e = {});

/// HW2 a: per measured quantity of the group, whether the starting points end at most max(τ, S) apart on it.
[[nodiscard]] std::vector<bool> unique(const MultiStart& m, std::size_t group, const measure::HearingThresholds& thresholds);

/// The groups of a report as "keys" of the measurement chain (midi = index of the group) — for
/// `measurement::findSystematic` (HW4 a) and `measurement::hearingCounts`.
[[nodiscard]] std::vector<measure::KeySum> asKeys(const Report& b, bool atStart = false);

/// HW3 a: the probe. It passes if (2) the smoothness holds for at least 5/6 of the groups (all parameters that are not
/// fixed are smooth at the best point), (3) at least 5/6 of the measured quantities are unique (groups that are not
/// reachable by ZF1 a — a parameter with a sourced limit ends at the edge — do not count) and at the best point more
/// quantities are audibly matched than at the defaults (the values in `defaultValue`).
struct Probe
{
    int groups = 0, smooth = 0;
    int measurable = 0, unique = 0;
    int audibleBest = 0, audibleDefault = 0;
    std::vector<std::string> notReachable, notSmooth;
    [[nodiscard]] bool smoothnessHolds() const { return groups > 0 && 6 * smooth >= 5 * groups; }
    [[nodiscard]] bool uniqueEnough() const { return measurable > 0 && 6 * unique >= 5 * measurable; }
    [[nodiscard]] bool betterThanDefault() const { return audibleBest > audibleDefault; }
    [[nodiscard]] bool passed() const { return smoothnessHolds() && uniqueEnough() && betterThanDefault(); }
    [[nodiscard]] std::string text() const;
};
[[nodiscard]] Probe probe(const std::vector<Group>& defaultValue, const MultiStart& m, const Model& model, const measure::HearingThresholds& thresholds,
                          int smoothPoints = 15);

}  // namespace lumi::measure::fitting
