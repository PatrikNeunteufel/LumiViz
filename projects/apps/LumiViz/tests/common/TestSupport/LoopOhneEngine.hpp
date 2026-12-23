/**
 ****************************************************************************************
 * @file   LoopOhneEngine.hpp
 * @brief  Loop-Tests: die Klaenge eines Ablaufs ohne Audio-Engine — Toene
 *         gerechnet, das Kit aus seinen WAV-Dateien im Repo
 *
 * @details
 * Wer einen Loop ohne Ton und ohne BASS rechnen will, braucht seine Klaenge:
 * die Toene der Instrumente rechnet das Programm selbst (`rendereTon`), die
 * Schlaege des Kits liest `liesWav` aus `asset/loop/kit`. Die mitgelieferten
 * Instrumente findet das Programm nur mit einer `QCoreApplication`. Welche
 * Loops mitgeliefert sind, sagt `mitgelieferteLoops` aus `asset/Asset.cmake`.
 ****************************************************************************************
 */

#pragma once

#include "loop/Geraeusche.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Mitschwingen.hpp"  // die Fenster des Mitschwingens (31e-2)
#include "loop/Rechenkern.hpp"
#include "loop/Sample.hpp"
#include "loop/Tonauftrag.hpp"  // rechenThreads (S259, GS19 a)
#include "loop/Tonspeicher.hpp"  // instrumentAbdruck (31e-2)

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace looptest
{

/// .../projects/apps/LumiViz/tests/common/TestSupport -> Wurzel des Repos
inline QDir repoWurzel()
{
    QDir wurzel = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) wurzel.cdUp();
    return wurzel;
}

/// Die mitgelieferten Loops, sortiert, als volle Pfade: was `asset/Asset.cmake` im Block
/// `lumi_asset(loop ...)` nennt — dieselbe Liste, nach der der Bau neben die Exe kopiert
/// (Entscheid Patrik S129, W1 a). Arbeitsdateien unter `asset/loop` (test.lvloop, DDdemo.lvloop,
/// ...) gehoeren nicht dazu. Leer = Block nicht gefunden; der Aufrufer prueft die Zahl.
inline QStringList mitgelieferteLoops()
{
    QFile datei(repoWurzel().filePath(QStringLiteral("asset/Asset.cmake")));
    if (!datei.open(QIODevice::ReadOnly)) return {};
    const QString text = QString::fromUtf8(datei.readAll());

    // Woerter, Klammern und Zeichenketten; Kommentare (# bis Zeilenende) fallen weg
    QStringList teile;
    for (qsizetype i = 0; i < text.size();)
    {
        const QChar z = text[i];
        if (z == QLatin1Char('#'))
        {
            while (i < text.size() && text[i] != QLatin1Char('\n')) ++i;
        }
        else if (z == QLatin1Char('"'))
        {
            const qsizetype ende = text.indexOf(QLatin1Char('"'), i + 1);
            if (ende < 0) return {};
            teile << text.mid(i + 1, ende - i - 1);
            i = ende + 1;
        }
        else if (z == QLatin1Char('(') || z == QLatin1Char(')'))
        {
            teile << QString(z);
            ++i;
        }
        else if (z.isSpace())
        {
            ++i;
        }
        else
        {
            const qsizetype anfang = i;
            while (i < text.size() && !text[i].isSpace() && text[i] != QLatin1Char('(') && text[i] != QLatin1Char(')') &&
                   text[i] != QLatin1Char('"') && text[i] != QLatin1Char('#'))
                ++i;
            teile << text.mid(anfang, i - anfang);
        }
    }

    // lumi_asset ( loop [NUR <Muster>...] [OHNE <Name>...] )
    QStringList muster;
    QStringList ohne;
    bool gefunden = false;
    for (qsizetype i = 0; i + 2 < teile.size() && !gefunden; ++i)
    {
        if (teile[i] != QLatin1String("lumi_asset") || teile[i + 1] != QLatin1String("(") || teile[i + 2] != QLatin1String("loop"))
            continue;
        gefunden = true;
        QStringList* ziel = nullptr;
        for (qsizetype j = i + 3; j < teile.size() && teile[j] != QLatin1String(")"); ++j)
        {
            if (teile[j] == QLatin1String("NUR")) ziel = &muster;
            else if (teile[j] == QLatin1String("OHNE")) ziel = &ohne;
            else if (teile[j] == QLatin1String("NACH")) ziel = nullptr;
            else if (ziel != nullptr) *ziel << teile[j];
        }
    }
    if (!gefunden) return {};

    const QDir bereich(repoWurzel().filePath(QStringLiteral("asset/loop")));
    QStringList loops;
    if (muster.isEmpty())  // ohne NUR: alles, mit allen Unterordnern
    {
        QDirIterator lauf(bereich.path(), {QStringLiteral("*.lvloop")}, QDir::Files, QDirIterator::Subdirectories);
        while (lauf.hasNext()) loops << lauf.next();
    }
    else  // je Muster EIN Ordner
    {
        for (const QString& eines : muster)
        {
            if (!eines.endsWith(QLatin1String(".lvloop"))) continue;
            const qsizetype schnitt = eines.lastIndexOf(QLatin1Char('/'));
            const QDir ordner(schnitt < 0 ? bereich.path() : bereich.filePath(eines.left(schnitt)));
            for (const QString& name : ordner.entryList({eines.mid(schnitt + 1)}, QDir::Files)) loops << ordner.filePath(name);
        }
    }
    loops.removeIf([&](const QString& pfad) { return ohne.contains(QFileInfo(pfad).fileName()); });
    loops.removeDuplicates();
    loops.sort();
    return loops;
}

/// GS19-1 a (Patrik S259): die ganzen Stuecke unter `modelled_instruments/full/` rechnen die Faelle, die jeden
/// mitgelieferten Loop durchrechnen (*Loop Werte*, LV1 a, Beleg L3b), nur mit
/// `LUMIVIZ_GANZE_STUECKE=1`. Gefahren werden sie nach einer Aenderung an einem Kern, den ein ganzes Stueck spielt —
/// Loop Werte und LV1 a, nur die betroffenen Stuecke, nur Release-clang — und vor einer Auslieferung; nicht im Lauf am
/// Ende einer Stufe (Patrik S304: der Aufwand stand in keinem Verhaeltnis zu den Funden).
inline bool ganzeStueckeRechnen()
{
    return qEnvironmentVariableIntValue("LUMIVIZ_GANZE_STUECKE") == 1;
}

inline bool istGanzesStueck(const QString& pfad)
{
    return pfad.contains(QStringLiteral("modelled_instruments/full/"));
}

/// Die mitgelieferten Loops zum Durchrechnen: ohne die ganzen Stuecke, ausser mit dem Schalter. `ausgelassen` nimmt
/// die Namen der ausgelassenen auf — der Aufrufer meldet sie.
inline QStringList mitgelieferteLoopsZumRechnen(QStringList* ausgelassen = nullptr)
{
    QStringList loops = mitgelieferteLoops();
    if (ganzeStueckeRechnen()) return loops;
    for (const QString& pfad : loops)
        if (istGanzesStueck(pfad) && ausgelassen) *ausgelassen << QFileInfo(pfad).completeBaseName();
    loops.removeIf([](const QString& pfad) { return istGanzesStueck(pfad); });
    return loops;
}

/// Eine WAV-Datei mit 16 Bit lesen, Stereo (eine Mono-Datei auf beide Seiten).
/// Leer = nicht zu lesen.
inline lumi::loop::Klang liesWav(const QString& pfad)
{
    lumi::loop::Klang klang;
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return klang;
    const QByteArray roh = datei.readAll();
    if (roh.size() < 44 || !roh.startsWith("RIFF")) return klang;
    int kanaele = 1;
    qsizetype stelle = 12;
    while (stelle + 8 <= roh.size())
    {
        const QByteArray kennung = roh.mid(stelle, 4);
        std::uint32_t groesse = 0;
        std::memcpy(&groesse, roh.constData() + stelle + 4, 4);
        const char* inhalt = roh.constData() + stelle + 8;
        if (kennung == "fmt ")
        {
            std::uint16_t k = 1;
            std::memcpy(&k, inhalt + 2, 2);
            kanaele = k;
        }
        else if (kennung == "data")
        {
            const auto werte = static_cast<qsizetype>(groesse) / 2;
            for (qsizetype i = 0; i + kanaele <= werte; i += kanaele)
            {
                std::int16_t links = 0;
                std::int16_t rechts = 0;
                std::memcpy(&links, inhalt + 2 * i, 2);
                std::memcpy(&rechts, inhalt + 2 * (i + kanaele - 1), 2);
                klang.daten.push_back(static_cast<float>(links) / 32768.0f);
                klang.daten.push_back(static_cast<float>(rechts) / 32768.0f);
            }
            break;
        }
        stelle += 8 + static_cast<qsizetype>(groesse) + (groesse % 2);
    }
    return klang;
}

/// Die WAV-Datei eines mitgelieferten Klangs im Repo: `kit:` unter
/// `asset/loop/kit`, `lib:` unter `asset/loop/samples` (S123). Leer = keiner.
inline QString mitgelieferteWav(const QString& klang)
{
    using namespace lumi::loop;
    if (istKitKlang(klang)) return repoWurzel().filePath(QStringLiteral("asset/loop/kit/") + klang.mid(4) + QStringLiteral(".wav"));
    if (istGeraeuschKlang(klang))
        return repoWurzel().filePath(QStringLiteral("asset/loop/samples/noises/") + geraeuschName(klang) + QStringLiteral(".wav"));
    if (istBibliotheksKlang(klang))
        return repoWurzel().filePath(QStringLiteral("asset/loop/samples/") + klang.mid(4) + QStringLiteral(".wav"));
    return {};
}

/// Die Aufnahmen der Sample-Schichten eines Instruments merken, aus den WAV-Dateien
/// im Repo — ohne Engine (S123: Instrumente aus mitgelieferten Samples). Die Dateien
/// haben 44100 Hz; so werden sie gemerkt, das Programm rechnet von dort um.
inline void merkeSamplesOhneEngine(const lumi::loop::Instrument& instrument)
{
    using namespace lumi::loop;
    for (const Schicht& schicht : instrument.schichten)
    {
        if (schicht.schwingung != Schwingung::Sample || schicht.sample.isEmpty()) continue;
        if (sampleDaten(schicht.sample) != nullptr) continue;
        const QString wav = mitgelieferteWav(schicht.sample);
        Klang klang = liesWav(wav.isEmpty() ? sampleDatei(schicht.sample) : wav);
        if (!klang.daten.empty()) merkeSampleDaten(schicht.sample, 44100, std::move(klang.daten));
    }
}

/// Klaenge als Werte in die geteilte Form des Rechenkerns (Stufe 29b, TV4 a):
/// ein leerer wird `nullptr`.
inline lumi::loop::Klaenge geteilt(std::vector<lumi::loop::Klang> werte)
{
    lumi::loop::Klaenge klaenge;
    klaenge.reserve(werte.size());
    for (lumi::loop::Klang& klang : werte)
        klaenge.push_back(klang.daten.empty() ? nullptr : std::make_shared<const lumi::loop::Klang>(std::move(klang)));
    return klaenge;
}

namespace detail
{
/// S259 (GS19 a): gemerkte Klaenge ueber Faelle hinweg (nur auf Wunsch, `merken`), je Name und Rate, bis zur Grenze.
struct KlangMerker
{
    std::mutex sperre;
    std::map<std::pair<QString, int>, std::shared_ptr<const lumi::loop::Klang>> klaenge;
    std::size_t bytes = 0;
};
inline KlangMerker& klangMerker()
{
    static KlangMerker merker;
    return merker;
}
inline constexpr std::size_t kKlangMerkerGrenze = std::size_t{8} << 30;
}  // namespace detail

/// Die Klaenge eines Ablaufs ohne Audio-Engine: Toene gerechnet, das Kit und
/// die mitgelieferten Samples aus ihren WAV-Dateien. Was sich nicht findet,
/// bleibt `nullptr`. Am Tonspeicher vorbei.
///
/// Seit S259 (GS19 a): jeder Name einmal, die Toene mit `rendereTon` auf so vielen Threads wie die App
/// (`Tonauftrag::rechenThreads`) — dieselbe Rechnung je Ton, Bit fuer Bit wie nacheinander. Instrumente holen und Samples
/// merken bleibt auf dem rufenden Thread (nicht threadsicher). `merken` behaelt die Klaenge fuer spaetere Aufrufe im selben
/// Lauf (bis 8 GB) — nur, wo sich mitgelieferte Instrumente nicht aendern (`test_LoopWerte`: *Loop Werte* und LV1 a
/// rechnen dieselben Loops; ein ganzes Stueck kostet sonst je Fall Stunden).
inline lumi::loop::Klaenge klaengeOhneEngine(const lumi::loop::Ablauf& ablauf, bool merken = false)
{
    using namespace lumi::loop;
    const qsizetype anzahl = ablauf.klangNamen.size();
    Klaenge ergebnis(static_cast<std::size_t>(anzahl));
    struct Aufgabe
    {
        TonAngabe ton;
        std::shared_ptr<const Instrument> instrument;
        std::vector<qsizetype> plaetze;  ///< alle Stellen dieses Namens
        std::shared_ptr<const Klang> klang;
        std::optional<MitschwingFenster> fenster;  ///< 31e-2: ein Fenster des Mitschwingens (nach den Toenen gerechnet)
    };
    std::vector<Aufgabe> aufgaben;
    std::map<QString, std::size_t> aufgabeVon;
    std::map<QString, std::shared_ptr<const Instrument>> instrumente;
    detail::KlangMerker& merker = detail::klangMerker();
    for (qsizetype i = 0; i < anzahl; ++i)
    {
        const QString& name = ablauf.klangNamen[i];
        if (merken)
        {
            const std::lock_guard<std::mutex> sperre(merker.sperre);
            if (const auto ort = merker.klaenge.find({name, ablauf.rate}); ort != merker.klaenge.end())
            {
                ergebnis[static_cast<std::size_t>(i)] = ort->second;
                continue;
            }
        }
        if (const auto ort = aufgabeVon.find(name); ort != aufgabeVon.end())
        {
            aufgaben[ort->second].plaetze.push_back(i);
            continue;
        }
        TonAngabe ton;  // seit Stufe 23b mit Saite und Ende
        MitschwingFenster fenster;
        const bool mitschwingen = zerlegeMitschwingKlang(name, fenster);
        if (mitschwingen) ton.instrument = fenster.instrument;
        if (mitschwingen || zerlegeTon(name, ton))
        {
            // mitgeliefert, eigen (`user:`) oder eine Datei neben dem Loop — je Instrument einmal geholt
            auto inst = instrumente.find(ton.instrument);
            if (inst == instrumente.end())
            {
                Instrument gefunden;
                const bool da = holeInstrument(ton.instrument, gefunden);
                if (da) merkeSamplesOhneEngine(gefunden);
                inst = instrumente.emplace(ton.instrument, da ? std::make_shared<const Instrument>(std::move(gefunden)) : nullptr).first;
            }
            if (inst->second == nullptr) continue;  // bleibt nullptr
            aufgabeVon.emplace(name, aufgaben.size());
            aufgaben.push_back({ton, inst->second, {i}, nullptr, mitschwingen ? std::optional(fenster) : std::nullopt});
        }
        else if (istMitgelieferterKlang(name) || istGeraeuschKlang(name))
        {
            Klang klang = liesWav(mitgelieferteWav(name));
            aufgabeVon.emplace(name, aufgaben.size());
            aufgaben.push_back({{}, nullptr, {i}, klang.daten.empty() ? nullptr : std::make_shared<const Klang>(std::move(klang))});
        }
    }
    // die Toene parallel; jeder Thread nimmt die naechste offene Aufgabe. 31e-2: danach die Fenster des Mitschwingens — sie
    // finden die Kraft der Toene im Tonspeicher (`legeKraftAb`)
    for (const bool fensterRunde : {false, true})
    {
        std::atomic<std::size_t> naechste{0};
        std::mutex abdruckSperre;
        std::map<const Instrument*, QByteArray> abdruecke;
        const auto arbeite = [&] {
            for (std::size_t a = naechste++; a < aufgaben.size(); a = naechste++)
            {
                Aufgabe& aufgabe = aufgaben[a];
                if (aufgabe.instrument == nullptr || aufgabe.fenster.has_value() != fensterRunde) continue;
                Klang klang;
                QByteArray abdruck;
                {
                    const std::lock_guard<std::mutex> sperre(abdruckSperre);
                    auto ort = abdruecke.find(aufgabe.instrument.get());
                    if (ort == abdruecke.end()) ort = abdruecke.emplace(aufgabe.instrument.get(), instrumentAbdruck(*aufgabe.instrument)).first;
                    abdruck = ort->second;
                }
                if (aufgabe.fenster)
                    klang = rendereMitschwingen(*aufgabe.instrument, abdruck, *aufgabe.fenster, ablauf.rate);
                else
                {
                    const KraftAbdruckAmThread amThread(abdruck);  // 31e-2: die Kraft des Tons unter diesem Abdruck
                    klang = rendereTon(*aufgabe.instrument, aufgabe.ton, ablauf.rate);
                }
                if (!klang.daten.empty()) aufgabe.klang = std::make_shared<const Klang>(std::move(klang));
            }
        };
        const int threads = std::max(1, std::min<int>(Tonauftrag::rechenThreads(), static_cast<int>(aufgaben.size())));
        std::vector<std::thread> pool;
        for (int t = 1; t < threads; ++t) pool.emplace_back(arbeite);
        arbeite();
        for (std::thread& t : pool) t.join();
    }
    for (const Aufgabe& aufgabe : aufgaben)
    {
        for (const qsizetype platz : aufgabe.plaetze) ergebnis[static_cast<std::size_t>(platz)] = aufgabe.klang;
        if (!merken || aufgabe.klang == nullptr) continue;
        const std::lock_guard<std::mutex> sperre(merker.sperre);
        const std::size_t groesse = aufgabe.klang->daten.size() * sizeof(float);
        if (merker.bytes + groesse > detail::kKlangMerkerGrenze) continue;
        merker.klaenge.emplace(std::make_pair(ablauf.klangNamen[aufgabe.plaetze.front()], ablauf.rate), aufgabe.klang);
        merker.bytes += groesse;
    }
    return ergebnis;
}

}  // namespace looptest
