/**
 * @file Kontur.cpp
 * @brief Klang aus einer Form: Zeichnung, Datei `.lvcontour`, Reihe (Stufe 19a)
 */

#include "shape/Contour.hpp"

#include "shape/ToneShape.hpp"  // vergissTonformen

#include "core/Bundled.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QList>
#include <QLocale>
#include <QPolygonF>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QTransform>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace lumi::shape
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-contour");
constexpr double kPi = 3.14159265358979323846;

/// So kurz, dass die Zahl genau zurueckkommt.
QString number(double value)
{
    return QString::number(value, 'g', QLocale::FloatingPointShortest);
}

/// Den Zug schliessen, wenn er es nicht ist (eine Kontur ist immer geschlossen).
void closePath(QPainterPath& path)
{
    if (!path.isEmpty()) path.closeSubpath();
}

QString& contourFolderInTest()
{
    static QString folder;
    return folder;
}

std::atomic<std::uint64_t>& version()
{
    static std::atomic<std::uint64_t> number{0};
    return number;
}

/// Eine Zeichnung ist geschrieben oder geloescht, oder `user:<name>` meint eine
/// andere Datei: wer aufbereitet oder gelesen hat, tut es neu.
void drawingChanged()
{
    ++version();
    forgetToneShapes();
}

struct Word
{
    const char* text;
    int value;
};
constexpr std::array<Word, 2> kUsages = {{{"layers", static_cast<int>(Usage::Layers)}, {"onePath", static_cast<int>(Usage::OnePath)}}};
constexpr std::array<Word, 3> kJumpKinds = {{{"listOrder", static_cast<int>(Jumps::List)},
                                               {"shortest", static_cast<int>(Jumps::Shortest)},
                                               {"byHand", static_cast<int>(Jumps::ByHand)}}};
constexpr std::array<Word, 3> kOrigins = {{{"drawn", static_cast<int>(OriginKind::Drawn)},
                                              {"svg", static_cast<int>(OriginKind::Svg)},
                                              {"image", static_cast<int>(OriginKind::Image)}}};

template <std::size_t N>
QString wordFor(const std::array<Word, N>& table, int value)
{
    for (const Word& word : table)
        if (word.value == value) return QLatin1String(word.text);
    return QLatin1String(table[0].text);
}

/// Der Wert zu einem Wort; unbekannt = der erste der Tafel.
template <std::size_t N>
int valueFor(const std::array<Word, N>& table, const QString& text)
{
    for (const Word& word : table)
        if (text == QLatin1String(word.text)) return word.value;
    return table[0].value;
}

QJsonArray pointToJson(const QPointF& point)
{
    return QJsonArray{point.x(), point.y()};
}

bool pointFromJson(const QJsonValue& value, QPointF& point)
{
    const QJsonArray pair = value.toArray();
    if (pair.size() != 2 || !pair.at(0).isDouble() || !pair.at(1).isDouble()) return false;
    const double x = pair.at(0).toDouble();
    const double y = pair.at(1).toDouble();
    if (!std::isfinite(x) || !std::isfinite(y)) return false;
    point = QPointF(x, y);
    return true;
}

}  // namespace

// --- Zeichnung ------------------------------------------------------------------

QString contourColor(int id)
{
    // die Farben des Logos zuerst, dann weitere, die sich davon abheben
    static const std::array<const char*, 8> kColors = {"#00e5ff", "#ff4fa3", "#ffb020", "#7f77dd",
                                                       "#1d9e75", "#d85a30", "#378add", "#97c459"};
    const int slot = ((std::max(id, 1) - 1) % static_cast<int>(kColors.size()));
    return QLatin1String(kColors[static_cast<std::size_t>(slot)]);
}

int Drawing::newContour(const QPainterPath& path, const QString& contourName, const QString& color)
{
    if (path.isEmpty() || contours.size() >= static_cast<std::size_t>(kContoursMax)) return 0;
    Contour contour;
    contour.id = std::max(nextId, 1);
    contour.name = contourName;
    contour.color = color.isEmpty() ? contourColor(contour.id) : color;
    contour.path = path;
    closePath(contour.path);
    nextId = contour.id + 1;
    contours.push_back(contour);
    return contour.id;
}

const Contour* Drawing::find(int id) const
{
    const auto it = std::find_if(contours.begin(), contours.end(), [id](const Contour& k) { return k.id == id; });
    return it == contours.end() ? nullptr : &*it;
}

bool Drawing::remove(int id)
{
    const auto it = std::find_if(contours.begin(), contours.end(), [id](const Contour& k) { return k.id == id; });
    if (it == contours.end()) return false;
    contours.erase(it);
    std::erase_if(bridgings, [id](const Bridging& b) { return b.from == id || b.to == id; });
    return true;
}

// --- der Pfad als Text ------------------------------------------------------------

QString pathAsText(const QPainterPath& path)
{
    QStringList parts;
    QPointF start;
    QPointF last;
    int inSubpath = 0;  // Elemente seit dem letzten M
    const auto finish = [&] {
        if (inSubpath > 1 && last == start) parts << QStringLiteral("Z");
        inSubpath = 0;
    };
    for (int i = 0; i < path.elementCount(); ++i)
    {
        const QPainterPath::Element e = path.elementAt(i);
        if (e.type == QPainterPath::MoveToElement)
        {
            finish();
            parts << QStringLiteral("M") << number(e.x) << number(e.y);
            start = QPointF(e.x, e.y);
        }
        else if (e.type == QPainterPath::LineToElement)
        {
            parts << QStringLiteral("L") << number(e.x) << number(e.y);
        }
        else if (e.type == QPainterPath::CurveToElement && i + 2 < path.elementCount())
        {
            const QPainterPath::Element two = path.elementAt(i + 1);
            const QPainterPath::Element end = path.elementAt(i + 2);
            parts << QStringLiteral("C") << number(e.x) << number(e.y) << number(two.x) << number(two.y) << number(end.x) << number(end.y);
            i += 2;
            last = QPointF(end.x, end.y);
            ++inSubpath;
            continue;
        }
        last = QPointF(e.x, e.y);
        ++inSubpath;
    }
    finish();
    return parts.join(QLatin1Char(' '));
}

bool pathFromText(const QString& text, QPainterPath& path)
{
    static const QRegularExpression kGap(QStringLiteral("\\s+"));
    const QStringList parts = text.split(kGap, Qt::SkipEmptyParts);
    QPainterPath fresh;
    bool begun = false;
    qsizetype i = 0;
    // `zahlen` Zahlen hinter dem Befehl an der Stelle i lesen
    const auto read = [&](int numbers, std::array<double, 6>& values) {
        if (i + numbers >= parts.size()) return false;
        for (int n = 0; n < numbers; ++n)
        {
            bool ok = false;
            values[static_cast<std::size_t>(n)] = parts.at(i + 1 + n).toDouble(&ok);
            if (!ok || !std::isfinite(values[static_cast<std::size_t>(n)])) return false;
        }
        i += numbers + 1;
        return true;
    };
    while (i < parts.size())
    {
        const QString& command = parts.at(i);
        std::array<double, 6> w{};
        if (command == QLatin1String("M"))
        {
            if (!read(2, w)) return false;
            fresh.moveTo(w[0], w[1]);
            begun = true;
        }
        else if (command == QLatin1String("L"))
        {
            if (!begun || !read(2, w)) return false;
            fresh.lineTo(w[0], w[1]);
        }
        else if (command == QLatin1String("C"))
        {
            if (!begun || !read(6, w)) return false;
            fresh.cubicTo(w[0], w[1], w[2], w[3], w[4], w[5]);
        }
        else if (command == QLatin1String("Z"))
        {
            if (!begun) return false;
            fresh.closeSubpath();
            begun = false;  // der naechste Zug beginnt mit M
            ++i;
        }
        else
        {
            return false;
        }
    }
    if (fresh.elementCount() < 2) return false;
    path = fresh;
    return true;
}

// --- die Datei ---------------------------------------------------------------------

QJsonObject alsJson(const Drawing& drawing)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kContourVersion;
    o[QStringLiteral("title")] = drawing.title;
    o[QStringLiteral("useAs")] = wordFor(kUsages, static_cast<int>(drawing.usage));
    o[QStringLiteral("jumps")] = wordFor(kJumpKinds, static_cast<int>(drawing.jumps));
    o[QStringLiteral("nextId")] = drawing.nextId;
    QJsonArray contours;
    for (const Contour& contour : drawing.contours)
    {
        QJsonObject k;
        k[QStringLiteral("id")] = contour.id;
        k[QStringLiteral("name")] = contour.name;
        k[QStringLiteral("color")] = contour.color;
        k[QStringLiteral("selected")] = contour.selected;
        k[QStringLiteral("path")] = pathAsText(contour.path);
        contours.append(k);
    }
    o[QStringLiteral("contours")] = contours;
    QJsonArray bridgings;
    for (const Bridging& bridging : drawing.bridgings)
    {
        QJsonObject b;
        b[QStringLiteral("from")] = bridging.from;
        b[QStringLiteral("fromPoint")] = pointToJson(bridging.fromPoint);
        b[QStringLiteral("to")] = bridging.to;
        b[QStringLiteral("toPoint")] = pointToJson(bridging.toPoint);
        bridgings.append(b);
    }
    o[QStringLiteral("bridges")] = bridgings;
    QJsonObject origin;
    origin[QStringLiteral("kind")] = wordFor(kOrigins, static_cast<int>(drawing.origin.art));
    origin[QStringLiteral("file")] = drawing.origin.source;
    origin[QStringLiteral("settings")] = drawing.origin.settings;
    o[QStringLiteral("source")] = origin;
    return o;
}

bool fromJson(const QJsonObject& root, Drawing& drawing, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    const int version = root.value(QStringLiteral("version")).toInt(1);
    if (version > kContourVersion)
    {
        // eine Fassung von morgen: lieber nichts zeigen als etwas anderes
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    static const QRegularExpression kColor(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    Drawing fresh;
    fresh.name = drawing.name;
    fresh.title = root.value(QStringLiteral("title")).toString();
    fresh.usage = static_cast<Usage>(valueFor(kUsages, root.value(QStringLiteral("useAs")).toString()));
    fresh.jumps = static_cast<Jumps>(valueFor(kJumpKinds, root.value(QStringLiteral("jumps")).toString()));
    int largest = 0;
    for (const QJsonValue& entry : root.value(QStringLiteral("contours")).toArray())
    {
        if (fresh.contours.size() >= static_cast<std::size_t>(kContoursMax)) break;
        const QJsonObject k = entry.toObject();
        Contour contour;
        contour.id = k.value(QStringLiteral("id")).toInt(0);
        // ohne Kennung, mit einer doppelten oder ohne Pfad: keine Kontur
        if (contour.id <= 0 || fresh.find(contour.id) != nullptr) continue;
        if (!pathFromText(k.value(QStringLiteral("path")).toString(), contour.path)) continue;
        closePath(contour.path);
        contour.name = k.value(QStringLiteral("name")).toString();
        const QString color = k.value(QStringLiteral("color")).toString();
        contour.color = kColor.match(color).hasMatch() ? color.toLower() : contourColor(contour.id);
        contour.selected = k.value(QStringLiteral("selected")).toBool(true);
        largest = std::max(largest, contour.id);
        fresh.contours.push_back(contour);
    }
    // die naechste Kennung liegt ueber jeder, die es gibt — auch wenn die Datei weniger sagt
    fresh.nextId = std::max(root.value(QStringLiteral("nextId")).toInt(1), largest + 1);
    for (const QJsonValue& entry : root.value(QStringLiteral("bridges")).toArray())
    {
        const QJsonObject b = entry.toObject();
        Bridging bridging;
        bridging.from = b.value(QStringLiteral("from")).toInt(0);
        bridging.to = b.value(QStringLiteral("to")).toInt(0);
        // nur zwischen zwei verschiedenen Konturen, die es gibt
        if (bridging.from == bridging.to || fresh.find(bridging.from) == nullptr || fresh.find(bridging.to) == nullptr) continue;
        if (!pointFromJson(b.value(QStringLiteral("fromPoint")), bridging.fromPoint) ||
            !pointFromJson(b.value(QStringLiteral("toPoint")), bridging.toPoint))
            continue;
        fresh.bridgings.push_back(bridging);
    }
    const QJsonObject origin = root.value(QStringLiteral("source")).toObject();
    fresh.origin.art = static_cast<OriginKind>(valueFor(kOrigins, origin.value(QStringLiteral("kind")).toString()));
    fresh.origin.source = origin.value(QStringLiteral("file")).toString();
    fresh.origin.settings = origin.value(QStringLiteral("settings")).toObject();
    drawing = std::move(fresh);
    return true;
}

bool saveDrawing(const Drawing& drawing, const QString& path)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(alsJson(drawing)).toJson(QJsonDocument::Indented)) < 0 || !file.commit()) return false;
    drawingChanged();  // wer diese Form fuer den Ton aufbereitet hat, bereitet neu auf
    return true;
}

bool loadDrawing(const QString& path, Drawing& drawing, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) return false;
    Drawing fresh;
    if (!fromJson(document.object(), fresh, tooNew)) return false;
    fresh.name = path;
    if (fresh.title.isEmpty()) fresh.title = QFileInfo(path).completeBaseName();
    drawing = std::move(fresh);
    return true;
}

// --- wo sie liegt -------------------------------------------------------------------

QString contourFolder()
{
    static const QString kFolder = lumi::core::bundled::folder(QStringLiteral("contours"));
    return kFolder;
}

const std::vector<Drawing>& drawings()
{
    static const std::vector<Drawing> kAll = [] {
        std::vector<Drawing> all;
        const QString folder = contourFolder();
        if (folder.isEmpty()) return all;
        const QString pattern = QStringLiteral("*") + QLatin1String(kContourExtension);
        for (const QString& file : QDir(folder).entryList({pattern}, QDir::Files, QDir::Name))
        {
            Drawing drawing;
            if (!loadDrawing(QDir(folder).filePath(file), drawing)) continue;
            drawing.name = QFileInfo(file).completeBaseName();
            all.push_back(std::move(drawing));
        }
        std::stable_sort(all.begin(), all.end(),
                         [](const Drawing& a, const Drawing& b) { return a.title.compare(b.title, Qt::CaseInsensitive) < 0; });
        return all;
    }();
    return kAll;
}

bool isOwnDrawing(const QString& ref)
{
    return ref.startsWith(QLatin1String(kOwnPrefix));
}

bool isContourFile(const QString& ref)
{
    return !isOwnDrawing(ref) && ref.endsWith(QLatin1String(kContourExtension), Qt::CaseInsensitive);
}

QString ownContourFolder()
{
    if (!contourFolderInTest().isEmpty()) return contourFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("contours"));
}

void setOwnContourFolderForTests(const QString& folder)
{
    contourFolderInTest() = folder;
    drawingChanged();  // `user:<name>` meint jetzt eine andere Datei
}

QString ownContourName(const QString& title)
{
    QString name;
    for (const QChar character : title.trimmed().toLower())
    {
        if ((character >= QLatin1Char('a') && character <= QLatin1Char('z')) ||
            (character >= QLatin1Char('0') && character <= QLatin1Char('9')))
            name.append(character);
        else if (!name.isEmpty() && !name.endsWith(QLatin1Char('_')))
            name.append(QLatin1Char('_'));  // alles andere wird ein Trenner, nie zwei hintereinander
    }
    while (name.endsWith(QLatin1Char('_'))) name.chop(1);
    return name.left(64);
}

QString ownContourFile(const QString& name)
{
    const QString folder = ownContourFolder();
    if (folder.isEmpty() || name.isEmpty() || ownContourName(name) != name) return {};
    return QDir(folder).filePath(name + QLatin1String(kContourExtension));
}

std::vector<Drawing> ownDrawings()
{
    std::vector<Drawing> all;
    const QString folder = ownContourFolder();
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    const QString pattern = QStringLiteral("*") + QLatin1String(kContourExtension);
    for (const QString& file : QDir(folder).entryList({pattern}, QDir::Files, QDir::Name))
    {
        const QString name = QFileInfo(file).completeBaseName();
        if (name.isEmpty() || ownContourName(name) != name) continue;  // ein Name, den keine Schicht nennen kann
        Drawing drawing;
        if (!loadDrawing(QDir(folder).filePath(file), drawing)) continue;
        drawing.name = QLatin1String(kOwnPrefix) + name;
        all.push_back(std::move(drawing));
    }
    std::stable_sort(all.begin(), all.end(),
                     [](const Drawing& a, const Drawing& b) { return a.title.compare(b.title, Qt::CaseInsensitive) < 0; });
    return all;
}

bool saveOwnDrawing(Drawing& drawing, const QString& name)
{
    const QString path = ownContourFile(name);
    if (path.isEmpty() || !QDir().mkpath(ownContourFolder())) return false;
    if (!saveDrawing(drawing, path)) return false;
    drawing.name = QLatin1String(kOwnPrefix) + name;
    return true;
}

bool deleteOwnDrawing(const QString& name)
{
    const QString path = ownContourFile(name);
    if (path.isEmpty() || !QFile::remove(path)) return false;
    drawingChanged();
    return true;
}

void incrementDrawingVersion()
{
    drawingChanged();
}

std::uint64_t drawingVersion()
{
    return version();
}

bool getDrawing(const QString& ref, Drawing& drawing, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (isOwnDrawing(ref))
    {
        const QString path = ownContourFile(ref.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        Drawing own;
        if (path.isEmpty() || !loadDrawing(path, own, tooNew)) return false;
        own.name = ref;
        drawing = std::move(own);
        return true;
    }
    if (isContourFile(ref)) return loadDrawing(ref, drawing, tooNew);
    for (const Drawing& bundled : drawings())
    {
        if (bundled.name != ref) continue;
        drawing = bundled;
        return true;
    }
    return false;
}

// --- die Rechnung -------------------------------------------------------------------

std::vector<Point> sample(const QPainterPath& path, int points)
{
    std::vector<Point> result;
    if (path.isEmpty() || points < 3) return result;
    const QRectF frame = path.boundingRect();
    const double extent = std::max(frame.width(), frame.height());
    if (!(extent > 0.0)) return result;
    // Qt zerlegt Kurven mit einer festen Toleranz in den Einheiten des Pfads — fuer eine
    // kleine Zeichnung waere das grob. Also gross machen, zerlegen, zurueckrechnen.
    const double large = 8192.0 / extent;
    const QList<QPolygonF> polylines = path.toSubpathPolygons(QTransform::fromScale(large, large));
    if (polylines.isEmpty()) return result;
    QPolygonF tension = polylines.first();  // eine Kontur ist ein Zug
    if (tension.size() < 2) return result;
    if (tension.first() != tension.last()) tension.append(tension.first());

    std::vector<double> distanceSoFar(static_cast<std::size_t>(tension.size()), 0.0);
    for (qsizetype i = 1; i < tension.size(); ++i)
    {
        const QPointF d = tension.at(i) - tension.at(i - 1);
        distanceSoFar[static_cast<std::size_t>(i)] = distanceSoFar[static_cast<std::size_t>(i - 1)] + std::hypot(d.x(), d.y());
    }
    const double length = distanceSoFar.back();
    if (!(length > 0.0)) return result;
    result.reserve(static_cast<std::size_t>(points));
    std::size_t piece = 1;
    for (int n = 0; n < points; ++n)
    {
        const double target = length * n / points;
        while (piece + 1 < distanceSoFar.size() && distanceSoFar[piece] < target) ++piece;
        const double from = distanceSoFar[piece - 1];
        const double to = distanceSoFar[piece];
        const double share = to > from ? (target - from) / (to - from) : 0.0;
        const QPointF a = tension.at(static_cast<qsizetype>(piece - 1));
        const QPointF b = tension.at(static_cast<qsizetype>(piece));
        const QPointF p = a + (b - a) * share;
        result.emplace_back(p.x() / large, -p.y() / large);  // y nach oben
    }
    return result;
}

std::vector<Point> normalized(const std::vector<Point>& points)
{
    std::vector<Point> result = points;
    if (result.empty()) return result;
    Point sum{0.0, 0.0};
    for (const Point& p : result) sum += p;
    const Point center = sum / static_cast<double>(result.size());
    double largest = 0.0;
    for (Point& p : result)
    {
        p -= center;
        largest = std::max({largest, std::abs(p.real()), std::abs(p.imag())});
    }
    if (largest > 0.0)
        for (Point& p : result) p /= largest;
    return result;
}

Series series(const std::vector<Point>& points, int highest)
{
    Series result;
    const auto m = static_cast<std::int64_t>(points.size());
    if (m < 3) return result;
    Point sum{0.0, 0.0};
    for (const Point& p : points) sum += p;
    result.center = sum / static_cast<double>(m);
    // nicht mehr Harmonische, als die Punkte hergeben
    const int number = static_cast<int>(std::clamp<std::int64_t>(std::min<std::int64_t>(highest, (m - 1) / 2), 0, kHarmonicsMax));
    // e^(-2*pi*i*j/m) fuer jedes j einmal
    std::vector<Point> rotation(static_cast<std::size_t>(m));
    for (std::int64_t j = 0; j < m; ++j) rotation[static_cast<std::size_t>(j)] = std::polar(1.0, -2.0 * kPi * static_cast<double>(j) / static_cast<double>(m));
    result.plus.resize(static_cast<std::size_t>(number));
    result.minus.resize(static_cast<std::size_t>(number));
    for (int k = 1; k <= number; ++k)
    {
        Point before{0.0, 0.0};
        Point backward{0.0, 0.0};
        std::int64_t j = 0;
        for (std::int64_t n = 0; n < m; ++n)
        {
            const Point& d = rotation[static_cast<std::size_t>(j)];
            before += points[static_cast<std::size_t>(n)] * d;
            backward += points[static_cast<std::size_t>(n)] * std::conj(d);
            j += k;
            if (j >= m) j -= m;
        }
        result.plus[static_cast<std::size_t>(k - 1)] = before / static_cast<double>(m);
        result.minus[static_cast<std::size_t>(k - 1)] = backward / static_cast<double>(m);
    }
    return result;
}

double weight(double harmonics, int k)
{
    return std::clamp(harmonics - static_cast<double>(k) + 1.0, 0.0, 1.0);
}

Point value(const Series& series, double roundTrip, double harmonics, bool withCenter)
{
    Point sum = withCenter ? series.center : Point{0.0, 0.0};
    const Point rotation = std::polar(1.0, 2.0 * kPi * roundTrip);
    Point phasor{1.0, 0.0};
    for (int k = 1; k <= series.harmonics(); ++k)
    {
        const double g = weight(harmonics, k);
        if (g <= 0.0) break;
        phasor *= rotation;
        const auto slot = static_cast<std::size_t>(k - 1);
        sum += g * (series.plus[slot] * phasor + series.minus[slot] * std::conj(phasor));
    }
    return sum;
}

std::vector<Point> outline(const Series& series, double harmonics, int points, bool withCenter)
{
    std::vector<Point> result;
    if (points < 1) return result;
    result.reserve(static_cast<std::size_t>(points));
    for (int n = 0; n < points; ++n) result.push_back(value(series, static_cast<double>(n) / points, harmonics, withCenter));
    return result;
}

}  // namespace lumi::shape
