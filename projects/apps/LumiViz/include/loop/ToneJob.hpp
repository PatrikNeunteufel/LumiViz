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
using Dekodierer = std::function<std::vector<float>(const QString& datei, int rate, double maxSekunden)>;

class Tonauftrag
{
public:
    Tonauftrag(QStringList namen, int rate, Dekodierer dekodierer);
    ~Tonauftrag();
    Tonauftrag(const Tonauftrag&) = delete;
    Tonauftrag& operator=(const Tonauftrag&) = delete;

    /// Nur nachsehen (TV6 a): liegt jeder Klang schon im Tonspeicher, ist der Auftrag danach
    /// fertig, ohne dass etwas gerechnet oder dekodiert wurde — true. Sonst false; was sich
    /// fand, ist gemerkt, und `rechneHier` oder `starte` laden den Rest. Holt die
    /// Instrumente (ihre Dateien), dekodiert aber nichts.
    [[nodiscard]] bool ausSpeicher();
    /// Alles auf dem rufenden Thread laden; danach ist der Auftrag fertig.
    void rechneHier();
    /// Im Hintergrund laden, auf `threads` Threads (0 = Kerne − 1, mindestens einer).
    void starte(int threads = 0);
    /// LS2 a (S253): die Folge, in der gerechnet wird — je Name (Reihenfolge der Namen) ein Rang, kleiner zuerst: der
    /// erste Einsatz in Frames bei der Rate des Auftrags (ein Fenster des Mitschwingens rueckt darin um seine Kraefte). Kommt ein Name mehrfach vor, gilt sein kleinster Rang; gleiche Raenge
    /// bleiben in der Reihenfolge der Namen. Vor `starte`; ohne Aufruf die Reihenfolge der Namen.
    void setzeFolge(const std::vector<double>& rangJeName);

    /// LS1-1 a (S253): was der Auftrag waehrend des Rechnens schaetzt.
    struct Schaetzung
    {
        /// 0 … 1, gewichtet nach der (geschaetzten) Rechenzeit je Klang, nicht nach der Zahl
        double anteil = 0.0;
        /// so viele Sekunden noch, bis alles fertig ist; leer = noch nicht zu schaetzen
        std::optional<double> restS;
        /// je Name (Reihenfolge der Namen): in so vielen Sekunden ist er fertig, 0 = fertig; leer = nicht zu schaetzen
        std::vector<std::optional<double>> endeS;
    };
    /// Die Schaetzung jetzt. Ein Klang, der gerade rechnet und seinen Anteil meldet (`Tonstand`), braucht Verstrichenes
    /// durch Anteil; einer ohne Meldung und jeder, der noch wartet, so lange wie im Mittel die fertigen Klaenge seines
    /// Instruments (aus dem Speicher geholte zaehlen nicht) — ohne fertigen so lange wie der laengste laufende seines
    /// Instruments, sonst ist er nicht zu schaetzen. Laeuft einer ohne Meldung schon laenger als dieser
    /// Mittelwert, rechnet sie noch einmal das Verstrichene dazu (S304). Die Wartenden verteilt sie in der Folge auf die
    /// Threads. Nur ein fertiger Klang hat das Ende 0.
    [[nodiscard]] Schaetzung schaetze() const;
    /// Je Name der Klang, soweit er schon fertig ist (sonst `nullptr`) — sicher, waehrend gerechnet wird.
    [[nodiscard]] Klaenge klaengeBisher() const;

    /// Anhalten: kein neuer Name wird mehr begonnen; ein Ton, der in Stuecken rechnet (`Tonstand`), hoert mitten im Ton
    /// auf und gilt nicht. Wartet nicht.
    void brichAb();
    /// Warten, bis alle Threads fertig oder abgebrochen sind.
    void warte();

    [[nodiscard]] bool fertig() const { return m_erledigt.load() == gesamt(); }
    /// Kein Thread des Auftrags arbeitet mehr (fertig oder nach `brichAb` angehalten) —
    /// dann blockiert der Destruktor nicht.
    [[nodiscard]] bool ruht() const { return m_laufend.load() == 0; }
    [[nodiscard]] bool abgebrochen() const { return m_abbruch.load(); }
    [[nodiscard]] int erledigt() const { return m_erledigt.load(); }
    /// Die verschiedenen Namen — so viel ist zu tun.
    [[nodiscard]] int gesamt() const { return static_cast<int>(m_einzeln.size()); }

    /// Je Name ein Klang, in der Reihenfolge der Namen; `nullptr` = nicht zu laden
    /// (oder noch nicht da). Erst nach `warte` oder `rechneHier` vollstaendig.
    [[nodiscard]] Klaenge klaenge() const;
    /// Was nicht zu laden war, in der Reihenfolge der Namen, jede Zeile einmal.
    [[nodiscard]] QStringList bericht() const;

    /// Die Summe der Zeiten, die die Klaenge zum Rechnen oder Dekodieren brauchten, so wie
    /// der Tonspeicher sie gemerkt hat (Stufe 30h, F4 a, FZ6 a) — jeder Name einmal; was nicht
    /// zu laden ist, zaehlt nicht. Leer = einer liegt nicht im Speicher. Laedt nichts.
    [[nodiscard]] std::optional<double> rechenzeitImSpeicherMs();
    /// FZ9 a (S259): wie `rechenzeitImSpeicherMs`, aber auch, solange erst ein Teil gemessen ist.
    struct Rechenzeit
    {
        double gemessenMs = 0.0;  ///< die Summe der gemessenen
        int gemessen = 0;         ///< so viele Namen mit Zeit
        int offen = 0;            ///< so viele zu ladende Namen ohne Zeit
    };
    [[nodiscard]] Rechenzeit rechenzeitBisher();

    /// So viele Threads rechnen in einem Auftrag, wenn `starte` sie waehlt: Kerne − 1, mindestens einer — Kerne, nicht
    /// logische Prozessoren (LS3-1 a, S253); ist ihre Zahl nicht zu erfahren, die logischen.
    [[nodiscard]] static int rechenThreads();

private:
    struct Gemeinsam;  ///< je Instrument einmal geholt, unter einer Sperre
    struct Geholt;
    /// Je einzelnem Namen, was beim Rechnen geschieht (LS1-1 a) — der Thread schreibt, `schaetze` liest.
    struct Lauf
    {
        std::atomic<int> phase{0};          ///< 0 wartet, 1 rechnet, 2 fertig (dann gilt `m_ergebnis`)
        std::atomic<bool> gerechnet{false}; ///< wirklich gerechnet oder dekodiert, nicht aus dem Speicher
        std::atomic<double> beginnS{0.0};   ///< seit `m_beginn`
        std::atomic<double> dauerS{0.0};
        Tonstand stand;
        QString art;                        ///< das Instrument eines Tons; leer bei einer Datei
    };
    [[nodiscard]] double seitBeginnS() const;
    void arbeite();
    /// true = der Klang wurde gerechnet oder dekodiert (nicht aus dem Speicher geholt)
    bool lade(std::size_t einer);
    /// Den Klang aus dem Speicher holen, ohne zu rechnen; der Schluessel fuer `lade`.
    /// `geholt` = das Instrument eines Tons (nullptr bei einer Datei).
    bool ausSpeicher(std::size_t einer, QString& schluessel, Geholt*& geholt);

    QStringList m_namen;
    int m_rate = 0;
    Dekodierer m_dekodierer;
    std::vector<QString> m_einzeln;           ///< jeder Name einmal
    std::vector<std::size_t> m_platz;         ///< je Name: sein Index in `m_einzeln`
    std::vector<std::shared_ptr<const Klang>> m_ergebnis;  ///< je einzelnem Namen
    std::vector<QStringList> m_zeilen;        ///< je einzelnem Namen sein Bericht
    std::unique_ptr<Gemeinsam> m_gemeinsam;
    std::unique_ptr<Lauf[]> m_lauf;            ///< je einzelnem Namen
    std::vector<std::size_t> m_folge;         ///< die Indizes in `m_einzeln` in der Folge des Rechnens
    std::chrono::steady_clock::time_point m_beginn = std::chrono::steady_clock::now();
    std::atomic<std::size_t> m_naechster{0};
    std::atomic<int> m_erledigt{0};
    std::atomic<bool> m_abbruch{false};
    std::atomic<int> m_laufend{0};            ///< Threads, die noch arbeiten
    std::vector<std::thread> m_threads;
};

}  // namespace lumi::loop
