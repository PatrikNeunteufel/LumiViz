// S252, 34m-6 (Luecke aus LR14 a): klingt der Ton unter der Anblasschwelle weiter? Gemeinsamer Teil der beiden Proben
// 2026-12-07_S252_hysterese_schleife.cpp und …_hysterese_alphorn.cpp. Nach 2026-12-07_S252_kennlinie.hpp einbinden.
//
// Je Ton (Lippenfrequenz bei 1,5 S auf den Zielton gestellt, danach fest):
//   0. Pruefung: Pegel bei konstant 1,5 S (muss die Kennlinie treffen) und bei 3,4 S (Lippe neu gestellt).
//   1. abwaerts: 1,5 S halten, dann geradlinig auf 0,3 S; je 0,25 s Blasdruck, Hub, Ton, dB(A). P_aus: Hub < 2 % von P.
//   2. aufwaerts: 0,5 S halten, dann geradlinig auf 1,5 S. P_ein: Hub >= 50 % von P.
//   3. Zungenstoss (Anstieg 1 ms, Ueberschwinger 3 ueber 20 ms) bei 0,8 / 1,0 / 1,25 S: steht der Ton, ab wann?
#pragma once

namespace s252h
{

using Druck = std::function<double(double)>;
using LaufFn = std::function<s252::Lauf(double fl, const Druck& druck, double dauerS)>;

struct Reihe
{
    double t = 0.0, p = 0.0, hub = 0.0, cent = 0.0, la = -200.0;
    bool ton = false;
};

inline std::vector<Reihe> reihen(const s252::Lauf& l, const Druck& d, double ziel, const std::function<Komplex(double)>& ueb, double von)
{
    std::vector<Reihe> r;
    const double ende = static_cast<double>(l.kessel.size()) / kRate;
    for (double t = von; t + 0.25 <= ende + 1e-9; t += 0.25)
    {
        Reihe x;
        x.t = t;
        x.p = d(t + 0.125);
        x.hub = s252::hub(l.kessel, t, t + 0.25);
        x.ton = x.hub >= 0.02 * x.p;
        if (x.ton)
        {
            double f = ziel;
            for (int i = 0; i < 3; ++i)
                f += std::arg(s252::amp(l.fluss, f, t + 0.125, t + 0.25) / s252::amp(l.fluss, f, t, t + 0.125)) / (2.0 * kPi * 0.125);
            x.cent = 1200.0 * std::log2(f / ziel);
            x.la = s252::schall(l.aussen, f, t, t + 0.25, ueb).la;
        }
        r.push_back(x);
    }
    return r;
}

/// haltS: Haltezeit vor der Rampe; rampeS: Dauer der Rampe; konstS: Dauer der Laeufe bei festem Druck; fensterS: Messfenster.
inline void untersuche(const std::string& name, int n, double ziel, double s, double flStart, const LaufFn& lauf,
                       const std::function<Komplex(double)>& ueb, double haltS, double rampeS, double konstS, double fensterS)
{
    const auto fest = [&](double fl, double p) { return lauf(fl, [p](double t) { return p * std::min(1.0, t / 0.02); }, konstS); };
    double fl = flStart;
    const s252::Punkt p15 = s252::punkt(fest, ueb, ziel, s, 1.5, fl, fensterS);
    double fl34 = fl;
    const s252::Punkt p34 = s252::punkt(fest, ueb, ziel, s, 3.4, fl34, fensterS);
    std::printf("\n######## %s n %d, Ziel %.2f Hz, S %.0f Pa\n", name.c_str(), n, ziel, s);
    std::printf("== 0. konstant 1,5 S: %s, f_L %.2f Hz, %+.1f Cent, %.1f dB(A), Hub %.2f P | 3,4 S: %s, %.1f dB(A)\n", p15.stand, fl, p15.cent,
                p15.schall.la, p15.hubRel, p34.stand, p34.schall.la);

    // 1. abwaerts
    const Druck ab = [=](double t) {
        if (t < haltS) return 1.5 * s * std::min(1.0, t / 0.02);
        return s * std::max(0.3, 1.5 - 1.2 * (t - haltS) / rampeS);
    };
    const s252::Lauf la = lauf(fl, ab, haltS + rampeS);
    const std::vector<Reihe> ra = reihen(la, ab, ziel, ueb, haltS - 0.25);
    std::printf("== 1. abwaerts (t s, P / S, Hub / P, Cent, dB(A))\n");
    double pAus = 0.0, laMin = 1e9, laLetzt = 0.0, cMin = 1e9, cMax = -1e9, hubLetzt = 0.0;
    bool aus = false;
    for (const Reihe& x : ra)
    {
        if (x.ton)
            std::printf("   %5.2f  %5.3f  %5.2f  %+6.1f  %5.1f\n", x.t, x.p / s, x.hub / x.p, x.cent, x.la);
        else
            std::printf("   %5.2f  %5.3f  %5.3f  kein Ton\n", x.t, x.p / s, x.hub / x.p);
        if (aus) continue;
        if (!x.ton)
        {
            aus = true;
            pAus = x.p;
            continue;
        }
        laMin = std::min(laMin, x.la);
        laLetzt = x.la;
        hubLetzt = x.hub / x.p;
        cMin = std::min(cMin, x.cent);
        cMax = std::max(cMax, x.cent);
    }
    if (aus)
        std::printf("== 1. P_aus / S %.3f (%.0f Pa); letzter Ton davor %.1f dB(A), Hub %.2f P; kleinster Pegel %.1f dB(A); Ton %+.1f … %+.1f Cent\n",
                    pAus / s, pAus, laLetzt, hubLetzt, laMin, cMin, cMax);
    else
        std::printf("== 1. kein Abriss bis 0,3 S; kleinster Pegel %.1f dB(A) (zuletzt %.1f, Hub %.2f P); Ton %+.1f … %+.1f Cent\n", laMin, laLetzt,
                    hubLetzt, cMin, cMax);
    std::printf("== 1. (die Pegel unter dem Knick sind Abklingen waehrend der Rampe, kein gehaltener Ton — dafuer Teil 4)\n");

    // 4. Stufe abwaerts: 1,5 S halten, in 0,2 s auf mal * S, dann halten; steht der Ton dort (Hub am Ende gegen den Hub
    //    ein Drittel der Haltezeit davor auf 3 %)?
    const double stufeS = 0.75 * rampeS;
    std::printf("== 4. Stufe von 1,5 S auf mal S, %.1f s gehalten: mal | Hub / P | steht (Hub Ende / davor) | Cent | dB(A)\n", stufeS);
    double leisester = 1e9, malLeisester = 0.0;
    for (const double mal : {1.25, 1.15, 1.1, 1.05, 1.02, 1.0, 0.95, 0.9, 0.8, 0.7, 0.6})
    {
        const Druck stufe = [=](double t) {
            if (t < haltS) return 1.5 * s * std::min(1.0, t / 0.02);
            return s * (1.5 + (mal - 1.5) * std::min(1.0, (t - haltS) / 0.2));
        };
        const double dauer = haltS + stufeS;
        const s252::Lauf ls = lauf(fl, stufe, dauer);
        const std::vector<Reihe> spaet = reihen(ls, stufe, ziel, ueb, dauer - 0.25);
        const double endHub = s252::hub(ls.kessel, dauer - 0.25, dauer);
        const double vor = s252::hub(ls.kessel, dauer - stufeS / 3.0 - 0.25, dauer - stufeS / 3.0);
        if (spaet.empty() || !spaet.back().ton)
        {
            std::printf("   %4.2f | %5.3f | kein Ton\n", mal, endHub / (mal * s));
            continue;
        }
        const double stetig = endHub / std::max(1e-9, vor);
        const bool steht = std::abs(stetig - 1.0) < 0.03;
        std::printf("   %4.2f | %5.2f | %s (%.3f) | %+5.1f | %5.1f\n", mal, endHub / (mal * s), steht ? "ja" : (stetig < 1.0 ? "klingt ab" : "waechst"), stetig,
                    spaet.back().cent, spaet.back().la);
        if (steht && spaet.back().la < leisester)
        {
            leisester = spaet.back().la;
            malLeisester = mal;
        }
    }
    if (malLeisester > 0.0)
        std::printf("== 4. leisester stehender Ton %.1f dB(A) bei %.2f S; Dynamik bis 3,4 S: %.1f dB(A); 1,5 S … 3,4 S: %.1f dB(A)\n", leisester,
                    malLeisester, p34.schall.la - leisester, p34.schall.la - p15.schall.la);

    // 2. aufwaerts
    const double haltAuf = 0.5 * haltS;
    const Druck auf = [=](double t) {
        if (t < haltAuf) return 0.5 * s * std::min(1.0, t / 0.02);
        return s * std::min(1.5, 0.5 + (t - haltAuf) / rampeS);
    };
    const s252::Lauf lu = lauf(fl, auf, haltAuf + rampeS + 1.0);
    double pEin = 0.0;
    for (const Reihe& x : reihen(lu, auf, ziel, ueb, haltAuf))
        if (x.hub >= 0.5 * x.p)
        {
            pEin = x.p;
            break;
        }
    if (pEin > 0.0)
        std::printf("== 2. aufwaerts: P_ein / S %.3f (Hub >= 50 %% von P; Rampe %.0f s, verzoegert durch das Anwachsen)", pEin / s, rampeS);
    else
        std::printf("== 2. aufwaerts: kein Einsatz bis 1,5 S in %.0f s", rampeS + 1.0);
    if (aus && pEin > 0.0) std::printf("; Hysterese P_ein / P_aus %.2f", pEin / pAus);
    std::printf("\n");

    // 3. Zungenstoss
    std::printf("== 3. Zungenstoss (Anstieg 1 ms, Ueberschwinger 3, 20 ms), Lauf %.1f s: mal S | Hub / P am Ende | steht | halb s | dB(A)\n", konstS);
    for (const double mal : {0.8, 1.0, 1.25})
    {
        const double p = mal * s;
        const Druck stoss = [p](double t) { return p * std::min(1.0, t / 0.001) * (1.0 + 3.0 * std::exp(-t / 0.02)); };
        const s252::Lauf ls = lauf(fl, stoss, konstS);
        const double endHub = s252::hub(ls.kessel, konstS - fensterS, konstS);
        const double vor = s252::hub(ls.kessel, konstS - 3.0 * fensterS, konstS - 2.0 * fensterS);
        if (endHub < 0.02 * p)
        {
            std::printf("   %4.2f | %5.3f | stirbt (Hub bei %.1f s: %.3f P)\n", mal, endHub / p, konstS - 2.5 * fensterS, vor / p);
            continue;
        }
        const double hz = s252::grundton(ls.fluss);
        const double stetig = endHub / std::max(1e-9, vor);
        std::printf("   %4.2f | %5.2f | %s (%.3f) | %5.2f | %5.1f | %+.1f Cent\n", mal, endHub / p,
                    std::abs(stetig - 1.0) < 0.03 ? "ja" : (stetig < 1.0 ? "klingt ab" : "waechst noch"), stetig, s252::halbZeit(ls.kessel, hz, endHub),
                    s252::schall(ls.aussen, hz, konstS - fensterS, konstS, ueb).la, hz > 0.0 ? 1200.0 * std::log2(hz / ziel) : 0.0);
    }
    std::fflush(stdout);
}

}  // namespace s252h
