/**
 * @file Zeitspur.cpp
 * @brief Loop: die Spuren ueber der Zeit (Stufe 28a)
 */

#include "loop/Zeitspur.hpp"

#include <QJsonValue>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

double spurMin(Steuerspur spur)
{
    return spur == Steuerspur::Pitch ? -kPitchHalbtoeneMax : 0.0;
}

double spurMax(Steuerspur spur)
{
    switch (spur)
    {
    case Steuerspur::Vibrato: return kVibratoCentMax;
    case Steuerspur::Pitch: return kPitchHalbtoeneMax;
    case Steuerspur::Sustain:
    case Steuerspur::Sostenuto:
    case Steuerspur::Expression: break;
    }
    return 1.0;
}

double spurVorgabe(Steuerspur spur)
{
    switch (spur)
    {
    case Steuerspur::Expression: return 1.0;
    case Steuerspur::Vibrato: return kVibratoDerSchicht;
    case Steuerspur::Sustain:
    case Steuerspur::Sostenuto:
    case Steuerspur::Pitch: break;
    }
    return 0.0;
}

QLatin1String steuerspurName(Steuerspur spur)
{
    switch (spur)
    {
    case Steuerspur::Sustain: return QLatin1String("sustain");
    case Steuerspur::Sostenuto: return QLatin1String("sostenuto");
    case Steuerspur::Expression: return QLatin1String("expression");
    case Steuerspur::Vibrato: return QLatin1String("vibrato");
    case Steuerspur::Pitch: return QLatin1String("pitch");
    }
    return QLatin1String("sustain");
}

bool Zeitspuren::leer() const
{
    return std::all_of(steuer.begin(), steuer.end(), [](const std::vector<SpurPunkt>& p) { return p.empty(); }) &&
           std::all_of(schalter.begin(), schalter.end(), [](const SchalterSpur& s) { return s.punkte.empty(); }) &&
           std::all_of(linien.begin(), linien.end(), [](const LinienSpur& l) { return l.punkte.empty(); }) && atem.empty();
}

void richteAtem(std::vector<Atemzeichen>& atem, double schritte)
{
    std::vector<Atemzeichen> gerichtet;
    gerichtet.reserve(atem.size());
    for (Atemzeichen a : atem)
    {
        if (!std::isfinite(a.stelle)) continue;
        if (schritte > 0.0)
        {
            a.stelle = std::max(0.0, a.stelle);
            if (a.stelle >= schritte) continue;
        }
        a.dauer = std::isfinite(a.dauer) ? std::clamp(a.dauer, kAtemDauerMinS, kAtemDauerMaxS) : kAtemDauerVorgabeS;
        a.menge = std::isfinite(a.menge) ? std::clamp(a.menge, kAtemMengeMin, 1.0) : 1.0;
        gerichtet.push_back(a);
    }
    std::stable_sort(gerichtet.begin(), gerichtet.end(), [](const Atemzeichen& x, const Atemzeichen& y) { return x.stelle < y.stelle; });
    std::vector<Atemzeichen> einzeln;
    for (const Atemzeichen& a : gerichtet)
        if (!einzeln.empty() && einzeln.back().stelle == a.stelle)
            einzeln.back() = a;  // je Stelle eines: das spaetere gilt
        else
            einzeln.push_back(a);
    if (einzeln.size() > static_cast<std::size_t>(kZeitspurPunkteMax)) einzeln.resize(static_cast<std::size_t>(kZeitspurPunkteMax));
    atem = std::move(einzeln);
}

void richtePunkte(std::vector<SpurPunkt>& punkte, double min, double max, double ende, SpurArt art)
{
    std::vector<SpurPunkt> gerichtet;
    gerichtet.reserve(punkte.size());
    for (SpurPunkt p : punkte)
    {
        if (!std::isfinite(p.stelle)) continue;
        if (ende > 0.0)
        {
            // im Muster: von 0 bis vor das Ende, wie Noten
            p.stelle = std::max(0.0, p.stelle);
            if (p.stelle >= ende) continue;
        }
        p.wert = std::isfinite(p.wert) ? std::clamp(p.wert, min, max) : min;
        gerichtet.push_back(p);
    }
    std::stable_sort(gerichtet.begin(), gerichtet.end(),
                     [](const SpurPunkt& a, const SpurPunkt& b) { return a.stelle < b.stelle; });
    std::vector<SpurPunkt> einzeln;
    for (std::size_t i = 0; i < gerichtet.size();)
    {
        // alle Punkte an dieser Stelle: [i, j)
        std::size_t j = i + 1;
        while (j < gerichtet.size() && gerichtet[j].stelle == gerichtet[i].stelle) ++j;
        if (art == SpurArt::Stufe || gerichtet[j - 1].wert == gerichtet[i].wert)
            einzeln.push_back(gerichtet[j - 1]);  // ein Punkt: der spaetere gilt (wie beim Bend)
        else
        {
            einzeln.push_back(gerichtet[i]);  // ein Sprung: vom ersten zum letzten (SV2 a)
            einzeln.push_back(gerichtet[j - 1]);
        }
        i = j;
    }
    if (einzeln.size() > static_cast<std::size_t>(kZeitspurPunkteMax))
        einzeln.resize(static_cast<std::size_t>(kZeitspurPunkteMax));
    punkte = std::move(einzeln);
}

void richteZeitspuren(Zeitspuren& spuren, double schritte)
{
    for (const Steuerspur spur : kAlleSteuerspuren) richtePunkte(spuren.von(spur), spurMin(spur), spurMax(spur), schritte);
    std::vector<SchalterSpur> gerichtet;
    for (SchalterSpur& s : spuren.schalter)
    {
        s.art = s.art.trimmed();
        if (s.art.isEmpty()) continue;
        if (std::any_of(gerichtet.begin(), gerichtet.end(), [&s](const SchalterSpur& g) { return g.art == s.art; }))
            continue;  // je Name bleibt der erste
        // SR2 a (S273): ein Schalter behaelt seinen Wert (die Stufen von `mute` 0 … 3, `wah` in Hundertsteln); gerundet und
        // geklemmt wird beim Lesen nach dem Kern (`schalterAmAnschlag`, `stufenImTon`, `harfenDiagrammBei`, Editor)
        richtePunkte(s.punkte, kSchalterMin, kSchalterMax, schritte, SpurArt::Stufe);  // SPT1-1 a: Schalter sind Stufen
        gerichtet.push_back(std::move(s));
    }
    // nach dem Namen — so steht es auch in der Datei (ein JSON-Objekt sortiert seine Schluessel)
    std::sort(gerichtet.begin(), gerichtet.end(), [](const SchalterSpur& a, const SchalterSpur& b) { return a.art < b.art; });
    spuren.schalter = std::move(gerichtet);
    // 34m-10e (AT3-1 a): die Linien des Kerns wie die Schalter beim Namen, aber als Linie; geklemmt nach dem Kern beim Lesen
    std::vector<LinienSpur> linien;
    for (LinienSpur& l : spuren.linien)
    {
        l.name = l.name.trimmed();
        if (l.name.isEmpty()) continue;
        if (std::any_of(linien.begin(), linien.end(), [&l](const LinienSpur& g) { return g.name == l.name; })) continue;
        richtePunkte(l.punkte, kLinieMin, kLinieMax, schritte, SpurArt::Linie);
        linien.push_back(std::move(l));
    }
    std::sort(linien.begin(), linien.end(), [](const LinienSpur& a, const LinienSpur& b) { return a.name < b.name; });
    spuren.linien = std::move(linien);
    // 34m-10f-2 (AZ1 a): je Stelle ein Atemzeichen (das spaetere gilt), die Dauer in ihren Grenzen
    richteAtem(spuren.atem, schritte);
}

double stufeBei(const std::vector<SpurPunkt>& punkte, double stelle, double vorher)
{
    double wert = vorher;
    for (const SpurPunkt& p : punkte)
    {
        if (p.stelle > stelle) break;
        wert = p.wert;
    }
    return wert;
}

double kurveBei(const std::vector<SpurPunkt>& punkte, double stelle, double vorgabe)
{
    // SV1 a: vor dem ersten Punkt die Vorgabe
    if (punkte.empty() || stelle < punkte.front().stelle) return vorgabe;
    // der letzte Punkt an oder vor der Stelle — an einem Sprung der zweite (SV2 a)
    std::size_t i = 0;
    while (i + 1 < punkte.size() && punkte[i + 1].stelle <= stelle) ++i;
    if (i + 1 == punkte.size()) return punkte.back().wert;
    const SpurPunkt& a = punkte[i];
    const SpurPunkt& b = punkte[i + 1];  // b.stelle > stelle >= a.stelle
    return a.wert + (b.wert - a.wert) * (stelle - a.stelle) / (b.stelle - a.stelle);
}

namespace
{

void nachStelle(std::vector<SpurPunkt>& punkte)
{
    std::stable_sort(punkte.begin(), punkte.end(), [](const SpurPunkt& a, const SpurPunkt& b) { return a.stelle < b.stelle; });
}

}  // namespace

void ergaenzeAnfang(std::vector<SpurPunkt>& punkte)
{
    if (punkte.empty()) return;
    nachStelle(punkte);
    if (punkte.front().stelle > 0.0) punkte.insert(punkte.begin(), SpurPunkt{0.0, punkte.front().wert});
}

void stufeAlsLinie(std::vector<SpurPunkt>& punkte, double vorher)
{
    nachStelle(punkte);
    // bis Fassung 18: je Stelle ein Punkt, der spaetere gilt
    std::vector<SpurPunkt> stufen;
    for (const SpurPunkt& p : punkte)
    {
        if (!stufen.empty() && stufen.back().stelle == p.stelle)
            stufen.back() = p;
        else
            stufen.push_back(p);
    }
    std::vector<SpurPunkt> linie;
    double davor = vorher;
    for (const SpurPunkt& p : stufen)
    {
        // vor dem ersten Punkt gilt die Vorgabe (SV1 a) — dort braucht es keinen Punkt mit ihr
        if (!linie.empty() && p.wert != davor) linie.push_back(SpurPunkt{p.stelle, davor});
        linie.push_back(p);
        davor = p.wert;
    }
    punkte = std::move(linie);
}

void zeitspurenVorFassung19(Zeitspuren& spuren)
{
    for (const Steuerspur spur : kAlleSteuerspuren)
    {
        if (spur == Steuerspur::Sustain || spur == Steuerspur::Sostenuto)
            stufeAlsLinie(spuren.von(spur), spurVorgabe(spur));
        else
            ergaenzeAnfang(spuren.von(spur));
    }
}

QJsonArray punkteAlsJson(const std::vector<SpurPunkt>& punkte)
{
    QJsonArray werte;
    for (const SpurPunkt& p : punkte) werte.append(QJsonArray{p.stelle, p.wert});
    return werte;
}

std::vector<SpurPunkt> punkteAusJson(const QJsonArray& werte)
{
    std::vector<SpurPunkt> punkte;
    for (const QJsonValue& v : werte)
    {
        const QJsonArray paar = v.toArray();
        if (paar.size() < 2) continue;
        punkte.push_back(SpurPunkt{paar[0].toDouble(0.0), paar[1].toDouble(0.0)});
    }
    return punkte;
}

QJsonObject zeitspurenAlsJson(const Zeitspuren& spuren)
{
    QJsonObject o;
    // immer alle fuenf (Datei-Felder immer schreiben): eine leere Spur ist die Vorgabe
    for (const Steuerspur spur : kAlleSteuerspuren) o[steuerspurName(spur)] = punkteAlsJson(spuren.von(spur));
    QJsonObject schalter;
    for (const SchalterSpur& s : spuren.schalter) schalter[s.art] = punkteAlsJson(s.punkte);
    o[QStringLiteral("switches")] = schalter;
    QJsonObject linien;  // 34m-10e: immer geschrieben, auch leer
    for (const LinienSpur& l : spuren.linien) linien[l.name] = punkteAlsJson(l.punkte);
    o[QStringLiteral("lines")] = linien;
    // 34m-10f-2: immer geschrieben, auch leer; seit Fassung 23 (34m-10f-8, EA1 a) als Tripel [Schritt, Dauer, Menge]
    QJsonArray atem;
    for (const Atemzeichen& a : spuren.atem) atem.append(QJsonArray{a.stelle, a.dauer, a.menge});
    o[QStringLiteral("breaths")] = atem;
    return o;
}

Zeitspuren zeitspurenAusJson(const QJsonObject& o)
{
    Zeitspuren spuren;
    for (const Steuerspur spur : kAlleSteuerspuren) spuren.von(spur) = punkteAusJson(o.value(steuerspurName(spur)).toArray());
    const QJsonObject schalter = o.value(QStringLiteral("switches")).toObject();
    for (auto it = schalter.begin(); it != schalter.end(); ++it)
        spuren.schalter.push_back(SchalterSpur{it.key(), punkteAusJson(it.value().toArray())});
    const QJsonObject linien = o.value(QStringLiteral("lines")).toObject();  // seit Fassung 21
    for (auto it = linien.begin(); it != linien.end(); ++it)
        spuren.linien.push_back(LinienSpur{it.key(), punkteAusJson(it.value().toArray())});
    // seit Fassung 22; ein Paar (Fassung 22) atmet ganz, ein Tripel traegt die Menge (Fassung 23)
    for (const QJsonValue& v : o.value(QStringLiteral("breaths")).toArray())
    {
        const QJsonArray t = v.toArray();
        if (t.size() < 2) continue;
        spuren.atem.push_back(Atemzeichen{t[0].toDouble(0.0), t[1].toDouble(kAtemDauerVorgabeS), t.size() >= 3 ? t[2].toDouble(1.0) : 1.0});
    }
    return spuren;
}

}  // namespace lumi::loop
