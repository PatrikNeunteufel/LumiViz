/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBlechBausteine.cpp
 * @brief  InstrumentModels, Stufe 34m-7a: die Bausteine der Rechenfassung 2 der Klasse 7 unter `gemeinsam/`
 *         (docs/audio/Instrumente_IC_Konzept.md §6, Teilplan 34m-7)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Herleitung und Zahlen der Proben:
 * `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2, §4, §9.6, §9.7, §10.
 *
 * - Abschluss ohne Flansch nach Silva u. a. 2009 (`Abschluss::Unbeflanscht`): Grenzfaelle und die Werte der Probe S252.
 * - Eingangsglied und Schleife: die Schleife mit Glied 512 und Reflexion fest 2048 trifft die genaue Eingangsimpedanz
 *   der ganzen Bohrung auf ±5 Cent und ±10 % (§2.2) — Posaune Conn 88H Zug zu, ganz und gemischt, Trompete
 *   Smith-Watkins offen, alle Ventile und gemischt; die Wellenschleife im Zeitschritt gleich der Rechnung im
 *   Frequenzbereich.
 * - Alphorn: Pole aus der Uebertragung, 32 Pole mit komplexen Residuen — passiv, Spitzen 1–22 auf ±5 Cent und ±10 %,
 *   Schwelle B/A an den Naturtoenen 2–21 wie §10.2 (Ton an derselben Lippenfrequenz verglichen); der modale Kern im
 *   Zeitschritt gleich der abgetasteten Form; der Ausgang nach LR27 a (113 Pole bis 6 kHz und FIR 1024) an den
 *   Teiltoenen bis 12 kHz und von 12–20 kHz auf 0,5 dB, im Zeitschritt gleich der abgetasteten Form.
 * - Abstrahlfilter nach LR26 a: der Faktor der Leistung, das FIR 512 gegen sein Ziel auf 0,5 dB.
 * - Messfall `LUMIVIZ_34M7A_MESSUNG=<datei.md>`: beide Abschluesse am Alphorn, Fassungen der Bank, Monopol gegen
 *   Leistung, Bank plus FIR 256 / 512 / 1024 (Grundlage von LR26 a, LR27 a; rund 1 min).
 * - Bei jedem Fall stehen die gemessenen Werte in der Ausgabe (MESSAGE).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Anblasschwelle.hpp"
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/blech/Bohrungen.hpp"
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::kern;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
const double kFis = 440.0 * std::exp2((30 - 69) / 12.0);  // Fis1 = 46,249 Hz

struct Spitze
{
    double hz = 0.0;
    double hoehe = 0.0;
};

/// Die Spitzen einer Betragskurve: Raster `schritt`, dann Goldener Schnitt auf 10⁻⁴ Hz.
std::vector<Spitze> spitzenVon(const std::function<double(double)>& betrag, double von, double bis, double schritt = 0.5)
{
    std::vector<Spitze> s;
    double f0 = von, f1 = von + schritt;
    double y0 = betrag(f0), y1 = betrag(f1);
    for (double f2 = von + 2.0 * schritt; f2 <= bis; f2 += schritt)
    {
        const double y2 = betrag(f2);
        if (y1 > y0 && y1 >= y2)
        {
            double a = f0, c = f2;
            const double g = 0.5 * (std::sqrt(5.0) - 1.0);
            double x1 = c - g * (c - a), x2 = a + g * (c - a);
            double v1 = betrag(x1), v2 = betrag(x2);
            while (c - a > 1e-4)
            {
                if (v1 > v2)
                {
                    c = x2;
                    x2 = x1;
                    v2 = v1;
                    x1 = c - g * (c - a);
                    v1 = betrag(x1);
                }
                else
                {
                    a = x1;
                    x1 = x2;
                    v1 = v2;
                    x2 = a + g * (c - a);
                    v2 = betrag(x2);
                }
            }
            const double fm = 0.5 * (a + c);
            s.push_back({fm, betrag(fm)});
        }
        f0 = f1;
        y0 = y1;
        f1 = f2;
        y1 = y2;
    }
    return s;
}

struct Abweichung
{
    double cent = 0.0;
    double prozent = 0.0;
    std::string zeilen;
};

/// Je genauer Spitze 1 … `zahl` die naechste der Probe: groesste Abweichung in Cent und Hoehe.
Abweichung vergleiche(const std::vector<Spitze>& genau, const std::vector<Spitze>& probe, std::size_t zahl)
{
    Abweichung a;
    std::ostringstream o;
    for (std::size_t n = 0; n < genau.size() && n < zahl; ++n)
    {
        const Spitze* b = nullptr;
        for (const Spitze& s : probe)
            if (!b || std::abs(s.hz - genau[n].hz) < std::abs(b->hz - genau[n].hz)) b = &s;
        REQUIRE(b != nullptr);
        const double cent = 1200.0 * std::log2(b->hz / genau[n].hz);
        const double prozent = 100.0 * (b->hoehe / genau[n].hoehe - 1.0);
        o << "  " << n + 1 << ": " << genau[n].hz << " Hz " << genau[n].hoehe / 1e6 << " MOhm | " << cent << " Cent, " << prozent << " %\n";
        a.cent = std::max(a.cent, std::abs(cent));
        a.prozent = std::max(a.prozent, std::abs(prozent));
    }
    a.zeilen = o.str();
    return a;
}

/// Eine Schleife einer geteilten Bohrung mit zwei Saetzen (Zusatz `zusatzA` und `zusatzB` fuer die Verluste).
struct Schleife
{
    GeteilteBohrung bohrung;
    Eingangsglied glied;
    SchleifenFilter a, b;
    double zusatzA = 0.0, zusatzB = 0.0;
};

Schleife baue(const GeteilteBohrung& g, double zusatzA, double zusatzB)
{
    Schleife s;
    s.bohrung = g;
    s.zusatzA = zusatzA;
    s.zusatzB = zusatzB;
    s.glied = eingangsglied(g.eingang, g.zylinderRadiusM, kRate, 512);
    s.a = schleifenFilterFest(g.rest, g.zylinderRadiusM, g.zylinderLaengeM + zusatzA, kRate, 2048, 512);
    s.b = schleifenFilterFest(g.rest, g.zylinderRadiusM, g.zylinderLaengeM + zusatzB, kRate, 2048, 512);
    return s;
}

/// Die Schleife bei Zusatz `zusatz` (Mischung linear zwischen den Saetzen) gegen die genaue Eingangsimpedanz.
Abweichung schleifeGegenGenau(const Schleife& s, double zusatz, double bisHz, std::size_t zahl, const std::string& name)
{
    const double w = s.zusatzB == s.zusatzA ? 0.0 : (zusatz - s.zusatzA) / (s.zusatzB - s.zusatzA);
    const Bohrung ganz = ganzeBohrung(s.bohrung, zusatz);
    const double zylL = s.bohrung.zylinderLaengeM + zusatz;
    const std::vector<Spitze> genau = spitzenVon([&](double f) { return std::abs(eingangsImpedanz(ganz, f)); }, 15.0, bisHz);
    const std::vector<Spitze> schleife =
        spitzenVon([&](double f) { return std::abs(schleifenImpedanz(s.glied, s.a, s.b, w, zylL, f, kRate)); }, 15.0, bisHz);
    Abweichung a = vergleiche(genau, schleife, zahl);
    MESSAGE(name << ", Mischung " << w << ": groesste Abweichung " << a.cent << " Cent, " << a.prozent << " %\n" << a.zeilen);
    return a;
}

/// Die Antwort einer Folge bei f (DFT an einer Stelle).
Komplex dft(const std::vector<double>& x, double hz)
{
    Komplex s(0.0, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) s += x[i] * std::exp(Komplex(0.0, -2.0 * kPi * hz * static_cast<double>(i) / kRate));
    return s;
}

/// Die abgetastete Form einer Modensumme, deren Impulsantwort nach `n` Takten abgeschnitten ist (geometrische Reihe je
/// Pol: Σ_{k<n} (e^{pΔt}·z⁻¹)^k = (1 − (e^{pΔt}·z⁻¹)^n)/(1 − e^{pΔt}·z⁻¹)) — der Vergleich mit dem Zeitschritt haengt so
/// nicht an langsam abklingenden Moden.
Komplex abgeschnitten(const Modensumme& m, double hz, std::size_t n)
{
    const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * hz / m.rate));
    Komplex s(0.0, 0.0);
    for (std::size_t i = 0; i < m.pol.size(); ++i)
    {
        const Komplex a = m.pol[i] * z, b = std::conj(m.pol[i]) * z;
        s += m.gewicht[i] * (1.0 - std::pow(a, static_cast<double>(n))) / (1.0 - a) +
             std::conj(m.gewicht[i]) * (1.0 - std::pow(b, static_cast<double>(n))) / (1.0 - b);
    }
    return s / static_cast<double>(m.rate);
}

/// Die Lippe D (Doc u. a. 2023 Tab. II: µ 9, Guete 20, 12 mm, H = 0,242 mm·(f/235)^(−0,333); Herleitung §3.3, LR15 a).
lumi::messung::LippeLinear lippeD()
{
    lumi::messung::LippeLinear l;
    l.masseJeFlaeche = 9.0;
    l.guete = 20.0;
    l.breiteM = 0.012;
    l.spaltMalHz = 0.242e-3 * std::pow(235.0, 0.333);
    l.spaltExponent = 0.333;
    return l;
}

struct SchwellenVergleich
{
    double faktor = 0.0;  ///< groesstes max(B/A, A/B)
    double cent = 0.0;    ///< groesster |Ton B − Ton A|
    int fehlt = 0;
    std::string zeilen;
};

/// Die Schwelle der Analyse an A (genau) und B (Probe) je Naturton 2–21, am Tal je Spitze, Lippe D.
SchwellenVergleich schwellenBA(const std::function<Komplex(double)>& za, const std::function<Komplex(double)>& zb)
{
    namespace m = lumi::messung;
    const m::LippeLinear l = lippeD();
    const m::AdmittanzRaster ra = m::rasterAus(za, 15.0, 1100.0, 0.1), rb = m::rasterAus(zb, 15.0, 1100.0, 0.1);
    const std::vector<m::SchwelleDerSpitze> ta = m::schwelleJeSpitze(ra, l), tb = m::schwelleJeSpitze(rb, l);
    SchwellenVergleich v;
    std::ostringstream o;
    for (int n = 2; n <= 21; ++n)
    {
        const double ziel = n * kFis;
        const auto naechste = [&](const std::vector<m::SchwelleDerSpitze>& t) {
            const m::SchwelleDerSpitze* best = nullptr;
            for (const m::SchwelleDerSpitze& x : t)
                if (x.schwelle.druckPa > 0.0 && (!best || std::abs(std::log(x.spitze.hz / ziel)) < std::abs(std::log(best->spitze.hz / ziel))))
                    best = &x;
            return best;
        };
        const m::SchwelleDerSpitze *sa = naechste(ta), *sb = naechste(tb);
        if (!sa || !sb || std::abs(1200.0 * std::log2(sa->spitze.hz / ziel)) > 150.0)
        {
            ++v.fehlt;
            o << "  " << n << ": fehlt\n";
            continue;
        }
        // der Faktor je am eigenen Tal (wie die Probe S252); der Ton an derselben Lippenfrequenz — die Taeler liegen auf
        // einem Raster von 0,5 % (8,6 Cent), und der Ton an der Schwelle folgt f_L (S269: 6,3 / 6,5 Cent waren ein
        // Rasterschritt, mit beiden Abschluessen)
        const double faktor = sb->schwelle.druckPa / sa->schwelle.druckPa;
        const m::Schwelle bGleich = m::schwelleBei(rb, l, sa->schwelle.lippeHz);
        const double c = bGleich.druckPa > 0.0 ? 1200.0 * std::log2(bGleich.hz / sa->schwelle.hz) : 1e9;
        o << "  " << n << ": A " << sa->schwelle.druckPa << " Pa bei f_L " << sa->schwelle.lippeHz << " Hz, Ton " << sa->schwelle.hz
          << " Hz | B/A " << faktor << " (Tal von B " << 1200.0 * std::log2(sb->schwelle.lippeHz / sa->schwelle.lippeHz)
          << " Cent daneben); an f_L von A: Ton " << c << " Cent\n";
        v.faktor = std::max(v.faktor, std::max(faktor, 1.0 / faktor));
        v.cent = std::max(v.cent, std::abs(c));
    }
    v.zeilen = o.str();
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-7a Abschluss ohne Flansch nach Silva u. a. 2009")
{
    Bohrung b;
    b.abschnitte = {{0.1, 0.01, 0.01}};
    const Luft luft;
    const double zc = luft.dichte * luft.schall / (kPi * 0.01 * 0.01);
    const auto zBei = [&](Abschluss art, double ka) {
        b.ende = art;
        return abschlussImpedanz(b, ka * luft.schall / (2.0 * kPi * 0.01), luft) / zc;
    };
    // kleine ka: wie die Naeherung Levine–Schwinger
    const Komplex klein = zBei(Abschluss::Unbeflanscht, 0.01), alt = zBei(Abschluss::Offen, 0.01);
    CHECK(std::abs(klein - alt) < 1e-3 * std::abs(alt));
    // die Werte der Probe S252 (…_S252_abschluss_schleife.txt, Grenzfaelle Z / Z_c, auf drei Stellen gedruckt)
    const auto gleich = [](Komplex z, double re, double im) { return std::abs(z.real() - re) < 6e-4 && std::abs(z.imag() - im) < 6e-4; };
    CHECK(gleich(zBei(Abschluss::Unbeflanscht, 0.1), 0.00250, 0.06130));
    CHECK(gleich(zBei(Abschluss::Unbeflanscht, 1.0), 0.240, 0.562));
    CHECK(gleich(zBei(Abschluss::Unbeflanscht, 3.0), 1.053, 0.314));
    CHECK(gleich(zBei(Abschluss::Unbeflanscht, 10.0), 0.994, 0.000));
    // passiv ueber den ganzen Bereich, gegen Z_c fuer grosse ka
    double kleinsterRe = 1e9;
    for (double ka = 0.0; ka <= 30.0; ka += 0.01) kleinsterRe = std::min(kleinsterRe, zBei(Abschluss::Unbeflanscht, ka).real());
    CHECK(kleinsterRe >= 0.0);
    CHECK(std::abs(zBei(Abschluss::Unbeflanscht, 30.0) - 1.0) < 0.01);
}

TEST_CASE("InstrumentModels 34m-7a Eingangsglied der Posaune")
{
    const GeteilteBohrung p = blech::posauneConn88H();
    const Eingangsglied g = eingangsglied(p.eingang, p.zylinderRadiusM, kRate, 512);
    REQUIRE(g.zz.size() == 512);
    REQUIRE(g.zr.size() == 512);
    REQUIRE(g.tu.size() == 512);
    REQUIRE(g.rr.size() == 512);
    // der Durchgriff: Probe S250 0,809 MΩ (Wellenimpedanz am Eingang des Kessels 0,794 MΩ)
    MESSAGE("Durchgriff h_zz[0] " << g.zz[0] / 1e6 << " MOhm");
    CHECK(g.zz[0] == doctest::Approx(0.809e6).epsilon(0.005));
    // das Glied ist kurz: im letzten Fuenftel unter 10⁻³ des Durchgriffs (Probe bei 256 Takten 9,3·10⁻⁴ MΩ)
    double rest = 0.0;
    for (std::size_t j = 512 - 512 / 5; j < 512; ++j) rest = std::max(rest, std::abs(g.zz[j]));
    MESSAGE("groesster Wert im letzten Fuenftel " << rest / 1e6 << " MOhm");
    CHECK(rest < 1e-3 * g.zz[0]);
}

TEST_CASE("InstrumentModels 34m-7a Schleife gegen die genaue Impedanz: Posaune und Trompete")
{
    {
        const Schleife s = baue(blech::posauneConn88H(), 0.0, blech::kZugConn88HM);
        for (const double zusatz : {0.0, 0.265, 0.53, blech::kZugConn88HM})
        {
            const Abweichung a = schleifeGegenGenau(s, zusatz, 820.0, 12, "Posaune Conn 88H");
            CHECK(a.cent <= 5.0);
            CHECK(a.prozent <= 10.0);
        }
    }
    {
        const Schleife s = baue(blech::trompeteSmithWatkins(), 0.0, blech::kAlleVentileM);
        for (const double zusatz : {0.0, 0.5 * blech::kAlleVentileM, blech::kAlleVentileM})
        {
            const Abweichung a = schleifeGegenGenau(s, zusatz, 1250.0, 8, "Trompete Smith-Watkins");
            CHECK(a.cent <= 5.0);
            CHECK(a.prozent <= 10.0);
        }
    }
}

TEST_CASE("InstrumentModels 34m-7a Wellenschleife im Zeitschritt gleich der Rechnung im Frequenzbereich")
{
    const Schleife s = baue(blech::posauneConn88H(), 0.0, blech::kZugConn88HM);
    const std::vector<double> frequenzen = {58.0, 113.0, 175.3, 234.2, 298.9, 355.2, 475.3, 598.8, 718.9};
    for (const double w : {0.0, 0.5})
    {
        const double zusatz = w * blech::kZugConn88HM;
        const double zylL = s.bohrung.zylinderLaengeM + zusatz;
        Wellenschleife schleife(s.glied, s.a, zylL, kRate);
        schleife.setzeZweitSatz(s.b);
        schleife.setzeMischung(w);
        // der Druck an der Lippe auf einen Fluss-Impuls (1 m³/s in einem Takt), 2^17 Takte
        std::vector<double> p(std::size_t{1} << 17);
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            const double u = i == 0 ? 1.0 : 0.0;
            p[i] = schleife.vorher() + schleife.durchgriff() * u;
            (void)schleife.nachher(u);
        }
        double groesste = 0.0;
        for (const double f : frequenzen)
        {
            const Komplex zt = dft(p, f), zf = schleifenImpedanz(s.glied, s.a, s.b, w, zylL, f, kRate);
            groesste = std::max(groesste, std::abs(zt / zf - 1.0));
        }
        MESSAGE("Mischung " << w << ", Zylinder " << zylL << " m: groesste relative Abweichung Zeitschritt gegen Frequenzbereich " << groesste);
        // ganzzahlige Laufzeit gibt es nicht; die lineare Interpolation der gebrochenen Verzoegerung daempft bis 0,9 kHz
        // um weniger als 0,4 % je Umlauf
        CHECK(groesste < 0.05);
    }
    // ein Takt ohne Fluss nach Ruhe gibt nichts
    Wellenschleife ruhig(s.glied, s.a, s.bohrung.zylinderLaengeM, kRate);
    for (int i = 0; i < 100; ++i) (void)ruhig.nachher(0.0);
    CHECK(ruhig.vorher() == 0.0);
}

TEST_CASE("InstrumentModels 34m-10c Wellenschleife: die Laufstrecke als Huelle bildet Stoesse und gibt sie rechtzeitig aus")
{
    // SS1 a (S277): ein starker Fluss bei geschmetterter Ausbreitung bildet je Periode einen Stoss; jeder Sprung und jeder
    // steile Knick kommt mit seinem ganzen bandbegrenzten Beitrag (Vorgriff in der Laufzeit), die Ausgabe bleibt endlich
    const Schleife s = baue(blech::posauneConn88H(), 0.0, blech::kZugConn88HM);
    Wellenschleife schleife(s.glied, s.a, s.bohrung.zylinderLaengeM, kRate);
    schleife.setzeNichtlinear(1.2);
    double groesste = 0.0;
    for (int i = 0; i < kRate / 2; ++i)
    {
        const double u = 1e-2 * std::max(0.0, std::sin(2.0 * std::numbers::pi * 233.0 * i / kRate));
        const double p = schleife.nachher(u);
        REQUIRE(std::isfinite(p));
        groesste = std::max(groesste, std::abs(p));
    }
    MESSAGE("Stoesse " << schleife.stoesse() << ", zu spaet " << schleife.verworfen() << ", groesster Druck " << groesste << " Pa");
    CHECK(schleife.stoesse() > 0);
    CHECK(schleife.verworfen() == 0);
    // linear (β = 0) entsteht kein Stoss
    Wellenschleife linear(s.glied, s.a, s.bohrung.zylinderLaengeM, kRate);
    for (int i = 0; i < kRate / 2; ++i)
        (void)linear.nachher(2e-3 * std::max(0.0, std::sin(2.0 * std::numbers::pi * 233.0 * i / kRate)));
    CHECK(linear.stoesse() == 0);
}

TEST_CASE("InstrumentModels 34m-7a Alphorn: Pole aus der Uebertragung, komplexe Residuen, Ausgangsbank")
{
    // seit 34m-10g-3 an der gespielten Bohrung: Luft der Vorlage (LF1 a), Laenge nach LF2 a
    const blech::BlechSpiel vorgabe = blech::baueVorgabeAlphorn();
    const Bohrung b = blech::alphorn();
    const Luft luft = vorgabe.luft();
    const auto start = std::chrono::steady_clock::now();
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0, 0.25, luft);
    const double sPole = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::vector<UebertragungsPol> bank;
    for (const UebertragungsPol& p : pole)
        if (p.hz < 6000.0) bank.push_back(p);
    // mit dem Abschluss nach Silva traegt |H| ueber rund 2 kHz weniger Spitzen (Probe S252 mit `Offen`: 125)
    MESSAGE("Pole unter 6 kHz: " << bank.size() << " (bis S292 117 bei 3,422 m und 20 Grad), gesucht in " << sPole << " s");
    CHECK(bank.size() == static_cast<std::size_t>(vorgabe.modalPole));

    // --- Eingangsimpedanz nach RT3 e: alle Pole unter 6 kHz (`modalPoles` 117 des Alphorns), darueber ein Hochpass mit
    // der Ecke beim halben letzten Pol, der im Mittel die genaue Re Z bis 20 kHz traegt
    const std::vector<UebertragungsPol>& unten = bank;
    const auto zGenau = [&](double f) { return eingangsImpedanz(b, f, luft); };
    const double rest = mittlererRealteil(zGenau, unten.back().hz, 20000.0);
    const double ecke = 0.5 * unten.back().hz;
    double kRest = 0.0;
    const Modensumme z = passeResiduenMitHochpass(unten, zGenau, 30.0, unten.back().hz, kRate, rest, ecke, &kRest);
    double wo = 0.0;
    const double klein = kleinsterRealteil(z, 10.0, 24000.0, 2.0, &wo);
    MESSAGE("kleinster Realteil 10 Hz-24 kHz " << klein / 1e6 << " MOhm bei " << wo << " Hz; Durchgriff " << z.durchgriff() / 1e6
                                               << " MOhm; Rest ueber dem Band " << rest / 1e6 << " MOhm, K " << kRest / 1e6
                                               << " MOhm (Probe S274: +0,029 MOhm, Rest 1,692, K 2,0)");
    CHECK(klein >= 0.0);
    CHECK(z.durchgriff() > 0.0);
    // RT3 e: ueber dem letzten Pol liegt Re Z_d im Mittel beim Rest, und zwar bei jeder Rate
    for (const int rate : {44100, 48000, 96000})
    {
        const Modensumme zr = rate == kRate ? z : passeResiduenMitHochpass(unten, zGenau, 30.0, unten.back().hz, rate, rest, ecke);
        const double mittel = mittlererRealteil([&](double f) { return zr.bei(f); }, unten.back().hz + 200.0, 0.45 * rate);
        MESSAGE("Rate " << rate << ": Re Z_d ueber dem Band im Mittel " << mittel / 1e6 << " MOhm");
        CHECK(mittel == doctest::Approx(rest).epsilon(0.05));
    }
    const std::vector<Spitze> genau = spitzenVon([&](double f) { return std::abs(zGenau(f)); }, 30.0, 1060.0);
    const std::vector<Spitze> modal = spitzenVon([&](double f) { return std::abs(z.bei(f)); }, 30.0, 1060.0);
    const Abweichung a = vergleiche(genau, modal, 22);
    MESSAGE("Spitzen 1-22: groesste Abweichung " << a.cent << " Cent, " << a.prozent << " %\n" << a.zeilen);
    CHECK(a.cent <= 5.0);
    CHECK(a.prozent <= 10.0);

    // --- der Kern im Zeitschritt gleich der abgetasteten Form
    {
        ModalKern kern(z);
        std::vector<double> p(std::size_t{1} << 18);
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            const double u = i == 0 ? 1.0 : 0.0;
            p[i] = kern.vorher() + kern.durchgriff() * u;
            kern.nachher(u);
        }
        double groesste = 0.0;
        for (const double f : {46.0, 92.4, 185.0, 370.3, 740.0, 1017.0, 2000.0, 5000.0, 12000.0})
            groesste = std::max(groesste, std::abs(dft(p, f) / abgeschnitten(z, f, p.size()) - 1.0));
        MESSAGE("ModalKern gegen die abgetastete Form: groesste relative Abweichung " << groesste);
        CHECK(groesste < 1e-6);
    }

    // --- Schwelle B / A an den Naturtoenen 2-21 (Lippe D, am Tal je Spitze)
    {
        const SchwellenVergleich v = schwellenBA(zGenau, [&](double f) { return z.bei(f); });
        MESSAGE("Schwelle B/A Naturtoene 2-21: groesster Faktor " << v.faktor << ", Ton " << v.cent << " Cent, fehlend " << v.fehlt
                                                                  << " (Probe S252: 1,03-1,20, 2,6 Cent)\n"
                                                                  << v.zeilen);
        CHECK(v.fehlt == 0);
        CHECK(v.faktor <= 1.25);
        CHECK(v.cent <= 5.0);
    }

    // --- Ausgang nach LR27 a und RT2 a: Bank (Pole bis 6 kHz) und FIR 1024 (bei 48 kHz), gemeinsam an p(1 m)/U nach
    // LR26 a bis 0,47 · Rate
    {
        const AbstrahlungJeFluss ziel(b, kRate, luft);
        const auto t0 = std::chrono::steady_clock::now();
        const Ausgangsfilter aus = passeAusgang(bank, std::cref(ziel), 1024, kRate, 0.47 * kRate);
        const double sAnpassen = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        double bis12 = 0.0, woT = 0.0;
        for (const int nt : {4, 8, 12, 16})
            for (int k = 1; k * nt * kFis <= 12000.0; ++k)
            {
                const double f = k * nt * kFis;
                const double db = 20.0 * std::log10(std::abs(aus.bei(f)) / std::abs(ziel(f)));
                if (std::abs(db) > std::abs(bis12))
                {
                    bis12 = db;
                    woT = f;
                }
            }
        double hoch = 0.0;
        for (double f = 12000.0; f <= 0.47 * kRate; f += 7.0) hoch = std::max(hoch, std::abs(20.0 * std::log10(std::abs(aus.bei(f)) / std::abs(ziel(f)))));
        MESSAGE("Ausgang (LR27 a, RT2 a): Teiltoene der Naturtoene 4, 8, 12, 16 bis 12 kHz groesster Fehler " << bis12 << " dB bei " << woT
                                                                                                    << " Hz; 12-22,56 kHz " << hoch << " dB (Messfall S269 bis 20 kHz: 0,18 / 0,02); angepasst in "
                                                                                                    << sAnpassen << " s");
        CHECK(std::abs(bis12) <= 0.5);
        CHECK(hoch <= 0.5);
        // der Ausgang im Zeitschritt gleich der abgetasteten Form (die Bank nach 2^16 Takten abgeschnitten)
        Rohrausgang zeit(aus);
        std::vector<double> y(std::size_t{1} << 16);
        for (std::size_t i = 0; i < y.size(); ++i) y[i] = zeit.schritt(i == 0 ? 1.0 : 0.0);
        double groesste = 0.0;
        for (const double f : {92.4, 740.0, 2000.0, 4500.0, 9000.0, 15000.0})
        {
            const Komplex form = abgeschnitten(aus.bank, f, y.size()) + firAntwort(aus.fir, f, kRate);
            groesste = std::max(groesste, std::abs(dft(y, f) / form - 1.0));
        }
        MESSAGE("Rohrausgang gegen die abgetastete Form: groesste relative Abweichung " << groesste);
        CHECK(groesste < 1e-6);
    }
}

TEST_CASE("InstrumentModels 34m-7a Abstrahlfilter nach LR26 a: Leistung ueber alle Richtungen, minimalphasig")
{
    const Luft luft;
    // der Faktor: bei kleinem ka 1, geschlossen ueberall 1, nie ueber 1 (die Leistung waechst langsamer als der Monopol)
    const Bohrung posaune = blech::posauneConn88H().rest;
    const std::vector<Komplex> f = abstrahlFaktor(posaune, kRate);
    const auto bin = [&](double hz) { return f[static_cast<std::size_t>(std::lround(hz * static_cast<double>(kFestFft) / kRate))]; };
    MESSAGE("|Faktor| Posaune bei 0,1 / 1 / 2 / 4 / 8 kHz: " << std::abs(bin(100.0)) << " / " << std::abs(bin(1000.0)) << " / " << std::abs(bin(2000.0))
                                                             << " / " << std::abs(bin(4000.0)) << " / " << std::abs(bin(8000.0)));
    CHECK(std::abs(std::abs(bin(100.0)) - 1.0) < 0.01);  // der Betrag; die Phase des minimalphasigen Faktors ist dort klein, nicht null
    CHECK(20.0 * std::log10(std::abs(bin(4000.0))) == doctest::Approx(-12.05).epsilon(0.01));
    Bohrung zu = posaune;
    zu.ende = Abschluss::Geschlossen;
    for (const Komplex& x : abstrahlFaktor(zu, kRate)) CHECK(x == Komplex(1.0, 0.0));

    // das FIR 512 gegen das Ziel iωρ/(4π)·U_Ende·Faktor je p⁺, Teiltoene 1-40 von B♭2 und F3 bis 7 kHz
    for (const auto& [name, g] : {std::pair<std::string, GeteilteBohrung>{"Posaune", blech::posauneConn88H()}, {"Trompete", blech::trompeteSmithWatkins()}})
    {
        const SchleifenFilter sf = schleifenFilterFest(g.rest, g.zylinderRadiusM, g.zylinderLaengeM, kRate, 2048, 512);
        const std::vector<Komplex> faktor = abstrahlFaktor(g.rest, kRate);
        const double zc = luft.dichte * luft.schall / (kPi * g.zylinderRadiusM * g.zylinderRadiusM);
        const auto zielBei = [&](double hz) {
            const Kettenmatrix km = kettenmatrix(g.rest, hz, luft);
            const Komplex zl = abschlussImpedanz(g.rest, hz, luft);
            const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
            const Komplex refl = (z - zc) / (z + zc);
            const Komplex gw = wellenzahl(g.zylinderRadiusM, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
            const Komplex uEnde = (-km.c * (1.0 + refl) + km.a * (1.0 - refl) / zc) * std::exp(-gw * g.zylinderLaengeM);
            const double x = hz * static_cast<double>(kFestFft) / kRate;
            const auto k = static_cast<std::size_t>(x);
            return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) * uEnde *
                   (faktor[k] + (x - static_cast<double>(k)) * (faktor[k + 1] - faktor[k]));
        };
        double fehler = 0.0;
        for (const double grund : {116.54, 174.61})
            for (int k = 1; k <= 40 && k * grund < 7000.0; ++k)
            {
                const double hz = k * grund;
                fehler = std::max(fehler, std::abs(20.0 * std::log10(std::abs(firAntwort(sf.abstrahlung, hz, kRate)) / std::abs(zielBei(hz)))));
            }
        MESSAGE(name << ": FIR 512 an den Teiltoenen bis 7 kHz groesster Fehler " << fehler << " dB (Messfall S269: 0,23 / 0,28)");
        CHECK(fehler <= 0.5);
    }
}

TEST_CASE("InstrumentModels 34m-7a Messfall Abschluss, Ausgangsbank, Abstrahlung (LUMIVIZ_34M7A_MESSUNG)")
{
    const char* ziel = std::getenv("LUMIVIZ_34M7A_MESSUNG");
    if (!ziel || !*ziel)
    {
        MESSAGE("LUMIVIZ_34M7A_MESSUNG=<datei.md> nicht gesetzt — nichts gemessen");
        return;
    }
    std::ofstream md(ziel);
    REQUIRE(md.good());
    const Luft luft;
    md << "# 34m-7a Messfall: Abschluss, Ausgangsbank, Abstrahlung\n\n"
       << "Erzeugt von `test_InstrumentModelsBlechBausteine.cpp` (LUMIVIZ_34M7A_MESSUNG). Alphorn nach `blech::alphorn()`,\n"
       << "Lippe D; A = genaue Eingangsimpedanz, B = 32 Pole mit komplexen Residuen, angepasst bis zum letzten Pol.\n";

    // --- 1. Alphorn mit beiden Abschluessen
    std::vector<UebertragungsPol> poleSilva;
    for (const Abschluss art : {Abschluss::Offen, Abschluss::Unbeflanscht})
    {
        Bohrung b = blech::alphorn();
        b.ende = art;
        const char* name = art == Abschluss::Offen ? "Offen (Levine–Schwinger, kleine ka)" : "Unbeflanscht (Silva u. a. 2009)";
        const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 10000.0);
        if (art == Abschluss::Unbeflanscht) poleSilva = pole;
        md << "\n## 1. Abschluss " << name << "\n\nPole bis 1,5 / 5 / 6 / 8 / 10 kHz:";
        for (const double g : {1500.0, 5000.0, 6000.0, 8000.0, 10000.0})
            md << " " << std::count_if(pole.begin(), pole.end(), [&](const UebertragungsPol& p) { return p.hz < g; });
        md << "\n\nGueten der Pole 16–40:";
        for (std::size_t i = 15; i < 40 && i < pole.size(); ++i) md << " " << std::lround(pole[i].hz) << " Hz Q " << pole[i].q << ";";
        std::vector<UebertragungsPol> unten;
        for (const UebertragungsPol& p : pole)
            if (p.hz < 1500.0) unten.push_back(p);
        const auto zGenau = [&](double f) { return eingangsImpedanz(b, f); };
        const Modensumme z = passeResiduen(unten, zGenau, 30.0, unten.back().hz, kRate);
        double wo = 0.0;
        const double klein = kleinsterRealteil(z, 10.0, 24000.0, 2.0, &wo);
        const Abweichung a = vergleiche(spitzenVon([&](double f) { return std::abs(zGenau(f)); }, 30.0, 1060.0),
                                        spitzenVon([&](double f) { return std::abs(z.bei(f)); }, 30.0, 1060.0), 22);
        const SchwellenVergleich v = schwellenBA(zGenau, [&](double f) { return z.bei(f); });
        md << "\n\nB: kleinster Realteil " << klein / 1e6 << " MOhm bei " << wo << " Hz, Durchgriff " << z.durchgriff() / 1e6
           << " MOhm; Spitzen 1–22 hoechstens " << a.cent << " Cent, " << a.prozent << " %; Schwelle B/A hoechstens Faktor " << v.faktor
           << ", Ton " << v.cent << " Cent, fehlend " << v.fehlt << "\n\n```\n"
           << v.zeilen << "```\n";
        md.flush();
    }

    // --- 2. Ausgangsbank (Silva): Pole bis g, angepasst bis f
    const Bohrung b = blech::alphorn();
    const auto ueb = [&](double f) { return Komplex(0.0, 2.0 * kPi * f) * luft.dichte / (4.0 * kPi) * uebertragungZumEnde(b, f, luft); };
    md << "\n## 2. Ausgangsbank p(1 m)/U = iωρ/(4π)·H, Abschluss nach Silva\n\n"
       << "| Pole bis | angepasst bis | Moden | Teiltoene ≤ 5 kHz | Teiltoene ≤ 8 kHz | Raster 40–5000 Hz rms / groesster | ueber der Anpassung bis 12 kHz | 12–23 kHz |\n"
       << "|---|---|---|---|---|---|---|---|\n";
    for (const auto& [polBis, fitBis] : {std::pair{6000.0, 5200.0}, std::pair{6000.0, 6000.0}, std::pair{8000.0, 5200.0}, std::pair{8000.0, 7200.0},
                                         std::pair{8000.0, 8000.0}, std::pair{10000.0, 8000.0}, std::pair{10000.0, 9200.0}})
    {
        std::vector<UebertragungsPol> teil;
        for (const UebertragungsPol& p : poleSilva)
            if (p.hz < polBis) teil.push_back(p);
        const Modensumme aus = passeResiduen(teil, ueb, 30.0, fitBis, kRate);
        const auto db = [&](double f) { return 20.0 * std::log10(std::abs(aus.bei(f)) / std::abs(ueb(f))); };
        double t5 = 0.0, t8 = 0.0;
        for (const int n : {4, 8, 12, 16})
            for (int k = 1; k * n * kFis <= 8000.0; ++k)
            {
                const double f = k * n * kFis, d = db(f);
                if (f <= 5000.0 && std::abs(d) > std::abs(t5)) t5 = d;
                if (std::abs(d) > std::abs(t8)) t8 = d;
            }
        double rms = 0.0, gross = 0.0;
        int zahl = 0;
        for (double f = 40.0; f <= 5000.0; f += 2.0)
        {
            const double d = db(f);
            rms += d * d;
            gross = std::max(gross, std::abs(d));
            ++zahl;
        }
        double ueber = 0.0, hoch = 0.0;
        for (double f = fitBis; f <= 12000.0; f += 10.0) ueber = std::max(ueber, std::abs(db(f)));
        for (double f = 12000.0; f <= 23000.0; f += 10.0) hoch = std::max(hoch, std::abs(db(f)));
        md << "| " << polBis << " | " << fitBis << " | " << teil.size() << " | " << t5 << " | " << t8 << " | " << std::sqrt(rms / zahl) << " / " << gross
           << " | " << ueber << " | " << hoch << " |\n";
        md.flush();
    }

    // --- 3. Abstrahlung: Leistung ueber alle Richtungen gegen den Monopol aus U_Ende, je Abschluss
    md << "\n## 3. Abstrahlung: Leistung (ρc·Re Z_L·|U|²/2 über alle Richtungen, in 1 m) gegen den Monopol ωρ|U|/(4π)\n\n"
       << "Verhaeltnis der Pegel in dB, 4πc·Re Z_L/(ρω²), am Radius des Endes.\n\n| Instrument | Abschluss | 0,5 | 1 | 2 | 4 | 8 | 12 kHz |\n|---|---|---|---|---|---|---|---|\n";
    const std::pair<const char*, double> enden[3] = {{"Posaune (108,6 mm)", 0.10860}, {"Trompete (63,5 mm)", 0.063502}, {"Alphorn (89,5 mm)", 0.0895}};
    for (const auto& [name, r] : enden)
        for (const Abschluss art : {Abschluss::Offen, Abschluss::Unbeflanscht})
        {
            Bohrung e;
            e.abschnitte = {{0.1, r, r}};
            e.ende = art;
            md << "| " << name << " | " << (art == Abschluss::Offen ? "Offen" : "Silva") << " |";
            for (const double f : {500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0})
            {
                const double w = 2.0 * kPi * f;
                md << " " << 10.0 * std::log10(4.0 * kPi * luft.schall * abschlussImpedanz(e, f, luft).real() / (luft.dichte * w * w)) << " |";
            }
            md << "\n";
        }
    md.flush();

    // --- 4. Abstrahlfilter der Schleife: Monopol gegen Leistung (LR26 a), je FIR 512 gegen das eigene Ziel
    const std::size_t n = kFestFft;
    const auto aDb = [](double f) {
        const double f2 = f * f;
        const double ra = 12194.0 * 12194.0 * f2 * f2 /
                          ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
        return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
    };
    md << "\n## 4. Abstrahlfilter der Schleife (Zug zu bzw. Ventile offen), FIR 512 gegen das eigene Ziel\n\n"
       << "Ziel je p⁺ am Ende des Zylinders: Monopol iωρ/(4π)·U_Ende; Leistung = Monopol mal `abstrahlFaktor` (minimalphasig,\n"
       << "Betrag √(4πc·Re Z_L/(ρω²)), LR26 a). Teiltoene 1–40 von B♭2 und F3 (bis 7 kHz): groesster Fehler des FIR in dB.\n"
       << "Pegel A eines Tons 233,08 Hz (Teiltoene bis 12 kHz, Fluss bis Eck flach, dann −6 / −12 dB je Oktave): gegen heute\n"
       << "(Abschluss `Offen`, Monopol, wie `schleifenFilter`).\n\n"
       << "| Instrument | Ziel | FIR 512 an den Teiltoenen | Pegel A Eck 700 Hz −6 / −12 | Eck 1500 Hz −6 / −12 | Eck 2500 Hz −6 / −12 |\n"
       << "|---|---|---|---|---|---|\n";
    const std::pair<const char*, GeteilteBohrung> schleifen[2] = {{"Posaune", blech::posauneConn88H()}, {"Trompete", blech::trompeteSmithWatkins()}};
    for (const auto& [name, g] : schleifen)
    {
        const double zc = luft.dichte * luft.schall / (kPi * g.zylinderRadiusM * g.zylinderRadiusM);
        /// U_Ende je p⁺ mit den Verlusten des Zylinders, je Abschluss.
        const auto uEnde = [&](const Bohrung& rest, double hz) {
            const Kettenmatrix km = kettenmatrix(rest, hz, luft);
            const Komplex zl = abschlussImpedanz(rest, hz, luft);
            const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
            const Komplex refl = (z - zc) / (z + zc);
            const Komplex p1 = 1.0 + refl, u1 = (1.0 - refl) / zc;
            const Komplex gw = wellenzahl(g.zylinderRadiusM, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
            return (-km.c * p1 + km.a * u1) * std::exp(-gw * g.zylinderLaengeM);
        };
        Bohrung heute = g.rest;
        heute.ende = Abschluss::Offen;
        const std::vector<Komplex> faktor = abstrahlFaktor(g.rest, kRate);
        std::vector<Komplex> mono(n / 2 + 1), alt(n / 2 + 1), leistung(n / 2 + 1);
        for (std::size_t k = 0; k <= n / 2; ++k)
        {
            const double hz = std::max(1e-3, static_cast<double>(k) * kRate / static_cast<double>(n));
            const Komplex iw(0.0, 2.0 * kPi * hz * luft.dichte / (4.0 * kPi));
            mono[k] = iw * uEnde(g.rest, hz);
            alt[k] = iw * uEnde(heute, hz);
            leistung[k] = mono[k] * faktor[k];
        }
        for (auto* x : {&mono, &alt, &leistung})
        {
            (*x)[0] = 0.0;
            (*x)[n / 2] = (*x)[n / 2].real();
        }
        const auto amBin = [&](const std::vector<Komplex>& s, double hz) {
            const double x = hz * static_cast<double>(n) / kRate;
            const auto k = static_cast<std::size_t>(x);
            return s[k] + (x - static_cast<double>(k)) * (s[k + 1] - s[k]);
        };
        for (const auto& [zname, s] : {std::pair<const char*, const std::vector<Komplex>*>{"Monopol (Silva)", &mono}, {"Leistung (Silva)", &leistung}})
        {
            const std::vector<double> h = firFest(*s, n, 512);
            double fehler = 0.0;
            for (const double grund : {116.54, 174.61})
                for (int k = 1; k <= 40 && k * grund < 7000.0; ++k)
                {
                    const double f = k * grund;
                    fehler = std::max(fehler, std::abs(20.0 * std::log10(std::abs(firAntwort(h, f, kRate)) / std::abs(amBin(*s, f)))));
                }
            md << "| " << name << " | " << zname << " | " << fehler << " |";
            for (const double eck : {700.0, 1500.0, 2500.0})
                for (const double abfall : {6.0, 12.0})
                {
                    double neu = 0.0, vorher = 0.0;
                    for (int k = 1; k * 233.08 < 12000.0; ++k)
                    {
                        const double f = k * 233.08;
                        const double u2 = f <= eck ? 1.0 : std::pow(10.0, -0.1 * abfall * std::log2(f / eck));
                        const double w = u2 * std::pow(10.0, 0.1 * aDb(f));
                        neu += w * std::norm(amBin(*s, f));
                        vorher += w * std::norm(amBin(alt, f));
                    }
                    md << " " << 10.0 * std::log10(neu / vorher) << (abfall == 6.0 ? " /" : " |");
                }
            md << "\n";
            md.flush();
        }
    }

    // --- 5. Ausgang des Alphorns: Bank (Pole bis 6 kHz) und FIR gemeinsam angepasst bis 20 kHz (LR27 a)
    md << "\n## 5. Ausgang des Alphorns: Bank (Pole bis 6 kHz) und FIR gemeinsam, angepasst 30 Hz–20 kHz (relativ)\n\n"
       << "| Ziel | FIR | Teiltoene ≤ 5 kHz | Teiltoene ≤ 12 kHz | Raster 40–12000 Hz rms / groesster | 12–20 kHz groesster | Multiplikationen je Takt |\n"
       << "|---|---|---|---|---|---|---|\n";
    std::vector<UebertragungsPol> bank;
    for (const UebertragungsPol& p : poleSilva)
        if (p.hz < 6000.0) bank.push_back(p);
    const AbstrahlungJeFluss leistungAlp(b, kRate, luft);
    for (const bool alsLeistung : {false, true})
    {
        const std::function<Komplex(double)> zielAlp = alsLeistung ? std::function<Komplex(double)>(std::cref(leistungAlp)) : std::function<Komplex(double)>(ueb);
        for (const std::size_t taps : {std::size_t{256}, std::size_t{512}, std::size_t{1024}})
        {
            const Ausgangsfilter aus = passeAusgang(bank, zielAlp, taps, kRate);
            const auto db = [&](double f) { return 20.0 * std::log10(std::abs(aus.bei(f)) / std::abs(zielAlp(f))); };
            double t5 = 0.0, t12 = 0.0;
            for (const int nt : {4, 8, 12, 16})
                for (int k = 1; k * nt * kFis <= 12000.0; ++k)
                {
                    const double f = k * nt * kFis, d = db(f);
                    if (f <= 5000.0) t5 = std::max(t5, std::abs(d));
                    t12 = std::max(t12, std::abs(d));
                }
            double rms = 0.0, gross = 0.0, hoch = 0.0;
            int zahl = 0;
            for (double f = 40.0; f <= 12000.0; f += 7.0)
            {
                const double d = db(f);
                rms += d * d;
                gross = std::max(gross, std::abs(d));
                ++zahl;
            }
            for (double f = 12000.0; f <= 20000.0; f += 7.0) hoch = std::max(hoch, std::abs(db(f)));
            md << "| " << (alsLeistung ? "Leistung" : "Monopol") << " | " << taps << " | " << t5 << " | " << t12 << " | " << std::sqrt(rms / zahl) << " / "
               << gross << " | " << hoch << " | " << 8 * bank.size() + taps << " |\n";
            md.flush();
        }
    }
    MESSAGE("geschrieben: " << ziel);
}

TEST_CASE("InstrumentModels 34m-7b Messfall Ladezeit des Alphorns (LUMIVIZ_34M7B_LADEZEIT)")
{
    const char* an = std::getenv("LUMIVIZ_34M7B_LADEZEIT");
    if (!an || !*an)
    {
        MESSAGE("LUMIVIZ_34M7B_LADEZEIT=1 nicht gesetzt — nichts gemessen");
        return;
    }
    const Bohrung b = blech::alphorn();
    struct Lauf
    {
        double pole = 0.0, residuen = 0.0, ausgang = 0.0;
        Modensumme z;
        Ausgangsfilter aus;
    };
    const auto lauf = [&](unsigned threads) {
        setzePoolHoechstens(threads);
        Lauf l;
        auto t = std::chrono::steady_clock::now();
        const auto bisher = [&] {
            const auto jetzt = std::chrono::steady_clock::now();
            const double s = std::chrono::duration<double>(jetzt - t).count();
            t = jetzt;
            return s;
        };
        const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0);
        l.pole = bisher();
        std::vector<UebertragungsPol> unten;
        for (const UebertragungsPol& p : pole)
            if (p.hz < 1500.0) unten.push_back(p);
        l.z = passeResiduen(unten, [&](double f) { return eingangsImpedanz(b, f); }, 30.0, unten.back().hz, kRate);
        l.residuen = bisher();
        const AbstrahlungJeFluss ziel(b, kRate);
        l.aus = passeAusgang(pole, std::cref(ziel), 1024, kRate);
        l.ausgang = bisher();
        setzePoolHoechstens(0);
        return l;
    };
    const Lauf eins = lauf(1), viele = lauf(kPoolHoechstens);
    MESSAGE("Ladezeit Alphorn auf 1 Thread: Pole " << eins.pole << " s, Residuen " << eins.residuen << " s, Ausgang " << eins.ausgang << " s, zusammen "
                                                 << eins.pole + eins.residuen + eins.ausgang << " s");
    MESSAGE("auf " << kPoolHoechstens << " Threads: Pole " << viele.pole << " s, Residuen " << viele.residuen << " s, Ausgang " << viele.ausgang
                   << " s, zusammen " << viele.pole + viele.residuen + viele.ausgang << " s");
    CHECK(eins.z.gewicht == viele.z.gewicht);
    CHECK(eins.aus.bank.gewicht == viele.aus.bank.gewicht);
    CHECK(eins.aus.fir == viele.aus.fir);
}
