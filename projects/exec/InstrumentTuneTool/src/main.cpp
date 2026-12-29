/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  InstrumentTuneTool — tunes the tuned values of an `.lvinst` and sets their reference
 *         (docs/audio/Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a; stage 34f-3, S177)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Console, no window. Per core layer of the file: read the values according to the table (`loop/CoreFile`), recompute
 * the stale tuned values with the core's tuner (`measurement::tuners()`) (with `--all` every one), remember their
 * fingerprints, with `--reference` set the reference via `core::normalizeByTable`, and write the file. Without a
 * change nothing is written; `--check` never writes and returns 1 if something is stale (like the
 * guard `*Instrument tuning*`). `--threads <n>` limits the pool (`core::setPoolMax`; S243, for long
 * runs such as the table of the round-trip filter of the plucked instruments).
 * A core that is tuned with its body (`CoreType::setBody`, the bowed string; 36-8g) gets the one the layer names
 * (`"body": "lib:<name>"`, from `asset/loop/instrument_bodies`); a missing body is an error. The further bodies of a
 * section (`otherBodies`, 36-9d) are tuned after it, each by itself and without the reference.
 *
 * Written indented with Qt — for the bundled ones, run `python asset/loop/instrument_catalog.py` afterwards, which
 * sets the layout and the header from the catalog (command in `asset/loop/README.md`).
 ****************************************************************************************
 */

#include "InstrumentBody/BodyAtBridge.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"
#include "loop/CoreFile.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

#include <memory>
#include <string>

namespace
{

/// The bridge of the body `link` (`lib:<name>`); `nullptr` = not readable, `file` then says which.
std::unique_ptr<const lumi::core_models::Bridge> bridgeOf(const QString& link, QString& file)
{
    lumi::body::Body body;
    file = lumi::loop::bundledBodyFolder() + QLatin1Char('/') + link.mid(link.indexOf(QLatin1Char(':')) + 1) + QStringLiteral(".lvinstbody");
    if (!lumi::loop::loadBody(file, body)) return nullptr;
    return std::make_unique<const lumi::core_models::Bridge>(lumi::body::bridgeFrom(body));
}

}  // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("InstrumentTuneTool"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Tunes the tuned values of an instrument (.lvinst) and sets its output reference."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("instrument"), QStringLiteral("The instrument (.lvinst)."));
    const QCommandLineOption allOpt(QStringLiteral("all"), QStringLiteral("Tune every tuned value, not only the outdated ones."));
    const QCommandLineOption referenceOpt(QStringLiteral("reference"), QStringLiteral("Set the output reference anew (normalize)."));
    const QCommandLineOption checkOpt(QStringLiteral("check"), QStringLiteral("Write nothing; exit 1 if anything is outdated."));
    const QCommandLineOption threadsOpt(QStringLiteral("threads"), QStringLiteral("At most this many threads (default: as many as the pool allows)."),
                                        QStringLiteral("n"));
    parser.addOptions({allOpt, referenceOpt, checkOpt, threadsOpt});
    parser.process(app);
    QTextStream out(stdout);
    QTextStream errorOut(stderr);
    if (parser.positionalArguments().size() != 1)
    {
        parser.showHelp(2);
    }
    if (parser.isSet(threadsOpt))
    {
        // S243 (34k-9, TH1 a): long runs on CCD2 with fewer threads; the result does not depend on the number
        bool number = false;
        const int n = parser.value(threadsOpt).toInt(&number);
        if (!number || n < 1)
        {
            errorOut << "--threads needs a number of at least 1\n";
            return 2;
        }
        lumi::core_models::setPoolMax(static_cast<unsigned>(n));
    }
    const QString filePath = parser.positionalArguments().front();
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
    {
        errorOut << "cannot read " << filePath << "\n";
        return 2;
    }
    QJsonParseError readError{};
    QJsonObject instrument = QJsonDocument::fromJson(f.readAll(), &readError).object();
    f.close();
    if (readError.error != QJsonParseError::NoError)
    {
        errorOut << filePath << ": " << readError.errorString() << "\n";
        return 2;
    }

    const lumi::core_models::Factory& factory = lumi::core_models::cores();
    bool changed = false, stale = false, errorText = false;
    QJsonArray layers = instrument.value(QStringLiteral("layers")).toArray();
    for (qsizetype i = 0; i < layers.size(); ++i)
    {
        QJsonObject layer = layers[i].toObject();
        if (!layer.contains(QStringLiteral("core"))) continue;
        const std::string core = layer.value(QStringLiteral("core")).toString().toStdString();
        const lumi::core_models::CoreType* type = factory.type(core);
        if (type == nullptr)
        {
            errorOut << "layer " << i << ": unknown core " << QString::fromStdString(core) << "\n";
            errorText = true;
            continue;
        }
        lumi::core_models::Values values = lumi::loop::valuesFromJson(type->table, layer.value(QStringLiteral("coreParams")).toObject());
        std::unique_ptr<const lumi::core_models::Bridge> bridge;
        if (type->setBody)
        {
            if (const QString link = layer.value(QStringLiteral("body")).toString(); !link.isEmpty())
            {
                QString file;
                bridge = bridgeOf(link, file);
                if (bridge == nullptr)
                {
                    errorOut << "layer " << i << ": cannot read the body " << file << "\n";
                    errorText = true;
                    continue;
                }
            }
            type->setBody(values, bridge.get());
        }
        // 36-9d: the further bodies of a section, `values` of the layer with those of the body
        QJsonArray others = type->createWithBodies ? layer.value(QStringLiteral("otherBodies")).toArray() : QJsonArray();
        const lumi::core_models::ParameterTable perBody = lumi::loop::perBodyTable(*type);
        const auto tuneOthers = [&] {
            bool any = false;
            for (qsizetype b = 0; b < others.size(); ++b)
            {
                QJsonObject one = others[b].toObject();
                QString file;
                const std::unique_ptr<const lumi::core_models::Bridge> at = bridgeOf(one.value(QStringLiteral("body")).toString(), file);
                if (at == nullptr)
                {
                    errorOut << "layer " << i << ": cannot read the body " << file << "\n";
                    errorText = true;
                    continue;
                }
                lumi::core_models::Values there =
                    lumi::core_models::withBody(*type, values, lumi::loop::valuesFromJson(perBody, one.value(QStringLiteral("coreParams")).toObject()));
                if (type->setBody) type->setBody(there, at.get());
                if (parser.isSet(checkOpt))
                {
                    for (const std::string& n : lumi::measure::staleValues(factory, core, there))
                    {
                        out << "layer " << i << ", body " << b + 2 << ": " << QString::fromStdString(n) << " outdated\n";
                        stale = true;
                    }
                    continue;
                }
                const lumi::measure::TuningReport r =
                    lumi::measure::tuneAndNormalize(factory, lumi::measure::tuners(), core, there, parser.isSet(allOpt), false, nullptr, at.get());
                for (const std::string& e : r.errorText)
                {
                    errorOut << "layer " << i << ", body " << b + 2 << ": " << QString::fromStdString(e) << "\n";
                    errorText = true;
                }
                for (const std::string& n : r.tuned) out << "layer " << i << ", body " << b + 2 << ": tuned " << QString::fromStdString(n) << "\n";
                if (!r.changed()) continue;
                one[QStringLiteral("coreParams")] = lumi::loop::valuesToJson(perBody, lumi::core_models::perBodyOf(*type, there));
                others[b] = one;
                any = true;
            }
            return any;
        };
        if (parser.isSet(checkOpt))
        {
            (void)tuneOthers();
            for (const std::string& n : lumi::measure::staleValues(factory, core, values))
            {
                out << "layer " << i << ": " << QString::fromStdString(n) << " outdated\n";
                stale = true;
            }
            if (lumi::measure::referenceStale(factory, core, values))
            {
                out << "layer " << i << ": " << QString::fromStdString(type->table.referenceValue) << " outdated\n";
                stale = true;
            }
            continue;
        }
        const lumi::measure::TuningReport b =
            lumi::measure::tuneAndNormalize(factory, lumi::measure::tuners(), core, values, parser.isSet(allOpt), parser.isSet(referenceOpt), nullptr,
                                            bridge.get());
        for (const std::string& e : b.errorText)
        {
            errorOut << "layer " << i << ": " << QString::fromStdString(e) << "\n";
            errorText = true;
        }
        for (const std::string& n : b.tuned) out << "layer " << i << ": tuned " << QString::fromStdString(n) << "\n";
        if (b.withReference && parser.isSet(referenceOpt))
            out << "layer " << i << ": " << QString::fromStdString(type->table.referenceValue) << " " << b.referenceBefore << " -> " << b.reference << "\n";
        const bool otherChanged = tuneOthers();
        if (!b.changed() && !otherChanged) continue;
        if (otherChanged) layer[QStringLiteral("otherBodies")] = others;
        layer[QStringLiteral("coreParams")] = lumi::loop::valuesToJson(type->table, values);
        layers[i] = layer;
        changed = true;
    }
    if (parser.isSet(checkOpt))
    {
        out << (stale ? "outdated\n" : "up to date\n");
        return errorText ? 2 : (stale ? 1 : 0);
    }
    if (errorText) return 2;
    if (!changed)
    {
        out << "nothing to do\n";
        return 0;
    }
    instrument[QStringLiteral("layers")] = layers;
    QSaveFile s(filePath);
    if (!s.open(QIODevice::WriteOnly) || s.write(QJsonDocument(instrument).toJson(QJsonDocument::Indented)) < 0 || !s.commit())
    {
        errorOut << "cannot write " << filePath << "\n";
        return 2;
    }
    out << "written " << filePath << "\n";
    return 0;
}
