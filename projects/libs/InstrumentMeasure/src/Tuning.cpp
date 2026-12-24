/**
 * @file Stimmen.cpp
 * @brief Gestimmte Werte und der Bezug als Werkzeug (Herleitung im Kopf von `Stimmen.hpp`)
 */
#include "InstrumentMeasure/Tuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentMeasure/BrassTuning.hpp"
#include "InstrumentMeasure/ToneBarTuning.hpp"
#include "InstrumentMeasure/ReedTuning.hpp"
#include "InstrumentMeasure/PluckTuning.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::messung
{

const std::vector<Stimmer>& stimmer()
{
    // die Klassen bringen ihre mit: Klasse 4 in 34g (KS2 a, KS3 a), Klasse 10 in 34j, Klasse 2 in 34k
    static const std::vector<Stimmer> liste{stabStimmer(), zungeStimmer(), zupfStimmer(), blechStimmer()};  // 34j-3: Klasse 10, 34k-3: Klasse 2, 34m-3: Klasse 7
    return liste;
}

const Stimmer* stimmerFuer(const std::vector<Stimmer>& liste, std::string_view kern)
{
    const auto it = std::find_if(liste.begin(), liste.end(), [&](const Stimmer& s) { return s.kern == kern; });
    return it != liste.end() ? &*it : nullptr;
}

namespace
{
StimmBericht rechneStimmung(const core_models::Factory& fabrik, const std::vector<Stimmer>& liste, std::string_view kern, core_models::Values& werte,
                            bool alle, bool bezug)
{
    StimmBericht b;
    const core_models::CoreType* typ = fabrik.type(kern);
    if (typ == nullptr)
    {
        b.fehler.push_back("unknown core: " + std::string(kern));
        return b;
    }
    const core_models::ParameterTable& tafel = typ->table;
    std::vector<std::string> zuStimmen;
    for (const core_models::ParameterSpec& a : tafel.values)
        if (a.tuned) zuStimmen.push_back(a.name);
    if (!alle)
    {
        // KS2 a: wird ein gestimmter Wert neu gestimmt, auch jeder spaetere, der von ihm abhaengt (in Reihenfolge)
        const std::vector<std::string> alt = core_models::staleTunedValues(tafel, werte);
        zuStimmen.clear();
        for (const core_models::ParameterSpec& a : tafel.values)
        {
            if (!a.tuned) continue;
            bool mit = std::find(alt.begin(), alt.end(), a.name) != alt.end();
            for (const std::string& vorher : zuStimmen)
                if (a.dependsOn.empty() || std::find(a.dependsOn.begin(), a.dependsOn.end(), vorher) != a.dependsOn.end()) mit = true;
            if (mit) zuStimmen.push_back(a.name);
        }
    }
    if (!zuStimmen.empty())
    {
        const Stimmer* s = stimmerFuer(liste, kern);
        if (s == nullptr || !s->stimme)
        {
            b.fehler.push_back("no tuner for core: " + std::string(kern));
            return b;
        }
        const GestimmteWerte neu = s->stimme(fabrik, werte, zuStimmen);
        for (const std::string& name : zuStimmen)
        {
            const auto it = std::find_if(neu.begin(), neu.end(), [&](const auto& p) { return p.first == name; });
            if (it == neu.end())
            {
                b.fehler.push_back("tuner gave no value: " + name);
                continue;
            }
            werte.set(name, it->second);
            b.gestimmt.push_back(name);
        }
        // die Abdruecke erst, wenn alle gesetzt sind: ein spaeterer haengt an den neuen Kurven der frueheren (KS2 a; der
        // Stimmer rechnet die Kette selbst in der Reihenfolge der Tafel)
        for (const std::string& name : b.gestimmt) werte.rememberFingerprint(name, core_models::inputsFingerprint(tafel, werte, name));
    }
    if (!tafel.referenceValue.empty())
    {
        b.mitBezug = true;
        if (const core_models::Value* w = werte.find(tafel.referenceValue); w != nullptr && std::holds_alternative<double>(*w)) b.bezugVorher = std::get<double>(*w);
        b.bezug = b.bezugVorher;
        if (bezug)
        {
            pruefeAbbruch();
            const double neu = core_models::normalizeByTable(fabrik, kern, werte, &b.fehler);
            if (neu > 0.0)
            {
                werte.set(tafel.referenceValue, neu);
                b.bezug = neu;
            }
        }
    }
    return b;
}
}  // namespace

StimmBericht stimmeUndNormiere(const core_models::Factory& fabrik, const std::vector<Stimmer>& liste, std::string_view kern, core_models::Values& werte,
                               bool alle, bool bezug, const std::atomic<bool>* abbruch)
{
    if (abbruch == nullptr) return rechneStimmung(fabrik, liste, kern, werte, alle, bezug);
    const AbbruchBereich bereich(abbruch);
    try
    {
        core_models::Values neu = werte;  // erst das ganze Ergebnis kommt in die Werte
        StimmBericht b = rechneStimmung(fabrik, liste, kern, neu, alle, bezug);
        pruefeAbbruch();
        werte = std::move(neu);
        return b;
    }
    catch (const Abgebrochen&)
    {
        StimmBericht b;
        b.abgebrochen = true;
        return b;
    }
}

std::vector<std::string> veralteteWerte(const core_models::Factory& fabrik, std::string_view kern, const core_models::Values& werte)
{
    const core_models::CoreType* typ = fabrik.type(kern);
    return typ != nullptr ? core_models::staleTunedValues(typ->table, werte) : std::vector<std::string>{};
}

bool bezugVeraltet(const core_models::Factory& fabrik, std::string_view kern, const core_models::Values& werte, double toleranz, double* neu)
{
    const core_models::CoreType* typ = fabrik.type(kern);
    if (typ == nullptr || typ->table.referenceValue.empty()) return false;
    const double gerechnet = core_models::normalizeByTable(fabrik, kern, werte);
    if (neu != nullptr) *neu = gerechnet;
    const core_models::Value* w = werte.find(typ->table.referenceValue);
    if (w == nullptr || !std::holds_alternative<double>(*w)) return true;
    const double ist = std::get<double>(*w);
    return std::abs(ist - gerechnet) > toleranz * std::max(std::abs(gerechnet), 1e-300);
}

}  // namespace lumi::messung
