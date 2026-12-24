/**
 ****************************************************************************************
 * @file   test_InstrumentModels.cpp
 * @brief  InstrumentModels, Stufe 34d: die eingebauten Kerne, der Fluegel als Kern `hammerString`
 *         (docs/audio/Instrumente_IC_Konzept.md BK1 a, IK2-3 a, IK2-4 a, FU2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - `kerne()` kennt `hammerString`; seine Tafel besteht `pruefeTafel`, Gruppen und Reihenfolge wie §6a.
 * - Werte ↔ Spiel ohne Verlust, Vorgaben der Tafel = Vorgabe der Saite, ungemessen (IK2-9).
 * - Der Adapter rechnet Bit fuer Bit wie `rechneHammerTon` (Auftrag ↔ Anschlag), Nachklang ebenso.
 * - Soft und Practice wirken nur ueber ihre Spuren; mit Faktor 1 bzw. ohne Spur Bit fuer Bit wie ohne (FU2 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/hammer/HammerKern.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;

ToneJob auftragC4(int stufe, Frames halten, Frames frames)
{
    return singleNote(60, 261.6255653005986, stufe, halten, frames, kRate);
}

double spitze(const std::vector<float>& ton)
{
    double s = 0.0;
    for (const float x : ton) s = std::max(s, static_cast<double>(std::abs(x)));
    return s;
}

}  // namespace

TEST_CASE("InstrumentModels 34d kerne() kennt den Fluegel")
{
    // seit 34g dazu der Kern `bar` (Klasse 4, test_InstrumentModelsStab.cpp), seit 34h `membrane` (Klasse 5,
    // test_InstrumentModelsMembran.cpp)
    CHECK(kerne().names() == std::vector<std::string>{std::string(kKernName), "bar", "membrane", "struckString", "freeReed", "pluckedString", "lipReed"});  // 34m: lipReed
    const CoreType* typ = kerne().type(kKernName);
    REQUIRE(typ != nullptr);
    CHECK(checkTable(typ->table).empty());
    CHECK(typ->table.noteMin == kTasteMin);
    CHECK(typ->table.noteMax == kTasteMax);
    CHECK(typ->table.values.size() == kurvenAngaben().size() + 6);  // seit KL4 a dazu noteMin, noteMax
    CHECK(typ->table.groups == std::vector<std::string>{"Keys", "String", "Choir", "Decay", "Hammer", "Damper", "Pedals"});
    CHECK(typ->table.keyRangeFrom == "noteMin");  // KL4 a
    CHECK(typ->table.keyRangeTo == "noteMax");
    CHECK(typ->info.computePath == ComputePath::Note);
    CHECK(typ->info.velocityLevelInName);
    CHECK(typ->info.lanes == std::vector<std::string>{std::string(kSpurSoft), std::string(kSpurPractice), std::string(kSpurUnaCorda)});  // 31f: unaCorda
    // jede Kurve der Tafel mit Skala und Grenzen aus `kurvenAngaben()`, Vorgabe = Vorgabe der Saite
    for (const KurvenAngabe& k : kurvenAngaben())
    {
        CAPTURE(std::string(k.name));
        const ParameterSpec* a = findSpec(typ->table, k.name);
        REQUIRE(a != nullptr);
        CHECK(a->art == ValueKind::Curve);
        CHECK(a->scale == k.skala);
        CHECK(a->from == k.von);
        CHECK(a->to == k.bis);
        CHECK(std::get<Curve>(a->defaultValue) == hammerSaiteVorgabe().*k.feld);
        CHECK_FALSE((hammerSaiteVorgabe().*k.feld).origin.empty());
    }
}

TEST_CASE("InstrumentModels 34d Werte und Spiel des Fluegels")
{
    const CoreType& typ = kernTyp();
    // die Vorgaben der Tafel sind die der Saite und der Pedale
    Values v = defaults(typ.table);
    CHECK(sanitizeValues(typ.table, v).empty());
    CHECK(saiteAus(v) == hammerSaiteVorgabe());
    CHECK(pedalwerteAus(v) == Pedalwerte{});
    CHECK(v == werteAus(hammerSaiteVorgabe()));
    // hin und zurueck ohne Verlust, auch mit geaenderten Werten
    HammerSaite s = hammerSaiteVorgabe();
    s.verstimmungCent = constantCurve(4.5, EvidenceLevel::Open, "test", kTasteMin, kTasteMax);
    Pedalwerte p;
    p.ungedaempftAb = 95;
    p.softFaktor = 0.8;
    Values w = werteAus(s, p);
    CHECK(sanitizeValues(typ.table, w).empty());
    CHECK(saiteAus(w) == s);
    CHECK(pedalwerteAus(w) == p);
    // der Fluegel ist ungemessen: Late decay, Damper und mehr sind offen (IK2-9, Uebernahme-Journal J13)
    CHECK(isUnmeasured(typ.table, v));
}

TEST_CASE("InstrumentModels 34d der Adapter rechnet wie rechneHammerTon")
{
    const std::shared_ptr<const ToneCore> kern = kerne().create(kKernName, werteAus(hammerSaiteVorgabe()));
    REQUIRE(kern);
    for (const int stufe : {0, -12})
    {
        CAPTURE(stufe);
        const ToneJob auftrag = auftragC4(stufe, kRate / 2, kRate);
        std::vector<float> ueberKern;
        kern->compute(auftrag, ueberKern);
        HammerAnschlag a;
        a.taste = 60;
        a.hz = 261.6255653005986;
        a.stufe = stufe;
        a.halten = kRate / 2;
        a.rate = kRate;
        a.gedaempft = true;
        std::vector<float> direkt;
        rechneHammerTon(hammerSaiteVorgabe(), a, direkt, kRate);
        CHECK(ueberKern == direkt);
        CHECK(kern->tail(auftrag, 1'000'000) == hammerNachklang(hammerSaiteVorgabe(), a, 1'000'000));
    }
    // oberhalb von `undampedFrom` ohne Daempfer
    ToneJob hoch = singleNote(96, 2093.0, 0, kRate / 4, kRate / 2, kRate);
    HammerAnschlag a = anschlagAus(hoch, Pedalwerte{});
    CHECK_FALSE(a.gedaempft);
    Pedalwerte alleGedaempft;
    alleGedaempft.ungedaempftAb = kTasteMax + 1;
    CHECK(anschlagAus(hoch, alleGedaempft).gedaempft);
    // innere Groesse `contact`: Kontaktzeit und Kraftspitze
    std::vector<float> ton;
    InnerQuantities innere;
    innere.requested = {"contact"};
    kern->compute(auftragC4(0, kRate / 2, kRate / 10), ton, &innere);
    REQUIRE(innere.result.size() == 1);
    CHECK(innere.result[0].values.size() == 2);
    CHECK(innere.result[0].values[0] > 0.0);
    CHECK(innere.result[0].values[1] > 0.0);
    // ohne Note still
    ToneJob leer = auftragC4(0, 10, 100);
    leer.notes.clear();
    kern->compute(leer, ton);
    CHECK(ton == std::vector<float>(100, 0.0f));
}

TEST_CASE("InstrumentModels 34d Soft und Practice ueber Spuren")
{
    Pedalwerte p;
    p.softFaktor = 0.5;
    p.moderatorSteife = 0.5;
    const std::shared_ptr<const ToneCore> kern = kerne().create(kKernName, werteAus(hammerSaiteVorgabe(), p));
    REQUIRE(kern);
    const ToneJob ohne = auftragC4(0, kRate / 4, kRate / 2);
    std::vector<float> normal;
    kern->compute(ohne, normal);

    // Spur da, aber nicht getreten (0): Bit fuer Bit wie ohne
    ToneJob nicht = ohne;
    nicht.lanes.push_back(Lane{std::string(kSpurSoft), {{0, 0.0}}});
    nicht.lanes.push_back(Lane{std::string(kSpurPractice), {{0, 0.0}}});
    std::vector<float> ton;
    kern->compute(nicht, ton);
    CHECK(ton == normal);

    // Soft getreten: der Hammer trifft halb so schnell — leiser
    ToneJob soft = ohne;
    soft.lanes.push_back(Lane{std::string(kSpurSoft), {{0, 1.0}}});
    std::vector<float> leise;
    kern->compute(soft, leise);
    CHECK(spitze(leise) < 0.8 * spitze(normal));

    // Practice getreten: der Moderator daempft den Anschlag
    ToneJob practice = ohne;
    practice.lanes.push_back(Lane{std::string(kSpurPractice), {{0, 1.0}}});
    std::vector<float> filz;
    kern->compute(practice, filz);
    CHECK(filz != normal);
    CHECK(spitze(filz) < spitze(normal));

    // Soft mit Faktor 1 (Vorgabe): Bit fuer Bit wie ohne (IC: tempo · 1)
    const std::shared_ptr<const ToneCore> neutral = kerne().create(kKernName, werteAus(hammerSaiteVorgabe()));
    std::vector<float> a, b;
    neutral->compute(ohne, a);
    neutral->compute(soft, b);
    CHECK(a == b);
}
