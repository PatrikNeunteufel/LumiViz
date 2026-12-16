/**
 * S279 (34m-10d, AT2): Form des Geraeuschs am Spalt. `rechne2` der Probenschleife S275 (Weg C) mit dem Rauschen ξ
 * durch einen Bandpass zweiter Ordnung (Spitze 1, auf Varianz 1 normiert):
 *   art 0 — weiss wie S275 (Fluss · (1 + ε ξ), ξ je Takt bei 48 kHz),
 *   art 1 — Bandpass mit fester Mitte `mitteHz`, Guete `q`,
 *   art 2 — Bandpass mit Mitte St · U / h (U = u / (b · h) Strahlgeschwindigkeit, h Oeffnung; beides ueber 10 ms
 *           geglaettet, solange die Lippe offen ist).
 * Dazu die AT1-Werte je Staerke (AT1-1 a). Schreibt Toene wie `at1_modell` und je Ton U/h (Mittel, offen) nach
 * `strahl.tsv`.
 *
 *   at2_modell <blech_ic.txt> <zielordner> <threads>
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

struct Rauschen
{
    int art = 0;
    double eps = 0.0, mitteHz = 1000.0, q = 1.0, strouhal = 0.0;
};

/// Bandpass (RBJ, Spitze 0 dB) als Direktform I; `setze` je Takt erlaubt eine wandernde Mitte.
struct Bandpass
{
    double b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0, norm = 1;
    void setze(double f, double q, double fs)
    {
        f = std::clamp(f, 20.0, 0.45 * fs);
        const double w = 2.0 * std::numbers::pi * f / fs, al = std::sin(w) / (2.0 * q), a0 = 1.0 + al;
        b0 = al / a0;
        b2 = -al / a0;
        a1 = -2.0 * std::cos(w) / a0;
        a2 = (1.0 - al) / a0;
        // aequivalente Rauschbandbreite eines Resonators zweiter Ordnung: π/2 · f/q
        norm = std::sqrt(fs / (2.0 * 0.5 * std::numbers::pi * f / q));
    }
    double schritt(double x)
    {
        const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y * norm;
    }
};

struct Lauf3
{
    std::vector<double> aus;
    double uhMittel = 0.0;  ///< Mittel von U/h (1/s) ueber die offenen Takte der letzten 2 s
    double uMittel = 0.0;   ///< Mittel der Strahlgeschwindigkeit U (m/s), ebenso
};

Lauf3 rechne3(const BlechSpiel& s, const Satz& satz, int note, double lippe, double zusatz, double druckPa, double anfang, double dauerS,
              const Schalter& o, const Rauschen& rs)
{
    Lauf3 r;
    const int rate = satz.rate;
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    r.aus.assign(static_cast<std::size_t>(frames), 0.0);
    const double fs = rate, dt = 1.0 / fs;
    const Luft luft;
    Schleife2 schleife(satz.glied, satz.zu, satz.zusatzGanzM > 0.0 ? &satz.ganz : nullptr,
                       satz.zusatzGanzM > 0.0 ? zusatz / satz.zusatzGanzM : 0.0, s.bohrung.zylinderLaengeM + zusatz,
                       betaWirksam(s, zusatz) * o.betaFaktor, s.schmetternEckHz, rate, Stoss::HuelleBlampSteil, luft, 8);
    const double fL = zieltonHz(s, note) * lippe;
    const double wL = 2.0 * std::numbers::pi * fL;
    const double h0 = ruhespalt(s, fL) * o.spaltFaktor;
    const double guete = o.guete > 0.0 ? o.guete : s.lippeGuete;
    const double mu = s.lippeMasseJeFlaeche * o.masseFaktor;
    double y = anfang * h0, v = 0.0;
    std::mt19937_64 zufall(o.saat);
    std::normal_distribution<double> normal(0.0, 1.0);
    const double tau = 1.0 / (2.0 * std::numbers::pi * std::max(1e-3, o.streuEckHz));
    const double ouA = dt / tau, ouB = std::sqrt(2.0 * dt / tau);
    double xP = o.druckStreu > 0.0 ? normal(zufall) : 0.0, xL = o.lippeStreu > 0.0 ? normal(zufall) : 0.0;
    Bandpass bp;
    if (rs.art == 1) bp.setze(rs.mitteHz, rs.q, fs);
    const double glatt = 1.0 - std::exp(-dt / 0.01);
    double uh = 0.0, summeUh = 0.0, nUh = 0.0, uGl = 0.0, summeU = 0.0;
    double wLjetzt = wL, h0jetzt = h0;
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        if (o.druckStreu > 0.0) xP += -xP * ouA + ouB * normal(zufall);
        if (o.lippeStreu > 0.0)
        {
            xL += -xL * ouA + ouB * normal(zufall);
            const double f = fL * (1.0 + o.lippeStreu * xL);
            wLjetzt = 2.0 * std::numbers::pi * f;
            h0jetzt = ruhespalt(s, f) * o.spaltFaktor;
        }
        const double druck = druckPa * o.druckFaktor * env * (1.0 + o.druckStreu * xP);
        const double vorherRohr = schleife.vorher();
        const double d = schleife.durchgriff();
        const double h = std::max(0.0, h0jetzt + y);
        double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        if (rs.eps > 0.0)
        {
            double xi = normal(zufall);
            if (rs.art == 0) xi *= std::sqrt(rate / 48000.0);
            else
            {
                if (rs.art == 2) bp.setze(rs.strouhal * uh, rs.q, fs);
                if (rs.art == 3) bp.setze(rs.strouhal * uGl, rs.q, fs);  // Mitte = K · U (feste Laenge)
                xi = bp.schritt(xi);
            }
            kA *= std::max(0.0, 1.0 + rs.eps * xi);
        }
        const double x = druck - vorherRohr;
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        if (h > 1e-7 && u > 0.0)
        {
            const double strahlU = u / (s.lippeBreiteM * h);
            const double jetzt = strahlU / h;
            uh += glatt * (jetzt - uh);
            uGl += glatt * (strahlU - uGl);
            if (n >= frames - 2 * rate)
            {
                summeUh += jetzt;
                summeU += strahlU;
                nUh += 1.0;
            }
        }
        const double dp = x - d * u;
        v += dt * (dp / mu - wLjetzt / guete * v - wLjetzt * wLjetzt * y);
        y += dt * v;
        r.aus[static_cast<std::size_t>(n)] = schleife.nachher(u);
    }
    r.uhMittel = nUh > 0.0 ? summeUh / nUh : 0.0;
    r.uMittel = nUh > 0.0 ? summeU / nUh : 0.0;
    return r;
}

struct Fall
{
    std::string name;
    Rauschen r;
};

/// AT1-1 a: Werte je Staerke (pp / ff aus der Anpassung, mf gemittelt)
Schalter at1(const std::string& inst, double e)
{
    Schalter o;
    const bool trp = inst == "trumpet";
    const double l0 = trp ? 0.0020 : 0.0035, l1 = trp ? 0.0025 : 0.0025;
    const double p0 = trp ? 0.05 : 0.04, p1 = trp ? 0.03 : 0.02;
    const double e0 = trp ? 1.0 : 1.5, e1 = trp ? 1.0 : 2.0;
    o.lippeStreu = l0 + e * (l1 - l0);
    o.druckStreu = p0 + e * (p1 - p0);
    o.streuEckHz = e0 + e * (e1 - e0);
    return o;
}

std::vector<Fall> faelle()
{
    std::vector<Fall> f;
    char t[64];
    for (const double eps : {0.03, 0.045, 0.06, 0.08})
    {
        std::snprintf(t, sizeof t, "weiss_%.3f", eps);
        f.push_back({t, {0, eps}});
    }
    // Runde 2: der Bandpass ist auf Varianz 1 im Band normiert, ε daher rund 15 dB kleiner als weiss
    for (const double m : {500.0, 1000.0, 2000.0})
        for (const double q : {0.7, 1.4})
            for (const double eps : {0.01, 0.02, 0.04})
            {
                std::snprintf(t, sizeof t, "fest_%.0f_q%.1f_e%.2f", m, q, eps);
                f.push_back({t, {1, eps, m, q}});
            }
    // Mitte = K · U (Hz je m/s): waechst mit der Wurzel des Drucks
    for (const double k : {8.0, 12.0, 18.0, 27.0})
        for (const double q : {0.7, 1.4})
            for (const double eps : {0.01, 0.02, 0.04})
            {
                std::snprintf(t, sizeof t, "stromu_k%.0f_q%.1f_e%.2f", k, q, eps);
                f.push_back({t, {3, eps, 0.0, q, k}});
            }
    return f;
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
        std::size_t fall = 0;
    };
    const auto ff = faelle();
    std::vector<Ton> toene;
    for (std::size_t k = 0; k < ff.size(); ++k)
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
    for (const auto& f : ff) fs::create_directories(ziel / f.name);
    const std::size_t vorlauf = static_cast<std::size_t>(0.3 * rate);
    std::vector<std::size_t> laengen(toene.size(), 0);
    std::vector<double> uh(toene.size(), 0.0), um(toene.size(), 0.0);
    parallelJe(toene.size(), [&](std::size_t i) {
        const Ton& t = toene[i];
        const BlechSpiel& s = spiel.at(t.instrument);
        const Stelle st = stelle(s, t.note, t.e);
        Schalter o = at1(t.instrument, t.e);
        o.saat = static_cast<unsigned>(1 + i);
        const Lauf3 l = rechne3(s, satz.at(t.instrument), t.note, st.lippe, st.zusatz, st.druck, st.anfang, 4.0, o, ff[t.fall].r);
        std::vector<float> aus(vorlauf, 0.0f);
        for (const double v : l.aus) aus.push_back(static_cast<float>(v));
        char name[96];
        std::snprintf(name, sizeof name, "%s_%s_%d.f32", t.instrument.c_str(), t.staerke.c_str(), t.note);
        std::ofstream f(ziel / ff[t.fall].name / name, std::ios::binary);
        f.write(reinterpret_cast<const char*>(aus.data()), static_cast<std::streamsize>(aus.size() * sizeof(float)));
        laengen[i] = aus.size();
        uh[i] = l.uhMittel;
        um[i] = l.uMittel;
    });
    std::ofstream strahl(ziel / "strahl.tsv");
    strahl << "fall\tinstrument\tstaerke\tmidi\tu_durch_h\tu\n";
    for (std::size_t k = 0; k < ff.size(); ++k)
    {
        std::ofstream vz(ziel / ff[k].name / "verzeichnis.tsv");
        vz << "datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b\n";
        for (std::size_t i = 0; i < toene.size(); ++i)
            if (toene[i].fall == k)
            {
                vz << toene[i].instrument << "_" << toene[i].staerke << "_" << toene[i].note << ".f32\t" << toene[i].instrument << "\t"
                   << toene[i].staerke << "\t" << toene[i].note << "\t" << rate << "\t1\t" << laengen[i] << "\t"
                   << vorlauf + static_cast<std::size_t>(2.3 * rate) << "\t" << vorlauf + static_cast<std::size_t>(2.93 * rate) << "\n";
                strahl << ff[k].name << "\t" << toene[i].instrument << "\t" << toene[i].staerke << "\t" << toene[i].note << "\t" << uh[i] << "\t" << um[i] << "\n";
            }
    }
    std::printf("fertig: %zu Faelle, %zu Toene\n", ff.size(), toene.size());
    return 0;
}
