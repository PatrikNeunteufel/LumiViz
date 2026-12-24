/**
 * @file Autotune.cpp
 * @brief Loop: die Spur Autotune rechnen (Stufe 15i, S170)
 */

#include "loop/Autotune.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// Die Stufen von Dur und natuerlichem Moll ab dem Grundton.
constexpr std::array<int, 7> kDur{0, 2, 4, 5, 7, 9, 11};
constexpr std::array<int, 7> kMoll{0, 2, 3, 5, 7, 8, 10};

/// Der Abschnitt, in dem Sekunde `t` liegt (Abschnitte nach Anfang sortiert, ohne Ueberlappung);
/// nullptr = keiner.
const AutotuneSection* sectionAt(const std::vector<AutotuneSection>& sections, double t)
{
    const auto to = std::upper_bound(sections.begin(), sections.end(), t,
                                       [](double s, const AutotuneSection& a) { return s < a.start; });
    if (to == sections.begin()) return nullptr;
    const AutotuneSection& a = *(to - 1);
    return t < a.end ? &a : nullptr;
}

/// Wie weit ein Pol in `dt` Sekunden zum Ziel geht, mit `speedMs` (95 % nach Speed).
double stepShare(double speedMs, double dt)
{
    if (speedMs <= 0.0) return 1.0;
    return 1.0 - std::exp(-dt / (speedMs / 3000.0));
}

}  // namespace

double midiFromHz(double hz)
{
    return 69.0 + 12.0 * std::log2(hz / 440.0);
}

bool inKey(int tone, int rootNote, Scale scale)
{
    if (scale == Scale::Chromatic) return true;
    const int velocityLevel = ((tone - rootNote) % 12 + 12) % 12;
    const auto& scaleSteps = scale == Scale::Dur ? kDur : kMoll;
    return std::find(scaleSteps.begin(), scaleSteps.end(), velocityLevel) != scaleSteps.end();
}

int nearestTone(double midi, int rootNote, Scale scale)
{
    const auto center = static_cast<int>(std::lround(midi));
    int best = center;
    double distance = 1e9;
    for (int tone = center - 2; tone <= center + 2; ++tone)
        if (inKey(tone, rootNote, scale) && std::abs(midi - tone) < distance)
        {
            distance = std::abs(midi - tone);
            best = tone;
        }
    return std::clamp(best, 0, 127);
}

std::vector<double> autotuneCorrection(const std::vector<AutotuneSection>& sections, const PitchContour& contour)
{
    std::vector<double> correction(contour.hz.size(), 0.0);
    if (sections.empty() || contour.rate <= 0 || contour.step <= 0) return correction;
    const double dt = static_cast<double>(contour.step) / contour.rate;
    double value = 0.0;     // die Korrektur, wie sie dem Ziel folgt
    double held = 0.0; // der letzte Zielwert im Abschnitt (fuer stumme Rahmen)
    const AutotuneSection* previous = nullptr;
    double releaseMs = 0.0;
    for (std::size_t k = 0; k < contour.hz.size(); ++k)
    {
        const double t = contour.timeS(k);
        const AutotuneSection* a = sectionAt(sections, t);
        double target = 0.0;
        double speedMs = releaseMs;
        if (a != nullptr)
        {
            if (a != previous) held = 0.0;  // ein neuer Abschnitt haelt nichts vom alten
            if (contour.hz[k] > 0.0f)
                held = a->strength * (a->targetPitch + a->targetCent / 100.0 - midiFromHz(contour.hz[k]));
            target = held;
            speedMs = a->speedMs;
            releaseMs = a->speedMs;
        }
        previous = a;
        value += (target - value) * stepShare(speedMs, dt);
        correction[k] = value;
    }
    return correction;
}

double autotuneAt(const std::vector<double>& correction, const PitchContour& contour, double seconds)
{
    if (correction.empty() || contour.rate <= 0 || contour.step <= 0) return 0.0;
    const double j = seconds * contour.rate / contour.step;
    if (j < 0.0 || j > static_cast<double>(correction.size() - 1)) return 0.0;
    const auto bottom = static_cast<std::size_t>(j);
    const std::size_t top = std::min(bottom + 1, correction.size() - 1);
    const double f = j - static_cast<double>(bottom);
    return correction[bottom] + (correction[top] - correction[bottom]) * f;
}

NoteDetection detectNotes(const PitchContour& contour, const Autotune& autotune, double from, double to)
{
    NoteDetection result;
    if (contour.rate <= 0 || contour.step <= 0 || contour.hz.empty() || !(to > from)) return result;
    const double dt = static_cast<double>(contour.step) / contour.rate;

    // die laufende Note: ihr Ton, der erste und letzte gesungene Rahmen
    int tone = -1;
    std::size_t first = 0;
    std::size_t last = 0;
    const auto closeTone = [&] {
        if (tone < 0) return;
        const double start = std::max(from, contour.timeS(first));
        const double end = std::min(to, contour.timeS(last) + dt);
        if (end - start >= kNoteMinS)
            result.sections.push_back({start, end, tone, 0, autotune.strength, autotune.speedMs});
        tone = -1;
    };

    std::size_t frame = 0;
    std::size_t sung = 0;
    std::vector<float> confidence;
    for (std::size_t k = 0; k < contour.hz.size(); ++k)
    {
        const double t = contour.timeS(k);
        if (t < from || t >= to) continue;
        ++frame;
        if (contour.hz[k] <= 0.0f)
        {
            if (tone >= 0 && t - (contour.timeS(last) + dt) > kNoteGapS) closeTone();
            continue;
        }
        ++sung;
        if (k < contour.voiced.size()) confidence.push_back(contour.voiced[k]);
        const double midi = midiFromHz(contour.hz[k]);
        const int next = nearestTone(midi, autotune.rootNote, autotune.scale);
        const bool stays = tone >= 0 && std::abs(midi - tone) < std::abs(midi - next) + kNoteHysteresis &&
                            t - (contour.timeS(last) + dt) <= kNoteGapS;
        if (!stays)
        {
            closeTone();
            tone = next;
            first = k;
        }
        last = k;
    }
    closeTone();

    if (frame > 0 && !confidence.empty())
    {
        std::nth_element(confidence.begin(), confidence.begin() + static_cast<std::ptrdiff_t>(confidence.size() / 2), confidence.end());
        result.singleVoice = static_cast<double>(sung) >= 0.3 * static_cast<double>(frame) && confidence[confidence.size() / 2] >= 0.6f;
    }
    return result;
}

void replaceSections(Autotune& autotune, const std::vector<AutotuneSection>& newOnes, double from, double to)
{
    std::vector<AutotuneSection> remaining;
    for (const AutotuneSection& a : autotune.sections)
    {
        if (a.end <= from || a.start >= to)
        {
            remaining.push_back(a);
            continue;
        }
        // ragt hinein: die Teile ausserhalb bleiben
        if (a.start < from)
        {
            AutotuneSection front = a;
            front.end = from;
            remaining.push_back(front);
        }
        if (a.end > to)
        {
            AutotuneSection back = a;
            back.start = to;
            remaining.push_back(back);
        }
    }
    for (const AutotuneSection& a : newOnes) remaining.push_back(a);
    autotune.sections = std::move(remaining);
    sanitizeAutotune(autotune);
}

bool splitSection(Autotune& autotune, double seconds)
{
    for (std::size_t i = 0; i < autotune.sections.size(); ++i)
    {
        AutotuneSection& a = autotune.sections[i];
        if (seconds <= a.start || seconds >= a.end) continue;
        if (seconds - a.start < kNoteMinS / 2.0 || a.end - seconds < kNoteMinS / 2.0) return false;
        AutotuneSection back = a;
        back.start = seconds;
        a.end = seconds;
        autotune.sections.insert(autotune.sections.begin() + static_cast<std::ptrdiff_t>(i + 1), back);
        return true;
    }
    return false;
}

bool joinSections(Autotune& autotune, std::size_t i)
{
    if (i + 1 >= autotune.sections.size()) return false;
    autotune.sections[i].end = autotune.sections[i + 1].end;
    autotune.sections.erase(autotune.sections.begin() + static_cast<std::ptrdiff_t>(i + 1));
    return true;
}

}  // namespace lumi::loop
