/**
 * S279 (34m-10d, AT1 a / AT2 a): gehaltene Toene des Modells (Probenschleife S275, Weg C = Rechenfassung 3) mit
 * langsamen Zufallsprozessen an Blasdruck und Lippe und Turbulenz am Spalt, als rohe float32-Dateien mit Verzeichnis
 * wie `tu_export.m` / `iowa_export.py` — damit misst `at1_messung` Modell und Aufnahmen mit derselben Kette.
 *
 *   at1_modell <blech_ic.txt> <zielordner> [threads]
 *
 * Je Satz ein Ordner `<ziel>/<satz>`; je Instrument vier Tasten, je Staerke pp / mf / ff (Expression 0 / 0,5 / 1);
 * 0,3 s Stille, dann 4 s Ton ohne Absetzen; `steady` = 0,63 s ab 2,3 s (wie das Fenster der TU-Datenbank).
 */
#include "2026-12-14_S275_k1_schleife.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace k1;

namespace
{

struct Satz2
{
    std::string name;
    Schalter o;
};

/// Feines Gitter: Lippe und Blasdruck gemeinsam bei gemeinsamer Ecke, dazu die Turbulenz am Spalt bei mittlerer Streuung.
std::vector<Satz2> saetzeFein()
{
    std::vector<Satz2> s;
    char t[64];
    for (const double ecke : {1.0, 1.5, 2.0})
        for (const double l : {0.002, 0.0025, 0.003, 0.0035})
            for (const double p : {0.02, 0.03, 0.04, 0.05})
            {
                Schalter o;
                o.lippeStreu = l;
                o.druckStreu = p;
                o.streuEckHz = ecke;
                std::snprintf(t, sizeof t, "f_l%.2f_p%.0f_e%.1f", 100.0 * l, 100.0 * p, ecke);
                s.push_back({t, o});
            }
    for (const double eps : {0.04, 0.06, 0.08, 0.1, 0.12, 0.15})
    {
        Schalter o;
        o.lippeStreu = 0.0025;
        o.druckStreu = 0.03;
        o.streuEckHz = 1.5;
        o.strahlRauschen = eps;
        std::snprintf(t, sizeof t, "f_eps%.2f", eps);
        s.push_back({t, o});
    }
    return s;
}

/// AT1-1 a: mf mit den zwischen pp und ff (Satz je Staerke) gemittelten Werten — fuer den Kipppunkt gegen Iowa mf.
std::vector<Satz2> saetzeMf()
{
    std::vector<Satz2> s;
    Schalter t;
    t.lippeStreu = 0.00225;
    t.druckStreu = 0.04;
    t.streuEckHz = 1.0;
    s.push_back({"m_trumpet", t});
    Schalter p;
    p.lippeStreu = 0.003;
    p.druckStreu = 0.03;
    p.streuEckHz = 1.75;
    s.push_back({"m_trombone", p});
    return s;
}

std::vector<Satz2> saetze()
{
    std::vector<Satz2> s;
    s.push_back({"basis", {}});
    char t[64];
    for (const double ecke : {1.0, 2.0, 5.0})
    {
        for (const double l : {0.001, 0.002, 0.003, 0.005})
        {
            Schalter o;
            o.lippeStreu = l;
            o.streuEckHz = ecke;
            std::snprintf(t, sizeof t, "lippe_%.1fpct_ecke%.0f", 100.0 * l, ecke);
            s.push_back({t, o});
        }
        for (const double p : {0.01, 0.02, 0.04})
        {
            Schalter o;
            o.druckStreu = p;
            o.streuEckHz = ecke;
            std::snprintf(t, sizeof t, "druck_%.0fpct_ecke%.0f", 100.0 * p, ecke);
            s.push_back({t, o});
        }
    }
    for (const double eps : {0.02, 0.05, 0.1, 0.2})
    {
        Schalter o;
        o.strahlRauschen = eps;
        std::snprintf(t, sizeof t, "spalt_%.2f", eps);
        s.push_back({t, o});
    }
    return s;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    setzePoolHoechstens(argc > 3 ? static_cast<unsigned>(std::atoi(argv[3])) : 6);
    constexpr int rate = 48000;
    const fs::path ziel = argv[2];
    const std::vector<std::pair<std::string, std::vector<int>>> tasten = {{"trumpet", {58, 65, 72, 79}}, {"trombone", {46, 53, 60, 67}}};
    const std::vector<std::pair<const char*, double>> staerken = {{"pp", 0.0}, {"mf", 0.5}, {"ff", 1.0}};
    struct Ton
    {
        std::string instrument, staerke;
        int note = 0;
        double e = 0.0;
        std::size_t satz = 0;
    };
    const std::string modus = argc > 4 ? argv[4] : "";
    const auto ss = modus == "fein" ? saetzeFein() : (modus == "mf" ? saetzeMf() : saetze());
    std::vector<Ton> toene;
    for (std::size_t k = 0; k < ss.size(); ++k)
        for (const auto& [inst, noten] : tasten)
            for (const int n : noten)
                for (const auto& [st, e] : staerken) toene.push_back({inst, st, n, e, k});
    std::map<std::string, BlechSpiel> spiel;
    std::map<std::string, Satz> satz;
    for (const auto& [inst, _] : tasten)
    {
        spiel.emplace(inst, spielAus(gestimmteWerte(argv[1], inst)));
        satz.emplace(inst, satzBei(spiel.at(inst), rate));
    }
    for (const auto& s : ss) fs::create_directories(ziel / s.name);
    const std::size_t vorlauf = static_cast<std::size_t>(0.3 * rate);
    std::vector<std::size_t> laengen(toene.size(), 0);
    parallelJe(toene.size(), [&](std::size_t i) {
        const Ton& t = toene[i];
        const BlechSpiel& s = spiel.at(t.instrument);
        const Stelle st = stelle(s, t.note, t.e);
        Schalter o = ss[t.satz].o;
        o.saat = static_cast<unsigned>(1 + i);
        const Lauf2 l = rechne2(s, satz.at(t.instrument), t.note, st.lippe, st.zusatz, st.druck, st.anfang, 4.0, Stoss::HuelleBlampSteil, o);
        std::vector<float> aus(vorlauf, 0.0f);
        for (const double v : l.aus) aus.push_back(static_cast<float>(v));
        char name[96];
        std::snprintf(name, sizeof name, "%s_%s_%d.f32", t.instrument.c_str(), t.staerke.c_str(), t.note);
        std::ofstream f(ziel / ss[t.satz].name / name, std::ios::binary);
        f.write(reinterpret_cast<const char*>(aus.data()), static_cast<std::streamsize>(aus.size() * sizeof(float)));
        laengen[i] = aus.size();
    });
    for (std::size_t k = 0; k < ss.size(); ++k)
    {
        std::ofstream vz(ziel / ss[k].name / "verzeichnis.tsv");
        vz << "datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b\n";
        for (std::size_t i = 0; i < toene.size(); ++i)
            if (toene[i].satz == k)
                vz << toene[i].instrument << "_" << toene[i].staerke << "_" << toene[i].note << ".f32\t" << toene[i].instrument << "\t"
                   << toene[i].staerke << "\t" << toene[i].note << "\t" << rate << "\t1\t" << laengen[i] << "\t"
                   << vorlauf + static_cast<std::size_t>(2.3 * rate) << "\t" << vorlauf + static_cast<std::size_t>(2.93 * rate) << "\n";
    }
    std::printf("fertig: %zu Saetze, %zu Toene\n", ss.size(), toene.size());
    return 0;
}
