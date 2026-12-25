/**
 ****************************************************************************************
 * @file   test_FieldBindings.cpp
 * @brief  Field table (block F, stage F1): every entry hits exactly its field
 *
 * @details
 * The table is generated (`harvest_field_docs.py`); its access via
 * `std::get<T>(p).member` turns a renamed field into a compiler error. What the
 * compiler does NOT see: whether the JSON name of an entry matches the member (the
 * JSON aliases `ftype`←`type`, `overrideBlend`←`enabled` …), whether the type of the
 * entry matches the variant index, and whether the type maintenance is right. This
 * test checks that against the serializer as an independent source: set the value through the table,
 * `nodeToJson`, and the value must stand EXACTLY under the JSON name.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/FieldBindings.hpp"
#include "visualizers/multieffect/ScriptVariables.hpp"

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <variant>

using namespace lumi::multieffect;
namespace ft = lumi::multieffect::fieldtable;

namespace
{

/// A permitted value that differs from the default (NaN = none).
double counterValue(const ft::Field& f, double defaultValue)
{
    switch (f.kind)
    {
    case ft::Kind::Switch:
        return defaultValue >= 0.5 ? 0.0 : 1.0;
    case ft::Kind::Color:
        return defaultValue == 0x123456 ? 0x654321 : 0x123456;
    case ft::Kind::Enumeration:
        if (f.hi <= f.lo) return std::nan("");
        return defaultValue == f.lo ? f.hi : f.lo;
    case ft::Kind::Integer:
    case ft::Kind::Decimal:
    {
        double v = std::isnan(f.lo) ? defaultValue + 1.0 : f.lo + (f.hi - f.lo) * 0.37;
        if (f.kind == ft::Kind::Integer) v = std::round(v);
        if (v == defaultValue) v = std::isnan(f.hi) ? defaultValue + 2.0 : (v == f.hi ? f.lo : f.hi);
        return v;
    }
    }
    return std::nan("");
}

double jsonNumber(const QJsonValue& v)
{
    return v.isBool() ? (v.toBool() ? 1.0 : 0.0) : v.toDouble(std::nan(""));
}

}  // namespace

TEST_SUITE("FieldBindings")
{
    TEST_CASE("Table: extent and index and type key match")
    {
        const auto& all = ft::all();
        std::size_t fields = 0;
        for (const ft::Type* t : all) fields += t->fields.size();
        CHECK(all.size() > 80);   // Protection against a table that silently shrinks
        CHECK(fields > 450);
        for (std::size_t i = 0; i < std::variant_size_v<EffectParams>; ++i)
        {
            const ft::Type* t = ft::type(i);
            if (t == nullptr) continue;
            // The entry under index i really describes the type with index i.
            const EffectParams p = [i] {
                EffectParams out;
                // Construct variant alternative i with defaults
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((I == i ? (out.emplace<I>(), true) : false) || ...);
                }(std::make_index_sequence<std::variant_size_v<EffectParams>>{});
                return out;
            }();
            CHECK(effectTypeKey(p).toStdString() == std::string(t->typeKey));
        }
    }

    TEST_CASE("Names: unique per type; lower case; an alias does not collide")
    {
        for (const ft::Type* t : ft::all())
        {
            std::set<std::string> names;
            for (const ft::Field& f : t->fields)
            {
                CAPTURE(std::string(t->typeKey) + "." + std::string(f.field));
                const std::string n(f.name);
                CHECK(QString::fromStdString(n) == QString::fromStdString(n).toLower());
                CHECK(names.insert(n).second);
                if (!f.alias.empty()) CHECK(names.insert(std::string(f.alias)).second);
            }
        }
    }

    TEST_CASE("Every entry writes EXACTLY its field (the opposite value is in the JSON)")
    {
        int checked = 0;
        for (std::size_t i = 0; i < std::variant_size_v<EffectParams>; ++i)
        {
            const ft::Type* t = ft::type(i);
            if (t == nullptr) continue;
            for (const ft::Field& f : t->fields)
            {
                CAPTURE(std::string(t->typeKey) + "." + std::string(f.field));
                ChainNode n;
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((I == i ? (n.params.emplace<I>(), true) : false) || ...);
                }(std::make_index_sequence<std::variant_size_v<EffectParams>>{});

                const QJsonObject previous = nodeToJson(n);
                const QString key = QString::fromUtf8(f.field.data(),
                                                      static_cast<int>(f.field.size()));
                REQUIRE(previous.contains(key));
                const double defaultValue = f.read(n.params);
                CHECK(jsonNumber(previous.value(key)) == doctest::Approx(defaultValue));

                const double target = counterValue(f, defaultValue);
                if (std::isnan(target)) continue;
                f.write(n.params, target);
                CHECK(f.read(n.params) == doctest::Approx(target));
                const QJsonObject after = nodeToJson(n);
                CHECK(jsonNumber(after.value(key)) == doctest::Approx(target));
                // Counter-check: no OTHER field has moved along.
                for (auto it = previous.constBegin(); it != previous.constEnd(); ++it)
                    if (it.key() != key)
                        CHECK_MESSAGE(after.value(it.key()) == it.value(),
                                      "moved along: " << it.key().toStdString());
                ++checked;
            }
        }
        CHECK(checked > 400);
    }

    // Decision Patrik S85: integers and enumerations are TRUNCATED
    // (toward 0, like `(int)` in EEL/AVS and like the renderers before the
    // F2 migration) — up to S85 the table rounded (2.6 -> 3).
    TEST_CASE("Type care: truncating; switch threshold; enumeration as index")
    {
        int i = 0;
        ft::set(i, 2.6);
        CHECK(i == 2);
        ft::set(i, -2.6);
        CHECK(i == -2);
        ft::set(i, std::numeric_limits<double>::quiet_NaN());
        CHECK(i == -2);  // non-finite: the field stays as it is
        ft::set(i, 1e300);
        CHECK(i == std::numeric_limits<int>::max());
        bool b = false;
        ft::set(b, 0.49);
        CHECK_FALSE(b);
        ft::set(b, 0.5);
        CHECK(b);
        BlendMode m = BlendMode::Replace;
        ft::set(m, 1.9);
        CHECK(ft::read(m) == doctest::Approx(1.0));
        float x = 0.0F;
        ft::set(x, 0.25);
        CHECK(x == doctest::Approx(0.25));
    }

    // F2b (S85): also the modules with their own script host — except the
    // names owned by the renderer (ft::rendererOwned), which deliberately are not fields.
    TEST_CASE("Reference (F5/F2b): every field of a scriptable type is in scriptVariables")
    {
        int types = 0;
        for (std::size_t i = 0; i < std::variant_size_v<EffectParams>; ++i)
        {
            const ft::Type* t = ft::type(i);
            if (t == nullptr || t->carrier == ft::Carrier::None) continue;
            EffectParams p;
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((I == i ? (p.emplace<I>(), true) : false) || ...);
            }(std::make_index_sequence<std::variant_size_v<EffectParams>>{});
            const ScriptVarTable* tab = scriptVariables(p);
            REQUIRE(tab != nullptr);
            std::set<std::string> names;
            for (const ScriptVar& v : tab->vars)
                for (const std::string& n : splitScriptVarNames(v.names)) names.insert(n);
            for (const ft::Field& f : t->fields)
            {
                if (ft::rendererOwned(t->typeKey, f.name)) continue;
                const std::string n(f.name);
                const std::string probe = f.kind == ft::Kind::Color ? n + "_r" : n;
                CHECK_MESSAGE(names.count(probe) == 1,
                              std::string(t->typeKey) << ": " << probe << " missing in the reference");
            }
            ++types;
        }
        CHECK(types > 45 + 18);  // 54 ParamScript + 19 own hosts (as of S85)
    }

    TEST_CASE("Classes and carriers: the spot checks from the concept")
    {
        const auto find = [](std::string_view typeKey, std::string_view field) -> const ft::Field* {
            for (const ft::Type* t : ft::all())
                if (t->typeKey == typeKey)
                    for (const ft::Field& f : t->fields)
                        if (f.field == field) return &f;
            return nullptr;
        };
        const ft::Field* grid = find("meshWarp", "gridX");
        REQUIRE(grid != nullptr);
        CHECK(grid->fieldClass == ft::FieldClass::Structure);
        const ft::Field* mix = find("meshWarp", "mixAmount");
        REQUIRE(mix != nullptr);
        CHECK(mix->fieldClass == ft::FieldClass::Live);
        const ft::Field* alphain = find("list", "inAdjustAlpha");
        REQUIRE(alphain != nullptr);
        CHECK(alphain->alias == "alphain");
        CHECK(alphain->aliasScale == doctest::Approx(1.0 / 255.0));
        const ft::Field* overrideBlend = find("setRenderMode", "overrideBlend");
        REQUIRE(overrideBlend != nullptr);
        CHECK(overrideBlend->name == "overrideblend");  // previous script name = schema name
    }
}
