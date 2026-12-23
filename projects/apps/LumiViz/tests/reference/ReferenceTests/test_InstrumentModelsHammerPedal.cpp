/**
 ****************************************************************************************
 * @file   test_InstrumentModelsHammerPedal.cpp
 * @brief  Kern `hammerString`, Stufe 31f: Una corda, Sostenuto und halbes Pedal am Fluegel
 *         (docs/audio/Spielweisen_Konzept.md §4.1, UF10 a, UF11 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Engine.
 *
 * - Una corda: die erste Saite des Chors bekommt keinen Stoss, der Hammer sieht N − 1 Saiten (Σ Anteil · Auslenkung
 *   der getroffenen = 1/(N − 1)); eine Einzelsaite und eine Spur, die nicht getreten ist, Bit fuer Bit wie ohne.
 * - Am Ton: Anschlag leiser und laenger im Kontakt, der Nachklang staerker (Weinreich 1977; Tan u. a. ICA 2019).
 * - Ueber die Planung der App: die Spur `unaCorda` setzt den Zustand je Anschlag, der Klang heisst anders.
 * - Sostenuto: die beim Treten gehaltene Note klingt ungedaempft weiter, die spaetere wird gedaempft.
 * - Halbes Pedal (S306, HP7-2 a, HP7-3 a): Stufe 0 und frei Bit fuer Bit wie ohne Verlauf; die Abklingzeiten an G3 gegen
 *   Lehtonen, Askenfelt u. Vaelimaeki 2009, Abb. 3, gemessen wie dort
 *   (`docs/modellierung/hammer-saite/proben/2026-12-23_S305_halbpedal_abklingzeiten.py`).
 * - `LUMIVIZ_UNA_MESSUNG=1` (S307, 31i-4): Kontakt, Kraft und Teiltoene mit und ohne Una corda im Diskant, nur Zahlen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/hammer/HammerKern.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Pedalplan.hpp"

#include "FluegelSchicht.hpp"

#include <QString>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::hammer;

namespace
{

constexpr int kRate = 48000;

HammerAnschlag anschlag(int taste, int stufe = -8)
{
    HammerAnschlag a;
    a.taste = taste;
    a.hz = 440.0 * std::exp2((taste - 69) / 12.0);
    a.stufe = stufe;
    a.halten = 10 * kRate;
    a.rate = kRate;
    return a;
}

double pegelDb(const std::vector<float>& x, double vonS, double bisS)
{
    const auto von = static_cast<std::size_t>(vonS * kRate);
    const auto bis = std::min(x.size(), static_cast<std::size_t>(bisS * kRate));
    double summe = 0.0;
    for (std::size_t i = von; i < bis; ++i) summe += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(summe / static_cast<double>(bis - von) + 1e-30);
}

/// Ein Takt des Fluegels, 120 BPM: ein Schritt sind 125 ms.
lumi::loop::Loop fluegelLoop(std::vector<lumi::loop::Note> noten)
{
    using namespace lumi::loop;
    Loop loop;
    Muster m;
    m.name = QStringLiteral("P");
    m.art = MusterArt::Instrument;
    m.takte = 1;
    m.instrument = QStringLiteral("probe");
    m.noten = std::move(noten);
    loop.muster = {m};
    loop.kanaele = {Kanal{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.richte();
    return loop;
}

lumi::loop::Instrument fluegel()
{
    lumi::loop::Instrument i;
    i.name = QStringLiteral("probe");
    i.schichten = {fluegeltest::fluegelSchicht()};
    return i;
}

}  // namespace

TEST_CASE("InstrumentModels 31f Una corda: der Hammer trifft N - 1 Saiten und sieht ihre Masse (UF11 a)")
{
    CHECK(stossUnaCorda(1, 0.3).empty());
    CHECK(stossUnaCorda(2, 0.3) == std::vector<double>{0.0, 1.0});
    CHECK(stossUnaCorda(3, 0.0) == std::vector<double>{0.0, 1.0, 1.0});
    CHECK(stossUnaCorda(3, 0.25) == std::vector<double>{0.0, 1.0, 0.75});

    const double mitte = 2.0 * std::numbers::pi * 261.6;
    for (const int n : {2, 3})
        for (const double cent : {kUnaCordaCentMin, 0.3, 1.5})
            for (const double gamma : {0.0, 0.4})
            {
                CAPTURE(n);
                CAPTURE(cent);
                CAPTURE(gamma);
                std::vector<double> omega;
                for (int j = 0; j < n; ++j) omega.push_back(mitte * std::exp2(cent * (static_cast<double>(j) / (n - 1) - 0.5) / 1200.0));
                std::complex<double> hammer(0.0, 0.0);
                std::complex<double> steg(0.0, 0.0);
                for (const EbenenMode& m : ebenenModen(omega, 0.2, gamma, 0.4, 0.8, 0.1, stossUnaCorda(n, 0.0)))
                {
                    hammer += m.anteil * getroffeneAuslenkung(m, n, gamma);
                    steg += m.anteil;
                }
                CHECK(std::abs(hammer - 1.0 / (n - 1)) < 1e-3);  // die Masse von N − 1 Saiten
                CHECK(std::abs(steg - 1.0) < 1e-3);              // die ganze Kraft des Hammers erreicht den Steg
            }
}

TEST_CASE("InstrumentModels 31f Una corda am Ton: leiser im Anschlag, staerker im Nachklang")
{
    const HammerSaite& s = hammerSaiteVorgabe();
    // eine Einzelsaite: Bit fuer Bit wie ohne
    REQUIRE(chorAn(s, 24) == 1);
    HammerAnschlag bass = anschlag(24);
    std::vector<float> ohne, mit;
    rechneHammerTon(s, bass, ohne, kRate);
    bass.unaCorda = true;
    rechneHammerTon(s, bass, mit, kRate);
    CHECK(ohne == mit);

    for (const int taste : {55, 60, 72})
    {
        CAPTURE(taste);
        REQUIRE(chorAn(s, taste) == 3);
        HammerAnschlag a = anschlag(taste);
        HammerMessung mo, mu;
        rechneHammerTon(s, a, ohne, 3 * kRate, &mo);
        a.unaCorda = true;
        rechneHammerTon(s, a, mit, 3 * kRate, &mu);
        const double vorn = pegelDb(mit, 0.0, 0.3) - pegelDb(ohne, 0.0, 0.3);
        const double spaet = pegelDb(mit, 2.0, 3.0) - pegelDb(ohne, 2.0, 3.0);
        MESSAGE("Taste " << taste << ": Anschlag " << vorn << " dB, 2 bis 3 s " << spaet << " dB, Kontakt " << mo.kontaktS * 1e3 << " / "
                         << mu.kontaktS * 1e3 << " ms");
        CHECK(vorn < -0.5);
        CHECK(vorn > -5.0);
        CHECK(spaet > 0.5);
        CHECK(mu.kontaktS > mo.kontaktS);
        CHECK(mu.kraftSpitzeN < mo.kraftSpitzeN);
    }
}

TEST_CASE("InstrumentModels S307 Una corda im Diskant: Messung (LUMIVIZ_UNA_MESSUNG)")
{
    if (qEnvironmentVariable("LUMIVIZ_UNA_MESSUNG") != QStringLiteral("1"))
    {
        MESSAGE("LUMIVIZ_UNA_MESSUNG=1 meldet je Taste und Stufe Teiltoene und Kraftspektrum mit und ohne Una corda");
        return;
    }
    const HammerSaite& s = hammerSaiteVorgabe();
    // Betrag des Spektrums bei f ueber die ersten `n` Werte, dB
    const auto betrag = [](const auto& x, std::size_t n, double hz, double rate) {
        std::complex<double> z(0.0, 0.0);
        n = std::min(n, x.size());
        for (std::size_t i = 0; i < n; ++i) z += static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate);
        return 20.0 * std::log10(std::abs(z) / rate + 1e-30);
    };
    for (const int taste : {60, 72, 78, 81, 84, 87, 90, 96})
        for (const int stufe : {-20, -8, 0})
        {
            HammerAnschlag a = anschlag(taste, stufe);
            HammerMessung mo, mu;
            mo.mitKraftVerlauf = mu.mitKraftVerlauf = true;
            std::vector<float> ohne, mit;
            rechneHammerTon(s, a, ohne, kRate / 2, &mo);
            a.unaCorda = true;
            rechneHammerTon(s, a, mit, kRate / 2, &mu);
            std::string zeile;
            for (const TeiltonModen& t : hammerTeiltonModen(s, a))
            {
                if (t.teilton > 4) break;
                const double fein = static_cast<double>(kRate) * a.ueberabtastung;
                const auto z1 = [](double v) { return QString::number(v, 'f', 1).toStdString(); };
                zeile += " | k" + std::to_string(t.teilton) + " Kraft " + z1(betrag(mo.kraftN, mo.kraftN.size(), t.hz, fein)) + " -> " +
                         z1(betrag(mu.kraftN, mu.kraftN.size(), t.hz, fein)) + ", Ton " +
                         z1(betrag(mit, kRate / 5, t.hz, kRate) - betrag(ohne, kRate / 5, t.hz, kRate));
            }
            MESSAGE(taste << " Stufe " << stufe << ": Kontakt x f1 " << mo.kontaktS * a.hz << " -> " << mu.kontaktS * a.hz << zeile);
        }
}

TEST_CASE("InstrumentModels 31f Una corda ueber die Spur: am Beginn der Note, nicht getreten wie ohne")
{
    const std::shared_ptr<const Tonkern> kern = kerne().erzeuge(kKernName, werteAus(hammerSaiteVorgabe()));
    REQUIRE(kern);
    const Tonauftrag ohne = einzelnote(60, 261.6255653005986, -8, kRate / 2, kRate, kRate);
    std::vector<float> normal, ton;
    kern->rechne(ohne, normal);
    Tonauftrag nicht = ohne;
    nicht.spuren.push_back(Spur{std::string(kSpurUnaCorda), {{0, 0.0}}});
    kern->rechne(nicht, ton);
    CHECK(ton == normal);
    Tonauftrag una = ohne;
    una.spuren.push_back(Spur{std::string(kSpurUnaCorda), {{0, 1.0}}});
    CHECK(anschlagAus(una, Pedalwerte{}).unaCorda);
    kern->rechne(una, ton);
    CHECK(ton != normal);
}

namespace
{

/// Der Pegel je 20 ms ab dem Loslassen in dB gegen die 20 ms davor, ohne Gleichanteil.
std::vector<double> pegelNachLoslassen(const std::vector<float>& x, std::int64_t los, double dauerS)
{
    const auto breite = static_cast<std::size_t>(kRate / 50);
    const auto db = [&](std::size_t ab) {
        double mittel = 0.0, quadrat = 0.0;
        for (std::size_t i = ab; i < ab + breite; ++i) mittel += i < x.size() ? x[i] : 0.0;
        mittel /= static_cast<double>(breite);
        for (std::size_t i = ab; i < ab + breite; ++i) quadrat += std::pow((i < x.size() ? x[i] : 0.0) - mittel, 2.0);
        return 10.0 * std::log10(quadrat / static_cast<double>(breite) + 1e-30);
    };
    const double bezug = db(static_cast<std::size_t>(los) - breite);
    std::vector<double> pegel;
    for (std::size_t k = 0; k < static_cast<std::size_t>(dauerS * 50.0); ++k) pegel.push_back(db(static_cast<std::size_t>(los) + k * breite) - bezug);
    return pegel;
}

/// Die Zeit fuer 60 dB aus der Ausgleichsgeraden zwischen `von` und `bis` (s nach dem Loslassen), hoechstens bis `boden` dB.
double zeitFuer60(const std::vector<double>& pegel, double von, double bis, double boden = -1e9)
{
    double n = 0.0, st = 0.0, sp = 0.0, stt = 0.0, stp = 0.0;
    for (std::size_t k = 0; k < pegel.size(); ++k)
    {
        const double t = 0.02 * static_cast<double>(k + 1);
        if (t < von - 1e-9 || t > bis + 1e-9) continue;
        n += 1.0;
        st += t;
        sp += pegel[k];
        stt += t * t;
        stp += t * pegel[k];
        if (pegel[k] < boden) break;
    }
    REQUIRE(n >= 3.0);
    return -60.0 / ((n * stp - st * sp) / (n * stt - st * st));
}

/// G3 bei Stufe −8, 1 s gehalten, dann der Daempfer auf `stufe`; 2,5 s danach.
std::vector<float> halbesPedal(int stufe)
{
    HammerAnschlag a = anschlag(55);
    a.halten = kRate;
    a.daempfer = {{kRate, stufe}};
    std::vector<float> ton;
    rechneHammerTon(hammerSaiteVorgabe(), a, ton, 7 * kRate / 2);
    return ton;
}

}  // namespace

TEST_CASE("InstrumentModels S306 halbes Pedal: die Stuecke des Daempfers (HP7-2 a)")
{
    HammerAnschlag a = anschlag(55);
    a.halten = 1000;
    const std::int64_t b = std::llround(kBeruehrungS * kRate);
    const auto stuecke = [&](std::vector<DaempferPunkt> punkte) {
        a.daempfer = std::move(punkte);
        return daempferStuecke(a);
    };
    const double halb = daempferAnteil(8, false);
    CHECK(halb == doctest::Approx(std::pow(0.5, 2.5)));
    CHECK(daempferAnteil(8, true) == 0.5);
    CHECK(daempferAnteil(0, true) == 1.0);
    CHECK(daempferAnteil(0, false) == 1.0);
    CHECK(daempferAnteil(kDaempferStufen, true) == 0.0);

    CHECK(stuecke({}) == std::vector<DaempferStueck>{{0, 0.0}, {1000, 1.0}});
    CHECK(stuecke({{1000, 0}}) == stuecke({}));
    CHECK(stuecke({{1000, 16}}) == std::vector<DaempferStueck>{{0, 0.0}});
    CHECK(stuecke({{1000, 8}}) == std::vector<DaempferStueck>{{0, 0.0}, {1000, 0.5}, {1000 + b, halb}});
    // die Stufe von davor gilt ab dem Loslassen
    CHECK(stuecke({{0, 8}}) == stuecke({{1000, 8}}));
    // ein Wechsel zwischen zwei Stufen unter frei beginnt keine Beruehrung, einer in ihr aendert ihren Anteil
    CHECK(stuecke({{1000, 8}, {40000, 4}}).back() == DaempferStueck{40000, daempferAnteil(4, false)});
    CHECK(stuecke({{1000, 8}, {2000, 4}}) ==
          std::vector<DaempferStueck>{{0, 0.0}, {1000, 0.5}, {2000, 0.75}, {1000 + b, daempferAnteil(4, false)}});
    // frei und wieder darunter: eine neue Beruehrung
    CHECK(stuecke({{1000, 8}, {40000, 16}, {50000, 8}}) ==
          std::vector<DaempferStueck>{{0, 0.0}, {1000, 0.5}, {1000 + b, halb}, {40000, 0.0}, {50000, 0.5}, {50000 + b, halb}});
    // ohne Daempfer immer frei
    a.gedaempft = false;
    CHECK(stuecke({{1000, 0}}) == std::vector<DaempferStueck>{{0, 0.0}});
}

TEST_CASE("InstrumentModels S306 halbes Pedal am Ton: Stufe 0 und frei Bit fuer Bit wie bisher, auch ueber die Spur")
{
    const HammerSaite& s = hammerSaiteVorgabe();
    for (const int taste : {28, 55, 84})
    {
        CAPTURE(taste);
        HammerAnschlag a = anschlag(taste);
        a.halten = kRate / 2;
        std::vector<float> ohne, mit;
        rechneHammerTon(s, a, ohne, 2 * kRate);
        const std::int64_t nach = hammerNachklang(s, a, 30LL * kRate);
        a.daempfer = {{kRate / 2, 0}};
        rechneHammerTon(s, a, mit, 2 * kRate);
        CHECK(ohne == mit);
        CHECK(hammerNachklang(s, a, 30LL * kRate) == nach);

        a.daempfer = {{kRate / 2, kDaempferStufen}};
        rechneHammerTon(s, a, mit, 2 * kRate);
        const std::int64_t nachFrei = hammerNachklang(s, a, 30LL * kRate);
        a.daempfer.clear();
        a.gedaempft = false;
        rechneHammerTon(s, a, ohne, 2 * kRate);
        CHECK(ohne == mit);
        CHECK(hammerNachklang(s, a, 30LL * kRate) == nachFrei);
    }

    const std::shared_ptr<const Tonkern> kern = kerne().erzeuge(kKernName, werteAus(s));
    REQUIRE(kern);
    Tonauftrag auftrag = einzelnote(60, 261.6255653005986, -8, kRate / 2, kRate, kRate);
    std::vector<float> normal, ton;
    kern->rechne(auftrag, normal);
    const Frames nach = kern->nachklang(auftrag, 30 * kRate);
    auftrag.spuren = {Spur{std::string(kSpurDaempfer), {{kRate / 2, 0.0}}}};
    kern->rechne(auftrag, ton);
    CHECK(ton == normal);
    CHECK(kern->nachklang(auftrag, 30 * kRate) == nach);
    // der erste Punkt ist das Loslassen: vor dem Ende der Note, der Nachklang zaehlt weiter ab ihrem Ende
    auftrag.spuren = {Spur{std::string(kSpurDaempfer), {{kRate / 4, 0.0}}}};
    CHECK(anschlagAus(auftrag, Pedalwerte{}).halten == kRate / 4);
    CHECK(kern->nachklang(auftrag, 30 * kRate) == std::max<Frames>(1, nach - kRate / 4));
    // die Stufe in 16 Schritten; eine Taste ohne Daempfer hoert nicht auf die Spur
    auftrag.spuren = {Spur{std::string(kSpurDaempfer), {{kRate / 2, 0.51}}}};
    CHECK(anschlagAus(auftrag, Pedalwerte{}).daempfer == std::vector<DaempferPunkt>{{kRate / 2, 8}});
    const Daempfergesetz gesetz = kernTyp().daempferAus(werteAus(s));
    CHECK(gesetz(kUngedaempftAbVorgabe, 0) == 0.0);
    CHECK(gesetz(55, 0) < gesetz(55, 8));
    CHECK(gesetz(55, 8) < gesetz(55, 16));
}

TEST_CASE("InstrumentModels S306 halbes Pedal an G3: die Abklingzeiten nach Lehtonen u. a. 2009, Abb. 3")
{
    double vorige = 0.0;
    for (const int stufe : {0, 4, 8, 12, 16})
    {
        CAPTURE(stufe);
        const std::vector<double> pegel = pegelNachLoslassen(halbesPedal(stufe), kRate, 2.4);
        const double danach = zeitFuer60(pegel, 0.2, 2.4, -50.0);
        const double beruehrung = zeitFuer60(pegel, 0.02, 0.18);
        MESSAGE("Stufe " << stufe << ": Beruehrung " << beruehrung << " s, danach " << danach << " s fuer 60 dB");
        CHECK(danach > vorige);
        vorige = danach;
        if (stufe == 8) CHECK(beruehrung < danach);
    }
    struct Messung
    {
        int stufe;
        double sekunden;
    };
    for (const Messung m : {Messung{7, 1.71}, Messung{10, 3.18}, Messung{12, 6.47}})
    {
        CAPTURE(m.stufe);
        const double danach = zeitFuer60(pegelNachLoslassen(halbesPedal(m.stufe), kRate, 2.4), 0.2, 2.4, -50.0);
        MESSAGE("Stufe " << m.stufe << ": " << danach << " s, gemessen " << m.sekunden << " s");
        CHECK(danach < 1.5 * m.sekunden);
        CHECK(danach > m.sekunden / 1.5);
    }
}

TEST_CASE("Loop 31f Una corda in der Planung: der Zustand je Anschlag, im Namen des Tons")
{
    using namespace lumi::loop;
    const InstrumentAuskunft auskunft = auskunftVon(fluegel());
    CHECK(std::any_of(auskunft.schalter.begin(), auskunft.schalter.end(), [](const KernSchalter& k) { return k.name == QStringLiteral("unaCorda"); }));
    // zwei gleiche Noten, das Pedal ab Schritt 8
    Loop loop = fluegelLoop({Note{0, 4, 60}, Note{8, 4, 60}});
    loop.muster.front().zeitspuren.schalter = {SchalterSpur{QStringLiteral("unaCorda"), {{8.0, 1.0}}}};
    loop.richte();
    const Muster& m = loop.muster.front();
    const QString erster = tonKlang(tonImClip(loop, m, 1, 0, 0, auskunft));
    const QString zweiter = tonKlang(tonImClip(loop, m, 1, 0, 1, auskunft));
    CHECK_FALSE(erster.contains(QStringLiteral("unaCorda")));
    CHECK(zweiter.contains(QStringLiteral("unaCorda=1")));
}

TEST_CASE("Loop 31f Sostenuto am Fluegel: die beim Treten gehaltene Note klingt weiter, die spaetere nicht")
{
    using namespace lumi::loop;
    const Instrument instrument = fluegel();
    const InstrumentAuskunft auskunft = auskunftVon(instrument);
    // C4 klingt beim Treten (Schritt 2), G4 kommt danach; beide 2 Schritte nach ihrem Anfang bzw. bei 4 losgelassen
    Loop loop = fluegelLoop({Note{0, 4, 60}, Note{4, 2, 67}});
    std::vector<lumi::loop::SpurPunkt> tritt{{2.0, 1.0}, {12.0, 0.0}};
    stufeAlsLinie(tritt);
    loop.muster.front().zeitspuren.von(Steuerspur::Sostenuto) = tritt;
    loop.richte();
    const Muster& m = loop.muster.front();
    const TonAngabe gehalten = tonImClip(loop, m, 1, 0, 0, auskunft);
    const TonAngabe spaeter = tonImClip(loop, m, 1, 0, 1, auskunft);
    CHECK(gehalten.dauerMs == 1500);
    CHECK(spaeter.dauerMs == 250);

    // am Klang: das C4 faellt zwischen 0,6 s und 1,4 s nur wie eine freie Saite, das gedaempfte G4 ist da still
    const auto links = [&](const TonAngabe& ton) {
        const Klang k = rendereTon(instrument, ton, kRate);
        std::vector<float> x(k.daten.size() / 2);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = k.daten[2 * i];
        x.resize(2 * static_cast<std::size_t>(kRate), 0.0f);
        return x;
    };
    const std::vector<float> c = links(gehalten);
    const std::vector<float> g = links(spaeter);
    CHECK(pegelDb(c, 1.2, 1.4) - pegelDb(c, 0.3, 0.5) > -20.0);
    CHECK(pegelDb(c, 1.85, 1.95) - pegelDb(c, 1.2, 1.4) < -30.0);  // nach dem Loslassen gedaempft
    CHECK(pegelDb(g, 1.2, 1.4) - pegelDb(g, 0.05, 0.2) < -60.0);
}
