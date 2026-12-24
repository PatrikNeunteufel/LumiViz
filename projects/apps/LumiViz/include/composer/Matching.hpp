/**
 * @file Abgleich.hpp
 * @brief Composer: das Modell des Dialogs Match loudness, ohne Fenster
 *        (Composer_Konzept §9g, Entscheide Patrik L3 a, G5-1 a bis G5-4 a)
 *
 * Je Ton-Clip eine Zeile: was er spielt, sein Gain vor dem Dialog und im
 * Dialog, seine Messung. Daraus der Vorschlag: der Bezugsclip bekommt 0 dB,
 * jeder andere den Abstand seiner Lautheit (oder den Abstand zu Fixed level).
 * Aendert sich die Komposition bei offenem Dialog (etwa Ctrl+Z), liest das
 * Modell die Liste neu und behaelt, was zu Clips mit derselben Datei und
 * demselben Ausschnitt gehoert (G5-2 a) — Clips haben keine eigene Kennung.
 */
#pragma once

#include "composer/Composition.hpp"
#include "AudioCore/Loudness.hpp"

#include <QString>

#include <cstdint>
#include <optional>
#include <vector>

namespace lumi::composer
{

/// Fixed level: Vorgabe nach L3 a.
inline constexpr double kMatchingFixedLufs = -14.0;

struct MatchingRow
{
    int channel = -1;
    int clip = -1;
    QString file;
    bool loop = false;
    std::int64_t onsetMs = 0;  ///< Song: ab hier im Song; Loop: unbeachtet (ein Durchlauf)
    std::int64_t durationMs = 0;    ///< Song: so lange spielt der Clip
    QString channelName;
    std::int32_t color = -1;
    bool isPlaying = true;          ///< Kanal und Clip an — sonst grau, gemessen wird trotzdem
    double gainBeforeDb = 0.0;   ///< beim Oeffnen des Dialogs (bzw. als die Zeile dazukam)
    double gainDb = 0.0;         ///< im Dialog
    std::optional<audio::Loudness> measurement;
    bool measurementFailed = false;  ///< nicht lesbar: keine Werte, kein Vorschlag

    /// Derselbe Clip im Sinn des Neu-Lesens: dieselbe Datei, derselbe Ausschnitt.
    [[nodiscard]] bool isSameClip(const MatchingRow& o) const
    {
        return file == o.file && loop == o.loop && onsetMs == o.onsetMs && durationMs == o.durationMs;
    }
    /// Der Name des Clips: der Dateiname ohne Endung.
    [[nodiscard]] QString name() const;
};

class Matching
{
public:
    /// Je Ton-Clip aller Audio-Kanaele eine Zeile, in der Reihenfolge der Kanaele.
    explicit Matching(const Composition& composition);

    [[nodiscard]] const std::vector<MatchingRow>& rows() const { return m_rows; }
    [[nodiscard]] std::vector<MatchingRow>& rows() { return m_rows; }
    /// Die Zeile eines Clips, -1 = keine.
    [[nodiscard]] int rowOf(int channel, int clip) const;

    // --- Ziel (L3 a) ----------------------------------------------------------
    /// Eine Zeile als Ziel; -1 = Fixed level.
    void setTarget(int row);
    [[nodiscard]] int target() const { return m_target; }
    void setFixedLufs(double lufs) { m_fixedLufs = lufs; }
    [[nodiscard]] double fixedLufs() const { return m_fixedLufs; }
    /// Die lauteste gemessene Zeile, -1 = noch keine gemessen.
    [[nodiscard]] int loudest() const;

    // --- Vorschlag ------------------------------------------------------------
    /// Das vorgeschlagene Gain einer Zeile in dB, geklemmt auf
    /// `kGainMinDb`…`kGainMaxDb`. nullopt = sie oder das Ziel ist nicht
    /// gemessen, oder still.
    [[nodiscard]] std::optional<double> suggestion(int row) const;
    /// Die Spitze, die sie mit dem Vorschlag haette, in dBFS; nullopt = keiner.
    [[nodiscard]] std::optional<double> peakWithSuggestion(int row) const;
    /// Jede Zeile mit Vorschlag bekommt ihn als Gain (Use suggestions).
    /// Liefert, wie viele sich geaendert haben.
    int applySuggestions();

    // --- Komposition ----------------------------------------------------------
    /// `in` mit den Gains des Dialogs (`imDialog`) oder denen von vorher.
    [[nodiscard]] Composition withGains(const Composition& in, bool imDialog) const;
    /// Hat eine Zeile ein anderes Gain als vorher?
    [[nodiscard]] bool changed() const;
    /// Die Komposition hat sich geaendert: Liste neu lesen. `neu` traegt keine
    /// Vorschau (sie kommt von aussen, etwa Ctrl+Z): ihr Gain ist das neue
    /// „vorher" jeder Zeile. Zeilen desselben Clips behalten ihre Messung und,
    /// wenn im Dialog geaendert, ihr Gain im Dialog; sonst folgt es `neu`. Das Ziel folgt seinem Clip; fehlt er, gilt
    /// die lauteste. Liefert die Zeilen, die neu gemessen werden muessen.
    std::vector<int> reread(const Composition& fresh);

private:
    static std::vector<MatchingRow> read(const Composition& composition);
    std::vector<MatchingRow> m_rows;
    int m_target = -1;
    double m_fixedLufs = kMatchingFixedLufs;
};

}  // namespace lumi::composer
