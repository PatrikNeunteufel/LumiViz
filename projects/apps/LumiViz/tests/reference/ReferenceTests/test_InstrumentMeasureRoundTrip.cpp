/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureUmlauf.cpp
 * @brief  Stufe 34k-7c: der Umlauf-Filter der gezupften Saite — die Glieder (`InstrumentModels/gemeinsam/Umlauf`) und der
 *         Entwurf (`InstrumentMeasure/UmlaufEntwurf`); docs/audio/Instrumente_IC_Konzept.md UL1 a–UL3-1 a, ZK1 a
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton.
 *
 * - Die Glieder im Takt (Verlust, Kette, Thiran) gegen ihre Antwort; der Verzug der Kette und des Thiran-Glieds; das
 *   Stimmen des Glieds.
 * - Das Ziel: der Grundton der Saite aus dem Umlauf gegen die Proben.
 * - Die Tafel je Taste an Stichtasten von Harfe und Cembalo (Proben `2026-11-18_S205_tafel_je_taste_*.txt`): Grundton,
 *   Zahl der Teiltoene, Abel-Smith-Zahl wie die Probe, UL2 a haelt (3 Cent, Abklingen in der Schwelle).
 * - Die gebundene Tafel je Saite an Laute Chor 1.1 und Oud Chor 5.1 (`…_gebunden_stuetzstellen_*_rand_verlust_halb.txt`):
 *   UL2 a an Buenden, halben, Achteln und an den fremden Stellen.
 * - Messfall `LUMIVIZ_34K7C_MESSUNG=<datei.md>` (`LUMIVIZ_34K7C_NUR=Harfe,Cembalo` waehlt Instrumente): jede Taste von Harfe und Cembalo, jede Saite von Gitarre, Laute und Oud
 *   mit Ergebnis und Rechenzeit (Kipppunkt ZK1 a). RZ2 a (S221): `LUMIVIZ_34K7C_TASTEN=<T32,Saite 5,…>` waehlt Tasten bzw.
 *   Saiten, `LUMIVIZ_34K7C_RANGVERLUST=norm|scipy|beide` die Fassung (mit TK2 a, wie scipy, beide); die Datei traegt dazu
 *   je Entwurf den Rechenaufwand.
 * - Rechenaufwand und Schalter Rangverlust (RZ2 a): die Zaehler gehen auf; ohne Rangverlust rechnen beide Fassungen gleich.
 *
 * Die Saiten sind die des Pruefstands S199 (`proben/2026-11-15_S199_pruefstand_zupf.py`: `GITARRE`, `harfe_taste`,
 * `cembalo_taste`, `choere`); seit 34k-7d-3 kommen sie aus den Vorgaben des Kerns (`InstrumentModels/zupf/Saiten`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/RoundTripDesign.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"
#include "InstrumentModels/pluck/Strings.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
namespace ku = lumi::core_models::roundtrip;
namespace kz = lumi::core_models::pluck;
namespace mu = lumi::measure::roundtrip;

/// Die Proben S205 und S220 rechnen bei 48 kHz: die Faelle, die den Entwurf gegen sie halten, entwerfen in diesem Takt
/// (SU1 a, S225 — der Kern entwirft bei 96 kHz).
mu::DesignOptions wieDieProben()
{
    mu::DesignOptions o;
    o.rate = 48000.0;
    return o;
}
using ku::StringValues;
constexpr double kPi = std::numbers::pi;

// ---------------------------------------------------------------- die Saiten (seit 34k-7d-3 aus den Vorgaben des Kerns)
// `InstrumentModels/zupf/Saiten` — dieselben Zahlen wie der Pruefstand S199; hier nur die Huellen, die die Faelle lesen
const kz::StringSet& gitarrenSatz()
{
    static const kz::StringSet s = kz::guitarStringSet();
    return s;
}
const double kGitarreMensur = gitarrenSatz().scaleLength;
const double kLauteMensur = kz::luteStringSet().scaleLength;
const double kOudMensur = kz::oudStringSet().scaleLength;

StringValues gitarre(int saite)  // 6 … 1
{
    return gitarrenSatz().courses[static_cast<std::size_t>(6 - saite)].strings.front().values;
}

std::optional<std::pair<StringValues, double>> harfe(int taste)
{
    const std::optional<kz::KeyString> t = kz::harpString(taste);
    if (!t) return std::nullopt;
    return std::make_pair(t->values, t->length);
}

std::pair<StringValues, double> cembalo(int taste)
{
    const kz::KeyString t = kz::harpsichordString(taste);
    return {t.values, t.length};
}

struct BenannteSaite
{
    std::string name;
    StringValues saite;
    double mensur;
    int buende;
};

std::vector<BenannteSaite> saitenVon(const std::string& inst)
{
    std::vector<BenannteSaite> out;
    if (inst == "Gitarre")
        for (int s = 6; s >= 1; --s) out.push_back({"Saite " + std::to_string(s), gitarre(s), kGitarreMensur, gitarrenSatz().frets});
    if (inst == "Laute" || inst == "Oud")
    {
        const kz::StringSet satz = inst == "Laute" ? kz::luteStringSet() : kz::oudStringSet();
        for (std::size_t c = 0; c < satz.courses.size(); ++c)
            for (std::size_t j = 0; j < satz.courses[c].strings.size(); ++j)
            {
                const kz::CourseString& z = satz.courses[c].strings[j];
                // im Einklang: einmal (die Verstimmung ist eine Lage auf derselben Tafel)
                if (j > 0 && z.octave == satz.courses[c].strings[0].octave && z.values == satz.courses[c].strings[0].values) continue;
                out.push_back({"Chor " + std::to_string(c + 1) + "." + std::to_string(j + 1), z.values, satz.scaleLength, satz.frets});
            }
    }
    return out;
}

// die DFT der Impulsantwort bei ω
std::complex<double> dft(const std::vector<double>& h, double w)
{
    std::complex<double> s = 0.0;
    for (std::size_t n = 0; n < h.size(); ++n) s += h[n] * std::polar(1.0, -w * static_cast<double>(n));
    return s;
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7c Glieder des Umlaufs im Takt gegen ihre Antwort")
{
    ku::RoundTripFilter f;
    f.termOrder = 5;
    f.termDelay = 5.3;
    f.chain = {{0.8, 0.4}, {0.5, 1.9}, {0.95, 0.05}};
    f.loss = {0.6, {{-1.0 / 3.0, 1.0 / 12.0, -0.5, 0.1}}};  // ein Verlust mit |H| < 1
    ku::RoundTripRunner lauf(f);
    std::vector<double> h(6000);
    for (std::size_t n = 0; n < h.size(); ++n) h[n] = lauf.step(n == 0 ? 1.0 : 0.0);
    for (double w : {0.01, 0.3, 1.2, 2.5, 3.1})
    {
        const std::complex<double> a = f.response(w), b = dft(h, w);
        CHECK(std::abs(a - b) < 1e-9);
    }
    // Allpaesse: Betrag 1; der Verzug der Kette ist −arg der Antwort (abgewickelt)
    ku::RoundTripFilter nurKette;
    nurKette.chain = f.chain;
    nurKette.termOrder = 1;
    nurKette.termDelay = 1.3;  // (D = 1 gaebe 0/0 im Beiwert)
    double vor = 0.0, off = 0.0;
    for (int i = 1; i <= 3000; ++i)
    {
        const double w = kPi * i / 3001.0;
        const std::complex<double> hk = nurKette.response(w);
        CHECK(std::abs(std::abs(hk) - 1.0) < 1e-12);
        const double a = std::arg(hk);
        if (i > 1 && a - vor > kPi) off -= 2 * kPi;
        if (i > 1 && a - vor < -kPi) off += 2 * kPi;
        vor = a;
        CHECK(ku::chainDelay(f.chain, w) + ku::delayThiran(1.3, 1, w) == doctest::Approx(-(a + off)).epsilon(1e-9));
    }
    // Thiran: bei kleinem ω der Verzug D; maximal flach
    for (double D : {4.5, 5.0, 5.49})
    {
        CHECK(ku::delayThiran(D, 5, 1e-4) / 1e-4 == doctest::Approx(D).epsilon(1e-6));
        // stetig bis π: gegen die fein abgewickelte Phase der Antwort (S220: einmal abgewickelt lag sie ueber 4,8 kHz um 2π daneben)
        const std::vector<double> a = ku::thiranDenominator(D, 5);
        const std::vector<double> b(a.rbegin(), a.rend());
        double v0 = 0.0, o = 0.0;
        for (int i = 1; i <= 2000; ++i)
        {
            const double w = 3.1 * i / 2000.0;
            const double p = std::arg(ku::response(b, a, w));
            if (i > 1 && p - v0 > kPi) o -= 2 * kPi;
            if (i > 1 && p - v0 < -kPi) o += 2 * kPi;
            v0 = p;
            CHECK(ku::delayThiran(D, 5, w) == doctest::Approx(-(p + o)).epsilon(1e-9));
        }
    }
    // Stimmen: N und D treffen den Sollverzug am Grundton
    ku::RoundTripFilter g = f;
    const double w1 = 2 * kPi * 220.0 / 48000.0;
    REQUIRE(ku::tuneTerm(g, w1, 77.3 * w1));
    CHECK(g.termDelay >= 4.5 - 1e-9);
    CHECK(g.termDelay < 5.5 + 1e-9);
    CHECK(g.delayWhole * w1 + ku::delayThiran(g.termDelay, 5, w1) == doctest::Approx(77.3 * w1).epsilon(1e-10));
    CHECK_FALSE(ku::tuneTerm(g, w1, 5.0 * w1));  // kein Platz
}

TEST_CASE("InstrumentModels 34k-7c Ziel: der Grundton der Saite aus dem Umlauf")
{
    // der erste Teilton liegt, wo der Verzug 2π ist; seit EK1 a (S231) ist jede Saite ueber den Zug auf die gleichstufige
    // Tonhoehe ihrer Taste gestimmt (am starren Steg, gelenkig) — der kausale Verlust (VL7 a) verschiebt ihn um Zehntel-Cent
    auto grund = [](const StringValues& s, double L) {
        double lo = 1.0, hi = 20000.0;
        for (int i = 0; i < 200; ++i)
        {
            const double m = 0.5 * (lo + hi);
            (ku::roundTripOfString(s, L, m).delay < 2 * kPi ? lo : hi) = m;
        }
        return lo;
    };
    const auto h60 = harfe(60);
    REQUIRE(h60);
    CHECK(grund(h60->first, h60->second) == doctest::Approx(261.6256).epsilon(5e-5));
    const auto c29 = cembalo(29);
    CHECK(grund(c29.first, c29.second) == doctest::Approx(43.6535).epsilon(5e-4));
    CHECK(grund(gitarre(6), kGitarreMensur) == doctest::Approx(82.4069).epsilon(1e-3));
    CHECK(grund(gitarre(1), kGitarreMensur) == doctest::Approx(329.6276).epsilon(1e-3));
    // der Betrag des Umlaufs liegt unter 1 und faellt
    const ku::RoundTripValue a = ku::roundTripOfString(gitarre(6), kGitarreMensur, 100.0), b = ku::roundTripOfString(gitarre(6), kGitarreMensur, 5000.0);
    CHECK(a.magnitude < 1.0);
    CHECK(b.magnitude < a.magnitude);
}

TEST_CASE("InstrumentMeasure 34k-7c Tafel je Taste an Stichtasten von Harfe und Cembalo (UL2 a)")
{
    struct Stich
    {
        const char* inst;
        int taste;
        double f1;
        int zaehlend, abelSmith;
    };
    // tafel_je_taste_harfe.txt / _cembalo.txt: f1, zaehlend (mit Zugabe), Abel-Smith. Harfe 27 (Metallsaite) seit HM2 a (S229) nach
    // derselben Probe mit den neuen Verlusten: 69 und 25 statt 57 und 18 — mehr Teiltoene zaehlen, weil sie langsamer abklingen.
    // f1 seit EK1 a (S231) die gleichstufige Tonhoehe der Taste (die Saiten ueber den Zug gestimmt)
    const Stich stiche[] = {{"Harfe", 27, 38.8909, 69, 25},   {"Harfe", 46, 116.5409, 31, 5}, {"Harfe", 60, 261.6256, 25, 3},
                            {"Harfe", 96, 2093.005, 8, 0},    {"Harfe", 103, 3135.963, 5, 0}, {"Cembalo", 60, 261.6256, 73, 4},
                            {"Cembalo", 84, 1046.502, 18, 0}};
    for (const Stich& st : stiche)
    {
        const std::string instrument = st.inst;  // CAPTURE haelt eine Referenz
        CAPTURE(instrument);
        CAPTURE(st.taste);
        StringValues s;
        double L = 0.0;
        if (std::string(st.inst) == "Harfe")
        {
            const auto h = harfe(st.taste);
            REQUIRE(h);
            s = h->first;
            L = h->second;
        }
        else
            std::tie(s, L) = cembalo(st.taste);
        const auto t0 = std::chrono::steady_clock::now();
        const std::optional<mu::TableKey> t = mu::designPerKey(s, L, wieDieProben());
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(t);
        MESSAGE(std::string(st.inst) << " T" << st.taste << ": Thiran " << t->filter.termOrder << ", " << t->filter.chain.size() << " Biquads, "
                        << t->rating.centLargest << " Cent, Abklingen " << t->rating.decayLargest << " %, " << sek << " s");
        // die Probe S205 rechnete den Verlust noch nicht kausal: seit VL7 a (S224; T′, EI′ an den Teiltoenen 1–30) liegt der
        // Grundton der Harfe T27 2,8 Cent hoeher (39,2963 Hz) — die Grenze deckt das, gleich muss er grundtonDerSaite sein
        CHECK(t->fundamentalHz == doctest::Approx(st.f1).epsilon(2e-3));
        CHECK(t->countingWithExtra == st.zaehlend);
        CHECK(t->abelSmith == st.abelSmith);
        CHECK(t->rating.holds());
        CHECK(std::abs(t->rating.fundamentalCent) <= 0.1);  // UL2 a: Grundton ±0,1 Cent
        // das Filter traegt, was die Bewertung sagt: noch einmal gemessen
        mu::RoundTripFilter f = t->filter;
        const mu::Rating b = mu::rate(s, L, f);
        CHECK(b.centLargest == doctest::Approx(t->rating.centLargest).epsilon(1e-9));
        CHECK(f.delayWhole == t->filter.delayWhole);
        // 34k-7d-3: der Kern stimmt das Glied zur Laufzeit selbst (die Tafel traegt N und D nicht) — Bit fuer Bit wie der
        // Entwurf
        ku::RoundTripFilter g = t->filter;
        g.delayWhole = 0;
        g.termDelay = 4.5;
        REQUIRE(ku::tuneAtFundamental(g, s, L));
        CHECK(g == t->filter);
        CHECK(ku::fundamentalOfString(s, L) == t->fundamentalHz);
    }
}

namespace
{
// die Zaehler gehen auf: jede Auswertung ist ein Start, ein angenommener oder ein verworfener Schritt; jede Jacobi-Matrix ein
// Start oder ein angenommener Schritt
void pruefeAufwand(const mu::ComputeEffort& a)
{
    CHECK(a.fits > 0);
    CHECK(a.steps > 0);
    CHECK(a.evaluations == a.fits + a.steps + a.discarded);
    CHECK(a.derivatives == a.fits + a.steps);
    CHECK(a.decompositions >= a.steps);
    CHECK(a.rankLosses <= a.decompositions);
    CHECK(a.secondsResiduals + a.secondsDerivatives + a.decompositionSeconds <= a.secondsFitting);
    CHECK(a.secondsFitting <= a.secondsTotal);
}
}  // namespace

TEST_CASE("InstrumentMeasure 34k-7c Rechenaufwand und Schalter Rangverlust (RZ2 a)")
{
    // Harfe T46: kurz, ohne Rangverlust — dort rechnen beide Fassungen denselben Weg
    const auto h = harfe(46);
    REQUIRE(h);
    const auto vorgabe = mu::designPerKey(h->first, h->second, wieDieProben());
    mu::DesignOptions scipy = wieDieProben();
    scipy.rankLoss = mu::RankLoss::LikeScipy;
    const auto ohneTk2 = mu::designPerKey(h->first, h->second, scipy);
    REQUIRE(vorgabe);
    REQUIRE(ohneTk2);
    pruefeAufwand(vorgabe->effort);
    pruefeAufwand(ohneTk2->effort);
    MESSAGE("Harfe T46: " << vorgabe->effort.fits << " Laeufe, " << vorgabe->effort.steps << " Schritte, "
                          << vorgabe->effort.discarded << " verworfen, " << vorgabe->effort.rankLosses << " Rangverluste");
    CHECK(vorgabe->effort.rankLosses == 0);
    CHECK(ohneTk2->effort.steps == vorgabe->effort.steps);
    CHECK(ohneTk2->effort.evaluations == vorgabe->effort.evaluations);
    CHECK(ohneTk2->rating.centLargest == vorgabe->rating.centLargest);
}

TEST_CASE("InstrumentMeasure 34k-7c Tafel je Saite gebunden: Laute Chor 1.1, Oud Chor 5.1 (UL3-1 a)")
{
    // die Gitarre (Saite 6: rund 5 min, Saite 1: rund 2 min) rechnet der Messfall; dort trifft sie die Probe Zahl fuer Zahl
    struct Stich
    {
        BenannteSaite saite;
        int M;
        double fremdCent, fremdAbklingen;  // gebunden_stuetzstellen_*_rand_verlust_halb.txt
    };
    const std::vector<BenannteSaite> laute = saitenVon("Laute"), oud = saitenVon("Oud");
    const Stich stiche[] = {{{"Laute " + laute[0].name, laute[0].saite, kLauteMensur, 12}, 8, 0.37, 12.09},
                            {{"Oud " + oud[4].name, oud[4].saite, kOudMensur, 12}, 8, 0.09, 3.99}};
    for (const Stich& st : stiche)
    {
        CAPTURE(st.saite.name);
        const auto t0 = std::chrono::steady_clock::now();
        const std::optional<mu::TableString> t = mu::designPerString(st.saite.saite, st.saite.mensur, st.saite.buende, wieDieProben());
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(t);
        MESSAGE(st.saite.name << ": " << t->radiusSeries.size() << " Biquads, Start " << t->startFactor << ", Daempfung " << t->damping
                              << " | Buende " << t->fretsRating.centLargest << ", halb " << t->halfRating.centLargest << ", Achtel "
                              << t->eighthRating.centLargest << ", fremd " << t->foreignRating.centLargest << " Cent, Abklingen fremd "
                              << t->foreignRating.decayLargest << " % | " << sek << " s");
        pruefeAufwand(t->effort);
        CHECK(static_cast<int>(t->radiusSeries.size()) == st.M);
        CHECK(t->loss.size() == 4);  // VF1 a: vier Abschnitte als Reihen
        for (const mu::Rating* b : {&t->fretsRating, &t->halfRating, &t->eighthRating, &t->foreignRating})
            CHECK(b->holds());
        // wie die Probe (trf wie scipy, aber eigene SVD und der Verlust mit Austausch: daher eine Zugabe)
        CHECK(t->foreignRating.centLargest <= st.fremdCent + 0.2);
        CHECK(t->foreignRating.decayLargest <= st.fremdAbklingen + 2.0);
        // das Filter an einer Lage, die die Anpassung nicht kennt
        mu::Rating b;
        const std::optional<mu::RoundTripFilter> f = mu::filterAn(*t, st.saite.saite, 4.3, &b);
        REQUIRE(f);
        CHECK(b.holds());
        CHECK(f->termOrder == 5);
        // 34k-7d-3: der Kern liest die Tafel ohne den Entwurf (`kern::umlauf::filterAn`) — Bit fuer Bit dasselbe Filter
        for (const double lage : {0.0, 4.3, 7.0, 11.75})
        {
            CAPTURE(lage);
            const std::optional<mu::RoundTripFilter> e = mu::filterAn(*t, st.saite.saite, lage);
            const std::optional<ku::RoundTripFilter> k = ku::filterAn(*t, st.saite.saite, lage);
            REQUIRE(e);
            REQUIRE(k);
            CHECK(*k == *e);
        }
    }
}

TEST_CASE("InstrumentMeasure 34k-7c Messfall Umlauf-Filter (LUMIVIZ_34K7C_MESSUNG=<datei.md>)")
{
    const char* ziel = std::getenv("LUMIVIZ_34K7C_MESSUNG");
    if (ziel == nullptr || std::string(ziel).empty())
    {
        MESSAGE("LUMIVIZ_34K7C_MESSUNG=<datei.md> entwirft jede Taste von Harfe und Cembalo und jede Saite von Gitarre, Laute, Oud "
                "und misst die Rechenzeit (ZK1 a)");
        return;
    }
    // LUMIVIZ_34K7C_NUR=<Instrument,…> misst nur diese (etwa "Harfe,Cembalo"); ohne die Variable alle fuenf.
    const char* nurText = std::getenv("LUMIVIZ_34K7C_NUR");
    const std::string nur = nurText == nullptr ? std::string() : "," + std::string(nurText) + ",";
    const auto gewaehlt = [&nur](const char* inst) { return nur.empty() || nur.find("," + std::string(inst) + ",") != std::string::npos; };
    // LUMIVIZ_34K7C_TASTEN=<T32,Saite 5,…> nur diese Tasten bzw. Saiten (Namen wie in den Tabellen, Tasten mit "T").
    const char* tastenText = std::getenv("LUMIVIZ_34K7C_TASTEN");
    const std::string tasten = tastenText == nullptr ? std::string() : "," + std::string(tastenText) + ",";
    const auto tasteGewaehlt = [&tasten](const std::string& name) { return tasten.empty() || tasten.find("," + name + ",") != std::string::npos; };
    // LUMIVIZ_34K7C_RANGVERLUST=norm|scipy|beide (RZ2 a): mit TK2 a (Vorgabe), wie scipy, oder beide je Taste nacheinander.
    const char* rvText = std::getenv("LUMIVIZ_34K7C_RANGVERLUST");
    const std::string rv = rvText == nullptr || std::string(rvText).empty() ? "norm" : rvText;
    REQUIRE((rv == "norm" || rv == "scipy" || rv == "beide"));
    // LUMIVIZ_34K7C_RATE=<Hz> der Takt des Entwurfs (SU1 a); ohne die Variable der des Kerns (96 kHz), 48000 wie die Proben
    mu::DesignOptions grund;
    if (const char* r = std::getenv("LUMIVIZ_34K7C_RATE"); r != nullptr && std::string(r).size() > 0) grund.rate = std::stod(r);
    MESSAGE("Takt des Entwurfs " << grund.rate << " Hz");
    std::vector<std::pair<std::string, mu::DesignOptions>> fassungen;
    if (rv != "scipy") fassungen.emplace_back("TK2 a", grund);
    if (rv != "norm")
    {
        mu::DesignOptions e = grund;
        e.rankLoss = mu::RankLoss::LikeScipy;
        fassungen.emplace_back("scipy", e);
    }
    const auto zeilenName = [&fassungen](const std::string& name, const std::string& fassung) {
        return fassungen.size() > 1 || fassung != "TK2 a" ? name + " (" + fassung + ")" : name;
    };
    std::ostringstream aufwand;
    aufwand << "\n## Rechenaufwand (RZ2 a)\n\n| Instrument | Taste / Saite | Fassung | Laeufe | Schritte | verworfen | Auswertungen | "
               "Ableitungen | SVD | Rangverluste | s Residuen | s Ableitungen | s SVD | s Anpassung | s Rest | s gesamt |\n"
               "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto aufwandZeile = [&aufwand](const char* inst, const std::string& name, const std::string& fassung, const mu::ComputeEffort& a) {
        char zz[512];
        std::snprintf(zz, sizeof zz, "| %s | %s | %s | %d | %d | %d | %d | %d | %d | %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f |\n", inst,
                      name.c_str(), fassung.c_str(), a.fits, a.steps, a.discarded, a.evaluations, a.derivatives, a.decompositions,
                      a.rankLosses, a.secondsResiduals, a.secondsDerivatives, a.decompositionSeconds, a.secondsFitting,
                      a.secondsTotal - a.secondsFitting, a.secondsTotal);
        aufwand << zz;
    };
    std::ostringstream o;
    o << "# 34k-7c Entwurf des Umlauf-Filters in C++\n\n"
         "> test_InstrumentMeasureUmlauf, `LUMIVIZ_34K7C_MESSUNG`. Saiten des Pruefstands S199; UL2 a: 3 Cent, Abklingen −30,1 … "
         "+26,2 %. Zeit je Taste bzw. Saite auf einem Thread (Taste) bzw. mit dem Pool (Saite). Rangverlust: "
      << rv << (tasten.empty() ? std::string() : "; Tasten / Saiten: " + std::string(tastenText)) << ".\n";
    char z[512];
    for (const char* inst : {"Harfe", "Cembalo"})
    {
        if (!gewaehlt(inst)) continue;
        o << "\n## " << inst << " (Tafel je Taste)\n\n| Taste | f1 Hz | zaehlend | Abel-Smith | Glied | Biquads | Cent | Abklingen % | haelt | s |\n"
                                "|---|---|---|---|---|---|---|---|---|---|\n";
        double summe = 0.0;
        int gut = 0, alle = 0;
        const int von = std::string(inst) == "Harfe" ? 25 : 29, bis = std::string(inst) == "Harfe" ? 104 : 89;
        for (int taste = von; taste <= bis; ++taste)
        {
            const std::string name = "T" + std::to_string(taste);
            if (!tasteGewaehlt(name)) continue;
            StringValues s;
            double L = 0.0;
            if (std::string(inst) == "Harfe")
            {
                const auto h = harfe(taste);
                if (!h) continue;
                std::tie(s, L) = *h;
            }
            else
                std::tie(s, L) = cembalo(taste);
            for (const auto& [fassung, optionen] : fassungen)
            {
                const std::string zeile = zeilenName(std::to_string(taste), fassung);
                const auto t0 = std::chrono::steady_clock::now();
                const auto t = mu::designPerKey(s, L, optionen);
                const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                summe += sek;
                ++alle;
                if (!t)
                {
                    std::snprintf(z, sizeof z, "| %s | — | — | — | — | — | — | — | nicht rechenbar | %.1f |\n", zeile.c_str(), sek);
                    o << z;
                    continue;
                }
                gut += t->rating.holds();
                std::snprintf(z, sizeof z, "| %s | %.2f | %d | %d | T%d | %zu | %.2f | %.2f | %s | %.1f |\n", zeile.c_str(), t->fundamentalHz,
                              t->countingWithExtra, t->abelSmith, t->filter.termOrder, t->filter.chain.size(), t->rating.centLargest,
                              t->rating.decayLargest, t->rating.holds() ? "ja" : "**nein**", sek);
                o << z;
                aufwandZeile(inst, name, fassung, t->effort);
                std::printf("%s %s %s %.1f s\n", inst, name.c_str(), fassung.c_str(), sek);
            }
        }
        std::snprintf(z, sizeof z, "\n%s: %d von %d Tasten halten UL2 a; Entwurf zusammen %.1f s.\n", inst, gut, alle, summe);
        o << z;
    }
    for (const char* inst : {"Gitarre", "Laute", "Oud"})
    {
        if (!gewaehlt(inst)) continue;
        o << "\n## " << inst << " (je Saite gebunden)\n\n| Saite | Biquads | Start | Daempfung | Buende | halb | Achtel | fremd Cent | "
                                "fremd Abklingen % | haelt | s |\n|---|---|---|---|---|---|---|---|---|---|---|\n";
        double summe = 0.0;
        for (const BenannteSaite& b : saitenVon(inst))
        {
            if (!tasteGewaehlt(b.name)) continue;
            for (const auto& [fassung, optionen] : fassungen)
            {
                const std::string zeile = zeilenName(b.name, fassung);
                const auto t0 = std::chrono::steady_clock::now();
                const auto t = mu::designPerString(b.saite, b.mensur, b.buende, optionen);
                const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                summe += sek;
                if (!t)
                {
                    o << "| " << zeile << " | — | — | — | — | — | — | — | — | nicht rechenbar | " << sek << " |\n";
                    continue;
                }
                const bool h =
                    t->fretsRating.holds() && t->halfRating.holds() && t->eighthRating.holds() && t->foreignRating.holds();
                std::snprintf(z, sizeof z, "| %s | %zu | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %s | %.1f |\n", zeile.c_str(),
                              t->radiusSeries.size(), t->startFactor, t->damping, t->fretsRating.centLargest,
                              t->halfRating.centLargest, t->eighthRating.centLargest, t->foreignRating.centLargest,
                              t->foreignRating.decayLargest, h ? "ja" : "**nein**", sek);
                o << z;
                aufwandZeile(inst, b.name, fassung, t->effort);
                std::printf("%s %s %s %.1f s\n", inst, b.name.c_str(), fassung.c_str(), sek);
            }
        }
        std::snprintf(z, sizeof z, "\n%s: Entwurf zusammen %.1f s.\n", inst, summe);
        o << z;
    }
    o << aufwand.str();
    std::ofstream(ziel) << o.str();
    MESSAGE("geschrieben: " << std::string(ziel));
}
