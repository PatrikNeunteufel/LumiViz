/**
 * Gemeinsam fuer die Proben 34m-10g (S286, LB1 a; Herleitung `2026-12-18_S286_herleitung_lippe_biegung.md`): das gestimmte
 * Instrument aus `werte/blech_ic.txt` (alle Kurven der Datei), der Zeitschritt des Kerns `lipReed` (`Blech.cpp`,
 * `simuliere`) fuer **eine gehaltene Note mit festem Blasdruck und einem Versatz der Lippe in Cent ueber die Zeit**,
 * nachgestellt aus den oeffentlichen Bausteinen (wie `2026-12-14_S275_k1_gemein.hpp`), und die Messung je Fenster.
 *
 * Schalter der Kandidaten (alle 0 = wie der Kern):
 * - `schwenkM`     der von der Lippe verdraengte Fluss U_sw = b · d · dy/dt in den Kessel (Adachi & Sato 1996 Gl. 7;
 *                  Boutin, Smith & Wolfe 2020 „sweeping flow“), d = `schwenkM` die wirksame Tiefe der Lippe
 * - `einwaerts`    Anteil der Kraft, der die Lippe schliesst statt oeffnet: Kraft/µ = (1 − einwaerts) · Δp/µ −
 *                  einwaerts · p_Kessel-Anteil … hier: die treibende Kraft (Δp − 2 · einwaerts · Δp)/µ, also bei 1 eine
 *                  rein einwaerts schlagende Lippe (Δp schliesst)
 * - `bernoulli`    Kraft des Drucks im Kanal: zusaetzlich −bernoulli · ½ρ(u/(b·h))² je Flaeche (schliesst bei Fluss)
 * - `guete`        Guete der Lippe (≤ 0: die des Instruments)
 * - `spaltFest`    der Ruhespalt folgt dem Versatz nicht (bleibt der der gestimmten Lippe)
 * - `druckJeCent`  der Blasdruck folgt dem Versatz: P mal 2^(druckJeCent · cent / 1200)
 */
#pragma once

#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Anblasschwelle.hpp"
#include "InstrumentMeasure/Bausteine.hpp"
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"
#include "InstrumentModels/blech/Bohrungen.hpp"
#include "InstrumentModels/gemeinsam/Dynamik.hpp"
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace lippe
{
using namespace lumi::kern;
using namespace lumi::kern::blech;

inline double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

inline double ausHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

/// Die Werte eines Instruments mit allen Kurven der Bezugsdatei (Bezug 1).
inline Werte gestimmteWerte(const std::string& datei, const std::string& instrument)
{
    std::map<std::string, std::vector<NotenWert>> kurven;
    std::ifstream f(datei);
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, name;
        z >> art >> name;
        if (art != "kurve" || name != instrument) continue;
        std::string welche, hex;
        int note = 0;
        z >> welche >> note >> hex;
        kurven[welche].push_back(NotenWert{note, ausHex(hex)});
    }
    const Vorlage* v = nullptr;
    for (const Vorlage& x : vorlagen())
        if (x.name == instrument) v = &x;
    Werte w = werteVon(*v);
    for (const auto& [n, punkte] : kurven)
    {
        Kurve k;
        k.punkte = punkte;
        k.belegkraft = Belegkraft::Rechnung;
        w.setze(n, k);
    }
    w.setze(std::string(kBezug), 1.0);
    const std::vector<std::string> fehler = richteWerte(kernTyp().tafel, w);
    if (!fehler.empty()) std::fprintf(stderr, "richteWerte: %s\n", fehler.front().c_str());
    return w;
}

struct Schalter
{
    double schwenkM = 0.0;
    double einwaerts = 0.0;
    double bernoulli = 0.0;
    double guete = 0.0;
    bool spaltFest = false;
    double druckJeCent = 0.0;
    double betaFaktor = 1.0;
    /// eine zweite Schwingung der Lippe quer zum Strom (Strecken; Adachi & Sato 1995 F_Bernoulli, Cullen u. a. 2000
    /// „inward“): y2'' + (w2/Q2) y2' + w2² y2 = quer · p_Kessel / µ mit w2 = querVerh · w_L; Spalt H0 + y + y2. 0 = ohne
    double quer = 0.0, querVerh = 1.2, querGuete = 0.0;
    bool querEinwaerts = false;
    double druckFaktor = 1.0;  ///< Blasdruck mal diesem Faktor
};

struct Lauf
{
    std::vector<double> aus;     ///< abgestrahlter Druck in 1 m (Pa, vor Bezug)
    std::vector<double> kessel;  ///< Druck an der Lippe
    std::vector<double> y;
    int rate = 48000;
};

/// Die gestimmten Groessen einer Taste bei Expression e.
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

/// Ein gehaltener Ton: die Lippe bei `st.lippe` mal 2^(centBei(t)/1200).
inline Lauf rechne(const BlechSpiel& s, int note, const Stelle& st, const std::function<double(double)>& centBei, double dauerS,
                   int rate, const Schalter& o = {})
{
    Lauf r;
    r.rate = rate;
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    r.aus.assign(static_cast<std::size_t>(frames), 0.0);
    r.kessel.assign(static_cast<std::size_t>(frames), 0.0);
    r.y.assign(static_cast<std::size_t>(frames), 0.0);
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
        schleife = std::make_unique<Wellenschleife>(vb->glied, vb->zu[0], s.bohrung.zylinderLaengeM + st.zusatz, rate, luft);
        if (vb->zusatzGanzM > 0.0) schleife->setzeZweitSatz(vb->ganz[0]);
        schleife->setzeZylinderLaenge(s.bohrung.zylinderLaengeM + st.zusatz);
        if (vb->zusatzGanzM > 0.0) schleife->setzeMischung(std::clamp(st.zusatz / vb->zusatzGanzM, 0.0, 1.0));
        schleife->setzeNichtlinear(betaWirksam(s, st.zusatz) * o.betaFaktor, s.schmetternEckHz);
    }
    const double ziel = zieltonHz(s, note);
    const double guete = o.guete > 0.0 ? o.guete : s.lippeGuete;
    const double mu = s.lippeMasseJeFlaeche;
    const double h00 = ruhespalt(s, ziel * st.lippe * std::exp2(centBei(0.0) / 1200.0));
    const double hFest = ruhespalt(s, ziel * st.lippe);
    double y = st.anfang * (o.spaltFest ? hFest : h00), v = 0.0;
    double y2 = 0.0, v2 = 0.0;
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double c = centBei(t);
        const double fL = ziel * st.lippe * std::exp2(c / 1200.0);
        const double wL = 2.0 * std::numbers::pi * fL;
        const double h0 = o.spaltFest ? hFest : ruhespalt(s, fL);
        const double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        const double druck = st.druck * o.druckFaktor * std::exp2(o.druckJeCent * c / 1200.0) * env;
        const double vorherRohr = modal ? kern->vorher() : schleife->vorher();
        const double d = modal ? kern->durchgriff() : schleife->durchgriff();
        const double h = std::max(0.0, h0 + y + y2);
        const double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        const double uSw = o.schwenkM > 0.0 ? s.lippeBreiteM * o.schwenkM * v : 0.0;
        const double x = druck - vorherRohr - d * uSw;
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
        const double pLippe = vorherRohr + d * (u + uSw);
        double kraft = dp * (1.0 - 2.0 * o.einwaerts);
        if (o.bernoulli > 0.0 && h > 1e-7)
        {
            const double vk = u / (s.lippeBreiteM * h);
            kraft -= o.bernoulli * 0.5 * luft.dichte * vk * vk;
        }
        v += dt * (kraft / mu - wL / guete * v - wL * wL * y);
        y += dt * v;
        if (o.quer > 0.0)
        {
            const double w2 = wL * o.querVerh;
            // querEinwaerts: getrieben wie bei Cullen u. a. 2000 (Tab. B, 1/µ_L2 < 0) vom Druck ueber der Lippe, der schliesst
            const double treibt = o.querEinwaerts ? -dp : pLippe;
            v2 += dt * (o.quer * treibt / mu - w2 / (o.querGuete > 0.0 ? o.querGuete : guete) * v2 - w2 * w2 * y2);
            y2 += dt * v2;
        }
        double abgestrahlt = 0.0;
        if (modal)
        {
            kern->nachher(u + uSw);
            abgestrahlt = ausgang->schritt(u + uSw);
        }
        else
            abgestrahlt = schleife->nachher(u + uSw);
        r.aus[static_cast<std::size_t>(n)] = abgestrahlt;
        r.kessel[static_cast<std::size_t>(n)] = pLippe;
        r.y[static_cast<std::size_t>(n)] = y;
    }
    return r;
}

/// Ein Fenster eines Laufs: Tonhoehe (Median der stimmhaften Rahmen, YIN am Kessel 0,35 … 3 mal Ziel), ob er steht, Pegel
/// des abgestrahlten Schalls (dB re 1 Pa², vor Bezug) und des Kessels.
struct Fenster
{
    bool ton = false;
    double hz = 0.0, db = -300.0, kesselDb = -300.0, streuCent = 0.0;
};

inline Fenster miss(const Lauf& l, double vonS, double bisS, double zielHz)
{
    Fenster m;
    const auto a = static_cast<std::size_t>(vonS * l.rate), b = std::min(l.aus.size(), static_cast<std::size_t>(bisS * l.rate));
    if (b <= a + 100) return m;
    double e = 0.0, ek = 0.0, mk = 0.0;
    for (std::size_t i = a; i < b; ++i) mk += l.kessel[i];
    mk /= static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i)
    {
        e += l.aus[i] * l.aus[i];
        ek += (l.kessel[i] - mk) * (l.kessel[i] - mk);
    }
    m.db = 10.0 * std::log10(e / static_cast<double>(b - a) + 1e-30);
    m.kesselDb = 10.0 * std::log10(ek / static_cast<double>(b - a) + 1e-30);
    const std::vector<double> stueck(l.kessel.begin() + static_cast<std::ptrdiff_t>(a), l.kessel.begin() + static_cast<std::ptrdiff_t>(b));
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, l.rate, 0.35 * zielHz, 3.0 * zielHz);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size() || hz.empty()) return m;
    std::sort(hz.begin(), hz.end());
    m.hz = hz[hz.size() / 2];
    m.streuCent = cent(hz[hz.size() * 9 / 10], hz[hz.size() / 10]);
    m.ton = true;
    return m;
}

/// Das Raster der Impedanz, die die Lippe im Kern sieht.
inline lumi::messung::AdmittanzRaster rasterImKern(const BlechSpiel& s, double zusatz, double bisHz)
{
    const lumi::messung::SchleifenImpedanz z = lumi::messung::schleifenImpedanz(s, zusatz);
    return lumi::messung::rasterAus([&](double hz) { return z.bei(hz); }, 15.0, bisHz, 0.1, z.gleichZ);
}

}  // namespace lippe
