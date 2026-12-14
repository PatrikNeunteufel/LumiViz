/**
 * Probe (S274, Kipppunkt von RT3 e): Taste 66 (8. Naturton) im pp steht im Waechter 34m-7e 180 Cent tief, der Stimmer
 * trifft sie auf +1,8 Cent. Je Lesart die Tasten 61, 64, 66, 68:
 *   1. das Kennfeld des Stimmers (`blechStimmung` nur fuer diese Tasten): stehende Stellen, davon auf ±10 Cent, je Staerke;
 *   2. der Weg des Waechters (`rechneBlechTon` aus den gestimmten Kurven, Tonbeginn nach LR16 a): die Tonhoehe je Sekunde
 *      ueber 12 s (YIN-Median je Sekunde am Ausgang) bei pp und mf;
 *   3. an Taste 66 die Expression 0 … 0,5 in Schritten: wo das Register kippt.
 * Lesarten: „alt“ = Bohrung nach LR19 a, 32 Pole, Ausgang bis 20 kHz, Stimmung aus `blech_ic.txt` vor S274
 * (= der Kern bis S273); „e“ = der Kern heute (LR11-2 a, RT3 e, RT2 a) mit `blech_ic.txt` heute.
 * Aufruf: alphorn_taste66 <blech_ic alt> <blech_ic heute> <alphorn_geometrie.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentMeasure/BlechStimmen.hpp"

using namespace probe;

namespace
{

std::vector<Abschnitt> bohrungAus(const std::string& datei, const std::string& teil)
{
    std::ifstream f(datei);
    std::string zeile;
    std::vector<Abschnitt> ab;
    while (std::getline(f, zeile))
    {
        if (zeile.rfind("BOHRUNG ", 0) != 0) continue;
        const std::size_t dp = zeile.find(':');
        if (zeile.substr(8, dp - 8).find(teil) == std::string::npos) continue;
        std::istringstream z(zeile.substr(dp + 1));
        std::string t;
        while (z >> t)
        {
            Abschnitt a;
            std::sscanf(t.c_str(), "%lf,%lf,%lf", &a.laengeM, &a.radiusEinM, &a.radiusAusM);
            ab.push_back(a);
        }
        break;
    }
    return ab;
}

/// Die Tonhoehe je Sekunde (YIN-Median, Cent gegen den Zielton; 0 = stumm) am Ausgang wie der Waechter.
std::vector<double> verlauf(const BlechSpiel& s, int note, double expression, double dauer = 12.0)
{
    const double ziel = zieltonHz(s, note);
    BlechAnschlag a;
    a.kette = {{0.0, note, ziel}};
    a.expression = expression;
    a.haltenS = dauer + 1.0;
    a.rate = 48000;
    std::vector<float> t;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(dauer * 48000));
    std::vector<double> c;
    for (int sek = 0; sek < static_cast<int>(dauer); ++sek)
    {
        std::vector<double> stueck(t.begin() + sek * 48000, t.begin() + (sek + 1) * 48000);
        const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, 48000, 0.4 * ziel, 2.0 * ziel);
        std::vector<double> hz;
        for (const double f : th.hz)
            if (f > 0.0) hz.push_back(f);
        if (hz.size() * 2 < th.hz.size())
        {
            c.push_back(0.0);
            continue;
        }
        std::sort(hz.begin(), hz.end());
        c.push_back(cent(hz[hz.size() / 2], ziel));
    }
    return c;
}

void lesart(const char* name, const BlechSpiel& g)
{
    std::printf("## %s\n\n", name);
    // 1. Kennfeld des Stimmers
    std::vector<lumi::messung::BlechTastenBericht> bericht;
    (void)lumi::messung::blechStimmung(g, {61, 64, 66, 68}, &bericht);
    std::printf("| Taste | n | S Pa | pp: Cent, Stellen / ±10, Druck Pa, Lippe | mf: Cent, Stellen / ±10, Druck Pa, Lippe |\n|---|---|---|---|---|\n");
    for (const auto& t : bericht)
    {
        std::printf("| %d | %d | %.0f |", t.note, t.spitze, t.schwellePa);
        for (int j = 0; j < 2; ++j)
        {
            const auto& x = t.staerke[static_cast<std::size_t>(j)];
            std::printf(" %+.1f, %d / %d, %.0f, %.4f |", x.cent, x.stellen, x.innerhalb, x.druckPa, x.lippe);
        }
        std::printf("\n");
    }
    // 2. Weg des Waechters: Tonhoehe je Sekunde
    std::printf("\nWeg des Waechters, Cent je Sekunde (0 = stumm):\n\n");
    std::vector<std::pair<int, double>> faelle;
    for (const int n : {61, 64, 66, 68})
        for (const double e : {0.0, 0.5}) faelle.emplace_back(n, e);
    std::vector<std::vector<double>> v(faelle.size());
    parallelJe(faelle.size(), [&](std::size_t i) { v[i] = verlauf(g, faelle[i].first, faelle[i].second); });
    for (std::size_t i = 0; i < faelle.size(); ++i)
    {
        std::printf("- Taste %d %s, Blasdruck %.0f Pa:", faelle[i].first, faelle[i].second == 0.0 ? "pp" : "mf",
                    blasdruck(g, faelle[i].first, faelle[i].second));
        for (const double c : v[i]) std::printf(" %+.0f", c);
        std::printf("\n");
    }
    // 3. Taste 66 ueber die Expression
    std::printf("\nTaste 66 ueber die Expression (Cent der letzten Sekunde, Blasdruck):\n\n");
    const std::vector<double> ex = {0.0, 0.05, 0.1, 0.15, 0.2, 0.3, 0.4, 0.5};
    std::vector<std::vector<double>> w(ex.size());
    parallelJe(ex.size(), [&](std::size_t i) { w[i] = verlauf(g, 66, ex[i]); });
    for (std::size_t i = 0; i < ex.size(); ++i)
        std::printf("- %.2f: %+.0f Cent bei %.0f Pa\n", ex[i], w[i].back(), blasdruck(g, 66, ex[i]));
    std::printf("\n");
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    {
        BlechSpiel alt = spielAus(gestimmteWerte(argv[1]));
        alt.bohrung.eingang.abschnitte = bohrungAus(argv[3], "gleichmaessig (heute");
        alt.modalPole = 32;
        alt.vorbereitet = satz(alt, 48000, -1.0, 20000.0, nullptr, nullptr, 1024);
        lesart("alt: Bohrung nach LR19 a, 32 Pole, Rest der Abtastung, Ausgang bis 20 kHz", alt);
    }
    {
        const BlechSpiel e = spielAus(gestimmteWerte(argv[2]));
        lesart("e: der Kern heute (LR11-2 a, RT3 e, RT2 a)", e);
    }
    return 0;
}
