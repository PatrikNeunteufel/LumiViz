/**
 * @file test_LanguageGerman.cpp
 * @brief Every text out of a table has a German entry or stands in tools/lang/same_ok.txt
 *
 * lupdate finds what stands in tr(). What the interface takes out of tables — instruments and their cores, kits,
 * effects, field descriptions, script variables — goes through `trTable`, which remembers a text without an entry. Here
 * all tables are walked, also the rows no test window shows.
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"  // repoRoot
#include "UI/panels/EffectPalette.hpp"
#include "UI/panels/FieldDocs.hpp"
#include "core/DataBackup.hpp"
#include "core/Language.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"

#include <InstrumentModels/Cores.hpp>

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSet>

#include <variant>

namespace language = lumi::core::language;
namespace core_models = lumi::core_models;
using language::trTable;

namespace
{
struct Program
{
    int argc = 1;
    char arg0[17] = "IntegrationTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Program()
    {
        REQUIRE(language::load(app, language::Language::German));
        language::forgetWithoutTranslation();
    }
    ~Program() { (void)language::load(app, language::Language::English); }
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
};

/// The lines of same_ok.txt: `text  # reason`; "\n" in the text stands for a line break.
QSet<QString> sameInBoth()
{
    QFile file(looptest::repoRoot().filePath(QStringLiteral("tools/lang/same_ok.txt")));
    REQUIRE(file.open(QIODevice::ReadOnly));
    QSet<QString> out;
    for (const QString& line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n')))
        if (!line.startsWith(QLatin1Char('#')) && !line.trimmed().isEmpty())
            out.insert(line.section(QStringLiteral("  # "), 0, 0).trimmed().replace(QStringLiteral("\\n"), QStringLiteral("\n")));
    return out;
}

/// What still lacks an entry, one text per line.
std::string missing()
{
    const QSet<QString> same = sameInBoth();
    QStringList out;
    for (const QString& text : language::withoutTranslation())
        if (!same.contains(text.trimmed()) && text.contains(QRegularExpression(QStringLiteral("[A-Za-z]")))) out << text;
    return out.join(QLatin1Char('\n')).toStdString();
}

void translateSpecs(const std::vector<core_models::ParameterSpec>& specs)
{
    for (const core_models::ParameterSpec& spec : specs)
    {
        (void)trTable(spec.title);
        (void)trTable(spec.group);
        (void)trTable(spec.origin);
        for (const std::string& choice : spec.choices) (void)trTable(choice);
        translateSpecs(spec.fields);
    }
}
}  // namespace

TEST_SUITE("Language German")
{
    TEST_CASE("Language German: the cores with their values; choices and sources")
    {
        const Program program;
        for (const std::string& name : core_models::cores().names())
        {
            const core_models::CoreType* type = core_models::cores().type(name);
            REQUIRE(type != nullptr);
            (void)trTable(type->table.title);
            for (const std::string& group : type->table.groups) (void)trTable(group);
            translateSpecs(type->table.values);
        }
        CHECK(missing() == "");
    }

    TEST_CASE("Language German: the bundled instruments and kits")
    {
        const Program program;
        for (const lumi::loop::InstrumentKind& kind : lumi::loop::instrumentKinds()) (void)trTable(kind.title);
        REQUIRE(lumi::loop::instruments().size() > 100);
        for (const lumi::loop::Instrument& instrument : lumi::loop::instruments())
        {
            (void)lumi::loop::shownTitle(instrument);
            (void)lumi::loop::shownDescription(instrument);
            (void)trTable(instrument.genres);
            for (const lumi::loop::Layer& layer : instrument.layers)
                for (const auto& [name, value] : layer.coreValues.fields)
                    if (const auto* curve = std::get_if<core_models::Curve>(&value)) (void)trTable(curve->origin);
        }
        REQUIRE(!lumi::loop::bundledKits().empty());
        for (const lumi::loop::DrumKit& kit : lumi::loop::bundledKits())
        {
            (void)lumi::loop::shownTitle(kit);
            (void)lumi::loop::shownDescription(kit);
        }
        CHECK(missing() == "");
    }

    TEST_CASE("Language German: the effects; their fields and the areas of the backup")
    {
        const Program program;
        for (const lumi::ui::EffectType& type : lumi::ui::effectPalette())
        {
            if (type.isHeader()) (void)lumi::ui::paletteCategoryTitle(type);
            (void)trTable(type.summary);
        }
        const QStringList keys = lumi::multieffect::fielddocs::documentedKeys();
        REQUIRE(keys.size() > 500);
        for (const QString& key : keys)
            CHECK(!lumi::multieffect::fielddocs::tooltip(key.section(QLatin1Char('.'), 0, 0), key.section(QLatin1Char('.'), 1)).isEmpty());
        for (const lumi::core::databackup::Area& area : lumi::core::databackup::areas()) (void)trTable(area.title);
        CHECK(missing() == "");
    }
}
