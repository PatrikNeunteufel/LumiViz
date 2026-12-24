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
    const QCommandLineOption alleOpt(QStringLiteral("all"), QStringLiteral("Tune every tuned value, not only the outdated ones."));
    const QCommandLineOption bezugOpt(QStringLiteral("reference"), QStringLiteral("Set the output reference anew (normiere)."));
    const QCommandLineOption pruefOpt(QStringLiteral("check"), QStringLiteral("Write nothing; exit 1 if anything is outdated."));
    const QCommandLineOption threadsOpt(QStringLiteral("threads"), QStringLiteral("At most this many threads (default: as many as the pool allows)."),
                                        QStringLiteral("n"));
    parser.addOptions({alleOpt, bezugOpt, pruefOpt, threadsOpt});
    parser.process(app);
    QTextStream aus(stdout);
    QTextStream fehlerAus(stderr);
    if (parser.positionalArguments().size() != 1)
    {
        parser.showHelp(2);
    }
    if (parser.isSet(threadsOpt))
    {
        // S243 (34k-9, TH1 a): lange Laeufe auf CCD2 mit weniger Threads; das Ergebnis haengt nicht an der Zahl
        bool zahl = false;
        const int n = parser.value(threadsOpt).toInt(&zahl);
        if (!zahl || n < 1)
        {
            fehlerAus << "--threads needs a number of at least 1\n";
            return 2;
        }
        lumi::core_models::setPoolMax(static_cast<unsigned>(n));
    }
    const QString pfad = parser.positionalArguments().front();
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
    {
        fehlerAus << "cannot read " << pfad << "\n";
        return 2;
    }
    QJsonParseError leseFehler{};
    QJsonObject instrument = QJsonDocument::fromJson(f.readAll(), &leseFehler).object();
    f.close();
    if (leseFehler.error != QJsonParseError::NoError)
    {
        fehlerAus << pfad << ": " << leseFehler.errorString() << "\n";
        return 2;
    }

    const lumi::core_models::Factory& fabrik = lumi::core_models::cores();
    bool geaendert = false, veraltet = false, fehler = false;
    QJsonArray schichten = instrument.value(QStringLiteral("layers")).toArray();
    for (qsizetype i = 0; i < schichten.size(); ++i)
    {
        QJsonObject schicht = schichten[i].toObject();
        if (!schicht.contains(QStringLiteral("core"))) continue;
        const std::string kern = schicht.value(QStringLiteral("core")).toString().toStdString();
        const lumi::core_models::CoreType* typ = fabrik.type(kern);
        if (typ == nullptr)
        {
            fehlerAus << "layer " << i << ": unknown core " << QString::fromStdString(kern) << "\n";
            fehler = true;
            continue;
        }
        lumi::core_models::Values werte = lumi::loop::werteAusJson(typ->table, schicht.value(QStringLiteral("coreParams")).toObject());
        if (parser.isSet(pruefOpt))
        {
            for (const std::string& n : lumi::measure::staleValues(fabrik, kern, werte))
            {
                aus << "layer " << i << ": " << QString::fromStdString(n) << " outdated\n";
                veraltet = true;
            }
            if (lumi::measure::referenceStale(fabrik, kern, werte))
            {
                aus << "layer " << i << ": " << QString::fromStdString(typ->table.referenceValue) << " outdated\n";
                veraltet = true;
            }
            continue;
        }
        const lumi::measure::TuningReport b =
            lumi::measure::tuneAndNormalize(fabrik, lumi::measure::tuners(), kern, werte, parser.isSet(alleOpt), parser.isSet(bezugOpt));
        for (const std::string& e : b.errorText)
        {
            fehlerAus << "layer " << i << ": " << QString::fromStdString(e) << "\n";
            fehler = true;
        }
        for (const std::string& n : b.tuned) aus << "layer " << i << ": tuned " << QString::fromStdString(n) << "\n";
        if (b.withReference && parser.isSet(bezugOpt))
            aus << "layer " << i << ": " << QString::fromStdString(typ->table.referenceValue) << " " << b.referenceBefore << " -> " << b.reference << "\n";
        if (!b.changed()) continue;
        schicht[QStringLiteral("coreParams")] = lumi::loop::werteAlsJson(typ->table, werte);
        schichten[i] = schicht;
        geaendert = true;
    }
    if (parser.isSet(pruefOpt))
    {
        aus << (veraltet ? "outdated\n" : "up to date\n");
        return fehler ? 2 : (veraltet ? 1 : 0);
    }
    if (fehler) return 2;
    if (!geaendert)
    {
        aus << "nothing to do\n";
        return 0;
    }
    instrument[QStringLiteral("layers")] = schichten;
    QSaveFile s(pfad);
    if (!s.open(QIODevice::WriteOnly) || s.write(QJsonDocument(instrument).toJson(QJsonDocument::Indented)) < 0 || !s.commit())
    {
        fehlerAus << "cannot write " << pfad << "\n";
        return 2;
    }
    aus << "written " << pfad << "\n";
    return 0;
}
