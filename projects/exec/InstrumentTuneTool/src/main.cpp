/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  InstrumentTuneTool — stimmt die gestimmten Werte einer `.lvinst` und setzt ihren Bezug
 *         (docs/audio/Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a; Stufe 34f-3, S177)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Konsole, ohne Fenster. Je Kern-Schicht der Datei: die Werte nach der Tafel lesen (`loop/KernDatei`), mit dem
 * Stimmer des Kerns (`messung::stimmer()`) die veralteten gestimmten Werte neu rechnen (mit `--all` jeden), ihre
 * Abdruecke merken, mit `--reference` den Bezug ueber `kern::normiereNachTafel` setzen und die Datei schreiben. Ohne
 * Aenderung wird nichts geschrieben; `--check` schreibt nie und gibt 1 zurueck, wenn etwas veraltet ist (wie der
 * Waechter `*Instrument Stimmen*`). `--threads <n>` begrenzt den Pool (`kern::setzePoolHoechstens`; S243, fuer lange
 * Laeufe wie die Tafel des Umlauf-Filters der gezupften Instrumente).
 *
 * Geschrieben wird mit Qt eingerueckt — fuer die mitgelieferten danach `python asset/loop/instrument_katalog.py`, das
 * die Form und den Kopf aus dem Katalog setzt (Befehl in `asset/loop/README.md`).
 ****************************************************************************************
 */

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/KernDatei.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

#include <string>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("InstrumentTuneTool"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Tunes the tuned values of an instrument (.lvinst) and sets its output reference."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("instrument"), QStringLiteral("The instrument (.lvinst)."));
    const QCommandLineOption allOpt(QStringLiteral("all"), QStringLiteral("Tune every tuned value, not only the outdated ones."));
    const QCommandLineOption referenceOpt(QStringLiteral("reference"), QStringLiteral("Set the output reference anew (normiere)."));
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
        // S243 (34k-9, TH1 a): lange Laeufe auf CCD2 mit weniger Threads; das Ergebnis haengt nicht an der Zahl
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
        lumi::core_models::Values values = lumi::loop::werteAusJson(type->table, layer.value(QStringLiteral("coreParams")).toObject());
        if (parser.isSet(checkOpt))
        {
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
            lumi::measure::tuneAndNormalize(factory, lumi::measure::tuners(), core, values, parser.isSet(allOpt), parser.isSet(referenceOpt));
        for (const std::string& e : b.errorText)
        {
            errorOut << "layer " << i << ": " << QString::fromStdString(e) << "\n";
            errorText = true;
        }
        for (const std::string& n : b.tuned) out << "layer " << i << ": tuned " << QString::fromStdString(n) << "\n";
        if (b.withReference && parser.isSet(referenceOpt))
            out << "layer " << i << ": " << QString::fromStdString(type->table.referenceValue) << " " << b.referenceBefore << " -> " << b.reference << "\n";
        if (!b.changed()) continue;
        layer[QStringLiteral("coreParams")] = lumi::loop::werteAlsJson(type->table, values);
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
