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

namespace lumi::measure
{

const std::vector<Tuner>& tuners()
{
    // die Klassen bringen ihre mit: Klasse 4 in 34g (KS2 a, KS3 a), Klasse 10 in 34j, Klasse 2 in 34k
    static const std::vector<Tuner> list{toneBarTuner(), reedTuner(), pluckTuner(), brassTuner()};  // 34j-3: Klasse 10, 34k-3: Klasse 2, 34m-3: Klasse 7
    return list;
}

const Tuner* tunerFor(const std::vector<Tuner>& list, std::string_view core)
{
    const auto it = std::find_if(list.begin(), list.end(), [&](const Tuner& s) { return s.core == core; });
    return it != list.end() ? &*it : nullptr;
}

namespace
{
TuningReport computeTuning(const core_models::Factory& factory, const std::vector<Tuner>& list, std::string_view core, core_models::Values& values,
                            bool all, bool reference)
{
    TuningReport b;
    const core_models::CoreType* type = factory.type(core);
    if (type == nullptr)
    {
        b.errorText.push_back("unknown core: " + std::string(core));
        return b;
    }
    const core_models::ParameterTable& table = type->table;
    std::vector<std::string> toTune;
    for (const core_models::ParameterSpec& a : table.values)
        if (a.tuned) toTune.push_back(a.name);
    if (!all)
    {
        // KS2 a: wird ein gestimmter Wert neu gestimmt, auch jeder spaetere, der von ihm abhaengt (in Reihenfolge)
        const std::vector<std::string> old = core_models::staleTunedValues(table, values);
        toTune.clear();
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (!a.tuned) continue;
            bool included = std::find(old.begin(), old.end(), a.name) != old.end();
            for (const std::string& previous : toTune)
                if (a.dependsOn.empty() || std::find(a.dependsOn.begin(), a.dependsOn.end(), previous) != a.dependsOn.end()) included = true;
            if (included) toTune.push_back(a.name);
        }
    }
    if (!toTune.empty())
    {
        const Tuner* s = tunerFor(list, core);
        if (s == nullptr || !s->tune)
        {
            b.errorText.push_back("no tuner for core: " + std::string(core));
            return b;
        }
        const TunedValues fresh = s->tune(factory, values, toTune);
        for (const std::string& name : toTune)
        {
            const auto it = std::find_if(fresh.begin(), fresh.end(), [&](const auto& p) { return p.first == name; });
            if (it == fresh.end())
            {
                b.errorText.push_back("tuner gave no value: " + name);
                continue;
            }
            values.set(name, it->second);
            b.tuned.push_back(name);
        }
        // die Abdruecke erst, wenn alle gesetzt sind: ein spaeterer haengt an den neuen Kurven der frueheren (KS2 a; der
        // Stimmer rechnet die Kette selbst in der Reihenfolge der Tafel)
        for (const std::string& name : b.tuned) values.rememberFingerprint(name, core_models::inputsFingerprint(table, values, name));
    }
    if (!table.referenceValue.empty())
    {
        b.withReference = true;
        if (const core_models::Value* w = values.find(table.referenceValue); w != nullptr && std::holds_alternative<double>(*w)) b.referenceBefore = std::get<double>(*w);
        b.reference = b.referenceBefore;
        if (reference)
        {
            checkCancel();
            const double fresh = core_models::normalizeByTable(factory, core, values, &b.errorText);
            if (fresh > 0.0)
            {
                values.set(table.referenceValue, fresh);
                b.reference = fresh;
            }
        }
    }
    return b;
}
}  // namespace

TuningReport tuneAndNormalize(const core_models::Factory& factory, const std::vector<Tuner>& list, std::string_view core, core_models::Values& values,
                               bool all, bool reference, const std::atomic<bool>* cancel)
{
    if (cancel == nullptr) return computeTuning(factory, list, core, values, all, reference);
    const CancelScope range(cancel);
    try
    {
        core_models::Values fresh = values;  // erst das ganze Ergebnis kommt in die Werte
        TuningReport b = computeTuning(factory, list, core, fresh, all, reference);
        checkCancel();
        values = std::move(fresh);
        return b;
    }
    catch (const Cancelled&)
    {
        TuningReport b;
        b.cancelled = true;
        return b;
    }
}

std::vector<std::string> staleValues(const core_models::Factory& factory, std::string_view core, const core_models::Values& values)
{
    const core_models::CoreType* type = factory.type(core);
    return type != nullptr ? core_models::staleTunedValues(type->table, values) : std::vector<std::string>{};
}

bool referenceStale(const core_models::Factory& factory, std::string_view core, const core_models::Values& values, double tolerance, double* fresh)
{
    const core_models::CoreType* type = factory.type(core);
    if (type == nullptr || type->table.referenceValue.empty()) return false;
    const double computed = core_models::normalizeByTable(factory, core, values);
    if (fresh != nullptr) *fresh = computed;
    const core_models::Value* w = values.find(type->table.referenceValue);
    if (w == nullptr || !std::holds_alternative<double>(*w)) return true;
    const double actual = std::get<double>(*w);
    return std::abs(actual - computed) > tolerance * std::max(std::abs(computed), 1e-300);
}

}  // namespace lumi::messung
