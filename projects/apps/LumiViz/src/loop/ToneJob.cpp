/**
 * @file Tonauftrag.cpp
 * @brief Loop: die Klaenge eines Loops laden — im Hintergrund auf mehreren Kernen (Stufe 29c)
 */

#include "loop/ToneJob.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/Sample.hpp"
#include "loop/PitchCache.hpp"
#include "loop/ToneCache.hpp"
#include "loop/WaveSound.hpp"

#include <QDir>
#include <QFileInfo>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>  // LS3-1 a: die Zahl der Kerne
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <utility>

namespace lumi::loop
{

namespace
{

using Uhr = std::chrono::steady_clock;

double msSeit(Uhr::time_point anfang)
{
    return std::chrono::duration<double, std::milli>(Uhr::now() - anfang).count();
}

QString sampleZeile(const QString& sample)
{
    return QStringLiteral("Sample not loaded: %1").arg(sample.isEmpty() ? QStringLiteral("(none)") : QDir::toNativeSeparators(sample));
}

}  // namespace

/// Ein Instrument, einmal geholt — mit seinem Fingerabdruck (TV2 a). Wer es zuerst braucht,
/// holt es; wer es zugleich braucht, wartet an seiner Sperre. Die Aufnahmen seiner
/// Sample-Schichten werden erst dekodiert, wenn ein Ton wirklich gerechnet wird.
struct Tonauftrag::Geholt
{
    std::mutex sperre;
    bool geholt = false;
    bool samples = false;  ///< die Aufnahmen sind dekodiert (oder fehlen)
    std::optional<Instrument> instrument;
    QByteArray abdruck;
    QStringList zeilen;  ///< was auffiel: Samples, nicht gefunden, zu neu
};

/// Je Instrument ein `Geholt`; verschiedene Instrumente werden nebeneinander geholt.
struct Tonauftrag::Gemeinsam
{
    std::mutex sperre;
    std::map<QString, std::unique_ptr<Geholt>> instrumente;

    Geholt& eintrag(const QString& nennung)
    {
        const std::lock_guard<std::mutex> halt(sperre);
        std::unique_ptr<Geholt>& ort = instrumente[nennung];
        if (ort == nullptr) ort = std::make_unique<Geholt>();
        return *ort;
    }

    /// nullptr = noch nie gebraucht
    const Geholt* finde(const QString& nennung)
    {
        const std::lock_guard<std::mutex> halt(sperre);
        const auto ort = instrumente.find(nennung);
        return ort == instrumente.end() ? nullptr : ort->second.get();
    }
};

Tonauftrag::Tonauftrag(QStringList namen, int rate, Dekodierer dekodierer)
    : m_namen(std::move(namen)), m_rate(rate), m_dekodierer(std::move(dekodierer)), m_gemeinsam(std::make_unique<Gemeinsam>())
{
    // jeder Name einmal: wer zweimal vorkommt, wird einmal geladen
    std::map<QString, std::size_t> gesehen;
    m_platz.reserve(static_cast<std::size_t>(m_namen.size()));
    for (const QString& name : m_namen)
    {
        const auto [ort, neu] = gesehen.emplace(name, m_einzeln.size());
        if (neu) m_einzeln.push_back(name);
        m_platz.push_back(ort->second);
    }
    m_ergebnis.resize(m_einzeln.size());
    m_zeilen.resize(m_einzeln.size());
    // LS1-1 a: je einzelnem Namen sein Lauf; das Instrument eines Tons ist die Art, nach der geschaetzt wird
    m_lauf = std::make_unique<Lauf[]>(m_einzeln.size());
    m_folge.resize(m_einzeln.size());
    for (std::size_t einer = 0; einer < m_einzeln.size(); ++einer)
    {
        m_folge[einer] = einer;
        m_lauf[einer].stand.abbruch = &m_abbruch;
        TonAngabe ton;
        MitschwingFenster fenster;
        if (istTon(m_einzeln[einer]) && zerlegeTon(m_einzeln[einer], ton))
            m_lauf[einer].art = ton.instrument;
        else if (zerlegeMitschwingKlang(m_einzeln[einer], fenster))
            m_lauf[einer].art = QStringLiteral("mit:") + fenster.instrument;  // 31e-2: ein Fenster rechnet anders lang als ein Ton
    }
}

void Tonauftrag::setzeFolge(const std::vector<double>& rangJeName)
{
    if (!m_threads.empty()) return;
    std::vector<double> rang(m_einzeln.size(), std::numeric_limits<double>::infinity());
    for (std::size_t i = 0; i < m_platz.size() && i < rangJeName.size(); ++i)
        rang[m_platz[i]] = std::min(rang[m_platz[i]], rangJeName[i]);
    // 31e-2: ein Fenster des Mitschwingens nach den Toenen, deren Kraft es braucht — sein Rang um die Strecke seiner Kraefte
    // spaeter (der Rang zaehlt Frames bei der Rate des Auftrags)
    for (std::size_t einer = 0; einer < m_einzeln.size(); ++einer)
        if (MitschwingFenster fenster; std::isfinite(rang[einer]) && zerlegeMitschwingKlang(m_einzeln[einer], fenster))
        {
            std::int64_t spanne = 0;
            for (const MitschwingTon& t : fenster.toene) spanne = std::max(spanne, t.bis);
            rang[einer] += static_cast<double>(spanne) * m_rate / core_models::hammer::kSympatheticRate;
        }
    std::stable_sort(m_folge.begin(), m_folge.end(), [&rang](std::size_t a, std::size_t b) { return rang[a] < rang[b]; });
}

double Tonauftrag::seitBeginnS() const
{
    return std::chrono::duration<double>(Uhr::now() - m_beginn).count();
}

Tonauftrag::~Tonauftrag()
{
    brichAb();
    warte();
}

bool Tonauftrag::ausSpeicher()
{
    if (!m_threads.empty() || m_erledigt.load() > 0) return fertig();
    bool alle = true;
    for (std::size_t einer = 0; einer < m_einzeln.size(); ++einer)
    {
        QString schluessel;
        Geholt* geholt = nullptr;
        if (!ausSpeicher(einer, schluessel, geholt)) alle = false;
    }
    if (alle) m_erledigt = gesamt();
    return alle;
}

void Tonauftrag::rechneHier()
{
    arbeite();
}

void Tonauftrag::starte(int threads)
{
    if (!m_threads.empty()) return;
    int zahl = threads > 0 ? threads : rechenThreads();
    zahl = std::min(std::max(zahl, 1), gesamt());
    m_beginn = Uhr::now();
    m_laufend = zahl;
    for (int t = 0; t < zahl; ++t)
        m_threads.emplace_back([this] {
            arbeite();
            --m_laufend;
        });
}

void Tonauftrag::brichAb()
{
    m_abbruch = true;
}

void Tonauftrag::warte()
{
    for (std::thread& thread : m_threads)
        if (thread.joinable()) thread.join();
}

void Tonauftrag::arbeite()
{
    while (!m_abbruch.load())
    {
        const std::size_t stelle = m_naechster++;
        if (stelle >= m_folge.size()) return;
        const std::size_t einer = m_folge[stelle];
        Lauf& lauf = m_lauf[einer];
        const double beginn = seitBeginnS();
        lauf.beginnS.store(beginn);
        lauf.phase.store(1, std::memory_order_release);
        bool gerechnet = false;
        {
            const TonstandAmThread am(&lauf.stand);
            gerechnet = lade(einer);
        }
        lauf.dauerS.store(seitBeginnS() - beginn);
        lauf.gerechnet.store(gerechnet);
        lauf.phase.store(2, std::memory_order_release);
        ++m_erledigt;
    }
}

bool Tonauftrag::ausSpeicher(std::size_t einer, QString& schluessel, Geholt*& geholt)
{
    if (m_ergebnis[einer] != nullptr) return true;
    const QString& klang = m_einzeln[einer];
    // 31e-2 (MS1 a): ein Fenster des Mitschwingens holt sein Instrument wie ein Ton
    const bool mitschwingen = istMitschwingKlang(klang);
    if (mitschwingen || istTon(klang))
    {
        TonAngabe ton;  // seit Stufe 23b mit Saite und Ende
        MitschwingFenster fenster;
        if (mitschwingen ? !zerlegeMitschwingKlang(klang, fenster) : !zerlegeTon(klang, ton))
        {
            if (m_zeilen[einer].isEmpty()) m_zeilen[einer] << QStringLiteral("Instrument not found: %1").arg(klang);
            return true;  // nichts zu laden
        }
        if (mitschwingen) ton.instrument = fenster.instrument;
        geholt = &m_gemeinsam->eintrag(ton.instrument);
        {
            const std::lock_guard<std::mutex> halt(geholt->sperre);
            if (!geholt->geholt)
            {
                // je Instrument einmal holen — eine eigene Datei wird dabei gelesen
                Instrument neu;
                bool zuNeu = false;
                if (holeInstrument(ton.instrument, neu, &zuNeu))
                {
                    // eine Aufnahme, deren Datei fehlt, faellt schon hier auf — auch wenn
                    // der Ton aus dem Speicher kommt (dort liegt er dann still)
                    for (const Schicht& schicht : neu.schichten)
                    {
                        if (!schicht.an) continue;
                        // Stufe 31c-7 (SB1 a): ein Koerper, den es nicht gibt — der Ton klingt ohne Boden
                        const QString& koerper = schicht.koerper;
                        if (istKernSchicht(schicht) && !koerper.isEmpty() && !bodenVon(koerper))
                        {
                            const QString zeile = QStringLiteral("Body not found: %1").arg(koerper);
                            if (!geholt->zeilen.contains(zeile)) geholt->zeilen << zeile;
                        }
                        if (schicht.schwingung != Schwingung::Sample) continue;
                        const QString datei = sampleDatei(schicht.sample);
                        if ((datei.isEmpty() || !QFileInfo(datei).isFile()) && !geholt->zeilen.contains(sampleZeile(schicht.sample)))
                            geholt->zeilen << sampleZeile(schicht.sample);
                    }
                    geholt->abdruck = instrumentAbdruck(neu);
                    geholt->instrument = std::move(neu);
                }
                else
                {
                    geholt->zeilen << (zuNeu ? QStringLiteral("Instrument needs a newer LumiViz: %1")
                                             : QStringLiteral("Instrument not found: %1"))
                                          .arg(ton.instrument.isEmpty() ? klang : QDir::toNativeSeparators(ton.instrument));
                }
                geholt->geholt = true;
            }
        }
        if (!geholt->instrument.has_value()) return true;  // nicht zu laden: still
        schluessel = tonSchluessel(klang, m_rate, geholt->abdruck);
        m_ergebnis[einer] = tonspeicher().hole(schluessel);
        return m_ergebnis[einer] != nullptr;
    }
    // ein Wave-Muster (Stufe 15c, WV8 a): der Name beschreibt den Klang, der Stand der Datei
    // kommt in den Schluessel — wie bei einer Klangdatei
    if (istWaveKlang(klang))
    {
        WaveKlang wave;
        const QString datei = zerlegeWaveKlang(klang, wave) ? klangDatei(wave.datei) : QString();
        if (datei.isEmpty())
        {
            if (m_zeilen[einer].isEmpty())
                m_zeilen[einer] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(wave.datei));
            return true;
        }
        if (!QFileInfo(datei).isFile()) return false;  // dekodieren: die Engine meldet, was fehlt
        schluessel = klangSchluessel(klang, datei, m_rate);
        m_ergebnis[einer] = tonspeicher().hole(schluessel);
        return m_ergebnis[einer] != nullptr;
    }
    // eine eingefrorene Wellenform (Stufe 30f): ihr Name ist der Abdruck — eine Datei mit
    // diesem Namen aendert sich nie, Rate und Name genuegen als Schluessel
    if (!abdruckVonKlang(klang).isEmpty())
    {
        schluessel = klang + QLatin1Char('|') + QString::number(m_rate);
        m_ergebnis[einer] = tonspeicher().hole(schluessel);
        return m_ergebnis[einer] != nullptr;
    }
    // eine Klangdatei: nur eine, die es gibt, steht im Speicher — an einer anderen liesse
    // sich keine Aenderung erkennen
    const QString datei = klangDatei(klang);
    if (datei.isEmpty())
    {
        if (m_zeilen[einer].isEmpty()) m_zeilen[einer] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(klang));
        return true;
    }
    if (!QFileInfo(datei).isFile()) return false;  // dekodieren: die Engine weiss, was daraus wird
    schluessel = klangSchluessel(klang, datei, m_rate);
    m_ergebnis[einer] = tonspeicher().hole(schluessel);
    return m_ergebnis[einer] != nullptr;
}

bool Tonauftrag::lade(std::size_t einer)
{
    QString schluessel;
    Geholt* geholt = nullptr;
    if (ausSpeicher(einer, schluessel, geholt)) return false;
    const QString& klang = m_einzeln[einer];
    if (geholt != nullptr)
    {
        // ein Ton: die Aufnahmen seiner Sample-Schichten einmal dekodieren und merken (Stufe 11a)
        {
            const std::lock_guard<std::mutex> halt(geholt->sperre);
            if (!geholt->samples)
            {
                for (const Schicht& schicht : geholt->instrument->schichten)
                {
                    if (schicht.schwingung != Schwingung::Sample || !schicht.an) continue;
                    if (sampleDaten(schicht.sample) != nullptr) continue;
                    const QString datei = sampleDatei(schicht.sample);
                    if (!datei.isEmpty()) merkeSampleDaten(schicht.sample, kSampleRate, m_dekodierer(datei, kSampleRate, kKlangMaxSekunden));
                    if (sampleDaten(schicht.sample) == nullptr && !geholt->zeilen.contains(sampleZeile(schicht.sample)))
                        geholt->zeilen << sampleZeile(schicht.sample);
                }
                geholt->samples = true;
            }
        }
        // 31e-2: einmal gerechnet — ein Fenster des Mitschwingens, das die Kraft dieses Tons braucht, wartet auf ihn; in den
        // Speicher kommt er nur, wenn der Auftrag nicht abgebrochen ist (LS1 a)
        const auto gilt = [this] { return !m_abbruch.load(); };
        std::shared_ptr<const Klang> neu;
        if (MitschwingFenster fenster; zerlegeMitschwingKlang(klang, fenster))
            neu = rechneEinmal(schluessel, [&] { return rendereMitschwingen(*geholt->instrument, geholt->abdruck, fenster, m_rate); }, gilt);
        else
        {
            TonAngabe ton;
            (void)zerlegeTon(klang, ton);
            neu = rechneEinmal(
                schluessel,
                [&] {
                    const KraftAbdruckAmThread amThread(geholt->abdruck);  // 31e-2: die Kraft unter diesem Abdruck ablegen
                    return rendereTon(*geholt->instrument, ton, m_rate);
                },
                gilt);
        }
        if (m_abbruch.load()) return true;  // LS1 a: vielleicht mitten im Ton abgebrochen — der Ton gilt nicht
        m_ergebnis[einer] = std::move(neu);
        return true;
    }
    // ein Wave-Muster (Stufe 15c): so viel der Datei dekodieren, wie der Klang braucht, dann schneiden
    if (istWaveKlang(klang))
    {
        WaveKlang wave;
        (void)zerlegeWaveKlang(klang, wave);
        const auto anfang = Uhr::now();
        const std::vector<float> datei = m_dekodierer(klangDatei(wave.datei), m_rate, waveBedarfSekunden(wave));
        if (datei.empty())
        {
            m_zeilen[einer] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(wave.datei));
            return true;
        }
        // Stufe 15i: mit Autotune der Verlauf der ganzen Datei (pYIN, gemerkt je Inhalt)
        std::optional<Tonhoehenverlauf> verlauf;
        if (!wave.autotune.empty())
        {
            verlauf = tonhoehenverlaufVon(klangDatei(wave.datei), m_dekodierer, m_rate);
            if (!verlauf) m_zeilen[einer] << QStringLiteral("Pitch not measured, Autotune off: %1").arg(QDir::toNativeSeparators(wave.datei));
        }
        auto geteilt = std::make_shared<const Klang>(rechneWave(wave, datei, m_rate, verlauf ? &*verlauf : nullptr));
        if (!schluessel.isEmpty()) tonspeicher().lege(schluessel, geteilt, msSeit(anfang));
        m_ergebnis[einer] = std::move(geteilt);
        return true;
    }
    // eine eingefrorene Wellenform (Stufe 30f): aus dem Ordner `frozen`. Laesst sie sich nicht
    // lesen, geht sie — wer plant, nimmt den Clip dann live (`frozenFehlt`, `eingefrorenVon`)
    if (const QString abdruck = abdruckVonKlang(klang); !abdruck.isEmpty())
    {
        const auto anfang = Uhr::now();
        std::optional<std::vector<float>> welle = holeFrozen(abdruck.toLatin1(), m_rate);
        if (welle && !welle->empty())
        {
            Klang neu;
            neu.daten = std::move(*welle);
            auto geteilt = std::make_shared<const Klang>(std::move(neu));
            tonspeicher().lege(schluessel, geteilt, msSeit(anfang));
            m_ergebnis[einer] = std::move(geteilt);
            return true;
        }
        vergissFrozen(abdruck.toLatin1());
        m_zeilen[einer] << QStringLiteral("Frozen clip not readable, playing live: %1").arg(abdruck);
        return true;
    }
    // ein dekodierter Klang (TV3 a)
    const QString datei = klangDatei(klang);
    const auto anfang = Uhr::now();
    Klang neu;
    neu.daten = m_dekodierer(datei, m_rate, kKlangMaxSekunden);
    if (!neu.daten.empty())
    {
        auto geteilt = std::make_shared<const Klang>(std::move(neu));
        if (!schluessel.isEmpty()) tonspeicher().lege(schluessel, geteilt, msSeit(anfang));
        m_ergebnis[einer] = std::move(geteilt);
    }
    else
        m_zeilen[einer] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(klang));
    return true;
}

namespace
{
/// Die Zahl der Kerne (nicht der logischen Prozessoren); 0 = nicht zu erfahren.
int kerne()
{
#if defined(_WIN32)
    DWORD length = 0;
    (void)GetLogicalProcessorInformation(nullptr, &length);
    if (length == 0) return 0;
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> info(length / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if (!GetLogicalProcessorInformation(info.data(), &length)) return 0;
    int zahl = 0;
    for (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION& i : info)
        if (i.Relationship == RelationProcessorCore) ++zahl;
    return zahl;
#else
    return 0;
#endif
}
}  // namespace

int Tonauftrag::rechenThreads()
{
    // LS3-1 a (S253): je Kern ein Thread, einer bleibt frei — zwei Threads je Kern machen jeden Ton fast doppelt so langsam
    // (ein Harfenton 37,2 s auf 31 Threads gegen 22,9 s auf 15), und die Wartezeit haengt am laengsten Ton
    static const int zahl = [] {
        const int k = kerne();
        return std::max(1, (k > 0 ? k : static_cast<int>(std::thread::hardware_concurrency())) - 1);
    }();
    return zahl;
}

std::optional<double> Tonauftrag::rechenzeitImSpeicherMs()
{
    double summe = 0.0;
    for (std::size_t einer = 0; einer < m_einzeln.size(); ++einer)
    {
        QString schluessel;
        Geholt* geholt = nullptr;
        (void)ausSpeicher(einer, schluessel, geholt);
        if (schluessel.isEmpty()) continue;  // nicht zu laden (oder eine Datei, die es nicht gibt): still
        const std::optional<double> zeit = tonspeicher().rechenzeitMs(schluessel);
        if (!zeit) return std::nullopt;
        summe += *zeit;
    }
    return summe;
}

Tonauftrag::Rechenzeit Tonauftrag::rechenzeitBisher()
{
    Rechenzeit r;
    for (std::size_t einer = 0; einer < m_einzeln.size(); ++einer)
    {
        QString schluessel;
        Geholt* geholt = nullptr;
        (void)ausSpeicher(einer, schluessel, geholt);
        if (schluessel.isEmpty()) continue;
        if (const std::optional<double> zeit = tonspeicher().rechenzeitMs(schluessel))
        {
            r.gemessenMs += *zeit;
            ++r.gemessen;
        }
        else
            ++r.offen;
    }
    return r;
}

Klaenge Tonauftrag::klaenge() const
{
    Klaenge klaenge;
    klaenge.reserve(m_platz.size());
    for (const std::size_t einer : m_platz) klaenge.push_back(m_ergebnis[einer]);
    return klaenge;
}

Klaenge Tonauftrag::klaengeBisher() const
{
    Klaenge klaenge;
    klaenge.reserve(m_platz.size());
    for (const std::size_t einer : m_platz)
        klaenge.push_back(m_lauf[einer].phase.load(std::memory_order_acquire) == 2 ? m_ergebnis[einer] : nullptr);
    return klaenge;
}

Tonauftrag::Schaetzung Tonauftrag::schaetze() const
{
    constexpr double kUnbekannt = std::numeric_limits<double>::infinity();
    constexpr double kMeldetAb = 0.02;  // darunter sagt der gemeldete Anteil noch nichts
    constexpr double kNochNicht = 1e-3;  // ein laufender Klang ist nie fertig: 0 s heisst „da“
    const std::size_t n = m_einzeln.size();
    const double jetzt = seitBeginnS();
    // je Klang: Phase, Verstrichenes, die geschaetzte ganze Dauer (∞ = nicht zu schaetzen)
    std::vector<int> phase(n);
    std::vector<double> verstrichen(n, 0.0), dauer(n, kUnbekannt);
    std::map<QString, std::pair<double, int>> fertigJeArt;  // Summe, Zahl der gerechneten
    std::map<QString, double> laufendJeArt;                 // laengste Schaetzung eines laufenden
    for (std::size_t i = 0; i < n; ++i)
    {
        const Lauf& l = m_lauf[i];
        phase[i] = l.phase.load(std::memory_order_acquire);
        if (phase[i] == 2)
        {
            dauer[i] = l.dauerS.load();
            if (l.gerechnet.load())
            {
                auto& [summe, zahl] = fertigJeArt[l.art];
                summe += dauer[i];
                ++zahl;
            }
        }
        else if (phase[i] == 1)
        {
            verstrichen[i] = std::max(0.0, jetzt - l.beginnS.load());
            const double anteil = l.stand.anteil.load(std::memory_order_relaxed);
            if (anteil > kMeldetAb)
            {
                dauer[i] = verstrichen[i] / anteil;
                laufendJeArt[l.art] = std::max(laufendJeArt[l.art], dauer[i]);
            }
        }
    }
    const auto mittel = [&](const QString& art) {
        if (const auto f = fertigJeArt.find(art); f != fertigJeArt.end() && f->second.second > 0)
            return f->second.first / f->second.second;
        if (const auto l = laufendJeArt.find(art); l != laufendJeArt.end()) return l->second;
        return kUnbekannt;
    };
    for (std::size_t i = 0; i < n; ++i)
        if (phase[i] == 0)
            dauer[i] = mittel(m_lauf[i].art);
        else if (phase[i] == 1 && !std::isfinite(dauer[i]))
        {
            // ueber den Mittelwert hinaus sagt er nichts mehr: noch einmal so lange wie bisher (S304) — ein Rest von 0 hiesse
            // „fertig“, der Spieler begaenne ohne den Klang (das erste Fenster des Mitschwingens der Etude, 28 s)
            const double m = mittel(m_lauf[i].art);
            dauer[i] = !std::isfinite(m) ? kUnbekannt : m > verstrichen[i] ? m : 2.0 * verstrichen[i];
        }

    // der Balken: was nicht zu schaetzen ist, zaehlt wie der Mittelwert der geschaetzten
    double summeBekannt = 0.0;
    int bekannt = 0;
    for (std::size_t i = 0; i < n; ++i)
        if (std::isfinite(dauer[i]))
        {
            summeBekannt += dauer[i];
            ++bekannt;
        }
    const double ersatz = bekannt > 0 ? summeBekannt / bekannt : 1.0;
    double ganz = 0.0, getan = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double d = std::isfinite(dauer[i]) ? dauer[i] : ersatz;
        ganz += d;
        getan += phase[i] == 2 ? d : phase[i] == 1 ? std::min(verstrichen[i], d) : 0.0;
    }
    Schaetzung s;
    s.anteil = n == 0 || fertig() ? 1.0 : ganz > 0.0 ? std::clamp(getan / ganz, 0.0, 1.0) : 0.0;

    // das Ende je Klang: die laufenden auf ihren Threads, die wartenden in der Folge auf den naechsten freien
    std::vector<double> ende(n, 0.0);
    std::vector<double> frei;  // je Thread: frei ab (s ab jetzt)
    for (std::size_t i = 0; i < n; ++i)
        if (phase[i] == 1)
        {
            ende[i] = std::isfinite(dauer[i]) ? std::max(kNochNicht, dauer[i] - verstrichen[i]) : kUnbekannt;
            frei.push_back(ende[i]);
        }
    const std::size_t threads = std::max<std::size_t>(1, m_threads.size());
    while (frei.size() < threads) frei.push_back(0.0);
    std::sort(frei.begin(), frei.end());
    for (const std::size_t i : m_folge)
    {
        if (phase[i] != 0) continue;
        std::pop_heap(frei.begin(), frei.end(), std::greater<>());  // `frei` als kleinster zuerst
        double& ab = frei.back();
        ende[i] = ab + dauer[i];  // ∞ bleibt ∞
        ab = ende[i];
        std::push_heap(frei.begin(), frei.end(), std::greater<>());
    }
    double rest = 0.0;
    bool alleBekannt = true;
    s.endeS.reserve(m_platz.size());
    for (const std::size_t einer : m_platz)
        s.endeS.push_back(std::isfinite(ende[einer]) ? std::optional<double>(ende[einer]) : std::nullopt);
    for (std::size_t i = 0; i < n; ++i)
    {
        if (!std::isfinite(ende[i])) alleBekannt = false;
        else rest = std::max(rest, ende[i]);
    }
    if (alleBekannt) s.restS = rest;
    return s;
}

QStringList Tonauftrag::bericht() const
{
    // in der Reihenfolge der Namen: ein Ton bringt die Zeilen seines Instruments mit
    QStringList alle;
    const auto nimm = [&alle](const QStringList& zeilen) {
        for (const QString& zeile : zeilen)
            if (!alle.contains(zeile)) alle << zeile;
    };
    for (const std::size_t einer : m_platz)
    {
        nimm(m_zeilen[einer]);
        TonAngabe ton;
        MitschwingFenster fenster;  // 31e-2: auch ein Fenster bringt die Zeilen seines Instruments mit
        if (istTon(m_einzeln[einer]) && zerlegeTon(m_einzeln[einer], ton))
        {
            if (const Geholt* geholt = m_gemeinsam->finde(ton.instrument)) nimm(geholt->zeilen);
        }
        else if (zerlegeMitschwingKlang(m_einzeln[einer], fenster))
        {
            if (const Geholt* geholt = m_gemeinsam->finde(fenster.instrument)) nimm(geholt->zeilen);
        }
    }
    return alle;
}

}  // namespace lumi::loop
