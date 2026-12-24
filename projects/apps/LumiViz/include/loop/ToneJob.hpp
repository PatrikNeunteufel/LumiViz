/**
 * @file Tonauftrag.hpp
 * @brief Loop: die Klaenge eines Loops laden — im Hintergrund auf mehreren Kernen
 *        (docs/audio/Spielweisen_Konzept.md §4.5, Stufe 29c; Entscheide H1 a, TV3 a)
 *
 * Ein Auftrag bekommt Klangnamen (`Loop::klangNamen`, `Ablauf::klangNamen`) und
 * eine Rate und liefert je Name einen Klang: aus dem Tonspeicher, gerechnet
 * (`rendereTon`), dekodiert oder — `frozen:<abdruck>`, seit Stufe 30f — als
 * eingefrorene Wellenform aus dem Ordner `frozen` gelesen. Jeder Name wird einmal geladen, auch wenn er
 * mehrfach vorkommt. Dekodiert wird ueber einen `Dekodierer` — eine Funktion,
 * nicht die ganze Engine (TV3 a); er muss von mehreren Threads zugleich gerufen
 * werden duerfen.
 *
 * Zwei Wege mit derselben Arbeit: `rechneHier` laedt auf dem rufenden Thread
 * (so laedt `ladeKlaenge`), `starte` auf einem Pool von Threads (Kerne − 1);
 * dann zeigen `erledigt`/`gesamt` den Fortschritt, `brichAb` haelt an, `fertig`
 * sagt, ob alles da ist. Der Bericht steht in der Reihenfolge der Namen, gleich
 * welcher Thread was zuerst fand.
 *
 * Lebenszyklus (Bootstrap_Integration.md §6.7): ein Auftrag, dessen Dekodierer
 * eine Engine nutzt, wird abgebrochen und zerstoert, bevor die Engine herunterfaehrt;
 * der Destruktor bricht ab und wartet auf seine Threads.
 */
#pragma once

#include "loop/ComputeCore.hpp"
#include "loop/ToneState.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

namespace lumi::loop
{

/// Eine Datei dekodieren: ganz, Stereo, in `rate`, hoechstens `maxSekunden`. Leer = nicht zu lesen.
using Decoder = std::function<std::vector<float>(const QString& file, int rate, double maxSeconds)>;

class ToneJob
{
public:
    ToneJob(QStringList names, int rate, Decoder decoder);
    ~ToneJob();
    ToneJob(const ToneJob&) = delete;
    ToneJob& operator=(const ToneJob&) = delete;

    /// Nur nachsehen (TV6 a): liegt jeder Klang schon im Tonspeicher, ist der Auftrag danach
    /// fertig, ohne dass etwas gerechnet oder dekodiert wurde — true. Sonst false; was sich
    /// fand, ist gemerkt, und `rechneHier` oder `starte` laden den Rest. Holt die
    /// Instrumente (ihre Dateien), dekodiert aber nichts.
    [[nodiscard]] bool fromCache();
    /// Alles auf dem rufenden Thread laden; danach ist der Auftrag fertig.
    void computeHere();
    /// Im Hintergrund laden, auf `threads` Threads (0 = Kerne − 1, mindestens einer).
    void start(int threads = 0);
    /// LS2 a (S253): die Folge, in der gerechnet wird — je Name (Reihenfolge der Namen) ein Rang, kleiner zuerst: der
    /// erste Einsatz in Frames bei der Rate des Auftrags (ein Fenster des Mitschwingens rueckt darin um seine Kraefte). Kommt ein Name mehrfach vor, gilt sein kleinster Rang; gleiche Raenge
    /// bleiben in der Reihenfolge der Namen. Vor `starte`; ohne Aufruf die Reihenfolge der Namen.
    void setSequence(const std::vector<double>& rankPerName);

    /// LS1-1 a (S253): was der Auftrag waehrend des Rechnens schaetzt.
    struct Estimate
    {
        /// 0 … 1, gewichtet nach der (geschaetzten) Rechenzeit je Klang, nicht nach der Zahl
        double share = 0.0;
        /// so viele Sekunden noch, bis alles fertig ist; leer = noch nicht zu schaetzen
        std::optional<double> restS;
        /// je Name (Reihenfolge der Namen): in so vielen Sekunden ist er fertig, 0 = fertig; leer = nicht zu schaetzen
        std::vector<std::optional<double>> endS;
    };
    /// Die Schaetzung jetzt. Ein Klang, der gerade rechnet und seinen Anteil meldet (`Tonstand`), braucht Verstrichenes
    /// durch Anteil; einer ohne Meldung und jeder, der noch wartet, so lange wie im Mittel die fertigen Klaenge seines
    /// Instruments (aus dem Speicher geholte zaehlen nicht) — ohne fertigen so lange wie der laengste laufende seines
    /// Instruments, sonst ist er nicht zu schaetzen. Laeuft einer ohne Meldung schon laenger als dieser
    /// Mittelwert, rechnet sie noch einmal das Verstrichene dazu (S304). Die Wartenden verteilt sie in der Folge auf die
    /// Threads. Nur ein fertiger Klang hat das Ende 0.
    [[nodiscard]] Estimate estimate() const;
    /// Je Name der Klang, soweit er schon fertig ist (sonst `nullptr`) — sicher, waehrend gerechnet wird.
    [[nodiscard]] Sounds soundsSoFar() const;

    /// Anhalten: kein neuer Name wird mehr begonnen; ein Ton, der in Stuecken rechnet (`Tonstand`), hoert mitten im Ton
    /// auf und gilt nicht. Wartet nicht.
    void abort();
    /// Warten, bis alle Threads fertig oder abgebrochen sind.
    void wait();

    [[nodiscard]] bool done() const { return m_doneCount.load() == total(); }
    /// Kein Thread des Auftrags arbeitet mehr (fertig oder nach `brichAb` angehalten) —
    /// dann blockiert der Destruktor nicht.
    [[nodiscard]] bool isResting() const { return m_running.load() == 0; }
    [[nodiscard]] bool cancelled() const { return m_cancel.load(); }
    [[nodiscard]] int doneCount() const { return m_doneCount.load(); }
    /// Die verschiedenen Namen — so viel ist zu tun.
    [[nodiscard]] int total() const { return static_cast<int>(m_uniqueNames.size()); }

    /// Je Name ein Klang, in der Reihenfolge der Namen; `nullptr` = nicht zu laden
    /// (oder noch nicht da). Erst nach `warte` oder `rechneHier` vollstaendig.
    [[nodiscard]] Sounds sounds() const;
    /// Was nicht zu laden war, in der Reihenfolge der Namen, jede Zeile einmal.
    [[nodiscard]] QStringList report() const;

    /// Die Summe der Zeiten, die die Klaenge zum Rechnen oder Dekodieren brauchten, so wie
    /// der Tonspeicher sie gemerkt hat (Stufe 30h, F4 a, FZ6 a) — jeder Name einmal; was nicht
    /// zu laden ist, zaehlt nicht. Leer = einer liegt nicht im Speicher. Laedt nichts.
    [[nodiscard]] std::optional<double> cachedComputeTimeMs();
    /// FZ9 a (S259): wie `rechenzeitImSpeicherMs`, aber auch, solange erst ein Teil gemessen ist.
    struct ComputeTime
    {
        double measuredMs = 0.0;  ///< die Summe der gemessenen
        int measuredCount = 0;         ///< so viele Namen mit Zeit
        int open = 0;            ///< so viele zu ladende Namen ohne Zeit
    };
    [[nodiscard]] ComputeTime computeTimeSoFar();

    /// So viele Threads rechnen in einem Auftrag, wenn `starte` sie waehlt: Kerne − 1, mindestens einer — Kerne, nicht
    /// logische Prozessoren (LS3-1 a, S253); ist ihre Zahl nicht zu erfahren, die logischen.
    [[nodiscard]] static int computeThreads();

private:
    struct Shared;  ///< je Instrument einmal geholt, unter einer Sperre
    struct Fetched;
    /// Je einzelnem Namen, was beim Rechnen geschieht (LS1-1 a) — der Thread schreibt, `schaetze` liest.
    struct Run
    {
        std::atomic<int> phase{0};          ///< 0 wartet, 1 rechnet, 2 fertig (dann gilt `m_ergebnis`)
        std::atomic<bool> computed{false}; ///< wirklich gerechnet oder dekodiert, nicht aus dem Speicher
        std::atomic<double> startS{0.0};   ///< seit `m_beginn`
        std::atomic<double> durationS{0.0};
        ToneState status;
        QString art;                        ///< das Instrument eines Tons; leer bei einer Datei
    };
    [[nodiscard]] double sinceStartS() const;
    void work();
    /// true = der Klang wurde gerechnet oder dekodiert (nicht aus dem Speicher geholt)
    bool load(std::size_t single);
    /// Den Klang aus dem Speicher holen, ohne zu rechnen; der Schluessel fuer `lade`.
    /// `geholt` = das Instrument eines Tons (nullptr bei einer Datei).
    bool fromCache(std::size_t single, QString& key, Fetched*& fetched);

    QStringList m_names;
    int m_rate = 0;
    Decoder m_decoder;
    std::vector<QString> m_uniqueNames;           ///< jeder Name einmal
    std::vector<std::size_t> m_slot;         ///< je Name: sein Index in `m_einzeln`
    std::vector<std::shared_ptr<const Sound>> m_result;  ///< je einzelnem Namen
    std::vector<QStringList> m_reportLines;        ///< je einzelnem Namen sein Bericht
    std::unique_ptr<Shared> m_shared;
    std::unique_ptr<Run[]> m_runs;            ///< je einzelnem Namen
    std::vector<std::size_t> m_sequence;         ///< die Indizes in `m_einzeln` in der Folge des Rechnens
    std::chrono::steady_clock::time_point m_start = std::chrono::steady_clock::now();
    std::atomic<std::size_t> m_next{0};
    std::atomic<int> m_doneCount{0};
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_running{0};            ///< Threads, die noch arbeiten
    std::vector<std::thread> m_threads;
};

}  // namespace lumi::loop
