/**
 * @file Flutes.cpp
 * @brief Class 9: mouths, bores and fingerings of the flutes (sources in the header of `woodwind/Flutes.hpp`)
 */
#include "InstrumentModels/woodwind/Flutes.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <numbers>
#include <string_view>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kMm = 1e-3;

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// Pressure and flow at one place.
struct State
{
    Complex p, u;
};

/// In front of a piece of tube.
State before(const std::vector<Section>& sections, const State& behind, double hz, const Air& air, bool losses, double stepM)
{
    Bore piece;
    piece.sections = sections;
    piece.losses = losses;
    piece.stepM = stepM;
    const ChainMatrix m = chainMatrix(piece, hz, air);
    return {m.a * behind.p + m.b * behind.u, m.c * behind.p + m.d * behind.u};
}

/// From the input of the bore out through a mouth hole beside the cork (the side hole of Debut et al. 2005, its branch taken as the main path).
State throughMouthHole(const Mouth& m, State s, double hz, const Air& air, bool losses)
{
    const double omega = 2.0 * kPi * hz;
    const double a = m.corkRadiusM, b = m.holeInRadiusM, d = b / a;
    const Complex half(0.0, 0.5 * omega * air.density * -b * d * d / (1.78 + 0.94 + 0.54 * d + 0.285 * d * d) / (kPi * a * a));
    s.p += half * s.u;
    const Complex gamma = wavenumber(a, hz, air, losses);
    const Complex cork = air.density * air.speedOfSound / (kPi * a * a) / std::tanh(gamma * m.corkLengthM) + half;
    s.u += s.p / cork;
    const double inner = b * (0.82 - 1.4 * d * d + 0.75 * std::pow(d, 2.7));
    s.p += Complex(0.0, omega * air.density * inner / (kPi * b * b)) * s.u;
    const double riser = m.riserM + b * d * (1.0 + 0.207 * d * d * d) / 8.0;
    return before({{m.lipLengthM, m.lipRadiusM, m.lipRadiusM}, {riser, m.holeOutRadiusM, b}}, s, hz, air, losses, 0.2e-3);
}

struct HoleRow
{
    const char* name;
    double x, radius;                       // mm from the middle of the mouth hole
    double padRadius, padHole, padHeight;  // mm
};

// Pearl PF-661, Dickens 2007; "foot" opens with the C foot key
constexpr HoleRow kFluteHoles[] = {
    {"Tr1", 200.7, 3.7, 6.5, 0.0, 1.6}, {"Tr2", 218.0, 3.9, 6.5, 0.0, 1.6}, {"C#", 234.4, 3.5, 6.5, 0.0, 1.9},
    {"C", 266.9, 6.6, 9.5, 0.0, 2.6},   {"B", 286.1, 6.6, 9.5, 0.0, 2.2},   {"A#", 307.1, 6.6, 9.5, 3.4, 2.5},
    {"A", 330.3, 6.6, 9.5, 3.4, 2.4},   {"G#", 352.0, 6.7, 9.5, 0.0, 2.4},  {"G# dup.", 352.5, 6.7, 9.5, 0.0, 2.5},
    {"G", 376.9, 7.1, 9.5, 0.0, 2.1},   {"F#", 402.6, 7.1, 9.5, 3.4, 2.3},  {"F", 429.9, 7.1, 9.5, 3.4, 2.5},
    {"E", 458.7, 7.1, 9.5, 3.4, 2.4},   {"D#", 490.3, 7.7, 10.3, 0.0, 2.8}, {"D", 524.3, 7.7, 10.3, 0.0, 2.8},
    {"foot", 557.3, 7.7, 10.3, 0.0, 2.8}};

/// The holes that the fingers leave open: 1 T 2 3 left hand, r s t right hand, g G♯ key, e D♯ key, c C♯ and b C of the foot, x y trill keys.
std::vector<int> openUnder(std::string_view fingers)
{
    enum { Tr1, Tr2, Cs, C, B, As, A, Gs, GsDup, G, Fs, F, E, Ds, D, Foot, kCount };
    bool closed[kCount] = {};
    closed[Tr1] = closed[Tr2] = closed[Gs] = closed[Ds] = true;  // keys that stand closed
    const auto set = [&](std::initializer_list<int> holes, bool value) {
        for (const int h : holes) closed[h] = value;
    };
    for (const char finger : fingers)
        switch (finger)
        {
        case '1': set({Cs}, true); break;
        case 'T': set({C}, true); break;
        case '2': set({B, As}, true); break;
        case '3': set({A, GsDup}, true); break;
        case 'r': set({B, G, Fs}, true); break;
        case 's': set({G, F}, true); break;
        case 't': set({G, E}, true); break;
        case 'c': set({D}, true); break;
        case 'b': set({Foot}, true); break;
        case 'g': set({Gs}, false); break;
        case 'e': set({Ds}, false); break;
        case 'x': set({Tr2}, false); break;
        case 'y': set({Tr1}, false); break;
        default: break;
        }
    std::vector<int> open;
    for (int i = 0; i < kCount; ++i)
        if (!closed[i]) open.push_back(i);
    return open;
}

/// The flute with every dimension times `scale`, sounding `shift` keys from the C flute.
Flute boehmFlute(std::string name, double scale, int shift)
{
    Flute f;
    f.name = std::move(name);
    const double s = scale * kMm;
    f.bore.origin = "Pearl PF-661 with C foot, Dickens 2007";
    f.bore.end = Termination::Unflanged;
    f.bore.sections = {{113.5 * s, 8.53 * s, 9.4 * s}, {37.0 * s, 9.4 * s, 9.4 * s}, {4.0 * s, 9.9 * s, 9.9 * s}, {445.9 * s, 9.5 * s, 9.5 * s}};
    f.mouth.holeInRadiusM = 6.4 * s;
    f.mouth.holeOutRadiusM = 5.7 * s;
    f.mouth.riserM = 4.4 * s;
    f.mouth.corkRadiusM = std::sqrt(8.53 * 8.4) * s;
    f.mouth.corkLengthM = 17.5 * s;
    f.mouth.lipRadiusM = 3.9 * s;
    f.mouth.lipLengthM = 6.0 * s;
    for (const HoleRow& r : kFluteHoles)
    {
        ToneHole h;
        h.positionM = r.x * s;
        h.radiusM = r.radius * s;
        h.chimneyM = 1.9 * s;
        h.outerRadiusM = (9.5 + 1.9) * s;
        h.mouthExtraM = padLength(r.radius * s, r.padRadius * s, r.padHole * s, r.padHeight * s);
        f.bore.holes.push_back(h);
        f.holeNames.emplace_back(r.name);
    }
    struct Row
    {
        int key, resonance;
        const char* fingers;
    };
    constexpr Row kRows[] = {
        {60, 1, "1T23rstcb"}, {61, 1, "1T23rstc"}, {62, 1, "1T23rst"}, {63, 1, "1T23rste"}, {64, 1, "1T23rse"}, {65, 1, "1T23re"}, {66, 1, "1T23te"},
        {67, 1, "1T23e"},     {68, 1, "1T23ge"},   {69, 1, "1T2e"},    {70, 1, "1Tre"},     {71, 1, "1Te"},     {72, 1, "1e"},     {73, 1, "e"},
        {74, 2, "T23rst"},    {75, 2, "T23rste"},  {76, 2, "1T23rse"}, {77, 2, "1T23re"},   {78, 2, "1T23te"},  {79, 2, "1T23e"},  {80, 2, "1T23ge"},
        {81, 2, "1T2e"},      {82, 2, "1Tre"},     {83, 2, "1Te"},     {84, 2, "1e"},       {85, 2, "e"},       {86, 3, "T23e"},   {87, 4, "1T23grste"},
        {88, 4, "1T2rse"},    {89, 4, "1T3re"},    {90, 4, "1T3te"},   {91, 4, "123e"},     {92, 4, "23ge"},    {93, 5, "T2re"},   {94, 5, "1Trx"},
        {95, 5, "1T3y"},      {96, 7, "123gr"}};
    for (const Row& r : kRows) f.fingerings.push_back({r.key + shift, r.resonance, openUnder(r.fingers), -1});
    return f;
}

}  // namespace

double windowMass(double angle, double earsM, double boreRadiusM, double widthM, double lengthM)
{
    const double t = std::tan(angle);
    const double edge = (t * std::log(1.0 + earsM / (lengthM * t)) + std::pow(32.0, -angle) * 0.85 * std::sqrt(earsM / widthM)) / widthM;
    const double d = 2.0 * lengthM * widthM / (kPi * boreRadiusM * boreRadiusM);
    const double bend = 2.0 / (kPi * widthM) * (std::log((1.0 + d * d / 4.0) / (2.0 * d)) + 2.0 / d * (1.0 - d * d / 4.0) * std::atan(d / 2.0));
    const double area = lengthM * widthM;
    return edge + bend + 0.695 * std::sqrt(area / kPi) / area;
}

double pipeMouthMass(double radiusM, double widthM, double cutUpM)
{
    const double t = std::tan(kPi * cutUpM / (4.0 * widthM));
    return 4.0 / (kPi * widthM) * std::log(0.5 * t + 0.5 / t) + 0.82 / (kPi * radiusM);
}

double padLength(double holeRadiusM, double padRadiusM, double padHoleRadiusM, double heightM)
{
    const double b = holeRadiusM, h = heightM / b;
    double extra = b / (3.5 * std::pow(h, 0.4) + 30.0 * std::pow(heightM / padRadiusM, 2.6)) + 0.1 * b;
    if (padHoleRadiusM > 0.0)
        extra /= 1.0 + 5.0 * std::pow(1.64 * b / padHoleRadiusM - 0.15 * b / padRadiusM - 1.1, -1.35) * std::pow(h, -0.2);
    return extra;
}

Bore fingeredBore(const Flute& flute, const Fingering& fingering)
{
    Bore b = flute.bore;
    for (ToneHole& h : b.holes) h.open = false;
    for (const int i : fingering.open) b.holes[static_cast<std::size_t>(i)].open = true;
    if (fingering.half >= 0) b.holes[static_cast<std::size_t>(fingering.half)].radiusM = fingering.halfRadiusM;
    return b;
}

const Fingering* fingeringFor(const Flute& flute, int key)
{
    for (const Fingering& f : flute.fingerings)
        if (f.key == key) return &f;
    return nullptr;
}

TubeResponse mouthResponse(const Mouth& mouth, const Bore& bore, double hz, const Air& air)
{
    TubeResponse r = tubeResponse(bore, hz, air);  // per Pa at the input of the bore
    const double omega = 2.0 * kPi * hz;
    State s{1.0, 1.0 / r.impedance};
    if (mouth.holeInRadiusM > 0.0) s = throughMouthHole(mouth, s, hz, air, bore.losses);
    else s.p += Complex(0.0, omega * air.density * mouth.massPerDensity) * s.u;
    s.p += omega * omega * air.density / (4.0 * kPi * air.speedOfSound) * s.u;
    r.impedance = s.p / s.u;
    for (OpeningFlow& f : r.flows) f.flow /= s.p;
    r.flows.insert(r.flows.begin(), {kMouthOpening, 0.0, -1.0 / r.impedance});
    return r;
}

std::vector<ImpedanceMode> mouthModes(const Mouth& mouth, const Bore& bore, double fromHz, double toHz, const Air& air, double stepHz, std::size_t maximum)
{
    return modesFromMagnitude([&](double hz) { return 1.0 / std::abs(mouthResponse(mouth, bore, hz, air).impedance); }, fromHz, toHz, stepHz, maximum);
}

Flute flute() { return boehmFlute("flute", 1.0, 0); }
Flute altoFlute() { return boehmFlute("alto_flute", 4.0 / 3.0, -5); }

Flute shakuhachi()
{
    Flute f;
    f.name = "shakuhachi";
    f.bore.origin = "1.8 shaku, Yoshikawa & Kajiwara 2015";
    f.bore.end = Termination::Unflanged;
    // mm from the embouchure, diameter
    constexpr double kBore[][2] = {{0, 20.3},  {50, 18.0},  {80, 18.0},  {110, 18.8}, {150, 18.8}, {190, 18.4},
                                   {220, 17.6}, {340, 17.0}, {369, 16.2}, {421, 16.2}, {480, 15.6}, {540, 17.8}};
    for (std::size_t i = 0; i + 1 < std::size(kBore); ++i)
        f.bore.sections.push_back({(kBore[i + 1][0] - kBore[i][0]) * kMm, 0.5 * kBore[i][1] * kMm, 0.5 * kBore[i + 1][1] * kMm});
    const double r0 = f.bore.sections.front().radiusInM;
    f.mouth.massPerDensity = 0.046 / (kPi * r0 * r0);
    // the thumb hole lies nearest to the mouth
    constexpr struct { const char* name; double x, d, chimney; } kHoles[] = {
        {"5", 220, 10.0, 9.4}, {"4", 256, 10.0, 7.0}, {"3", 320, 9.8, 7.4}, {"2", 369, 10.0, 7.2}, {"1", 421, 10.0, 7.7}};
    for (const auto& r : kHoles)
    {
        ToneHole h;
        h.positionM = r.x * kMm;
        h.radiusM = 0.5 * r.d * kMm;
        h.chimneyM = r.chimney * kMm;
        h.outerRadiusM = radiusAt(f.bore, h.positionM) + h.chimneyM;
        f.bore.holes.push_back(h);
        f.holeNames.emplace_back(r.name);
    }
    // what the half holes leave free [mm], per key: in tune with 46 mm of air at the mouth and the jet of 38-5; 85 would leave its register beyond
    // 2.5 mm and is pulled down by the mouth (`proben/2027-01-01_S330_pfeife_shakuhachi.cpp half`)
    constexpr struct { int key; double radius; } kHalf[] = {{63, 1.83}, {64, 3.28}, {66, 2.67}, {68, 2.23}, {70, 1.64}, {71, 2.79}, {73, 2.14},
                                                            {75, 1.68}, {76, 2.94}, {78, 2.17}, {80, 1.86}, {82, 1.71}, {83, 3.31}, {85, 2.5}};
    // per step from D: how many holes are open from the foot on, and whether the last of them only half
    constexpr struct { int open; bool half; } kSteps[] = {{0, false}, {1, true}, {1, true},  {1, false}, {2, true},  {2, false},
                                                          {3, true},  {3, false}, {4, true}, {4, true},  {4, false}, {5, true}};
    for (int key = 62; key <= 86; ++key)
    {
        const auto& step = kSteps[(key - 62) % 12];
        const int count = key == 86 ? 5 : step.open;
        Fingering g{key, key < 74 ? 1 : key < 86 ? 2 : 3, {}, -1};
        for (int i = 5 - count; i < 5; ++i) g.open.push_back(i);
        if (key != 86 && step.half)
        {
            g.half = 5 - count;
            for (const auto& h : kHalf)
                if (h.key == key) g.halfRadiusM = h.radius * kMm;
        }
        f.fingerings.push_back(std::move(g));
    }
    return f;
}

Flute organPipe(int key, const PipeScale& scale)
{
    Flute f;
    f.name = "pipe_organ";
    f.celsius = scale.celsius;
    f.bore.origin = "computed from the scale";
    f.bore.end = Termination::Unflanged;
    const double diameter = scale.diameterAtC2M * std::exp2(-(key - 36 + scale.narrowerByKeys) / scale.halvedAfterKeys);
    const double r = 0.5 * diameter, width = scale.mouthShare * kPi * diameter;
    f.mouth.massPerDensity = pipeMouthMass(r, width, scale.cutUpShare * width);
    const Air air = airAt(f.celsius);
    const double hz = keyHz(key);
    double l = 0.5 * air.speedOfSound / hz - 0.6133 * r - f.mouth.massPerDensity * kPi * r * r;
    for (int i = 0; i < 6; ++i)
    {
        f.bore.sections = {{l, r, r}};
        const auto m = mouthModes(f.mouth, f.bore, 0.7 * hz, 1.4 * hz, air, 0.005 * hz, 1);
        if (m.empty()) break;
        l += 0.5 * air.speedOfSound * (1.0 / hz - 1.0 / m.front().hz);
    }
    f.bore.sections = {{l, r, r}};
    f.fingerings = {{key, 1, {}, -1}};
    return f;
}

}  // namespace lumi::core_models::woodwind
