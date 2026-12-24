/**
 * @file Pedalplan.cpp
 * @brief Loop: wie lange Sustain und Sostenuto eine Note halten (Stufe 28b)
 */

#include "loop/PedalPlan.hpp"
#include "loop/Articulation.hpp"  // kHarmonic (GS-5-4), kLetRing (GS-5-5)

#include "InstrumentCore/Strike.hpp"  // anschlagStufe (Stufe 31b, seit S175 in der Bibliothek)
#include "InstrumentModels/pluck/Pedals.hpp"  // gespielterStamm, pedalVon (GS-5-5: dieselbe Regel wie der Kern)

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace lumi::loop
{

namespace
{

/// Ein Wechsel eines Pedals im Clip: ab `stelle` (Schritte ab dem Anfang des Clips) der Wert.
struct Wechsel
{
    double stelle = 0.0;
    double wert = 0.0;
};

bool gedrueckt(double wert)
{
    return wert >= kPedalSchwelle;
}

/// Die Wechsel einer Pedal-Spur ueber den ganzen Clip: je Durchlauf am Anfang der
/// Wert dort (vor dem ersten Punkt oben, SK5 a, SV1 a), dann ihre Punkte; am Ende des
/// Clips losgelassen. Die Spur ist eine Linie (SV2 a): wo eine Rampe die Schwelle kreuzt,
/// steht ein Wechsel (SK6 a; das halbe Pedal der Hammer-Saite: `stufenImClip`); zwei Punkte
/// an einer Stelle sind ein Sprung.
std::vector<Wechsel> wechselImClip(const std::vector<SpurPunkt>& spur, double schritte, int wiederholungen)
{
    std::vector<Wechsel> wechsel;
    if (spur.empty()) return wechsel;
    for (int r = 0; r < wiederholungen; ++r)
    {
        const double davor = r * schritte;
        wechsel.push_back({davor, kurveBei(spur, 0.0, 0.0)});
        for (std::size_t i = 0; i < spur.size(); ++i)
        {
            const SpurPunkt& p = spur[i];
            if (p.stelle <= 0.0) continue;  // im Wert am Anfang enthalten
            // eine Rampe vom Punkt davor (nicht vom ersten Punkt aus der Vorgabe, nicht ueber einen Sprung)
            if (i > 0 && spur[i - 1].stelle < p.stelle)
            {
                const SpurPunkt& a = spur[i - 1];
                if (gedrueckt(a.wert) != gedrueckt(p.wert))
                {
                    const double x = a.stelle + (kPedalSchwelle - a.wert) / (p.wert - a.wert) * (p.stelle - a.stelle);
                    wechsel.push_back({davor + x, gedrueckt(p.wert) ? 1.0 : 0.0});
                }
            }
            wechsel.push_back({davor + p.stelle, p.wert});
        }
    }
    wechsel.push_back({wiederholungen * schritte, 0.0});
    return wechsel;
}

/// Ein Wechsel der Stufe des Daempfers im Clip (S306): ab `stelle` gilt `stufe`.
struct StufenWechsel
{
    double stelle = 0.0;
    int stufe = 0;
};

int stufeVon(double wert)
{
    return static_cast<int>(std::lround(std::clamp(wert, 0.0, 1.0) * core_models::kDamperSteps));
}

/// Die Stufen einer Sustain-Spur ueber den ganzen Clip, gelesen wie `wechselImClip`: nur die Stellen, an denen die Stufe
/// wechselt (die erste bei 0); eine Rampe wechselt, wo sie eine halbe Stufe kreuzt; am Ende des Clips 0.
std::vector<StufenWechsel> stufenImClip(const std::vector<SpurPunkt>& spur, double schritte, int wiederholungen)
{
    std::vector<StufenWechsel> wechsel;
    if (spur.empty()) return wechsel;
    const auto setze = [&](double stelle, int stufe) {
        while (!wechsel.empty() && wechsel.back().stelle >= stelle) wechsel.pop_back();  // an einer Stelle gilt der letzte
        if (wechsel.empty() || wechsel.back().stufe != stufe) wechsel.push_back({stelle, stufe});
    };
    for (int r = 0; r < wiederholungen; ++r)
    {
        const double davor = r * schritte;
        setze(davor, stufeVon(kurveBei(spur, 0.0, 0.0)));
        for (std::size_t i = 0; i < spur.size(); ++i)
        {
            const SpurPunkt& p = spur[i];
            if (p.stelle <= 0.0) continue;  // im Wert am Anfang enthalten
            if (i > 0 && spur[i - 1].stelle < p.stelle)
            {
                const SpurPunkt& a = spur[i - 1];
                const int von = stufeVon(a.wert), bis = stufeVon(p.wert);
                const int richtung = bis > von ? 1 : -1;
                for (int s = von; s != bis; s += richtung)
                {
                    const double grenze = (s + 0.5 * richtung) / core_models::kDamperSteps;
                    const double x = a.stelle + (grenze - a.wert) / (p.wert - a.wert) * (p.stelle - a.stelle);
                    if (x > 0.0) setze(davor + x, s + richtung);
                }
            }
            setze(davor + p.stelle, stufeVon(p.wert));
        }
    }
    setze(wiederholungen * schritte, 0);
    return wechsel;
}

/// Der Wert an `stelle`: der des letzten Wechsels davor (oder an ihr); vor dem ersten oben.
double wertBei(const std::vector<Wechsel>& wechsel, double stelle)
{
    double wert = 0.0;
    for (const Wechsel& w : wechsel)
    {
        if (w.stelle > stelle) break;
        wert = w.wert;
    }
    return wert;
}

/// Der erste Wechsel nach `stelle`, an dem das Pedal oben ist (spaetestens das Ende des Clips).
double losgelassenNach(const std::vector<Wechsel>& wechsel, double stelle)
{
    for (const Wechsel& w : wechsel)
        if (w.stelle > stelle && !gedrueckt(w.wert)) return w.stelle;
    return wechsel.empty() ? stelle : wechsel.back().stelle;
}

}  // namespace

bool hatPedal(const Muster& muster)
{
    return !muster.zeitspuren.von(Steuerspur::Sustain).empty() || !muster.zeitspuren.von(Steuerspur::Sostenuto).empty();
}

namespace
{

/// `gehaltenBis`, auf Wunsch ohne Sustain (S306: das Loslassen der Taste, wenn der Daempfer dem Pedal stufenlos folgt).
double gehalten(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note, bool mitSustain)
{
    if (note >= muster.noten.size()) return 0.0;
    const Note& n = muster.noten[note];
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const int mal = std::max(1, wiederholungen);
    // 31d-9 (N1 a): Anfang und Dauer mit Versatz; ohne ihn wie bis Fassung 13
    const double anschlag = runde * schritte + notenAnfang(n);
    const double ende = anschlag + notenDauer(n);
    if (!hatPedal(muster)) return ende;
    double bis = ende;

    // Sustain: liegt das Ende bei gedruecktem Pedal, haelt es bis zum Loslassen
    const std::vector<Wechsel> sustain =
        mitSustain ? wechselImClip(muster.zeitspuren.von(Steuerspur::Sustain), schritte, mal) : std::vector<Wechsel>{};
    if (gedrueckt(wertBei(sustain, ende))) bis = std::max(bis, losgelassenNach(sustain, ende));

    // Sostenuto: getreten, waehrend die Note klingt (auch im Moment ihres Anschlags)
    const std::vector<Wechsel> sostenuto = wechselImClip(muster.zeitspuren.von(Steuerspur::Sostenuto), schritte, mal);
    double vorher = 0.0;
    for (const Wechsel& w : sostenuto)
    {
        const bool getreten = gedrueckt(w.wert) && !gedrueckt(vorher);
        vorher = w.wert;
        if (w.stelle >= ende) break;
        if (getreten && w.stelle >= anschlag) bis = std::max(bis, losgelassenNach(sostenuto, w.stelle));
    }
    // sass das Pedal schon vor dem Anschlag, faengt es die Note nicht (nur, was beim Treten klang)

    // derselbe Ton schlaegt im Clip neu an: dort endet der gehaltene
    for (int r = 0; r < mal; ++r)
        for (const Note& andere : muster.noten)
        {
            if (andere.hoehe != n.hoehe) continue;
            const double neu = r * schritte + notenAnfang(andere);
            if (neu > anschlag && neu < bis) bis = std::max(ende, neu);
        }
    return std::min(bis, mal * schritte);
}

}  // namespace

double gehaltenBis(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note)
{
    return gehalten(loop, muster, wiederholungen, runde, note, true);
}

std::vector<SustainStrecke> sustainStufen(const Loop& loop, const Muster& muster, int wiederholungen)
{
    std::vector<SustainStrecke> strecken;
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const std::vector<StufenWechsel> wechsel = stufenImClip(muster.zeitspuren.von(Steuerspur::Sustain), schritte, std::max(1, wiederholungen));
    for (std::size_t i = 0; i + 1 < wechsel.size(); ++i)
        if (wechsel[i].stufe > 0) strecken.push_back({wechsel[i].stelle, wechsel[i + 1].stelle, wechsel[i].stufe});
    return strecken;
}

std::vector<SchalterPunkt> daempferVerlauf(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                           const DaempferAuskunft& daempfer, int startTakt)
{
    if (note >= muster.noten.size() || !daempfer.gesetz || !*daempfer.gesetz || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return {};
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const int mal = std::max(1, wiederholungen);
    const std::vector<StufenWechsel> stufen = stufenImClip(muster.zeitspuren.von(Steuerspur::Sustain), schritte, mal);
    const auto dazwischen = [](int stufe) { return stufe > 0 && stufe < core_models::kDamperSteps; };
    if (std::none_of(stufen.begin(), stufen.end(), [&](const StufenWechsel& w) { return dazwischen(w.stufe); })) return {};

    const Note& n = muster.noten[note];
    const ZeitImClip zeit = loop.zeitImClip(startTakt);
    const double anschlag = runde * schritte + notenAnfang(n);
    // die Taste ist los: am Ende der Note, oder wo Sostenuto sie freigibt
    const double los = gehalten(loop, muster, wiederholungen, runde, note, false);
    const auto msBei = [&](double stelle) { return static_cast<int>(std::lround(zeit.ms(anschlag, stelle))); };
    const int losMs = los > anschlag + notenDauer(n) ? atemMs(zeit, muster, schritte, runde, n, std::max(1, msBei(los)))
                                                     : notenMsMitAtem(zeit, muster, schritte, runde, n);
    // spaetestens dort liegt der Daempfer wieder ganz an: derselbe Ton schlaegt neu an, der Clip endet, der Spieler atmet
    double zu = mal * schritte;
    for (int r = 0; r < mal; ++r)
        for (const Note& andere : muster.noten)
            if (andere.hoehe == n.hoehe)
                if (const double neu = r * schritte + notenAnfang(andere); neu > anschlag) zu = std::min(zu, neu);
    const int zuMs = atemMs(zeit, muster, schritte, runde, n, std::max(1, msBei(zu)));

    // die Stufe am Loslassen, dann jeder Wechsel danach
    std::vector<std::pair<int, int>> punkte;  // ms, Stufe
    const auto setze = [&](int ms, int stufe) {
        while (!punkte.empty() && punkte.back().first >= ms) punkte.pop_back();
        if (punkte.empty() || punkte.back().second != stufe) punkte.emplace_back(ms, stufe);
    };
    int amLoslassen = 0;
    for (const StufenWechsel& w : stufen)
        if (w.stelle <= los) amLoslassen = w.stufe;
    if (zuMs <= losMs) amLoslassen = 0;
    setze(losMs, amLoslassen);
    if (zuMs > losMs)
    {
        for (const StufenWechsel& w : stufen)
            if (const int ms = msBei(w.stelle); w.stelle > los && ms < zuMs) setze(std::max(ms, losMs), w.stufe);
        setze(zuMs, 0);
    }
    // nur, solange die Taste klingt (60 dB ueber die Stufen hinweg) — was danach kommt, hoert niemand, und der Name bliebe
    // sonst je Vorkommen verschieden
    double rest = 1.0;
    for (std::size_t i = 0; i < punkte.size(); ++i)
    {
        const double klingtMs = (*daempfer.gesetz)(n.hoehe, punkte[i].second) * 1000.0;
        if (klingtMs <= 0.0) return {};  // kein Daempfer an dieser Taste
        if (i + 1 == punkte.size()) break;
        const double laenge = punkte[i + 1].first - punkte[i].first;
        if (laenge >= rest * klingtMs)
        {
            punkte.resize(i + 1);
            break;
        }
        rest -= laenge / klingtMs;
    }
    if (std::none_of(punkte.begin(), punkte.end(), [&](const std::pair<int, int>& p) { return dazwischen(p.second); })) return {};
    std::vector<SchalterPunkt> verlauf;
    for (const auto& [ms, stufe] : punkte) verlauf.push_back({ms, static_cast<double>(stufe) / core_models::kDamperSteps});
    return verlauf;
}

std::vector<std::pair<double, double>> sustainGetreten(const Loop& loop, const Muster& muster, int wiederholungen)
{
    std::vector<std::pair<double, double>> strecken;
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const std::vector<Wechsel> sustain = wechselImClip(muster.zeitspuren.von(Steuerspur::Sustain), schritte, std::max(1, wiederholungen));
    std::optional<double> getreten;
    for (const Wechsel& w : sustain)
    {
        if (gedrueckt(w.wert) && !getreten)
            getreten = w.stelle;
        else if (!gedrueckt(w.wert) && getreten)
        {
            if (w.stelle > *getreten) strecken.emplace_back(*getreten, w.stelle);
            getreten.reset();
        }
    }
    return strecken;
}

int notenMsAn(const ZeitImClip& zeit, const Note& note, double anschlag)
{
    // ohne Tempo-Spur genau `Loop::notenMs`: lround(notenDauer · 60000 / bpm / schritteJeSchlag), mindestens 1
    return std::max(1, static_cast<int>(std::lround(zeit.dauerMs(anschlag, notenDauer(note)))));
}

int atemMs(const ZeitImClip& zeit, const Muster& muster, double schritte, int runde, const Note& note, int dauerMs)
{
    if (muster.zeitspuren.atem.empty() || schritte <= 0.0) return dauerMs;
    const double anschlag = runde * schritte + notenAnfang(note);
    double ende = dauerMs;
    // ein Zeichen am Anfang des Musters liegt am Ende der vorigen Wiederholung: die naechste zaehlt mit
    for (int r = runde; r <= runde + 1; ++r)
        for (const Atemzeichen& a : muster.zeitspuren.atem)
        {
            const double stelle = r * schritte + a.stelle;
            if (stelle <= anschlag) continue;
            const double vorDemAtem = zeit.ms(anschlag, stelle) - a.dauer * 1000.0;
            if (ende > vorDemAtem) ende = std::min(ende, std::max(static_cast<double>(kAtemNoteMinMs), vorDemAtem));
        }
    return std::max(1, static_cast<int>(std::lround(ende)));
}

int notenMsMitAtem(const ZeitImClip& zeit, const Muster& muster, double schritte, int runde, const Note& note)
{
    return atemMs(zeit, muster, schritte, runde, note, notenMsAn(zeit, note, runde * schritte + notenAnfang(note)));
}

int gehaltenMs(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note, int startTakt)
{
    if (note >= muster.noten.size()) return 1;
    const Note& n = muster.noten[note];
    const ZeitImClip zeit = loop.zeitImClip(startTakt);
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const double anschlag = runde * schritte + notenAnfang(n);
    // 34m-10f-2: ein Atemzeichen kuerzt die Note, gehalten oder nicht
    const int ohnePedal = notenMsMitAtem(zeit, muster, schritte, runde, n);
    if (!hatPedal(muster) || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return ohnePedal;
    const double bis = gehaltenBis(loop, muster, wiederholungen, runde, note);
    if (bis <= anschlag + notenDauer(n)) return ohnePedal;  // nicht gehalten: wie ohne Pedal
    return atemMs(zeit, muster, schritte, runde, n, std::max(ohnePedal, static_cast<int>(std::lround(zeit.ms(anschlag, bis)))));
}

bool spieltJeVorkommen(const Muster& muster)
{
    return hatPedal(muster) || !muster.zeitspuren.atem.empty() || !muster.zeitspuren.von(Steuerspur::Pitch).empty() ||
           !muster.zeitspuren.von(Steuerspur::Vibrato).empty() ||
           std::any_of(muster.zeitspuren.schalter.begin(), muster.zeitspuren.schalter.end(),
                       [](const SchalterSpur& s) { return !s.punkte.empty(); }) ||
           std::any_of(muster.zeitspuren.linien.begin(), muster.zeitspuren.linien.end(),
                       [](const LinienSpur& l) { return !l.punkte.empty(); });  // 34m-10e
}

std::vector<KernSpurWert> schalterAmAnschlag(const Muster& muster, std::size_t note, const std::vector<KernSchalter>& schalter)
{
    std::vector<KernSpurWert> werte;
    if (note >= muster.noten.size() || schalter.empty()) return werte;
    const double stelle = notenAnfang(muster.noten[note]);
    for (const SchalterSpur& spur : muster.zeitspuren.schalter)
    {
        if (spur.punkte.empty()) continue;
        const auto k = std::find_if(schalter.begin(), schalter.end(), [&](const KernSchalter& s) { return s.name == spur.art; });
        if (k == schalter.end()) continue;
        // vor dem ersten Punkt die Vorgabe des Instruments (die Punkte sind nach der Stelle geordnet, `richtePunkte`)
        const double erster =
            std::min_element(spur.punkte.begin(), spur.punkte.end(), [](const SpurPunkt& a, const SpurPunkt& b) { return a.stelle < b.stelle; })
                ->stelle;
        if (stelle < erster) continue;
        double w = std::clamp(stufeBei(spur.punkte, stelle), k->von, k->bis);
        if (k->ganzzahl) w = std::round(w);
        werte.push_back({spur.art, w});
    }
    return richteKernSpuren(std::move(werte));
}

bool hatManuale(const std::vector<KernSchalter>& schalter)
{
    return std::any_of(schalter.begin(), schalter.end(), [](const KernSchalter& s) { return s.name == QLatin1String("coupler"); });
}

bool registerKlingt(const Muster& muster, std::size_t note, const std::vector<KernSchalter>& schalter)
{
    if (note >= muster.noten.size() || !hatManuale(schalter)) return true;
    const std::vector<KernSpurWert> werte = schalterAmAnschlag(muster, note, schalter);
    const auto an = [&](const char* name) {
        if (const auto w = std::find_if(werte.begin(), werte.end(), [&](const KernSpurWert& x) { return x.name == QLatin1String(name); });
            w != werte.end())
            return w->wert >= 0.5;
        const auto k = std::find_if(schalter.begin(), schalter.end(), [&](const KernSchalter& x) { return x.name == QLatin1String(name); });
        return k != schalter.end() && k->vorgabe >= 0.5;
    };
    if ((muster.noten[note].artikulationen & kOberesManual) != 0) return an("eightFront");
    return an("eightBack") || an("fourFoot") || (an("coupler") && an("eightFront"));
}

namespace
{

/// Eine Kurve der Spur ueber den Ton: von `anschlag` bis `bis` (Schritte ab dem Anfang
/// des Clips), in Cent (`jeWert` Cent je Wert der Spur); vor dem ersten Punkt eines
/// Durchlaufs die `vorgabe` der Spur (SV1 a).
std::vector<TonPunkt> kurveImTon(const std::vector<SpurPunkt>& spur, double vorgabe, double schritte, int mal, double anschlag,
                                 double bis, const ZeitImClip& zeit, double jeWert)
{
    std::vector<TonPunkt> punkte;
    if (spur.empty()) return punkte;
    const double clipEnde = mal * schritte;
    // der Wert an `x`: in seiner Wiederholung (`ab` = der Durchlauf, dessen Anfang gilt), hinter dem Clip der Wert dort
    const auto wert = [&](double x, int durchlauf) {
        const double imDurchlauf = std::min(x, clipEnde) - durchlauf * schritte;
        return kurveBei(spur, imDurchlauf, vorgabe);
    };
    const auto setze = [&](double x, double w) {
        // SPT-3: die Zeit ab dem Anschlag an dieser Stelle; ohne Tempo-Spur `(x - anschlag) * schrittMs`
        const TonPunkt p{static_cast<int>(std::lround(zeit.ms(anschlag, x))), static_cast<int>(std::lround(w * jeWert))};
        if (!punkte.empty() && punkte.back() == p) return;
        punkte.push_back(p);
    };
    const auto durchlaufVon = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / schritte)), 0, mal - 1); };
    const int erster = durchlaufVon(anschlag);
    setze(anschlag, wert(anschlag, erster));
    for (int r = erster; r < mal; ++r)
    {
        const double davor = r * schritte;
        if (davor >= bis) break;
        if (r > erster)
        {
            // die Naht: der letzte Wert des vorigen Durchlaufs, dann der erste dieses
            setze(davor, wert(davor - 1e-9, r - 1));
            setze(davor, kurveBei(spur, 0.0, vorgabe));
        }
        for (std::size_t i = 0; i < spur.size(); ++i)
        {
            const SpurPunkt& p = spur[i];
            const double x = davor + p.stelle;
            if (x <= anschlag || x >= bis) continue;
            // der erste Punkt nach dem Anfang: bis zu ihm die Vorgabe, dort ein Sprung (SV1 a) — nicht dorthin gleiten
            if (i == 0 && p.stelle > 0.0) setze(x, vorgabe);
            setze(x, p.wert);
        }
    }
    setze(bis, wert(bis, durchlaufVon(std::min(bis, clipEnde) - 1e-9)));
    return punkte;
}

/// 34m-10e (AT3-1 a): eine Linie des Kerns ueber den Ton, von `anschlag` bis `bis` (Schritte ab dem Anfang des Clips), wie
/// `kurveImTon` — vor dem ersten Punkt eines Durchlaufs die Vorgabe des Kerns, dort ein Sprung (SV1 a), an der Naht der letzte
/// Wert des vorigen Durchlaufs und der erste dieses —, aber mit Werten als Zahl, geklemmt auf den Bereich des Kerns.
std::vector<SchalterPunkt> linieImTon(const std::vector<SpurPunkt>& spur, const KernLinieAngabe& k, double schritte, int mal,
                                      double anschlag, double bis, const ZeitImClip& zeit)
{
    std::vector<SchalterPunkt> punkte;
    if (spur.empty()) return punkte;
    const double clipEnde = mal * schritte;
    const auto gerichtet = [&](double w) { return std::clamp(w, k.von, k.bis); };
    const auto wert = [&](double x, int durchlauf) { return gerichtet(kurveBei(spur, std::min(x, clipEnde) - durchlauf * schritte, k.vorgabe)); };
    const auto setze = [&](double x, double w) {
        const SchalterPunkt p{static_cast<int>(std::lround(zeit.ms(anschlag, x))), w};
        if (!punkte.empty() && punkte.back() == p) return;
        punkte.push_back(p);
    };
    const auto durchlaufVon = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / schritte)), 0, mal - 1); };
    const int erster = durchlaufVon(anschlag);
    setze(anschlag, wert(anschlag, erster));
    for (int r = erster; r < mal; ++r)
    {
        const double davor = r * schritte;
        if (davor >= bis) break;
        if (r > erster)
        {
            setze(davor, wert(davor - 1e-9, r - 1));
            setze(davor, gerichtet(kurveBei(spur, 0.0, k.vorgabe)));
        }
        for (std::size_t i = 0; i < spur.size(); ++i)
        {
            const SpurPunkt& p = spur[i];
            const double x = davor + p.stelle;
            if (x <= anschlag || x >= bis) continue;
            if (i == 0 && p.stelle > 0.0) setze(x, gerichtet(k.vorgabe));
            setze(x, gerichtet(p.wert));
        }
    }
    setze(bis, wert(bis, durchlaufVon(std::min(bis, clipEnde) - 1e-9)));
    return punkte;
}

/// 34m-8 (BW5 a): die Stufen einer Schalter-Spur ueber den Ton, von `anschlag` bis `bis` (Schritte ab dem Anfang des Clips),
/// in jeder Wiederholung vor dem ersten Punkt der Wert ohne Spur (`KernSchalter::vorgabe`, wie `schalterAmAnschlag`); an
/// einem Wechsel zwei Punkte an derselben Stelle.
std::vector<SchalterPunkt> stufenImTon(const std::vector<SpurPunkt>& spur, const KernSchalter& k, double schritte, int mal,
                                       double anschlag, double bis, const ZeitImClip& zeit)
{
    std::vector<SchalterPunkt> punkte;
    if (spur.empty()) return punkte;
    const double clipEnde = mal * schritte;
    const auto gerichtet = [&](double w) {
        w = std::clamp(w, k.von, k.bis);
        return k.ganzzahl ? std::round(w) : w;
    };
    const auto wert = [&](double x, int durchlauf) {
        return gerichtet(stufeBei(spur, std::min(x, clipEnde) - durchlauf * schritte, k.vorgabe));
    };
    const auto setze = [&](double x, double w) {
        const SchalterPunkt p{static_cast<int>(std::lround(zeit.ms(anschlag, x))), w};
        if (!punkte.empty() && punkte.back() == p) return;
        punkte.push_back(p);
    };
    const auto durchlaufVon = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / schritte)), 0, mal - 1); };
    const int erster = durchlaufVon(anschlag);
    setze(anschlag, wert(anschlag, erster));
    for (int r = erster; r < mal; ++r)
    {
        const double davor = r * schritte;
        if (davor >= bis) break;
        if (r > erster)
        {
            setze(davor, wert(davor - 1e-9, r - 1));
            setze(davor, gerichtet(stufeBei(spur, 0.0, k.vorgabe)));
        }
        for (const SpurPunkt& p : spur)
        {
            const double x = davor + p.stelle;
            if (x <= anschlag || x >= bis) continue;
            setze(x, wert(x - 1e-9, r));
            setze(x, gerichtet(p.wert));
        }
    }
    return punkte;
}

}  // namespace

int stufeDerNote(const Note& note, bool hammer)
{
    return hammer ? core_models::velocityLevelOf(note.laut) : 0;
}

int teiltonDerNote(const Note& note, const InstrumentAuskunft& auskunft)
{
    // GS-5-4 (GS13 a): *Harmonic* an der Harfe — die Note ist die klingende Hoehe, der Kern zupft die Saite eine Oktave tiefer
    return auskunft.harfe && (note.artikulationen & kHarmonic) != 0 ? 2 : 1;
}

bool spieltJeVorkommen(const Muster& muster, const InstrumentAuskunft& auskunft)
{
    // GS-5-5 (GS14 a): an der Harfe haengt das Ende von *Let ring* an den Noten danach
    // 34m-10d-1 (SA1 a): ein Kern mit Zufall klingt je Vorkommen anders
    // 34m-10f-3 (LV1 a): mit Lunge haengt jeder Ton an den Noten davor
    // 34m-10f-5 (ST1 a): mit *Spread* intoniert jedes Vorkommen anders
    return spieltJeVorkommen(muster) || auskunft.zufallJeVorkommen || (muster.lunge.an && auskunft.fluss) ||
           (muster.streuung && auskunft.streuung) ||
           // 34m-10h-3 (BH1 a): gebundene geblasene Noten klingen in einem Ton
           (auskunft.bindet && std::any_of(muster.noten.begin(), muster.noten.end(), [](const Note& n) { return (n.artikulationen & kGebunden) != 0; })) ||
           (auskunft.harfe && std::any_of(muster.noten.begin(), muster.noten.end(), [](const Note& n) { return (n.artikulationen & kLetRing) != 0; })) ||
           // S304 (RG2 a): eine Note auf dem oberen Manual klingt anders als dieselbe auf dem unteren
           (hatManuale(auskunft.schalter) &&
            std::any_of(muster.noten.begin(), muster.noten.end(), [](const Note& n) { return (n.artikulationen & kOberesManual) != 0; }));
}

std::array<int, 7> harfenDiagrammBei(const Muster& muster, double stelle, const HarfenAuskunft& harfe)
{
    static constexpr std::array<const char*, 7> kNamen = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    std::array<int, 7> diagramm = harfe.tafel;
    for (const SchalterSpur& spur : muster.zeitspuren.schalter)
    {
        if (spur.punkte.empty()) continue;
        for (std::size_t i = 0; i < kNamen.size(); ++i)
        {
            if (spur.art != QLatin1String(kNamen[i])) continue;
            // wie `schalterAmAnschlag`: vor dem ersten Punkt die Tafel, sonst die Stufe, gerundet auf −1 … 1
            const double erster =
                std::min_element(spur.punkte.begin(), spur.punkte.end(), [](const SpurPunkt& a, const SpurPunkt& b) { return a.stelle < b.stelle; })
                    ->stelle;
            if (stelle >= erster) diagramm[i] = static_cast<int>(std::round(std::clamp(stufeBei(spur.punkte, stelle), -1.0, 1.0)));
        }
    }
    return diagramm;
}

int harfenSaiteDerNote(const Muster& muster, std::size_t note, const HarfenAuskunft& harfe)
{
    if (note >= muster.noten.size()) return -1;
    const Note& n = muster.noten[note];
    const int gezupft = n.hoehe - ((n.artikulationen & kHarmonic) != 0 ? 12 : 0);  // GS13 a: die Saite eine Oktave tiefer
    return core_models::pluck::playedNaturalNote(gezupft, harfenDiagrammBei(muster, notenAnfang(n), harfe), harfe.noteMin, harfe.noteMax);
}

double harfeKlingtBis(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note, const HarfenAuskunft& harfe)
{
    const std::vector<double> alle = harfeKlingtBisAlle(loop, muster, wiederholungen, harfe);
    const std::size_t i = static_cast<std::size_t>(std::max(0, runde)) * muster.noten.size() + note;
    return note < muster.noten.size() && i < alle.size() ? alle[i] : -1.0;
}

std::vector<double> harfeKlingtBisAlle(const Loop& loop, const Muster& muster, int wiederholungen, const HarfenAuskunft& harfe)
{
    // S259: in einem Durchgang — die Saite jeder Note einmal (bis S259 je Note die Saite jeder anderen: quadratisch, das
    // Laden des ganzen Faure hing 22 s auf dem Fenster-Thread). Dasselbe Ergebnis wie dort beschrieben (`harfeKlingtBis`).
    const std::size_t n = muster.noten.size();
    const int mal = std::max(1, wiederholungen);
    std::vector<double> bis(static_cast<std::size_t>(mal) * n, -1.0);
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    if (schritte <= 0.0 || std::none_of(muster.noten.begin(), muster.noten.end(), [](const Note& x) { return (x.artikulationen & kLetRing) != 0; }))
        return bis;
    const double clipLaenge = mal * schritte;

    // die Saite und die Stellung ihres Pedals am Anfang jeder Note; je Saite die Anfaenge ihrer Noten, sortiert
    std::vector<double> anfang(n);
    std::vector<int> stamm(n), pedal(n);
    std::map<int, std::vector<double>> anschlaege;
    for (std::size_t j = 0; j < n; ++j)
    {
        const Note& note = muster.noten[j];
        anfang[j] = notenAnfang(note);
        const std::array<int, 7> diagramm = harfenDiagrammBei(muster, anfang[j], harfe);
        stamm[j] = core_models::pluck::playedNaturalNote(note.hoehe - ((note.artikulationen & kHarmonic) != 0 ? 12 : 0), diagramm, harfe.noteMin,
                                               harfe.noteMax);
        pedal[j] = core_models::pluck::pedalOf(stamm[j], diagramm);
        anschlaege[stamm[j]].push_back(anfang[j]);
    }
    for (auto& [s, stellen] : anschlaege) std::sort(stellen.begin(), stellen.end());

    // je Pedal (C … H) die Stellen im Durchlauf, an denen es wechselt: der Anfang (vor dem ersten Punkt gilt die Tafel,
    // gegen das Ende des vorigen Durchlaufs) und jeder Punkt einer Pedal-Spur, an dem die Stellung eine andere wird
    std::vector<double> stellen = {0.0};
    for (const SchalterSpur& spur : muster.zeitspuren.schalter)
        for (const SpurPunkt& p : spur.punkte)
            if (spur.art.startsWith(QLatin1String("pedal")) && p.stelle >= 0.0 && p.stelle < schritte) stellen.push_back(p.stelle);
    std::sort(stellen.begin(), stellen.end());
    stellen.erase(std::unique(stellen.begin(), stellen.end()), stellen.end());
    std::vector<std::array<int, 7>> diagramme;
    for (const double x : stellen) diagramme.push_back(harfenDiagrammBei(muster, x, harfe));
    std::array<std::vector<double>, 7> wechsel;
    for (std::size_t k = 0; k < stellen.size(); ++k)
    {
        const std::array<int, 7>& davor = diagramme[k == 0 ? diagramme.size() - 1 : k - 1];
        for (std::size_t i = 0; i < 7; ++i)
            if (diagramme[k][i] != davor[i]) wechsel[i].push_back(stellen[k]);
    }

    // das naechste Ereignis echt nach `a` in einer sortierten Liste des Durchlaufs, ueber die Naht in den naechsten
    const auto naechstes = [&](const std::vector<double>& liste, double a) {
        if (liste.empty()) return clipLaenge;
        const auto danach = std::upper_bound(liste.begin(), liste.end(), a);
        return danach != liste.end() ? *danach - a : schritte - a + liste.front();
    };
    static constexpr std::array<int, 12> kPedalDerKlasse = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    for (std::size_t j = 0; j < n; ++j)
    {
        if ((muster.noten[j].artikulationen & kLetRing) == 0) continue;
        double abstand = std::min(clipLaenge, naechstes(anschlaege[stamm[j]], anfang[j]));
        if (const int p = kPedalDerKlasse[static_cast<std::size_t>(((stamm[j] % 12) + 12) % 12)]; p >= 0)
            abstand = std::min(abstand, naechstes(wechsel[static_cast<std::size_t>(p)], anfang[j]));
        for (int r = 0; r < mal; ++r) bis[static_cast<std::size_t>(r) * n + j] = r * schritte + anfang[j] + abstand;
    }
    return bis;
}

TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note, bool hammer,
                    int startTakt)
{
    TonAngabe ton;
    if (note >= muster.noten.size()) return ton;
    const Note& n = muster.noten[note];
    ton.instrument = muster.instrument;
    ton.hoehe = n.hoehe;
    ton.dauerMs = gehaltenMs(loop, muster, wiederholungen, runde, note, startTakt);
    ton.anschlagStufe = stufeDerNote(n, hammer);  // Stufe 31b (HK2 a)
    setzeSpuren(ton, loop, muster, wiederholungen, runde, note, startTakt);
    return ton;
}

std::vector<int> bindungenImMuster(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft)
{
    std::vector<int> vorige = bindungenMitGrund(loop, muster, auskunft).vorige;
    if (std::all_of(vorige.begin(), vorige.end(), [](int v) { return v < 0; })) return {};
    return vorige;
}

Bindungen bindungenMitGrund(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft)
{
    const std::vector<Note>& noten = muster.noten;
    const auto gebunden = [](const Note& n) { return (n.artikulationen & kGebunden) != 0; };
    if (!auskunft.bindet || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0 || std::none_of(noten.begin(), noten.end(), gebunden)) return {};
    const auto klingt = [&](const Note& n) {
        return auskunft.klingendeTasten.empty() || std::binary_search(auskunft.klingendeTasten.begin(), auskunft.klingendeTasten.end(), n.hoehe);
    };
    // nach dem Anfang geordnet, damit eine fruehere Note ihre Nachfolgerin zuerst findet
    std::vector<std::size_t> folge(noten.size());
    for (std::size_t i = 0; i < folge.size(); ++i) folge[i] = i;
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) { return notenAnfang(noten[a]) < notenAnfang(noten[b]); });
    Bindungen ergebnis;
    ergebnis.vorige.assign(noten.size(), -1);
    ergebnis.hindernis.assign(noten.size(), Bindungshindernis::Keines);
    std::vector<int>& vorige = ergebnis.vorige;
    std::vector<bool> vergeben(noten.size(), false);
    for (std::size_t p = 0; p < folge.size(); ++p)
    {
        const Note& n = noten[folge[p]];
        if (!gebunden(n)) continue;
        Bindungshindernis& grund = ergebnis.hindernis[folge[p]];
        grund = Bindungshindernis::Stumm;
        if (!klingt(n)) continue;
        const double anfang = notenAnfang(n);
        int wahl = -1;
        for (std::size_t q = p; q-- > 0;)
        {
            const Note& v = noten[folge[q]];
            if (notenAnfang(v) >= anfang || v.stimme != n.stimme || vergeben[folge[q]]) continue;
            if (wahl >= 0 && notenAnfang(v) < notenAnfang(noten[static_cast<std::size_t>(wahl)])) break;
            if (wahl < 0 || std::abs(v.hoehe - n.hoehe) < std::abs(noten[static_cast<std::size_t>(wahl)].hoehe - n.hoehe)) wahl = static_cast<int>(folge[q]);
        }
        grund = Bindungshindernis::KeineVorige;
        if (wahl < 0) continue;
        const Note& v = noten[static_cast<std::size_t>(wahl)];
        grund = Bindungshindernis::VorigeStumm;
        if (!klingt(v)) continue;
        grund = Bindungshindernis::Endgeste;
        if ((v.artikulationen & (kFall | kDoit)) != 0) continue;
        grund = Bindungshindernis::Pause;
        if (anfang - (notenAnfang(v) + notenDauer(v)) >= 1.0 - 1e-9) continue;  // eine Pause
        const bool atmet = std::any_of(muster.zeitspuren.atem.begin(), muster.zeitspuren.atem.end(),
                                       [&](const Atemzeichen& a) { return a.stelle > notenAnfang(v) && a.stelle <= anfang + 1e-9; });
        grund = Bindungshindernis::Atem;
        if (atmet) continue;
        grund = Bindungshindernis::Keines;
        vorige[folge[p]] = wahl;
        vergeben[static_cast<std::size_t>(wahl)] = true;
    }
    return ergebnis;
}

namespace
{

/// 34m-10h-3: je Note die, die an sie gebunden ist, sonst −1 (die Umkehrung von `bindungenImMuster`).
std::vector<int> nachfolgerVon(const std::vector<int>& bindungen)
{
    std::vector<int> r(bindungen.size(), -1);
    for (std::size_t i = 0; i < bindungen.size(); ++i)
        if (bindungen[i] >= 0) r[static_cast<std::size_t>(bindungen[i])] = static_cast<int>(i);
    return r;
}

/// Der Anschlag eines Vorkommens in ms ab dem Anfang des Clips, mit Swing und Versatz wie `plane`.
double anschlagMsIn(const Loop& loop, const Muster& muster, const ZeitImClip& zeit, double schritte, int runde, const Note& note)
{
    const double stelle = runde * schritte + notenAnfang(note);
    const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
    return zeit.ms(0.0, stelle) + (versetzt ? swingVon(loop, muster) * 0.5 * zeit.schrittMsBei(stelle) : 0.0);
}

}  // namespace

bool expressionImTon(const InstrumentAuskunft& auskunft)
{
    return auskunft.schalterUeberDieZeit && !auskunft.saiten.istSaiteninstrument();
}

bool spieltExpressionImTon(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft)
{
    if (!expressionImTon(auskunft)) return false;
    if (!muster.zeitspuren.von(Steuerspur::Expression).empty()) return true;
    for (const Kanal& k : loop.kanaele)
        for (const LoopClip& c : k.clips)
            if (c.muster == muster.name && !c.expression.empty()) return true;
    return false;
}

std::vector<double> harfenEndenImClip(const Loop& loop, const Muster& muster, int wiederholungen, const InstrumentAuskunft& auskunft)
{
    if (!auskunft.harfe || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return {};
    return harfeKlingtBisAlle(loop, muster, wiederholungen, *auskunft.harfe);
}

TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                    const InstrumentAuskunft& auskunft, int startTakt)
{
    return tonImClip(loop, muster, wiederholungen, runde, note, auskunft, harfenEndenImClip(loop, muster, wiederholungen, auskunft),
                     startTakt);
}

namespace
{

/// 34m-10f-3: die Lunge eines Clips (siehe `lungeImClip`); `enden` je Vorkommen −1, 0 oder ms.
std::vector<LungenStand> rechneLunge(const Loop& loop, const Muster& muster, const LoopClip& clip, const InstrumentAuskunft& auskunft,
                                     std::vector<int>* enden)
{
    if (!muster.lunge.an || !auskunft.fluss || !auskunft.fluss->gesetz || !*auskunft.fluss->gesetz || muster.noten.empty() ||
        loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0)
        return {};
    const core_models::FlowLaw& gesetz = *auskunft.fluss->gesetz;
    const std::size_t n = muster.noten.size();
    const int mal = std::max(1, clip.wiederholungen);
    const int jeTakt = loop.schritteJeTakt();
    const double schritte = static_cast<double>(muster.takte) * jeTakt;
    const double clipEnde = mal * schritte;
    const ZeitImClip zeit = loop.zeitImClip(clip.startTakt);
    const double voll = std::clamp(muster.lunge.vorratL, kLungeMinL, kLungeMaxL);
    const auto imMuster = [&](double stelle) { return stelle - std::floor(stelle / schritte) * schritte; };

    // die Atem-Linie des Kerns (AT3-2 a) mit ihrer Vorgabe; ohne sie zaehlt die Expression allein
    const std::vector<SpurPunkt>* atemLinie = nullptr;
    double atemVorgabe = 1.0;
    double atemBis = 1.0;  // SB1 a (S284): der Bereich, den der Kern ankuendigt (am Blech bis 2, ueber 1 ein Schub)
    if (!auskunft.fluss->atemLinie.isEmpty())
    {
        for (const LinienSpur& l : muster.zeitspuren.linien)
            if (l.name == auskunft.fluss->atemLinie && !l.punkte.empty()) atemLinie = &l.punkte;
        for (const KernLinieAngabe& k : auskunft.linien)
            if (k.name == auskunft.fluss->atemLinie)
            {
                atemVorgabe = k.vorgabe;
                atemBis = std::max(0.0, k.bis);
            }
    }
    const std::vector<SpurPunkt>& expression = muster.zeitspuren.von(Steuerspur::Expression);
    const auto faktorBei = [&](double stelle) {
        const double e = std::clamp(kurveBei(expression, imMuster(stelle), spurVorgabe(Steuerspur::Expression)), 0.0, 1.0);
        const double c = clip.expression.empty() ? 1.0 : std::clamp(kurveBei(clip.expression, std::min(stelle, clipEnde) / jeTakt, 1.0), 0.0, 1.0);
        const double a = atemLinie == nullptr ? std::clamp(atemVorgabe, 0.0, atemBis)
                                              : std::clamp(kurveBei(*atemLinie, imMuster(stelle), atemVorgabe), 0.0, atemBis);
        return e * c * a;
    };
    // die Atemzeichen im Clip in ms, aufsteigend, mit Dauer und Menge (34m-10f-8)
    struct Zug
    {
        double ms, dauerMs, menge;
    };
    std::vector<Zug> zuege;
    for (int r = 0; r <= mal; ++r)
        for (const Atemzeichen& a : muster.zeitspuren.atem)
            zuege.push_back(Zug{zeit.ms(0.0, r * schritte + a.stelle), a.dauer * 1000.0, std::clamp(a.menge, kAtemMengeMin, 1.0)});
    std::stable_sort(zuege.begin(), zuege.end(), [](const Zug& x, const Zug& y) { return x.ms < y.ms; });

    std::vector<LungenStand> staende(static_cast<std::size_t>(mal) * n);
    if (enden != nullptr) enden->assign(staende.size(), -1);
    constexpr double kTaktMs = 10.0;  // so fein zehrt der Fluss (von Claude gesetzt)
    double vorrat = voll;
    bool hatGespielt = false;
    double letztesEnde = 0.0, letzterAnschlag = 0.0;
    // 34m-10h-3: gebundene Noten — dazwischen wird nicht geatmet, und eine klingt, bis die naechste uebernimmt
    const std::vector<int> bindungen = bindungenImMuster(loop, muster, auskunft);
    const std::vector<int> nachfolger = nachfolgerVon(bindungen);
    for (int r = 0; r < mal; ++r)
        for (std::size_t i = 0; i < n; ++i)
        {
            const Note& note = muster.noten[i];
            const double stelle = r * schritte + notenAnfang(note);
            const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
            const double anschlag = zeit.ms(0.0, stelle) + (versetzt ? swingVon(loop, muster) * 0.5 * zeit.schrittMsBei(stelle) : 0.0);
            int dauer = gehaltenMs(loop, muster, mal, r, i, clip.startTakt);
            if (!nachfolger.empty() && nachfolger[i] >= 0)
                dauer = std::max(1, static_cast<int>(std::lround(
                                        anschlagMsIn(loop, muster, zeit, schritte, r, muster.noten[static_cast<std::size_t>(nachfolger[i])]) - anschlag)));
            const bool gebunden = !bindungen.empty() && bindungen[i] >= 0;
            // einatmen: an den Atemzeichen seit dem vorigen Anschlag um ihre Menge (EA1 a), ohne Zeichen nach einer Luecke ganz
            bool frisch = !hatGespielt;
            double einVon = anschlag, einBis = anschlag;
            if (hatGespielt && !gebunden)
            {
                const auto z = std::upper_bound(zuege.begin(), zuege.end(), letzterAnschlag,
                                                [](double ms, const Zug& x) { return ms < x.ms; });
                double menge = 0.0;
                for (auto w = z; w != zuege.end() && w->ms <= anschlag; ++w)
                {
                    if (menge == 0.0) einVon = std::max(letztesEnde, w->ms - w->dauerMs);
                    einBis = w->ms;
                    menge += w->menge;
                }
                if (menge > 0.0)
                {
                    vorrat = std::min(voll, vorrat + menge * voll);
                    frisch = true;
                    einVon = std::min(einVon, einBis);
                }
                else if (anschlag - letztesEnde >= kLueckeAtemS * 1000.0)
                {
                    vorrat = voll;
                    frisch = true;
                }
            }
            LungenStand& s = staende[static_cast<std::size_t>(r) * n + i];
            s.anschlagMs = anschlag;
            s.einVonMs = einVon;
            s.einBisMs = einBis;
            s.dauerMs = dauer;
            s.eingeatmet = frisch;
            s.vorher = vorrat;
            if (vorrat <= 0.0)
            {
                if (enden != nullptr) (*enden)[static_cast<std::size_t>(r) * n + i] = 0;
                continue;  // stumm: der Spieler blaest nicht, die Luecke laeuft weiter
            }
            const int stufe = stufeDerNote(note, true);
            double ende = dauer;
            for (double t = 0.0; t < dauer; t += kTaktMs)
            {
                const double dt = std::min(kTaktMs, dauer - t);
                const double q = gesetz(note.hoehe, static_cast<double>(stufe), faktorBei(zeit.schrittNach(stelle, t + 0.5 * dt)),
                                        muster.lunge.massstab);  // l/s; FS1-1 a: der Pegel durch den Massstab des Musters
                const double verbraucht = q * dt / 1000.0;
                if (verbraucht >= vorrat && q > 0.0)
                {
                    ende = t + vorrat / q * 1000.0;
                    vorrat = 0.0;
                    break;
                }
                vorrat -= verbraucht;
            }
            if (ende < dauer && enden != nullptr) (*enden)[static_cast<std::size_t>(r) * n + i] = std::max(1, static_cast<int>(std::lround(ende)));
            s.endeMs = ende;
            s.nachher = vorrat;
            hatGespielt = true;
            letzterAnschlag = anschlag;
            letztesEnde = anschlag + ende;
        }
    return staende;
}

}  // namespace

std::vector<int> lungeImClip(const Loop& loop, const Muster& muster, const LoopClip& clip, const InstrumentAuskunft& auskunft)
{
    std::vector<int> enden;
    (void)rechneLunge(loop, muster, clip, auskunft, &enden);
    return enden;
}

std::vector<LungenStand> lungenStaendeImClip(const Loop& loop, const Muster& muster, const LoopClip& clip, const InstrumentAuskunft& auskunft)
{
    return rechneLunge(loop, muster, clip, auskunft, nullptr);
}

AtemVorbelegung atemAusNoten(const Loop& loop, const QString& name, const InstrumentAuskunft& auskunft)
{
    AtemVorbelegung aus;
    const auto ort = std::find_if(loop.muster.begin(), loop.muster.end(), [&](const Muster& m) { return m.name == name; });
    if (ort == loop.muster.end()) return aus;
    Muster m = *ort;
    aus.atem = m.zeitspuren.atem;
    if (!auskunft.fluss || m.noten.empty() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return aus;
    m.lunge.an = true;
    const std::size_t n = m.noten.size();
    const double schritte = static_cast<double>(m.takte) * loop.schritteJeTakt();
    // die Vorkommen: jeder Clip des Musters; ohne Clip einer am Anfang
    std::vector<LoopClip> clips;
    for (const Kanal& k : loop.kanaele)
        for (const LoopClip& c : k.clips)
            if (c.muster == name) clips.push_back(c);
    if (clips.empty()) clips.push_back(LoopClip(name, 0, 1));
    const auto richte = [&]() {
        m.zeitspuren.atem = aus.atem;
        richteAtem(m.zeitspuren.atem, schritte);
        aus.atem = m.zeitspuren.atem;
    };
    const auto hat = [&](double stelle) {
        return std::any_of(aus.atem.begin(), aus.atem.end(), [&](const Atemzeichen& p) { return std::abs(p.stelle - stelle) < 1e-9; });
    };

    // (1) an Luecken, die in jedem Vorkommen wenigstens so lang sind wie der Atem — kein Ton aendert sich
    std::vector<bool> luecke(n, true);
    for (const LoopClip& c : clips)
    {
        const std::vector<LungenStand> st = rechneLunge(loop, m, c, auskunft, nullptr);
        if (st.empty()) return aus;
        const int mal = std::max(1, c.wiederholungen);
        const double clipEnde = loop.zeitImClip(c.startTakt).ms(0.0, mal * schritte);
        for (std::size_t k = 0; k < st.size(); ++k)
        {
            const double danach = k + 1 < st.size() ? st[k + 1].anschlagMs : clipEnde;
            const std::size_t naechste = (k + 1) % n;
            if (danach - (st[k].anschlagMs + st[k].dauerMs) < kAtemDauerVorgabeS * 1000.0) luecke[naechste] = false;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        const double stelle = notenAnfang(m.noten[i]);
        if (!luecke[i] || hat(stelle)) continue;
        aus.atem.push_back({stelle, kAtemDauerVorgabeS});
        ++aus.anLuecken;
    }
    richte();

    // (2) in Phrasen, so lange ein Vorkommen leer wird (AZ3 a), nach der Regel AZ2 a
    std::vector<std::pair<std::size_t, std::size_t>> ohne;  // (Clip, Vorkommen), die kein Zeichen heilt
    const double voll = std::clamp(m.lunge.vorratL, kLungeMinL, kLungeMaxL);
    for (int runden = 0; runden < 4 * static_cast<int>(n) + 16; ++runden)
    {
        bool gesetzt = false;
        for (std::size_t c = 0; c < clips.size() && !gesetzt; ++c)
        {
            std::vector<int> enden;
            const std::vector<LungenStand> st = rechneLunge(loop, m, clips[c], auskunft, &enden);
            for (std::size_t k = 0; k < enden.size() && !gesetzt; ++k)
            {
                if (enden[k] < 0) continue;
                if (std::find(ohne.begin(), ohne.end(), std::make_pair(c, k)) != ohne.end()) continue;
                // die Gruppe seit dem letzten Einatmen
                std::size_t g0 = k;
                while (g0 > 0 && !st[g0].eingeatmet) --g0;
                if (g0 == k)
                {
                    ohne.emplace_back(c, k);  // die Note allein braucht mehr als den vollen Vorrat
                    ++aus.ohneAbhilfe;
                    continue;
                }
                std::size_t wahl = k - 1;
                double laengste = -1.0;
                // 34m-10h-3: ein Zeichen loest eine Bindung — nur, wenn keine andere Stelle traegt
                const std::vector<int> bindungen = bindungenImMuster(loop, m, auskunft);
                const auto vorBindung = [&](std::size_t j) { return !bindungen.empty() && bindungen[(j + 1) % n] >= 0; };
                const auto suche = [&](bool auchGebunden) {
                    for (std::size_t j = g0; j < k; ++j)
                    {
                        if (enden[j] == 0 || (!auchGebunden && vorBindung(j))) continue;
                        if (voll - st[j].nachher < 0.5 * voll) continue;  // erst, wenn die Haelfte verbraucht ist
                        const double laenge = enden[j] > 0 ? enden[j] : st[j].dauerMs;
                        if (laenge >= laengste)
                        {
                            laengste = laenge;
                            wahl = j;
                        }
                    }
                };
                suche(false);
                if (laengste < 0.0 && !bindungen.empty()) suche(true);
                const double stelle = notenAnfang(m.noten[(wahl + 1) % n]);
                if (hat(stelle))
                {
                    ohne.emplace_back(c, k);  // dort steht schon eines: ein weiteres heilt nichts
                    ++aus.ohneAbhilfe;
                    continue;
                }
                aus.atem.push_back({stelle, kAtemDauerVorgabeS});
                ++aus.inPhrasen;
                richte();
                gesetzt = true;
            }
        }
        if (!gesetzt) break;
    }
    return aus;
}

namespace
{

/// 34m-10h-3: ein Glied einer Kette geblasener Noten — die Note und ihr Beginn in ms ab dem Anschlag des Kopfes.
struct KettenGlied
{
    std::size_t note = 0;
    int ms = 0;
};

TonAngabe tonMitKette(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                      const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden, int startTakt, std::uint32_t grund,
                      const std::vector<int>* lunge, const std::vector<KettenGlied>& glieder, int ketteMs);

}  // namespace

TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                    const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden, int startTakt, std::uint32_t grund,
                    const std::vector<int>* lunge)
{
    return tonMitKette(loop, muster, wiederholungen, runde, note, auskunft, harfenEnden, startTakt, grund, lunge, {}, 0);
}

std::vector<TonAngabe> toeneImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                   const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden, int startTakt, std::uint32_t grund,
                                   const std::vector<int>& lunge, const std::vector<int>& bindungen, const LoopClip* clip)
{
    // XB1 a (S296): die Expression ueber jeden Ton, so lange er gehalten wird; im Ausklang gilt der letzte Wert (wie Pitch und
    // Vibrato). Der Anschlag liegt um den Swing hinter dem Schritt
    if (clip != nullptr && expressionImTon(auskunft) && note < muster.noten.size() && loop.bpm > 0.0 && loop.schritteJeSchlag > 0)
    {
        std::vector<TonAngabe> toene =
            toeneImClip(loop, muster, wiederholungen, runde, note, auskunft, harfenEnden, startTakt, grund, lunge, bindungen, nullptr);
        if (muster.zeitspuren.von(Steuerspur::Expression).empty() && clip->expression.empty()) return toene;
        const ZeitImClip zeit = loop.zeitImClip(startTakt);
        const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
        const Note& n = muster.noten[note];
        const double versatzMs = anschlagMsIn(loop, muster, zeit, schritte, runde, n) - zeit.ms(0.0, runde * schritte + notenAnfang(n));
        for (TonAngabe& ton : toene)
        {
            const int ende = ton.endeMs;
            ton.endeMs = ton.dauerMs;
            setzeAusdruck(ton, loop, muster, *clip, runde, note, versatzMs);
            ton.endeMs = ende;
        }
        return toene;
    }
    const auto allein = [&] { return tonImClip(loop, muster, wiederholungen, runde, note, auskunft, harfenEnden, startTakt, grund, &lunge); };
    const auto wenn = [](TonAngabe ton) { return ton.dauerMs > 0 ? std::vector<TonAngabe>{std::move(ton)} : std::vector<TonAngabe>{}; };
    if (note >= bindungen.size()) return wenn(allein());
    const std::vector<int> nachfolger = nachfolgerVon(bindungen);
    if (bindungen[note] < 0 && nachfolger[note] < 0) return wenn(allein());

    // die ganze Kette vom Kopf an, mit dem Anschlag jeder Note
    std::size_t kopf = note;
    while (bindungen[kopf] >= 0) kopf = static_cast<std::size_t>(bindungen[kopf]);
    const ZeitImClip zeit = loop.zeitImClip(startTakt);
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const auto anschlagMs = [&](std::size_t i) { return anschlagMsIn(loop, muster, zeit, schritte, runde, muster.noten[i]); };
    const auto gehalten = [&](std::size_t i) { return gehaltenMs(loop, muster, wiederholungen, runde, i, startTakt); };
    // in Toene von hoechstens `kKetteMaxS` geteilt: der Teil mit dieser Note
    std::size_t anfang = kopf;
    double anfangMs = anschlagMs(kopf);
    std::vector<KettenGlied> glieder;
    for (int i = nachfolger[kopf]; i >= 0; i = nachfolger[static_cast<std::size_t>(i)])
    {
        const auto g = static_cast<std::size_t>(i);
        const double ms = anschlagMs(g);
        if (ms - anfangMs + gehalten(g) > kKetteMaxS * 1000.0)
        {
            if (note == anfang || std::any_of(glieder.begin(), glieder.end(), [&](const KettenGlied& k) { return k.note == note; })) break;
            anfang = g;
            anfangMs = ms;
            glieder.clear();
            continue;
        }
        glieder.push_back({g, static_cast<int>(std::lround(ms - anfangMs))});
    }

    // die Schichten, die der Kette nicht folgen, spielen jede Note fuer sich
    std::vector<TonAngabe> toene;
    if (auskunft.eigeneSchichten)
        if (TonAngabe eigen = allein(); eigen.dauerMs > 0)
        {
            eigen.teil = TonTeil::Eigen;
            toene.push_back(std::move(eigen));
        }
    if (note != anfang) return toene;

    // die Lunge (34m-10f-3): endet der Vorrat in einer Note, endet die Kette dort
    const auto lungeVon = [&](std::size_t i) {
        const std::size_t v = static_cast<std::size_t>(std::max(0, runde)) * muster.noten.size() + i;
        return v < lunge.size() ? lunge[v] : -1;
    };
    if (lungeVon(anfang) == 0) return toene;
    int ketteMs = glieder.empty() ? gehalten(anfang) : glieder.back().ms + gehalten(glieder.back().note);
    if (const int l = lungeVon(anfang); l > 0)
    {
        glieder.clear();
        ketteMs = l;
    }
    for (std::size_t k = 0; k < glieder.size(); ++k)
        if (const int l = lungeVon(glieder[k].note); l >= 0)
        {
            ketteMs = glieder[k].ms + l;
            glieder.resize(l > 0 ? k + 1 : k);
            break;
        }
    TonAngabe ton = tonMitKette(loop, muster, wiederholungen, runde, anfang, auskunft, harfenEnden, startTakt, grund, &lunge, glieder, ketteMs);
    if (auskunft.eigeneSchichten) ton.teil = TonTeil::Folgend;
    if (ton.dauerMs > 0) toene.push_back(std::move(ton));
    return toene;
}

namespace
{

/// `tonImClip` fuer eine Note oder den Kopf einer Kette (34m-10h-3): mit Gliedern dauert der Ton `ketteMs`, die Spuren laufen
/// darueber, und die Streuung der Intonation wechselt je Note.
TonAngabe tonMitKette(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                      const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden, int startTakt, std::uint32_t grund,
                      const std::vector<int>* lunge, const std::vector<KettenGlied>& glieder, int ketteMs)
{
    // 34m-10f-3 (LV1 a): ohne Vorrat stumm — der Ton entfaellt
    const std::size_t vorkommen = static_cast<std::size_t>(std::max(0, runde)) * muster.noten.size() + note;
    const int lungeMs = lunge != nullptr && vorkommen < lunge->size() ? (*lunge)[vorkommen] : -1;
    if (lungeMs == 0)
    {
        TonAngabe stumm;
        stumm.instrument = muster.instrument;
        stumm.hoehe = note < muster.noten.size() ? muster.noten[note].hoehe : 60;
        stumm.dauerMs = 0;
        return stumm;
    }
    TonAngabe ton = tonImClip(loop, muster, wiederholungen, runde, note, auskunft.stufeImNamen, startTakt);
    if (!glieder.empty() && ketteMs > 0)
    {
        ton.dauerMs = ketteMs;
        setzeSpuren(ton, loop, muster, wiederholungen, runde, note, startTakt);
        for (const KettenGlied& g : glieder)
        {
            const Note& n = muster.noten[g.note];
            TonWechsel w{g.ms, n.hoehe, (n.artikulationen & kSlide) != 0, (n.artikulationen & kGebunden) == kWeich};
            w.stufe = stufeDerNote(n, auskunft.stufeImNamen);
            w.growl = (n.artikulationen & kGrowl) != 0;
            ton.verlauf.push_back(w);
        }
    }
    else if (lungeMs > 0 && lungeMs < ton.dauerMs)
    {
        // der Vorrat ist leer: der Spieler setzt ab — die Spuren ueber die kuerzere Dauer
        ton.dauerMs = lungeMs;
        setzeSpuren(ton, loop, muster, wiederholungen, runde, note, startTakt);
    }
    ton.kernSpuren = schalterAmAnschlag(muster, note, auskunft.schalter);  // GS-5-1 (GS12 a)
    // 34m-10e (AT3-1 a): die Linien des Kerns mit ihrem Wert am Anschlag (ein Kern mit dauernder Anregung bekommt sie unten
    // ueber die Zeit); ohne Punkte keine Angabe — der Kern nimmt seine Vorgabe
    if (note < muster.noten.size() && !auskunft.linien.empty())
    {
        for (const LinienSpur& spur : muster.zeitspuren.linien)
        {
            const auto k = std::find_if(auskunft.linien.begin(), auskunft.linien.end(), [&](const KernLinieAngabe& l) { return l.name == spur.name; });
            if (spur.punkte.empty() || k == auskunft.linien.end()) continue;
            ton.kernSpuren.push_back({spur.name, std::clamp(kurveBei(spur.punkte, notenAnfang(muster.noten[note]), k->vorgabe), k->von, k->bis)});
        }
        ton.kernSpuren = richteKernSpuren(std::move(ton.kernSpuren));
    }
    // 34m-8 (BW1 a, BW2 a): Fall, Doit und Growl der Note, nur an einem Kern, der sie liest
    if (auskunft.geblasen && note < muster.noten.size()) ton.artikulationen |= muster.noten[note].artikulationen & kGeblasen;
    if (auskunft.geblasen && !glieder.empty())  // 34m-10h-3: Fall und Doit der letzten Note beenden die Kette
        ton.artikulationen |= muster.noten[glieder.back().note].artikulationen & (kFall | kDoit);
    // S304 (RG2 a): das obere Manual, nur an einem Instrument mit zweien
    if (note < muster.noten.size() && hatManuale(auskunft.schalter)) ton.artikulationen |= muster.noten[note].artikulationen & kOberesManual;
    // 34m-8 (BW5 a): ein Kern mit dauernder Anregung bekommt die Schalter-Spuren ueber die ganze Dauer des Tons
    if (auskunft.schalterUeberDieZeit && note < muster.noten.size() && loop.bpm > 0.0 && loop.schritteJeSchlag > 0)
    {
        const ZeitImClip zeit = loop.zeitImClip(startTakt);
        const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
        const double anschlag = runde * schritte + notenAnfang(muster.noten[note]);
        const double bis = zeit.schrittNach(anschlag, ton.dauerMs);
        for (const SchalterSpur& spur : muster.zeitspuren.schalter)
        {
            const auto k = std::find_if(auskunft.schalter.begin(), auskunft.schalter.end(), [&](const KernSchalter& s) { return s.name == spur.art; });
            if (spur.punkte.empty() || k == auskunft.schalter.end()) continue;
            SchalterVerlauf v{spur.art, stufenImTon(spur.punkte, *k, schritte, std::max(1, wiederholungen), anschlag, bis, zeit)};
            if (v.punkte.empty()) continue;
            std::erase_if(ton.kernSpuren, [&](const KernSpurWert& w) { return w.name == spur.art; });
            ton.schalterVerlauf.push_back(std::move(v));
        }
        // 34m-10e (AT3-1 a): die Linien des Kerns ueber die ganze Dauer, auf derselben Bahn wie die Schalter
        for (const LinienSpur& spur : muster.zeitspuren.linien)
        {
            const auto k = std::find_if(auskunft.linien.begin(), auskunft.linien.end(), [&](const KernLinieAngabe& l) { return l.name == spur.name; });
            if (spur.punkte.empty() || k == auskunft.linien.end()) continue;
            SchalterVerlauf v{spur.name, linieImTon(spur.punkte, *k, schritte, std::max(1, wiederholungen), anschlag, bis, zeit)};
            if (v.punkte.empty()) continue;
            std::erase_if(ton.kernSpuren, [&](const KernSpurWert& w) { return w.name == spur.name; });
            ton.schalterVerlauf.push_back(std::move(v));
        }
        std::sort(ton.schalterVerlauf.begin(), ton.schalterVerlauf.end(),
                  [](const SchalterVerlauf& a, const SchalterVerlauf& b) { return a.name < b.name; });
    }
    // S306 (HP7-3 a): steht das Pedal unter der klingenden Note dazwischen, traegt der Ton den Verlauf des Daempfers. Er wird dann
    // nur bis zum Loslassen der Taste gehalten — ausser neben Schichten ohne Daempfer, die das Pedal weiter ab der Schwelle haelt
    if (auskunft.daempfer)
        if (std::vector<SchalterPunkt> verlauf = daempferVerlauf(loop, muster, wiederholungen, runde, note, *auskunft.daempfer, startTakt); !verlauf.empty())
        {
            if (!auskunft.daempfer->andereSchichten && ton.dauerMs != verlauf.front().ms)
            {
                ton.dauerMs = verlauf.front().ms;
                setzeSpuren(ton, loop, muster, wiederholungen, runde, note, startTakt);
            }
            ton.schalterVerlauf.push_back({auskunft.daempfer->spur, std::move(verlauf)});
        }
    // 34m-10f-5 (ST1 a, ST1-1 a): *Spread* — ein fester Versatz dieses Vorkommens auf der Linie des Kerns (am Blech *lip*), zu
    // ihren Punkten dazu; ohne Punkte die Vorgabe der Linie plus Versatz als Wert am Anschlag
    if (muster.streuung && auskunft.streuung && auskunft.streuung->gesetz && *auskunft.streuung->gesetz && note < muster.noten.size())
    {
        const QString& name = auskunft.streuung->linie;
        const auto k = std::find_if(auskunft.linien.begin(), auskunft.linien.end(), [&](const KernLinieAngabe& l) { return l.name == name; });
        const auto centVon = [&](std::size_t n) {
            return k == auskunft.linien.end() ? 0.0 : intonationImClip((*auskunft.streuung->gesetz)(muster.noten[n].hoehe), grund, runde, n);
        };
        const double cent = centVon(note);
        if (!glieder.empty() && k != auskunft.linien.end())
        {
            // 34m-10h-3: je Note der Kette ihr Versatz, am Wechsel ein Sprung — ueber der Linie, wie sie laeuft
            std::vector<SchalterPunkt> grundlinie{{0, k->vorgabe}};
            if (const auto v = std::find_if(ton.schalterVerlauf.begin(), ton.schalterVerlauf.end(), [&](const SchalterVerlauf& x) { return x.name == name; });
                v != ton.schalterVerlauf.end())
            {
                grundlinie = v->punkte;
                ton.schalterVerlauf.erase(v);
            }
            else if (const auto f = std::find_if(ton.kernSpuren.begin(), ton.kernSpuren.end(), [&](const KernSpurWert& w) { return w.name == name; });
                     f != ton.kernSpuren.end())
            {
                grundlinie = {{0, f->wert}};
                ton.kernSpuren.erase(f);
            }
            const auto bei = [&](int ms) {  // zwischen den Punkten linear, an einem Sprung der Wert danach
                const auto b = std::upper_bound(grundlinie.begin(), grundlinie.end(), ms, [](int x, const SchalterPunkt& p) { return x < p.ms; });
                if (b == grundlinie.begin()) return grundlinie.front().wert;
                const SchalterPunkt& a = *std::prev(b);
                if (b == grundlinie.end() || a.ms == ms) return a.wert;
                return a.wert + (b->wert - a.wert) * (ms - a.ms) / static_cast<double>(b->ms - a.ms);
            };
            SchalterVerlauf neu{name, {}};
            std::size_t g = 0;
            double versatz = cent;
            const auto setze = [&](int ms, double wert) { neu.punkte.push_back({ms, std::clamp(wert + versatz, k->von, k->bis)}); };
            const auto wechsle = [&](int bis) {  // alle Wechsel vor `bis`
                for (; g < glieder.size() && glieder[g].ms < bis; ++g)
                {
                    setze(glieder[g].ms, bei(glieder[g].ms));
                    versatz = centVon(glieder[g].note);
                    setze(glieder[g].ms, bei(glieder[g].ms));
                }
            };
            if (grundlinie.front().ms > 0) grundlinie.insert(grundlinie.begin(), {0, grundlinie.front().wert});
            for (const SchalterPunkt& p : grundlinie)
            {
                wechsle(p.ms);
                setze(p.ms, p.wert);
            }
            wechsle(std::numeric_limits<int>::max());
            ton.schalterVerlauf.push_back(std::move(neu));
            std::sort(ton.schalterVerlauf.begin(), ton.schalterVerlauf.end(),
                      [](const SchalterVerlauf& a, const SchalterVerlauf& b) { return a.name < b.name; });
        }
        else if (cent != 0.0)
        {
            const auto rein = [&](double wert) { return std::clamp(wert + cent, k->von, k->bis); };
            const auto verlauf = std::find_if(ton.schalterVerlauf.begin(), ton.schalterVerlauf.end(),
                                              [&](const SchalterVerlauf& v) { return v.name == name; });
            const auto fest = std::find_if(ton.kernSpuren.begin(), ton.kernSpuren.end(), [&](const KernSpurWert& w) { return w.name == name; });
            if (verlauf != ton.schalterVerlauf.end())
                for (SchalterPunkt& p : verlauf->punkte) p.wert = rein(p.wert);
            else if (fest != ton.kernSpuren.end())
                fest->wert = rein(fest->wert);
            else
            {
                ton.kernSpuren.push_back({name, rein(k->vorgabe)});
                ton.kernSpuren = richteKernSpuren(std::move(ton.kernSpuren));
            }
        }
    }
    if (note < muster.noten.size()) ton.teilton = teiltonDerNote(muster.noten[note], auskunft);  // GS-5-4 (GS13 a)
    // GS-5-5 (GS14 a): *Let ring* an der Harfe — gehalten bis zum naechsten Zupf derselben Saite oder zum Wechsel ihres
    // Pedals, dort abgedaempft (wie der Saitenplan, S-W6 a); die Enden einmal je Clip (`harfenEndenImClip`)
    const std::size_t stelle = static_cast<std::size_t>(std::max(0, runde)) * muster.noten.size() + note;
    if (auskunft.harfe && loop.bpm > 0.0 && loop.schritteJeSchlag > 0 && note < muster.noten.size() && stelle < harfenEnden.size())
        if (const double bis = harfenEnden[stelle]; bis >= 0.0)
        {
            const ZeitImClip zeit = loop.zeitImClip(startTakt);
            const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
            const double anschlag = runde * schritte + notenAnfang(muster.noten[note]);
            ton.endeMs = std::max(1, static_cast<int>(std::lround(zeit.ms(anschlag, bis))));
            ton.dauerMs = std::max(ton.dauerMs, ton.endeMs);
            setzeSpuren(ton, loop, muster, wiederholungen, runde, note, startTakt);  // Pitch und Vibrato ueber die ganze Dauer
        }
    // 34m-10d-1 (SA1 a): ein Kern mit Zufall klingt je Vorkommen anders — die Saat aus Clip, Wiederholung und Note
    if (auskunft.zufallJeVorkommen) ton.saat = saatImClip(grund, runde, note);
    return ton;
}

/// SplitMix64, auf 32 Bit gefaltet (34m-10d-1)
std::uint32_t mische(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x ^= x >> 31;
    return static_cast<std::uint32_t>(x ^ (x >> 32));
}

}  // namespace

std::uint32_t saatGrund(int kennung, int startTakt)
{
    return mische((static_cast<std::uint64_t>(static_cast<std::uint32_t>(kennung)) << 32) | static_cast<std::uint32_t>(startTakt));
}

std::uint32_t saatGrundVon(const Kanal& kanal, const LoopClip& clip)
{
    return clip.saatImLoop.value_or(saatGrund(kanal.kennung, clip.startTakt));
}

std::uint32_t saatImClip(std::uint32_t grund, int runde, std::size_t note)
{
    const std::uint32_t s = mische((static_cast<std::uint64_t>(grund) << 32) ^
                                   (static_cast<std::uint64_t>(static_cast<std::uint32_t>(runde)) << 20) ^ static_cast<std::uint64_t>(note));
    return s != 0 ? s : 1u;
}

double intonationImClip(double sdCent, std::uint32_t grund, int runde, std::size_t note)
{
    if (!(sdCent > 0.0) || !std::isfinite(sdCent)) return 0.0;
    // eigene Folge neben der Saat des Kerns (Schwankung, Rauschen): derselbe Ort, ein anderes Salz
    const std::uint32_t s = saatImClip(grund, runde, note);
    const std::uint32_t a = mische((static_cast<std::uint64_t>(s) << 32) | 0x53505244u);  // "SPRD"
    const std::uint32_t b = mische((static_cast<std::uint64_t>(a) << 32) | 0x53505244u);
    // Box–Muller: u1 in (0, 1], u2 in [0, 1)
    const double u1 = (static_cast<double>(a) + 1.0) / 4294967296.0;
    const double u2 = static_cast<double>(b) / 4294967296.0;
    const double z = std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * std::numbers::pi * u2);
    // auf ein Zehntel Cent: der Name des Tons bleibt kurz, Rechnung und Name stimmen ueberein
    return std::round(sdCent * z * 10.0) / 10.0;
}

void setzeSpuren(TonAngabe& ton, const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                 int startTakt)
{
    ton.tonhoehe.clear();
    ton.vibrato.clear();
    if (note >= muster.noten.size() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return;
    const Note& n = muster.noten[note];
    const ZeitImClip zeit = loop.zeitImClip(startTakt);
    const double schritte = static_cast<double>(muster.takte) * loop.schritteJeTakt();
    const int mal = std::max(1, wiederholungen);
    const double anschlag = runde * schritte + notenAnfang(n);  // 31d-9 (N1 a): mit Versatz
    const double bis = zeit.schrittNach(anschlag, ton.dauerMs);
    ton.tonhoehe = kurveImTon(muster.zeitspuren.von(Steuerspur::Pitch), spurVorgabe(Steuerspur::Pitch), schritte, mal,
                              anschlag, bis, zeit, 100.0);
    if (std::all_of(ton.tonhoehe.begin(), ton.tonhoehe.end(), [](const TonPunkt& p) { return p.cent == 0; }))
        ton.tonhoehe.clear();
    // vor dem ersten Punkt `kVibratoDerSchicht` (−1 Cent): die Schicht setzt dort ihre Tiefe ein (SV1 a)
    ton.vibrato = kurveImTon(muster.zeitspuren.von(Steuerspur::Vibrato), spurVorgabe(Steuerspur::Vibrato), schritte, mal,
                             anschlag, bis, zeit, 1.0);
    if (std::all_of(ton.vibrato.begin(), ton.vibrato.end(), [](const TonPunkt& p) { return p.cent < 0; }))
        ton.vibrato.clear();
}

void setzeAusdruck(TonAngabe& ton, const Loop& loop, const Muster& muster, const LoopClip& clip, int runde, std::size_t note,
                   double versatzMs)
{
    ton.ausdruckMuster.clear();
    ton.ausdruckClip.clear();
    if (note >= muster.noten.size() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return;
    const ZeitImClip zeit = loop.zeitImClip(clip.startTakt);
    const int jeTakt = loop.schritteJeTakt();
    const double schritte = static_cast<double>(muster.takte) * jeTakt;
    const int mal = std::max(1, clip.wiederholungen);
    const double clipEnde = mal * schritte;
    const double anschlag = zeit.schrittNach(runde * schritte + notenAnfang(muster.noten[note]), versatzMs);  // 31d-9: mit Versatz
    // bis zum Ende des Clips, bei einem Ende des Tons bis dorthin (dahinter klingt er nicht)
    double bis = clipEnde;
    if (ton.endeMs > 0) bis = std::min(bis, zeit.schrittNach(anschlag, ton.endeMs));
    if (bis <= anschlag) bis = anschlag;
    const auto voll = [](const std::vector<PegelPunkt>& punkte) {
        return std::all_of(punkte.begin(), punkte.end(), [](const PegelPunkt& p) { return p.tausendstel == 1000; });
    };

    // die Spur des Musters, Durchlauf fuer Durchlauf wie Pitch und Vibrato
    for (const TonPunkt& p : kurveImTon(muster.zeitspuren.von(Steuerspur::Expression), spurVorgabe(Steuerspur::Expression),
                                        schritte, mal, anschlag, bis, zeit, 1000.0))
        ton.ausdruckMuster.push_back({p.ms, std::clamp(p.cent, 0, 1000)});
    if (voll(ton.ausdruckMuster)) ton.ausdruckMuster.clear();

    // die Kurve am Clip (SK8 a, in Takten ab dem Anfang des Clips); hinter dem Ende des Clips der
    // Wert dort — auch wenn die Kurve dahinter Punkte traegt (ein gekuerzter Clip)
    if (!clip.expression.empty())
    {
        const auto setze = [&](double x) {
            const double w = kurveBei(clip.expression, std::min(x, clipEnde) / jeTakt, 1.0);
            const PegelPunkt p{static_cast<int>(std::lround(zeit.ms(anschlag, x))),
                               std::clamp(static_cast<int>(std::lround(w * 1000.0)), 0, 1000)};
            if (ton.ausdruckClip.empty() || !(ton.ausdruckClip.back() == p)) ton.ausdruckClip.push_back(p);
        };
        setze(anschlag);
        for (const SpurPunkt& p : clip.expression)
            if (const double x = p.stelle * jeTakt; x > anschlag && x < bis) setze(x);
        setze(bis);
        if (voll(ton.ausdruckClip)) ton.ausdruckClip.clear();
    }
}

}  // namespace lumi::loop
