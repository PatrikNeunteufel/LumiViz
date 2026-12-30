/**
 * S326 (37-7e): Schwankung und Geraeusch im gehaltenen Ton, Aufnahme und Kern `reedPipe` durch dieselbe Kette
 * (`measureSustainedTone`, Zerlegung und Fenster aus `2026-12-30_S325_ziele_messung.cpp`).
 *
 *   atem aufnahmen <liste.tsv> <threads>                 alle Toene der Liste (Liste: `2026-12-30_S325_ziele_liste.py`)
 *   atem modell <threads> <saaten> <satz> [<satz> ...]   Satz: <instrument>:<staerke 0|0.5|1>:<name>=<wert>[,<name>=<wert>...]
 *        name: vorgabe (Werte des Kerns) oder cent, strength, corner, eps, q, k; vier Tasten (Umgebung ATEM_TASTEN) ueber den Umfang, 3 s, nur ruhige nach
 *        der Datei in der Umgebung ATEM_RUHIG
 *   atem ruhig <threads>                                 jeder Ton ohne Zufall: Instrument, Staerke, Taste, ruhig 1/0
 * Zeile: wer, Instrument, Staerke, Taste, Tonhoehe daneben, Pegel ueber Boden, Cent 3 Baender, dB 3 Baender, Geraeusch je Oktave
 * 125 Hz ... 8 kHz gegen den ganzen Ton, ueber dem Boden je Oktave.
 */
#define main ziele_main
#include "2026-12-30_S325_ziele_messung.cpp"
#undef main

#include "../../../../tests/common/TestSupport/ReedPipeStart.hpp"

#include <map>
#include <memory>

namespace wood = lumi::core_models::woodwind;
namespace
{
std::string zeile(const std::string& wer, const std::string& inst, const std::string& st, int midi, const Ton& t)
{
    const auto p = leistung(t);
    auto g = gehalten(p, t.rate);
    // das Fenster mittelt ueber 0,3 s und reicht an hart geschnittenen Toenen (Iowa) sonst bis in die Stille
    const auto weg = static_cast<std::size_t>(0.2 * t.rate);
    if (!g || g->to < g->from + 2 * weg + static_cast<std::size_t>(0.5 * t.rate)) return "";
    g->from += weg, g->to -= weg;
    const double soll = hzVon(midi);
    const auto e = me::measureSustainedTone(lauterKanal(t), p, g->from, g->to, t.rate, 0.56 * soll, &g->noiseFloor);
    if (!e.valid) return "";
    const double cent = 1200.0 * std::log2(e.f0 / soll);
    if (std::abs(cent) > 100.0) return "";
    // Oktavspruenge einzelner Rahmen heraus wie in der Messung zu 37-1
    const auto th = me::pitch(std::span<const double>(lauterKanal(t)).subspan(g->from, g->to - g->from), t.rate, 0.6 * soll, 1.12 * soll);
    std::vector<double> c;
    for (const double h : th.hz) c.push_back(h > 0.0 && std::abs(1200.0 * std::log2(h / e.f0)) <= 100.0 ? 1200.0 * std::log2(h / e.f0) : 0.0);
    const auto cb = me::effectivePerBand(c, th.stepS, {0.0, 2.0, 8.0, 20.0, 100.0});
    std::string z = wer + "\t" + inst + "\t" + st + "\t" + std::to_string(midi) + "\t" + zahl(cent, 1) + "\t" + zahl(e.toneAboveFloorDb, 1);
    for (std::size_t i = 0; i < 3; ++i) z += "\t" + zahl(cb[i], 3);
    for (std::size_t i = 0; i < 3; ++i) z += "\t" + zahl(e.dbBand[i], 3);
    for (const double x : e.octaves.againstToneDb) z += "\t" + zahl(x, 1);
    for (const double x : e.octavesAboveFloorDb) z += "\t" + zahl(x, 1);
    return z + "\n";
}

template <typename F> void verteile(std::size_t n, unsigned threads, F f)
{
    std::atomic<std::size_t> naechste{0};
    std::vector<std::thread> th;
    for (unsigned i = 0; i < threads; ++i)
        th.emplace_back([&] {
            for (std::size_t k; (k = naechste++) < n;) f(k);
        });
    for (auto& x : th) x.join();
}

int aufnahmen(const char* liste, unsigned threads)
{
    std::vector<Eintrag> l;
    std::ifstream f(liste);
    for (std::string z; std::getline(f, z);)
    {
        if (!z.empty() && z.back() == '\r') z.pop_back();
        std::vector<std::string> w;
        std::stringstream s(z);
        for (std::string q; std::getline(s, q, '\t');) w.push_back(q);
        if (w.size() == 8) l.push_back({w[0], w[1], w[2], w[3], w[4], w[5], std::stoi(w[6]), std::stoi(w[7])});
    }
    std::vector<std::string> aus(l.size());
    verteile(l.size(), threads, [&](std::size_t i) {
        Ton t;
        std::string mel;
        if (!lies(l[i].datei, t)) return;
        std::vector<Stueck> st{{0, t.n(), l[i].von}};
        if (l[i].von != l[i].bis || l[i].quelle == "iowa") st = zerlege(t, l[i].von, l[i].bis, false, l[i].datei, mel);
        const bool vib = l[i].datei.find(".vib") != std::string::npos || l[i].datei.find("/Vibrato") != std::string::npos;
        for (const auto& s : st) aus[i] += zeile(l[i].quelle + (vib ? "_vib" : ""), l[i].inst, l[i].staerke + "|" + l[i].saite, s.midi, schneide(t, s.a, s.b));
    });
    for (const auto& z : aus) std::fputs(z.c_str(), stdout);
    return 0;
}

int modell(unsigned threads, unsigned saaten, int n, char** v)
{
    struct Satz
    {
        std::string name, inst;
        double staerke = 0.5;
        wood::ReedPipePerformance p;
    };
    std::vector<Satz> saetze;
    const std::size_t jeSatz = std::getenv("ATEM_TASTEN") ? std::stoul(std::getenv("ATEM_TASTEN")) : 4;
    std::map<std::string, std::vector<int>> ruhig;
    std::ifstream f(std::getenv("ATEM_RUHIG"));
    for (std::string inst, st; f >> inst >> st;)
    {
        int taste = 0, gut = 0;
        f >> taste >> gut;
        if (gut) ruhig[inst + st].push_back(taste);
    }
    std::map<std::string, std::unique_ptr<wood::PipeSet>> rohre;
    std::map<std::string, std::vector<int>> tasten;
    for (int i = 0; i < n; ++i)
    {
        Satz s;
        s.name = v[i];
        const auto a = s.name.find(':'), b = s.name.find(':', a + 1);
        s.inst = s.name.substr(0, a);
        s.staerke = std::stod(s.name.substr(a + 1, b - a - 1));
        s.p = reedstart::performance(s.inst);
        if (s.name.find("vorgabe") == std::string::npos) s.p.pitchSpreadCent = s.p.strengthSpread = s.p.jetNoise = {};
        std::stringstream w(s.name.substr(b + 1));
        for (std::string q; std::getline(w, q, ',');)
        {
            const std::string was = q.substr(0, q.find('='));
            const double x = q.find('=') == std::string::npos ? 0.0 : std::stod(q.substr(q.find('=') + 1));
            const wood::PerStrength alle{x, x, x};
            if (was == "vorgabe") continue;  // die Werte des Kerns
            if (was == "cent") s.p.pitchSpreadCent = alle;
            else if (was == "strength") s.p.strengthSpread = alle;
            else if (was == "corner") s.p.spreadCornerHz = alle;
            else if (was == "eps") s.p.jetNoise = alle;
            else if (was == "q") s.p.jetNoiseQ = x;
            else if (was == "k") s.p.jetNoisePerU = x;
            else return std::fprintf(stderr, "unbekannt: %s\n", was.c_str()), 2;
        }
        auto& r = rohre[s.inst];
        if (!r)
        {
            r = std::make_unique<wood::PipeSet>(s.p.instrument, lumi::core_models::airAt(s.p.airC));
        }
        auto& t = tasten[s.inst + zahl(s.staerke, 1)];
        if (t.empty())
        {
            const auto& r1 = ruhig[s.inst + zahl(s.staerke, 1)];
            for (std::size_t k = 0; k < jeSatz; ++k) t.push_back(r1.at((2 * k + 1) * r1.size() / (2 * jeSatz)));
            r->prepare(t);
        }
        saetze.push_back(std::move(s));
    }
    std::vector<std::string> aus(saetze.size() * jeSatz * saaten);
    verteile(aus.size(), threads, [&](std::size_t i) {
        const Satz& s = saetze[i / (jeSatz * saaten)];
        const int taste = tasten[s.inst + zahl(s.staerke, 1)][i / saaten % jeSatz];
        wood::ReedPipeStroke a;
        a.note = taste, a.hz = hzVon(taste), a.holdS = 3.0, a.strength.value = s.staerke, a.seed = 1 + 7919 * static_cast<std::uint32_t>(i % saaten) + 104729 * static_cast<std::uint32_t>(taste);
        std::vector<float> y;
        wood::computeReedPipe(s.p, *rohre.at(s.inst), a, 48000 * 3, y);
        Ton t;
        t.rate = 48000;
        t.l.assign(y.begin(), y.end());
        t.r = t.l;
        aus[i] = zeile(s.name, s.inst, zahl(s.staerke, 1), taste, t);
        if (aus[i].empty()) aus[i] = s.name + "\t" + s.inst + "\t" + zahl(s.staerke, 1) + "\t" + std::to_string(taste) + "\tdaneben\n";
    });
    for (const auto& z : aus) std::fputs(z.c_str(), stdout);
    return 0;
}

int ruhige(unsigned threads)
{
    struct Aufgabe
    {
        const wood::ReedPipePerformance* p;
        const wood::PipeSet* rohre;
        std::string inst;
        int taste;
        double staerke;
    };
    std::vector<std::unique_ptr<wood::ReedPipePerformance>> ps;
    std::vector<std::unique_ptr<wood::PipeSet>> rs;
    std::vector<Aufgabe> l;
    for (const char* inst : {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"})
    {
        ps.push_back(std::make_unique<wood::ReedPipePerformance>(reedstart::performance(inst)));
        rs.push_back(std::make_unique<wood::PipeSet>(ps.back()->instrument, lumi::core_models::airAt(ps.back()->airC)));
        std::vector<int> t;
        for (const auto& g : ps.back()->instrument.fingerings) t.push_back(g.key);
        rs.back()->prepare(t);
        for (const double s : {0.0, 0.5, 1.0})
            for (const int k : t) l.push_back({ps.back().get(), rs.back().get(), inst, k, s});
    }
    std::vector<std::string> aus(l.size());
    verteile(l.size(), threads, [&](std::size_t i) {
        wood::ReedPipeStroke a;
        a.note = l[i].taste, a.hz = hzVon(a.note), a.holdS = 1.8, a.strength.value = l[i].staerke;
        std::vector<float> y;
        wood::computeReedPipe(*l[i].p, *l[i].rohre, a, 86400, y);
        Ton t;
        t.rate = 48000, t.l.assign(y.begin(), y.end()), t.r = t.l;
        const auto g = zeile("", "", "", a.note, t);
        double cent = 9, dB = 9, laut = 0;
        if (!g.empty())
        {
            std::vector<double> w;
            std::stringstream s(g.substr(g.find(std::to_string(a.note) + "\t")));
            for (std::string q; std::getline(s, q, '\t');) w.push_back(std::strtod(q.c_str(), nullptr));
            cent = w[3] + w[4] + w[5], dB = w[6] + w[7] + w[8], laut = *std::max_element(w.begin() + 10, w.begin() + 16);
        }
        aus[i] = l[i].inst + "\t" + zahl(l[i].staerke, 1) + "\t" + std::to_string(a.note) + "\t" + (cent < 0.5 && dB < (l[i].staerke > 0.0 ? 0.1 : 0.5) && laut < -65.0 ? "1" : "0") + "\n";
    });
    for (const auto& z : aus) std::fputs(z.c_str(), stdout);
    return 0;
}
}  // namespace

int main(int n, char** v)
{
    const std::string was = n > 1 ? v[1] : "";
    if (was == "aufnahmen" && n == 4) return aufnahmen(v[2], static_cast<unsigned>(std::stoi(v[3])));
    if (was == "modell" && n > 4) return modell(static_cast<unsigned>(std::stoi(v[2])), static_cast<unsigned>(std::stoi(v[3])), n - 4, v + 4);
    if (was == "ruhig" && n == 3) return ruhige(static_cast<unsigned>(std::stoi(v[2])));
    return std::fprintf(stderr, "atem aufnahmen <liste.tsv> <threads> | atem modell <threads> <saaten> <satz> ...\n"), 2;
}
