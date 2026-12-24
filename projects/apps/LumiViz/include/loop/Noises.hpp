/**
 * @file Geraeusche.hpp
 * @brief Loop: die Geraeusche der Mechanik eines Fluegels — Loslassen der Tasten und Sustain-Pedal
 *        (docs/audio/Spielweisen_Konzept.md §4.1, UF10 a, GR2 a)
 *
 * Ein Instrument mit `Tastatur::geraeusche` spielt sie als Ausstattung der Tastatur, nicht als Schicht: die Planung setzt
 * je Note ein Loslassen an ihr Ende (die Taste geht hoch, auch wenn das Pedal den Ton haelt) und an jeden Wechsel der
 * Sustain-Spur ein Pedalgeraeusch. Die Klaenge sind Dateien unter `asset/loop/samples/noises` (`make_noises.py`, aus
 * *Salamander Grand Piano V3*), ihr Name `noise:<Datei>`; `klangDatei` loest ihn auf, geladen werden sie wie jedes Sample.
 *
 * Der Pegel folgt der SFZ von *Salamander* (Loslassen −37 dB, 2 dB weniger je Sekunde Haltezeit, Anschlagfolge 82 %; Pedal
 * ab −20 dB, auf −19 dB), umgerechnet auf unseren Fluegel: er liegt bei `level` 4,7215 im Median 3,85 dB unter der Aufnahme
 * (12 Tasten ff gegen v16, S303; `docs/modellierung/hammer-saite/2026-12-21_S302_befund_geraeusche.md`). Sie folgen dem
 * `level` des Instruments.
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/Info.hpp"
#include "loop/Loop.hpp"  // Eingefroren

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::loop
{

struct Instrument;

/// Traegt der Name den Vorsatz `noise:`?
[[nodiscard]] bool isNoiseSound(const QString& sound);
/// Der Dateiname ohne Endung zu einem Geraeusch; leer = kein Geraeusch oder ein Name mit unerlaubten Zeichen.
[[nodiscard]] QString noiseName(const QString& sound);

/// Die Auskunft fuer ein Instrument; leer ohne Tastatur oder ohne Geraeusche.
[[nodiscard]] std::optional<NoiseInfo> noiseInfo(const Instrument& instrument);

/// Der Faktor des Loslassens einer Note mit der Lautstaerke `laut` nach `haltenS` Sekunden, ohne Muster und Fader.
[[nodiscard]] double releaseFactor(const NoiseInfo& info, double loudness, double holdS);
/// Der Faktor des Pedalgeraeuschs, `ab` = getreten.
[[nodiscard]] double pedalFactor(const NoiseInfo& info, bool ab);

/// Ein Geraeusch, wie `plane` es braucht.
struct PlannedNoise
{
    QString name;
    double step = 0.0;  ///< seine Stelle im Durchlauf, in Schritten
    double factor = 0.0;   ///< Pegel mal Lautstaerke des Musters
    std::size_t clip = 0;  ///< sein Clip im Kanal
};

/// Die Geraeusche eines Kanals, nach Stelle geordnet. Eingefrorene Clips und stumme Muster haben keine.
[[nodiscard]] std::vector<PlannedNoise> noisesInChannel(const Loop& loop, std::size_t channel, const InstrumentLookup& strings,
                                                                const Frozen& frozen = {});

}  // namespace lumi::loop
