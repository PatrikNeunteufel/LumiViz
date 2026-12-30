/**
 * S325 (37-1): Zielgroessen der Rohrblaetter. Fassung von `../../bogen-saite/proben/2026-12-26_S311_ziele_messung.cpp` (geschrieben von
 * `.claude/handover/s325/make_measure.py`). Anders sind Zerlegung und Tonhoehe. An Oboe und Fagott ist der Grundton schwach, YIN nimmt
 * dort 1/2, 3/4 oder 4/5 der Periode. Hat ein Lauf so viele Stuecke, wie sein Name Toene nennt, bestimmt deshalb die Reihenfolge die Taste, und die
 * Tonhoehe wird nur bis 2 Halbtoene ueber ihr gesucht (Gegenprobe ueber einen Kamm von 12 Teiltoenen, S325). Kurze Pausen findet ein zweiter
 * Durchgang mit Rahmen von 10 ms. Dazu liest es `.aiff`. Der Rest ist unveraendert:
 *
 * S311 (36-2): Zielgroessen der Klasse 3 an Aufnahmen (Iowa MIS 2012, TinySOL, TU-Note) — mit den Messfunktionen der
 * Bibliothek `InstrumentMeasure`, dieselbe Kette ist spaeter fuer den Kern `bowedString` zu nehmen (Eingabe ist jede WAV).
 *
 *   ziele_messung --test                              bekannte Signale durch die Kette
 *   ziele_messung <liste.tsv> <ausgabe> [threads] [filter]   schreibt <ausgabe>_arco.tsv und <ausgabe>_pizz.tsv
 *
 * Je Ton arco: Lautheit (BS.1770, Maximum ueber 0,4 s; dazu im gehaltenen Fenster), Tonhoehe und Schwankung, Vibrato,
 * Geraeusch im Kamm (`measureSustainedTone`), Pegel der Teiltoene 1 bis 30 gegen ihre Summe (Leistung ueber beide Kanaele,
 * Rahmen 12 Perioden, Blackman-Harris, an der Tonhoehe des Rahmens), Schwerpunkt, Einschwingen: Zeit vom Einsatz
 * (30 dB unter dem gehaltenen Pegel, wenigstens 10 dB ueber dem Boden) bis 3 dB unter den gehaltenen Pegel und bis die
 * Tonhoehe 25 ms lang auf 50 Cent steht. Je Ton pizz: Lautheit, `measureTone` (Teiltoene, Abklingen, Biegesteife).
 * Mit der Umgebung ZIELE_STUECKE=<ordner> (S317) legt es jeden gezupften Ton ab: float32, 48 kHz, lauterer Kanal, hoechstens 6 s.
 * 96 kHz wird auf 48 kHz gesenkt. Laeufe werden in Toene zerlegt wie in S276 / S279, geprueft an der Tonhoehe.
 */
#include "AudioCore/Loudness.hpp"
#include "AudioCore/WavFormat.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/PartialMeasurement.hpp"
#include "InstrumentMeasure/SustainedTone.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <numbers>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace me = lumi::measure;
namespace
{
constexpr double kPi = std::numbers::pi;
double db(double p) { return 10.0 * std::log10(p + 1e-30); }
double hzVon(int n) { return 440.0 * std::exp2((n - 69) / 12.0); }

struct Ton
{
    std::vector<double> l, r;
    int rate = 0;
    [[nodiscard]] std::size_t n() const { return l.size(); }
};

std::vector<double> halbiere(const std::vector<double>& x)
{
    static const std::vector<double> h = [] {
        constexpr int M = 95;
        std::vector<double> k(2 * M + 1);
        double s = 0.0;
        for (int i = -M; i <= M; ++i)
        {
            const double t = 0.47 * i;
            const double w = 0.42 + 0.5 * std::cos(kPi * i / (M + 1)) + 0.08 * std::cos(2 * kPi * i / (M + 1));
            s += k[static_cast<std::size_t>(i + M)] = (i == 0 ? 0.47 : std::sin(kPi * t) / (kPi * i)) * w;
        }
        for (double& v : k) v /= s;
        return k;
    }();
    const auto M = static_cast<std::ptrdiff_t>(h.size() / 2), n = static_cast<std::ptrdiff_t>(x.size());
    std::vector<double> y(x.size() / 2);
    for (std::ptrdiff_t i = 0; i < static_cast<std::ptrdiff_t>(y.size()); ++i)
    {
        double s = 0.0;
        for (std::ptrdiff_t k = std::max<std::ptrdiff_t>(-M, 2 * i - n + 1); k <= std::min(M, 2 * i); ++k)
            s += h[static_cast<std::size_t>(k + M)] * x[static_cast<std::size_t>(2 * i - k)];
        y[static_cast<std::size_t>(i)] = s;
    }
    return y;
}

bool liesAiff(const std::string& datei, Ton& t)
{
    std::ifstream f(std::filesystem::path(std::u8string(datei.begin(), datei.end())), std::ios::binary);
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)), {});
    if (b.size() < 12 || std::memcmp(b.data(), "FORM", 4) != 0) return std::fprintf(stderr, "Kopf %zu %s\n", b.size(), datei.c_str()), false;
    const auto u32 = [&](std::size_t i) { return (std::uint32_t{b[i]} << 24) | (std::uint32_t{b[i + 1]} << 16) | (std::uint32_t{b[i + 2]} << 8) | b[i + 3]; };
    int kan = 0, bits = 0;
    for (std::size_t i = 12; i + 8 <= b.size();)
    {
        const std::size_t len = u32(i + 4), d = i + 8;
        if (std::memcmp(&b[i], "COMM", 4) == 0)
        {
            kan = b[d + 1];
            bits = b[d + 7];
            const int ex = ((b[d + 8] & 0x7f) << 8 | b[d + 9]) - 16383;
            t.rate = static_cast<int>(std::lround(std::ldexp(static_cast<double>(u32(d + 10)), ex - 31)));
        }
        else if (std::memcmp(&b[i], "SSND", 4) == 0)
        {
            const std::size_t ab = d + 8 + u32(d), by = static_cast<std::size_t>(bits / 8);
            if (kan < 1 || by < 2) return std::fprintf(stderr, "Format %d %d\n", kan, bits), false;
            const std::size_t n = (std::min(b.size(), d + len) - ab) / (by * static_cast<std::size_t>(kan));
            t.l.resize(n);
            t.r.resize(n);
            for (std::size_t q = 0; q < n; ++q)
                for (int c = 0; c < std::min(2, kan); ++c)
                {
                    const std::size_t p = ab + (q * static_cast<std::size_t>(kan) + static_cast<std::size_t>(c)) * by;
                    std::int32_t v = 0;
                    for (std::size_t k = 0; k < by; ++k) v |= static_cast<std::int32_t>(std::uint32_t{b[p + k]} << (24 - 8 * k));
                    (c == 0 ? t.l : t.r)[q] = v / 2147483648.0;
                }
            if (kan == 1) t.r = t.l;
        }
        i = d + len + (len & 1);
    }
    return t.n() > 0;
}

bool lies(const std::string& datei, Ton& t)
{
    if (datei.ends_with(".aif") || datei.ends_with(".aiff"))
    {
        if (!liesAiff(datei, t)) return false;
    }
    else
    {
        const auto w = lumi::audio::readWavFile(std::filesystem::path(std::u8string(datei.begin(), datei.end())));
        if (!w) return false;
        t.rate = w->rate;
        for (std::size_t i = 0; i + 1 < w->stereo.size(); i += 2)
        {
            t.l.push_back(w->stereo[i]);
            t.r.push_back(w->stereo[i + 1]);
        }
    }
    if (t.rate == 96000)
    {
        t.l = halbiere(t.l);
        t.r = halbiere(t.r);
        t.rate = 48000;
    }
    return true;
}

lumi::audio::Loudness lautheit(const Ton& t, std::size_t a, std::size_t b)
{
    // 40 dB angehoben, damit das absolute Tor bei -70 LUFS an leisen Toenen nicht greift
    std::vector<float> s;
    s.reserve(2 * (b - a));
    for (std::size_t i = a; i < b; ++i)
    {
        s.push_back(static_cast<float>(100.0 * t.l[i]));
        s.push_back(static_cast<float>(100.0 * t.r[i]));
    }
    auto e = lumi::audio::measureLoudness(s, t.rate);
    e.lufs -= 40.0;
    e.momentaryMaxLufs -= 40.0;
    e.peakDb -= 40.0;
    return e;
}

std::vector<double> leistung(const Ton& t)
{
    std::vector<double> p(t.n());
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = 0.5 * (t.l[i] * t.l[i] + t.r[i] * t.r[i]);
    return p;
}

const std::vector<double>& lauterKanal(const Ton& t)
{
    double a = 0.0, b = 0.0;
    for (std::size_t i = 0; i < t.n(); ++i) a += t.l[i] * t.l[i], b += t.r[i] * t.r[i];
    return a >= b ? t.l : t.r;
}

/// Median der stimmhaften Tonhoehe in [a, b); 0 ohne.
double tonhoeheMedian(const std::vector<double>& x, std::size_t a, std::size_t b, int rate, double von, double bis)
{
    if (b <= a) return 0.0;
    const auto th = me::pitch(std::span<const double>(x).subspan(a, b - a), rate, von, bis, std::max(0.04, 2.5 / von), 0.01, 0.2);
    std::vector<double> h;
    for (double f : th.hz)
        if (f > 0.0) h.push_back(f);
    if (h.size() < 3) return 0.0;
    std::nth_element(h.begin(), h.begin() + static_cast<std::ptrdiff_t>(h.size() / 2), h.end());
    return h[h.size() / 2];
}

/// Das gehaltene Fenster wie `me::heldWindow` (laengste Strecke bis 6 dB unter dem hoechsten Rahmen, 0,15 s an beiden Enden weg,
/// Boden = leiseste 0,25 s ohne digitale Stille; an Iowa sind die Pausen still geschnitten), aber am Pegel ueber 0,3 s gemittelt: mit Vibrato schwankt der Pegel der Streicher in 50-ms-Rahmen
/// um 5 bis 10 dB (TinySOL, Cello A4), das Fenster der Bibliothek zerfiele dort.
std::optional<me::HeldWindow> gehalten(const std::vector<double>& p, int rate)
{
    const auto r = static_cast<std::size_t>(0.05 * rate);
    std::vector<double> e;
    for (std::size_t i = 0; i + r <= p.size(); i += r)
    {
        double s = 0.0;
        for (std::size_t j = i; j < i + r; ++j) s += p[j];
        e.push_back(s / static_cast<double>(r));
    }
    if (e.size() < 12) return std::nullopt;
    const auto mittel = [&](std::size_t q, std::size_t n) {
        double s = 0.0;
        for (std::size_t u = q; u < q + n; ++u) s += e[u];
        return db(s / static_cast<double>(n));
    };
    me::HeldWindow g;
    g.noiseFloor.db = 1e300;
    for (std::size_t q = 0; q + 5 <= e.size(); ++q)
        if (const double v = mittel(q, 5); v > -150.0 && *std::min_element(e.begin() + static_cast<std::ptrdiff_t>(q), e.begin() + static_cast<std::ptrdiff_t>(q + 5)) > 1e-15 && v < g.noiseFloor.db) g.noiseFloor = {mittel(q, 5), q * r, (q + 5) * r};
    std::vector<double> m;
    for (std::size_t q = 0; q + 6 <= e.size(); ++q) m.push_back(mittel(q, 6));
    const double hoch = *std::max_element(m.begin(), m.end());
    std::size_t besteA = 0, besteL = 0;
    for (std::size_t q = 0; q < m.size();)
    {
        std::size_t w = q;
        while (w < m.size() && m[w] >= hoch - 6.0) ++w;
        if (w - q > besteL) besteL = w - q, besteA = q;
        q = std::max(w, q + 1);
    }
    // der gemittelte Rahmen q deckt [q, q + 6); an beiden Raendern 0,15 s weg
    const std::size_t a = (besteA + 3) * r, b = (besteA + besteL + 5 - 3) * r;
    if (b < a + 6 * r) return std::nullopt;
    g.from = a;
    g.to = b;
    return g;
}

struct Stueck
{
    std::size_t a = 0, b = 0;  ///< Abtastwerte des Tons (mit Vorlauf und Ausklang)
    int midi = 0;
};

/// Hochpass-Leistung in 50-ms-Rahmen (dB): die Zerlegung soll nicht am Trittschall haengen.
std::vector<double> rahmenDb(const std::vector<double>& x, int rate, double hz, std::size_t r)
{
    const double c = std::exp(-2.0 * kPi * hz / rate);
    double y1 = 0.0, x1 = 0.0, z1 = 0.0, w1 = 0.0;
    std::vector<double> e;
    for (std::size_t i = 0; i + r <= x.size(); i += r)
    {
        double s = 0.0;
        for (std::size_t j = i; j < i + r; ++j)
        {
            const double y = c * (y1 + x[j] - x1);
            x1 = x[j];
            y1 = y;
            const double z = c * (z1 + y - w1);
            w1 = y;
            z1 = z;
            s += z * z;
        }
        e.push_back(db(s / static_cast<double>(r)));
    }
    return e;
}

std::vector<Stueck> zerlege(const Ton& t, int von, int bis, bool pizz, const std::string& name, std::string& meldung)
{
    const std::vector<double>& x = lauterKanal(t);
    const auto r = static_cast<std::size_t>(0.05 * t.rate);
    const auto e = rahmenDb(x, t.rate, 0.7 * hzVon(von), r);
    std::vector<double> s = e;
    std::sort(s.begin(), s.end());
    const double boden = s[s.size() / 10], oben = s[s.size() * 95 / 100], schwelle = boden + (pizz ? 0.45 : 0.35) * (oben - boden);
    const std::size_t soll = static_cast<std::size_t>(bis - von + 1);
    std::vector<std::pair<std::size_t, std::size_t>> st;
    const std::size_t mindest = pizz ? 3 : 8;
    for (std::size_t i = 0; i < e.size();)
    {
        if (e[i] <= schwelle)
        {
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        const auto an = [&](std::size_t k) { return k < e.size() && e[k] > schwelle; };
        // ein neuer Anschlag im Ausklang (12 dB in 100 ms) beendet das Stueck auch ohne Stille
        while (j < e.size() && (an(j) || an(j + 1) || an(j + 2)) && !(pizz && j > i + 4 && j + 1 < e.size() && std::max(e[j], e[j + 1]) > e[j - 1] + 12.0)) ++j;
        if (j - i >= mindest) st.emplace_back(i, j);
        i = std::max(j, i + 1);
    }
    if (st.size() != soll)
    {
        // zweiter Durchgang: Rahmen von 10 ms, 24 dB unter dem 80. Perzentil, Stuecke ab 0,35 s
        const auto rf = static_cast<std::size_t>(0.01 * t.rate);
        const auto ef = rahmenDb(x, t.rate, 0.7 * hzVon(von), rf);
        std::vector<double> sf = ef;
        std::sort(sf.begin(), sf.end());
        const double grenze = sf[sf.size() * 8 / 10] - 24.0;
        std::vector<std::pair<std::size_t, std::size_t>> fein;
        for (std::size_t i = 0; i < ef.size();)
        {
            std::size_t j = i;
            while (j < ef.size() && ef[j] > grenze) ++j;
            if (j - i >= 35) fein.emplace_back((i * rf + r - 1) / r, j * rf / r);
            i = j + 1;
        }
        if (fein.size() == soll) st = fein;
    }
    const bool vollstaendig = st.size() == soll;
    while (!st.empty() && st.size() < soll)
    {
        std::size_t k = 0;
        for (std::size_t q = 0; q < st.size(); ++q)
            if (st[q].second - st[q].first > st[k].second - st[k].first) k = q;
        const auto [a, b] = st[k];
        std::vector<std::size_t> laengen;
        for (const auto& q : st) laengen.push_back(q.second - q.first);
        std::sort(laengen.begin(), laengen.end());
        if (static_cast<double>(b - a) < 1.6 * static_cast<double>(laengen[laengen.size() / 2])) break;
        std::size_t m = a + (b - a) / 4;
        for (std::size_t q = m; q < b - (b - a) / 4; ++q)
            if (e[q] < e[m]) m = q;
        st[k] = {a, m};
        st.insert(st.begin() + static_cast<std::ptrdiff_t>(k) + 1, {m + 1, b});
        meldung += name + ": Stueck " + std::to_string(k) + " geteilt\n";
    }
    std::vector<Stueck> aus;
    int davor = von - 1;
    for (std::size_t q = 0; q < st.size(); ++q)
    {
        const std::size_t a = st[q].first * r, b = st[q].second * r, w = b - a;
        const double f = tonhoeheMedian(x, pizz ? a : a + w / 4, pizz ? std::min(t.n(), a + 10 * r) : b - w / 4, t.rate, 0.9 * hzVon(st.size() == soll ? von + static_cast<int>(q) - 1 : davor + 1), 1.12 * hzVon(st.size() == soll ? von + static_cast<int>(q) : davor + 1));
        if (f <= 0.0 && !vollstaendig)
        {
            meldung += name + ": Stueck " + std::to_string(q) + " ohne Tonhoehe\n";
            continue;
        }
        const double m = 69.0 + 12.0 * std::log2(f / 440.0);
        int n = static_cast<int>(std::lround(m));
        // Oktave: der naechste Ton des Laufs, wenn die Tonhoehe bis auf ganze Oktaven passt
        for (const int k : {davor + 1, von + static_cast<int>(q)})
            if (std::abs(m - k) > 6.0 && std::abs((m - k) - 12.0 * std::round((m - k) / 12.0)) < 0.6) n = k;
        // unsauber gegriffen: der Lauf steigt in Halbtoenen, bis 80 Cent neben dem naechsten Ton gilt dieser
        if (davor >= von && std::abs(m - (davor + 1)) < 0.8) n = davor + 1;
        if (vollstaendig) n = von + static_cast<int>(q);
        if (n < von - 2 || n > bis + 8)
        {
            meldung += name + ": Stueck " + std::to_string(q) + " ausserhalb (" + std::to_string(n) + ")\n";
            continue;
        }
        davor = n;
        const std::size_t vor = static_cast<std::size_t>(0.3 * t.rate);
        const std::size_t frei = q == 0 ? 0 : (st[q - 1].second + (pizz ? 0 : 1)) * r;
        const std::size_t ende = pizz ? (q + 1 < st.size() ? st[q + 1].first * r - r : t.n()) : std::min(t.n(), b + r);
        aus.push_back({std::max(frei, a > vor ? a - vor : 0), std::max(ende, std::min(b, t.n())), n});
    }
    if (aus.size() != soll) meldung += name + ": " + std::to_string(aus.size()) + " Toene, der Name sagt " + std::to_string(soll) + "\n";
    return aus;
}

struct Teiltoene
{
    std::vector<double> pegel;  ///< dB gegen die Summe der Teiltoene, 1 bis 30
    double schwerpunkt = 0.0;   ///< Hz, mit der Leistung gewichtet
    double steigung = 0.0;      ///< dB je Oktave, Gerade ueber die Teiltoene bis 5 kHz
};

Teiltoene teiltoene(const Ton& t, std::size_t a, std::size_t b, double f0, double expected)
{
    constexpr int K = 30;
    std::vector<double> p(K, 0.0);
    const auto& haupt = lauterKanal(t);
    const auto th = me::pitch(std::span<const double>(haupt).subspan(a, b - a), t.rate, 0.6 * expected, 1.12 * expected);
    const auto L = std::max(static_cast<std::size_t>(0.046 * t.rate), static_cast<std::size_t>(12.0 * t.rate / f0));
    const std::size_t M = lumi::core_models::powerOfTwoFrom(2 * L);
    const auto w = me::detail::blackmanHarris(L);
    std::vector<double> z(M);
    std::vector<std::complex<double>> X(M / 2 + 1);
    const double binHz = static_cast<double>(t.rate) / static_cast<double>(M), halb = 4.0 * static_cast<double>(M) / static_cast<double>(L);
    for (const auto* k : {&t.l, &t.r})
        for (std::size_t i = a; i + L <= b; i += L / 2)
        {
            const auto j = static_cast<std::size_t>(std::max(0.0, std::round(((static_cast<double>(i - a) + 0.5 * static_cast<double>(L)) / t.rate - 0.02) / th.stepS)));
            double f = j < th.hz.size() && th.hz[j] > 0.0 ? th.hz[j] : f0;
            if (std::abs(std::log2(f / f0)) > 0.1) f = f0;
            std::fill(z.begin(), z.end(), 0.0);
            for (std::size_t q = 0; q < L; ++q) z[q] = (*k)[i + q] * w[q];
            lumi::core_models::fft().forward(z, X);
            for (int h = 1; h <= K && h * f < std::min(16000.0, 0.45 * t.rate); ++h)
            {
                const double m = h * f / binHz;
                for (auto q = static_cast<std::size_t>(std::ceil(m - halb)); static_cast<double>(q) <= m + halb; ++q)
                    if (q < X.size()) p[static_cast<std::size_t>(h - 1)] += std::norm(X[q]);
            }
        }
    Teiltoene e;
    double s = 0.0, sf = 0.0;
    for (int h = 1; h <= K; ++h) s += p[static_cast<std::size_t>(h - 1)], sf += h * f0 * p[static_cast<std::size_t>(h - 1)];
    double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (int h = 1; h <= K; ++h)
    {
        const double v = p[static_cast<std::size_t>(h - 1)];
        e.pegel.push_back(v > 0.0 ? db(v / s) : std::nan(""));
        if (v > 0.0 && h * f0 < 5000.0)
        {
            const double lx = std::log2(h), y = db(v / s);
            n += 1, sx += lx, sy += y, sxx += lx * lx, sxy += lx * y;
        }
    }
    e.schwerpunkt = sf / s;
    e.steigung = n >= 3 ? (n * sxy - sx * sy) / (n * sxx - sx * sx) : std::nan("");
    return e;
}

struct Ansatz
{
    double bis3 = std::nan(""), bisTon = std::nan(""), schwelleDb = 0.0;
};

Ansatz ansatz(const Ton& t, const std::vector<double>& p, const me::HeldWindow& g, double f0)
{
    Ansatz e;
    const auto r = std::max(static_cast<std::size_t>(0.01 * t.rate), static_cast<std::size_t>(2.0 * t.rate / f0));
    const auto h = static_cast<std::size_t>(0.002 * t.rate);
    std::vector<double> d;
    double s = 0.0;
    for (std::size_t j = 0; j < r && j < p.size(); ++j) s += p[j];
    for (std::size_t i = 0; i + r + h <= p.size(); i += h)
    {
        d.push_back(db(std::max(0.0, s) / static_cast<double>(r)));
        for (std::size_t j = 0; j < h; ++j) s += p[i + r + j] - p[i + j];
    }
    std::vector<double> gehalten(d.begin() + static_cast<std::ptrdiff_t>(std::min(d.size() - 1, g.from / h)), d.begin() + static_cast<std::ptrdiff_t>(std::min(d.size(), g.to / h)));
    if (gehalten.empty()) return e;
    std::nth_element(gehalten.begin(), gehalten.begin() + static_cast<std::ptrdiff_t>(gehalten.size() / 2), gehalten.end());
    const double pegel = gehalten[gehalten.size() / 2];
    const double schwelle = std::max(pegel - 30.0, g.noiseFloor.db + 10.0);
    e.schwelleDb = schwelle - pegel;
    // vom gehaltenen Fenster rueckwaerts bis zum Einsatz
    std::size_t ein = std::min(d.size() - 1, g.from / h);
    while (ein > 0 && d[ein] > schwelle) --ein;
    if (ein == 0) return e;
    std::size_t i = ein;
    while (i < d.size() && d[i] < pegel - 3.0) ++i;
    e.bis3 = static_cast<double>(i - ein) * 0.002;
    const std::size_t a = ein * h, b = std::min(t.n(), a + static_cast<std::size_t>(1.0 * t.rate));
    const auto th = me::pitch(std::span<const double>(lauterKanal(t)).subspan(a, b - a), t.rate, 0.6 * f0, 1.12 * f0, std::max(0.02, 1.5 / f0), 0.002);
    std::size_t folge = 0;
    for (std::size_t q = 0; q < th.hz.size(); ++q)
    {
        folge = th.hz[q] > 0.0 && std::abs(1200.0 * std::log2(th.hz[q] / f0)) < 50.0 ? folge + 1 : 0;
        if (folge == 13)
        {
            e.bisTon = static_cast<double>(q - 12) * 0.002;
            break;
        }
    }
    return e;
}

std::string zahl(double v, int st)
{
    if (!std::isfinite(v)) return "nan";
    char s[40];
    std::snprintf(s, sizeof s, "%.*f", st, v);
    return s;
}

const char* kArcoKopf = "quelle\tinstrument\tstaerke\tsaite\tmidi\tdatei\tf0\tcent\tfenster_s\tstimmhaft\tlufs_max\tlufs_gehalten\tspitze_db\tboden_db\tueber_boden_db\t"
                        "sd_cent\tsd_db\tc_0_2\tc_2_8\tc_8_20\td_0_2\td_2_8\td_8_20\tvib_hz\tvib_cent\thn_01_2\thn_2_8\thn_8_16\tgeraeusch_01_2\tgeraeusch_2_8\tgeraeusch_8_16\t"
                        "ueber_boden_01_2\tueber_boden_2_8\tueber_boden_8_16\tschwerpunkt_hz\tsteigung_db_okt\tansatz_3db_s\tansatz_ton_s\tansatz_schwelle_db";
const char* kPizzKopf = "quelle\tinstrument\tstaerke\tsaite\tmidi\tdatei\tf0\tcent\tlufs_max\tspitze_db\tboden_db\tb\tb_fehler\tt60_breit\tschwerpunkt_hz";

struct Eintrag
{
    std::string quelle, inst, technik, staerke, saite, datei;
    int von = 0, bis = 0;
};

std::string kopfFelder(const Eintrag& e, int midi)
{
    return e.quelle + "\t" + e.inst + "\t" + e.staerke + "\t" + e.saite + "\t" + std::to_string(midi) + "\t" + std::filesystem::path(std::u8string(e.datei.begin(), e.datei.end())).filename().string();
}

std::string arcoZeile(const Eintrag& en, const Ton& t, int midi, std::string& meldung)
{
    const auto p = leistung(t);
    const auto g = gehalten(p, t.rate);
    const std::string wer = en.datei + " Taste " + std::to_string(midi);
    if (!g) return meldung += wer + ": kein gehaltenes Fenster\n", "";
    const double soll = hzVon(midi);
    const auto e = me::measureSustainedTone(lauterKanal(t), p, g->from, g->to, t.rate, 0.56 * soll, &g->noiseFloor);
    if (!e.valid)
    {
        meldung += wer + ": nicht stimmhaft, nur Lautheit\n";
        std::string z = kopfFelder(en, midi) + "\tnan\tnan\t" + zahl(e.windowS, 2) + "\t" + zahl(e.voiced, 2) + "\t" + zahl(lautheit(t, 0, t.n()).momentaryMaxLufs, 2) + "\t" + zahl(lautheit(t, g->from, g->to).lufs, 2);
        for (int i = 0; i < 27 + 30; ++i) z += "\tnan";
        return z + "\n";
    }
    const double cent = 1200.0 * std::log2(e.f0 / soll);
    if (std::abs(cent) > 100.0) return meldung += wer + ": Tonhoehe " + zahl(cent, 0) + " Cent daneben\n", "";
    const auto l = lautheit(t, 0, t.n()), lg = lautheit(t, g->from, g->to);
    const auto teile = teiltoene(t, g->from, g->to, e.f0, soll);
    const auto an = ansatz(t, p, *g, e.f0);
    const auto th = me::pitch(std::span<const double>(lauterKanal(t)).subspan(g->from, g->to - g->from), t.rate, 0.6 * soll, 1.12 * soll);
    std::vector<double> huelle(th.hz.size(), 0.0);
    // Oktavspruenge einzelner Rahmen heraus: nur Rahmen bis 100 Cent neben dem Median, Luecken auf den Median
    std::vector<double> rein = th.hz, c;
    for (double& h : rein)
    {
        if (h <= 0.0 || std::abs(1200.0 * std::log2(h / e.f0)) > 100.0) h = e.f0;
        c.push_back(1200.0 * std::log2(h / e.f0));
    }
    const auto cb = me::effectivePerBand(c, th.stepS, {0.0, 2.0, 8.0, 20.0, 100.0});
    const auto v = me::vibrato(rein, huelle, th.stepS, 3.0, 10.0, 0.04);
    std::string z = kopfFelder(en, midi);
    const auto dazu = [&](double w, int st) { z += "\t" + zahl(w, st); };
    dazu(e.f0, 2), dazu(cent, 1), dazu(e.windowS, 2), dazu(e.voiced, 2), dazu(l.momentaryMaxLufs, 2), dazu(lg.lufs, 2), dazu(l.peakDb, 1), dazu(g->noiseFloor.db, 1), dazu(e.toneAboveFloorDb, 1);
    dazu(std::sqrt(cb[0] * cb[0] + cb[1] * cb[1] + cb[2] * cb[2] + cb[3] * cb[3]), 2), dazu(e.sdDbMean, 2);
    for (int i = 0; i < 3; ++i) dazu(cb[static_cast<std::size_t>(i)], 2);
    for (int i = 0; i < 3; ++i) dazu(e.dbBand[static_cast<std::size_t>(i)], 2);
    dazu(v.detected ? v.rateHz : 0.0, 2), dazu(v.detected ? v.depthCent : 0.0, 1);
    for (double x : e.comb.hnDb) dazu(x, 1);
    for (double x : e.comb.againstToneDb) dazu(x, 1);
    for (double x : e.aboveFloorDb) dazu(x, 1);
    dazu(teile.schwerpunkt, 0), dazu(teile.steigung, 2), dazu(an.bis3, 3), dazu(an.bisTon, 3), dazu(an.schwelleDb, 1);
    for (double x : teile.pegel) dazu(x, 1);
    return z + "\n";
}

std::string pizzZeile(const Eintrag& en, const Ton& t, int midi, std::string& meldung)
{
    const std::string wer = en.datei + " Taste " + std::to_string(midi);
    const auto& x = lauterKanal(t);
    const double soll = hzVon(midi);
    const auto m = me::measureTone(x, t.rate, soll, lumi::core_models::fft(), me::Settings{});
    if (!m.detected) return meldung += wer + ": Teiltoene nicht gefunden\n", "";
    const auto l = lautheit(t, 0, t.n());
    // Abklingen des ganzen Tons: Gerade durch die 20-ms-Rahmen von 1 bis 21 dB unter der Spitze, wenn der Boden es laesst
    const auto p = leistung(t);
    const auto r = static_cast<std::size_t>(0.02 * t.rate);
    std::vector<double> d;
    for (std::size_t i = 0; i + r <= p.size(); i += r)
    {
        double s = 0.0;
        for (std::size_t j = i; j < i + r; ++j) s += p[j];
        d.push_back(db(s / static_cast<double>(r)));
    }
    const std::size_t sp = static_cast<std::size_t>(std::max_element(d.begin(), d.end()) - d.begin());
    std::vector<double> s = d;
    std::erase_if(s, [](double v) { return v < -150.0; });
    std::sort(s.begin(), s.end());
    const double boden = s.empty() ? -300.0 : s[s.size() / 20];
    double t60 = std::nan("");
    double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    std::size_t i = sp;
    for (; i < d.size() && d[i] > d[sp] - 21.0; ++i)
    {
        if (d[i] > d[sp] - 1.0) continue;
        const double tx = static_cast<double>(i) * 0.02;
        n += 1, sx += tx, sy += d[i], sxx += tx * tx, sxy += tx * d[i];
    }
    if (i < d.size() && d[sp] - 21.0 > boden + 5.0 && n >= 3) t60 = -60.0 / ((n * sxy - sx * sy) / (n * sxx - sx * sx));
    double ps = 0.0, pf = 0.0;
    for (const auto& k : m.partials) ps += std::pow(10.0, k.startDb / 10.0), pf += k.frequency * std::pow(10.0, k.startDb / 10.0);
    std::string z = kopfFelder(en, midi);
    const auto dazu = [&](double w, int st) { z += "\t" + zahl(w, st); };
    const double cent = 1200.0 * std::log2(m.f0 / soll);
    dazu(m.f0, 2), dazu(cent, 1), dazu(l.momentaryMaxLufs, 2), dazu(l.peakDb, 1), dazu(boden, 1), dazu(m.b * 1e6, 1), dazu(m.bError * 1e6, 1), dazu(t60, 3), dazu(ps > 0 ? pf / ps : std::nan(""), 0);
    for (int k = 1; k <= 12; ++k)
    {
        const me::Partial* q = m.partial(k);
        dazu(q ? q->startDb - db(ps) : std::nan(""), 1);
        dazu(q && q->decay.detected ? q->decay.t60Early : std::nan(""), 3);
        dazu(q && q->decay.detected ? q->decay.t60Late : std::nan(""), 3);
    }
    return z + "\n";
}

Ton schneide(const Ton& t, std::size_t a, std::size_t b)
{
    Ton s;
    s.rate = t.rate;
    s.l.assign(t.l.begin() + static_cast<std::ptrdiff_t>(a), t.l.begin() + static_cast<std::ptrdiff_t>(b));
    s.r.assign(t.r.begin() + static_cast<std::ptrdiff_t>(a), t.r.begin() + static_cast<std::ptrdiff_t>(b));
    return s;
}

int pruefe()
{
    std::string m;
    std::puts("arco: Saegezahn 1/k, 30 Teiltoene, Anstieg linear 100 ms, Vibrato 5,5 Hz +-15 Cent, Rauschen -40 dB gegen den Ton");
    std::puts("Soll: H2 -6,0 dB gegen H1, H10 -20,0 dB, Steigung -6,02 dB je Oktave, 3 dB unter Pegel 71 ms - 3 ms = 68 ms, Vibrato 5,5 / 15");
    for (const int n : {28, 48, 69, 96})
    {
        Ton t;
        t.rate = 48000;
        std::mt19937 z(1);
        std::normal_distribution<double> g(0.0, 1.0);
        const double f = hzVon(n);
        double ph = 0.0, sl = 0.0;
        for (int i = 0; i < 48000 * 3; ++i)
        {
            const double s = i / 48000.0 - 0.5, e = s < 0 ? 0.0 : s > 2.0 ? 0.0 : std::min(1.0, s / 0.1);
            const double fi = f * std::exp2(15.0 / 1200.0 * std::sin(2 * kPi * 5.5 * s));
            ph += 2 * kPi * fi / 48000;
            double y = 0.0;
            for (int k = 1; k <= 30 && k * f < 20000; ++k) y += std::sin(k * ph) / k;
            sl = e * 0.1 * (y + 0.9 * 0.01 * g(z)) + 1e-6 * g(z);
            t.l.push_back(sl);
            t.r.push_back(sl);
        }
        const Eintrag en{"test", "test", "arco", "mf", "-", "synth", n, n};
        const std::string zl = arcoZeile(en, t, n, m);
        std::vector<std::string> w;
        std::stringstream ss(zl);
        for (std::string q; std::getline(ss, q, '\t');) w.push_back(q);
        if (w.size() < 49) { std::printf("  %d: keine Zeile %s\n", n, m.c_str()); continue; }
        std::printf("  Taste %d: Cent %s, LUFS %s, vib %s Hz %s Cent, H/N %s, Steigung %s, H2-H1 %.1f, H10-H1 %.1f, 3 dB nach %s s, Ton nach %s s\n", n, w[7].c_str(), w[10].c_str(), w[23].c_str(),
                    w[24].c_str(), w[25].c_str(), w[35].c_str(), std::stod(w[40]) - std::stod(w[39]), std::stod(w[48]) - std::stod(w[39]), w[36].c_str(), w[37].c_str());
    }
    std::puts("pizz: Teiltoene 1/k, T60 = 3 s / k, B = 100e-6. Soll: B 100, T60 3,00 / 1,50 / 0,60 fuer k = 1 / 2 / 5");
    for (const int n : {28, 48, 69})
    {
        Ton t;
        t.rate = 48000;
        std::mt19937 z(2);
        std::normal_distribution<double> g(0.0, 1.0);
        const double f = hzVon(n);
        for (int i = 0; i < 48000 * 4; ++i)
        {
            const double s = i / 48000.0 - 0.3;
            double y = 0.0;
            if (s > 0)
                for (int k = 1; k <= 20 && k * f < 15000; ++k) y += std::exp(-6.9078 * k * s / 3.0) * std::sin(2 * kPi * f * k * std::sqrt((1 + 1e-4 * k * k) / (1 + 1e-4)) * s) / k;
            y = 0.1 * y + 1e-6 * g(z);
            t.l.push_back(y);
            t.r.push_back(y);
        }
        const Eintrag en{"test", "test", "pizz", "mf", "-", "synth", n, n};
        std::vector<std::string> w;
        std::stringstream ss(pizzZeile(en, t, n, m));
        for (std::string q; std::getline(ss, q, '\t');) w.push_back(q);
        if (w.size() < 30) { std::printf("  %d: keine Zeile %s\n", n, m.c_str()); continue; }
        std::printf("  Taste %d: Cent %s, B %s, T60 k1 %s k2 %s k5 %s, H2-H1 %.1f\n", n, w[7].c_str(), w[11].c_str(), w[16].c_str(), w[19].c_str(), w[28].c_str(), std::stod(w[18]) - std::stod(w[15]));
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc >= 2 && std::string(argv[1]) == "--test") return pruefe();
    if (argc < 3) return std::fprintf(stderr, "ziele_messung --test | <liste.tsv> <ausgabe> [threads] [filter]\n"), 2;
    const unsigned threads = argc > 3 ? static_cast<unsigned>(std::stoi(argv[3])) : 8;
    const std::string filter = argc > 4 ? argv[4] : "";
    std::vector<Eintrag> l;
    std::ifstream f(argv[1]);
    for (std::string z; std::getline(f, z);)
    {
        if (!z.empty() && z.back() == '\r') z.pop_back();
        std::vector<std::string> w;
        std::stringstream s(z);
        for (std::string q; std::getline(s, q, '\t');) w.push_back(q);
        if (w.size() == 8 && (filter.empty() || (w[0] + "/" + w[1] + "/" + w[2] + "/" + w[3]).find(filter) != std::string::npos))
            l.push_back({w[0], w[1], w[2], w[3], w[4], w[5], std::stoi(w[6]), std::stoi(w[7])});
    }
    std::vector<std::string> aus(l.size()), mel(l.size());
    std::atomic<std::size_t> naechste{0};
    const auto arbeite = [&] {
        for (std::size_t i; (i = naechste++) < l.size();)
        {
            Ton t;
            if (!lies(l[i].datei, t))
            {
                mel[i] = l[i].datei + ": nicht lesbar\n";
                continue;
            }
            const bool pizz = l[i].technik == "pizz";
            std::vector<Stueck> st{{0, t.n(), l[i].von}};
            if (l[i].von != l[i].bis || l[i].quelle == "iowa") st = zerlege(t, l[i].von, l[i].bis, pizz, l[i].datei, mel[i]);
            for (const auto& s : st)
            {
                const Ton x = schneide(t, s.a, s.b);
                if (const char* ordner = std::getenv("ZIELE_STUECKE"); ordner && pizz)
                {
                    const auto& k = lauterKanal(x);
                    const std::vector<float> w(k.begin(), k.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(k.size(), 6 * static_cast<std::size_t>(x.rate))));
                    std::ofstream o(std::string(ordner) + "/" + l[i].inst + "_" + l[i].saite + "_" + std::to_string(s.midi) + "_" + l[i].staerke + "_" + std::to_string(i) + ".f32", std::ios::binary);
                    o.write(reinterpret_cast<const char*>(w.data()), static_cast<std::streamsize>(4 * w.size()));
                }
                aus[i] += pizz ? pizzZeile(l[i], x, s.midi, mel[i]) : arcoZeile(l[i], x, s.midi, mel[i]);
            }
        }
    };
    std::vector<std::thread> th;
    for (unsigned i = 0; i < threads; ++i) th.emplace_back(arbeite);
    for (auto& x : th) x.join();
    std::ofstream a(std::string(argv[2]) + "_arco.tsv", std::ios::binary), p(std::string(argv[2]) + "_pizz.tsv", std::ios::binary), m(std::string(argv[2]) + "_meldungen.txt", std::ios::binary);
    a << kArcoKopf;
    for (int k = 1; k <= 30; ++k) a << "\th" << k;
    p << kPizzKopf;
    for (int k = 1; k <= 12; ++k) p << "\th" << k << "\tt_frueh" << k << "\tt_spaet" << k;
    a << "\n", p << "\n";
    for (std::size_t i = 0; i < l.size(); ++i) (l[i].technik == "pizz" ? p : a) << aus[i], m << mel[i];
    return 0;
}
