/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  InstrumentBodyTool — computes an instrument body from its build plan:
 *         mesh, plate, modes (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik
 *         S147/S148: BM5 a, BM5-1 a, EG1 a; stage 31c-4)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Console, no window. Up to 31c-4 it computes the modes and reports them (count, time, memory;
 * on request the frequencies into a text file); from 31c-5 it writes the body. Mesh provider and
 * eigensolver can be selected by switch (`--list` shows them) — every implementation from
 * `InstrumentBody/Conversions.hpp`. The build plan reader comes from the app's `loop/`, compiled
 * in directly (executables before apps).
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

double peakMB()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return static_cast<double>(pmc.PeakWorkingSetSize) / 1048576.0;
#endif
    return -1.0;
}

double since(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

/// The report of the touchstone (31c-6, PS1 a, KV1 a): per bridge point the mean according to MAESSTRO eq. 12,
/// per third-octave band 100 Hz – 5 kHz the modal density (computed modes) and the mean mobility over
/// all bridge points and over the treble. The mobility from the computed and from the drawn modes.
bool writeReport(const kp::Body& body, const QString& filePath)
{
    std::vector<kp::ModeInBody> all = body.modes;
    for (kp::ModeInBody& m : kp::drawModes(body.statistics, body.mainPoints())) all.push_back(std::move(m));
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    QTextStream out(&file);
    out.setRealNumberPrecision(6);
    out << "# " << QString::fromStdString(body.title) << ": " << body.modes.size() << " computed modes up to "
        << body.calculation.toHz << " Hz (order " << body.calculation.order << "), " << all.size() - body.modes.size()
        << " drawn above\n";
    out << "# mean mobility per bridge point, MAESSTRO eq. 12 (geometric mean of |Y| 25-5000 Hz, 1 Hz steps), dB re 1 s/kg\n";
    out << "key\tbridge\tmean_dB\n";
    double sumDb = 0.0;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
    {
        const double db = kp::meanMobilityDb(all, j);
        sumDb += db;
        out << body.bridgeKeys[j] << '\t' << body.bridgeOf(j) << '\t' << db << '\n';
    }
    std::printf("Mean mobility (eq. 12) over all %zu bridge points: %.2f dB re 1 s/kg\n", body.bridgeKeys.size(),
                sumDb / static_cast<double>(std::max<std::size_t>(1, body.bridgeKeys.size())));
    std::vector<std::size_t> allPoints, treble;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
    {
        allPoints.push_back(j);
        if (body.bridgeKeys[j] >= kp::kTrebleFrom) treble.push_back(j);
    }
    out << "# third-octave bands (IEC 61260, base 10): modal density of the computed modes, mean mobility (geometric, dB re 1 s/kg)"
           " over all bridge points and over the treble (key >= "
        << kp::kTrebleFrom << ")\n";
    out << "centre_Hz\tfrom_Hz\tto_Hz\tdensity_per_Hz\tall_dB\ttreble_dB\n";
    for (const kp::ThirdOctaveBand& band : kp::thirdOctaveBands(100.0, 5000.0))
    {
        const double density = kp::bandDensity(body.modes, band);
        const double allDb = kp::bandMobilityDb(all, allPoints, band);
        const double trebleDb = kp::bandMobilityDb(all, treble, band);
        out << band.centerHz << '\t' << band.fromHz << '\t' << band.toHz << '\t' << density << '\t' << allDb << '\t' << trebleDb << '\n';
        std::printf("  %7.0f Hz  density %.4f /Hz  all %.2f dB  treble %.2f dB\n", band.centerHz, density, allDb, trebleDb);
    }
    return true;
}

template <typename List>
auto select(const List& list, const QString& name) -> decltype(list.front().get())
{
    if (name.isEmpty()) return list.front().get();
    for (const auto& e : list)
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
    const QCommandLineOption toOpt(QStringLiteral("to"), QStringLiteral("Modes up to this frequency in Hz (default 5000)."),
                                    QStringLiteral("Hz"), QStringLiteral("5000"));
    const QCommandLineOption fromOpt(QStringLiteral("from"), QStringLiteral("Modes from this frequency in Hz (default 0)."),
                                    QStringLiteral("Hz"), QStringLiteral("0"));
    const QCommandLineOption meshOption(QStringLiteral("mesh-to"),
                                     QStringLiteral("Element size for this frequency in Hz (MAESSTRO eq. 1; default: --to)."),
                                     QStringLiteral("Hz"));
    const QCommandLineOption orderOpt(QStringLiteral("order"), QStringLiteral("Order k of the elements (default 3)."),
                                        QStringLiteral("k"), QStringLiteral("3"));
    const QCommandLineOption providerOpt(QStringLiteral("mesher"), QStringLiteral("Mesher by name (default: the first, see --list)."),
                                      QStringLiteral("name"));
    const QCommandLineOption solverOpt(QStringLiteral("solver"),
                                       QStringLiteral("Eigensolver by name (default: the first, see --list)."), QStringLiteral("name"));
    const QCommandLineOption freqOpt(QStringLiteral("frequencies"), QStringLiteral("Write the frequencies, one per line, to this file."),
                                     QStringLiteral("file"));
    const QCommandLineOption listOpt(QStringLiteral("list"), QStringLiteral("List the meshers and eigensolvers."));
    const QCommandLineOption statOpt(QStringLiteral("statistics-to"),
                                     QStringLiteral("Statistical part above the computed modes up to this frequency in Hz (default 20000; 0 = none)."),
                                     QStringLiteral("Hz"), QStringLiteral("20000"));
    const QCommandLineOption seedOpt(QStringLiteral("seed"), QStringLiteral("Seed of the statistical part (default 1)."),
                                      QStringLiteral("n"), QStringLiteral("1"));
    const QCommandLineOption outOpt(QStringLiteral("out"),
                                    QStringLiteral("Write the body here (default: next to the plan, .lvinstbody)."), QStringLiteral("file"));
    const QCommandLineOption reportOpt(QStringLiteral("report"),
                                        QStringLiteral("Write the test report (mobility per bridge point and per third-octave band) "
                                                       "to this file. Given a body (.lvinstbody) instead of a plan, only the report "
                                                       "is written."),
                                        QStringLiteral("file"));
    const QCommandLineOption shapesOpt(QStringLiteral("shapes"),
                                       QStringLiteral("Write the mode shapes (deflection w at the mesh nodes, with the triangles) to this "
                                                      "text file — for comparing with pictures of measured modes; meant for few modes."),
                                       QStringLiteral("file"));
    const QCommandLineOption freeOpt(QStringLiteral("free-rim"),
                                     QStringLiteral("Probe only: the rim of the plate is free instead of clamped — for comparing with "
                                                    "measurements on a free soundboard. Use with --from above the rigid-body modes; "
                                                    "the body written this way is not a body for the program."));
    const QCommandLineOption supportedOpt(QStringLiteral("supported-rim"),
                                          QStringLiteral("Probe only: the rim is held in w only, both rotations free, instead of clamped — "
                                                         "the lower bound for a rim that gives way."));
    const QCommandLineOption springOpt(QStringLiteral("rim-spring"),
                                      QStringLiteral("Probe only (KQ18): with --supported-rim, a rotational spring along the rim in N "
                                                     "(N m/rad per m), against the slope across the rim."),
                                      QStringLiteral("N"));
    const QCommandLineOption springEndOpt(QStringLiteral("rim-spring-end"),
                                          QStringLiteral("Probe only (KQ18): the spring at the largest y of the outline; --rim-spring "
                                                         "then holds at the smallest y, and 1/spring runs linearly in y between them."),
                                          QStringLiteral("N"));
    const QCommandLineOption rewriteOpt(QStringLiteral("rewrite"),
                                             QStringLiteral("Given a body (.lvinstbody): read it and write it again in the current "
                                                            "version of the file, without computing anything (to --out, else in place)."));
    parser.addOptions({toOpt, fromOpt, meshOption, orderOpt, providerOpt, solverOpt, freqOpt, listOpt, statOpt, seedOpt, outOpt, reportOpt,
                       shapesOpt, freeOpt, supportedOpt, springOpt, springEndOpt, rewriteOpt});
    parser.process(app);

    const auto providerList = kp::meshProviders();
    const auto solverList = kp::eigenSolvers();
    if (parser.isSet(listOpt))
    {
        std::printf("Meshers:\n");
        for (const auto& g : providerList) std::printf("  %s\n", g->name().c_str());
        std::printf("Eigensolvers:\n");
        for (const auto& l : solverList) std::printf("  %s\n", l->name().c_str());
        return 0;
    }
    if (parser.positionalArguments().size() != 1)
    {
        std::fprintf(stderr, "Give one body plan (.lvinstbodyplan); --help lists the options.\n");
        return 2;
    }
    // a finished body: only the report (31c-6)
    if (parser.positionalArguments().front().endsWith(QLatin1String(lumi::loop::kKoerperEndung), Qt::CaseInsensitive))
    {
        if (!parser.isSet(reportOpt) && !parser.isSet(rewriteOpt))
        {
            std::fprintf(stderr, "A body needs --report <file> or --rewrite.\n");
            return 2;
        }
        kp::Body body;
        bool newer = false;
        if (!lumi::loop::ladeKoerper(parser.positionalArguments().front(), body, &newer))
        {
            std::fprintf(stderr, newer ? "The body is from a newer version.\n" : "Could not read the body.\n");
            return 1;
        }
        // KQ25 a (S199): after a new version of the file, rewrite the bodies without recomputing
        if (parser.isSet(rewriteOpt))
        {
            const QString target = parser.isSet(outOpt) ? parser.value(outOpt) : parser.positionalArguments().front();
            if (!lumi::loop::speichereKoerper(body, target))
            {
                std::fprintf(stderr, "Could not write %s\n", qPrintable(target));
                return 1;
            }
            std::printf("Rewritten in version %d: %s\n", kp::kBodyVersion, qPrintable(target));
            if (!parser.isSet(reportOpt)) return 0;
        }
        const auto start = std::chrono::steady_clock::now();
        if (!writeReport(body, parser.value(reportOpt)))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(reportOpt)));
            return 1;
        }
        std::printf("Report: %s (%.1f s)\n", qPrintable(parser.value(reportOpt)), since(start));
        return 0;
    }
    const kp::MeshProvider* provider = select(providerList, parser.value(providerOpt));
    const kp::EigenSolver* solver = select(solverList, parser.value(solverOpt));
    if (!provider || !solver)
    {
        std::fprintf(stderr, "Unknown mesher or eigensolver; --list shows them.\n");
        return 2;
    }
    const double toHz = parser.value(toOpt).toDouble();
    const double fromHz = parser.value(fromOpt).toDouble();
    const double meshHz = parser.isSet(meshOption) ? parser.value(meshOption).toDouble() : toHz;
    const int order = parser.value(orderOpt).toInt();

    const auto start = std::chrono::steady_clock::now();
    kp::BuildPlan plan;
    bool tooNew = false;
    if (!lumi::loop::ladeBauplan(parser.positionalArguments().front(), plan, &tooNew))
    {
        std::fprintf(stderr, tooNew ? "The body plan is from a newer version.\n" : "Could not read the body plan.\n");
        return 1;
    }
    std::printf("Plan: %s\n", qPrintable(parser.positionalArguments().front()));
    // KQ31-1 a (S206): ribs on top of each other — the build plan says how they count; whatever is covered is reported
    {
        const bool addUp = plan.ribStacking == kp::RibStacking::Add;
        for (const kp::Overlay& u : kp::overlays(plan))
        {
            if (addUp)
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
    const kp::Mesh mesh = provider->createMesh(kp::meshJob(plan, meshHz));
    if (!mesh.errorText.empty())
    {
        std::fprintf(stderr, "Mesh: %s\n", mesh.errorText.c_str());
        return 1;
    }
    std::printf("Mesh (%s, for %.0f Hz): %zu nodes, %zu triangles, %.2f s\n", provider->name().c_str(), meshHz, mesh.nodes.size(),
                mesh.triangles.size(), since(t));

    t = std::chrono::steady_clock::now();
    const kp::LagrangeTriangle element(order);
    // Probe (KQ18): torsion spring at the rim, `--rim-spring` at the smallest y, `--rim-spring-end` at the largest,
    // 1/spring linear in y
    std::function<double(kp::Point2)> spring;
    if (parser.isSet(springOpt))
    {
        const double f0 = parser.value(springOpt).toDouble();
        const double f1 = parser.isSet(springEndOpt) ? parser.value(springEndOpt).toDouble() : f0;
        double y0 = 0.0, y1 = 0.0;
        for (std::size_t i = 0; i < plan.plate.outline.size(); ++i)
        {
            const double y = plan.plate.outline[i].y;
            if (i == 0 || y < y0) y0 = y;
            if (i == 0 || y > y1) y1 = y;
        }
        if (f0 > 0.0 && f1 > 0.0)
            spring = [=](kp::Point2 p) {
                const double share = y1 > y0 ? std::clamp((p.y - y0) / (y1 - y0), 0.0, 1.0) : 0.0;
                return 1.0 / ((1.0 - share) / f0 + share / f1);
            };
    }
    // without the probe switch the rim of the build plan applies (`rim`, KQ18 a)
    const bool probeRim = parser.isSet(freeOpt) || parser.isSet(supportedOpt);
    const kp::PlateSystem s = probeRim ? kp::buildSystem(mesh, element, [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); },
                                                           parser.isSet(freeOpt) ? kp::SupportType::Free : kp::SupportType::Supported, spring)
                                          : kp::buildSystem(mesh, element, plan);
    if (!probeRim && plan.rim.isElastic())
        std::printf("Rim elastic (KQ18 a): held in w, rotational spring %g N\n", plan.rim.torsionSpring);
    if (!probeRim)
        for (const kp::RimSection& a : plan.rim.sections)
            std::printf("Rim section '%s' (KQ20 a): outline edges %d to %d, spring %g N/m2 against w, %g N against the slope\n",
                        a.name.c_str(), a.edgeFrom, a.edgeTo, a.translationSpring, a.torsionSpring);
    if (parser.isSet(freeOpt)) std::printf("Rim free (--free-rim): a probe, not a body for the program\n");
    if (parser.isSet(supportedOpt)) std::printf("Rim supported (--supported-rim): a probe, not a body for the program\n");
    if (spring)
        std::printf("Rim spring (--rim-spring): %g N at the smallest y, %g N at the largest: a probe, not a body for the program\n",
                    spring({0.0, -1e30}), spring({0.0, 1e30}));
    if (!s.errorText.empty())
    {
        std::fprintf(stderr, "Plate: %s\n", s.errorText.c_str());
        return 1;
    }
    std::printf("Plate (%s): %d unknowns, %lld entries per matrix, mass %.3f kg, %.2f s, peak %.0f MB\n", s.element.c_str(), s.k.n,
                static_cast<long long>(s.k.entries()), s.mass, since(t), peakMB());

    // per mode: value at the bridge points, damping, radiation weight per listening point (31c-5b); the damping
    // per material by its share of the strain energy (31c-6, DM1 a)
    t = std::chrono::steady_clock::now();
    std::vector<double> materialLoss;
    for (const kp::Material& m : plan.materials) materialLoss.push_back(m.lossFactor);
    const kp::DeformationEnergy energy(s, element, [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); },
                                         static_cast<int>(plan.materials.size()));
    kp::Evaluation evaluation(s, element, plan.bridgePoints, plan.listeningPoints, {}, plan.damping, &energy, materialLoss,
                              plan.plate.outline, plan.backSide);
    // KQ46 a, KQ49 a (S210): springs at points — put into K by `buildSystem`, here their share of the damping
    if (!probeRim && !plan.pointSprings.empty())
    {
        evaluation.setPointSprings(s, element, plan.pointSprings);
        double sum = 0.0, withLoss = 0.0;
        for (const kp::PointSpring& f : plan.pointSprings)
        {
            sum += f.stiffness;
            if (f.lossFactor > 0.0) withLoss += 1.0;
        }
        std::printf("Point springs (KQ46 a): %zu, %.4g N/m in sum, %.0f with a loss factor of their own (KQ49 a)\n",
                    plan.pointSprings.size(), sum, withLoss);
    }
    std::printf("Damping law (plan): alpha = %g f^2 + %g f + %g 1/s (eta %.2f %% at 40 Hz, %.2f %% at 1 kHz)\n", plan.damping.a,
                plan.damping.b, plan.damping.c, 100.0 * plan.damping.lossFactor(40.0), 100.0 * plan.damping.lossFactor(1000.0));
    int outside = 0;
    for (const kp::Sampling& a : evaluation.bridgePoints()) outside += a.inMesh ? 0 : 1;
    std::printf("Evaluation prepared: %zu bridge points (%d outside the mesh), %zu listening points, %.2f s\n", plan.bridgePoints.size(),
                outside, plan.listeningPoints.size(), since(t));
    if (plan.backSide.an())
        std::printf("Backside on (HU4 a): rim depth %.3f m, shadow from %.1f Hz\n", plan.backSide.rimDepth, plan.backSide.shadowHz);
    else
        std::printf("Backside off: plate in a baffle (BM6 a)\n");
    std::vector<kp::ModeInBody> modes;
    double evaluationSeconds = 0.0;

    kp::EigenJob job;
    job.k = &s.k;
    job.m = &s.m;
    job.fromHz = fromHz;
    job.toHz = toHz;
    // the shapes (--shapes): per mode, w at the nodes of the mesh (the corners of the triangles), held = 0
    const bool withShapes = parser.isSet(shapesOpt);
    std::vector<std::vector<double>> shapes;
    std::vector<double> shapesHz;
    // with cavity (F-K1 a): first collect all modes of the plate, then couple them through the air cavity
    const bool withCavity = plan.cavity.an();
    std::vector<kp::Mode> plateModes;
    job.jeMode = [&](const kp::Mode& mode) {
        const auto start = std::chrono::steady_clock::now();
        if (withCavity)
        {
            plateModes.push_back(mode);
            return;
        }
        if (withShapes)
        {
            std::vector<double> w(mesh.nodes.size(), 0.0);
            for (std::size_t q = 0; q < w.size(); ++q)
                if (const int g = s.free[3 * q]; g >= 0) w[q] = mode.form[static_cast<std::size_t>(g)];
            shapes.push_back(std::move(w));
            shapesHz.push_back(mode.frequencyHz);
        }
        modes.push_back(evaluation.values(mode));
        evaluationSeconds += since(start);
    };
    int reported = -1;
    job.keepGoing = [&](double share) {
        const int percent = static_cast<int>(share * 100.0);
        if (percent / 5 != reported / 5)
        {
            reported = percent;
            std::printf("  %3d %%  %.0f s\n", percent, since(start));
            std::fflush(stdout);
        }
        return true;
    };
    const kp::EigenResult result = solver->solve(job);
    if (!result.errorText.empty())
    {
        std::fprintf(stderr, "Eigensolver: %s\n", result.errorText.c_str());
        return 1;
    }
    std::printf("Modes (%s, %.0f to %.0f Hz): %zu (counted %d), %d factorizations (%.1f s), largest residual %.2e "
                "(%d sharpened), %.1f s, peak %.0f MB\n",
                solver->name().c_str(), fromHz, toHz, result.frequenciesHz.size(), result.inWindow, result.factorizations,
                result.decompositionSeconds, result.largestResidual, result.refinedCount, result.seconds, peakMB());
    if (withCavity)
    {
        t = std::chrono::steady_clock::now();
        std::sort(plateModes.begin(), plateModes.end(), [](const kp::Mode& a, const kp::Mode& b) { return a.frequencyHz < b.frequencyHz; });
        const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
        kp::WithAirCavity ml = kp::withAirCavity(evaluation, plan, kp::Air{}, plateModes, toHz);
        if (plan.cavity.fromGeometry())
            // KQ71 a: the masses of the openings are a matrix — the Helmholtz frequency from its diagonal would mean
            // nothing
            std::printf("Cavity (F-K1 a): volume %.4g m^3, %zu openings from their geometry (KQ71 a: pistons in a %s, mass and "
                        "radiation as matrices, inner loss from %zu measured points)",
                        plan.cavity.volumeM3, g.holes.size(), plan.cavity.environment == kp::OpeningEnvironment::Free ? "free field" : "wall",
                        plan.cavity.inner.points.size());
        else
            std::printf("Cavity (F-K1 a): volume %.4g m^3, %zu holes and openings, Helmholtz with rigid walls %.1f Hz (single pressure)",
                        plan.cavity.volumeM3, g.holes.size(), g.helmholtzHz());
        if (plan.cavity.asTube())
            std::printf("; as a tube along y (KQ59 a) with %d longitudinal modes up to %.0f Hz", ml.tubeModes, toHz);
        std::printf("; plate modes in vacuo:");
        for (std::size_t i = 0; i < std::min<std::size_t>(plateModes.size(), 5); ++i) std::printf(" %.1f", plateModes[i].frequencyHz);
        std::printf(" Hz; coupled %zu modes, %.2f s\n", ml.modes.size(), since(t));
        for (std::size_t i = 0; i < std::min<std::size_t>(ml.modes.size(), 6); ++i)
        {
            std::printf("  coupled %8.2f Hz  air share %.3f", ml.modes[i].frequencyHz, ml.airShare[i]);
            if (i < ml.tubeShare.size()) std::printf(" (along the tube %.3f)", ml.tubeShare[i]);
            std::printf("\n");
        }
        modes = std::move(ml.modes);
        if (withShapes)
        {
            for (const kp::Mode& mode : ml.shapes)
            {
                std::vector<double> w(mesh.nodes.size(), 0.0);
                for (std::size_t q = 0; q < w.size(); ++q)
                    if (const int gr = s.free[3 * q]; gr >= 0) w[q] = mode.form[static_cast<std::size_t>(gr)];
                shapes.push_back(std::move(w));
                shapesHz.push_back(mode.frequencyHz);
            }
        }
    }
    std::printf("Evaluated %zu modes in %.1f s (within the eigensolver time)\n", modes.size(), evaluationSeconds);

    // the statistical part above it (31c-5c, ST1 a): quantities from the upper half of the window
    const double statTo = parser.value(statOpt).toDouble();
    kp::StatisticalPart st;
    if (statTo > toHz)
    {
        const double bandFrom = std::max(fromHz, toHz / 2.0);
        st = kp::estimate(modes, bandFrom, toHz, toHz, statTo, plan.damping, parser.value(seedOpt).toULongLong(),
                          materialLoss);
        const auto drawn = kp::drawModes(st);
        double bridgeMean = 0.0;
        for (const double v : st.bridgeSpread) bridgeMean += v / static_cast<double>(std::max<std::size_t>(1, st.bridgeSpread.size()));
        std::printf("Statistical part %.0f to %.0f Hz from %d modes in %.0f to %.0f Hz: density %.3f /Hz rising %.2e /Hz^2, "
                    "%zu modes drawn (seed %llu); mean spread at the bridge points %.3g",
                    st.fromHz, st.toHz, st.bandModes, st.bandFromHz, st.bandToHz, st.density, st.rise, drawn.size(),
                    static_cast<unsigned long long>(st.seed), bridgeMean);
        for (std::size_t h = 0; h < st.listeningMagnitude.size(); ++h) std::printf(", |G| %s %.4g", plan.listeningPoints[h].name.c_str(), st.listeningMagnitude[h]);
        std::printf("\n");
    }
    for (std::size_t i = 0; i < std::min<std::size_t>(modes.size(), 5); ++i)
    {
        const kp::ModeInBody& m = modes[i];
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
        QFile file(parser.value(freqOpt));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(freqOpt)));
            return 1;
        }
        QTextStream out(&file);
        out.setRealNumberPrecision(12);
        for (const double f : result.frequenciesHz) out << f << '\n';
        std::printf("Frequencies: %s\n", qPrintable(parser.value(freqOpt)));
    }
    if (withShapes)
    {
        // Text file: header line, "nodes N" with x y per line, "triangles T" with three nodes per line,
        // "modes M", per mode "mode <Hz>" and one line with N values w
        QFile file(parser.value(shapesOpt));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(shapesOpt)));
            return 1;
        }
        QTextStream out(&file);
        out.setRealNumberPrecision(9);
        out << "lumiviz-body-shapes 1\n";
        out << "nodes " << mesh.nodes.size() << '\n';
        for (const kp::Point2& p : mesh.nodes) out << p.x << ' ' << p.y << '\n';
        out << "triangles " << mesh.triangles.size() << '\n';
        for (const auto& d : mesh.triangles) out << d[0] << ' ' << d[1] << ' ' << d[2] << '\n';
        out << "modes " << shapes.size() << '\n';
        std::vector<std::size_t> sequence(shapes.size());
        for (std::size_t i = 0; i < sequence.size(); ++i) sequence[i] = i;
        std::sort(sequence.begin(), sequence.end(), [&](std::size_t a, std::size_t b) { return shapesHz[a] < shapesHz[b]; });
        for (const std::size_t i : sequence)
        {
            out << "mode " << shapesHz[i] << '\n';
            for (const double w : shapes[i]) out << w << ' ';
            out << '\n';
        }
        std::printf("Shapes: %s (%zu modes, %zu nodes)\n", qPrintable(parser.value(shapesOpt)), shapes.size(), mesh.nodes.size());
    }

    // the body (31c-5d): next to the build plan or to --out
    QString target = parser.value(outOpt);
    if (target.isEmpty())
    {
        const QFileInfo info(parser.positionalArguments().front());
        target = info.absoluteDir().filePath(info.completeBaseName() + QLatin1String(lumi::loop::kKoerperEndung));
    }
    kp::Body body;
    body.title = plan.title;
    body.description = "Computed by InstrumentBodyTool from " + plan.title + ": modes of the plate up to " +
                           std::to_string(static_cast<int>(toHz)) + " Hz, above them a statistical part.";
    body.buildPlan = QFileInfo(parser.positionalArguments().front()).fileName().toStdString();
    body.buildPlanFingerprint = lumi::loop::bauplanAbdruck(plan).toStdString();
    body.calculation = {kp::kAlgorithmVersion, provider->name(), solver->name(), order, meshHz, fromHz, toHz, s.k.n, since(start)};
    for (const kp::BridgePoint& sp : plan.bridgePoints) body.bridgeKeys.push_back(sp.key);
    // GZ12 a (S304): empty if all lie on the main bridge (as `fromJson` reads it)
    if (std::any_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [](const kp::BridgePoint& sp) { return sp.bridge != 0; }))
        for (const kp::BridgePoint& sp : plan.bridgePoints) body.bridgeIndices.push_back(sp.bridge);
    for (const kp::ListeningPoint& h : plan.listeningPoints) body.listeningPoints.push_back(h.name);
    for (const kp::Material& m : plan.materials) body.materialNames.push_back(m.name);
    body.materialLoss = materialLoss;
    body.damping = plan.damping;
    body.modes = std::move(modes);
    body.statistics = st;
    if (!lumi::loop::speichereKoerper(body, target))
    {
        std::fprintf(stderr, "Could not write %s\n", qPrintable(target));
        return 1;
    }
    std::printf("Body: %s (%.1f MB)\n", qPrintable(target), static_cast<double>(QFileInfo(target).size()) / 1048576.0);
    if (parser.isSet(reportOpt))
    {
        if (!writeReport(body, parser.value(reportOpt)))
        {
            std::fprintf(stderr, "Could not write %s\n", qPrintable(parser.value(reportOpt)));
            return 1;
        }
        std::printf("Report: %s\n", qPrintable(parser.value(reportOpt)));
    }
    std::printf("Total %.1f s\n", since(start));
    return 0;
}
