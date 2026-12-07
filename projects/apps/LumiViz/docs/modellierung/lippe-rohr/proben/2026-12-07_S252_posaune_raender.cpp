// S252, 34m-6 Haltepunkt Umfang: die Raender des Umfangs der Posaune (Herleitung §9.2). Auf der Probe
// 2026-12-07_S252_umfang_posaune.cpp (eingebunden, ihr main umbenannt).
//  1. E2 (Taste 40): die Zuglaenge, bei der E2 im Tal des zweiten Naturtons liegt (ueber den Anschlag 1,06 m hinaus), und ob
//     E2 dann pp / mf / ff traegt; dazu E2 am Anschlag 1,06 m ueber die Lippe bei 2 / 2,5 / 3 / 3,4 mal S.
//  2. Pedalton B1 (Taste 34): pp bei 1,25 und 1,5 mal S mit Zungenstoss (Anstieg 1 ms, Ueberschwinger 3 ueber 20 ms), 6 s.
//  3. Tasten 71-74: das Ende der Kennlinie fein (3,0 / 3,2 / 3,4 / 3,6 / 3,8 / 4,0 / 4,5 mal S).
//  4. Alternativlagen: Tasten 53, 58, 60, 62, 65 in der kuerzesten und in der naechsten laengeren Lage (ein Naturton hoeher).
// Die Zuglaenge je (Taste, Naturton): 1 / Ton im Tal ist fast geradlinig im Zug — aus Zug zu / Zug ganz geschaetzt, einmal
// nachgestellt; den Rest stellt die Lippe. beta_eff geradlinig im Zug (1,96 bei 0, 1,63 bei 1,06 m, darueber fortgesetzt).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe>
#define main umfang_main
#include "2026-12-07_S252_umfang_posaune.cpp"
#undef main

namespace schleife
{

struct Fall
{
    std::string name;
    int taste = 0, n = 0;     // n: Naturton (1 = Pedal)
    double zug = -1.0;        // < 0: aus dem Tal bestimmen
    std::vector<double> mal;
    double dauer = 0.0;       // 0: 2,5 s (unter 100 Hz 4 s), bei Bedarf einmal 6 s
};

std::vector<double> gTal0, gTal1;  // Ton im Tal je Naturton bei Zug zu / Zug ganz

std::vector<double> talHz(double zug)
{
    const std::vector<std::vector<Ort>> je = orte(rasterVon(posaune(zug)));
    std::vector<double> t;
    for (const auto& o : je) t.push_back(talVon(o).hz);
    return t;
}

std::string rechneFall(const Fall& c)
{
    const double ziel = 440.0 * std::exp2((c.taste - 69) / 12.0);
    const auto i = static_cast<std::size_t>(c.n - 1);
    double zug = c.zug;
    if (zug < 0.0)
    {
        const double steig = (1.0 / gTal1[i] - 1.0 / gTal0[i]) / kZugMax;  // d(1/hz)/dz
        zug = (1.0 / ziel - 1.0 / gTal0[i]) / steig;
        const std::vector<double> t = talHz(zug);
        if (i < t.size() && t[i] > 0.0) zug += (1.0 / ziel - 1.0 / t[i]) / steig;
    }
    const Instrument in = posaune(zug);
    const Raster r = rasterVon(in);
    const std::vector<std::vector<Ort>> je = orte(r);
    char b[400];
    if (i >= je.size()) return c.name + ": kein solcher Naturton\n";
    const Ort tal = talVon(je[i]);
    Ort ort = aufTon(je[i], ziel);
    const bool amTon = ort.pm > 0.0;
    if (!amTon) ort = tal;
    std::snprintf(b, sizeof b, "%s: Taste %d (%.2f Hz), Naturton %d, Zug %.3f m, Tal %+.1f Cent, S %.0f Pa (%.2f Tal, %.2f Gilbert)%s\n", c.name.c_str(),
                  c.taste, ziel, c.n, zug, 1200.0 * std::log2(tal.hz / ziel), ort.pm, ort.pm / tal.pm, ort.pm / gilbert(ziel),
                  amTon ? "" : "  [Ton an der Schwelle erreicht die Taste nicht: vom Tal aus]");
    std::string aus = b;
    const Filter f = filterFuer(in, 512, 2048);
    const double beta = 1.96 + (1.63 - 1.96) * zug / kZugMax;
    const auto ueb = [&](double hz) { return uebertragung(in, f.zc, hz); };
    double fl = ort.fl;
    for (const double mal : c.mal)
    {
        double dauer = c.dauer > 0.0 ? c.dauer : (ziel < 100.0 ? 4.0 : 2.5);
        const auto lauf = [&](double x, double druck) { return laufW(in, f, kLippe, x, druck, dauer, beta); };
        double flHier = fl;
        s252::Punkt p = s252::punkt(lauf, ueb, ziel, ort.pm, mal, flHier, kFensterS);
        if (c.dauer <= 0.0 && (std::string(p.stand) == "kein Ton" || std::abs(p.stetig - 1.0) > 0.1))
        {
            dauer = 6.0;
            flHier = fl;
            p = s252::punkt(lauf, ueb, ziel, ort.pm, mal, flHier, kFensterS);
        }
        const bool steht = std::string(p.stand) == "ok" && std::abs(p.stetig - 1.0) <= 0.1 && p.hubRel > 0.5;
        if (std::string(p.stand) == "ok") fl = flHier;
        std::snprintf(b, sizeof b, "    %4.2f S = %6.2f kPa: %-20s Cent %+6.1f  dB(A) %6.1f  dB(K) %6.1f  halb %5.2f s  Kessel min %6.1f kPa  Hub %4.2f  stetig %5.3f\n",
                      mal, p.druck / 1e3, steht ? "steht" : (std::string(p.stand) == "ok" ? "nicht eingeschwungen" : p.stand), p.cent, p.schall.la,
                      p.schall.lk, p.halb, p.kesselMin / 1e3, p.hubRel, p.stetig);
        aus += b;
    }
    return aus;
}

void laufe(const std::vector<Fall>& faelle)
{
    std::vector<std::function<std::string()>> a;
    for (const Fall& c : faelle) a.emplace_back([&c] { return rechneFall(c); });
    s252::parallel(a, stdout, 2);
    std::fflush(stdout);
}

int raender()
{
    gTal0 = talHz(0.0);
    gTal1 = talHz(kZugMax);
    std::printf("# Ton im Tal, Naturtoene 1-12, Zug zu:  ");
    for (std::size_t n = 0; n < 12 && n < gTal0.size(); ++n) std::printf(" %6.1f", gTal0[n]);
    std::printf("\n#                              Zug ganz:");
    for (std::size_t n = 0; n < 12 && n < gTal1.size(); ++n) std::printf(" %6.1f", gTal1[n]);
    std::printf("\n\n== 1. E2 (Taste 40)\n");
    const std::vector<double> stufen = {1.25, 2.06, 3.4};
    laufe({{"E2 im Tal (Zug ueber den Anschlag)", 40, 2, -1.0, stufen}, {"E2 am Anschlag 1,06 m, ueber die Lippe", 40, 2, kZugMax, {2.0, 2.5, 3.0, 3.4}}});

    std::printf("\n== 3. Tasten 71-74: Ende der Kennlinie fein\n");
    const std::vector<double> fein = {1.25, 2.06, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 4.5};
    laufe({{"71", 71, 9, -1.0, fein}, {"72", 72, 9, -1.0, fein}, {"73", 73, 10, -1.0, fein}, {"74", 74, 10, -1.0, fein}});

    std::printf("\n== 4. Alternativlagen: kuerzeste Lage und ein Naturton hoeher\n");
    std::vector<Fall> alt;
    for (const int k : {53, 58, 60, 62, 65})
    {
        const double ziel = 440.0 * std::exp2((k - 69) / 12.0);
        int zahl = 0;
        // Naturtoene von oben nach unten: der hoechste, dessen Tal bei Zug zu noch ueber der Taste liegt ... kuerzester Zug
        // gehoert zum tiefsten Naturton mit Tal(zu) >= Ziel
        for (std::size_t n = 0; n < 14 && n < gTal0.size() && zahl < 2; ++n)
            if (gTal0[n] >= ziel && gTal1[n] <= ziel)
            {
                alt.push_back({"Taste " + std::to_string(k) + (zahl == 0 ? " kurz" : " lang"), k, static_cast<int>(n + 1), -1.0, stufen});
                ++zahl;
            }
    }
    laufe(alt);

    std::printf("\n== 2. Pedalton B1 (Taste 34) mit Zungenstoss (Anstieg 1 ms, Ueberschwinger 3 ueber 20 ms), Lauf 6 s\n");
    gAnstiegS = 0.001;
    gUeber = 3.0;
    gTauS = 0.02;
    laufe({{"B1 Pedal mit Stoss", 34, 1, -1.0, {1.25, 1.5, 2.06}, 6.0}, {"E2 am Anschlag mit Stoss", 40, 2, kZugMax, {2.0, 2.5}, 6.0}});
    return 0;
}

}  // namespace schleife

// Das main der eingebundenen Probe laesst sich nicht umbenennen (sie hebt das Makro selbst wieder auf); diese Probe laeuft
// deshalb vor main und beendet das Programm.
static const int gStart = (schleife::raender(), std::fflush(stdout), std::exit(0), 0);
