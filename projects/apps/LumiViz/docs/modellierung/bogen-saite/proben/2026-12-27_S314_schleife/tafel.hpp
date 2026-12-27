#pragma once
#include "InstrumentModels/common/RoundTrip.hpp"

#include <fstream>
#include <string>
#include <vector>

namespace rt = lumi::core_models::roundtrip;

struct Saite
{
    std::string name;
    int key = 0;
    rt::StringValues s;
    rt::StringTable t;
};

inline std::vector<Saite> liesTafel(const char* pfad)
{
    std::ifstream in(pfad);
    std::vector<Saite> r;
    Saite x;
    int nB = 0, nV = 0;
    while (in >> x.name >> x.key >> x.t.scaleLength >> x.s.tension >> x.s.mass >> x.s.bendingStiffness >> x.s.lossInner >> x.s.lossBending >>
           x.s.lossAir >> x.t.frets >> x.t.degree >> nB >> nV)
    {
        const auto reihe = [&] {
            std::vector<double> v(static_cast<std::size_t>(x.t.degree) + 1);
            for (double& y : v) in >> y;
            return v;
        };
        x.t.radiusSeries.clear(), x.t.angleSeries.clear(), x.t.loss.clear();
        for (int i = 0; i < nB; ++i)
        {
            x.t.radiusSeries.push_back(reihe());
            x.t.angleSeries.push_back(reihe());
        }
        x.t.lossLevel = reihe();
        for (int i = 0; i < nV; ++i)
        {
            rt::StringTable::LossSeries l;
            l.numeratorP = reihe(), l.numeratorQ = reihe(), l.denominatorP = reihe(), l.denominatorQ = reihe();
            x.t.loss.push_back(l);
        }
        r.push_back(x);
    }
    return r;
}
