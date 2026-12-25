/**
 * @file Strings.cpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the strings of the five instruments (see header of
 *        `Strings.hpp`; the numbers as in `proben/2026-11-15_S199_pruefstand_zupf.py`, until 34k-7d in the test of
 *        34k-7c; since S231 tuned via the tension, EK1 a)
 */
#include "InstrumentModels/pluck/Strings.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models::pluck
{

namespace
{
constexpr double kPi = std::numbers::pi;

double hzOf(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

// Bell 1988 tab. 2.1 (nylon 00–8, gut 9–33): Hz, diameter mm, length m
const double kHarpMono[35][3] = {
    {2960, 0.52, 0.071}, {2637, 0.52, 0.082}, {2489, 0.56, 0.088}, {2218, 0.56, 0.095}, {1976, 0.61, 0.105}, {1864, 0.62, 0.113},
    {1661, 0.65, 0.123}, {1480, 0.69, 0.132}, {1318, 0.70, 0.143}, {1244, 0.69, 0.154}, {1109, 0.70, 0.164}, {988, 0.73, 0.177},
    {932, 0.76, 0.192},  {830, 0.80, 0.208},  {740, 0.85, 0.225},  {659, 0.90, 0.242},  {622, 0.95, 0.265},  {554, 1.00, 0.285},
    {494, 1.06, 0.327},  {466, 1.12, 0.354},  {415, 1.18, 0.385},  {370, 1.24, 0.421},  {330, 1.30, 0.455},  {311, 1.36, 0.498},
    {277, 1.44, 0.542},  {247, 1.52, 0.591},  {233, 1.60, 0.644},  {207, 1.68, 0.699},  {185, 1.76, 0.753},  {165, 1.84, 0.813},
    {155, 1.92, 0.880},  {139, 2.00, 0.945},  {123, 2.10, 0.999},  {116, 2.20, 1.053},  {104, 2.35, 1.103}};
// Bell 1988 tab. 2.2 (metal 34–44): Hz, core mm, total mm, length m (read from the image, S198)
const double kHarpMetal[11][4] = {{92, 0.80, 1.45, 1.150}, {82, 0.80, 1.55, 1.180}, {77, 0.80, 1.65, 1.222}, {69, 0.85, 1.75, 1.257},
                                    {61, 0.90, 1.92, 1.299}, {58, 0.95, 2.05, 1.330}, {52, 1.00, 2.15, 1.359}, {46, 1.10, 2.30, 1.397},
                                    {41, 1.10, 2.45, 1.421}, {39, 1.25, 2.60, 1.445}, {35, 1.30, 2.75, 1.475}};

// Taskin 1769 (Edinburgh 96075): key, length mm, pluck point mm from the nut (F3: 151 instead of the printed 51, misprint —
// like the test bench S199)
const double kTaskin[11][3] = {{29, 1765, 208}, {36, 1681, 191}, {41, 1443, 179}, {48, 1178, 162}, {53, 982, 151}, {60, 711, 137},
                               {65, 535, 127},  {72, 357, 115},  {77, 268, 107},  {84, 186, 96},   {89, 148, 91}};
// Di Veroli tab. 7, 8: up to key, diameter mm, density kg/m³, E GPa (density and E assumption)
const double kTaskinWire[13][4] = {{31, 0.620, 8700, 115}, {33, 0.572, 8700, 115}, {36, 0.518, 8700, 115}, {38, 0.463, 8700, 115},
                                    {40, 0.463, 8500, 110}, {43, 0.410, 8500, 110}, {45, 0.377, 8500, 110}, {47, 0.339, 8500, 110},
                                    {51, 0.339, 7800, 170}, {56, 0.300, 7800, 170}, {64, 0.269, 7800, 170}, {75, 0.244, 7800, 170},
                                    {89, 0.213, 7800, 170}};

// The 4' of the harpsichord (S304): key, length mm (Hubbard / Di Veroli)
const double kFourFootScaleLength[6][2] = {{29, 1073}, {41, 773}, {53, 486}, {65, 255}, {77, 124}, {89, 74}};
// Di Veroli tab. 7, 8, Taskin 1769, 4': up to key, diameter mm, density kg/m³, E GPa (density and E as for the 8',
// assumption)
const double kFourFootWire[11][4] = {{31, 0.463, 8700, 115}, {35, 0.410, 8700, 115}, {38, 0.377, 8700, 115}, {40, 0.377, 8500, 110},
                                  {42, 0.339, 8500, 110}, {45, 0.300, 8500, 110}, {49, 0.300, 7800, 170}, {55, 0.269, 7800, 170},
                                  {72, 0.244, 7800, 170}, {79, 0.213, 7800, 170}, {89, 0.188, 7800, 170}};
// Fletcher & Beebe 2010 fig. 8.4 (read off): key, share of the pluck point 4', 8'
const double kFourFootShare[5][3] = {{36, 0.09, 0.10}, {48, 0.11, 0.12}, {60, 0.15, 0.15}, {72, 0.28, 0.25}, {84, 0.48, 0.35}};

// Woodhouse et al. 2012 tab. I, set (a) nylon; string 6 … 1: key, T, m, EI, η_F, η_B, η_A
const double kGuitar[6][7] = {{40, 71.6, 6.24e-3, 57e-6, 2e-5, 2.0e-2, 1.2},  {45, 73.9, 3.61e-3, 40e-6, 7e-5, 2.5e-2, 0.9},
                               {50, 71.2, 1.95e-3, 51e-6, 5e-5, 2.0e-2, 1.2},  {55, 58.3, 0.90e-3, 310e-6, 14e-5, 2.0e-2, 1.7},
                               {59, 53.4, 0.52e-3, 160e-6, 40e-5, 2.0e-2, 1.2}, {64, 70.3, 0.38e-3, 130e-6, 40e-5, 2.4e-2, 1.5}};

struct LuteStringTension
{
    double dmm;
    char material;
    int octave;
};
// Woodhouse & Lynch-Aird 2019 tab. II: per course the open key and the strings
const std::vector<std::pair<int, std::vector<LuteStringTension>>>& lute()
{
    static const std::vector<std::pair<int, std::vector<LuteStringTension>>> l = {
        {38, {{1.60, 'F', 0}, {0.925, 'N', 12}}}, {41, {{1.40, 'F', 0}, {0.875, 'N', 12}}}, {43, {{1.25, 'F', 0}, {0.775, 'N', 12}}},
        {48, {{0.91, 'F', 0}, {0.91, 'F', 0}}},   {53, {{0.900, 'N', 0}, {0.900, 'N', 0}}}, {57, {{0.725, 'N', 0}, {0.725, 'N', 0}}},
        {62, {{0.52, 'N', 0}, {0.52, 'N', 0}}},   {67, {{0.475, 'N', 0}}}};
    return l;
}
// D'Addario EJ95A: 'u' wound (tension kg), 'n' nylon (diameter mm)
const std::vector<std::pair<int, std::vector<std::pair<char, double>>>>& oud()
{
    static const std::vector<std::pair<int, std::vector<std::pair<char, double>>>> o = {
        {36, {{'u', 3.659}}}, {41, {{'u', 2.86}, {'u', 2.86}}}, {45, {{'u', 3.24}, {'u', 3.24}}}, {50, {{'u', 4.034}, {'u', 4.034}}},
        {55, {{'n', 0.031 * 25.4}, {'n', 0.031 * 25.4}}}, {60, {{'n', 0.026 * 25.4}, {'n', 0.026 * 25.4}}}};
    return o;
}

/// Two strings in unison: the first one shorter by half the detune, the second one longer (test bench `chor_instrument`).
void detune(StringCourse& c, double cent)
{
    if (c.strings.size() != 2 || c.strings[0].octave != c.strings[1].octave || !(c.strings[0].values == c.strings[1].values)) return;
    c.strings[0].lengthFactor = std::exp2(-0.5 * cent / 1200.0);
    c.strings[1].lengthFactor = std::exp2(0.5 * cent / 1200.0);
}
}  // namespace

StringValues monofil(double diameterMm, double hz, double length, char material)
{
    double e0 = 4.5, rise = 39.0, e2 = 0.25, rho = 1070.0;  // N
    if (material == 'F') e0 = 3.2, rise = 41.0, e2 = 0.18, rho = 1800.0;
    if (material == 'D') e0 = 6.0, rise = 0.0, e2 = 0.24, rho = 1320.0;
    const double d = diameterMm / 1000.0, area = kPi * d * d / 4.0, m = rho * area;
    const double T = 4.0 * length * length * hz * hz * m;
    const double E = (e0 + rise * T / area / 1e9) * 1e9;
    StringValues s;
    s.tension = T;
    s.mass = m;
    s.bendingStiffness = E * kPi * std::pow(d, 4) / 64.0;
    s.lossBending = e2 * 1e9 / E;
    s.diameter = d;
    s.density = rho;
    return s;
}

StringValues wound(double tension, double hz, double length)
{
    StringValues s;
    s.tension = tension;
    s.mass = tension / (4.0 * length * length * hz * hz);
    s.bendingStiffness = 50e-6;
    s.lossInner = 5e-5;
    s.lossBending = 2.0e-2;
    s.lossAir = 1.1;
    return s;
}

StringValues tunedByTension(StringValues s, double length, double hz)
{
    s.tension = 4.0 * length * length * s.mass * hz * hz - kPi * kPi * s.bendingStiffness / (length * length);
    return s;
}

std::optional<KeyString> harpString(int key)
{
    std::vector<int> open;
    for (const auto& z : kHarpMono) open.push_back(static_cast<int>(std::lround(69 + 12 * std::log2(z[0] / 440.0))));
    for (const auto& z : kHarpMetal) open.push_back(static_cast<int>(std::lround(69 + 12 * std::log2(z[0] / 440.0))));
    const int lowest = *std::min_element(open.begin(), open.end());
    for (const int offset : {1, 2, 0})
    {
        const auto it = std::find(open.begin(), open.end(), key - offset);
        if (it == open.end() || !(offset != 0 || key == lowest)) continue;
        const auto i = static_cast<std::size_t>(it - open.begin());
        KeyString t;
        double L = 0.0;
        if (i < 35)
        {
            L = kHarpMono[i][2];
            t.values = monofil(kHarpMono[i][1], kHarpMono[i][0], L, i <= 9 ? 'N' : 'D');
        }
        else
        {
            const auto& z = kHarpMetal[i - 35];
            const double hz = z[0], core = z[1] / 1000.0, total = z[2] / 1000.0;
            L = z[3];
            const double m = 7850 * kPi * core * core / 4 + 8900 * kPi * (total * total - core * core) / 4;
            t.values.tension = 4 * L * L * hz * hz * m;
            t.values.mass = m;
            t.values.bendingStiffness = 200e9 * kPi * std::pow(core, 4) / 64;
            // HM2 a (S229): fitted to the VCSL and TU harps below the limit from Le Carrou et al. 2009 tab. II
            t.values.lossInner = 2.5e-5;
            t.values.lossBending = 1.2e-2;
            t.values.lossAir = 0.2;
        }
        t.values = tunedByTension(t.values, L, hzOf(open[i]));  // EK1 a: Bell's whole hertz values are rounded
        t.length = L * std::exp2(-offset / 12.0);
        t.pluckPoint = 0.36 * t.length;  // Chadefaux et al. 2012 (like the test bench)
        t.bridgeKey = key;
        return t;
    }
    return std::nullopt;
}

KeyString harpsichordString(int key)
{
    std::size_t j = 0;
    while (j + 2 < 11 && kTaskin[j + 1][0] <= key) ++j;
    const double t = (key - kTaskin[j][0]) / (kTaskin[j + 1][0] - kTaskin[j][0]);
    const double L = std::exp((1 - t) * std::log(kTaskin[j][1]) + t * std::log(kTaskin[j + 1][1])) / 1000.0;
    const double pluck = std::exp((1 - t) * std::log(kTaskin[j][2]) + t * std::log(kTaskin[j + 1][2])) / 1000.0;  // from the nut
    std::size_t k = 0;
    while (k + 1 < 13 && key > kTaskinWire[k][0]) ++k;
    const double d = kTaskinWire[k][1] / 1000.0, rho = kTaskinWire[k][2], e = kTaskinWire[k][3];
    const double m = rho * kPi * d * d / 4;
    KeyString s;
    s.values.mass = m;
    s.values.bendingStiffness = e * 1e9 * kPi * std::pow(d, 4) / 64;
    s.values = tunedByTension(s.values, L, hzOf(key));  // EK1 a
    s.values.lossBending = 1e-3;
    s.values.diameter = d;
    s.values.density = rho;
    s.length = L;
    s.pluckPoint = L - pluck;
    s.bridgeKey = key;
    return s;
}

KeyString harpsichordFourFoot(int key)
{
    std::size_t j = 0;
    while (j + 2 < 6 && kFourFootScaleLength[j + 1][0] <= key) ++j;
    const double t = std::clamp((key - kFourFootScaleLength[j][0]) / (kFourFootScaleLength[j + 1][0] - kFourFootScaleLength[j][0]), 0.0, 1.0);
    const double L = std::exp((1 - t) * std::log(kFourFootScaleLength[j][1]) + t * std::log(kFourFootScaleLength[j + 1][1])) / 1000.0;
    std::size_t k = 0;
    while (k + 1 < 11 && key > kFourFootWire[k][0]) ++k;
    const double d = kFourFootWire[k][1] / 1000.0, rho = kFourFootWire[k][2], e = kFourFootWire[k][3];
    std::size_t a = 0;
    while (a + 2 < 5 && kFourFootShare[a + 1][0] <= key) ++a;
    const double u = std::clamp((key - kFourFootShare[a][0]) / (kFourFootShare[a + 1][0] - kFourFootShare[a][0]), 0.0, 1.0);
    const double ratio = (1 - u) * kFourFootShare[a][1] / kFourFootShare[a][2] + u * kFourFootShare[a + 1][1] / kFourFootShare[a + 1][2];
    const KeyString eightFoot = harpsichordString(key);
    const double share = std::min((eightFoot.length - eightFoot.pluckPoint) / eightFoot.length * ratio, 0.5);
    KeyString s;
    s.values.mass = rho * kPi * d * d / 4;
    s.values.bendingStiffness = e * 1e9 * kPi * std::pow(d, 4) / 64;
    s.values = tunedByTension(s.values, L, hzOf(key + 12));  // EK1 a
    s.values.lossBending = 1e-3;
    s.values.diameter = d;
    s.values.density = rho;
    s.length = L;
    s.pluckPoint = L - share * L;
    s.bridgeKey = key;
    return s;
}

StringSet guitarStringSet()
{
    StringSet s;
    s.scaleLength = 0.650;
    s.frets = 19;
    for (const auto& g : kGuitar)
    {
        StringCourse c;
        c.openNote = static_cast<int>(g[0]);
        CourseString cs;
        cs.values.tension = g[1];
        cs.values.mass = g[2];
        cs.values.bendingStiffness = g[3];
        cs.values.lossInner = g[4];
        cs.values.lossBending = g[5];
        cs.values.lossAir = g[6];
        cs.values = tunedByTension(cs.values, s.scaleLength, hzOf(c.openNote));  // EK1 a: T and m of the source are rounded
        c.strings.push_back(cs);
        c.bridgeKey = c.openNote;
        s.courses.push_back(c);
    }
    return s;
}

StringSet guitar6DStringSet()
{
    StringSet s = guitarStringSet();
    StringCourse& sixth = s.courses.front();
    sixth.openNote = 38;  // D2 instead of E2; the bridge point stays that of the E string (GS-4-2 a)
    for (CourseString& cs : sixth.strings) cs.values = tunedByTension(cs.values, s.scaleLength, hzOf(sixth.openNote));  // EK1 a: 71,6 → 56,8 N
    return s;
}

StringSet luteStringSet()
{
    StringSet s;
    s.scaleLength = 0.625;
    s.frets = 12;
    for (const auto& [empty, tensions] : lute())
    {
        StringCourse c;
        c.openNote = empty;
        for (const LuteStringTension& z : tensions)
        {
            const double hz = hzOf(empty + z.octave);
            c.strings.push_back({tunedByTension(monofil(z.dmm, hz, s.scaleLength, z.material), s.scaleLength, hz), z.octave, 1.0});  // EK1 a
        }
        detune(c, 4.0);
        c.bridgeKey = c.openNote;
        s.courses.push_back(c);
    }
    return s;
}

StringSet oudStringSet()
{
    StringSet s;
    s.scaleLength = 0.60;
    // GS7-3-1 a (S260): up to the rosette, the limit of the virtuosos (Shaheen; rosette 16.4 semitones after Downing,
    // computed; report 49) — previously 12 without a source
    s.frets = 16;
    s.fretless = true;  // GZ1-1 a: the oud is fretless
    for (const auto& [empty, tensions] : oud())
    {
        StringCourse c;
        c.openNote = empty;
        for (const auto& [kind, value] : tensions)
            c.strings.push_back({tunedByTension(kind == 'u' ? wound(value * 9.80665, hzOf(empty), s.scaleLength) : monofil(value, hzOf(empty), s.scaleLength, 'N'),
                                              s.scaleLength, hzOf(empty)),
                                0, 1.0});  // EK1 a
        detune(c, 3.0);
        c.bridgeKey = c.openNote;
        s.courses.push_back(c);
    }
    return s;
}

}  // namespace lumi::core_models::pluck
