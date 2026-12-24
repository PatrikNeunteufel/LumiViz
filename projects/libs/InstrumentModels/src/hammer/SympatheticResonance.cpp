/**
 * @file Mitschwingen.cpp
 * @brief InstrumentModels, Kern `hammerString`: das Mitschwingen der ungedaempften Saiten (31e-2, MS1 a, MS2 a)
 *
 * Die Rechnung folgt `Modell::rechne` des Prototyps (`proben/2026-12-21_S302_mitschwingen_probe.cpp`); anders als dort
 * wechseln die Daempfer auf den Takt genau (der Prototyp: im Raster von 128 Takten), der Koerper einer Taste rechnet nach
 * ihrer letzten Kraft `koerperS` statt fest 1 s, und eine ruhende Saite wird null — so haengt das Ergebnis nur an den
 * Strecken, nicht an der Lage der Bloecke, und Fenster summieren sich zum Ganzen.
 */
#include "InstrumentModels/hammer/SympatheticResonance.hpp"

#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/hammer/BackReaction.hpp"
#include "InstrumentCore/Curve.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace lumi::core_models::hammer
{

namespace
{

constexpr int kTasten = kTasteMax - kTasteMin + 1;  // 88
constexpr int kBlock = 128;
constexpr double kLn1000 = 6.907755278982137;
/// Der Anteil eines Chor-Modes, ab dem er fuer die Verluste eines Teiltons zaehlt (wie der Prototyp).
constexpr double kAnteilZaehlt = 0.02;

/// −120 dB als Faktor der Zeit bis −60 dB.
constexpr double kSchwelleJe60 = kMitschwingSchwelleDb / 60.0;

/// Die Stufe des Daempfers der Saite zur Zeit `t` (0 = zu, `kDaempferStufen` = frei); `platz` laeuft mit (die Strecken sind
/// geordnet, `t` steigt).
int stufeBei(const std::vector<OffeneStrecke>& strecken, std::size_t& platz, std::int64_t t)
{
    while (platz < strecken.size() && strecken[platz].bis <= t) ++platz;
    return platz < strecken.size() && strecken[platz].von <= t ? std::clamp(strecken[platz].stufe, 0, kDamperSteps) : 0;
}

}  // namespace

Mitschwingen::Mitschwingen(const HammerSaite& saite, int ungedaempftAb, const MitschwingKoerper& koerper, int rate,
                           double grenzeHz, bool begrenzt, const Bridge* steg)
    : m_rate(rate), m_ungedaempftAb(ungedaempftAb)
{
    const double pi = std::numbers::pi;
    const double dt = 1.0 / rate;
    // der Stegpunkt je Taste
    std::vector<int> punkt(kTasten, -1);
    for (std::size_t p = 0; p < koerper.stegTasten.size(); ++p)
    {
        const int j = koerper.stegTasten[p] - kTasteMin;
        if (j >= 0 && j < kTasten && punkt[static_cast<std::size_t>(j)] < 0) punkt[static_cast<std::size_t>(j)] = static_cast<int>(p);
    }
    const auto formAn = [&](const MitschwingKoerper::Mode& mode, int j) {
        const int p = punkt[static_cast<std::size_t>(j)];
        return p >= 0 && static_cast<std::size_t>(p) < mode.form.size() ? mode.form[static_cast<std::size_t>(p)] : 0.0;
    };
    double langsamste = std::numeric_limits<double>::infinity();
    for (const MitschwingKoerper::Mode& k : koerper.moden)
    {
        if (k.hz > grenzeHz || k.hz <= 0.0) continue;
        const double w = 2.0 * pi * k.hz;
        const double sigma = 0.5 * k.verlust * w;
        langsamste = std::min(langsamste, sigma);
        const std::complex<double> p = std::exp(std::complex<double>(-sigma, w) * dt);
        for (int j = 0; j < kTasten; ++j) m_phi.push_back(static_cast<float>(formAn(k, j)));
        m_pr.push_back(static_cast<float>(p.real()));
        m_pi.push_back(static_cast<float>(p.imag()));
        m_ein.push_back(static_cast<float>(dt / w));
        m_w2.push_back(static_cast<float>(w * w));
        for (std::size_t c = 0; c < 2; ++c)
        {
            m_gr[c].push_back(static_cast<float>(k.abstrahlung[c].real()));
            m_gi[c].push_back(static_cast<float>(k.abstrahlung[c].imag()));
        }
        ++m_m;
    }
    m_koerperS = std::isfinite(langsamste) && langsamste > 0.0 ? kSchwelleJe60 * kLn1000 / langsamste : 0.0;
    m_koerperTakte = static_cast<std::int64_t>(std::ceil(m_koerperS * rate));

    m_ab.push_back(0);
    for (int j = 0; j < kTasten; ++j)
    {
        HammerAnschlag a;
        a.taste = kTasteMin + j;
        a.hz = 440.0 * std::exp2((a.taste - 69) / 12.0);
        a.rate = 48000;  // die Teiltoene wie im Ton bei 48 kHz, hier nur bis zur Grenze
        if (steg != nullptr) a.bremsung = rueckwirkung(saite, a.taste, *steg);  // 31i-8: dieselben Moden wie im Ton
        const double b = valueAtNote(saite.inharmonizitaet, a.taste, Scale::Logarithmic);
        const double laenge = valueAtNote(saite.saitenLaengeM, a.taste, Scale::Logarithmic);
        const double mu = valueAtNote(saite.saitenMasseGm, a.taste, Scale::Logarithmic) * 1e-3;
        const double f0 = a.hz / std::sqrt(1.0 + b);
        const double t0 = 4.0 * laenge * laenge * f0 * f0 * mu;  // Zug aus Laenge, Masse und Grundton
        const double daempfS = valueAtNote(saite.daempferS, a.taste, Scale::Logarithmic);
        const double sigmaD = kLn1000 / daempfS;
        m_daempferS.push_back(daempfS);
        m_ruheTakte.push_back(static_cast<std::int64_t>(std::ceil(kSchwelleJe60 * daempfS * rate)));
        const int chor = chorAn(saite, a.taste);
        const double winkel = valueAtNote(saite.stegWinkelGrad, a.taste, Scale::Linear) * pi / 180.0;
        double still = 0.0;
        double langsam = std::numeric_limits<double>::infinity();
        for (const TeiltonModen& t : hammerTeiltonModen(saite, a))
        {
            if (t.hz > grenzeHz) break;
            const double w = 2.0 * pi * t.hz;
            const double amSteg = t0 * t.teilton * pi / laenge * std::cos(winkel);
            double c = chor * amSteg * amSteg * 2.0 / (laenge * mu) / w;  // N je (m·s): Sinus-Antwort der Kraft
            double frueh = 0.0;
            for (const EbenenMode& e : t.moden)
                if (std::abs(e.anteil) > kAnteilZaehlt)
                {
                    frueh = std::max(frueh, -e.lambda.real());
                    langsam = std::min(langsam, -e.lambda.real());
                }
            // der Verlust am Steg aus der Nachgiebigkeit des Koerpers (alle Moden der Datei), MS2 a
            std::complex<double> h{0.0, 0.0};
            for (const MitschwingKoerper::Mode& k : koerper.moden)
            {
                const double wn = 2.0 * pi * k.hz;
                const double phi = formAn(k, j);
                h += phi * phi / std::complex<double>(wn * wn - w * w, k.verlust * wn * w);
            }
            const double im = -0.5 * c * h.imag();
            MitschwingKopplung kp{a.taste, t.teilton, t.hz, im, frueh, 1.0};
            if (begrenzt && im > frueh && im > 0.0) kp.faktor = frueh / im;
            c *= kp.faktor;
            m_kopplung.push_back(kp);
            for (const EbenenMode& e : t.moden)
            {
                const std::complex<double> p = std::exp(e.lambda * dt);
                const std::complex<double> q = std::exp(std::complex<double>(std::min(e.lambda.real(), -sigmaD), e.lambda.imag()) * dt);
                const std::complex<double> g = e.anteil * c * dt;
                still += (p * g / (1.0 - p)).imag();
                m_lambda.push_back(e.lambda);
                m_eingang.push_back(g);
                m_sr.push_back(static_cast<float>(p.real()));
                m_si.push_back(static_cast<float>(p.imag()));
                m_dr.push_back(static_cast<float>(q.real()));
                m_di.push_back(static_cast<float>(q.imag()));
                m_cr.push_back(static_cast<float>(g.real()));
                m_ci.push_back(static_cast<float>(g.imag()));
            }
        }
        m_ab.push_back(static_cast<int>(m_sr.size()));
        m_statisch.push_back(static_cast<float>(still));
        m_klingS.push_back(std::isfinite(langsam) && langsam > 0.0 ? kLn1000 / langsam : 0.0);
    }
}

Mitschwingen::Stufenpole Mitschwingen::poleBei(int stufe) const
{
    const double dt = 1.0 / m_rate;
    const double anteil = daempferAnteil(stufe, false);
    Stufenpole pole;
    pole.re.resize(m_lambda.size());
    pole.im.resize(m_lambda.size());
    pole.statisch.resize(kTasten);
    for (std::size_t j = 0; j < static_cast<std::size_t>(kTasten); ++j)
    {
        const double sigmaD = kLn1000 / m_daempferS[j];
        double still = 0.0;
        for (auto k = static_cast<std::size_t>(m_ab[j]); k < static_cast<std::size_t>(m_ab[j + 1]); ++k)
        {
            const double sigma = -m_lambda[k].real();
            const std::complex<double> p =
                std::exp(std::complex<double>(-(sigma + (std::max(sigma, sigmaD) - sigma) * anteil), m_lambda[k].imag()) * dt);
            still += (p * m_eingang[k] / (1.0 - p)).imag();
            pole.re[k] = static_cast<float>(p.real());
            pole.im[k] = static_cast<float>(p.imag());
        }
        pole.statisch[j] = static_cast<float>(still);
    }
    return pole;
}

double Mitschwingen::daempferS(int taste) const
{
    const int j = taste - kTasteMin;
    return j >= 0 && j < kTasten ? m_daempferS[static_cast<std::size_t>(j)] : 0.0;
}

double Mitschwingen::klingS(int taste) const
{
    const int j = taste - kTasteMin;
    return j >= 0 && j < kTasten ? m_klingS[static_cast<std::size_t>(j)] : 0.0;
}

MitschwingReichweite Mitschwingen::reichweite(const OffeneSaiten& offen, std::int64_t kraftEnde, double unterDb) const
{
    MitschwingReichweite r;
    const std::int64_t anregungBis = kraftEnde + m_koerperTakte;
    std::int64_t still = kraftEnde;
    for (int j = 0; j < kTasten; ++j)
    {
        const auto J = static_cast<std::size_t>(j);
        if (m_ab[J + 1] == m_ab[J]) continue;  // kein Teilton bis zur Grenze: sie schwingt nicht mit
        const double klingTakte = m_klingS[J] * m_rate;
        if (kTasteMin + j >= m_ungedaempftAb)
        {
            still = std::max(still, anregungBis + static_cast<std::int64_t>(std::ceil(unterDb / 60.0 * klingTakte)));
            continue;
        }
        static const std::vector<OffeneStrecke> kKeine;
        const std::vector<OffeneStrecke>& s = J < offen.size() ? offen[J] : kKeine;
        // offen, solange der Koerper Kraft traegt?
        const bool angeregt = std::any_of(s.begin(), s.end(), [&](const OffeneStrecke& x) { return x.von < anregungBis && x.bis > 0; });
        if (!angeregt) continue;
        r.tasten.push_back(kTasteMin + j);
        // ab dem Ende der Anregung: offen faellt der Pegel mit der eigenen Zeit, zu mit der schnelleren
        const double offenJe = 60.0 / std::max(klingTakte, 1.0);
        const double zuJe = std::max(offenJe, 60.0 / std::max(m_daempferS[J] * m_rate, 1.0));
        double pegel = 0.0;
        std::int64_t t = anregungBis;
        std::size_t i = 0;
        while (pegel > -unterDb)
        {
            while (i < s.size() && s[i].bis <= t) ++i;
            const bool auf = i < s.size() && s[i].von <= t;
            const std::int64_t naechster = auf ? s[i].bis : i < s.size() ? s[i].von : std::numeric_limits<std::int64_t>::max();
            // auf einer Stufe dazwischen der Anteil des Daempfers (S306); frei genau `offenJe`
            const double je = auf ? offenJe + (zuJe - offenJe) * daempferAnteil(s[i].stufe, false) : zuJe;
            const double bisStill = (pegel + unterDb) / je;
            if (static_cast<double>(naechster - t) >= bisStill)
            {
                t += static_cast<std::int64_t>(std::ceil(bisStill));
                break;
            }
            pegel -= je * static_cast<double>(naechster - t);
            t = naechster;
        }
        r.bis.push_back(t);
        still = std::max(still, t);
    }
    r.ende = still + m_koerperTakte;
    return r;
}

std::vector<float> Mitschwingen::rechne(const std::vector<MitschwingQuelle>& quellen, const OffeneSaiten& offen,
                                        std::int64_t hoechstens, double stilleDb) const
{
#if defined(__clang__)
#pragma clang fp reassociate(on)
#endif
    using Real = float;
    const auto M = static_cast<std::size_t>(m_m);
    if (hoechstens <= 0 || quellen.empty()) return {};
    std::vector<Real> aus(static_cast<std::size_t>(2 * hoechstens), 0.0f);

    // die Wechsel der Daempfer: dort beginnt ein neuer Abschnitt
    std::vector<std::int64_t> wechsel;
    for (std::size_t j = 0; j < offen.size() && j < static_cast<std::size_t>(kTasten); ++j)
        for (const OffeneStrecke& s : offen[j])
        {
            wechsel.push_back(s.von);
            wechsel.push_back(s.bis);
        }
    std::sort(wechsel.begin(), wechsel.end());
    wechsel.erase(std::unique(wechsel.begin(), wechsel.end()), wechsel.end());

    // die Kraefte je Taste; bis wann rechnet ihr Koerper?
    std::vector<std::vector<const MitschwingQuelle*>> jeTaste(kTasten);
    std::vector<std::int64_t> koerperBis(kTasten, -1);
    std::int64_t kraftEnde = 0;
    for (const MitschwingQuelle& q : quellen)
    {
        const int j = q.taste - kTasteMin;
        if (j < 0 || j >= kTasten || q.kraft.empty()) continue;
        const auto J = static_cast<std::size_t>(j);
        jeTaste[J].push_back(&q);
        const std::int64_t e = q.start + static_cast<std::int64_t>(q.kraft.size());
        koerperBis[J] = std::max(koerperBis[J], e + m_koerperTakte);
        kraftEnde = std::max(kraftEnde, e);
    }

    std::vector<std::vector<Real>> br(kTasten), bi(kTasten);  // der Koerper je Taste mit Kraft
    std::vector<Real> zr(m_sr.size(), 0.0f), zi(m_sr.size(), 0.0f);
    std::vector<Real> or_(M, 0.0f), oi(M, 0.0f);
    std::vector<std::int64_t> ruhtAb(kTasten, -1);
    std::vector<std::size_t> platz(kTasten, 0);
    std::vector<int> stand(kTasten, 0);  // 0 ruht, 1 zu und klingt aus, 2 offen (auch halb, `stufe`)
    std::vector<int> stufe(kTasten, 0);  // die Stufe des Daempfers, solange sie offen ist
    std::array<Stufenpole, kDamperSteps> halb;  // die Pole der Stufen dazwischen, beim ersten Gebrauch gerechnet
    std::vector<char> angeregt(kTasten, 0);  // offen gewesen, solange der Koerper Kraft trug (seit sie zuletzt ruhte)
    std::vector<Real> u(static_cast<std::size_t>(kBlock) * kTasten), f(static_cast<std::size_t>(kBlock) * kTasten);
    std::vector<Real> q(static_cast<std::size_t>(kBlock) * M), kraft(kBlock);
    std::vector<int> offeneListe, klingendeListe;
    offeneListe.reserve(kTasten);
    klingendeListe.reserve(kTasten);
    std::size_t naechsterWechsel = 0;
    Real spitze = 0.0f;
    const auto schwelle = static_cast<Real>(std::pow(10.0, -stilleDb / 20.0));
    std::int64_t lautZuletzt = 0;  // der letzte Takt ueber der Schwelle
    const auto halbeSekunde = static_cast<std::int64_t>(m_rate / 2);
    std::int64_t t0 = 0;
    for (; t0 < hoechstens;)
    {
        while (naechsterWechsel < wechsel.size() && wechsel[naechsterWechsel] <= t0) ++naechsterWechsel;
        std::int64_t t1 = std::min<std::int64_t>(t0 + kBlock, hoechstens);
        if (naechsterWechsel < wechsel.size()) t1 = std::min(t1, wechsel[naechsterWechsel]);
        const int n = static_cast<int>(t1 - t0);

        // traegt der Koerper in diesem Abschnitt Kraft aus den Quellen?
        const bool koerper = std::any_of(koerperBis.begin(), koerperBis.end(), [t0](std::int64_t b) { return b > t0; });
        // der Stand der Saiten in diesem Abschnitt; gerechnet wird eine Saite nur, wenn sie angeregt wurde — eine, die nie offen
        // war, solange der Koerper Kraft trug, bleibt genau null
        offeneListe.clear();
        klingendeListe.clear();
        for (int j = 0; j < kTasten; ++j)
        {
            const auto J = static_cast<std::size_t>(j);
            stufe[J] = kTasteMin + j >= m_ungedaempftAb ? kDamperSteps : J < offen.size() ? stufeBei(offen[J], platz[J], t0) : 0;
            if (stufe[J] > 0)
            {
                if (Stufenpole& pole = halb[static_cast<std::size_t>(stufe[J] % kDamperSteps)]; stufe[J] < kDamperSteps && pole.re.empty())
                    pole = poleBei(stufe[J]);
                stand[J] = 2;
                ruhtAb[J] = t1 + m_ruheTakte[J];
                if (koerper) angeregt[J] = 1;
            }
            else if (ruhtAb[J] > t0)
                stand[J] = 1;
            else if (stand[J] != 0)
            {
                // sie ruht: ihr Zustand wird null (auf die Strecken bezogen, nicht auf das Signal)
                stand[J] = 0;
                angeregt[J] = 0;
                std::fill(zr.begin() + m_ab[J], zr.begin() + m_ab[J + 1], 0.0f);
                std::fill(zi.begin() + m_ab[J], zi.begin() + m_ab[J + 1], 0.0f);
            }
            if (stand[J] == 2 && koerper) offeneListe.push_back(j);
            if (stand[J] > 0 && angeregt[J] != 0 && m_ab[J + 1] > m_ab[J]) klingendeListe.push_back(j);
        }

        // 1. die Kraefte je Taste in ihren eigenen Satz Moden; die eigene Saite bekommt ihren Anteil abgezogen
        std::fill(q.begin(), q.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(n) * M), 0.0f);
        std::fill(u.begin(), u.begin() + static_cast<std::ptrdiff_t>(n) * kTasten, 0.0f);
        for (int j = 0; j < kTasten; ++j)
        {
            const auto J = static_cast<std::size_t>(j);
            if (koerperBis[J] <= t0) continue;
            std::fill(kraft.begin(), kraft.begin() + n, 0.0f);
            for (const MitschwingQuelle* s : jeTaste[J])
            {
                const std::int64_t e = s->start + static_cast<std::int64_t>(s->kraft.size());
                for (std::int64_t i = std::max(t0, s->start); i < std::min(t1, e); ++i)
                    kraft[static_cast<std::size_t>(i - t0)] += s->kraft[static_cast<std::size_t>(i - s->start)];
            }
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
                    const Real ph = m_phi[k * kTasten + J];
                    const Real a = zR[k] + m_ein[k] * ph * F;
                    const Real b = zI[k];
                    eigen += ph * b;
                    qz[k] += b;
                    zR[k] = m_pr[k] * a - m_pi[k] * b;
                    zI[k] = m_pr[k] * b + m_pi[k] * a;
                }
                u[static_cast<std::size_t>(i) * kTasten + J] -= eigen;
            }
            if (koerperBis[J] <= t1)
            {
                // nach −120 dB: der Koerper dieser Taste ist still
                std::fill(br[J].begin(), br[J].end(), 0.0f);
                std::fill(bi[J].begin(), bi[J].end(), 0.0f);
            }
        }

        // 2. die Auslenkung an den offenen Stegpunkten, 3. die Saiten
        std::fill(f.begin(), f.begin() + static_cast<std::ptrdiff_t>(n) * kTasten, 0.0f);
        if (!klingendeListe.empty())
        {
            if (koerper && !offeneListe.empty())
            {
                const bool alle = 2 * offeneListe.size() > static_cast<std::size_t>(kTasten);
                for (int i = 0; i < n; ++i)
                {
                    Real* uz = &u[static_cast<std::size_t>(i) * kTasten];
                    const Real* qz = &q[static_cast<std::size_t>(i) * M];
                    for (std::size_t k = 0; k < M; ++k)
                    {
                        const Real* ph = &m_phi[k * kTasten];
                        const Real x = qz[k];
                        if (alle)
                            for (int j = 0; j < kTasten; ++j) uz[j] += ph[j] * x;
                        else
                            for (const int j : offeneListe) uz[j] += ph[j] * x;
                    }
                }
            }
            for (const int j : klingendeListe)
            {
                const auto J = static_cast<std::size_t>(j);
                const bool frei = stand[J] == 2;
                const Stufenpole* dazwischen = frei && stufe[J] < kDamperSteps ? &halb[static_cast<std::size_t>(stufe[J])] : nullptr;
                const auto a0 = static_cast<std::size_t>(m_ab[J]), a1 = static_cast<std::size_t>(m_ab[J + 1]);
                const Real* PR = dazwischen != nullptr ? dazwischen->re.data() : frei ? m_sr.data() : m_dr.data();
                const Real* PI = dazwischen != nullptr ? dazwischen->im.data() : frei ? m_si.data() : m_di.data();
                const Real statisch = dazwischen != nullptr ? dazwischen->statisch[J] : m_statisch[J];
                const bool getrieben = frei && koerper;
                for (int i = 0; i < n; ++i)
                {
                    const Real x = getrieben ? u[static_cast<std::size_t>(i) * kTasten + J] : 0.0f;
                    Real s = -statisch * x;
                    for (std::size_t k = a0; k < a1; ++k)
                    {
                        s += zi[k];
                        const Real a = zr[k] + m_cr[k] * x, b = zi[k] + m_ci[k] * x;
                        zr[k] = PR[k] * a - PI[k] * b;
                        zi[k] = PR[k] * b + PI[k] * a;
                    }
                    f[static_cast<std::size_t>(i) * kTasten + J] = s;
                }
            }
        }

        // 4. ihre Stegkraefte durch den Koerper zum Ohr
        const bool alleKlingen = 2 * klingendeListe.size() > static_cast<std::size_t>(kTasten);
        for (int i = 0; i < n; ++i)
        {
            const Real* fz = &f[static_cast<std::size_t>(i) * kTasten];
            Real links = 0.0f, rechts = 0.0f;
            for (std::size_t k = 0; k < M; ++k)
            {
                Real F = 0.0f;
                const Real* ph = &m_phi[k * kTasten];
                if (alleKlingen)
                    for (int j = 0; j < kTasten; ++j) F += ph[j] * fz[j];
                else
                    for (const int j : klingendeListe) F += ph[j] * fz[j];
                const Real b = oi[k], a0 = or_[k];
                links += m_gr[0][k] * F - m_w2[k] * (m_gr[0][k] * b + m_gi[0][k] * a0);
                rechts += m_gr[1][k] * F - m_w2[k] * (m_gr[1][k] * b + m_gi[1][k] * a0);
                const Real a = a0 + m_ein[k] * F;
                or_[k] = m_pr[k] * a - m_pi[k] * b;
                oi[k] = m_pr[k] * b + m_pi[k] * a;
            }
            const auto t = static_cast<std::size_t>(t0 + i);
            aus[2 * t] = links;
            aus[2 * t + 1] = rechts;
            const Real betrag = std::max(std::abs(links), std::abs(rechts));
            spitze = std::max(spitze, betrag);
            if (betrag > spitze * schwelle) lautZuletzt = t0 + i;
        }
        t0 = t1;
        // still: die Kraefte vorbei, der Koerper der Tasten still, der Druck seit einer halben Sekunde unter −120 dB
        if (t0 >= kraftEnde && !koerper && t0 - lautZuletzt > halbeSekunde) break;
    }
    aus.resize(static_cast<std::size_t>(2 * std::min(t0, hoechstens)));
    return aus;
}

std::vector<float> Mitschwingen::durchDenKoerper(const std::vector<MitschwingQuelle>& quellen, std::int64_t frames) const
{
    const auto M = static_cast<std::size_t>(m_m);
    std::vector<float> aus(static_cast<std::size_t>(2 * std::max<std::int64_t>(frames, 0)), 0.0f);
    std::vector<float> kraft(static_cast<std::size_t>(std::max<std::int64_t>(frames, 0)) * kTasten, 0.0f);
    for (const MitschwingQuelle& s : quellen)
    {
        const int j = s.taste - kTasteMin;
        if (j < 0 || j >= kTasten) continue;
        for (std::size_t i = 0; i < s.kraft.size(); ++i)
        {
            const std::int64_t t = s.start + static_cast<std::int64_t>(i);
            if (t >= 0 && t < frames) kraft[static_cast<std::size_t>(t) * kTasten + static_cast<std::size_t>(j)] += s.kraft[i];
        }
    }
    std::vector<float> or_(M, 0.0f), oi(M, 0.0f);
    for (std::int64_t t = 0; t < frames; ++t)
    {
        const float* fz = &kraft[static_cast<std::size_t>(t) * kTasten];
        float links = 0.0f, rechts = 0.0f;
        for (std::size_t k = 0; k < M; ++k)
        {
            float F = 0.0f;
            for (int j = 0; j < kTasten; ++j) F += m_phi[k * kTasten + static_cast<std::size_t>(j)] * fz[j];
            const float b = oi[k], a0 = or_[k];
            links += m_gr[0][k] * F - m_w2[k] * (m_gr[0][k] * b + m_gi[0][k] * a0);
            rechts += m_gr[1][k] * F - m_w2[k] * (m_gr[1][k] * b + m_gi[1][k] * a0);
            const float a = a0 + m_ein[k] * F;
            or_[k] = m_pr[k] * a - m_pi[k] * b;
            oi[k] = m_pr[k] * b + m_pi[k] * a;
        }
        aus[static_cast<std::size_t>(2 * t)] = links;
        aus[static_cast<std::size_t>(2 * t + 1)] = rechts;
    }
    return aus;
}

}  // namespace lumi::kern::hammer
