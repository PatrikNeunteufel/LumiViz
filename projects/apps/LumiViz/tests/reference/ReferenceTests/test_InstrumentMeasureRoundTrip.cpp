/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureRoundTrip.cpp
 * @brief  Stage 34k-7c: the round-trip filter of the plucked string — the terms (`InstrumentModels/common/RoundTrip`)
 *         and the design (`InstrumentMeasure/RoundTripDesign`); docs/audio/Instrumente_IC_Konzept.md UL1 a–UL3-1 a, ZK1 a
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound.
 *
 * - The terms in the tick (loss, chain, Thiran) against their response; the delay of the chain and of the Thiran term; the
 *   tuning of the term.
 * - The target: the fundamental of the string from the round trip against the probes.
 * - The table per key at sample keys of harp and harpsichord (probes `2026-11-18_S205_tafel_je_taste_*.txt`): fundamental,
 *   number of partials, Abel-Smith number as in the probe, UL2 a holds (3 cents, decay within the threshold).
 * - The slurred table per string on lute course 1.1 and oud course 5.1
 *   (`…_gebunden_stuetzstellen_*_rand_verlust_halb.txt`): UL2 a at frets, halves, eighths and at the foreign positions.
 * - Measurement case `LUMIVIZ_34K7C_MEASUREMENT=<file.md>` (`LUMIVIZ_34K7C_ONLY=Harfe,Cembalo` selects instruments): every
 *   key of harp and harpsichord, every string of guitar, lute and oud with result and compute time (tipping point ZK1
 *   a). RZ2 a (S221): `LUMIVIZ_34K7C_KEYS=<T32,Saite 5,…>` selects keys or
 *   strings, `LUMIVIZ_34K7C_RANK_LOSS=norm|scipy|beide` the version (with TK2 a, like scipy, both); the file additionally
 *   carries the computing effort per design.
 * - Computing effort and switch for the rank loss (RZ2 a): the counters add up; without a rank loss both versions
 *   compute the same.
 *
 * The strings are those of the test bench S199 (`proben/2026-11-15_S199_pruefstand_zupf.py`: `GUITAR`, `harfe_taste`,
 * `cembalo_taste`, `courses`); since 34k-7d-3 they come from the defaults of the core (`InstrumentModels/pluck/Strings`).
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

/// The probes S205 and S220 compute at 48 kHz: the cases that hold the design against them design at this rate
/// (SU1 a, S225 — the core designs at 96 kHz).
mu::DesignOptions likeTheProbes()
{
    mu::DesignOptions o;
    o.rate = 48000.0;
    return o;
}
using ku::StringValues;
constexpr double kPi = std::numbers::pi;

// ---------------------------------------------------------------- the strings (since 34k-7d-3 from the defaults of the core)
// `InstrumentModels/pluck/Strings` — the same numbers as the test bench S199; here only the wrappers that the cases read
const kz::StringSet& guitarSet()
{
    static const kz::StringSet s = kz::guitarStringSet();
    return s;
}
const double kGuitarScaleLength = guitarSet().scaleLength;
const double kLuteScaleLength = kz::luteStringSet().scaleLength;
const double kOudScaleLength = kz::oudStringSet().scaleLength;

StringValues guitar(int string)  // 6 … 1
{
    return guitarSet().courses[static_cast<std::size_t>(6 - string)].strings.front().values;
}

std::optional<std::pair<StringValues, double>> harp(int key)
{
    const std::optional<kz::KeyString> t = kz::harpString(key);
    if (!t) return std::nullopt;
    return std::make_pair(t->values, t->length);
}

std::pair<StringValues, double> harpsichord(int key)
{
    const kz::KeyString t = kz::harpsichordString(key);
    return {t.values, t.length};
}

struct NamedString
{
    std::string name;
    StringValues string;
    double scaleLength;
    int frets;
};

std::vector<NamedString> stringsOf(const std::string& inst)
{
    std::vector<NamedString> out;
    if (inst == "Gitarre")
        for (int s = 6; s >= 1; --s) out.push_back({"Saite " + std::to_string(s), guitar(s), kGuitarScaleLength, guitarSet().frets});
    if (inst == "Laute" || inst == "Oud")
    {
        const kz::StringSet set = inst == "Laute" ? kz::luteStringSet() : kz::oudStringSet();
        for (std::size_t c = 0; c < set.courses.size(); ++c)
            for (std::size_t j = 0; j < set.courses[c].strings.size(); ++j)
            {
                const kz::CourseString& z = set.courses[c].strings[j];
                // in unison: once (the detune is a placement on the same table)
                if (j > 0 && z.octave == set.courses[c].strings[0].octave && z.values == set.courses[c].strings[0].values) continue;
                out.push_back({"Chor " + std::to_string(c + 1) + "." + std::to_string(j + 1), z.values, set.scaleLength, set.frets});
            }
    }
    return out;
}

// the DFT of the impulse response at ω
std::complex<double> dft(const std::vector<double>& h, double w)
{
    std::complex<double> s = 0.0;
    for (std::size_t n = 0; n < h.size(); ++n) s += h[n] * std::polar(1.0, -w * static_cast<double>(n));
    return s;
}

}  // namespace

TEST_CASE("InstrumentModels 34k-7c terms of the round trip in the sample clock against their response")
{
    ku::RoundTripFilter f;
    f.termOrder = 5;
    f.termDelay = 5.3;
    f.chain = {{0.8, 0.4}, {0.5, 1.9}, {0.95, 0.05}};
    f.loss = {0.6, {{-1.0 / 3.0, 1.0 / 12.0, -0.5, 0.1}}};  // a loss with |H| < 1
    ku::RoundTripRunner run(f);
    std::vector<double> h(6000);
    for (std::size_t n = 0; n < h.size(); ++n) h[n] = run.step(n == 0 ? 1.0 : 0.0);
    for (double w : {0.01, 0.3, 1.2, 2.5, 3.1})
    {
        const std::complex<double> a = f.response(w), b = dft(h, w);
        CHECK(std::abs(a - b) < 1e-9);
    }
    // all-passes: magnitude 1; the delay of the chain is −arg of the response (unwrapped)
    ku::RoundTripFilter chainOnly;
    chainOnly.chain = f.chain;
    chainOnly.termOrder = 1;
    chainOnly.termDelay = 1.3;  // (D = 1 would give 0/0 in the coefficient)
    double before = 0.0, off = 0.0;
    for (int i = 1; i <= 3000; ++i)
    {
        const double w = kPi * i / 3001.0;
        const std::complex<double> hk = chainOnly.response(w);
        CHECK(std::abs(std::abs(hk) - 1.0) < 1e-12);
        const double a = std::arg(hk);
        if (i > 1 && a - before > kPi) off -= 2 * kPi;
        if (i > 1 && a - before < -kPi) off += 2 * kPi;
        before = a;
        CHECK(ku::chainDelay(f.chain, w) + ku::delayThiran(1.3, 1, w) == doctest::Approx(-(a + off)).epsilon(1e-9));
    }
    // Thiran: at small ω the delay D; maximally flat
    for (double D : {4.5, 5.0, 5.49})
    {
        CHECK(ku::delayThiran(D, 5, 1e-4) / 1e-4 == doctest::Approx(D).epsilon(1e-6));
        // continuous up to π: against the finely unwrapped phase of the response (S220: unwrapped once, it was off by
        // 2π above 4.8 kHz)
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
    // tuning: N and D hit the target delay at the fundamental
    ku::RoundTripFilter g = f;
    const double w1 = 2 * kPi * 220.0 / 48000.0;
    REQUIRE(ku::tuneTerm(g, w1, 77.3 * w1));
    CHECK(g.termDelay >= 4.5 - 1e-9);
    CHECK(g.termDelay < 5.5 + 1e-9);
    CHECK(g.delayWhole * w1 + ku::delayThiran(g.termDelay, 5, w1) == doctest::Approx(77.3 * w1).epsilon(1e-10));
    CHECK_FALSE(ku::tuneTerm(g, w1, 5.0 * w1));  // no room
}

TEST_CASE("InstrumentModels 34k-7c target: the fundamental of the string from the round trip")
{
    // the first partial lies where the delay is 2π; since EK1 a (S231) every string is tuned through its tension to the
    // equal-tempered pitch of its key (at the rigid bridge, hinged) — the causal loss (VL7 a) shifts it by tenths of a cent
    auto reason = [](const StringValues& s, double L) {
        double lo = 1.0, hi = 20000.0;
        for (int i = 0; i < 200; ++i)
        {
            const double m = 0.5 * (lo + hi);
            (ku::roundTripOfString(s, L, m).delay < 2 * kPi ? lo : hi) = m;
        }
        return lo;
    };
    const auto h60 = harp(60);
    REQUIRE(h60);
    CHECK(reason(h60->first, h60->second) == doctest::Approx(261.6256).epsilon(5e-5));
    const auto c29 = harpsichord(29);
    CHECK(reason(c29.first, c29.second) == doctest::Approx(43.6535).epsilon(5e-4));
    CHECK(reason(guitar(6), kGuitarScaleLength) == doctest::Approx(82.4069).epsilon(1e-3));
    CHECK(reason(guitar(1), kGuitarScaleLength) == doctest::Approx(329.6276).epsilon(1e-3));
    // the magnitude of the round trip is below 1 and falls
    const ku::RoundTripValue a = ku::roundTripOfString(guitar(6), kGuitarScaleLength, 100.0), b = ku::roundTripOfString(guitar(6), kGuitarScaleLength, 5000.0);
    CHECK(a.magnitude < 1.0);
    CHECK(b.magnitude < a.magnitude);
}

TEST_CASE("InstrumentMeasure 34k-7c table per key at sample keys of harp and harpsichord (UL2 a)")
{
    struct Sample
    {
        const char* inst;
        int key;
        double f1;
        int counting, abelSmith;
    };
    // tafel_je_taste_harfe.txt / _cembalo.txt: f1, counting (with extra), Abel-Smith. Harp 27 (metal string) since HM2
    // a (S229) after the same probe with the new losses: 69 and 25 instead of 57 and 18 — more partials count because
    // they decay more slowly. f1 since EK1 a (S231) the equal-tempered pitch of the key (the strings tuned through the
    // tension)
    const Sample samplings[] = {{"Harfe", 27, 38.8909, 69, 25},   {"Harfe", 46, 116.5409, 31, 5}, {"Harfe", 60, 261.6256, 25, 3},
                            {"Harfe", 96, 2093.005, 8, 0},    {"Harfe", 103, 3135.963, 5, 0}, {"Cembalo", 60, 261.6256, 73, 4},
                            {"Cembalo", 84, 1046.502, 18, 0}};
    for (const Sample& st : samplings)
    {
        const std::string instrument = st.inst;  // CAPTURE holds a reference
        CAPTURE(instrument);
        CAPTURE(st.key);
        StringValues s;
        double L = 0.0;
        if (std::string(st.inst) == "Harfe")
        {
            const auto h = harp(st.key);
            REQUIRE(h);
            s = h->first;
            L = h->second;
        }
        else
            std::tie(s, L) = harpsichord(st.key);
        const auto t0 = std::chrono::steady_clock::now();
        const std::optional<mu::TableKey> t = mu::designPerKey(s, L, likeTheProbes());
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(t);
        MESSAGE(std::string(st.inst) << " T" << st.key << ": Thiran " << t->filter.termOrder << ", " << t->filter.chain.size() << " Biquads, "
                        << t->rating.centLargest << " cents, decay " << t->rating.decayLargest << " %, " << seconds << " s");
        // the probe S205 did not yet compute the loss causally: since VL7 a (S224; T′, EI′ at the partials 1–30) the
        // fundamental of harp T27 is 2.8 cents higher (39.2963 Hz) — the limit covers that, it must equal
        // fundamentalOfString
        CHECK(t->fundamentalHz == doctest::Approx(st.f1).epsilon(2e-3));
        CHECK(t->countingWithExtra == st.counting);
        CHECK(t->abelSmith == st.abelSmith);
        CHECK(t->rating.holds());
        CHECK(std::abs(t->rating.fundamentalCent) <= 0.1);  // UL2 a: fundamental ±0.1 cent
        // the filter carries what the rating says: measured once more
        mu::RoundTripFilter f = t->filter;
        const mu::Rating b = mu::rate(s, L, f);
        CHECK(b.centLargest == doctest::Approx(t->rating.centLargest).epsilon(1e-9));
        CHECK(f.delayWhole == t->filter.delayWhole);
        // 34k-7d-3: the core tunes the term itself at run time (the table does not carry N and D) — bit for bit like the
        // design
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
// the counters add up: every evaluation is a start, an accepted or a rejected step; every Jacobian a
// start or an accepted step. A tied table fits its four starts side by side (S314) and adds their seconds up
void checkEffort(const mu::ComputeEffort& a, int sideBySide = 1)
{
    CHECK(a.fits > 0);
    CHECK(a.steps > 0);
    CHECK(a.evaluations == a.fits + a.steps + a.discarded);
    CHECK(a.derivatives == a.fits + a.steps);
    CHECK(a.decompositions >= a.steps);
    CHECK(a.rankLosses <= a.decompositions);
    CHECK(a.secondsResiduals + a.secondsDerivatives + a.decompositionSeconds <= a.secondsFitting);
    CHECK(a.secondsFitting <= sideBySide * a.secondsTotal);
}
}  // namespace

TEST_CASE("InstrumentMeasure 34k-7c computing effort and the switch for rank loss (RZ2 a)")
{
    // harp T46: short, without a rank loss — there both versions compute the same way
    const auto h = harp(46);
    REQUIRE(h);
    const auto defaultValue = mu::designPerKey(h->first, h->second, likeTheProbes());
    mu::DesignOptions scipy = likeTheProbes();
    scipy.rankLoss = mu::RankLoss::LikeScipy;
    const auto withoutTk2 = mu::designPerKey(h->first, h->second, scipy);
    REQUIRE(defaultValue);
    REQUIRE(withoutTk2);
    checkEffort(defaultValue->effort);
    checkEffort(withoutTk2->effort);
    MESSAGE("Harp T46: " << defaultValue->effort.fits << " runs, " << defaultValue->effort.steps << " steps, "
                          << defaultValue->effort.discarded << " discarded, " << defaultValue->effort.rankLosses << " rank losses");
    CHECK(defaultValue->effort.rankLosses == 0);
    CHECK(withoutTk2->effort.steps == defaultValue->effort.steps);
    CHECK(withoutTk2->effort.evaluations == defaultValue->effort.evaluations);
    CHECK(withoutTk2->rating.centLargest == defaultValue->rating.centLargest);
}

TEST_CASE("InstrumentMeasure 34k-7c table per string tied: lute course 1.1 and oud course 5.1 (UL3-1 a)")
{
    // the guitar (string 6: about 5 min, string 1: about 2 min) is computed by the measurement case; there it matches
    // the probe number for number
    struct Sample
    {
        NamedString string;
        int M;
        double foreignCent, foreignDecay;  // gebunden_stuetzstellen_*_rand_verlust_halb.txt
    };
    const std::vector<NamedString> lute = stringsOf("Laute"), oud = stringsOf("Oud");
    const Sample samplings[] = {{{"Laute " + lute[0].name, lute[0].string, kLuteScaleLength, 12}, 8, 0.37, 12.09},
                            {{"Oud " + oud[4].name, oud[4].string, kOudScaleLength, 12}, 8, 0.09, 3.99}};
    for (const Sample& st : samplings)
    {
        CAPTURE(st.string.name);
        const auto t0 = std::chrono::steady_clock::now();
        const std::optional<mu::TableString> t = mu::designPerString(st.string.string, st.string.scaleLength, st.string.frets, likeTheProbes());
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(t);
        MESSAGE(st.string.name << ": " << t->radiusSeries.size() << " Biquads, Start " << t->startFactor << ", damping " << t->damping
                              << " | frets " << t->fretsRating.centLargest << ", half " << t->halfRating.centLargest << ", eighth "
                              << t->eighthRating.centLargest << ", foreign " << t->foreignRating.centLargest << " cents, decay foreign "
                              << t->foreignRating.decayLargest << " % | " << seconds << " s");
        checkEffort(t->effort, 4);
        CHECK(static_cast<int>(t->radiusSeries.size()) == st.M);
        CHECK(t->loss.size() == 4);  // VF1 a: four sections as series
        for (const mu::Rating* b : {&t->fretsRating, &t->halfRating, &t->eighthRating, &t->foreignRating})
            CHECK(b->holds());
        // as in the probe (trf like scipy, but an own SVD and the loss with exchange: hence an extra)
        CHECK(t->foreignRating.centLargest <= st.foreignCent + 0.2);
        CHECK(t->foreignRating.decayLargest <= st.foreignDecay + 2.0);
        // the filter at a placement that the fit does not know
        mu::Rating b;
        const std::optional<mu::RoundTripFilter> f = mu::filterAt(*t, st.string.string, 4.3, &b);
        REQUIRE(f);
        CHECK(b.holds());
        CHECK(f->termOrder == 5);
        // 34k-7d-3: the core reads the table without the design (`core::roundTrip::filterAn`) — bit for bit the same filter
        for (const double placement : {0.0, 4.3, 7.0, 11.75})
        {
            CAPTURE(placement);
            const std::optional<mu::RoundTripFilter> e = mu::filterAt(*t, st.string.string, placement);
            const std::optional<ku::RoundTripFilter> k = ku::filterAt(*t, st.string.string, placement);
            REQUIRE(e);
            REQUIRE(k);
            CHECK(*k == *e);
        }
    }
}

TEST_CASE("InstrumentMeasure 36-4 table per string tied with series of degree 4: lute course 1.1 (DesignOptions::degree)")
{
    // the bowed strings (24 positions, several minutes each) are computed by the probe in docs/modellierung/bogen-saite;
    // here only that the degree reaches both fits, the table and the reader in the core
    const std::vector<NamedString> lute = stringsOf("Laute");
    const auto& string = lute[0].string;
    mu::DesignOptions options = likeTheProbes();
    CHECK(options.degree == 3);
    for (const int outside : {0, mu::kDegreeMax + 1})
    {
        options.degree = outside;
        CHECK_FALSE(mu::designPerString(string, kLuteScaleLength, 12, options));
    }
    options.degree = 4;
    const std::optional<mu::TableString> t = mu::designPerString(string, kLuteScaleLength, 12, options);
    REQUIRE(t);
    MESSAGE("degree 4: foreign " << t->foreignRating.centLargest << " cents, decay " << t->foreignRating.decayLargest
                                 << " % | " << t->effort.secondsTotal << " s");
    CHECK(t->degree == 4);
    for (const auto& series : t->radiusSeries) CHECK(series.size() == 5);
    for (const auto& series : t->angleSeries) CHECK(series.size() == 5);
    for (const mu::Rating* b : {&t->fretsRating, &t->halfRating, &t->eighthRating, &t->foreignRating}) CHECK(b->holds());
    for (const double placement : {0.0, 4.3, 11.75})
    {
        CAPTURE(placement);
        const std::optional<mu::RoundTripFilter> e = mu::filterAt(*t, string, placement);
        const std::optional<ku::RoundTripFilter> k = ku::filterAt(*t, string, placement);
        REQUIRE(e);
        REQUIRE(k);
        CHECK(*k == *e);
    }
}

TEST_CASE("InstrumentMeasure 34k-7c measurement case round-trip filter (LUMIVIZ_34K7C_MEASUREMENT=<file.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34K7C_MEASUREMENT");
    if (target == nullptr || std::string(target).empty())
    {
        MESSAGE("LUMIVIZ_34K7C_MEASUREMENT=<file.md> designs every key of harp and harpsichord and every string of guitar, lute, oud "
                "and measures the compute time (ZK1 a)");
        return;
    }
    // LUMIVIZ_34K7C_ONLY=<instrument,…> measures only these (for example "Harfe,Cembalo"); without the variable all five.
    const char* textOnly = std::getenv("LUMIVIZ_34K7C_ONLY");
    const std::string only = textOnly == nullptr ? std::string() : "," + std::string(textOnly) + ",";
    const auto selected = [&only](const char* inst) { return only.empty() || only.find("," + std::string(inst) + ",") != std::string::npos; };
    // LUMIVIZ_34K7C_KEYS=<T32,Saite 5,…> only these keys or strings (names as in the tables, keys with "T").
    const char* keyText = std::getenv("LUMIVIZ_34K7C_KEYS");
    const std::string keys = keyText == nullptr ? std::string() : "," + std::string(keyText) + ",";
    const auto keySelected = [&keys](const std::string& name) { return keys.empty() || keys.find("," + name + ",") != std::string::npos; };
    // LUMIVIZ_34K7C_RANK_LOSS=norm|scipy|beide (RZ2 a): with TK2 a (default), like scipy, or both one after the other per key.
    const char* rvText = std::getenv("LUMIVIZ_34K7C_RANK_LOSS");
    const std::string rv = rvText == nullptr || std::string(rvText).empty() ? "norm" : rvText;
    REQUIRE((rv == "norm" || rv == "scipy" || rv == "beide"));
    // LUMIVIZ_34K7C_RATE=<Hz> the rate of the design (SU1 a); without the variable that of the core (96 kHz), 48000 as
    // in the probes
    mu::DesignOptions reason;
    if (const char* r = std::getenv("LUMIVIZ_34K7C_RATE"); r != nullptr && std::string(r).size() > 0) reason.rate = std::stod(r);
    MESSAGE("Sample clock of the design " << reason.rate << " Hz");
    std::vector<std::pair<std::string, mu::DesignOptions>> versions;
    if (rv != "scipy") versions.emplace_back("TK2 a", reason);
    if (rv != "norm")
    {
        mu::DesignOptions e = reason;
        e.rankLoss = mu::RankLoss::LikeScipy;
        versions.emplace_back("scipy", e);
    }
    const auto lineName = [&versions](const std::string& name, const std::string& version) {
        return versions.size() > 1 || version != "TK2 a" ? name + " (" + version + ")" : name;
    };
    std::ostringstream effort;
    effort << "\n## Rechenaufwand (RZ2 a)\n\n| Instrument | Taste / Saite | Fassung | Laeufe | Schritte | verworfen | Auswertungen | "
               "Ableitungen | SVD | Rangverluste | s Residuen | s Ableitungen | s SVD | s Anpassung | s Rest | s gesamt |\n"
               "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto effortLine = [&effort](const char* inst, const std::string& name, const std::string& version, const mu::ComputeEffort& a) {
        char zz[512];
        std::snprintf(zz, sizeof zz, "| %s | %s | %s | %d | %d | %d | %d | %d | %d | %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f |\n", inst,
                      name.c_str(), version.c_str(), a.fits, a.steps, a.discarded, a.evaluations, a.derivatives, a.decompositions,
                      a.rankLosses, a.secondsResiduals, a.secondsDerivatives, a.decompositionSeconds, a.secondsFitting,
                      std::max(0.0, a.secondsTotal - a.secondsFitting), a.secondsTotal);
        effort << zz;
    };
    std::ostringstream o;
    o << "# 34k-7c Entwurf des Umlauf-Filters in C++\n\n"
         "> test_InstrumentMeasureUmlauf, `LUMIVIZ_34K7C_MEASUREMENT`. Saiten des Pruefstands S199; UL2 a: 3 Cent, Abklingen −30,1 … "
         "+26,2 %. Zeit je Taste bzw. Saite auf einem Thread (Taste) bzw. mit dem Pool (Saite). Rangverlust: "
      << rv << (keys.empty() ? std::string() : "; Tasten / Saiten: " + std::string(keyText)) << ".\n";
    char z[512];
    for (const char* inst : {"Harfe", "Cembalo"})
    {
        if (!selected(inst)) continue;
        o << "\n## " << inst << " (Tafel je Taste)\n\n| Taste | f1 Hz | zaehlend | Abel-Smith | Glied | Biquads | Cent | Abklingen % | haelt | s |\n"
                                "|---|---|---|---|---|---|---|---|---|---|\n";
        double sum = 0.0;
        int good = 0, all = 0;
        const int from = std::string(inst) == "Harfe" ? 25 : 29, to = std::string(inst) == "Harfe" ? 104 : 89;
        for (int key = from; key <= to; ++key)
        {
            const std::string name = "T" + std::to_string(key);
            if (!keySelected(name)) continue;
            StringValues s;
            double L = 0.0;
            if (std::string(inst) == "Harfe")
            {
                const auto h = harp(key);
                if (!h) continue;
                std::tie(s, L) = *h;
            }
            else
                std::tie(s, L) = harpsichord(key);
            for (const auto& [version, options] : versions)
            {
                const std::string row = lineName(std::to_string(key), version);
                const auto t0 = std::chrono::steady_clock::now();
                const auto t = mu::designPerKey(s, L, options);
                const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                sum += seconds;
                ++all;
                if (!t)
                {
                    std::snprintf(z, sizeof z, "| %s | — | — | — | — | — | — | — | nicht rechenbar | %.1f |\n", row.c_str(), seconds);
                    o << z;
                    continue;
                }
                good += t->rating.holds();
                std::snprintf(z, sizeof z, "| %s | %.2f | %d | %d | T%d | %zu | %.2f | %.2f | %s | %.1f |\n", row.c_str(), t->fundamentalHz,
                              t->countingWithExtra, t->abelSmith, t->filter.termOrder, t->filter.chain.size(), t->rating.centLargest,
                              t->rating.decayLargest, t->rating.holds() ? "ja" : "**nein**", seconds);
                o << z;
                effortLine(inst, name, version, t->effort);
                std::printf("%s %s %s %.1f s\n", inst, name.c_str(), version.c_str(), seconds);
            }
        }
        std::snprintf(z, sizeof z, "\n%s: %d von %d Tasten halten UL2 a; Entwurf zusammen %.1f s.\n", inst, good, all, sum);
        o << z;
    }
    for (const char* inst : {"Gitarre", "Laute", "Oud"})
    {
        if (!selected(inst)) continue;
        o << "\n## " << inst << " (je Saite gebunden)\n\n| Saite | Biquads | Start | Daempfung | Buende | halb | Achtel | fremd Cent | "
                                "fremd Abklingen % | haelt | s |\n|---|---|---|---|---|---|---|---|---|---|---|\n";
        double sum = 0.0;
        for (const NamedString& b : stringsOf(inst))
        {
            if (!keySelected(b.name)) continue;
            for (const auto& [version, options] : versions)
            {
                const std::string row = lineName(b.name, version);
                const auto t0 = std::chrono::steady_clock::now();
                const auto t = mu::designPerString(b.string, b.scaleLength, b.frets, options);
                const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                sum += seconds;
                if (!t)
                {
                    o << "| " << row << " | — | — | — | — | — | — | — | — | nicht rechenbar | " << seconds << " |\n";
                    continue;
                }
                const bool h =
                    t->fretsRating.holds() && t->halfRating.holds() && t->eighthRating.holds() && t->foreignRating.holds();
                std::snprintf(z, sizeof z, "| %s | %zu | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %s | %.1f |\n", row.c_str(),
                              t->radiusSeries.size(), t->startFactor, t->damping, t->fretsRating.centLargest,
                              t->halfRating.centLargest, t->eighthRating.centLargest, t->foreignRating.centLargest,
                              t->foreignRating.decayLargest, h ? "ja" : "**nein**", seconds);
                o << z;
                effortLine(inst, b.name, version, t->effort);
                std::printf("%s %s %s %.1f s\n", inst, b.name.c_str(), version.c_str(), seconds);
            }
        }
        std::snprintf(z, sizeof z, "\n%s: Entwurf zusammen %.1f s.\n", inst, sum);
        o << z;
    }
    o << effort.str();
    std::ofstream(target) << o.str();
    MESSAGE("written: " << std::string(target));
}
