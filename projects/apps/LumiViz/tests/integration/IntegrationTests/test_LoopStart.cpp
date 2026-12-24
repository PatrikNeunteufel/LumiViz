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

struct KlangZeit
{
    QString name;
    double rechenS = 0.0;
    double einsatzS = std::numeric_limits<double>::infinity();  ///< erster Einsatz im Durchlauf
};

/// Liste auf `threads` Threads: jeder freie Thread nimmt den naechsten Klang; das Ende je Klang (s).
std::vector<double> verteile(const std::vector<KlangZeit>& klaenge, const std::vector<std::size_t>& folge, int threads)
{
    std::priority_queue<double, std::vector<double>, std::greater<>> frei;
    for (int t = 0; t < threads; ++t) frei.push(0.0);
    std::vector<double> ende(klaenge.size(), 0.0);
    for (const std::size_t i : folge)
    {
        const double ab = frei.top();
        frei.pop();
        ende[i] = ab + klaenge[i].rechenS;
        frei.push(ende[i]);
    }
    return ende;
}

QString zahl(double wert, int stellen = 1)
{
    return QString::number(wert, 'f', stellen);
}

}  // namespace

TEST_CASE("Loop Start S253: Wartezeit bis zum ersten Ton (Messfall)")
{
    const QByteArray ziel = qgetenv("LUMIVIZ_START_MESSUNG");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_START_MESSUNG=<datei.md> misst die Wartezeit der Beispiel-Loops (Rechenzeit je Klang)");
        return;
    }
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    const int messThreads = std::max(1, qEnvironmentVariableIntValue("LUMIVIZ_START_THREADS") > 0
                                            ? qEnvironmentVariableIntValue("LUMIVIZ_START_THREADS")
                                            : 8);
    QStringList loops = QString::fromLocal8Bit(qgetenv("LUMIVIZ_START_LOOPS")).split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (loops.isEmpty())
        loops = {QStringLiteral("plucked_strings_demo.lvloop"), QStringLiteral("classical_guitar.lvloop"),
                 QStringLiteral("lute.lvloop"),                 QStringLiteral("oud.lvloop"),
                 QStringLiteral("concert_harp.lvloop"),         QStringLiteral("harpsichord.lvloop"),
                 QStringLiteral("full/nocturne_demo.lvloop")};
    const QDir basis(QStringLiteral("asset/loop/modelled_instruments"));
    const InstrumentVon saiten = instrumentAuskunft();
    constexpr int kRate = 48000;
    const std::vector<int> appThreads = {Tonauftrag::rechenThreads(), 8};

    QString bericht;
    QTextStream aus(&bericht);
    aus << "# Wartezeit bis zum ersten Ton im Loop-Panel (S253)\n\n"
        << "Gemessen auf " << messThreads << " Threads, Rate " << kRate << " Hz; die App rechnet auf "
        << Tonauftrag::rechenThreads() << " Threads. Zeiten in s. *heute*: Ende des letzten Klangs in der Reihenfolge "
        << "der Namen; *nach Einsatz*: nach erstem Einsatz geordnet, Start sobald jeder Klang vor seinem Einsatz fertig "
        << "ist.\n\n"
        << "| Loop | Klaenge | Durchlauf | Arbeit | laengster Klang (Einsatz) | gemessen auf " << messThreads
        << " | T | Arbeit / T | heute | nach Einsatz |\n|---|---|---|---|---|---|---|---|---|---|\n";

    for (const QString& relativ : loops)
    {
        const QString pfad = basis.filePath(relativ);
        Loop loop;
        QStringList fehler;
        REQUIRE_MESSAGE(ladeLoop(pfad, loop, &fehler), pfad.toStdString());
        loop.richte();
        const Ablauf ablauf = plane(loop, kRate, saiten);

        // je Klang (eindeutig) der erste Einsatz
        std::vector<KlangZeit> klaenge;
        std::map<QString, std::size_t> index;
        std::vector<std::size_t> vonAblauf(static_cast<std::size_t>(ablauf.klangNamen.size()));
        for (int i = 0; i < ablauf.klangNamen.size(); ++i)
        {
            const QString& name = ablauf.klangNamen[i];
            const auto [ort, neu] = index.emplace(name, klaenge.size());
            if (neu) klaenge.push_back({name});
            vonAblauf[static_cast<std::size_t>(i)] = ort->second;
        }
        for (const Stimme& stimme : ablauf.stimmen)
        {
            if (stimme.klang < 0 || stimme.schlaege.empty()) continue;
            KlangZeit& k = klaenge[vonAblauf[static_cast<std::size_t>(stimme.klang)]];
            k.einsatzS = std::min(k.einsatzS, static_cast<double>(stimme.schlaege.front().frame) / kRate);
        }

        // alle rechnen, dann je Klang die Zeit aus dem Speicher
        tonspeicher().leere();
        tonspeicher().setzeGrenze(std::size_t{48} << 30);
        const auto anfang = std::chrono::steady_clock::now();
        if (!qEnvironmentVariableIsSet("LUMIVIZ_START_NUR_AUFTRAG"))  // nur den Teil „LS2 a am Auftrag“ (halbe Zeit)
        {
            Tonauftrag auftrag(ablauf.klangNamen, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            auftrag.starte(messThreads);
            auftrag.warte();
        }
        const double wand = std::chrono::duration<double>(std::chrono::steady_clock::now() - anfang).count();
        int ohneZeit = 0;
        for (KlangZeit& k : klaenge)
        {
            Tonauftrag nachsehen({k.name}, kRate, {});
            const std::optional<double> ms = nachsehen.rechenzeitImSpeicherMs();
            if (ms) k.rechenS = *ms / 1000.0;
            else ++ohneZeit;
        }
        const double arbeit = std::accumulate(klaenge.begin(), klaenge.end(), 0.0,
                                              [](double s, const KlangZeit& k) { return s + k.rechenS; });
        const auto laengster = std::max_element(klaenge.begin(), klaenge.end(),
                                                [](const KlangZeit& a, const KlangZeit& b) { return a.rechenS < b.rechenS; });

        std::vector<std::size_t> heute(klaenge.size());
        std::iota(heute.begin(), heute.end(), std::size_t{0});
        std::vector<std::size_t> nachEinsatz = heute;
        std::stable_sort(nachEinsatz.begin(), nachEinsatz.end(),
                         [&](std::size_t a, std::size_t b) { return klaenge[a].einsatzS < klaenge[b].einsatzS; });

        bool erste = true;
        for (const int t : appThreads)
        {
            const std::vector<double> endeHeute = verteile(klaenge, heute, t);
            const std::vector<double> endeEinsatz = verteile(klaenge, nachEinsatz, t);
            double warten = 0.0;
            for (std::size_t i = 0; i < klaenge.size(); ++i)
                if (std::isfinite(klaenge[i].einsatzS)) warten = std::max(warten, endeEinsatz[i] - klaenge[i].einsatzS);
            const double letzter = endeHeute.empty() ? 0.0 : *std::max_element(endeHeute.begin(), endeHeute.end());
            if (erste)
                aus << "| " << relativ << " | " << klaenge.size() << " | " << zahl(static_cast<double>(ablauf.durchlaufFrames) / kRate)
                    << " | " << zahl(arbeit) << " | "
                    << (laengster == klaenge.end() ? QStringLiteral("-")
                                                   : zahl(laengster->rechenS) + QStringLiteral(" (") + zahl(laengster->einsatzS) +
                                                         QStringLiteral(")"))
                    << " | " << zahl(wand) << (ohneZeit > 0 ? QStringLiteral(" (%1 ohne Zeit)").arg(ohneZeit) : QString()) << " | ";
            else
                aus << "| | | | | | | ";
            aus << t << " | " << zahl(arbeit / t) << " | " << zahl(letzter) << " | " << zahl(std::max(0.0, warten)) << " |\n";
            erste = false;
        }
        MESSAGE(relativ.toStdString() << ": " << klaenge.size() << " Klaenge, Arbeit " << arbeit << " s, gemessen " << wand << " s");
        // die teuersten Klaenge mit Namen und Laenge (der Name nennt Instrument, Note, Saite, Ende)
        std::vector<std::size_t> teuer = heute;
        std::sort(teuer.begin(), teuer.end(), [&](std::size_t a, std::size_t b) { return klaenge[a].rechenS > klaenge[b].rechenS; });
        aus << "\n<details><summary>" << relativ << ": die fuenf teuersten Klaenge</summary>\n\n";
        for (std::size_t r = 0; r < std::min<std::size_t>(5, teuer.size()); ++r)
        {
            const KlangZeit& k = klaenge[teuer[r]];
            Tonauftrag holen({k.name}, kRate, {});
            (void)holen.ausSpeicher();
            const Klaenge ergebnis = holen.klaenge();
            const double laengeS = !ergebnis.empty() && ergebnis.front() != nullptr
                                       ? static_cast<double>(ergebnis.front()->frames()) / kRate
                                       : 0.0;
            aus << "- " << zahl(k.rechenS) << " s Rechnung, " << zahl(laengeS) << " s Klang, Einsatz " << zahl(k.einsatzS)
                << " s: `" << k.name << "`\n";
        }
        aus << "\n</details>\n\n";

        // LS2 a / LS2-1 a am echten Auftrag: in der Folge der Einsaetze rechnen, die Schaetzung alle 20 ms befragen, starten,
        // sobald jeder Klang mit Zuschlag 1,2 vor seinem Einsatz fertig waere — dann ablesen, wie lange der Spieler danach
        // anhalten muesste (die Klaenge nach ihrem Einsatz der Reihe nach, jede Verspaetung schiebt den Rest)
        {
            tonspeicher().leere();
            std::vector<double> rang;
            for (int i = 0; i < ablauf.klangNamen.size(); ++i)
                rang.push_back(klaenge[vonAblauf[static_cast<std::size_t>(i)]].einsatzS);
            Tonauftrag auftrag(ablauf.klangNamen, kRate, [](const QString&, int, double) { return std::vector<float>{}; });
            // in Frames wie der Spieler: das Fenster des Mitschwingens rueckt um die Strecke seiner Kraefte (31e-2)
            std::vector<double> folge = rang;
            for (double& r : folge) r *= kRate;
            auftrag.setzeFolge(folge);
            const auto beginn = std::chrono::steady_clock::now();
            const auto seit = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count(); };
            auftrag.starte(messThreads);
            std::vector<double> fertigS(static_cast<std::size_t>(ablauf.klangNamen.size()), -1.0);
            double startS = -1.0;
            std::optional<double> ersteSchaetzung;
            // was den Start aufhaelt: der erste Klang (nach Einsatz), der nicht zu schaetzen oder zu spaet ist — je Wechsel eine Zeile
            QStringList aufgehalten;
            std::ptrdiff_t zuletzt = -1;
            double nurToeneS = -1.0;
            while (true)
            {
                const double jetzt = seit();
                const Klaenge bisher = auftrag.klaengeBisher();
                const Tonauftrag::Schaetzung s = auftrag.schaetze();
                for (std::size_t i = 0; i < fertigS.size(); ++i)
                    if (fertigS[i] < 0.0 && s.endeS[i] && *s.endeS[i] <= 0.0) fertigS[i] = jetzt;
                // MS1-2 b: ab wann waeren die Toene allein sicher (die Fenster kaemen spaeter dazu)?
                if (nurToeneS < 0.0)
                {
                    bool gut = true;
                    for (std::size_t i = 0; i < s.endeS.size() && gut; ++i)
                        gut = !std::isfinite(rang[i]) || istMitschwingKlang(ablauf.klangNamen[static_cast<int>(i)]) ||
                              (s.endeS[i] && (*s.endeS[i] <= 0.0 || *s.endeS[i] * 1.2 <= rang[i]));
                    if (gut) nurToeneS = jetzt;
                }
                if (startS < 0.0)
                {
                    std::ptrdiff_t halter = -1;
                    for (std::size_t i = 0; i < s.endeS.size(); ++i)
                    {
                        if (!std::isfinite(rang[i])) continue;
                        if (s.endeS[i] && (*s.endeS[i] <= 0.0 || *s.endeS[i] * 1.2 <= rang[i])) continue;
                        if (halter < 0 || rang[i] < rang[static_cast<std::size_t>(halter)]) halter = static_cast<std::ptrdiff_t>(i);
                    }
                    const bool sicher = halter < 0;
                    if (!sicher && halter != zuletzt)
                    {
                        const auto h = static_cast<std::size_t>(halter);
                        aufgehalten << QStringLiteral("- ab %1 s: `%2`, Einsatz %3 s, geschaetztes Ende %4")
                                           .arg(zahl(jetzt, 2), ablauf.klangNamen[static_cast<int>(h)].left(60), zahl(rang[h], 2),
                                                s.endeS[h] ? zahl(jetzt + *s.endeS[h], 2) + QStringLiteral(" s") : QStringLiteral("unbekannt"));
                        zuletzt = halter;
                    }
                    if (sicher)
                    {
                        startS = jetzt;
                        ersteSchaetzung = s.restS;
                    }
                }
                if (auftrag.fertig()) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            auftrag.warte();
            const double alleS = seit();
            if (startS < 0.0) startS = alleS;
            const TonspeicherStand stand = tonspeicher().stand();
            int fensterZahl = 0;
            for (const KlangZeit& k : klaenge) fensterZahl += istMitschwingKlang(k.name) ? 1 : 0;
            double erstesMitS = -1.0;
            for (std::size_t i = 0; i < fertigS.size(); ++i)
                if (istMitschwingKlang(ablauf.klangNamen[static_cast<int>(i)]) && rang[i] <= 0.0) erstesMitS = std::max(erstesMitS, fertigS[i]);
            aus << "Toene allein sicher nach " << zahl(nurToeneS) << " s, das erste Fenster fertig nach " << zahl(erstesMitS) << " s.\n\n";
            aus << "Mitschwingen: " << fensterZahl << " Fenster; Tonspeicher " << stand.bytes / 1048576 << " MB.\n\n";
            std::vector<std::size_t> nachEinsatz2(fertigS.size());
            std::iota(nachEinsatz2.begin(), nachEinsatz2.end(), std::size_t{0});
            std::sort(nachEinsatz2.begin(), nachEinsatz2.end(), [&](std::size_t a, std::size_t b) { return rang[a] < rang[b]; });
            double halt = 0.0;
            int halte = 0;
            for (const std::size_t i : nachEinsatz2)
            {
                if (!std::isfinite(rang[i])) continue;
                const double gebraucht = startS + rang[i] + halt;
                const double da = fertigS[i] < 0.0 ? alleS : fertigS[i];
                if (da > gebraucht)
                {
                    halt += da - gebraucht;
                    ++halte;
                }
            }
            aus << "**LS2 a am Auftrag (" << messThreads << " Threads):** alles fertig nach " << zahl(alleS) << " s; Start nach "
                << zahl(startS) << " s (geschaetzte Restzeit dabei " << (ersteSchaetzung ? zahl(*ersteSchaetzung) : QStringLiteral("-"))
                << " s); danach angehalten " << halte << "-mal, zusammen " << zahl(halt, 2) << " s.\n\n";
            aus << "Den Start hielten auf (" << aufgehalten.size() << "):\n\n" << aufgehalten.join(QLatin1Char('\n')) << "\n\n";
            MESSAGE(relativ.toStdString() << ": Start nach " << startS << " s statt " << alleS << " s, angehalten " << halt << " s");
        }
        aus.flush();
        QFile datei(QString::fromLocal8Bit(ziel));
        REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Truncate));
        datei.write(bericht.toUtf8());  // nach jedem Loop: ein Zwischenstand
    }
    tonspeicher().leere();
}
