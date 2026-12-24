/**
 ****************************************************************************************
 * @file   Hoerschwellen.hpp
 * @brief  7.5.13 B2 / 7.5.12: die Hoerschwellen je Messgroesse der Suche — lesen und anwenden
 *         (docs/audio/Spielweisen_Konzept.md §4.1, „7.5.13 B1“; Entscheide Patrik S164: HW1 a, HW2 a)
 *
 * @details
 * Reines C++ ohne Qt. Die Zahlen stehen von Hand in `werte/hoerschwellen.txt` (Format im Dateikopf dort): je Zeile ein
 * Groessenmuster (Praefix, der laengste passende gilt), die Skala und die Grenzen unten (Modell kuerzer bzw. leiser) und
 * oben (laenger bzw. lauter). `faktor`: gleich bei −unten ≤ ln(Modell/Ziel) ≤ oben; `db`: gleich bei −unten ≤ Modell −
 * Ziel ≤ oben; `ewert` (Schwebungs- und Einbruchtiefe, Spitze-Spitze in dB, nach Ewert 2002): m = tanh(pp·ln10/40),
 * gleich, wenn der groessere Wert hoechstens pp(m_klein·10^(D/20)) ist, D = 1,2 dB fuer 20 lg m_klein ≥ −18 dB, linear
 * bis 4,1 dB bei −28 dB, darunter 4,1 dB; beide unter 0,87 dB sind gleich. Hoerbar getroffen ist eine Groesse nach
 * HW2 a bei |d| ≤ τ (die Toleranz mit der Untergrenze UG1 a, also r ≤ 1) oder hoerbar gleich.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/TargetSum.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace lumi::measure
{

enum class HearingScale
{
    Factor,
    Decibel,
    Ewert
};

struct HearingThreshold
{
    std::string pattern;
    HearingScale scale = HearingScale::Factor;
    double bottom = 0.0;
    double top = 0.0;
    std::string source;
};

struct HearingThresholds
{
    std::vector<HearingThreshold> rows;

    /// Die Zeile mit dem laengsten passenden Praefix, `nullptr` ohne.
    [[nodiscard]] const HearingThreshold* findFor(const std::string& size) const
    {
        const HearingThreshold* best = nullptr;
        for (const HearingThreshold& h : rows)
            if (size.rfind(h.pattern, 0) == 0 && (best == nullptr || h.pattern.size() > best->pattern.size())) best = &h;
        return best;
    }
};

/// Gelesen oder der Fehler (Datei fehlt, Zeile kaputt).
struct LoadedHearingThresholds
{
    std::optional<HearingThresholds> values;
    std::string errorText;
};

LoadedHearingThresholds readHearingThresholds(const std::filesystem::path& filePath);

/// Die Modulationstiefe m zu einer Spitze-Spitze-Tiefe in dB und zurueck (Ewert 2002).
double ewertM(double ppDb);

double ewertPp(double m);

/// Die Unterscheidungsschwelle D in dB (in 20 lg m) bei der kleineren Tiefe.
double ewertD(double m);

/// Zwei Tiefen (Spitze-Spitze in dB) hoerbar gleich nach Ewert (s. Dateikopf).
bool exponentEqual(double a, double b);

/// Modell und Ziel einer Groesse hoerbar gleich nach HW1 a; ohne Hoerschwelle fuer die Groesse falsch.
bool audiblySame(const HearingThresholds& thresholds, const std::string& size, double model, double target);

/// Hoerbar getroffen nach HW2 a: |d| ≤ τ (r ≤ 1, ZF1 a) oder hoerbar gleich; eine fehlende Groesse nie.
bool audiblyHit(const HearingThresholds& thresholds, const Deviation& a);

}  // namespace lumi::messung
