/**
 * @file Bores.cpp
 * @brief Class 8: the surveyed bores, holes and fingerings (sources in the header of `Bores.hpp`)
 */
#include "InstrumentModels/woodwind/Bores.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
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
    return w;
}

Woodwind oboe()
{
    Woodwind w;
    w.name = "oboe";
    w.bore.origin = "Moennich 1055, Nederveen & de Bruijn 1967 Tab. III and Fig. 1";
    w.bore.end = Termination::Unflanged;
    w.bore.inputVolumeM3 = kOboeReedVolumeM3;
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
    constexpr HoleKind F = HoleKind::Finger;
    addHoles(w, {{"f", kCrook + 247, 5.5, 22.4, F},
                 {"e", kCrook + 308, 7.9, 27.4, F},
                 {"d", kCrook + 353, 6.2, 31.2, F},
                 {"c", kBoot + 53, 7.0, 21.4, F},
                 {"B", kBoot + 113, 7.0, 22.8, F},
                 {"A", kBoot + 275, 9.8, 28.2, F},
                 {"G", kTop - 306, 10.2, 19.5, F},
                 {"F", kTop - 115, 9.9, 23.0, F},
                 {"E", kLong + 50, 15.4, 7.0, F},
                 {"D", kLong + 263, 17.6, 7.0, F},
                 {"C", kLong + 547, 15.0, 6.1, F}});
    // the bore is folded at the turn: places outside count along the body, upwards from the turn
    constexpr double kBase = 10.0;
    const auto place = [&](double x) { return kBase - std::abs(x - kTurn * kMm); };
    for (ToneHole& h : w.bore.holes) h.placeM = place(h.positionM);
    w.bore.endPlaceM = place(length(w.bore));

    constexpr int kKeys[] = {53, 52, 50, 48, 47, 45, 43, 41, 40, 38, 36, 34};  // F3 with all holes open … B♭1 closed
    for (int first = 11; first >= 0; --first)
    {
        Names names;
        for (int i = first; i < 11; ++i) names.push_back(w.holeNames[static_cast<std::size_t>(i)].c_str());
        addFingering(w, kKeys[first], 1, names);
    }
    return w;
}

}  // namespace lumi::core_models::woodwind
