/**
 * S279 (34m-10d, AT1 a / AT2 a): Schwankung von Tonhoehe und Pegel im gehaltenen Ton und der Rest nach Abzug der
 * Teiltoene an Aufnahmen von Trompete und Posaune — mit derselben Messkette wie der Kern in S275 (`miss` in
 * `2026-12-14_S275_k1_gemein.hpp`: Tonhoehe B2 YIN 40 ms, Pegel in Rahmen 50 ms), dazu nach Baendern zerlegt.
 *
 *   at1_messung <ordner mit verzeichnis.tsv und *.f32> <quelle> <ausgabe.tsv>
 *
 * Je Ton: das gehaltene Fenster (laengste Strecke mit Pegel bis 6 dB unter dem hoechsten 50-ms-Rahmen, an beiden
 * Enden 0,15 s abgeschnitten; Pegel = Leistung gemittelt ueber alle Kanaele), daneben bei TU das Fenster `SteadyPart`
 * der Datenbank. Tonhoehe am Kanal mit der groessten Energie.
 */
#include "InstrumentCore/Fft.hpp"
#include "InstrumentMeasure/Bausteine.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace me = lumi::messung;

namespace
{

struct Eintrag
{
    std::string datei, instrument, staerke;
    int midi = 0, rate = 0, kanaele = 0;
    std::size_t rahmen = 0, steadyA = 0, steadyB = 0;
};

double db(double p) { return 10.0 * std::log10(p + 1e-30); }

/// Effektivwert je Band [von, bis) Hz einer Reihe mit Schritt `schrittS` (Mittel abgezogen, Parseval, ohne Fenster).
std::vector<double> baender(const std::vector<double>& r, double schrittS, const std::vector<double>& grenzen)
{
    const std::size_t n = r.size();
    std::vector<double> aus(grenzen.size() - 1, 0.0);
    if (n < 8) return aus;
    double m = 0.0;
    for (double v : r) m += v;
    m /= static_cast<double>(n);
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = r[i] - m;
    std::vector<std::complex<double>> X(n / 2 + 1);
    lumi::kern::fft().vorwaerts(x, X);
    const double df = 1.0 / (static_cast<double>(n) * schrittS);
    for (std::size_t k = 1; k < X.size(); ++k)
    {
        const double f = static_cast<double>(k) * df;
        const double gew = (k == n - k) ? 1.0 : 2.0;  // einseitig
        const double p = gew * std::norm(X[k]) / (static_cast<double>(n) * static_cast<double>(n));
        for (std::size_t b = 0; b + 1 < grenzen.size(); ++b)
            if (f >= grenzen[b] && f < grenzen[b + 1]) aus[b] += p;
    }
    for (double& v : aus) v = std::sqrt(v);
    return aus;
}

const std::vector<double> kKammBand = {100.0, 2000.0, 8000.0, 16000.0};

struct Kamm
{
    std::vector<double> hnDb;           ///< je Band Ton gegen Geraeusch
    std::vector<double> gegenTonDb;     ///< je Band Geraeusch gegen den ganzen Ton (alle Baender)
    std::vector<double> rauschBinMittel; ///< je Band mittlere Leistung je Bin zwischen den Teiltoenen
    std::size_t laenge = 0;              ///< Rahmenlaenge (fuer den Boden mit derselben)
};

std::vector<double> blackmanHarris(std::size_t n)
{
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1);
        w[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x) - 0.01168 * std::cos(3 * x);
    }
    return w;
}

/// Leistung je Bin (einseitig, Parseval) eines Rahmens der Laenge L, aufgefuellt auf M = 2·L (naechste Zweierpotenz).
std::vector<double> binLeistung(std::span<const double> x, const std::vector<double>& w, std::size_t M)
{
    std::vector<double> z(M, 0.0);
    double sw = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i)
    {
        z[i] = x[i] * w[i];
        sw += w[i] * w[i];
    }
    std::vector<std::complex<double>> X(M / 2 + 1);
    lumi::kern::fft().vorwaerts(z, X);
    std::vector<double> c(X.size());
    for (std::size_t k = 0; k < X.size(); ++k) c[k] = 2.0 * std::norm(X[k]) / (static_cast<double>(M) * sw);
    return c;
}

std::size_t zweierpotenz(std::size_t n)
{
    std::size_t m = 1;
    while (m < n) m <<= 1;
    return m;
}

Kamm kamm(const std::vector<double>& x, int rate, const me::Tonhoehe& th, double f0, const std::vector<double>& band = kKammBand)
{
    Kamm k;
    const std::size_t nb = band.size() - 1;
    k.laenge = std::max<std::size_t>(static_cast<std::size_t>(0.046 * rate), static_cast<std::size_t>(12.0 * rate / f0));
    const std::size_t L = k.laenge, M = zweierpotenz(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> eTon(nb, 0.0), eRausch(nb, 0.0), nRausch(nb, 0.0), nBand(nb, 0.0);
    for (std::size_t a = 0; a + L <= x.size(); a += L / 2)
    {
        const double mitteS = (static_cast<double>(a) + 0.5 * static_cast<double>(L)) / rate;
        const auto j = static_cast<std::size_t>(std::max(0.0, std::round((mitteS - 0.02) / th.schrittS)));
        const double f = (j < th.hz.size() && th.hz[j] > 0.0) ? th.hz[j] : f0;
        const auto c = binLeistung(std::span<const double>(x).subspan(a, L), w, M);
        const double binHz = static_cast<double>(rate) / static_cast<double>(M);
        const double halb = 8.0 * static_cast<double>(M) / (2.0 * static_cast<double>(L));  // Hauptkeule BH: ±4 Bins bei M = L
        std::vector<double> rb(nb, 0.0), rn(nb, 0.0), tb(nb, 0.0), bb(nb, 0.0);
        for (std::size_t q = 1; q < c.size(); ++q)
        {
            const double fq = static_cast<double>(q) * binHz;
            std::size_t b = nb;
            for (std::size_t s = 0; s < nb; ++s)
                if (fq >= band[s] && fq < band[s + 1]) b = s;
            if (b == nb) continue;
            const double h = std::round(fq / f);
            const double abstandBins = std::abs(fq - h * f) / binHz;
            bb[b] += 1.0;
            if (h >= 1.0 && abstandBins <= halb) tb[b] += c[q];
            else if (abstandBins > halb + 1.0)
            {
                rb[b] += c[q];
                rn[b] += 1.0;
            }
        }
        for (std::size_t s = 0; s < nb; ++s)
        {
            eTon[s] += tb[s];
            eRausch[s] += rb[s];
            nRausch[s] += rn[s];
            nBand[s] += bb[s];
        }
    }
    double tonGesamt = 0.0;
    std::vector<double> geraeusch(nb), ton(nb);
    for (std::size_t s = 0; s < nb; ++s)
    {
        const double proBin = nRausch[s] > 0.0 ? eRausch[s] / nRausch[s] : 0.0;
        geraeusch[s] = proBin * nBand[s];
        ton[s] = std::max(0.0, eTon[s] - proBin * (nBand[s] - nRausch[s]));
        tonGesamt += ton[s];
        k.rauschBinMittel.push_back(proBin);
    }
    for (std::size_t s = 0; s < nb; ++s)
    {
        k.hnDb.push_back(db(ton[s]) - db(geraeusch[s]));
        k.gegenTonDb.push_back(db(geraeusch[s]) - db(tonGesamt));
    }
    return k;
}

/// Mittlere Leistung je Bin je Band ueber alle Rahmen (ohne Teiltoene) — der Boden vor dem Einsatz.
std::vector<double> bodenJeBin(const std::vector<double>& x, std::size_t a, std::size_t b, int rate, std::size_t L, const std::vector<double>& band = kKammBand)
{
    const std::size_t nb = band.size() - 1, M = zweierpotenz(2 * L);
    const auto w = blackmanHarris(L);
    std::vector<double> s(nb, 0.0), n(nb, 0.0);
    for (std::size_t i = a; i + L <= b; i += L / 2)
    {
        const auto c = binLeistung(std::span<const double>(x).subspan(i, L), w, M);
        for (std::size_t q = 1; q < c.size(); ++q)
        {
            const double fq = static_cast<double>(q) * rate / static_cast<double>(M);
            for (std::size_t t = 0; t < nb; ++t)
                if (fq >= band[t] && fq < band[t + 1])
                {
                    s[t] += c[q];
                    n[t] += 1.0;
                }
        }
    }
    for (std::size_t t = 0; t < nb; ++t) s[t] = n[t] > 0.0 ? s[t] / n[t] : 0.0;
    return s;
}

struct Ergebnis
{
    bool gueltig = false;
    double f0 = 0.0, fensterS = 0.0, stimmhaft = 0.0;
    double sdCent = 0.0, sdDbMittel = 0.0, sdDbKanal = 0.0;
    std::vector<double> centBand, dbBand;
    Kamm kamm;
    std::vector<double> ueberBodenDb;  ///< Geraeusch im Ton gegen den Boden, je Band
    double tonUeberBodenDb = 0.0;
    Kamm oktaven;                      ///< dasselbe in Oktaven 125 Hz … 16 kHz
    std::vector<double> oktavenUeberBodenDb;
};

const std::vector<double> kOktaven = {125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0};

/// Misst das Stueck [a, b) (Rahmen) des Signals: `kanal` fuer Tonhoehe und Rest, `mittelLeistung` je Abtastwert fuer
/// den Pegel ueber alle Kanaele.
Ergebnis miss(const std::vector<double>& kanal, const std::vector<double>& mittelLeistung, std::size_t a, std::size_t b, int rate,
              double sollHz, double bodenDb, std::size_t bodenVon, std::size_t bodenBis)
{
    Ergebnis e;
    const std::vector<double> grenzen = {0.0, 2.0, 8.0, 20.0, 100.0};
    e.fensterS = static_cast<double>(b - a) / rate;
    std::vector<double> stueck(kanal.begin() + static_cast<std::ptrdiff_t>(a), kanal.begin() + static_cast<std::ptrdiff_t>(b));

    // Tonhoehe wie `miss` (S275): B2 mit Vorgaben, Standardabweichung in Cent gegen den Median
    const me::Tonhoehe th = me::tonhoehe(stueck, rate, 0.5 * sollHz, 2.0 * sollHz);
    std::vector<double> hz;
    for (double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    e.stimmhaft = th.hz.empty() ? 0.0 : static_cast<double>(hz.size()) / static_cast<double>(th.hz.size());
    if (hz.size() * 2 < th.hz.size()) return e;
    std::vector<double> sortiert = hz;
    std::sort(sortiert.begin(), sortiert.end());
    e.f0 = sortiert[sortiert.size() / 2];
    std::vector<double> c;
    double s1 = 0.0, s2 = 0.0;
    for (double f : th.hz)
    {
        // Luecken (nicht stimmhaft) mit dem Median fuellen, damit die Reihe gleichmaessig bleibt
        const double v = f > 0.0 ? 1200.0 * std::log2(f / e.f0) : 0.0;
        c.push_back(v);
        if (f > 0.0)
        {
            s1 += v;
            s2 += v * v;
        }
    }
    const double k = static_cast<double>(hz.size());
    e.sdCent = std::sqrt(std::max(0.0, s2 / k - (s1 / k) * (s1 / k)));
    e.centBand = baender(c, th.schrittS, grenzen);

    // Pegel wie `miss`: Rahmen 50 ms, Standardabweichung der dB; einmal ueber alle Kanaele, einmal am Kanal
    auto sdRahmen = [&](auto&& leistung) {
        const std::size_t r = static_cast<std::size_t>(0.05 * rate);
        double t1 = 0.0, t2 = 0.0, n = 0.0;
        for (std::size_t i = a; i + r <= b; i += r)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += leistung(j);
            const double d = db(p / static_cast<double>(r));
            t1 += d;
            t2 += d * d;
            n += 1.0;
        }
        return std::sqrt(std::max(0.0, t2 / n - (t1 / n) * (t1 / n)));
    };
    e.sdDbMittel = sdRahmen([&](std::size_t j) { return mittelLeistung[j]; });
    e.sdDbKanal = sdRahmen([&](std::size_t j) { return kanal[j] * kanal[j]; });

    // Huelle fuer die Baender: Rahmen drei Perioden (mindestens 20 ms), Schritt 5 ms, Mittel ueber alle Kanaele
    {
        const std::size_t r = std::max<std::size_t>(static_cast<std::size_t>(0.02 * rate), static_cast<std::size_t>(3.0 * rate / e.f0));
        const std::size_t h = static_cast<std::size_t>(0.005 * rate);
        std::vector<double> d;
        for (std::size_t i = a; i + r <= b; i += h)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += mittelLeistung[j];
            d.push_back(db(p / static_cast<double>(r)));
        }
        e.dbBand = baender(d, 0.005, grenzen);
    }

    // Geraeusch gegen Ton als Kamm (B4 `rest` passt Rauschspitzen als Spuren an und fuellt `restSignal` nicht):
    // Rahmen 12 Perioden, Blackman-Harris, doppelt aufgefuellt; Ton = Bins bis 8 neben k·f0 (f0 je Rahmen aus B2),
    // Geraeusch = mittlere Dichte der Bins dazwischen mal Zahl der Bins des Bandes; Ton ohne den Geraeuschanteil unter
    // den Teiltoenen. Je Band H/N in dB; dazu die Dichte des Geraeuschs gegen den Boden vor dem Einsatz.
    e.kamm = kamm(stueck, rate, th, e.f0);
    {
        const auto boden = bodenJeBin(kanal, bodenVon, bodenBis, rate, e.kamm.laenge);
        for (std::size_t s = 0; s < boden.size(); ++s)
            e.ueberBodenDb.push_back(boden[s] > 1e-18 ? db(e.kamm.rauschBinMittel[s]) - db(boden[s]) : std::nan(""));  // digitale Stille: kein Boden
    }
    e.oktaven = kamm(stueck, rate, th, e.f0, kOktaven);
    {
        const auto boden = bodenJeBin(kanal, bodenVon, bodenBis, rate, e.oktaven.laenge, kOktaven);
        for (std::size_t s = 0; s < boden.size(); ++s)
            e.oktavenUeberBodenDb.push_back(boden[s] > 1e-18 ? db(e.oktaven.rauschBinMittel[s]) - db(boden[s]) : std::nan(""));
    }
    double p = 0.0;
    for (std::size_t j = a; j < b; ++j) p += mittelLeistung[j];
    e.tonUeberBodenDb = db(p / static_cast<double>(b - a)) - bodenDb;
    e.gueltig = true;
    return e;
}

std::string zeile(const Eintrag& t, const std::string& quelle, const char* fenster, const Ergebnis& e)
{
    char s[640];
    std::snprintf(s, sizeof s,
                  "%s\t%s\t%s\t%d\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.3f\t%.3f\t%.2f\t%.2f\t%.2f\t%.2f\t%.3f\t%.3f\t%.3f\t%.3f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f",
                  quelle.c_str(), t.instrument.c_str(), t.staerke.c_str(), t.midi, fenster, e.f0, e.fensterS, e.stimmhaft, e.sdCent,
                  e.sdDbMittel, e.sdDbKanal, e.centBand[0], e.centBand[1], e.centBand[2], e.centBand[3], e.dbBand[0], e.dbBand[1],
                  e.dbBand[2], e.dbBand[3], e.kamm.hnDb[0], e.kamm.hnDb[1], e.kamm.hnDb[2], e.kamm.gegenTonDb[0], e.kamm.gegenTonDb[1], e.kamm.gegenTonDb[2], e.ueberBodenDb[0], e.ueberBodenDb[1],
                  e.ueberBodenDb[2], e.tonUeberBodenDb);
    std::string z = s;
    for (std::size_t k = 0; k < e.oktaven.gegenTonDb.size(); ++k)
    {
        std::snprintf(s, sizeof s, "\t%.1f\t%.1f", e.oktaven.gegenTonDb[k], e.oktavenUeberBodenDb[k]);
        z += s;
    }
    return z;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4)
    {
        std::fprintf(stderr, "at1_messung <ordner> <quelle> <ausgabe.tsv>\n");
        return 1;
    }
    const fs::path ordner = argv[1];
    const std::string quelle = argv[2];
    std::ifstream vz(ordner / "verzeichnis.tsv");
    std::string z;
    std::getline(vz, z);
    std::vector<Eintrag> liste;
    while (std::getline(vz, z))
    {
        std::istringstream is(z);
        Eintrag t;
        std::string f;
        std::getline(is, t.datei, '\t');
        std::getline(is, t.instrument, '\t');
        std::getline(is, t.staerke, '\t');
        is >> t.midi >> t.rate >> t.kanaele >> t.rahmen >> t.steadyA >> t.steadyB;
        if (!t.datei.empty()) liste.push_back(t);
    }
    std::ofstream aus(argv[3]);
    aus << "quelle\tinstrument\tstaerke\tmidi\tfenster\tf0\tdauer_s\tstimmhaft\tsd_cent\tsd_db_mittel\tsd_db_kanal\t"
           "cent_0_2\tcent_2_8\tcent_8_20\tcent_20_100\tdb_0_2\tdb_2_8\tdb_8_20\tdb_20_100\thn_0k1_2k\thn_2k_8k\thn_8k_16k\tn_gegen_ton_0k1_2k\tn_gegen_ton_2k_8k\tn_gegen_ton_8k_16k\t"
           "geraeusch_ueber_boden_0k1_2k\tgeraeusch_ueber_boden_2k_8k\tgeraeusch_ueber_boden_8k_16k\tton_ueber_boden_db";
    for (const char* o : {"125", "250", "500", "1k", "2k", "4k", "8k"}) aus << "\tokt_n_" << o << "\tokt_ub_" << o;
    aus << "\n";
    std::size_t nr = 0;
    for (const Eintrag& t : liste)
    {
        ++nr;
        std::vector<float> roh(t.rahmen * static_cast<std::size_t>(t.kanaele));
        {
            std::ifstream in(ordner / t.datei, std::ios::binary);
            in.read(reinterpret_cast<char*>(roh.data()), static_cast<std::streamsize>(roh.size() * sizeof(float)));
            if (!in)
            {
                std::fprintf(stderr, "%s nicht zu lesen\n", t.datei.c_str());
                continue;
            }
        }
        const std::size_t n = t.rahmen;
        const auto K = static_cast<std::size_t>(t.kanaele);
        std::vector<double> mittel(n, 0.0), energie(K, 0.0);
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t k = 0; k < K; ++k)
            {
                const double v = roh[i * K + k];
                mittel[i] += v * v / static_cast<double>(K);
                energie[k] += v * v;
            }
        const std::size_t bester = static_cast<std::size_t>(std::max_element(energie.begin(), energie.end()) - energie.begin());
        std::vector<double> kanal(n);
        for (std::size_t i = 0; i < n; ++i) kanal[i] = roh[i * K + bester];

        // 50-ms-Rahmen des Mittels: Boden (kleinster Rahmen in den ersten 0,3 s) und gehaltenes Fenster
        const std::size_t r = static_cast<std::size_t>(0.05 * t.rate);
        std::vector<double> rd;
        for (std::size_t i = 0; i + r <= n; i += r)
        {
            double p = 0.0;
            for (std::size_t j = i; j < i + r; ++j) p += mittel[j];
            rd.push_back(db(p / static_cast<double>(r)));
        }
        if (rd.size() < 10) continue;
        // Boden: die leiseste Strecke von fuenf Rahmen (0,25 s) irgendwo in der Datei, Leistung gemittelt
        double boden = 1e300;
        std::size_t bodenVon = 0;
        for (std::size_t q = 0; q + 5 <= rd.size(); ++q)
        {
            double p = 0.0;
            for (std::size_t u = q; u < q + 5; ++u) p += std::pow(10.0, rd[u] / 10.0);
            if (db(p / 5.0) < boden)
            {
                boden = db(p / 5.0);
                bodenVon = q * r;
            }
        }
        const double hoch = *std::max_element(rd.begin(), rd.end());
        const std::size_t bodenBis = bodenVon + 5 * r;
        std::size_t bestA = 0, bestL = 0;
        for (std::size_t q = 0; q < rd.size();)
        {
            if (rd[q] < hoch - 6.0)
            {
                ++q;
                continue;
            }
            std::size_t e = q;
            while (e < rd.size() && rd[e] >= hoch - 6.0) ++e;
            if (e - q > bestL)
            {
                bestL = e - q;
                bestA = q;
            }
            q = e;
        }
        const double soll = 440.0 * std::pow(2.0, (t.midi - 69) / 12.0);
        const std::size_t schnitt = static_cast<std::size_t>(0.15 * t.rate);
        const std::size_t a = bestA * r + schnitt, b = (bestA + bestL) * r;
        if (b > a + schnitt + static_cast<std::size_t>(0.3 * t.rate))
        {
            const Ergebnis e = miss(kanal, mittel, a, b - schnitt, t.rate, soll, boden, bodenVon, bodenBis);
            if (e.gueltig) aus << zeile(t, quelle, "eigen", e) << "\n";
            else std::fprintf(stderr, "%s: nicht stimmhaft (%.2f)\n", t.datei.c_str(), e.stimmhaft);
        }
        else
            std::fprintf(stderr, "%s: gehaltenes Fenster zu kurz\n", t.datei.c_str());
        if (t.steadyB > t.steadyA + static_cast<std::size_t>(0.3 * t.rate) && t.steadyB <= n)
        {
            const Ergebnis e = miss(kanal, mittel, t.steadyA, t.steadyB, t.rate, soll, boden, bodenVon, bodenBis);
            if (e.gueltig) aus << zeile(t, quelle, "steady", e) << "\n";
        }
        if (nr % 20 == 0)
        {
            std::printf("%zu / %zu\n", nr, liste.size());
            std::fflush(stdout);
        }
    }
    std::printf("fertig: %zu Toene\n", liste.size());
    return 0;
}
