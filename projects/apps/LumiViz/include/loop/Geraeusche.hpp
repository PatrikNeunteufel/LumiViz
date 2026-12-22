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

#include "loop/Auskunft.hpp"
#include "loop/Loop.hpp"  // Eingefroren

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::loop
{

struct Instrument;

/// Traegt der Name den Vorsatz `noise:`?
[[nodiscard]] bool istGeraeuschKlang(const QString& klang);
/// Der Dateiname ohne Endung zu einem Geraeusch; leer = kein Geraeusch oder ein Name mit unerlaubten Zeichen.
[[nodiscard]] QString geraeuschName(const QString& klang);

/// Die Auskunft fuer ein Instrument; leer ohne Tastatur oder ohne Geraeusche.
[[nodiscard]] std::optional<GeraeuschAuskunft> geraeuschAuskunft(const Instrument& instrument);

/// Der Faktor des Loslassens einer Note mit der Lautstaerke `laut` nach `haltenS` Sekunden, ohne Muster und Fader.
[[nodiscard]] double loslassFaktor(const GeraeuschAuskunft& auskunft, double laut, double haltenS);
/// Der Faktor des Pedalgeraeuschs, `ab` = getreten.
[[nodiscard]] double pedalFaktor(const GeraeuschAuskunft& auskunft, bool ab);

/// Ein Geraeusch, wie `plane` es braucht.
struct GeplantesGeraeusch
{
    QString name;
    double schritt = 0.0;  ///< seine Stelle im Durchlauf, in Schritten
    double faktor = 0.0;   ///< Pegel mal Lautstaerke des Musters
    std::size_t clip = 0;  ///< sein Clip im Kanal
};

/// Die Geraeusche eines Kanals, nach Stelle geordnet. Eingefrorene Clips und stumme Muster haben keine.
[[nodiscard]] std::vector<GeplantesGeraeusch> geraeuscheImKanal(const Loop& loop, std::size_t kanal, const InstrumentVon& saiten,
                                                                const Eingefroren& eingefroren = {});

}  // namespace lumi::loop
