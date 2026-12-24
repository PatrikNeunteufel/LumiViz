/**
 * @file StringSets.cpp
 * @brief Loop: the strings of a string instrument (stage 23a)
 */

#include "loop/StringSets.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

void sanitizeStrings(StringSet& strings)
{
    if (strings.openNote.size() > static_cast<std::size_t>(kStringsMax)) strings.openNote.resize(kStringsMax);
    for (int& tone : strings.openNote) tone = std::clamp(tone, 0, 127);
    strings.capo = std::clamp(strings.capo, 0, kCapoMax);
    // 0 = not set (also anything that is not a number), otherwise within the limits
    strings.scaleLengthMm = strings.scaleLengthMm > 0.0 ? std::clamp(strings.scaleLengthMm, kScaleLengthMinMm, kScaleLengthMaxMm) : 0.0;
    if (strings.choice != StringChoice::Hand) strings.choice = StringChoice::PerSound;
    // the tremolo arm (SK11 a): per direction 0 … kTremoloArmMaxHt
    const auto lever = [](double ht) { return std::isfinite(ht) ? std::clamp(ht, 0.0, kTremoloArmMaxHt) : 0.0; };
    strings.tremoloArmDownHt = lever(strings.tremoloArmDownHt);
    strings.tremoloArmUpHt = lever(strings.tremoloArmUpHt);
    strings.frets = std::max(0, strings.frets);  // 34k-8e: 0 = no limit of the instrument
    // the instrument does not know the grid of the loop: at most one bar in the finest one
    sanitizeStrum(strings.strum);
}

int partialSemitones(int partial)
{
    if (partial <= 1) return 0;
    return static_cast<int>(std::lround(12.0 * std::log2(static_cast<double>(partial))));
}

Flageolet flageoletOn(const StringSet& strings, int stringIndex, int height)
{
    if (stringIndex < 0 || stringIndex >= strings.count()) return {};
    const int aboveOpen = fretOn(strings, stringIndex, height);  // how far the tone lies above the open string with capo
    for (int n = 2; n <= kFlageoletPartialMax; ++n)
        if (partialSemitones(n) == aboveOpen) return Flageolet{n, 0, false};
    const int fret = aboveOpen - partialSemitones(2);
    if (fret >= 0 && fret + partialSemitones(2) <= highestFret(strings)) return Flageolet{2, fret, true};
    return {};
}

const std::vector<TuningTemplate>& tuningTemplates()
{
    // the tones as MIDI numbers: E2 = 40, A2 = 45, D3 = 50, G3 = 55, B3 = 59, E4 = 64.
    // The scale lengths (Saiten_Konzept §6b): guitar 25.5" = 648 mm (Errede, UIUC Physics 406,
    // "Fourier Analysis IV", p. 2); electric bass 34" = 864 mm (Fender, manufacturer's data via
    // dealers); concert ukulele 15" = 381 mm (size class 15-16"); violin 327 mm
    // (Jansson, KTH 2002, p. 7.3).
    static const std::vector<TuningTemplate> templates = {
        {"guitar", "Guitar standard", {40, 45, 50, 55, 59, 64}, 648.0},
        {"dropD", "Drop D", {38, 45, 50, 55, 59, 64}, 648.0},
        {"bass4", "Bass 4", {28, 33, 38, 43}, 864.0},
        {"bass5", "Bass 5", {23, 28, 33, 38, 43}, 864.0},
        {"ukulele", "Ukulele", {67, 60, 64, 69}, 381.0},
        {"violin", "Violin", {55, 62, 69, 76}, 327.0, true},  // without frets (S-L9 a)
    };
    return templates;
}

const TuningTemplate* templateOf(const StringSet& strings)
{
    if (!strings.isStringInstrument()) return nullptr;
    for (const TuningTemplate& templateValue : tuningTemplates())
        if (templateValue.openNote == strings.openNote) return &templateValue;
    return nullptr;
}

}  // namespace lumi::loop
