// S331 (38-6): what sounds while a flute speaks — the same measurement for recordings and for tones of the model written as WAV.
//   ../../rohrblatt-rohr/proben/2026-12-30_S326_atem_bau.bat builds against the same libraries; here: 2027-01-01_S331_ansatz_bau.bat <out.exe>
//   <out.exe> <list.tsv> <threads>        list as of 2027-01-01_S327_ziele_liste.py
// Per tone (louder channel, pitch f0 of the held part), window of 4 periods, at least 6 ms, Hann, step 1 ms:
//   partials 1 to 8 by projection on sine and cosine at k f0; the rest of the window is what is not harmonic: mouth tones, noise, a mode that is out of tune.
// Line: source instrument dynamic key f0 | rise[ms] from 30 dB below the held level to 3 dB below it | t2 t3: H2 and H3 reach 10 dB below their own held level
//   so many ms after H1 | o2 o3: largest H2 and H3 against H1 while the tone is between 20 and 3 dB below its level, minus the same in the held part |
//   r20 r10 r3: share of the not harmonic part of the window at the frame where the tone passes 20, 10 and 3 dB below its level, dB | r: the same, held |
//   peak: largest not harmonic power before the 3 dB point against the held tone, dB | low high: the same peak below 0.75 f0 and above 4 kHz
#define main zieleMain
#include "../../rohrblatt-rohr/proben/2026-12-30_S325_ziele_messung.cpp"
#undef main

namespace
{
struct Frame
{
    double all = 0, harmonic = 0, part[8] = {}, low = 0, high = 0;
};

/// One pole high pass and low pass, twice: enough to tell "below the tone" and "above 4 kHz" from the rest.
std::vector<double> passed(const std::vector<double>& x, double rate, double hz, bool high)
{
    std::vector<double> y = x;
    const double c = std::exp(-2 * kPi * hz / rate);
    for (int round = 0; round < 4; ++round)
    {
        double s = 0;
        for (double& v : y)
        {
            s = c * s + (1 - c) * v;
            v = high ? v - s : s;
        }
    }
    return y;
}

std::string onset(const std::string& source, const std::string& inst, const std::string& dynamic, int key, const Ton& t)
{
    const auto p = leistung(t);
    const auto g = gehalten(p, t.rate);
    if (!g) return "";
    const double want = hzVon(key);
    const auto e = me::measureSustainedTone(lauterKanal(t), p, g->from, g->to, t.rate, 0.56 * want, &g->noiseFloor);
    if (!e.valid || std::abs(1200 * std::log2(e.f0 / want)) > 100) return "";
    const std::vector<double>& x = lauterKanal(t);
    const double f0 = e.f0;
    const auto n = static_cast<std::size_t>(std::lround(std::max(4.0 / f0, 0.006) * t.rate)), hop = static_cast<std::size_t>(t.rate / 1000);
    const std::vector<double> low = passed(x, t.rate, 0.5 * f0, false), high = passed(x, t.rate, 4000, true);
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i) w[i] = 0.5 - 0.5 * std::cos(2 * kPi * (static_cast<double>(i) + 0.5) / static_cast<double>(n));
    std::vector<std::vector<std::complex<double>>> wave(8, std::vector<std::complex<double>>(n));
    for (int k = 0; k < 8; ++k)
        for (std::size_t i = 0; i < n; ++i) wave[static_cast<std::size_t>(k)][i] = std::polar(1.0, -2 * kPi * (k + 1) * f0 * static_cast<double>(i) / t.rate);
    const double sumW = 0.5 * static_cast<double>(n), sumSquare = 0.375 * static_cast<double>(n);
    const auto frameAt = [&](std::size_t from) {
        Frame f;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double v = x[from + i] * w[i], a = low[from + i] * w[i], b = high[from + i] * w[i];
            f.all += v * v / sumSquare, f.low += a * a / sumSquare, f.high += b * b / sumSquare;
        }
        for (std::size_t k = 0; k < 8 && (static_cast<double>(k) + 1) * f0 < 0.45 * t.rate; ++k)
        {
            std::complex<double> s = 0;
            for (std::size_t i = 0; i < n; ++i) s += x[from + i] * w[i] * wave[k][i];
            f.part[k] = 2 * std::norm(s / sumW);
            f.harmonic += f.part[k];
        }
        return f;
    };
    // the held part: medians over at most 200 frames
    std::vector<double> all, rest, parts[8], lows, highs;
    const std::size_t heldStep = std::max<std::size_t>(hop, (g->to - g->from - n) / 200);
    for (std::size_t i = g->from; i + n < g->to; i += heldStep)
    {
        const Frame f = frameAt(i);
        all.push_back(f.all);
        rest.push_back(std::max(1e-30, f.all - f.harmonic));
        lows.push_back(f.low), highs.push_back(f.high);
        for (int k = 0; k < 8; ++k) parts[k].push_back(f.part[k]);
    }
    if (all.size() < 20) return "";
    const auto median = [](std::vector<double>& v) {
        std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2), v.end());
        return v[v.size() / 2];
    };
    const double level = db(median(all)), heldRest = db(median(rest)) - level, heldLow = db(median(lows)) - level, heldHigh = db(median(highs)) - level;
    double held[8];
    for (int k = 0; k < 8; ++k) held[k] = db(median(parts[k]));
    if (level - g->noiseFloor.db < 30) return "";
    // back from the held part to 30 dB below
    std::size_t at = g->from;
    while (at > hop && db(frameAt(at).all) > level - 30) at -= hop;
    if (at <= hop) return "";
    const std::size_t start = at;
    std::vector<Frame> f;
    std::size_t end = 0;
    for (std::size_t i = start; i + n < t.n() && f.size() < 1200; i += hop)
    {
        f.push_back(frameAt(i));
        if (end == 0 && db(f.back().all) > level - 3) end = f.size() - 1;
        if (end > 0 && f.size() > end + 150) break;
    }
    if (end == 0) return "";
    const auto reaches = [&](int k) {
        for (std::size_t i = 0; i < f.size(); ++i)
            if (db(f[i].part[k]) > held[k] - 10) return static_cast<double>(i);
        return std::nan("");
    };
    const auto shareAt = [&](double below) {
        for (const Frame& q : f)
            if (db(q.all) > level - below) return db(std::max(1e-30, q.all - q.harmonic)) - db(q.all);
        return std::nan("");
    };
    double over[3] = {0, -99, -99}, peak = -99, peakLow = -99, peakHigh = -99;
    for (std::size_t i = 0; i <= end; ++i)
    {
        peak = std::max(peak, db(std::max(1e-30, f[i].all - f[i].harmonic)) - level);
        peakLow = std::max(peakLow, db(f[i].low) - level);
        peakHigh = std::max(peakHigh, db(f[i].high) - level);
        if (db(f[i].all) > level - 20)
            for (int k = 1; k < 3; ++k) over[k] = std::max(over[k], db(f[i].part[k]) - db(f[i].part[0]) - held[k] + held[0]);
    }
    std::string z = source + "\t" + inst + "\t" + dynamic + "\t" + std::to_string(key) + "\t" + zahl(f0, 1);
    for (const double v : {static_cast<double>(end), reaches(1) - reaches(0), reaches(2) - reaches(0), over[1], over[2], shareAt(20), shareAt(10), shareAt(3), heldRest, peak, peakLow, peakHigh, heldLow, heldHigh}) z += "\t" + zahl(v, 1);
    return z + "\n";
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    std::vector<Eintrag> l;
    std::ifstream in(argv[1]);
    for (std::string z; std::getline(in, z);)
    {
        if (!z.empty() && z.back() == '\r') z.pop_back();
        std::vector<std::string> w;
        std::stringstream s(z);
        for (std::string q; std::getline(s, q, '\t');) w.push_back(q);
        if (w.size() == 8) l.push_back({w[0], w[1], w[2], w[3], w[4], w[5], std::stoi(w[6]), std::stoi(w[7])});
    }
    std::vector<std::string> out(l.size());
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < std::stoi(argv[2]); ++i)
        pool.emplace_back([&] {
            for (std::size_t k; (k = next++) < l.size();)
            {
                Ton t;
                std::string text;
                if (!lies(l[k].datei, t)) continue;
                std::vector<Stueck> st{{0, t.n(), l[k].von}};
                if (l[k].von != l[k].bis || l[k].quelle == "iowa") st = zerlege(t, l[k].von, l[k].bis, false, l[k].datei, text);
                for (const auto& s : st) out[k] += onset(l[k].quelle + (l[k].saite == "v" ? "_vib" : ""), l[k].inst, l[k].staerke, s.midi, schneide(t, s.a, s.b));
            }
        });
    for (auto& x : pool) x.join();
    std::puts("source\tinst\tdynamic\tkey\tf0\trise\tt2\tt3\to2\to3\tr20\tr10\tr3\theld\tpeak\tlow\thigh\theldlow\theldhigh");
    for (const auto& z : out) std::fputs(z.c_str(), stdout);
    return 0;
}
