/**
 * @file JetPipeGoals.cpp
 * @brief What the tuner of the core `jetPipe` aims for, per instrument (38-7e)
 *
 * Timbre: per register and strength the mean of the collections' medians, our own evaluation of the recordings of Iowa MIS and TinySOL (38-1).
 * Pressure: four players, Fletcher 1975 Fig. 3, per key the softest at p and the loudest at f. Loudness: what the jet reaches with these pressures
 * (S329, S330); its tilt and the dynamics the middle of the thresholds of the class (FL10 a, FL11 a). Shakuhachi and organ pipe have no goal of the
 * timbre (FL12 a: reported only).
 */
#include "JetPipeGoals.hpp"

namespace lumi::core_models::woodwind::jet
{

JetPipeGoal goalOf(std::string_view instrument)
{
    JetPipeGoal g;
    if (instrument == "pipe_organ")
    {
        g.loudnessDb = 0.0, g.tiltDbPerOctave = 0.0, g.dynamicsDb = 0.0;
        return g;
    }
    g.pressure = {{60, 107.0, 470.0},  {67, 106.0, 550.0},  {72, 120.0, 700.0},  {79, 260.0, 1000.0},
                  {84, 430.0, 1500.0}, {91, 750.0, 1800.0}, {96, 1000.0, 2400.0}};
    if (instrument == "flute")
    {
        g.loudnessDb = -21.0;
        g.massFactor = {0.075, 4.5};
        g.timbre = {
            {1, 1.0, {-8.20, -4.00, -7.75, -12.65, -14.35, -19.80, -26.45, -26.30}, 2.634},
            {2, 1.0, {-0.60, -12.60, -16.93, -30.73, -34.10, -38.60, -41.17, -44.25}, 1.170},
            {3, 1.0, {-0.05, -20.57, -28.43, -39.77, -37.48, -44.35, -46.65, -50.45}, 1.019},
            {1, 0.5, {-4.30, -4.40, -9.95, -15.47, -15.93, -22.43, -27.80, -32.30}, 2.115},
            {2, 0.5, {-0.30, -15.32, -17.00, -30.50, -36.75, -42.25, -45.27, -47.67}, 1.103},
            {3, 0.5, {-0.05, -22.55, -27.20, -37.65, -39.70, -42.85, -47.25, -49.60}, 1.018},
            {1, 0.0, {-0.23, -15.38, -17.18, -26.50, -25.90, -35.30, -41.25, -44.92}, 1.088},
            {2, 0.0, {-0.10, -19.00, -25.43, -41.50, -49.83, -53.98, -57.67, -58.65}, 1.028},
            {3, 0.0, {0.00, -28.02, -32.33, -45.98, -45.77, -48.88, -51.90, -51.45}, 1.004},
        };
    }
    else if (instrument == "alto_flute")
    {
        g.loudnessDb = -17.5, g.timbreTolerance = 2.0;
        g.openingM = {4e-3, 16e-3}, g.massFactor = {0.075, 4.5};
        g.timbre = {
            {1, 1.0, {-5.10, -7.30, -7.20, -9.75, -16.05, -21.85, -25.75, -30.20}, 2.350},
            {2, 1.0, {-1.85, -5.55, -13.60, -23.40, -28.35, -35.75, -38.75, -44.55}, 1.423},
            {3, 1.0, {-0.10, -19.70, -26.20, -39.30, -39.10, -45.30, -44.30, -48.60}, 1.016},
            {1, 0.5, {-2.65, -8.60, -9.10, -12.75, -16.30, -25.95, -30.90, -31.30}, 1.733},
            {2, 0.5, {-0.80, -9.45, -16.10, -27.40, -30.55, -38.25, -43.30, -47.15}, 1.208},
            {3, 0.5, {0.00, -24.00, -26.00, -41.20, -39.00, -44.30, -45.50, -49.90}, 1.009},
            {1, 0.0, {-0.20, -23.00, -15.20, -28.05, -31.40, -40.80, -45.40, -46.95}, 1.076},
            {2, 0.0, {-0.90, -8.10, -20.00, -31.00, -36.80, -43.50, -46.20, -48.20}, 1.204},
        };
    }
    else if (instrument == "shakuhachi")
    {
        g.loudnessDb = -18.7, g.tiltDbPerOctave = 4.0;
        g.openingM = {3e-3, 14e-3}, g.wayFactor = {0.8, 1.3}, g.massFactor = {0.54, 1.74};
    }
    return g;
}

}  // namespace lumi::core_models::woodwind::jet
