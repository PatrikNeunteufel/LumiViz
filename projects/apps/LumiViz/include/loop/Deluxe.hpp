/**
 * @file Deluxe.hpp
 * @brief Loop: which instruments are *Deluxe* (docs/audio/Spielweisen_Konzept.md UF16 a, stage 31h-2)
 *
 * *Deluxe* is only a marker: it says that an instrument computes a lot and why. It is derived from what
 * the file computes — not a field of the `.lvinst`, the same on every computer. Freeze, precomputation and sound do not
 * depend on it.
 *
 * The methods are in **one** place, in `deluxeMethods()`: a method is a core whose layer carries a
 * body. If one is added, it gets a line there — nowhere else.
 *
 * No Qt widget, no audio.
 */
#pragma once

#include "loop/Instrument.hpp"

#include <QString>

#include <vector>

namespace lumi::loop
{

/// A method that makes an instrument *Deluxe*: the core of a layer that carries a body.
struct DeluxeMethod
{
    QString core;  ///< the name of the core (`Layer::coreName`)
    QString what;   ///< what it computes, for the hint (an English sentence without a full stop)
    QString time;  ///< why it needs more time (likewise)
};

/// The methods that count — the one list (UF16 a: the hammer string with a body; DX1 a: also the plucked string with a
/// body).
[[nodiscard]] const std::vector<DeluxeMethod>& deluxeMethods();

/// The method of the first enabled layer that counts; `nullptr` = the instrument is not *Deluxe*.
[[nodiscard]] const DeluxeMethod* deluxeOf(const Instrument& instrument);

/// What the marker is called: "Deluxe".
[[nodiscard]] QString deluxeTitle();
/// The hint for the marker: what the method computes and why it needs more time.
[[nodiscard]] QString deluxeHint(const DeluxeMethod& method);

}  // namespace lumi::loop
