/**
 * @file MidiLoop.cpp
 * @brief Loop: aus einer gelesenen MIDI-Datei ein Arrangement machen (Stufe 35c)
 */
#include "loop/MidiLoop.hpp"

#include "loop/Austausch.hpp"  // setzeEin
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"  // hatUnaCorda (ME4 a)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace lumi::loop::midi
{

namespace
{

/// Gleitkomma: ein Rest unter dieser Grenze gilt als genau auf dem Schritt (wie `rechneUm`).
constexpr double kGenau = 1e-9;
/// So weit neben dem Schritt zaehlt ein Anfang noch als „auf dem Raster“ (in Schritten): die Ticks einer Datei treffen
/// Triolen nicht genau (von Claude gesetzt, S300).
constexpr double kAufDemRaster = 0.02;
/// Der letzte Punkt eines Verlaufs liegt so weit vor dem Ende des Musters (in Schritten) — einer genau am Ende fiele beim
/// Richten weg.
constexpr double kVorEnde = 1e-6;
/// Folgen zwei Werte eines Reglers dichter als so viele Schlaege, ist es eine Bewegung (Linie), sonst haelt der erste Wert
/// bis zum zweiten (Sprung). Von Claude gesetzt, S300.
constexpr double kBewegungSchlaege = 0.25;
/// So kurz wird eine Note hoechstens (in Schritten): manche Dateien schreiben Laenge 0.
constexpr double kKuerzesteNote = 0.05;
/// Ohne Angabe steht das Volume eines Kanals nach General MIDI auf 100.
constexpr int kVolumeVorgabe = 100;

enum Regler : int
{
    kModulation = 1,
    kDatenGrob = 6,
    kVolume = 7,
    kPan = 10,
    kExpression = 11,
    kDatenFein = 38,
    kSustain = 64,
    kSostenuto = 66,
    kSoft = 67,
    kRpnFein = 100,
    kRpnGrob = 101,
};

// --- Raster ----------------------------------------------------------------------

struct Raster
{
    double schlaegeJeViertel = 1.0;
    int schlaegeJeTakt = 4;
    int schritteJeSchlag = 4;
    double schritteJeTick = 0.0;
    bool ersetzt = false;  ///< die Taktart der Datei passt nicht: 4/4

    [[nodiscard]] int schritteJeTakt() const { return schlaegeJeTakt * schritteJeSchlag; }
};

Raster rasterVon(const MidiDatei& datei, int schritteJeSchlag, int zielSchlaege)
{
    Raster r;
    r.schritteJeSchlag = std::clamp(schritteJeSchlag, 1, kRasterMax);
    int zaehler = datei.taktarten.empty() ? 4 : datei.taktarten.front().zaehler;
    int nenner = datei.taktarten.empty() ? 4 : datei.taktarten.front().nenner;
    // ein Takt mit mehr Schlaegen, als der Loop traegt: in doppelt so langen zaehlen
    while (zaehler > kRasterMax && zaehler % 2 == 0 && nenner > 1)
    {
        zaehler /= 2;
        nenner /= 2;
    }
    if (zaehler > kRasterMax)
    {
        zaehler = nenner = 4;
        r.ersetzt = true;
    }
    if (zielSchlaege <= 0)
    {
        // liegt ein Tempo ausserhalb des Loops, in halb oder doppelt so langen Schlaegen zaehlen, wenn der Takt es hergibt
        double langsam = 120.0;
        double schnell = 120.0;
        if (!datei.tempo.empty())
        {
            const auto [a, b] = std::minmax_element(datei.tempo.begin(), datei.tempo.end(),
                                                    [](const MidiTempo& x, const MidiTempo& y) { return x.bpm < y.bpm; });
            langsam = a->bpm;
            schnell = b->bpm;
        }
        while (schnell * nenner / 4.0 > kBpmMax && zaehler % 2 == 0 && nenner > 1)
        {
            zaehler /= 2;
            nenner /= 2;
        }
        while (langsam * nenner / 4.0 < kBpmMin && zaehler * 2 <= kRasterMax && schnell * nenner / 2.0 <= kBpmMax)
        {
            zaehler *= 2;
            nenner *= 2;
        }
        r.schlaegeJeTakt = zaehler;
        r.schlaegeJeViertel = nenner / 4.0;
    }
    else
    {
        r.schlaegeJeTakt = std::clamp(zielSchlaege, 1, kRasterMax);
        r.schlaegeJeViertel = r.schlaegeJeTakt == zaehler ? nenner / 4.0 : 1.0;
        r.ersetzt = false;  // es gilt ohnehin die Taktart des Loops
    }
    r.schritteJeTick = r.schlaegeJeViertel * r.schritteJeSchlag / datei.ticksJeViertel;
    return r;
}

// --- Toene -----------------------------------------------------------------------

/// Eine Note in Schritten ab dem Anfang des Stuecks.
struct Klang
{
    double anfang = 0.0;
    double ende = 0.0;
    int hoehe = 60;
    double laut = 1.0;
};

double lautVon(int staerke)
{
    const double v = std::clamp(staerke, 1, 127) / 127.0;
    return v * v;
}

/// Die Noten einer Stimme, die kein Schlagzeug ist.
std::vector<Klang> klaengeVon(const MidiStimme& stimme, const Raster& raster, bool einrasten, MidiMeldungen& m)
{
    std::vector<Klang> aus;
    aus.reserve(stimme.noten.size());
    for (const MidiNote& note : stimme.noten)
    {
        if (note.hoehe < kHoeheMin || note.hoehe > kHoeheMax)
        {
            ++m.ausserhalb;  // nicht klemmen: das gaebe einen falschen Ton
            continue;
        }
        Klang k{static_cast<double>(note.anfang) * raster.schritteJeTick, static_cast<double>(note.ende) * raster.schritteJeTick,
                note.hoehe, lautVon(note.staerke)};
        if (einrasten)
        {
            k.anfang = std::floor(k.anfang + 0.5);
            k.ende = std::max(k.anfang + 1.0, std::floor(k.ende + 0.5));
        }
        else k.ende = std::max(k.ende, k.anfang + kKuerzesteNote);
        aus.push_back(k);
    }
    std::stable_sort(aus.begin(), aus.end(), [](const Klang& a, const Klang& b)
                     { return a.anfang != b.anfang ? a.anfang < b.anfang : a.hoehe < b.hoehe; });
    std::vector<Klang> einzeln;
    for (const Klang& k : aus)
    {
        if (!einzeln.empty() && einzeln.back().hoehe == k.hoehe && k.anfang - einzeln.back().anfang < kGenau)
        {
            ++m.doppelt;
            if (k.laut > einzeln.back().laut) einzeln.back() = k;
        }
        else einzeln.push_back(k);
    }
    return einzeln;
}

Note alsNote(const Klang& k, double von, double bis, int stimme)
{
    const double anfang = k.anfang - von;
    Note n;
    n.schritt = static_cast<int>(std::floor(anfang + kGenau));
    n.versatzAnfang = std::clamp(anfang - n.schritt, 0.0, kVersatzHoechstens);
    if (n.versatzAnfang < kGenau) n.versatzAnfang = 0.0;
    const double dauer = std::min(k.ende, bis) - k.anfang;
    n.laenge = std::max(1, static_cast<int>(std::ceil(dauer - kGenau)));
    n.versatzEnde = std::clamp(dauer - n.laenge, -kVersatzHoechstens, 0.0);
    if (n.versatzEnde > -kGenau) n.versatzEnde = 0.0;
    n.hoehe = k.hoehe;
    n.laut = k.laut;
    n.stimme = stimme;
    return n;
}

// --- Verlaeufe -------------------------------------------------------------------

/// Baut aus einzelnen Werten eine Linie mit Spruengen (SV2 a), in Schritten ab dem Anfang des Stuecks.
class Verlauf
{
public:
    /// `bewegung`: so nahe beieinander (in Schritten) laufen zwei Werte als Linie; 0 = immer Spruenge.
    Verlauf(double vorgabe, double bewegung) : m_vorgabe(vorgabe), m_wert(vorgabe), m_bewegung(bewegung) {}

    void setze(double stelle, double wert)
    {
        if (m_hat && stelle - m_stelle < kGenau && !m_punkte.empty() && std::abs(m_punkte.back().stelle - stelle) < kGenau)
        {
            m_punkte.back().wert = m_wert = wert;  // zur selben Zeit gilt der letzte
            return;
        }
        if (wert != m_wert)
        {
            if (m_hat && stelle - m_stelle <= m_bewegung)
            {
                if (m_punkte.empty() || m_punkte.back().stelle < m_stelle - kGenau) m_punkte.push_back({m_stelle, m_wert});
            }
            else m_punkte.push_back({stelle, m_wert});
            m_punkte.push_back({stelle, wert});
            m_wert = wert;
        }
        m_stelle = stelle;
        m_hat = true;
    }

    /// Das Stueck von `von` bis `bis`, ab `von` gezaehlt; leer, wenn dort nur die Vorgabe gilt.
    [[nodiscard]] std::vector<SpurPunkt> ausschnitt(double von, double bis) const
    {
        std::vector<SpurPunkt> aus;
        if (m_punkte.empty()) return aus;
        aus.push_back({0.0, kurveBei(m_punkte, von, m_vorgabe)});
        for (const SpurPunkt& p : m_punkte)
            if (p.stelle > von && p.stelle < bis - kVorEnde) aus.push_back({p.stelle - von, p.wert});
        const double schluss = kurveBei(m_punkte, bis - kVorEnde, m_vorgabe);
        if (schluss != aus.back().wert) aus.push_back({bis - von - kVorEnde, schluss});
        if (std::all_of(aus.begin(), aus.end(), [this](const SpurPunkt& p) { return p.wert == m_vorgabe; })) return {};
        duenneAus(aus);
        return aus;
    }

private:
    /// Laesst Punkte weg, die fast auf der Linie ihrer Nachbarn liegen, bis die Spur sie fasst.
    static void duenneAus(std::vector<SpurPunkt>& punkte)
    {
        for (double grenze = 0.002; punkte.size() > static_cast<std::size_t>(kZeitspurPunkteMax); grenze *= 2.0)
        {
            std::vector<SpurPunkt> duenn{punkte.front()};
            for (std::size_t i = 1; i + 1 < punkte.size(); ++i)
            {
                const SpurPunkt& a = duenn.back();
                const SpurPunkt& b = punkte[i + 1];
                const double weit = b.stelle - a.stelle;
                const double linie = weit > 0.0 ? a.wert + (b.wert - a.wert) * (punkte[i].stelle - a.stelle) / weit : a.wert;
                if (std::abs(punkte[i].wert - linie) > grenze) duenn.push_back(punkte[i]);
            }
            duenn.push_back(punkte.back());
            punkte = std::move(duenn);
        }
    }

    double m_vorgabe;
    double m_wert;
    double m_bewegung;
    double m_stelle = 0.0;
    bool m_hat = false;
    std::vector<SpurPunkt> m_punkte;
};

/// Was fuer alle Stimmen eines Kanals gilt.
struct KanalSpiel
{
    Verlauf sustain{0.0, 0.0};
    Verlauf sostenuto{0.0, 0.0};
    Verlauf expression{1.0, 0.0};
    Verlauf pitch{0.0, 0.0};
    Verlauf unaCorda{0.0, 0.0};  ///< Stufe 35f (ME4 a): 67 ab 64 getreten
    int unaTritte = 0;           ///< so oft wird Una corda getreten
    int volume = kVolumeVorgabe;  ///< der hoechste Wert, der ab der ersten Note gilt
    double pan = 0.0;
    std::vector<std::pair<double, double>> pedalUnten;  ///< Sustain getreten: von, bis (Schritte)
};

KanalSpiel spielVon(const MidiKanal& kanal, const Raster& raster, std::int64_t ersteNote)
{
    KanalSpiel spiel;
    const double bewegung = kBewegungSchlaege * raster.schritteJeSchlag;
    spiel.expression = Verlauf(1.0, bewegung);
    spiel.pitch = Verlauf(0.0, bewegung);
    const auto schritt = [&raster](std::int64_t tick) { return static_cast<double>(tick) * raster.schritteJeTick; };

    // Ein Pedal mit nur zwei Werten ist ein Schalter (ab 64 getreten, so die Norm); mit mehr Werten ein halbes Pedal
    std::set<int> pedalwerte;
    int volume = kVolumeVorgabe;
    int hoechstes = -1;
    bool panGesetzt = false;
    for (const MidiWert& w : kanal.regler)
    {
        if (w.nummer == kSustain) pedalwerte.insert(w.wert);
        if (w.nummer == kVolume)
        {
            if (w.tick > ersteNote && hoechstes < 0) hoechstes = volume;
            volume = w.wert;
            if (w.tick > ersteNote) hoechstes = std::max(hoechstes, volume);
        }
        if (w.nummer == kPan && (!panGesetzt || w.tick <= ersteNote))
        {
            spiel.pan = std::clamp((w.wert - 64) / 63.0, -1.0, 1.0);
            panGesetzt = true;
        }
    }
    spiel.volume = hoechstes < 0 ? volume : hoechstes;

    const bool halbes = pedalwerte.size() > 2;
    double pedal = 0.0;
    double pedalSeit = 0.0;
    volume = kVolumeVorgabe;
    int expression = 127;
    bool unaUnten = false;
    // Pitch bend range: RPN 0 ueber 101/100, dann der Wert ueber 6 (Halbtoene) und 38 (Cent)
    int rpnGrob = 127;
    int rpnFein = 127;
    double bereich = 2.0;
    std::size_t naechsteBiegung = 0;
    const auto biegungBis = [&](std::int64_t tick)
    {
        for (; naechsteBiegung < kanal.biegung.size() && kanal.biegung[naechsteBiegung].tick < tick; ++naechsteBiegung)
        {
            const MidiWert& b = kanal.biegung[naechsteBiegung];
            spiel.pitch.setze(schritt(b.tick), std::clamp(b.wert / 8192.0 * bereich, -kPitchHalbtoeneMax, kPitchHalbtoeneMax));
        }
    };
    for (const MidiWert& w : kanal.regler)
    {
        const double stelle = schritt(w.tick);
        switch (w.nummer)
        {
            case kSustain:
            {
                const double neu = halbes ? w.wert / 127.0 : w.wert >= 64 ? 1.0 : 0.0;
                spiel.sustain.setze(stelle, neu);
                if (pedal <= 0.0 && neu > 0.0) pedalSeit = stelle;
                if (pedal > 0.0 && neu <= 0.0) spiel.pedalUnten.emplace_back(pedalSeit, stelle);
                pedal = neu;
                break;
            }
            case kSostenuto: spiel.sostenuto.setze(stelle, w.wert >= 64 ? 1.0 : 0.0); break;
            case kSoft:
            {
                const bool getreten = w.wert >= 64;
                if (getreten && !unaUnten) ++spiel.unaTritte;
                unaUnten = getreten;
                spiel.unaCorda.setze(stelle, getreten ? 1.0 : 0.0);
                break;
            }
            case kVolume:
            case kExpression:
                (w.nummer == kVolume ? volume : expression) = w.wert;
                // dieselbe Kurve wie die Expression des Loops: die Anteile multiplizieren sich
                spiel.expression.setze(
                    stelle, spiel.volume > 0 ? std::min(1.0, static_cast<double>(volume) / spiel.volume) * expression / 127.0 : 1.0);
                break;
            case kRpnGrob: rpnGrob = w.wert; break;
            case kRpnFein: rpnFein = w.wert; break;
            case kDatenGrob:
            case kDatenFein:
                if (rpnGrob != 0 || rpnFein != 0) break;
                biegungBis(w.tick);
                bereich = w.nummer == kDatenGrob ? w.wert : std::floor(bereich) + w.wert / 100.0;
                break;
            default: break;
        }
    }
    biegungBis(std::numeric_limits<std::int64_t>::max());
    if (pedal > 0.0) spiel.pedalUnten.emplace_back(pedalSeit, std::numeric_limits<double>::infinity());
    return spiel;
}

// --- Schlagzeug ------------------------------------------------------------------

/// Die Rolle einer Taste nach General MIDI; Percussion bekommt ihre Nummer spaeter, nach dem, was die Datei spielt.
Rolle rolleVonTaste(int hoehe)
{
    const auto r = [](const char* art, int nummer = 1) { return Rolle{QString::fromLatin1(art), nummer}; };
    switch (hoehe)
    {
        case 36: return r("kick");
        case 35: return r("kick", 2);
        case 38: return r("snare");
        case 40: return r("snare", 2);
        case 37: return r("rim");
        case 39: return r("clap");
        case 42: return r("hat");
        case 44: return r("hat", 2);
        case 46: return r("open hat");
        case 51: return r("ride");
        case 59: return r("ride", 2);
        case 53: return r("ride", 3);
        case 49: return r("crash");
        case 57: return r("crash", 2);
        case 55: return r("crash", 3);
        case 52: return r("crash", 4);
        case 41: return r("tom", 1);
        case 43: return r("tom", 2);
        case 45: return r("tom", 3);
        case 47: return r("tom", 4);
        case 48: return r("tom", 5);
        case 50: return r("tom", 6);
        default: return r("perc", 0);
    }
}

/// Die Rollen der gespielten Tasten, je Taste eine.
std::map<int, Rolle> rollenVon(const std::set<int>& tasten)
{
    std::map<int, Rolle> aus;
    int perc = 0;
    int toms = 0;
    for (const int hoehe : tasten)
    {
        Rolle rolle = rolleVonTaste(hoehe);
        // Toms und Percussion der Reihe nach: ein Kit mit drei Toms soll drei verschiedene spielen, nicht dreimal das hoechste
        if (rolle.art == QLatin1String("perc")) rolle.nummer = ++perc;
        if (rolle.art == QLatin1String("tom")) rolle.nummer = ++toms;
        aus.emplace(hoehe, rolle);
    }
    return aus;
}

/// Der Klang des Kits fuer eine Rolle — fehlt die Art, der einer verwandten.
const KitKlang* klangFuer(const DrumKit& kit, const Rolle& rolle)
{
    if (const KitKlang* klang = kit.fuer(rolle)) return klang;
    static const std::map<QString, std::vector<QString>> verwandt = [] {
        const auto l = [](std::initializer_list<const char*> arten) {
            std::vector<QString> aus;
            for (const char* art : arten) aus.push_back(QString::fromLatin1(art));
            return aus;
        };
        return std::map<QString, std::vector<QString>>{
            {QStringLiteral("rim"), l({"clap", "snare"})},   {QStringLiteral("clap"), l({"snare"})},
            {QStringLiteral("hat"), l({"ride", "perc"})},    {QStringLiteral("open hat"), l({"hat", "ride", "perc"})},
            {QStringLiteral("ride"), l({"hat"})},            {QStringLiteral("crash"), l({"open hat", "ride", "hat"})},
            {QStringLiteral("tom"), l({"perc", "kick"})},    {QStringLiteral("perc"), l({"rim", "tom", "clap"})}};
    }();
    if (const auto treffer = verwandt.find(rolle.art); treffer != verwandt.end())
        for (const QString& art : treffer->second)
            if (const KitKlang* klang = kit.fuer({art, 1})) return klang;
    return nullptr;
}

struct Schlag
{
    std::int64_t schritt = 0;
    std::size_t spur = 0;
    double laut = 1.0;
};

struct Schlagzeug
{
    std::vector<Spur> spuren;
    std::vector<Schlag> schlaege;
    QString kit;
};

Schlagzeug schlagzeugVon(const MidiStimme& stimme, const QString& kitNennung, const Raster& raster, MidiMeldungen& m)
{
    Schlagzeug aus;
    DrumKit kit;
    holeKit(kitNennung, kit);  // nicht gefunden: ein leeres — jeder Schlag wird als ohne Klang gemeldet
    aus.kit = kitNennung;
    std::set<int> tasten;
    for (const MidiNote& note : stimme.noten) tasten.insert(note.hoehe);
    const std::map<int, Rolle> rollen = rollenVon(tasten);

    // die Spuren in der Reihenfolge der Rollen, wie ein Kit sie anbietet
    std::vector<std::pair<int, Rolle>> geordnet(rollen.begin(), rollen.end());
    std::stable_sort(geordnet.begin(), geordnet.end(), [](const auto& a, const auto& b) {
        const auto ort = [](const Rolle& r) { return std::pair(rollenArten().indexOf(r.art), r.nummer); };
        return ort(a.second) < ort(b.second);
    });
    std::map<int, std::size_t> spurVon;
    for (const auto& [hoehe, rolle] : geordnet)
    {
        const KitKlang* klang = klangFuer(kit, rolle);
        if (klang == nullptr) continue;
        Spur spur = spurAusKitKlang(*klang);
        spur.name = schlagzeugName(hoehe);
        spur.rolle = rollenText(rolle);
        if (const std::optional<Rolle> gespielt = leseRolle(klang->rolle); gespielt && gespielt->art != rolle.art)
            m.rollenErsetzt << QStringLiteral("%1 → %2").arg(spur.name, klang->rolle);
        spurVon.emplace(hoehe, aus.spuren.size());
        aus.spuren.push_back(std::move(spur));
    }

    std::map<std::pair<std::int64_t, std::size_t>, double> gesetzt;
    for (const MidiNote& note : stimme.noten)
    {
        const auto spur = spurVon.find(note.hoehe);
        if (spur == spurVon.end())
        {
            ++m.schlaegeOhneKlang;
            continue;
        }
        const double stelle = static_cast<double>(note.anfang) * raster.schritteJeTick;
        const auto schritt = static_cast<std::int64_t>(std::floor(stelle + 0.5));
        if (std::abs(stelle - static_cast<double>(schritt)) > kAufDemRaster) ++m.schlaegeVerschoben;
        const auto [ort, neu] = gesetzt.try_emplace({schritt, spur->second}, lautVon(note.staerke));
        if (!neu)
        {
            ++m.schlaegeZusammen;
            ort->second = std::max(ort->second, lautVon(note.staerke));
        }
    }
    for (const auto& [ort, laut] : gesetzt) aus.schlaege.push_back({ort.first, ort.second, laut});
    return aus;
}

// --- Teilen ----------------------------------------------------------------------

/// Die Takte, an denen ein Muster beginnt, und zuletzt das Ende. Laenger als 64 Takte: geteilt wird dort, wo die wenigsten
/// Noten und Pedale ueber den Taktstrich reichen, frueh genug nach 32 Takten.
std::vector<int> teile(int takte, const std::vector<int>& darueber)
{
    std::vector<int> grenzen{0};
    while (takte - grenzen.back() > kTakteMax)
    {
        const int ab = grenzen.back();
        int beste = ab + kTakteMax;
        for (int t = beste - 1; t >= ab + kTakteMax / 2; --t)
            if (darueber[static_cast<std::size_t>(t)] < darueber[static_cast<std::size_t>(beste)]) beste = t;
        grenzen.push_back(beste);
    }
    grenzen.push_back(takte);
    return grenzen;
}

/// Zaehlt je Taktstrich zwischen `von` und `bis` (Schritte) einen dazu.
void zaehleDarueber(std::vector<int>& darueber, double von, double bis, int schritteJeTakt)
{
    const double letzter = static_cast<double>(darueber.size()) - 1.0;
    const int a = static_cast<int>(std::floor((von + kGenau) / schritteJeTakt)) + 1;
    const int b = static_cast<int>(std::min(letzter, std::ceil((bis - kVorEnde) / schritteJeTakt) - 1.0));
    for (int t = std::max(0, a); t <= b; ++t) ++darueber[static_cast<std::size_t>(t)];
}

QString freierName(const QString& wunsch, QStringList& vergeben)
{
    QString name = wunsch;
    for (int n = 2; vergeben.contains(name); ++n) name = QStringLiteral("%1 (%2)").arg(wunsch).arg(n);
    vergeben << name;
    return name;
}

bool istSchlagzeug(const MidiStimme& stimme)
{
    return stimme.kanal == kSchlagzeugKanal;
}

/// Das Tempo der Datei als Vorgabe und Spur; Wechsel sind Spruenge, wie die Datei sie schreibt.
void setzeTempo(Loop& loop, const MidiDatei& datei, const Raster& raster, MidiMeldungen& m)
{
    const auto bpmVon = [&](double viertel)
    {
        const double bpm = viertel * raster.schlaegeJeViertel;
        if (bpm < kBpmMin || bpm > kBpmMax) m.tempoGeklemmt = true;
        return std::clamp(bpm, kBpmMin, kBpmMax);
    };
    double jetzt = bpmVon(!datei.tempo.empty() && datei.tempo.front().tick == 0 ? datei.tempo.front().bpm : 120.0);
    loop.bpm = jetzt;
    for (const MidiTempo& t : datei.tempo)
    {
        if (t.tick > datei.ende) break;  // genau am Ende kann noch eine Note der Laenge 0 stehen
        const double bpm = bpmVon(t.bpm);
        if (t.tick == 0 || bpm == jetzt) continue;
        const double stelle = static_cast<double>(t.tick) * raster.schritteJeTick;
        loop.tempo.push_back({stelle, jetzt});
        loop.tempo.push_back({stelle, bpm});
        jetzt = bpm;
    }
    if (loop.tempo.size() > static_cast<std::size_t>(kZeitspurPunkteMax))
    {
        loop.tempo.resize(static_cast<std::size_t>(kZeitspurPunkteMax));
        m.tempoGeklemmt = true;
    }
}

}  // namespace

// --- Namen nach General MIDI -------------------------------------------------------

QString instrumentFuerProgramm(int programm)
{
    static constexpr std::array<const char*, 128> kInstrumente{
        // Klaviere
        "grand_piano", "upright_piano", "electric_grand_piano", "honky_tonk_piano", "tine_electric_piano",
        "reed_electric_piano", "harpsichord", "clavinet",
        // Stabspiele
        "celesta", "glockenspiel", "celesta", "vibraphone", "marimba", "xylophone", "tubular_bells", "dulcimer",
        // Orgeln
        "organ", "house_organ", "organ", "organ", "harmonium", "accordion", "harmonica", "accordion",
        // Gitarren
        "classical_guitar", "guitar", "jazz_guitar", "clean_guitar", "muted_guitar", "overdrive_guitar", "overdrive_guitar",
        "overdrive_guitar",
        // Baesse
        "upright_bass", "finger_bass", "finger_bass", "round_bass", "slap_bass", "slap_bass", "bass", "acid_bass",
        // Streicher, Harfe, Pauken
        "violin", "violin", "strings", "strings", "strings", "pizzicato_violin", "concert_harp", "timpani",
        // Ensemble und Stimmen
        "strings", "strings", "strings", "warm_pad", "female_choir", "hum_pad", "vocal_lead", "chord_stab",
        // Blech
        "trumpet", "trombone", "trombone", "trumpet", "brass", "brass", "brass", "brass",
        // Rohrblatt
        "sax", "alto_sax", "sax", "sax", "sax", "sax", "sax", "sax",
        // Floeten
        "flute", "flute", "flute", "flute", "alto_flute", "shakuhachi", "flute", "alto_flute",
        // Synth lead
        "lead", "super_saw", "lead", "lead", "hoover", "vocal_lead", "fifth_pad", "lead",
        // Synth pad
        "warm_pad", "warm_pad", "trance_lead", "female_choir", "warm_pad", "warm_pad", "hum_pad", "warm_pad",
        // Synth effects
        "cascade", "fifth_pad", "bell", "angel_harp", "trance_pluck", "ghost", "cascade", "alien_choir",
        // aus aller Welt
        "oud", "ukulele", "koto", "koto", "kalimba", "harmonium", "violin", "sax",
        // Schlaginstrumente mit Tonhoehe
        "glockenspiel", "cowbell", "steel_drum", "clave", "bass_drum", "low_tom", "drum_tom", "reverse_swell",
        // Geraeusche
        "muted_guitar", "wind_voices", "ghost", "siren", "bell", "ghost", "drum_clap", "drum_snare"};
    if (programm < 0 || programm >= static_cast<int>(kInstrumente.size())) return QStringLiteral("grand_piano");
    return QString::fromLatin1(kInstrumente[static_cast<std::size_t>(programm)]);
}

QString programmName(int programm)
{
    static constexpr std::array<const char*, 128> kNamen{
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano", "Electric Piano 1",
        "Electric Piano 2", "Harpsichord", "Clavi", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
        "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
        "Reed Organ", "Accordion", "Harmonica", "Tango Accordion", "Acoustic Guitar (nylon)", "Acoustic Guitar (steel)",
        "Electric Guitar (jazz)", "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
        "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass", "Electric Bass (finger)", "Electric Bass (pick)",
        "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2", "Violin", "Viola", "Cello",
        "Contrabass", "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani", "String Ensemble 1",
        "String Ensemble 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice",
        "Orchestra Hit", "Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1",
        "Synth Brass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon",
        "Clarinet", "Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
        "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)", "Lead 4 (chiff)", "Lead 5 (charang)",
        "Lead 6 (voice)", "Lead 7 (fifths)", "Lead 8 (bass + lead)", "Pad 1 (new age)", "Pad 2 (warm)",
        "Pad 3 (polysynth)", "Pad 4 (choir)", "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)",
        "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)", "FX 5 (brightness)", "FX 6 (goblins)",
        "FX 7 (echoes)", "FX 8 (sci-fi)", "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bag Pipe", "Fiddle", "Shanai",
        "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
        "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause",
        "Gunshot"};
    if (programm < 0 || programm >= static_cast<int>(kNamen.size())) return {};
    return QString::fromLatin1(kNamen[static_cast<std::size_t>(programm)]);
}

QString schlagzeugName(int hoehe)
{
    static constexpr int kErste = 35;
    static constexpr std::array<const char*, 47> kNamen{
        "Kick 2", "Kick", "Side stick", "Snare", "Hand clap", "Snare 2", "Low floor tom", "Closed hat", "High floor tom",
        "Pedal hat", "Low tom", "Open hat", "Low mid tom", "High mid tom", "Crash", "High tom", "Ride", "China cymbal",
        "Ride bell", "Tambourine", "Splash cymbal", "Cowbell", "Crash 2", "Vibraslap", "Ride 2", "High bongo", "Low bongo",
        "Mute high conga", "Open high conga", "Low conga", "High timbale", "Low timbale", "High agogo", "Low agogo",
        "Cabasa", "Maracas", "Short whistle", "Long whistle", "Short guiro", "Long guiro", "Claves", "High wood block",
        "Low wood block", "Mute cuica", "Open cuica", "Mute triangle", "Open triangle"};
    if (hoehe < kErste || hoehe >= kErste + static_cast<int>(kNamen.size())) return QStringLiteral("Drum %1").arg(hoehe);
    return QString::fromLatin1(kNamen[static_cast<std::size_t>(hoehe - kErste)]);
}

Rolle rolleDerTaste(int hoehe)
{
    return rolleVonTaste(hoehe);
}

bool hatUnaCorda(const QString& instrument)
{
    Instrument geholt;
    if (instrument.isEmpty() || !holeInstrument(instrument, geholt)) return false;
    const std::vector<KernSchalter> schalter = kernSchalter(geholt);
    return std::any_of(schalter.begin(), schalter.end(),
                       [](const KernSchalter& s) { return s.name == QLatin1String(kSpurUnaCorda); });
}

// --- Vorauswahl ----------------------------------------------------------------------

namespace
{

/// Der Rest des ersten Texts der Stimme mit diesem Vorsatz (ME4 a); leer = keiner.
QString textNach(const MidiStimme& stimme, std::string_view vorsatz)
{
    for (const std::string& text : stimme.texte)
        if (text.starts_with(vorsatz))
            return QString::fromUtf8(text.data() + vorsatz.size(), static_cast<qsizetype>(text.size() - vorsatz.size())).trimmed();
    return {};
}

}  // namespace

int programmVon(const MidiDatei& datei, const MidiStimme& stimme)
{
    const MidiKanal* kanal = datei.findeKanal(stimme.anschluss, stimme.kanal);
    if (kanal == nullptr || kanal->programme.empty() || stimme.noten.empty()) return -1;
    int programm = kanal->programme.front().wert;
    for (const MidiWert& p : kanal->programme)
        if (p.tick <= stimme.noten.front().anfang) programm = p.wert;
    return programm;
}

QStringList stimmenNamen(const MidiDatei& datei)
{
    QStringList wuensche;
    for (const MidiStimme& stimme : datei.stimmen)
    {
        // in Format 0 ist der Name der einen Spur der des Stuecks, nicht der einer Stimme
        QString name = datei.format == 0 ? QString() : QString::fromUtf8(stimme.name.data(), static_cast<qsizetype>(stimme.name.size()));
        if (name.isEmpty() && istSchlagzeug(stimme)) name = QStringLiteral("Drums");
        if (name.isEmpty()) name = programmName(programmVon(datei, stimme));
        if (name.isEmpty()) name = QStringLiteral("Channel %1").arg(stimme.kanal + 1);
        wuensche << name;
    }
    QStringList namen;
    for (qsizetype i = 0; i < wuensche.size(); ++i)
    {
        const bool mehrfach = wuensche.count(wuensche[i]) > 1;
        freierName(mehrfach ? QStringLiteral("%1 (ch %2)").arg(wuensche[i]).arg(datei.stimmen[static_cast<std::size_t>(i)].kanal + 1)
                            : wuensche[i],
                   namen);
    }
    return namen;
}

double rasterAnteil(const MidiDatei& datei, int schritteJeSchlag, int schlaegeJeTakt)
{
    const Raster raster = rasterVon(datei, schritteJeSchlag, schlaegeJeTakt);
    const bool nurSchlagzeug = std::all_of(datei.stimmen.begin(), datei.stimmen.end(), istSchlagzeug);
    std::size_t alle = 0;
    std::size_t darauf = 0;
    for (const MidiStimme& stimme : datei.stimmen)
    {
        if (istSchlagzeug(stimme) && !nurSchlagzeug) continue;
        for (const MidiNote& note : stimme.noten)
        {
            const double stelle = static_cast<double>(note.anfang) * raster.schritteJeTick;
            ++alle;
            if (std::abs(stelle - std::floor(stelle + 0.5)) <= kAufDemRaster) ++darauf;
        }
    }
    return alle == 0 ? 0.0 : static_cast<double>(darauf) / static_cast<double>(alle);
}

MidiOptionen vorschlag(const MidiDatei& datei)
{
    constexpr double kFastAlle = 0.95;
    MidiOptionen optionen;
    for (const int schritte : {4, 3, 6, 8, 12, 16})
        if (rasterAnteil(datei, schritte) >= kFastAlle)
        {
            optionen.schritteJeSchlag = schritte;
            break;
        }
    for (const MidiStimme& stimme : datei.stimmen)
    {
        MidiWahl wahl;
        if (!istSchlagzeug(stimme))
        {
            // ME4 a: das Instrument, das der Text nennt, wenn es das gibt — sonst nach dem Programm
            const QString genannt = textNach(stimme, kTextInstrument);
            Instrument gefunden;
            wahl.instrument = !genannt.isEmpty() && holeInstrument(genannt, gefunden) ? genannt
                                                                                     : instrumentFuerProgramm(programmVon(datei, stimme));
        }
        else if (const QString genannt = textNach(stimme, kTextKit); !genannt.isEmpty() && [&genannt] {
                     DrumKit kit;
                     return holeKit(genannt, kit);
                 }())
            wahl.kit = genannt;  // ME4 a
        else
        {
            std::set<int> tasten;
            for (const MidiNote& note : stimme.noten) tasten.insert(note.hoehe);
            const std::map<int, Rolle> rollen = rollenVon(tasten);
            const auto trifft = [&](const DrumKit& kit)
            {
                return std::count_if(stimme.noten.begin(), stimme.noten.end(),
                                     [&](const MidiNote& note) { return kit.fuer(rollen.at(note.hoehe)) != nullptr; });
            };
            // das Kit `classic`, solange es fast alles spielt; sonst das mit den meisten Treffern
            wahl.kit = QStringLiteral("classic");
            DrumKit classic;
            std::ptrdiff_t beste = holeKit(wahl.kit, classic) ? trifft(classic) : -1;
            if (static_cast<double>(beste) < kFastAlle * static_cast<double>(stimme.noten.size()))
                for (const DrumKit& kit : mitgelieferteKits())
                    if (const std::ptrdiff_t zahl = trifft(kit); zahl > beste)
                    {
                        beste = zahl;
                        wahl.kit = kit.name;
                    }
        }
        optionen.stimmen.push_back(std::move(wahl));
    }
    return optionen;
}

// --- Umsetzung -----------------------------------------------------------------------

MidiUmsetzung alsLoop(const MidiDatei& datei, const MidiOptionen& optionen, const QString& titel)
{
    MidiUmsetzung aus;
    Loop& loop = aus.loop;
    MidiMeldungen& m = aus.meldungen;
    const Raster raster = rasterVon(datei, optionen.schritteJeSchlag, optionen.schlaegeJeTakt);
    const int jeTakt = raster.schritteJeTakt();
    loop.schlaegeJeTakt = raster.schlaegeJeTakt;
    loop.schritteJeSchlag = raster.schritteJeSchlag;
    loop.tags.titel = datei.titel.empty() ? titel : QString::fromUtf8(datei.titel.data(), static_cast<qsizetype>(datei.titel.size()));
    m.taktartErsetzt = raster.ersetzt;
    for (std::size_t i = 1; i < datei.taktarten.size(); ++i)
        if (datei.taktarten[i].tick < datei.ende && (datei.taktarten[i].zaehler != datei.taktarten[i - 1].zaehler ||
                                                    datei.taktarten[i].nenner != datei.taktarten[i - 1].nenner))
            ++m.taktwechsel;
    setzeTempo(loop, datei, raster, m);

    struct Arbeit
    {
        QString name;
        std::vector<Klang> klaenge;
        std::optional<Schlagzeug> schlagzeug;
        const MidiWahl* wahl = nullptr;
        const KanalSpiel* spiel = nullptr;
        bool unaCorda = false;  ///< die Spur `unaCorda` mitnehmen (ME4 a)
    };
    const QStringList namen = stimmenNamen(datei);
    std::vector<Arbeit> arbeiten;
    std::map<std::pair<int, int>, KanalSpiel> spiele;
    std::map<QString, bool> unaVon;                 // je Instrument einmal nachgesehen
    std::set<std::pair<int, int>> unaGemeldet;      // je Kanal einmal gemeldet
    double ende = 0.0;
    for (std::size_t i = 0; i < datei.stimmen.size() && i < optionen.stimmen.size(); ++i)
    {
        const MidiStimme& stimme = datei.stimmen[i];
        if (!optionen.stimmen[i].an) continue;
        Arbeit a;
        a.name = namen[static_cast<qsizetype>(i)];
        a.wahl = &optionen.stimmen[i];
        const std::pair ort(stimme.anschluss, stimme.kanal);
        const MidiKanal* kanal = datei.findeKanal(stimme.anschluss, stimme.kanal);
        if (!spiele.contains(ort))
        {
            const MidiKanal leer;
            std::int64_t ersteNote = stimme.noten.front().anfang;
            for (const MidiStimme& andere : datei.stimmen)
                if (andere.anschluss == stimme.anschluss && andere.kanal == stimme.kanal)
                    ersteNote = std::min(ersteNote, andere.noten.front().anfang);
            spiele.emplace(ort, spielVon(kanal != nullptr ? *kanal : leer, raster, ersteNote));
            if (kanal != nullptr)
            {
                int programm = programmVon(datei, stimme);
                for (const MidiWert& p : kanal->programme)
                    if (p.tick > ersteNote && p.wert != programm)
                    {
                        ++m.programmwechsel;
                        programm = p.wert;
                    }
            }
        }
        a.spiel = &spiele.at(ort);
        // Stufe 35f (ME4 a): Una corda auf die Spur, wo das Instrument sie kennt — sonst gemeldet, je Kanal einmal
        if (a.spiel->unaTritte > 0)
        {
            const auto kennt = [&unaVon](const QString& instrument) {
                const auto [eintrag, neu] = unaVon.try_emplace(instrument, false);
                if (neu) eintrag->second = hatUnaCorda(instrument);
                return eintrag->second;
            };
            if (!istSchlagzeug(stimme) && kennt(a.wahl->instrument))
                a.unaCorda = true;
            else if (unaGemeldet.insert(ort).second)
                m.softPedal += a.spiel->unaTritte;
        }
        if (kanal != nullptr && std::any_of(kanal->regler.begin(), kanal->regler.end(),
                                            [](const MidiWert& w) { return w.nummer == kModulation && w.wert > 0; }))
            ++m.modulation;
        if (istSchlagzeug(stimme))
        {
            a.schlagzeug = schlagzeugVon(stimme, a.wahl->kit, raster, m);
            if (!a.schlagzeug->schlaege.empty()) ende = std::max(ende, static_cast<double>(a.schlagzeug->schlaege.back().schritt) + 1.0);
        }
        else
        {
            a.klaenge = klaengeVon(stimme, raster, optionen.einrasten, m);
            for (const Klang& k : a.klaenge) ende = std::max(ende, k.ende);
        }
        arbeiten.push_back(std::move(a));
    }

    const int takte = std::max(1, static_cast<int>(std::ceil(ende / jeTakt - kGenau)));
    std::vector<int> darueber(static_cast<std::size_t>(takte) + 1, 0);
    if (takte > kTakteMax)
    {
        for (const Arbeit& a : arbeiten)
            for (const Klang& k : a.klaenge) zaehleDarueber(darueber, k.anfang, k.ende, jeTakt);
        for (const auto& [ort, spiel] : spiele)
            for (const auto& [von, bis] : spiel.pedalUnten) zaehleDarueber(darueber, von, bis, jeTakt);
    }
    const std::vector<int> grenzen = teile(takte, darueber);

    int lautestes = 0;
    for (const Arbeit& a : arbeiten) lautestes = std::max(lautestes, a.spiel->volume);
    QStringList musternamen;
    for (Arbeit& a : arbeiten)
    {
        Kanal kanal;
        kanal.name = a.name;
        // der lauteste Kanal steht auf 0 dB, die anderen im Abstand der Datei darunter
        if (lautestes > 0)
            kanal.gainDb = a.spiel->volume > 0 ? std::max(kKanalGainMinDb, 40.0 * std::log10(static_cast<double>(a.spiel->volume) / lautestes))
                                               : kKanalGainMinDb;
        for (std::size_t teil = 0; teil + 1 < grenzen.size(); ++teil)
        {
            const double von = static_cast<double>(grenzen[teil]) * jeTakt;
            const double bis = static_cast<double>(grenzen[teil + 1]) * jeTakt;
            Muster muster;
            muster.takte = grenzen[teil + 1] - grenzen[teil];
            bool leer = true;
            if (a.schlagzeug)
            {
                muster.art = MusterArt::Drumkit;
                muster.kit = a.schlagzeug->kit;
                muster.spuren = a.schlagzeug->spuren;
                muster.zeilen.assign(muster.spuren.size(), std::vector<double>(static_cast<std::size_t>(muster.takte) * static_cast<std::size_t>(jeTakt), 0.0));
                for (const Schlag& s : a.schlagzeug->schlaege)
                {
                    const auto stelle = static_cast<double>(s.schritt);
                    if (stelle < von || stelle >= bis) continue;
                    muster.zeilen[s.spur][static_cast<std::size_t>(stelle - von)] = s.laut;
                    leer = false;
                }
            }
            else
            {
                muster.art = MusterArt::Instrument;
                muster.instrument = a.wahl->instrument;
                muster.pan = a.spiel->pan;
                muster.strum.spreadMs = 0.0;  // die Datei sagt selbst, wann jede Saite klingt
                for (const Klang& k : a.klaenge)
                {
                    // ein Rest unter der Rechengenauigkeit vor dem Taktstrich gehoert schon in das naechste Muster
                    if (k.anfang < von - kGenau || k.anfang >= bis - kGenau) continue;
                    if (k.ende > bis + kVorEnde) ++m.gekuerzt;
                    muster.noten.push_back(alsNote({std::max(k.anfang, von), k.ende, k.hoehe, k.laut}, von, bis, 0));
                    leer = false;
                }
                muster.zeitspuren.von(Steuerspur::Sustain) = a.spiel->sustain.ausschnitt(von, bis);
                muster.zeitspuren.von(Steuerspur::Sostenuto) = a.spiel->sostenuto.ausschnitt(von, bis);
                muster.zeitspuren.von(Steuerspur::Expression) = a.spiel->expression.ausschnitt(von, bis);
                muster.zeitspuren.von(Steuerspur::Pitch) = a.spiel->pitch.ausschnitt(von, bis);
                if (a.unaCorda)
                    if (std::vector<SpurPunkt> punkte = a.spiel->unaCorda.ausschnitt(von, bis); !punkte.empty())
                        muster.zeitspuren.schalter.push_back({QString::fromLatin1(kSpurUnaCorda), std::move(punkte)});
            }
            if (leer) continue;
            muster.name = freierName(grenzen.size() > 2 ? QStringLiteral("%1 %2").arg(a.name).arg(teil + 1) : a.name, musternamen);
            kanal.clips.emplace_back(muster.name, grenzen[teil], 1);
            loop.muster.push_back(std::move(muster));
        }
        if (!kanal.clips.empty()) loop.kanaele.push_back(std::move(kanal));
    }
    loop.richte();
    return aus;
}

MidiVorschau vorschau(const MidiDatei& datei, const MidiOptionen& optionen, std::size_t stimme, int takte, std::optional<double> bpm)
{
    constexpr double kAusklangMs = 600.0;
    MidiVorschau aus;
    if (stimme >= datei.stimmen.size() || stimme >= optionen.stimmen.size()) return aus;
    MidiOptionen nur = optionen;
    for (std::size_t i = 0; i < nur.stimmen.size(); ++i) nur.stimmen[i].an = i == stimme;
    // die ganze Stimme umsetzen und dann kuerzen: so klingt jeder Ton, wie er im Loop klaenge
    Loop loop = alsLoop(datei, nur).loop;
    if (loop.kanaele.empty()) return aus;
    if (bpm)
    {
        loop.bpm = *bpm;
        loop.tempo.clear();
    }
    const int jeTakt = loop.schritteJeTakt();
    const std::vector<LoopClip> clips = loop.kanaele[0].clips;  // alsLoop legt jedes Muster genau einmal
    std::int64_t erster = std::numeric_limits<std::int64_t>::max();
    for (const LoopClip& clip : clips)
    {
        const Muster* m = loop.findeMuster(clip.muster);
        if (m == nullptr) continue;
        const std::int64_t anfang = static_cast<std::int64_t>(clip.startTakt) * jeTakt;
        for (const Note& n : m->noten) erster = std::min(erster, anfang + n.schritt);
        for (const std::vector<double>& zeile : m->zeilen)
            for (std::size_t s = 0; s < zeile.size(); ++s)
                if (zeile[s] > 0.0)
                {
                    erster = std::min(erster, anfang + static_cast<std::int64_t>(s));
                    break;
                }
    }
    if (erster == std::numeric_limits<std::int64_t>::max()) return aus;
    const std::int64_t von = erster / jeTakt * jeTakt;
    const std::int64_t bis = von + static_cast<std::int64_t>(std::max(1, takte)) * jeTakt;
    for (const LoopClip& clip : clips)
    {
        const auto m = std::find_if(loop.muster.begin(), loop.muster.end(), [&clip](const Muster& x) { return x.name == clip.muster; });
        if (m == loop.muster.end()) continue;
        const std::int64_t anfang = static_cast<std::int64_t>(clip.startTakt) * jeTakt;
        std::erase_if(m->noten, [&](const Note& n) { return anfang + n.schritt >= bis; });
        for (Note& n : m->noten)
            if (anfang + n.schritt + n.laenge > bis)
            {
                n.laenge = static_cast<int>(bis - anfang) - n.schritt;
                n.versatzEnde = 0.0;
            }
        for (std::vector<double>& zeile : m->zeilen)
            for (std::size_t s = 0; s < zeile.size(); ++s)
                if (anfang + static_cast<std::int64_t>(s) >= bis) zeile[s] = 0.0;
    }
    // zwei leere Takte danach: im Ausklang beginnt der Loop nicht von vorn
    Muster still;
    still.name = QStringLiteral("(silence)");
    still.takte = 2;
    still.art = MusterArt::Instrument;
    still.instrument = QStringLiteral("grand_piano");
    Kanal kanal;
    kanal.name = still.name;
    kanal.clips.emplace_back(still.name, loop.durchlaufTakte(), 1);
    loop.muster.push_back(std::move(still));
    loop.kanaele.push_back(std::move(kanal));
    loop.richte();
    const Tempoachse achse = loop.zeitachse();
    aus.startSchritt = static_cast<int>(von);
    aus.dauerMs = achse.msBei(static_cast<double>(bis)) - achse.msBei(static_cast<double>(von)) + kAusklangMs;
    aus.loop = std::move(loop);
    return aus;
}

int setzeSpurenEin(Loop& ziel, const Loop& teil, int takt)
{
    if (teil.schlaegeJeTakt != ziel.schlaegeJeTakt || teil.schritteJeSchlag != ziel.schritteJeSchlag) return 0;
    int zahl = 0;
    for (const Kanal& kanal : teil.kanaele)
    {
        // eine Spur wie aus einer `.lvtrack`: ein Kanal und die Muster, die er nennt
        Loop spur = teil;
        spur.kanaele = {kanal};
        for (LoopClip& clip : spur.kanaele[0].clips) clip.startTakt += std::max(0, takt);
        std::erase_if(spur.muster, [&kanal](const Muster& m) {
            return std::none_of(kanal.clips.begin(), kanal.clips.end(), [&m](const LoopClip& c) { return c.muster == m.name; });
        });
        // die Datei bringt ihre Zeiten mit: der Swing des Loops soll sie nicht noch einmal verschieben
        for (Muster& m : spur.muster) m.swingOffset = -ziel.swing;
        if (setzeEin(ziel, std::move(spur), AustauschArt::Spur).kanal >= 0) ++zahl;
    }
    return zahl;
}

}  // namespace lumi::loop::midi
