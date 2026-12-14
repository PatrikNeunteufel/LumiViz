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

}  // namespace lumi::kern::dynamik
