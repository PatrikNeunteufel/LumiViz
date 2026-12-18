/**
 * Probe 34m-10g (S286), Teil 1: die Kennlinie „Versatz der Lippe → gespielter Ton“ am Kern, wie er ist.
 * Je Taste und Staerke:
 *  - die Lage: Zielton, Spitzen der Impedanz im Kern um den Ton (Cent zum Ziel), gestimmte Lippe f_L / Ziel (Cent),
 *    Blasdruck und Schwelle
 *  - lineare Analyse (`Anblasschwelle`): je Versatz die Schwelle und der Ton an der Schwelle
 *  - statisch: der Ton, von Anfang an mit festem Versatz gespielt (letzte 0,6 s von `dauer`)
 *  - Rampe: 1 s bei 0, dann in `rampe` s gleichmaessig bis ∓`weit` Cent; je 50 Cent der Ton im Fenster von 0,2 s
 * Aufruf: lippe_kennlinie <blech_ic.txt> [threads] [instrument] [schalter=wert …]
 *   schalter: schwenk=<m> einwaerts=<0..1> bernoulli=<x> guete=<Q> spaltfest=1 druckjecent=<x> weit=<cent> schritt=<cent>
 *             noten=<n,n,…> e=<e,e,…>
 */
#include "2026-12-18_S286_lippe_gemein.hpp"

using namespace lippe;

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    const std::string nur = argc > 3 ? argv[3] : "alle";
    Schalter o;
    double weit = 600.0, schritt = 25.0;
    bool kurz = false;
    std::vector<int> notenWahl;
    std::vector<double> eWahl = {0.5};
    const auto liste = [](const std::string& w) {
        std::vector<double> r;
        std::istringstream z(w);
        std::string t;
        while (std::getline(z, t, ',')) r.push_back(std::atof(t.c_str()));
        return r;
    };
    for (int i = 4; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto g = a.find('=');
        if (g == std::string::npos) continue;
        const std::string k = a.substr(0, g), w = a.substr(g + 1);
        const double x = std::atof(w.c_str());
        if (k == "schwenk") o.schwenkM = x;
        if (k == "einwaerts") o.einwaerts = x;
        if (k == "bernoulli") o.bernoulli = x;
        if (k == "guete") o.guete = x;
        if (k == "spaltfest") o.spaltFest = x != 0.0;
        if (k == "druckjecent") o.druckJeCent = x;
        if (k == "quer") o.quer = x;
        if (k == "querverh") o.querVerh = x;
        if (k == "querguete") o.querGuete = x;
        if (k == "querart") o.querEinwaerts = x != 0.0;
        if (k == "druck") o.druckFaktor = x;
        if (k == "kurz") kurz = x != 0.0;
        if (k == "weit") weit = x;
        if (k == "schritt") schritt = x;
        if (k == "noten")
            for (const double n : liste(w)) notenWahl.push_back(static_cast<int>(n));
        if (k == "e") eWahl = liste(w);
    }
    std::printf("# Schalter: schwenk %.4g m, einwaerts %.3g, bernoulli %.3g, guete %.3g, spaltfest %d, druckjecent %.3g, quer %.3g x %.3g Q %.3g, Druck x %.3g\n",
                o.schwenkM, o.einwaerts, o.bernoulli, o.guete, o.spaltFest ? 1 : 0, o.druckJeCent, o.quer, o.querVerh, o.querGuete, o.druckFaktor);
    const std::vector<std::pair<std::string, std::vector<int>>> tasten = {
        {"trombone", {46, 53, 58, 65}}, {"trumpet", {58, 66, 72, 78}}, {"alphorn", {54, 61, 66, 72}}};
    for (const auto& [name, notenVorgabe] : tasten)
    {
        if (nur != "alle" && nur != name) continue;
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        const bool modal = s.resonator == Resonator::Modal;
        const double dauer = modal ? 8.0 : 3.0;
        const double rampe = modal ? 24.0 : 12.0;
        const std::vector<int>& noten = notenWahl.empty() ? notenVorgabe : notenWahl;
        for (const int note : noten)
        {
            if (!spielbar(s, note)) continue;
            const double ziel = zieltonHz(s, note);
            for (const double e : eWahl)
            {
                const Stelle st = stelle(s, note, e);
                const lumi::messung::AdmittanzRaster raster = rasterImKern(s, st.zusatz, std::min(3000.0, 6.0 * ziel));
                const std::vector<lumi::messung::ImpedanzSpitze> spitzen = lumi::messung::spitzenAus(raster);
                std::printf("\n## %s Taste %d (%.2f Hz), e %.2f: Lippe %+.1f Cent (f_L/Ziel %.4f), Zusatz %.4f m, Druck %.0f Pa = %.2f x S %.0f Pa, H0 %.3f mm\n",
                            name.c_str(), note, ziel, e, cent(st.lippe, 1.0), st.lippe, st.zusatz, st.druck, st.druck / st.schwelle,
                            st.schwelle, 1e3 * ruhespalt(s, ziel * st.lippe));
                std::printf("Spitzen im Kern (Cent zum Ziel / MOhm):");
                for (const auto& sp : spitzen)
                    if (std::abs(cent(sp.hz, ziel)) < 1300.0) std::printf("  %+.0f / %.1f", cent(sp.hz, ziel), sp.betrag * 1e-6);
                std::printf("\n");
                // statisch
                std::vector<double> versatz;
                for (double c = -weit; c <= weit + 1e-9; c += schritt) versatz.push_back(c);
                std::vector<Fenster> stat(versatz.size());
                std::vector<lumi::messung::Schwelle> lin(versatz.size());
                const lumi::messung::LippeLinear ll = lumi::messung::lippeAus(s);
                parallelJe(versatz.size(), [&](std::size_t i) {
                    const double c = versatz[i];
                    const Lauf l = rechne(s, note, st, [c](double) { return c; }, dauer, 48000, o);
                    stat[i] = miss(l, dauer - 0.6, dauer, ziel);
                    lin[i] = lumi::messung::schwelleBei(raster, ll, ziel * st.lippe * std::exp2(c / 1200.0));
                });
                // Rampen
                std::array<Lauf, 2> ramp;
                parallelJe(2, [&](std::size_t i) {
                    const double richtung = i == 0 ? -1.0 : 1.0;
                    ramp[i] = rechne(s, note, st, [=](double t) { return t < 1.0 ? 0.0 : richtung * weit * (t - 1.0) / rampe; },
                                     1.0 + rampe, 48000, o);
                });
                std::printf("Versatz | Analyse: Schwelle Pa (P/S_lin), Ton Cent | statisch: Ton Cent, dB, Kessel dB | Rampe: Ton Cent, dB, Kessel dB\n");
                for (std::size_t i = 0; i < versatz.size(); ++i)
                {
                    const double c = versatz[i];
                    std::printf("%+7.0f | ", c);
                    if (kurz)
                        ;
                    else if (lin[i].druckPa > 0.0)
                        std::printf("%7.0f (%5.2f) %+7.1f | ", lin[i].druckPa, st.druck / lin[i].druckPa, cent(lin[i].hz, ziel));
                    else
                        std::printf("   keine          | ");
                    if (stat[i].ton)
                        std::printf("%+7.1f %6.1f %6.1f%s | ", cent(stat[i].hz, ziel), stat[i].db, stat[i].kesselDb,
                                    stat[i].streuCent > 5.0 ? "~" : " ");
                    else
                        std::printf("  kein Ton    %6.1f  | ", stat[i].kesselDb);
                    const Lauf& l = ramp[c < 0.0 ? 0 : 1];
                    const double tm = 1.0 + std::abs(c) / weit * rampe;
                    const Fenster f = miss(l, std::max(0.0, tm - 0.1), std::min(1.0 + rampe, tm + 0.1), ziel);
                    if (f.ton)
                        std::printf("%+7.1f %6.1f %6.1f%s\n", cent(f.hz, ziel), f.db, f.kesselDb, f.streuCent > 15.0 ? "~" : " ");
                    else
                        std::printf("  kein Ton    %6.1f\n", f.kesselDb);
                }
                std::fflush(stdout);
            }
        }
    }
    return 0;
}
