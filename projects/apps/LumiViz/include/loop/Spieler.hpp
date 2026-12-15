/**
 * @file Spieler.hpp
 * @brief Loop: ein Loop spielt allein, ohne Composer
 *        (docs/audio/Loop_Konzept.md, Entscheide L4 a und L7 a, Stufe 5b)
 *
 * Der Spieler uebernimmt den Ton fuer das Loop-Panel: ein eigener Mixer in der
 * Audio-Engine, darin der `Klangerzeuger`. Wer spielt, hat den Ton —
 * **Rangfolge Composer, Loop-Panel, Player** (Entscheid Patrik S108):
 *
 * - Fuehrt der Composer den Ton, spielt der Spieler nicht: `starte` lehnt ab,
 *   und ein laufender haelt im naechsten Takt von selbst an.
 * - Solange der Spieler spielt, schweigt der Player. Beim Anhalten spielt er
 *   weiter, wenn er vorher spielte.
 * - Lautstaerke und Mute des Players gelten fuer den Mixer des Loops (wie
 *   beim Composer).
 *
 * Kein Qt-Objekt, kein Zeitgeber: wer ihn haelt, ruft `takt`. Laeuft gegen
 * `IAudioEngine` und `IAudioPlayer` — im Test gegen beide aus Pappe.
 *
 * Seit Stufe 29d (Entscheide H2 a, TV5 a, TV6 a) laedt er seine Klaenge ueber
 * einen `Tonauftrag`: liegt alles im Tonspeicher, spielt er sofort; sonst
 * rechnet der Auftrag im Hintergrund. `starte` uebernimmt dann schon den Ton,
 * spielt aber still (`wartet`), bis die Toene da sind — `takt` schaltet um und
 * beginnt von vorn (oder an der Stelle, zu der inzwischen gesprungen wurde).
 * Aendert sich der Loop waehrend er spielt, klingt das bisherige Programm, bis
 * die neuen Toene fertig sind (`bereitet`). `ladeVor` rechnet die Toene eines
 * geoeffneten Loops vorab, ohne zu spielen; Play uebernimmt einen solchen
 * Auftrag. Seine Threads enden mit dem Spieler — er stirbt vor der Engine
 * (Bootstrap_Integration.md §6.7).
 *
 * Seit Stufe 30f spielen eingefrorene Clips ihre Wellenform (`eingefrorenVon`); laesst
 * sich eine nicht laden, plant er neu, und der Clip spielt live.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Klangerzeuger.hpp"
#include "loop/Loop.hpp"
#include "loop/Tonauftrag.hpp"

#include <QStringList>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class IAudioPlayer;

namespace lumi::loop
{

class Spieler
{
public:
    /// Hat ein Hoeherer den Ton (der Composer)? Leer = es gibt keinen.
    using Vorrang = std::function<bool()>;

    explicit Spieler(Vorrang vorrang = {});
    ~Spieler();
    Spieler(const Spieler&) = delete;
    Spieler& operator=(const Spieler&) = delete;

    /// Den Loop setzen, der gespielt wird (er wird gerichtet). Spielt der
    /// Spieler, gilt er ab dem naechsten Block; die Klaenge werden nur neu
    /// geladen, wenn sich die Klaenge der Spuren geaendert haben.
    void setzeLoop(const Loop& loop);
    [[nodiscard]] const Loop& loop() const { return m_loop; }

    /// Den Ton uebernehmen und von vorn spielen. false = der Composer hat
    /// den Ton, oder die Engine hat keinen Mixer — dann bleibt alles, wie es
    /// war. Spielt er schon, beginnt er von vorn. Fehlen Toene, spielt er still,
    /// bis sie da sind (`wartet`).
    bool starte(IAudioEngine& engine, IAudioPlayer& player);
    /// Die Toene des gesetzten Loops vorab rechnen, ohne zu spielen (H1 a: beim
    /// Oeffnen eines Loops). Spielt er schon, tut es nichts.
    void ladeVor(IAudioEngine& engine);
    /// Er hat den Ton, aber noch kein Programm: die Toene werden gerechnet (TV5 a, A).
    [[nodiscard]] bool wartet() const { return spielt() && m_wartet; }
    /// Ein Auftrag rechnet fuer das Spielen — beim Warten oder nach einer Bearbeitung
    /// (TV5 a, A und C). Nicht beim Vorladen.
    [[nodiscard]] bool bereitet() const { return spielt() && m_auftrag != nullptr; }
    /// Rechnet ein Auftrag aus `ladeVor`?
    [[nodiscard]] bool laedtVor() const { return m_vorab != nullptr; }
    /// Wie weit der Auftrag ist: fertige und alle Klaenge; 0 und 0 ohne Auftrag.
    [[nodiscard]] int vorbereitet() const { return m_auftrag != nullptr ? m_auftrag->erledigt() : 0; }
    [[nodiscard]] int vorzubereiten() const { return m_auftrag != nullptr ? m_auftrag->gesamt() : 0; }
    /// LS1 a (S253): wie weit der Auftrag ist, nach der geschaetzten Rechenzeit gewichtet (0 … 1); 1 ohne Auftrag.
    [[nodiscard]] double vorbereitungsAnteil() const;
    /// LS1-1 a: so viele Sekunden noch, bis alle Toene da sind; leer = noch nicht zu schaetzen oder kein Auftrag.
    [[nodiscard]] std::optional<double> vorbereitungRestS() const;
    /// LS2 a: er spielt schon, waehrend noch Toene gerechnet werden (`wartet` ist dann false).
    [[nodiscard]] bool spieltVorab() const { return spielt() && m_teilweise; }
    /// LS2 a: er steht an der Stelle, an der ein Ton noch fehlt, und wartet still auf ihn.
    [[nodiscard]] bool haeltAn() const;
    /// Warten, bis der laufende Auftrag fertig ist, und umschalten — blockiert. Fuer
    /// Tests und Messungen.
    void warteAufToene();
    /// Anhalten und den Ton freigeben. Mit `playerWeiter` spielt der Player
    /// weiter, wenn er beim Uebernehmen spielte.
    void halte(bool playerWeiter = true);
    [[nodiscard]] bool spielt() const { return m_engine != nullptr; }
    /// Darf er gerade spielen — oder hat ein Hoeherer den Ton?
    [[nodiscard]] bool darfSpielen() const { return !(m_vorrang && m_vorrang()); }

    /// Ein Takt (rund 30-mal je Sekunde): haelt an, wenn der Composer den Ton
    /// uebernommen hat; haelt den Player still; fuehrt die Lautstaerke nach.
    void takt();

    /// Der Mixer des Loops — Spektrum und Wellenform fuer die Visuals.
    /// INVALID_STREAM = er spielt nicht.
    [[nodiscard]] AudioStreamHandle mixer() const { return m_mixer; }
    /// An diese Stelle des Durchlaufs springen, in Schritten (Entscheid Patrik
    /// B4, S124). Echo und Hall vergessen dabei, was sie gehoert haben
    /// (`kSprungMs`). false = er spielt nicht.
    bool springe(double schritt);
    /// Die Stelle im laufenden Durchlauf, in Schritten (mit Bruchteil); 0,
    /// wenn er nicht spielt.
    [[nodiscard]] double stelleSchritte() const;
    /// Stufe 15k-1 (WV10-1 a): die Uhr der Wiedergabe — die Stelle des Klangerzeugers in
    /// Abtastwerten seit dem Anfang, ohne Umbruch am Ende des Durchlaufs. Im Ton-Thread
    /// geschrieben, in jedem Thread lesbar (die Uhr einer Aufnahme).
    [[nodiscard]] std::int64_t uhr() const { return m_erzeuger.stelle(); }
    /// Der groesste Betrag der Summe seit dem letzten Aufruf — vor der
    /// Lautstaerke des Players. Ueber 1 uebersteuert der Loop (L6 a).
    [[nodiscard]] float nimmSpitze() { return m_erzeuger.nimmSpitze(); }
    /// Was beim letzten Laden der Klaenge auffiel (`Sound not loaded: …`).
    [[nodiscard]] const QStringList& bericht() const { return m_bericht; }

    /// Der Spieler, der gerade spielt — es gibt nur einen Ton, also
    /// hoechstens einen. nullptr = keiner.
    [[nodiscard]] static Spieler* spielender();

private:
    /// Was ein Auftrag laedt — und wozu ein fertiger Satz Klaenge gehoert.
    struct Satz
    {
        QStringList namen;
        int rate = 0;
        std::uint64_t fassung = 0;  ///< `instrumentFassung()` beim Anstossen
        Eingefroren eingefroren;    ///< die Clips, die ihre Wellenform spielen (Stufe 30f)
        bool operator==(const Satz&) const = default;
    };
    /// `vonVorn`: er beginnt gerade — fehlen Toene, spielt er still bis dahin.
    /// LS2 a: je Name der erste Einsatz im Durchlauf ab Schritt 0 (Abtastwerte; ∞ = nie gebraucht).
    struct Einsaetze
    {
        std::vector<double> frames;
        std::int64_t durchlauf = 0;
        double schrittFrames = 0.0;
        /// Fuer die Startstelle mit Tempo-Spur (S276): wie im Ablauf; leer = `schrittFrames` gilt ueberall.
        std::vector<TempoPunkt> tempo;
        double bpm = 0.0;
        int schritteJeSchlag = 0;
        int rate = 0;
    };
    [[nodiscard]] Einsaetze einsaetzeVon(const Satz& satz) const;
    /// Ein neuer Auftrag fuer `satz`, in der Folge der Einsaetze (LS2 a); seine Einsaetze nach `einsatz`.
    [[nodiscard]] std::unique_ptr<Tonauftrag> neuerAuftrag(const Satz& satz, IAudioEngine& engine, Einsaetze& einsatz) const;
    /// Der Abstand vom Start bis zum ersten Einsatz des Namens `i` in Abtastwerten; leer = nie gebraucht.
    [[nodiscard]] std::optional<double> abStart(std::size_t i) const;
    /// LS2-1 a: ist jeder Ton nach der Schaetzung mit Zuschlag vor seinem Einsatz fertig?
    [[nodiscard]] bool sicherVoraus(const Tonauftrag::Schaetzung& s) const;
    /// LS2 a: das Programm mit den Klaengen, die schon da sind, und der Grenze vor dem ersten fehlenden.
    void spieleVorab(const Tonauftrag::Schaetzung& s);
    /// LS2 a: beim Warten den Start pruefen, beim Spielen vorab neue Klaenge nachreichen.
    void pruefeVorab();
    void ladeProgramm(bool vonVorn);
    /// Den Satz, den der Loop jetzt braucht.
    [[nodiscard]] Satz satzJetzt(int rate) const;
    /// Einen fertigen Auftrag uebernehmen: seine Klaenge, sein Bericht. false = eine
    /// eingefrorene Wellenform liess sich nicht laden (Stufe 30f): keine Klaenge, neu planen.
    bool nimmKlaenge(Tonauftrag& auftrag, const Satz& satz);
    /// Ist der Auftrag fertig: umschalten (und beim Warten von vorn beginnen).
    void schalteUm();
    /// Einen Auftrag abbrechen; er ruht, sobald sein letzter Name geladen ist.
    void verwirf(std::unique_ptr<Tonauftrag>& auftrag);
    void raeumeAuf();

    Vorrang m_vorrang;
    Loop m_loop;
    Klangerzeuger m_erzeuger;  ///< lebt laenger als seine Quelle im Mixer
    std::shared_ptr<const Klaenge> m_klaenge;
    Satz m_satz;               ///< wozu `m_klaenge` gehoert
    QStringList m_bericht;
    std::unique_ptr<Tonauftrag> m_auftrag;  ///< rechnet fuer das Spielen
    Satz m_auftragSatz;
    Einsaetze m_auftragEinsatz;             ///< die Einsaetze zu `m_auftragSatz`
    std::unique_ptr<Tonauftrag> m_vorab;    ///< rechnet vorab (`ladeVor`)
    Satz m_vorabSatz;
    Einsaetze m_vorabEinsatz;
    bool m_teilweise = false;               ///< LS2 a: spielt, waehrend `m_auftrag` noch rechnet
    int m_teilweiseErledigt = -1;           ///< so viele waren fertig beim letzten Programm vorab
    std::int64_t m_startFrame = 0;          ///< die Stelle, ab der er vorab spielt (im Durchlauf)
    std::vector<std::unique_ptr<Tonauftrag>> m_verworfen;  ///< abgebrochen, ihre Threads laufen noch aus
    bool m_wartet = false;
    double m_startSchritt = 0.0;  ///< wohin er beim Umschalten nach dem Warten springt
    std::uint64_t m_frozenGesehen = 0;  ///< `frozenFassung()` beim letzten Planen (Stufe 30g)

    IAudioEngine* m_engine = nullptr;
    IAudioPlayer* m_player = nullptr;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_quelle = INVALID_STREAM;
    bool m_playerSpielte = false;
    float m_laut = -1.0f;  ///< zuletzt am Mixer gesetzt
};

/// Der Mixer des spielenden Loops; INVALID_STREAM = es spielt keiner. Fuer
/// die Stelle, an der die Visuals ihren Ton holen (wie `composer::tonMixer`).
[[nodiscard]] AudioStreamHandle tonMixer();

}  // namespace lumi::loop
