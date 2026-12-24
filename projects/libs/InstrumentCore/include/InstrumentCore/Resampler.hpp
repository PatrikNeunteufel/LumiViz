/**
 * @file Umsetzer.hpp
 * @brief InstrumentCore: einen fertigen Ton auf eine andere Abtastrate umsetzen (Instrumente_IC_Konzept.md RU1 a, 34k-7e)
 *
 * Fuer Kerne mit fester Rate (`KernAuskunft::festeRate`): die App rechnet bei ihrer Rate und setzt den Ton einmal um. Ein
 * gefensterter Sinc (Kaiser, 130 dB): mit f = der kleineren Rate / 2 Durchlass bis min(20 kHz, 0,907 f), Sperre ab f — von
 * 48 auf 44,1 kHz 20 kHz und 22,05 kHz, je Ausgangswert 199 Werte, Durchlass ±0,00001 dB, Sperre unter −125 dB. Ohne
 * Laufzeit: der Ausgangswert m gehoert zur Zeit m / nachRate. Vor dem Anfang und nach dem Ende gilt null.
 *
 * Die Faktoren je Phase (nachRate / ggT Stueck) werden je Paar von Raten einmal gerechnet und gemerkt. Von jedem Thread aus
 * benutzbar. Reines C++ ohne Qt.
 */
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace lumi::core_models
{

/// So viele Frames hat der Ton danach: ⌈frames · nachRate / vonRate⌉.
[[nodiscard]] std::size_t resampledFrames(std::size_t frames, int fromRate, int toRate);

/// Setzt `ton` (verschraenkt, `kanaele` je Frame) um. Gleiche Raten: unveraendert. Wirft `std::invalid_argument`, wenn eine Rate
/// oder die Zahl der Kanaele nicht positiv ist oder die Werte nicht aufgehen.
[[nodiscard]] std::vector<float> resample(std::span<const float> tone, int channels, int fromRate, int toRate);

}  // namespace lumi::kern
