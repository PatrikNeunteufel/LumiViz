/**
 ****************************************************************************************
 * @file   test_InstrumentModelsHammerPedal.cpp
 * @brief  Kern `hammerString`, Stufe 31f: Una corda und Sostenuto am Fluegel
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
