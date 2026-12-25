/**
 * @file Friction.cpp
 * @brief InstrumentModels, common: friction bow–oscillator (derivation and origin in the header of `Friction.hpp`)
 */
#include "InstrumentModels/common/Friction.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::core_models
{

double frictionCoefficientGalluzzo(double x)
{
    return 0.4 * std::exp(-x / 0.01) + 0.45 * std::exp(-x / 0.1) + 0.35;
}

double friction(double vh, double vb, double fb, double zEff, double muS, bool& sticks, double& last)
{
    if (fb <= 0.0)
    {
        sticks = false;
        return 0.0;
    }
    const double fStick = zEff * (vb - vh);  // the force that holds v = v_B
    const bool stickPossible = std::abs(fStick) <= muS * fb;
    if (sticks && stickPossible) return fStick;  // Hysteresis: it keeps sticking, without a search
    const double d = std::abs(vh - vb);
    const double k = fb / zEff;
    // g(x) = x − d + k·μ(x): sliding with |Δv| = x
    const auto g = [&](double x) { return x - d + k * frictionCoefficientGalluzzo(x); };
    // the outermost intersection: from x = d downward the first sign change
    double root = -1.0;
    // first Newton from the last sliding point (it moves continuously): accepted if it converges and lies on the
    // rising branch (g' > 0 — that is the outermost intersection because g(d) > 0)
    if (!sticks && last >= 0.0 && d > 0.0)
    {
        double x = std::min(last, d);
        for (int i = 0; i < 6; ++i)
        {
            const double m1 = 0.4 * std::exp(-x / 0.01), m2 = 0.45 * std::exp(-x / 0.1);
            const double gx = x - d + k * (m1 + m2 + 0.35);
            const double gs = 1.0 - k * (m1 / 0.01 + m2 / 0.1);
            if (gs <= 0.0) break;
            const double fresh = x - gx / gs;
            if (std::abs(fresh - x) < 1e-13 * (1.0 + d))
            {
                if (fresh >= 0.0 && fresh <= d) root = fresh;
                break;
            }
            x = fresh;
        }
    }
    if (root < 0.0 && d > 0.0 && g(d) > 0.0)
    {
        constexpr int kSteps = 16;
        double xo = d, go = g(d);
        for (int i = kSteps - 1; i >= 0; --i)
        {
            const double xu = d * i / kSteps;
            const double gu = g(xu);
            if (gu <= 0.0)
            {
                double lo = xu, hi = xo;
                for (int j = 0; j < 30; ++j)
                {
                    const double m = 0.5 * (lo + hi);
                    if (g(m) <= 0.0)
                        lo = m;
                    else
                        hi = m;
                }
                root = 0.5 * (lo + hi);
                break;
            }
            xo = xu;
            go = gu;
        }
        (void)go;
    }
    if (stickPossible && root < 0.0)
    {
        sticks = true;
        return fStick;
    }
    if (root < 0.0)
    {
        // no sliding point and no sticking (only at jumps of the control): sticking limit
        sticks = false;
        return std::clamp(fStick, -muS * fb, muS * fb);
    }
    sticks = false;
    last = root;
    const double s = vh > vb ? 1.0 : -1.0;  // sliding in the direction v_h − v_B
    return -s * fb * frictionCoefficientGalluzzo(root);
}

}  // namespace lumi::core_models
