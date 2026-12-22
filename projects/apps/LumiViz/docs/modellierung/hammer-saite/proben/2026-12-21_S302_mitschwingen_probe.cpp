// S302, Stufe 31e-1 (UF8 a, UF9 a): das Mitschwingen der ungedaempften Saiten des Fluegels als Prototyp, zwei Wege.
//
//   Ton:   je Ton einmal gerechnet, die offenen Saiten ueber seiner Laufzeit aus Pedal und gehaltenen Tasten
//   Summe: einmal ueber den ganzen Ausschnitt, gespeist von den Stegkraeften aller Toene
//
// Kette (einseitig, ohne Rueckwirkung, UF8 a): Stegkraft F_b der Taste b -> Moden des Koerpers (Form am Stegpunkt b) ->
// Auslenkung u_j am Stegpunkt j -> Teiltoene der offenen Saite j, angeregt am bewegten Ende: (T0 k pi/L)^2 * 2/(L mu) ->
// (am bewegten Ende zaehlt je Teilton w^2/(wk^2 - w^2), nicht wk^2/(wk^2 - w^2): der statische Teil faellt weg, `statisch`)
// Stegkraft F_j -> wieder Moden des Koerpers (Form am Stegpunkt j) -> Druck an den Hoerorten. Keine freie Groesse: alles aus
// den Kurven des Fluegels und dem gerechneten Koerper. Die eigene Kraft einer Taste regt ihre eigene Saite nicht noch einmal an.
// Gerechnet wird bei 48 kHz / D (D = 4 bis 5 kHz, D = 8 bis 2 kHz).
//
// Aufruf: probe <datenordner> <sekunden> <D> <grenzeHz> [ordner fuer WAV oder -] [stufen | kappe]
// `stufen`: je Teilton die Kopplung hoechstens so stark, dass der Verlust am Steg die erste minus die zweite Stufe nicht uebersteigt
// `kappe`: hoechstens so stark, dass er den ganzen Verlust der ersten Stufe nicht uebersteigt
#include "InstrumentBody/Antwort.hpp"
#include "InstrumentCore/Anschlag.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Kurve.hpp"
#include "InstrumentModels/hammer/HammerKern.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::hammer;
using Real = float;
constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
constexpr int kTasten = 88;
constexpr int kBlock = 128;

static double jetzt()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Note
{
    double an, los, bis;  // ms: Anschlag, Taste los, Ton gehalten bis (Pedal)
    int taste;
    double laut;
};
struct Fenster
{
    double von, bis;  // s
};

/// Tiefpass (Kosinusfenster-Sinc) fuer beide Richtungen
struct Umrater
{
    int d;
    std::vector<float> h;
    explicit Umrater(int teiler) : d(teiler)
    {
        const int halb = 12 * d;
        double s = 0.0;
        std::vector<double> g;
        for (int i = -halb; i <= halb; ++i)
        {
            const double x = static_cast<double>(i) / d;
            const double w = 0.5 * (1.0 + std::cos(kPi * i / (halb + 1.0)));
            g.push_back((i == 0 ? 1.0 : std::sin(kPi * x) / (kPi * x)) * w);
            s += g.back();
        }
        for (double v : g) h.push_back(static_cast<float>(v / s));
    }
    std::vector<Real> runter(const std::vector<float>& x) const
    {
#pragma clang fp reassociate(on)
        const auto halb = static_cast<std::ptrdiff_t>(h.size() / 2);
        const auto n = static_cast<std::ptrdiff_t>(x.size());
        std::vector<Real> y(static_cast<std::size_t>(n / d + 1), 0.0f);
        for (std::size_t i = 0; i < y.size(); ++i)
        {
            const std::ptrdiff_t m = static_cast<std::ptrdiff_t>(i) * d;
            const std::ptrdiff_t a = std::max<std::ptrdiff_t>(0, m - halb), b = std::min(n - 1, m + halb);
            float s = 0.0f;
            for (std::ptrdiff_t k = a; k <= b; ++k) s += x[static_cast<std::size_t>(k)] * h[static_cast<std::size_t>(k - m + halb)];
            y[i] = s;
        }
        return y;
    }
    /// addiert y (bei Rate/d, verschraenkt stereo) zu x (stereo)
    void hoch(const std::vector<Real>& y, std::vector<float>& x) const
    {
        const auto halb = static_cast<std::ptrdiff_t>(h.size() / 2);
        const auto n = static_cast<std::ptrdiff_t>(x.size() / 2);
        for (std::size_t i = 0; i < y.size() / 2; ++i)
        {
            const std::ptrdiff_t m = static_cast<std::ptrdiff_t>(i) * d;
            const std::ptrdiff_t a = std::max<std::ptrdiff_t>(0, m - halb), b = std::min(n - 1, m + halb);
            const float l = y[2 * i] * static_cast<float>(d), r = y[2 * i + 1] * static_cast<float>(d);
            for (std::ptrdiff_t k = a; k <= b; ++k)
            {
                const float g = h[static_cast<std::size_t>(k - m + halb)];
                x[static_cast<std::size_t>(2 * k)] += l * g;
                x[static_cast<std::size_t>(2 * k + 1)] += r * g;
            }
        }
    }
};

struct Quelle
{
    int j;                    // Taste − 21
    std::int64_t start;       // bei Rate R
    std::vector<Real> kraft;  // N, bei Rate R
};

/// Der Koerper und die 88 Saiten bei Rate R bis `grenze`
struct Modell
{
    double r = 0.0;
    int m = 0;  // Moden des Koerpers
    std::vector<Real> phi;  // [m][j]
    std::vector<Real> pr, pi, ein, w2;  // Pol, 1/omega dt, omega²
    std::vector<Real> gr[2], gi[2];
    // Saiten: je Saite ein Bereich
    std::vector<int> ab;  // 89
    std::vector<Real> sr, si, dr, di, cr, ci;  // Pol frei, Pol gedaempft, Eingang (komplex)
    std::vector<Real> statisch;  // je Saite: die Antwort auf eine stehende Auslenkung, wird abgezogen
    std::vector<double> daempfS;               // Zeit bis −60 dB unter dem Daempfer
    std::vector<double> stegVerlust, stegBetrag, kurveVerlust;  // Teilton 1: 1/s aus Im und Betrag der Nachgiebigkeit, Kurven

    Modell(const std::vector<lumi::koerper::ModeImKoerper>& moden, const HammerSaite& saite, int d, double grenze, const std::string& art)
    {
        r = static_cast<double>(kRate) / d;
        const double dt = 1.0 / r;
        for (const auto& k : moden)
        {
            if (k.frequenzHz > grenze) continue;
            const double w = 2.0 * kPi * k.frequenzHz;
            const std::complex<double> p = std::exp(std::complex<double>(-0.5 * k.verlustfaktor * w, w) * dt);
            for (int j = 0; j < kTasten; ++j) phi.push_back(static_cast<Real>(k.senkrechtAm(static_cast<std::size_t>(j))));
            pr.push_back(static_cast<Real>(p.real()));
            pi.push_back(static_cast<Real>(p.imag()));
            ein.push_back(static_cast<Real>(dt / w));
            w2.push_back(static_cast<Real>(w * w));
            for (int c = 0; c < 2; ++c)
            {
                gr[c].push_back(static_cast<Real>(k.abstrahlung[static_cast<std::size_t>(c)].real()));
                gi[c].push_back(static_cast<Real>(k.abstrahlung[static_cast<std::size_t>(c)].imag()));
            }
            ++m;
        }
        ab.push_back(0);
        std::vector<double> anteilIm, anteilAbs;
        for (int j = 0; j < kTasten; ++j)
        {
            HammerAnschlag a;
            a.taste = 21 + j;
            a.hz = 440.0 * std::exp2((a.taste - 69) / 12.0);
            a.rate = kRate;
            const double b = wertAn(saite.inharmonizitaet, a.taste, Skala::Logarithmisch);
            const double laenge = wertAn(saite.saitenLaengeM, a.taste, Skala::Logarithmisch);
            const double mu = wertAn(saite.saitenMasseGm, a.taste, Skala::Logarithmisch) * 1e-3;
            const double f0 = a.hz / std::sqrt(1.0 + b);
            const double t0 = 4.0 * laenge * laenge * f0 * f0 * mu;
            const double sigmaD = std::log(1000.0) / wertAn(saite.daempferS, a.taste, Skala::Logarithmisch);
            daempfS.push_back(std::log(1000.0) / sigmaD);
            const int chor = chorAn(saite, a.taste);
            stegVerlust.push_back(0.0);
            stegBetrag.push_back(0.0);
            kurveVerlust.push_back(0.0);
            const double winkel = wertAn(saite.stegWinkelGrad, a.taste, Skala::Linear) * kPi / 180.0;
            bool erster = true;
            double still = 0.0;
            for (const TeiltonModen& t : hammerTeiltonModen(saite, a))
            {
                if (t.hz > grenze) break;
                const double w = 2.0 * kPi * t.hz;
                const double steg = t0 * t.teilton * kPi / laenge * std::cos(winkel);
                double c = chor * steg * steg * 2.0 / (laenge * mu) / w;  // N je (m·s): Sinus-Antwort der Kraft
                double frueh = 0.0, spaet = 1e30;
                for (const EbenenMode& e : t.moden)
                    if (std::abs(e.anteil) > 0.02) frueh = std::max(frueh, -e.lambda.real()), spaet = std::min(spaet, -e.lambda.real());
                {
                    // Verlust am Steg aus der Nachgiebigkeit des Koerpers (Im), zum Vergleich mit den Kurven
                    std::complex<double> h{0.0, 0.0};
                    for (const auto& k : moden)
                    {
                        const double wn = 2.0 * kPi * k.frequenzHz;
                        h += k.senkrechtAm(static_cast<std::size_t>(j)) * k.senkrechtAm(static_cast<std::size_t>(j)) /
                             std::complex<double>(wn * wn - w * w, k.verlustfaktor * wn * w);
                    }
                    const double im = -0.5 * c * h.imag(), betrag = 0.5 * c * std::abs(h);
                    anteilIm.push_back(im / frueh);
                    anteilAbs.push_back(betrag / frueh);
                    if (erster) stegVerlust.back() = im, stegBetrag.back() = betrag, kurveVerlust.back() = frueh;
                    erster = false;
                    if (art == "stufen" && im > frueh - spaet) c *= std::max(0.0, frueh - spaet) / im;
                    if (art == "kappe" && im > frueh) c *= frueh / im;
                }
                for (const EbenenMode& e : t.moden)
                {
                    const std::complex<double> p = std::exp(e.lambda * dt);
                    const std::complex<double> q =
                        std::exp(std::complex<double>(std::min(e.lambda.real(), -sigmaD), e.lambda.imag()) * dt);
                    const std::complex<double> g = e.anteil * c * dt;
                    still += (p * g / (1.0 - p)).imag();
                    sr.push_back(static_cast<Real>(p.real()));
                    si.push_back(static_cast<Real>(p.imag()));
                    dr.push_back(static_cast<Real>(q.real()));
                    di.push_back(static_cast<Real>(q.imag()));
                    cr.push_back(static_cast<Real>(g.real()));
                    ci.push_back(static_cast<Real>(g.imag()));
                }
            }
            ab.push_back(static_cast<int>(sr.size()));
            statisch.push_back(static_cast<Real>(still));
        }
        const auto zeige = [](const char* was, std::vector<double> x) {
            std::sort(x.begin(), x.end());
            const auto ueber = std::count_if(x.begin(), x.end(), [](double v) { return v > 1.0; });
            std::printf("  %s gegen den groessten Verlust der Kurven, je Teilton: Median %.2f, 90 %% unter %.2f, groesster %.1f; ueber 1: %.0f %% von %zu\n", was,
                        x[x.size() / 2], x[x.size() * 9 / 10], x.back(), 100.0 * static_cast<double>(ueber) / static_cast<double>(x.size()), x.size());
        };
        zeige("Verlust am Steg aus dem Koerper", anteilIm);
        zeige("Betrag der Kopplung", anteilAbs);
    }

    //
    /// `offen[j]`: geordnete Fenster in s, in denen die Saite j ohne Daempfer ist. Ergebnis stereo bei Rate R in Pa.
    /// `trocken`: statt der Saiten die Quellen selbst durch den Koerper (Gegenprobe zur Faltung). `jeSaite`: Energie der Stegkraft.
    std::vector<Real> rechne(const std::vector<Quelle>& quellen, const std::vector<std::vector<Fenster>>& offen, std::int64_t frames,
                             bool trocken = false, std::vector<double>* jeSaite = nullptr) const
    {
#pragma clang fp reassociate(on) contract(fast)
        const auto M = static_cast<std::size_t>(m);
        std::vector<Real> aus(static_cast<std::size_t>(2 * frames), 0.0f);
        std::vector<std::vector<Real>> br(kTasten), bi(kTasten);  // Koerper je klingender Taste
        std::vector<Real> zr(sr.size(), 0.0f), zi(sr.size(), 0.0f);
        std::vector<Real> or_(M, 0.0f), oi(M, 0.0f);
        std::vector<double> ruhtAb(kTasten, -1.0);  // bis dahin (s) klingt die Saite
        std::vector<std::size_t> platz(kTasten, 0);
        std::vector<Real> u(kBlock * kTasten), f(kBlock * kTasten), q(kBlock * M), kraft(kBlock);
        double klingtBis = -1.0;
        std::vector<double> letzte(kTasten, -1.0);
        for (std::int64_t t0 = 0; t0 < frames; t0 += kBlock)
        {
            const int n = static_cast<int>(std::min<std::int64_t>(kBlock, frames - t0));
            const double zeit = static_cast<double>(t0) / r;
            std::fill(q.begin(), q.end(), 0.0f);
            std::fill(u.begin(), u.end(), 0.0f);
            // 1. die Stegkraefte je Taste in ihren eigenen Satz Moden; die eigene Saite bekommt ihren Anteil abgezogen
            for (int j = 0; j < kTasten; ++j)
            {
                bool an = false;
                std::fill(kraft.begin(), kraft.end(), 0.0f);
                for (const Quelle& s : quellen)
                {
                    if (s.j != j) continue;
                    const std::int64_t e = s.start + static_cast<std::int64_t>(s.kraft.size());
                    if (e <= t0 || s.start >= t0 + n) continue;
                    an = true;
                    for (std::int64_t i = std::max(t0, s.start); i < std::min<std::int64_t>(t0 + n, e); ++i)
                        kraft[static_cast<std::size_t>(i - t0)] += s.kraft[static_cast<std::size_t>(i - s.start)];
                }
                const auto J = static_cast<std::size_t>(j);
                if (an)
                    letzte[J] = zeit + 1.0;  // der Koerper klingt hoechstens so lang nach
                else if (letzte[J] < zeit)
                    continue;
                if (br[J].empty())
                {
                    br[J].assign(M, 0.0f);
                    bi[J].assign(M, 0.0f);
                }
                Real* zR = br[J].data();
                Real* zI = bi[J].data();
                for (int i = 0; i < n; ++i)
                {
                    Real eigen = 0.0f;
                    Real* qz = &q[static_cast<std::size_t>(i) * M];
                    const Real F = kraft[static_cast<std::size_t>(i)];
                    for (std::size_t k = 0; k < M; ++k)
                    {
                        const Real ph = phi[k * kTasten + J];
                        const Real a = zR[k] + ein[k] * ph * F;
                        const Real b = zI[k];
                        eigen += ph * b;
                        qz[k] += b;
                        zR[k] = pr[k] * a - pi[k] * b;
                        zI[k] = pr[k] * b + pi[k] * a;
                    }
                    u[static_cast<std::size_t>(i * kTasten + j)] -= eigen;
                }
            }
            // 2. welche Saiten sind offen oder klingen noch?
            bool irgend = false;
            std::vector<int> stand(kTasten, 0);  // 0 still, 1 gedaempft am Ausklingen, 2 offen
            for (int j = 0; j < kTasten; ++j)
            {
                const auto J = static_cast<std::size_t>(j);
                while (platz[J] < offen[J].size() && offen[J][platz[J]].bis <= zeit) ++platz[J];
                if (platz[J] < offen[J].size() && offen[J][platz[J]].von <= zeit)
                {
                    stand[J] = 2;
                    ruhtAb[J] = zeit + daempfS[J];
                }
                else if (ruhtAb[J] > zeit)
                    stand[J] = 1;
                irgend = irgend || stand[J] > 0;
            }
            if (irgend)
            {
                klingtBis = zeit + 1.0;
                // 3. die Auslenkung an jedem Stegpunkt
                for (int i = 0; i < n; ++i)
                {
                    Real* uz = &u[static_cast<std::size_t>(i * kTasten)];
                    const Real* qz = &q[static_cast<std::size_t>(i) * M];
                    for (std::size_t k = 0; k < M; ++k)
                    {
                        const Real* ph = &phi[k * kTasten];
                        const Real x = qz[k];
                        for (int j = 0; j < kTasten; ++j) uz[j] += ph[j] * x;
                    }
                }
                // 4. die Saiten
                std::fill(f.begin(), f.end(), 0.0f);
                for (int j = 0; j < kTasten; ++j)
                {
                    const auto J = static_cast<std::size_t>(j);
                    if (stand[J] == 0) continue;
                    const bool frei = stand[J] == 2;
                    const auto a0 = static_cast<std::size_t>(ab[J]), a1 = static_cast<std::size_t>(ab[J + 1]);
                    const Real* PR = frei ? sr.data() : dr.data();
                    const Real* PI = frei ? si.data() : di.data();
                    for (int i = 0; i < n; ++i)
                    {
                        const Real x = frei ? u[static_cast<std::size_t>(i * kTasten + j)] : 0.0f;
                        Real s = -statisch[J] * x;
                        for (std::size_t k = a0; k < a1; ++k)
                        {
                            s += zi[k];
                            const Real a = zr[k] + cr[k] * x, b = zi[k] + ci[k] * x;
                            zr[k] = PR[k] * a - PI[k] * b;
                            zi[k] = PR[k] * b + PI[k] * a;
                        }
                        f[static_cast<std::size_t>(i * kTasten + j)] = s;
                    }
                }
            }
            if (trocken)
            {
                irgend = true;
                klingtBis = zeit + 1.0;
                std::fill(f.begin(), f.end(), 0.0f);
                for (const Quelle& s : quellen)
                    for (int i = 0; i < n; ++i)
                        if (t0 + i >= s.start && t0 + i < s.start + static_cast<std::int64_t>(s.kraft.size()))
                            f[static_cast<std::size_t>(i * kTasten + s.j)] += s.kraft[static_cast<std::size_t>(t0 + i - s.start)];
            }
            if (jeSaite && irgend)
                for (std::size_t i = 0; i < static_cast<std::size_t>(n * kTasten); ++i) (*jeSaite)[i % kTasten] += static_cast<double>(f[i]) * f[i];
            if (klingtBis < zeit) continue;
            // 5. ihre Stegkraefte durch den Koerper zum Ohr
            for (int i = 0; i < n; ++i)
            {
                const Real* fz = &f[static_cast<std::size_t>(i * kTasten)];
                Real links = 0.0f, rechts = 0.0f;
                for (std::size_t k = 0; k < M; ++k)
                {
                    Real F = 0.0f;
                    if (irgend)
                    {
                        const Real* ph = &phi[k * kTasten];
                        for (int j = 0; j < kTasten; ++j) F += ph[j] * fz[j];
                    }
                    const Real b = oi[k], a0 = or_[k];
                    links += gr[0][k] * F - w2[k] * (gr[0][k] * b + gi[0][k] * a0);
                    rechts += gr[1][k] * F - w2[k] * (gr[1][k] * b + gi[1][k] * a0);
                    const Real a = a0 + ein[k] * F;
                    or_[k] = pr[k] * a - pi[k] * b;
                    oi[k] = pr[k] * b + pi[k] * a;
                }
                aus[static_cast<std::size_t>(2 * (t0 + i))] = links;
                aus[static_cast<std::size_t>(2 * (t0 + i) + 1)] = rechts;
            }
        }
        return aus;
    }
};

static double energie(const std::vector<float>& x)
{
    double e = 0.0;
    for (float v : x) e += static_cast<double>(v) * v;
    return e;
}

static void wav(const std::string& datei, const std::vector<float>& x, double faktor)
{
    std::ofstream o(datei, std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); };
    const auto u16 = [&](std::uint16_t v) { o.write(reinterpret_cast<const char*>(&v), 2); };
    const auto bytes = static_cast<std::uint32_t>(x.size() * 4);
    o << "RIFF";
    u32(36 + bytes);
    o << "WAVEfmt ";
    u32(16), u16(3), u16(2), u32(kRate), u32(kRate * 8), u16(8), u16(32);
    o << "data";
    u32(bytes);
    for (float v : x)
    {
        const float w = static_cast<float>(v * faktor);
        o.write(reinterpret_cast<const char*>(&w), 4);
    }
}

int main(int argc, char** argv)
{
    if (argc < 5) return 2;
    const std::string ordner = argv[1];
    const double sekunden = std::atof(argv[2]);
    const int d = std::atoi(argv[3]);
    const double grenze = std::atof(argv[4]);
    std::ifstream mf(ordner + "/moden.txt");
    int mz = 0, tz = 0, t0 = 0;
    mf >> mz >> tz >> t0;
    std::vector<lumi::koerper::ModeImKoerper> moden(static_cast<std::size_t>(mz));
    for (auto& k : moden)
    {
        mf >> k.frequenzHz >> k.verlustfaktor;
        k.amStegpunkt.resize(static_cast<std::size_t>(tz));
        for (double& x : k.amStegpunkt) mf >> x;
        for (int h = 0; h < 2; ++h)
        {
            double a = 0.0, b = 0.0;
            mf >> a >> b;
            k.abstrahlung.emplace_back(a, b);
        }
    }
    if (!mf || tz != kTasten || t0 != 21) return std::printf("Moden nicht lesbar\n"), 1;
    std::ifstream nf(ordner + "/noten.txt");
    int nz = 0;
    nf >> nz;
    std::vector<Note> alle(static_cast<std::size_t>(nz));
    for (Note& n : alle) nf >> n.an >> n.los >> n.bis >> n.taste >> n.laut;
    std::ifstream pf(ordner + "/pedal.txt");
    int pz = 0;
    pf >> pz;
    std::vector<Fenster> pedal(static_cast<std::size_t>(pz));
    for (Fenster& p : pedal)
    {
        pf >> p.von >> p.bis;
        p.von /= 1000.0;
        p.bis /= 1000.0;
    }
    const HammerSaite saite = hammerSaiteVorgabe();
    const int ungedaempftAb = kUngedaempftAbVorgabe;

    // --- wie viele verschiedene Toene (ganzes Stueck und Ausschnitt)? ---
    const auto anschlagVon = [&](const Note& n) {
        HammerAnschlag a;
        a.taste = n.taste;
        a.hz = 440.0 * std::exp2((n.taste - 69) / 12.0);
        a.stufe = anschlagStufe(n.laut);
        a.halten = std::max<std::int64_t>(1, std::llround(std::round(n.bis - n.an) / 1000.0 * kRate));
        a.gedaempft = n.taste < ungedaempftAb;
        a.rate = kRate;
        return a;
    };
    const double bodenS = lumi::koerper::antwortLaengeS(moden);
    const auto bodenFrames = static_cast<std::int64_t>(std::ceil(bodenS * kRate));
    const auto tonFrames = [&](const HammerAnschlag& a) { return a.halten + hammerNachklang(saite, a, 30LL * kRate); };
    const auto name = [&](const Note& n, int genau) {
        const HammerAnschlag a = anschlagVon(n);
        char puffer[64];
        std::snprintf(puffer, sizeof puffer, "%d:%d:%d", a.taste, a.stufe, static_cast<int>(std::round(n.bis - n.an)));
        std::string s = puffer;
        const double ende = n.an + static_cast<double>(tonFrames(a)) / kRate * 1000.0;
        const auto fenster = [&](double von, double bis, char art) {
            const double x = std::max(von, n.an) - n.an, y = std::min(bis, ende) - n.an;
            if (y <= x) return;
            std::snprintf(puffer, sizeof puffer, ";%c%d-%d", art, static_cast<int>(std::round(x)), static_cast<int>(std::round(y)));
            s += puffer;
        };
        if (genau >= 1)
            for (const Fenster& p : pedal) fenster(p.von * 1000.0, p.bis * 1000.0, 'p');
        if (genau >= 2)
            for (const Note& o : alle)
                if (o.taste != n.taste && o.taste < ungedaempftAb && o.an < ende && o.los > n.an)
                {
                    const std::size_t vorher = s.size();
                    fenster(o.an, o.los, 'k');
                    if (s.size() > vorher) s += "@" + std::to_string(o.taste);
                }
        return s;
    };
    for (const double bis : {sekunden, 1e9})
    {
        int noten = 0;
        std::map<std::string, double> satz[3];
        for (const Note& n : alle)
        {
            if (n.an >= bis * 1000.0) continue;
            ++noten;
            const double mb = static_cast<double>(tonFrames(anschlagVon(n)) + bodenFrames) * 8.0 / 1048576.0;
            for (int g = 0; g < 3; ++g) satz[g][name(n, g)] = mb;
        }
        const auto mb = [](const std::map<std::string, double>& s) {
            double x = 0.0;
            for (const auto& [k, v] : s) x += v;
            return x;
        };
        std::printf("%s: %d Noten; Toene heute %zu (%.0f MB), mit Pedalfenster %zu (%.0f MB), dazu gehaltene Tasten %zu (%.0f MB)\n",
                    bis > 1e8 ? "ganzes Stueck" : "Ausschnitt", noten, satz[0].size(), mb(satz[0]), satz[1].size(), mb(satz[1]),
                    satz[2].size(), mb(satz[2]));
    }

    // --- das Modell ---
    double t = jetzt();
    const Modell modell(moden, saite, d, grenze, argc > 6 ? argv[6] : "");
    std::printf("Modell: Rate %.0f, Grenze %.0f Hz, %d Koerpermoden, %zu Saitenmoden, Aufbau %.3f s, Boden %.2f s\n", modell.r, grenze,
                modell.m, modell.sr.size(), jetzt() - t, bodenS);
    for (int j : {0, 12, 24, 36, 48, 60, 72, 84})
        std::printf("  Taste %d, Teilton 1: Verlust am Steg aus der Nachgiebigkeit %.3f 1/s, ihr Betrag %.3f 1/s; erste Stufe der Kurven %.3f 1/s\n",
                    21 + j, modell.stegVerlust[static_cast<std::size_t>(j)], modell.stegBetrag[static_cast<std::size_t>(j)],
                    modell.kurveVerlust[static_cast<std::size_t>(j)]);

    std::vector<Note> noten;
    for (const Note& n : alle)
        if (n.an < sekunden * 1000.0) noten.push_back(n);
    // die Antwort des Bodens je Taste (gemerkt wie in der App)
    std::map<int, std::vector<double>> antworten[2];
    const std::size_t nb = zweierpotenzAb(static_cast<std::size_t>(bodenFrames));
    for (const Note& n : noten)
        if (!antworten[0].count(n.taste))
            for (int h = 0; h < 2; ++h)
            {
                const auto spek = lumi::koerper::antwortSpektrum(moden, static_cast<std::size_t>(n.taste - 21), static_cast<std::size_t>(h), kRate, nb);
                std::vector<double> z(nb);
                fft().rueckwaerts(spek, z);
                z.resize(static_cast<std::size_t>(bodenFrames));
                antworten[h][n.taste] = std::move(z);
            }

    // offene Fenster je Saite, absolut: Pedal, gehaltene Taste, ohne Daempfer
    const double endeS = [&] {
        double e = 0.0;
        for (const Note& n : noten) e = std::max(e, n.an / 1000.0 + static_cast<double>(tonFrames(anschlagVon(n)) + bodenFrames) / kRate);
        return e;
    }();
    std::vector<std::vector<Fenster>> offen(kTasten);
    for (int j = 0; j < kTasten; ++j)
    {
        std::vector<Fenster> roh;
        if (21 + j >= ungedaempftAb)
            roh.push_back({0.0, 1e9});
        else
        {
            roh = pedal;
            for (const Note& n : noten)
                if (n.taste == 21 + j) roh.push_back({n.an / 1000.0, n.los / 1000.0});
        }
        std::sort(roh.begin(), roh.end(), [](const Fenster& a, const Fenster& b) { return a.von < b.von; });
        for (const Fenster& f : roh)
            if (!offen[static_cast<std::size_t>(j)].empty() && f.von <= offen[static_cast<std::size_t>(j)].back().bis)
                offen[static_cast<std::size_t>(j)].back().bis = std::max(offen[static_cast<std::size_t>(j)].back().bis, f.bis);
            else
                offen[static_cast<std::size_t>(j)].push_back(f);
    }

    // --- rechnen: je Note einmal, die Zeiten je verschiedenem Ton gezaehlt; heute und Mitschwingen abwechselnd ---
    const Umrater umrater(d);
    std::set<std::string> gesehen[2];
    double zeitKraft = 0.0, zeitBoden = 0.0, zeitTon = 0.0, zeitTonJeNote = 0.0, zeitRunter = 0.0, tonS = 0.0, tonSJeNote = 0.0, erster[2] = {0, 0};
    double laenger = 0.0, laengerMax = 0.0;
    const auto bus = static_cast<std::size_t>(std::ceil(endeS * kRate)) + 4 * static_cast<std::size_t>(kRate);
    std::vector<float> trocken(2 * bus, 0.0f), jeTon(2 * bus, 0.0f), summe(2 * bus, 0.0f);
    std::vector<Real> jeTonR(2 * (bus / static_cast<std::size_t>(d) + 1), 0.0f);
    std::vector<Quelle> quellen;
    for (std::size_t i = 0; i < noten.size(); ++i)
    {
        const Note& n = noten[i];
        const HammerAnschlag a = anschlagVon(n);
        const std::int64_t frames = tonFrames(a);
        std::vector<float> kraft;
        double x = jetzt();
        rechneHammerTon(saite, a, kraft, frames);
        const double dKraft = jetzt() - x;
        x = jetzt();
        std::vector<float> stereo;
        {
            // wie falteMitBoden: Kraft und je Seite die Antwort ins Spektrum, zurueck
            const std::size_t laenge = kraft.size() + static_cast<std::size_t>(bodenFrames) - 1;
            const std::size_t nf2 = zweierpotenzAb(laenge);
            std::vector<double> z(nf2, 0.0);
            for (std::size_t k = 0; k < kraft.size(); ++k) z[k] = kraft[k] * kHammerKraftBezug;
            std::vector<std::complex<double>> sf(nf2 / 2 + 1), sh(nf2 / 2 + 1);
            fft().vorwaerts(z, sf);
            stereo.assign(2 * laenge, 0.0f);
            for (int h = 0; h < 2; ++h)
            {
                std::fill(z.begin(), z.end(), 0.0);
                std::copy(antworten[h][n.taste].begin(), antworten[h][n.taste].end(), z.begin());
                fft().vorwaerts(z, sh);
                for (std::size_t k = 0; k < sh.size(); ++k) sh[k] *= sf[k];
                fft().rueckwaerts(sh, z);
                for (std::size_t k = 0; k < laenge; ++k) stereo[2 * k + static_cast<std::size_t>(h)] = static_cast<float>(z[k]);
            }
        }
        const double dBoden = jetzt() - x;
        // die Kraft bei Rate R (fuer beide Wege)
        x = jetzt();
        std::vector<float> newton(kraft);
        for (float& v : newton) v *= static_cast<float>(kHammerKraftBezug);
        Quelle quelle{n.taste - 21, 0, umrater.runter(newton)};
        const double dRunter = jetzt() - x;
        // Weg Ton: die offenen Fenster ab dem Anschlag
        x = jetzt();
        const std::int64_t startR = std::llround(n.an / 1000.0 * modell.r);
        const std::int64_t rest = startR % kBlock;  // im selben Blockraster wie der Bus, damit die Fenster gleich fallen
        const double versatz = static_cast<double>(startR - rest) / modell.r;
        quelle.start = rest;
        std::vector<std::vector<Fenster>> hier(kTasten);
        for (std::size_t j = 0; j < static_cast<std::size_t>(kTasten); ++j)
            if (static_cast<int>(j) != n.taste - 21)
                for (const Fenster& f : offen[j])
                    if (f.bis > versatz && f.von < versatz + static_cast<double>(frames) / kRate + 4.0) hier[j].push_back({f.von - versatz, f.bis - versatz});
        const auto framesR = static_cast<std::int64_t>((static_cast<double>(frames + bodenFrames) / kRate + 1.0) * modell.r) + rest;
        const std::vector<Real> mit = modell.rechne({quelle}, hier, framesR);
        std::vector<float> tonMit(2 * static_cast<std::size_t>(framesR * d), 0.0f);
        umrater.hoch(mit, tonMit);
        const double dTon = jetzt() - x;
        const double tonDauer = static_cast<double>(frames + bodenFrames) / kRate;
        if (gesehen[0].insert(name(n, 0)).second)
        {
            zeitKraft += dKraft;
            zeitBoden += dBoden;
            tonS += tonDauer;
        }
        if (gesehen[1].insert(name(n, 2)).second)
        {
            zeitTon += dTon + dRunter;
            zeitTonJeNote += dKraft + dBoden;  // die groessere Zahl verschiedener Toene kostet auch den Ton selbst
            tonSJeNote += tonDauer;
        }
        zeitRunter += dRunter;
        if (i == 0) erster[0] = dKraft + dBoden, erster[1] = dKraft + dBoden + dRunter + dTon;
        // wie viel laenger klingt der Ton (−60 dB unter seiner Spitze)?
        float spitze = 0.0f;
        for (float v : stereo) spitze = std::max(spitze, std::abs(v));
        std::size_t letzter = 0;
        for (std::size_t k = 0; k < mit.size(); ++k)
            if (std::abs(mit[k]) > 1e-3f * spitze) letzter = k / 2;
        const double mehr = std::max(0.0, static_cast<double>(letzter) / modell.r - tonDauer);
        laenger += mehr;
        laengerMax = std::max(laengerMax, mehr);
        const auto start = static_cast<std::size_t>(startR * d);
        for (std::size_t k = 0; k < stereo.size() && 2 * start + k < trocken.size(); ++k) trocken[2 * start + k] += stereo[k];
        for (std::size_t k = 0; k < mit.size() && 2 * static_cast<std::size_t>(startR - rest) + k < jeTonR.size(); ++k)
            jeTonR[2 * static_cast<std::size_t>(startR - rest) + k] += mit[k];
        quelle.start = startR;
        quellen.push_back(std::move(quelle));
    }
    umrater.hoch(jeTonR, jeTon);
    // Weg Summe, dreimal; das Kleinste zaehlt
    double zeitSumme = 1e9, zeitHoch = 0.0;
    std::vector<Real> sR;
    const auto framesBus = static_cast<std::int64_t>(jeTonR.size() / 2);
    for (int lauf = 0; lauf < 3; ++lauf)
    {
        const double x = jetzt();
        sR = modell.rechne(quellen, offen, framesBus);
        const double y = jetzt() - x;
        std::printf("  Summe, Lauf %d: %.3f s\n", lauf + 1, y);
        zeitSumme = std::min(zeitSumme, y);
    }
    {
        const double x = jetzt();
        umrater.hoch(sR, summe);
        zeitHoch = jetzt() - x;
    }
    {
        // Gegenproben: die Quellen durch den modalen Koerper gegen die Faltung; Energie der Stegkraft je Saite
        std::vector<float> modal(trocken.size(), 0.0f);
        umrater.hoch(modell.rechne(quellen, offen, framesBus, true), modal);
        std::printf("Gegenprobe: Quellen durch den modalen Koerper (bis zur Grenze) gegen die Faltung %.1f dB\n", 10.0 * std::log10(energie(modal) / energie(trocken)));
        std::vector<double> e(kTasten, 0.0), q(kTasten, 0.0);
        (void)modell.rechne(quellen, offen, framesBus, false, &e);
        double eq = 0.0, es = 0.0;
        for (const Quelle& s : quellen)
            for (Real v : s.kraft) eq += static_cast<double>(v) * v;
        for (double v : e) es += v;
        std::printf("Stegkraft: mitschwingende Saiten gegen Quellen %.1f dB; je Saite (dB):", 10.0 * std::log10(es / eq));
        for (int j = 0; j < kTasten; ++j) std::printf(" %d:%.0f", 21 + j, 10.0 * std::log10(e[static_cast<std::size_t>(j)] / eq + 1e-30));
        std::printf("\n");
    }
    double fehler = 0.0, bezug = 0.0;
    for (std::size_t k = 0; k < sR.size(); ++k)
    {
        fehler += std::pow(static_cast<double>(sR[k]) - jeTonR[k], 2);
        bezug += static_cast<double>(sR[k]) * sR[k];
    }
    const double klangS = static_cast<double>(framesBus) / modell.r;
    const double heute = zeitKraft + zeitBoden;
    std::printf("\nAusschnitt %.1f s Klang (Bus %.1f s), %zu Noten, heute %zu Toene (%.1f s Ton), je Ton %zu Toene (%.1f s Ton)\n", sekunden, klangS,
                noten.size(), gesehen[0].size(), tonS, gesehen[1].size(), tonSJeNote);
    std::printf("heute:     Kraft %.3f s, Boden %.3f s, zusammen %.3f s = %.4f s je s Klang\n", zeitKraft, zeitBoden, heute, heute / sekunden);
    std::printf("je Ton:    Toene %.3f s + Mitschwingen %.3f s = %.3f s = %.4f s je s Klang, Faktor %.2f gegen heute\n", zeitTonJeNote, zeitTon,
                zeitTonJeNote + zeitTon, (zeitTonJeNote + zeitTon) / sekunden, (zeitTonJeNote + zeitTon) / heute);
    std::printf("Summe:     %.3f s (dazu Rate herunter %.3f s, hinauf %.3f s) = %.4f s je s Klang, Faktor %.2f gegen heute\n", zeitSumme, zeitRunter,
                zeitHoch, (zeitSumme + zeitRunter + zeitHoch) / klangS, (heute + zeitSumme + zeitRunter + zeitHoch) / heute);
    std::printf("Speicher:  heute %.1f MB, je Ton %.1f MB (Faktor %.2f, ohne Verlaengerung), Summe %.1f MB (dazu Kraft bei Rate R)\n", tonS * kRate * 8 / 1048576.0,
                tonSJeNote * kRate * 8 / 1048576.0, tonSJeNote / tonS, tonS * (kRate * 8.0 + modell.r * 4.0) / 1048576.0);
    std::printf("erster Ton: heute %.3f s, mit Mitschwingen im Ton %.3f s\n", erster[0], erster[1]);
    std::printf("laenger als der Ton heute (bis −60 dB unter seiner Spitze): im Mittel %.2f s, hoechstens %.2f s\n", laenger / static_cast<double>(noten.size()),
                laengerMax);
    std::printf("Linearitaet: Summe der Toene gegen den Bus %.1f dB\n", 10.0 * std::log10(fehler / bezug));
    std::printf("Pegel des Mitschwingens gegen das Stueck ohne: %.1f dB (Energie ueber den Ausschnitt)\n",
                10.0 * std::log10(energie(summe) / energie(trocken)));

    // --- Weg Ton ueber gemerkte Antworten: je Taste einmal die Antwort aller offenen Saiten (Pedal) und die der Saiten ohne
    // Daempfer, je Ton und Pedalfenster eine Faltung bei Rate R; nach dem Heben des Pedals klingt sie unter dem Daempfer aus.
    // Die Saiten mit Daempfer in `gruppen` Lagen, jede mit ihrer mittleren Abklingrate unter dem Daempfer.
    // Ohne die Saiten gehaltener Tasten — der Bezug ist die Summe ohne sie.
    for (const int gruppen : {1, 4})
    {
        std::vector<std::vector<Fenster>> nurPedal(kTasten), nurOben(kTasten);
        std::vector<std::vector<std::vector<Fenster>>> nurUnten(static_cast<std::size_t>(gruppen), std::vector<std::vector<Fenster>>(kTasten));
        std::vector<double> sigma(static_cast<std::size_t>(gruppen), 0.0), zahl(sigma);
        double laengstes = 0.0;
        for (const Fenster& p : pedal)
            if (p.von < sekunden) laengstes = std::max(laengstes, p.bis - p.von);
        for (std::size_t j = 0; j < static_cast<std::size_t>(kTasten); ++j)
        {
            const bool oben = 21 + static_cast<int>(j) >= ungedaempftAb;
            nurPedal[j] = oben ? offen[j] : pedal;
            if (oben)
                nurOben[j] = {{0.0, 1e9}};
            else
            {
                const auto g = j * static_cast<std::size_t>(gruppen) / static_cast<std::size_t>(ungedaempftAb - 21);
                nurUnten[g][j] = {{0.0, 1e9}};
                sigma[g] += std::log(1000.0) / modell.daempfS[j];
                zahl[g] += 1.0;
            }
        }
        const std::vector<Real> bezugR = modell.rechne(quellen, nurPedal, framesBus);
        double ohneGehalten = 0.0, eBezug = 0.0;
        for (std::size_t k = 0; k < bezugR.size(); ++k)
        {
            ohneGehalten += std::pow(static_cast<double>(sR[k]) - bezugR[k], 2);
            eBezug += static_cast<double>(bezugR[k]) * bezugR[k];
        }
        std::printf("Saiten gehaltener Tasten ausser dem Pedal: ihr Anteil %.1f dB unter dem ganzen Mitschwingen\n", -10.0 * std::log10(ohneGehalten / bezug));
        for (std::size_t g = 0; g < sigma.size(); ++g) sigma[g] /= zahl[g];
        const double lU = laengstes + 0.8, lO = 3.0;  // Pedalfenster und Ausklang unter dem Daempfer
        std::map<int, std::vector<std::vector<Real>>> hU;
        std::map<int, std::vector<Real>> hO;
        double x = jetzt();
        for (const Quelle& s : quellen)
            if (!hU.count(s.j))
            {
                for (const auto& lage : nurUnten) hU[s.j].push_back(modell.rechne({Quelle{s.j, 0, {1.0f}}}, lage, static_cast<std::int64_t>(lU * modell.r)));
                hO[s.j] = modell.rechne({Quelle{s.j, 0, {1.0f}}}, nurOben, static_cast<std::int64_t>(lO * modell.r));
            }
        const double zeitAntworten = jetzt() - x;
        std::vector<double> ausR(sR.size(), 0.0);
        double zeitFalten = 0.0, tonR = 0.0;
        std::set<std::string> schon;
        // das Pedal im Blockraster des Bezugs, sonst misst der Vergleich nur dessen Raster (21 ms)
        const auto imRaster = [&](double s) { return static_cast<std::int64_t>(std::ceil(s * modell.r / kBlock)) * kBlock; };
        const auto falteDazu = [&](const std::vector<double>& kraft, const std::vector<Real>& h, std::size_t start, std::int64_t zu, double rate) {
            const std::size_t lh = h.size() / 2, laenge = kraft.size() + lh - 1, nf2 = zweierpotenzAb(laenge);
            std::vector<double> z(nf2, 0.0);
            std::copy(kraft.begin(), kraft.end(), z.begin());
            std::vector<std::complex<double>> a(nf2 / 2 + 1), b(nf2 / 2 + 1);
            fft().vorwaerts(z, a);
            for (std::size_t c = 0; c < 2; ++c)
            {
                std::fill(z.begin(), z.end(), 0.0);
                for (std::size_t k = 0; k < lh; ++k) z[k] = h[2 * k + c];
                fft().vorwaerts(z, b);
                for (std::size_t k = 0; k < b.size(); ++k) b[k] *= a[k];
                fft().rueckwaerts(b, z);
                double g = 1.0;
                const double faktor = std::exp(-rate / modell.r);
                for (std::size_t k = 0; k < laenge && 2 * (start + k) + c < ausR.size(); ++k)
                {
                    if (static_cast<std::int64_t>(k) >= zu) g *= faktor;
                    if (g < 1e-4) break;
                    ausR[2 * (start + k) + c] += g * z[k];
                }
            }
        };
        for (std::size_t i = 0; i < noten.size(); ++i)
        {
            const Quelle& s = quellen[i];
            x = jetzt();
            const std::vector<double> ganz(s.kraft.begin(), s.kraft.end());
            falteDazu(ganz, hO[s.j], static_cast<std::size_t>(s.start), 1LL << 40, 0.0);
            for (const Fenster& p : pedal)
            {
                const std::int64_t von = std::max<std::int64_t>(0, imRaster(p.von) - s.start);
                const std::int64_t bis = std::min<std::int64_t>(static_cast<std::int64_t>(ganz.size()), imRaster(p.bis) - s.start);
                if (bis <= von) continue;
                const std::vector<double> teil(ganz.begin() + von, ganz.begin() + bis);
                for (std::size_t g = 0; g < sigma.size(); ++g)
                    falteDazu(teil, hU[s.j][g], static_cast<std::size_t>(s.start + von), imRaster(p.bis) - s.start - von, sigma[g]);
            }
            const double dt = jetzt() - x;
            if (schon.insert(name(noten[i], 1)).second)
            {
                zeitFalten += dt;
                tonR += static_cast<double>(ganz.size()) / modell.r + lO;
            }
        }
        double unterschied = 0.0, eAus = 0.0;
        for (std::size_t k = 0; k < bezugR.size(); ++k)
        {
            unterschied += std::pow(ausR[k] - bezugR[k], 2);
            eAus += ausR[k] * ausR[k];
        }
        std::printf("Weg Ton mit gemerkten Antworten, %d Lagen: %zu Tasten in %.2f s (%.1f s und %.1f s lang, %.1f MB), Faltungen %.3f s fuer %zu Toene\n",
                    gruppen, hU.size(), zeitAntworten, lU, lO, static_cast<double>(hU.size()) * (lU * gruppen + lO) * modell.r * 8.0 / 1048576.0, zeitFalten, schon.size());
        std::printf("   = %.3f s mit dem trockenen Ton wie heute, Faktor %.2f (ohne die Antworten), %.2f (mit ihnen); Speicher dazu %.1f MB bei Rate R, Faktor %.2f\n",
                    heute + zeitRunter + zeitFalten, (heute + zeitRunter + zeitFalten) / heute, (heute + zeitRunter + zeitFalten + zeitAntworten) / heute,
                    tonR * modell.r * 8.0 / 1048576.0, (tonS * kRate * 8.0 + tonR * modell.r * 8.0) / (tonS * kRate * 8.0));
        std::printf("   gegen die Summe ohne gehaltene Tasten: Fehler %.1f dB, Pegel %.2f dB\n", 10.0 * std::log10(unterschied / eBezug), 10.0 * std::log10(eAus / eBezug));
        std::printf("   Daempfer, Zeit bis −60 dB an 21, 45, 69, 88: %.3f %.3f %.3f %.3f s\n", modell.daempfS[0], modell.daempfS[24], modell.daempfS[48], modell.daempfS[67]);
    }
    if (argc > 5 && std::string(argv[5]) != "-")
    {
        const std::string z = argv[5];
        std::vector<float> beide(trocken);
        for (std::size_t k = 0; k < beide.size(); ++k) beide[k] += summe[k];
        float spitze = 0.0f;
        for (float v : beide) spitze = std::max(spitze, std::abs(v));
        const double g = 0.5 / spitze;
        wav(z + "/ohne.wav", trocken, g);
        wav(z + "/mit.wav", beide, g);
        wav(z + "/nur_mitschwingen.wav", summe, g);
    }
    return 0;
}
