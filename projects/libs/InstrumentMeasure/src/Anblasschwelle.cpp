/**
 * @file Anblasschwelle.cpp
 * @brief Pruefstand Anblasschwelle am Kern `lipReed` (Herleitung im Kopf von `Anblasschwelle.hpp`)
 */
#include "InstrumentMeasure/Anblasschwelle.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"
#include "InstrumentModels/gemeinsam/Wellenschleife.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>

namespace lumi::messung
{

using core_models::Complex;
using core_models::blech::BlechAnschlag;
using core_models::blech::BlechInnen;
using core_models::blech::BlechSpiel;
using core_models::blech::BlechSteuerung;

namespace
{

constexpr double kPi = std::numbers::pi;

// Kern im Zeitbereich: Anstieg, zwei Fenster, Dauer (s). Am Alphorn waechst die Schwingung knapp ueber der Schwelle nur
// mit σ ≈ 1–3 1/s (Posaune 10–14): die Fenster liegen 0,9 s auseinander
constexpr double kAnstiegS = 0.1;
constexpr double kFenster1Von = 0.30, kFenster1Bis = 0.60;
constexpr double kFenster2Von = 1.20, kFenster2Bis = 1.50;
constexpr int kRate = 48000;

/// Effektivwert und Spitze–Spitze um die Ausgleichsgerade (der Gleichdruck setzt sich langsam), Mittelwert, Ton aus den
/// steigenden Nulldurchgaengen um die Gerade.
struct Fenster
{
    double rms = 0.0, spitzeSpitze = 0.0, mittel = 0.0, hz = 0.0;
};

Fenster miss(const std::vector<double>& x, double vonS, double bisS)
{
    Fenster f;
    const auto von = static_cast<std::size_t>(vonS * kRate), bis = std::min(x.size(), static_cast<std::size_t>(bisS * kRate));
    if (bis <= von + 2) return f;
    // die Ausgleichsgerade ueber dem Index relativ zur Mitte
    const double anzahl = static_cast<double>(bis - von), mitte = 0.5 * (anzahl - 1.0);
    double summe = 0.0, summeTx = 0.0, summeTt = 0.0;
    for (std::size_t i = von; i < bis; ++i)
    {
        const double t = static_cast<double>(i - von) - mitte;
        summe += x[i];
        summeTx += t * x[i];
        summeTt += t * t;
    }
    f.mittel = summe / anzahl;
    const double steigung = summeTt > 0.0 ? summeTx / summeTt : 0.0;
    const auto rest = [&](std::size_t i) { return x[i] - f.mittel - steigung * (static_cast<double>(i - von) - mitte); };
    double q = 0.0, lo = 1e300, hi = -1e300;
    double erster = -1.0, letzter = -1.0;
    int durchgaenge = 0;
    for (std::size_t i = von; i < bis; ++i)
    {
        const double w = rest(i);
        q += w * w;
        lo = std::min(lo, w);
        hi = std::max(hi, w);
        if (i > von)
        {
            const double v = rest(i - 1);
            if (v < 0.0 && w >= 0.0)
            {
                const double t = (static_cast<double>(i - 1) + v / (v - w)) / kRate;
                if (erster < 0.0) erster = t;
                letzter = t;
                ++durchgaenge;
            }
        }
    }
    f.rms = std::sqrt(q / static_cast<double>(bis - von));
    f.spitzeSpitze = hi - lo;
    if (durchgaenge >= 3 && letzter > erster) f.hz = (durchgaenge - 1) / (letzter - erster);
    return f;
}

/// Ein Lauf des Kerns mit fester Lippe und festem Druck; der Druck im Kessel je Frame.
bool rechneKessel(const BlechSpiel& s, double lippeHz, double zusatzM, double druckPa, double anblasS, double dauerS,
                  std::vector<double>& kessel, BlechInnen* aussen = nullptr)
{
    BlechSpiel t = s;
    if (anblasS > 0.0) t.anblasS = anblasS;
    BlechAnschlag a;
    // eine spielbare Taste; die Lippe steht mit dem Verhaeltnis 1 auf `lippeHz`
    a.kette = {{0.0, s.tasten.empty() ? s.noteMin : s.tasten.front().note, lippeHz}};
    a.expression = 0.0;
    a.haltenS = aussen != nullptr ? dauerS : dauerS + 1.0;
    a.rate = kRate;
    const BlechSteuerung st{{1.0}, {zusatzM}, druckPa};
    BlechInnen innen;
    innen.kesselMerken = aussen == nullptr;
    std::vector<float> mono;
    core_models::blech::rechneBlechTonGesteuert(t, a, st, mono, static_cast<std::int64_t>(std::llround(dauerS * kRate)), &innen);
    kessel = std::move(innen.kessel);
    if (aussen != nullptr) *aussen = std::move(innen);
    for (const double w : kessel)
        if (!std::isfinite(w)) return false;
    return true;
}

}  // namespace

LippeLinear lippeAus(const BlechSpiel& s)
{
    LippeLinear l;
    l.masseJeFlaeche = s.lippeMasseJeFlaeche;
    l.masseBeiHz = s.lippeMasseBeiHz;
    l.masseExponent = s.lippeMasseExponent;
    l.guete = s.lippeGuete;
    l.breiteM = s.lippeBreiteM;
    l.spaltM = s.lippeSpaltM;
    // LR25 a: H0 = H_ref·(f_L/f_ref)^k = (H_ref·f_ref^(−k))·f_L^k
    if (s.lippeSpaltBeiHz > 0.0)
    {
        l.spaltMalHz = s.lippeSpaltExponent == -1.0 ? s.lippeSpaltM * s.lippeSpaltBeiHz : s.lippeSpaltM * std::pow(s.lippeSpaltBeiHz, -s.lippeSpaltExponent);
        l.spaltExponent = -s.lippeSpaltExponent;
    }
    l.querStaerke = s.lippeQuerStaerke;
    l.querVerhaeltnis = s.lippeQuerVerhaeltnis;
    l.querGuete = s.lippeQuerGuete;
    l.querBeiHz = s.lippeQuerBeiHz;
    l.querExponent = s.lippeQuerExponent;
    l.querHoechstens = s.lippeQuerHoechstens;
    l.querRundung = s.lippeQuerRundung;
    l.luft = s.luft();
    return l;
}

AdmittanzRaster rasterAus(const std::function<Complex(double)>& z, double vonHz, double bisHz, double schrittHz, double gleichZ)
{
    AdmittanzRaster r;
    r.vonHz = vonHz;
    r.schrittHz = schrittHz;
    r.gleichZ = gleichZ;
    const auto n = static_cast<std::size_t>(std::floor((bisHz - vonHz) / schrittHz + 1e-9)) + 1;
    r.y.resize(n);
    for (std::size_t i = 0; i < n; ++i) r.y[i] = 1.0 / z(vonHz + static_cast<double>(i) * schrittHz);
    return r;
}

AdmittanzRaster rasterDerBohrung(const BlechSpiel& s, double zusatzM, double bisHz, double schrittHz)
{
    const core_models::Luft luft = s.luft();
    const core_models::Bohrung b = core_models::blech::ganzeBohrung(s, zusatzM);
    return rasterAus([&](double hz) { return core_models::eingangsImpedanz(b, hz, luft); }, 15.0, bisHz, schrittHz, 0.0);
}

std::vector<ImpedanzSpitze> spitzenAus(const AdmittanzRaster& r)
{
    std::vector<ImpedanzSpitze> sp;
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), b = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (b > a && b >= d)
        {
            const double v = 0.5 * (a - d) / (a - 2.0 * b + d);
            sp.push_back({r.vonHz + (static_cast<double>(i) + v) * r.schrittHz, b});
        }
    }
    return sp;
}

Schwelle schwelleBei(const AdmittanzRaster& r, const LippeLinear& l, double lippeHz)
{
    const core_models::Luft& luft = l.luft;
    const double wl = 2.0 * kPi * lippeHz;
    // 34m-10g-2b: die Masse als Gesetz ueber der Lippenfrequenz (ohne Gesetz der feste Wert, Bit fuer Bit)
    const double mu = l.masseBeiHz > 0.0 && l.masseExponent != 0.0 ? l.masseJeFlaeche * std::pow(lippeHz / l.masseBeiHz, l.masseExponent)
                                                                  : l.masseJeFlaeche;
    const double hRuhe = l.spaltMalHz <= 0.0         ? l.spaltM
                         : l.spaltExponent == 1.0 ? l.spaltMalHz / lippeHz
                                                  : l.spaltMalHz * std::pow(lippeHz, -l.spaltExponent);
    // 34m-10g: die zweite Schwingung schliesst mit dem Druck ueber der Lippe (statisch −a2 · Δp / (µ w2²))
    const bool quer = l.querStaerke > 0.0;
    // 34m-10g-2e (LQ1 a): a2 als Gesetz ueber der Lippenfrequenz (ohne Gesetz der feste Wert)
    const double a2 = l.querBeiHz > 0.0
                          ? core_models::blech::querGesetz(l.querStaerke, l.querBeiHz, l.querExponent, l.querHoechstens, l.querRundung, lippeHz)
                          : l.querStaerke;
    const double w2 = wl * l.querVerhaeltnis;
    const auto ruhe = [&](double pm) {
        const double h = hRuhe + pm / (mu * wl * wl);
        return quer ? h - a2 * pm / (mu * w2 * w2) : h;
    };
    const auto gleichgewicht = [&](double pm, double& h0, double& druck) {
        h0 = ruhe(pm);
        druck = pm + r.gleichZ * l.breiteM * h0 * std::sqrt(2.0 * pm / luft.dichte);
    };
    Schwelle beste;
    bool hatVor = false;
    double fVor = 0.0, pmVor = 0.0, hzVor = 0.0;
    const auto i0 = static_cast<std::size_t>(std::max(0.0, std::ceil((lippeHz - r.vonHz) / r.schrittHz)));
    for (std::size_t i = i0; i < r.y.size(); ++i)
    {
        const double hz = r.vonHz + static_cast<double>(i) * r.schrittHz;
        if (hz > 2.5 * lippeHz) break;
        const Complex y = r.y[i];
        const double om = 2.0 * kPi * hz;
        const double d = (wl * wl - om * om) * (wl * wl - om * om) + (om * wl / l.guete) * (om * wl / l.guete);
        double imG = -(om * wl / l.guete) / d / mu, reG = (wl * wl - om * om) / d / mu;
        if (quer)
        {
            const double d2 = (w2 * w2 - om * om) * (w2 * w2 - om * om) + (om * w2 / l.querGuete) * (om * w2 / l.querGuete);
            imG -= a2 * (-(om * w2 / l.querGuete) / d2 / mu);
            reG -= a2 * ((w2 * w2 - om * om) / d2 / mu);
        }
        // A = −Im(Y) / Im(K) muss positiv sein: mit einer Schwingung nur bei nachgiebiger Last (Im Y > 0)
        if (quer ? (imG == 0.0 || -y.imag() / imG <= 0.0) : y.imag() <= 0.0)
        {
            hatVor = false;
            continue;
        }
        const double a = -y.imag() / imG;
        const double pm = 0.5 * luft.dichte * (a / l.breiteM) * (a / l.breiteM);
        const double h0 = ruhe(pm);
        if (h0 <= 0.0)
        {
            hatVor = false;
            continue;
        }
        const double b = l.breiteM * h0 / std::sqrt(2.0 * luft.dichte * pm);
        const double f = y.real() + a * reG + b;
        if (hatVor && (f > 0.0) != (fVor > 0.0))
        {
            const double t = fVor / (fVor - f);
            const double p = pmVor + t * (pm - pmVor);
            double hGleich = 0.0, druck = 0.0;
            gleichgewicht(p, hGleich, druck);
            if (beste.druckPa == 0.0 || druck < beste.druckPa) beste = {druck, hzVor + t * (hz - hzVor), lippeHz, hGleich};
        }
        hatVor = true;
        fVor = f;
        pmVor = pm;
        hzVor = hz;
    }
    return beste;
}

std::vector<SchwelleDerSpitze> schwelleJeSpitze(const AdmittanzRaster& r, const LippeLinear& l, double lippeVonHz, double lippeBisHz)
{
    const std::vector<ImpedanzSpitze> sp = spitzenAus(r);
    std::vector<SchwelleDerSpitze> je(sp.size());
    for (std::size_t n = 0; n < sp.size(); ++n) je[n].spitze = sp[n];
    if (sp.empty()) return je;
    for (double fl = lippeVonHz; fl < lippeBisHz; fl *= 1.005)
    {
        const Schwelle s = schwelleBei(r, l, fl);
        if (s.druckPa <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < sp.size() && sp[n + 1].hz < s.hz) ++n;
        if (sp[n].hz > s.hz) continue;
        if (je[n].schwelle.druckPa == 0.0 || s.druckPa < je[n].schwelle.druckPa) je[n].schwelle = s;
    }
    return je;
}

Complex SchleifenImpedanz::bei(double hz) const
{
    if (z.size() < 2 || binHz <= 0.0) return {};
    const double k = std::clamp(hz / binHz, 0.0, static_cast<double>(z.size() - 1));
    const auto i = std::min(static_cast<std::size_t>(k), z.size() - 2);
    const double t = k - static_cast<double>(i);
    return z[i] + t * (z[i + 1] - z[i]);
}

SchleifenImpedanz schleifenImpedanz(const BlechSpiel& s, double zusatzM, int rate)
{
    // die Filter bzw. Pole sind fuer 48 kHz vorbereitet (`bereite`)
    (void)rate;
    BlechSpiel t = s;
    const core_models::Luft luft = t.luft();
    if (!t.vorbereitet) core_models::blech::bereite(t);
    const core_models::blech::BlechVorbereitet& vb = *t.vorbereitet;
    const bool modal = t.resonator == core_models::blech::Resonator::Modal;
    std::unique_ptr<core_models::Wellenschleife> schleife;
    std::unique_ptr<core_models::ModalKern> kernModal;
    if (modal)
        kernModal = std::make_unique<core_models::ModalKern>(vb.impedanz);
    else
    {
        schleife = std::make_unique<core_models::Wellenschleife>(vb.glied, vb.zu.front(), t.bohrung.zylinderLaengeM + zusatzM, kRate, luft);
        if (vb.zusatzGanzM > 0.0)
        {
            schleife->setzeZweitSatz(vb.ganz.front());
            schleife->setzeMischung(std::clamp(zusatzM / vb.zusatzGanzM, 0.0, 1.0));
        }
    }
    constexpr std::size_t kMessen = std::size_t{1} << 17;
    constexpr std::size_t kFft = std::size_t{1} << 19;
    std::vector<double> h(kFft, 0.0);
    double gesamt = 0.0, spaet = 0.0;
    for (std::size_t n = 0; n < kMessen; ++n)
    {
        // der Druck an der Lippe auf einen Fluss-Impuls von 1 m³/s in einem Takt (linear)
        const double u = n == 0 ? 1.0 : 0.0;
        if (modal)
        {
            h[n] = kernModal->vorher() + kernModal->durchgriff() * u;
            kernModal->nachher(u);
        }
        else
        {
            h[n] = schleife->vorher() + schleife->durchgriff() * u;
            (void)schleife->nachher(u);
        }
        gesamt += h[n] * h[n];
        if (n >= kMessen - kMessen / 8) spaet += h[n] * h[n];
    }
    const int rateKern = kRate;
    SchleifenImpedanz z;
    z.rate = rateKern;
    z.binHz = static_cast<double>(rateKern) / static_cast<double>(kFft);
    z.abgeklungen = std::isfinite(gesamt) && spaet <= 1e-8 * gesamt;
    z.z.resize(kFft / 2 + 1);
    core_models::fft().forward(h, z.z);
    z.gleichZ = z.z.front().real();
    return z;
}

std::vector<double> kesselVerlauf(const BlechSpiel& s, double lippeHz, double zusatzM, double druckPa, double dauerS)
{
    std::vector<double> kessel;
    (void)rechneKessel(s, lippeHz, zusatzM, druckPa, kAnstiegS, dauerS, kessel);
    return kessel;
}

KernLauf kernLauf(const BlechSpiel& s, double lippeHz, double zusatzM, double druckPa)
{
    KernLauf l;
    std::vector<double> kessel;
    l.endlich = rechneKessel(s, lippeHz, zusatzM, druckPa, kAnstiegS, kFenster2Bis, kessel);
    if (!l.endlich) return l;
    const Fenster a = miss(kessel, kFenster1Von, kFenster1Bis), b = miss(kessel, kFenster2Von, kFenster2Bis);
    // unter 1e-9 des Blasdrucks steht nur noch Rundungsrauschen: das Fenster gilt als abgeklungen
    const double boden = 1e-9 * std::max(1.0, druckPa);
    if (b.rms <= boden)
        l.wachstum = -1e3;
    else
        l.wachstum = std::log(b.rms / std::max(a.rms, boden)) / (kFenster2Von - kFenster1Von);
    l.schwankung = b.spitzeSpitze / std::max(1.0, druckPa);
    l.hz = b.hz;
    l.kesselMittel = b.mittel;
    return l;
}

namespace
{

/// Der kleinste Druck zwischen `vonPa` und `bisPa`, bei dem `ueber` gilt: zuerst ein Raster in ln P (ueber der Schwelle
/// kann das Schwingen bei hohem Druck wieder verloeschen — die Lippe steht dann weit offen), dann Halbierung zwischen dem
/// letzten Punkt darunter und dem ersten darueber. `ueber` gibt den Ton zurueck (0, wo er nicht gemessen wird).
template <typename Ueber>
KernSchwelle sucheSchwelle(double vonPa, double bisPa, int raster, int schritte, Ueber ueber)
{
    KernSchwelle k;
    const double lv = std::log(vonPa), lb = std::log(bisPa);
    double hz = 0.0;
    int erster = -1;
    for (int i = 0; i < raster && erster < 0; ++i)
        if (ueber(std::exp(lv + (lb - lv) * i / (raster - 1)), hz)) erster = i;
    if (erster < 0) return k;
    if (erster == 0)
    {
        k.druckPa = vonPa;
        k.hz = hz;
        k.unterVon = true;
        return k;
    }
    double lo = lv + (lb - lv) * (erster - 1) / (raster - 1), hi = lv + (lb - lv) * erster / (raster - 1);
    for (int i = 0; i < schritte; ++i)
    {
        const double m = 0.5 * (lo + hi);
        double h = 0.0;
        if (ueber(std::exp(m), h))
        {
            hi = m;
            hz = h;
        }
        else
            lo = m;
    }
    k.druckPa = std::exp(0.5 * (lo + hi));
    k.hz = hz;
    return k;
}

constexpr int kRaster = 13;

}  // namespace

KernSchwelle kernSchwelle(const BlechSpiel& s, double lippeHz, double zusatzM, double vonPa, double bisPa, int schritte)
{
    return sucheSchwelle(vonPa, bisPa, kRaster, schritte, [&](double p, double& hz) {
        const KernLauf l = kernLauf(s, lippeHz, zusatzM, p);
        hz = l.hz;
        return l.ueberSchwelle();
    });
}

KernSchwelle stimmerSchwelle(const BlechSpiel& s, double lippeHz, double zusatzM, double vonPa, double bisPa, int schritte)
{
    return sucheSchwelle(vonPa, bisPa, kRaster, schritte, [&](double p, double& hz) {
        hz = 0.0;
        std::vector<double> kessel;
        BlechInnen innen;
        if (!rechneKessel(s, lippeHz, zusatzM, p, 0.0, 0.4, kessel, &innen)) return false;
        const double schwankung = innen.kesselMax > innen.kesselMin ? (innen.kesselMax - innen.kesselMin) / std::max(1.0, innen.druckMax) : 0.0;
        return std::isfinite(schwankung) && schwankung >= 0.3;
    });
}

}  // namespace lumi::messung
