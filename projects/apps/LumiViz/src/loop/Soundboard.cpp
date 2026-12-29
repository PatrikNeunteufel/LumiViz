#include "loop/Soundboard.hpp"

#include "loop/Once.hpp"

#include "InstrumentBody/Response.hpp"
#include "InstrumentBody/BodyAtBridge.hpp"
#include "InstrumentBody/StringLoad.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kHammerForceReference, kSoundPressureReference
#include "loop/Instrument.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"
#include "loop/ToneCache.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace lumi::loop
{

std::vector<body::ModeInBody> allModes(const body::Body& body)
{
    std::vector<body::ModeInBody> all = body.modes;
    for (body::ModeInBody& m : body::drawModes(body.statistics, body.mainPoints())) all.push_back(std::move(m));
    return all;
}

int bridgePointOf(const body::Body& body, int key, int bridge)
{
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
        if (body.bridgeKeys[j] == key && body.bridgeOf(j) == bridge) return static_cast<int>(j);
    return -1;
}

std::size_t soundboardPreRoll(int rate)
{
    return static_cast<std::size_t>(std::llround(kSoundboardPreRollS * rate));
}

std::vector<double> soundboardResponse(const std::vector<body::ModeInBody>& modes, std::size_t bridgePoint,
                                 std::size_t listeningPoint, int rate, double lengthS, const core_models::Fft& implementation)
{
    const auto frames = static_cast<std::size_t>(std::ceil(lengthS * rate));
    if (frames == 0) return {};
    const std::size_t before = soundboardPreRoll(rate);
    const std::size_t n = core_models::powerOfTwoFrom(frames + before);
    const std::vector<std::complex<double>> h = body::responseSpectrum(modes, bridgePoint, listeningPoint, rate, n);
    std::vector<double> time(n);
    implementation.backward(h, time);
    // the periodic response: what lies before t = 0 is at its end (VB1 a)
    std::vector<double> response(before + frames);
    std::copy(time.end() - static_cast<std::ptrdiff_t>(before), time.end(), response.begin());
    std::copy_n(time.begin(), frames, response.begin() + static_cast<std::ptrdiff_t>(before));
    return response;
}

std::vector<double> soundPressure(std::span<const float> force, std::span<const double> response, int rate, const core_models::Fft& implementation)
{
    std::vector<double> f(force.size());
    for (std::size_t i = 0; i < force.size(); ++i) f[i] = static_cast<double>(force[i]) * core_models::hammer::kHammerForceReference;
    std::vector<double> p = core_models::convolve(implementation, f, response);
    const std::size_t before = std::min(soundboardPreRoll(rate), p.size());
    p.erase(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(before));
    return p;
}

namespace
{

/// The listening point with this name, otherwise `fallback` (within the limits of the existing ones).
int listeningPointNamed(const body::Body& body, const char* name, int fallback)
{
    for (std::size_t h = 0; h < body.listeningPoints.size(); ++h)
        if (body.listeningPoints[h] == name) return static_cast<int>(h);
    return std::min(fallback, static_cast<int>(body.listeningPoints.size()) - 1);
}

std::shared_ptr<const SoundboardInSound> loadSoundboard(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return nullptr;
    const QByteArray content = file.readAll();
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(content, &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return nullptr;
    auto noiseFloor = std::make_shared<SoundboardInSound>();
    if (!fromJson(doc.object(), noiseFloor->body) || noiseFloor->body.listeningPoints.empty()) return nullptr;
    noiseFloor->modes = allModes(noiseFloor->body);
    noiseFloor->lengthS = body::responseLengthS(noiseFloor->modes);
    noiseFloor->fingerprint = QString::fromLatin1(QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex());
    noiseFloor->left = listeningPointNamed(noiseFloor->body, "left", 0);
    noiseFloor->right = listeningPointNamed(noiseFloor->body, "right", 1);
    noiseFloor->bridge = std::make_shared<const core_models::Bridge>(body::bridgeFrom(noiseFloor->body));
    return noiseFloor;
}

}  // namespace

QString soundboardFile(const QString& link)
{
    static const QString kPrefix = QStringLiteral("lib:");
    if (!link.startsWith(kPrefix) || link.size() == kPrefix.size()) return {};
    const QString folder = bundledBodyFolder();
    if (folder.isEmpty()) return {};
    const QString name = link.mid(kPrefix.size()) + QStringLiteral(".lvinstbody");
    const QString bundled = folder + QLatin1Char('/') + name;
    if (localInstruments() && !localFolder().isEmpty() && !QFileInfo::exists(bundled))  // 36-10d
        if (const QString local = localFolder() + QStringLiteral("/instrument_bodies/") + name; QFileInfo::exists(local)) return local;
    return bundled;
}

std::shared_ptr<const SoundboardInSound> soundboardOf(const QString& link)
{
    const QString filePath = soundboardFile(link);
    if (filePath.isEmpty()) return nullptr;

    static OncePer<QString, SoundboardInSound> remembered;
    return remembered.fetch(filePath, [&]() -> std::shared_ptr<const SoundboardInSound> { return loadSoundboard(filePath); });  // around 0.1 s
}

std::shared_ptr<const SoundboardInSound> soundboardFor(const Layer& layer)
{
    const std::shared_ptr<const SoundboardInSound> blank = soundboardOf(layer.bodyRef);
    const core_models::CoreType* type = blank ? core_models::cores().type(layer.coreName.toStdString()) : nullptr;
    if (type == nullptr || !type->stringLoadFrom) return blank;
    const std::vector<core_models::StringLoad> last = type->stringLoadFrom(layer.coreValues);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(blank->fingerprint.toLatin1());
    for (const core_models::StringLoad& s : last) hash.addData(QByteArray::number(s.key) + ':' + QByteArray::number(s.impedance, 'g', 17) + ' ');
    const QString fingerprint = QString::fromLatin1(hash.result().toHex());
    static OncePer<QString, SoundboardInSound> remembered(16);
    return remembered.fetch(fingerprint, [&]() -> std::shared_ptr<const SoundboardInSound> {
        auto noiseFloor = std::make_shared<SoundboardInSound>(*blank);
        body::stringUp(noiseFloor->body, last);
        noiseFloor->modes = allModes(noiseFloor->body);
        noiseFloor->lengthS = body::responseLengthS(noiseFloor->modes);
        noiseFloor->bridge = std::make_shared<const core_models::Bridge>(body::bridgeFrom(noiseFloor->body));
        noiseFloor->fingerprint = fingerprint;
        return noiseFloor;
    });
}

std::shared_ptr<const Sound> soundboardResponseFor(const SoundboardInSound& noiseFloor, int key, int rate, int bridge)
{
    const int j = bridgePointOf(noiseFloor.body, key, bridge);
    if (j < 0) return nullptr;
    const QString fileKey = QStringLiteral("body:%1:%2:%3").arg(noiseFloor.fingerprint).arg(key).arg(rate) + (bridge > 0 ? QStringLiteral(":b%1").arg(bridge) : QString());
    if (std::shared_ptr<const Sound> present = toneCache().fetch(fileKey)) return present;
    const auto start = std::chrono::steady_clock::now();
    const std::vector<double> left = soundboardResponse(noiseFloor.modes, static_cast<std::size_t>(j), static_cast<std::size_t>(noiseFloor.left), rate, noiseFloor.lengthS);
    const std::vector<double> right = soundboardResponse(noiseFloor.modes, static_cast<std::size_t>(j), static_cast<std::size_t>(noiseFloor.right), rate, noiseFloor.lengthS);
    auto sound = std::make_shared<Sound>();
    sound->data.resize(2 * left.size());
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        sound->data[2 * i] = static_cast<float>(left[i]);
        sound->data[2 * i + 1] = static_cast<float>(right[i]);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    toneCache().store(fileKey, sound, ms);
    return sound;
}

std::int64_t soundboardReleaseTail(const Sound& response, int rate)
{
    return std::max<std::int64_t>(0, response.frames() - 1 - static_cast<std::int64_t>(soundboardPreRoll(rate)));
}

void convolveWithSoundboard(std::span<const float> force, const Sound& response, int rate, std::vector<float>& stereo, const core_models::Fft& implementation)
{
    const auto longFrames = static_cast<std::size_t>(response.frames());
    const std::size_t before = soundboardPreRoll(rate);
    if (force.empty() || longFrames <= before)
    {
        stereo.clear();
        return;
    }
    const std::size_t length = force.size() + longFrames - 1;  // the whole convolution, from the pre-roll of the response
    const std::size_t n = core_models::powerOfTwoFrom(length);
    // the force once into the spectrum, the response per side (FT1 a)
    std::vector<double> time(n, 0.0);
    for (std::size_t i = 0; i < force.size(); ++i) time[i] = static_cast<double>(force[i]) * core_models::hammer::kHammerForceReference;
    std::vector<std::complex<double>> f(n / 2 + 1), h(n / 2 + 1);
    implementation.forward(time, f);
    const std::size_t out = length - before;  // from the start of the tone (VB1 a)
    stereo.assign(2 * out, 0.0f);
    for (std::size_t side = 0; side < 2; ++side)
    {
        std::fill(time.begin(), time.end(), 0.0);
        for (std::size_t i = 0; i < longFrames; ++i) time[i] = response.data[2 * i + side];
        implementation.forward(time, h);
        for (std::size_t k = 0; k < h.size(); ++k) h[k] *= f[k];
        implementation.backward(h, time);
        for (std::size_t i = 0; i < out; ++i) stereo[2 * i + side] = static_cast<float>(time[before + i] / core_models::hammer::kSoundPressureReference);
    }
}

}  // namespace lumi::loop
