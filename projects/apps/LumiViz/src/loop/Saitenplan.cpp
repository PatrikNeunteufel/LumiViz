/**
 * @file Saitenplan.cpp
 * @brief Loop: Saitenwahl und Abdaempfen beim Planen (Stufe 23b)
 */

#include "loop/Saitenplan.hpp"

#include "loop/Pedalplan.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <tuple>
#include <utility>

namespace lumi::loop
{

namespace
{

/// So viele Moeglichkeiten prueft die Suche je Anschlag hoechstens; danach gilt
/// die beste bis dahin. Bei sechs Noten auf sechs Saiten sind es 720 — die
/// Grenze greift erst bei sehr vielen Saiten und Noten zugleich.
constexpr long kVersucheMax = 200000;

/// Was eine Moeglichkeit kostet — kleiner ist besser, Stelle fuer Stelle: nicht
/// greifbar, Flageoletts (Stufe 24b), Abstand der Buende, Weg der Hand, Summe
/// der Buende. Ohne Noten mit *Harmonic* ist die zweite Stelle immer 0 — die
/// Wahl ist dieselbe wie bis Stufe 23.
using Kosten = std::tuple<int, int, int, int, int>;

/// Was ein Flageolett kostet (S-W7 a): ein natuerliches sein n, ein kuenstliches
/// mehr als jedes natuerliche.
int flageolettKosten(const Flageolett& f)
{
    return f.kuenstlich ? kFlageolettTeiltonMax + 1 : f.teilton;
}

bool istFlageolett(const Note& note)
{
    return (note.artikulationen & kHarmonic) != 0;
}

/// Ist `note` auf `saite` spielbar — gegriffen, oder bei *Harmonic* als Flageolett?
bool spielbarAuf(const Saitensatz& saiten, int saite, const Note& note)
{
    return istFlageolett(note) ? flageolettAuf(saiten, saite, note.hoehe).teilton > 0
                               : greifbarAuf(saiten, saite, note.hoehe);
}

/// Der Griff einer spielbaren Note auf `saite`.
Griff griffAuf(const Saitensatz& saiten, int saite, const Note& note)
{
    if (istFlageolett(note))
    {
        const Flageolett f = flageolettAuf(saiten, saite, note.hoehe);
        return Griff{saite, f.bund, true, f.teilton};
    }
    return Griff{saite, bundAuf(saiten, saite, note.hoehe), true};
}

/// Die naechstbeste Saite einer Note, die nirgends frei greifbar ist: die mit
/// dem kleinsten Weg bis in den greifbaren Bereich, bei Gleichstand die erste.
int naechstbesteSaite(const Saitensatz& saiten, int hoehe)
{
    int beste = 0;
    int besterWeg = std::numeric_limits<int>::max();
    for (int s = 0; s < saiten.anzahl(); ++s)
    {
        const int bund = bundAuf(saiten, s, hoehe);
        const int grenze = hoechsterBund(saiten);  // 34k-8e: die Grenze des Instruments
        const int weg = bund < 0 ? -bund : bund > grenze ? bund - grenze : 0;
        if (weg < besterWeg)
        {
            besterWeg = weg;
            beste = s;
        }
    }
    return beste;
}

/// Die vorige Note einer Note mit *Legato* oder *Slide* (Stufe 25b, S-L1 a): die
/// letzte, die vor ihrem Anschlag (`a`, der erste Platz ihres Anschlags) auf einer
/// Saite anschlug, auf der beide spielbar sind — bei einer gesetzten Saite nur auf
/// dieser. Unter mehreren die spaeteste, dann die naechste in der Tonhoehe, dann
/// die tiefere Saite (von Claude gesetzt). Eine Pause dazwischen trennt nicht: die
/// Saite klingt nach. −1 = keine.
int vorigeNote(const std::vector<Note>& noten, const std::vector<Griff>& griffe, const Saitensatz& saiten,
               std::size_t i, std::size_t a)
{
    const Note& note = noten[i];
    const bool gesetzt = note.saite >= 0 && note.saite < saiten.anzahl();
    int beste = -1;
    for (std::size_t j = 0; j < a; ++j)
    {
        const Griff& g = griffe[j];
        if (!g.greifbar || g.saite < 0) continue;
        if (gesetzt && g.saite != note.saite) continue;
        if (!spielbarAuf(saiten, g.saite, note)) continue;
        // die letzte auf ihrer Saite vor dem Anschlag?
        bool spaeter = false;
        for (std::size_t k = j + 1; k < a && !spaeter; ++k)
            spaeter = griffe[k].greifbar && griffe[k].saite == g.saite;
        if (spaeter) continue;
        if (beste < 0)
        {
            beste = static_cast<int>(j);
            continue;
        }
        const Note& bisher = noten[static_cast<std::size_t>(beste)];
        const Note& kandidat = noten[j];
        const int abstandBisher = std::abs(bisher.hoehe - note.hoehe);
        const int abstandKandidat = std::abs(kandidat.hoehe - note.hoehe);
        if (std::tie(kandidat.schritt, abstandBisher, griffe[static_cast<std::size_t>(beste)].saite) >
            std::tie(bisher.schritt, abstandKandidat, g.saite))
            beste = static_cast<int>(j);
    }
    return beste;
}

}  // namespace

std::vector<Griff> greifeNoten(const Muster& muster, const Saitensatz& saiten)
{
    const std::vector<Note>& noten = muster.noten;
    std::vector<Griff> griffe(noten.size());
    if (!saiten.istSaiteninstrument()) return griffe;
    const int anzahl = saiten.anzahl();
    const bool hand = muster.saitenwahl == Saitenwahl::Hand;
    int vorigeLage = -1;  // die Lage des vorigen Anschlags; −1 = noch keine

    for (std::size_t a = 0; a < noten.size();)
    {
        // ein Anschlag: die Noten, die am selben Schritt beginnen (gerichtet: nach Schritt sortiert)
        std::size_t b = a;
        while (b < noten.size() && noten[b].schritt == noten[a].schritt) ++b;
        const int schritt = noten[a].schritt;

        // belegt: Saiten von Noten, die noch gehalten werden
        std::vector<bool> belegt(static_cast<std::size_t>(anzahl), false);
        for (std::size_t i = 0; i < a; ++i)
            if (griffe[i].greifbar && noten[i].schritt + noten[i].laenge > schritt)
                belegt[static_cast<std::size_t>(griffe[i].saite)] = true;

        // eine Note mit greifbarer Saite behaelt sie (S-M2 a); zwei auf derselben: die erste
        std::vector<std::size_t> offen;
        std::vector<bool> imAnschlag(static_cast<std::size_t>(anzahl), false);
        std::vector<int> festeBuende;
        std::vector<bool> fehlt(b - a, false);
        for (std::size_t i = a; i < b; ++i)
        {
            const Note& note = noten[i];
            // Stufe 25b (S-L1 a): Legato oder Slide — auf die Saite der vorigen Note; die ist von ihr
            // belegt, aber sie klingt in dieser weiter
            if ((note.artikulationen & kVerbunden) != 0)
            {
                const int vorige = vorigeNote(noten, griffe, saiten, i, a);
                if (vorige >= 0)
                {
                    const int s = griffe[static_cast<std::size_t>(vorige)].saite;
                    if (!imAnschlag[static_cast<std::size_t>(s)])
                    {
                        imAnschlag[static_cast<std::size_t>(s)] = true;
                        griffe[i] = griffAuf(saiten, s, note);
                        griffe[i].vorige = vorige;
                        festeBuende.push_back(griffe[i].bund);
                        continue;
                    }
                }
                fehlt[i - a] = true;
            }
            if (spielbarAuf(saiten, note.saite, note) && !imAnschlag[static_cast<std::size_t>(note.saite)])
            {
                imAnschlag[static_cast<std::size_t>(note.saite)] = true;
                griffe[i] = griffAuf(saiten, note.saite, note);
                festeBuende.push_back(griffe[i].bund);
            }
            else
                offen.push_back(i);
        }

        // die uebrigen: alle Moeglichkeiten auf freien Saiten, die beste nach `Kosten`
        std::vector<int> wahl(offen.size(), -1);
        std::vector<int> beste(offen.size(), -1);
        Kosten besteKosten{std::numeric_limits<int>::max(), 0, 0, 0, 0};
        long versuche = 0;
        const auto bewerte = [&]() {
            int nicht = 0;
            int flageoletts = 0;
            int tief = std::numeric_limits<int>::max();
            int hoch = -1;
            int summe = 0;
            const auto zaehle = [&](int bund) {
                summe += bund;
                if (bund > 0)
                {
                    tief = std::min(tief, bund);
                    hoch = std::max(hoch, bund);
                }
            };
            for (const int bund : festeBuende) zaehle(bund);
            for (std::size_t k = 0; k < offen.size(); ++k)
            {
                if (wahl[k] < 0)
                {
                    ++nicht;
                    continue;
                }
                const Note& note = noten[offen[k]];
                if (istFlageolett(note))
                {
                    const Flageolett f = flageolettAuf(saiten, wahl[k], note.hoehe);
                    flageoletts += flageolettKosten(f);
                    zaehle(f.bund);  // ein natuerliches greift nicht
                }
                else
                    zaehle(bundAuf(saiten, wahl[k], note.hoehe));
            }
            const int abstand = hoch >= 0 ? hoch - tief : 0;
            const int weg = hand && vorigeLage >= 0 && hoch >= 0 ? std::abs(tief - vorigeLage) : 0;
            return Kosten{nicht, flageoletts, abstand, weg, summe};
        };
        const std::function<void(std::size_t)> suche = [&](std::size_t k) {
            if (versuche >= kVersucheMax) return;
            if (k == offen.size())
            {
                ++versuche;
                const Kosten kosten = bewerte();
                if (kosten < besteKosten)
                {
                    besteKosten = kosten;
                    beste = wahl;
                }
                return;
            }
            const Note& note = noten[offen[k]];
            for (int s = 0; s < anzahl; ++s)
            {
                const auto platz = static_cast<std::size_t>(s);
                if (belegt[platz] || imAnschlag[platz] || !spielbarAuf(saiten, s, note)) continue;
                imAnschlag[platz] = true;
                wahl[k] = s;
                suche(k + 1);
                imAnschlag[platz] = false;
            }
            wahl[k] = -1;  // auch ohne Saite weiter: eine Note zu viel verhindert die anderen nicht
            suche(k + 1);
        };
        suche(0);

        int lage = std::numeric_limits<int>::max();
        for (std::size_t k = 0; k < offen.size(); ++k)
        {
            Griff& griff = griffe[offen[k]];
            const int hoehe = noten[offen[k]].hoehe;
            if (beste[k] >= 0)
                griff = griffAuf(saiten, beste[k], noten[offen[k]]);
            else
            {
                const int s = naechstbesteSaite(saiten, hoehe);
                griff = Griff{s, bundAuf(saiten, s, hoehe), false};
            }
        }
        for (std::size_t i = a; i < b; ++i)
        {
            if (griffe[i].greifbar && griffe[i].bund > 0) lage = std::min(lage, griffe[i].bund);
            griffe[i].verbindungFehlt = fehlt[i - a];
        }
        if (lage != std::numeric_limits<int>::max()) vorigeLage = lage;  // nur leere Saiten: die Hand bleibt
        a = b;
    }
    return griffe;
}

std::vector<Anschlagplan> schlageAn(const Muster& muster, const Saitensatz& saiten, const std::vector<Griff>& griffe,
                                    int schlaegeJeTakt, int schritteJeSchlag)
{
    const std::vector<Note>& noten = muster.noten;
    std::vector<Anschlagplan> plan(noten.size());
    if (!saiten.istSaiteninstrument() || griffe.size() != noten.size()) return plan;
    for (std::size_t a = 0; a < noten.size();)
    {
        // ein Akkord: die Noten, die am selben Schritt anschlagen (gerichtet: nach Schritt sortiert)
        std::size_t b = a;
        while (b < noten.size() && noten[b].schritt == noten[a].schritt) ++b;
        const int schritt = noten[a].schritt;
        const Anschlag* abweichung = anschlagAn(muster, schritt);
        const Anschlagart art = abweichung != nullptr ? abweichung->art : Anschlagart::Hand;
        const double spreadMs =
            abweichung != nullptr && abweichung->spreadMs >= 0.0 ? abweichung->spreadMs : muster.strum.spreadMs;
        Richtung richtung = Richtung::Ab;  // auch bei Together
        if (art == Anschlagart::Auf)
            richtung = Richtung::Auf;
        else if (art == Anschlagart::Hand)
            richtung = richtungAnStelle(muster.strum,
                                        handStelleVon(muster.strum.raster, schritt, schlaegeJeTakt, schritteJeSchlag));

        int erste = std::numeric_limits<int>::max();
        int letzte = -1;
        for (std::size_t i = a; i < b; ++i)
            if (griffe[i].saite >= 0)
            {
                erste = std::min(erste, griffe[i].saite);
                letzte = std::max(letzte, griffe[i].saite);
            }
        for (std::size_t i = a; i < b; ++i)
        {
            plan[i].richtung = richtung;
            const int saite = griffe[i].saite;
            if (art == Anschlagart::Zugleich || saite < 0) continue;
            // Down: die erste Saite am Instrument zuerst, Up: die letzte — je Saite des Wegs bis hierher
            // um Spread spaeter (S-W12 a)
            const int weg = richtung == Richtung::Ab ? saite - erste : letzte - saite;
            plan[i].versatzMs = spreadMs * weg;
        }
        a = b;
    }
    return plan;
}

std::vector<ClipToene> toeneImKanal(const Loop& loop, std::size_t kanalNr, const InstrumentVon& saitenVon)
{
    std::vector<ClipToene> toene;
    if (kanalNr >= loop.kanaele.size()) return toene;
    const Kanal& kanal = loop.kanaele[kanalNr];
    toene.resize(kanal.clips.size());
    if (!saitenVon || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return toene;

    // dieselbe Stelle wie `plane`, in Millisekunden — SPT-3 ueber die Tempoachse; ohne Tempo-Spur
    // `schritt * schrittMs` mit `schrittMs = 60000 / bpm / schritteJeSchlag`
    const Tempoachse achse = loop.zeitachse();
    // Stufe 15a (RS1-1 a): der Swing je Muster, wie in `plane`, in der Laenge des Schritts an der Stelle
    const auto swingMsBei = [&](const Muster& m, double schritt) { return swingVon(loop, m) * 0.5 * achse.schrittMsBei(schritt); };
    const int jeTakt = loop.schritteJeTakt();
    const double durchlaufMs = loop.durchlaufMs();

    struct Gegriffen
    {
        Saitensatz saiten;
        std::vector<Griff> griffe;
        std::vector<Anschlagplan> anschlag;
        /// Stufe 25c: je Note ihre Kette, wenn sie deren Kopf ist und Glieder hat; sonst −1
        std::vector<int> kette;
        std::vector<Kette> ketten;
        /// S244 (34k-10): ein Kern mit Saitensatz traegt die Anschlagstufe im Ton wie eine Hammer-Saite (`plane` rechnet
        /// fuer ihn nur den Rest als Pegel) — Gitarre, Laute, Oud auf `pluckedString`
        bool stufeImNamen = false;
        /// GS-5-1 (GS12 a): die Schalter des Kerns, die Schalter-Spuren des Musters setzen
        std::vector<KernSchalter> schalter;
    };
    std::map<const Muster*, Gegriffen> gegriffen;
    struct Vorkommen
    {
        std::size_t clip;
        std::size_t runde;
        std::size_t note;
        double startMs;
        const Muster* muster;
        int saite;
        bool zusatz = false;   ///< das Ende gilt dem Ton der Saite einer Kette (Stufe 25c)
        bool klingt = false;   ///< Let ring: bei einer Kette das ihrer letzten Note
    };
    std::vector<Vorkommen> vorkommen;
    // je Muster und Saite die Anschlaege im Durchlauf (S-M3 a: derselbe Kanal, dasselbe Muster)
    std::map<std::pair<const Muster*, int>, std::vector<double>> anschlaege;

    for (std::size_t c = 0; c < kanal.clips.size(); ++c)
    {
        const LoopClip& clip = kanal.clips[c];
        // FZ8 a (S259): ein Clip in seiner Fassung bringt seine Toene aus dem ganzen Loop mit — sie gelten, und seine
        // Anschlaege daempfen hier nichts (er ist der einzige im Kanal)
        if (clip.saitenImLoop)
        {
            toene[c] = *clip.saitenImLoop;
            continue;
        }
        const Muster* muster = loop.findeMuster(clip.muster);
        if (muster == nullptr || muster->art != MusterArt::Instrument) continue;
        auto ort = gegriffen.find(muster);
        if (ort == gegriffen.end())
        {
            Gegriffen neu;
            const InstrumentAuskunft auskunft = saitenVon(muster->instrument);
            neu.saiten = auskunft.saiten;
            neu.stufeImNamen = auskunft.stufeImNamen;
            neu.schalter = auskunft.schalter;
            richteSaiten(neu.saiten);
            neu.griffe = greifeNoten(*muster, neu.saiten);
            neu.anschlag = schlageAn(*muster, neu.saiten, neu.griffe, loop.schlaegeJeTakt, loop.schritteJeSchlag);
            neu.ketten = kettenImMuster(*muster, neu.griffe);
            neu.kette.assign(muster->noten.size(), -1);
            for (std::size_t k = 0; k < neu.ketten.size(); ++k)
                if (!neu.ketten[k].glieder.empty()) neu.kette[neu.ketten[k].kopf] = static_cast<int>(k);
            ort = gegriffen.emplace(muster, std::move(neu)).first;
        }
        const Gegriffen& g = ort->second;
        if (!g.saiten.istSaiteninstrument()) continue;
        const ZeitImClip zeit = loop.zeitImClip(clip.startTakt);
        const double musterSchritte = static_cast<double>(muster->takte) * jeTakt;

        const auto runden = static_cast<std::size_t>(std::max(1, clip.wiederholungen));
        toene[c].assign(runden, std::vector<GeplanterTon>(muster->noten.size()));
        for (std::size_t r = 0; r < runden; ++r)
        {
            const std::int64_t schrittDavor =
                static_cast<std::int64_t>(clip.startTakt + static_cast<int>(r) * muster->takte) * jeTakt;
            for (std::size_t i = 0; i < muster->noten.size(); ++i)
            {
                const Note& note = muster->noten[i];
                const Griff& griff = g.griffe[i];
                GeplanterTon& ton = toene[c][r][i];
                ton.instrument = muster->instrument;
                ton.hoehe = note.hoehe;
                // SPT-3: die Dauer an der Stelle der Note; ohne Tempo-Spur `Loop::notenMs`
                // 34m-10f-2 (AZ1 a): ein Atemzeichen kuerzt die Note
                ton.dauerMs = notenMsMitAtem(zeit, *muster, musterSchritte, static_cast<int>(r), note);
                ton.saite = griff.saite;
                // Stufe 24b: Richtung und Versatz des Akkords, die Artikulationen, das Flageolett
                ton.richtung = g.anschlag[i].richtung;
                ton.versatzMs = g.anschlag[i].versatzMs;
                ton.artikulationen = note.artikulationen & (kPalmMute | kTapping);
                ton.teilton = griff.greifbar ? griff.teilton : 1;
                // S244 (34k-10): die Anschlagstufe wie ohne Saiten (`Loop::klangNamen`, `plane`); ohne Kern 0
                ton.anschlagStufe = stufeDerNote(note, g.stufeImNamen);
                // GS-5-1 (GS12 a): die Schalter am Anschlag, mit dem Ton an den Kern
                ton.kernSpuren = schalterAmAnschlag(*muster, i, g.schalter);
                // Stufe 25c (S-L1 a, S-L12 a): ein Glied einer Kette schlaegt die Saite nicht an — es
                // spielt nur seine Schichten mit Own note, daempft nicht und wird nicht gedaempft
                // Stufe 28b (SF6 a, SF7 a): die Saite hat kein Pedal — die Pedale halten nur die
                // Schichten mit Own note; die der Saite folgen, klingen mit ihr
                const int gehalten = gehaltenMs(loop, *muster, clip.wiederholungen, static_cast<int>(r), i, clip.startTakt);
                // Stufe 28c-2a: die Spuren Pitch und Vibrato ueber jedem Ton, ab seiner Note und
                // so lange er gehalten wird (welche Schicht sie nimmt, entscheidet das Instrument)
                const auto spuren = [&](TonAngabe& t, std::size_t vonNote) {
                    setzeSpuren(t, loop, *muster, clip.wiederholungen, static_cast<int>(r), vonNote, clip.startTakt);
                };
                if (griff.vorige >= 0)
                {
                    ton.teil = TonTeil::Eigen;
                    ton.versatzMs = 0.0;
                    ton.dauerMs = std::max(ton.dauerMs, gehalten);
                    spuren(ton, i);
                    continue;
                }
                bool zusatz = false;
                bool klingt = (note.artikulationen & kLetRing) != 0;
                if (const int k = g.kette[i]; k >= 0)
                {
                    // der Kopf: die Saite (und was ihr folgt) als ein Ton ueber die Kette, die
                    // Schichten mit Own note wie gewohnt
                    const Kette& kette = g.ketten[static_cast<std::size_t>(k)];
                    TonAngabe saite = ton;
                    saite.teil = TonTeil::Folgend;
                    setzeKette(saite, loop, *muster, kette, clip.startTakt, static_cast<int>(r));
                    spuren(saite, i);  // ueber die ganze Kette, ab dem Kopf
                    ton.zusatz.push_back(std::move(saite));
                    ton.teil = TonTeil::Eigen;
                    zusatz = true;
                    klingt = (muster->noten[kette.glieder.back()].artikulationen & kLetRing) != 0;
                    ton.dauerMs = std::max(ton.dauerMs, gehalten);  // die Schichten mit Own note
                    spuren(ton, i);
                }
                else
                {
                    if (!note.bend.empty())  // ein Bend allein: im Ton selbst
                        setzeKette(ton, loop, *muster, Kette{i, {}}, clip.startTakt, static_cast<int>(r));
                    spuren(ton, i);
                    if (gehalten > ton.dauerMs)
                    {
                        // gehalten: die Saite und was ihr folgt wie ohne Pedal, die Schichten mit
                        // Own note als eigener Ton, so lange das Pedal haelt
                        TonAngabe eigen = ton;
                        eigen.teil = TonTeil::Eigen;
                        eigen.dauerMs = gehalten;
                        spuren(eigen, i);
                        ton.teil = TonTeil::Folgend;
                        ton.zusatz.push_back(std::move(eigen));
                    }
                }
                if (!griff.greifbar) continue;  // eine nicht greifbare Note daempft nicht und wird nicht gedaempft
                const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
                const double schritt = static_cast<double>(schrittDavor + note.schritt);
                const double startMs = achse.msBei(schritt) + (versetzt ? swingMsBei(*muster, schritt) : 0.0) + ton.versatzMs;
                vorkommen.push_back({c, r, i, startMs, muster, griff.saite, zusatz, klingt});
                anschlaege[{muster, griff.saite}].push_back(startMs);
            }
        }
    }
    for (auto& [schluessel, stellen] : anschlaege) std::sort(stellen.begin(), stellen.end());

    // das Ende: wo die naechste Note auf derselben Saite anschlaegt — nach dem
    // letzten die erste im naechsten Durchlauf
    for (const Vorkommen& v : vorkommen)
    {
        if (durchlaufMs <= 0.0) break;
        const std::vector<double>& stellen = anschlaege[{v.muster, v.saite}];
        const auto danach = std::upper_bound(stellen.begin(), stellen.end(), v.startMs);
        const double naechste = danach != stellen.end() ? *danach : stellen.front() + durchlaufMs;
        GeplanterTon& geplant = toene[v.clip][v.runde][v.note];
        // bei einer Kette gilt das Ende dem Ton der Saite (Stufe 25c), die uebrigen Schichten klingen aus
        TonAngabe& ton = v.zusatz ? geplant.zusatz.front() : static_cast<TonAngabe&>(geplant);
        ton.endeMs = std::max(1, static_cast<int>(std::lround(naechste - v.startMs)));
        // Let ring (S-W6 a): gehalten, bis die naechste Note auf derselben Saite sie abdaempft
        if (v.klingt) ton.dauerMs = std::max(ton.dauerMs, ton.endeMs);
    }

    // Stufe 28c-2b (SK12 a): die Expression ueber jedem Ton, ab seinem Anschlag (mit Swing und
    // Strum) bis zum Ende des Clips oder seinem eigenen — erst jetzt, da das Ende feststeht
    for (std::size_t c = 0; c < toene.size(); ++c)
    {
        if (toene[c].empty()) continue;
        const LoopClip& clip = kanal.clips[c];
        if (clip.saitenImLoop) continue;  // FZ8 a: mit der Expression schon im ganzen Loop gesetzt
        const Muster* muster = loop.findeMuster(clip.muster);
        if (muster == nullptr) continue;
        if (muster->zeitspuren.von(Steuerspur::Expression).empty() && clip.expression.empty()) continue;
        for (std::size_t r = 0; r < toene[c].size(); ++r)
            for (std::size_t i = 0; i < toene[c][r].size(); ++i)
            {
                const Note& note = muster->noten[i];
                GeplanterTon& ton = toene[c][r][i];
                const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
                const double schritt =
                    static_cast<double>(static_cast<std::int64_t>(clip.startTakt + static_cast<int>(r) * muster->takte) * jeTakt +
                                        note.schritt);
                const double versatzMs = (versetzt ? swingMsBei(*muster, schritt) : 0.0) + ton.versatzMs;
                setzeAusdruck(ton, loop, *muster, clip, static_cast<int>(r), i, versatzMs);
                for (TonAngabe& zusatz : ton.zusatz) setzeAusdruck(zusatz, loop, *muster, clip, static_cast<int>(r), i, versatzMs);
            }
    }
    return toene;
}

std::vector<Kette> kettenImMuster(const Muster& muster, const std::vector<Griff>& griffe)
{
    std::vector<Kette> ketten;
    const std::size_t n = muster.noten.size();
    if (griffe.size() != n) return ketten;
    // je Note die Kette, zu der sie gehoert: die vorige liegt im Muster immer davor
    std::vector<std::size_t> platz(n, 0);
    for (std::size_t i = 0; i < n; ++i)
    {
        const int vorige = griffe[i].vorige;
        if (vorige >= 0 && static_cast<std::size_t>(vorige) < i)
        {
            platz[i] = platz[static_cast<std::size_t>(vorige)];
            ketten[platz[i]].glieder.push_back(i);
        }
        else
        {
            platz[i] = ketten.size();
            ketten.push_back(Kette{i, {}});
        }
    }
    return ketten;
}

void setzeKette(TonAngabe& ton, const Loop& loop, const Muster& muster, const Kette& kette, int startTakt, int runde)
{
    ton.verlauf.clear();
    ton.biegung.clear();
    if (kette.kopf >= muster.noten.size() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return;
    // dieselben Stellen wie `toeneImKanal`: Schritte mal Schrittlaenge, mit Swing — SPT-3 an der Stelle
    // der Wiederholung `runde` im Clip ab `startTakt`; ohne Tempo-Spur `note.schritt * schrittMs`
    const ZeitImClip zeit = loop.zeitImClip(startTakt);
    const double davor = static_cast<double>(runde) * muster.takte * loop.schritteJeTakt();
    const auto startMs = [&](const Note& note) {
        const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
        const double stelle = davor + note.schritt;
        return zeit.ms(davor, stelle) + (versetzt ? swingVon(loop, muster) * 0.5 * zeit.schrittMsBei(stelle) : 0.0);
    };
    // 34m-10f-2 (AZ1 a): mit den Atemzeichen wie jede Note
    const double musterSchritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const auto dauerMs = [&](const Note& note) { return notenMsMitAtem(zeit, muster, musterSchritte, runde, note); };
    const Note& kopf = muster.noten[kette.kopf];
    const double nullMs = startMs(kopf);

    std::vector<std::size_t> alle{kette.kopf};
    alle.insert(alle.end(), kette.glieder.begin(), kette.glieder.end());
    double endeMs = static_cast<double>(dauerMs(kopf));
    for (const std::size_t g : kette.glieder)
    {
        const Note& note = muster.noten[g];
        const double ab = startMs(note) - nullMs;
        ton.verlauf.push_back(TonWechsel{static_cast<int>(std::lround(ab)), note.hoehe, (note.artikulationen & kSlide) != 0});
        endeMs = std::max(endeMs, ab + dauerMs(note));
    }
    ton.dauerMs = std::max(ton.dauerMs, static_cast<int>(std::lround(endeMs)));

    // die Biegung: je Note ihr Bend auf ihrer Zeit; dazwischen haelt sie, bis die naechste Note
    // ohne Bend sie springend loest (S-L2 a)
    const auto setze = [&ton](int ms, int viertel) {
        if (!ton.biegung.empty() && ton.biegung.back() == TonBiegung{ms, viertel}) return;
        ton.biegung.push_back(TonBiegung{ms, viertel});
    };
    for (const std::size_t i : alle)
    {
        const Note& note = muster.noten[i];
        const int ab = static_cast<int>(std::lround(startMs(note) - nullMs));
        const int laenge = dauerMs(note);
        if (!ton.biegung.empty() && ton.biegung.back().ms < ab) setze(ab, ton.biegung.back().viertel);
        if (note.bend.empty())
        {
            if (!ton.biegung.empty() && ton.biegung.back().viertel != 0) setze(ab, 0);
            continue;
        }
        if (ton.biegung.empty() && ab > 0)
        {
            setze(0, 0);
            setze(ab, 0);
        }
        for (const BendPunkt& p : note.bend)
            setze(ab + static_cast<int>(std::lround(p.zeit * laenge)), static_cast<int>(std::lround(p.halbtoene / kBendRaster)));
    }
}

}  // namespace lumi::loop
