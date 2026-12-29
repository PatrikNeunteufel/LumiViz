/**
 * @file SectionValues.hpp
 * @brief InstrumentModels, core `bowedString`: how many players an instrument has and how they differ (group *Section* of the
 *        table; Instrumente_IC_Konzept.md stage 36-9d, BO40 a). What the values do stands in `Section.hpp`.
 *
 * Pure C++ without Qt.
 */
#pragma once

namespace lumi::core_models::bow
{

inline constexpr int kSectionVoicesMax = 16;
/// So many players *Defaults* gives a section.
inline constexpr int kSectionVoices = 8;

/// How the players of a section differ.
struct SectionValues
{
    int voices = kSectionVoices;      ///< 1 … `kSectionVoicesMax`
    double detuneCent = 10.0;         ///< standard deviation of the tuning per voice and note
    double onsetMs = 40.0;            ///< standard deviation of the onset per voice; 0 = all on the beat, without a lead
    double vibratoRateSpread = 0.55;  ///< standard deviation of the rate between the players, Hz
    double vibratoWidthSpread = 0.12; ///< … of the width, as a share of it (3 of 25 cents)
    double vibratoCoupling = 0.9;     ///< correlation of rate and width, −1 … 1

    [[nodiscard]] bool operator==(const SectionValues&) const = default;
};

}  // namespace lumi::core_models::bow
