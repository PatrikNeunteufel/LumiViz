/**
 * @file ZupfStimmen.cpp
 * @brief Stimmen am Kern `pluckedString` (Herleitung im Kopf von `ZupfStimmen.hpp`)
 */
#include "InstrumentMeasure/PluckTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace lumi::messung
{

Stimmer zupfStimmer()
{
    using namespace core_models::zupf;
    return Stimmer{std::string(kKernName), [](const core_models::Factory&, const core_models::Values& werte, const std::vector<std::string>& namen) {
                       GestimmteWerte aus;
                       const auto gefragt = [&](std::string_view name) { return std::find(namen.begin(), namen.end(), std::string(name)) != namen.end(); };
                       const ZupfSpiel s = spielAus(werte);
                       if (gefragt(kUmlaufTafel))
                       {
                           UmlaufTafelEntwurf e =
                               s.jeSaite() ? entwirfUmlaufJeSaite(s.satz)
                                           : entwirfUmlaufJeTaste(s.noteMin, s.noteMax, [&](int t) { return tastensaiteAus(s, t); });
                           if (!s.jeSaite() && s.hatPedale)
                               for (UmlaufEintrag& u : entwirfUmlaufPedale(s, s.noteMin, s.noteMax).eintraege) e.eintraege.push_back(std::move(u));
                           aus.emplace_back(std::string(kUmlaufTafel), umlaufTafelListe(e.eintraege));
                       }
                       if (gefragt(kVierfussTafel))  // S304 (RG1 a): die Saiten des 4', leer ohne Register
                           aus.emplace_back(std::string(kVierfussTafel),
                                            umlaufTafelListe(entwirfUmlaufJeTaste(s.noteMin, s.noteMax, [&](int t) { return vierfussAus(s, t); }).eintraege));
                       return aus;
                   }};
}

// ---------------------------------------------------------------- Rechenfassung 2 (34k-7d-3, ZK1 a)

namespace
{
double sekundenSeit(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

/// Entwirft eine Saite und haengt den Eintrag an.
void entwirfSaite(UmlaufTafelEntwurf& e, const std::string& name, const core_models::zupf::Tastensaite& s, int taste, int saitenTaste)
{
    pruefeAbbruch();
    const std::optional<umlauf::TafelTaste> t = umlauf::entwirfJeTaste(s.werte, s.laenge);
    if (!t)
    {
        e.fehler.push_back(name);
        return;
    }
    core_models::zupf::UmlaufEintrag u;
    u.taste = taste;
    u.saitenTaste = saitenTaste;
    u.filter.rate = t->filter.rate;  // SU1 a: der Takt des Entwurfs
    u.filter.gliedOrdnung = t->filter.gliedOrdnung;
    u.filter.kette = t->filter.kette;
    u.filter.verlust = t->filter.verlust;
    e.eintraege.push_back(std::move(u));
    e.bewertungen.emplace_back(name, t->bewertung);
}
}  // namespace

UmlaufTafelEntwurf entwirfUmlaufJeTaste(int von, int bis, const std::function<std::optional<core_models::zupf::Tastensaite>(int)>& saite)
{
    const auto t0 = std::chrono::steady_clock::now();
    UmlaufTafelEntwurf e;
    for (int taste = von; taste <= bis; ++taste)
    {
        const std::optional<core_models::zupf::Tastensaite> s = saite(taste);
        if (s) entwirfSaite(e, "T" + std::to_string(taste), *s, taste, -1);
    }
    e.sekunden = sekundenSeit(t0);
    return e;
}

UmlaufTafelEntwurf entwirfUmlaufPedale(const core_models::zupf::ZupfSpiel& spiel, int von, int bis)
{
    const auto t0 = std::chrono::steady_clock::now();
    UmlaufTafelEntwurf e;
    for (const core_models::zupf::Harfensaite& h : core_models::zupf::pedalstellungen(spiel))
    {
        if (h.stamm < von || h.stamm > bis) continue;
        if (const std::optional<core_models::zupf::Tastensaite> s = core_models::zupf::tastensaiteAus(spiel, h))
            entwirfSaite(e, "Saite " + std::to_string(h.stamm) + (h.pedal < 0 ? " b" : " #"), *s, h.taste(), h.stamm);
    }
    e.sekunden = sekundenSeit(t0);
    return e;
}

UmlaufTafelEntwurf entwirfUmlaufJeSaite(const core_models::zupf::Saitensatz& satz, int chorVon, int chorBis)
{
    const auto t0 = std::chrono::steady_clock::now();
    UmlaufTafelEntwurf e;
    const std::size_t von = static_cast<std::size_t>(std::max(0, chorVon));
    const std::size_t bis = chorBis < 0 ? satz.choere.size() : std::min(satz.choere.size(), static_cast<std::size_t>(chorBis) + 1);
    for (std::size_t c = von; c < bis; ++c)
        for (std::size_t j = 0; j < satz.choere[c].saiten.size(); ++j)
        {
            const core_models::zupf::Chorsaite& z = satz.choere[c].saiten[j];
            const core_models::zupf::Chorsaite& erste = satz.choere[c].saiten.front();
            if (j > 0 && z.oktave == erste.oktave && z.werte == erste.werte) continue;  // im Einklang: die Tafel der ersten
            pruefeAbbruch();
            const std::string name = "Chor " + std::to_string(c + 1) + "." + std::to_string(j + 1);
            const std::optional<umlauf::TafelSaite> t = umlauf::entwirfJeSaite(z.werte, satz.mensur, satz.buende);
            if (!t)
            {
                e.fehler.push_back(name);
                continue;
            }
            core_models::zupf::UmlaufEintrag u;
            u.chor = static_cast<int>(c);
            u.saite = static_cast<int>(j);
            u.tafel = static_cast<const core_models::umlauf::Saitentafel&>(*t);
            u.tafel.buende = 0;  // kommen aus dem Saitensatz
            u.tafel.mensur = 0.0;
            e.eintraege.push_back(std::move(u));
            e.bewertungen.emplace_back(name + " Buende", t->buendeBewertung);
            e.bewertungen.emplace_back(name + " halb", t->halbBewertung);
            e.bewertungen.emplace_back(name + " Achtel", t->achtelBewertung);
            e.bewertungen.emplace_back(name + " fremd", t->fremdBewertung);
        }
    e.sekunden = sekundenSeit(t0);
    return e;
}

}  // namespace lumi::messung
