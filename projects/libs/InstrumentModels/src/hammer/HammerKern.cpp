/**
 * @file HammerKern.cpp
 * @brief InstrumentModels, Kern `hammerString`: Tafel, Werte ↔ Spiel, Adapter (34d)
 */
#include "InstrumentModels/hammer/HammerKern.hpp"

#include "InstrumentModels/hammer/Rueckwirkung.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

namespace lumi::core_models::hammer
{

namespace
{

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kUngedaempft = "undampedFrom";
constexpr std::string_view kSoft = "softFactor";
constexpr std::string_view kModeratorSteife = "moderatorStiffness";
constexpr std::string_view kModeratorExponent = "moderatorExponent";

ParameterSpec zahl(std::string_view name, std::string_view titel, std::string_view einheit, double von, double bis,
                     double vorgabe, EvidenceLevel belegkraft, std::string_view herkunft)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(titel);
    a.group = "Pedals";
    a.art = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.unit = std::string(einheit);
    a.from = von;
    a.to = bis;
    a.defaultValue = vorgabe;
    a.evidenceLevel = belegkraft;
    a.origin = std::string(herkunft);
    a.sources = {"lumiviz"};  // WZ1 a: die drei Pedalwerte sind offen wie in IC — eigene Vorgabe
    return a;
}

ParameterTable baueTafel()
{
    ParameterTable t;
    t.core = std::string(kKernName);
    t.title = "Hammer string";  // TT1 a (S181): das Verfahren, nicht ein Instrument (Upright, Honky-tonk, CP-70 auf demselben Kern)
    t.algorithmVersion = 2;  // S187 (HS-3 a): der Kontakt 32-fach statt 8-fach
    t.noteMin = kTasteMin;
    t.noteMax = kTasteMax;
    t.groups = {"Keys", "String", "Choir", "Decay", "Hammer", "Damper", "Pedals"};
    // KL4 a (S181): der Umfang je Instrument als zwei Ganzzahlen wie beim Kern `bar` (KS1 a) — der CP-70 hat 73 Tasten
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const auto& [name, titel, vorgabe] : {std::tuple{kNameNoteMin, "Lowest key", kTasteMin}, std::tuple{kNameNoteMax, "Highest key", kTasteMax}})
    {
        ParameterSpec a;
        a.name = std::string(name);
        a.title = titel;
        a.group = "Keys";
        a.art = ValueKind::Integer;
        a.rendering = Rendering::Control;
        a.unit = "MIDI";
        a.from = kTasteMin;
        a.to = kTasteMax;
        a.defaultValue = std::int64_t{vorgabe};
        // tafelweit (der Text nennt alle Instrumente); die Quellen je Instrument am Wert (QM1 a): der Fluegel Salamander
        a.evidenceLevel = EvidenceLevel::Open;
        a.origin = "grand piano 88 keys A0-C8 (Salamander: Yamaha C5, sampled A0 to C8); upright and honky-tonk A0-C8 (open); "
                     "CP-70 73 keys E1-E7 (IC, open)";
        a.sources = {"salamander"};
        a.definesSound = false;
        t.values.push_back(std::move(a));
    }
    const HammerSaite& v = hammerSaiteVorgabe();
    for (const KurvenAngabe& k : kurvenAngaben())
    {
        ParameterSpec a;
        a.name = std::string(k.name);
        a.title = std::string(k.titel);
        a.group = std::string(k.gruppe);
        a.art = ValueKind::Curve;
        a.rendering = Rendering::Curve;
        a.unit = std::string(k.einheit);
        a.scale = k.skala;
        a.from = k.von;
        a.to = k.bis;
        a.defaultValue = v.*k.feld;
        a.evidenceLevel = (v.*k.feld).evidenceLevel;
        a.origin = (v.*k.feld).origin;
        a.sources = (v.*k.feld).sources;
        t.values.push_back(std::move(a));
    }
    ParameterSpec ungedaempft;
    ungedaempft.name = std::string(kUngedaempft);
    ungedaempft.title = "Undamped from";
    ungedaempft.group = "Pedals";
    ungedaempft.art = ValueKind::Integer;
    ungedaempft.rendering = Rendering::Control;
    ungedaempft.unit = "MIDI";
    ungedaempft.from = kTasteMin;
    ungedaempft.to = kTasteMax + 1;
    ungedaempft.defaultValue = std::int64_t{kUngedaempftAbVorgabe};
    ungedaempft.evidenceLevel = EvidenceLevel::Source;
    ungedaempft.origin = "Salamander SFZ (Holm): notes without dampers from lokey=89 (D1 a)";
    ungedaempft.sources = {"salamander"};
    t.values.push_back(std::move(ungedaempft));
    t.values.push_back(zahl(kSoft, "Soft factor", "", 0.1, 1.0, 1.0, EvidenceLevel::Open,
                           "open: \"nearly negligible\" (forum, report only); 1 = as without (IC K1 F-4-1 a)"));
    t.values.push_back(zahl(kModeratorSteife, "Moderator stiffness", "N/mm^p", 0.01, 1e4, 2.0, EvidenceLevel::Open,
                           "open: no model found in the literature (IC draft section 2.1)"));
    t.values.push_back(zahl(kModeratorExponent, "Moderator exponent", "", 1.0, 6.0, 2.0, EvidenceLevel::Open,
                           "open: no model found in the literature (IC draft section 2.1)"));
    return t;
}

bool getreten(const ToneJob& auftrag, std::string_view spurName, Frames beginn)
{
    const Lane* s = findLane(auftrag, spurName);
    return s != nullptr && laneValue(*s, beginn, 0.0) >= 0.5;
}

}  // namespace

const CoreType& kernTyp()
{
    static const CoreType typ = [] {
        CoreType t;
        t.table = baueTafel();
        t.info.computePath = ComputePath::Note;
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(kSpurSoft), std::string(kSpurPractice), std::string(kSpurUnaCorda)};
        t.info.innerQuantities = {"contact"};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = true;  // FU1 a: der Resonanzboden an der Schicht, die App faltet ihn
        t.info.damperLane = std::string(kSpurDaempfer);  // S306 (HP7-3 a): halbes Pedal
        t.damperLawFrom = [](const Values& w) -> DamperLaw {
            return [saite = saiteAus(w), ab = pedalwerteAus(w).ungedaempftAb](int note, int stufe) {
                return note < ab ? daempferAusklangS(saite, note, stufe) : 0.0;
            };
        };
        t.stringLoadFrom = [](const Values& w) {
            const std::pair<int, int> umfang = keyRangeOf(kernTyp().table, w);
            return saitenlast(saiteAus(w), umfang.first, umfang.second);
        };
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> {
            return std::make_shared<const HammerKern>(saiteAus(w), pedalwerteAus(w));
        };
        return t;
    }();
    return typ;
}

const std::vector<Vorlage>& vorlagen()
{
    // die Pedalwerte wie IC `Tastatur` (Vorgabe fuer alle drei); `undampedFrom` vom Fluegel uebernommen (Salamander)
    static const std::vector<Vorlage> v = [] {
        // der Umfang: Upright und Honky-tonk wie IC `tastaturUpright` (Vorgabe A0–C8, eigene Annahme), der CP-70 nach IC
        // `tastaturCp70` 73 Tasten E1–E7 (offen, ohne genannte Quelle)
        const SourcesPerValue vomFluegel = {{std::string(kUngedaempft), {"salamander"}}};
        return std::vector<Vorlage>{
            {"upright_piano", "Upright piano", baueVorgabeUpright(), Pedalwerte{}, {kTasteMin, kTasteMax}, true, vomFluegel},
            {"honky_tonk_piano", "Honky-tonk piano", baueVorgabeHonkytonk(), Pedalwerte{}, {kTasteMin, kTasteMax}, true, vomFluegel},
            {"electric_grand_piano", "Electric grand piano", baueVorgabeCp70(), Pedalwerte{}, {28, 100}, true, vomFluegel},
        };
    }();
    return v;
}

Values werteVon(const Vorlage& vorlage)
{
    Values w = werteAus(vorlage.saite, vorlage.pedale, vorlage.umfang);
    for (const ParameterSpec& a : kernTyp().table.values)
    {
        if (a.art == ValueKind::Curve) continue;
        std::vector<std::string> q{"lumiviz"};
        for (const auto& [n, s] : vorlage.quellen)
            if (n == a.name) q = s;
        w.setSources(a.name, q);
    }
    return w;
}

Values werteAus(const HammerSaite& saite, const Pedalwerte& pedale, std::pair<int, int> umfang)
{
    Values w;
    w.fields.emplace_back(std::string(kNameNoteMin), std::int64_t{umfang.first});
    w.fields.emplace_back(std::string(kNameNoteMax), std::int64_t{umfang.second});
    for (const KurvenAngabe& k : kurvenAngaben()) w.fields.emplace_back(std::string(k.name), saite.*k.feld);
    w.fields.emplace_back(std::string(kUngedaempft), std::int64_t{pedale.ungedaempftAb});
    w.fields.emplace_back(std::string(kSoft), pedale.softFaktor);
    w.fields.emplace_back(std::string(kModeratorSteife), pedale.moderatorSteife);
    w.fields.emplace_back(std::string(kModeratorExponent), pedale.moderatorExponent);
    return w;
}

HammerSaite saiteAus(const Values& werte)
{
    HammerSaite s;
    for (const KurvenAngabe& k : kurvenAngaben())
        if (const Value* w = werte.find(k.name))
            if (const Curve* kurve = std::get_if<Curve>(w)) s.*k.feld = *kurve;
    return s;
}

Pedalwerte pedalwerteAus(const Values& werte)
{
    Pedalwerte p;
    if (const Value* w = werte.find(kUngedaempft))
        if (const auto* g = std::get_if<std::int64_t>(w)) p.ungedaempftAb = static_cast<int>(*g);
    if (const Value* w = werte.find(kSoft))
        if (const auto* z = std::get_if<double>(w)) p.softFaktor = *z;
    if (const Value* w = werte.find(kModeratorSteife))
        if (const auto* z = std::get_if<double>(w)) p.moderatorSteife = *z;
    if (const Value* w = werte.find(kModeratorExponent))
        if (const auto* z = std::get_if<double>(w)) p.moderatorExponent = *z;
    return p;
}

HammerAnschlag anschlagAus(const ToneJob& auftrag, const Pedalwerte& pedale)
{
    HammerAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    a.stufe = auftrag.velocityLevel;
    if (auftrag.notes.empty()) return a;
    const ChainNote& n = auftrag.notes.front();
    a.taste = n.note;
    a.hz = n.hz;
    a.halten = n.end - n.start;
    a.gedaempft = n.note < pedale.ungedaempftAb;
    if (const Lane* damper = findLane(auftrag, kSpurDaempfer); damper != nullptr && !damper->points.empty())
    {
        // S306 (HP7-3 a): der erste Punkt ist das Loslassen der Taste
        for (const LanePoint& p : damper->points)
            a.daempfer.push_back({p.frame - n.start, static_cast<int>(std::lround(std::clamp(p.value, 0.0, 1.0) * kDamperSteps))});
        a.halten = std::clamp<std::int64_t>(a.daempfer.front().abFrame, 1, std::max<std::int64_t>(1, a.halten));
    }
    if (getreten(auftrag, kSpurSoft, n.start)) a.tempoFaktor = pedale.softFaktor;
    a.unaCorda = getreten(auftrag, kSpurUnaCorda, n.start);  // 31f (UF11 a)
    if (getreten(auftrag, kSpurPractice, n.start))
    {
        a.moderatorSteife = pedale.moderatorSteife;
        a.moderatorExponent = pedale.moderatorExponent;
    }
    return a;
}

HammerKern::HammerKern(HammerSaite saite, Pedalwerte pedale) : m_saite(std::move(saite)), m_pedale(pedale) {}

Frames HammerKern::tail(const ToneJob& auftrag, Frames hoechstens) const
{
    const HammerAnschlag a = anschlagAus(auftrag, m_pedale);
    if (a.daempfer.empty()) return hammerNachklang(m_saite, a, hoechstens);
    // nach dem Ende der Note, nicht nach dem Loslassen: mit Verlauf kann die Taste vorher los sein
    const Frames note = auftrag.notes.front().end - auftrag.notes.front().start;
    const Frames weit = hoechstens + std::max<Frames>(0, note - a.halten);
    return std::clamp<Frames>(a.halten + hammerNachklang(m_saite, a, weit) - note, 1, std::max<Frames>(1, hoechstens));
}

std::vector<double> HammerKern::bremsungFuer(const std::shared_ptr<const Bridge>& steg, int taste) const
{
    const std::pair<std::shared_ptr<const Bridge>, int> ort{steg, taste};
    {
        const std::lock_guard<std::mutex> sperre(m_schutz);
        if (const auto da = m_bremsung.find(ort); da != m_bremsung.end()) return da->second;
    }
    // ohne Sperre gerechnet: verlangen zwei Threads dieselbe Taste zugleich, rechnen beide dasselbe
    std::vector<double> neu = rueckwirkung(m_saite, taste, *steg);
    const std::lock_guard<std::mutex> sperre(m_schutz);
    return m_bremsung.emplace(ort, std::move(neu)).first->second;
}

void HammerKern::compute(const ToneJob& auftrag, std::vector<float>& ton, InnerQuantities* innere) const
{
    if (auftrag.notes.empty())
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        return;
    }
    HammerMessung messung;
    const bool messen = innere != nullptr &&
                        std::find(innere->requested.begin(), innere->requested.end(), "contact") != innere->requested.end();
    HammerAnschlag anschlag = anschlagAus(auftrag, m_pedale);
    if (auftrag.bridge) anschlag.bremsung = bremsungFuer(auftrag.bridge, anschlag.taste);
    rechneHammerTon(m_saite, anschlag, ton, auftrag.frames, messen ? &messung : nullptr);
    if (messen) innere->result.push_back(InnerQuantity{"contact", "s, N", {messung.kontaktS, messung.kraftSpitzeN}});
}

}  // namespace lumi::kern::hammer
