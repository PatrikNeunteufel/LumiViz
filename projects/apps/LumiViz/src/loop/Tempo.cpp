/**
 * @file Tempo.cpp
 * @brief Loop: die Tempo-Spur und die Tempoachse Schritt <-> Zeit (SPT-3, TP1-1 a)
 */
#include "loop/Tempo.hpp"

#include "loop/Zeitspur.hpp"  // kZeitspurPunkteMax

#include <QJsonObject>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// Unter diesem |w^q - 1| gilt eine Rampe als gleiches Tempo (linear) — die geschlossene
/// Form teilt sonst durch fast 0.
constexpr double kGleichesTempo = 1e-12;

}  // namespace

bool richteTempo(std::vector<TempoPunkt>& punkte, double bpmMin, double bpmMax)
{
    const std::vector<TempoPunkt> vorher = punkte;
    for (TempoPunkt& p : punkte)
    {
        if (!std::isfinite(p.stelle) || p.stelle < 0.0) p.stelle = 0.0;
        if (!std::isfinite(p.bpm)) p.bpm = bpmMin;
        p.bpm = std::clamp(p.bpm, bpmMin, bpmMax);
        p.q = std::clamp(p.q, kTempoQMin, kTempoQMax);
    }
    std::stable_sort(punkte.begin(), punkte.end(),
                     [](const TempoPunkt& a, const TempoPunkt& b) { return a.stelle < b.stelle; });
    // je Stelle der erste und der letzte Punkt (SV2 a); gleiche Werte werden einer
    std::vector<TempoPunkt> neu;
    for (std::size_t i = 0; i < punkte.size();)
    {
        std::size_t j = i;
        while (j + 1 < punkte.size() && punkte[j + 1].stelle == punkte[i].stelle) ++j;
        neu.push_back(punkte[i]);
        if (j > i && punkte[j].bpm != punkte[i].bpm) neu.push_back(punkte[j]);
        else if (j > i) neu.back().q = punkte[j].q;  // die Rampe von hier nimmt das q des letzten
        i = j + 1;
    }
    if (neu.size() > static_cast<std::size_t>(kZeitspurPunkteMax)) neu.resize(static_cast<std::size_t>(kZeitspurPunkteMax));
    punkte = std::move(neu);
    return punkte != vorher;
}

QJsonArray tempoAlsJson(const std::vector<TempoPunkt>& punkte)
{
    QJsonArray liste;
    for (const TempoPunkt& p : punkte)
    {
        QJsonObject o;
        o[QStringLiteral("position")] = p.stelle;
        o[QStringLiteral("bpm")] = p.bpm;
        o[QStringLiteral("q")] = p.q;
        liste.append(o);
    }
    return liste;
}

std::vector<TempoPunkt> tempoAusJson(const QJsonArray& liste)
{
    std::vector<TempoPunkt> punkte;
    for (const QJsonValue& v : liste)
    {
        const QJsonObject o = v.toObject();
        TempoPunkt p;
        p.stelle = o.value(QStringLiteral("position")).toDouble(0.0);
        p.bpm = o.value(QStringLiteral("bpm")).toDouble(p.bpm);
        p.q = o.value(QStringLiteral("q")).toInt(kTempoQVorgabe);
        punkte.push_back(p);
    }
    return punkte;
}

Tempoachse::Tempoachse(double bpm, int schritteJeSchlag, std::vector<TempoPunkt> punkte)
    : m_bpm(bpm), m_schritteJeSchlag(schritteJeSchlag)
{
    m_gueltig = bpm > 0.0 && schritteJeSchlag > 0;
    if (!m_gueltig) return;
    // genau der Ausdruck bis Fassung 19 (Pedalplan, Saitenplan, Panel)
    m_schrittMs = 60000.0 / bpm / schritteJeSchlag;
    if (punkte.empty()) return;

    // Stuecke: vor dem ersten Punkt die Vorgabe, je Paar verschiedener Stellen eine Rampe,
    // nach dem letzten Punkt dessen Tempo; ein Sprung (zwei Punkte an einer Stelle) gibt kein Stueck
    if (punkte.front().stelle > 0.0) m_stuecke.push_back(Stueck{0.0, 0.0, 0.0, bpm, bpm, kTempoQVorgabe});
    for (std::size_t i = 0; i < punkte.size(); ++i)
    {
        const TempoPunkt& p = punkte[i];
        if (i + 1 < punkte.size())
        {
            const TempoPunkt& n = punkte[i + 1];
            if (n.stelle <= p.stelle) continue;  // Sprung: es gilt der zweite
            m_stuecke.push_back(Stueck{p.stelle, n.stelle, 0.0, p.bpm, n.bpm, p.q});
        }
        else
            m_stuecke.push_back(Stueck{p.stelle, p.stelle, 0.0, p.bpm, p.bpm, p.q});
    }
    for (std::size_t i = 1; i < m_stuecke.size(); ++i)
        m_stuecke[i].ms = msImStueck(m_stuecke[i - 1], m_stuecke[i].von);
}

const Tempoachse::Stueck* Tempoachse::stueckBei(double schritt) const
{
    // das letzte Stueck, das an oder vor der Stelle beginnt; davor das erste
    auto it = std::upper_bound(m_stuecke.begin(), m_stuecke.end(), schritt,
                               [](double s, const Stueck& st) { return s < st.von; });
    if (it == m_stuecke.begin()) return &m_stuecke.front();
    return &*(it - 1);
}

double Tempoachse::msImStueck(const Stueck& s, double schritt) const
{
    const double c = 60000.0 / (s.anfangBpm * m_schritteJeSchlag);  // ms je Schritt am Anfang
    const double dx = schritt - s.von;
    const double laenge = s.bis - s.von;
    if (s.anfangBpm == s.endeBpm || laenge <= 0.0 || dx <= 0.0) return s.ms + dx * c;
    const double w = s.endeBpm / s.anfangBpm;
    const double k = std::pow(w, s.q) - 1.0;
    const double u = std::min(dx, laenge) / laenge;
    double t = 0.0;
    if (std::abs(k) < kGleichesTempo)
        t = c * laenge * u;
    else if (s.q == 1)
        t = c * laenge * std::log1p(k * u) / k;
    else
    {
        const double p = 1.0 - 1.0 / s.q;
        t = c * laenge * (std::pow(1.0 + k * u, p) - 1.0) / (k * p);
    }
    // ueber das Ende hinaus: mit dem Endtempo weiter (beim Aufbau der Stuecke, sonst endet eine
    // Rampe am naechsten Punkt)
    if (dx > laenge) t += (dx - laenge) * 60000.0 / (s.endeBpm * m_schritteJeSchlag);
    return s.ms + t;
}

double Tempoachse::bpmBei(double schritt) const
{
    if (!m_gueltig) return 0.0;
    if (fest()) return m_bpm;
    const Stueck& s = *stueckBei(schritt);
    const double laenge = s.bis - s.von;
    if (s.anfangBpm == s.endeBpm || laenge <= 0.0) return s.anfangBpm;
    const double u = std::clamp((schritt - s.von) / laenge, 0.0, 1.0);
    const double w = s.endeBpm / s.anfangBpm;
    const double k = std::pow(w, s.q) - 1.0;
    return s.anfangBpm * std::pow(1.0 + k * u, 1.0 / s.q);
}

double Tempoachse::msBei(double schritt) const
{
    if (!m_gueltig) return 0.0;
    if (fest()) return schritt * m_schrittMs;
    return msImStueck(*stueckBei(schritt), schritt);
}

double Tempoachse::dauerMs(double schritt, double dauer) const
{
    if (!m_gueltig) return 0.0;
    if (fest()) return dauer * 60000.0 / m_bpm / m_schritteJeSchlag;
    return msBei(schritt + dauer) - msBei(schritt);
}

double Tempoachse::schrittMsBei(double schritt) const
{
    if (!m_gueltig) return 0.0;
    if (fest()) return m_schrittMs;
    return 60000.0 / (bpmBei(schritt) * m_schritteJeSchlag);
}

double Tempoachse::schrittBeiMs(double ms) const
{
    if (!m_gueltig) return 0.0;
    if (fest()) return ms / m_schrittMs;
    // das letzte Stueck, das zu dieser Zeit schon begonnen hat
    auto it = std::upper_bound(m_stuecke.begin(), m_stuecke.end(), ms,
                               [](double t, const Stueck& st) { return t < st.ms; });
    const Stueck& s = it == m_stuecke.begin() ? m_stuecke.front() : *(it - 1);
    const double c = 60000.0 / (s.anfangBpm * m_schritteJeSchlag);
    const double dt = ms - s.ms;
    const double laenge = s.bis - s.von;
    if (s.anfangBpm == s.endeBpm || laenge <= 0.0 || dt <= 0.0) return s.von + dt / c;
    const double w = s.endeBpm / s.anfangBpm;
    const double k = std::pow(w, s.q) - 1.0;
    const double r = dt / (c * laenge);  // Zeit relativ zur Rampe bei Anfangstempo
    double u = 0.0;
    if (std::abs(k) < kGleichesTempo)
        u = r;
    else if (s.q == 1)
        u = std::expm1(r * k) / k;
    else
    {
        const double p = 1.0 - 1.0 / s.q;
        u = (std::pow(1.0 + r * k * p, 1.0 / p) - 1.0) / k;
    }
    if (u <= 1.0) return s.von + u * laenge;
    // hinter dem Ende der Rampe (nur am letzten Stueck nicht moeglich): mit dem Endtempo weiter
    const double ende = msImStueck(s, s.bis);
    return s.bis + (ms - ende) * s.endeBpm * m_schritteJeSchlag / 60000.0;
}

double Tempoachse::frameBei(double schritt, int rate) const
{
    if (!m_gueltig || rate <= 0) return 0.0;
    // fest genau der Ausdruck des Rechenkerns bis Fassung 19
    if (fest()) return schritt * (rate * 60.0 / m_bpm / m_schritteJeSchlag);
    return msBei(schritt) * rate / 1000.0;
}

double Tempoachse::schrittFramesBei(double schritt, int rate) const
{
    if (!m_gueltig || rate <= 0) return 0.0;
    if (fest()) return rate * 60.0 / m_bpm / m_schritteJeSchlag;
    return schrittMsBei(schritt) * rate / 1000.0;
}

TempoAusschnitt tempoAusschnitt(const std::vector<TempoPunkt>& punkte, double bpm, int schritteJeSchlag, double von,
                                double bis)
{
    if (punkte.empty()) return {bpm, {}};
    const Tempoachse achse(bpm, schritteJeSchlag, punkte);
    TempoAusschnitt aus;
    aus.bpm = achse.bpmBei(von);
    // die Rampe, die an `x` laeuft: ihr Anfang vor oder (mit `anDerStelle`) an `x`, ihr Ende danach;
    // ihr q, -1 = keine
    const auto rampeBei = [&](double x, bool anDerStelle) {
        for (std::size_t i = 0; i + 1 < punkte.size(); ++i)
        {
            const bool anfang = anDerStelle ? punkte[i].stelle <= x : punkte[i].stelle < x;
            if (anfang && punkte[i + 1].stelle > x && punkte[i].bpm != punkte[i + 1].bpm) return punkte[i].q;
        }
        return -1;
    };
    if (const int q = rampeBei(von, true); q > 0) aus.punkte.push_back(TempoPunkt{0.0, aus.bpm, q});
    // die Punkte danach bis zum Ende — auch einer genau am Ende: dort endet eine Rampe
    for (const TempoPunkt& p : punkte)
        if (p.stelle > von && p.stelle <= bis) aus.punkte.push_back(TempoPunkt{p.stelle - von, p.bpm, p.q});
    if (const int q = rampeBei(bis, false); bis > von && q > 0) aus.punkte.push_back(TempoPunkt{bis - von, achse.bpmBei(bis), q});
    return aus;
}

std::vector<TempoPunkt> tempoFuerDurchlaeufe(const std::vector<TempoPunkt>& punkte, double bpm, int schritteJeSchlag,
                                             double durchlauf, int mal)
{
    if (punkte.empty() || durchlauf <= 0.0) return {};
    const TempoAusschnitt einer = tempoAusschnitt(punkte, bpm, schritteJeSchlag, 0.0, durchlauf);
    const double amEnde = Tempoachse(einer.bpm, schritteJeSchlag, einer.punkte).bpmBei(durchlauf);
    std::vector<TempoPunkt> alle = einer.punkte;
    for (int r = 1; r < mal; ++r)
    {
        const double naht = r * durchlauf;
        // die Naht: vom Tempo am Ende auf das am Anfang (ohne die beiden Punkte liefe eine Rampe hinueber)
        alle.push_back(TempoPunkt{naht, amEnde, kTempoQVorgabe});
        alle.push_back(TempoPunkt{naht, einer.bpm, kTempoQVorgabe});
        for (const TempoPunkt& p : einer.punkte) alle.push_back(TempoPunkt{naht + p.stelle, p.bpm, p.q});
    }
    // je Stelle der erste und der letzte (an der Naht: Ende und der Punkt des Anfangs)
    richteTempo(alle, 0.0, 1e300);
    return alle;
}

double ZeitImClip::ms(double von, double bis) const
{
    if (!m_achse.gueltig()) return 0.0;
    if (m_achse.fest()) return (bis - von) * m_achse.schrittMsBei(0.0);
    return m_achse.msBei(m_clip + bis) - m_achse.msBei(m_clip + von);
}

double ZeitImClip::dauerMs(double ab, double dauer) const
{
    return m_achse.dauerMs(m_clip + ab, dauer);
}

double ZeitImClip::schrittNach(double von, double ms) const
{
    if (!m_achse.gueltig()) return von;
    if (m_achse.fest()) return von + ms / m_achse.schrittMsBei(0.0);
    return m_achse.schrittBeiMs(m_achse.msBei(m_clip + von) + ms) - m_clip;
}

}  // namespace lumi::loop
