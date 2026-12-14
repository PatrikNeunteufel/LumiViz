/**
 * Probe (Seitensitzung S273, LR11-1 a): jede Bohrung aus `alphorn_geometrie` durch den Stimmer des Kerns
 * (`blechStimmung`, 34m-7d), dann jede Taste bei pp / mf / ff ueber den Kern mit der eigenen Stimmung: Ton gegen n · Fis1,
 * Schwelle S, Pegel in 1 m (dB(A) aus dem Stimmer, Lautheit K ueber `dauertonPegel` wie BD2 a).
 * Aufruf: alphorn_stimmen <blech_ic.txt> <alphorn_geometrie.txt> [name-teil …]
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentMeasure/BlechStimmen.hpp"

#include <chrono>

using namespace probe;

int main(int argc, char** argv)
{
    const Werte w0 = gestimmteWerte(argv[1]);
    std::ifstream f(argv[2]);
    std::string zeile;
    std::vector<std::pair<std::string, std::vector<Abschnitt>>> bohrungen;
    while (std::getline(f, zeile))
    {
        if (zeile.rfind("BOHRUNG ", 0) != 0) continue;
        const std::size_t dp = zeile.find(':');
        std::string name = zeile.substr(8, dp - 8);
        bool nehmen = argc <= 3;
        for (int i = 3; i < argc; ++i)
            if (name.find(argv[i]) != std::string::npos) nehmen = true;
        if (!nehmen) continue;
        std::istringstream z(zeile.substr(dp + 1));
        std::string t;
        std::vector<Abschnitt> ab;
        while (z >> t)
        {
            Abschnitt a;
            std::sscanf(t.c_str(), "%lf,%lf,%lf", &a.laengeM, &a.radiusEinM, &a.radiusAusM);
            ab.push_back(a);
        }
        bohrungen.emplace_back(name, ab);
    }
    for (const auto& [name, ab] : bohrungen)
    {
        const auto t0 = std::chrono::steady_clock::now();
        BlechSpiel s = spielAus(w0);
        s.bohrung.eingang.abschnitte = ab;
        s.vorbereitet = nullptr;
        bereite(s);
        if (const char* hf = std::getenv("PROBE_HF")) { s.vorbereitet = satz(s, 48000, std::atof(hf), 0.47 * 48000, nullptr, nullptr, 1024); std::printf("Realteil ueber dem Band %s Ohm, Ausgang bis 22,56 kHz\n", hf); }
        std::vector<lumi::messung::BlechTastenBericht> bericht;
        const lumi::messung::BlechStimmung st = lumi::messung::blechStimmung(s, {}, &bericht);
        // die gestimmten Kurven in die Werte, dann das Spiel neu (mit dieser Bohrung)
        Werte w = werteAus(s);
        const auto setze = [&](std::string_view n, const Kurve& k) { w.setze(std::string(n), k); };
        setze(kLippe, st.lippe), setze(kLippeLeise, st.lippeLeise), setze(kLippeLaut, st.lippeLaut), setze(kZug, st.zug);
        setze(kSchwelle, st.schwelle), setze(kEnde, st.ende), setze(kOeffnung, st.oeffnung), setze(kOeffnungLeise, st.oeffnungLeise);
        setze(kOeffnungLaut, st.oeffnungLaut), setze(kNachklang, st.nachklang);
        for (int k = 0; k < dynamik::kStufen; ++k) setze(dynamik::stufenName(k), st.staerkeJeStufe[static_cast<std::size_t>(k)]);
        setze(dynamik::kDynamik, st.dynamik);
        w.setze(std::string(kBezug), 1.0);
        const std::vector<std::string> fehler = richteWerte(kernTyp().tafel, w);
        if (!fehler.empty()) std::printf("richteWerte: %s\n", fehler.front().c_str());
        BlechSpiel g = spielAus(w);
        if (std::getenv("PROBE_HF")) g.vorbereitet = s.vorbereitet;
        std::vector<std::array<double, 3>> lk(bericht.size());
        parallelJe(bericht.size() * 3, [&](std::size_t i) {
            lk[i / 3][i % 3] = lumi::messung::dauertonPegel(g, bericht[i / 3].note, 0.5 * (i % 3));
        });
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        Bohrung b;
        b.abschnitte = ab;
        std::printf("## %s (Laenge mit Mundstueck %.3f m, %.0f s)\n\n", name.c_str(), laenge(b), sek);
        std::printf("| Taste | n | pp Cent | mf Cent | ff Cent | S Pa | dB(A) pp/mf/ff | LK pp/mf/ff |\n|---|---|---|---|---|---|---|---|\n");
        std::array<int, 3> treffen{}, stehen{};
        std::array<double, 3> lkMin{1e9, 1e9, 1e9}, lkMax{-1e9, -1e9, -1e9}, lkMin316{1e9, 1e9, 1e9}, lkMax316{-1e9, -1e9, -1e9};
        for (std::size_t k = 0; k < bericht.size(); ++k)
        {
            const auto& t = bericht[k];
            const int n = static_cast<int>(std::lround(t.zielHz / 46.249302838954));
            std::printf("| %d | %d |", t.note, n);
            for (int j = 0; j < 3; ++j)
            {
                const auto& x = t.staerke[static_cast<std::size_t>(j)];
                if (x.steht)
                    std::printf(" %+.1f |", x.cent);
                else
                    std::printf(" – |");
                if (x.steht) ++stehen[static_cast<std::size_t>(j)];
                if (x.steht && std::abs(x.cent) <= 10.0) ++treffen[static_cast<std::size_t>(j)];
                if (x.steht)
                {
                    lkMin[j] = std::min(lkMin[j], lk[k][j]), lkMax[j] = std::max(lkMax[j], lk[k][j]);
                    if (n >= 3 && n <= 16) lkMin316[j] = std::min(lkMin316[j], lk[k][j]), lkMax316[j] = std::max(lkMax316[j], lk[k][j]);
                }
            }
            std::printf(" %.0f | %.1f / %.1f / %.1f | %.1f / %.1f / %.1f |\n", t.schwellePa, t.staerke[0].pegelDbA, t.staerke[1].pegelDbA,
                        t.staerke[2].pegelDbA, lk[k][0], lk[k][1], lk[k][2]);
        }
        std::printf("\n**Summe:** steht pp/mf/ff %d / %d / %d von %zu, ±10 Cent %d / %d / %d; Lautheit ueber alle stehenden Tasten %.1f / %.1f / %.1f LU, "
                    "Naturtoene 3–16 %.1f / %.1f / %.1f LU\n\n",
                    stehen[0], stehen[1], stehen[2], bericht.size(), treffen[0], treffen[1], treffen[2], lkMax[0] - lkMin[0], lkMax[1] - lkMin[1],
                    lkMax[2] - lkMin[2], lkMax316[0] - lkMin316[0], lkMax316[1] - lkMin316[1], lkMax316[2] - lkMin316[2]);
        std::fflush(stdout);
    }
    return 0;
}
