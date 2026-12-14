/**
 * Probe (S274): Taste 66 im pp des Alphorns (Kern heute, RT3 e) — haelt bei 1,25 · S eine andere Lippe ueber den Weg der App
 * (Tonbeginn nach LR16 a, 12 s)? Die pp-Lippe (`lipRatioPp`) an Taste 66 von 0,83 bis 0,91 in Schritten von 0,004, je die
 * Tonhoehe je Sekunde am Ausgang; dazu die Taste 61, 64, 68 mit ihrer gestimmten Lippe als Bezug.
 * Aufruf: alphorn_taste66_lippe <blech_ic heute>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

namespace
{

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

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const Werte w0 = gestimmteWerte(argv[1]);
    const Kurve leise = std::get<Kurve>(*w0.finde(std::string(kLippeLeise)));
    double gestimmt = 0.0;
    for (const NotenWert& p : leise.punkte)
        if (p.note == 66) gestimmt = p.wert;
    std::printf("Taste 66: gestimmte pp-Lippe %.4f\n\n", gestimmt);
    std::vector<double> lippen;
    for (double x = 0.830; x <= 0.9101; x += 0.004) lippen.push_back(x);
    std::vector<std::vector<double>> v(lippen.size());
    std::vector<double> druck(lippen.size());
    parallelJe(lippen.size(), [&](std::size_t i) {
        Werte w = w0;
        Kurve k = leise;
        for (NotenWert& p : k.punkte)
            if (p.note == 66) p.wert = lippen[i];
        w.setze(std::string(kLippeLeise), k);
        (void)richteWerte(kernTyp().tafel, w);
        const BlechSpiel s = spielAus(w);
        druck[i] = blasdruck(s, 66, 0.0);
        v[i] = verlauf(s, 66, 0.0);
    });
    for (std::size_t i = 0; i < lippen.size(); ++i)
    {
        int ab = -1;
        for (std::size_t k = 0; k < v[i].size(); ++k)
            if (v[i][k] == 0.0 || std::abs(v[i][k]) > 10.0) { ab = static_cast<int>(k); break; }
        std::printf("- Lippe %.3f (%.0f Pa):", lippen[i], druck[i]);
        for (const double c : v[i]) std::printf(" %+.0f", c);
        std::printf("%s\n", ab < 0 ? "  — haelt ±10 Cent ueber 12 s" : "");
    }
    return 0;
}
