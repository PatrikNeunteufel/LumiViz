/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  InstrumentBodyTool — rechnet einen Instrumentkoerper aus seinem Bauplan:
 *         Netz, Platte, Moden (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik
 *         S147/S148: BM5 a, BM5-1 a, EG1 a; Stufe 31c-4)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Konsole, ohne Fenster. Bis 31c-4 rechnet es die Moden und meldet sie (Zahl, Zeit, Speicher;
 * auf Wunsch die Frequenzen in eine Textdatei); ab 31c-5 schreibt es den Koerper. Netzgeber und
 * Eigenloeser sind per Schalter waehlbar (`--list` zeigt sie) — jede Umsetzung aus
 * `InstrumentBody/Umsetzungen.hpp`. Der Leser des Bauplans kommt aus `loop/` der App, direkt
 * mitkompiliert (Executables vor Apps).
 ****************************************************************************************
 */

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Body.hpp"
#include "InstrumentBody/AirCavity.hpp"
#include "InstrumentBody/Mobility.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "loop/Koerper.hpp"
#include "loop/KoerperBauplan.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include <algorithm>
#include <chrono>
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#endif

namespace kp = lumi::body;

namespace
{

double spitzeMB()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return static_cast<double>(pmc.PeakWorkingSetSize) / 1048576.0;
#endif
    return -1.0;
}

double seit(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

/// Der Bericht des Pruefsteins (31c-6, PS1 a, KV1 a): je Stegpunkt das Mittel nach MAESSTRO Gl. 12,
/// je Terzband 100 Hz – 5 kHz die Modendichte (gerechnete Moden) und die mittlere Mobilitaet ueber
/// alle Stegpunkte und ueber den Diskant. Die Mobilitaet aus den gerechneten und den gezogenen Moden.
bool schreibeBericht(const kp::Body& koerper, const QString& pfad)
{
    std::vector<kp::ModeInBody> alle = koerper.modes;
    for (kp::ModeInBody& m : kp::drawModes(koerper.statistics, koerper.mainPoints())) alle.push_back(std::move(m));
    QFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    QTextStream aus(&datei);
    aus.setRealNumberPrecision(6);
    aus << "# " << QString::fromStdString(koerper.title) << ": " << koerper.modes.size() << " computed modes up to "
        << koerper.calculation.toHz << " Hz (order " << koerper.calculation.order << "), " << alle.size() - koerper.modes.size()
        << " drawn above\n";
    aus << "# mean mobility per bridge point, MAESSTRO eq. 12 (geometric mean of |Y| 25-5000 Hz, 1 Hz steps), dB re 1 s/kg\n";
    aus << "key\tbridge\tmean_dB\n";
    double summeDb = 0.0;
    for (std::size_t j = 0; j < koerper.bridgeKeys.size(); ++j)
    {
        const double db = kp::meanMobilityDb(alle, j);
        summeDb += db;
        aus << koerper.bridgeKeys[j] << '\t' << koerper.bridgeOf(j) << '\t' << db << '\n';
    }
    std::printf("Mean mobility (eq. 12) over all %zu bridge points: %.2f dB re 1 s/kg\n", koerper.bridgeKeys.size(),
                summeDb / static_cast<double>(std::max<std::size_t>(1, koerper.bridgeKeys.size())));
    std::vector<std::size_t> allePunkte, diskant;
    for (std::size_t j = 0; j < koerper.bridgeKeys.size(); ++j)
    {
        allePunkte.push_back(j);
        if (koerper.bridgeKeys[j] >= kp::kTrebleFrom) diskant.push_back(j);
    }
    aus << "# third-octave bands (IEC 61260, base 10): modal density of the computed modes, mean mobility (geometric, dB re 1 s/kg)"
           " over all bridge points and over the treble (key >= "
        << kp::kTrebleFrom << ")\n";
    aus << "centre_Hz\tfrom_Hz\tto_Hz\tdensity_per_Hz\tall_dB\ttreble_dB\n";
    for (const kp::ThirdOctaveBand& band : kp::thirdOctaveBands(100.0, 5000.0))
    {
        const double dichte = kp::bandDensity(koerper.modes, band);
        const double alleDb = kp::bandMobilityDb(alle, allePunkte, band);
        const double diskantDb = kp::bandMobilityDb(alle, diskant, band);
        aus << band.centerHz << '\t' << band.fromHz << '\t' << band.toHz << '\t' << dichte << '\t' << alleDb << '\t' << diskantDb << '\n';
        std::printf("  %7.0f Hz  density %.4f /Hz  all %.2f dB  treble %.2f dB\n", band.centerHz, dichte, alleDb, diskantDb);
    }
    return true;
}

template <typename Liste>
auto waehle(const Liste& liste, const QString& name) -> decltype(liste.front().get())
{
    if (name.isEmpty()) return liste.front().get();
    for (const auto& e : liste)
        if (QString::fromStdString(e->name()).startsWith(name, Qt::CaseInsensitive)) return e.get();
    return nullptr;
}

}  // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("InstrumentBodyTool"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Computes an instrument body from its plan: mesh, plate, modes."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("plan"), QStringLiteral("The body plan (.lvinstbodyplan)."));
    const QCommandLineOption bisOpt(QStringLiteral("to"), QStringLiteral("Modes up to this frequency in Hz (default 5000)."),
                                    QStringLiteral("Hz"), QStringLiteral("5000"));
    const QCommandLineOption vonOpt(QStringLiteral("from"), QStringLiteral("Modes from this frequency in Hz (default 0)."),
                                    QStringLiteral("Hz"), QStringLiteral("0"));
    const QCommandLineOption netzOpt(QStringLiteral("mesh-to"),
                                     QStringLiteral("Element size for this frequency in Hz (MAESSTRO eq. 1; default: --to)."),
                                     QStringLiteral("Hz"));
    const QCommandLineOption ordnungOpt(QStringLiteral("order"), QStringLiteral("Order k of the elements (default 3)."),
                                        QStringLiteral("k"), QStringLiteral("3"));
    const QCommandLineOption geberOpt(QStringLiteral("mesher"), QStringLiteral("Mesher by name (default: the first, see --list)."),
                                      QStringLiteral("name"));
    const QCommandLineOption loeserOpt(QStringLiteral("solver"),
                                       QStringLiteral("Eigensolver by name (default: the first, see --list)."), QStringLiteral("name"));
    const QCommandLineOption freqOpt(QStringLiteral("frequencies"), QStringLiteral("Write the frequencies, one per line, to this file."),
                                     QStringLiteral("file"));
    const QCommandLineOption listeOpt(QStringLiteral("list"), QStringLiteral("List the meshers and eigensolvers."));
    const QCommandLineOption statOpt(QStringLiteral("statistics-to"),
                                     QStringLiteral("Statistical part above the computed modes up to this frequency in Hz (default 20000; 0 = none)."),
                                     QStringLiteral("Hz"), QStringLiteral("20000"));
    const QCommandLineOption samenOpt(QStringLiteral("seed"), QStringLiteral("Seed of the statistical part (default 1)."),
                                      QStringLiteral("n"), QStringLiteral("1"));
    const QCommandLineOption ausOpt(QStringLiteral("out"),
                                    QStringLiteral("Write the body here (default: next to the plan, .lvinstbody)."), QStringLiteral("file"));
    const QCommandLineOption berichtOpt(QStringLiteral("report"),
                                        QStringLiteral("Write the test report (mobility per bridge point and per third-octave band) "
                                                       "to this file. Given a body (.lvinstbody) instead of a plan, only the report "
                                                       "is written."),
                                        QStringLiteral("file"));
    const QCommandLineOption formenOpt(QStringLiteral("shapes"),
                                       QStringLiteral("Write the mode shapes (deflection w at the mesh nodes, with the triangles) to this "
                                                      "text file — for comparing with pictures of measured modes; meant for few modes."),
                                       QStringLiteral("file"));
    const QCommandLineOption freiOpt(QStringLiteral("free-rim"),
                                     QStringLiteral("Probe only: the rim of the plate is free instead of clamped — for comparing with "
                                                    "measurements on a free soundboard. Use with --from above the rigid-body modes; "
                                                    "the body written this way is not a body for the program."));
    const QCommandLineOption gestuetztOpt(QStringLiteral("supported-rim"),
                                          QStringLiteral("Probe only: the rim is held in w only, both rotations free, instead of clamped — "
                                                         "the lower bound for a rim that gives way."));
    const QCommandLineOption federOpt(QStringLiteral("rim-spring"),
                                      QStringLiteral("Probe only (KQ18): with --supported-rim, a rotational spring along the rim in N "
                                                     "(N m/rad per m), against the slope across the rim."),
                                      QStringLiteral("N"));
    const QCommandLineOption federEndeOpt(QStringLiteral("rim-spring-end"),
                                          QStringLiteral("Probe only (KQ18): the spring at the largest y of the outline; --rim-spring "
                                                         "then holds at the smallest y, and 1/spring runs linearly in y between them."),
                                          QStringLiteral("N"));
    const QCommandLineOption neuSchreibenOpt(QStringLiteral("rewrite"),
                                             QStringLiteral("Given a body (.lvinstbody): read it and write it again in the current "
                                                            "version of the file, without computing anything (to --out, else in place)."));
    parser.addOptions({bisOpt, vonOpt, netzOpt, ordnungOpt, geberOpt, loeserOpt, freqOpt, listeOpt, statOpt, samenOpt, ausOpt, berichtOpt,
                       formenOpt, freiOpt, gestuetztOpt, federOpt, federEndeOpt, neuSchreibenOpt});
    parser.process(app);

    const auto geberListe = kp::meshProviders();
    const auto loeserListe = kp::eigenSolvers();
    if (parser.isSet(listeOpt))
    {
        std::printf("Meshers:\n");
        for (const auto& g : geberListe) std::printf("  %s\n", g->name().c_str());
        std::printf("Eigensolvers:\n");
        for (const auto& l : loeserListe) std::printf("  %s\n", l->name().c_str());
        return 0;
    }
    if (parser.positionalArguments().size() != 1)
    {
        std::fprintf(stderr, "Give one body plan (.lvinstbodyplan); --help lists the options.\n");
        return 2;
    }
    // ein fertiger Koerper: nur der Bericht (31c-6)
    if (parser.positionalArguments().front().endsWith(QLatin1String(lumi::loop::kKoerperEndung), Qt::CaseInsensitive))
    {
        if (!parser.isSet(berichtOpt) && !parser.isSet(neuSchreibenOpt))
        {
            std::fprintf(stderr, "A body needs --report <file> or --rewrite.\n");
            return 2;
        }
        kp::Body koerper;
        bool neuer = false;
        if (!lumi::loop::ladeKoerper(parser.positionalArguments().front(), koerper, &neuer))
        {
            std::fprintf(stderr, neuer ? "The body is from a newer version.\n" : "Could not read the body.\n");
            return 1;
        }
        // KQ25 a (S199): nach einer neuen Fassung der Datei die Koerper neu schreiben, ohne neu zu rechnen
        if (parser.isSet(neuSchreibenOpt))
        {
            const QString ziel = parser.isSet(ausOpt) ? parser.value(ausOpt) : parser.positionalArguments().front();
            if (!lumi::loop::speichereKoerper(koerper, ziel))
            {
                std::fprintf(stderr, "Could not write %s\n", qPrintable(ziel));
                return 1;
            }
            std::printf("Rewritten in version %d: %s\n", kp::kBodyVersion, qPrintable(ziel));
            if (!parser.isSet(berichtOpt)) return 0;
        }
        const auto start = std::chrono::steady_clock::now();
        if (!schreibeBericht(koerper, parser.value(berichtOpt)))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(berichtOpt)));
            return 1;
        }
        std::printf("Report: %s (%.1f s)\n", qPrintable(parser.value(berichtOpt)), seit(start));
        return 0;
    }
    const kp::MeshProvider* geber = waehle(geberListe, parser.value(geberOpt));
    const kp::EigenSolver* loeser = waehle(loeserListe, parser.value(loeserOpt));
    if (!geber || !loeser)
    {
        std::fprintf(stderr, "Unknown mesher or eigensolver; --list shows them.\n");
        return 2;
    }
    const double bisHz = parser.value(bisOpt).toDouble();
    const double vonHz = parser.value(vonOpt).toDouble();
    const double netzHz = parser.isSet(netzOpt) ? parser.value(netzOpt).toDouble() : bisHz;
    const int ordnung = parser.value(ordnungOpt).toInt();

    const auto beginn = std::chrono::steady_clock::now();
    kp::BuildPlan plan;
    bool zuNeu = false;
    if (!lumi::loop::ladeBauplan(parser.positionalArguments().front(), plan, &zuNeu))
    {
        std::fprintf(stderr, zuNeu ? "The body plan is from a newer version.\n" : "Could not read the body plan.\n");
        return 1;
    }
    std::printf("Plan: %s\n", qPrintable(parser.positionalArguments().front()));
    // KQ31-1 a (S206): Leisten uebereinander — der Bauplan sagt, wie sie zaehlen; was verdeckt ist, wird gemeldet
    {
        const bool addieren = plan.ribStacking == kp::RibStacking::Add;
        for (const kp::Overlay& u : kp::overlays(plan))
        {
            if (addieren)
                std::printf("Bars on top of each other (KQ31-1 a, plan: add): '%s' over '%s' on %.1f cm2, heights add (%.1f cm3)%s\n",
                            u.top.c_str(), u.bottom.c_str(), u.area * 1e4, u.volumeM3 * 1e6,
                            u.sameMaterial ? "" : "; DIFFERENT MATERIALS: material and grain of the first count");
            else
                std::printf("WARNING, bars on top of each other (KQ31-1 a, plan: first): '%s' hides '%s' on %.1f cm2 — %.1f cm3 of it "
                            "are not in the computation\n",
                            u.top.c_str(), u.bottom.c_str(), u.area * 1e4, u.volumeM3 * 1e6);
        }
    }

    auto t = std::chrono::steady_clock::now();
    const kp::Mesh netz = geber->createMesh(kp::meshJob(plan, netzHz));
    if (!netz.errorText.empty())
    {
        std::fprintf(stderr, "Mesh: %s\n", netz.errorText.c_str());
        return 1;
    }
    std::printf("Mesh (%s, for %.0f Hz): %zu nodes, %zu triangles, %.2f s\n", geber->name().c_str(), netzHz, netz.nodes.size(),
                netz.triangles.size(), seit(t));

    t = std::chrono::steady_clock::now();
    const kp::LagrangeTriangle element(ordnung);
    // Probe (KQ18): Drehfeder am Rand, am kleinsten y `--rim-spring`, am groessten `--rim-spring-end`, 1/Feder linear in y
    std::function<double(kp::Point2)> feder;
    if (parser.isSet(federOpt))
    {
        const double f0 = parser.value(federOpt).toDouble();
        const double f1 = parser.isSet(federEndeOpt) ? parser.value(federEndeOpt).toDouble() : f0;
        double y0 = 0.0, y1 = 0.0;
        for (std::size_t i = 0; i < plan.plate.outline.size(); ++i)
        {
            const double y = plan.plate.outline[i].y;
            if (i == 0 || y < y0) y0 = y;
            if (i == 0 || y > y1) y1 = y;
        }
        if (f0 > 0.0 && f1 > 0.0)
            feder = [=](kp::Point2 p) {
                const double anteil = y1 > y0 ? std::clamp((p.y - y0) / (y1 - y0), 0.0, 1.0) : 0.0;
                return 1.0 / ((1.0 - anteil) / f0 + anteil / f1);
            };
    }
    // ohne Probe-Schalter gilt der Rand des Bauplans (`rim`, KQ18 a)
    const bool probeRand = parser.isSet(freiOpt) || parser.isSet(gestuetztOpt);
    const kp::PlateSystem s = probeRand ? kp::buildSystem(netz, element, [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); },
                                                           parser.isSet(freiOpt) ? kp::SupportType::Free : kp::SupportType::Supported, feder)
                                          : kp::buildSystem(netz, element, plan);
    if (!probeRand && plan.rim.isElastic())
        std::printf("Rim elastic (KQ18 a): held in w, rotational spring %g N\n", plan.rim.torsionSpring);
    if (!probeRand)
        for (const kp::RimSection& a : plan.rim.sections)
            std::printf("Rim section '%s' (KQ20 a): outline edges %d to %d, spring %g N/m2 against w, %g N against the slope\n",
                        a.name.c_str(), a.edgeFrom, a.edgeTo, a.translationSpring, a.torsionSpring);
    if (parser.isSet(freiOpt)) std::printf("Rim free (--free-rim): a probe, not a body for the program\n");
    if (parser.isSet(gestuetztOpt)) std::printf("Rim supported (--supported-rim): a probe, not a body for the program\n");
    if (feder)
        std::printf("Rim spring (--rim-spring): %g N at the smallest y, %g N at the largest: a probe, not a body for the program\n",
                    feder({0.0, -1e30}), feder({0.0, 1e30}));
    if (!s.errorText.empty())
    {
        std::fprintf(stderr, "Plate: %s\n", s.errorText.c_str());
        return 1;
    }
    std::printf("Plate (%s): %d unknowns, %lld entries per matrix, mass %.3f kg, %.2f s, peak %.0f MB\n", s.element.c_str(), s.k.n,
                static_cast<long long>(s.k.entries()), s.mass, seit(t), spitzeMB());

    // je Mode: Wert an den Stegpunkten, Daempfung, Abstrahlgewicht je Hoerort (31c-5b); die Daempfung
    // je Werkstoff nach dem Anteil der Verformungsenergie (31c-6, DM1 a)
    t = std::chrono::steady_clock::now();
    std::vector<double> werkstoffVerlust;
    for (const kp::Material& m : plan.materials) werkstoffVerlust.push_back(m.lossFactor);
    const kp::DeformationEnergy energie(s, element, [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); },
                                         static_cast<int>(plan.materials.size()));
    kp::Evaluation auswertung(s, element, plan.bridgePoints, plan.listeningPoints, {}, plan.damping, &energie, werkstoffVerlust,
                              plan.plate.outline, plan.backSide);
    // KQ46 a, KQ49 a (S210): Federn an Punkten — in K gesetzt von `baueSystem`, hier ihr Anteil an der Daempfung
    if (!probeRand && !plan.pointSprings.empty())
    {
        auswertung.setPointSprings(s, element, plan.pointSprings);
        double summe = 0.0, mitVerlust = 0.0;
        for (const kp::PointSpring& f : plan.pointSprings)
        {
            summe += f.stiffness;
            if (f.lossFactor > 0.0) mitVerlust += 1.0;
        }
        std::printf("Point springs (KQ46 a): %zu, %.4g N/m in sum, %.0f with a loss factor of their own (KQ49 a)\n",
                    plan.pointSprings.size(), summe, mitVerlust);
    }
    std::printf("Damping law (plan): alpha = %g f^2 + %g f + %g 1/s (eta %.2f %% at 40 Hz, %.2f %% at 1 kHz)\n", plan.damping.a,
                plan.damping.b, plan.damping.c, 100.0 * plan.damping.lossFactor(40.0), 100.0 * plan.damping.lossFactor(1000.0));
    int ausserhalb = 0;
    for (const kp::Sampling& a : auswertung.bridgePoints()) ausserhalb += a.inMesh ? 0 : 1;
    std::printf("Evaluation prepared: %zu bridge points (%d outside the mesh), %zu listening points, %.2f s\n", plan.bridgePoints.size(),
                ausserhalb, plan.listeningPoints.size(), seit(t));
    if (plan.backSide.an())
        std::printf("Backside on (HU4 a): rim depth %.3f m, shadow from %.1f Hz\n", plan.backSide.rimDepth, plan.backSide.shadowHz);
    else
        std::printf("Backside off: plate in a baffle (BM6 a)\n");
    std::vector<kp::ModeInBody> moden;
    double sekundenAuswertung = 0.0;

    kp::EigenJob auftrag;
    auftrag.k = &s.k;
    auftrag.m = &s.m;
    auftrag.fromHz = vonHz;
    auftrag.toHz = bisHz;
    // die Formen (--shapes): je Mode w an den Knoten des Netzes (die Ecken der Dreiecke), gehalten = 0
    const bool mitFormen = parser.isSet(formenOpt);
    std::vector<std::vector<double>> formen;
    std::vector<double> formenHz;
    // mit Hohlraum (F-K1 a): erst alle Moden der Platte sammeln, dann ueber den Luftraum koppeln
    const bool mitHohlraum = plan.cavity.an();
    std::vector<kp::Mode> plattenModen;
    auftrag.jeMode = [&](const kp::Mode& mode) {
        const auto start = std::chrono::steady_clock::now();
        if (mitHohlraum)
        {
            plattenModen.push_back(mode);
            return;
        }
        if (mitFormen)
        {
            std::vector<double> w(netz.nodes.size(), 0.0);
            for (std::size_t q = 0; q < w.size(); ++q)
                if (const int g = s.free[3 * q]; g >= 0) w[q] = mode.form[static_cast<std::size_t>(g)];
            formen.push_back(std::move(w));
            formenHz.push_back(mode.frequencyHz);
        }
        moden.push_back(auswertung.values(mode));
        sekundenAuswertung += seit(start);
    };
    int gemeldet = -1;
    auftrag.keepGoing = [&](double anteil) {
        const int prozent = static_cast<int>(anteil * 100.0);
        if (prozent / 5 != gemeldet / 5)
        {
            gemeldet = prozent;
            std::printf("  %3d %%  %.0f s\n", prozent, seit(beginn));
            std::fflush(stdout);
        }
        return true;
    };
    const kp::EigenResult erg = loeser->solve(auftrag);
    if (!erg.errorText.empty())
    {
        std::fprintf(stderr, "Eigensolver: %s\n", erg.errorText.c_str());
        return 1;
    }
    std::printf("Modes (%s, %.0f to %.0f Hz): %zu (counted %d), %d factorizations (%.1f s), largest residual %.2e "
                "(%d sharpened), %.1f s, peak %.0f MB\n",
                loeser->name().c_str(), vonHz, bisHz, erg.frequenciesHz.size(), erg.inWindow, erg.factorizations,
                erg.decompositionSeconds, erg.largestResidual, erg.refinedCount, erg.seconds, spitzeMB());
    if (mitHohlraum)
    {
        t = std::chrono::steady_clock::now();
        std::sort(plattenModen.begin(), plattenModen.end(), [](const kp::Mode& a, const kp::Mode& b) { return a.frequencyHz < b.frequencyHz; });
        const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
        kp::WithAirCavity ml = kp::withAirCavity(auswertung, plan, kp::Air{}, plattenModen, bisHz);
        if (plan.cavity.fromGeometry())
            // KQ71 a: die Massen der Oeffnungen sind eine Matrix — die Helmholtz-Frequenz aus ihrer Diagonale saege nichts
            std::printf("Cavity (F-K1 a): volume %.4g m^3, %zu openings from their geometry (KQ71 a: pistons in a %s, mass and "
                        "radiation as matrices, inner loss from %zu measured points)",
                        plan.cavity.volumeM3, g.holes.size(), plan.cavity.environment == kp::OpeningEnvironment::Free ? "free field" : "wall",
                        plan.cavity.inner.points.size());
        else
            std::printf("Cavity (F-K1 a): volume %.4g m^3, %zu holes and openings, Helmholtz with rigid walls %.1f Hz (single pressure)",
                        plan.cavity.volumeM3, g.holes.size(), g.helmholtzHz());
        if (plan.cavity.asTube())
            std::printf("; as a tube along y (KQ59 a) with %d longitudinal modes up to %.0f Hz", ml.tubeModes, bisHz);
        std::printf("; plate modes in vacuo:");
        for (std::size_t i = 0; i < std::min<std::size_t>(plattenModen.size(), 5); ++i) std::printf(" %.1f", plattenModen[i].frequencyHz);
        std::printf(" Hz; coupled %zu modes, %.2f s\n", ml.modes.size(), seit(t));
        for (std::size_t i = 0; i < std::min<std::size_t>(ml.modes.size(), 6); ++i)
        {
            std::printf("  coupled %8.2f Hz  air share %.3f", ml.modes[i].frequencyHz, ml.airShare[i]);
            if (i < ml.tubeShare.size()) std::printf(" (along the tube %.3f)", ml.tubeShare[i]);
            std::printf("\n");
        }
        moden = std::move(ml.modes);
        if (mitFormen)
        {
            for (const kp::Mode& mode : ml.shapes)
            {
                std::vector<double> w(netz.nodes.size(), 0.0);
                for (std::size_t q = 0; q < w.size(); ++q)
                    if (const int gr = s.free[3 * q]; gr >= 0) w[q] = mode.form[static_cast<std::size_t>(gr)];
                formen.push_back(std::move(w));
                formenHz.push_back(mode.frequencyHz);
            }
        }
    }
    std::printf("Evaluated %zu modes in %.1f s (within the eigensolver time)\n", moden.size(), sekundenAuswertung);

    // der statistische Teil darueber (31c-5c, ST1 a): Groessen aus der oberen Haelfte des Fensters
    const double statBis = parser.value(statOpt).toDouble();
    kp::StatisticalPart st;
    if (statBis > bisHz)
    {
        const double bandVon = std::max(vonHz, bisHz / 2.0);
        st = kp::estimate(moden, bandVon, bisHz, bisHz, statBis, plan.damping, parser.value(samenOpt).toULongLong(),
                          werkstoffVerlust);
        const auto gezogen = kp::drawModes(st);
        double stegMittel = 0.0;
        for (const double v : st.bridgeSpread) stegMittel += v / static_cast<double>(std::max<std::size_t>(1, st.bridgeSpread.size()));
        std::printf("Statistical part %.0f to %.0f Hz from %d modes in %.0f to %.0f Hz: density %.3f /Hz rising %.2e /Hz^2, "
                    "%zu modes drawn (seed %llu); mean spread at the bridge points %.3g",
                    st.fromHz, st.toHz, st.bandModes, st.bandFromHz, st.bandToHz, st.density, st.rise, gezogen.size(),
                    static_cast<unsigned long long>(st.seed), stegMittel);
        for (std::size_t h = 0; h < st.listeningMagnitude.size(); ++h) std::printf(", |G| %s %.4g", plan.listeningPoints[h].name.c_str(), st.listeningMagnitude[h]);
        std::printf("\n");
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(moden.size(), 5); ++i)
    {
        const kp::ModeInBody& m = moden[i];
        std::printf("  %8.2f Hz  eta %.4f", m.frequencyHz, m.lossFactor);
        for (std::size_t w = 0; w < m.materialShare.size(); ++w)
            std::printf("  %s %.3f", plan.materials[w].name.c_str(), m.materialShare[w]);
        if (m.springShare > 0.0) std::printf("  springs %.3f", m.springShare);
        for (std::size_t h = 0; h < m.radiation.size(); ++h)
            std::printf("  |G| %s %.4g", plan.listeningPoints[h].name.c_str(), std::abs(m.radiation[h]));
        std::printf("\n");
    }

    if (parser.isSet(freqOpt))
    {
        QFile datei(parser.value(freqOpt));
        if (!datei.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(freqOpt)));
            return 1;
        }
        QTextStream aus(&datei);
        aus.setRealNumberPrecision(12);
        for (const double f : erg.frequenciesHz) aus << f << '\n';
        std::printf("Frequencies: %s\n", qPrintable(parser.value(freqOpt)));
    }
    if (mitFormen)
    {
        // Textdatei: Kopfzeile, „nodes N" mit x y je Zeile, „triangles T" mit drei Knoten je Zeile,
        // „modes M", je Mode „mode <Hz>" und eine Zeile mit N Werten w
        QFile datei(parser.value(formenOpt));
        if (!datei.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(formenOpt)));
            return 1;
        }
        QTextStream aus(&datei);
        aus.setRealNumberPrecision(9);
        aus << "lumiviz-body-shapes 1\n";
        aus << "nodes " << netz.nodes.size() << '\n';
        for (const kp::Point2& p : netz.nodes) aus << p.x << ' ' << p.y << '\n';
        aus << "triangles " << netz.triangles.size() << '\n';
        for (const auto& d : netz.triangles) aus << d[0] << ' ' << d[1] << ' ' << d[2] << '\n';
        aus << "modes " << formen.size() << '\n';
        std::vector<std::size_t> folge(formen.size());
        for (std::size_t i = 0; i < folge.size(); ++i) folge[i] = i;
        std::sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) { return formenHz[a] < formenHz[b]; });
        for (const std::size_t i : folge)
        {
            aus << "mode " << formenHz[i] << '\n';
            for (const double w : formen[i]) aus << w << ' ';
            aus << '\n';
        }
        std::printf("Shapes: %s (%zu modes, %zu nodes)\n", qPrintable(parser.value(formenOpt)), formen.size(), netz.nodes.size());
    }

    // der Koerper (31c-5d): neben den Bauplan oder nach --out
    QString ziel = parser.value(ausOpt);
    if (ziel.isEmpty())
    {
        const QFileInfo info(parser.positionalArguments().front());
        ziel = info.absoluteDir().filePath(info.completeBaseName() + QLatin1String(lumi::loop::kKoerperEndung));
    }
    kp::Body koerper;
    koerper.title = plan.title;
    koerper.description = "Computed by InstrumentBodyTool from " + plan.title + ": modes of the plate up to " +
                           std::to_string(static_cast<int>(bisHz)) + " Hz, above them a statistical part.";
    koerper.buildPlan = QFileInfo(parser.positionalArguments().front()).fileName().toStdString();
    koerper.buildPlanFingerprint = lumi::loop::bauplanAbdruck(plan).toStdString();
    koerper.calculation = {kp::kAlgorithmVersion, geber->name(), loeser->name(), ordnung, netzHz, vonHz, bisHz, s.k.n, seit(beginn)};
    for (const kp::BridgePoint& sp : plan.bridgePoints) koerper.bridgeKeys.push_back(sp.key);
    // GZ12 a (S304): leer, wenn alle auf dem Hauptsteg liegen (wie `ausJson` es liest)
    if (std::any_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [](const kp::BridgePoint& sp) { return sp.bridge != 0; }))
        for (const kp::BridgePoint& sp : plan.bridgePoints) koerper.bridgeIndices.push_back(sp.bridge);
    for (const kp::ListeningPoint& h : plan.listeningPoints) koerper.listeningPoints.push_back(h.name);
    for (const kp::Material& m : plan.materials) koerper.materialNames.push_back(m.name);
    koerper.materialLoss = werkstoffVerlust;
    koerper.damping = plan.damping;
    koerper.modes = std::move(moden);
    koerper.statistics = st;
    if (!lumi::loop::speichereKoerper(koerper, ziel))
    {
        std::fprintf(stderr, "Could not write %s\n", qPrintable(ziel));
        return 1;
    }
    std::printf("Body: %s (%.1f MB)\n", qPrintable(ziel), static_cast<double>(QFileInfo(ziel).size()) / 1048576.0);
    if (parser.isSet(berichtOpt))
    {
        if (!schreibeBericht(koerper, parser.value(berichtOpt)))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(berichtOpt)));
            return 1;
        }
        std::printf("Report: %s\n", qPrintable(parser.value(berichtOpt)));
    }
    std::printf("Total %.1f s\n", seit(beginn));
    return 0;
}
