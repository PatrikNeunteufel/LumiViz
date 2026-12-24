/**
 * @file   CurveDistance.cpp
 * @brief  The calculation for `InstrumentMeasure/CurveDistance.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/CurveDistance.hpp"

namespace lumi::measure
{

namespace detail
{

std::vector<double> rereferenced(const DecayCurve& k, std::size_t from, std::size_t end)
{
    std::vector<double> l;
    const std::size_t ownEnd = k.firstPoint + k.db.size();
    if (from < k.firstPoint || end > ownEnd || from >= end) return l;
    const auto energy = [&](std::size_t point) { return point >= ownEnd ? 0.0 : std::pow(10.0, k.db[point - k.firstPoint] / 10.0); };
    const double rest = energy(end);
    const double reference = energy(from) - rest;
    if (reference <= 0.0) return l;
    // at most 100 dB down: nothing is measured below the measurement limit (90 dB, US6-1 a), and further down the
    // calculation divides remainders at the limit of precision (finding S155 on MIDI 48, fixed during the build)
    for (std::size_t p = from; p < end; ++p) l.push_back(10.0 * std::log10(std::max((energy(p) - rest) / reference, 1e-10)));
    return l;
}
}  // namespace detail

CurveDistance curveDistance(const PartialCurves& m, const PartialCurves& s, double marginS)
{
    CurveDistance a;
    if (!s.detected || s.curve.db.empty()) return a;
    const double grid = s.curve.gridS;
    const auto rim = static_cast<std::size_t>(std::lround(marginS / grid));
    // If the model has no curve, if the curve ends before a comparison is possible, or if it carries no remaining
    // integral, it lacks energy there: the curve counts as having fallen to the lower limit at once — 0 dB at the first
    // point, then −100 dB as in `rereferenced`; the autocovariance against zero (RV1 a, S156). So a missing partial is
    // never cheaper than one that falls too fast.
    const auto withoutModel = [&] {
        const std::size_t n = s.curve.validCount;
        if (n < 2) return a;
        CurveDistance o;
        double q = 0.0;
        for (std::size_t j = 1; j < n; ++j) q += (s.curve.db[j] + kCurveLowerLimitDb) * (s.curve.db[j] + kCurveLowerLimitDb);
        o.decayDb = std::sqrt(q / static_cast<double>(n));
        double c = 0.0;
        for (const double v : s.covariance.db2) c += v * v;
        o.beatingDb = s.covariance.db2.empty() ? 0.0 : std::sqrt(std::sqrt(c / static_cast<double>(s.covariance.db2.size())));
        o.weight = std::min(1.0, -s.curve.db[n - 1] / 60.0);
        o.points = n;
        o.fromPoint = s.curve.firstPoint;
        o.endPoint = s.curve.firstPoint + s.curve.db.size();
        o.valid = o.weight > 0.0;
        return o;
    };
    if (!m.detected || m.curve.db.empty()) return withoutModel();
    const std::size_t from = std::max(m.curve.firstPoint, s.curve.firstPoint);
    const std::size_t end = std::min(m.curve.firstPoint + m.curve.db.size(), s.curve.firstPoint + s.curve.db.size());
    if (end <= from + rim + 2) return withoutModel();
    const std::vector<double> lm = detail::rereferenced(m.curve, from, end);
    const std::vector<double> ls = detail::rereferenced(s.curve, from, end);
    if (ls.empty()) return a;
    if (lm.empty()) return withoutModel();
    const std::size_t n = end - rim - from;
    double sum = 0.0;
    double end20 = 0.0;
    for (std::size_t j = 0; j < n; ++j)
    {
        const double q = (lm[j] - ls[j]) * (lm[j] - ls[j]);
        sum += q;
        if (5 * j >= 4 * n) end20 += q;
    }
    a.decayDb = std::sqrt(sum / static_cast<double>(n));
    a.endShare = sum > 0.0 ? end20 / sum : 0.0;
    a.weight = std::min(1.0, -ls[n - 1] / 60.0);

    const std::size_t lags = std::min(m.covariance.db2.size(), s.covariance.db2.size());
    if (lags > 0)
    {
        double q = 0.0;
        for (std::size_t j = 0; j < lags; ++j) q += (m.covariance.db2[j] - s.covariance.db2[j]) * (m.covariance.db2[j] - s.covariance.db2[j]);
        a.beatingDb = std::sqrt(std::sqrt(q / static_cast<double>(lags)));
    }
    a.points = n;
    a.fromPoint = from;
    a.endPoint = end;
    a.valid = a.weight > 0.0;
    return a;
}

std::optional<double> keyDistance(const std::vector<CurveDistance>& curves)
{
    double sum = 0.0;
    double weights = 0.0;
    for (const CurveDistance& k : curves)
        if (k.valid)
        {
            sum += k.weight * (k.decayDb * k.decayDb + k.beatingDb * k.beatingDb);
            weights += k.weight;
        }
    if (weights <= 0.0) return std::nullopt;
    return std::sqrt(sum / weights);
}

}  // namespace lumi::measure
