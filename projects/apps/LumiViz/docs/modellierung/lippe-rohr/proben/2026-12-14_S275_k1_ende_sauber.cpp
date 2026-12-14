/**
 * Probe K1-1 a (S275), Teil 4.
 * (a) Das Notenende („drei Toene wie ein Klavier“): ff, 1,5 s gehalten, dann setzt der Druck in `absetzenS` ab. Im
 *     gehaltenen Ton (die 0,2 s vor dem Ende) und im Ausklang (0 … 0,1 s nach dem Ende) die staerksten Spitzen zwischen
 *     0,5 und 1,5 · f0 — Stoss wie der Kern (K) gegen Huelle mit bandbegrenztem Sprung und Knick an steilen Fronten (C).
 * (b) Befund 2 („zu sauber“), am Weg C, mf: wie stark Tonhoehe und Pegel auf Blasdruck und Lippe antworten (je 1 %
 *     Blasdruck, je 0,1 % Lippenfrequenz), was langsame Schwankungen beider (Ornstein-Uhlenbeck, Ecke 5 Hz) ergeben, und
 *     der Pegel des Geraeuschs bei Turbulenz am Spalt (Fluss mal 1 + ε·ξ).
 * Aufruf: k1_ende_sauber <blech_ic.txt> [threads]
 */
#include "2026-12-14_S275_k1_schleife.hpp"

using namespace k1;

namespace
{

void spitzen(const std::vector<double>& x, std::size_t von, std::size_t laenge, double f0, int rate, const char* titel)
{
    const std::size_t n = static_cast<std::size_t>(rate);  // auf 1 Hz aufgefuellt
    std::vector<double> w(n, 0.0);
    for (std::size_t i = 0; i < laenge && von + i < x.size(); ++i)
        w[i] = x[von + i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(laenge)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().vorwaerts(w, X);
    std::vector<std::pair<double, double>> sp;
    const auto a = static_cast<std::size_t>(0.5 * f0), b = static_cast<std::size_t>(1.5 * f0);
    double gross = 0.0;
    for (std::size_t k = a; k <= b; ++k)
    {
        const double p = std::norm(X[k]);
        gross = std::max(gross, p);
        if (p > std::norm(X[k - 1]) && p >= std::norm(X[k + 1])) sp.emplace_back(p, static_cast<double>(k));
    }
    std::sort(sp.rbegin(), sp.rend());
    std::printf("  %-34s", titel);
    for (std::size_t i = 0; i < std::min<std::size_t>(4, sp.size()); ++i)
        if (sp[i].first > gross * 1e-4) std::printf("  %6.0f Hz %6.1f dB", sp[i].second, 10.0 * std::log10(sp[i].first / gross));
    std::printf("\n");
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    constexpr int rate = 48000;
    const std::vector<std::pair<std::string, std::vector<int>>> endTasten = {{"trumpet", {68, 75, 80}}, {"trombone", {62, 72}}};
    std::printf("# (a) Notenende, ff: Spitzen zwischen 0,5 und 1,5 f0 (Fenster 0,1 s, gegen die staerkste)\n");
    for (const auto& [name, noten] : endTasten)
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        const Satz satz = satzBei(s, rate);
        for (const int note : noten)
        {
            const Stelle st = stelle(s, note, 1.0);
            const double ziel = zieltonHz(s, note);
            std::printf("%s Taste %d (%.1f Hz)\n", name.c_str(), note, ziel);
            for (const Stoss art : {Stoss::Kern, Stoss::HuelleBlampSteil})
            {
                Schalter o;
                o.haltenS = 1.5;
                const Lauf2 l = rechne2(s, satz, note, st.lippe, st.zusatz, st.druck, st.anfang, 1.8, art, o);
                const char* k = art == Stoss::Kern ? "K" : "C";
                char t[64];
                std::snprintf(t, 64, "%s gehalten (1,3 … 1,4 s)", k);
                spitzen(l.aus, static_cast<std::size_t>(1.3 * rate), rate / 10, ziel, rate, t);
                std::snprintf(t, 64, "%s Ausklang (1,5 … 1,6 s)", k);
                spitzen(l.aus, static_cast<std::size_t>(1.5 * rate), rate / 10, ziel, rate, t);
                // Pegel 50 … 100 ms nach dem Ende gegen den gehaltenen Ton
                double e0 = 0.0, e1 = 0.0;
                for (std::size_t i = static_cast<std::size_t>(1.3 * rate); i < static_cast<std::size_t>(1.4 * rate); ++i) e0 += l.aus[i] * l.aus[i];
                for (std::size_t i = static_cast<std::size_t>(1.55 * rate); i < static_cast<std::size_t>(1.6 * rate); ++i) e1 += 2.0 * l.aus[i] * l.aus[i];
                std::printf("  %s Pegel 50 … 100 ms nach dem Ende: %.1f dB gegen den gehaltenen Ton\n", k, 10.0 * std::log10(e1 / e0 + 1e-30));
            }
        }
    }
    std::printf("\n# (b) Befund 2, Weg C, mf, 5 s (gemessen die letzten 4 s)\n");
    const std::vector<std::pair<std::string, std::vector<int>>> tasten = {{"trumpet", {60, 70, 80}}, {"trombone", {46, 58, 70}}};
    for (const auto& [name, noten] : tasten)
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        const Satz satz = satzBei(s, rate);
        for (const int note : noten)
        {
            const Stelle st = stelle(s, note, 0.5);
            const double ziel = zieltonHz(s, note);
            struct Fall
            {
                std::string name;
                Schalter o;
                double lippe = 1.0;
            };
            std::vector<Fall> f;
            f.push_back({"Bezug", {}});
            {
                Schalter o;
                o.druckFaktor = 1.01;
                f.push_back({"Blasdruck +1 %", o});
            }
            f.push_back({"Lippe +0,1 %", {}, 1.001});
            for (const double sd : {0.01, 0.02, 0.05})
            {
                Schalter o;
                o.druckStreu = sd;
                char t[48];
                std::snprintf(t, 48, "Blasdruck streut %.0f %%", 100.0 * sd);
                f.push_back({t, o});
            }
            for (const double sd : {0.001, 0.002, 0.005})
            {
                Schalter o;
                o.lippeStreu = sd;
                char t[48];
                std::snprintf(t, 48, "Lippe streut %.1f %%", 100.0 * sd);
                f.push_back({t, o});
            }
            for (const double eps : {0.02, 0.05, 0.1, 0.2})
            {
                Schalter o;
                o.strahlRauschen = eps;
                char t[48];
                std::snprintf(t, 48, "Strahlrauschen %.2f", eps);
                f.push_back({t, o});
            }
            std::vector<Mass> m(f.size());
            parallelJe(f.size(), [&](std::size_t i) {
                m[i] = miss(rechne2(s, satz, note, st.lippe * f[i].lippe, st.zusatz, st.druck, st.anfang, 5.0, Stoss::HuelleBlampSteil, f[i].o), ziel,
                            rate, 4.0);
            });
            std::printf("\n## %s Taste %d (%.1f Hz), mf %.0f Pa\n", name.c_str(), note, ziel, st.druck);
            std::printf("%-22s | Cent   | dB Pa  | SD Cent | SD dB | neben dB\n", "Fall");
            for (std::size_t i = 0; i < f.size(); ++i)
                std::printf("%-22s | %+6.2f | %6.2f | %7.2f | %5.2f | %6.1f\n", f[i].name.c_str(), m[i].cent, m[i].dbPa, m[i].sdCent, m[i].sdDb, m[i].neben);
            std::printf("Antwort: %.2f Cent und %.3f dB je 1 %% Blasdruck; %.2f Cent und %.3f dB je 0,1 %% Lippe\n", m[1].cent - m[0].cent,
                        m[1].dbPa - m[0].dbPa, m[2].cent - m[0].cent, m[2].dbPa - m[0].dbPa);
        }
    }
    return 0;
}
