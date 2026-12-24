/**
 * @file Boden.hpp
 * @brief Der Resonanzboden im Klang: die Antwort je Taste und Hoerort als Filter und die Faltung
 *        eines Tons damit (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S149/S150:
 *        AW1 a, FT1 a, PG1 a, FF1 a; Stufe 31c-7)
 *
 * Die Antwort entsteht im Spektrum aus den gerechneten und den gezogenen Moden des Koerpers
 * (`InstrumentBody/Antwort.hpp`, ST1 a) und wird ueber `Fft` zur Zeitreihe: je Abtastwert der Druck
 * in Pa je Newton am Steg. Ein Ton der Hammer-Saite (Kraft in Einheiten von `kHammerKraftBezug`)
 * gefaltet damit gibt den Schalldruck am Hoerort in Pa. Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "loop/ComputeCore.hpp"

#include <QString>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace lumi::loop
{

struct Layer;

/// Alle Moden eines Koerpers: die gerechneten und die gezogenen des statistischen Teils (ST1 a).
[[nodiscard]] std::vector<body::ModeInBody> allModes(const body::Body& body);

/// Der Platz des Stegpunkts der Taste auf dem Steg `steg` (0 = Hauptsteg) im Koerper; −1 = die Taste hat dort keinen.
[[nodiscard]] int bridgePointOf(const body::Body& body, int key, int bridge = 0);

/// Der Vorlauf der Antwort vor t = 0 (VB1 a, S225): die Antwort aus dem Spektrum traegt mit der festen Phase der
/// Abstrahlung je Mode einen Teil vor dem Anstoss (fast ganz in den 2 ms davor). Er gehoert zu ihr — ohne ihn gilt
/// H(0) = 0 nicht, und eine statische Kraft am Steg gibt einen bleibenden Druck. 20 ms wie der Vorlauf des Bezugs der
/// gezupften Saite (`proben/2026-11-26_S222_bezug_zupf.py`).
inline constexpr double kSoundboardPreRollS = 0.02;

/// Der Vorlauf in Abtastwerten bei `rate`.
[[nodiscard]] std::size_t soundboardPreRoll(int rate);

/// Die Antwort am Hoerort `hoerort` auf eine Kraft am Stegpunkt `stegpunkt`, je Abtastwert in Pa/N:
/// `bodenVorlauf(rate)` Werte vor t = 0, dann `laengeS` lang (AW1 a, AW2 a: `antwortLaengeS`, bis −60 dB; VB1 a).
/// Gebildet im Spektrum auf der naechsten Zweierpotenz ueber beidem — zurueck faltet sich nur, was unter −60 dB liegt.
[[nodiscard]] std::vector<double> soundboardResponse(const std::vector<body::ModeInBody>& modes, std::size_t bridgePoint,
                                               std::size_t listeningPoint, int rate, double lengthS, const core_models::Fft& implementation = core_models::fft());

/// Der Schalldruck in Pa: die Kraft eines Tons (in Einheiten von `kHammerKraftBezug` N) gefaltet mit
/// der Antwort (Pa/N, mit Vorlauf wie `bodenAntwort`), ab dem Beginn des Tons: Laenge Ton plus Antwort weniger
/// eins weniger Vorlauf (FT1 a, VB1 a). Was die Antwort vor t = 0 traegt, faellt vor dem Ton weg.
[[nodiscard]] std::vector<double> soundPressure(std::span<const float> force, std::span<const double> response, int rate,
                                              const core_models::Fft& implementation = core_models::fft());

// --- im Klang (Schritt 3: AW1 a, FT1 a, PG1 a, SB1 a) -----------------------------------

/// Ein Koerper, bereit fuer den Klang: einmal je Datei geladen und gemerkt.
struct SoundboardInSound
{
    body::Body body;
    std::vector<body::ModeInBody> modes;  ///< gerechnet und gezogen
    double lengthS = 0.0;                       ///< `antwortLaengeS`
    QString fingerprint;                            ///< SHA-256 der Datei (hex; bespannt: der Datei und der Last), Teil des Schluessels im Tonspeicher
    int left = 0;   ///< der Hoerort fuer links: `left`, sonst der erste (SB1 a)
    int right = 0;  ///< der Hoerort fuer rechts: `right`, sonst der zweite, bei einem der erste
    std::shared_ptr<const core_models::Bridge> bridge;  ///< der Koerper am Steg fuer Kerne mit `stegImAuftrag` (34k-7e), einmal je Datei
};

/// Der Koerper zu einem Verweis `lib:<name>` (`asset/loop/instrument_bodies/<name>.lvinstbody`),
/// gemerkt fuer das ganze Programm; nullptr = nicht gefunden oder nicht lesbar (oder ohne Hoerort).
/// Von jedem Thread aus benutzbar.
[[nodiscard]] std::shared_ptr<const SoundboardInSound> soundboardOf(const QString& link);

/// Der Koerper einer Kern-Schicht, wie ihr Ton durch ihn klingt: nennt ihr Kern die Last seiner Saiten
/// (`KernTyp::saitenlastAus`), der bespannte (31i-8, LT2 a; gemerkt unter Koerper und Last), sonst der aus `bodenVon`.
[[nodiscard]] std::shared_ptr<const SoundboardInSound> soundboardFor(const Layer& layer);

/// Die Datei zu einem Verweis wie bei `bodenVon`; leer = der Verweis ist keiner (die Datei muss es nicht geben).
[[nodiscard]] QString soundboardFile(const QString& link);

/// Die Antwort einer Taste als Stereo-Klang (links und rechts je Abtastwert in Pa/N, mit Vorlauf), aus dem
/// Tonspeicher unter Abdruck, Taste und Rate — oder neu gebildet und dort abgelegt (AW1 a).
/// nullptr = die Taste hat keinen Stegpunkt.
[[nodiscard]] std::shared_ptr<const Sound> soundboardResponseFor(const SoundboardInSound& soundboard, int key, int rate, int bridge = 0);

/// Der Ton durch den Boden: die Kraft (Einheiten von `kHammerKraftBezug`) gefaltet mit der Antwort
/// (`bodenAntwortFuer` bei `rate`), links und rechts, in Einheiten von `kSchalldruckBezug` (PG1 a), ab dem Beginn des
/// Tons verschraenkt in `stereo` (2 × (Ton + `bodenAusklang`) Werte; VB1 a).
void convolveWithSoundboard(std::span<const float> force, const Sound& response, int rate, std::vector<float>& stereo,
                   const core_models::Fft& implementation = core_models::fft());

/// Um so viel macht die Faltung mit `antwort` (bei `rate`) einen Ton laenger: Antwort weniger eins weniger Vorlauf.
[[nodiscard]] std::int64_t soundboardReleaseTail(const Sound& response, int rate);

}  // namespace lumi::loop
