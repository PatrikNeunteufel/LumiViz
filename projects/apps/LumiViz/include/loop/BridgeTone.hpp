/**
 * @file StegTon.hpp
 * @brief Loop: der Ton eines Kerns, der den Koerper am Steg in seiner Schleife rechnet (`KernAuskunft::stegImAuftrag` — die
 *        gezupfte Saite; docs/audio/Instrumente_IC_Konzept.md GZ5 a, GZ7 a, NK1 a, RU1 a; 34k-7e)
 *
 * Der Kern gibt je Stegpunkt eine Kraft aus, jede wird mit der Antwort des Koerpers an ihrem Punkt gefaltet und alles
 * zusammengelegt. Gerechnet wird in Bloecken: der Ton endet, sobald der Druck nach dem Ende der Note ueber 0,4 s um 60 dB
 * unter dem lautesten solchen Fenster liegt (beide Hoerorte zusammen), spaetestens an der Grenze. Kein Qt-Widget, keine
 * Audio-Engine.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "loop/Soundboard.hpp"

#include <cstdint>
#include <vector>

namespace lumi::loop
{

/// Das Ende des Tons (NK1 a): so viel unter dem lautesten Fenster, ueber so lange.
inline constexpr double kBridgeToneDepthDb = 60.0;
inline constexpr double kBridgeToneWindowS = 0.4;
/// Am Ende blendet der Ton so lange aus.
inline constexpr double kBridgeToneFadeS = 0.05;
/// So lang ist ein Block.
inline constexpr double kBridgeToneBlockS = 0.5;

/// Ein gerechneter Ton.
struct BridgeTone
{
    std::vector<float> stereo;  ///< verschraenkt, bei `auftrag.rate`, wie `falteMitBoden` (Einheiten von `kSchalldruckBezug`)
    bool still = false;         ///< endete am Druck (sonst an der Grenze)
    int points = 0;             ///< so viele Stegpunkte
};

/// Rechnet die Note des Auftrags (Rate des Kerns; `noten.front().ende` ihr Ende, `steg` der Koerper) mit `boden`, hoechstens
/// `hoechstens` Frames. Kann der Kern nicht in Stuecken (`beginneAmSteg` leer), rechnet er am Stueck bis zur Grenze.
/// `bisZurGrenze` schaltet das Ende am Druck ab (fuer Tests).
[[nodiscard]] BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job, const SoundboardInSound& noiseFloor, std::int64_t maximum,
                                    bool upToLimit = false);

}  // namespace lumi::loop
