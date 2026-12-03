// RK1 (S232): Pruefstand der Modenschleife aus zupf/Schleife.cpp (Zustand::weiter, ohne Saiten): je Takt die Moden einen
// Schritt, Projektion auf D Richtungen, Kraft (hier eine feste lineare Rueckkopplung), Rueckweg auf die Moden.
// Fassung 0 wie heute (vier Durchgaenge), Fassung 1 zusammengelegt (Rekursion+Projektion, Rueckweg+Aufdatieren).
// Prueft, dass beide Bit fuer Bit gleich rechnen, und misst je Fassung.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

struct Zustand
{
    std::size_t N, D;
    std::vector<double> polR, polI, b0R, b0I, b1R, b1I, zR, zI, ef, e, uf, kraft;
    Zustand(std::size_t n, std::size_t d) : N(n), D(d)
    {
        for (auto* v : {&polR, &polI, &b0R, &b0I, &b1R, &b1I, &zR, &zI, &ef}) v->assign(N, 0.0);
        e.assign(N * D, 0.0);
        uf.assign(D, 0.0);
        kraft.assign(D, 0.0);
        unsigned s = 12345;
        auto r = [&] { s = s * 1103515245u + 12345u; return ((s >> 8) & 0xffff) / 65536.0 - 0.5; };
        for (std::size_t i = 0; i < N; ++i)
        {
            const double w = 2 * 3.141592653589793 * (50.0 + 4950.0 * i / N) / 96000.0, a = std::exp(-0.001 * w);
            polR[i] = a * std::cos(w), polI[i] = a * std::sin(w);
            b0R[i] = 1e-4 * r(), b0I[i] = 1e-4 * r(), b1R[i] = 1e-4 * r(), b1I[i] = 1e-4 * r();
        }
        for (auto& x : e) x = r();
    }
};

static double quelle(long long t) { return t < 200 ? std::sin(0.05 * t) : 0.0; }

static void takt0(Zustand& z, long long t)
{
    const std::size_t N = z.N, D = z.D;
    for (std::size_t n = 0; n < N; ++n)
    {
        const double r = z.zR[n] * z.polR[n] - z.zI[n] * z.polI[n] + z.b1R[n] * z.ef[n];
        z.zI[n] = z.zR[n] * z.polI[n] + z.zI[n] * z.polR[n] + z.b1I[n] * z.ef[n];
        z.zR[n] = r;
    }
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* ed = z.e.data() + d * N;
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0;
        std::size_t n = 0;
        for (; n + 4 <= N; n += 4) s0 += ed[n] * z.zR[n], s1 += ed[n + 1] * z.zR[n + 1], s2 += ed[n + 2] * z.zR[n + 2], s3 += ed[n + 3] * z.zR[n + 3];
        for (; n < N; ++n) s0 += ed[n] * z.zR[n];
        z.uf[d] = (s0 + s1) + (s2 + s3);
    }
    for (std::size_t d = 0; d < D; ++d) z.kraft[d] = quelle(t) - 0.3 * z.uf[d];
    std::fill(z.ef.begin(), z.ef.end(), 0.0);
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* ed = z.e.data() + d * N;
        const double fd = z.kraft[d];
        for (std::size_t n = 0; n < N; ++n) z.ef[n] += ed[n] * fd;
    }
    for (std::size_t n = 0; n < N; ++n) z.zR[n] += z.b0R[n] * z.ef[n], z.zI[n] += z.b0I[n] * z.ef[n];
}

// zusammengelegt: Rekursion und Projektion in einem Durchgang (die Summen in denselben vier Bahnen), Rueckweg und
// Aufdatieren in einem (ef[n] in derselben Reihenfolge der Richtungen)
static void takt1(Zustand& z, long long t)
{
    const std::size_t N = z.N, D = z.D;
    double s[64][4] = {};
    std::size_t n = 0;
    for (; n + 4 <= N; n += 4)
        for (std::size_t j = 0; j < 4; ++j)
        {
            const std::size_t m = n + j;
            const double r = z.zR[m] * z.polR[m] - z.zI[m] * z.polI[m] + z.b1R[m] * z.ef[m];
            z.zI[m] = z.zR[m] * z.polI[m] + z.zI[m] * z.polR[m] + z.b1I[m] * z.ef[m];
            z.zR[m] = r;
            for (std::size_t d = 0; d < D; ++d) s[d][j] += z.e[d * N + m] * r;
        }
    for (; n < N; ++n)
    {
        const double r = z.zR[n] * z.polR[n] - z.zI[n] * z.polI[n] + z.b1R[n] * z.ef[n];
        z.zI[n] = z.zR[n] * z.polI[n] + z.zI[n] * z.polR[n] + z.b1I[n] * z.ef[n];
        z.zR[n] = r;
        for (std::size_t d = 0; d < D; ++d) s[d][0] += z.e[d * N + n] * r;
    }
    for (std::size_t d = 0; d < D; ++d) z.uf[d] = (s[d][0] + s[d][1]) + (s[d][2] + s[d][3]);
    for (std::size_t d = 0; d < D; ++d) z.kraft[d] = quelle(t) - 0.3 * z.uf[d];
    for (std::size_t m = 0; m < N; ++m)
    {
        double f = 0.0;
        for (std::size_t d = 0; d < D; ++d) f += z.e[d * N + m] * z.kraft[d];
        z.ef[m] = f;
        z.zR[m] += z.b0R[m] * f, z.zI[m] += z.b0I[m] * f;
    }
}

// wie takt0, Reihenfolge jeder Rechnung gleich: lokale Zeiger mit __restrict, die vier Bahnen der Projektion als Lanes
static void takt2(Zustand& z, long long t)
{
    const std::size_t N = z.N, D = z.D;
    double* __restrict zR = z.zR.data();
    double* __restrict zI = z.zI.data();
    double* __restrict ef = z.ef.data();
    const double* __restrict pR = z.polR.data();
    const double* __restrict pI = z.polI.data();
    const double* __restrict b0R = z.b0R.data();
    const double* __restrict b0I = z.b0I.data();
    const double* __restrict b1R = z.b1R.data();
    const double* __restrict b1I = z.b1I.data();
    for (std::size_t n = 0; n < N; ++n)
    {
        const double r = zR[n] * pR[n] - zI[n] * pI[n] + b1R[n] * ef[n];
        zI[n] = zR[n] * pI[n] + zI[n] * pR[n] + b1I[n] * ef[n];
        zR[n] = r;
    }
    const std::size_t N4 = N & ~std::size_t{3};
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* __restrict ed = z.e.data() + d * N;
        double s[4] = {0, 0, 0, 0};
        for (std::size_t n = 0; n < N4; n += 4)
            for (std::size_t j = 0; j < 4; ++j) s[j] += ed[n + j] * zR[n + j];
        for (std::size_t n = N4; n < N; ++n) s[0] += ed[n] * zR[n];
        z.uf[d] = (s[0] + s[1]) + (s[2] + s[3]);
    }
    for (std::size_t d = 0; d < D; ++d) z.kraft[d] = quelle(t) - 0.3 * z.uf[d];
    for (std::size_t n = 0; n < N; ++n) ef[n] = 0.0;
    for (std::size_t d = 0; d < D; ++d)
    {
        const double* __restrict ed = z.e.data() + d * N;
        const double fd = z.kraft[d];
        for (std::size_t n = 0; n < N; ++n) ef[n] += ed[n] * fd;
    }
    for (std::size_t n = 0; n < N; ++n) zR[n] += b0R[n] * ef[n], zI[n] += b0I[n] * ef[n];
}

int main(int argc, char** argv)
{
    const std::size_t N = argc > 1 ? std::atoi(argv[1]) : 389, D = argc > 2 ? std::atoi(argv[2]) : 2;
    const long long T = 96000LL * 375 / 100;
    double zeit[3], pruef[3];
    for (int f = 0; f < 3; ++f)
    {
        double best = 1e9, sum = 0.0;
        for (int mal = 0; mal < 5; ++mal)
        {
            Zustand z(N, D);
            const auto a = std::chrono::steady_clock::now();
            sum = 0.0;
            for (long long t = 0; t < T; ++t)
            {
                f == 0 ? takt0(z, t) : f == 1 ? takt1(z, t) : takt2(z, t);
                sum += z.kraft[0];
            }
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
        }
        zeit[f] = best, pruef[f] = sum;
    }
    std::printf("N %zu D %zu: heute %.3f s (%.1f %%), zusammengelegt %.3f s (%.1f %%), restrict %.3f s (%.1f %%), gleich %s / %s\n", N, D, zeit[0],
                100 * zeit[0] / 3.75, zeit[1], 100 * zeit[1] / 3.75, zeit[2], 100 * zeit[2] / 3.75,
                std::memcmp(&pruef[0], &pruef[1], sizeof(double)) == 0 ? "ja" : "NEIN", std::memcmp(&pruef[0], &pruef[2], sizeof(double)) == 0 ? "ja" : "NEIN");
}
