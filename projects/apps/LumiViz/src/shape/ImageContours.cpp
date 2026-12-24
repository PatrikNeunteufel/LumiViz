/**
 * @file BildKonturen.cpp
 * @brief Klang aus einer Form: Konturen aus einem Bild (Stufe 20c)
 */

#include "shape/ImageContours.hpp"

#include "shape/Contour.hpp"  // kKonturenMax

#include <QJsonValue>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <unordered_set>
#include <utility>

namespace lumi::shape
{

namespace
{

/// So viele Durchgaenge, in denen zu kleine Flaechen in ihren Nachbarn aufgehen.
constexpr int kMergeRounds = 4;
/// So viele Punkte nimmt die Farbteilung hoechstens als Stichprobe.
constexpr std::size_t kColorSample = 40000;
constexpr int kColorRounds = 15;

using Color = std::array<double, 3>;

/// Ein Punkt des Bilds, auf Weiss gelegt (durchsichtig = weiss) — fuer Helligkeit und Farbe.
Color onWhite(QRgb p)
{
    const double a = qAlpha(p) / 255.0;
    return {qRed(p) * a + 255.0 * (1.0 - a), qGreen(p) * a + 255.0 * (1.0 - a), qBlue(p) * a + 255.0 * (1.0 - a)};
}

double brightness(const Color& f)
{
    return (0.299 * f[0] + 0.587 * f[1] + 0.114 * f[2]) / 255.0;
}

double distance2(const Color& a, const Color& b)
{
    const double r = a[0] - b[0];
    const double g = a[1] - b[1];
    const double bl = a[2] - b[2];
    return r * r + g * g + bl * bl;
}

/// Weichzeichnen: zweimal ein gleitendes Mittel ueber 2r+1 Punkte, waagrecht und senkrecht.
QImage smoothed(const QImage& image, int r)
{
    if (r <= 0) return image;
    QImage out = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = out.width();
    const int h = out.height();
    std::vector<std::array<int, 4>> row(static_cast<std::size_t>(std::max(w, h)));
    const auto channel = [](QRgb p, int k) { return k == 0 ? qAlpha(p) : k == 1 ? qRed(p) : k == 2 ? qGreen(p) : qBlue(p); };
    const auto run = [&](auto read, auto write, int length) {
        for (int i = 0; i < length; ++i)
        {
            const QRgb p = read(i);
            for (int k = 0; k < 4; ++k) row[static_cast<std::size_t>(i)][static_cast<std::size_t>(k)] = channel(p, k);
        }
        std::array<int, 4> sum{};
        const auto value = [&](int i, int k) { return row[static_cast<std::size_t>(std::clamp(i, 0, length - 1))][static_cast<std::size_t>(k)]; };
        for (int k = 0; k < 4; ++k)
            for (int i = -r; i <= r; ++i) sum[static_cast<std::size_t>(k)] += value(i, k);
        const int width = 2 * r + 1;
        for (int i = 0; i < length; ++i)
        {
            write(i, qRgba(sum[1] / width, sum[2] / width, sum[3] / width, sum[0] / width));
            for (int k = 0; k < 4; ++k) sum[static_cast<std::size_t>(k)] += value(i + r + 1, k) - value(i - r, k);
        }
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int y = 0; y < h; ++y)
        {
            auto* z = reinterpret_cast<QRgb*>(out.scanLine(y));
            run([z](int i) { return z[i]; }, [z](int i, QRgb p) { z[i] = p; }, w);
        }
        for (int x = 0; x < w; ++x)
            run([&out, x](int i) { return reinterpret_cast<const QRgb*>(out.constScanLine(i))[x]; },
                 [&out, x](int i, QRgb p) { reinterpret_cast<QRgb*>(out.scanLine(i))[x] = p; }, h);
    }
    return out.convertToFormat(QImage::Format_ARGB32);
}

/// Jeder Punkt eine Klasse 0 … stufen-1.
std::vector<int> pitchClasses(const QImage& image, const ImageSettings& e)
{
    const int w = image.width();
    const int h = image.height();
    std::vector<int> k(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
    const int levels = std::clamp(e.levels, 2, 8);
    const auto point = [&image](int x, int y) { return reinterpret_cast<const QRgb*>(image.constScanLine(y))[x]; };
    if (e.division != Division::Color)
    {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const QRgb p = point(x, y);
                const double value = e.division == Division::Opacity ? qAlpha(p) / 255.0 : brightness(onWhite(p));
                k[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] =
                    std::min(levels - 1, static_cast<int>(value * levels));
            }
        return k;
    }

    // Farbe: k-means auf einer Stichprobe, ohne Zufall. Die Startmitten: die dunkelste Farbe, dann jeweils die,
    // die von allen bisherigen am weitesten weg liegt — so bekommt auch eine kleine, abweichende Flaeche eine
    // eigene Mitte (nach Quantilen der Helligkeit fielen zwei Mitten in eine grosse Flaeche)
    const std::size_t all = k.size();
    const std::size_t step = std::max<std::size_t>(1, all / kColorSample);
    std::vector<Color> probe;
    for (std::size_t i = 0; i < all; i += step)
        probe.push_back(onWhite(point(static_cast<int>(i % static_cast<std::size_t>(w)), static_cast<int>(i / static_cast<std::size_t>(w)))));
    std::vector<Color> center;
    center.push_back(*std::min_element(probe.begin(), probe.end(), [](const Color& a, const Color& b) { return brightness(a) < brightness(b); }));
    std::vector<double> nearestDistance(probe.size());
    for (std::size_t i = 0; i < probe.size(); ++i) nearestDistance[i] = distance2(probe[i], center[0]);
    while (center.size() < static_cast<std::size_t>(levels))
    {
        const auto farthest = std::max_element(nearestDistance.begin(), nearestDistance.end());
        if (*farthest <= 0.0) break;  // weniger verschiedene Farben als Stufen
        center.push_back(probe[static_cast<std::size_t>(farthest - nearestDistance.begin())]);
        for (std::size_t i = 0; i < probe.size(); ++i) nearestDistance[i] = std::min(nearestDistance[i], distance2(probe[i], center.back()));
    }
    const auto next = [&center](const Color& f) {
        std::size_t best = 0;
        double smallest = distance2(f, center[0]);
        for (std::size_t s = 1; s < center.size(); ++s)
            if (const double d = distance2(f, center[s]); d < smallest)
            {
                smallest = d;
                best = s;
            }
        return static_cast<int>(best);
    };
    for (int round = 0; round < kColorRounds; ++round)
    {
        std::vector<Color> sum(center.size(), Color{0.0, 0.0, 0.0});
        std::vector<std::size_t> number(center.size(), 0);
        for (const Color& f : probe)
        {
            const auto s = static_cast<std::size_t>(next(f));
            for (int c = 0; c < 3; ++c) sum[s][static_cast<std::size_t>(c)] += f[static_cast<std::size_t>(c)];
            ++number[s];
        }
        for (std::size_t s = 0; s < center.size(); ++s)
            if (number[s] > 0)
                for (int c = 0; c < 3; ++c) center[s][static_cast<std::size_t>(c)] = sum[s][static_cast<std::size_t>(c)] / static_cast<double>(number[s]);
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            k[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] = next(onWhite(point(x, y)));
    return k;
}

/// Zusammenhaengende Punkte einer Klasse (je vier Nachbarn): die Flaeche jedes Punkts.
/// Zurueck: die Zahl der Flaechen; `flaechen` die Punkte je Flaeche.
int areasOf(const std::vector<int>& classIndex, int w, int h, std::vector<int>& area, std::vector<std::size_t>& size)
{
    area.assign(classIndex.size(), -1);
    size.clear();
    std::vector<std::size_t> stack;
    int number = 0;
    for (std::size_t start = 0; start < classIndex.size(); ++start)
    {
        if (area[start] >= 0) continue;
        const int k = classIndex[start];
        std::size_t points = 0;
        stack.push_back(start);
        area[start] = number;
        while (!stack.empty())
        {
            const std::size_t i = stack.back();
            stack.pop_back();
            ++points;
            const int x = static_cast<int>(i % static_cast<std::size_t>(w));
            const int y = static_cast<int>(i / static_cast<std::size_t>(w));
            const auto take = [&](int nx, int ny) {
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) return;
                const std::size_t j = static_cast<std::size_t>(ny) * static_cast<std::size_t>(w) + static_cast<std::size_t>(nx);
                if (area[j] >= 0 || classIndex[j] != k) return;
                area[j] = number;
                stack.push_back(j);
            };
            take(x - 1, y);
            take(x + 1, y);
            take(x, y - 1);
            take(x, y + 1);
        }
        size.push_back(points);
        ++number;
    }
    return number;
}

/// Ein Rand als Folge von Ecken (Punkte des Gitters der Punktkanten).
using Polyline = std::vector<QPointF>;

double areaOf(const Polyline& tension)
{
    double sum = 0.0;
    for (std::size_t i = 0; i < tension.size(); ++i)
    {
        const QPointF& a = tension[i];
        const QPointF& b = tension[(i + 1) % tension.size()];
        sum += a.x() * b.y() - b.x() * a.y();
    }
    return std::abs(sum) / 2.0;
}

void simplifyOpen(const Polyline& tension, std::size_t from, std::size_t to, double tolerance, std::vector<bool>& stays)
{
    if (to <= from + 1) return;
    const QPointF a = tension[from];
    const QPointF b = tension[to % tension.size()];
    const double dx = b.x() - a.x();
    const double dy = b.y() - a.y();
    const double length = std::hypot(dx, dy);
    double farthestDistance = -1.0;
    std::size_t wo = from;
    for (std::size_t i = from + 1; i < to; ++i)
    {
        const QPointF p = tension[i];
        const double d = length > 1e-12 ? std::abs(dy * (p.x() - a.x()) - dx * (p.y() - a.y())) / length : std::hypot(p.x() - a.x(), p.y() - a.y());
        if (d > farthestDistance)
        {
            farthestDistance = d;
            wo = i;
        }
    }
    if (farthestDistance <= tolerance) return;
    stays[wo] = true;
    simplifyOpen(tension, from, wo, tolerance, stays);
    simplifyOpen(tension, wo, to, tolerance, stays);
}

/// Douglas-Peucker fuer einen geschlossenen Zug: vom ersten Punkt und dem fernsten aus.
Polyline simplify(const Polyline& tension, double tolerance)
{
    if (tension.size() <= 4) return tension;
    std::size_t farthest = 0;
    double farthestDistance = -1.0;
    for (std::size_t i = 1; i < tension.size(); ++i)
        if (const double d = std::hypot(tension[i].x() - tension[0].x(), tension[i].y() - tension[0].y()); d > farthestDistance)
        {
            farthestDistance = d;
            farthest = i;
        }
    std::vector<bool> stays(tension.size(), false);
    stays[0] = true;
    stays[farthest] = true;
    simplifyOpen(tension, 0, farthest, tolerance, stays);
    simplifyOpen(tension, farthest, tension.size(), tolerance, stays);  // `bis` = zug.size() meint wieder den ersten
    Polyline out;
    for (std::size_t i = 0; i < tension.size(); ++i)
        if (stays[i]) out.push_back(tension[i]);
    return out.size() >= 3 ? out : tension;
}

/// Derselbe Rand von beiden Seiten abgelaufen (Loch der einen, Umriss der anderen Flaeche) gibt denselben Schluessel.
std::string key(const std::vector<std::uint32_t>& corners)
{
    const std::size_t n = corners.size();
    const std::size_t start = static_cast<std::size_t>(std::min_element(corners.begin(), corners.end()) - corners.begin());
    std::vector<std::uint32_t> before(n);
    std::vector<std::uint32_t> reversed(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        before[i] = corners[(start + i) % n];
        reversed[i] = corners[(start + n - i) % n];
    }
    const std::vector<std::uint32_t>& tiny = std::lexicographical_compare(reversed.begin(), reversed.end(), before.begin(), before.end()) ? reversed : before;
    return std::string(reinterpret_cast<const char*>(tiny.data()), tiny.size() * sizeof(std::uint32_t));
}

}  // namespace

double ImageSettings::tolerance() const
{
    // Detail 100: 0,75 Punkte (die Treppe der Punkte faellt gerade noch weg); Detail 0: 5 Punkte
    return 0.75 + (100.0 - std::clamp(detail, 0, 100)) / 100.0 * 4.25;
}

QJsonObject ImageSettings::alsJson() const
{
    static const char* const kDivisions[] = {"colour", "brightness", "transparency"};
    return QJsonObject{{QStringLiteral("splitBy"), QLatin1String(kDivisions[static_cast<int>(division)])},
                       {QStringLiteral("levels"), levels},
                       {QStringLiteral("smooth"), smooth},
                       {QStringLiteral("minSize"), minPercent},
                       {QStringLiteral("detail"), detail}};
}

void ImageSettings::fromJson(const QJsonObject& root)
{
    const QString art = root.value(QStringLiteral("splitBy")).toString();
    if (art == QLatin1String("colour")) division = Division::Color;
    if (art == QLatin1String("brightness")) division = Division::Brightness;
    if (art == QLatin1String("transparency")) division = Division::Opacity;
    levels = std::clamp(root.value(QStringLiteral("levels")).toInt(levels), 2, 8);
    smooth = std::clamp(root.value(QStringLiteral("smooth")).toInt(smooth), 0, 10);
    minPercent = std::clamp(root.value(QStringLiteral("minSize")).toDouble(minPercent), 0.0, 5.0);
    detail = std::clamp(root.value(QStringLiteral("detail")).toInt(detail), 0, 100);
}

QImage imageForDetection(const QImage& image)
{
    if (image.isNull()) return {};
    QImage out = image;
    if (out.width() > kImageEdgeMax || out.height() > kImageEdgeMax)
        out = out.scaled(kImageEdgeMax, kImageEdgeMax, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return out.convertToFormat(QImage::Format_ARGB32);
}

ImageContours imageContours(const QImage& prepared, const ImageSettings& e)
{
    ImageContours result;
    if (prepared.isNull() || prepared.width() < 1 || prepared.height() < 1) return result;
    const QImage image = smoothed(prepared.convertToFormat(QImage::Format_ARGB32), std::clamp(e.smooth, 0, 10));
    const int w = image.width();
    const int h = image.height();
    result.size = QSize(w, h);
    const std::size_t points = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);

    // --- Klassen, Flaechen, zu kleine in ihrem groessten Nachbarn
    std::vector<int> classIndex = pitchClasses(image, e);
    std::vector<int> area;
    std::vector<std::size_t> size;
    const double minimum = std::clamp(e.minPercent, 0.0, 5.0) / 100.0 * static_cast<double>(points);
    int number = areasOf(classIndex, w, h, area, size);
    for (int round = 0; round < kMergeRounds && number > 1; ++round)
    {
        // je Flaeche ihr groesster Nachbar
        std::vector<int> neighbor(static_cast<std::size_t>(number), -1);
        const auto check = [&](std::size_t i, std::size_t j) {
            const int a = area[i];
            const int b = area[j];
            if (a == b) return;
            if (neighbor[static_cast<std::size_t>(a)] < 0 || size[static_cast<std::size_t>(b)] > size[static_cast<std::size_t>(neighbor[static_cast<std::size_t>(a)])])
                neighbor[static_cast<std::size_t>(a)] = b;
            if (neighbor[static_cast<std::size_t>(b)] < 0 || size[static_cast<std::size_t>(a)] > size[static_cast<std::size_t>(neighbor[static_cast<std::size_t>(b)])])
                neighbor[static_cast<std::size_t>(b)] = a;
        };
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
                if (x + 1 < w) check(i, i + 1);
                if (y + 1 < h) check(i, i + static_cast<std::size_t>(w));
            }
        bool changed = false;
        std::vector<int> newClass(static_cast<std::size_t>(number), -1);
        for (int f = 0; f < number; ++f)
            if (static_cast<double>(size[static_cast<std::size_t>(f)]) < minimum && neighbor[static_cast<std::size_t>(f)] >= 0)
            {
                // die Klasse des Nachbarn, wie er vor dieser Runde war
                newClass[static_cast<std::size_t>(f)] = -2 - neighbor[static_cast<std::size_t>(f)];
                changed = true;
            }
        if (!changed) break;
        std::vector<int> classOf(static_cast<std::size_t>(number), 0);
        for (std::size_t i = 0; i < points; ++i) classOf[static_cast<std::size_t>(area[i])] = classIndex[i];
        for (std::size_t i = 0; i < points; ++i)
            if (const int n = newClass[static_cast<std::size_t>(area[i])]; n <= -2) classIndex[i] = classOf[static_cast<std::size_t>(-2 - n)];
        number = areasOf(classIndex, w, h, area, size);
    }

    // --- die Kanten der Punkte, an denen eine Flaeche endet; jede so gerichtet, dass die Flaeche links liegt
    struct Edge
    {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        int area = 0;
    };
    const auto corner = [w](int x, int y) { return static_cast<std::uint32_t>(y) * static_cast<std::uint32_t>(w + 1) + static_cast<std::uint32_t>(x); };
    std::vector<Edge> edges;
    const auto different = [&](int x, int y, int f) {
        return x < 0 || y < 0 || x >= w || y >= h ||
               area[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] != f;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const int f = area[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)];
            if (different(x, y - 1, f)) edges.push_back({corner(x + 1, y), corner(x, y), f});
            if (different(x, y + 1, f)) edges.push_back({corner(x, y + 1), corner(x + 1, y + 1), f});
            if (different(x - 1, y, f)) edges.push_back({corner(x, y), corner(x, y + 1), f});
            if (different(x + 1, y, f)) edges.push_back({corner(x + 1, y + 1), corner(x + 1, y), f});
        }
    // nach (Flaeche, Anfang) sortiert: die Kanten, die an einer Ecke weitergehen, liegen beieinander
    const auto keyOf = [](const Edge& k) { return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.area)) << 32) | k.from; };
    std::vector<std::size_t> order(edges.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return keyOf(edges[a]) < keyOf(edges[b]); });
    std::vector<std::uint64_t> sorted(order.size());
    for (std::size_t i = 0; i < order.size(); ++i) sorted[i] = keyOf(edges[order[i]]);
    std::vector<bool> used(edges.size(), false);
    const auto place = [w](std::uint32_t e) { return QPointF(e % static_cast<std::uint32_t>(w + 1), e / static_cast<std::uint32_t>(w + 1)); };

    std::vector<ImageContour> all;
    std::unordered_set<std::string> seen;
    for (std::size_t first = 0; first < edges.size(); ++first)
    {
        if (used[first]) continue;
        const int f = edges[first].area;
        std::vector<std::uint32_t> corners;
        std::size_t now = first;
        used[now] = true;
        const std::uint32_t start = edges[now].from;
        corners.push_back(start);
        // ablaufen; an einer Ecke mit zwei Wegen (zwei Punkte, die sich nur schraeg beruehren) erst links, dann
        // geradeaus, dann rechts — so bleiben Punkte, die sich nur schraeg beruehren, getrennt (vier Nachbarn)
        for (std::size_t steps = 0; steps < edges.size() && edges[now].to != start; ++steps)
        {
            const QPointF a = place(edges[now].from);
            const QPointF b = place(edges[now].to);
            const QPointF direction = b - a;
            const QPointF left(direction.y(), -direction.x());
            const std::uint64_t searchKey = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(f)) << 32) | edges[now].to;
            auto it = std::lower_bound(sorted.begin(), sorted.end(), searchKey);
            std::size_t best = edges.size();
            int bestRank = 4;
            for (; it != sorted.end() && *it == searchKey; ++it)
            {
                const std::size_t k = order[static_cast<std::size_t>(it - sorted.begin())];
                if (used[k]) continue;
                const QPointF advance = place(edges[k].to) - place(edges[k].from);
                const int rank = advance == left ? 0 : advance == direction ? 1 : 2;
                if (rank < bestRank)
                {
                    bestRank = rank;
                    best = k;
                }
            }
            if (best == edges.size()) break;  // sollte nicht vorkommen: jeder Rand ist geschlossen
            now = best;
            used[now] = true;
            corners.push_back(edges[now].from);
        }
        // nur die Ecken, an denen die Richtung wechselt
        std::vector<std::uint32_t> kinks;
        const std::size_t n = corners.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            const QPointF previous = place(corners[(i + n - 1) % n]);
            const QPointF here = place(corners[i]);
            const QPointF after = place(corners[(i + 1) % n]);
            const QPointF r1 = here - previous;
            const QPointF r2 = after - here;
            if (r1.x() * r2.y() - r1.y() * r2.x() != 0.0) kinks.push_back(corners[i]);
        }
        if (kinks.size() < 3) continue;
        if (!seen.insert(key(kinks)).second) continue;  // denselben Rand gibt es schon (von der anderen Seite)

        Polyline tension;
        bool atBorder = false;
        for (const std::uint32_t k : kinks)
        {
            const QPointF p = place(k);
            tension.push_back(p);
            atBorder = atBorder || p.x() <= 0.0 || p.y() <= 0.0 || p.x() >= w || p.y() >= h;
        }
        ImageContour contour;
        contour.area = areaOf(tension);
        if (contour.area < 1.0) continue;
        contour.rim = atBorder;
        const Polyline smooth = simplify(tension, e.tolerance());
        contour.path.moveTo(smooth.front());
        for (std::size_t i = 1; i < smooth.size(); ++i) contour.path.lineTo(smooth[i]);
        contour.path.closeSubpath();
        all.push_back(std::move(contour));
    }

    // die groessten zuerst; ueber kKonturenMax hinaus fallen die kleinsten weg (K2 a)
    std::stable_sort(all.begin(), all.end(), [](const ImageContour& a, const ImageContour& b) { return a.area > b.area; });
    if (all.size() > static_cast<std::size_t>(kContoursMax))
    {
        result.dropped = static_cast<int>(all.size()) - kContoursMax;
        all.resize(static_cast<std::size_t>(kContoursMax));
    }
    // anfangs gewaehlt: die groesste, die nicht an den Rand stoesst (K2 a)
    for (ImageContour& k : all)
        if (!k.rim)
        {
            k.selected = true;
            break;
        }
    result.contours = std::move(all);
    return result;
}

}  // namespace lumi::shape
