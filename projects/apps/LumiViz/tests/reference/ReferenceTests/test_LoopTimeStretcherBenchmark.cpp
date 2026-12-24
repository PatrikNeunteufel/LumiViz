/**
 ****************************************************************************************
 * @file   test_LoopDehnerPruefstein.cpp
 * @brief  Loop, Stufe 15h: TD-PSOLA und der Pruefstein der Dehner an gerechneten Stimmen
 *         (docs/audio/Loop_Konzept.md §4p, Entscheid Patrik WV6 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. **Gerechnete Stimmen** mit bekannten Formanten: ein
 * Rosenberg-Puls (Rosenberg 1971, Oeffnen 40 %, Schliessen 16 % der Periode), abgeleitet (die
 * Abstrahlung am Mund), durch drei Resonatoren in Reihe (F1–F3 nach Peterson & Barney 1952,
 * Mittelwerte Maenner und Frauen; Bandbreite 50 Hz + 6 % der Frequenz — von Claude gesetzt).
 *
 * Gemessen je Stimme, Tonhoehe und Umsetzung — **ohne pYIN**, damit der Pruefstein nicht misst,
 * was er an PSOLA prueft:
 * - **Fehler der Zieltonhoehe** in Cent: alle 20 ms der Grundton am Ergebnis gegen den am Klang mal
 *   β, beide als Summe der Teiltoene im Spektrum (2048 Werte, ±100 Cent um den bekannten Ton), der
 *   Median des Betrags in der Mitte.
 * - **Huelle:** die Pegel der Teiltoene (Leistung im Band ±f0/4, eine Sekunde, Hann) bis 4,5 kHz
 *   gegen die Huelle des Klangs an derselben Frequenz (linear zwischen seinen Teiltoenen), ohne den
 *   mittleren Versatz — Effektivwert in dB.
 * - **Formantlage** F1 und F2: der hoechste Teilton zwischen den Mitten zu den Nachbarformanten,
 *   parabolisch verfeinert, am Ergebnis gegen den Klang in Prozent (nur an einem Gipfel).
 * - **Pegel** gegen den Klang, und **Pegel gegen die Huelle** (die Leistung der neuen Teiltoene
 *   gegen die, die die Huelle des Klangs dort vorhersagt), in dB.
 * - **Nebengeraeusch:** Leistung ausserhalb der Baender um die Teiltoene gegen die ganze, in dB.
 * - **Rechenzeit** in Prozent der Echtzeit.
 *
 * Der dauerhafte Fall prueft PSOLA an zwei Stimmen und ±5 Halbtoenen und dass der Pruefstein
 * Signalsmith ohne Formanterhalt als solchen erkennt. **Der volle Pruefstein** mit
 * `LUMIVIZ_PRUEFSTEIN_15H=<Ordner>`: acht Stimmen, sechs Tonhoehen und eine Dehnung, jede
 * Umsetzung, dazu Signalsmith mit Formanterhalt (`dehnerSignalsmithFormanten`); schreibt `pruefstein.md` und die Hoerproben dorthin; mit
 * `LUMIVIZ_VOCADITO=<Ordner von vocadito>` dazu zwei echte Stimmen als Hoerproben.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/WavFile.hpp"
#include "loop/Recording.hpp"  // schreibeWav
#include "loop/TimeStretcher.hpp"
#include "InstrumentCore/Fft.hpp"
#include "loop/PYin.hpp"
#include "loop/Psola.hpp"

#include <QDir>
#include <QFile>
#include <QString>
#include <QTextStream>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;
constexpr double kEnvelopeToHz = 4500.0;

struct Voice
{
    const char* name;
    double f0;
    std::array<double, 3> formants;
    double vibratoCent = 0.0;  ///< Ausschlag, 5,5 Hz
};

/// Peterson & Barney 1952, Tab. II (Mittelwerte): Maenner /a/ 730, 1090, 2440; /i/ 270, 2290,
/// 3010; Frauen /a/ 850, 1220, 2810; /u/ 370, 950, 2670.
const std::array<Voice, 8> kVoices{{
    {"man_a_110", 110.0, {730.0, 1090.0, 2440.0}},
    {"man_i_130", 130.0, {270.0, 2290.0, 3010.0}},
    {"woman_a_220", 220.0, {850.0, 1220.0, 2810.0}},
    {"woman_u_262", 262.0, {370.0, 950.0, 2670.0}},
    {"woman_a_330", 330.0, {850.0, 1220.0, 2810.0}},
    {"woman_i_392", 392.0, {310.0, 2790.0, 3310.0}},
    {"woman_a_440", 440.0, {850.0, 1220.0, 2810.0}},
    {"man_a_165_vibrato", 165.0, {730.0, 1090.0, 2440.0}, 40.0},
}};

/// Der Anteil der Rahmen, die pYIN gesungen findet (die Stimme singt durchgehend).
double sungPercent(const std::vector<float>& d)
{
    const PitchContour v = measurePitchContour(d, kRate);
    std::size_t sung = 0;
    for (const float f : v.hz) sung += f > 0.0f ? 1 : 0;
    return v.hz.empty() ? 0.0 : 100.0 * static_cast<double>(sung) / static_cast<double>(v.hz.size());
}

/// Die Stimme, `frames` lang, Mono auf beiden Seiten, Gipfel 0,5.
std::vector<float> voice(const Voice& s, std::int64_t frames)
{
    std::vector<double> x(static_cast<std::size_t>(frames));
    double phase = 0.0;  // in Perioden
    double previous = 0.0;
    for (std::int64_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / kRate;
        const double f = s.f0 * std::pow(2.0, s.vibratoCent / 1200.0 * std::sin(2.0 * std::numbers::pi * 5.5 * t));
        phase += f / kRate;
        const double p = phase - std::floor(phase);
        double flow = 0.0;  // Rosenberg: oeffnen 0 … 0,4, schliessen 0,4 … 0,56
        if (p < 0.4)
            flow = 0.5 * (1.0 - std::cos(std::numbers::pi * p / 0.4));
        else if (p < 0.56)
            flow = std::cos(std::numbers::pi * (p - 0.4) / (2.0 * 0.16));
        x[static_cast<std::size_t>(i)] = flow - previous;
        previous = flow;
    }
    for (const double fz : s.formants)
    {
        const double r = std::exp(-std::numbers::pi * (50.0 + 0.06 * fz) / kRate);
        const double c = 2.0 * r * std::cos(2.0 * std::numbers::pi * fz / kRate);
        const double g = 1.0 - c + r * r;  // 1 bei 0 Hz
        double y1 = 0.0;
        double y2 = 0.0;
        for (double& w : x)
        {
            const double y = g * w + c * y1 - r * r * y2;
            y2 = y1;
            y1 = y;
            w = y;
        }
    }
    double isPeak = 0.0;
    for (const double w : x) isPeak = std::max(isPeak, std::abs(w));
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (std::int64_t i = 0; i < frames; ++i)
        d[static_cast<std::size_t>(2 * i)] = d[static_cast<std::size_t>(2 * i + 1)] =
            static_cast<float>(0.5 * x[static_cast<std::size_t>(i)] / isPeak);
    return d;
}

double median(std::vector<double> w)
{
    if (w.empty()) return 0.0;
    std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(w.size() / 2), w.end());
    return w[w.size() / 2];
}

/// Das Leistungsspektrum von `laenge` Abtastwerten ab `von` (links), Hann, aufgefuellt auf
/// `punkte`; Bin k bei k · rate / punkte.
struct Spectrum
{
    std::vector<double> power;
    double binHz = 0.0;

    /// Die Leistung zwischen zwei Frequenzen (Bins einschliesslich).
    [[nodiscard]] double band(double fromHz, double toHz) const
    {
        const auto a = static_cast<std::size_t>(std::max(0.0, std::ceil(fromHz / binHz)));
        const auto b = std::min(power.size() - 1, static_cast<std::size_t>(std::floor(toHz / binHz)));
        double s = 0.0;
        for (std::size_t k = a; k <= b; ++k) s += power[k];
        return s;
    }
    /// Der Betrag an `hz`, zwischen den Bins linear (fuer die Suche nach dem Grundton).
    [[nodiscard]] double magnitudeAt(double hz) const
    {
        const double k = hz / binHz;
        const auto u = static_cast<std::size_t>(k);
        if (u + 1 >= power.size()) return 0.0;
        const double f = k - static_cast<double>(u);
        return (1.0 - f) * std::sqrt(power[u]) + f * std::sqrt(power[u + 1]);
    }
};

Spectrum spectrum(const std::vector<float>& d, std::int64_t from, std::int64_t length, std::size_t points)
{
    std::vector<double> x(points, 0.0);
    for (std::int64_t i = 0; i < length; ++i)
    {
        const std::int64_t j = from + i;
        if (j < 0 || 2 * j >= static_cast<std::int64_t>(d.size())) continue;
        const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(length)));
        x[static_cast<std::size_t>(i)] = w * d[static_cast<std::size_t>(2 * j)];
    }
    std::vector<std::complex<double>> s(points / 2 + 1);
    lumi::core_models::fft().forward(x, s);
    Spectrum sp;
    sp.binHz = static_cast<double>(kRate) / static_cast<double>(points);
    for (const auto& c : s) sp.power.push_back(std::norm(c));
    return sp;
}

/// Der Grundton nahe `schaetzung`: die Summe der Betraege der Teiltoene bis 3 kHz, gesucht ±100
/// Cent in Schritten von 0,5 Cent, parabolisch verfeinert. Unabhaengig von pYIN — der Pruefstein
/// soll nicht messen, was er an PSOLA prueft.
double fundamentalAt(const Spectrum& sp, double estimate)
{
    const auto sum = [&sp](double f0) {
        double s = 0.0;
        for (int h = 1; h * f0 < 3000.0; ++h) s += sp.magnitudeAt(h * f0);
        return s;
    };
    int best = 0;
    double bestValue = -1.0;
    std::vector<double> values;
    for (int c = -200; c <= 200; ++c)
    {
        values.push_back(sum(estimate * std::pow(2.0, c / 2400.0)));
        if (values.back() > bestValue)
        {
            bestValue = values.back();
            best = c;
        }
    }
    double offset = 0.0;
    const auto i = static_cast<std::size_t>(best + 200);
    if (i > 0 && i + 1 < values.size())
    {
        const double denominator = values[i - 1] - 2.0 * values[i] + values[i + 1];
        if (denominator < 0.0) offset = std::clamp(0.5 * (values[i - 1] - values[i + 1]) / denominator, -0.5, 0.5);
    }
    return estimate * std::pow(2.0, (best + offset) / 2400.0);
}

/// Der Grundton der Stimme bei Abtastwert t des Klangs (bekannt, mit Vibrato).
double expectedF0(const Voice& s, double t)
{
    return s.f0 * std::pow(2.0, s.vibratoCent / 1200.0 * std::sin(2.0 * std::numbers::pi * 5.5 * t / kRate));
}

/// Der Fehler der Zieltonhoehe in Cent: je 20 ms in der Mitte der Grundton am Ergebnis gegen den
/// am Klang mal β (beide mit `grundtonBei` ueber 2048 Abtastwerte), Median des Betrags. Bei
/// Dehnung liegt Abtastwert t des Ergebnisses bei t · Verhaeltnis im Klang.
double centError(const Voice& s, const std::vector<float>& in, const std::vector<float>& out, double beta)
{
    const auto n = static_cast<std::int64_t>(in.size() / 2);
    const auto outN = static_cast<std::int64_t>(out.size() / 2);
    const double ratio = static_cast<double>(n) / static_cast<double>(outN);
    std::vector<double> errorText;
    for (std::int64_t t = outN / 4; t < 3 * outN / 4; t += kRate / 50)
    {
        const double tIn = static_cast<double>(t) * ratio;
        const double f0In = fundamentalAt(spectrum(in, std::llround(tIn) - 1024, 2048, 16384), expectedF0(s, tIn));
        const double f0Out = fundamentalAt(spectrum(out, t - 1024, 2048, 16384), f0In * beta);
        errorText.push_back(std::abs(1200.0 * std::log2(f0Out / (f0In * beta))));
    }
    return median(errorText);
}

/// Die Teiltoene einer Sekunde ab `von`: je Teilton Frequenz und Amplitude aus der Leistung im Band
/// ±f0/4 (unempfindlich gegen ein wenig Fehler im Grundton).
struct Partial
{
    double hz;
    double amplitude;
};

std::vector<Partial> partials(const Spectrum& sp, double f0, double toHz)
{
    std::vector<Partial> t;
    for (int h = 1; h * f0 < toHz; ++h) t.push_back({h * f0, std::sqrt(sp.band((h - 0.25) * f0, (h + 0.25) * f0))});
    return t;
}

double db(double a)
{
    return 20.0 * std::log10(std::max(a, 1e-12));
}

/// Die Huelle (dB) an `hz`, linear zwischen den Teiltoenen; ausserhalb NaN.
double envelopeAt(const std::vector<Partial>& t, double hz)
{
    for (std::size_t i = 1; i < t.size(); ++i)
        if (hz >= t[i - 1].hz && hz <= t[i].hz)
        {
            const double f = (hz - t[i - 1].hz) / (t[i].hz - t[i - 1].hz);
            return db(t[i - 1].amplitude) + f * (db(t[i].amplitude) - db(t[i - 1].amplitude));
        }
    return std::nan("");
}

/// Wie weit der Pegel von dem abweicht, den die Huelle des Klangs vorhersagt: die Leistung der
/// Teiltoene des Ergebnisses gegen die Leistung der Huelle an ihren Frequenzen, in dB. Bei 0 dB
/// folgt ein Pegelverlust allein daraus, dass die neuen Teiltoene anders unter den Formanten liegen.
double levelAgainstEnvelope(const std::vector<Partial>& in, const std::vector<Partial>& out)
{
    double actual = 0.0;
    double target = 0.0;
    for (const Partial& t : out)
    {
        const double h = envelopeAt(in, t.hz);
        if (std::isnan(h)) continue;
        actual += t.amplitude * t.amplitude;
        target += std::pow(10.0, h / 10.0);
    }
    return target > 0.0 ? 10.0 * std::log10(actual / target) : std::nan("");
}

/// Der Fehler der Huelle in dB: Effektivwert ohne mittleren Versatz.
double envelopeError(const std::vector<Partial>& in, const std::vector<Partial>& out)
{
    std::vector<double> d;
    for (const Partial& t : out)
    {
        const double h = envelopeAt(in, t.hz);
        if (!std::isnan(h)) d.push_back(db(t.amplitude) - h);
    }
    if (d.empty()) return 99.0;
    double mean = 0.0;
    for (const double w : d) mean += w;
    mean /= static_cast<double>(d.size());
    double sum = 0.0;
    for (const double w : d) sum += (w - mean) * (w - mean);
    return std::sqrt(sum / static_cast<double>(d.size()));
}

/// Die Lage des Formanten i: der hoechste Teilton zwischen den Mitten zu den Nachbarformanten
/// (unter F1 ab 0,6 · F1), parabolisch in dB ueber seine Nachbarn. 0 = nicht zu messen (kein
/// Gipfel: der hoechste ist kleiner als ein Nachbar ausserhalb des Bereichs, oder ohne Nachbarn).
double formant(const std::vector<Partial>& t, const std::array<double, 3>& f, std::size_t i)
{
    const double bottom = i == 0 ? 0.6 * f[0] : 0.5 * (f[i - 1] + f[i]);
    const double top = i + 1 < f.size() ? 0.5 * (f[i] + f[i + 1]) : 1.3 * f[i];
    std::size_t best = t.size();
    for (std::size_t k = 0; k < t.size(); ++k)
        if (t[k].hz >= bottom && t[k].hz <= top && (best == t.size() || t[k].amplitude > t[best].amplitude)) best = k;
    if (best == t.size() || best == 0 || best + 1 >= t.size()) return 0.0;
    if (t[best - 1].amplitude > t[best].amplitude || t[best + 1].amplitude > t[best].amplitude) return 0.0;
    const double a = db(t[best - 1].amplitude);
    const double b = db(t[best].amplitude);
    const double c = db(t[best + 1].amplitude);
    const double denominator = a - 2.0 * b + c;
    const double delta = denominator < 0.0 ? std::clamp(0.5 * (a - c) / denominator, -0.5, 0.5) : 0.0;
    return t[best].hz + delta * (t[best + 1].hz - t[best].hz);
}

double effective(const std::vector<float>& d, std::int64_t from, std::int64_t to)
{
    double sum = 0.0;
    for (std::int64_t i = from; i < to; ++i) sum += static_cast<double>(d[static_cast<std::size_t>(2 * i)]) * d[static_cast<std::size_t>(2 * i)];
    return std::sqrt(sum / static_cast<double>(to - from));
}

/// Leistung ausserhalb der Baender ±f0/4 um die Teiltoene gegen die ganze, in dB, bis 20 kHz.
double sideNoise(const Spectrum& sp, double f0)
{
    double part = 0.0;
    for (const Partial& t : partials(sp, f0, 20000.0)) part += t.amplitude * t.amplitude;
    const double all = sp.band(0.75 * f0, 20000.0);
    return 10.0 * std::log10(std::max(all - part, all * 1e-9) / all);
}

/// Ein Ergebnis des Pruefsteins.
struct Measurement
{
    double cent = 0.0;
    double envelopeDb = 0.0;
    double f1Percent = std::nan("");
    double f2Percent = std::nan("");
    double f1Hz = 0.0;
    double f2Hz = 0.0;
    double levelDb = 0.0;
    double levelEnvelopeDb = std::nan("");  ///< `pegelGegenHuelle`
    double secondaryDb = 0.0;   ///< des Ergebnisses
    double sideInDb = 0.0;  ///< des Klangs
    double ms = 0.0;
};

/// Eine Stimme durch eine Umsetzung, `ht` Halbtoene, Laenge mal `dehnung`; gemessen in der Mitte.
Measurement miss(const TimeStretcher& u, const Voice& s, const std::vector<float>& in, double ht, double stretch,
             std::vector<float>* output = nullptr)
{
    const auto n = static_cast<std::int64_t>(in.size() / 2);
    const auto outN = static_cast<std::int64_t>(std::llround(static_cast<double>(n) * stretch));
    const auto start = std::chrono::steady_clock::now();
    std::vector<float> out = u.compute(in, kRate, outN, [ht](std::int64_t) { return ht; });
    Measurement m;
    m.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    const double beta = std::pow(2.0, ht / 12.0);
    m.cent = centError(s, in, out, beta);
    const std::int64_t centerIn = n / 2 - kRate / 2;
    const std::int64_t centerOut = outN / 2 - kRate / 2;
    if (s.vibratoCent == 0.0)
    {
        const Spectrum se = spectrum(in, centerIn, kRate, 65536);
        const Spectrum sa = spectrum(out, centerOut, kRate, 65536);
        const double f0In = fundamentalAt(se, s.f0);
        const double f0Out = fundamentalAt(sa, f0In * beta);
        const std::vector<Partial> te = partials(se, f0In, kEnvelopeToHz);
        const std::vector<Partial> ta = partials(sa, f0Out, kEnvelopeToHz);
        m.envelopeDb = envelopeError(te, ta);
        m.levelEnvelopeDb = levelAgainstEnvelope(te, ta);
        const double f1e = formant(te, s.formants, 0);
        const double f1a = formant(ta, s.formants, 0);
        const double f2e = formant(te, s.formants, 1);
        const double f2a = formant(ta, s.formants, 1);
        m.f1Hz = f1a;
        m.f2Hz = f2a;
        if (f1e > 0.0 && f1a > 0.0) m.f1Percent = 100.0 * (f1a / f1e - 1.0);
        if (f2e > 0.0 && f2a > 0.0) m.f2Percent = 100.0 * (f2a / f2e - 1.0);
        m.secondaryDb = sideNoise(sa, f0Out);
        m.sideInDb = sideNoise(se, f0In);
    }
    m.levelDb = db(effective(out, centerOut, centerOut + kRate)) - db(effective(in, centerIn, centerIn + kRate));
    if (output) *output = std::move(out);
    return m;
}

/// Kurzname einer Umsetzung fuer Dateien und Tabellen.
std::string brief(const TimeStretcher& u)
{
    if (u.name().rfind("TD-PSOLA", 0) == 0) return "psola";
    return u.keepsFormants() ? "signalsmith_formants" : "signalsmith";
}

QString number(double w, int positions = 1)
{
    return std::isnan(w) ? QStringLiteral("–") : QString::number(w, 'f', positions);
}

}  // namespace

TEST_SUITE("LoopTimeStretcherBenchmark")
{
    TEST_CASE("Loop time stretcher 15h markers: one per period and without a change PSOLA gives the sound back")
    {
        const Voice& s = kVoices[0];
        const std::vector<float> in = voice(s, 2 * kRate);
        std::vector<double> mono(in.size() / 2);
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = in[2 * i];
        const std::vector<PsolaMarker> markers = psolaMarkers(mono, kRate, measurePitchContour(in, kRate));
        // in der Mitte gesungen, Abstand eine Periode (auf 3 %) bei 95 % der Marken
        int good = 0;
        int all = 0;
        for (std::size_t i = 1; i < markers.size(); ++i)
        {
            if (markers[i].position < kRate / 2 || markers[i].position > 3 * kRate / 2) continue;
            ++all;
            CHECK(markers[i].sung);
            const double distance = static_cast<double>(markers[i].position - markers[i - 1].position);
            if (std::abs(distance / (kRate / s.f0) - 1.0) < 0.03) ++good;
        }
        CHECK(all == doctest::Approx(s.f0).epsilon(0.02));
        CHECK(good >= 0.95 * all);
        // Stille hat Marken alle 5 ms und ist nicht gesungen
        const std::vector<double> still(static_cast<std::size_t>(kRate / 10), 0.0);
        const std::vector<PsolaMarker> empty = psolaMarkers(still, kRate, measurePitchContour(std::vector<float>(kRate / 5, 0.0f), kRate));
        REQUIRE(empty.size() == 20);
        CHECK(empty[1] == PsolaMarker{240, false});

        // ohne Aenderung: die Koerner ergeben den Klang wieder (zwischen der ersten und letzten Marke)
        const std::vector<float> out = timeStretcherPsola()->compute(in, kRate, 2 * kRate, {});
        double largest = 0.0;
        for (std::int64_t i = kRate / 10; i < 2 * kRate - kRate / 10; ++i)
            largest = std::max(largest, static_cast<double>(std::abs(out[static_cast<std::size_t>(2 * i)] - in[static_cast<std::size_t>(2 * i)])));
        CHECK(largest < 1e-6);
    }

    TEST_CASE("Loop time stretcher 15h benchmark: PSOLA holds formants and hits the pitch")
    {
        const std::unique_ptr<TimeStretcher> psola = timeStretcherPsola();
        const std::unique_ptr<TimeStretcher> signalsmith = std::move(timeStretcherImplementations().front());
        for (const Voice* s : {&kVoices[0], &kVoices[2]})
        {
            const std::string name = s->name;
            CAPTURE(name);
            const std::vector<float> in = voice(*s, 2 * kRate);
            for (const double ht : {-5.0, 5.0})
            {
                CAPTURE(ht);
                const Measurement p = miss(*psola, *s, in, ht, 1.0);
                MESSAGE("PSOLA " << name << " " << ht << ": " << p.cent << " cents, envelope " << p.envelopeDb << " dB, F1 "
                                 << p.f1Percent << " %, F2 " << p.f2Percent << " %, level " << p.levelDb << " dB, beside "
                                 << p.secondaryDb << " dB (sound " << p.sideInDb << ")");
                CHECK(p.cent < 5.0);
                CHECK(p.envelopeDb < 3.0);
                CHECK(std::abs(p.levelDb) < 3.0);
                // ohne Formanterhalt wandert die Huelle mit: der Pruefstein muss das sehen
                const Measurement g = miss(*signalsmith, *s, in, ht, 1.0);
                CHECK(g.cent < 5.0);
                CHECK(g.envelopeDb > 2.0 * p.envelopeDb);
            }
        }
    }

    TEST_CASE("Loop time stretcher 15h benchmark in full (LUMIVIZ_PRUEFSTEIN_15H)")
    {
        const QString folder = qEnvironmentVariable("LUMIVIZ_PRUEFSTEIN_15H");
        if (folder.isEmpty())
        {
            MESSAGE("LUMIVIZ_PRUEFSTEIN_15H not set — the full benchmark does not run");
            return;
        }
        REQUIRE(QDir().mkpath(folder));
        std::vector<std::unique_ptr<TimeStretcher>> all = timeStretcherImplementations();
        // zum Vergleich: Signalsmith mit Formanterhalt (der Gegenkandidat)
        all.insert(all.begin() + 1, timeStretcherSignalsmithFormants());
        const std::array<double, 6> pitches{-12.0, -7.0, -3.0, 3.0, 7.0, 12.0};
        QString text;
        QTextStream t(&text);
        t << "# Prüfstein 15h — Dehner an gerechneten Stimmen\n\n"
          << "Geschrieben von `test_LoopDehnerPruefstein.cpp` (`LUMIVIZ_PRUEFSTEIN_15H`). Je Zeile: Fehler der "
             "Zieltonhöhe (Median, Cent), Fehler der Hülle bis 4,5 kHz (dB), Lage F1 und F2 gegen den Klang (%), "
             "Pegel gegen den Klang (dB), Pegel gegen die Hülle des Klangs an den neuen Teiltönen (dB; 0 = der "
             "Pegel folgt allein den Formanten), Nebengeräusch des Ergebnisses (dB, in Klammern der Klang).\n\n";
        std::map<std::string, double> msJe;
        std::map<std::string, double> secondsPer;
        for (const Voice& s : kVoices)
        {
            const std::vector<float> in = voice(s, 3 * kRate);
            REQUIRE(writeWav(QDir(folder).filePath(QString::fromLatin1(s.name) + QStringLiteral("_0.wav")), in, kRate));
            t << "## " << s.name << " (F " << s.formants[0] << ", " << s.formants[1] << ", " << s.formants[2] << " Hz"
              << (s.vibratoCent > 0.0 ? ", Vibrato ±40 Cent" : "") << ")\n\n"
              << "pYIN findet am Klang " << number(sungPercent(in)) << " % der Rahmen gesungen (PSOLA verschiebt nur, wo "
              << "gesungen).\n\n"
              << "| Umsetzung | Halbtöne | Dauer | Cent | Hülle dB | F1 % | F2 % | F1 Hz | F2 Hz | Pegel dB | Pegel gegen Hülle dB | Neben dB |\n"
              << "|---|---|---|---|---|---|---|---|---|---|---|---|\n";
            std::vector<std::pair<double, double>> cases;
            for (const double ht : pitches) cases.emplace_back(ht, 1.0);
            cases.emplace_back(0.0, 1.25);
            for (const auto& [ht, stretch] : cases)
                for (const auto& u : all)
                {
                    std::vector<float> out;
                    const Measurement m = miss(*u, s, in, ht, stretch, &out);
                    msJe[brief(*u)] += m.ms;
                    secondsPer[brief(*u)] += 3.0 * stretch;
                    t << "| " << QString::fromStdString(brief(*u)) << " | " << ht << " | " << stretch << " | " << number(m.cent)
                      << " | " << (s.vibratoCent > 0.0 ? QStringLiteral("–") : number(m.envelopeDb)) << " | " << number(m.f1Percent)
                      << " | " << number(m.f2Percent) << " | " << number(m.f1Hz, 0) << " | " << number(m.f2Hz, 0) << " | "
                      << number(m.levelDb) << " | " << number(m.levelEnvelopeDb) << " | "
                      << (s.vibratoCent > 0.0 ? QStringLiteral("–") : number(m.secondaryDb) + QStringLiteral(" (") + number(m.sideInDb) + QStringLiteral(")"))
                      << " |\n";
                    const QString file = QStringLiteral("%1_%2%3_%4.wav")
                                              .arg(QString::fromLatin1(s.name))
                                              .arg(ht > 0.0 ? QStringLiteral("+") : QString())
                                              .arg(stretch == 1.0 ? QString::number(ht) : QStringLiteral("stretch125"))
                                              .arg(QString::fromStdString(brief(*u)));
                    REQUIRE(writeWav(QDir(folder).filePath(file), out, kRate));
                }
            t << "\n";
        }
        t << "## Rechenzeit (Release oder Testing, wie gebaut)\n\n| Umsetzung | % der Echtzeit |\n|---|---|\n";
        for (const auto& [name, ms] : msJe) t << "| " << QString::fromStdString(name) << " | " << number(ms / 10.0 / secondsPer[name], 2) << " |\n";

        // echte Stimmen (vocadito, CC BY 4.0) nur als Hoerproben
        const QString vocadito = qEnvironmentVariable("LUMIVIZ_VOCADITO");
        if (!vocadito.isEmpty())
            for (const int nr : {2, 4})
            {
                const auto content = lumi::audio::readWav(QDir(vocadito).filePath(QStringLiteral("Audio/vocadito_%1.wav").arg(nr)));
                REQUIRE(content.has_value());
                std::vector<float> in = content->stereo;
                in.resize(std::min<std::size_t>(in.size(), static_cast<std::size_t>(2 * 8 * content->rate)));
                const QString name = QStringLiteral("vocadito_%1").arg(nr);
                REQUIRE(writeWav(QDir(folder).filePath(name + QStringLiteral("_0.wav")), in, content->rate));
                for (const double ht : {-7.0, -3.0, 3.0, 7.0})
                    for (const auto& u : all)
                    {
                        const std::vector<float> out = u->compute(in, content->rate, static_cast<std::int64_t>(in.size() / 2),
                                                                 [ht](std::int64_t) { return ht; });
                        const QString probe = QStringLiteral("%1_%2%3_%4.wav")
                                                  .arg(name)
                                                  .arg(ht > 0.0 ? QStringLiteral("+") : QString())
                                                  .arg(ht)
                                                  .arg(QString::fromStdString(brief(*u)));
                        REQUIRE(writeWav(QDir(folder).filePath(probe), out, content->rate));
                    }
            }

        QFile file(QDir(folder).filePath(QStringLiteral("pruefstein.md")));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text.toUtf8());
        MESSAGE("pruefstein.md and listening samples under " << folder.toStdString());
    }
}
