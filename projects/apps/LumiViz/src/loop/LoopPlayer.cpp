/**
 * @file Spieler.cpp
 * @brief Loop: ein Loop spielt allein, ohne Composer (Stufe 5b; Toene im Hintergrund seit Stufe 29d)
 */

#include "loop/LoopPlayer.hpp"

#include "audio/IAudioPlayer.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lumi::loop
{

namespace
{

Spieler* g_spielender = nullptr;

/// LS2-1 a (S253): auf die geschaetzte Restzeit eines Tons kommt so viel Zuschlag, bevor er als rechtzeitig gilt.
constexpr double kVorausZuschlag = 1.2;
constexpr double kNie = std::numeric_limits<double>::infinity();

/// S276: der Frame im Durchlauf zu einer Stelle in Schritten — mit Tempo-Spur ueber die Zeitachse wie der Rechenkern
/// (SPT-3), ohne `schritt * schrittFrames` wie bisher.
double frameVonSchritt(const std::vector<TempoPunkt>& tempo, double bpm, int jeSchlag, int rate, double schrittFrames,
                       double schritt)
{
    if (tempo.empty() || rate <= 0 || bpm <= 0.0 || jeSchlag <= 0) return schritt * schrittFrames;
    return Tempoachse(bpm, jeSchlag, tempo).frameBei(schritt, rate);
}

/// Dekodieren ueber die Engine (TV3 a) — auf den Threads eines Auftrags.
Dekodierer dekodiererVon(IAudioEngine& engine)
{
    return [&engine](const QString& datei, int rate, double maxSekunden) { return engine.decodeStereo(datei, rate, maxSekunden); };
}

}  // namespace

Spieler::Spieler(Vorrang vorrang) : m_vorrang(std::move(vorrang))
{
    m_loop.richte();
}

Spieler::~Spieler()
{
    halte(false);
    // die Threads der Auftraege enden hier — vor der Engine (Bootstrap_Integration.md §6.7)
    m_vorab.reset();
    m_verworfen.clear();
}

Spieler* Spieler::spielender()
{
    return g_spielender;
}

AudioStreamHandle tonMixer()
{
    return g_spielender != nullptr ? g_spielender->mixer() : INVALID_STREAM;
}

void Spieler::setzeLoop(const Loop& loop)
{
    m_loop = loop;
    m_loop.richte();
    if (spielt()) ladeProgramm(false);
}

Spieler::Satz Spieler::satzJetzt(int rate) const
{
    // die Saiten der Instrumente (Stufe 23b): dieselbe Auskunft fuer Namen und Programm;
    // eine neu gespeicherte Instrument-Datei gibt andere Toene; eingefrorene Clips (Stufe 30f)
    // spielen ihre Wellenform, wenn sie zum jetzigen Abdruck vorliegt
    const InstrumentVon saiten = instrumentAuskunft();
    Eingefroren eingefroren = eingefrorenVon(m_loop, rate, saiten);
    QStringList namen = m_loop.klangNamen(saiten, eingefroren);
    return {std::move(namen), rate, instrumentFassung(), std::move(eingefroren)};
}

Spieler::Einsaetze Spieler::einsaetzeVon(const Satz& satz) const
{
    Einsaetze e;
    const Ablauf ablauf = plane(m_loop, satz.rate, instrumentAuskunft(), satz.eingefroren);
    e.durchlauf = ablauf.durchlaufFrames;
    e.schrittFrames = ablauf.schrittFrames;
    e.tempo = ablauf.tempo;
    e.bpm = ablauf.bpm;
    e.schritteJeSchlag = ablauf.schritteJeSchlag;
    e.rate = ablauf.rate;
    if (ablauf.klangNamen != satz.namen)
    {
        // nicht dieselben Namen (sollte nicht vorkommen): auf alle warten wie nach H2 a
        e.frames.assign(static_cast<std::size_t>(satz.namen.size()), 0.0);
        return e;
    }
    e.frames.assign(static_cast<std::size_t>(satz.namen.size()), kNie);
    for (const Stimme& stimme : ablauf.stimmen)
        if (stimme.klang >= 0 && !stimme.schlaege.empty())
        {
            double& f = e.frames[static_cast<std::size_t>(stimme.klang)];
            f = std::min(f, static_cast<double>(stimme.schlaege.front().frame));
        }
    return e;
}

std::unique_ptr<Tonauftrag> Spieler::neuerAuftrag(const Satz& satz, IAudioEngine& engine, Einsaetze& einsatz) const
{
    auto auftrag = std::make_unique<Tonauftrag>(satz.namen, satz.rate, dekodiererVon(engine));
    einsatz = einsaetzeVon(satz);
    auftrag->setzeFolge(einsatz.frames);  // LS2 a: was zuerst klingt, wird zuerst gerechnet
    return auftrag;
}

std::optional<double> Spieler::abStart(std::size_t i) const
{
    if (i >= m_auftragEinsatz.frames.size() || !std::isfinite(m_auftragEinsatz.frames[i])) return std::nullopt;
    const double e = m_auftragEinsatz.frames[i];
    const auto d = static_cast<double>(m_auftragEinsatz.durchlauf);
    if (d <= 0.0) return e;
    return std::fmod(e - static_cast<double>(m_startFrame) + d, d);
}

bool Spieler::sicherVoraus(const Tonauftrag::Schaetzung& s) const
{
    const double rate = std::max(1, m_auftragSatz.rate);
    for (std::size_t i = 0; i < s.endeS.size(); ++i)
    {
        const std::optional<double> ab = abStart(i);
        if (!ab) continue;                 // nie gebraucht
        if (!s.endeS[i]) return false;      // noch nicht zu schaetzen
        if (*s.endeS[i] > 0.0 && *s.endeS[i] * kVorausZuschlag > *ab / rate) return false;
    }
    return true;
}

void Spieler::spieleVorab(const Tonauftrag::Schaetzung& s)
{
    // die Grenze: der erste Einsatz eines Tons, der noch nicht da ist
    std::int64_t bis = std::numeric_limits<std::int64_t>::max();
    for (std::size_t i = 0; i < s.endeS.size(); ++i)
    {
        if (s.endeS[i] && *s.endeS[i] <= 0.0) continue;  // fertig
        if (const std::optional<double> ab = abStart(i)) bis = std::min(bis, m_startFrame + static_cast<std::int64_t>(std::floor(*ab)));
    }
    auto klaenge = std::make_shared<const Klaenge>(m_auftrag->klaengeBisher());
    m_erzeuger.setzeProgramm(baueProgramm(m_loop, m_auftragSatz.rate, std::move(klaenge), instrumentAuskunft(), m_auftragSatz.eingefroren, bis));
}

void Spieler::pruefeVorab()
{
    if (m_auftrag == nullptr || m_auftrag->fertig() || !(m_wartet || m_teilweise)) return;  // fertig: `schalteUm`
    const int erledigt = m_auftrag->erledigt();
    if (m_wartet)
    {
        const Tonauftrag::Schaetzung s = m_auftrag->schaetze();
        if (!sicherVoraus(s)) return;
        // LS2 a: sicher voraus — von der Startstelle an spielen, was da ist
        m_wartet = false;
        m_teilweise = true;
        const Einsaetze& e = m_auftragEinsatz;
        std::int64_t start = std::llround(
            frameVonSchritt(e.tempo, e.bpm, e.schritteJeSchlag, e.rate, e.schrittFrames, std::max(0.0, m_startSchritt)));
        if (m_auftragEinsatz.durchlauf > 0) start %= m_auftragEinsatz.durchlauf;
        m_startFrame = start;
        spieleVorab(m_auftrag->schaetze());
        m_erzeuger.setzeStelle(m_startFrame);
        m_teilweiseErledigt = erledigt;
        return;
    }
    if (erledigt != m_teilweiseErledigt)
    {
        spieleVorab(m_auftrag->schaetze());
        m_teilweiseErledigt = erledigt;
    }
}

double Spieler::vorbereitungsAnteil() const
{
    return m_auftrag != nullptr ? m_auftrag->schaetze().anteil : 1.0;
}

std::optional<double> Spieler::vorbereitungRestS() const
{
    return m_auftrag != nullptr ? m_auftrag->schaetze().restS : std::nullopt;
}

bool Spieler::haeltAn() const
{
    if (!spieltVorab()) return false;
    const std::shared_ptr<const Programm> p = m_erzeuger.programm();
    return p != nullptr && m_erzeuger.stelle() >= p->bereitBis;
}

bool Spieler::nimmKlaenge(Tonauftrag& auftrag, const Satz& satz)
{
    m_bericht = auftrag.bericht();
    Klaenge klaenge = auftrag.klaenge();
    if (frozenFehlt(satz.namen, klaenge))
    {
        // eine Wellenform liess sich nicht lesen (30f): neu planen, der Clip spielt live
        m_klaenge.reset();
        m_satz = {};
        return false;
    }
    m_klaenge = std::make_shared<const Klaenge>(std::move(klaenge));
    m_satz = satz;
    return true;
}

void Spieler::verwirf(std::unique_ptr<Tonauftrag>& auftrag)
{
    if (auftrag == nullptr) return;
    auftrag->brichAb();
    m_verworfen.push_back(std::move(auftrag));
}

void Spieler::raeumeAuf()
{
    // wer ruht, blockiert nicht mehr beim Zerstoeren
    std::erase_if(m_verworfen, [](const std::unique_ptr<Tonauftrag>& a) { return a->ruht(); });
}

void Spieler::ladeProgramm(bool vonVorn)
{
    // der Begrenzer am Mixer des Loops (27e-3, LL7 a): wie der Loop es sagt
    m_engine->setMixerLimiter(m_mixer, m_loop.limiter);
    m_frozenGesehen = frozenFassung();
    const int rate = m_engine->getSampleRate();
    const Satz satz = satzJetzt(rate);
    if (m_klaenge != nullptr && satz == m_satz)
    {
        // dieselben Klaenge: das Programm gleich, ein laufender Auftrag ist ueberholt
        verwirf(m_auftrag);
        m_wartet = false;
        m_teilweise = false;
        m_erzeuger.setzeProgramm(baueProgramm(m_loop, rate, m_klaenge, instrumentAuskunft(), m_satz.eingefroren));
        return;
    }
    if (m_auftrag == nullptr || !(m_auftragSatz == satz))
    {
        verwirf(m_auftrag);
        if (m_vorab != nullptr && m_vorabSatz == satz)
        {
            // was vorab rechnet, ist genau das: uebernehmen statt neu anzufangen
            m_auftrag = std::move(m_vorab);
            m_auftragEinsatz = std::move(m_vorabEinsatz);
        }
        else
        {
            Einsaetze einsatz;
            std::unique_ptr<Tonauftrag> auftrag = neuerAuftrag(satz, *m_engine, einsatz);
            if (auftrag->ausSpeicher())
            {
                // TV6 a: alles im Speicher — sofort, ohne Hintergrund (eine eingefrorene
                // Wellenform kommt dann aus dem Speicher: `nimmKlaenge` gelingt)
                (void)nimmKlaenge(*auftrag, satz);
                m_wartet = false;
                m_teilweise = false;
                m_erzeuger.setzeProgramm(baueProgramm(m_loop, rate, m_klaenge, instrumentAuskunft(), m_satz.eingefroren));
                return;
            }
            auftrag->starte();
            m_auftrag = std::move(auftrag);
            m_auftragEinsatz = std::move(einsatz);
        }
        m_auftragSatz = satz;
        m_teilweiseErledigt = -1;  // spielt er vorab, reicht er die Klaenge des neuen Auftrags nach
    }
    if (vonVorn)
    {
        // bis die Toene da sind, still (H2 a); das alte Programm gehoerte zu einem anderen Loop
        m_erzeuger.setzeProgramm(nullptr);
        m_wartet = true;
        m_teilweise = false;
        m_startSchritt = 0.0;
    }
    if (m_teilweise) m_teilweiseErledigt = -1;  // der Loop hat sich geaendert: das Programm vorab neu bauen
    schalteUm();  // vielleicht ist er schon fertig
}

void Spieler::schalteUm()
{
    if (m_auftrag == nullptr || !m_auftrag->fertig()) return;
    const bool genommen = nimmKlaenge(*m_auftrag, m_auftragSatz);
    verwirf(m_auftrag);  // fertig: seine Threads laufen gerade aus
    if (!genommen)
    {
        // eine eingefrorene Wellenform fehlte (30f): neu planen — `eingefrorenVon` nennt ihren
        // Clip nicht mehr, er spielt live; bis dahin klingt, was klang
        const bool wartete = m_wartet;
        ladeProgramm(false);
        if (wartete && !m_wartet)
        {
            // gleich aus dem Speicher: beginnen, wie nach dem Warten
            m_erzeuger.setzeStelle(0);
            if (m_startSchritt > 0.0) (void)springe(m_startSchritt);
        }
        return;
    }
    const int rate = m_satz.rate;
    m_erzeuger.setzeProgramm(baueProgramm(m_loop, rate, m_klaenge, instrumentAuskunft(), m_satz.eingefroren));
    m_teilweise = false;  // LS2 a: alles da — ohne Grenze weiter, die Stelle bleibt
    if (m_wartet)
    {
        m_wartet = false;
        m_erzeuger.setzeStelle(0);
        if (m_startSchritt > 0.0) (void)springe(m_startSchritt);
    }
}

bool Spieler::starte(IAudioEngine& engine, IAudioPlayer& player)
{
    if (!darfSpielen()) return false;
    if (spielt())
    {
        m_erzeuger.setzeStelle(0);
        m_startSchritt = 0.0;
        return true;
    }
    // es gibt nur einen Ton: ein anderer Spieler gibt ihn ab
    if (g_spielender != nullptr) g_spielender->halte(false);

    const AudioStreamHandle mixer = engine.createMixer();
    if (mixer == INVALID_STREAM) return false;
    const AudioStreamHandle quelle = engine.mixerAddGenerator(mixer, &m_erzeuger);
    if (quelle == INVALID_STREAM)
    {
        engine.freeStream(mixer);
        return false;
    }
    m_engine = &engine;
    m_player = &player;
    m_mixer = mixer;
    m_quelle = quelle;
    m_playerSpielte = player.isPlaying();
    if (m_playerSpielte) player.pause();
    m_laut = -1.0f;
    g_spielender = this;

    ladeProgramm(true);
    if (!m_wartet) m_erzeuger.setzeStelle(0);
    takt();  // die Lautstaerke steht, bevor der erste Block zu hoeren ist
    engine.setSourcePaused(m_quelle, false);
    engine.play(m_mixer);
    return true;
}

void Spieler::ladeVor(IAudioEngine& engine)
{
    if (spielt()) return;
    const Satz satz = satzJetzt(engine.getSampleRate());
    if ((m_klaenge != nullptr && satz == m_satz) || (m_vorab != nullptr && m_vorabSatz == satz)) return;
    verwirf(m_vorab);
    Einsaetze einsatz;
    std::unique_ptr<Tonauftrag> auftrag = neuerAuftrag(satz, engine, einsatz);
    if (auftrag->ausSpeicher())
    {
        (void)nimmKlaenge(*auftrag, satz);
        return;
    }
    auftrag->starte();
    m_vorab = std::move(auftrag);
    m_vorabSatz = satz;
    m_vorabEinsatz = std::move(einsatz);
}

void Spieler::warteAufToene()
{
    if (m_auftrag == nullptr) return;
    m_auftrag->warte();
    schalteUm();
}

void Spieler::halte(bool playerWeiter)
{
    if (!spielt()) return;
    verwirf(m_auftrag);
    m_wartet = false;
    m_teilweise = false;
    m_engine->mixerRemoveSource(m_quelle);
    m_engine->freeStream(m_mixer);
    IAudioPlayer* player = m_player;
    const bool weiter = playerWeiter && m_playerSpielte;
    m_engine = nullptr;
    m_player = nullptr;
    m_mixer = INVALID_STREAM;
    m_quelle = INVALID_STREAM;
    m_playerSpielte = false;
    if (g_spielender == this) g_spielender = nullptr;
    if (weiter) player->play();
}

void Spieler::takt()
{
    raeumeAuf();
    if (m_vorab != nullptr && m_vorab->fertig())
    {
        // vorab gerechnet: die Klaenge stehen fuer das naechste Play bereit
        (void)nimmKlaenge(*m_vorab, m_vorabSatz);  // fehlte eine Wellenform: Play plant neu
        verwirf(m_vorab);
    }
    if (!spielt()) return;
    if (!darfSpielen())
    {
        // der Composer hat uebernommen: er fuehrt jetzt auch den Player
        halte(false);
        return;
    }
    schalteUm();
    pruefeVorab();  // LS2 a: frueher beginnen, vorab nachreichen
    // eine eingefrorene Wellenform liegt neu vor oder ging (Stufe 30g): neu planen
    if (spielt() && m_frozenGesehen != frozenFassung()) ladeProgramm(false);
    // der Player schweigt; seine Lautstaerke, sein Mute und sein Pegel gelten
    // fuer den Mixer des Loops
    if (m_player->isPlaying()) m_player->pause();
    const float laut = m_player->isMuted() ? 0.0f : m_player->volume() * m_player->level();
    if (laut != m_laut)
    {
        m_engine->setVolume(m_mixer, laut);
        m_laut = laut;
    }
}

bool Spieler::springe(double schritt)
{
    if (!spielt()) return false;
    if (m_wartet)
    {
        // noch kein Programm: dort beginnt er, wenn die Toene da sind
        m_startSchritt = std::max(0.0, schritt);
        return true;
    }
    const std::shared_ptr<const Programm> programm = m_erzeuger.programm();
    if (programm == nullptr || programm->ablauf.schrittFrames <= 0.0) return false;
    const Ablauf& a = programm->ablauf;
    std::int64_t frame =
        std::llround(frameVonSchritt(a.tempo, a.bpm, a.schritteJeSchlag, a.rate, a.schrittFrames, std::max(0.0, schritt)));
    if (programm->ablauf.durchlaufFrames > 0) frame %= programm->ablauf.durchlaufFrames;
    if (m_teilweise && m_auftrag != nullptr)
    {
        // LS2 a: vorab gilt die Grenze ab der neuen Stelle
        m_startFrame = frame;
        spieleVorab(m_auftrag->schaetze());
    }
    m_erzeuger.setzeStelle(frame);
    return true;
}

double Spieler::stelleSchritte() const
{
    if (!spielt()) return 0.0;
    const std::shared_ptr<const Programm> programm = m_erzeuger.programm();
    if (programm == nullptr || programm->ablauf.schrittFrames <= 0.0) return 0.0;
    const Ablauf& a = programm->ablauf;
    const auto frame = static_cast<double>(m_erzeuger.stelleImDurchlauf());
    // S276: mit Tempo-Spur ueber die Zeitachse (Rechenkern.hpp, `Ablauf::tempo`) — sonst lief die Marke im
    // schnelleren Teil des Guilmant zu langsam und sprang bei drei Vierteln der Spuren zum Anfang
    if (a.tempo.empty() || a.rate <= 0) return frame / a.schrittFrames;
    return a.zeitachse().schrittBeiMs(frame * 1000.0 / a.rate);
}

}  // namespace lumi::loop
