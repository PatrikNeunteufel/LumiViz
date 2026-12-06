// S245: Ursache des NaN am Alphorn (IC-Vorlage Klasse 7) eingrenzen. Bau: 2026-12-06_S245_bau.bat.
//
// E1 das Filter der Reflexion je Instrument: Laenge, Energie in den ersten 2048 Takten gegen die volle Antwort (16384),
//    Summe (= R bei 0 Hz), groesstes |R(f)| des gekuerzten und des vollen Filters.
// E2 die Schleife allein (Rohrschleife, linear, kein Lippenventil): ein Stoss Fluss, danach 0 — waechst |p| im Kessel?
//    mit dem Filter der Vorlage (2048) und mit dem vollen (16384).
// E3 Alphorn F#2 und A2 bei mf: Hebel einzeln — ohne Schmettern, Lippe 0,9, Druck 2000 Pa fest, volles Filter.
#include "gemeinsam/Fft.hpp"
#include "gemeinsam/Rohrschleife.hpp"
#include "gemeinsam/Werkzeug.hpp"
#include "klassen/07_lippe_rohr/Blech.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <memory>
#include <numbers>
#include <vector>

using namespace ic;
using namespace ic::blech;

namespace
{

constexpr int kRate = 48000;

double hzVon(int n)
{
    return 440.0 * std::exp2((n - 69) / 12.0);
}

/// |H(f)| hoechstens ueber f bis 5 kHz (direkte DFT auf 1-Hz-Raster) und Ort der Spitze.
std::pair<double, double> groesstesR(const std::vector<double>& h)
{
    double best = 0.0, wo = 0.0;
    for (double f = 0.0; f <= 5000.0; f += 1.0)
    {
        std::complex<double> s = 0.0;
        const double w = -2.0 * std::numbers::pi * f / kRate;
        for (std::size_t i = 0; i < h.size(); ++i) s += h[i] * std::polar(1.0, w * static_cast<double>(i));
        if (std::abs(s) > best)
        {
            best = std::abs(s);
            wo = f;
        }
    }
    return {best, wo};
}

SchleifenFilter filterMit(const BlechSpiel& s, std::size_t laengeMax)
{
    return schleifenFilter(s.rest, s.zylinderRadiusM, s.zylinderGrundM + 0.5 * s.zugMaxM, kRate, Luft{}, laengeMax);
}

/// Groesstes |p| im Kessel je 0,1 s ueber `sekunden` nach einem Stoss Fluss (linear, ohne Lippe).
void stoss(const BlechSpiel& s, const SchleifenFilter& f, const char* was)
{
    Rohrschleife r(f, s.kesselM3, s.zylinderGrundM, kRate, Luft{});
    r.setzeNichtlinear(0.0);
    std::printf("E2 %s %s: max|p_Kessel| je 0,1 s:", s.name.c_str(), was);
    double m = 0.0;
    for (int n = 0; n < 2 * kRate; ++n)
    {
        r.schritt(n == 0 ? 1e-4 : 0.0);
        m = std::max(m, std::abs(r.kesselDruck()));
        if ((n + 1) % (kRate / 10) == 0)
        {
            std::printf(" %.3g", m);
            m = 0.0;
        }
    }
    std::printf("\n");
}

long ersterNichtEndlich(const std::vector<float>& t)
{
    for (std::size_t i = 0; i < t.size(); ++i)
        if (!std::isfinite(t[i])) return static_cast<long>(i);
    return -1;
}

void ton(const BlechSpiel& s, int note, const char* was)
{
    BlechAnschlag a;
    a.kette = {{0.0, note, hzVon(note)}};
    a.expression = 0.5;
    a.haltenS = 1.0;
    std::vector<float> t;
    BlechMessung m;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(1.2 * kRate), &m);
    const long i = ersterNichtEndlich(t);
    if (i >= 0)
        std::printf("E3 %s %d %s: NaN ab %.1f ms\n", s.name.c_str(), note, was, i * 1000.0 / kRate);
    else
        std::printf("E3 %s %d %s: endlich, Kessel %.2f, Ton %+.0f Cent, %.1f LUFS\n", s.name.c_str(), note, was, m.kesselSchwankung,
                    m.schwingt ? 1200.0 * std::log2(m.spielHz / hzVon(note)) : 9999.0, lautheit(t, kRate));
}

}  // namespace

int main()
{
    const std::vector<BlechSpiel> spiele = {baueVorgabePosaune(), baueVorgabeAlphorn(), baueVorgabeTrompete()};
    for (const BlechSpiel& s : spiele)
    {
        const SchleifenFilter kurz = filterMit(s, 2048), voll = filterMit(s, 16384);
        double ek = 0.0, ev = 0.0, sk = 0.0, sv = 0.0;
        for (const double x : kurz.reflexion) ek += x * x, sk += x;
        for (const double x : voll.reflexion) ev += x * x, sv += x;
        const auto [rk, fk] = groesstesR(kurz.reflexion);
        const auto [rv, fv] = groesstesR(voll.reflexion);
        std::printf("E1 %s: Reflexion gekuerzt %zu Takte (Energie %.4f der vollen, Summe %.4f, max|R| %.4f bei %.0f Hz); voll %zu Takte "
                    "(Summe %.4f, max|R| %.4f bei %.0f Hz); Zc %.3g\n",
                    s.name.c_str(), kurz.reflexion.size(), ek / ev, sk, rk, fk, voll.reflexion.size(), sv, rv, fv, kurz.zylinderZc);
        stoss(s, kurz, "Filter 2048");
        stoss(s, voll, "Filter 16384");
    }
    const BlechSpiel& al = spiele[1];
    for (const int note : {42, 45})
    {
        ton(al, note, "Vorlage");
        BlechSpiel b = al;
        b.beta = 0.0;
        ton(b, note, "ohne Schmettern");
        BlechSpiel d = al;
        d.schwelleJeNote = Kurve{};
        d.druckMinPa = d.druckMaxPa = 2000.0;
        ton(d, note, "Druck 2000 Pa fest");
        BlechSpiel l = al;
        l.lippeJeNote = l.lippeJeNoteLeise = l.lippeJeNoteLaut = kurveAusPunkten({{42, 0.9}, {73, 0.9}});
        ton(l, note, "Lippe 0,9");
        BlechSpiel v = al;
        v.filter = std::make_shared<std::vector<SchleifenFilter>>(std::vector<SchleifenFilter>{filterMit(al, 16384)});
        ton(v, note, "volles Filter");
        BlechSpiel vd = v;
        vd.schwelleJeNote = Kurve{};
        vd.druckMinPa = vd.druckMaxPa = 2000.0;
        ton(vd, note, "volles Filter, Druck 2000 Pa");
    }
    // E4 Alphorn F#2 mf: Druck als Leiter (fest), Lippe steifer (µ x10), Eingang weiter (Zylinder r 8 mm)
    for (const double p : {3000.0, 5000.0, 8000.0, 11000.0, 14000.0, 18200.0})
    {
        BlechSpiel d = al;
        d.schwelleJeNote = Kurve{};
        d.druckMinPa = d.druckMaxPa = p;
        char was[64];
        std::snprintf(was, sizeof was, "E4 Druck %.0f Pa fest", p);
        ton(d, 42, was);
    }
    {
        BlechSpiel m = al;
        m.lippeMasseJeFlaeche *= 10.0;
        ton(m, 42, "E4 Lippe mu x10");
        BlechSpiel r = al;
        r.zylinderRadiusM = 0.008;
        r.rest.abschnitte.front().radiusEinM = 0.008;
        bereite(r);
        ton(r, 42, "E4 Eingang r 8 mm (Zc / 8,5)");
    }
    // E5 welcher Teil der Bohrung gibt |R| > 1: ohne Verluste; nur die Kegel (Becher weg); nur der Becher
    {
        Bohrung ohneV = al.rest;
        ohneV.verluste = false;
        Bohrung kegel = al.rest;
        kegel.abschnitte.resize(4);
        Bohrung becher = al.rest;
        becher.abschnitte.erase(becher.abschnitte.begin(), becher.abschnitte.begin() + 4);
        const struct { const char* was; Bohrung b; double r; } teile[] = {
            {"ohne Verluste", ohneV, al.zylinderRadiusM}, {"nur die vier Kegel", kegel, al.zylinderRadiusM}, {"nur der Becher", becher, 0.044}};
        for (const auto& t : teile)
        {
            const SchleifenFilter f = schleifenFilter(t.b, t.r, 0.01, kRate, Luft{}, 16384);
            const auto [rv, fv] = groesstesR(f.reflexion);
            std::printf("E5 Alphorn %s: max|R| %.4f bei %.0f Hz\n", t.was, rv, fv);
        }
        const SchleifenFilter fp = schleifenFilter(spiele[0].rest, spiele[0].zylinderRadiusM, 0.01, kRate, Luft{}, 16384);
        const auto [rp, fpp] = groesstesR(fp.reflexion);
        std::printf("E5 Posaune Rest hinter 1 cm Zylinder: max|R| %.4f bei %.0f Hz\n", rp, fpp);
    }
    return 0;
}
