// 37-8b: the short way of `Fft` against pocketfft's own calls, bit for bit
#include "../../../../externals/pocketfft/pocketfft_hdronly.h"
#include "InstrumentCore/Fft.hpp"
#include <cstdio>
#include <cstring>
#include <random>
int main()
{
    std::mt19937 g(1);
    std::normal_distribution<double> r;
    int other = 0, lengths = 0;
    for (std::size_t n = 1; n <= 4097; n = n < 70 ? n + 1 : n * 5 / 4)
        for (const std::size_t m : {n, n % 2 == 0 ? n : n + 1})
        {
            std::vector<double> x(m), y(m), z(m);
            for (double& v : x) v = r(g);
            std::vector<std::complex<double>> a(m / 2 + 1), b(m / 2 + 1);
            const pocketfft::stride_t d{8}, c{16};
            lumi::core_models::fft().forward(x, a);
            pocketfft::r2c<double>({m}, d, c, 0, pocketfft::FORWARD, x.data(), b.data(), 1.0, 1);
            other += std::memcmp(a.data(), b.data(), a.size() * 16) != 0;
            lumi::core_models::fft().backward(a, y);
            pocketfft::c2r<double>({m}, c, d, 0, pocketfft::BACKWARD, a.data(), z.data(), 1.0 / static_cast<double>(m), 1);
            other += std::memcmp(y.data(), z.data(), m * 8) != 0;
            ++lengths;
        }
    for (std::size_t m = 64; m <= 4096; m *= 2)
    {
        std::vector<double> x(m);
        for (double& v : x) v = r(g);
        std::vector<std::complex<double>> a(m / 2 + 1), b(m / 2 + 1);
        lumi::core_models::fft().forward(x, a);
        pocketfft::r2c<double>({m}, pocketfft::stride_t{8}, pocketfft::stride_t{16}, 0, pocketfft::FORWARD, x.data(), b.data(), 1.0, 1);
        other += std::memcmp(a.data(), b.data(), a.size() * 16) != 0, ++lengths;
    }
    std::printf("%d lengths, %d different\n", lengths, other);
}
