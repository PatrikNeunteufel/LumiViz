/**
 ****************************************************************************************
 * @file   test_LoopSpielweiseKlang.cpp
 * @brief  Spielweisen, Stufe 24c: der Klang — Up stroke, Palm mute, Tapping, Harmonic an
 *         den Saiten *Extended KS* und *Waveguide*, gemessen am gerechneten Ton
 *         (docs/audio/Saiten_Konzept.md §5o; Entscheide Patrik S134: S-W6 a, S-W7 a, S-W8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Gemessen: ohne Spielweise Bit fuer Bit derselbe
 * Ton; Up dreht das Vorzeichen um und nimmt *Up level*; Palm mute verkuerzt die Klingdauer
 * wie ein Punktdaempfer 40 mm vor dem Steg (die Formel aus dem Recherche-Bericht S134, §1.4)
 * und die Hoehen mehr als den Grundton; ein Flageolett laesst nur die Vielfachen von n
 * klingen, n = 5 rund 14 Cent unter der gleichstufigen Note; Tapping ist weicher und nimmt
 * *Tap level*. Andere Schichten bleiben, wie sie sind. `LUMIVIZ_24C_WAV=<Ordner>` legt
 * Hoerproben ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/Sample.hpp"  // merkeSampleDaten

#include "LoopWithoutEngine.hpp"  // repoWurzel
#include "StringMeasurement.hpp"   // betrag, spitze, cent, db, teilton

#include <QDir>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;
using namespace saitentest;

namespace
{

constexpr int kRate = kSaitenRate;

/// Eine Gitarre (Standardstimmung, 648 mm) mit einer Saiten-Schicht des Verfahrens.
Instrument saite(StringModel modell)
{
    Instrument instrument;
    instrument.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound, 648.0};
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = modell;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 3.2;
    s.stringVariation = 0.0;
    return instrument;
}

ToneSpec ton(int hoehe, int saiteNr, int dauerMs = 2000)
{
    ToneSpec t;
    t.instrument = QStringLiteral("probe");
    t.height = hoehe;
    t.durationMs = dauerMs;
    t.stringIndex = saiteNr;
    return t;
}

/// Die Abklingrate des Betrags bei `hz` zwischen zwei Fenstern, als T60 in Sekunden.
double t60(const Sound& klang, double hz, double vonS, double bisS, double langS = 0.1)
{
    const double a = betrag(klang, hz, vonS, langS);
    const double b = betrag(klang, hz, bisS, langS);
    const double dbJeS = db(b / a) / (bisS - vonS);
    return dbJeS < 0.0 ? -60.0 / dbJeS : 1e9;
}

double effektiv(const Sound& klang, double vonS, double langS)
{
    const auto von = static_cast<std::int64_t>(vonS * kRate);
    const auto lang = static_cast<std::int64_t>(langS * kRate);
    double summe = 0.0;
    std::int64_t n = 0;
    for (; n < lang && von + n < klang.frames(); ++n)
    {
        const double x = klang.data[static_cast<std::size_t>(2 * (von + n))];
        summe += x * x;
    }
    return n > 0 ? std::sqrt(summe / static_cast<double>(n)) : 0.0;
}

}  // namespace

TEST_SUITE("LoopSpielweiseKlang")
{
    TEST_CASE("Loop Spielweise Klang: ohne Spielweise Bit fuer Bit derselbe Ton; Up dreht das Vorzeichen und nimmt Up level")
    {
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            Instrument instrument = saite(modell);
            instrument.layers[0].upstrokeLevel = 0.5;
            const ToneSpec ab = ton(57, 2, 800);
            const Sound ohne = renderTone(instrument, ab, kRate);
            // dieselbe Rechnung wie bis Stufe 24b: die Tonhoehe allein, mit derselben Saite
            ToneSpec ohneSaite = ab;
            ohneSaite.stringIndex = -1;
            CHECK(renderTone(instrument, ohneSaite, kRate).data == renderTone(instrument, 57, 800, kRate).data);

            ToneSpec auf = ab;
            auf.direction = Direction::Up;
            const Sound hoch = renderTone(instrument, auf, kRate);
            REQUIRE(hoch.data.size() == ohne.data.size());
            double abweichung = 0.0;
            for (std::size_t i = 0; i < ohne.data.size(); ++i)
                abweichung = std::max(abweichung, std::abs(hoch.data[i] + 0.5 * ohne.data[i]));
            CHECK(abweichung < 1e-6);
        }

        // --- eine Schicht, die keine Saite Extended KS / Waveguide ist, bleibt, wie sie ist (S-W6 a)
        Instrument sinus;
        sinus.layers[0].oscillation = Oscillation::Sinus;
        ToneSpec alles = ton(57, -1, 500);
        alles.direction = Direction::Up;
        alles.articulations = kPalmMute | kTapping;
        CHECK(renderTone(sinus, alles, kRate).data == renderTone(sinus, 57, 500, kRate).data);
        Instrument klassisch = saite(StringModel::Classic);
        CHECK(renderTone(klassisch, alles, kRate).data == renderTone(klassisch, 57, 500, kRate).data);
    }

    TEST_CASE("Loop Spielweise Klang: Palm mute — ein Punktdaempfer 40 mm vor dem Steg, die Hoehen zuerst")
    {
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            const Instrument instrument = saite(modell);
            // A3 auf der D-Saite (7. Bund): schwingend 648 · 2^(−7/12) = 432,5 mm
            const ToneSpec normal = ton(57, 2);
            ToneSpec gedaempft = normal;
            gedaempft.articulations = kPalmMute;
            const Sound offen = renderTone(instrument, normal, kRate);
            const Sound mute = renderTone(instrument, gedaempft, kRate);
            const double f1 = toneHz(57);

            // die Formel (Bericht §1.4): T60 = 6,91 / (6,91/Ring time + 2 f1 rho sin²(pi x/L)), rho = Mute²
            const double x = 40.0 / (648.0 * std::exp2(-7.0 / 12.0));
            const double rho = 0.6 * 0.6;
            const double erwartet = 6.91 / (6.91 / 3.2 + 2.0 * f1 * rho * std::pow(std::sin(kPi * x), 2));
            const double gemessen = t60(mute, f1, 0.05, 0.35);
            MESSAGE("T60 bei A3: offen " << t60(offen, f1, 0.1, 1.0) << " s, Palm mute " << gemessen << " s (Formel " << erwartet
                                          << " s)");
            CHECK(t60(offen, f1, 0.1, 1.0) == doctest::Approx(3.2).epsilon(0.1));
            CHECK(gemessen == doctest::Approx(erwartet).epsilon(0.2));
            // die Hoehen zuerst: der vierte Teilton verliert in derselben Zeit mehr als der Grundton
            const double teilVier = db(betrag(mute, 4.0 * f1, 0.25, 0.1) / betrag(mute, 4.0 * f1, 0.05, 0.1));
            const double grund = db(betrag(mute, f1, 0.25, 0.1) / betrag(mute, f1, 0.05, 0.1));
            CHECK(teilVier < grund - 6.0);
            // der Anschlag bleibt: die ersten 20 ms in der gemessenen Spanne gegen ohne (−4 … +6 dB,
            // IDMT-SMT-Guitar, Bericht S134 §1.2) — die Hand nimmt das Ausklingen, nicht den Anschlag
            const double anschlag = db(effektiv(mute, 0.0, 0.02) / effektiv(offen, 0.0, 0.02));
            MESSAGE("die ersten 20 ms mit Palm mute: " << anschlag << " dB");
            CHECK(anschlag > -4.0);
            CHECK(anschlag < 6.0);
        }

        // --- Mute 0: kein Daempfer, derselbe Ton
        Instrument ohneHand = saite(StringModel::Waveguide);
        ohneHand.layers[0].handDamping = 0.0;
        ToneSpec gedaempft = ton(57, 2, 500);
        gedaempft.articulations = kPalmMute;
        CHECK(renderTone(ohneHand, gedaempft, kRate).data == renderTone(ohneHand, ton(57, 2, 500), kRate).data);

        // --- ein Bass klingt gedaempft laenger als eine Gitarre (S-W6 a): A1 auf 864 mm gegen A3 auf 648 mm
        Instrument bass = saite(StringModel::Waveguide);
        bass.strings = StringSet{{28, 33, 38, 43}, 0, StringChoice::PerSound, 864.0};
        ToneSpec tief = ton(33, 1);
        tief.articulations = kPalmMute;
        ToneSpec gitarreA = ton(57, 2);
        gitarreA.articulations = kPalmMute;
        const double bassT60 = t60(renderTone(bass, tief, kRate), toneHz(33), 0.05, 0.6, 0.2);
        const double gitarreT60 = t60(renderTone(saite(StringModel::Waveguide), gitarreA, kRate), toneHz(57), 0.05, 0.35);
        MESSAGE("Palm mute T60: Bass A1 " << bassT60 << " s, Gitarre A3 " << gitarreT60 << " s");
        CHECK(bassT60 > 2.0 * gitarreT60);
    }

    TEST_CASE("Loop Spielweise Klang: Harmonic — nur die Vielfachen von n klingen, n = 5 rund 14 Cent tief")
    {
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            const Instrument instrument = saite(modell);
            const double e2 = toneHz(40);

            // E3 als Flageolett n = 2 der tiefen E-Saite: der Grundton E2 ist nach 0,2 s fort, E3 klingt
            ToneSpec flageolett = ton(52, 0);
            flageolett.partial = 2;
            const Sound h = renderTone(instrument, flageolett, kRate);
            const Sound leer = renderTone(instrument, ton(40, 0), kRate);
            const double grundRest = db(betrag(h, e2, 0.3, 0.2) / betrag(h, 2.0 * e2, 0.3, 0.2));
            const double grundLeer = db(betrag(leer, e2, 0.3, 0.2) / betrag(leer, 2.0 * e2, 0.3, 0.2));
            MESSAGE("E2 gegen E3 nach 0,3 s: Flageolett " << grundRest << " dB, leere Saite " << grundLeer << " dB");
            CHECK(grundRest < -40.0);
            CHECK(grundLeer > -20.0);
            CHECK(betrag(h, 2.0 * e2, 0.3, 0.2) > 0.1 * betrag(leer, 2.0 * e2, 0.3, 0.2));  // E3 bleibt

            // n = 5: G#4 klingt als fuenfter Teilton von E2 — 13,7 Cent unter der gleichstufigen Note
            ToneSpec fuenf = ton(68, 0);
            fuenf.partial = 5;
            const Sound g = renderTone(instrument, fuenf, kRate);
            const double gemessen = cent(spitze(g, 5.0 * e2, 30.0, 0.3, 0.5), toneHz(68));
            MESSAGE("n = 5: " << gemessen << " Cent gegen G#4");
            CHECK(gemessen == doctest::Approx(-13.7).epsilon(0.1));

            // Touch 0: kein Finger — der Ton der leeren Saite
            Instrument ohneFinger = instrument;
            ohneFinger.layers[0].nodePressure = 0.0;
            CHECK(renderTone(ohneFinger, flageolett, kRate).data == renderTone(ohneFinger, ton(40, 0), kRate).data);
        }
    }

    TEST_CASE("Loop Spielweise Klang: Tapping — am Bund, weich, Tap level")
    {
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            Instrument instrument = saite(modell);
            instrument.layers[0].tappingLevel = 1.0;
            const ToneSpec gezupft = ton(57, 2, 800);
            ToneSpec getappt = gezupft;
            getappt.articulations = kTapping;
            const Sound t = renderTone(instrument, getappt, kRate);
            const double f1 = toneHz(57);
            // am Bund und weich: gegen einen harten Zupfton an derselben Stelle (am Ende der Saite)
            // bleibt der Grundton, der achte Teilton (1,76 kHz) faellt um den Tiefpass bei 640 Hz
            Instrument amEnde = instrument;
            amEnde.layers[0].pluckPosition = kPluckPositionMin;
            const Sound p = renderTone(amEnde, gezupft, kRate);
            const double hellGezupft = db(teilton(p, f1, 8) / teilton(p, f1, 1));
            const double hellGetappt = db(teilton(t, f1, 8) / teilton(t, f1, 1));
            MESSAGE("8. Teilton gegen Grundton: gezupft am Ende " << hellGezupft << " dB, getappt " << hellGetappt << " dB");
            CHECK(hellGetappt < hellGezupft - 10.0);
            // nicht an der Anschlagstelle der Schicht: der Ort von Pluck position wirkt beim Tapping nicht
            Instrument woanders = instrument;
            woanders.layers[0].pluckPosition = 0.25;
            CHECK(renderTone(woanders, getappt, kRate).data == t.data);
            // Tap level: linear
            instrument.layers[0].tappingLevel = 0.5;
            const Sound halb = renderTone(instrument, getappt, kRate);
            REQUIRE(halb.data.size() == t.data.size());
            double abweichung = 0.0;
            for (std::size_t i = 0; i < t.data.size(); ++i) abweichung = std::max(abweichung, std::abs(halb.data[i] - 0.5 * t.data[i]));
            CHECK(abweichung < 1e-6);
            // ein getippter Ton hat keine Richtung
            ToneSpec getapptAuf = getappt;
            getapptAuf.direction = Direction::Up;
            CHECK(renderTone(instrument, getapptAuf, kRate).data == halb.data);
        }
    }

    TEST_CASE("Loop Spielweise Klang: Tapping — Tap level gilt bei 220 Hz, tiefer lauter (S-W18 a)")
    {
        // der Faktor: Tap level · √(220 Hz / f1), hoechstens 1,5
        CHECK(tappingFactor(0.75, 220.0) == doctest::Approx(0.75));
        CHECK(tappingFactor(0.75, 110.0) == doctest::Approx(0.75 * std::sqrt(2.0)));
        CHECK(tappingFactor(0.75, 440.0) == doctest::Approx(0.75 / std::sqrt(2.0)));
        CHECK(tappingFactor(1.0, toneHz(28)) == doctest::Approx(kTappingFactorMax));  // E1: 2,31 ohne Grenze
        CHECK(tappingFactor(0.0, 55.0) == 0.0);
        CHECK(tappingFactor(2.0, 220.0) == doctest::Approx(1.0));  // Tap level in 0 … 1

        // im gerechneten Ton: am Bass E1 liegen Tap level 0,9 und 1,0 beide an der Grenze — derselbe
        // Ton; an A3 (220 Hz) nicht. So wirkt die Tonhoehe der Saite, nicht nur Tap level.
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            Instrument bass = saite(modell);
            bass.strings = StringSet{{28, 33, 38, 43}, 0, StringChoice::PerSound, 864.0};
            ToneSpec tief = ton(28, 0, 500);
            tief.articulations = kTapping;
            bass.layers[0].tappingLevel = 1.0;
            const Sound voll = renderTone(bass, tief, kRate);
            bass.layers[0].tappingLevel = 0.9;
            CHECK(renderTone(bass, tief, kRate).data == voll.data);

            Instrument gitarre = saite(modell);
            ToneSpec a3 = ton(57, 2, 500);
            a3.articulations = kTapping;
            gitarre.layers[0].tappingLevel = 1.0;
            const Sound a3Voll = renderTone(gitarre, a3, kRate);
            gitarre.layers[0].tappingLevel = 0.9;
            CHECK(renderTone(gitarre, a3, kRate).data != a3Voll.data);

            // A2 (110 Hz) mit Tap level 0,5: der Faktor 0,707 — so laut wie mit 0,707 bei 1 mal 0,707
            Instrument mitte = saite(modell);
            ToneSpec a2 = ton(45, 1, 500);
            a2.articulations = kTapping;
            mitte.layers[0].tappingLevel = 1.0 / std::sqrt(2.0);  // Faktor 1
            const Sound eins = renderTone(mitte, a2, kRate);
            mitte.layers[0].tappingLevel = 0.5;
            const Sound halb = renderTone(mitte, a2, kRate);
            REQUIRE(halb.data.size() == eins.data.size());
            double abweichung = 0.0;
            for (std::size_t i = 0; i < eins.data.size(); ++i)
                abweichung = std::max(abweichung, std::abs(halb.data[i] - std::sqrt(0.5) * eins.data[i]));
            CHECK(abweichung < 1e-6);
        }
    }

    TEST_CASE("Loop Spielweise Klang 25c: Legato — ein Ton, die Tonhoehe springt, die Saite wird neu angeregt")
    {
        // der Sprung: der lauteste Effektivwert (10 ms) in den 40 ms nach dem Wechsel gegen die 10 ms davor
        const auto sprung = [](const Sound& k, double wechselS) {
            double danach = 0.0;
            for (double s = wechselS; s < wechselS + 0.04; s += 0.002) danach = std::max(danach, effektiv(k, s, 0.01));
            return db(danach / effektiv(k, wechselS - 0.01, 0.01));
        };
        // Achtel bei 100 BPM: der Wechsel 300 ms nach dem Anschlag; A3 auf der D-Saite (7. Bund)
        const auto legato = [](int von, int nach) {
            ToneSpec t = ton(von, 2, 600);
            t.contour = {ToneChange{300, nach, false}};
            return t;
        };
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            Instrument instrument = saite(modell);
            // --- die Tonhoehe: vorher A3, nachher B3 — ein Ton, kein zweiter Anschlag
            const Sound h = renderTone(instrument, legato(57, 59), kRate);
            CHECK(std::abs(cent(spitze(h, toneHz(59), 60.0, 0.36, 0.2), toneHz(59))) < 3.0);
            CHECK(std::abs(cent(spitze(h, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 3.0);

            // --- ohne Anregung (Legato level 0) springt der Pegel nicht: nur die Laenge aendert sich
            instrument.layers[0].legatoLevel = 0.0;
            const double ohne = sprung(renderTone(instrument, legato(57, 59), kRate), 0.3);
            CHECK(std::abs(ohne) < 1.5);

            // --- die Bemessung (S-L11 a): Hammer-on 1, 2, 3 Halbtoene, Pull-off ebenso — der Median
            // des Sprungs bei der Vorgabe ist +3 dB (Untergrenze aus Mitsou 2023, Recherche 25 §1)
            const auto median = [&](double laut) {
                instrument.layers[0].legatoLevel = laut;
                std::vector<double> spruenge;
                for (const int weg : {1, 2, 3})
                {
                    spruenge.push_back(sprung(renderTone(instrument, legato(57, 57 + weg), kRate), 0.3));
                    spruenge.push_back(sprung(renderTone(instrument, legato(57 + weg, 57), kRate), 0.3));
                }
                std::sort(spruenge.begin(), spruenge.end());
                MESSAGE("Legato level " << laut << ": Sprung Median " << 0.5 * (spruenge[2] + spruenge[3]) << " dB (" << spruenge.front()
                                        << " … " << spruenge.back() << ")");
                return 0.5 * (spruenge[2] + spruenge[3]);
            };
            CHECK(median(kLegatoLevelDefault) == doctest::Approx(3.0).epsilon(0.1));
            CHECK(median(1.0) > median(0.2) + 4.0);  // der Regler wirkt
        }
    }

    TEST_CASE("Loop Spielweise Klang 25c: Slide und Bend — die Tonhoehe gleitet, der Pegel waechst nicht")
    {
        for (const StringModel modell : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(modell));
            Instrument instrument = saite(modell);
            // --- Slide A3 -> D4 (5 Halbtoene), Ankunft bei 500 ms: mit 20 ms je Halbton ab 400 ms
            ToneSpec gleiten = ton(57, 2, 900);
            gleiten.contour = {ToneChange{500, 62, true}};
            const Sound s = renderTone(instrument, gleiten, kRate);
            CHECK(std::abs(cent(spitze(s, toneHz(57), 60.0, 0.15, 0.2), toneHz(57))) < 3.0);
            CHECK(std::abs(cent(spitze(s, toneHz(62), 60.0, 0.55, 0.25), toneHz(62))) < 3.0);
            // bis zum Beginn des Gleitens derselbe Ton wie ohne Slide
            const Sound gerade = renderTone(instrument, ton(57, 2, 900), kRate);
            double vorher = 0.0;
            for (std::size_t i = 0; i < static_cast<std::size_t>(2 * 0.39 * kRate); ++i)
                vorher = std::max(vorher, std::abs(static_cast<double>(s.data[i] - gerade.data[i])));
            CHECK(vorher < 1e-6);
            // kein Pegelgewinn ueber den Slide (S-L8 a: Auslenkungswellen g = 1, dazu der Mehrverlust)
            CHECK(effektiv(s, 0.52, 0.05) < effektiv(s, 0.33, 0.05));
            // ohne Buende glatt — im Slide ein anderer Verlauf, davor gleich
            Instrument bundlos = instrument;
            bundlos.strings.fretless = true;
            const Sound glatt = renderTone(bundlos, gleiten, kRate);
            double imSlide = 0.0;
            for (std::size_t i = static_cast<std::size_t>(2 * 0.41 * kRate); i < static_cast<std::size_t>(2 * 0.49 * kRate); ++i)
                imSlide = std::max(imSlide, std::abs(static_cast<double>(s.data[i] - glatt.data[i])));
            CHECK(imSlide > 1e-4);

            // --- Bend um einen Ganzton: Anstieg 200 … 290 ms, dann gehalten — B3, und fast gleich laut
            ToneSpec bend = ton(57, 2, 900);
            bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(spitze(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
            const double lauter = db(effektiv(b, 0.4, 0.2) / effektiv(gerade, 0.4, 0.2));
            MESSAGE("Bend um einen Ganzton: " << lauter << " dB gegen den Ton ohne Bend (hergeleitet +0,5 dB, gemessen −0,3 dB)");
            // die Ring time im Halten (S-L14 a, S137): gebogen wie gegriffen auf derselben Hoehe
            const Sound gegriffen = renderTone(instrument, ton(59, 2, 900), kRate);
            const double gebogenT60 = t60(b, toneHz(59), 0.4, 0.8);
            const double gegriffenT60 = t60(gegriffen, toneHz(59), 0.4, 0.8);
            MESSAGE("T60 im Halten: gebogen " << gebogenT60 << " s, B3 gegriffen " << gegriffenT60 << " s, A3 "
                                            << t60(gerade, toneHz(57), 0.4, 0.8) << " s");
            CHECK(gebogenT60 == doctest::Approx(gegriffenT60).epsilon(0.03));
            // ... und rund −0,5 dB: das Gesetz √(Verzoegerung) allein (S-L8 a)
            CHECK(lauter > -0.8);
            CHECK(lauter < -0.2);

            // --- S-L15 b: bis zwei Ganztoene — C#4 im Halten, die Ring time wie gegriffen
            ToneSpec weit = ton(57, 2, 900);
            weit.bend = {ToneBend{200, 0}, ToneBend{290, 16}};
            const Sound w = renderTone(instrument, weit, kRate);
            CHECK(std::abs(cent(spitze(w, toneHz(61), 60.0, 0.4, 0.3), toneHz(61))) < 5.0);
            const Sound cis = renderTone(instrument, ton(61, 2, 900), kRate);
            const double weitT60 = t60(w, toneHz(61), 0.4, 0.8);
            const double cisT60 = t60(cis, toneHz(61), 0.4, 0.8);
            MESSAGE("Bend um zwei Ganztoene: " << db(effektiv(w, 0.4, 0.2) / effektiv(gerade, 0.4, 0.2)) << " dB, T60 gebogen "
                                               << weitT60 << " s, C#4 gegriffen " << cisT60 << " s");
            CHECK(weitT60 == doctest::Approx(cisT60).epsilon(0.03));
        }
    }

    TEST_CASE("Loop Spielweise Klang 25c-4: Follow string — jede Schwingungsart geht Legato und Bend mit, Own note bleibt")
    {
        // eine Aufnahme fuer die Sample-Schicht: ein Sinus bei A3, eine Sekunde
        const QString aufnahme = QStringLiteral("user:folgt_probe");
        {
            std::vector<float> sinus(static_cast<std::size_t>(2 * kRate));
            for (std::size_t i = 0; i < sinus.size() / 2; ++i)
                sinus[2 * i] = sinus[2 * i + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979323846 * toneHz(57) * i / kRate));
            rememberSampleData(aufnahme, kRate, std::move(sinus));
        }
        // Achtel bei 100 BPM: der Wechsel 300 ms nach dem Anschlag
        ToneSpec legato = ton(57, 2, 600);
        legato.contour = {ToneChange{300, 59, false}};
        ToneSpec bend = ton(57, 2, 900);
        bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
        ToneSpec gerade = ton(57, 2, 600);
        ToneSpec geradeLang = ton(57, 2, 900);

        for (const Oscillation art : {Oscillation::Sinus, Oscillation::Sawtooth, Oscillation::Square, Oscillation::Form, Oscillation::Sample,
                                     Oscillation::String})
        {
            CAPTURE(static_cast<int>(art));
            Instrument instrument = saite(StringModel::Classic);  // Classic: eine uebrige Schicht
            Layer& s = instrument.layers[0];
            s.oscillation = art;
            s.form = QStringLiteral("circle");
            s.sample = aufnahme;
            s.rootNote = 57;
            s.hold = 1.0;
            s.stringDamping = 0.9999;
            // --- Own note (Vorgabe): Legato und Bend aendern nichts, Bit fuer Bit
            REQUIRE_FALSE(s.followsString);
            const Sound flach = renderTone(instrument, gerade, kRate);
            CHECK(renderTone(instrument, legato, kRate).data == flach.data);
            CHECK(renderTone(instrument, bend, kRate).data == renderTone(instrument, geradeLang, kRate).data);
            // --- Follow string ohne Verlauf: derselbe Ton wie bisher
            s.followsString = true;
            CHECK(renderTone(instrument, gerade, kRate).data == flach.data);
            // --- mit Legato: vorher A3, nachher B3, ein Ton (die Bandgrenze richtet sich nach dem
            // hoechsten Griff — davor deshalb nicht Bit fuer Bit)
            const Sound l = renderTone(instrument, legato, kRate);
            REQUIRE(l.data.size() == flach.data.size());
            CHECK(std::abs(cent(spitze(l, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 5.0);
            CHECK(std::abs(cent(spitze(l, toneHz(59), 60.0, 0.32, 0.2), toneHz(59))) < 5.0);
            // --- mit Bend um einen Ganzton: B3 im Halten
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(spitze(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
        }

        // --- Rauschen hat keine Tonhoehe: ohne Filter bleibt es, mit Filter folgt der Filter
        Instrument rauschen = saite(StringModel::Classic);
        rauschen.layers[0].oscillation = Oscillation::WhiteNoise;
        rauschen.layers[0].followsString = true;
        CHECK(renderTone(rauschen, legato, kRate).data == renderTone(rauschen, gerade, kRate).data);
        rauschen.layers[0].series = {LayerFilter{FilterArt::LowPass, 4.0, 0.0, 0.0}, LayerEnvelope{}};
        const Sound mitFilter = renderTone(rauschen, legato, kRate);
        const Sound ohneVerlauf = renderTone(rauschen, gerade, kRate);
        const auto wechsel = static_cast<std::size_t>(2 * 0.3 * kRate);
        CHECK(std::equal(ohneVerlauf.data.begin(), ohneVerlauf.data.begin() + static_cast<std::ptrdiff_t>(wechsel), mitFilter.data.begin()));
        double danach = 0.0;
        for (std::size_t i = wechsel; i < mitFilter.data.size(); ++i)
            danach = std::max(danach, std::abs(static_cast<double>(mitFilter.data[i] - ohneVerlauf.data[i])));
        CHECK(danach > 1e-4);
        forgetSampleData(aufnahme);
    }

    TEST_CASE("Loop Spielweise Klang 25c-4: in einer Kette rechnet der Ton der Saite, was ihr folgt; Own note spielt je Note")
    {
        Instrument drei = saite(StringModel::ExtendedKs);
        Layer folgt;
        folgt.oscillation = Oscillation::Sinus;
        folgt.followsString = true;
        Layer eigen;
        eigen.oscillation = Oscillation::Sawtooth;
        drei.layers = {drei.layers[0], folgt, eigen};

        ToneSpec kette = ton(57, 2, 600);
        kette.contour = {ToneChange{300, 59, false}};
        // --- der Ton der Saite (`:p1`): die Saite und der Sinus — wie ein Instrument aus beiden allein
        ToneSpec saitenTon = kette;
        saitenTon.part = TonePart::Following;
        Instrument beide = drei;
        beide.layers.pop_back();
        CHECK(renderTone(drei, saitenTon, kRate).data == renderTone(beide, kette, kRate).data);
        // --- der Ton der Note (`:p2`): nur die Saege, und sie spielt ihre Note, ohne Verlauf
        ToneSpec notenTon = kette;
        notenTon.part = TonePart::Own;
        Instrument nurEigen = drei;
        nurEigen.layers = {eigen};
        CHECK(renderTone(drei, notenTon, kRate).data == renderTone(nurEigen, ton(57, 2, 600), kRate).data);
        // --- folgt keine Schicht ausser der Saite, ist der Ton der Saite die Saite allein (wie 25c-3b)
        Instrument ohneFolgen = drei;
        ohneFolgen.layers[1].followsString = false;
        Instrument nurSaite = drei;
        nurSaite.layers = {drei.layers[0]};
        CHECK(renderTone(ohneFolgen, saitenTon, kRate).data == renderTone(nurSaite, kette, kRate).data);
    }

    TEST_CASE("Loop Spielweise Klang: Hoerproben (LUMIVIZ_24C_WAV)")
    {
        const QString ziel = qEnvironmentVariable("LUMIVIZ_24C_WAV");
        if (ziel.isEmpty())
        {
            MESSAGE("LUMIVIZ_24C_WAV nicht gesetzt — keine Hoerproben");
            return;
        }
        REQUIRE(QDir().mkpath(ziel));
        const QDir instrumente(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/instruments")));
        struct Art
        {
            const char* name;
            Direction richtung;
            int artikulationen;
            int teilton;
            int hoehe;
        };
        const Art arten[] = {{"normal", Direction::Ab, 0, 1, 57},          {"up", Direction::Up, 0, 1, 57},
                             {"palm_mute", Direction::Ab, kPalmMute, 1, 57}, {"tapping", Direction::Ab, kTapping, 1, 57},
                             {"harmonic_n2", Direction::Ab, 0, 2, 52},       {"harmonic_n3", Direction::Ab, 0, 3, 59}};
        for (const char* name : {"guitar", "nylon_guitar", "jazz_guitar", "overdrive_guitar"})
        {
            Instrument instrument;
            CAPTURE(name);
            REQUIRE(loadInstrument(instrumente.filePath(QLatin1String(name) + QStringLiteral(".lvinst")), instrument));
            for (const Art& art : arten)
            {
                // auf der tiefen E-Saite die Flageoletts, sonst die D-Saite
                ToneSpec t = ton(art.hoehe, art.teilton > 1 ? 0 : 2, 1500);
                t.direction = art.richtung;
                t.articulations = art.artikulationen;
                t.partial = art.teilton;
                const Sound klang = renderTone(instrument, t, kRate);
                const QString datei = QDir(ziel).filePath(QStringLiteral("%1_%2.wav").arg(QLatin1String(name), QLatin1String(art.name)));
                CHECK(writeWav(datei, klang.data, kRate));
            }
        }
    }
}
