/**
 * @file HammerString.cpp
 * @brief InstrumentModels, core `hammerString`: curves, limits and defaults of the hammer string (until S175
 *        `src/loop/HammerString.cpp` of the app; the numbers verbatim, plus evidence level and origin per curve)
 */
#include "InstrumentModels/hammer/HammerString.hpp"

#include "InstrumentCore/Strike.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace lumi::core_models::hammer
{

namespace
{

/// The keys of the default: A0, A1, … A7 and C8.
constexpr int kDefaultKeys[] = {21, 33, 45, 57, 69, 81, 93, 105, 108};

/// The keys of the hammer default: every six keys and C8 — Q0 in RT-0425 is quadratic in the key in ln; with
/// the A keys alone the curve in between would be off by up to 4 %.
constexpr int kHammerKeys[] = {21, 27, 33, 39, 45, 51, 57, 63, 69, 75, 81, 87, 93, 99, 105, 108};

template <class Formula, std::size_t N>
Curve curveFrom(const int (&keys)[N], Formula formula, EvidenceLevel evidenceLevel, std::string origin)
{
    Curve curve;
    for (const int key : keys) curve.points.push_back(NoteValue{key, formula(key)});
    curve.evidenceLevel = evidenceLevel;
    curve.origin = std::move(origin);
    return curve;
}

constexpr std::string_view kSalamander = "measured at Salamander (Yamaha C5) through the model, 31d-4";

HammerString buildFamily()
{
    HammerString s;
    // B: in the bass up to E2 measured on Salamander (Yamaha C5), set through the model (31d-4, S2 a);
    // above that Rigaud eq. 5 at the keys of the default (UF5 a: B in the treble stays with Rigaud). The evidence level is
    // the weaker of the two (source), the origin names the ranges.
    s.inharmonicity = curveFromPoints({{21, 2.177e-4}, {24, 1.593e-4}, {27, 1.278e-4}, {30, 8.824e-5}, {33, 8.795e-5},
                                         {36, 8.776e-5}, {39, 7.436e-5}},
                                        EvidenceLevel::Source,
                                        "to E2 measured at Salamander through the model (31d-4, S2 a); above Rigaud, "
                                        "David & Daudet 2011, eq. 5");
    for (const int m : kDefaultKeys)
        if (m > 40) s.inharmonicity.points.push_back(NoteValue{m, rigaudB(m, kRigaudBassSlope, kRigaudBassIntercept)});
    // sourced (HU3-1 c, S159; before that HT2 a after RT-0425 eqs. 2–4): the hammer after Stulov & Kartofelev 2009 eq. 9
    // (key n = MIDI − 20) — Stulov matches the brightness per strength on Salamander, RT-0425 hardly does (finding S159);
    // ε and Q0 since HS-3 a (S187) after Kartofelev & Stulov 2014 (finding hammer-saite/…_S186_befund_leiser_anschlag §5–7)
    const std::string stulov = "Stulov & Kartofelev 2009, eq. 9 (HU3-1 c)";
    const std::string kartofelev = "Kartofelev & Stulov 2014, eq. 5 and 7: Q0 = F0 (1 - eps) (HS-3 a)";
    s.hammerMassG = curveFrom(kHammerKeys, [](int m) { return stulovHammerMassG(m - 20); }, EvidenceLevel::Source, stulov);
    s.hammerExponent = curveFrom(kHammerKeys, [](int m) { return stulovHammerExponent(m - 20); }, EvidenceLevel::Source, stulov);
    s.hammerStiffness = curveFrom(kHammerKeys, [](int m) { return stulovHammerStiffness(m - 20); }, EvidenceLevel::Source, kartofelev);
    s.hammerHysteresis = curveFrom(kHammerKeys, [](int m) { return stulovHammerHysteresis(m - 20); }, EvidenceLevel::Source, kartofelev);
    s.hammerRelaxationUs =
        curveFrom(kHammerKeys, [](int m) { return stulovHammerRelaxationUs(m - 20); }, EvidenceLevel::Source, stulov);
    // sourced (HT1 a): RT-0425 appendix A, C1 … B7 — µ = ρπd²/4, f_l0/f0 = √(EA/T0) with E = 2.02·10¹¹ Pa; the keys
    // chosen so that the curve hits every key of the table within 2 % (E2 | F2: the jump at the bass bridge)
    const std::string rt = "Chabassier & Durufle, INRIA RT-0425 (2012), appendix A (HT1 a)";
    s.stringLengthM = curveFromPoints({{24, 2.007}, {31, 1.842}, {37, 1.548}, {39, 1.442}, {40, 1.378}, {41, 1.837},
                                       {42, 1.757}, {45, 1.482}, {52, 1.013}, {74, 0.308}, {107, 0.052}},
                                      EvidenceLevel::Source, rt);
    s.stringMassGm = curveFromPoints({{24, 99.41}, {28, 66.53}, {33, 31.57}, {35, 23.63}, {39, 15.32}, {40, 14.30},
                                       {41, 7.729}, {54, 6.733}, {70, 5.459}, {82, 4.972}, {94, 4.392}, {107, 3.404}},
                                      EvidenceLevel::Source, rt);
    s.longitudinalRatio =
        curveFromPoints({{24, 14.21}, {40, 13.71}, {41, 15.74}, {55, 14.98}, {81, 13.59}, {107, 12.20}}, EvidenceLevel::Source, rt);
    // measured on Salamander (Yamaha C5) at the phantom partials in the bass up to A2, above that the last value
    // (31d-4, S2 a; MIDI 33 at the limit 10°) — the continuation is not measured, so it is open
    s.bridgeAngleDegrees = curveFromPoints({{21, 1.02}, {24, 0.6763}, {27, 0.6648}, {30, 0.9756}, {33, 10.0}, {36, 1.263},
                                        {39, 2.0}, {42, 3.532}, {45, 4.432}, {108, 4.432}},
                                       EvidenceLevel::Open,
                                       "to A2 measured at Salamander at the phantom partials (31d-4, S2 a); above the last "
                                       "value held (open)");
    // x_H/L lies there between 0.113 and 0.127, almost everywhere at 0.120
    s.strikePosition = curveFromPoints({{21, 0.12}, {108, 0.12}}, EvidenceLevel::Source,
                                       "RT-0425 appendix A: x_H/L between 0.113 and 0.127, nearly everywhere 0.120");
    // measured on Salamander (Yamaha C5): T60 at f1 from the least-squares fit over the partials, set through the
    // model (31d-4, S1 a, S2 a, S3 a; three passes, 18 rounds); 105 without a match, noted
    s.decayS = curveFromPoints({{21, 15.99}, {24, 13.71}, {27, 18.04}, {30, 18.77}, {33, 11.99}, {36, 14.86}, {39, 12.02},
                                  {42, 7.494}, {45, 8.793}, {48, 5.843}, {51, 4.726}, {54, 3.92}, {57, 3.77}, {60, 5.294},
                                  {63, 2.053}, {66, 3.761}, {69, 3.713}, {72, 2.06}, {75, 7.973}, {78, 2.934}, {81, 1.621},
                                  {84, 1.075}, {87, 11.47}, {90, 4.109}, {93, 2.199}, {96, 0.5089}, {99, 1.507}, {102, 1.837}},
                                 EvidenceLevel::Measured, std::string(kSalamander));
    // provisionally three times Decay (HT3 a) — the model shows no second stage as Salamander does (S3 a)
    s.decayLateS = curveFromPoints({{21, 47.96}, {24, 41.14}, {27, 54.11}, {30, 56.32}, {33, 35.98}, {36, 44.57},
                                       {39, 36.07}, {42, 22.48}, {45, 26.38}, {48, 17.53}, {51, 14.18}, {54, 11.76},
                                       {57, 11.31}, {60, 15.88}, {63, 6.16}, {66, 11.28}, {69, 11.14}, {72, 6.181},
                                       {75, 23.92}, {78, 8.801}, {81, 4.862}, {84, 3.225}, {87, 34.4}, {90, 12.33},
                                       {93, 6.596}, {96, 1.527}, {99, 4.522}, {102, 5.512}},
                                      EvidenceLevel::Open, "provisional: three times Decay (HT3 a)");
    // measured on Salamander (Yamaha C5) from the same least-squares fit, through the model (31d-4); 96 and 105 noted
    s.decayHigh = curveFromPoints({{21, 0.9791}, {24, 0.9888}, {27, 0.9689}, {30, 0.9549}, {33, 0.9718}, {36, 0.9409},
                                     {39, 0.9154}, {42, 0.9577}, {45, 0.9504}, {48, 0.9342}, {51, 0.8951}, {54, 0.7855},
                                     {57, 0.8781}, {60, 0.6443}, {63, 0.904}, {66, 0.6689}, {69, 0.4688}, {72, 0.524},
                                     {75, 0.1524}, {78, 0.2841}, {81, 0.3365}, {84, 0.3355}, {87, 0.01508}, {90, 0.03498},
                                     {93, 0.02882}, {99, 0.02764}, {102, 0.01849}},
                                    EvidenceLevel::Measured, std::string(kSalamander));
    s.course = curveFromPoints({{21, 1.0}, {30, 1.0}, {31, 2.0}, {48, 2.0}, {49, 3.0}, {108, 3.0}}, EvidenceLevel::Open,
                             "default of the grand piano (one string to F#1, two to C3, then three)");
    // measured on Salamander (Yamaha C5) at the beating of partials 1–3, through the model, only with
    // at least two strings (31d-4, S3 a); 84, 87, 93, 96, 105 noted — there the model does not beat
    s.detuneCent = curveFromPoints({{33, 3.014}, {36, 1.926}, {39, 0.9654}, {42, 4.268}, {45, 3.919}, {48, 2.254},
                                         {51, 1.228}, {54, 2.851}, {57, 1.084}, {60, 0.8048}, {63, 0.8484}, {66, 1.394},
                                         {69, 1.422}, {72, 1.789}, {75, 0.858}, {78, 5.052}, {81, 3.76}, {90, 1.635},
                                         {99, 0.5929}, {102, 1.479}},
                                        EvidenceLevel::Measured, std::string(kSalamander));
    s.damperS = curveFromPoints({{21, 0.8}, {90, 0.2}}, EvidenceLevel::Open, "provisional (31a)");
    // provisionally without a second plane (31d-7 A): the tone computes as before until 31d-7 B sets γ and δ from
    // Salamander (P4 a); h stays 0 until UF8 b (P3 a, P3-1 a)
    s.polarizationAngleDegrees = curveFromPoints({{21, 0.0}, {108, 0.0}}, EvidenceLevel::Open, "provisional: no second plane (31d-7 A)");
    s.polarizationCent = curveFromPoints({{21, 0.0}, {108, 0.0}}, EvidenceLevel::Open, "provisional: no second plane (31d-7 A)");
    s.horizontalRatio = curveFromPoints({{21, 0.0}, {108, 0.0}}, EvidenceLevel::Open, "provisional: 0 until UF8 b (P3-1 a)");
    // provisionally an equal impulse (US4 a): the tone computes as before until 31d-7 B sets the impulse (US1 a)
    s.impulseSoft = curveFromPoints({{21, 0.0}, {108, 0.0}}, EvidenceLevel::Open, "provisional: even strike (US4 a)");
    s.impulseLoud = curveFromPoints({{21, 0.0}, {108, 0.0}}, EvidenceLevel::Open, "provisional: even strike (US4 a)");
    // WZ1 a (S177): the keys of the sources per curve (register `asset/loop/instrument_quellen.json`); `lumiviz` = our
    // own default or assumption without an external source
    const std::vector<std::string> salamander{"salamander"}, rtQ{"rt0425"}, stulovQ{"stulov2009"}, own{"lumiviz"};
    s.inharmonicity.sources = {"salamander", "rigaud2011"};
    for (Curve* k : {&s.hammerMassG, &s.hammerExponent, &s.hammerRelaxationUs}) k->sources = stulovQ;
    for (Curve* k : {&s.hammerStiffness, &s.hammerHysteresis}) k->sources = {"kartofelev2014"};
    for (Curve* k : {&s.stringLengthM, &s.stringMassGm, &s.longitudinalRatio, &s.strikePosition}) k->sources = rtQ;
    s.bridgeAngleDegrees.sources = {"salamander", "lumiviz"};
    for (Curve* k : {&s.decayS, &s.decayHigh, &s.detuneCent}) k->sources = salamander;
    for (Curve* k : {&s.decayLateS, &s.course, &s.damperS, &s.polarizationAngleDegrees, &s.polarizationCent, &s.horizontalRatio,
                     &s.impulseSoft, &s.impulseLoud})
        k->sources = own;
    return s;
}

/// The curves the search 31i-1 sets (S307, on the strung soundboard, all 30 keys of Salamander at once per key).
constexpr std::string_view kSearchFrom51 =
    "measured at Salamander (Yamaha C5) through the model: below MIDI 51 31d-4, from there on the search 31i-1 (FW1-1 a)";
constexpr std::string_view kSearchLate =
    "from MIDI 51 on the search 31i-1 at Salamander (FW1-1 a); below provisional, three times Decay (HT3 a)";
constexpr std::string_view kSearchPlane =
    "from MIDI 51 on the search 31i-1 at Salamander (FW1-1 a); below provisional, no second plane (31d-7 A)";
constexpr std::string_view kSearchImpulse =
    "from MIDI 51 on the search 31i-1 at Salamander (FW1-1 a); below provisional, even strike (US4 a)";

/// The grand piano (31i-6, S310): from MIDI 51 on the nine curves of the search, below it those of 31d-4 — in the bass
/// the search makes the loudness jump from key to key (largest jump 7.3 LU at 48; with the border at 51 5.3 LU).
HammerString buildGrandPiano()
{
    HammerString s = familyHammerString();
    s.decayS = curveFromPoints(
        {{21, 15.99}, {24, 13.71}, {27, 18.04}, {30, 18.77}, {33, 11.99}, {36, 14.86}, {39, 12.02}, {42, 7.494},
         {45, 8.793}, {48, 5.843}, {51, 5.739}, {54, 6.309}, {57, 11.31}, {60, 3.162}, {63, 2.95}, {66, 3.877},
         {69, 2.861}, {72, 1.559}, {75, 3.08}, {78, 1.431}, {81, 1.921}, {84, 3.098}, {87, 3.936}, {90, 1.375},
         {93, 4.556}, {96, 1.025}, {99, 1.078}, {102, 1.691}, {105, 0.6123}, {108, 2.413}},
        EvidenceLevel::Measured, std::string(kSearchFrom51));
    s.decayLateS = curveFromPoints(
        {{21, 47.96}, {24, 41.14}, {27, 54.11}, {30, 56.32}, {33, 35.98}, {36, 44.57}, {39, 36.07}, {42, 22.48},
         {45, 26.38}, {48, 17.53}, {51, 20.26}, {54, 32.84}, {57, 17.22}, {60, 35.79}, {63, 18.48}, {66, 31.69},
         {69, 33.42}, {72, 18.54}, {75, 15.49}, {78, 15.88}, {81, 13.17}, {84, 3.098}, {87, 11.47}, {90, 6.235},
         {93, 4.556}, {96, 2.832}, {99, 4.645}, {102, 3.156}, {105, 1.837}, {108, 2.413}},
        EvidenceLevel::Open, std::string(kSearchLate));
    s.decayHigh = curveFromPoints(
        {{21, 0.9791}, {24, 0.9888}, {27, 0.9689}, {30, 0.9549}, {33, 0.9718}, {36, 0.9409}, {39, 0.9154},
         {42, 0.9577}, {45, 0.9504}, {48, 0.9342}, {51, 0.8736}, {54, 0.9527}, {57, 0.454}, {60, 0.9155},
         {63, 0.888}, {66, 0.3459}, {69, 0.4786}, {72, 0.188}, {75, 0.1182}, {78, 0.2638}, {81, 0.147},
         {84, 0.4638}, {87, 0.04956}, {90, 0.04144}, {93, 0.02745}, {96, 0.06758}, {99, 0.03627}, {102, 0.02289},
         {105, 0.09108}, {108, 0.07649}},
        EvidenceLevel::Measured, std::string(kSearchFrom51));
    s.detuneCent = curveFromPoints(
        {{33, 3.014}, {36, 1.926}, {39, 0.9654}, {42, 4.268}, {45, 3.919}, {48, 2.254}, {51, 1.568},
         {54, 0.1407}, {57, 1.828}, {60, 1.293}, {63, 1.146}, {66, 0.9333}, {69, 1.369}, {72, 1.896},
         {75, 0.4492}, {78, 0.5074}, {81, 0.5516}, {84, 1.695}, {87, 0.8494}, {90, 0.9374}, {93, 2.458},
         {96, 3.243}, {99, 0.6804}, {102, 0.8176}, {105, 1.092}, {108, 0.817}},
        EvidenceLevel::Measured, std::string(kSearchFrom51));
    s.polarizationAngleDegrees = curveFromPoints(
        {{21, 0.0}, {48, 0.0}, {51, 26.35}, {54, 0.0}, {57, 45.0}, {60, 45.0}, {63, 43.06}, {66, 27.89},
         {69, 32.88}, {72, 13.5}, {75, 36.02}, {78, 24.67}, {81, 0.0}, {84, 22.43}, {87, 30.67}, {90, 42.06},
         {93, 33.33}, {96, 27.86}, {99, 42.0}, {102, 0.0}, {105, 0.0}, {108, 30.0}},
        EvidenceLevel::Open, std::string(kSearchPlane));
    s.polarizationCent = curveFromPoints(
        {{21, 0.0}, {48, 0.0}, {51, 1.509}, {54, 0.2581}, {57, 0.0118}, {60, 0.137}, {63, 1.071}, {66, 0.9782},
         {69, 1.418}, {72, 1.639}, {75, 0.3444}, {78, 0.7127}, {81, 0.6239}, {84, 1.517}, {87, 1.28},
         {90, 1.151}, {93, 2.695}, {96, 2.886}, {99, 0.7202}, {102, 0.8518}, {105, 1.908}, {108, 0.3106}},
        EvidenceLevel::Open, std::string(kSearchPlane));
    s.horizontalRatio = curveFromPoints(
        {{21, 0.0}, {48, 0.0}, {51, 0.0}, {54, 1.0}, {57, 0.0}, {60, 0.0007527}, {63, 0.0}, {66, 0.06513},
         {69, 0.02822}, {72, 0.0}, {75, 0.0}, {78, 0.0}, {81, 1.0}, {84, 0.0}, {87, 0.5362}, {90, 0.0},
         {93, 0.4557}, {96, 0.9997}, {99, 0.3285}, {102, 0.0}, {105, 0.0}, {108, 0.0}},
        EvidenceLevel::Open, std::string(kSearchPlane));
    s.impulseSoft = curveFromPoints(
        {{21, 0.0}, {48, 0.0}, {51, 0.5397}, {54, 0.05842}, {57, 0.985}, {60, 0.2443}, {63, 1.0}, {66, 0.6971},
         {69, 0.9233}, {72, 0.7842}, {75, 0.2183}, {78, 0.5171}, {81, 0.0}, {84, 0.1878}, {87, 0.1452},
         {90, 0.5388}, {93, 0.632}, {96, 0.5238}, {99, 0.3524}, {102, 0.339}, {105, 1.0}, {108, 0.0}},
        EvidenceLevel::Open, std::string(kSearchImpulse));
    s.impulseLoud = curveFromPoints(
        {{21, 0.0}, {48, 0.0}, {51, 0.8773}, {54, 0.6542}, {57, 1.0}, {60, 0.658}, {63, 1.0}, {66, 0.5338},
         {69, 0.999}, {72, 0.004286}, {75, 0.9855}, {78, 0.0}, {81, 0.6392}, {84, 0.6743}, {87, 0.2449},
         {90, 0.8333}, {93, 0.1065}, {96, 0.1086}, {99, 0.3387}, {102, 1.0}, {105, 1.0}, {108, 0.7798}},
        EvidenceLevel::Open, std::string(kSearchImpulse));
    // set again for these curves on the strung soundboard (31i-6): the phantoms hit within 3 dB at 8 of 9 keys, at MIDI 33
    // they stay 14 dB too weak even at the limit
    s.bridgeAngleDegrees = curveFromPoints({{21, 1.272}, {24, 0.6763}, {27, 0.6648}, {30, 1.325}, {33, 10.0}, {36, 1.011},
                                            {39, 2.0}, {42, 4.591}, {45, 8.431}, {48, 4.432}, {108, 4.432}},
                                           EvidenceLevel::Open,
                                           "to A2 measured at Salamander at the phantom partials (31i-6); above the value "
                                           "of 31d-4 held (open)");
    s.bridgeAngleDegrees.sources = {"salamander", "lumiviz"};
    s.damperS = curveFromPoints({{21, 0.8}, {43, 0.6}, {55, 0.38}, {90, 0.2}}, EvidenceLevel::Open,
                                "G2 and G3 measured at a Steinway C (Lehtonen, Askenfelt & Valimaki 2009, fig. 3); the ends "
                                "estimated (FW2 a)");
    for (Curve* k : {&s.decayLateS, &s.polarizationAngleDegrees, &s.polarizationCent, &s.horizontalRatio, &s.impulseSoft,
                     &s.impulseLoud})
        k->sources = {"salamander", "lumiviz"};
    for (Curve* k : {&s.decayS, &s.decayHigh, &s.detuneCent}) k->sources = {"salamander"};
    s.damperS.sources = {"lehtonen2009", "lumiviz"};
    return s;
}

}  // namespace

const std::vector<CurveSpec>& curveSpecs()
{
    using L = Scale;
    static const std::vector<CurveSpec> specs = {
        {&HammerString::inharmonicity, "inharmonicity", "Inharmonicity B", "String", "", L::Logarithmic, 1e-6, 0.1},
        {&HammerString::stringLengthM, "stringLength", "String length", "String", "m", L::Logarithmic, 0.02, 8.0},
        {&HammerString::stringMassGm, "stringMass", "String mass", "String", "g/m", L::Logarithmic, 0.5, 500.0},
        {&HammerString::longitudinalRatio, "longitudinalRatio", "Longitudinal ratio", "String", "", L::Linear, 5.0, 40.0},
        {&HammerString::course, "strings", "Strings", "Choir", "", L::Linear, static_cast<double>(kCourseMin), static_cast<double>(kCourseMax)},
        {&HammerString::detuneCent, "detune", "Detune", "Choir", "cent", L::Linear, 0.0, 20.0},
        {&HammerString::polarizationAngleDegrees, "polarizationAngle", "Polarization angle", "Choir", "deg", L::Linear, 0.0, 90.0},
        {&HammerString::polarizationCent, "polarizationDetune", "Polarization detune", "Choir", "cent", L::Linear, 0.0, 20.0},
        {&HammerString::horizontalRatio, "horizontalRatio", "Horizontal ratio", "Choir", "", L::Linear, 0.0, 1.0},
        {&HammerString::decayS, "decay", "Decay", "Decay", "s", L::Logarithmic, 0.05, 120.0},
        {&HammerString::decayLateS, "lateDecay", "Late decay", "Decay", "s", L::Logarithmic, 0.05, 120.0},
        {&HammerString::decayHigh, "highDecay", "High decay", "Decay", "", L::Logarithmic, 0.001, 1.0},
        {&HammerString::bridgeAngleDegrees, "bridgeAngle", "Bridge angle", "Decay", "deg", L::Linear, 0.0, 10.0},
        {&HammerString::hammerMassG, "hammerMass", "Hammer mass", "Hammer", "g", L::Linear, 1.0, 30.0},
        {&HammerString::hammerStiffness, "hammerStiffness", "Hammer stiffness Q0", "Hammer", "N/mm^p", L::Logarithmic, 1.0, 1e6},
        {&HammerString::hammerExponent, "hammerExponent", "Hammer exponent p", "Hammer", "", L::Linear, 1.0, 6.0},
        {&HammerString::hammerHysteresis, "hammerHysteresis", "Hammer hysteresis", "Hammer", "", L::Linear, 0.0, 0.999},
        {&HammerString::hammerRelaxationUs, "hammerRelaxation", "Hammer relaxation", "Hammer", "us", L::Logarithmic, 0.01, 1000.0},
        {&HammerString::strikePosition, "strikePosition", "Strike position", "Hammer", "", L::Linear, 0.02, 0.5},
        {&HammerString::impulseSoft, "strikeUnevennessSoft", "Strike unevenness, soft", "Hammer", "", L::Linear, 0.0, 1.0},
        {&HammerString::impulseLoud, "strikeUnevennessLoud", "Strike unevenness, loud", "Hammer", "", L::Linear, 0.0, 1.0},
        {&HammerString::damperS, "damper", "Damper", "Damper", "s", L::Logarithmic, 0.01, 10.0},
    };
    return specs;
}

int courseAt(const HammerString& string, int key)
{
    const double value = valueAtNote(string.course, key, Scale::Linear);
    return std::clamp(static_cast<int>(std::lround(value)), kCourseMin, kCourseMax);
}

const HammerString& defaultHammerString()
{
    static const HammerString defaultValue = buildGrandPiano();
    return defaultValue;
}

const HammerString& familyHammerString()
{
    static const HammerString family = buildFamily();
    return family;
}

void sanitizeHammerString(HammerString& string)
{
    const HammerString& v = defaultHammerString();
    for (const CurveSpec& a : curveSpecs()) sanitizeCurve(string.*a.field, a.from, a.to, v.*a.field, kKeyMin, kKeyMax);
}

double rtHammerMassG(int i)
{
    return (-6.2348e-5 * i + 0.0112) * 1000.0;
}

double rtHammerExponent(int i)
{
    return 2.4295e-4 * i * i - 0.007703 * i + 2.337;
}

double rtHammerStiffnessNm(int i)
{
    return std::pow(10.0, 5.3097e-2 * i + 7.6425);
}

double rtHammerStiffness(int i)
{
    // K_H·u^p with u in m = K_H·10⁻³ᵖ·u^p with u in mm
    return rtHammerStiffnessNm(i) * std::pow(10.0, -3.0 * rtHammerExponent(i));
}

double stulovHammerMassG(int n)
{
    return 11.074 - 0.074 * n + 1e-4 * n * n;
}

double stulovHammerExponent(int n)
{
    return 3.7 + 0.015 * n;
}

double stulovHammerStiffness(int n)
{
    // HS-3 a (S187): Q0 = F0·(1 − ε), F0 = 15 500·e^(0.059 N) N/mm^p (Kartofelev & Stulov 2014, eq. 7) — F0 is the
    // instantaneous stiffness, the core computes with the static Q0 (`HammerTone.cpp`: F0 = q0/(1 − ε))
    return 15500.0 * std::exp(0.059 * n) * (1.0 - stulovHammerHysteresis(n));
}

double stulovHammerHysteresis(int n)
{
    // HS-3 a (S187): γ = 0.9894 + 0.000088 N, 0.9895 ≤ γ ≤ 0.9972 (Kartofelev & Stulov 2014, eq. 5; dissertation
    // Kartofelev p. 73, read from the image S186) — the n² in the 2009 print is the misprint; HU3-1 c computed
    // 0.9894 − 8.8·10⁻⁵ n² (without evidence, C8: 0.31 instead of 0.997)
    return 0.9894 + 8.8e-5 * n;
}

double stulovHammerRelaxationUs(int n)
{
    return 2.72 - 0.02 * n + 9e-5 * n * n;
}

double rigaudB(int m, double sB, double yB)
{
    constexpr double kSt = 9.26e-2;
    constexpr double kYt = -13.64;
    return std::exp(sB * m + yB) + std::exp(kSt * m + kYt);
}

double hammerTempo(int velocityLevel)
{
    return kHammerTempoMax * velocityFactor(velocityLevel);
}

}  // namespace lumi::core_models::hammer
