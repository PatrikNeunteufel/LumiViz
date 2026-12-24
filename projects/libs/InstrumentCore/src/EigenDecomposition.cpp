/**
 * @file Eigenzerlegung.cpp
 * @brief InstrumentCore: Eigenwerte und Eigenvektoren kleiner komplexer Matrizen (Stufe 31d-7, P6 a), dazu die
 *        Erkennung entarteter Eigenwerte (IC Lehre L11)
 *
 * Uebernommen aus IC `rechnung/gemeinsam/Eigenzerlegung.cpp` (`bb7e6d6`), dort portiert aus LumiViz
 * `src/loop/Eigenzerlegung.cpp` (S153); nur Namensraum und Include geaendert (Instrumente_IC_Konzept.md IK2-2 a, KN2 a;
 * Uebernahme-Journal). Die Rechnung ist wortgleich zur LumiViz-Fassung; neu sind nur `kleinsterAbstand` und
 * `entartet` (gemeldet, nicht behandelt: der Aufrufer vermeidet Entartung durch Grenzen, L11).
 */
#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lumi::core_models
{

namespace
{

using Complex = std::complex<double>;

constexpr double kEps = std::numeric_limits<double>::epsilon();
/// So viele QR-Schritte je Eigenwert, dann gilt die Iteration als nicht zusammengelaufen.
constexpr int kStepsPerValue = 40;

double normF(const SmallMatrix& a)
{
    double sum = 0.0;
    for (const Complex& w : a.values) sum += std::norm(w);
    return std::sqrt(sum);
}

SmallMatrix identity(int n)
{
    SmallMatrix e(n);
    for (int i = 0; i < n; ++i) e(i, i) = 1.0;
    return e;
}

bool isDiagonal(const SmallMatrix& a)
{
    for (int z = 0; z < a.n; ++z)
        for (int s = 0; s < a.n; ++s)
            if (z != s && a(z, s) != Complex(0.0, 0.0)) return false;
    return true;
}

/// Householder: `h` in Hessenberg-Form, `q` sammelt die Spiegelungen (A = Q·H·Qᴴ).
void hessenberg(SmallMatrix& h, SmallMatrix& q)
{
    const int n = h.n;
    std::vector<Complex> v(static_cast<std::size_t>(n));
    for (int k = 0; k + 2 < n; ++k)
    {
        double length = 0.0;
        for (int i = k + 1; i < n; ++i) length += std::norm(h(i, k));
        length = std::sqrt(length);
        if (length == 0.0) continue;
        const Complex x0 = h(k + 1, k);
        const Complex phase = std::abs(x0) > 0.0 ? x0 / std::abs(x0) : Complex(1.0, 0.0);
        const Complex alpha = -phase * length;
        double vNorm = 0.0;
        for (int i = k + 1; i < n; ++i)
        {
            v[static_cast<std::size_t>(i)] = h(i, k) - (i == k + 1 ? alpha : Complex(0.0, 0.0));
            vNorm += std::norm(v[static_cast<std::size_t>(i)]);
        }
        vNorm = std::sqrt(vNorm);
        if (vNorm == 0.0) continue;
        for (int i = k + 1; i < n; ++i) v[static_cast<std::size_t>(i)] /= vNorm;
        // H ← (I − 2vvᴴ)·H
        for (int s = 0; s < n; ++s)
        {
            Complex sum(0.0, 0.0);
            for (int i = k + 1; i < n; ++i) sum += std::conj(v[static_cast<std::size_t>(i)]) * h(i, s);
            for (int i = k + 1; i < n; ++i) h(i, s) -= 2.0 * v[static_cast<std::size_t>(i)] * sum;
        }
        // H ← H·(I − 2vvᴴ), Q ← Q·(I − 2vvᴴ)
        for (SmallMatrix* m : {&h, &q})
            for (int z = 0; z < n; ++z)
            {
                Complex sum(0.0, 0.0);
                for (int i = k + 1; i < n; ++i) sum += (*m)(z, i) * v[static_cast<std::size_t>(i)];
                for (int i = k + 1; i < n; ++i) (*m)(z, i) -= 2.0 * sum * std::conj(v[static_cast<std::size_t>(i)]);
            }
        h(k + 1, k) = alpha;
        for (int i = k + 2; i < n; ++i) h(i, k) = 0.0;
    }
}

/// Eine Drehung G = [[c, s], [−s̄, c]] mit G·[f, g]ᵀ = [r, 0]ᵀ.
struct Rotation
{
    double c = 1.0;
    Complex s{0.0, 0.0};
};

Rotation rotation(Complex f, Complex g)
{
    const double magnitudeF = std::abs(f);
    const double magnitudeG = std::abs(g);
    if (magnitudeG == 0.0) return {};
    if (magnitudeF == 0.0) return {0.0, std::conj(g) / magnitudeG};
    const double r = std::hypot(magnitudeF, magnitudeG);
    return {magnitudeF / r, (f / magnitudeF) * std::conj(g) / r};
}

/// Der Wilkinson-Wert des unteren 2 × 2-Blocks: der Eigenwert naeher an d.
Complex wilkinson(Complex a, Complex b, Complex c, Complex d)
{
    const Complex center = 0.5 * (a + d);
    const Complex root = std::sqrt(0.25 * (a - d) * (a - d) + b * c);
    const Complex one = center + root;
    const Complex two = center - root;
    return std::abs(one - d) < std::abs(two - d) ? one : two;
}

/// QR mit Verschiebung auf der Hessenberg-Form bis zur Schur-Form T (oberes Dreieck); `q` sammelt mit.
bool schur(SmallMatrix& t, SmallMatrix& q)
{
    const int n = t.n;
    const double size = std::max(normF(t), std::numeric_limits<double>::min());
    int top = n - 1;
    int steps = 0;
    std::vector<Rotation> rotations(static_cast<std::size_t>(n));
    while (top > 0)
    {
        int bottom = top;
        while (bottom > 0)
        {
            const double neighbor = std::abs(t(bottom - 1, bottom - 1)) + std::abs(t(bottom, bottom));
            if (std::abs(t(bottom, bottom - 1)) <= kEps * (neighbor > 0.0 ? neighbor : size)) break;
            --bottom;
        }
        if (bottom == top)
        {
            t(top, top - 1) = 0.0;
            --top;
            steps = 0;
            continue;
        }
        if (bottom > 0) t(bottom, bottom - 1) = 0.0;
        if (++steps > kStepsPerValue) return false;
        Complex mu = wilkinson(t(top - 1, top - 1), t(top - 1, top), t(top, top - 1), t(top, top));
        // hin und wieder ein anderer Wert, falls die Iteration kreist
        if (steps % 10 == 0) mu = t(top, top) + std::abs(t(top, top - 1));
        for (int i = bottom; i <= top; ++i) t(i, i) -= mu;
        for (int k = bottom; k < top; ++k)
        {
            const Rotation g = rotation(t(k, k), t(k + 1, k));
            rotations[static_cast<std::size_t>(k)] = g;
            for (int s = k; s < n; ++s)
            {
                const Complex a = t(k, s);
                const Complex b = t(k + 1, s);
                t(k, s) = g.c * a + g.s * b;
                t(k + 1, s) = -std::conj(g.s) * a + g.c * b;
            }
        }
        for (int k = bottom; k < top; ++k)
        {
            const Rotation& g = rotations[static_cast<std::size_t>(k)];
            const int to = std::min(k + 1, top);
            for (int z = 0; z <= to; ++z)
            {
                const Complex a = t(z, k);
                const Complex b = t(z, k + 1);
                t(z, k) = a * g.c + b * std::conj(g.s);
                t(z, k + 1) = -a * g.s + b * g.c;
            }
            for (int z = 0; z < n; ++z)
            {
                const Complex a = q(z, k);
                const Complex b = q(z, k + 1);
                q(z, k) = a * g.c + b * std::conj(g.s);
                q(z, k + 1) = -a * g.s + b * g.c;
            }
        }
        for (int i = bottom; i <= top; ++i) t(i, i) += mu;
    }
    return true;
}

/// Loest M·x = b mit Pivotsuche; ein Pivot unter `klein` wird zu `klein` (inverse Iteration).
std::vector<Complex> solve(SmallMatrix m, std::vector<Complex> b, double tiny)
{
    const int n = m.n;
    for (int k = 0; k < n; ++k)
    {
        int pivot = k;
        for (int i = k + 1; i < n; ++i)
            if (std::abs(m(i, k)) > std::abs(m(pivot, k))) pivot = i;
        if (pivot != k)
        {
            for (int s = 0; s < n; ++s) std::swap(m(k, s), m(pivot, s));
            std::swap(b[static_cast<std::size_t>(k)], b[static_cast<std::size_t>(pivot)]);
        }
        if (std::abs(m(k, k)) < tiny) m(k, k) = tiny;
        for (int i = k + 1; i < n; ++i)
        {
            const Complex factor = m(i, k) / m(k, k);
            for (int s = k; s < n; ++s) m(i, s) -= factor * m(k, s);
            b[static_cast<std::size_t>(i)] -= factor * b[static_cast<std::size_t>(k)];
        }
    }
    std::vector<Complex> x(static_cast<std::size_t>(n));
    for (int i = n - 1; i >= 0; --i)
    {
        Complex sum = b[static_cast<std::size_t>(i)];
        for (int s = i + 1; s < n; ++s) sum -= m(i, s) * x[static_cast<std::size_t>(s)];
        x[static_cast<std::size_t>(i)] = sum / m(i, i);
    }
    return x;
}

void toUnitNorm(std::vector<Complex>& v)
{
    double length = 0.0;
    for (const Complex& w : v) length += std::norm(w);
    length = std::sqrt(length);
    if (length > 0.0)
        for (Complex& w : v) w /= length;
}

/// Die Inverse mit Pivotsuche; falsch, wenn `m` nicht umkehrbar ist.
bool invert(const SmallMatrix& m, SmallMatrix& inverse, double size)
{
    const int n = m.n;
    SmallMatrix a = m;
    inverse = identity(n);
    for (int k = 0; k < n; ++k)
    {
        int pivot = k;
        for (int i = k + 1; i < n; ++i)
            if (std::abs(a(i, k)) > std::abs(a(pivot, k))) pivot = i;
        if (std::abs(a(pivot, k)) <= kEps * size) return false;
        if (pivot != k)
            for (int s = 0; s < n; ++s)
            {
                std::swap(a(k, s), a(pivot, s));
                std::swap(inverse(k, s), inverse(pivot, s));
            }
        const Complex reciprocal = 1.0 / a(k, k);
        for (int s = 0; s < n; ++s)
        {
            a(k, s) *= reciprocal;
            inverse(k, s) *= reciprocal;
        }
        for (int i = 0; i < n; ++i)
        {
            if (i == k) continue;
            const Complex factor = a(i, k);
            if (factor == Complex(0.0, 0.0)) continue;
            for (int s = 0; s < n; ++s)
            {
                a(i, s) -= factor * a(k, s);
                inverse(i, s) -= factor * inverse(k, s);
            }
        }
    }
    return true;
}

}  // namespace

EigenDecomposition decomposeSmall(const SmallMatrix& a)
{
    EigenDecomposition z;
    const int n = std::clamp(a.n, 0, kSmallMatrixMax);
    if (n == 0 || a.values.size() < static_cast<std::size_t>(n) * static_cast<std::size_t>(n)) return z;
    if (isDiagonal(a))
    {
        for (int i = 0; i < n; ++i) z.values.push_back(a(i, i));
        z.right = identity(n);
        z.left = identity(n);
        // L11: auch eine diagonale Matrix meldet zusammenfallende Werte (die Vektoren bleiben dann die Einheit)
        const double sizeD = std::max(normF(a), std::numeric_limits<double>::min());
        z.smallestDistance = std::numeric_limits<double>::infinity();
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                z.smallestDistance = std::min(z.smallestDistance, std::abs(z.values[static_cast<std::size_t>(i)] - z.values[static_cast<std::size_t>(j)]) / sizeD);
        z.degenerate = z.smallestDistance <= kDegenerateDistance;
        return z;
    }
    const double size = std::max(normF(a), std::numeric_limits<double>::min());
    SmallMatrix t = a;
    SmallMatrix q = identity(n);
    hessenberg(t, q);
    z.complete = schur(t, q);
    for (int i = 0; i < n; ++i) z.values.push_back(t(i, i));

    // die Eigenvektoren des Dreiecks, rueckwaerts eingesetzt, dann zurueckgedreht
    const double tiny = kEps * size;
    z.right = SmallMatrix(n);
    z.smallestDistance = std::numeric_limits<double>::infinity();
    for (int m = 0; m < n; ++m)
    {
        std::vector<Complex> y(static_cast<std::size_t>(n), Complex(0.0, 0.0));
        y[static_cast<std::size_t>(m)] = 1.0;
        for (int i = m - 1; i >= 0; --i)
        {
            Complex sum(0.0, 0.0);
            for (int j = i + 1; j <= m; ++j) sum += t(i, j) * y[static_cast<std::size_t>(j)];
            Complex denominator = t(i, i) - t(m, m);
            if (std::abs(denominator) < tiny) denominator = tiny;
            y[static_cast<std::size_t>(i)] = -sum / denominator;
        }
        std::vector<Complex> v(static_cast<std::size_t>(n), Complex(0.0, 0.0));
        for (int r = 0; r < n; ++r)
            for (int j = 0; j <= m; ++j) v[static_cast<std::size_t>(r)] += q(r, j) * y[static_cast<std::size_t>(j)];
        toUnitNorm(v);
        // ein isolierter Eigenwert: ein Schritt inverser Iteration schaerft den Vektor nach
        double distance = std::numeric_limits<double>::infinity();
        for (int j = 0; j < n; ++j)
            if (j != m) distance = std::min(distance, std::abs(z.values[static_cast<std::size_t>(j)] - z.values[static_cast<std::size_t>(m)]));
        z.smallestDistance = std::min(z.smallestDistance, distance / size);
        if (distance > kDegenerateDistance * size)
        {
            SmallMatrix shifted = a;
            for (int i = 0; i < n; ++i) shifted(i, i) -= z.values[static_cast<std::size_t>(m)];
            std::vector<Complex> better = solve(shifted, v, tiny);
            toUnitNorm(better);
            bool isFinite = true;
            for (const Complex& w : better) isFinite = isFinite && std::isfinite(w.real()) && std::isfinite(w.imag());
            if (isFinite) v = better;
        }
        else
        {
            z.degenerate = true;
        }
        for (int r = 0; r < n; ++r) z.right(r, m) = v[static_cast<std::size_t>(r)];
    }
    if (!invert(z.right, z.left, 1.0)) z.complete = false;
    return z;
}

namespace
{

double& at(std::vector<double>& a, int n, int z, int s)
{
    return a[static_cast<std::size_t>(z) * static_cast<std::size_t>(n) + static_cast<std::size_t>(s)];
}

double atC(const std::vector<double>& a, int n, int z, int s)
{
    return a[static_cast<std::size_t>(z) * static_cast<std::size_t>(n) + static_cast<std::size_t>(s)];
}

}  // namespace

SymmetricDecomposition decomposeSymmetric(int n, std::vector<double> a)
{
    SymmetricDecomposition z;
    std::vector<double> v(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
    for (int i = 0; i < n; ++i) at(v, n, i, i) = 1.0;
    double diag = 0.0;
    for (int i = 0; i < n; ++i) diag += atC(a, n, i, i) * atC(a, n, i, i);
    z.complete = false;
    for (int round = 0; round < 100; ++round)
    {
        double beside = 0.0;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) beside += atC(a, n, p, q) * atC(a, n, p, q);
        if (beside <= 1e-28 * std::max(diag, 1e-300))
        {
            z.complete = true;
            break;
        }
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q)
            {
                const double apq = atC(a, n, p, q);
                if (apq == 0.0) continue;
                const double app = atC(a, n, p, p);
                const double aqq = atC(a, n, q, q);
                const double theta = (aqq - app) / (2.0 * apq);
                const double t = (theta >= 0.0 ? 1.0 : -1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (int k = 0; k < n; ++k)
                {
                    const double akp = atC(a, n, k, p);
                    const double akq = atC(a, n, k, q);
                    at(a, n, k, p) = c * akp - s * akq;
                    at(a, n, k, q) = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k)
                {
                    const double apk = atC(a, n, p, k);
                    const double aqk = atC(a, n, q, k);
                    at(a, n, p, k) = c * apk - s * aqk;
                    at(a, n, q, k) = s * apk + c * aqk;
                }
                for (int k = 0; k < n; ++k)
                {
                    const double vkp = atC(v, n, k, p);
                    const double vkq = atC(v, n, k, q);
                    at(v, n, k, p) = c * vkp - s * vkq;
                    at(v, n, k, q) = s * vkp + c * vkq;
                }
            }
    }
    std::vector<int> order(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) order[static_cast<std::size_t>(i)] = i;
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return atC(a, n, x, x) < atC(a, n, y, y); });
    z.values.resize(static_cast<std::size_t>(n));
    z.vectors.assign(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
    for (int j = 0; j < n; ++j)
    {
        const int o = order[static_cast<std::size_t>(j)];
        z.values[static_cast<std::size_t>(j)] = atC(a, n, o, o);
        for (int i = 0; i < n; ++i) at(z.vectors, n, i, j) = atC(v, n, i, o);
    }
    return z;
}

}  // namespace lumi::kern
