/**
 * @file Defaults.cpp
 * @brief InstrumentModels, core `hammerString`: upright, honky-tonk and CP-70 as defaults on the hammer string
 *        (Instrumente_IC_Konzept.md 34i-1, KL2 a)
 *
 * Taken over from IC `rechnung/klassen/01_hammer_saite/VorgabenRest.cpp` (`bb7e6d6`), values and calculations
 * verbatim (`Tastenkurve` → `Curve`, `KurvenSkala` → `Scale`, `ic::` → `lumi::core`). Changed: the keyboard
 * (`tastaturUpright`, `tastaturCp70`) is not here — the slots of the pedals and `bassSustainBelow` are in the block
 * `keyboard` of the file, the pedal values in the table (FU2 a), the key range in the table (KL4 a); new are the
 * sources per curve (WZ1 a): a curve taken over from the grand piano keeps its sources (its numbers come from there), a
 * newly computed one names what it is computed from.
 *
 * All three are **unmeasured** (K18 and VCSL are available locally; CP-70 without a free recording, IC F-6 b: build from
 * literature and model, readjust when data arrives). What the grand piano has from *Salamander* (decay, detune, angle)
 * stays as the default and carries "vom Fluegel uebernommen" in `origin` — it gets set from K18 (IC M1–M6).
 */
#include "InstrumentModels/hammer/HammerString.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace lumi::core_models::hammer
{

namespace
{

/// Yamaha U1: the longest bass string 46.8″ = 1.189 m (IC report `recherche/…_upright_honkytonk_cimbalom.md`, report
/// only).
constexpr double kUprightBassM = 46.8 * 0.0254;

void mark(Curve& k, EvidenceLevel b, const std::string& h)
{
    k.evidenceLevel = b;
    k.origin = h;
}

void fromGrandPiano(HammerString& s)
{
    const std::string h = "vom Fluegel uebernommen (Vorbild: an Salamander gemessen bzw. RT-0425/Stulov) — offen fuer dieses "
                          "Instrument, zu setzen an seiner Aufnahme";
    for (Curve* k : {&s.inharmonicity, &s.decayS, &s.decayLateS, &s.decayHigh, &s.course, &s.detuneCent,
                     &s.hammerMassG, &s.hammerStiffness, &s.hammerExponent, &s.hammerHysteresis, &s.hammerRelaxationUs,
                     &s.strikePosition, &s.damperS, &s.stringLengthM, &s.stringMassGm, &s.longitudinalRatio,
                     &s.bridgeAngleDegrees, &s.polarizationAngleDegrees, &s.polarizationCent, &s.horizontalRatio,
                     &s.impulseSoft, &s.impulseLoud})
        mark(*k, EvidenceLevel::Open, h);
}

/// A curve anew at every key from a formula (all keys as sample points so that the interpolation is exact).
template <class F>
Curve atEveryKey(F formula)
{
    Curve k;
    for (int t = kKeyMin; t <= kKeyMax; ++t) k.points.push_back({t, formula(t)});
    return k;
}

/// The sources of a curve that is computed from others: their sources and the new ones, without duplicates.
std::vector<std::string> merged(std::vector<std::string> a, std::initializer_list<const char*> added)
{
    for (const char* q : added)
        if (std::find(a.begin(), a.end(), q) == a.end()) a.emplace_back(q);
    return a;
}

}  // namespace

HammerString buildDefaultUpright()
{
    HammerString s = defaultHammerString();
    fromGrandPiano(s);
    const HammerString& f = defaultHammerString();
    // the length: truncated to the bass string of the U1; at equal tension T = 4L²f0²µ, µ becomes ∝ 1/L², B ∝ 1/L²
    const auto length = [&](int t) { return std::min(valueAtNote(f.stringLengthM, t, Scale::Logarithmic), kUprightBassM); };
    const auto factor = [&](int t) {
        const double lf = valueAtNote(f.stringLengthM, t, Scale::Logarithmic);
        return std::pow(lf / length(t), 2.0);
    };
    s.stringLengthM = atEveryKey(length);
    mark(s.stringLengthM, EvidenceLevel::Open,
             "Fluegel (RT-0425) gekappt auf 1,189 m (Yamaha U1 46,8″, nur Bericht) — keine Mensur eines Upright frei (F-7 a: "
             "aus Basslaenge und gemessenem B an K18 zurueckrechnen, lokal)");
    s.stringLengthM.sources = merged(f.stringLengthM.sources, {"yamaha-u1"});
    s.stringMassGm = atEveryKey([&](int t) { return std::clamp(valueAtNote(f.stringMassGm, t, Scale::Logarithmic) * factor(t), 0.5, 500.0); });
    mark(s.stringMassGm, EvidenceLevel::Calculation, "gleiche Spannung wie der Fluegel bei kuerzerer Saite: µ·(L_F/L_U)² (Rechnung, offen bis K18)");
    s.stringMassGm.sources = merged(f.stringMassGm.sources, {"yamaha-u1"});
    s.inharmonicity = atEveryKey([&](int t) { return std::clamp(valueAtNote(f.inharmonicity, t, Scale::Logarithmic) * factor(t), 1e-6, 0.1); });
    mark(s.inharmonicity, EvidenceLevel::Open,
             "B des Fluegels mal (L_F/L_U)² (Bericht: „bei 0,6-facher Laenge … etwa das 2,8-fache“, Einschaetzung); M1 an K18");
    s.inharmonicity.sources = merged(f.inharmonicity.sources, {"yamaha-u1"});
    // the strike point 1/7 … 1/9 of the length (patent, report only) — the middle 1/8
    s.strikePosition = constantCurve(0.125, EvidenceLevel::Open, "1/8 (Patent: 1/7 … 1/9, nur Bericht); M4", kKeyMin, kKeyMax);
    s.strikePosition.sources = {"lumiviz"};  // the patent is not named in the report — our own default within the span
    return s;
}

HammerString buildDefaultHonkytonk()
{
    HammerString s = buildDefaultUpright();
    const HammerString& f = defaultHammerString();
    // ±1 Hz at A4, 2 Hz between the outer strings: 1200·log2(441/439) = 7.87 cents; only the plain strings (from the
    // bass bridge MIDI 41 on, where the length of the grand piano jumps — RT-0425); constant in cents over the key
    // range (open)
    const double cent = 1200.0 * std::log2(441.0 / 439.0);
    s.detuneCent = atEveryKey([&](int t) { return t >= 41 ? cent : valueAtNote(f.detuneCent, t, Scale::Linear); });
    mark(s.detuneCent, EvidenceLevel::Open,
             "±1 Hz bei A4 (Stimmerpraxis, Forum, nur Bericht) = 7,87 Cent ab MIDI 41 (blanke Saiten), darunter wie das Upright; "
             "M3 an FreePats „Old Piano FB“ (lokal)");
    s.detuneCent.sources = merged(f.detuneCent.sources, {"ptg-honkytonk"});
    return s;
}

HammerString buildDefaultCp70()
{
    HammerString s = defaultHammerString();
    fromGrandPiano(s);
    s.course = curveFromPoints({{21, 1.0}, {42, 1.0}, {43, 2.0}, {108, 2.0}}, EvidenceLevel::Open,
                             "eine Saite bis MIDI 42, darueber zwei (smem, Modartt — nur Bericht)");
    s.course.sources = {"smem-cp70", "modartt-cp80"};
    return s;
}

}  // namespace lumi::core_models::hammer
