// Probe S305 (HP7 a, Herleitung des halben Pedals): der Daempfer als Kontakt je Saite.
//
// Anders als die Probe von S302 (eine geaenderte Kopie des Kerns, Daempfer am Mittel des Chors) rechnet diese Probe
// selbst, in der Basis der Saiten: je Teilton k und Saite j eine komplexe Amplitude a_kj (Auslenkung = Im a),
// da/dt = A_k·a mit A_k = diag(i·ω_kj − σ_s) − σ_V·J wie im Kern (`ebenenModen` mit γ = 0). Der Hammer wie im Kern
// (Stulov, 32-fach feiner), ohne Laengskraft. Der Daempfer greift nach dem Loslassen an jeder Saite einzeln an, verteilt
// ueber seine Laenge: Auslenkung unter dem Daempfer y_j = Σ_k s_k·Im a_kj mit s_k = Mittel von sin(kπx) ueber die Laenge.
//
// Aufruf:  probe pruefe                      -> Vergleich mit dem Kern (freier Ton), je Taste die groesste Abweichung
//          probe lauf  < zeilen              -> je Zeile ein Lauf, Ausgabe eine Zeile Messwerte (Spalten siehe `kopf`)
// Eine Zeile: taste stufe haltenS dauerS modell H_mm k_N_m r_Ns_m [exp] [uf] [x1 x2] [spur=<datei>]
//   modell: frei | kern (Pol des Kerns, `damper`) | kontakt (einseitig, Abstand H) | mittel (wie S302: am Mittel des Chors)
//   H_mm < 0: der Filz ist um −H vorgespannt (liegt auf); k, r je Saite; exp: Kraft = k·(Eindringen)^exp (m, Vorgabe 1)
//   filz: Kraft = k·(Eindringen)^exp·(1 + r·v), nie unter null (Hunt und Crossley; r in s/m)
//   filzv: dasselbe Gesetz, aber verteilt: der Filz wirkt an acht Punkten ueber seine Laenge je fuer sich (k die Summe)
// Umgebung: S305_CENT=<cent> setzt die Verstimmung des Chors (Gegenprobe), S305_FENSTER=1 gibt Pegel in elf Fenstern aus.
#include "InstrumentModels/hammer/HammerSaite.hpp"
#include "InstrumentModels/hammer/HammerTon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::kern::hammer;
using lumi::kern::Skala;
using lumi::kern::wertAn;
using K = std::complex<double>;
static const double pi = std::numbers::pi;
static const double kLn1000 = 6.907755278982137;

static double hz(int t) { return 440.0 * std::exp2((t - 69) / 12.0); }

struct Werte
{
    double f0, b, sigmaFrueh1, spaetJeFrueh, hoch, cent, hammerKg, q0, p, eps, tauS, stelle, sigmaD, laenge, mu, t0, winkel;
    int chor;
};

static Werte werteAn(const HammerSaite& s, int taste, double f)
{
    const auto log = [&](const lumi::kern::Kurve& k) { return wertAn(k, taste, Skala::Logarithmisch); };
    const auto lin = [&](const lumi::kern::Kurve& k) { return wertAn(k, taste, Skala::Linear); };
    Werte w{};
    w.b = log(s.inharmonizitaet);
    w.f0 = f / std::sqrt(1.0 + w.b);
    const double frueh = log(s.abklingS);
    const double spaet = std::max(frueh, log(s.abklingSpaetS));
    w.sigmaFrueh1 = kLn1000 / frueh;
    w.spaetJeFrueh = frueh / spaet;
    w.hoch = (1.0 / log(s.abklingHoch) - 1.0) / 99.0;
    w.chor = chorAn(s, taste);
    w.cent = lin(s.verstimmungCent);
    if (const char* c = std::getenv("S305_CENT")) w.cent = std::atof(c);
    w.hammerKg = lin(s.hammerMasseG) * 1e-3;
    w.q0 = log(s.hammerSteife);
    w.p = lin(s.hammerExponent);
    w.eps = std::clamp(lin(s.hammerHysterese), 0.0, 0.999);
    w.tauS = log(s.hammerRelaxationUs) * 1e-6;
    w.stelle = lin(s.anschlagStelle);
    w.sigmaD = kLn1000 / log(s.daempferS);
    w.laenge = log(s.saitenLaengeM);
    w.mu = log(s.saitenMasseGm) * 1e-3;
    w.t0 = 4.0 * w.laenge * w.laenge * w.f0 * w.f0 * w.mu;
    w.winkel = lin(s.stegWinkelGrad) * pi / 180.0;
    return w;
}

struct Teilton
{
    int k;
    double omega, sinus, steg, ein;  // ein = b0/ω
    double sd;                       // Mittel von sin(kπx) ueber den Daempfer
    std::array<double, 8> sp{};      // sin(kπx) an acht Punkten des Daempfers
    double sigmaS, sigmaV;
    std::array<double, 3> dOmega;    // ω_kj − ω̄
    double mitte;
    std::array<K, 9> pFein, pGrob, pDaempfer, pKern;
    std::array<K, 3> a{};
};

// exp(A·h), A = i·mitte + diag(i·dOmega − σs) − σV·J, N×N
static std::array<K, 9> propagator(const Teilton& t, int n, double h, double zusatz = 0.0)
{
    std::array<K, 9> b{}, e{}, glied{};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) b[i * 3 + j] = (i == j ? K(-t.sigmaS - zusatz, t.dOmega[i]) : K(0, 0)) - t.sigmaV;
    for (int i = 0; i < n; ++i) e[i * 3 + i] = glied[i * 3 + i] = 1.0;
    for (int ord = 1; ord <= 12; ++ord)
    {
        std::array<K, 9> neu{};
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
            {
                K s = 0;
                for (int l = 0; l < n; ++l) s += glied[i * 3 + l] * b[l * 3 + j];
                neu[i * 3 + j] = s * (h / ord);
            }
        glied = neu;
        for (int i = 0; i < 9; ++i) e[i] += glied[i];
    }
    const K dreh = std::exp(K(0, t.mitte * h));
    for (K& x : e) x *= dreh;
    return e;
}

static inline void wende(const std::array<K, 9>& p, std::array<K, 3>& a, int n)
{
    std::array<K, 3> r{};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) r[i] += p[i * 3 + j] * a[j];
    a = r;
}

struct Lauf
{
    int taste = 55, stufe = -8;
    double haltenS = 1.0, dauerS = 3.0;
    std::string modell = "frei";
    double hMm = 0.0, k = 0.0, r = 0.0, exp = 1.0;
    int uf = 8;
    double x1 = -1, x2 = -1;  // Daempfer als Anteil der Laenge; −1: 0,129 … 0,210 (Stulov: 113–184 von 878 mm)
    std::string spur;
};

struct Ergebnis
{
    std::vector<double> steg;       // Kraft am Steg je Takt, N
    std::vector<float> yMax;        // je Takt die groesste Auslenkung einer Saite unter dem Daempfer, m (nach oben positiv)
    std::vector<float> yBetrag;     // je Takt der groesste Betrag
    std::vector<float> yMittel;     // je Takt der Betrag des Mittels ueber den Chor
    double kontaktEndeS = 0.0, kontaktAnteil = 0.0, kraftSpitze = 0.0, kraftMittel = 0.0;
    double hammerKontaktS = 0.0, hammerKraft = 0.0, auslenkungSpitze = 0.0;
    int teiltoene = 0, chor = 0;
    Werte w{};
};

static Ergebnis rechne(const HammerSaite& s, const Lauf& l, int rate = 48000)
{
    Ergebnis e;
    const Werte w = werteAn(s, l.taste, hz(l.taste));
    e.w = w;
    e.chor = w.chor;
    const int n = w.chor;
    const double fs = rate, dt = 1.0 / fs;
    const int ueber = kHammerUeberabtastung;
    const double dtFein = dt / ueber;
    const double hD = dt / l.uf;
    const double x1 = l.x1 >= 0 ? l.x1 : 113.0 / 878.0, x2 = l.x2 >= 0 ? l.x2 : 184.0 / 878.0;
    const double b0 = 2.0 / (w.laenge * w.mu);
    const double f1 = w.f0 * std::sqrt(1.0 + w.b);
    const std::array<double, 3> cents = n == 1 ? std::array<double, 3>{0, 0, 0}
                                        : n == 2 ? std::array<double, 3>{-w.cent / 2, w.cent / 2, 0}
                                                 : std::array<double, 3>{-w.cent / 2, 0, w.cent / 2};
    std::vector<Teilton> tt;
    for (int k = 1; k <= kHammerTeiltoeneMax; ++k)
    {
        const double fk = k * w.f0 * std::sqrt(1.0 + w.b * k * k);
        if (fk >= kHammerTeiltonGrenze * fs) break;
        Teilton t{};
        t.k = k;
        t.omega = 2 * pi * fk;
        t.sinus = std::sin(k * pi * w.stelle);
        t.steg = k * pi * w.t0 / w.laenge * std::cos(w.winkel);
        t.ein = b0 / t.omega;
        const double kp = k * pi;
        t.sd = (std::cos(kp * x1) - std::cos(kp * x2)) / (kp * (x2 - x1));
        for (int m = 0; m < 8; ++m) t.sp[m] = std::sin(kp * (x1 + (m + 0.5) / 8.0 * (x2 - x1)));
        const double verh = fk / f1;
        const double sigmaFrueh = w.sigmaFrueh1 * std::max(1.0, 1.0 + w.hoch * (verh * verh - 1.0));
        t.sigmaS = sigmaFrueh * w.spaetJeFrueh;
        t.sigmaV = (sigmaFrueh - t.sigmaS) / n;
        double mitte = 0;
        std::array<double, 3> om{};
        for (int j = 0; j < n; ++j) mitte += (om[j] = t.omega * std::exp2(cents[j] / 1200.0));
        mitte /= n;
        t.mitte = mitte;
        for (int j = 0; j < n; ++j) t.dOmega[j] = om[j] - mitte;
        t.pFein = propagator(t, n, dtFein);
        t.pGrob = propagator(t, n, dt);
        t.pDaempfer = propagator(t, n, hD);
        // „kern“: jede Mode klingt wenigstens mit σ_D ab — hier als Zusatz auf jede Saite, so dass die langsamste
        // Mode (σ_s) bei σ_D liegt; die Gleichlage, wenn sie langsamer ist, ebenso (Naeherung des Kerns)
        t.pKern = propagator(t, n, dt, std::max(0.0, w.sigmaD - t.sigmaS));
        tt.push_back(t);
    }
    e.teiltoene = static_cast<int>(tt.size());
    const auto frames = static_cast<std::int64_t>(l.dauerS * fs);
    const auto halten = static_cast<std::int64_t>(l.haltenS * fs);
    e.steg.assign(frames, 0.0);
    e.yMax.assign(frames, 0.0f);
    e.yBetrag.assign(frames, 0.0f);
    e.yMittel.assign(frames, 0.0f);

    const auto ausgabe = [&](std::int64_t i) {
        double aus = 0;
        std::array<double, 3> y{};
        for (const Teilton& t : tt)
            for (int j = 0; j < n; ++j)
            {
                aus += t.steg * t.a[j].imag();
                y[j] += t.sd * t.a[j].imag();
            }
        e.steg[i] = aus;
        double mx = -1e9, ab = 0, mi = 0;
        for (int j = 0; j < n; ++j)
        {
            mx = std::max(mx, y[j]);
            ab = std::max(ab, std::abs(y[j]));
            mi += y[j] / n;
        }
        e.yMittel[i] = static_cast<float>(std::abs(mi));
        e.yMax[i] = static_cast<float>(mx);
        e.yBetrag[i] = static_cast<float>(ab);
        if (i < static_cast<std::int64_t>(0.03 * fs))
            for (int st = 1; st <= 9; ++st)
                for (int j = 0; j < n; ++j)
                {
                    double yy = 0;
                    for (const Teilton& t : tt) yy += std::sin(t.k * pi * st / 10.0) * t.a[j].imag();
                    e.auslenkungSpitze = std::max(e.auslenkungSpitze, std::abs(yy));
                }
    };

    // --- Hammer (wie der Kern) ---
    const double tempo = hammerTempo(l.stufe);
    double hammerY = 0, hammerV = tempo, gedaechtnis = 0;
    const double f0H = w.q0 / (1.0 - w.eps);
    const double kernH = w.tauS > 0 ? std::exp(-dtFein / w.tauS) : 0.0;
    const auto kontaktMax = std::min<std::int64_t>(frames, std::llround(0.03 * fs));
    const auto freiNoetig = std::max<std::int64_t>(1, std::llround(0.001 * fs * ueber));
    std::int64_t frei = 0, i = 0;
    bool beruehrt = false;
    double erster = 0;
    for (; i < kontaktMax; ++i)
    {
        ausgabe(i);
        for (int u = 0; u < ueber; ++u)
        {
            double saiteY = 0;
            for (const Teilton& t : tt)
            {
                double sum = 0;
                for (int j = 0; j < n; ++j) sum += t.a[j].imag();
                saiteY += t.sinus * sum / n;
            }
            const double druck = (hammerY - saiteY) * 1000.0;
            const double phi = druck > 0 ? std::pow(druck, w.p) : 0.0;
            gedaechtnis = gedaechtnis * kernH + phi * w.tauS * (1.0 - kernH);
            const double kraft = std::max(0.0, f0H * (phi - (w.tauS > 0 ? w.eps * gedaechtnis / w.tauS : 0.0)));
            for (Teilton& t : tt)
            {
                const double stoss = t.ein * t.sinus * kraft / n * dtFein;
                for (int j = 0; j < n; ++j) t.a[j] += stoss;
                wende(t.pFein, t.a, n);
            }
            hammerV -= kraft / w.hammerKg * dtFein;
            hammerY += hammerV * dtFein;
            if (kraft > 0)
            {
                const double tz = (static_cast<double>(i) * ueber + u) * dtFein;
                if (!beruehrt) erster = tz;
                e.hammerKontaktS = tz - erster;
                e.hammerKraft = std::max(e.hammerKraft, kraft);
                beruehrt = true;
                frei = 0;
            }
            else if (beruehrt && hammerV < 0)
                ++frei;
        }
        if (beruehrt && frei >= freiNoetig)
        {
            ++i;
            break;
        }
    }
    // --- frei bis zum Loslassen ---
    const bool mitDaempfer = l.modell != "frei";
    for (; i < frames && (!mitDaempfer || i < halten); ++i)
    {
        ausgabe(i);
        for (Teilton& t : tt) wende(t.pGrob, t.a, n);
    }
    if (l.modell == "kern")
    {
        for (; i < frames; ++i)
        {
            ausgabe(i);
            for (Teilton& t : tt) wende(t.pKern, t.a, n);
        }
        return e;
    }
    // --- der Daempfer als Kontakt ---
    const double H = l.hMm * 1e-3;
    const bool mittel = l.modell == "mittel";
    const bool filz = l.modell == "filz";
    const bool verteilt = l.modell == "filzv";
    std::array<std::array<double, 3>, 8> vorP{};
    std::array<double, 3> vor{};
    bool vorGueltig = false;
    std::int64_t schritte = 0, inKontakt = 0;
    double kraftSumme = 0;
    for (; i < frames; ++i)
    {
        ausgabe(i);
        for (int u = 0; u < l.uf; ++u)
        {
            if (verteilt)
            {
                bool einer = false;
                std::array<std::array<double, 3>, 8> fp{};
                for (int m = 0; m < 8; ++m)
                    for (int j = 0; j < n; ++j)
                    {
                        double yy = 0;
                        for (const Teilton& t : tt) yy += t.sp[m] * t.a[j].imag();
                        const double ein = yy - H;
                        const double v = vorGueltig ? (yy - vorP[m][j]) / hD : 0.0;
                        vorP[m][j] = yy;
                        if (ein > 0)
                        {
                            const double f = std::max(0.0, l.k * std::pow(ein, l.exp) * (1.0 + l.r * v) / 8.0);
                            fp[m][j] = f;
                            einer = einer || f > 0;
                            kraftSumme += f;
                            e.kraftSpitze = std::max(e.kraftSpitze, f);
                        }
                    }
                vorGueltig = true;
                ++schritte;
                if (einer)
                {
                    ++inKontakt;
                    e.kontaktEndeS = (static_cast<double>(i) + static_cast<double>(u) / l.uf) * dt;
                }
                for (Teilton& t : tt)
                {
                    if (einer)
                        for (int j = 0; j < n; ++j)
                        {
                            double s = 0;
                            for (int m = 0; m < 8; ++m) s += t.sp[m] * fp[m][j];
                            t.a[j] -= t.ein * s * hD;
                        }
                    wende(t.pDaempfer, t.a, n);
                }
                continue;
            }
            std::array<double, 3> y{};
            for (const Teilton& t : tt)
                for (int j = 0; j < n; ++j) y[j] += t.sd * t.a[j].imag();
            if (mittel)
            {
                double m = 0;
                for (int j = 0; j < n; ++j) m += y[j];
                for (int j = 0; j < n; ++j) y[j] = m / n;
            }
            std::array<double, 3> f{};
            bool einer = false;
            for (int j = 0; j < n; ++j)
            {
                const double ein = y[j] - H;
                const double v = vorGueltig ? (y[j] - vor[j]) / hD : 0.0;
                if (ein > 0)
                {
                    const double feder = l.exp == 1.0 ? l.k * ein : l.k * std::pow(ein, l.exp);
                    f[j] = std::max(0.0, filz ? feder * (1.0 + l.r * v) : feder + l.r * v);
                    einer = einer || f[j] > 0;
                    e.kraftSpitze = std::max(e.kraftSpitze, f[j]);
                    kraftSumme += f[j];
                }
                vor[j] = y[j];
            }
            vorGueltig = true;
            ++schritte;
            if (einer)
            {
                ++inKontakt;
                e.kontaktEndeS = (static_cast<double>(i) + static_cast<double>(u) / l.uf) * dt;
            }
            for (Teilton& t : tt)
            {
                if (einer)
                    for (int j = 0; j < n; ++j) t.a[j] -= t.ein * t.sd * f[j] * hD;
                wende(t.pDaempfer, t.a, n);
            }
        }
    }
    e.kontaktAnteil = schritte > 0 ? static_cast<double>(inKontakt) / schritte : 0.0;
    e.kraftMittel = schritte > 0 ? kraftSumme / schritte : 0.0;
    return e;
}

static double rmsDb(const std::vector<double>& x, double von, double bis, int rate = 48000)
{
    double s = 0;
    const auto a = static_cast<std::size_t>(von * rate), b = std::min(x.size(), static_cast<std::size_t>(bis * rate));
    if (b <= a) return -999;
    // ohne den Gleichanteil: ein aufliegender Filz drueckt die Saite um einen festen Betrag weg, das klingt nicht
    double m = 0;
    for (auto i = a; i < b; ++i) m += x[i];
    m /= double(b - a);
    for (auto i = a; i < b; ++i) s += (x[i] - m) * (x[i] - m);
    return 10 * std::log10(s / double(b - a) + 1e-30);
}
template <class V>
static double spitze(const V& x, double von, double bis, int rate = 48000)
{
    double m = 0;
    const auto a = static_cast<std::size_t>(von * rate), b = std::min(x.size(), static_cast<std::size_t>(bis * rate));
    for (auto i = a; i < b; ++i) m = std::max(m, static_cast<double>(x[i]));
    return m;
}
// Pegel eines Teiltons (Hann) in dB
static double teiltonDb(const std::vector<double>& x, double f, double von, double bis, int rate = 48000)
{
    double re = 0, im = 0, ws = 0;
    const auto a = static_cast<std::size_t>(von * rate), b = std::min(x.size(), static_cast<std::size_t>(bis * rate));
    for (auto i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * pi * double(i - a) / double(b - a));
        re += w * x[i] * std::cos(2 * pi * f * double(i) / rate);
        im += w * x[i] * std::sin(2 * pi * f * double(i) / rate);
        ws += w;
    }
    return 10 * std::log10((re * re + im * im) / (ws * ws) * 4 + 1e-30);
}

int main(int argc, char** argv)
{
    const std::string was = argc > 1 ? argv[1] : "lauf";
    const HammerSaite& s = hammerSaiteVorgabe();
    if (was == "pruefe")
    {
        // der freie Ton gegen den Kern: gleiche Kontaktzeit und Kraft; die Kraft am Steg bis auf die Laengskraft
        std::printf("| Taste | Stufe | Chor | Kontakt ms Kern / Probe | Kraft N Kern / Probe | Auslenkung mm Kern / Probe | Pegel 0-0,1 s dB Probe-Kern | 0,5-1 s | 2-3 s |\n|---|---|---|---|---|---|---|---|---|\n");
        for (int t : {28, 40, 55, 60, 72, 84})
            for (int st : {-20, -8, 0})
            {
                HammerAnschlag a;
                a.taste = t;
                a.hz = hz(t);
                a.stufe = st;
                a.halten = 48000 * 10;
                a.gedaempft = false;
                std::vector<float> x;
                HammerMessung m;
                rechneHammerTon(s, a, x, 48000 * 3, &m);
                Lauf l;
                l.taste = t;
                l.stufe = st;
                l.dauerS = 3.0;
                const Ergebnis e = rechne(s, l);
                std::vector<double> xk(x.size());
                for (std::size_t i = 0; i < x.size(); ++i) xk[i] = x[i] * kHammerKraftBezug;
                const auto d = [&](double v, double b) { return rmsDb(e.steg, v, b) - rmsDb(xk, v, b); };
                std::printf("| %d | %d | %d | %.3f / %.3f | %.2f / %.2f | %.4f / %.4f | %.3f | %.3f | %.3f |\n", t, st, e.chor, m.kontaktS * 1e3,
                            e.hammerKontaktS * 1e3, m.kraftSpitzeN, e.hammerKraft, m.auslenkungSpitzeM * 1e3, e.auslenkungSpitze * 1e3, d(0, 0.1), d(0.5, 1), d(2, 3));
            }
        return 0;
    }
    std::printf("taste stufe halten dauer modell H_mm k r exp uf | chor teiltoene tempo f1 L_m mu_g_m T_N | yVor_mm yVorAuf_mm y0_mm | "
                "dB1.05 dB1.2 dB1.5 dB2 dB3 (gegen 0,8-1,0 vor dem Loslassen, Zeiten ab Loslassen +0,05-0,1 / +0,2-0,3 / +0,4-0,6 / +0,9-1,0 / +1,9-2,0) | "
                "kontaktEnde_s kontaktAnteil kraftSpitze_N kraftMittel_N | T8 dB gegen vorher\n");
    std::string zeile;
    while (std::getline(std::cin, zeile))
    {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream in(zeile);
        Lauf l;
        in >> l.taste >> l.stufe >> l.haltenS >> l.dauerS >> l.modell >> l.hMm >> l.k >> l.r;
        std::string rest;
        int stelle = 0;
        while (in >> rest)
        {
            if (rest.rfind("spur=", 0) == 0)
                l.spur = rest.substr(5);
            else if (stelle == 0)
                l.exp = std::stod(rest), ++stelle;
            else if (stelle == 1)
                l.uf = std::stoi(rest), ++stelle;
            else if (stelle == 2)
                l.x1 = std::stod(rest), ++stelle;
            else if (stelle == 3)
                l.x2 = std::stod(rest), ++stelle;
        }
        const Ergebnis e = rechne(s, l);
        const double h = l.haltenS;
        const double bezug = rmsDb(e.steg, h - 0.2, h);
        const auto d = [&](double v, double b) { return rmsDb(e.steg, h + v, h + b) - bezug; };
        const double f8 = 8 * e.w.f0 * std::sqrt(1.0 + e.w.b * 64);
        std::printf("%d %d %.3g %.3g %s %.5g %.4g %.4g %.3g %d | %d %d %.3f %.2f %.4f %.3f %.1f | %.5f %.5f %.5f | %.2f %.2f %.2f %.2f %.2f | %.3f %.4f %.4g %.4g | %.2f\n",
                    l.taste, l.stufe, l.haltenS, l.dauerS, l.modell.c_str(), l.hMm, l.k, l.r, l.exp, l.uf, e.chor, e.teiltoene, hammerTempo(l.stufe),
                    hz(l.taste), e.w.laenge, e.w.mu * 1e3, e.w.t0, spitze(e.yBetrag, h - 0.05, h) * 1e3, spitze(e.yMax, h - 0.05, h) * 1e3,
                    spitze(e.yBetrag, 0.0, 0.05) * 1e3, d(0.05, 0.1), d(0.2, 0.3), d(0.4, 0.6), d(0.9, 1.0), d(1.9, 2.0), e.kontaktEndeS, e.kontaktAnteil,
                    e.kraftSpitze, e.kraftMittel, teiltonDb(e.steg, f8, h + 0.8, h + 1.0) - teiltonDb(e.steg, f8, h - 0.2, h));
        std::fflush(stdout);
        if (std::getenv("S305_FENSTER"))
        {
            std::printf("  yMittel_mm %.5f | Fenster ab Loslassen (Mitte s: dB):", spitze(e.yMittel, h - 0.05, h) * 1e3);
            for (double m : {0.025, 0.075, 0.125, 0.175, 0.25, 0.35, 0.5, 0.7, 0.9, 1.2, 1.6, 2.0, 2.5})
                if (h + m + 0.05 <= l.dauerS) std::printf(" %.3g:%.2f", m, d(m - (m < 0.2 ? 0.025 : 0.05), m + (m < 0.2 ? 0.025 : 0.05)));
            std::printf("\n");
        }
        if (const char* fein = std::getenv("S305_FEIN"))
        {
            // Pegel in Fenstern von 40 ms, alle 20 ms, ab dem Loslassen (fuer die Regression der Abklingzeiten)
            (void)fein;
            std::printf("  fein:");
            for (double m = 0.0; h + m + 0.04 <= l.dauerS; m += 0.02) std::printf(" %.2f", d(m, m + 0.04));
            std::printf("\n");
        }
        if (!l.spur.empty())
        {
            // Huelle je 5 ms: Spitze der Kraft am Steg (N) und der Auslenkung unter dem Daempfer (mm)
            if (FILE* f = std::fopen(l.spur.c_str(), "w"))
            {
                std::fprintf(f, "t_s\tsteg_spitze_N\ty_auf_mm\ty_betrag_mm\n");
                const int fen = 240;
                for (std::size_t i = 0; i + fen <= e.steg.size(); i += fen)
                {
                    double a = 0, b = -1e9, c = 0;
                    for (int j = 0; j < fen; ++j)
                    {
                        a = std::max(a, std::abs(e.steg[i + j]));
                        b = std::max(b, double(e.yMax[i + j]));
                        c = std::max(c, double(e.yBetrag[i + j]));
                    }
                    std::fprintf(f, "%.4f\t%.6g\t%.6g\t%.6g\n", double(i) / 48000.0, a, b * 1e3, c * 1e3);
                }
                std::fclose(f);
            }
        }
    }
    return 0;
}
