/**
 * @file Blech.cpp
 * @brief InstrumentModels, Klasse 7: der Ton eines Blechblasinstruments, Rechenfassung 2 (Herleitung im Kopf von
 *        `Blech.hpp`)
 */
#include "InstrumentModels/blech/Blech.hpp"

#include "InstrumentModels/gemeinsam/Schwankung.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::blech
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kAusblendenS = 0.005;
constexpr int kVorbereitetRate = 48000;
/// LR27 a: der Ausgang des modalen Resonators aus den Polen bis 6 kHz und einem FIR; RT2 a (Patrik S273): das FIR hat
/// eine feste Dauer, 1024 Takte bei 48 kHz (21,3 ms), und Bank und FIR werden bis 0,47 · Rate angepasst.
constexpr double kAusgangPoleBisHz = 6000.0;
constexpr double kAusgangFirTakteBei48k = 1024.0;
constexpr double kAusgangBisAnteilRate = 0.47;
/// RT3 e (Patrik S274): ueber dem letzten Pol der Eingangsimpedanz ein Hochpass mit der Ecke bei der Haelfte des letzten
/// Pols, dessen Realteil ueber dem Band im Mittel der genauen Re Z bis 20 kHz entspricht.
constexpr double kImpedanzRestBisHz = 20000.0;
constexpr double kImpedanzEckeAnteil = 0.5;
/// §2.2: Eingangsglied 512, Reflexion 2048, Abstrahlung 512 Takte.
constexpr std::size_t kGliedTakte = 512, kReflexionTakte = 2048, kAbstrahlungTakte = 512;

double lin(const Curve& k, int n) { return valueAtNote(k, n, Scale::Linear); }

/// ∫ 1/D dx ueber Abschnitte ab der Stelle `abM` (Kegel geschlossen, Zylinder als Sonderfall).
double integralEinsDurchD(const std::vector<Abschnitt>& abschnitte, double abM)
{
    double x = 0.0, summe = 0.0;
    for (const Abschnitt& a : abschnitte)
    {
        const double von = std::max(x, abM), bis = x + a.laengeM;
        if (bis > von)
        {
            const auto r = [&](double t) { return a.radiusEinM + (a.radiusAusM - a.radiusEinM) * (t - x) / a.laengeM; };
            const double r0 = r(von), r1 = r(bis), l = bis - von;
            summe += std::abs(r1 - r0) < 1e-15 ? l / (2.0 * r0) : l * std::log(r1 / r0) / (2.0 * (r1 - r0));
        }
        x += a.laengeM;
    }
    return summe;
}

/// Das Brassiness-Potential der festen Teile der Bohrung (vor und hinter dem Zylinder) — ueber alle Abschnitte, deshalb einmal je
/// Ton gerechnet: an einer laufenden Zusatzlaenge aendert sich nur der Zylinder (34m-10h-2, vorher je Takt).
struct FestesPotential
{
    double eingang = 0.0, rest = 0.0;
};
FestesPotential festesPotential(const BlechSpiel& s)
{
    return {integralEinsDurchD(s.bohrung.eingang.abschnitte, s.mundstueckM), integralEinsDurchD(s.bohrung.rest.abschnitte, 0.0)};
}
double betaMit(const BlechSpiel& s, const FestesPotential& fest, double zusatzM)
{
    if (s.resonator == Resonator::Modal || s.beta <= 0.0) return 0.0;
    const double zylinder = (s.bohrung.zylinderLaengeM + zusatzM) / (2.0 * s.bohrung.zylinderRadiusM);
    if (zylinder <= 0.0) return s.beta;
    const double ganz = fest.eingang + zylinder + fest.rest;
    return s.beta * ganz / zylinder;
}

Bohrung restMitDaempfer(const BlechSpiel& s, int index, bool handZu)
{
    Bohrung rest = s.bohrung.rest;
    if (index > 0)
    {
        const Daempfer& d = s.daempfer[static_cast<std::size_t>(index - 1)];
        rest.daempferHz = d.hz;
        rest.daempferQ = d.q;
        rest.daempferRest = handZu ? d.restZu : d.restFlaeche;
    }
    return rest;
}

double zusatzGanz(const BlechSpiel& s)
{
    if (s.zugMaxM > 0.0) return s.zugMaxM;
    double summe = 0.0;
    for (const double v : s.ventilM) summe += v;
    return summe;
}

/// Der Vokaltrakt in Reihe (zwei Resonanzen, Fletcher et al. 2006 II) als Moden der Impedanz.
std::vector<ImpedanzMode> vokalModen(const BlechSpiel& s, double vokal)
{
    (void)vokal;  // die Abbildung der Spur „Vokal“ ist offen (Vorgabe: unveraendert)
    return {{s.vokalHz1, s.vokalQ, s.vokalSpitzePa * s.vokalGewicht}, {s.vokalHz2, s.vokalQ, s.vokalSpitzePa * s.vokalGewicht}};
}

std::shared_ptr<const BlechVorbereitet> vorbereitetVon(const BlechSpiel& s)
{
    if (s.vorbereitet) return s.vorbereitet;
    BlechSpiel t = s;
    bereite(t);
    return t.vorbereitet;
}

/// Zwischen den Werten bei pp, mf, ff in der Expression linear (e auf 0 … 1).
double zwischenStaerken(double leise, double mitte, double laut, double expression)
{
    const double e = std::clamp(expression, 0.0, 1.0);
    return e < 0.5 ? leise + (mitte - leise) * e / 0.5 : mitte + (laut - mitte) * (e - 0.5) / 0.5;
}

/// Die Lippe je Note bei der Staerke `expression` aus den drei gestimmten Kurven (in e linear zwischen pp, mf, ff).
double lippeAn(const BlechSpiel& s, int note, double expression)
{
    return zwischenStaerken(lin(s.lippeJeNoteLeise, note), lin(s.lippeJeNote, note), lin(s.lippeJeNoteLaut, note), expression);
}

/// Der Blasdruck nach LR14 a aus der Schwelle und dem Ende der Taste (schon gelesen): Schwelle · pp · (ff/pp)^e, hoechstens
/// das Ende. 34m-8 (S272): die Kurven liest `wertAn` mit Steigungen ueber alle Punkte — je Frame zu teuer, deshalb liest
/// die laufende Expression sie je Note einmal und rechnet je Frame nur dies (Bit fuer Bit wie `blasdruck`).
double druckAusSchwelle(const BlechSpiel& s, double schwelle, bool mitEnde, double ende, double expression)
{
    const double e = std::clamp(expression, 0.0, 1.0);
    double p = schwelle * s.ppFaktor * std::pow(s.ffFaktor / s.ppFaktor, e);
    if (mitEnde) p = std::min(p, ende);
    return p;
}

double schwelleBei(const BlechSpiel& s, int n)
{
    return s.schwelleJeNote.points.empty() ? s.schwelleOhneStimmungPa : valueAtNote(s.schwelleJeNote, n, Scale::Logarithmic);
}

/// Halber Kosinus von 0 (bis `von`) nach 1 (ab `bis`); `bis` ≤ `von`: Sprung.
double uebergang(double t, double von, double bis)
{
    if (t >= bis) return 1.0;
    if (t <= von) return 0.0;
    return 0.5 - 0.5 * std::cos(kPi * (t - von) / (bis - von));
}

/// Von `a` nach `b` mit dem Gewicht w, logarithmisch (an einem Wert ≤ 0 linear).
double mischeLog(double a, double b, double w)
{
    if (w <= 0.0) return a;
    if (w >= 1.0) return b;
    return a > 0.0 && b > 0.0 ? a * std::pow(b / a, w) : a + (b - a) * w;
}

/// 34m-10h-1: was eine Kette aus mehr als einem Glied ueber die Zeit fuehrt — Staerke, Blasdruck und Rest je Glied, Zug und
/// Ventile ueber die Wechsel (Kopf von `Blech.hpp`). Aufrufe mit wachsender Zeit (`rueckeAuf`).
class Kettenlauf
{
public:
    Kettenlauf(const BlechSpiel& s, const BlechAnschlag& a, const BlechSteuerung& st) : m_spiel(s)
    {
        const bool druckFest = st.druckPa > 0.0;
        const bool je = a.jeGlied.size() == a.kette.size();
        const bool modal = s.resonator == Resonator::Modal;
        const bool mitWechsel = st.wechsel.size() == a.kette.size();
        m_mitEnde = !s.endeJeNote.points.empty();
        for (std::size_t k = 0; k < a.kette.size(); ++k)
        {
            const int n = std::clamp(a.kette[k].note, s.noteMin, s.noteMax);
            Stueck g;
            g.expression = je ? a.jeGlied[k].expression : a.expression;
            g.pegel = je ? a.jeGlied[k].pegel : a.pegel;
            g.verlauf = je ? &a.jeGlied[k].expressionVerlauf : &a.expressionVerlauf;
            g.pegelVerlauf = je ? &a.jeGlied[k].pegelVerlauf : &a.pegelVerlauf;
            g.laeuft = !druckFest && !g.verlauf->points.empty();
            g.druckPa = druckFest ? st.druckPa : blasdruck(s, n, g.expression);
            g.lippe = st.lippeJeNote[k];
            if (g.laeuft)
            {
                g.schwelle = schwelleBei(s, n);
                g.ende = m_mitEnde ? valueAtNote(s.endeJeNote, n, Scale::Logarithmic) : 0.0;
                const int nl = mitWechsel ? std::clamp(st.wechsel[k].lippeNote, s.noteMin, s.noteMax) : n;
                g.lippeDrei = {lin(s.lippeJeNoteLeise, nl), lin(s.lippeJeNote, nl), lin(s.lippeJeNoteLaut, nl)};
            }
            g.zusatz = st.zusatz[k];
            g.hz = a.kette[k].hz;
            if (k > 0)
            {
                const double ab = a.kette[k].abS;
                g.druckVon = ab - 0.5 * kDruckUebergangS;
                g.druckBis = ab + 0.5 * kDruckUebergangS;
                if (!modal && s.zugMaxM > 0.0)
                {
                    const double dauer = handZeitS(s, g.zusatz - m_stuecke.back().zusatz);
                    g.zugVon = std::max(a.kette[k - 1].abS, ab - 0.5 * dauer);
                    g.zugBis = g.zugVon + dauer;
                }
                else
                {
                    g.zugVon = ab;
                    g.zugBis = ab + (modal ? 0.0 : s.ventilZeitS);
                }
                g.ab = ab;
                if (mitWechsel && st.wechsel[k].gleitenS > 0.0)
                {
                    // 34m-10h-2 (BH3 a): alles gleitet gemeinsam und kommt am Beginn des Glieds an; die Ventile in der Mitte — am Ende
                    // reisst der Ton aufwaerts ab (58 → 62 pp), am Anfang wird die Mulde abwaerts tiefer (Protokoll S295)
                    g.gleiten = st.wechsel[k].gleitenS;
                    g.druckVon = ab - g.gleiten;
                    g.druckBis = ab;
                    const bool zug = s.zugMaxM > 0.0;
                    const double mitteV = ab - 0.5 * g.gleiten;
                    g.zugVon = zug ? g.druckVon : mitteV - 0.5 * s.ventilZeitS;
                    g.zugBis = zug ? ab : mitteV + 0.5 * s.ventilZeitS;
                }
                g.beginn = std::min(g.druckVon, g.zugVon);
                g.fertig = std::max({g.druckBis, g.zugBis, m_stuecke.back().fertig});
                if (mitWechsel && st.wechsel[k].stoss > 0.0)
                {
                    g.stoss = std::min(1.0, st.wechsel[k].stoss);
                    g.beginn = std::min(g.beginn, ab - 0.5 * s.stossBreiteS);
                    g.fertig = std::max(g.fertig, ab + 0.5 * s.stossBreiteS);
                }
            }
            m_stuecke.push_back(g);
        }
        for (std::size_t k = m_stuecke.size() - 1; k > 1; --k) m_stuecke[k - 1].beginn = std::min(m_stuecke[k - 1].beginn, m_stuecke[k].beginn);
    }

    /// Auf die Zeit t (s ab dem Beginn der Kette) vorruecken.
    void rueckeAuf(double t)
    {
        while (m_grund + 1 < m_stuecke.size() && m_stuecke[m_grund + 1].fertig <= t) ++m_grund;
    }
    [[nodiscard]] double expression(std::size_t k, std::int64_t n) const
    {
        const Stueck& g = m_stuecke[k];
        return g.laeuft ? std::clamp(laneValue(*g.verlauf, n, g.expression), 0.0, 1.0) : g.expression;
    }
    [[nodiscard]] double lippe(std::size_t k, double e) const
    {
        const Stueck& g = m_stuecke[k];
        return g.laeuft ? zwischenStaerken(g.lippeDrei[0], g.lippeDrei[1], g.lippeDrei[2], e) : g.lippe;
    }
    [[nodiscard]] double druck(double t, std::int64_t n) const
    {
        double p = ueberWechsel(t, [&](std::size_t k) {
            const Stueck& g = m_stuecke[k];
            return g.laeuft ? druckAusSchwelle(m_spiel, g.schwelle, m_mitEnde, g.ende, expression(k, n)) : g.druckPa;
        });
        // 34m-10h-2 (BH1 a): der Stoss der Zunge, eine Mulde im Blasdruck mit der Mitte am Wechsel
        for (std::size_t k = m_grund + 1; k < m_stuecke.size() && m_stuecke[k].beginn <= t; ++k)
            if (const Stueck& g = m_stuecke[k]; g.stoss > 0.0)
                if (const double x = (t - g.ab) / std::max(1e-4, m_spiel.stossBreiteS) + 0.5; x > 0.0 && x < 1.0)
                    p *= 1.0 - g.stoss * (0.5 - 0.5 * std::cos(2.0 * kPi * x));
        return p;
    }
    /// 34m-10h-2 (BH3 a): die Lippenfrequenz — die des Glieds `k` (`hz`), im Glissando auf das naechste geometrisch zu dessen
    [[nodiscard]] double lippenHz(std::size_t k, double t, std::int64_t n, double hz) const
    {
        if (k + 1 >= m_stuecke.size()) return hz;
        const Stueck& g = m_stuecke[k + 1];
        if (g.gleiten <= 0.0 || t <= g.ab - g.gleiten) return hz;
        return mischeLog(hz, g.hz * lippe(k + 1, expression(k + 1, n)), uebergang(t, g.ab - g.gleiten, g.ab));
    }
    [[nodiscard]] double pegel(double t, std::int64_t n) const
    {
        return ueberWechsel(t, [&](std::size_t k) {
            const Stueck& g = m_stuecke[k];
            return g.pegelVerlauf->points.empty() ? g.pegel : laneValue(*g.pegelVerlauf, n, g.pegel);
        });
    }
    [[nodiscard]] double zusatz(double t) const
    {
        double z = m_stuecke[m_grund].zusatz;
        for (std::size_t k = m_grund + 1; k < m_stuecke.size() && m_stuecke[k].beginn <= t; ++k)
        {
            const double w = uebergang(t, m_stuecke[k].zugVon, m_stuecke[k].zugBis);
            z = w >= 1.0 ? m_stuecke[k].zusatz : z + (m_stuecke[k].zusatz - z) * w;
        }
        return z;
    }

private:
    struct Stueck
    {
        double expression = 0.5, pegel = 1.0;
        const Lane* verlauf = nullptr;
        const Lane* pegelVerlauf = nullptr;
        bool laeuft = false;
        double druckPa = 0.0, schwelle = 0.0, ende = 0.0, lippe = 1.0, zusatz = 0.0;
        std::array<double, 3> lippeDrei{};
        /// der Wechsel auf dieses Glied (ab dem zweiten)
        double druckVon = 0.0, druckBis = 0.0, zugVon = 0.0, zugBis = 0.0;
        double ab = 0.0, hz = 0.0, gleiten = 0.0, stoss = 0.0;
        double beginn = 0.0;                                       ///< frueheste Wirkung dieses oder eines spaeteren Wechsels
        double fertig = -std::numeric_limits<double>::infinity();  ///< ab hier sind dieser und alle frueheren vorbei
    };

    template <typename F>
    double ueberWechsel(double t, const F& wert) const
    {
        double x = wert(m_grund);
        for (std::size_t k = m_grund + 1; k < m_stuecke.size() && m_stuecke[k].beginn <= t; ++k)
            if (const double w = uebergang(t, m_stuecke[k].druckVon, m_stuecke[k].druckBis); w > 0.0) x = mischeLog(x, wert(k), w);
        return x;
    }

    const BlechSpiel& m_spiel;
    bool m_mitEnde = false;
    std::vector<Stueck> m_stuecke;
    std::size_t m_grund = 0;
};

/// Der Ton mit vorgegebener Steuerung.
void simuliere(const BlechSpiel& s, const BlechAnschlag& a, const BlechSteuerung& st, std::vector<float>& mono, std::int64_t frames,
               BlechInnen* innen)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0 || a.kette.empty() || !spielbar(s, a.kette.front().note)) return;
    const double fs = a.rate;
    const double dt = 1.0 / fs;
    const Luft luft = s.luft();  // LF1 a: die Luft des Instruments
    const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(s, a.rate);  // S273: die Filter zur Rate des Tons
    const bool modal = s.resonator == Resonator::Modal;
    const double ganz = vb->zusatzGanzM;
    // --- das Rohr
    const int index = !modal && a.daempfer >= 0 && a.daempfer < static_cast<int>(s.daempfer.size()) ? a.daempfer + 1 : 0;
    const auto i = static_cast<std::size_t>(index);
    std::unique_ptr<Wellenschleife> schleife;
    std::unique_ptr<ModalKern> kern;
    std::unique_ptr<Rohrausgang> ausgang;
    double zusatzJetzt = st.zusatz.front();
    const FestesPotential potential = festesPotential(s);
    const auto setzeZusatz = [&](double z) {
        schleife->setzeZylinderLaenge(s.bohrung.zylinderLaengeM + z);
        if (ganz > 0.0) schleife->setzeMischung(std::clamp(z / ganz, 0.0, 1.0));
        schleife->setzeNichtlinear(betaMit(s, potential, z), s.schmetternEckHz);
    };
    const bool mitWah = !modal && index > 0 && !a.wah.empty() && s.daempfer[i - 1].restZu > 0.0 && i < vb->handZu.size() &&
                        !vb->handZu[i].reflexion.empty();
    if (modal)
    {
        kern = std::make_unique<ModalKern>(vb->impedanz);
        ausgang = std::make_unique<Rohrausgang>(vb->ausgang);
    }
    else
    {
        schleife = std::make_unique<Wellenschleife>(vb->glied, vb->zu[i], s.bohrung.zylinderLaengeM + zusatzJetzt, a.rate, luft);
        if (ganz > 0.0) schleife->setzeZweitSatz(vb->ganz[i]);
        if (mitWah) schleife->setzeHandSaetze(vb->handZu[i], ganz > 0.0 ? vb->handGanz[i] : vb->handZu[i]);
        setzeZusatz(zusatzJetzt);
    }
    const auto oeffnung = [&](double t) {
        if (t <= a.wah.front().first) return a.wah.front().second;
        for (std::size_t k = 1; k < a.wah.size(); ++k)
            if (t <= a.wah[k].first)
            {
                const auto& [t0, o0] = a.wah[k - 1];
                const auto& [t1, o1] = a.wah[k];
                return t1 > t0 ? o0 + (o1 - o0) * (t - t0) / (t1 - t0) : o1;
            }
        return a.wah.back().second;
    };
    // Vokaltrakt (T5 a): p_Mund = P − Z_V·U, normal null
    const bool mitVokal = s.vokalGewicht > 0.0;
    RohrKern vokal(vokalModen(s, a.vokal), fs);
    // Growl: Mundraum zwischen Stimmlippen und Lippe
    const double mundC = s.mundM3 / (luft.dichte * luft.schall * luft.schall);
    double pMund = 0.0;
    // LR16 a (neu): beim Loesen der Zunge steht die Lippe auf ihrer groessten Oeffnung im Dauerzustand, Geschwindigkeit null
    // 34m-10e (AT3 a): ohne Linie *Lippe* kein Schritt anders als vorher
    const bool mitLippe = a.lippeCent != 0.0 || !a.lippeVerlauf.points.empty();
    const double lippeAnfangFaktor =
        mitLippe ? std::exp2((a.lippeVerlauf.points.empty() ? a.lippeCent : laneValue(a.lippeVerlauf, 0, a.lippeCent)) / 1200.0) : 1.0;
    double y = st.lippeAnfang > 0.0 ? st.lippeAnfang * ruhespalt(s, a.kette.front().hz * st.lippeJeNote.front() * lippeAnfangFaktor) : 0.0;
    double v = 0.0;
    // 34m-10g (LB1-1 a): die zweite Schwingung der Lippe (nach innen); ohne Staerke kein Schritt anders als vorher
    const bool mitQuer = s.lippeQuerStaerke > 0.0;
    double y2 = 0.0, v2 = 0.0;
    // 34m-10g-2b: die Masse als Gesetz ueber der Lippenfrequenz; ohne Gesetz kein Schritt anders als vorher
    const bool mitMasseGesetz = s.lippeMasseBeiHz > 0.0 && s.lippeMasseExponent != 0.0;
    double lpMax = -1e300;
    double phaseVib = 0.0, phaseGrowl = 0.0;
    const auto halten = static_cast<std::int64_t>(std::llround(a.haltenS * fs));
    const double druckMax = st.druckPa > 0.0 ? st.druckPa : blasdruck(s, a.kette.front().note, a.expression);
    std::vector<double> summe(static_cast<std::size_t>(frames), 0.0);
    std::size_t aktiv = 0;
    const std::int64_t schwankungAb = std::min(frames, halten) * 4 / 5;
    double pkMin = 1e300, pkMax = -1e300;
    const bool kesselMerken = innen != nullptr && innen->kesselMerken;
    if (kesselMerken)
    {
        innen->kessel.assign(static_cast<std::size_t>(frames), 0.0);
        innen->fluss.assign(static_cast<std::size_t>(frames), 0.0);
        innen->spalt.assign(static_cast<std::size_t>(frames), 0.0);
    }
    const double laengeGanz = laenge(s.bohrung.eingang) + s.bohrung.zylinderLaengeM + laenge(s.bohrung.rest);
    // 34m-8: mit festem Blasdruck (Stimmer, Messung) folgt nichts der Expression
    // 34m-10h-1: eine Kette fuehrt Staerke, Druck, Zug und Ventile je Glied; ein einzelnes Glied rechnet wie vorher
    std::optional<Kettenlauf> kettenlauf;
    if (a.kette.size() > 1) kettenlauf.emplace(s, a, st);
    std::vector<double> kettenPegel(kettenlauf ? static_cast<std::size_t>(frames) : 0, 1.0);
    const bool expressionLaeuft = !kettenlauf && !a.expressionVerlauf.points.empty() && st.druckPa <= 0.0;
    // die Kurven je Note einmal gelesen (siehe `druckAusSchwelle`)
    const int noteDruck = std::clamp(a.kette.front().note, s.noteMin, s.noteMax);
    const double schwelleFest = expressionLaeuft ? schwelleBei(s, noteDruck) : 0.0;
    const bool mitEnde = !s.endeJeNote.points.empty();
    const double endeFest = expressionLaeuft && mitEnde ? valueAtNote(s.endeJeNote, noteDruck, Scale::Logarithmic) : 0.0;
    std::array<double, 3> lippeDrei{};
    if (expressionLaeuft)
        lippeDrei = {lin(s.lippeJeNoteLeise, noteDruck), lin(s.lippeJeNote, noteDruck), lin(s.lippeJeNoteLaut, noteDruck)};
    const bool growlIrgendwo = std::any_of(a.kette.begin(), a.kette.end(), [](const Glied& g) { return g.growl; });
    // 34m-10d-1 (SA1 a): Schwankung und Strahlrauschen nur mit einer Saat — ohne sie kein Schritt anders als vorher
    const bool zufall = a.saat != 0 && mitZufall(s);
    std::optional<Zufallsfolge> folge;
    std::optional<Schwankung> schwankung;
    std::optional<Strahlrauschen> strahl;
    if (zufall)
    {
        folge.emplace(a.saat);
        schwankung.emplace(*folge);
        if (s.strahlRauschenPp > 0.0 || s.strahlRauschenMf > 0.0 || s.strahlRauschenFf > 0.0)
            strahl.emplace(fs, s.strahlRauschenQ, s.strahlRauschenJeU);
    }
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        while (aktiv + 1 < a.kette.size() && t >= a.kette[aktiv + 1].abS) ++aktiv;
        const Glied& kn = a.kette[aktiv];
        // der Druck: Anstieg, Halten, Absetzen
        double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        if (n >= halten) env *= std::max(0.0, 1.0 - (t - a.haltenS) / std::max(1e-4, s.absetzenS));
        // 34m-8: laeuft die Expression, folgen Blasdruck (LR14 a) und Lippe (pp / mf / ff) ihr je Frame
        double lippe = st.lippeJeNote[aktiv];
        double druckJetzt = druckMax;
        double eJetzt = a.expression;
        if (kettenlauf)
        {
            kettenlauf->rueckeAuf(t);
            eJetzt = kettenlauf->expression(aktiv, n);
            druckJetzt = kettenlauf->druck(t, n);
            lippe = kettenlauf->lippe(aktiv, eJetzt);
            kettenPegel[static_cast<std::size_t>(n)] = kettenlauf->pegel(t, n);
        }
        else if (expressionLaeuft)
        {
            const double e = std::clamp(laneValue(a.expressionVerlauf, n, a.expression), 0.0, 1.0);
            eJetzt = e;
            druckJetzt = druckAusSchwelle(s, schwelleFest, mitEnde, endeFest, e);
            lippe = zwischenStaerken(lippeDrei[0], lippeDrei[1], lippeDrei[2], e);
        }
        double druck = druckJetzt * env;
        // 34m-10d-1 (AT1-1 a): die Schwankung an Blasdruck und Lippe, Staerke und Ecke ueber der Expression wie die Lippe
        double lippeSchwankung = 1.0;
        if (zufall)
        {
            schwankung->schritt(*folge, dt, zwischenStaerken(s.streuEckPp, s.streuEckMf, s.streuEckFf, eJetzt));
            druck *= 1.0 + zwischenStaerken(s.druckStreuPp, s.druckStreuMf, s.druckStreuFf, eJetzt) * schwankung->erster();
            lippeSchwankung = 1.0 + zwischenStaerken(s.lippeStreuPp, s.lippeStreuMf, s.lippeStreuFf, eJetzt) * schwankung->zweiter();
        }
        // die Lippe: Note, Bend, Vibrato, Fall/Doit
        const double pitchJetzt = a.pitchVerlauf.points.empty() ? a.pitchCent : laneValue(a.pitchVerlauf, n, a.pitchCent);
        const double vibratoJetzt = a.vibratoVerlauf.points.empty() ? a.vibratoCent : laneValue(a.vibratoVerlauf, n, a.vibratoCent);
        double cent = pitchJetzt;
        phaseVib += 2.0 * kPi * a.vibratoHz * dt;
        cent += vibratoJetzt * std::sin(phaseVib);
        const double rest0 = a.haltenS - s.endeLaengeS;
        if (a.ende != Endart::Normal && t > rest0)
        {
            const double anteil = std::min(1.0, (t - rest0) / std::max(1e-3, s.endeLaengeS));
            cent += (a.ende == Endart::Fall ? -1.0 : 1.0) * 100.0 * s.endeTiefe * anteil * anteil;
        }
        // 34m-10e (AT3 a): die Linie *Lippe* stellt nur die Lippe, nicht den Zug (oben)
        if (mitLippe) cent += a.lippeVerlauf.points.empty() ? a.lippeCent : laneValue(a.lippeVerlauf, n, a.lippeCent);
        double fL = (kettenlauf ? kettenlauf->lippenHz(aktiv, t, n, kn.hz * lippe) : kn.hz * lippe) * std::exp2(cent / 1200.0);
        if (zufall) fL *= lippeSchwankung;
        const double wL = 2.0 * kPi * fL;
        // der Zug: auf der Laenge der Note (in einer Kette mit der Zeit der Hand), mit dem Bend (eine Zugbewegung, hoechstens
        // mit `zugBewegungS`); Ventile in einer Kette mit `ventilZeitS`
        if (!modal)
        {
            const double zusatzNote = kettenlauf ? kettenlauf->zusatz(t) : st.zusatz[aktiv];
            if (s.zugMaxM > 0.0)
            {
                const double l = laengeGanz + zusatzNote;
                const double ziel = zusatzNote + l * (std::exp2(-pitchJetzt / 1200.0) - 1.0);
                const double schritt = s.zugMaxM / std::max(1e-3, s.zugBewegungS) * dt;
                const double vorher = zusatzJetzt;
                zusatzJetzt = std::clamp(zusatzJetzt + std::clamp(ziel - zusatzJetzt, -schritt, schritt), 0.0, s.zugMaxM);
                if (zusatzJetzt != vorher) setzeZusatz(zusatzJetzt);
            }
            else if (zusatzNote != zusatzJetzt)
            {
                zusatzJetzt = zusatzNote;
                setzeZusatz(zusatzJetzt);
            }
            if (mitWah) schleife->setzeHand(1.0 - std::clamp(oeffnung(t), 0.0, 1.0));
        }
        const double vorherRohr = modal ? kern->vorher() : schleife->vorher();
        const double durchRohr = modal ? kern->durchgriff() : schleife->durchgriff();
        // der Mund: ohne Growl der Druck der Lunge, mit Growl der Raum hinter dem zweiten Ventil
        double quelle = druck;
        if (kn.growl)
        {
            phaseGrowl += 2.0 * kPi * kn.hz * std::exp2(s.growlIntervall / 12.0) * dt;
            const double offen = s.growlFlaecheM2 * 0.5 * (1.0 + std::sin(phaseGrowl));
            const double dpg = druck - pMund;
            const double ug = offen * std::sqrt(2.0 * std::abs(dpg) / luft.dichte) * (dpg >= 0.0 ? 1.0 : -1.0);
            quelle = pMund;
            pMund += dt * ug / mundC;
        }
        else if (growlIrgendwo)
            pMund = druck;  // BW2 a: setzt der Growl an einer spaeteren Note ein, beginnt der Mundraum beim Blasdruck
        // Lippe offen, Fluss nach Bernoulli, im selben Takt mit dem Rohr (und dem Vokaltrakt) geloest:
        // U = k·sgn(X − D·U)·√|X − D·U|
        const double h = std::max(0.0, mitQuer ? ruhespalt(s, fL) + y + y2 : ruhespalt(s, fL) + y);
        double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        // AT2-3 a: die Turbulenz des Strahls im Kessel als Drucksprung ε · ½ρU² · ξ (U ueber 10 ms geglaettet: die Wirbel
        // laufen nach dem Schliessen nach), als Fluss Δp / d neben dem Fluss am Spalt in die Bohrung (Messbericht S279 §3f)
        double uRausch = 0.0;
        if (strahl && durchRohr > 0.0)
        {
            const double ug = strahl->geglaettet();
            const double eps = zwischenStaerken(s.strahlRauschenPp, s.strahlRauschenMf, s.strahlRauschenFf, eJetzt);
            uRausch = eps * 0.5 * luft.dichte * ug * ug * strahl->schritt(*folge) / durchRohr;
        }
        double x = quelle - vorherRohr;
        double d = durchRohr;
        if (mitVokal)
        {
            x -= vokal.vorher();
            d += vokal.durchgriff();
        }
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        if (strahl && h > 1e-7 && u > 0.0) strahl->geschwindigkeit(u / (s.lippeBreiteM * h));  // die Strahlgeschwindigkeit
        const double dp = x - d * u;  // Druck ueber der Lippe
        const double pLippe = vorherRohr + durchRohr * u;
        if (mitVokal) vokal.nachher(u);
        if (kn.growl) pMund -= dt * u / mundC;
        // die Lippe nach aussen schlagend
        const double mu = mitMasseGesetz ? lippenMasse(s, fL) : s.lippeMasseJeFlaeche;
        v += dt * (dp / mu - wL / s.lippeGuete * v - wL * wL * y);
        y += dt * v;
        if (mitQuer)
        {
            const double w2 = wL * s.lippeQuerVerhaeltnis;
            // 34m-10g-2e (LQ1 a): a2 als Gesetz ueber der Lippenfrequenz; ohne Gesetz kein Schritt anders
            const double a2 = s.lippeQuerBeiHz > 0.0 ? querStaerke(s, fL) : s.lippeQuerStaerke;
            v2 += dt * (-a2 * dp / mu - w2 / s.lippeQuerGuete * v2 - w2 * w2 * y2);
            y2 += dt * v2;
        }
        double abgestrahlt = 0.0;
        if (modal)
        {
            kern->nachher(u + uRausch);
            abgestrahlt = ausgang->schritt(u + uRausch);
        }
        else
            abgestrahlt = schleife->nachher(u + uRausch);
        if (kesselMerken)
        {
            innen->kessel[static_cast<std::size_t>(n)] = pLippe;
            innen->fluss[static_cast<std::size_t>(n)] = u;
            innen->spalt[static_cast<std::size_t>(n)] = h;
        }
        if (n >= schwankungAb && n < halten)
        {
            pkMin = std::min(pkMin, pLippe);
            pkMax = std::max(pkMax, pLippe);
            lpMax = std::max(lpMax, mitQuer ? y + y2 : y);
        }
        summe[static_cast<std::size_t>(n)] = a.kesselAusgeben ? pLippe : abgestrahlt;
    }
    if (innen != nullptr)
    {
        innen->summe = summe;
        innen->kesselMin = pkMin;
        innen->kesselMax = pkMax;
        innen->lippeMax = lpMax;
        innen->druckMax = druckMax;
    }
    const auto blende = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kAusblendenS * fs)));
    for (std::int64_t k = 0; k < frames; ++k)
    {
        // BD3 a: 1 ausser unter der Dynamik; SB1-1 a: ueber die Zeit, wenn ein laufender Schub den Rest aendert
        // 34m-10h-1: in einer Kette je Glied, ueber den Wechsel wie der Blasdruck
        const double pegel = kettenlauf                           ? kettenPegel[static_cast<std::size_t>(k)]
                             : a.pegelVerlauf.points.empty() ? a.pegel
                                                             : laneValue(a.pegelVerlauf, k, a.pegel);
        double wert = summe[static_cast<std::size_t>(k)] / s.ausgangBezug * pegel;
        const std::int64_t rest1 = frames - 1 - k;
        if (rest1 < blende) wert *= static_cast<double>(rest1) / static_cast<double>(blende);
        mono[static_cast<std::size_t>(k)] = static_cast<float>(wert);
    }
}

}  // namespace

double oeffnungAn(const BlechSpiel& s, int note, double expression)
{
    // LR16 a (neu): wie `lippeAn` zwischen pp, mf, ff; 0 (Lippe in Ruhe), solange die drei Kurven nicht gestimmt sind
    if (s.oeffnungJeNote.points.empty() || s.oeffnungJeNoteLeise.points.empty() || s.oeffnungJeNoteLaut.points.empty()) return 0.0;
    const double leise = lin(s.oeffnungJeNoteLeise, note), mitte = lin(s.oeffnungJeNote, note), laut = lin(s.oeffnungJeNoteLaut, note);
    const double e = std::clamp(expression, 0.0, 1.0);
    return std::max(0.0, e < 0.5 ? leise + (mitte - leise) * e / 0.5 : mitte + (laut - mitte) * (e - 0.5) / 0.5);
}

bool mitZufall(const BlechSpiel& s)
{
    return s.lippeStreuPp > 0.0 || s.lippeStreuMf > 0.0 || s.lippeStreuFf > 0.0 || s.druckStreuPp > 0.0 || s.druckStreuMf > 0.0 ||
           s.druckStreuFf > 0.0 || s.strahlRauschenPp > 0.0 || s.strahlRauschenMf > 0.0 || s.strahlRauschenFf > 0.0;
}

namespace
{

/// 34m-10f-1: ln Q bei ln f aus den Punkten einer Staerke (siehe `flussBeiHz`); NaN ohne Punkt.
double lnFlussJeStaerke(const std::vector<FlussPunkt>& punkte, double FlussPunkt::* q, double lnF)
{
    std::vector<std::pair<double, double>> p;  // (ln f, ln Q), aufsteigend
    for (const FlussPunkt& x : punkte)
        if (x.hz > 0.0 && x.*q > 0.0) p.emplace_back(std::log(x.hz), std::log(x.*q));
    if (p.empty()) return std::numeric_limits<double>::quiet_NaN();
    std::sort(p.begin(), p.end());
    if (p.size() == 1) return p.front().second;
    if (lnF >= p.front().first && lnF <= p.back().first)
    {
        for (std::size_t i = 1; i < p.size(); ++i)
            if (lnF <= p[i].first)
            {
                const double dx = p[i].first - p[i - 1].first;
                if (dx <= 0.0) return p[i].second;
                return p[i - 1].second + (p[i].second - p[i - 1].second) * (lnF - p[i - 1].first) / dx;
            }
        return p.back().second;
    }
    // ausserhalb: vom naechsten Punkt aus mit der Neigung der Ausgleichsgeraden ueber alle Punkte
    double mx = 0.0, my = 0.0;
    for (const auto& [x, y] : p) mx += x, my += y;
    mx /= static_cast<double>(p.size());
    my /= static_cast<double>(p.size());
    double sxy = 0.0, sxx = 0.0;
    for (const auto& [x, y] : p) sxy += (x - mx) * (y - my), sxx += (x - mx) * (x - mx);
    const double neigung = sxx > 0.0 ? sxy / sxx : 0.0;
    const auto& rand = lnF < p.front().first ? p.front() : p.back();
    return rand.second + neigung * (lnF - rand.first);
}

}  // namespace

bool mitFluss(const BlechSpiel& s)
{
    const auto hat = [&](double FlussPunkt::* q) {
        return std::any_of(s.fluss.begin(), s.fluss.end(), [&](const FlussPunkt& x) { return x.hz > 0.0 && x.*q > 0.0; });
    };
    return hat(&FlussPunkt::pp) && hat(&FlussPunkt::mf) && hat(&FlussPunkt::ff);
}

double flussBeiHz(const BlechSpiel& s, double hz, double staerke)
{
    if (!mitFluss(s) || hz <= 0.0) return 0.0;
    const double lnF = std::log(hz);
    const double pp = lnFlussJeStaerke(s.fluss, &FlussPunkt::pp, lnF);
    const double mf = lnFlussJeStaerke(s.fluss, &FlussPunkt::mf, lnF);
    const double ff = lnFlussJeStaerke(s.fluss, &FlussPunkt::ff, lnF);
    return std::exp(zwischenStaerken(pp, mf, ff, staerke));
}

double flussLs(const BlechSpiel& s, int note, double staerke)
{
    if (!spielbar(s, note)) return 0.0;
    return flussBeiHz(s, zieltonHz(s, note), staerke);
}

namespace
{
/// SB1-1 a (S284), XB1 a (S296): die Stufe mit dem Faktor der Spuren — Stufe + 40 · lg Faktor, hoechstens 0 dB (ff)
double schubStufe(double stufeDb, double faktor)
{
    return std::min(0.0, stufeDb + 40.0 * std::log10(std::clamp(faktor, 1e-4, kAtemFaktorMax)));
}
}  // namespace

double pegelDbBei(const BlechSpiel& s, int note, double stufeDb, double faktor)
{
    const int n = std::clamp(note, s.noteMin, s.noteMax);
    const double f = std::clamp(faktor, 0.0, 1.0);
    const bool gestimmt = static_cast<int>(s.staerkeJeStufe.size()) == dynamik::kStufen &&
                          std::none_of(s.staerkeJeStufe.begin(), s.staerkeJeStufe.end(), [](const Curve& k) { return k.points.empty(); });
    // SB1-1 a (S284), XB1 a (S296): der Faktor wirkt auf der Stufe
    if (faktor > 1.0 || (gestimmt && f != 1.0)) return pegelDbBei(s, n, schubStufe(stufeDb, faktor), 1.0);
    if (!gestimmt) return stufeDb + 40.0 * std::log10(std::max(f, 1e-6));
    const dynamik::AnStufe an = stufeBei(s, n, stufeDb);
    const double e = an.staerke * f;
    // die Stuetzstellen (Staerke, dB) wie `dynamik::anStufe`: (1, 0), je Stufe ueber der Dynamik, zuletzt (0, −Dynamik)
    const bool mitDynamik = !s.dynamikDb.points.empty();
    const double dyn = mitDynamik ? std::max(0.0, valueAtNote(s.dynamikDb, n, Scale::Linear)) : 0.0;
    std::vector<std::pair<double, double>> punkte{{1.0, 0.0}};
    for (int k = 0; k < dynamik::kStufen; ++k)
    {
        const double db = dynamik::stufeDb(k);
        if (mitDynamik && db <= -dyn) break;
        punkte.emplace_back(std::clamp(valueAtNote(s.staerkeJeStufe[static_cast<std::size_t>(k)], n, Scale::Linear), 0.0, 1.0), db);
    }
    if (mitDynamik && -dyn < punkte.back().second) punkte.emplace_back(0.0, -dyn);
    double db = punkte.back().second;
    for (std::size_t i = 1; i < punkte.size(); ++i)
        if (e >= punkte[i].first)
        {
            const auto& [eA, dbA] = punkte[i - 1];
            const auto& [eB, dbB] = punkte[i];
            db = eA > eB ? dbB + (e - eB) / (eA - eB) * (dbA - dbB) : dbB;
            break;
        }
    // unter der Dynamik der Rest als Pegel (BD3 a)
    return db + 20.0 * std::log10(std::max(an.pegel, 1e-12));
}

double flussStaerkeBeiPegel(const BlechSpiel& s, int note, double pegelDb)
{
    if (s.dynamikTafel.empty()) return -1.0;
    // die Tafel an der Taste: linear zwischen zwei Tasten, ausserhalb die naechste
    std::vector<DynamikPunkt> t = s.dynamikTafel;
    std::sort(t.begin(), t.end(), [](const DynamikPunkt& a, const DynamikPunkt& b) { return a.note < b.note; });
    DynamikPunkt d = t.front();
    if (note >= t.back().note)
        d = t.back();
    else if (note > t.front().note)
        for (std::size_t i = 1; i < t.size(); ++i)
            if (note <= t[i].note)
            {
                const double w = static_cast<double>(note - t[i - 1].note) / (t[i].note - t[i - 1].note);
                d = DynamikPunkt{note, t[i - 1].pp + w * (t[i].pp - t[i - 1].pp), t[i - 1].mf + w * (t[i].mf - t[i - 1].mf),
                                 t[i - 1].ff + w * (t[i].ff - t[i - 1].ff)};
                break;
            }
    if (pegelDb <= d.pp) return 0.0;
    if (pegelDb <= d.mf) return d.mf > d.pp ? 0.5 * (pegelDb - d.pp) / (d.mf - d.pp) : 0.5;
    if (pegelDb >= d.ff) return 1.0;
    return d.ff > d.mf ? 0.5 + 0.5 * (pegelDb - d.mf) / (d.ff - d.mf) : 1.0;
}

int teiltonAn(const BlechSpiel& s, int note)
{
    if (!spielbar(s, note)) return 0;
    for (const Taste& t : s.tasten)
        if (t.note == note && t.naturton > 0) return t.naturton;
    if (s.rohrGrundHz <= 0.0) return 0;
    const double zusatz = s.zugJeNote.points.empty() ? 0.0 : std::max(0.0, lin(s.zugJeNote, note));
    const double f = 1.0 / (1.0 / s.rohrGrundHz + 2.0 * zusatz / s.luft().schall);
    return std::max(1, static_cast<int>(std::lround(zieltonHz(s, note) / f)));
}

double streuungCent(const BlechSpiel& s, int note)
{
    if (s.streuung.empty()) return 0.0;
    const int n = teiltonAn(s, note);
    if (n <= 0) return 0.0;
    std::vector<StreuPunkt> t = s.streuung;
    std::sort(t.begin(), t.end(), [](const StreuPunkt& a, const StreuPunkt& b) { return a.teilton < b.teilton; });
    if (n <= t.front().teilton) return t.front().cent;
    if (n >= t.back().teilton) return t.back().cent;
    for (std::size_t i = 1; i < t.size(); ++i)
        if (n <= t[i].teilton)
        {
            if (t[i].teilton == t[i - 1].teilton) return t[i].cent;
            const double w = static_cast<double>(n - t[i - 1].teilton) / (t[i].teilton - t[i - 1].teilton);
            return t[i - 1].cent + w * (t[i].cent - t[i - 1].cent);
        }
    return t.back().cent;
}

double streuungAufLippe(const BlechSpiel& s, int note)
{
    const double sd = streuungCent(s, note);
    if (sd <= 0.0) return 0.0;
    const double anteil = s.lippenAnteilJeNote.points.empty() ? 1.0 : std::abs(lin(s.lippenAnteilJeNote, note));
    return anteil * kStreuungLippeMaxCent > sd ? sd / anteil : kStreuungLippeMaxCent;
}

bool spielbar(const BlechSpiel& s, int note)
{
    if (s.tasten.empty()) return note >= s.noteMin && note <= s.noteMax;
    return std::any_of(s.tasten.begin(), s.tasten.end(), [&](const Taste& t) { return t.note == note; });
}

double zieltonHz(const BlechSpiel& s, int note)
{
    for (const Taste& t : s.tasten)
        if (t.note == note && t.naturton > 0) return t.naturton * s.naturGrundHz;
    return 440.0 * std::exp2((note - 69) / 12.0);
}

double ruhespalt(const BlechSpiel& s, double lippeHz)
{
    if (s.lippeSpaltBeiHz <= 0.0 || lippeHz <= 0.0) return s.lippeSpaltM;
    if (s.lippeSpaltExponent == -1.0) return s.lippeSpaltM * s.lippeSpaltBeiHz / lippeHz;
    return s.lippeSpaltM * std::pow(lippeHz / s.lippeSpaltBeiHz, s.lippeSpaltExponent);
}

double lippenMasse(const BlechSpiel& s, double lippeHz)
{
    if (s.lippeMasseBeiHz <= 0.0 || s.lippeMasseExponent == 0.0 || lippeHz <= 0.0) return s.lippeMasseJeFlaeche;
    return s.lippeMasseJeFlaeche * std::pow(lippeHz / s.lippeMasseBeiHz, s.lippeMasseExponent);
}

double querGesetz(double staerke, double beiHz, double exponent, double hoechstens, double rundung, double lippeHz)
{
    const double x = staerke * std::pow(lippeHz / beiHz, exponent);
    if (rundung <= 0.0) return std::min(hoechstens, x);
    if (x <= 0.0 || hoechstens <= 0.0) return 0.0;
    return hoechstens * std::pow(1.0 + std::pow(hoechstens / x, rundung), -1.0 / rundung);
}

double querStaerke(const BlechSpiel& s, double lippeHz)
{
    if (s.lippeQuerBeiHz <= 0.0 || lippeHz <= 0.0) return s.lippeQuerStaerke;
    return querGesetz(s.lippeQuerStaerke, s.lippeQuerBeiHz, s.lippeQuerExponent, s.lippeQuerHoechstens, s.lippeQuerRundung, lippeHz);
}

double betaWirksam(const BlechSpiel& s, double zusatzM)
{
    return betaMit(s, festesPotential(s), zusatzM);
}

double blasdruck(const BlechSpiel& s, int note, double expression)
{
    const int n = std::clamp(note, s.noteMin, s.noteMax);
    const bool mitEnde = !s.endeJeNote.points.empty();
    return druckAusSchwelle(s, schwelleBei(s, n), mitEnde, mitEnde ? valueAtNote(s.endeJeNote, n, Scale::Logarithmic) : 0.0, expression);
}

dynamik::AnStufe stufeBei(const BlechSpiel& s, int note, double stufeDb)
{
    return dynamik::anStufe(s.staerkeJeStufe, s.dynamikDb, std::clamp(note, s.noteMin, s.noteMax), stufeDb);
}

dynamik::AnStufe stufeMitFaktor(const BlechSpiel& s, int note, double stufeDb, double faktor)
{
    // XB1 a (S296): auch unter 1 auf der Stufe in dB (bis S295 dort die Staerke mal dem Faktor, AT3-2 a)
    return dynamik::anStufeMitFaktor(s.staerkeJeStufe, s.dynamikDb, std::clamp(note, s.noteMin, s.noteMax), stufeDb,
                                     std::clamp(faktor, 0.0, kAtemFaktorMax));
}

Bohrung ganzeBohrung(const BlechSpiel& s, double zusatzM) { return core_models::ganzeBohrung(s.bohrung, zusatzM); }

double handZeitS(const BlechSpiel& s, double aenderungM)
{
    return 2.0 * std::sqrt(0.5 * std::abs(aenderungM) / std::max(1e-3, s.handBeschleunigung));
}

namespace
{

/// 34m-10h-2: aus der Bindung je Glied Stoss und Glissando; ein *Slide* am Zug setzt Lage und Lippe des Glieds (Kopf von
/// `Blech.hpp`).
void bindeGlieder(const BlechSpiel& s, const BlechAnschlag& a, BlechSteuerung& st)
{
    const bool zug = s.resonator == Resonator::Schleife && s.zugMaxM > 0.0;
    const double laengeGanz = laenge(s.bohrung.eingang) + s.bohrung.zylinderLaengeM + laenge(s.bohrung.rest);
    const bool je = a.jeGlied.size() == a.kette.size();
    st.wechsel.assign(a.kette.size(), Gliedwechsel{});
    st.wechsel.front().lippeNote = a.kette.front().note;
    int teilton = teiltonAn(s, a.kette.front().note);  // auf dem das laufende Glied klingt
    for (std::size_t k = 1; k < a.kette.size(); ++k)
    {
        const Glied &g = a.kette[k], &vor = a.kette[k - 1];
        Gliedwechsel& w = st.wechsel[k];
        w.lippeNote = g.note;
        const int gestimmt = teiltonAn(s, g.note);
        const double halbtoene = std::abs(12.0 * std::log2(g.hz / vor.hz));
        bool gleitet = g.bindung == Slur::Slide && halbtoene > 0.0;
        bool ausweichlage = false;
        if (gleitet && zug && gestimmt != teilton)
        {
            const double z = st.zusatz[k - 1] + (laengeGanz + st.zusatz[k - 1]) * (vor.hz / g.hz - 1.0);
            ausweichlage = gleitet = z >= 0.0 && z <= s.zugMaxM;
            if (ausweichlage)
            {
                st.zusatz[k] = z;
                w.lippeNote = st.wechsel[k - 1].lippeNote;
                st.lippeJeNote[k] = lippeAn(s, std::clamp(w.lippeNote, s.noteMin, s.noteMax), je ? a.jeGlied[k].expression : a.expression);
            }
        }
        if (!ausweichlage) teilton = gestimmt;
        const double weg = st.zusatz[k] - st.zusatz[k - 1];
        if (gleitet)
            w.gleitenS = std::min(g.abS - vor.abS, std::max(s.glissandoS * halbtoene, zug ? handZeitS(s, weg) : 0.0));
        else
        {
            const bool laeuft = zug && std::abs(1200.0 * std::log2((laengeGanz + st.zusatz[k]) / (laengeGanz + st.zusatz[k - 1]))) > kZugLaeuftCent;
            w.stoss = std::max(g.bindung == Slur::Soft ? s.stossTiefe : 0.0, laeuft ? s.legatoStossTiefe : 0.0);
        }
    }
}

}  // namespace

BlechSteuerung steuerungAus(const BlechSpiel& s, const BlechAnschlag& a)
{
    BlechSteuerung st;
    const bool je = a.jeGlied.size() == a.kette.size();  // 34m-10h-1: jedes Glied mit seiner Staerke
    for (std::size_t i = 0; i < a.kette.size(); ++i)
    {
        const int n = std::clamp(a.kette[i].note, s.noteMin, s.noteMax);
        st.lippeJeNote.push_back(lippeAn(s, n, je ? a.jeGlied[i].expression : a.expression));
        st.zusatz.push_back(std::clamp(lin(s.zugJeNote, n), 0.0, std::max(s.zugMaxM, 10.0)));
    }
    if (a.kette.size() > 1) bindeGlieder(s, a, st);
    if (!a.kette.empty()) st.lippeAnfang = oeffnungAn(s, std::clamp(a.kette.front().note, s.noteMin, s.noteMax), a.expression);
    return st;
}

void rechneBlechTon(const BlechSpiel& s, const BlechAnschlag& a, std::vector<float>& mono, std::int64_t frames, BlechInnen* innen)
{
    simuliere(s, a, steuerungAus(s, a), mono, frames, innen);
}

void rechneBlechTonGesteuert(const BlechSpiel& s, const BlechAnschlag& a, const BlechSteuerung& st, std::vector<float>& mono,
                             std::int64_t frames, BlechInnen* innen)
{
    if (st.lippeJeNote.size() < a.kette.size() || st.zusatz.size() < a.kette.size())
    {
        mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
        return;
    }
    simuliere(s, a, st, mono, frames, innen);
}

std::vector<double> registerSpitzen(const BlechSpiel& s, double zusatzM, double bisHz)
{
    const Luft luft = s.luft();
    const Bohrung b = ganzeBohrung(s, zusatzM);
    const auto betrag = [&](double hz) { return std::abs(eingangsImpedanz(b, hz, luft)); };
    std::vector<double> spitzen;
    const double schritt = 0.5;
    double y0 = betrag(schritt), y1 = betrag(2 * schritt);
    for (double f = 3 * schritt; f <= bisHz; f += schritt)
    {
        const double y2 = betrag(f);
        if (y1 > y0 && y1 >= y2)
        {
            const double d = 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2);
            spitzen.push_back(f - schritt + d * schritt);
        }
        y0 = y1;
        y1 = y2;
    }
    return spitzen;
}

Complex impedanzImKern(const BlechSpiel& s, double zusatzM, double hz, int daempfer)
{
    const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetVon(s);
    if (s.resonator == Resonator::Modal) return vb->impedanz.bei(hz);
    const auto i = static_cast<std::size_t>(daempfer >= 0 && daempfer < static_cast<int>(s.daempfer.size()) ? daempfer + 1 : 0);
    const double w = vb->zusatzGanzM > 0.0 ? std::clamp(zusatzM / vb->zusatzGanzM, 0.0, 1.0) : 0.0;
    return schleifenImpedanz(vb->glied, vb->zu[i], vb->zusatzGanzM > 0.0 ? vb->ganz[i] : SchleifenFilter{}, w,
                             s.bohrung.zylinderLaengeM + zusatzM, hz, kVorbereitetRate, s.luft());
}

namespace
{

std::shared_ptr<BlechVorbereitet> bereiteBei(const BlechSpiel& s, int rate)
{
    auto vb = std::make_shared<BlechVorbereitet>();
    vb->rate = rate;
    const Luft luft = s.luft();
    if (s.resonator == Resonator::Modal)
    {
        const Bohrung b = ganzeBohrung(s, 0.0);
        const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, kAusgangPoleBisHz, 0.25, luft);
        std::vector<UebertragungsPol> unten(pole.begin(), pole.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(pole.size(), std::max(1, s.modalPole))));
        std::vector<UebertragungsPol> bank;
        for (const UebertragungsPol& p : pole)
            if (p.hz < kAusgangPoleBisHz) bank.push_back(p);
        if (!unten.empty())
        {
            const auto z = [&](double f) { return eingangsImpedanz(b, f, luft); };
            const double rest = mittlererRealteil(z, unten.back().hz, kImpedanzRestBisHz);
            vb->impedanz = passeResiduenMitHochpass(unten, z, 30.0, unten.back().hz, rate, rest, kImpedanzEckeAnteil * unten.back().hz);
        }
        const AbstrahlungJeFluss ziel(b, rate, luft);
        const auto firTakte = static_cast<std::size_t>(std::lround(kAusgangFirTakteBei48k * rate / 48000.0));
        vb->ausgang = passeAusgang(bank, std::cref(ziel), firTakte, rate, kAusgangBisAnteilRate * rate);
    }
    else
    {
        vb->glied = eingangsglied(s.bohrung.eingang, s.bohrung.zylinderRadiusM, rate, kGliedTakte, luft);
        vb->zusatzGanzM = zusatzGanz(s);
        std::vector<double> laengen{s.bohrung.zylinderLaengeM};
        if (vb->zusatzGanzM > 0.0) laengen.push_back(s.bohrung.zylinderLaengeM + vb->zusatzGanzM);
        for (int i = 0; i <= static_cast<int>(s.daempfer.size()); ++i)
        {
            std::vector<SchleifenFilter> f = schleifenFilterFestJe(restMitDaempfer(s, i, false), s.bohrung.zylinderRadiusM, laengen,
                                                                   rate, kReflexionTakte, kAbstrahlungTakte, luft);
            vb->zu.push_back(f.front());
            vb->ganz.push_back(f.size() > 1 ? f[1] : SchleifenFilter{});
            if (i > 0 && s.daempfer[static_cast<std::size_t>(i - 1)].restZu > 0.0)
            {
                std::vector<SchleifenFilter> h = schleifenFilterFestJe(restMitDaempfer(s, i, true), s.bohrung.zylinderRadiusM, laengen,
                                                                       rate, kReflexionTakte, kAbstrahlungTakte, luft);
                vb->handZu.push_back(h.front());
                vb->handGanz.push_back(h.size() > 1 ? h[1] : SchleifenFilter{});
            }
            else
            {
                vb->handZu.emplace_back();
                vb->handGanz.emplace_back();
            }
        }
    }
    return vb;
}

}  // namespace

void bereite(BlechSpiel& s)
{
    s.vorbereitet = bereiteBei(s, kVorbereitetRate);
}

std::shared_ptr<const BlechVorbereitet> vorbereitetBei(const BlechSpiel& s, int rate)
{
    const std::shared_ptr<const BlechVorbereitet> grund = vorbereitetVon(s);
    if (rate == grund->rate) return grund;
    const std::lock_guard<std::mutex> sperre(grund->jeRateSperre);
    std::shared_ptr<const BlechVorbereitet>& satz = grund->jeRate[rate];
    if (!satz) satz = bereiteBei(s, rate);
    return satz;
}

void richteBlechSpiel(BlechSpiel& s)
{
    s.lippeMasseJeFlaeche = std::clamp(s.lippeMasseJeFlaeche, 0.05, 50.0);
    s.lippeGuete = std::clamp(s.lippeGuete, 0.3, 100.0);
    s.lippeMasseBeiHz = std::clamp(s.lippeMasseBeiHz, 0.0, 5000.0);
    s.lippeMasseExponent = std::clamp(s.lippeMasseExponent, -3.0, 3.0);
    s.lippeBreiteM = std::clamp(s.lippeBreiteM, 1e-3, 0.05);
    s.lippeSpaltM = std::clamp(s.lippeSpaltM, 0.0, 1e-2);
    s.lippeSpaltBeiHz = std::clamp(s.lippeSpaltBeiHz, 0.0, 5000.0);
    s.lippeSpaltExponent = std::clamp(s.lippeSpaltExponent, -3.0, 3.0);
    s.lippeQuerStaerke = std::clamp(s.lippeQuerStaerke, 0.0, 5.0);
    s.lippeQuerVerhaeltnis = std::clamp(s.lippeQuerVerhaeltnis, 1.01, 3.0);
    s.lippeQuerGuete = std::clamp(s.lippeQuerGuete, 0.3, 100.0);
    s.lippeQuerRundung = std::clamp(s.lippeQuerRundung, 0.0, 20.0);
    s.druckHoechstPa = std::clamp(s.druckHoechstPa, 0.0, 1e5);
    s.zugZugabe = std::clamp(s.zugZugabe, 0.0, 1.0);
    s.zugLageCent = std::clamp(s.zugLageCent, 0.0, 200.0);
    s.ppFaktor = std::clamp(s.ppFaktor, 1.0, 20.0);
    s.ffFaktor = std::clamp(s.ffFaktor, s.ppFaktor, 50.0);
    s.beta = std::clamp(s.beta, 0.0, 2.0);
    s.vokalGewicht = std::clamp(s.vokalGewicht, 0.0, 1.0);
    s.zugMaxM = std::clamp(s.zugMaxM, 0.0, 2.0);
    s.ventilZeitS = std::clamp(s.ventilZeitS, 0.0, 0.5);
    s.handBeschleunigung = std::clamp(s.handBeschleunigung, 0.5, 1000.0);
    s.stossTiefe = std::clamp(s.stossTiefe, 0.0, 1.0);
    s.stossBreiteS = std::clamp(s.stossBreiteS, 0.005, 0.3);
    s.legatoStossTiefe = std::clamp(s.legatoStossTiefe, 0.0, 1.0);
    s.glissandoS = std::clamp(s.glissandoS, 0.025, 1.0);
    s.modalPole = std::clamp(s.modalPole, 1, 256);
}

}  // namespace lumi::kern::blech
