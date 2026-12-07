// S252, 34m-6 Haltepunkt LR6: gemeinsame Messhilfen der beiden Kennlinien-Proben (Schleife, Alphorn). Wird nach der
// jeweiligen Probe aus S250 eingebunden (braucht kPi, kRate, Komplex, Luft).
//
// Je Ton und Blasdruck: die Lippenfrequenz so gestellt, dass der Ton im Dauerzustand auf dem Zielton liegt (Sekante),
// dann am letzten Lauf: Pegel des abgestrahlten Schalls in 1 m (Monopol rho / (4 pi) dU/dt am offenen Ende, ohne
// Richtwirkung) unbewertet, A-bewertet und K-bewertet (BS.1770), Schwerpunkt, Kesseldruck, Hub, Zeit bis zum halben Hub.
#pragma once

#include <array>
#include <functional>
#include <mutex>
#include <thread>

namespace s252
{

/// Die komplexe Amplitude von x bei hz im Fenster [von, bis] s (Hann).
inline Komplex amp(const std::vector<double>& x, double hz, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    Komplex s = 0.0;
    double g = 0.0;
    const double dph = 2.0 * kPi * hz / kRate;
    const Komplex dreh(std::cos(dph), -std::sin(dph));
    Komplex z(std::cos(dph * static_cast<double>(a)), -std::sin(dph * static_cast<double>(a)));
    const double dw = 2.0 * kPi / static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(dw * static_cast<double>(i - a));
        s += w * x[i] * z;
        g += w;
        z *= dreh;
    }
    return 2.0 * s / g;
}

inline void fft(std::vector<Komplex>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const Komplex wl(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len)
        {
            Komplex w = 1.0;
            for (std::size_t j = 0; j < len / 2; ++j)
            {
                const Komplex u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

/// Der Grundton von x am Ende des Laufs: staerkste Linie 25–2000 Hz (FFT ueber die letzten 2^14 Takte), ueber die Phase
/// nachgeschaerft; traegt die halbe oder drittel Frequenz mehr als 15 % der Linie, ist sie der Grundton. 0 = kein Ton.
inline double grundton(const std::vector<double>& x)
{
    constexpr std::size_t n = 1 << 14;
    if (x.size() < n + 16) return 0.0;
    const double ende = static_cast<double>(x.size()) / kRate;
    std::vector<Komplex> a(n);
    double mittel = 0.0;
    for (std::size_t i = 0; i < n; ++i) mittel += x[x.size() - n + i];
    mittel /= n;
    for (std::size_t i = 0; i < n; ++i)
        a[i] = (x[x.size() - n + i] - mittel) * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n));
    fft(a);
    std::size_t best = 0;
    double hoch = 0.0;
    for (std::size_t k = static_cast<std::size_t>(25.0 * n / kRate); k < static_cast<std::size_t>(2000.0 * n / kRate); ++k)
        if (std::abs(a[k]) > hoch)
        {
            hoch = std::abs(a[k]);
            best = k;
        }
    if (best == 0 || hoch <= 0.0) return 0.0;
    const double l = std::abs(a[best - 1]), m = std::abs(a[best]), r = std::abs(a[best + 1]);
    double hz = (static_cast<double>(best) + 0.5 * (l - r) / (l - 2.0 * m + r)) * kRate / n;
    const auto schaerfe = [&](double f) {
        for (int i = 0; i < 4; ++i)
            f += std::arg(amp(x, f, ende - 0.15, ende) / amp(x, f, ende - 0.30, ende - 0.15)) / (2.0 * kPi * 0.15);
        return f;
    };
    hz = schaerfe(hz);
    const double stark = std::abs(amp(x, hz, ende - 0.3, ende));
    for (const int teiler : {3, 2})
    {
        const double f = hz / teiler;
        if (f < 25.0) continue;
        if (std::abs(amp(x, f, ende - 0.3, ende)) > 0.15 * stark) return schaerfe(f);
    }
    return hz;
}

/// A-Bewertung in dB.
inline double aDb(double f)
{
    const double f2 = f * f;
    const double ra = 12194.0 * 12194.0 * f2 * f2 /
                      ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
}

/// K-Bewertung (ITU-R BS.1770, Beiwerte fuer 48 kHz) in dB.
inline double kDb(double f)
{
    const Komplex z = std::exp(Komplex(0.0, -2.0 * kPi * f / 48000.0));
    const Komplex h1 = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1.0 - 1.69065929318241 * z + 0.73248077421585 * z * z);
    const Komplex h2 = (1.0 - 2.0 * z + z * z) / (1.0 - 1.99004745483398 * z + 0.99007225036621 * z * z);
    return 20.0 * std::log10(std::max(1e-30, std::abs(h1 * h2)));
}

struct Schall
{
    double lz = -200.0, la = -200.0, lk = -200.0, schwerpunkt = 0.0;
};

/// Pegel des abgestrahlten Schalls: Teiltoene k * hz von x im Fenster, je Teilton mal `uebertragung(f)` (Pa in 1 m je
/// Einheit von x); dB re 20 µPa.
inline Schall schall(const std::vector<double>& x, double hz, double von, double bis, const std::function<Komplex(double)>& uebertragung)
{
    Schall s;
    if (hz <= 0.0) return s;
    double z = 0.0, a = 0.0, k = 0.0, oben = 0.0, unten = 0.0;
    for (int n = 1; n * hz < 12000.0; ++n)
    {
        const double f = n * hz;
        const double p = std::abs(amp(x, f, von, bis) * uebertragung(f));
        const double q = 0.5 * p * p;
        z += q;
        a += q * std::pow(10.0, 0.1 * aDb(f));
        k += q * std::pow(10.0, 0.1 * kDb(f));
        oben += f * p;
        unten += p;
    }
    const auto db = [](double q) { return 10.0 * std::log10(std::max(1e-30, q) / 4e-10); };
    s.lz = db(z);
    s.la = db(a);
    s.lk = db(k);
    s.schwerpunkt = unten > 0.0 ? oben / unten : 0.0;
    return s;
}

/// Spitze-Spitze von x in [von, bis] s.
inline double hub(const std::vector<double>& x, double von, double bis, double* lo = nullptr, double* hi = nullptr)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, von) * kRate), b = std::min(x.size(), static_cast<std::size_t>(bis * kRate));
    double l = 1e300, h = -1e300;
    for (std::size_t i = a; i < b; ++i)
    {
        l = std::min(l, x[i]);
        h = std::max(h, x[i]);
    }
    if (lo) *lo = l;
    if (hi) *hi = h;
    return h - l;
}

/// Zeit, ab der der Hub (in Fenstern von wenigstens zwei Perioden) dauerhaft ueber dem halben Endwert bleibt — ein
/// Stoss am Anfang, der wieder abklingt, zaehlt nicht.
inline double halbZeit(const std::vector<double>& x, double hz, double endHub)
{
    const double ende = static_cast<double>(x.size()) / kRate;
    const double fenster = std::max(0.025, 2.0 / std::max(20.0, hz));
    double ab = -1.0;
    bool drueber = false;
    for (double t = 0.0; t + fenster <= ende; t += 0.5 * fenster)
    {
        const bool jetzt = hub(x, t, t + fenster) >= 0.5 * endHub;
        if (jetzt && !drueber) ab = t + 0.5 * fenster;
        drueber = jetzt;
    }
    return drueber ? ab : -1.0;
}

/// Ein Lauf, wie ihn die Kennlinie braucht.
struct Lauf
{
    bool endlich = true;
    std::vector<double> kessel, fluss, aussen;  // aussen: das Signal, aus dem der Schall gerechnet wird
    double spaltMax = 0.0;                      // groesster Spalt der Lippe im letzten Fenster, m
};

struct Punkt
{
    double mal = 0.0, druck = 0.0, fl = 0.0, hz = 0.0, cent = 0.0;
    const char* stand = "ok";
    Schall schall;
    double kesselMin = 0.0, kesselMax = 0.0, hubRel = 0.0, halb = -1.0, spaltMm = 0.0, flussLs = 0.0, stetig = 0.0;
};

/// Ein Punkt der Kennlinie: `fl` ist Start und Ergebnis der gestellten Lippenfrequenz. `stimmen` = falsch: die
/// Lippenfrequenz bleibt (zweiter Naturton des Alphorns, LR11 a).
inline Punkt punkt(const std::function<Lauf(double fl, double druck)>& lauf, const std::function<Komplex(double)>& uebertragung, double zielHz,
                   double schwellePa, double mal, double& fl, double fensterS, bool stimmen = true)
{
    Punkt p;
    p.mal = mal;
    p.druck = mal * schwellePa;
    const auto cent = [&](double hz) { return 1200.0 * std::log2(hz / zielHz); };
    Lauf l = lauf(fl, p.druck);
    double hz = l.endlich ? grundton(l.fluss) : 0.0;
    double flA = fl, cA = hz > 0.0 ? cent(hz) : 1e9;
    if (stimmen && hz > 0.0 && std::abs(cA) < 150.0)
    {
        // Sekante in ln f_L; erster Schritt mit der Annahme, der Ton folge der Lippe halb
        double flB = flA * std::exp2(-std::clamp(cA, -60.0, 60.0) / 1200.0 / 0.5), cB = 1e9;
        for (int it = 0; it < 8 && std::abs(cA) > 0.7; ++it)
        {
            Lauf lb = lauf(flB, p.druck);
            const double hb = lb.endlich ? grundton(lb.fluss) : 0.0;
            if (hb <= 0.0 || std::abs(cent(hb)) > 150.0)
            {
                flB = 0.5 * (flA + flB);  // zu weit: zurueck
                continue;
            }
            cB = cent(hb);
            const double steig = (cB - cA) / std::log(flB / flA);
            const double neu = std::abs(steig) > 1e-6 ? flB * std::exp(std::clamp(-cB / steig, -0.06, 0.06)) : flB;
            flA = flB;
            cA = cB;
            l = std::move(lb);
            hz = hb;
            flB = neu;
        }
    }
    p.fl = flA;
    fl = flA;
    if (!l.endlich)
    {
        p.stand = "nicht endlich";
        return p;
    }
    const double ende = static_cast<double>(l.kessel.size()) / kRate;
    const double endHub = hub(l.kessel, ende - fensterS, ende, &p.kesselMin, &p.kesselMax);
    p.hubRel = endHub / p.druck;
    if (hz <= 0.0 || p.hubRel < 0.02)
    {
        p.stand = "kein Ton";
        return p;
    }
    p.hz = hz;
    p.cent = cent(hz);
    if (std::abs(p.cent) > 60.0)
        p.stand = "anderer Ton";
    else if (stimmen && std::abs(p.cent) > 10.0)
        p.stand = "nicht stimmbar";
    p.stetig = endHub / std::max(1e-9, hub(l.kessel, ende - 3.0 * fensterS, ende - 2.0 * fensterS));
    p.schall = schall(l.aussen, hz, ende - fensterS, ende, uebertragung);
    p.halb = halbZeit(l.kessel, hz, endHub);
    p.spaltMm = 1e3 * l.spaltMax;
    double u = 0.0;
    const auto a = static_cast<std::size_t>((ende - fensterS) * kRate);
    for (std::size_t i = a; i < l.fluss.size(); ++i) u += l.fluss[i];
    p.flussLs = 1e3 * u / static_cast<double>(l.fluss.size() - a);
    return p;
}

inline void kopf(std::FILE* f)
{
    std::fprintf(f, "# instrument\tn\tziel_hz\tschwelle_pa\tmal\tdruck_pa\tstand\tfl_hz\tcent\tLZ_dB\tLA_dB\tLK_dB\tschwerpunkt_hz\tkessel_min_kpa\t"
                    "kessel_max_kpa\thub_rel\thalb_s\tspalt_mm\tfluss_ls\tstetig\n");
}

inline std::string zeile(const std::string& instrument, int n, double zielHz, double schwellePa, const Punkt& p)
{
    char b[512];
    std::snprintf(b, sizeof b, "%s\t%d\t%.2f\t%.0f\t%.2f\t%.0f\t%s\t%.2f\t%+.1f\t%.1f\t%.1f\t%.1f\t%.0f\t%.1f\t%.1f\t%.2f\t%.3f\t%.2f\t%.3f\t%.3f\n",
                  instrument.c_str(), n, zielHz, schwellePa, p.mal, p.druck, p.stand, p.fl, p.cent, p.schall.lz, p.schall.la, p.schall.lk,
                  p.schall.schwerpunkt, p.kesselMin / 1e3, p.kesselMax / 1e3, p.hubRel, p.halb, p.spaltMm, p.flussLs, p.stetig);
    return b;
}

constexpr std::array<double, 12> kMal = {1.1, 1.25, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 5.0, 6.0, 8.0, 10.0};

/// Auftraege auf hoechstens `threads` Faeden; Ausgabe in der Reihenfolge der Auftraege.
inline void parallel(std::vector<std::function<std::string()>>& auftraege, std::FILE* f, unsigned threads = 6)
{
    std::vector<std::string> aus(auftraege.size());
    std::mutex m;
    std::size_t naechster = 0;
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            for (;;)
            {
                std::size_t i;
                {
                    const std::lock_guard<std::mutex> g(m);
                    if (naechster >= auftraege.size()) return;
                    i = naechster++;
                }
                aus[i] = auftraege[i]();
                std::fprintf(stderr, "  fertig %zu / %zu\n", i + 1, auftraege.size());
            }
        });
    for (std::thread& t : pool) t.join();
    for (const std::string& s : aus) std::fputs(s.c_str(), f);
}

}  // namespace s252
