/**
 * Probe K1-1 a (S275), Teil 2: kommt die Quasiperiodizitaet im ff aus der Zahlenrechnung des Stosses oder aus dem
 * Modell? Je Taste (Trompete 60, 68, 74, 80; Posaune 41, 62, 72) der gehaltene ff-Ton (3 s, letzte Sekunde gemessen) an
 * der nachgestellten Schleife (`2026-12-14_S275_k1_schleife.hpp`):
 *   Stoss wie der Kern / Flaechenregel (Lax–Oleinik) / dieselbe ueber den Takt gemittelt / als konkave Huelle / die Huelle
 *   mit bandbegrenztem Sprung,
 *   je bei 48, 96, 192 kHz mit Filtern gleicher Dauer.
 * Vorab: `Schleife2` mit Stoss wie der Kern gegen `rechneBlechTon` (groesste Abweichung).
 * Aufruf: k1_stoss <blech_ic.txt> [threads]
 */
#include "2026-12-14_S275_k1_schleife.hpp"

using namespace k1;

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    constexpr double dauer = 3.0;
    const std::vector<std::pair<std::string, std::vector<int>>> tasten = {{"trumpet", {60, 68, 74, 80}}, {"trombone", {41, 62, 72}}};
    const std::vector<int> raten = {48000, 96000, 192000};
    struct Fall
    {
        const char* name;
        Stoss art;
        int mittel;
    };
    const std::vector<Fall> arten = {{"Kern", Stoss::Kern, 1}, {"Flaeche", Stoss::Flaeche, 1}, {"Mittel 8", Stoss::Mittel, 8}, {"Huelle", Stoss::Huelle, 1}, {"HuelleBlep", Stoss::HuelleBlep, 1}};
    for (const auto& [name, noten] : tasten)
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        std::vector<Satz> saetze(raten.size());
        parallelJe(raten.size(), [&](std::size_t i) { saetze[i] = satzBei(s, raten[i]); });
        {
            const int note = noten.back();
            const Stelle st = stelle(s, note, 1.0);
            BlechAnschlag a;
            a.kette = {{0.0, note, zieltonHz(s, note)}};
            a.expression = 1.0;
            a.haltenS = 10.0;
            BlechInnen innen;
            std::vector<float> t;
            rechneBlechTon(s, a, t, 48000, &innen);
            const Lauf2 l = rechne2(s, saetze[0], note, st.lippe, st.zusatz, st.druck, st.anfang, 1.0, Stoss::Kern);
            double abw = 0.0, gross = 0.0;
            for (std::size_t i = 0; i < innen.summe.size(); ++i)
            {
                abw = std::max(abw, std::abs(innen.summe[i] - l.aus[i]));
                gross = std::max(gross, std::abs(innen.summe[i]));
            }
            std::printf("\n# %s Taste %d: Schleife2 (Stoss wie der Kern) gegen den Kern, groesste Abweichung %.3g von %.3g Pa\n", name.c_str(), note,
                        abw, gross);
        }
        for (const int note : noten)
        {
            const Stelle st = stelle(s, note, 1.0);
            const double ziel = zieltonHz(s, note);
            const std::size_t zahl = raten.size() * arten.size();
            std::vector<Mass> m(zahl);
            std::vector<double> pp(zahl);
            parallelJe(zahl, [&](std::size_t i) {
                const std::size_t r = i / arten.size(), k = i % arten.size();
                const Lauf2 l = rechne2(s, saetze[r], note, st.lippe, st.zusatz, st.druck, st.anfang, dauer, arten[k].art, {}, arten[k].mittel);
                m[i] = miss(l, ziel, raten[r]);
                pp[i] = l.pPlusMax;
            });
            const double a = betaWirksam(s, st.zusatz) / (1.2041 * 343.2);
            std::printf("\n## %s Taste %d (%.1f Hz), ff %.0f Pa, beta_eff %.2f, Zylinder %.3f m\n", name.c_str(), note, ziel, st.druck,
                        betaWirksam(s, st.zusatz), s.bohrung.zylinderLaengeM + st.zusatz);
            std::printf("%-8s %-10s | Cent  | neben dB | Nebenton Hz / dB | dB Pa | Schwerp. | zu %% | p+ max kPa | Vorlauf ms\n", "Rate", "Stoss");
            for (std::size_t i = 0; i < zahl; ++i)
            {
                const std::size_t r = i / arten.size(), k = i % arten.size();
                const Mass& x = m[i];
                const double vorlauf = (s.bohrung.zylinderLaengeM + st.zusatz) * (1.0 / 343.2 - 1.0 / (343.2 + a * pp[i])) * 1e3;
                if (!x.ton)
                {
                    std::printf("%-8d %-10s | kein Ton (%.1f dB)\n", raten[r], arten[k].name, x.dbPa);
                    continue;
                }
                std::printf("%-8d %-10s | %+6.1f | %7.1f | %+7.1f / %6.1f | %5.1f | %6.2f | %4.0f | %6.2f | %6.3f\n", raten[r], arten[k].name, x.cent,
                            x.neben, x.nebenHz, x.nebenDb, x.dbPa, x.schwerpunkt, 100.0 * x.zuAnteil, pp[i] * 1e-3, vorlauf);
            }
        }
    }
    return 0;
}
