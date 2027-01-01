// S329 (38-4, FL20 a): why the timbre of the flute misses — the loop of jet, mouth and bore taken apart at the partials of a sounding tone.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S329_klangfarbe_ursache.cpp <out.exe>
//   <out.exe> loop <list> [key ...]      per tone of a list (as for `tones` of the path of strength): the partials of the flow as they are, and as the
//                                        source alone would give them if only the fundamental reached the jet; gain of the loop at every partial
//   <out.exe> impedance <lip mm> <key ...>   |Z| at the mouth per fingering, 150 to 6000 Hz, to compare with a measurement
//   <out.exe> mic                        a microphone in five directions against the mean over all directions, per register and partial
//   <out.exe> wave <list> <folder> <row ...>   the flow of tones as WAV and a list for the program that measures the recordings (ziele_messung)
//   every other call goes on to the probe of the path of strength (tones, tune, polish, reach, table, recorder)
// The jet of FL21 a in every call: drive=1 inside=0.145 (the factor of Price on the displacement of the jet instead of on the saturated source).
// Linear part: u = i w q / Z, Z = bore as the filter of the time step sees it + mass of the lips parallel to their radiation; q = K tanh((eta - y0)/b),
// eta = J(w) v. Gain of the loop for a small wave at w: L = i w K/b sech^2(y0/b) J / (Z A).
#define PATH_MAIN pathMain
#include "2027-01-01_S328_weg_der_staerke.cpp"
#undef PATH_MAIN

namespace
{
Complex totalOf(const Key& k, const Mouth& m, double hz, int rate)
{
    const Complex r = firResponse(k.filter.reflection, hz, rate), i(0.0, 2 * rate * std::tan(kPi * hz / rate) * m.mass);
    return k.filter.zc * (1.0 + r) / (1.0 - r) + i * m.resistance / (i + m.resistance);
}

/// Complex amplitude of x at hz over the last n samples (Hann).
Complex at(const std::vector<double>& x, std::size_t n, double hz, int rate)
{
    Complex s = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / static_cast<double>(n));
        s += x[x.size() - n + i] * w * std::polar(1.0, -2 * kPi * hz * static_cast<double>(i) / rate);
    }
    return s * 4.0 / static_cast<double>(n);
}

void loop(const std::string& file, const std::vector<int>& only)
{
    std::vector<Tone> tones;
    std::vector<int> strength;
    std::ifstream in(file);
    int count = 0;
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream s(l);
        std::string name;
        Tone t;
        if (s >> name >> t.key >> t.pressure >> t.widthMm >> t.length >> t.aim >> t.lipMm >> t.ratio)
        {
            t.more(s);
            t.alto = name == "alto";
            if (only.empty() || std::find(only.begin(), only.end(), t.key) != only.end())
            {
                tones.push_back(t);
                strength.push_back(count % 5);
            }
            ++count;
        }
    }
    constexpr int kN = 6;
    struct Out { double hz, etaB, aim, is[kN], open[kN], gain[kN], phase[kN], eta[kN]; };
    std::vector<Out> out(tones.size());
    parallel(tones.size(), [&](std::size_t i) {
        const Tone& t = tones[i];
        const Key k = prepare(t.alto, t.key);
        const Setup s = setting(t);
        const Mouth m = mouthOf(s);
        const JetValues j = jetValues(s, t.pressure);
        const std::vector<double> x = play(s, k.filter, {t.pressure}, 1.0);
        const Sound q = listen(x, x.size(), s.rate);
        const std::size_t n = 32768;
        Out& o = out[i];
        o.hz = q.hz;
        o.aim = s.y0 / j.b;
        Complex u[kN], eta[kN];
        for (int h = 0; h < kN; ++h)
        {
            u[h] = at(x, n, (h + 1) * q.hz, s.rate);
            eta[h] = s.inside * jetFilter(s, t.pressure, (h + 1) * q.hz) * u[h] / m.area;
        }
        o.etaB = std::abs(eta[0]) / j.b;
        // the source with the fundamental alone at the jet, over one period
        constexpr int kSteps = 4096;
        Complex source[kN] = {};
        for (int p = 0; p < kSteps; ++p)
        {
            const double phi = 2 * kPi * p / kSteps, v = j.k * std::tanh(((eta[0] * std::polar(1.0, phi)).real() - s.y0) / j.b);
            for (int h = 0; h < kN; ++h) source[h] += v * std::polar(1.0, -(h + 1) * phi) * 2.0 / static_cast<double>(kSteps);
        }
        Complex first = 0;
        for (int h = 0; h < kN; ++h)
        {
            const double hz = (h + 1) * q.hz, w = 2 * kPi * hz;
            const Complex z = totalOf(k, m, hz, s.rate), alone = Complex(0, w) * source[h] / z;
            if (h == 0) first = alone;
            const Complex l = s.inside * Complex(0, w) * j.k / j.b / std::pow(std::cosh(s.y0 / j.b), 2) * jetFilter(s, t.pressure, hz) / (z * m.area);
            o.is[h] = 20 * std::log10(std::abs(u[h] / u[0]) + 1e-12);
            o.open[h] = 20 * std::log10(std::abs(alone / first) + 1e-12);
            o.gain[h] = std::abs(l);
            o.phase[h] = std::arg(l) * 180 / kPi;
            o.eta[h] = std::abs(eta[h] / eta[0]);
        }
    });
    std::printf("flow in the mouth, partials against the first in dB: as it sounds | with the fundamental alone at the jet || small gain of the loop |L| and phase || eta_n/eta_1\n");
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const Out& o = out[i];
        std::printf("%d s%d %6.1f Hz eta/b %.2f aim %.2f |", tones[i].key, strength[i], o.hz, o.etaB, o.aim);
        for (int h = 1; h < kN; ++h) std::printf(" %4.0f", o.is[h]);
        std::printf(" |");
        for (int h = 1; h < kN; ++h) std::printf(" %4.0f", o.open[h]);
        std::printf(" ||");
        for (int h = 0; h < kN; ++h) std::printf(" %.2f@%+4.0f", o.gain[h], o.phase[h]);
        std::printf(" ||");
        for (int h = 1; h < kN; ++h) std::printf(" %.2f", o.eta[h]);
        std::printf("\n");
    }
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc > 2 && std::string(argv[1]) == "loop")
    {
        kAir = airAt(26.85);
        std::vector<int> only;
        for (int i = 3; i < argc; ++i) only.push_back(std::stoi(argv[i]));
        loop(argv[2], only);
        return 0;
    }
    if (argc > 4 && std::string(argv[1]) == "wave")  // <list> <folder> <row ...>: the flow of a tone as a WAV (float, mono) and its partials as `sound` takes them, without the radiation
    {
        kAir = airAt(26.85);
        std::ifstream in(argv[2]);
        std::vector<std::string> lines;
        for (std::string l; std::getline(in, l);) lines.push_back(l);
        std::ofstream list(std::string(argv[3]) + "/list.tsv", std::ios::binary);
        for (int a = 4; a < argc; ++a)
        {
            std::istringstream s(lines[static_cast<std::size_t>(std::stoi(argv[a]))]);
            std::string name;
            Tone t;
            s >> name >> t.key >> t.pressure >> t.widthMm >> t.length >> t.aim >> t.lipMm >> t.ratio;
            t.more(s);
            const Key k = prepare(false, t.key);
            const Setup set = setting(t);
            const std::vector<double> x = play(set, k.filter, {t.pressure}, 2.0);
            const Sound q = listen(x, x.size(), set.rate);
            const std::size_t n = 16384;
            std::vector<double> w(n);
            for (std::size_t i = 0; i < n; ++i) w[i] = x[x.size() - n + i] * (0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / static_cast<double>(n)));
            std::vector<Complex> f(n / 2 + 1);
            fft().forward(w, f);
            const double bin = static_cast<double>(set.rate) / static_cast<double>(n);
            double e[30] = {}, all = 0;
            for (int i = 1; i <= 30 && i * q.hz < 15000; ++i)
            {
                const auto c = static_cast<std::size_t>(i * q.hz / bin + 0.5);
                for (std::size_t j = c - 3; j <= c + 3; ++j) e[i - 1] += std::norm(f[j]);
                all += e[i - 1];
            }
            std::printf("row %s key %d %.2f Hz:", argv[a], t.key, q.hz);
            for (int i = 0; i < 10; ++i) std::printf(" %.1f", 10 * std::log10(e[i] / all + 1e-12));
            std::printf("\n");
            double top = 0;
            for (const double v : x) top = std::max(top, std::abs(v));
            const std::size_t lead = static_cast<std::size_t>(0.4 * set.rate);
            std::vector<float> y(lead + x.size() + lead, 0.0f);
            std::uint64_t z = 0x9E3779B97F4A7C15ull;
            for (std::size_t i = 0; i < y.size(); ++i)  // a floor of noise 80 dB below the tone, as a recording has one
            {
                z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
                y[i] = static_cast<float>(1e-4 * (static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0 - 0.5));
            }
            for (std::size_t i = 0; i < x.size(); ++i) y[lead + i] += static_cast<float>(0.5 * x[i] / top);
            const std::string file = std::string(argv[3]) + "/tone_" + argv[a] + ".wav";
            std::ofstream o(file, std::ios::binary);
            const auto u32 = [&](std::uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); };
            const auto u16 = [&](std::uint16_t v) { o.write(reinterpret_cast<const char*>(&v), 2); };
            const std::uint32_t bytes = static_cast<std::uint32_t>(y.size() * 4);
            o.write("RIFF", 4); u32(36 + bytes); o.write("WAVEfmt ", 8); u32(16); u16(3); u16(1); u32(static_cast<std::uint32_t>(set.rate)); u32(static_cast<std::uint32_t>(set.rate) * 4); u16(4); u16(32);
            o.write("data", 4); u32(bytes);
            o.write(reinterpret_cast<const char*>(y.data()), bytes);
            list << "modell\tflute\tarco\tmf\t-\t" << file << "\t" << t.key << "\t" << t.key << "\n";
        }
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "mic")  // a microphone in one direction against the mean over all directions, per partial
    {
        kAir = airAt(26.85);
        const woodwind::Flute fl = woodwind::flute();
        constexpr double kAngle[] = {90, 60, 120, 30, 150};  // from the axis of the tube, foot = 0
        std::printf("partial against the mean over all directions in dB, far field; per register the median and the quartiles over the keys, then H2-H1 and H3-H1\n");
        for (int reg = 1; reg <= 3; ++reg)
            for (const double angle : kAngle)
            {
                std::vector<double> d[6], h2, h3;
                for (int key = 60; key <= 96; ++key)
                {
                    if (1 + (key >= 74) + (key >= 86) != reg) continue;
                    woodwind::Mouth m = fl.mouth;
                    m.lipLengthM = 7e-3;
                    const Bore b = woodwind::fingeredBore(fl, *woodwind::fingeringFor(fl, key));
                    double v[6];
                    for (int n = 1; n <= 6; ++n)
                    {
                        const double hz = n * keyHz(key), wave = 2 * kPi * hz / kAir.speedOfSound;
                        const TubeResponse r = woodwind::mouthResponse(m, b, hz, kAir);
                        double mean = 0;
                        Complex p = 0;
                        for (const OpeningFlow& a : r.flows)
                        {
                            p += a.flow * std::polar(1.0, wave * a.placeM * std::cos(angle * kPi / 180));
                            for (const OpeningFlow& c : r.flows)
                            {
                                const double x = wave * std::abs(a.placeM - c.placeM);
                                mean += (a.flow * std::conj(c.flow)).real() * (x < 1e-6 ? 1.0 : std::sin(x) / x);
                            }
                        }
                        v[n - 1] = 10 * std::log10(std::norm(p) / mean);
                        d[n - 1].push_back(v[n - 1]);
                    }
                    h2.push_back(v[1] - v[0]);
                    h3.push_back(v[2] - v[0]);
                }
                const auto q = [](std::vector<double> x, double share) { std::sort(x.begin(), x.end()); return x[static_cast<std::size_t>(share * (x.size() - 1) + 0.5)]; };
                std::printf("register %d, %3.0f deg:", reg, angle);
                for (const auto& x : d) std::printf(" %+5.1f", q(x, 0.5));
                std::printf("   H2-H1 %+5.1f (%+.0f..%+.0f)   H3-H1 %+5.1f (%+.0f..%+.0f)\n", q(h2, 0.5), q(h2, 0.25), q(h2, 0.75), q(h3, 0.5), q(h3, 0.25), q(h3, 0.75));
            }
        return 0;
    }
    if (argc > 3 && std::string(argv[1]) == "impedance")  // <lip mm> <key ...>: |Z| at the mouth, 150 to 6000 Hz in steps of 2 Hz
    {
        kAir = airAt(25.0);  // as the measurement of UNSW
        const woodwind::Flute fl = woodwind::flute();
        for (int i = 3; i < argc; ++i)
        {
            const int key = std::stoi(argv[i]);
            woodwind::Mouth m = fl.mouth;
            m.lipLengthM = std::stod(argv[2]) * 1e-3;
            const Bore b = woodwind::fingeredBore(fl, *woodwind::fingeringFor(fl, key));
            for (double hz = 150; hz <= 6000; hz += 2) std::printf("%d %.0f %.5g\n", key, hz, std::abs(woodwind::mouthResponse(m, b, hz, kAir).impedance));
        }
        return 0;
    }
    return pathMain(argc, argv);
}
