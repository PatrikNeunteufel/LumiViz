// Die 16 Saiten als Moden bei 96 kHz: Zahl der Moden, Soll gegen den Umlauf (rt), Vibrato hin und zurueck, Rechenzeit.
#include "tafel.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace
{
constexpr double kPi = std::numbers::pi;
struct M
{
    std::vector<double> pR, pI, zR, zI, e, bR, bI, cR, cI, w, sg;
    int n = 0;
    void groesse(int k)
    {
        n = k;
        for (auto* v : {&pR, &pI, &zR, &zI, &e, &bR, &bI, &cR, &cI, &w, &sg}) v->assign(static_cast<std::size_t>((k + 3) & ~3), 0.0);
    }
};
double omN(const rt::StringValues& s, double L, int n)
{
    const double q = n * kPi / L;
    return std::sqrt((s.tension * q * q + s.bendingStiffness * q * q * q * q) / s.mass);
}
double sigma(const rt::StringValues& s, double L, int n)
{
    const double k = n * kPi / L, om = omN(s, L, n), T = s.tension, EI = s.bendingStiffness;
    return (T * (s.lossInner * om + s.lossAir) + EI * s.lossBending * k * k * om) / (2.0 * (T + EI * k * k));
}
// Umstimmen: Frequenz und Form neu, Drehung per Reihe um die alte (|dw dt| klein)
void stimme(M& m, const rt::StringValues& s, double L, double xb, bool quer, double fT, double q)
{
#pragma clang fp reassociate(on) contract(fast)
    const double dt = 1.0 / rt::kRate;
    const double t = s.tension / s.mass * (kPi / L) * (kPi / L), b = s.bendingStiffness / s.mass * std::pow(kPi / L, 4);
    const double beta = kPi * xb / L;
    for (int i = 0; i < m.n; ++i)
    {
        const double k = i + 1;
        const double w = quer ? std::sqrt(t * k * k + b * k * k * k * k) : 2.0 * kPi * fT * k;
        const double x = (w - m.w[static_cast<std::size_t>(i)]) * dt, x2 = x * x;
        const double c = 1.0 - x2 * (0.5 - x2 * (1.0 / 24.0 - x2 / 720.0)), si = x * (1.0 - x2 * (1.0 / 6.0 - x2 * (1.0 / 120.0 - x2 / 5040.0)));
        const double r = m.pR[static_cast<std::size_t>(i)] * c - m.pI[static_cast<std::size_t>(i)] * si;
        m.pI[static_cast<std::size_t>(i)] = m.pR[static_cast<std::size_t>(i)] * si + m.pI[static_cast<std::size_t>(i)] * c;
        m.pR[static_cast<std::size_t>(i)] = r;
        m.w[static_cast<std::size_t>(i)] = w;
    }
    // sin(k beta) ueber die Drehung
    const double cb = std::cos(beta), sb = std::sin(beta);
    double a = 0.0, d = 1.0;
    for (int i = 0; i < m.n; ++i)
    {
        const double na = a * cb + d * sb;
        d = d * cb - a * sb;
        a = na;
        m.e[static_cast<std::size_t>(i)] = a;
    }
    (void)q;
}
double vor(M& m, double f)
{
#pragma clang fp reassociate(on) contract(fast)
    double* __restrict zR = m.zR.data();
    double* __restrict zI = m.zI.data();
    const double *__restrict pR = m.pR.data(), *__restrict pI = m.pI.data(), *__restrict e = m.e.data(), *__restrict bR = m.bR.data(),
                 *__restrict bI = m.bI.data();
    double s = 0.0;
    const int n = static_cast<int>(m.zR.size());
    for (int i = 0; i < n; ++i)
    {
        const double fe = f * e[i], r = pR[i] * zR[i] - pI[i] * zI[i] + bR[i] * fe;
        zI[i] = pR[i] * zI[i] + pI[i] * zR[i] + bI[i] * fe;
        zR[i] = r;
        s += e[i] * r;
    }
    return s;
}
double nach(M& m, double f)
{
#pragma clang fp reassociate(on) contract(fast)
    double* __restrict zR = m.zR.data();
    double* __restrict zI = m.zI.data();
    const double *__restrict e = m.e.data(), *__restrict cR = m.cR.data(), *__restrict cI = m.cI.data(), *__restrict bR = m.bR.data();
    double s = 0.0;
    const int n = static_cast<int>(m.zR.size());
    for (int i = 0; i < n; ++i)
    {
        const double fe = f * e[i];
        zR[i] += cR[i] * fe;
        zI[i] += cI[i] * fe;
        s += bR[i] * zI[i];
    }
    return s;
}
}  // namespace

int main(int, char** v)
{
    const double dt = 1.0 / rt::kRate;
    std::printf("Saite     Lage | quer tors | gegen den Umlauf: Cent, Abklingen %% | Vibrato 30 Cent 6 Hz 0,6 s: Pegel dB (groesster), Bend 200 | "
                "%% Echtzeit fest / mit Vibrato\n");
    for (const Saite& x : liesTafel(v[1]))
    {
        const bool bass = x.name[0] == 'b', stahl = x.name == "violin_E";
        const double ratio = bass ? 10.0 : stahl ? 7.0 : 5.14;
        for (const int lage : {0, 12, x.t.frets - 1})
        {
            const double L = x.t.scaleLength * std::exp2(-lage / 12.0), xb = 0.08 * x.t.scaleLength;
            const double fT = ratio * std::sqrt(x.s.tension / x.s.mass) / (2.0 * L);
            int nq = 0, nt = 0;
            while (omN(x.s, L, nq + 1) < 2.0 * kPi * 20000.0) ++nq;
            while ((nt + 1) * fT < 20000.0) ++nt;
            // Soll: derselbe Umlauf wie die Tafel, Teiltoene mit Rate <= 100 1/s
            double cent = 0.0, rate = 0.0;
            for (int n = 1; n <= nq; ++n)
            {
                const double f = omN(x.s, L, n) / (2.0 * kPi), sg = sigma(x.s, L, n);
                if (sg > 100.0) break;
                const auto a = rt::roundTripOfString(x.s, L, f), b = rt::roundTripOfString(x.s, L, f * 1.0001);
                const double tg = (b.delay - a.delay) / (2.0 * kPi * f * 0.0001);
                const double df = (2.0 * kPi * n - a.delay) / tg / (2.0 * kPi);
                cent = std::max(cent, std::abs(1200.0 * std::log2(1.0 + df / f)));
                rate = std::max(rate, 100.0 * std::abs(-std::log(a.magnitude) / tg / sg - 1.0));
            }
            M q, t;
            q.groesse(nq);
            t.groesse(nt);
            const auto setze = [&](M& m, bool quer) {
                for (int i = 0; i < m.n; ++i)
                {
                    const auto j = static_cast<std::size_t>(i);
                    m.w[j] = quer ? omN(x.s, L, i + 1) : 2.0 * kPi * fT * (i + 1);
                    m.sg[j] = quer ? sigma(x.s, L, i + 1) : m.w[j] / 90.0;
                    m.pR[j] = std::exp(-m.sg[j] * dt) * std::cos(m.w[j] * dt), m.pI[j] = std::exp(-m.sg[j] * dt) * std::sin(m.w[j] * dt);
                    m.bR[j] = m.cR[j] = 0.5 * dt, m.zR[j] = 1.0, m.zI[j] = 0.0;
                }
                stimme(m, x.s, L, xb, quer, fT, 0.0);
            };
            // Vibrato und Bend an der freien Saite, je Teilton gegen die gehaltene Note
            double abw[2] = {0.0, 0.0};
            for (int art = 0; art < 2; ++art)
            {
                setze(q, true);
                const int nT = static_cast<int>(0.6 / dt);
                for (int i = 0; i < nT; ++i)
                {
                    if (i % 24 == 0)
                    {
                        const double z = static_cast<double>(i) / nT;
                        const double c = i + 24 >= nT ? 0.0 : art == 0 ? 30.0 * std::sin(2.0 * kPi * 6.0 * i * dt) : 200.0 * std::sin(kPi * z);
                        stimme(q, x.s, L * std::exp2(-c / 1200.0), xb, true, 0.0, 0.0);
                    }
                    vor(q, 0.0);
                }
                for (int i = 0; i < nq; ++i)
                {
                    const auto j = static_cast<std::size_t>(i);
                    if (q.sg[j] > 100.0) break;
                    abw[art] = std::max(abw[art], std::abs(10.0 * std::log10(q.zR[j] * q.zR[j] + q.zI[j] * q.zI[j]) + 20.0 * std::log10(std::exp(1.0)) * q.sg[j] * nT * dt));
                }
            }
            double zeit[2] = {1e9, 1e9};
            volatile double senke = 0.0;
            for (int art = 0; art < 2; ++art)
                for (int lauf = 0; lauf < 3; ++lauf)
                {
                    setze(q, true), setze(t, false);
                    const auto t0 = std::chrono::steady_clock::now();
                    double f = 0.0;
                    for (int i = 0; i < 96000; ++i)
                    {
                        if (art == 1 && i % 24 == 0)
                        {
                            const double l = L * (1.0 + 0.01 * std::sin(0.0004 * i));
                            stimme(q, x.s, l, xb, true, 0.0, 0.0), stimme(t, x.s, l, xb, false, fT * L / l, 0.0);
                        }
                        const double vh = vor(q, f) + vor(t, f);
                        f = 0.1 * vh / (1.0 + std::abs(vh));
                        senke = nach(q, -f) + nach(t, -f);
                    }
                    zeit[art] = std::min(zeit[art], std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                }
            (void)senke;
            std::printf("%-9s %4d | %4d %4d | %6.3f %6.2f | %.1e %.1e | %5.2f / %5.2f\n", x.name.c_str(), lage, nq, nt, cent, rate, abw[0], abw[1],
                        100.0 * zeit[0], 100.0 * zeit[1]);
        }
    }
}
