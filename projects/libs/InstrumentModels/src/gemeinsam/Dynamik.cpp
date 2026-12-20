/**
 * @file Dynamik.cpp
 * @brief InstrumentModels, gemeinsam: Stufe → Staerke und Rest als Pegel (Herleitung im Kopf von `Dynamik.hpp`)
 */
#include "InstrumentModels/gemeinsam/Dynamik.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::kern::dynamik
{

std::string stufenName(int k)
{
    return "strengthAtLevel" + std::to_string(-stufeDb(k));
}

AnStufe anStufe(const std::vector<Kurve>& staerkeJeStufe, const Kurve& dynamikDb, int note, double stufe)
{
    AnStufe r;
    if (stufe >= 0.0 || static_cast<int>(staerkeJeStufe.size()) != kStufen ||
        std::any_of(staerkeJeStufe.begin(), staerkeJeStufe.end(), [](const Kurve& k) { return k.punkte.empty(); }))
        return r;
    const bool mitDynamik = !dynamikDb.punkte.empty();
    const double dyn = mitDynamik ? std::max(0.0, wertAn(dynamikDb, note, Skala::Linear)) : 0.0;
    // BD3 a: unter der Dynamik der Taste Staerke 0, der Rest als Pegel
    if (mitDynamik && stufe <= -dyn)
    {
        r.staerke = 0.0;
        r.pegel = std::pow(10.0, (stufe + dyn) / 20.0);
        return r;
    }
    // von 0 dB (Staerke 1) ueber die Stufen ueber der Dynamik, zuletzt (−Dynamik, 0); dazwischen linear
    double vorDb = 0.0, vorS = 1.0;
    for (int k = 0; k < kStufen; ++k)
    {
        const double db = stufeDb(k);
        if (mitDynamik && db <= -dyn) break;
        const double st = std::clamp(wertAn(staerkeJeStufe[static_cast<std::size_t>(k)], note, Skala::Linear), 0.0, 1.0);
        if (stufe >= db)
        {
            r.staerke = vorS + (stufe - vorDb) / (db - vorDb) * (st - vorS);
            return r;
        }
        vorDb = db;
        vorS = st;
    }
    if (mitDynamik && -dyn < vorDb) r.staerke = vorS + (stufe - vorDb) / (-dyn - vorDb) * (0.0 - vorS);
    else r.staerke = vorS;
    r.staerke = std::clamp(r.staerke, 0.0, 1.0);
    return r;
}

AnStufe anStufeMitFaktor(const std::vector<Kurve>& staerkeJeStufe, const Kurve& dynamikDb, int note, double stufe, double faktor)
{
    if (faktor == 1.0) return anStufe(staerkeJeStufe, dynamikDb, note, stufe);
    if (static_cast<int>(staerkeJeStufe.size()) != kStufen ||
        std::any_of(staerkeJeStufe.begin(), staerkeJeStufe.end(), [](const Kurve& k) { return k.punkte.empty(); }))
    {
        AnStufe r;
        r.staerke = std::clamp(faktor, 0.0, 1.0);
        return r;
    }
    return anStufe(staerkeJeStufe, dynamikDb, note, std::min(0.0, stufe + 40.0 * std::log10(std::max(faktor, 1e-4))));
}

StufenVerlauf stufenVerlauf(const Spur& a, const Spur& b, double rate, const std::function<AnStufe(double faktor)>& anBei)
{
    const auto bei = [&](Frames f) { return anBei(spurWert(a, f, 1.0) * spurWert(b, f, 1.0)); };
    StufenVerlauf v;
    v.anfang = bei(0);
    if (a.punkte.size() < 2 && b.punkte.size() < 2) return v;
    std::vector<Frames> stellen;
    for (const SpurPunkt& p : a.punkte) stellen.push_back(p.frame);
    for (const SpurPunkt& p : b.punkte) stellen.push_back(p.frame);
    std::sort(stellen.begin(), stellen.end());
    stellen.erase(std::unique(stellen.begin(), stellen.end()), stellen.end());
    const Frames ms = std::max<Frames>(1, static_cast<Frames>(rate / 1000.0));
    v.staerke.name = std::string(spur::kExpression);
    v.rest.name = "level";  // nur im Kern, keine Spur der App
    const auto dazu = [&](Frames f, const AnStufe& an) {
        v.staerke.punkte.push_back({f, an.staerke});
        v.rest.punkte.push_back({f, an.pegel});
    };
    for (std::size_t i = 0; i < stellen.size(); ++i)
    {
        const Frames f = stellen[i];
        const AnStufe hier = bei(f);
        // dazwischen je Millisekunde — vor dem Beginn des Tons genuegt der Wert an den Punkten
        if (i > 0 && f > 0)
            for (Frames m = std::max<Frames>(stellen[i - 1], 0) + ms; m < f; m += ms) dazu(m, bei(m));
        // an einem Sprung (zwei Punkte an derselben Stelle) der Wert davor und danach
        if (i > 0)
            if (const AnStufe davor = bei(f - 1);
                (davor.staerke != hier.staerke || davor.pegel != hier.pegel) && (v.staerke.punkte.empty() || f - 1 > v.staerke.punkte.back().frame))
                dazu(f - 1, davor);
        dazu(f, hier);
    }
    if (std::none_of(v.rest.punkte.begin(), v.rest.punkte.end(), [&](const SpurPunkt& p) { return p.wert != v.anfang.pegel; })) v.rest.punkte.clear();
    return v;
}

}  // namespace lumi::kern::dynamik
