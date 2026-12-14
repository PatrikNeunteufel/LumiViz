/**
 * Gemeinsam fuer die Proben K1-1 a (S275, Herleitung `2026-12-14_S275_herleitung_ff_periodisch.md`): der Zeitschritt des
 * Kerns `lipReed` (`Blech.cpp`, `simuliere`) fuer **eine gehaltene Note mit festem Blasdruck**, nachgestellt aus den
 * oeffentlichen Bausteinen (`Wellenschleife`, `ModalKern`, `Rohrausgang`) — ohne Vokaltrakt, Growl, Vibrato, Zug in
 * Bewegung. Ohne Schalter rechnet er Takt fuer Takt wie der Kern (Probe `k1_ursache`, Fall „gleich“). Dazu Schalter fuer
 * die Kandidaten der Ursache und der Abhilfe:
 *
 * - `betaFaktor`  Schmettern mal diesem Faktor (0 = lineares Rohr)
 * - `guete`       Guete der Lippe (≤ 0: die des Instruments)
 * - `kontaktSteife`, `kontaktGuete`  Lippen liegen an (H0 + y < 0): Rueckstellkraft mal (1 + kontaktSteife) auf die
 *                 Eindringtiefe, Guete beim Anliegen (Adachi & Sato 1996: Steife mal 4, Guete 3,0 → 0,5)
 * - `lippenFluss` der von der Lippe verdraengte Fluss U_L = b · d_L · dy/dt in den Kessel (Adachi & Sato 1996 Gl. 7),
 *                 d_L die wirksame Laenge der Lippe (m); 0 = ohne
 * - `bernoulli`   Anteil der Kraft des Drucks im Lippenkanal (Bernoulli) auf die Lippe: Kraft/µ = (Δp − bernoulli ·
 *                 Δp_Kanal)/µ … hier vereinfacht: die treibende Kraft mal (1 − bernoulli) bei offener Lippe
 * - `exakt`       die Lippe als Schwinger genau fuer stueckweise konstante Kraft integriert statt Euler
 * - `rauschen`    Turbulenzrauschen des Strahls: U mal (1 + rauschen · ξ), ξ weiss, bandbegrenzt (Tiefpass 1. Ordnung 3 kHz)
 *
 * Messung: Grundton (Median der stimmhaften Rahmen), Cent, Energie neben den Teiltoenen (wie `blech_ff_feld`), Pegel,
 * Schwerpunkt, staerkster Nebenton, Anteil der Periode mit geschlossener Lippe, groesste Oeffnung.
 */
#pragma once

#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentCore/Fft.hpp"

#include <complex>
#include <random>

namespace k1
{
using namespace probe;

struct Schalter
{
    double betaFaktor = 1.0;
    double guete = 0.0;
    double kontaktSteife = 0.0;
    double kontaktGuete = 0.0;
    double lippenFluss = 0.0;
    double bernoulli = 0.0;
    bool exakt = false;
    double rauschen = 0.0;
    double masseFaktor = 1.0;   ///< µ mal diesem Faktor
    double spaltFaktor = 1.0;   ///< Ruhespalt mal diesem Faktor
    double druckFaktor = 1.0;   ///< Blasdruck mal diesem Faktor (nach `druckPa`)
    // --- nur `rechne2` (Befund 2, „zu sauber“) ---
    double haltenS = 0.0;       ///< > 0: ab hier setzt der Druck in `absetzenS` ab (wie der Kern)
    double druckStreu = 0.0;    ///< Blasdruck mal (1 + druckStreu · x_P), x_P ein Ornstein-Uhlenbeck-Prozess (Varianz 1)
    double lippeStreu = 0.0;    ///< Lippenfrequenz mal (1 + lippeStreu · x_L)
    double streuEckHz = 5.0;    ///< Eckfrequenz der beiden Prozesse (Lorentz-Spektrum)
    double strahlRauschen = 0.0;///< Turbulenz am Spalt: Fluss mal (1 + strahlRauschen · ξ), ξ weiss mit Varianz 1 je Takt bei 48 kHz
    unsigned saat = 1;
};

struct Lauf
{
    std::vector<double> aus;     ///< abgestrahlter Druck in 1 m (Pa, vor Bezug)
    std::vector<double> y;       ///< Auslenkung der Lippe
    std::vector<double> kessel;  ///< Druck an der Lippe
    double h0 = 0.0;
};

/// Ein gehaltener Ton: Taste `note`, Lippe `lippe` (f_L / f_Ziel), Zusatzlaenge `zusatz`, Blasdruck `druckPa`, Lippe am
/// Anfang auf `anfang` · H0 (LR16 a).
inline Lauf rechne(const BlechSpiel& s, int note, double lippe, double zusatz, double druckPa, double anfang, double dauerS,
                   int rate, const Schalter& o = {})
{
    Lauf r;
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    r.aus.assign(static_cast<std::size_t>(frames), 0.0);
    r.y.assign(static_cast<std::size_t>(frames), 0.0);
    r.kessel.assign(static_cast<std::size_t>(frames), 0.0);
    const double fs = rate, dt = 1.0 / fs;
    const Luft luft;
    const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(s, rate);
    const bool modal = s.resonator == Resonator::Modal;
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
        schleife = std::make_unique<Wellenschleife>(vb->glied, vb->zu[0], s.bohrung.zylinderLaengeM + zusatz, rate, luft);
        if (vb->zusatzGanzM > 0.0) schleife->setzeZweitSatz(vb->ganz[0]);
        schleife->setzeZylinderLaenge(s.bohrung.zylinderLaengeM + zusatz);
        if (vb->zusatzGanzM > 0.0) schleife->setzeMischung(std::clamp(zusatz / vb->zusatzGanzM, 0.0, 1.0));
        schleife->setzeNichtlinear(betaWirksam(s, zusatz) * o.betaFaktor, s.schmetternEckHz);
    }
    const double fL = zieltonHz(s, note) * lippe;
    const double wL = 2.0 * std::numbers::pi * fL;
    const double h0 = ruhespalt(s, fL) * o.spaltFaktor;
    r.h0 = h0;
    const double guete = o.guete > 0.0 ? o.guete : s.lippeGuete;
    const double mu = s.lippeMasseJeFlaeche * o.masseFaktor;
    double y = anfang * h0, v = 0.0;
    std::mt19937_64 zufall(12345);
    std::normal_distribution<double> normal(0.0, 1.0);
    const double rauschPol = std::exp(-2.0 * std::numbers::pi * 3000.0 / fs);
    double rausch = 0.0;
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        const double druck = druckPa * o.druckFaktor * env;
        const double vorherRohr = modal ? kern->vorher() : schleife->vorher();
        const double d = modal ? kern->durchgriff() : schleife->durchgriff();
        const double h = std::max(0.0, h0 + y);
        double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        if (o.rauschen > 0.0)
        {
            rausch = rauschPol * rausch + (1.0 - rauschPol) * normal(zufall);
            kA *= std::max(0.0, 1.0 + o.rauschen * rausch * 8.0);  // 8: gleicht die Daempfung des Tiefpasses grob aus
        }
        // der von der Lippe verdraengte Fluss zaehlt zum Fluss in den Kessel: p = vorher + D·(U + U_L)
        const double uL = o.lippenFluss > 0.0 ? s.lippeBreiteM * o.lippenFluss * v : 0.0;
        const double x = druck - vorherRohr - d * uL;
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        const double pLippe = vorherRohr + d * (u + uL);
        // die Lippe
        const bool zu = h0 + y < 0.0;
        double kraft = dp / mu;
        if (!zu && o.bernoulli > 0.0) kraft *= 1.0 - o.bernoulli;
        double daempf = wL / guete;
        double rueck = wL * wL * y;
        if (zu)
        {
            if (o.kontaktSteife > 0.0) rueck += o.kontaktSteife * wL * wL * (y + h0);
            if (o.kontaktGuete > 0.0) daempf = wL * std::sqrt(1.0 + o.kontaktSteife) / o.kontaktGuete;
        }
        if (o.exakt && !(zu && o.kontaktSteife > 0.0))
        {
            // genau fuer konstante Kraft im Takt: y'' + 2a y' + w² (y − y∞) = 0
            const double a = 0.5 * daempf, w2 = wL * wL, yInf = kraft / w2;
            const double wd = std::sqrt(std::max(1e-12, w2 - a * a));
            const double e = std::exp(-a * dt), c = std::cos(wd * dt), sn = std::sin(wd * dt);
            const double q = y - yInf;
            const double qn = e * (q * c + (v + a * q) / wd * sn);
            const double vn = e * (v * c - (a * v + w2 * q) / wd * sn);
            y = yInf + qn;
            v = vn;
        }
        else
        {
            v += dt * (kraft - daempf * v - rueck);
            y += dt * v;
        }
        double abgestrahlt = 0.0;
        if (modal)
        {
            kern->nachher(u + uL);
            abgestrahlt = ausgang->schritt(u + uL);
        }
        else
            abgestrahlt = schleife->nachher(u + uL);
        r.aus[static_cast<std::size_t>(n)] = abgestrahlt;
        r.y[static_cast<std::size_t>(n)] = y;
        r.kessel[static_cast<std::size_t>(n)] = pLippe;
    }
    return r;
}

struct Mass
{
    bool ton = false;
    double hz = 0.0, cent = 0.0, neben = 0.0, dbPa = -300.0, schwerpunkt = 0.0;
    double nebenHz = 0.0, nebenDb = -300.0;  ///< staerkster Nebenton: Abstand zum naechsten Teilton, Pegel gegen den staerksten Teilton
    double zuAnteil = 0.0, oeffnung = 0.0;   ///< Anteil der Zeit mit geschlossener Lippe; groesste Oeffnung / H0
    double tief = 0.0;                       ///< groesste Eindringtiefe −(H0 + y) / H0
    double streuCent = 0.0, streuDb = 0.0;   ///< Streuung der Tonhoehe (10–90 %) und des Pegels (Rahmen 50 ms, max − min)
    double sdCent = 0.0, sdDb = 0.0;         ///< Standardabweichung der Tonhoehe (Rahmen 40 ms) und des Pegels (Rahmen 50 ms)
};

/// Misst die letzten `sekunden` eines Laufs (Vorgabe: die letzte Sekunde).
inline Mass miss(const Lauf& l, double zielHz, int rate, double sekunden = 1.0)
{
    Mass m;
    const std::size_t n = static_cast<std::size_t>(sekunden * rate);
    if (l.aus.size() < n) return m;
    std::vector<double> stueck(l.aus.end() - static_cast<std::ptrdiff_t>(n), l.aus.end());
    double e = 0.0;
    for (const double x : stueck) e += x * x;
    m.dbPa = 10.0 * std::log10(e / static_cast<double>(n) + 1e-30);
    std::size_t zu = 0;
    double ymax = -1e300, ymin = 1e300;
    for (std::size_t i = l.y.size() - n; i < l.y.size(); ++i)
    {
        if (l.h0 + l.y[i] <= 0.0) ++zu;
        ymax = std::max(ymax, l.y[i]);
        ymin = std::min(ymin, l.y[i]);
    }
    m.zuAnteil = static_cast<double>(zu) / static_cast<double>(n);
    m.oeffnung = (l.h0 + ymax) / l.h0;
    m.tief = -(l.h0 + ymin) / l.h0;
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, rate, 0.5 * zielHz, 2.0 * zielHz);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size() || m.dbPa < -60.0) return m;
    std::sort(hz.begin(), hz.end());
    const double f0 = hz[hz.size() / 2];
    m.hz = f0;
    m.cent = cent(f0, zielHz);
    m.streuCent = cent(hz[hz.size() * 9 / 10], hz[hz.size() / 10]);
    {
        double s1 = 0.0, s2 = 0.0;
        for (const double f : hz)
        {
            const double c = cent(f, f0);
            s1 += c;
            s2 += c * c;
        }
        const double k = static_cast<double>(hz.size());
        m.sdCent = std::sqrt(std::max(0.0, s2 / k - (s1 / k) * (s1 / k)));
    }
    m.ton = true;
    {
        const std::size_t rahmen = static_cast<std::size_t>(0.05 * rate);
        double lo = 1e300, hi = -1e300, s1 = 0.0, s2 = 0.0, k = 0.0;
        for (std::size_t a = 0; a + rahmen <= n; a += rahmen)
        {
            double er = 0.0;
            for (std::size_t i = a; i < a + rahmen; ++i) er += stueck[i] * stueck[i];
            const double db = 10.0 * std::log10(er / static_cast<double>(rahmen) + 1e-30);
            lo = std::min(lo, db);
            hi = std::max(hi, db);
            s1 += db;
            s2 += db * db;
            k += 1.0;
        }
        m.streuDb = hi - lo;
        m.sdDb = std::sqrt(std::max(0.0, s2 / k - (s1 / k) * (s1 / k)));
    }
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = stueck[i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().vorwaerts(x, X);
    const double breite = std::max(0.02 * f0, 4.0);
    double eT = 0.0, eN = 0.0, sf = 0.0, se = 0.0, spitzeT = 0.0, spitzeN = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * rate / static_cast<double>(n);
        const double hn = std::round(f / f0);
        const double p = std::norm(X[k]);
        const bool teil = hn >= 1.0 && std::abs(f - hn * f0) <= breite;
        (teil ? eT : eN) += p;
        if (f < 20000.0)
        {
            sf += f * p;
            se += p;
        }
        if (teil)
            spitzeT = std::max(spitzeT, p);
        else if (p > spitzeN)
        {
            spitzeN = p;
            m.nebenHz = f - std::max(1.0, hn) * f0;
        }
    }
    m.neben = 10.0 * std::log10(eN / std::max(eT, 1e-300) + 1e-30);
    m.nebenDb = 10.0 * std::log10(spitzeN / std::max(spitzeT, 1e-300) + 1e-30);
    m.schwerpunkt = se > 0.0 ? sf / se / f0 : 0.0;
    return m;
}

/// Die gestimmten Groessen einer Taste bei Expression e aus dem Spiel.
struct Stelle
{
    double lippe = 1.0, zusatz = 0.0, druck = 0.0, anfang = 0.0, schwelle = 0.0;
};

inline Stelle stelle(const BlechSpiel& s, int note, double e)
{
    BlechAnschlag a;
    a.kette = {{0.0, note, zieltonHz(s, note)}};
    a.expression = e;
    const BlechSteuerung st = steuerungAus(s, a);
    Stelle r;
    r.lippe = st.lippeJeNote.front();
    r.zusatz = st.zusatz.front();
    r.anfang = st.lippeAnfang;
    r.druck = blasdruck(s, note, e);
    r.schwelle = blasdruck(s, note, 0.0) / s.ppFaktor;
    return r;
}

}  // namespace k1
