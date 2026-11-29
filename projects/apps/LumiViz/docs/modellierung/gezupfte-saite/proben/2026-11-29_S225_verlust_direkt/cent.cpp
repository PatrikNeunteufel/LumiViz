static double gCent = 3.0;
#include "UmlaufEntwurf_cent.cpp"
#include "InstrumentModels/zupf/Saiten.hpp"
#include <cstdio>
#include <cstdlib>
int main(int, char** argv)
{
    lumi::kern::setzePoolHoechstens(4);
    const bool harfe = argv[1][0] == 'h';
    gCent = std::atof(argv[2]);
    for (int t = std::atoi(argv[3]); t <= std::atoi(argv[4]); ++t)
    {
        const auto s = harfe ? lumi::kern::zupf::harfenSaite(t) : lumi::kern::zupf::cembaloSaite(t);
        if (!s) continue;
        lumi::messung::umlauf::EntwurfOptionen o;
        o.rate = 96000.0;
        const auto e = lumi::messung::umlauf::entwirfJeTaste(s->werte, s->laenge, o);
        if (!e) { std::printf("%d OHNE\n", t); continue; }
        const auto& f = e->filter;
        std::printf("%d %d %.6f %.6f %d %.4f %.17g %d %.17g %zu", t, e->bewertung.haelt() ? 1 : 0, e->bewertung.centGroesster, e->bewertung.abklingenGroesster,
                    f.gliedOrdnung, e->aufwand.sekundenGesamt, f.gliedVerzug, f.verzugGanz, f.verlust.verstaerkung, f.verlust.abschnitte.size());
        for (const auto& a : f.verlust.abschnitte) std::printf(" %.17g %.17g %.17g %.17g", a.b1, a.b2, a.a1, a.a2);
        std::printf(" %zu", f.kette.size());
        for (const auto& q : f.kette) std::printf(" %.17g %.17g", q.radius, q.winkel);
        std::printf("\n");
        std::fflush(stdout);
    }
}
