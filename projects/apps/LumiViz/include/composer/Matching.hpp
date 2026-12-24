/**
 * @file Matching.hpp
 * @brief Composer: the model of the Match loudness dialog, without a window
 *        (Composer_Konzept §9g, Patrik's decisions L3 a, G5-1 a to G5-4 a)
 *
 * One row per audio clip: what it plays, its gain before the dialog and in the
 * dialog, its measurement. The suggestion follows from that: the reference clip gets 0 dB,
 * every other one the distance of its loudness (or the distance to Fixed level).
 * If the composition changes while the dialog is open (e.g. Ctrl+Z), the
 * model rereads the list and keeps what belongs to clips with the same file and
 * the same excerpt (G5-2 a) — clips have no id of their own.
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

/// Fixed level: default according to L3 a.
inline constexpr double kMatchingFixedLufs = -14.0;

struct MatchingRow
{
    int channel = -1;
    int clip = -1;
    QString file;
    bool loop = false;
    std::int64_t onsetMs = 0;  ///< Song: from here in the song; loop: ignored (one pass)
    std::int64_t durationMs = 0;    ///< Song: the clip plays for this long
    QString channelName;
    std::int32_t color = -1;
    bool isPlaying = true;          ///< Channel and clip on — otherwise gray, measured all the same
    double gainBeforeDb = 0.0;   ///< when the dialog is opened (or when the row was added)
    double gainDb = 0.0;         ///< im Dialog
    std::optional<audio::Loudness> measurement;
    bool measurementFailed = false;  ///< not readable: no values, no suggestion

    /// The same clip in terms of rereading: the same file, the same excerpt.
    [[nodiscard]] bool isSameClip(const MatchingRow& o) const
    {
        return file == o.file && loop == o.loop && onsetMs == o.onsetMs && durationMs == o.durationMs;
    }
    /// The name of the clip: the file name without extension.
    [[nodiscard]] QString name() const;
};

class Matching
{
public:
    /// One row per audio clip of all audio channels, in the order of the channels.
    explicit Matching(const Composition& composition);

    [[nodiscard]] const std::vector<MatchingRow>& rows() const { return m_rows; }
    [[nodiscard]] std::vector<MatchingRow>& rows() { return m_rows; }
    /// The row of a clip, -1 = none.
    [[nodiscard]] int rowOf(int channel, int clip) const;

    // --- Target (L3 a) ----------------------------------------------------------
    /// A row as target; -1 = Fixed level.
    void setTarget(int row);
    [[nodiscard]] int target() const { return m_target; }
    void setFixedLufs(double lufs) { m_fixedLufs = lufs; }
    [[nodiscard]] double fixedLufs() const { return m_fixedLufs; }
    /// The loudest measured row, -1 = none measured yet.
    [[nodiscard]] int loudest() const;

    // --- Suggestion ------------------------------------------------------------
    /// The suggested gain of a row in dB, clamped to
    /// `kGainMinDb`…`kGainMaxDb`. nullopt = the row or the target is not
    /// measured, or silent.
    [[nodiscard]] std::optional<double> suggestion(int row) const;
    /// The peak it would have with the suggestion, in dBFS; nullopt = none.
    [[nodiscard]] std::optional<double> peakWithSuggestion(int row) const;
    /// Every row with a suggestion gets it as its gain (Use suggestions).
    /// Returns how many have changed.
    int applySuggestions();

    // --- Composition ----------------------------------------------------------
    /// `in` with the gains of the dialog (`imDialog`) or those from before.
    [[nodiscard]] Composition withGains(const Composition& in, bool imDialog) const;
    /// Does a row have a different gain than before?
    [[nodiscard]] bool changed() const;
    /// The composition has changed: reread the list. `fresh` carries no
    /// preview (it comes from outside, e.g. Ctrl+Z): its gain is the new
    /// "before" of each row. Rows of the same clip keep their measurement and,
    /// if changed in the dialog, their gain in the dialog; otherwise it follows `fresh`. The target
    /// follows its clip; if that is missing, the loudest applies. Returns the rows that have to be
    /// measured again.
    std::vector<int> reread(const Composition& fresh);

private:
    static std::vector<MatchingRow> read(const Composition& composition);
    std::vector<MatchingRow> m_rows;
    int m_target = -1;
    double m_fixedLufs = kMatchingFixedLufs;
};

}  // namespace lumi::composer
