/**
 * @file MidiExport.hpp
 * @brief Loop: einen Loop oder einen Kanal als MIDI-Datei (docs/audio/Loop_Konzept.md §4r, Stufe 35f;
 *        Entscheide ME2 a bis ME4 a, Patrik S302)
 *
 * Die Umkehrung des Imports (MidiLoop.hpp): aus dem Loop eine `MidiDatei`, die `schreibeMidi` (MidiSchreiben.hpp) in
 * Bytes fasst.
 *
 * - **Format 1** (ME2 a): Spur 0 traegt Titel, Tempo und Taktart; je Kanal des Loops eine Spur mit seinem Namen. Ein
 *   Kanal mit Noten bekommt einen eigenen MIDI-Kanal (10 uebersprungen; mehr als 15 teilen sich welche — gemeldet), seine
 *   Drum-Muster spielen auf Kanal 10, die Rollen auf den Tasten nach General MIDI. Ausgeschaltete Kanaele fehlen.
 * - **Zeit** (ME2 a, ME3 a): 960 Ticks je Viertel, ein Schlag des Loops ist ein Viertel. Die Clips mit allen Wiederholungen,
 *   jede Note mit Swing und Versatz zu der Zeit, zu der der Rechenkern sie spielt; eine Rampe der Tempo-Spur steht je
 *   Schritt als Stufe mit dem mittleren Tempo des Schritts — so stimmen die Zeiten an jedem Schritt.
 * - **Staerke** v = round(127 · √laut), 1 … 127 (die Umkehrung von 40 · lg(v / 127) dB); die Lautstaerke des Musters und
 *   an Drum-Clips die Kurve Expression des Clips gehen mit hinein.
 * - **Verlaeufe** (ME3 a): Sustain 64, Sostenuto 66, Una corda 67, Expression 11 (Spur des Musters mal Kurve am Clip),
 *   Pitch Bend mit RPN 0 = *Pitch range* des Instruments; der Fader als 7, das Panorama des Musters als 10, das Programm
 *   (ME4 a). Eine Linie wird je Achtel eines Schlags abgetastet — so liest der Import sie wieder als Linie.
 * - **Texte** (ME4 a): je Spur `lumiviz:instrument=<Nennung>` bzw. `lumiviz:kit=<Nennung>`.
 *
 * Was MIDI nicht traegt, faellt weg und wird gezaehlt (`MidiExportMeldungen`). Ohne Qt-Widget, ohne Audio-Engine; die
 * Instrumente liest er ueber `holeInstrument` (fuer *Pitch range*, Art und Programm).
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/MidiDatei.hpp"

#include <QString>
#include <QStringList>

#include <optional>

namespace lumi::loop::midi
{

/// Ticks je Viertel der geschriebenen Datei (ME3 a).
inline constexpr int kExportTicksJeViertel = 960;

/// Was der Export weglaesst (ME3 a). 0 = nichts davon.
struct MidiExportMeldungen
{
    int waveClips = 0;          ///< Wave-Clips: MIDI traegt keinen Ton
    int effekte = 0;            ///< Clips mit wirkenden Effekten: ohne sie
    int artikulationen = 0;     ///< Noten mit Artikulationen (Strum-Richtung, Palm mute, Harmonic …): ohne sie
    int saitenBend = 0;         ///< Noten mit Bend einer Saite (`Note::bend`): ohne ihn
    int andereSpuren = 0;       ///< Muster mit Spuren, die MIDI nicht traegt (Vibrato, weitere Schalter, Linien, Atem)
    int geteilteKanaele = 0;    ///< Kanaele ueber 15 mit Noten: sie teilen sich einen MIDI-Kanal mit einem anderen

    [[nodiscard]] bool operator==(const MidiExportMeldungen&) const = default;
};

struct MidiExport
{
    MidiDatei datei;
    MidiExportMeldungen meldungen;
};

/// Der Loop als MIDI-Datei; mit `nurKanal` nur dieser Kanal (er fehlt auch dann nicht, wenn er ausgeschaltet ist).
/// `titel` gilt, wenn die Tags keinen tragen.
[[nodiscard]] MidiExport alsMidi(const Loop& loop, const QString& titel = {}, std::optional<int> nurKanal = std::nullopt);

/// Das Programm nach General MIDI fuer ein Instrument (ME4 a): das erste der Tabelle `instrumentFuerProgramm`, das zu ihm
/// fuehrt; sonst nach seiner Art (`Instrument::art`); sonst 0.
[[nodiscard]] int programmFuer(const QString& instrument);

/// Die Meldungen als Saetze fuer den Dialog (englisch, wie die Oberflaeche).
[[nodiscard]] QStringList exportTexte(const MidiExportMeldungen& meldungen);

}  // namespace lumi::loop::midi
