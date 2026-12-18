/**
 * Probe 34m-10g (S286), Teil 2: die Lippe nach Adachi & Sato 1995 (ATR TR-H-177, = JASA 99, 1996; Gl. 1–8, Tab. I) an der
 * Bohrung des Kerns — kann ein Modell mit Schwenken (x) und Strecken (y) unter die Resonanz spielen, und wie weit reicht
 * das Lippen um den normalen Ton?
 *
 * Lippe (Spitze ξ = (x, y), Gelenk (0, y_G), Ruhelage (x_R, y_R); obere Lippe, die untere symmetrisch):
 *   ½ m ξ'' = −½ √(mk)/Q ξ' − ½ k (ξ − ξ_R) + b (p0 − p) (ξ − ξ_G)^⊥ + b d p_lip e_y   [ξ_y < 0: −3 k ξ_y e_y, Q = 0,5]
 *   m = 1,5 / ((2π)² f_lip), k = 1,5 f_lip; S_lip = max(2 b y, 0); U_lip = b [x y' − (y − y_G) x']
 * Fluss (Gl. 7 + 8): p0 − p = ½ρ (U/S)² + ρ d / S · dU/dt − ρ U² (1/(S_cup S) − 1/S_cup²); p_lip = p − ρ U² (1/(S_cup S) − 1/S_cup²)
 * Rohr: p = vorher + D · (U + U_lip) (wie der Kern).
 *
 * Je Lippenfrequenz ein Lauf von Anfang an (statisch): Ton, Cent zur naechsten Spitze, Pegel, Anteil geschlossen.
 * Aufruf: lippe_zweid <blech_ic.txt> <instrument> <zusatz m> <von Hz> <bis Hz> <schritt cent> <p0 Pa> [schalter=wert …]
 *   schalter: yr=<mm> xr=<mm> b=<mm> d=<mm> yg=<mm> q=<Q> scup=<cm²> dauer=<s> traege=0|1 masse=<faktor auf m und k>
 *             rampe=<s> (statt statisch: eine Rampe von–bis in so vielen Sekunden, Fenster je Schritt)
 */
#include "2026-12-18_S286_lippe_gemein.hpp"

using namespace lippe;

struct Zweid
{
    double b = 7e-3, d = 2e-3, yg = 4e-3, xr = 1e-3, yr = 0.5e-3, q = 3.0, qZu = 0.5, scup = 2.3e-4, masse = 1.0;
    bool traege = true;
};

struct Lauf2
{
    Lauf l;
    std::vector<double> x, s, u, ulip;
};

static Lauf2 rechne2(const BlechSpiel& sp, double zusatz, const std::function<double(double)>& lippeHz, double p0, double dauerS, int rate,
                     const Zweid& z)
{
    Lauf2 r;
    r.l.rate = rate;
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    const auto N = static_cast<std::size_t>(frames);
    r.l.aus.assign(N, 0.0);
    r.l.kessel.assign(N, 0.0);
    r.l.y.assign(N, 0.0);
    r.x.assign(N, 0.0);
    r.s.assign(N, 0.0);
    r.u.assign(N, 0.0);
    r.ulip.assign(N, 0.0);
    const double dt = 1.0 / rate;
    const Luft luft;
    const double rho = luft.dichte;
    const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(sp, rate);
    const bool modal = sp.resonator == Resonator::Modal;
    std::unique_ptr<Wellenschleife> schleife;
    std::unique_ptr<ModalKern> kern;
    std::unique_ptr<Rohrausgang> ausgang;
    if (modal)
    {
        kern = std::make_unique<ModalKern>(vb->impedanz);
        ausgang = std::make_unique<Rohrausgang>(vb->ausgang);
    }
    else
    {
        schleife = std::make_unique<Wellenschleife>(vb->glied, vb->zu[0], sp.bohrung.zylinderLaengeM + zusatz, rate, luft);
        if (vb->zusatzGanzM > 0.0) schleife->setzeZweitSatz(vb->ganz[0]);
        schleife->setzeZylinderLaenge(sp.bohrung.zylinderLaengeM + zusatz);
        if (vb->zusatzGanzM > 0.0) schleife->setzeMischung(std::clamp(zusatz / vb->zusatzGanzM, 0.0, 1.0));
        schleife->setzeNichtlinear(betaWirksam(sp, zusatz), sp.schmetternEckHz);
    }
    double x = z.xr, y = z.yr, vx = 0.0, vy = 0.0, uVor = 0.0;
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double fL = lippeHz(t);
        const double m = z.masse * 1.5 / (4.0 * std::numbers::pi * std::numbers::pi * fL);
        const double k = z.masse * 1.5 * fL;
        const double druck = p0 * std::min(1.0, t / 0.005);
        const double vorher = modal ? kern->vorher() : schleife->vorher();
        const double D = modal ? kern->durchgriff() : schleife->durchgriff();
        const double S = std::max(2.0 * z.b * y, 0.0);
        const double uLip = z.b * (x * vy - (y - z.yg) * vx);
        double U = 0.0;
        double rueck = 0.0;  // ρ (1/(S_cup S) − 1/S_cup²)
        if (S > 1e-9)
        {
            rueck = rho * (1.0 / (z.scup * S) - 1.0 / (z.scup * z.scup));
            const double a = 0.5 * rho / (S * S) - rueck;
            const double b1 = z.traege ? rho * z.d / (S * dt) : 0.0;
            const double B = D + b1;
            const double R = druck - vorher - D * uLip + b1 * uVor;
            U = R >= 0.0 ? (-B + std::sqrt(B * B + 4.0 * a * R)) / (2.0 * a) : -(-B + std::sqrt(B * B - 4.0 * a * R)) / (2.0 * a);
        }
        uVor = U;
        const double p = vorher + D * (U + uLip);
        const double pLip = p - rueck * U * U;
        const bool zu = y < 0.0;
        const double daempf = 0.5 * std::sqrt(m * k) / (zu ? z.qZu : z.q);
        double fx = z.b * (druck - p) * (z.yg - y) - 0.5 * k * (x - z.xr) - daempf * vx;
        double fy = z.b * (druck - p) * x + z.b * z.d * pLip - 0.5 * k * (y - z.yr) - daempf * vy;
        if (zu) fy -= 3.0 * k * y;
        vx += dt * fx / (0.5 * m);
        vy += dt * fy / (0.5 * m);
        x += dt * vx;
        y += dt * vy;
        double abgestrahlt = 0.0;
        if (modal)
        {
            kern->nachher(U + uLip);
            abgestrahlt = ausgang->schritt(U + uLip);
        }
        else
            abgestrahlt = schleife->nachher(U + uLip);
        const auto i = static_cast<std::size_t>(n);
        r.l.aus[i] = abgestrahlt;
        r.l.kessel[i] = p;
        r.l.y[i] = y;
        r.x[i] = x;
        r.s[i] = S;
        r.u[i] = U;
        r.ulip[i] = uLip;
    }
    return r;
}

/// Die Phase der Grundschwingung von `a` gegen die von `ref` bei `hz` im Fenster (Grad, positiv = `a` eilt vor).
static double phase(const std::vector<double>& a, const std::vector<double>& ref, std::size_t von, std::size_t bis, double hz, int rate)
{
    std::complex<double> ca = 0.0, cr = 0.0;
    double ma = 0.0, mr = 0.0;
    for (std::size_t i = von; i < bis; ++i)
    {
        ma += a[i];
        mr += ref[i];
    }
    ma /= static_cast<double>(bis - von);
    mr /= static_cast<double>(bis - von);
    for (std::size_t i = von; i < bis; ++i)
    {
        const std::complex<double> e = std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate);
        ca += (a[i] - ma) * e;
        cr += (ref[i] - mr) * e;
    }
    return std::arg(ca / cr) * 180.0 / std::numbers::pi;
}

int main(int argc, char** argv)
{
    if (argc < 8) return 2;
    setzePoolHoechstens(6);
    const std::string name = argv[2];
    const double zusatz = std::atof(argv[3]), von = std::atof(argv[4]), bis = std::atof(argv[5]), schritt = std::atof(argv[6]),
                 p0 = std::atof(argv[7]);
    Zweid z;
    double dauer = 3.0, rampe = 0.0;
    for (int i = 8; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto g = a.find('=');
        if (g == std::string::npos) continue;
        const std::string k = a.substr(0, g);
        const double x = std::atof(a.substr(g + 1).c_str());
        if (k == "yr") z.yr = x * 1e-3;
        if (k == "xr") z.xr = x * 1e-3;
        if (k == "b") z.b = x * 1e-3;
        if (k == "d") z.d = x * 1e-3;
        if (k == "yg") z.yg = x * 1e-3;
        if (k == "q") z.q = x;
        if (k == "scup") z.scup = x * 1e-4;
        if (k == "dauer") dauer = x;
        if (k == "traege") z.traege = x != 0.0;
        if (k == "masse") z.masse = x;
        if (k == "rampe") rampe = x;
    }
    const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
    const lumi::messung::AdmittanzRaster raster = rasterImKern(s, zusatz, 3000.0);
    const std::vector<lumi::messung::ImpedanzSpitze> spitzen = lumi::messung::spitzenAus(raster);
    std::printf("# %s Zusatz %.4f m, p0 %.0f Pa; Lippe b %.1f d %.1f y_G %.1f x_R %.2f y_R %.2f mm, Q %.1f, S_cup %.2f cm², Traegheit %d, Masse x%.2f\n",
                name.c_str(), zusatz, p0, z.b * 1e3, z.d * 1e3, z.yg * 1e3, z.xr * 1e3, z.yr * 1e3, z.q, z.scup * 1e4, z.traege ? 1 : 0, z.masse);
    std::printf("# Spitzen (Hz / MOhm):");
    for (const auto& sp : spitzen)
        if (sp.hz < 1.6 * bis) std::printf(" %.1f / %.1f", sp.hz, sp.betrag * 1e-6);
    std::printf("\n");
    std::vector<double> lippen;
    for (double f = von; f <= bis * 1.0001; f *= std::exp2(schritt / 1200.0)) lippen.push_back(f);
    struct Zeile
    {
        Fenster f;
        double zu = 0.0, yMax = 0.0, yMin = 0.0, xMit = 0.0, phU = 0.0, phS = 0.0, phX = 0.0, uMit = 0.0;
    };
    std::vector<Zeile> zeilen(lippen.size());
    const auto werte = [&](const Lauf2& r, double a, double b, double mitteHz) {
        Zeile q;
        q.f = miss(r.l, a, b, mitteHz);
        const auto ia = static_cast<std::size_t>(a * r.l.rate), ib = std::min(r.l.y.size(), static_cast<std::size_t>(b * r.l.rate));
        std::size_t zu = 0;
        q.yMax = -1e9;
        q.yMin = 1e9;
        for (std::size_t i = ia; i < ib; ++i)
        {
            if (r.l.y[i] <= 0.0) ++zu;
            q.yMax = std::max(q.yMax, r.l.y[i]);
            q.yMin = std::min(q.yMin, r.l.y[i]);
            q.xMit += r.x[i];
            q.uMit += r.u[i];
        }
        q.zu = static_cast<double>(zu) / static_cast<double>(ib - ia);
        q.xMit /= static_cast<double>(ib - ia);
        q.uMit /= static_cast<double>(ib - ia);
        if (q.f.ton)
        {
            std::vector<double> ug(r.u.size());
            for (std::size_t i = 0; i < ug.size(); ++i) ug[i] = r.u[i] + r.ulip[i];
            q.phU = phase(ug, r.l.kessel, ia, ib, q.f.hz, r.l.rate);
            q.phS = phase(r.s, r.l.kessel, ia, ib, q.f.hz, r.l.rate);
            q.phX = phase(r.x, r.l.kessel, ia, ib, q.f.hz, r.l.rate);
        }
        return q;
    };
    if (rampe > 0.0)
    {
        const double oktaven = std::log2(bis / von);
        const Lauf2 r = rechne2(s, zusatz, [&](double t) { return von * std::exp2(oktaven * std::clamp((t - 1.0) / rampe, 0.0, 1.0)); }, p0,
                                1.0 + rampe, 48000, z);
        for (std::size_t i = 0; i < lippen.size(); ++i)
        {
            const double tm = 1.0 + std::log2(lippen[i] / von) / oktaven * rampe;
            zeilen[i] = werte(r, std::max(0.0, tm - 0.1), std::min(1.0 + rampe, tm + 0.1), lippen[i]);
        }
    }
    else
        parallelJe(lippen.size(), [&](std::size_t i) {
            const double f = lippen[i];
            const Lauf2 r = rechne2(s, zusatz, [f](double) { return f; }, p0, dauer, 48000, z);
            zeilen[i] = werte(r, dauer - 0.6, dauer, f);
        });
    std::printf("f_lip Hz | Ton Hz | Cent zur naechsten Spitze (Nr) | Kessel dB | aus dB | zu %% | y min / max mm | x mittel mm | U mittel l/s | Phase U−p, S−p, x−p Grad\n");
    for (std::size_t i = 0; i < lippen.size(); ++i)
    {
        const Zeile& q = zeilen[i];
        if (!q.f.ton || q.f.kesselDb < 20.0)
        {
            std::printf("%7.1f | kein Ton (Kessel %.1f dB), y %.3f … %.3f mm, x %.3f mm\n", lippen[i], q.f.kesselDb, q.yMin * 1e3, q.yMax * 1e3,
                        q.xMit * 1e3);
            continue;
        }
        std::size_t nr = 0;
        for (std::size_t k = 1; k < spitzen.size(); ++k)
            if (std::abs(cent(q.f.hz, spitzen[k].hz)) < std::abs(cent(q.f.hz, spitzen[nr].hz))) nr = k;
        std::printf("%7.1f | %7.2f | %+7.1f (%zu) | %5.1f | %6.1f | %3.0f | %+.3f / %.3f | %.3f | %.3f | %+6.1f %+6.1f %+6.1f%s\n", lippen[i], q.f.hz,
                    cent(q.f.hz, spitzen[nr].hz), nr + 1, q.f.kesselDb, q.f.db, 100.0 * q.zu, q.yMin * 1e3, q.yMax * 1e3, q.xMit * 1e3, q.uMit * 1e3,
                    q.phU, q.phS, q.phX, q.f.streuCent > 8.0 ? " ~" : "");
    }
    return 0;
}
