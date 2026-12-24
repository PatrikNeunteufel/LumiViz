/**
 * @file ClipLautheit.hpp
 * @brief Composer: die Lautheit eines Ton-Clips messen und gemessene Songs
 *        merken (Composer_Konzept §9g, Entscheide Patrik L3b a, G5-3 a)
 *
 * Gemessen wird, was der Clip spielt, ohne Pegelkurve (L3b a): bei einem Song
 * der Ausschnitt ab `einsatzMs`, stueckweise dekodiert; bei einem Loop ein
 * Durchlauf, nachdem einer vorgerechnet und verworfen ist (damit Echo und Hall
 * des vorigen mitklingen). Das Messen selbst darf in einem eigenen Thread
 * laufen; das Vorbereiten eines Loops nicht (es laedt Klaenge ueber die Engine
 * und liest, was das Loop-Panel offen hat).
 */
#pragma once

#include "AudioCore/Loudness.hpp"

#include <QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>

class IAudioEngine;

namespace lumi::loop
{
struct Program;
}

namespace lumi::composer
{

/// Meldet den Fortschritt einer Messung, 0…1; false = abbrechen.
using MeasurementProgress = std::function<bool(double share)>;

/// Einen Song messen: `dauerMs` ab `einsatzMs` (0 = bis zum Ende), in `rate`.
/// nullopt = nicht lesbar oder abgebrochen. Darf in einem eigenen Thread laufen.
[[nodiscard]] std::optional<audio::Loudness> measureSong(IAudioEngine& engine, const QString& file, std::int64_t onsetMs,
                                                std::int64_t durationMs, int rate, const MeasurementProgress& progress);

/// Einen Loop zum Messen vorbereiten: die Fassung, die das Loop-Panel offen
/// hat, sonst die Datei; mit seinen Klaengen in `rate`. nullptr = kein Loop
/// oder nichts zu spielen. **Nur im Thread der Oberflaeche.**
[[nodiscard]] std::shared_ptr<const loop::Program> prepareLoop(const QString& file, IAudioEngine& engine,
                                                                   int rate);

/// Einen vorbereiteten Loop messen: zwei Durchlaeufe, gemessen der zweite.
/// Ohne Engine; darf in einem eigenen Thread laufen. Ein Programm aus
/// `bereiteLoopVor` misst **einmal** — das Gedaechtnis seiner Effekte gehoert
/// dieser Messung; fuer eine neue Messung neu vorbereiten.
[[nodiscard]] std::optional<audio::Loudness> measureLoop(const std::shared_ptr<const loop::Program>& program, int rate,
                                                const MeasurementProgress& progress);

/// Gemessene Songs, gemerkt in einer Datei (G5-3 a) — auch ueber einen
/// Neustart. Ein Eintrag gilt, solange Groesse und Aenderungszeit der Datei
/// gleich sind; Loops werden nie gemerkt. Nur im Thread der Oberflaeche.
class SongLoudnesses
{
public:
    /// Die Datei im Cache-Ordner des Benutzers.
    [[nodiscard]] static QString defaultFile();
    /// Fuer Tests eine andere Datei; leer = wieder die Vorgabe.
    static void setFileForTests(const QString& file);

    SongLoudnesses();
    explicit SongLoudnesses(QString file);

    [[nodiscard]] std::optional<audio::Loudness> hole(const QString& song, std::int64_t onsetMs, std::int64_t durationMs,
                                               int rate) const;
    void remember(const QString& song, std::int64_t onsetMs, std::int64_t durationMs, int rate, const audio::Loudness& value);
    /// Die Eintraege zu diesem Song vergessen (Measure again).
    void forget(const QString& song);
    /// Schreiben, wenn sich etwas geaendert hat. false = nicht zu schreiben.
    bool write();
    [[nodiscard]] int count() const { return static_cast<int>(m_values.size()); }

private:
    [[nodiscard]] static QString key(const QString& song, std::int64_t onsetMs, std::int64_t durationMs,
                                            int rate);
    QString m_file;
    std::map<QString, audio::Loudness> m_values;
    bool m_changed = false;
};

}  // namespace lumi::composer
