/**
 * @file Bores.cpp
 * @brief Class 8: the surveyed bores, holes and fingerings (sources in the header of `Bores.hpp`)
 */
#include "InstrumentModels/woodwind/Bores.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <numbers>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

struct Point
{
    double x;  // mm from the input
    double d;  // diameter in mm
};

struct HoleRow
{
    const char* name;
    double x;        // mm from the input
    double d;        // diameter in mm
    double chimney;  // mm
    HoleKind kind;
};

constexpr double kMm = 1e-3;

/// Sections between the points; two points at the same place are a step.
std::vector<Section> sectionsFrom(const std::vector<Point>& points)
{
    std::vector<Section> s;
    for (std::size_t i = 0; i + 1 < points.size(); ++i)
    {
        const double l = (points[i + 1].x - points[i].x) * kMm;
        if (l > 1e-9) s.push_back({l, 0.5 * points[i].d * kMm, 0.5 * points[i + 1].d * kMm});
    }
    return s;
}

/// Adds the holes in ascending order.
void addHoles(Woodwind& w, std::vector<HoleRow> rows)
{
    std::stable_sort(rows.begin(), rows.end(), [](const HoleRow& a, const HoleRow& b) { return a.x < b.x; });
    for (const HoleRow& r : rows)
    {
        ToneHole h;
        h.positionM = r.x * kMm;
        h.radiusM = 0.5 * r.d * kMm;
        h.chimneyM = r.chimney * kMm;
        h.outerRadiusM = radiusAt(w.bore, h.positionM) + h.chimneyM;
        w.bore.holes.push_back(h);
        w.holeNames.emplace_back(r.name);
        w.holeKinds.push_back(r.kind);
    }
}

/// The channel of a double reed from areas [mm²] at places [mm] from the tip.
std::vector<Section> channelFrom(const std::vector<Point>& areas)
{
    std::vector<Point> p;
    for (const Point& a : areas) p.push_back({a.x, 2.0 * std::sqrt(a.d / std::numbers::pi)});
    return sectionsFrom(p);
}

int indexOf(const Woodwind& w, const std::string& name)
{
    const auto it = std::find(w.holeNames.begin(), w.holeNames.end(), name);
    return static_cast<int>(it - w.holeNames.begin());
}

void addFingering(Woodwind& w, int key, int resonance, const std::vector<const char*>& open)
{
    Fingering f;
    f.key = key;
    f.resonance = resonance;
    for (const char* name : open) f.open.push_back(indexOf(w, name));
    std::sort(f.open.begin(), f.open.end());
    w.fingerings.push_back(std::move(f));
}

using Names = std::vector<const char*>;

Names with(Names a, std::initializer_list<const char*> more)
{
    a.insert(a.end(), more);
    return a;
}

}  // namespace

Bore fingeredBore(const Woodwind& w, const Fingering& fingering)
{
    Bore b = w.bore;
    for (ToneHole& h : b.holes) h.open = false;
    for (const int i : fingering.open) b.holes[static_cast<std::size_t>(i)].open = true;
    if (fingering.half >= 0) b.holes[static_cast<std::size_t>(fingering.half)].radiusM = w.halfRadiusM;
    return b;
}

Bore playedBore(const Woodwind& w, const Fingering& fingering)
{
    Bore b = fingeredBore(w, fingering);
    b.inputVolumeM3 = 0.0;
    b.openingsCoupled = true;
    b.sections.front().lengthM -= w.shortenedM;
    b.sections.insert(b.sections.begin(), w.channel.begin(), w.channel.end());
    double shift = -w.shortenedM;
    for (const Section& s : w.channel) shift += s.lengthM;
    for (ToneHole& h : b.holes) h.positionM += shift;
    return b;
}

const Fingering* fingeringFor(const Woodwind& w, int key)
{
    for (const Fingering& f : w.fingerings)
        if (f.key == key) return &f;
    return nullptr;
}

Woodwind clarinet()
{
    Woodwind w;
    w.name = "clarinet";
    w.shortenedM = 0.006;
    // Chatziioannou et al. 2024, the lay with 0.6 of its stiffness (37-5)
    w.reed = {false, 98.6e-6, 0.0125, 0.6 * 6.0e6 / 98.6e-6, 0.246e-3, 2.0};
    w.bore.origin = "Buffet Crampon in B, Debut, Kergomard & Laloe 2005 Tab. 3";
    w.bore.end = Termination::Unflanged;
    constexpr double kShift = -12.0;  // the mouthpiece as a cylinder of 77 mm instead of 89 mm
    std::vector<Point> profile = {{12.0, 14.8},  {89.0, 14.8},  {117.5, 14.6}, {117.5, 15.6}, {152.5, 14.5}, {492.5, 14.5},
                                  {526.0, 15.1}, {565.0, 16.9}, {578.2, 18.4}, {598.0, 22.2}, {664.0, 60.0}};
    for (Point& p : profile) p.x += kShift;
    w.bore.sections = sectionsFrom(profile);
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    std::vector<HoleRow> rows = {
        {"1", 543.7, 11.6, 4.4, F},  {"2", 504.9, 11.2, 5.2, F},  {"3", 472.9, 12.2, 5.0, F},  {"4", 445.6, 10.8, 6.0, K},
        {"5", 413.1, 9.7, 8.9, F},   {"6", 391.0, 7.7, 8.9, F},   {"7", 369.5, 7.9, 6.1, K},   {"8", 364.8, 8.1, 8.9, F},
        {"9", 348.9, 7.1, 6.5, F},   {"10", 318.8, 4.8, 7.2, K},  {"11", 308.2, 7.9, 7.4, F},  {"12", 289.3, 5.7, 6.9, K},
        {"13", 287.1, 5.4, 6.8, K},  {"14", 284.3, 6.6, 8.8, F},  {"15", 270.5, 4.6, 6.9, F},  {"16", 252.2, 4.9, 8.8, F},
        {"17", 241.3, 4.7, 6.8, K},  {"18", 238.9, 7.8, 10.8, F}, {"19", 230.4, 4.8, 6.4, F},  {"20", 213.2, 5.1, 7.2, K},
        {"21", 202.9, 5.4, 7.1, K},  {"22", 193.4, 5.6, 7.1, K},  {"23", 166.9, 4.7, 7.1, K},  {"24", 152.7, 2.8, 13.0, R}};
    for (HoleRow& r : rows) r.x += kShift;
    addHoles(w, rows);

    // the chalumeau from E3 (written; sounding D3 = 50) upwards. Rings: a right-hand finger closes pad 9 and, over the bridge,
    // pad 15; left finger 2 closes pad 15; the thumb or left finger 1 closes pad 19.
    const Names g = {"1", "2", "3"};                     // G3: all fingers down, the three little-finger pads stand open
    const Names c = with(g, {"5", "6", "8", "9"});       // C4: the right hand up
    const Names d = with(c, {"11"});                     // D4
    const Names e = with(d, {"14", "15"});               // E4
    const Names open = with(e, {"16", "18", "19"});      // G4: everything up
    const std::vector<Names> low = {{},
                                    {"1"},
                                    {"1", "2"},
                                    g,
                                    with(g, {"4"}),
                                    with(g, {"5"}),
                                    with(g, {"5", "6"}),
                                    with(g, {"5", "8"}),  // B3: the middle finger of the right hand alone
                                    c,
                                    with(c, {"10"}),
                                    d,
                                    with(d, {"12"}),
                                    e,
                                    with(e, {"16"}),
                                    with(e, {"18"}),
                                    open,
                                    with(open, {"20"}),
                                    with(open, {"20", "21"}),
                                    with(open, {"20", "21", "24"})};
    constexpr int kLowest = 50;
    for (std::size_t i = 0; i < low.size(); ++i) addFingering(w, kLowest + static_cast<int>(i), 1, low[i]);
    // the clarion a twelfth higher with the register hole, up to C6 (written)
    for (std::size_t i = 0; i < 14; ++i) addFingering(w, kLowest + 19 + static_cast<int>(i), 2, with(low[i], {"24"}));
    // the third register (RO32 a), basic fingerings of the Woodwind Fingering Guide: the first finger of the left hand up is the second
    // register hole. Written C#6 (`RT -23|12-`) is the fifth harmonic of A3, D6 (`RT -23|1--G#`) that of B flat 3
    addFingering(w, 83, 3, with(low[5], {"16", "24"}));
    addFingering(w, 84, 3, with(low[6], {"4", "16", "24"}));
    return w;
}

Woodwind oboe()
{
    Woodwind w;
    w.name = "oboe";
    w.bore.origin = "Moennich 1055, Nederveen & de Bruijn 1967 Tab. III and Fig. 1";
    w.bore.end = Termination::Unflanged;
    w.bore.inputVolumeM3 = kOboeReedVolumeM3;
    w.channel = channelFrom({{0.0, 2.6}, {5.0, 3.1}, {10.0, 4.4}, {15.0, 4.7}, {20.0, 5.8}, {26.0, 6.4}});
    w.playedVolumeM3 = 0.25e-6;  // fitted to the tuning (37-6)
    // Almeida et al. 2007 Fig. 14; the area from the bassoon with the square of the width (assumed)
    w.reed = {true, 5.3e-6, 0.0043};
    w.coneTipM = 0.12;
    // Tab. III and Fig. 1 count from the tip of the reed; the reed ends at 26 mm and is the volume at the input
    constexpr double kReedEnd = 26.0;
    std::vector<Point> profile = {{kReedEnd, 2.80}, {29.3, 2.86},   {43.3, 3.60},   {52.6, 4.08},
                                    {61.9, 4.52},   {65.5, 4.60},   {66.5, 3.86},   {80.5, 4.43},   {99.1, 4.91},   {122.3, 5.52},  {136.3, 5.86},
                                    {158, 6.7},     {170, 6.7},     {182, 7.2},     {201, 7.6},     {213, 7.9},     {230, 8.3},     {246, 8.7},
                                    {275, 9.5},     {304, 10.2},    {321, 10.6},    {337, 11.0},    {351, 11.3},    {365, 11.7},    {402, 12.6},
                                    {431, 13.3},    {463, 14.0},    {499, 14.8},    {539, 16.5},    {545.6, 17.26}, {550.2, 18.14}, {554.9, 19.16},
                                    {564.2, 21.35}, {573.5, 23.57}, {582.8, 25.66}, {592.1, 27.89}, {601.4, 30.12}, {610.7, 32.35}, {620, 34.53},
                                    {629.3, 36.76}, {634, 37.8}};
    for (Point& p : profile) p.x -= kReedEnd;
    w.bore.sections = sectionsFrom(profile);
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    std::vector<HoleRow> rows = {{"1", 73, 0.3, 6, R},      {"2", 129, 0.3, 6, R},    {"3", 158, 3.1, 6, K},    {"4", 170, 3.0, 6, K},   {"5", 182, 4.2, 6, K},
                 {"6", 201, 3.6, 6, F},     {"7", 213, 4.8, 8.5, F},  {"8", 230, 4.2, 6, F},    {"9", 230, 4.2, 6, K},   {"10", 246, 4.7, 8.5, F},
                 {"11", 275, 5.0, 6, K},    {"12", 304, 7.0, 5.5, F}, {"13", 321, 4.6, 6, F},   {"14", 337, 5.6, 6, F},  {"15", 351, 7.3, 6, K},
                 {"16", 365, 6.7, 8.5, F},  {"17", 401, 7.6, 5.5, K}, {"18", 403, 8.5, 4.8, K}, {"19", 431, 9.7, 4.5, F}, {"20", 463, 7.6, 5.4, K},
                 {"21", 499, 9.8, 4.5, F},  {"22", 539, 10.8, 4.5, F}};
    for (HoleRow& r : rows) r.x -= kReedEnd;
    addHoles(w, rows);

    // Tab. III names for every hole the note with it closed and with it open
    const Names b3 = {"22"};
    const Names c4 = with(b3, {"21"});
    const Names d4 = with(c4, {"19"});
    const Names e4 = with(d4, {"16"});
    const Names fork = with(e4, {"14"});  // the F between E and F sharp
    const Names fs4 = with(fork, {"13"});
    const Names g4 = with(fs4, {"12"});
    const Names a4 = with(g4, {"10"});
    const Names b4 = with(a4, {"7"});
    const Names c5 = with(b4, {"6"});
    const std::vector<Names> low = {{},
                                    b3,
                                    c4,
                                    with(c4, {"20"}),
                                    d4,
                                    with(d4, {"17"}),
                                    e4,
                                    with(e4, {"15"}),
                                    fs4,
                                    g4,
                                    with(g4, {"11"}),
                                    a4,
                                    with(a4, {"8"}),
                                    b4,
                                    c5,
                                    with(c5, {"4"}),
                                    with(c5, {"3"})};
    constexpr int kLowest = 58;
    for (std::size_t i = 0; i < low.size(); ++i) addFingering(w, kLowest + static_cast<int>(i), 1, low[i]);
    // the second register an octave higher: the lower octave hole up to G♯5, then the upper one
    for (std::size_t i = 5; i <= 14; ++i)
    {
        const int key = kLowest + 12 + static_cast<int>(i);
        addFingering(w, key, 2, with(low[i], {key <= 80 ? "2" : "1"}));
    }
    return w;
}

Woodwind bassoon()
{
    // D. Rachor, comparison sheet, column "Heckel1" (mm); the table is
    // docs/modellierung/rohrblatt-rohr/recherche/2026-12-30_S325_fagott_vier_heckel.tsv
    constexpr double kCrook = 328.0;
    constexpr double kWingLength = 522.0, kWingTenon = 37.1, kBootLength = 365.0, kLongLength = 612.0;
    constexpr double kBoot = kCrook + kWingLength - kWingTenon;                  // top of the boot, small bore
    constexpr double kTurn = kBoot + kBootLength + 45.0 - (19.7 + 20.0) / 2.0;  // start of the large bore
    constexpr double kTop = kTurn + kBootLength;                                 // top of the boot, large bore
    constexpr double kLong = kTop - 39.5;
    constexpr double kBell = kLong + kLongLength - 37.7;
    constexpr double kEnd = kBell + 336.0;

    Woodwind w;
    w.name = "bassoon";
    w.bore.origin = "early Heckel after D. Rachor (Heckel1), crook after Grothe 2014 p. 34";
    w.bore.end = Termination::Unflanged;
    w.bore.inputVolumeM3 = kBassoonReedVolumeM3;
    w.channel = channelFrom({{0.0, 15.4}, {13.25, 23.5}, {26.5, 24.9}, {34.0, 20.2}, {45.0, 21.2}});
    w.playedVolumeM3 = 0.93e-6;  // Grothe's 1.9 cm³ less the channel
    w.reed = {true, 26.0e-6, 0.0093};  // Grothe 2014 Tab. 3.2
    w.coneTipM = 0.50;
    w.coneFactor = 1.4;
    w.reflectionTaps = 4096;
    w.halfRadiusM = 0.0015;
    std::vector<Point> p = {{0.0, 4.2}, {kCrook, 8.8}, {kCrook, 9.8}};
    constexpr double kWingRods[][2] = {{10, 445}, {11, 363}, {12, 313}, {13, 247}, {14, 190}, {15, 144}, {16, 80}};
    for (const auto& r : kWingRods) p.push_back({kCrook + kWingLength - r[1], r[0]});
    p.push_back({kBoot, 17.5});
    p.push_back({kBoot, 17.1});
    constexpr double kBootRods[][2] = {{18, 185}, {19, 280}};
    for (const auto& r : kBootRods) p.push_back({kBoot + r[1], r[0]});
    p.push_back({kBoot + kBootLength, 19.7});
    p.push_back({kTurn, 20.0});
    constexpr double kLargeRods[][2] = {{21, 290}, {22, 238}, {23, 170}, {24, 75}};
    for (const auto& r : kLargeRods) p.push_back({kTop - r[1], r[0]});
    p.push_back({kLong, 24.5});
    constexpr double kLongRods[][2] = {{25, 528}, {26, 465}, {27, 403}, {28, 348}, {29, 285}, {30, 240}, {31, 175}, {32, 125}};
    for (const auto& r : kLongRods) p.push_back({kLong + kLongLength - r[1], r[0]});
    p.push_back({kBell, 34.7});
    p.push_back({kBell, 34.0});
    p.push_back({kEnd, 36.8});
    w.bore.sections = sectionsFrom(p);
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    addHoles(w, {{"crook", 280.0, 0.8, 2.0, R},
                 {"f", kCrook + 247, 5.5, 22.4, F},
                 {"e", kCrook + 308, 7.9, 27.4, F},
                 {"d", kCrook + 353, 6.2, 31.2, F},
                 {"c", kBoot + 53, 7.0, 21.4, F},
                 {"B", kBoot + 113, 7.0, 22.8, F},
                 {"A", kBoot + 275, 9.8, 28.2, F},
                 {"G", kTop - 306, 10.2, 19.5, F},
                 {"F", kTop - 115, 9.9, 23.0, F},
                 {"E", kLong + 50, 15.4, 7.0, F},
                 {"D", kLong + 263, 17.6, 7.0, F},
                 {"C", kLong + 547, 15.0, 6.1, F},
                 // one hole for each missing semitone, its place from the pitch (RO12 a)
                 {"B1", 2219.4, 12.00, 6.10, K},
                 {"C#2", 1916.7, 13.04, 6.55, K},
                 {"D#2", 1673.7, 13.20, 7.00, K},
                 {"F#2", 1332.0, 8.04, 21.25, K},
                 {"G#2", 1165.6, 8.00, 23.85, K},
                 {"A#2", 1004.2, 6.72, 25.50, K},
                 {"C#3", 758.3, 5.28, 26.30, K},
                 {"D#3", 663.4, 5.64, 29.30, K}});
    // the bore is folded at the turn: places outside count along the body, upwards from the turn
    constexpr double kBase = 10.0;
    const auto place = [&](double x) { return kBase - std::abs(x - kTurn * kMm); };
    for (ToneHole& h : w.bore.holes) h.placeM = place(h.positionM);
    w.bore.endPlaceM = place(length(w.bore));

    const Names c2 = {"C"};
    const Names d2 = with(c2, {"D"});
    const Names e2 = with(d2, {"E"});
    const Names f2 = with(e2, {"F"});
    const Names g2 = with(f2, {"G"});
    const Names a2 = with(g2, {"A"});
    const Names b2 = with(a2, {"B"});
    const Names c3 = with(b2, {"c"});
    const Names d3 = with(c3, {"d"});
    const Names e3 = with(d3, {"e"});
    const std::vector<Names> low = {{},
                                    {"B1"},
                                    c2,
                                    with(c2, {"C#2"}),
                                    d2,
                                    with(d2, {"D#2"}),
                                    e2,
                                    f2,
                                    with(f2, {"F#2"}),
                                    g2,
                                    with(g2, {"G#2"}),
                                    a2,
                                    with(a2, {"A#2"}),
                                    b2,
                                    c3,
                                    with(c3, {"C#3"}),
                                    d3,
                                    with(d3, {"D#3"}),
                                    e3,
                                    with(e3, {"f"})};
    constexpr int kLowest = 34;
    for (std::size_t i = 0; i < low.size(); ++i) addFingering(w, kLowest + static_cast<int>(i), 1, low[i]);
    // F♯3–F4 on the second resonance of the fingerings an octave lower, with a register hole (RO16 a): the half hole, from A3 on the crook
    for (std::size_t i = 8; i < low.size(); ++i)
    {
        const bool half = i <= 10;
        addFingering(w, kLowest + 12 + static_cast<int>(i), 2, with(low[i], {half ? "f" : "crook"}));
        if (half) w.fingerings.back().half = indexOf(w, "f");
    }
    return w;
}

namespace
{

/// The holes of a saxophone and its 32 fingerings: 16 in the first register, 16 in the second (the holes carry written notes).
void addSaxophone(Woodwind& w, const std::vector<Point>& profile, const std::vector<HoleRow>& rows, int lowest)
{
    w.bore.end = Termination::Unflanged;
    w.bore.sections = sectionsFrom(profile);
    addHoles(w, rows);
    for (ToneHole& h : w.bore.holes) h.padAbsorption = kSaxophonePadAbsorption;

    const Names c4 = {"B3", "C4"};
    const Names d4 = with(c4, {"D4"});
    const Names e4 = with(d4, {"E4"});
    const Names g4 = with(e4, {"F4", "F#4", "G4"});
    const Names a4 = with(g4, {"A4"});
    const Names open = with(a4, {"bis", "B4", "C5", "C#5"});
    const std::vector<Names> low = {{},
                                    {"B3"},
                                    c4,
                                    with(c4, {"C#4"}),
                                    d4,
                                    with(d4, {"D#4"}),
                                    e4,
                                    with(e4, {"F4"}),
                                    with(e4, {"F#4"}),
                                    g4,
                                    with(g4, {"G#4"}),
                                    a4,
                                    with(a4, {"Bb4"}),
                                    with(a4, {"bis", "B4"}),
                                    with(a4, {"C5"}),
                                    open};
    for (std::size_t i = 0; i < low.size(); ++i) addFingering(w, lowest + static_cast<int>(i), 1, low[i]);
    // written D5–C♯6: the lower register hole up to G♯5, then the upper one; D6–F6 with the palm keys
    for (std::size_t i = 4; i < low.size(); ++i) addFingering(w, lowest + 12 + static_cast<int>(i), 2, with(low[i], {i <= 10 ? "R2" : "R1"}));
    Names palm = with(open, {"R1"});
    int key = lowest + 28;
    for (const char* name : {"p5", "p4", "p3", "p2"})
    {
        palm.push_back(name);
        addFingering(w, key++, 2, palm);
    }
}

}  // namespace

Woodwind sopranoSaxophone()
{
    Woodwind w;
    w.name = "soprano saxophone";
    w.bore.origin = "cone and mouthpiece after Chen et al. 2009, holes from the pitch (RO10 a)";
    w.bore.inputVolumeM3 = w.playedVolumeM3 = kSopranoReedVolumeM3;
    w.reed = {false, 0.65e-4, 0.010};  // area and width assumed
    w.coneTipM = 0.30;
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    addSaxophone(w,
                 {{0.00, 8.069}, {44.00, 8.069}, {44.00, 9.200}, {636.26, 45.183}, {663.26, 48.424},
                  {693.26, 52.647}, {702.26, 61.740}, {711.26, 91.292}},
                 {{"R1", 67.43, 2.000, 6.0, R}, {"R2", 172.71, 2.000, 6.0, R}, {"p2", 174.41, 9.075, 4.0, K},
                  {"p3", 186.93, 9.478, 4.0, K}, {"p4", 200.46, 9.914, 4.0, K}, {"C#5", 211.33, 5.822, 4.0, F},
                  {"p5", 220.83, 10.570, 4.0, K}, {"C5", 239.47, 13.200, 4.0, F}, {"B4", 261.03, 10.834, 4.0, F},
                  {"bis", 282.65, 12.044, 4.0, F}, {"Bb4", 283.97, 12.056, 4.0, K}, {"A4", 308.76, 16.503, 4.0, F},
                  {"G#4", 330.62, 13.239, 4.0, K}, {"G4", 361.97, 16.845, 4.0, F}, {"F#4", 379.12, 15.923, 4.0, F},
                  {"F4", 411.39, 15.621, 4.0, F}, {"E4", 445.54, 22.207, 4.0, F}, {"D#4", 475.02, 17.990, 4.0, K},
                  {"D4", 506.07, 21.086, 4.0, F}, {"C#4", 544.01, 19.423, 4.0, K}, {"C4", 589.45, 24.988, 4.0, F},
                  {"B3", 627.75, 24.198, 4.0, F}},
                 56);
    return w;
}

Woodwind altoSaxophone()
{
    Woodwind w;
    w.name = "alto saxophone";
    w.bore.origin = "cone after Petersen et al. 2020, holes from the pitch (RO10 a)";
    w.bore.inputVolumeM3 = w.playedVolumeM3 = kAltoReedVolumeM3;
    w.reed = {false, 0.85e-4, 0.0115};  // area and width assumed
    w.coneTipM = 0.30;
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    addSaxophone(w,
                 {{0.00, 11.284}, {68.00, 11.284}, {68.00, 12.500}, {968.87, 62.949}, {1003.87, 66.909},
                  {1051.87, 71.597}, {1065.87, 80.617}, {1078.87, 123.617}},
                 {{"R1", 117.82, 2.000, 6.0, R}, {"R2", 272.38, 2.000, 6.0, R}, {"p2", 274.39, 12.751, 4.0, K},
                  {"p3", 293.62, 13.322, 4.0, K}, {"p4", 314.33, 13.936, 4.0, K}, {"C#5", 329.17, 8.155, 4.0, F},
                  {"p5", 349.08, 14.967, 4.0, K}, {"C5", 371.71, 18.480, 4.0, F}, {"B4", 403.46, 15.141, 4.0, F},
                  {"bis", 435.20, 16.803, 4.0, F}, {"Bb4", 437.83, 16.837, 4.0, K}, {"A4", 475.72, 23.059, 4.0, F},
                  {"G#4", 508.78, 18.498, 4.0, K}, {"G4", 555.14, 23.497, 4.0, F}, {"F#4", 583.86, 22.294, 4.0, F},
                  {"F4", 631.76, 21.840, 4.0, F}, {"E4", 683.69, 31.053, 4.0, F}, {"D#4", 728.39, 25.155, 4.0, K},
                  {"D4", 776.77, 29.524, 4.0, F}, {"C#4", 833.81, 27.181, 4.0, K}, {"C4", 901.77, 34.933, 4.0, F},
                  {"B3", 960.20, 33.839, 4.0, F}},
                 49);
    return w;
}

Woodwind tenorSaxophone()
{
    Woodwind w;
    w.name = "tenor saxophone";
    w.bore.origin = "cone after Chen et al. 2009, bell and hole sizes after Jensch & Grothe 2021, places from the pitch (RO10 a)";
    w.bore.inputVolumeM3 = w.playedVolumeM3 = kTenorReedVolumeM3;
    w.reed = {false, 1.0e-4, 0.015};
    w.coneTipM = 0.30;
    w.coneFactor = 1.4;
    constexpr HoleKind F = HoleKind::Finger, K = HoleKind::ClosedKey, R = HoleKind::Register;
    addSaxophone(w,
                 {{0.00, 11.642}, {62.00, 11.642}, {62.00, 12.600}, {700.00, 46.465}, {1345.04, 82.460},
                  {1395.04, 88.660}, {1460.04, 96.860}, {1478.04, 109.860}, {1497.04, 151.860}},
                 {{"R1", 167.25, 2.000, 6.0, R}, {"p2", 381.55, 15.668, 4.0, K}, {"R2", 391.25, 2.000, 6.0, R},
                  {"p3", 409.03, 16.441, 4.0, K}, {"p4", 438.46, 17.269, 4.0, K}, {"C#5", 473.17, 10.350, 4.0, F},
                  {"p5", 473.25, 18.248, 4.0, K}, {"C5", 530.14, 23.454, 4.0, F}, {"B4", 571.79, 19.193, 4.0, F},
                  {"bis", 617.79, 21.396, 4.0, F}, {"Bb4", 618.49, 21.364, 4.0, K}, {"A4", 669.71, 29.276, 4.0, F},
                  {"G#4", 714.50, 23.517, 4.0, K}, {"G4", 776.55, 29.969, 4.0, F}, {"F#4", 817.92, 28.574, 4.0, F},
                  {"F4", 882.74, 28.080, 4.0, F}, {"E4", 954.11, 40.086, 4.0, F}, {"D#4", 1015.76, 32.579, 4.0, K},
                  {"D4", 1083.42, 38.389, 4.0, F}, {"C#4", 1161.47, 35.440, 4.0, K}, {"C4", 1254.33, 45.679, 4.0, F},
                  {"B3", 1335.09, 44.371, 4.0, F}},
                 44);
    return w;
}

}  // namespace lumi::core_models::woodwind
