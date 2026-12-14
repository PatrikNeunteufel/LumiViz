/**
 * Probe K1-1 a (S275), Teil 1: woran haengt die Quasiperiodizitaet im ff? Je Taste (Trompete 60, 68, 74, 80; Posaune 41,
 * 62, 72; Alphorn 61, 70) der gehaltene Ton bei e = 1 an der gestimmten ff-Lippe, 3 s, gemessen in der letzten Sekunde —
 * einmal wie der Kern und je einmal mit genau einem Schalter (`2026-12-14_S275_k1_gemein.hpp`).
 * Vorab: der nachgestellte Zeitschritt gegen `rechneBlechTon` (groesste Abweichung).
 * Aufruf: k1_ursache <blech_ic.txt> [threads]
 */
#include "2026-12-14_S275_k1_gemein.hpp"

using namespace k1;

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    constexpr double dauer = 3.0;
    struct Fall
    {
        const char* name;
        Schalter o;
        int rate = 48000;
    };
    std::vector<Fall> faelle;
    faelle.push_back({"wie der Kern", {}});
    {
        Schalter o;
        o.betaFaktor = 0.0;
        faelle.push_back({"ohne Schmettern", o});
    }
    faelle.push_back({"Rate 96 kHz", {}, 96000});
    {
        Schalter o;
        o.exakt = true;
        faelle.push_back({"Lippe genau integriert", o});
    }
    for (const double q : {10.0, 5.0, 3.0})
    {
        Schalter o;
        o.guete = q;
        static char namen[3][32];
        static int i = 0;
        std::snprintf(namen[i], 32, "Guete %.0f", q);
        faelle.push_back({namen[i++], o});
    }
    {
        Schalter o;
        o.kontaktSteife = 3.0;
        faelle.push_back({"Kontakt Steife x4", o});
    }
    {
        Schalter o;
        o.kontaktSteife = 3.0;
        o.kontaktGuete = 0.5;
        faelle.push_back({"Kontakt x4, Guete 0,5", o});
    }
    {
        Schalter o;
        o.kontaktGuete = 0.5;
        faelle.push_back({"Kontakt nur Guete 0,5", o});
    }
    {
        Schalter o;
        o.kontaktSteife = 15.0;
        o.kontaktGuete = 0.5;
        faelle.push_back({"Kontakt x16, Guete 0,5", o});
    }
    {
        Schalter o;
        o.lippenFluss = 0.002;
        faelle.push_back({"Lippenfluss d=2 mm", o});
    }
    {
        Schalter o;
        o.lippenFluss = 0.007;
        faelle.push_back({"Lippenfluss d=7 mm", o});
    }
    const std::vector<std::pair<std::string, std::vector<int>>> tasten = {
        {"trumpet", {60, 68, 74, 80}}, {"trombone", {41, 62, 72}}, {"alphorn", {61, 70}}};
    for (const auto& [name, noten] : tasten)
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        // vorab: nachgestellt gegen den Kern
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
            const Lauf l = rechne(s, note, st.lippe, st.zusatz, st.druck, st.anfang, 1.0, 48000);
            double abw = 0.0, gross = 0.0;
            for (std::size_t i = 0; i < innen.summe.size(); ++i)
            {
                abw = std::max(abw, std::abs(innen.summe[i] - l.aus[i]));
                gross = std::max(gross, std::abs(innen.summe[i]));
            }
            std::printf("\n# %s Taste %d: nachgestellt gegen den Kern, groesste Abweichung %.3g von %.3g Pa\n", name.c_str(), note, abw, gross);
        }
        for (const int note : noten)
        {
            const Stelle st = stelle(s, note, 1.0);
            const double ziel = zieltonHz(s, note);
            std::vector<Mass> m(faelle.size());
            parallelJe(faelle.size(), [&](std::size_t i) {
                m[i] = miss(rechne(s, note, st.lippe, st.zusatz, st.druck, st.anfang, dauer, faelle[i].rate, faelle[i].o), ziel, faelle[i].rate);
            });
            std::printf("\n## %s Taste %d (%.1f Hz), ff: Druck %.0f Pa = %.2f x Schwelle %.0f Pa, Lippe %.4f, H0 %.3f mm\n", name.c_str(), note, ziel,
                        st.druck, st.druck / st.schwelle, st.schwelle, st.lippe, 1e3 * ruhespalt(s, ziel * st.lippe));
            std::printf("%-26s | Cent  | neben dB | Nebenton Hz / dB | dB Pa | Schwerp. | zu %% | auf/H0 | tief/H0\n", "Fall");
            for (std::size_t i = 0; i < faelle.size(); ++i)
            {
                const Mass& x = m[i];
                if (!x.ton)
                {
                    std::printf("%-26s | kein Ton (%.1f dB)\n", faelle[i].name, x.dbPa);
                    continue;
                }
                std::printf("%-26s | %+6.1f | %7.1f | %+7.1f / %6.1f | %5.1f | %6.2f | %4.0f | %5.1f | %5.1f\n", faelle[i].name, x.cent, x.neben,
                            x.nebenHz, x.nebenDb, x.dbPa, x.schwerpunkt, 100.0 * x.zuAnteil, x.oeffnung, x.tief);
            }
        }
    }
    return 0;
}
