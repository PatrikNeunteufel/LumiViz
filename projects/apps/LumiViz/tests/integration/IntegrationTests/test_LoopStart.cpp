/**
 * @file test_LoopStart.cpp
 * @brief Messfall (S253): wie lange wartet ein Loop im Loop-Panel, bis er klingt?
 *
 * Der Spieler beginnt heute erst, wenn jeder Klang des Loops gerechnet ist (H2 a); der Tonauftrag rechnet die Klaenge
 * in der Reihenfolge von `klangNamen` auf `Tonauftrag::rechenThreads()` Threads. Der Messfall rechnet je Loop alle
 * Klaenge (auf `LUMIVIZ_START_THREADS`, Vorgabe 8), liest je Klang die Rechenzeit aus dem Tonspeicher und seinen ersten
 * Einsatz aus `plane`, und rechnet daraus fuer T Threads:
 *
 * - **heute:** Ende des letzten Klangs bei Liste in der Reihenfolge der Namen (der Start wartet darauf);
 * - **nach Einsatz:** die Klaenge nach ihrem ersten Einsatz geordnet; Start, sobald jeder Klang vor seinem Einsatz fertig
 *   ist — Wartezeit = max(0, max_i(Ende_i − Einsatz_i));
 * - die Untergrenzen: Arbeit / T und der laengste Klang (bei einem Klang ganz am Anfang wartet jeder Weg auf ihn).
 *
 * `LUMIVIZ_START_MESSUNG=<datei.md>` schreibt den Bericht, `LUMIVIZ_START_LOOPS=<pfad,...>` waehlt die Loops (relativ
 * zu `asset/loop/modelled_instruments/`, Vorgabe: die sechs Loops der gezupften Saiten und `full/nocturne_demo`).
 * Ohne Variable nur eine Meldung. Startet vom Projekt-Root.
 */
#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTextStream>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

struct SoundTime
{
    QString name;
    double computeS = 0.0;
    double onsetS = std::numeric_limits<double>::infinity();  ///< erster Einsatz im Durchlauf
};

/// Liste auf `threads` Threads: jeder freie Thread nimmt den naechsten Klang; das Ende je Klang (s).
std::vector<double> distribute(const std::vector<SoundTime>& sounds, const std::vector<std::size_t>& sequence, int threads)
{
    std::priority_queue<double, std::vector<double>, std::greater<>> free;
    for (int t = 0; t < threads; ++t) free.push(0.0);
    std::vector<double> end(sounds.size(), 0.0);
    for (const std::size_t i : sequence)
    {
        const double ab = free.top();
        free.pop();
        end[i] = ab + sounds[i].computeS;
        free.push(end[i]);
    }
    return end;
}

QString number(double value, int positions = 1)
{
    return QString::number(value, 'f', positions);
}

}  // namespace

TEST_CASE("Loop start S253: waiting time until the first tone (measurement case)")
{
    const QByteArray target = qgetenv("LUMIVIZ_START_MESSUNG");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_START_MESSUNG=<datei.md> measures the waiting time of the example loops (compute time per sound)");
        return;
    }
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    const int measurementThreads = std::max(1, qEnvironmentVariableIntValue("LUMIVIZ_START_THREADS") > 0
                                            ? qEnvironmentVariableIntValue("LUMIVIZ_START_THREADS")
                                            : 8);
    QStringList loops = QString::fromLocal8Bit(qgetenv("LUMIVIZ_START_LOOPS")).split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (loops.isEmpty())
        loops = {QStringLiteral("plucked_strings_demo.lvloop"), QStringLiteral("classical_guitar.lvloop"),
                 QStringLiteral("lute.lvloop"),                 QStringLiteral("oud.lvloop"),
                 QStringLiteral("concert_harp.lvloop"),         QStringLiteral("harpsichord.lvloop"),
                 QStringLiteral("full/nocturne_demo.lvloop")};
    const QDir basis(QStringLiteral("asset/loop/modelled_instruments"));
    const InstrumentLookup strings = instrumentInfo();
    constexpr int kRate = 48000;
    const std::vector<int> appThreads = {ToneJob::computeThreads(), 8};

    QString report;
    QTextStream out(&report);
    out << "# Wartezeit bis zum ersten Ton im Loop-Panel (S253)\n\n"
        << "Gemessen auf " << measurementThreads << " Threads, Rate " << kRate << " Hz; die App rechnet auf "
        << ToneJob::computeThreads() << " Threads. Zeiten in s. *heute*: Ende des letzten Klangs in der Reihenfolge "
        << "der Namen; *nach Einsatz*: nach erstem Einsatz geordnet, Start sobald jeder Klang vor seinem Einsatz fertig "
        << "ist.\n\n"
        << "| Loop | Klaenge | Durchlauf | Arbeit | laengster Klang (Einsatz) | gemessen auf " << measurementThreads
        << " | T | Arbeit / T | heute | nach Einsatz |\n|---|---|---|---|---|---|---|---|---|---|\n";

    for (const QString& relative : loops)
    {
        const QString filePath = basis.filePath(relative);
        Loop loop;
        QStringList errorText;
        REQUIRE_MESSAGE(loadLoop(filePath, loop, &errorText), filePath.toStdString());
        loop.sanitize();
        const Procedure procedure = plane(loop, kRate, strings);

        // je Klang (eindeutig) der erste Einsatz
        std::vector<SoundTime> sounds;
        std::map<QString, std::size_t> index;
        std::vector<std::size_t> fromSchedule(static_cast<std::size_t>(procedure.soundNames.size()));
        for (int i = 0; i < procedure.soundNames.size(); ++i)
        {
            const QString& name = procedure.soundNames[i];
            const auto [place, fresh] = index.emplace(name, sounds.size());
            if (fresh) sounds.push_back({name});
            fromSchedule[static_cast<std::size_t>(i)] = place->second;
        }
        for (const Voice& voice : procedure.voices)
        {
            if (voice.sound < 0 || voice.strikes.empty()) continue;
            SoundTime& k = sounds[fromSchedule[static_cast<std::size_t>(voice.sound)]];
            k.onsetS = std::min(k.onsetS, static_cast<double>(voice.strikes.front().frame) / kRate);
        }

        // alle rechnen, dann je Klang die Zeit aus dem Speicher
        toneCache().clear();
        toneCache().setLimit(std::size_t{48} << 30);
        const auto start = std::chrono::steady_clock::now();
        if (!qEnvironmentVariableIsSet("LUMIVIZ_START_NUR_AUFTRAG"))  // nur den Teil „LS2 a am Auftrag“ (halbe Zeit)
        {
            ToneJob job(procedure.soundNames, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            job.start(measurementThreads);
            job.wait();
        }
        const double wallSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        int withoutTime = 0;
        for (SoundTime& k : sounds)
        {
            ToneJob lookUp({k.name}, kRate, {});
            const std::optional<double> ms = lookUp.cachedComputeTimeMs();
            if (ms) k.computeS = *ms / 1000.0;
            else ++withoutTime;
        }
        const double work = std::accumulate(sounds.begin(), sounds.end(), 0.0,
                                              [](double s, const SoundTime& k) { return s + k.computeS; });
        const auto longest = std::max_element(sounds.begin(), sounds.end(),
                                                [](const SoundTime& a, const SoundTime& b) { return a.computeS < b.computeS; });

        std::vector<std::size_t> today(sounds.size());
        std::iota(today.begin(), today.end(), std::size_t{0});
        std::vector<std::size_t> byOnset = today;
        std::stable_sort(byOnset.begin(), byOnset.end(),
                         [&](std::size_t a, std::size_t b) { return sounds[a].onsetS < sounds[b].onsetS; });

        bool first = true;
        for (const int t : appThreads)
        {
            const std::vector<double> endToday = distribute(sounds, today, t);
            const std::vector<double> endByOnset = distribute(sounds, byOnset, t);
            double waiting = 0.0;
            for (std::size_t i = 0; i < sounds.size(); ++i)
                if (std::isfinite(sounds[i].onsetS)) waiting = std::max(waiting, endByOnset[i] - sounds[i].onsetS);
            const double last = endToday.empty() ? 0.0 : *std::max_element(endToday.begin(), endToday.end());
            if (first)
                out << "| " << relative << " | " << sounds.size() << " | " << number(static_cast<double>(procedure.passFrames) / kRate)
                    << " | " << number(work) << " | "
                    << (longest == sounds.end() ? QStringLiteral("-")
                                                   : number(longest->computeS) + QStringLiteral(" (") + number(longest->onsetS) +
                                                         QStringLiteral(")"))
                    << " | " << number(wallSeconds) << (withoutTime > 0 ? QStringLiteral(" (%1 ohne Zeit)").arg(withoutTime) : QString()) << " | ";
            else
                out << "| | | | | | | ";
            out << t << " | " << number(work / t) << " | " << number(last) << " | " << number(std::max(0.0, waiting)) << " |\n";
            first = false;
        }
        MESSAGE(relative.toStdString() << ": " << sounds.size() << " sounds, work " << work << " s, measured " << wallSeconds << " s");
        // die teuersten Klaenge mit Namen und Laenge (der Name nennt Instrument, Note, Saite, Ende)
        std::vector<std::size_t> expensive = today;
        std::sort(expensive.begin(), expensive.end(), [&](std::size_t a, std::size_t b) { return sounds[a].computeS > sounds[b].computeS; });
        out << "\n<details><summary>" << relative << ": die fuenf teuersten Klaenge</summary>\n\n";
        for (std::size_t r = 0; r < std::min<std::size_t>(5, expensive.size()); ++r)
        {
            const SoundTime& k = sounds[expensive[r]];
            ToneJob fetchJob({k.name}, kRate, {});
            (void)fetchJob.fromCache();
            const Sounds result = fetchJob.sounds();
            const double lengthS = !result.empty() && result.front() != nullptr
                                       ? static_cast<double>(result.front()->frames()) / kRate
                                       : 0.0;
            out << "- " << number(k.computeS) << " s Rechnung, " << number(lengthS) << " s Klang, Einsatz " << number(k.onsetS)
                << " s: `" << k.name << "`\n";
        }
        out << "\n</details>\n\n";

        // LS2 a / LS2-1 a am echten Auftrag: in der Folge der Einsaetze rechnen, die Schaetzung alle 20 ms befragen, starten,
        // sobald jeder Klang mit Zuschlag 1,2 vor seinem Einsatz fertig waere — dann ablesen, wie lange der Spieler danach
        // anhalten muesste (die Klaenge nach ihrem Einsatz der Reihe nach, jede Verspaetung schiebt den Rest)
        {
            toneCache().clear();
            std::vector<double> rank;
            for (int i = 0; i < procedure.soundNames.size(); ++i)
                rank.push_back(sounds[fromSchedule[static_cast<std::size_t>(i)]].onsetS);
            ToneJob job(procedure.soundNames, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            // in Frames wie der Spieler: das Fenster des Mitschwingens rueckt um die Strecke seiner Kraefte (31e-2)
            std::vector<double> sequence = rank;
            for (double& r : sequence) r *= kRate;
            job.setSequence(sequence);
            const auto begin = std::chrono::steady_clock::now();
            const auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); };
            job.start(measurementThreads);
            std::vector<double> doneS(static_cast<std::size_t>(procedure.soundNames.size()), -1.0);
            double startS = -1.0;
            std::optional<double> firstEstimate;
            // was den Start aufhaelt: der erste Klang (nach Einsatz), der nicht zu schaetzen oder zu spaet ist — je Wechsel eine Zeile
            QStringList heldUp;
            std::ptrdiff_t mostRecent = -1;
            double tonesOnlyS = -1.0;
            while (true)
            {
                const double now = since();
                const Sounds soFar = job.soundsSoFar();
                const ToneJob::Estimate s = job.estimate();
                for (std::size_t i = 0; i < doneS.size(); ++i)
                    if (doneS[i] < 0.0 && s.endS[i] && *s.endS[i] <= 0.0) doneS[i] = now;
                // MS1-2 b: ab wann waeren die Toene allein sicher (die Fenster kaemen spaeter dazu)?
                if (tonesOnlyS < 0.0)
                {
                    bool good = true;
                    for (std::size_t i = 0; i < s.endS.size() && good; ++i)
                        good = !std::isfinite(rank[i]) || isSympatheticSound(procedure.soundNames[static_cast<int>(i)]) ||
                              (s.endS[i] && (*s.endS[i] <= 0.0 || *s.endS[i] * 1.2 <= rank[i]));
                    if (good) tonesOnlyS = now;
                }
                if (startS < 0.0)
                {
                    std::ptrdiff_t holder = -1;
                    for (std::size_t i = 0; i < s.endS.size(); ++i)
                    {
                        if (!std::isfinite(rank[i])) continue;
                        if (s.endS[i] && (*s.endS[i] <= 0.0 || *s.endS[i] * 1.2 <= rank[i])) continue;
                        if (holder < 0 || rank[i] < rank[static_cast<std::size_t>(holder)]) holder = static_cast<std::ptrdiff_t>(i);
                    }
                    const bool safe = holder < 0;
                    if (!safe && holder != mostRecent)
                    {
                        const auto h = static_cast<std::size_t>(holder);
                        heldUp << QStringLiteral("- ab %1 s: `%2`, Einsatz %3 s, geschaetztes Ende %4")
                                           .arg(number(now, 2), procedure.soundNames[static_cast<int>(h)].left(60), number(rank[h], 2),
                                                s.endS[h] ? number(now + *s.endS[h], 2) + QStringLiteral(" s") : QStringLiteral("unbekannt"));
                        mostRecent = holder;
                    }
                    if (safe)
                    {
                        startS = now;
                        firstEstimate = s.restS;
                    }
                }
                if (job.done()) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            job.wait();
            const double allS = since();
            if (startS < 0.0) startS = allS;
            const ToneCacheStatus status = toneCache().status();
            int windowCount = 0;
            for (const SoundTime& k : sounds) windowCount += isSympatheticSound(k.name) ? 1 : 0;
            double firstWithS = -1.0;
            for (std::size_t i = 0; i < doneS.size(); ++i)
                if (isSympatheticSound(procedure.soundNames[static_cast<int>(i)]) && rank[i] <= 0.0) firstWithS = std::max(firstWithS, doneS[i]);
            out << "Toene allein sicher nach " << number(tonesOnlyS) << " s, das erste Fenster fertig nach " << number(firstWithS) << " s.\n\n";
            out << "Mitschwingen: " << windowCount << " Fenster; Tonspeicher " << status.bytes / 1048576 << " MB.\n\n";
            std::vector<std::size_t> byOnset2(doneS.size());
            std::iota(byOnset2.begin(), byOnset2.end(), std::size_t{0});
            std::sort(byOnset2.begin(), byOnset2.end(), [&](std::size_t a, std::size_t b) { return rank[a] < rank[b]; });
            double support = 0.0;
            int stops = 0;
            for (const std::size_t i : byOnset2)
            {
                if (!std::isfinite(rank[i])) continue;
                const double used = startS + rank[i] + support;
                const double da = doneS[i] < 0.0 ? allS : doneS[i];
                if (da > used)
                {
                    support += da - used;
                    ++stops;
                }
            }
            out << "**LS2 a am Auftrag (" << measurementThreads << " Threads):** alles fertig nach " << number(allS) << " s; Start nach "
                << number(startS) << " s (geschaetzte Restzeit dabei " << (firstEstimate ? number(*firstEstimate) : QStringLiteral("-"))
                << " s); danach angehalten " << stops << "-mal, zusammen " << number(support, 2) << " s.\n\n";
            out << "Den Start hielten auf (" << heldUp.size() << "):\n\n" << heldUp.join(QLatin1Char('\n')) << "\n\n";
            MESSAGE(relative.toStdString() << ": start after " << startS << " s instead of " << allS << " s, held " << support << " s");
        }
        out.flush();
        QFile file(QString::fromLocal8Bit(target));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(report.toUtf8());  // nach jedem Loop: ein Zwischenstand
    }
    toneCache().clear();
}
