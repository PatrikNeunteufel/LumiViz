/**
 * Gemeinsam fuer die Proben der Seitensitzung S273 (Alphorn): das gestimmte Alphorn aus `werte/blech_ic.txt` (wie
 * `werteAusBeleg` in `test_InstrumentModelsBlech.cpp`), der Dauerton einer Taste (wie `rateTon` im Messfall
 * `LUMIVIZ_34M9_RATE`) und ein Satz des modalen Resonators mit Varianten.
 */
#pragma once

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Bausteine.hpp"
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"
#include "InstrumentModels/blech/Bohrungen.hpp"
#include "InstrumentModels/gemeinsam/Dynamik.hpp"
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace probe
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

/// Die Werte des Alphorns mit der Stimmung aus der Bezugsdatei (Bezug 1).
inline Werte gestimmteWerte(const std::string& datei, const std::string& instrument = "alphorn")
{
    std::vector<std::string> namen = {std::string(kLippe),    std::string(kLippeLeise),    std::string(kLippeLaut),
                                      std::string(kZug),      std::string(kSchwelle),      std::string(kEnde),
                                      std::string(kOeffnung), std::string(kOeffnungLeise), std::string(kOeffnungLaut),
                                      std::string(kNachklang)};
    for (int k = 0; k < dynamik::kStufen; ++k) namen.push_back(dynamik::stufenName(k));
    namen.emplace_back(dynamik::kDynamik);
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
    for (const std::string& n : namen)
    {
        Kurve k;
        k.punkte = kurven.at(n);
        k.belegkraft = Belegkraft::Rechnung;
        w.setze(n, k);
    }
    w.setze(std::string(kBezug), 1.0);
    const std::vector<std::string> fehler = richteWerte(kernTyp().tafel, w);
    if (!fehler.empty()) std::fprintf(stderr, "richteWerte: %s\n", fehler.front().c_str());
    return w;
}

/// Der Dauerton: Tonhoehe (Median der stimmhaften Rahmen), Pegel der letzten 0,6 s, ob er steht; dazu der Pegel der
/// Teiltoene bis 20 kHz (Projektion je Teilton auf die Rahmen) und der Anteil ueber 20 kHz.
struct Ton
{
    double hz = 0.0, db = -300.0, dbUnter20k = -300.0;
    bool steht = false;
};

inline Ton dauerton(const BlechSpiel& s, int note, double expression, int rate, double dauer = 12.0, bool kessel = false)
{
    const double ziel = zieltonHz(s, note);
    BlechAnschlag a;
    a.kette = {{0.0, note, ziel}};
    a.expression = expression;
    a.haltenS = dauer + 1.0;
    a.rate = rate;
    a.kesselAusgeben = kessel;
    std::vector<float> t;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(dauer * rate));
    const auto von = static_cast<std::size_t>((dauer - 0.6) * rate);
    std::vector<double> stueck(t.begin() + static_cast<std::ptrdiff_t>(von), t.end());
    Ton r;
    double e = 0.0;
    for (const double x : stueck) e += x * x;
    r.db = 10.0 * std::log10(e / static_cast<double>(std::max<std::size_t>(1, stueck.size())) + 1e-30);
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, rate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.empty()) return r;
    std::sort(hz.begin(), hz.end());
    r.hz = hz[hz.size() / 2];
    const double streuung = cent(hz[hz.size() * 9 / 10], hz[hz.size() / 10]);
    r.steht = hz.size() * 10 >= th.hz.size() * 9 && streuung < 5.0 && r.db > -80.0;
    // Teiltoene bis 20 kHz am gemessenen Grundton (Projektion, Fenster Hann)
    const std::size_t n = stueck.size();
    double p = 0.0, wsum = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        wsum += w * w;
    }
    for (int k = 1; k * r.hz < 20000.0; ++k)
    {
        double re = 0.0, im = 0.0;
        const double om = 2.0 * std::numbers::pi * k * r.hz / rate;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
            re += w * stueck[i] * std::cos(om * i);
            im -= w * stueck[i] * std::sin(om * i);
        }
        p += 2.0 * (re * re + im * im) / (wsum * n);
    }
    r.dbUnter20k = 10.0 * std::log10(p + 1e-30);
    return r;
}

/// Ein Satz des modalen Resonators bei `rate`. `hfOhm` < 0: wie `bereiteBei` (Residuen an Z). Sonst: Residuen an
/// Z − K mit K = hfOhm − Δt·Σ Re g (aus einer ersten Anpassung), dazu K als Pol 0 — der Realteil ueber dem Band liegt
/// dann bei `hfOhm` je Rate. `ausgangBisHz`: Grenze der Anpassung des Ausgangs.
inline std::shared_ptr<BlechVorbereitet> satz(const BlechSpiel& s, int rate, double hfOhm, double ausgangBisHz = 20000.0,
                                               const std::vector<UebertragungsPol>* poleVor = nullptr, double* kOut = nullptr,
                                               std::size_t firTakte = 1024)
{
    auto vb = std::make_shared<BlechVorbereitet>();
    vb->rate = rate;
    const Luft luft;
    const Bohrung b = ganzeBohrung(s, 0.0);
    const std::vector<UebertragungsPol> pole = poleVor ? *poleVor : poleAusUebertragung(b, 6000.0, 0.25, luft);
    std::vector<UebertragungsPol> unten(pole.begin(), pole.begin() + std::min<std::size_t>(pole.size(), s.modalPole));
    std::vector<UebertragungsPol> bank;
    for (const UebertragungsPol& p : pole)
        if (p.hz < 6000.0) bank.push_back(p);
    const auto Z = [&](double f) { return eingangsImpedanz(b, f, luft); };
    Modensumme m = passeResiduen(unten, Z, 30.0, unten.back().hz, rate);
    if (hfOhm >= 0.0)
    {
        double k = 0.0;
        for (int i = 0; i < 3; ++i)
        {
            double sumRe = 0.0;
            for (const Komplex& g : m.gewicht) sumRe += g.real();
            k = hfOhm - sumRe / rate;
            m = passeResiduen(unten, [&](double f) { return Z(f) - k; }, 30.0, unten.back().hz, rate);
        }
        m.pol.emplace_back(0.0, 0.0);
        m.gewicht.emplace_back(0.5 * k * rate, 0.0);
        if (kOut) *kOut = k;
    }
    vb->impedanz = m;
    const AbstrahlungJeFluss ziel(b, rate, luft);
    vb->ausgang = passeAusgang(bank, std::cref(ziel), firTakte, rate, ausgangBisHz);
    return vb;
}

/// Den Satz `vb` als Satz der Rate von `s` eintragen (vor dem ersten Ton bei dieser Rate).
inline void setzeSatz(const BlechSpiel& s, int rate, std::shared_ptr<BlechVorbereitet> vb)
{
    const std::shared_ptr<const BlechVorbereitet> grund = s.vorbereitet;
    std::lock_guard<std::mutex> l(grund->jeRateSperre);
    grund->jeRate[rate] = vb;
}

}  // namespace probe
