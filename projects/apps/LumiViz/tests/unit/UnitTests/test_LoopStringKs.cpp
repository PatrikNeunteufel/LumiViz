/**
 ****************************************************************************************
 * @file   test_LoopSaiteKs.cpp
 * @brief  Saiteninstrumente, Stufe 23c: die Saite *Extended KS* — gemessen am
 *         gerechneten Ton (docs/audio/Saiten_Konzept.md; Entscheide Patrik S132:
 *         S-K1 a + b, S-K2 b, S-K3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Jeder Regler hat eine bekannte Wirkung,
 * und die wird gemessen: die Tonhoehe, Ring time (der Grundton faellt in dieser Zeit
 * um 60 dB, gleich bei jeder Tonhoehe), Pluck position (bei einem Viertel fehlt der
 * vierte Teilton), High damping und Pluck (die Hoehen), Stiffness (die Obertoene
 * liegen hoeher), String variation (eine tiefe Saite ist dunkler). *Classic* bleibt,
 * wie sie war. `LUMIVIZ_23C_WAV=<Ordner>` legt Hoerproben ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/StringSets.hpp"

#include "StringMeasurement.hpp"  // betrag, spitze, cent, db, teilton

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

using namespace saitentest;
constexpr int kRate = kSaitenRate;

/// Ein Instrument mit einer Saite *Extended KS*; `stelle` aendert die Schicht.
template <class F>
Instrument ksSaite(F stelle)
{
    Instrument instrument;
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::ExtendedKs;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 6.0;
    stelle(s);
    return instrument;
}
Instrument ksSaite()
{
    return ksSaite([](Layer&) {});
}

}  // namespace

TEST_CASE("Loop Saite KS: die Datei — die Regler nur an einer Saite Extended KS, Classic wie bisher")
{
    Instrument ks = ksSaite([](Layer& s) {
        s.pluckPosition = 0.2;
        s.pluckHardness = 0.3;
        s.ringSeconds = 2.5;
        s.highDamping = 0.6;
        s.stiffness = 0.4;
        s.stringVariation = 0.7;
    });
    const QJsonObject json = alsJson(ks);
    const QJsonObject schicht = json.value(QStringLiteral("layers")).toArray().at(0).toObject();
    CHECK(schicht.value(QStringLiteral("stringModel")).toString() == QStringLiteral("extendedKS"));
    CHECK(schicht.value(QStringLiteral("pluckPosition")).toDouble() == 0.2);
    CHECK(schicht.value(QStringLiteral("ringTime")).toDouble() == 2.5);
    Instrument gelesen;
    REQUIRE(fromJson(json, gelesen));
    CHECK(gelesen == ks);

    // Classic: kein Feld der neuen Saite, die alten Werte bleiben
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const QJsonObject alt = alsJson(classic).value(QStringLiteral("layers")).toArray().at(0).toObject();
    for (const char* feld : {"stringModel", "pluckPosition", "pluck", "ringTime", "highDamping", "stiffness", "stringVariation"})
        CHECK_FALSE(alt.contains(QLatin1String(feld)));
    CHECK(alt.contains(QStringLiteral("damping")));
    // ein unbekanntes Verfahren liest sich als Classic; Werte ausserhalb in ihre Grenzen
    QJsonObject wild = schicht;
    wild[QStringLiteral("stringModel")] = QStringLiteral("quantum");
    wild[QStringLiteral("pluckPosition")] = 0.9;
    wild[QStringLiteral("ringTime")] = 999.0;
    QJsonObject wurzel = json;
    wurzel[QStringLiteral("layers")] = QJsonArray{wild};
    REQUIRE(fromJson(wurzel, gelesen));
    CHECK(gelesen.layers[0].stringModel == StringModel::Classic);
    CHECK(gelesen.layers[0].pluckPosition == kPluckPositionMax);
    CHECK(gelesen.layers[0].ringSeconds == kRingSecondsMax);
}

TEST_CASE("Loop Saite KS: Classic rechnet wie bisher — die neuen Regler wirken dort nicht")
{
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const Sound vorher = renderTone(classic, 57, 600.0, kRate);
    Instrument mitReglern = classic;
    Layer& s = mitReglern.layers[0];
    s.pluckPosition = 0.4;
    s.pluckHardness = 0.1;
    s.ringSeconds = 0.5;
    s.highDamping = 1.0;
    s.stiffness = 1.0;
    s.stringVariation = 1.0;
    mitReglern.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
    CHECK(renderTone(mitReglern, 57, 600.0, kRate).data == vorher.data);
    CHECK(renderTone(mitReglern, ToneSpec{QString(), 57, 600, 0, 0}, kRate).data == vorher.data);
}

TEST_CASE("Loop Saite KS: die Tonhoehe stimmt — mit jedem High damping, ohne Stiffness")
{
    for (const int hoehe : {33, 45, 57, 69, 81})
        for (const double hoehen : {0.0, 0.5, 1.0})
        {
            CAPTURE(hoehe);
            CAPTURE(hoehen);
            const Sound ton = renderTone(ksSaite([&](Layer& s) { s.highDamping = hoehen; }), hoehe, 2000.0, kRate);
            const double soll = toneHz(hoehe);
            CHECK(std::abs(cent(spitze(ton, soll, 60.0), soll)) < 3.0);
        }
}

TEST_CASE("Loop Saite KS: Ring time — der Grundton faellt in dieser Zeit um 60 dB, bei jeder Tonhoehe")
{
    for (const int hoehe : {40, 57, 76})
        for (const double sekunden : {1.0, 3.0})
        {
            CAPTURE(hoehe);
            CAPTURE(sekunden);
            const Sound ton = renderTone(ksSaite([&](Layer& s) { s.ringSeconds = sekunden; }), hoehe, 4000.0, kRate);
            const double f0 = spitze(ton, toneHz(hoehe), 30.0);
            const double a = betrag(ton, f0, 0.2, 0.2);
            const double b = betrag(ton, f0, 0.8, 0.2);
            const double dbJeSekunde = (db(a) - db(b)) / 0.6;
            const double t60 = 60.0 / dbJeSekunde;
            MESSAGE("Ring time " << sekunden << " s bei " << toneName(hoehe).toStdString() << ": gemessen " << t60 << " s");
            CHECK(t60 == doctest::Approx(sekunden).epsilon(0.15));
        }
}

TEST_CASE("Loop Saite KS: Pluck position — bei einem Viertel fehlt der vierte Teilton")
{
    const double f0 = toneHz(45);
    const Sound viertel = renderTone(ksSaite([](Layer& s) { s.pluckPosition = 0.25; }), 45, 1000.0, kRate);
    const double t3 = teilton(viertel, f0, 3);
    const double t4 = teilton(viertel, f0, 4);
    const double t5 = teilton(viertel, f0, 5);
    MESSAGE("Pluck position 1/4: Teilton 4 gegen 3 " << db(t4 / t3) << " dB, gegen 5 " << db(t4 / t5) << " dB");
    CHECK(db(t4 / t3) < -15.0);
    CHECK(db(t4 / t5) < -15.0);
    // bei einem Fuenftel fehlt der fuenfte, der vierte ist da
    const Sound fuenftel = renderTone(ksSaite([](Layer& s) { s.pluckPosition = 0.2; }), 45, 1000.0, kRate);
    CHECK(db(teilton(fuenftel, f0, 5) / teilton(fuenftel, f0, 4)) < -15.0);
    CHECK(db(teilton(fuenftel, f0, 4) / teilton(fuenftel, f0, 3)) > -10.0);
}

TEST_CASE("Loop Saite KS: High damping und Pluck machen die Hoehen leiser")
{
    const double f0 = toneHz(45);
    const auto hell = [&](const Instrument& instrument) {
        const Sound ton = renderTone(instrument, 45, 1500.0, kRate);
        const double h = spitze(ton, 7.0 * f0, 40.0, 0.4, 0.3);
        return db(betrag(ton, h, 0.4, 0.3) / betrag(ton, spitze(ton, f0, 30.0, 0.4, 0.3), 0.4, 0.3));
    };
    const double wenig = hell(ksSaite([](Layer& s) { s.highDamping = 0.1; }));
    const double viel = hell(ksSaite([](Layer& s) { s.highDamping = 0.9; }));
    MESSAGE("Teilton 7 gegen den Grundton nach 0,4 s: High damping 0,1 " << wenig << " dB, 0,9 " << viel << " dB");
    CHECK(viel < wenig - 6.0);
    const double hart = hell(ksSaite([](Layer& s) { s.pluckHardness = 1.0; }));
    const double weich = hell(ksSaite([](Layer& s) { s.pluckHardness = 0.0; }));
    MESSAGE("Pluck hart " << hart << " dB, weich " << weich << " dB");
    CHECK(weich < hart - 6.0);
}

TEST_CASE("Loop Saite KS: Stiffness hebt die Obertoene — der Grundton bleibt")
{
    const double f0 = toneHz(40);
    const auto teiltonLage = [&](double steif) {
        const Sound ton = renderTone(ksSaite([&](Layer& s) { s.stiffness = steif; }), 40, 2000.0, kRate);
        const double grund = spitze(ton, f0, 40.0);
        const double acht = spitze(ton, 8.0 * grund, 150.0, 0.1, 0.5);
        return std::pair{grund, cent(acht, 8.0 * grund)};
    };
    const auto [grundOhne, ohne] = teiltonLage(0.0);
    const auto [grundMit, mit] = teiltonLage(1.0);
    MESSAGE("Teilton 8 gegen 8 x Grundton: Stiffness 0 " << ohne << " Cent, Stiffness 1 " << mit << " Cent");
    CHECK(std::abs(ohne) < 5.0);
    CHECK(mit > ohne + 10.0);
    CHECK(std::abs(cent(grundOhne, f0)) < 3.0);
    CHECK(std::abs(cent(grundMit, f0)) < 3.0);
}

TEST_CASE("Loop Saite KS: String variation — dieselbe Note auf einer tieferen Saite klingt dunkler")
{
    // E3 auf der tiefen E-Saite (dick) und auf der D-Saite
    const auto ton = [](double unterschied, int saite) {
        Instrument instrument = ksSaite([&](Layer& s) {
            s.stringVariation = unterschied;
            s.highDamping = 0.2;
        });
        instrument.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound};
        return renderTone(instrument, ToneSpec{QString(), 52, 1500, saite, 0}, kRate);
    };
    const double f0 = toneHz(52);
    const auto hell = [&](const Sound& k) {
        return db(betrag(k, spitze(k, 6.0 * f0, 60.0, 0.3, 0.3), 0.3, 0.3) / betrag(k, spitze(k, f0, 30.0, 0.3, 0.3), 0.3, 0.3));
    };
    CHECK(ton(0.0, 0).data == ton(0.0, 2).data);  // ohne Unterschied gleich
    const double dick = hell(ton(1.0, 0));
    const double duenner = hell(ton(1.0, 2));
    MESSAGE("Teilton 6 gegen den Grundton: tiefe E-Saite " << dick << " dB, D-Saite " << duenner << " dB");
    CHECK(dick < duenner - 3.0);
    // ohne Saite keine Dicke: wie die duennste
    CHECK(ton(1.0, -1).data == ton(1.0, 5).data);
}

TEST_CASE("Loop Saite KS: jeder Ton im Umfang bleibt endlich und im Rahmen, mit jeder Stellung")
{
    for (const int hoehe : {kPitchMin, 40, 64, 88, kPitchMax})
        for (const double wert : {0.0, 1.0})
        {
            CAPTURE(hoehe);
            CAPTURE(wert);
            const Instrument instrument = ksSaite([&](Layer& s) {
                s.highDamping = wert;
                s.stiffness = wert;
                s.pluckHardness = wert;
                s.pluckPosition = wert > 0.0 ? kPluckPositionMax : kPluckPositionMin;
                s.ringSeconds = wert > 0.0 ? kRingSecondsMax : kRingSecondsMin;
            });
            const Sound ton = renderTone(instrument, hoehe, 500.0, 48000);
            bool endlich = true;
            float groesster = 0.0f;
            for (const float x : ton.data)
            {
                if (!std::isfinite(x)) endlich = false;
                groesster = std::max(groesster, std::abs(x));
            }
            CHECK(endlich);
            CHECK(groesster <= 0.9f);
            CHECK(groesster > 0.001f);  // er klingt
            CHECK(std::abs(ton.data[ton.data.size() - 2]) < 0.002f);  // und endet bei null
            CHECK(renderTone(instrument, hoehe, 500.0, 48000).data == ton.data);  // derselbe Aufruf, dieselben Werte
        }
}

TEST_CASE("Loop Saite KS: Hoerproben (LUMIVIZ_23C_WAV)")
{
    const QString ordner = qEnvironmentVariable("LUMIVIZ_23C_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_23C_WAV=<Ordner> legt Hoerproben ab");
        return;
    }
    REQUIRE(QDir().mkpath(ordner));
    struct Probe
    {
        const char* name;
        Instrument instrument;
    };
    Instrument classic;
    classic.layers[0].oscillation = Oscillation::String;
    const std::vector<Probe> proben = {
        {"00_classic", classic},
        {"01_ks_vorgabe", ksSaite([](Layer& s) { s = Layer{}; s.oscillation = Oscillation::String; s.stringModel = StringModel::ExtendedKs; })},
        {"02_ks_pluck_mitte", ksSaite([](Layer& s) { s.pluckPosition = 0.5; })},
        {"03_ks_pluck_steg", ksSaite([](Layer& s) { s.pluckPosition = 0.04; })},
        {"04_ks_finger", ksSaite([](Layer& s) { s.pluckHardness = 0.0; s.highDamping = 0.4; })},
        {"05_ks_kurz", ksSaite([](Layer& s) { s.ringSeconds = 0.4; })},
        {"06_ks_dunkel", ksSaite([](Layer& s) { s.highDamping = 0.9; })},
        {"07_ks_steif", ksSaite([](Layer& s) { s.stiffness = 1.0; })},
    };
    for (const Probe& probe : proben)
    {
        // eine kleine Folge: E2, A2, E3, A3, E4, je eine halbe Sekunde Abstand, jeder Ton 2 s
        std::vector<float> folge(static_cast<std::size_t>(2 * kRate * 5), 0.0f);
        int nr = 0;
        for (const int hoehe : {40, 45, 52, 57, 64})
        {
            const Sound ton = renderTone(probe.instrument, hoehe, 2000.0, kRate);
            const auto ab = static_cast<std::size_t>(2 * nr * kRate / 2);
            for (std::size_t i = 0; i < ton.data.size() && ab + i < folge.size(); ++i) folge[ab + i] += ton.data[i] * 0.5f;
            ++nr;
        }
        REQUIRE(writeWav(QDir(ordner).filePath(QString::fromLatin1(probe.name) + QStringLiteral(".wav")), folge, kRate));
    }
    MESSAGE(proben.size() << " Hoerproben in " << ordner.toStdString());
}
