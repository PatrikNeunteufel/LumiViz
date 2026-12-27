/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBowedStrings.cpp
 * @brief  Stage 36-4: the strings of violin, viola, cello and double bass — the table of the round-trip filter
 *         (`werte/bogen_umlauf.json`); docs/audio/Instrumente_IC_Konzept.md §6b, BO7 a, BO8 a, BO9 a
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. The file carries the values of each string next to its entry; the table is
 * written by the probes `docs/modellierung/bogen-saite/proben/2026-12-27_S314_umlauf_*` (about an hour).
 *
 * - Every string of BO9 a is there, tuned to its open key, with one position more than its range.
 * - Read the way the core reads it (`roundTripTableEntries`, `filterAt`), every string keeps UL2 a (3 cents, decay
 *   −30.1 … +26.2 %) at every quarter position.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/RoundTripDesign.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "PluckInstrument.hpp"
#include "TestPaths.hpp"
#include "loop/CoreFile.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace ku = lumi::core_models::roundtrip;
namespace kz = lumi::core_models::pluck;
namespace mu = lumi::measure::roundtrip;

TEST_CASE("InstrumentModels 36-4 table of the bowed strings from werte/bogen_umlauf.json: every position keeps UL2 a")
{
    struct Expected
    {
        std::string instrument;
        std::vector<int> openKeys, positions;  // BO9 a: 24 semitones, the highest string 29 or 27, plus one
    };
    const std::vector<Expected> instruments = {{"violin", {55, 62, 69, 76}, {25, 25, 25, 30}},
                                               {"viola", {48, 55, 62, 69}, {25, 25, 25, 28}},
                                               {"cello", {36, 43, 50, 57}, {25, 25, 25, 28}},
                                               {"bass", {28, 33, 38, 43}, {25, 25, 25, 30}}};
    QFile file(testpaths::qFolder().filePath(QStringLiteral("werte/bogen_umlauf.json")));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const auto table = plucktest::tableOfList();
    for (const Expected& expected : instruments)
    {
        CAPTURE(expected.instrument);
        const QJsonObject instrument = all.value(QString::fromStdString(expected.instrument)).toObject();
        const QJsonArray strings = instrument.value(QStringLiteral("strings")).toArray();
        const auto values = lumi::loop::valuesFromJson(table, instrument);
        const std::vector<kz::RoundTripEntry> entries = kz::roundTripTableEntries(values.list(kz::kRoundTripTable));
        REQUIRE(strings.size() == 4);
        REQUIRE(entries.size() == 4);
        double worstCent = 0.0, worstDecay = 0.0;
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const QJsonObject o = strings.at(static_cast<qsizetype>(i)).toObject();
            const auto number = [&](const char* name) { return o.value(QLatin1String(name)).toDouble(); };
            CAPTURE(i);
            CHECK(entries[i].course == static_cast<int>(i));
            CHECK(o.value(QStringLiteral("openKey")).toInt() == expected.openKeys[i]);
            CHECK(o.value(QStringLiteral("positions")).toInt() == expected.positions[i]);

            ku::StringValues s;
            s.tension = number("tension");
            s.mass = number("mass");
            s.bendingStiffness = number("bendingStiffness");
            s.lossInner = number("lossInner");
            s.lossBending = number("lossBending");
            s.lossAir = number("lossAir");
            const double length = number("scaleLength");
            const double open = std::sqrt(s.tension / s.mass) / (2.0 * length);
            CHECK(open == doctest::Approx(440.0 * std::exp2((expected.openKeys[i] - 69) / 12.0)).epsilon(1e-6));

            ku::StringTable t = entries[i].table;
            t.frets = expected.positions[i];
            t.scaleLength = length;
            CHECK(t.rate == ku::kRate);
            for (int k = 0; k <= 4 * t.frets; ++k)
            {
                const double placement = 0.25 * k;
                CAPTURE(placement);
                const std::optional<ku::RoundTripFilter> f = ku::filterAt(t, s, placement);
                REQUIRE(f);
                mu::RoundTripFilter g = *f;
                const mu::Rating b = mu::rate(s, length * std::exp2(-placement / 12.0), g);
                CHECK(b.holds());
                worstCent = std::max(worstCent, b.centLargest);
                worstDecay = std::max(worstDecay, b.decayLargest);
            }
        }
        MESSAGE(expected.instrument << ": at most " << worstCent << " cents, decay " << worstDecay << " %");
    }
}
