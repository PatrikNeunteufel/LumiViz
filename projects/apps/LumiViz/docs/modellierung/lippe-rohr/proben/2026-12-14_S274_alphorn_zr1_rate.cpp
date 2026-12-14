/**
 * Probe (S274, ZR1 a): RT3, LR11-2 und RT2 a zusammen. Eine Bohrung aus `alphorn_geometrie` wird bei 48 kHz durch den
 * Stimmer des Kerns gerechnet (`blechStimmung`), mit dem Realteil ueber dem Band nach `PROBE_HF` (Ohm; < 0 wie heute: der
 * Rest der Abtastung) und dem Ausgang nach RT2 a (FIR round(1024 · Rate / 48 kHz) Takte, angepasst bis 0,47 · Rate).
 * Danach spielt die gestimmte Fassung jede spielbare Taste bei pp / mf / ff am Ausgang bei 44,1 / 48 / 96 kHz (Satz je
 * Rate nach demselben Weg); verglichen wird mit 48 kHz und mit dem Zielton.
 * `PROBE_POLE`: Zahl der Pole der Eingangsimpedanz (Vorgabe 32 wie der Kern); `PROBE_HF=auto`: Realteil ueber dem Band =
 * Mittel der genauen Re Z vom letzten Pol bis 20 kHz.
 * Aufruf: alphorn_zr1_rate <blech_ic.txt> <alphorn_geometrie.txt> <name-teil>   (Umgebung PROBE_HF, PROBE_POLE)
 * Bau: `2026-12-14_S273_alphorn_bau.bat` mit dem Namen ohne Datum — die Datei hat ein anderes Datum; siehe
 * `2026-12-14_S274_zr1.md`.
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentMeasure/BlechStimmen.hpp"

#include <chrono>

using namespace probe;

namespace
{

/// Lesart e (`PROBE_HP=<faktor>`): statt eines festen Rests ein Hochpass K·s/(s + ω_c) mit f_c = faktor · letzter Pol, wie
/// `mitHochpass` in `2026-12-14_S274_alphorn_rt3_passiv.cpp` (K so, dass Re Z_d ueber dem Band im Mittel `rest` ist).
Modensumme mitHochpass(const std::vector<UebertragungsPol>& unten, const std::function<Komplex(double)>& z, int rate, double rest, double fcHz)
{
    const double wc = 2.0 * std::numbers::pi * fcHz;
    double k = rest;
    Modensumme m;
    for (int i = 0; i < 4; ++i)
    {
        Modensumme h;
        h.rate = rate;
        h.pol = {Komplex(0.0, 0.0), Komplex(std::exp(-wc / rate), 0.0)};
        h.gewicht = {Komplex(0.5 * k * rate, 0.0), Komplex(-0.5 * k * wc, 0.0)};
        m = passeResiduen(unten, [&](double f) { return z(f) - h.bei(f); }, 30.0, unten.back().hz, rate);
        for (std::size_t j = 0; j < h.pol.size(); ++j) m.pol.push_back(h.pol[j]), m.gewicht.push_back(h.gewicht[j]);
        if (i < 3) k += rest - mittlererRealteil([&](double f) { return m.bei(f); }, unten.back().hz + 200.0, 20000.0);
    }
    return m;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    const Werte w0 = gestimmteWerte(argv[1]);
    const char* hfText = std::getenv("PROBE_HF");
    const bool hfAuto = hfText && std::string(hfText) == "auto";
    double hf = hfText && !hfAuto ? std::atof(hfText) : -1.0;
    const int polZahl = std::getenv("PROBE_POLE") ? std::atoi(std::getenv("PROBE_POLE")) : 32;
    std::ifstream f(argv[2]);
    std::string zeile, name;
    std::vector<Abschnitt> ab;
    while (std::getline(f, zeile))
    {
        if (zeile.rfind("BOHRUNG ", 0) != 0) continue;
        const std::size_t dp = zeile.find(':');
        const std::string n = zeile.substr(8, dp - 8);
        if (n.find(argv[3]) == std::string::npos) continue;
        name = n;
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
    if (ab.empty()) return 3;
    const auto t0 = std::chrono::steady_clock::now();
    BlechSpiel s = spielAus(w0);
    s.bohrung.eingang.abschnitte = ab;
    s.modalPole = polZahl;
    s.vorbereitet = nullptr;
    bereite(s);
    if (hfAuto)
    {
        // Mittel der genauen Impedanz vom letzten Pol bis 20 kHz (Raster 5 Hz)
        const Luft luft;
        const Bohrung b = ganzeBohrung(s, 0.0);
        const std::vector<UebertragungsPol> alle = poleAusUebertragung(b, 6000.0, 0.25, luft);
        const double von = alle[static_cast<std::size_t>(std::min<int>(polZahl, static_cast<int>(alle.size())) - 1)].hz;
        double summe = 0.0;
        int n = 0;
        for (double fz = von; fz <= 20000.0; fz += 5.0, ++n) summe += eingangsImpedanz(b, fz, luft).real();
        hf = summe / n;
        std::printf("Letzter Pol %.1f Hz, Mittel Re Z bis 20 kHz %.4f MOhm\n", von, hf / 1e6);
    }
    const double hpFaktor = std::getenv("PROBE_HP") ? std::atof(std::getenv("PROBE_HP")) : 0.0;
    // Satz je Rate: der Weg aus `satz` (RT2 a, fester Rest oder Rest der Abtastung), mit `PROBE_HP` die Impedanz als Lesart e
    const auto satzJe = [&](const BlechSpiel& sp, int rate) {
        std::shared_ptr<BlechVorbereitet> vb =
            satz(sp, rate, hpFaktor > 0.0 ? -1.0 : hf, 0.47 * rate, nullptr, nullptr, static_cast<std::size_t>(std::lround(1024.0 * rate / 48000.0)));
        if (hpFaktor > 0.0)
        {
            const Luft luft;
            const Bohrung b = ganzeBohrung(sp, 0.0);
            const std::vector<UebertragungsPol> alle = poleAusUebertragung(b, 6000.0, 0.25, luft);
            std::vector<UebertragungsPol> unten;
            for (const UebertragungsPol& p : alle)
                if (p.hz < 6000.0 && static_cast<int>(unten.size()) < polZahl) unten.push_back(p);
            vb->impedanz = mitHochpass(unten, [&](double fz) { return eingangsImpedanz(b, fz, luft); }, rate, hf, hpFaktor * unten.back().hz);
        }
        return vb;
    };
    if (hpFaktor > 0.0) std::printf("Lesart e: Hochpass mit f_c = %.2f · letzter Pol, Rest %.4f MOhm\n", hpFaktor, hf / 1e6);
    s.vorbereitet = satzJe(s, 48000);
    std::vector<lumi::messung::BlechTastenBericht> bericht;
    const lumi::messung::BlechStimmung st = lumi::messung::blechStimmung(s, {}, &bericht);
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
    g.modalPole = polZahl;
    g.vorbereitet = s.vorbereitet;
    // Zusammenfassung des Stimmers bei 48 kHz: ±10 Cent je Staerke, 2. Naturton, Lautheit 3–16 (wie alphorn_stimmen), S am 21.
    {
        std::vector<std::array<double, 3>> lk(bericht.size());
        parallelJe(bericht.size() * 3, [&](std::size_t i) { lk[i / 3][i % 3] = lumi::messung::dauertonPegel(g, bericht[i / 3].note, 0.5 * (i % 3)); });
        std::array<int, 3> treffen{}, stehen{};
        std::array<double, 3> lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
        std::printf("Stimmer bei 48 kHz, %d Pole:\n", polZahl);
        for (std::size_t k = 0; k < bericht.size(); ++k)
        {
            const auto& t = bericht[k];
            const int n = static_cast<int>(std::lround(t.zielHz / 46.249302838954));
            for (int j = 0; j < 3; ++j)
            {
                const auto& x = t.staerke[static_cast<std::size_t>(j)];
                if (!x.steht) continue;
                ++stehen[j];
                if (std::abs(x.cent) <= 10.0) ++treffen[j];
                if (n >= 3 && n <= 16) lo[j] = std::min(lo[j], lk[k][j]), hi[j] = std::max(hi[j], lk[k][j]);
            }
            if (n == 2 || n == 21 || t.staerke[0].cent > 10.0 || t.staerke[0].cent < -10.0 || !t.staerke[0].steht)
                std::printf("- Naturton %d (Taste %d): %s / %s / %s Cent, S %.0f Pa\n", n, t.note,
                            t.staerke[0].steht ? std::to_string(t.staerke[0].cent).substr(0, 6).c_str() : "steht nicht",
                            t.staerke[1].steht ? std::to_string(t.staerke[1].cent).substr(0, 6).c_str() : "steht nicht",
                            t.staerke[2].steht ? std::to_string(t.staerke[2].cent).substr(0, 6).c_str() : "steht nicht", t.schwellePa);
        }
        std::printf("steht %d / %d / %d, ±10 Cent %d / %d / %d von %zu; Lautheit 3–16 %.1f / %.1f / %.1f LU\n", stehen[0], stehen[1], stehen[2],
                    treffen[0], treffen[1], treffen[2], bericht.size(), hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
        double best = 1e9;
        for (int r = 0; r < 3; ++r)
        {
            const auto t1 = std::chrono::steady_clock::now();
            (void)dauerton(g, 66, 0.5, 48000, 12.0);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count());
        }
        std::printf("Rechenzeit Taste 66 mf bei 48 kHz auf einem Thread (Probe, ohne AVX-Schalter): %.2f %% der Echtzeit\n\n", 100.0 * best / 12.0);
    }
    const Luft luft;
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(ganzeBohrung(g, 0.0), 6000.0, 0.25, luft);
    std::vector<int> tasten;
    for (const auto& t : bericht) tasten.push_back(t.note);
    const std::vector<int> raten = {48000, 44100, 96000};
    std::printf("# ZR1 a je Rate: %s, Realteil ueber dem Band %s, Ausgang nach RT2 a (gestimmt bei 48 kHz in %.0f s)\n\n", name.c_str(),
                hf < 0 ? "wie heute (Rest der Abtastung)" : (std::to_string(hf / 1e6) + " MOhm").c_str(),
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    std::vector<std::vector<Ton>> je(raten.size(), std::vector<Ton>(tasten.size() * 3));
    for (std::size_t r = 0; r < raten.size(); ++r)
    {
        const int rate = raten[r];
        if (rate != 48000) setzeSatz(g, rate, satzJe(g, rate));
        const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(g, rate);
        parallelJe(tasten.size() * 3, [&](std::size_t i) { je[r][i] = dauerton(g, tasten[i / 3], 0.5 * (i % 3), rate); });
        int steht = 0, treffen = 0;
        double maxGegen = 0.0, dbMin = 1e9, dbMax = -1e9;
        for (std::size_t i = 0; i < je[r].size(); ++i)
        {
            const Ton& t = je[r][i];
            if (!t.steht) continue;
            ++steht;
            if (std::abs(cent(t.hz, zieltonHz(g, tasten[i / 3]))) <= 10.0) ++treffen;
            const Ton& b = je[0][i];
            if (b.steht)
            {
                maxGegen = std::max(maxGegen, std::abs(cent(t.hz, b.hz)));
                dbMin = std::min(dbMin, t.db - b.db);
                dbMax = std::max(dbMax, t.db - b.db);
            }
        }
        std::printf("## %.1f kHz (FIR %zu, D = %.4f MOhm)\n", rate / 1000.0, vb->ausgang.fir.size(), vb->impedanz.durchgriff() / 1e6);
        std::printf("steht %d / %zu, ±10 Cent %d, groesste Abweichung von 48 kHz %.1f Cent, Pegel %+.2f … %+.2f dB\n", steht, je[r].size(), treffen,
                    maxGegen, r == 0 ? 0.0 : dbMin, r == 0 ? 0.0 : dbMax);
        for (std::size_t i = 0; i < je[r].size(); ++i)
        {
            const Ton& t = je[r][i];
            const bool zeigen = !t.steht || std::abs(cent(t.hz, zieltonHz(g, tasten[i / 3]))) > 10.0 ||
                                (r > 0 && je[0][i].steht && (std::abs(cent(t.hz, je[0][i].hz)) > 5.0 || std::abs(t.db - je[0][i].db) > 1.0));
            if (!zeigen) continue;
            std::printf("- Taste %d, Staerke %zu: %s %+.1f Cent / %.1f dB\n", tasten[i / 3], i % 3, t.steht ? "steht" : "steht nicht",
                        t.hz > 0 ? cent(t.hz, zieltonHz(g, tasten[i / 3])) : 0.0, t.db);
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
