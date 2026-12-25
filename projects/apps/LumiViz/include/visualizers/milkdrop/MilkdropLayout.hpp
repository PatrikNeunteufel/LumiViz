/**
 ****************************************************************************************
 * @file   MilkdropLayout.hpp
 * @brief  Layout controls of the Milkdrop node: linear drift, radial drift and
 *         blur per frame (S80) — NOT original behavior
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Background: up to S80 the warp mesh added the D3D9 half-texel offset under
 * OpenGL too. That shifted every image by half a pixel to the top left per frame
 * and blurred it through GL_LINEAR — a porting error (probe against
 * MilkdropRef, Offene_Punkte §3), but a look worth keeping. Here
 * it becomes three independent tools:
 *
 * - **Linear drift** (strength px/frame, direction): shifts the whole image
 *   SHARPLY. The fraction is saved up and paid out in whole pixels
 *   (0.5 px/frame = a whole pixel every second frame).
 * - **Radial drift** (strength, angle, center): every point moves equally
 *   fast, the direction depends on its position relative to the center — 0 =
 *   outward, π/2 = counterclockwise swirl, π = inward pull, 3π/2 =
 *   clockwise swirl. Unlike MilkDrop's zoom/rot (proportional to the
 *   distance) the speed is the same everywhere. Never completely sharp: every
 *   point moves by a different fraction, and GL_LINEAR mixes while doing so.
 * - **Blur** (0–1): the tap swings by ±0.5·w pixels per frame. On
 *   average that shifts nothing, but every frame mixes with the neighboring pixel.
 *
 * Linear drift 0.5·√2 px at 135° plus blur 1 gives exactly
 * +0.5 px in the tap in EVERY frame — bit-identical to the state before S80 ("Soft pull ↖").
 *
 * Directions on the screen, y UP (like MilkDrop shapes): 0 = right,
 * π/2 = up. Internally the mesh works in the tap (u, v): u grows to the
 * right, v DOWNWARD; the image moves by d when the tap reaches by −d.
 ****************************************************************************************
 */

#pragma once

#include <cmath>

namespace lumi::milkdrop {

/// State between the frames (savings account + swing phase). The two belong
/// together — whoever resets one resets both.
struct LayoutRun
{
    double accumulatedU = 0.0;  ///< saved-up linear drift in the tap, pixels
    double accumulatedV = 0.0;
    long frame = 0;       ///< even = swing +, odd = swing −
};

/// Tap offset in pixels (u to the right, v downward).
struct LayoutOffset
{
    double u = 0.0;
    double v = 0.0;
};

/// Screen shift (x right, y up, pixels) -> tap offset.
[[nodiscard]] inline LayoutOffset tapFor(double dx, double dy)
{
    // Image to the right = the tap reaches left (u −); image up = the tap
    // reaches further down in the image (v +, because v grows downward).
    return {-dx, dy};
}

/// Polar -> Cartesian, rounded to 1e-4 px: the panel control saves the
/// strength with four decimal places (0.7071 for 0.5·√2), and 0.7071·cos(135°)
/// must give exactly −0.5 — otherwise the savings account flips one frame off at
/// whole pixels and "Soft pull ↖" would no longer be bit-identical.
[[nodiscard]] inline LayoutOffset polar(double strength, double directionRad)
{
    const auto round = [](double x) { return std::round(x * 1e4) / 1e4; };
    return {round(strength * std::cos(directionRad)), round(strength * std::sin(directionRad))};
}

/**
 * @brief Uniform offset of this frame (linear drift + blur)
 *        and advance the run — call exactly once per frame
 * @param dx, dy Linear drift on the screen, pixels per frame (x right, y up)
 * @param soft  0 = sharp, 1 = full half-pixel swing
 */
[[nodiscard]] inline LayoutOffset nextOffset(LayoutRun& run, double dx,
                                                         double dy, double soft)
{
    const LayoutOffset d = tapFor(dx, dy);
    const double oldU = run.accumulatedU;
    const double oldV = run.accumulatedV;
    run.accumulatedU += d.u;
    run.accumulatedV += d.v;
    LayoutOffset out;
    out.u = std::floor(run.accumulatedU) - std::floor(oldU);
    out.v = std::floor(run.accumulatedV) - std::floor(oldV);
    const double swing = ((run.frame % 2) == 0 ? 0.5 : -0.5) * soft;
    out.u += swing;
    out.v += swing;
    ++run.frame;
    // Keep the account small (precision over long runs) — subtracting whole
    // pixels does not change the floor differences.
    run.accumulatedU -= std::floor(run.accumulatedU);
    run.accumulatedV -= std::floor(run.accumulatedV);
    return out;
}

/**
 * @brief Radial drift at a point: tap offset in pixels
 * @param px, py      Point on the screen, pixels (x right, y UP)
 * @param zx, zy      Center, pixels (same axes)
 * @param strength     Pixels per frame (negative = opposite direction)
 * @param angleRad   0 = outward, π/2 = swirl ↺, π = inward, 3π/2 = swirl ↻
 * At the center itself (distance < 0.5 px) the direction is undefined: no offset.
 */
[[nodiscard]] inline LayoutOffset radialOffset(double px, double py, double zx,
                                                      double zy, double strength,
                                                      double angleRad)
{
    const double rx = px - zx;
    const double ry = py - zy;
    const double len = std::sqrt(rx * rx + ry * ry);
    if (len < 0.5 || strength == 0.0) return {};
    const double c = std::cos(angleRad);
    const double s = std::sin(angleRad);
    // rotate the radial unit direction counterclockwise by the angle
    const double ux = (rx * c - ry * s) / len;
    const double uy = (rx * s + ry * c) / len;
    return tapFor(strength * ux, strength * uy);
}

}  // namespace lumi::milkdrop
