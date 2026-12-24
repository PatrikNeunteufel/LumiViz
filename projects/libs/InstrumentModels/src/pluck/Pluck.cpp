/**
 * @file Zupf.cpp
 * @brief InstrumentModels, Kern `pluckedString` Rechenfassung 2: die Saiten aus den Kurven und die Note in der Schleife
 *        (34k-7d-4 (c); Herleitung im Kopf von `Zupf.hpp`). Die Fassung aus IC (Rechenfassung 1) stand hier bis S224 (ZB1 a).
 */
#include "InstrumentModels/pluck/Pluck.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <string_view>
#include <utility>

namespace lumi::core_models::zupf
{

std::optional<Tastensaite> tastensaiteAus(const ZupfSpiel& s, int taste)
{
    if (taste < s.noteMin || taste > s.noteMax || s.laenge.points.empty()) return std::nullopt;
    const auto hat = [&](const Curve& k) {
        return std::any_of(k.points.begin(), k.points.end(), [&](const NoteValue& p) { return p.note == taste; });
    };
    if (!hat(s.laenge)) return std::nullopt;
    const auto an = [&](const Curve& k) { return valueAtNote(k, taste, Scale::Linear); };
    Tastensaite t;
    t.werte.zug = an(s.zug);
    t.werte.masse = an(s.masse);
    t.werte.biegesteife = an(s.biegesteife);
    t.werte.verlustBiegung = an(s.verlustBiegung);
    t.werte.verlustInnen = an(s.verlustInnen);
    t.werte.verlustLuft = an(s.verlustLuft);
    t.werte.durchmesser = an(s.durchmesser);
    t.werte.dichte = an(s.dichte);
    t.laenge = an(s.laenge);
    t.zupfort = valueAtNote(s.zupfort, taste, Scale::Linear);
    t.stegTaste = taste;
    return t;
}

bool istSaiteDerTaste(const ZupfSpiel& s, const Harfensaite& h)
{
    if (h.pedal == 0) return true;
    if (h.pedal > 0) return !istStammton(h.taste());
    return !istStammton(h.taste()) && (h.taste() < s.noteMin + 1);  // die tiefste Saite leer
}

Harfensaite harfensaiteDerTaste(const ZupfSpiel& s, int taste)
{
    if (istStammton(taste)) return {taste, 0};
    return taste <= s.noteMin ? Harfensaite{taste + 1, -1} : Harfensaite{taste - 1, 1};
}

Harfensaite gespielteHarfensaite(const ZupfSpiel& s, int note)
{
    return gespielteHarfensaite(s, note, s.pedale);
}

Harfensaite gespielteHarfensaite(const ZupfSpiel& s, int note, const Pedale& diagramm)
{
    // GS-5-5: dieselbe Regel, die die Planung fuer *Let ring* nimmt (PD3 a, sonst die Saite der Taste nach KQ22 a)
    const int stamm = gespielterStamm(note, diagramm, s.noteMin, s.noteMax);
    return {stamm, note - stamm};
}

Pedale diagrammAus(const ZupfSpiel& s, const ToneJob& auftrag)
{
    static constexpr std::array<std::string_view, 7> kNamen = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    Pedale p = s.pedale;
    if (!s.hatPedale) return p;
    for (std::size_t i = 0; i < kNamen.size(); ++i)
        if (const Lane* spur = findLane(auftrag, kNamen[i]); spur != nullptr && !spur->points.empty())
            p[i] = std::clamp(static_cast<int>(std::lround(laneValue(*spur, 0, static_cast<double>(p[i])))), -1, 1);
    return p;
}

std::optional<Tastensaite> tastensaiteAus(const ZupfSpiel& s, const Harfensaite& h)
{
    if (istSaiteDerTaste(s, h)) return tastensaiteAus(s, h.taste());
    std::optional<Tastensaite> t = tastensaiteAus(s, h.stamm);
    if (!t) return t;
    const double faktor = std::exp2(-h.pedal / 12.0);
    t->laenge *= faktor;
    t->zupfort *= faktor;
    return t;  // der Stegpunkt bleibt der der weissen Taste
}

std::vector<Harfensaite> pedalstellungen(const ZupfSpiel& s)
{
    std::vector<Harfensaite> v;
    if (!s.hatPedale) return v;
    for (const int stamm : harfenSaiten(s.noteMin, s.noteMax, Pedale{0, 0, 0, 0, 0, 0, 0}))
        for (const int pedal : {-1, 1})
            if (const Harfensaite h{stamm, pedal}; !istSaiteDerTaste(s, h) && tastensaiteAus(s, stamm)) v.push_back(h);
    return v;
}

void setzeSaitenJeTaste(ZupfSpiel& s, const std::function<std::optional<Tastensaite>(int)>& saite, EvidenceLevel belegkraft,
                        const std::string& herkunft)
{
    Curve* alle[] = {&s.laenge, &s.zug, &s.masse, &s.biegesteife, &s.verlustBiegung, &s.verlustInnen, &s.verlustLuft, &s.durchmesser,
                     &s.dichte, &s.zupfort};
    for (Curve* k : alle)
    {
        *k = Curve{};
        k->evidenceLevel = belegkraft;
        k->origin = herkunft;
    }
    for (int taste = s.noteMin; taste <= s.noteMax; ++taste)
    {
        const std::optional<Tastensaite> t = saite(taste);
        if (!t) continue;
        const double w[] = {t->laenge, t->werte.zug, t->werte.masse, t->werte.biegesteife, t->werte.verlustBiegung, t->werte.verlustInnen,
                            t->werte.verlustLuft, t->werte.durchmesser, t->werte.dichte, t->zupfort};
        for (std::size_t i = 0; i < std::size(alle); ++i) alle[i]->points.push_back({taste, w[i]});
    }
}

namespace
{
/// Die Saite einer Taste (Harfe, Cembalo) mit ihrem Filter; `saitenTaste` wie in der Tafel (−1: die Saite der Taste); leer mit
/// `fehler`, wenn es nicht geht.
std::optional<SchleifenSaite> saiteDerTaste(const std::vector<UmlaufEintrag>& tabelle, const Tastensaite& t, int taste, int saitenTaste,
                                            bool mitFilter, std::string& fehler)
{
    if (!mitFilter) return SchleifenSaite{t.werte, t.laenge, {}};
    const auto e = std::find_if(tabelle.begin(), tabelle.end(), [&](const UmlaufEintrag& u) { return u.taste == taste && u.saitenTaste == saitenTaste; });
    if (e == tabelle.end())
    {
        fehler = "the loop filter table has no entry for this key";
        return std::nullopt;
    }
    if (e->rate() != kSchleifenRate)
    {
        fehler = "the loop filter table was designed for another rate";
        return std::nullopt;
    }
    umlauf::Umlauffilter f = e->filter;
    if (!umlauf::stimmeAmGrundton(f, t.werte, t.laenge))
    {
        fehler = "the loop filter does not fit this string";
        return std::nullopt;
    }
    return SchleifenSaite{t.werte, t.laenge, f};
}

/// Die Saiten eines Chors in einer Lage; leer mit `fehler`, wenn eine nicht geht.
std::vector<SchleifenSaite> saitenDesChors(const ZupfSpiel& s, std::size_t c, int lage, bool mitFilter, std::string& fehler)
{
    const Saitensatz& satz = s.satz;
    const Saitenchor& chor = satz.choere[c];
    std::vector<SchleifenSaite> saiten;
    for (std::size_t i = 0; i < chor.saiten.size(); ++i)
    {
        const Chorsaite& cs = chor.saiten[i];
        const double laenge = satz.mensur * cs.laengenFaktor * std::exp2(-lage / 12.0);
        if (!mitFilter)
        {
            saiten.push_back({cs.werte, laenge, {}});
            continue;
        }
        // jede Saite hat eine Tafel, im Einklang die der ersten (34k-7d-3)
        auto e = std::find_if(s.umlauf.begin(), s.umlauf.end(),
                              [&](const UmlaufEintrag& u) { return u.chor == static_cast<int>(c) && u.saite == static_cast<int>(i); });
        if (e == s.umlauf.end())
            e = std::find_if(s.umlauf.begin(), s.umlauf.end(), [&](const UmlaufEintrag& u) { return u.chor == static_cast<int>(c) && u.saite == 0; });
        if (e == s.umlauf.end())
        {
            fehler = "the loop filter table has no entry for this string";
            return {};
        }
        if (e->rate() != kSchleifenRate)
        {
            fehler = "the loop filter table was designed for another rate";
            return {};
        }
        umlauf::Saitentafel tafel = e->tafel;
        tafel.buende = satz.buende;
        tafel.mensur = satz.mensur;
        // die Lage der Laenge: ein im Einklang verstimmter Chor liegt um −12 lb(Faktor) Buende verschoben
        const double lageLaenge = lage - 12.0 * std::log2(cs.laengenFaktor);
        const std::optional<umlauf::Umlauffilter> f = umlauf::filterAn(tafel, cs.werte, lageLaenge);
        if (!f)
        {
            fehler = "the loop filter does not fit this string";
            return {};
        }
        saiten.push_back({cs.werte, laenge, *f});
    }
    return saiten;
}

/// Der Chor einer Note: der angegebene, ohne Angabe der hoechste, dessen leere Taste nicht ueber der Note liegt (wie der
/// Pruefstand).
std::size_t chorDerNote(const Saitensatz& satz, int note, int saite)
{
    if (saite >= 0 && static_cast<std::size_t>(saite) < satz.choere.size()) return static_cast<std::size_t>(saite);
    std::size_t c = 0;
    for (std::size_t i = 0; i < satz.choere.size(); ++i)
        if (satz.choere[i].leer <= note) c = i;
    return c;
}
}  // namespace

int capoAus(const ZupfSpiel& s, const ChainNote& n)
{
    if (!s.jeSaite() || n.stringIndex < 0 || n.fret < 0 || static_cast<std::size_t>(n.stringIndex) >= s.satz.choere.size()) return 0;
    const int capo = n.note - s.satz.choere[static_cast<std::size_t>(n.stringIndex)].leer - n.fret;
    return capo >= 0 && capo <= s.satz.buende ? capo : 0;
}

std::vector<FreieSaite> freieSaiten(const ZupfSpiel& s, int note, int saite, bool mitFilter, int capo)
{
    return freieSaiten(s, note, saite, mitFilter, capo, s.pedale);
}

std::vector<FreieSaite> freieSaiten(const ZupfSpiel& s, int note, int saite, bool mitFilter, int capo, const Pedale& pedale)
{
    std::vector<FreieSaite> frei;
    std::string fehler;
    const auto dazu = [&](SchleifenSaite sa, int stegTaste) {
        sa.gezupft = false;
        frei.push_back({std::move(sa), stegTaste});
    };
    if (s.mitschwingen == Mitschwingen::LeereSaiten && s.jeSaite())
    {
        const std::size_t gespielt = chorDerNote(s.satz, note, saite);
        for (std::size_t c = 0; c < s.satz.choere.size(); ++c)
            if (c != gespielt)
                for (SchleifenSaite& sa : saitenDesChors(s, c, capo, mitFilter, fehler)) dazu(std::move(sa), s.satz.choere[c].stegTaste);
    }
    else if (s.mitschwingen == Mitschwingen::OktavenQuintenQuarten && !s.jeSaite())
    {
        // PD2 a: die Saiten in der Stellung ihres Pedals, deren Ton 0, 5 oder 7 Halbtoene modulo 12 von der Note liegt; die
        // gespielte (PD3 a) nicht
        const Pedale keine{0, 0, 0, 0, 0, 0, 0};
        const Pedale& diagramm = s.hatPedale ? pedale : keine;
        const Harfensaite gespielt = s.hatPedale ? gespielteHarfensaite(s, note, diagramm) : harfensaiteDerTaste(s, note);
        for (const int stamm : harfenSaiten(s.noteMin, s.noteMax, keine))
        {
            const Harfensaite h{stamm, pedalVon(stamm, diagramm)};
            const int abstand = ((h.taste() - note) % 12 + 12) % 12;
            if (stamm == gespielt.stamm || (abstand != 0 && abstand != 5 && abstand != 7)) continue;
            const std::optional<Tastensaite> t = tastensaiteAus(s, h);
            if (!t) continue;
            const int saitenTaste = istSaiteDerTaste(s, h) ? -1 : stamm;
            if (std::optional<SchleifenSaite> sa = saiteDerTaste(s.umlauf, *t, h.taste(), saitenTaste, mitFilter, fehler)) dazu(std::move(*sa), t->stegTaste);
        }
    }
    return frei;
}

double freiBisStille(const FreieSaite& saite, const Bridge& steg, const Bridge::Point& punkt)
{
    const double f1 = umlauf::grundtonDerSaite(saite.saite.werte, saite.saite.laenge);
    if (f1 <= 0.0 || punkt.form.size() != steg.modes.size()) return 0.0;
    const double w = 2.0 * std::numbers::pi * f1;
    std::complex<double> Y = 0.0;
    for (std::size_t n = 0; n < steg.modes.size(); ++n)
    {
        const Bridge::Mode& m = steg.modes[n];
        const double phi = punkt.form[n] * std::cos(m.angleDegrees * std::numbers::pi / 180.0);
        const double wn = 2.0 * std::numbers::pi * m.hz;
        Y += phi * phi * std::complex<double>(0.0, w) / std::complex<double>(wn * wn - w * w, m.loss * wn * w);
    }
    const double z0 = std::sqrt(saite.saite.werte.zug * saite.saite.werte.masse);
    const double jeUmlauf = umlauf::umlaufDerSaite(saite.saite.werte, saite.saite.laenge, f1).betrag * std::abs((z0 * Y - 1.0) / (z0 * Y + 1.0));
    if (jeUmlauf <= 0.0 || jeUmlauf >= 1.0) return 0.0;
    return std::log(1000.0) / (-std::log(jeUmlauf) * f1);
}

ZupfNote zupfNote(const ZupfSpiel& s, int note, int saite, double stufe, long long halten, double rate)
{
    return zupfNote(s, note, saite, stufe, halten, rate, s.pedale);
}

ZupfNote zupfNote(const ZupfSpiel& s, int note, int saite, double stufe, long long halten, double rate, const Pedale& pedale)
{
    ZupfNote n;
    if (rate != kKernRate)
    {
        n.fehler = "the plucked string computes at 48 kHz only";
        return n;
    }
    double xp = 0.0;
    if (!s.jeSaite())
    {
        // PD3 a: an der Harfe bestimmt das Diagramm die Saite
        const Harfensaite h = s.hatPedale ? gespielteHarfensaite(s, note, pedale) : Harfensaite{note, 0};
        const bool eigene = s.hatPedale && !istSaiteDerTaste(s, h);
        const std::optional<Tastensaite> t = eigene ? tastensaiteAus(s, h) : tastensaiteAus(s, note);
        if (!t)
        {
            n.fehler = "no string for this key";
            return n;
        }
        std::optional<SchleifenSaite> sa = saiteDerTaste(s.umlauf, *t, note, eigene ? h.stamm : -1, true, n.fehler);
        if (!sa) return n;
        n.saiten.push_back(std::move(*sa));
        n.stegTaste = t->stegTaste;
        xp = t->zupfort;
    }
    else
    {
        const Saitensatz& satz = s.satz;
        const std::size_t c = chorDerNote(satz, note, saite);
        const int lage = note - satz.choere[c].leer;
        if (lage < 0 || lage > satz.buende)
        {
            n.fehler = "the note is not on this string";
            return n;
        }
        n.saiten = saitenDesChors(s, c, lage, true, n.fehler);
        if (!n.fehler.empty()) return n;
        n.stegTaste = satz.choere[c].stegTaste;  // GS-4-2 a: der Ort der Saite am Steg, nicht ihre Stimmung
        xp = valueAtNote(s.zupfort, note, Scale::Linear);
    }
    // der Zupf nach der Stufe (GZ6 a, GZ10 a, ZD1 a, ZD2 a): Auslenkung bzw. Kraft und das Abloesetempo im selben
    // Verhaeltnis, dazu die Neigung ohne Pegel
    const double faktor = std::pow(10.0, s.pegelJeStufe * stufe / 20.0);
    const Tastensaite erste{n.saiten.front().werte, n.saiten.front().laenge, xp, n.stegTaste};
    double d = s.auslenkung * faktor;
    if (s.kraftGegeben)
    {
        const double F = valueAtNote(s.kraft, note, Scale::Logarithmic) * faktor;
        d = F * xp * (erste.laenge - xp) / (erste.werte.zug * erste.laenge);
    }
    n.zupf = {xp, d, s.winkelGrad, s.breite, s.tempo * faktor, stufe, s.neigungJeStufe};
    n.stossImpuls = s.stossImpuls * std::pow(10.0, s.stossJeStufe * stufe / 20.0);  // GZ10 a
    // ZN1 a: der Daempfer am Sattel ab dem Ende der Note, in `daempfenS` um 60 dB
    const long long ab = std::llround(kVorlauf * rate) + std::max(0LL, halten);
    for (SchleifenSaite& sa : n.saiten)
    {
        const double z0 = std::sqrt(sa.werte.zug * sa.werte.masse);
        const double f1 = umlauf::grundtonDerSaite(sa.werte, sa.laenge);
        if (s.lautenzug)  // GZ11 a
        {
            if (sattelfilterFuer(sa.werte, s.filzWiderstand, s.filzAbstand).vorziehen >= static_cast<std::size_t>(std::max(1, sa.filter.verzugGanz)))
            {
                n.fehler = "the buff stop is too far from the nut for this string";
                return n;
            }
            sa.sattelWiderstand = s.filzWiderstand;
            sa.sattelAbstand = s.filzAbstand;
        }
        sa.daempferAb = ab;
        sa.daempferRampe = std::llround(s.daempfenS * rate);
        sa.daempferLeitwert = f1 > 0.0 ? leitwertFuerAbklingen(z0, f1, s.daempfenS) : 0.0;
    }
    return n;
}

Registerstand registerAus(const ZupfSpiel& s, const ToneJob& auftrag)
{
    const auto an = [&](std::string_view name, bool sonst) {
        const Lane* spur = findLane(auftrag, name);
        return spur != nullptr && !spur->points.empty() ? laneValue(*spur, 0, sonst ? 1.0 : 0.0) >= 0.5 : sonst;
    };
    return {an(kRegisterNamen[0], s.achtHinten != 0), an(kRegisterNamen[1], s.achtVorn != 0), an(kRegisterNamen[2], s.vierfuss != 0),
            an(kRegisterNamen[3], s.koppel != 0), an(kRegisterNamen[4], s.lautenzug)};
}

std::optional<Tastensaite> vierfussAus(const ZupfSpiel& s, int taste)
{
    if (!s.hatRegister || taste < s.noteMin || taste > s.noteMax || s.vierLaenge.points.empty()) return std::nullopt;
    const auto an = [&](const Curve& k) { return valueAtNote(k, taste, Scale::Linear); };
    Tastensaite t;
    t.werte.zug = an(s.vierZug);
    t.werte.masse = an(s.vierMasse);
    t.werte.biegesteife = an(s.vierBiegesteife);
    t.werte.verlustBiegung = an(s.vierVerlustBiegung);
    t.werte.durchmesser = an(s.vierDurchmesser);
    t.werte.dichte = an(s.vierDichte);
    t.laenge = an(s.vierLaenge);
    t.zupfort = an(s.vierZupfort);
    t.stegTaste = taste;
    return t;
}

std::vector<RegisterSaite> registerSaiten(const ZupfSpiel& s, const ZupfNote& hinten, int taste, const Registerstand& stand, Manual manual,
                                          std::string& fehler)
{
    std::vector<RegisterSaite> saiten;
    if (!s.hatRegister || !hinten.fehler.empty() || hinten.saiten.empty()) return saiten;
    const SchleifenSaite& basis = hinten.saiten.front();
    const bool oben = manual == Manual::Top;
    const bool nurGezupft = s.mitschwingen != Mitschwingen::Register;
    // eine weitere Saite der Taste: gezupft mit der Kraft `faktor` mal der des hinteren 8', gedaempft zur selben Zeit
    const auto dazu = [&](const std::vector<UmlaufEintrag>& tabelle, const Tastensaite& t, double faktor, int steg, bool gezupft) {
        std::string grund;
        std::optional<SchleifenSaite> sa = saiteDerTaste(tabelle, t, taste, -1, true, grund);
        if (!sa && !gezupft) return true;  // eine stumme Saite ohne Filter fehlt nur beim Mitschwingen (die Stimmung meldet sie)
        if (!sa)
        {
            fehler = grund;
            return false;
        }
        const double f1 = umlauf::grundtonDerSaite(sa->werte, sa->laenge);
        sa->daempferAb = basis.daempferAb;
        sa->daempferRampe = basis.daempferRampe;
        sa->daempferLeitwert = f1 > 0.0 ? leitwertFuerAbklingen(std::sqrt(sa->werte.zug * sa->werte.masse), f1, s.daempfenS) : 0.0;
        sa->gezupft = gezupft;
        Zupfangabe z = hinten.zupf;
        const double kraft = hinten.zupf.auslenkung * basis.werte.zug * basis.laenge / (hinten.zupf.ort * (basis.laenge - hinten.zupf.ort)) * faktor;
        z.ort = t.zupfort;
        z.auslenkung = kraft * t.zupfort * (t.laenge - t.zupfort) / (t.werte.zug * t.laenge);
        saiten.push_back({std::move(*sa), z, steg, gezupft});
        return true;
    };
    if (!oben && (stand.achtHinten || !nurGezupft))
    {
        RegisterSaite r{basis, hinten.zupf, 0, stand.achtHinten};
        r.saite.gezupft = stand.achtHinten;
        r.saite.sattelWiderstand = 0.0;
        if (stand.lautenzug)  // GZ11 a, RG1 a: der Filz liegt am Sattel des hinteren 8'
        {
            if (sattelfilterFuer(basis.werte, s.filzWiderstand, s.filzAbstand).vorziehen >= static_cast<std::size_t>(std::max(1, basis.filter.verzugGanz)))
            {
                fehler = "the buff stop is too far from the nut for this string";
                return {};
            }
            r.saite.sattelWiderstand = s.filzWiderstand;
            r.saite.sattelAbstand = s.filzAbstand;
        }
        saiten.push_back(std::move(r));
    }
    if ((oben || stand.koppel) && (stand.achtVorn || !nurGezupft))
    {
        Tastensaite t{basis.werte, basis.laenge * std::exp2(-s.vornCent / 1200.0), 0.0, taste};
        const double vomSattel = basis.laenge - hinten.zupf.ort + s.vornVersatz;
        t.zupfort = std::max(0.05 * t.laenge, t.laenge - vomSattel);
        if (!dazu(s.umlauf, t, 1.0, 0, stand.achtVorn)) return {};
    }
    if (!oben && (stand.vier || !nurGezupft))
    {
        const std::optional<Tastensaite> t = vierfussAus(s, taste);
        if (!t)
        {
            fehler = "no 4' string for this key";
            return {};
        }
        if (!dazu(s.vierUmlauf, *t, std::pow(10.0, s.vierKraftDb / 20.0), 1, stand.vier)) return {};
    }
    return saiten;
}

std::size_t kettenGlieder(const ToneJob& auftrag)
{
    std::size_t g = auftrag.notes.empty() ? 0 : 1;
    while (g < auftrag.notes.size() && auftrag.notes[g].slur != Slur::New) ++g;
    return g;
}

std::optional<KettenWeg> kettenWeg(const ZupfSpiel& s, const ToneJob& auftrag, std::string& fehler)
{
    if (!s.jeSaite() || auftrag.notes.empty()) return std::nullopt;
    const ChainNote& kopf = auftrag.notes.front();
    const std::size_t glieder = kettenGlieder(auftrag);
    // die Spuren gegen den Beginn der ersten Note: der Bend in Halbtoenen, das Vibrato als Tiefe in Cent
    const auto punkte = [&](std::string_view name, double faktor) {
        std::vector<std::pair<std::int64_t, double>> p;
        if (const Lane* spur = findLane(auftrag, name))
            for (const LanePoint& q : spur->points) p.push_back({q.frame - kopf.start, q.value * faktor});
        return p;
    };
    std::vector<std::pair<std::int64_t, double>> biegung = punkte(lane::kBend, 0.01);
    const std::vector<std::pair<std::int64_t, double>> vibrato = punkte(lane::kVibrato, 1.0);
    if (glieder == 1 && biegung.empty() && vibrato.empty()) return std::nullopt;
    std::vector<HandChange> wechsel;
    for (std::size_t g = 1; g < glieder; ++g)
    {
        const ChainNote& n = auftrag.notes[g];
        if (n.stringIndex >= 0 && n.stringIndex != kopf.stringIndex)
        {
            fehler = "a bound note lies on another string";
            return std::nullopt;
        }
        wechsel.push_back({n.start - kopf.start, n.note, n.slur == Slur::Slide});
    }
    KettenWeg k{HandPath(auftrag.rate, kopf.note, wechsel, std::move(biegung), s.satz.bundlos, s.gleitMsJeHalbton), glieder};
    if (!vibrato.empty()) k.weg.setLanes(auftrag.rate, {}, vibrato, s.vibratoHz, s.vibratoEinsatzMs);
    return k;
}

double hoeheUeberBund(const ZupfSpiel& s, int leer, double bund, double von)
{
    if (!s.jeSaite() || s.saitenlage.points.empty() || !(s.saitenlageBei > 0.0)) return 0.0;
    const double bezug = valueAtNote(s.saitenlage, leer, Scale::Linear);
    const double xr = std::exp2(-s.saitenlageBei / 12.0), xb = std::exp2(-bund / 12.0);  // Anteil der Mensur vom Steg
    const double steg = s.saitenlageSattel + (bezug - s.saitenlageSattel) / (1.0 - xr);
    if (von <= 0.0) return s.saitenlageSattel + (steg - s.saitenlageSattel) * (1.0 - xb);
    return steg * (1.0 - xb / std::exp2(-von / 12.0));
}

std::vector<Ringpunkt> palmMutePunkte(const ZupfSpiel& s, const umlauf::Saitenwerte& saite)
{
    std::vector<Ringpunkt> punkte;
    if (!(saite.zug > 0.0) || !(saite.masse > 0.0) || !(s.palmMuteBis > s.palmMuteVon) || !(s.palmMuteVon >= 0.0)) return punkte;
    const double c0 = std::sqrt(saite.zug / saite.masse);
    const double rho = s.palmMute * s.palmMute / 3.0;
    for (int i = 0; i < 3; ++i)
    {
        const double x = s.palmMuteVon + (i + 0.5) * (s.palmMuteBis - s.palmMuteVon) / 3.0;
        const std::size_t takte = static_cast<std::size_t>(std::max(1.0, std::round(x * kSchleifenRate / c0)));
        if (!punkte.empty() && punkte.back().takte == takte)
            punkte.back().rho += rho;
        else
            punkte.push_back({takte, rho});
    }
    return punkte;
}

bool setzeLagelauf(const ZupfSpiel& s, ZupfNote& n, int taste, int saite, const HandPath& weg, long long halten, double rate)
{
    if (!s.jeSaite() || !n.fehler.empty()) return n.fehler.empty();
    const Saitensatz& satz = s.satz;
    const std::size_t c = chorDerNote(satz, taste, saite);
    const int lage = taste - satz.choere[c].leer;
    const Saitenchor& chor = satz.choere[c];
    const long long vorlauf = std::llround(kVorlauf * rate);
    for (std::size_t i = 0; i < n.saiten.size() && i < chor.saiten.size(); ++i)
    {
        SchleifenSaite& sa = n.saiten[i];
        const Chorsaite& cs = chor.saiten[i];
        // die Tafel der Saite wie `saitenDesChors`
        auto e = std::find_if(s.umlauf.begin(), s.umlauf.end(),
                              [&](const UmlaufEintrag& u) { return u.chor == static_cast<int>(c) && u.saite == static_cast<int>(i); });
        if (e == s.umlauf.end())
            e = std::find_if(s.umlauf.begin(), s.umlauf.end(), [&](const UmlaufEintrag& u) { return u.chor == static_cast<int>(c) && u.saite == 0; });
        if (e == s.umlauf.end())
        {
            n.fehler = "the loop filter table has no entry for this string";
            return false;
        }
        umlauf::Saitentafel tafel = e->tafel;
        tafel.buende = satz.buende;
        tafel.mensur = satz.mensur;
        const double start = lage - 12.0 * std::log2(cs.laengenFaktor);
        auto lauf = std::make_shared<const Lagelauf>(std::move(tafel), cs.werte, start, weg, vorlauf, s.slideVerlustDb);
        const std::optional<umlauf::Umlauffilter> anfang = lauf->gilt() ? lauf->filterAn(lauf->lageBei(0)) : std::nullopt;
        if (!anfang)
        {
            n.fehler = "the loop filter does not fit this string along the way of the hand";
            return false;
        }
        sa.filter = *anfang;
        // ZN1 a: der Daempfer am Ende der Kette, an der Lage, die der Weg dann erreicht
        const double f1 = umlauf::grundtonDerSaite(sa.werte, lauf->laengeAn(lauf->lageBei((vorlauf + std::max(0LL, halten)) * static_cast<long long>(kUeberabtastung))));
        const double z0 = std::sqrt(sa.werte.zug * sa.werte.masse);
        sa.daempferLeitwert = f1 > 0.0 ? leitwertFuerAbklingen(z0, f1, s.daempfenS) : 0.0;
        sa.lage = std::move(lauf);
    }
    return true;
}

ZupfClip baueZupfClip(const ZupfSpiel& s, const Bridge& steg, const std::vector<ClipNote>& noten, bool daempfen)
{
    ZupfClip c;
    Schleifenauftrag& a = c.auftrag;
    a.steg = &steg;
    a.vorlauf = kVorlauf;
    a.mitschwingenBisHz = s.mitschwingenBisHz;  // LS3-2-1 a
    std::vector<std::vector<std::size_t>> saitenAn;  // je Stegpunkt seine Saiten
    const auto punktVon = [&](int taste) -> std::optional<std::size_t> {
        const Bridge::Point* p = steg.pointFor(taste);
        if (p == nullptr) return std::nullopt;
        const auto da = std::find(a.punkte.begin(), a.punkte.end(), p);
        const auto k = static_cast<std::size_t>(da - a.punkte.begin());
        if (da == a.punkte.end())
        {
            a.punkte.push_back(p);
            c.tasten.push_back(taste);
            saitenAn.emplace_back();
        }
        return k;
    };
    for (std::size_t i = 0; i < noten.size(); ++i)
    {
        const ClipNote& n = noten[i];
        const ZupfNote note = zupfNote(s, n.note, n.saite, n.stufe, n.ende - n.beginn, kKernRate);
        const std::optional<std::size_t> k = note.fehler.empty() ? punktVon(note.stegTaste) : std::nullopt;
        if (!k)
        {
            c.fehler = note.fehler.empty() ? "no bridge point for this key" : note.fehler;
            return c;
        }
        if (saitenAn[*k].empty())
            for (SchleifenSaite sa : note.saiten)
            {
                sa.punkt = *k;
                sa.daempferAb = -1;
                saitenAn[*k].push_back(a.saiten.size());
                a.saiten.push_back(std::move(sa));
            }
        for (std::size_t j = 0; j < saitenAn[*k].size(); ++j)
        {
            SchleifenSaite& sa = a.saiten[saitenAn[*k][j]];
            if (j >= note.saiten.size() || sa.laenge != note.saiten[j].laenge)
            {
                c.fehler = "two notes on one string need the same length";
                return c;
            }
            if (daempfen && note.saiten[j].daempferAb + n.beginn > sa.daempferAb)
            {
                sa.daempferAb = note.saiten[j].daempferAb + n.beginn;
                sa.daempferRampe = note.saiten[j].daempferRampe;
                sa.daempferLeitwert = note.saiten[j].daempferLeitwert;
            }
            a.zupfe.push_back({saitenAn[*k][j], note.zupf, n.beginn});
            c.noteVonZupf.push_back(i);
        }
    }
    const std::size_t gezupft = a.punkte.size();
    for (const ClipNote& n : noten)
    {
        // die Saiten einer Note vollstaendig, bevor ihr Punkt als belegt gilt (ein Chor hat mehrere)
        const std::size_t vorher = a.punkte.size();
        for (FreieSaite& f : freieSaiten(s, n.note, n.saite))
        {
            const std::optional<std::size_t> k = punktVon(f.stegTaste);
            if (!k || *k < gezupft || (*k < vorher && !saitenAn[*k].empty())) continue;
            f.saite.punkt = *k;
            saitenAn[*k].push_back(a.saiten.size());
            a.saiten.push_back(std::move(f.saite));
        }
    }
    return c;
}

Schleifenkraft rechneZupfClip(const ZupfClip& clip, std::size_t frames)
{
    return Schleife(clip.auftrag).weiter(frames);
}

}  // namespace lumi::kern::zupf
