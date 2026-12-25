/**
 * @file test_ShapeTone.cpp
 * @brief Sound from a shape, stage 19c: the shape as the oscillation of a layer
 *        (shape/ToneShape.hpp, loop/Instrument.hpp; docs/audio/Shape_Konzept.md
 *        §5, §9, §12; decisions by Patrik S121: T1 a, T2 a)
 *
 * Without audio and without engine: tones are computed and measured by their
 * partials. The test reads the bundled shapes from `asset/contours` (from the
 * working folder — start the test exe from the project root).
 * The last case only measures and reports numbers: the compute time and the edge of the
 * jump with several contours. `LUMIVIZ_19C_WAV=<folder>` writes listening samples
 * there.
 */

#include <doctest.h>

#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "shape/Contour.hpp"
#include "shape/ToneShape.hpp"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainterPath>
#include <QString>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <functional>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace shape = lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kRate = 44100;
constexpr double kLevel = 0.5;  ///< the headroom of every computed oscillation (Instrument.cpp)
constexpr int kA2 = 45;         ///< 110 Hz

/// An instrument with a shape layer that is fully there at once and stays that way.
Instrument shapeInstrument(const char* shape, const std::function<void(Layer&)>& change = {})
{
    Instrument instrument;
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::Shape;
    s.shape = QString::fromLatin1(shape);
    s.attackMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 5.0;
    if (change) change(s);
    return instrument;
}

std::vector<float> tone(const Instrument& instrument, int height = kA2, double durationMs = 600.0)
{
    return renderTone(instrument, height, durationMs, kRate).data;
}

/// A window of whole oscillations, from 100 ms: [from, to) in samples.
struct Window
{
    std::int64_t from = 0;
    std::int64_t to = 0;
};
Window window(double hz, int oscillations = 40, double fromMs = 100.0)
{
    Window f;
    f.from = std::llround(fromMs * kRate / 1000.0);
    f.to = f.from + std::llround(oscillations * kRate / hz);
    return f;
}

/// The strength of the k-th partial of one side in the window.
double strength(const std::vector<float>& data, int side, double hz, int k, const Window& f)
{
    REQUIRE(static_cast<std::int64_t>(data.size() / 2) >= f.to);
    std::complex<double> sum{0.0, 0.0};
    for (std::int64_t t = f.from; t < f.to; ++t)
        sum += static_cast<double>(data[static_cast<std::size_t>(2 * t + side)]) *
                 std::polar(1.0, -2.0 * kPi * k * hz * static_cast<double>(t) / kRate);
    return 2.0 * std::abs(sum) / static_cast<double>(f.to - f.from);
}

double peak(const std::vector<float>& data, const Window& f, int side = 0)
{
    double largest = 0.0;
    for (std::int64_t t = f.from; t < f.to; ++t)
        largest = std::max(largest, std::abs(static_cast<double>(data[static_cast<std::size_t>(2 * t + side)])));
    return largest;
}

double largestDifference(const std::vector<float>& a, const std::vector<float>& b)
{
    REQUIRE(a.size() == b.size());
    double largest = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) largest = std::max(largest, std::abs(static_cast<double>(a[i]) - b[i]));
    return largest;
}

QPainterPath square(double left, double top, double edge)
{
    QPainterPath filePath;
    filePath.moveTo(left, top);
    filePath.lineTo(left + edge, top);
    filePath.lineTo(left + edge, top + edge);
    filePath.lineTo(left, top + edge);
    filePath.closeSubpath();
    return filePath;
}

/// A fixed amount of computing work against which a measurement can be compared (S106).
double clockProbeMs()
{
    const auto start = std::chrono::steady_clock::now();
    volatile double sum = 0.0;
    for (int i = 1; i <= 4'000'000; ++i) sum = sum + std::sqrt(static_cast<double>(i));
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

TEST_CASE("Shape tone: a circle is a pure sine — with Stereo XY left and right offset by a quarter")
{
    const double hz = toneHz(kA2);
    const Window f = window(hz);
    const std::vector<float> mono = tone(shapeInstrument("circle"));
    REQUIRE(!mono.empty());
    CHECK(strength(mono, 0, hz, 1, f) == doctest::Approx(kLevel).epsilon(0.01));
    for (const int k : {2, 3, 4, 5, 8, 16}) CHECK(strength(mono, 0, hz, k, f) < 0.002);
    // without Stereo XY the sides are equal
    for (std::size_t i = 0; i + 1 < mono.size(); i += 2) REQUIRE(mono[i] == mono[i + 1]);

    const std::vector<float> xy = tone(shapeInstrument("circle", [](Layer& s) { s.stereoXY = true; }));
    CHECK(strength(xy, 0, hz, 1, f) == doctest::Approx(kLevel).epsilon(0.01));
    CHECK(strength(xy, 1, hz, 1, f) == doctest::Approx(kLevel).epsilon(0.01));
    // left cosine, right sine: the sum of the squares stands still
    for (std::int64_t t = f.from; t < f.to; t += 7)
    {
        const double l = xy[static_cast<std::size_t>(2 * t)];
        const double r = xy[static_cast<std::size_t>(2 * t + 1)];
        REQUIRE(l * l + r * r == doctest::Approx(kLevel * kLevel).epsilon(0.02));
    }
}

TEST_CASE("Shape tone: above Harmonics and above the band limit there is nothing; no DC component")
{
    const double hz = toneHz(kA2);
    const Window f = window(hz);
    const std::vector<float> eight = tone(shapeInstrument("square", [](Layer& s) { s.harmonics = 8.0; }));
    CHECK(strength(eight, 0, hz, 1, f) > 0.2);
    CHECK(strength(eight, 0, hz, 7, f) > 0.002);
    for (int k = 9; k <= 40; ++k)
    {
        CAPTURE(k);
        CHECK(strength(eight, 0, hz, k, f) < 0.002);
    }
    double sum = 0.0;
    for (std::int64_t t = f.from; t < f.to; ++t) sum += eight[static_cast<std::size_t>(2 * t)];
    CHECK(std::abs(sum / static_cast<double>(f.to - f.from)) < 0.001);

    // a high note gets fewer by itself: at C7 (2093 Hz) the rate carries nine partials
    const int c7 = 96;
    const double high = toneHz(c7);
    const Window fHigh = window(high, 400);
    const std::vector<float> many = tone(shapeInstrument("square", [](Layer& s) { s.harmonics = 64.0; }), c7);
    CHECK(strength(many, 0, high, 1, fHigh) > 0.2);
    CHECK(strength(many, 0, high, 7, fHigh) > 0.002);
    CHECK(strength(many, 0, high, 10, fHigh) < 0.002);  // 20.9 kHz: could still be represented but is left out
}

TEST_CASE("Shape tone: Angle rotates the shape — Start and Reverse do not change the strength of the partials")
{
    const double hz = toneHz(kA2);
    const Window f = window(hz);
    const auto heart = [](const std::function<void(Layer&)>& change) {
        return tone(shapeInstrument("heart", [&](Layer& s) {
            s.harmonics = 16.0;
            change(s);
        }));
    };
    const std::vector<float> null = heart([](Layer&) {});
    // 180 degrees: the same with opposite sign
    const std::vector<float> half = heart([](Layer& s) { s.angleDegrees = 180.0; });
    REQUIRE(half.size() == null.size());
    for (std::size_t i = 0; i < null.size(); ++i) REQUIRE(half[i] == doctest::Approx(-null[i]).epsilon(1.0e-4).scale(1.0));
    // 90 degrees without Stereo XY is the y motion — the right side of Stereo XY at 0 degrees (T2 a)
    const std::vector<float> quarter = heart([](Layer& s) { s.angleDegrees = 90.0; });
    const std::vector<float> xy = heart([](Layer& s) { s.stereoXY = true; });
    for (std::size_t i = 0; i + 1 < xy.size(); i += 2)
    {
        REQUIRE(xy[i] == doctest::Approx(null[i]).epsilon(1.0e-4).scale(1.0));
        REQUIRE(quarter[i] == doctest::Approx(xy[i + 1]).epsilon(1.0e-4).scale(1.0));
    }
    // with Stereo XY, Angle rotates the image: at 90 degrees the left plays what the right played
    const std::vector<float> xyQuarter = heart([](Layer& s) {
        s.stereoXY = true;
        s.angleDegrees = 90.0;
    });
    for (std::size_t i = 0; i + 1 < xy.size(); i += 2)
    {
        REQUIRE(xyQuarter[i] == doctest::Approx(xy[i + 1]).epsilon(1.0e-4).scale(1.0));
        REQUIRE(xyQuarter[i + 1] == doctest::Approx(-xy[i]).epsilon(1.0e-4).scale(1.0));
    }
    // Angle changes the timbre: the partials have different strengths
    CHECK(std::abs(strength(quarter, 0, hz, 2, f) - strength(null, 0, hz, 2, f)) > 0.005);

    // Start and Reverse: a different waveform, the same strengths
    const std::vector<float> later = heart([](Layer& s) { s.shapeStartPercent = 37.0; });
    const std::vector<float> back = heart([](Layer& s) { s.backward = true; });
    CHECK(largestDifference(later, null) > 0.05);
    CHECK(largestDifference(back, null) > 0.05);
    for (int k = 1; k <= 16; ++k)
    {
        CAPTURE(k);
        const double target = strength(null, 0, hz, k, f);
        CHECK(strength(later, 0, hz, k, f) == doctest::Approx(target).epsilon(0.002).scale(1.0));
        CHECK(strength(back, 0, hz, k, f) == doctest::Approx(target).epsilon(0.002).scale(1.0));
    }
}

TEST_CASE("Shape tone: Harmonics runs smoothly — and under the Harmonics envelope nothing jumps")
{
    const double hz = toneHz(kA2);
    const Window f = window(hz);
    const auto fifthPartial = [&](double harmonics) {
        return strength(tone(shapeInstrument("square", [&](Layer& s) { s.harmonics = harmonics; })), 0, hz, 5, f);
    };
    const double whole = fifthPartial(5.0);
    REQUIRE(whole > 0.005);
    CHECK(fifthPartial(4.0) < 0.001);
    CHECK(fifthPartial(4.5) == doctest::Approx(whole * 0.5).epsilon(0.02));
    CHECK(fifthPartial(4.25) == doctest::Approx(whole * 0.25).epsilon(0.04));
    CHECK(fifthPartial(7.0) == doctest::Approx(whole).epsilon(0.01));

    // The Envelope raises Harmonics: 2 + 40 times the envelope. It holds at 0.5 — there it is 22.
    const auto envelope = [](Layer& s) {
        s.attackMs = 200.0;
        s.decayMs = 100.0;
        s.hold = 0.5;
    };
    const std::vector<float> moved = tone(shapeInstrument("square", [&](Layer& s) {
                                              envelope(s);
                                              s.harmonics = 2.0;
                                              s.harmonicsEnvelope = 40.0;
                                          }),
                                          kA2, 1700.0);
    const std::vector<float> fixed = tone(shapeInstrument("square", [&](Layer& s) {
                                            envelope(s);
                                            s.harmonics = 22.0;
                                        }),
                                        kA2, 1700.0);
    const Window late = window(hz, 40, 1200.0);
    for (const int k : {1, 5, 13, 21})
    {
        CAPTURE(k);
        CHECK(strength(moved, 0, hz, k, late) == doctest::Approx(strength(fixed, 0, hz, k, late)).epsilon(0.002).scale(1.0));
    }
    CHECK(strength(moved, 0, hz, 23, late) < 0.001);
    // at the peak of the envelope more is there than while it holds: 2 + 12 times the envelope, falling
    // slowly — shortly after the peak (about 14) the 11th partial plays, late (below 9) no longer
    const std::vector<float> slow = tone(shapeInstrument("square", [](Layer& s) {
                                               s.attackMs = 200.0;
                                               s.decayMs = 1500.0;
                                               s.hold = 0.5;
                                               s.harmonics = 2.0;
                                               s.harmonicsEnvelope = 12.0;
                                           }),
                                           kA2, 1700.0);
    CHECK(strength(slow, 0, hz, 11, window(hz, 4, 205.0)) > 0.0008);
    CHECK(strength(slow, 0, hz, 11, window(hz, 40, 1250.0)) < 0.0003);
    // nothing jumps: no step from value to value is larger than in a fixed tone with 42
    const std::vector<float> full = tone(shapeInstrument("square", [](Layer& s) { s.harmonics = 42.0; }), kA2, 1700.0);
    const auto largestStep = [](const std::vector<float>& data) {
        double largest = 0.0;
        for (std::size_t i = 2; i < data.size(); i += 2)
            largest = std::max(largest, std::abs(static_cast<double>(data[i]) - data[i - 2]));
        return largest;
    };
    CHECK(largestStep(moved) <= largestStep(full) * 1.2);

    // negative: the note starts rounder and arrives at the shape
    const std::vector<float> rounder = tone(shapeInstrument("square", [&](Layer& s) {
                                              envelope(s);
                                              s.harmonics = 22.0;
                                              s.harmonicsEnvelope = -40.0;
                                          }),
                                          kA2, 1700.0);
    CHECK(strength(rounder, 0, hz, 5, late) < 0.001);  // 22 − 40 · 0,5 = 2
}

TEST_CASE("Shape tone: the level — the shape measured at the farthest point; the peak stays within bounds at every angle")
{
    // T1 a (Patrik S121): no compensation per setting; the shape is sized so that its farthest
    // point has the distance 1. The square: 0.71 at 0 degrees, 1 on the diagonal.
    const Window f = window(toneHz(kA2));
    double smallest = 9.0;
    double largest = 0.0;
    for (int degree = 0; degree < 360; degree += 15)
    {
        const double s = peak(tone(shapeInstrument("square", [&](Layer& layer) {
                                    layer.harmonics = 64.0;
                                    layer.angleDegrees = degree;
                                })),
                                f);
        smallest = std::min(smallest, s);
        largest = std::max(largest, s);
        if (degree == 0) CHECK(s == doctest::Approx(kLevel * std::sqrt(0.5)).epsilon(0.03));
    }
    CHECK(largest <= kLevel * 1.03);
    CHECK(largest >= kLevel * 0.95);
    CHECK(smallest >= kLevel * 0.68);
    // every bundled shape, with few and with many partials
    for (const char* name : {"circle", "triangle", "star", "heart"})
        for (const double harmonics : {1.0, 4.0, 64.0})
        {
            CAPTURE(name);
            CAPTURE(harmonics);
            const double s = peak(tone(shapeInstrument(name, [&](Layer& layer) { layer.harmonics = harmonics; })), f);
            CHECK(s <= kLevel * 1.05);
            CHECK(s >= kLevel * 0.4);
        }
}

TEST_CASE("Shape tone: voices; Pitch sweep and Level apply — without a shape the layer is silent")
{
    const std::vector<float> one = tone(shapeInstrument("heart"));
    const std::vector<float> two = tone(shapeInstrument("heart", [](Layer& s) {
        s.voices = 2;
        s.detuneCent = 20.0;
    }));
    CHECK(largestDifference(one, two) > 0.05);
    const std::vector<float> falling = tone(shapeInstrument("heart", [](Layer& s) { s.pitchStartHt = 12.0; }));
    CHECK(largestDifference(one, falling) > 0.05);
    const std::vector<float> soft = tone(shapeInstrument("heart", [](Layer& s) { s.loudness = 0.5; }));
    for (std::size_t i = 0; i < one.size(); i += 97) REQUIRE(soft[i] == doctest::Approx(one[i] * 0.5f).epsilon(1.0e-4).scale(1.0));
    // the same call gives the same values
    CHECK(tone(shapeInstrument("heart")) == one);

    // a shape that does not exist, none named, a contour that does not exist: silence at full length
    for (const Instrument& muted : {shapeInstrument("gibt_es_nicht"), shapeInstrument(""),
                                    shapeInstrument("heart", [](Layer& s) { s.shapeContour = 77; })})
    {
        const std::vector<float> silent = tone(muted);
        REQUIRE(silent.size() == one.size());
        CHECK(std::all_of(silent.begin(), silent.end(), [](float value) { return value == 0.0f; }));
    }
}

TEST_CASE("Shape tone: the file — version 9; there and back; an older one; one from tomorrow")
{
    CHECK(kInstrumentFormatVersion >= 9);  // the fields exist since version 9; the latest one is written (S132: 10)
    Instrument instrument = shapeInstrument("user:mein_herz", [](Layer& s) {
        s.shapeContour = 3;
        s.harmonics = 37.5;
        s.harmonicsEnvelope = -12.0;
        s.angleDegrees = 135.0;
        s.shapeStartPercent = 25.0;
        s.stereoXY = true;
        s.backward = true;
    });
    instrument.layers.push_back(Layer{});  // a sine beside it
    const QJsonObject json = asJson(instrument);
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
    REQUIRE(layers.size() == 2);
    const QJsonObject shape = layers[0].toObject();
    CHECK(shape.value(QStringLiteral("waveform")).toString() == QStringLiteral("shape"));
    CHECK(shape.value(QStringLiteral("shape")).toString() == QStringLiteral("user:mein_herz"));
    CHECK(shape.value(QStringLiteral("shapeHarmonics")).toDouble() == doctest::Approx(37.5));
    // `harmonics` alone remains the list of the overtones of the sine
    CHECK(shape.value(QStringLiteral("harmonics")).isArray());
    // a layer that plays no shape does not carry the fields
    CHECK_FALSE(layers[1].toObject().contains(QStringLiteral("shape")));
    CHECK_FALSE(layers[1].toObject().contains(QStringLiteral("shapeHarmonics")));

    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    const Layer& s = loaded.layers[0];
    CHECK(s.oscillation == Oscillation::Shape);
    CHECK(s.shape == QStringLiteral("user:mein_herz"));
    CHECK(s.shapeContour == 3);
    CHECK(s.harmonics == doctest::Approx(37.5));
    CHECK(s.harmonicsEnvelope == doctest::Approx(-12.0));
    CHECK(s.angleDegrees == doctest::Approx(135.0));
    CHECK(s.shapeStartPercent == doctest::Approx(25.0));
    CHECK(s.stereoXY);
    CHECK(s.backward);
    CHECK(loaded.layers[1] == Layer{});

    // what lies outside is brought into its limits
    QJsonObject wild = json;
    QJsonArray wildLayers = layers;
    QJsonObject wildShape = shape;
    wildShape[QStringLiteral("shapeHarmonics")] = 9999;
    wildShape[QStringLiteral("shapeHarmonicsEnvelope")] = -9999;
    wildShape[QStringLiteral("shapeAngle")] = 720;
    wildShape[QStringLiteral("shapeStart")] = -5;
    wildShape[QStringLiteral("shapeContour")] = -2;
    wildLayers[0] = wildShape;
    wild[QStringLiteral("layers")] = wildLayers;
    REQUIRE(fromJson(wild, loaded));
    CHECK(loaded.layers[0].harmonics == doctest::Approx(kShapeHarmonicsMax));
    CHECK(loaded.layers[0].harmonicsEnvelope == doctest::Approx(-kShapeEnvelopeMax));
    CHECK(loaded.layers[0].angleDegrees == doctest::Approx(360.0));
    CHECK(loaded.layers[0].shapeStartPercent == doctest::Approx(0.0));
    CHECK(loaded.layers[0].shapeContour == 0);

    // a file of version 8 does not know the fields: the defaults
    QJsonObject old = asJson(Instrument{});
    old[QStringLiteral("version")] = 8;
    REQUIRE(fromJson(old, loaded));
    CHECK(loaded.layers[0].shape.isEmpty());
    CHECK(loaded.layers[0].harmonics == doctest::Approx(Layer{}.harmonics));
    CHECK_FALSE(loaded.layers[0].stereoXY);
    // a version from tomorrow is rejected and reported
    QJsonObject tomorrow = json;
    tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool tooNew = false;
    CHECK_FALSE(fromJson(tomorrow, loaded, &tooNew));
    CHECK(tooNew);
}

TEST_CASE("Shape tone: several contours as one path — each on its own with a short jump in between")
{
    shape::Drawing drawing;
    REQUIRE(shape::getDrawing(QStringLiteral("heart_and_star"), drawing));
    REQUIRE(drawing.contours.size() == 2);

    // --- a contour by its name, all as one path, a foreign id
    const shape::ToneShape heart = shape::toneShape(drawing, 1);
    REQUIRE(heart.contours.size() == 1);
    CHECK(heart.jump == 0.0);
    CHECK(shape::toneShape(drawing, 7).empty());
    const shape::ToneShape both = shape::toneShape(drawing, 0);
    REQUIRE(both.contours.size() == 2);
    CHECK(both.jump == doctest::Approx(shape::kJumpShare));
    CHECK(both.contours[0].share + both.contours[1].share + 2.0 * both.jump == doctest::Approx(1.0));
    // with its check box off a contour in the path does not play along
    shape::Drawing without = drawing;
    without.contours[1].selected = false;
    CHECK(shape::toneShape(without, 0).contours.size() == 1);

    // --- the path of the pen: connected, inside the frame, without a DC component
    const auto checkPath = [](const shape::ToneShape& shape, double harmonics) {
        constexpr int kSteps = 200'000;
        shape::Point previous = shape::toneValue(shape, 0.0, harmonics);
        shape::Point sum{0.0, 0.0};
        double farthest = 0.0;
        double step = 0.0;
        for (int n = 1; n <= kSteps; ++n)
        {
            const shape::Point p = shape::toneValue(shape, static_cast<double>(n) / kSteps, harmonics);
            step = std::max(step, std::abs(p - previous));
            farthest = std::max(farthest, std::abs(p));
            sum += p;
            previous = p;
        }
        CHECK(step < 0.01);  // also across the jump and across the end of the revolution
        CHECK(farthest <= 1.03);
        CHECK(farthest >= 0.9);
        CHECK(std::abs(sum / static_cast<double>(kSteps)) < 0.01);
    };
    checkPath(heart, 512.0);
    checkPath(both, 512.0);
    checkPath(both, 16.0);
    // the jumps start and end on the contours
    {
        const shape::ToneContour& first = both.contours[0];
        const shape::ToneContour& second = both.contours[1];
        const shape::Point takeOff = shape::value(first.series, first.start, 64.0, true);
        const shape::Point arrival = shape::value(second.series, second.start, 64.0, true);
        CHECK(std::abs(shape::toneValue(both, first.share, 64.0) - takeOff) < 1.0e-6);
        CHECK(std::abs(shape::toneValue(both, first.share + both.jump * 0.5, 64.0) - (takeOff + arrival) * 0.5) < 1.0e-6);
        CHECK(std::abs(shape::toneValue(both, first.share + both.jump, 64.0) - arrival) < 1.0e-6);
        // the jump is made where the two come closest: shorter than a quarter of the frame
        CHECK(std::abs(arrival - takeOff) < 0.5);
    }

    // --- three contours (not tried so far): each one is entered and left at the same place
    shape::Drawing three;
    REQUIRE(three.newContour(square(0.0, 0.0, 100.0)) == 1);
    REQUIRE(three.newContour(square(150.0, 0.0, 100.0)) == 2);
    REQUIRE(three.newContour(square(150.0, 150.0, 60.0)) == 3);
    const shape::ToneShape threeShape = shape::toneShape(three, 0);
    REQUIRE(threeShape.contours.size() == 3);
    CHECK(threeShape.contours[2].share < threeShape.contours[0].share);  // the smaller one gets less of the revolution
    checkPath(threeShape, 512.0);

    // --- the layer: Contour 0 plays both, an id only the one
    const std::vector<float> filePath = tone(shapeInstrument("heart_and_star"));
    const std::vector<float> heartOnly = tone(shapeInstrument("heart_and_star", [](Layer& s) { s.shapeContour = 1; }));
    const std::vector<float> starOnly = tone(shapeInstrument("heart_and_star", [](Layer& s) { s.shapeContour = 2; }));
    const Window f = window(toneHz(kA2));
    CHECK(peak(filePath, f) > 0.2);
    CHECK(largestDifference(filePath, heartOnly) > 0.05);
    CHECK(largestDifference(heartOnly, starOnly) > 0.05);
    CHECK(peak(filePath, f) <= kLevel * 1.05);

    // --- remembered until a drawing is written
    const auto a = shape::toneShapeFor(QStringLiteral("heart"), 0);
    REQUIRE(a != nullptr);
    CHECK(shape::toneShapeFor(QStringLiteral("heart"), 0) == a);
    CHECK(shape::toneShapeFor(QStringLiteral("gibt_es_nicht"), 0) == nullptr);
    shape::forgetToneShapes();
    CHECK(shape::toneShapeFor(QStringLiteral("heart"), 0) != a);
}

TEST_CASE("Shape tone measurement: the compute time — and the edge of the jump")
{
    // --- Compute time per second of tone: the shortest of three measurements, with the clock probe beside it
    const auto measure = [](const std::string& name, const Instrument& instrument, int height) {
        double best = 1.0e30;
        double bar = 0.0;
        std::int64_t frames = 0;
        for (int run = 0; run < 3; ++run)
        {
            bar = std::max(bar, clockProbeMs());
            const auto start = std::chrono::steady_clock::now();
            frames = renderTone(instrument, height, 1000.0, kRate).frames();
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        REQUIRE(frames > 0);
        MESSAGE(name << ": " << best * kRate / static_cast<double>(frames) << " ms per second of audio (clock probe " << bar << " ms)");
    };
    (void)shape::toneShapeFor(QStringLiteral("heart"), 0);           // the preparation does not count
    (void)shape::toneShapeFor(QStringLiteral("heart_and_star"), 0);
    measure("heart, A2, 24 Harmonics", shapeInstrument("heart"), kA2);
    measure("heart, A2, 64 Harmonics", shapeInstrument("heart", [](Layer& s) { s.harmonics = 64.0; }), kA2);
    measure("heart, A1, 512 Harmonics (die Bandgrenze laesst 340)", shapeInstrument("heart", [](Layer& s) { s.harmonics = 512.0; }), 33);
    measure("heart, A2, 64 Harmonics, drei Stimmen, Stereo XY", shapeInstrument("heart", [](Layer& s) {
              s.harmonics = 64.0;
              s.voices = 3;
              s.detuneCent = 12.0;
              s.stereoXY = true;
          }),
          kA2);
    measure("heart_and_star als ein Pfad, A2, 64 Harmonics", shapeInstrument("heart_and_star", [](Layer& s) { s.harmonics = 64.0; }), kA2);
    {
        // the preparation of a shape (once, then remembered)
        shape::Drawing drawing;
        REQUIRE(shape::getDrawing(QStringLiteral("heart_and_star"), drawing));
        const auto start = std::chrono::steady_clock::now();
        const shape::ToneShape shape = shape::toneShape(drawing, 0);
        MESSAGE("preparing heart_and_star (two contours): "
                << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() << " ms");
        CHECK(shape.contours.size() == 2);
    }

    // --- the edge of the jump (B2 d): how much of the tone lies above what Harmonics allows?
    // A contour that owns a share a of the revolution reaches, with H partials, up to partial
    // H / a of the whole revolution. What lies above that comes from the jump.
    shape::Drawing drawing;
    REQUIRE(shape::getDrawing(QStringLiteral("heart_and_star"), drawing));
    const shape::ToneShape both = shape::toneShape(drawing, 0);
    const double smallestShare = std::min(both.contours[0].share, both.contours[1].share);
    for (const int height : {kA2, 69})
    {
        const double hz = toneHz(height);
        const Window f = window(hz, 40);
        for (const double harmonics : {16.0, 48.0, 160.0})
        {
            const std::vector<float> data = tone(shapeInstrument("heart_and_star", [&](Layer& s) { s.harmonics = harmonics; }), height);
            double total = 0.0;
            for (std::int64_t t = f.from; t < f.to; ++t)
            {
                const double w = data[static_cast<std::size_t>(2 * t)];
                total += w * w;
            }
            total /= static_cast<double>(f.to - f.from);
            const int limit = std::min(static_cast<int>(std::ceil(harmonics / smallestShare)) + 1,
                                        static_cast<int>(kRate / 2.0 / hz) - 1);
            double below = 0.0;
            for (int k = 1; k <= limit; ++k)
            {
                const double a = strength(data, 0, hz, k, f);
                below += a * a / 2.0;
            }
            const double rest = std::max(total - below, 1.0e-12);
            MESSAGE("one path, " << toneName(height).toStdString() << ", " << harmonics << " harmonics: above partial "
                                 << limit << " lie " << 10.0 * std::log10(rest / total) << " dB of the tone");
            CHECK(total > 0.0);
        }
    }

    // --- Listening samples
    const QString folder = qEnvironmentVariable("LUMIVIZ_19C_WAV");
    if (folder.isEmpty()) return;
    REQUIRE(QDir().mkpath(folder));
    const auto place = [&](const QString& name, const std::vector<float>& data) {
        CHECK(writeWav(QDir(folder).filePath(name + QStringLiteral(".wav")), data, kRate));
    };
    const auto soft = [](Layer& s) {
        s.attackMs = 10.0;
        s.releaseMs = 200.0;
    };
    // every shape with 4, 16 and 64 partials
    for (const char* name : {"circle", "square", "triangle", "star", "heart"})
        for (const int harmonics : {4, 16, 64})
            place(QStringLiteral("form_%1_h%2").arg(QLatin1String(name)).arg(harmonics, 2, 10, QLatin1Char('0')),
                 tone(shapeInstrument(name, [&](Layer& s) {
                         soft(s);
                         s.harmonics = harmonics;
                     }),
                     kA2, 1200.0));
    // Angle, Stereo XY
    for (const int degree : {0, 45, 90})
        place(QStringLiteral("heart_angle_%1").arg(degree, 2, 10, QLatin1Char('0')), tone(shapeInstrument("heart", [&](Layer& s) {
                                                                                          soft(s);
                                                                                          s.angleDegrees = degree;
                                                                                      }),
                                                                                      kA2, 1200.0));
    place(QStringLiteral("heart_stereo_xy"), tone(shapeInstrument("heart", [&](Layer& s) {
                                                    soft(s);
                                                    s.stereoXY = true;
                                                }),
                                                kA2, 1200.0));
    // Harmonics envelope: open and closed
    const auto longEnvelope = [](Layer& s) {
        s.attackMs = 600.0;
        s.decayMs = 1500.0;
        s.hold = 0.3;
        s.releaseMs = 300.0;
    };
    place(QStringLiteral("star_envelope_opens"), tone(shapeInstrument("star", [&](Layer& s) {
                                                        longEnvelope(s);
                                                        s.harmonics = 2.0;
                                                        s.harmonicsEnvelope = 60.0;
                                                    }),
                                                    kA2, 2500.0));
    place(QStringLiteral("star_envelope_closes"), tone(shapeInstrument("star", [&](Layer& s) {
                                                         longEnvelope(s);
                                                         s.harmonics = 62.0;
                                                         s.harmonicsEnvelope = -60.0;
                                                     }),
                                                     kA2, 2500.0));
    // the edge of the jump: one path against the contours individually
    for (const int harmonics : {16, 48, 160})
    {
        place(QStringLiteral("onepath_h%1").arg(harmonics, 3, 10, QLatin1Char('0')),
             tone(shapeInstrument("heart_and_star", [&](Layer& s) {
                     soft(s);
                     s.harmonics = harmonics;
                 }),
                 kA2, 1500.0));
        place(QStringLiteral("onepath_h%1_a4").arg(harmonics, 3, 10, QLatin1Char('0')),
             tone(shapeInstrument("heart_and_star", [&](Layer& s) {
                     soft(s);
                     s.harmonics = harmonics;
                 }),
                 69, 1500.0));
    }
    place(QStringLiteral("onepath_only_heart_h48"), tone(shapeInstrument("heart_and_star", [&](Layer& s) {
                                                           soft(s);
                                                           s.harmonics = 48.0;
                                                           s.shapeContour = 1;
                                                       }),
                                                       kA2, 1500.0));
    // Damping corners (open, §5): the same shape with and without Lanczos factors — computed by hand
    // here, the sound generator does not damp
    for (const char* name : {"square", "star"})
    {
        shape::Drawing z;
        REQUIRE(shape::getDrawing(QString::fromLatin1(name), z));
        const shape::ToneShape shape = shape::toneShape(z, 0);
        REQUIRE(shape.contours.size() == 1);
        for (const int harmonics : {8, 24})
        {
            shape::Series damped = shape.contours[0].series;
            for (int k = 1; k <= harmonics; ++k)
            {
                const double x = kPi * k / (harmonics + 1.0);
                const double factor = std::sin(x) / x;
                damped.plus[static_cast<std::size_t>(k - 1)] *= factor;
                damped.minus[static_cast<std::size_t>(k - 1)] *= factor;
            }
            const double hz = toneHz(kA2);
            const std::int64_t frames = std::llround(1.2 * kRate);
            for (const bool damp : {false, true})
            {
                std::vector<float> data(static_cast<std::size_t>(2 * frames), 0.0f);
                for (std::int64_t t = 0; t < frames; ++t)
                {
                    const double fade = std::min({1.0, static_cast<double>(t) / 441.0, static_cast<double>(frames - 1 - t) / 4410.0});
                    const shape::Point p = shape::value(damp ? damped : shape.contours[0].series,
                                                       hz * static_cast<double>(t) / kRate, harmonics);
                    const auto w = static_cast<float>(p.real() * kLevel * fade);
                    data[static_cast<std::size_t>(2 * t)] = w;
                    data[static_cast<std::size_t>(2 * t + 1)] = w;
                }
                place(QStringLiteral("corners_%1_h%2_%3")
                         .arg(QLatin1String(name))
                         .arg(harmonics, 2, 10, QLatin1Char('0'))
                         .arg(damp ? QStringLiteral("damped") : QStringLiteral("plain")),
                     data);
            }
        }
    }
    MESSAGE("listening samples: " << folder.toStdString());
}
