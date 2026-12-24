#include "loop/Boden.hpp"

#include "loop/Einmal.hpp"

#include "InstrumentBody/Response.hpp"
#include "InstrumentBody/BodyAtBridge.hpp"
#include "InstrumentBody/StringLoad.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kHammerKraftBezug, kSchalldruckBezug
#include "loop/Instrument.hpp"
#include "loop/Koerper.hpp"
#include "loop/KoerperBauplan.hpp"
#include "loop/Tonspeicher.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace lumi::loop
{

std::vector<body::ModeInBody> alleModen(const body::Body& koerper)
{
    std::vector<body::ModeInBody> alle = koerper.modes;
    for (body::ModeInBody& m : body::drawModes(koerper.statistics, koerper.mainPoints())) alle.push_back(std::move(m));
    return alle;
}

int stegpunktVon(const body::Body& koerper, int taste, int steg)
{
    for (std::size_t j = 0; j < koerper.bridgeKeys.size(); ++j)
        if (koerper.bridgeKeys[j] == taste && koerper.bridgeOf(j) == steg) return static_cast<int>(j);
    return -1;
}

std::size_t bodenVorlauf(int rate)
{
    return static_cast<std::size_t>(std::llround(kBodenVorlaufS * rate));
}

std::vector<double> bodenAntwort(const std::vector<body::ModeInBody>& moden, std::size_t stegpunkt,
                                 std::size_t hoerort, int rate, double laengeS, const core_models::Fft& umsetzung)
{
    const auto frames = static_cast<std::size_t>(std::ceil(laengeS * rate));
    if (frames == 0) return {};
    const std::size_t vor = bodenVorlauf(rate);
    const std::size_t n = core_models::powerOfTwoFrom(frames + vor);
    const std::vector<std::complex<double>> h = body::responseSpectrum(moden, stegpunkt, hoerort, rate, n);
    std::vector<double> zeit(n);
    umsetzung.backward(h, zeit);
    // die periodische Antwort: was vor t = 0 liegt, steht an ihrem Ende (VB1 a)
    std::vector<double> antwort(vor + frames);
    std::copy(zeit.end() - static_cast<std::ptrdiff_t>(vor), zeit.end(), antwort.begin());
    std::copy_n(zeit.begin(), frames, antwort.begin() + static_cast<std::ptrdiff_t>(vor));
    return antwort;
}

std::vector<double> schalldruck(std::span<const float> kraft, std::span<const double> antwort, int rate, const core_models::Fft& umsetzung)
{
    std::vector<double> f(kraft.size());
    for (std::size_t i = 0; i < kraft.size(); ++i) f[i] = static_cast<double>(kraft[i]) * core_models::hammer::kHammerForceReference;
    std::vector<double> p = core_models::convolve(umsetzung, f, antwort);
    const std::size_t vor = std::min(bodenVorlauf(rate), p.size());
    p.erase(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(vor));
    return p;
}

namespace
{

/// Der Hoerort dieses Namens, sonst `ersatz` (in den Grenzen der vorhandenen).
int hoerortNamens(const body::Body& koerper, const char* name, int ersatz)
{
    for (std::size_t h = 0; h < koerper.listeningPoints.size(); ++h)
        if (koerper.listeningPoints[h] == name) return static_cast<int>(h);
    return std::min(ersatz, static_cast<int>(koerper.listeningPoints.size()) - 1);
}

std::shared_ptr<const BodenImKlang> ladeBoden(const QString& pfad)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return nullptr;
    const QByteArray inhalt = datei.readAll();
    QJsonParseError fehler;
    const QJsonDocument doc = QJsonDocument::fromJson(inhalt, &fehler);
    if (fehler.error != QJsonParseError::NoError || !doc.isObject()) return nullptr;
    auto boden = std::make_shared<BodenImKlang>();
    if (!ausJson(doc.object(), boden->koerper) || boden->koerper.listeningPoints.empty()) return nullptr;
    boden->moden = alleModen(boden->koerper);
    boden->laengeS = body::responseLengthS(boden->moden);
    boden->abdruck = QString::fromLatin1(QCryptographicHash::hash(inhalt, QCryptographicHash::Sha256).toHex());
    boden->links = hoerortNamens(boden->koerper, "left", 0);
    boden->rechts = hoerortNamens(boden->koerper, "right", 1);
    boden->steg = std::make_shared<const core_models::Bridge>(body::bridgeFrom(boden->koerper));
    return boden;
}

}  // namespace

QString bodenDatei(const QString& verweis)
{
    static const QString kVorsatz = QStringLiteral("lib:");
    if (!verweis.startsWith(kVorsatz) || verweis.size() == kVorsatz.size()) return {};
    const QString ordner = mitgelieferterKoerperOrdner();
    if (ordner.isEmpty()) return {};
    return ordner + QLatin1Char('/') + verweis.mid(kVorsatz.size()) + QStringLiteral(".lvinstbody");
}

std::shared_ptr<const BodenImKlang> bodenVon(const QString& verweis)
{
    const QString pfad = bodenDatei(verweis);
    if (pfad.isEmpty()) return nullptr;

    static EinmalJe<QString, BodenImKlang> gemerkt;
    return gemerkt.hole(pfad, [&]() -> std::shared_ptr<const BodenImKlang> { return ladeBoden(pfad); });  // rund 0,1 s
}

std::shared_ptr<const BodenImKlang> bodenFuer(const Schicht& schicht)
{
    const std::shared_ptr<const BodenImKlang> blank = bodenVon(schicht.koerper);
    const core_models::CoreType* typ = blank ? core_models::cores().type(schicht.kernName.toStdString()) : nullptr;
    if (typ == nullptr || !typ->stringLoadFrom) return blank;
    const std::vector<core_models::StringLoad> last = typ->stringLoadFrom(schicht.kernWerte);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(blank->abdruck.toLatin1());
    for (const core_models::StringLoad& s : last) hash.addData(QByteArray::number(s.key) + ':' + QByteArray::number(s.impedance, 'g', 17) + ' ');
    const QString abdruck = QString::fromLatin1(hash.result().toHex());
    static EinmalJe<QString, BodenImKlang> gemerkt(16);
    return gemerkt.hole(abdruck, [&]() -> std::shared_ptr<const BodenImKlang> {
        auto boden = std::make_shared<BodenImKlang>(*blank);
        body::stringUp(boden->koerper, last);
        boden->moden = alleModen(boden->koerper);
        boden->laengeS = body::responseLengthS(boden->moden);
        boden->steg = std::make_shared<const core_models::Bridge>(body::bridgeFrom(boden->koerper));
        boden->abdruck = abdruck;
        return boden;
    });
}

std::shared_ptr<const Klang> bodenAntwortFuer(const BodenImKlang& boden, int taste, int rate, int steg)
{
    const int j = stegpunktVon(boden.koerper, taste, steg);
    if (j < 0) return nullptr;
    const QString schluessel = QStringLiteral("body:%1:%2:%3").arg(boden.abdruck).arg(taste).arg(rate) + (steg > 0 ? QStringLiteral(":b%1").arg(steg) : QString());
    if (std::shared_ptr<const Klang> da = tonspeicher().hole(schluessel)) return da;
    const auto start = std::chrono::steady_clock::now();
    const std::vector<double> links = bodenAntwort(boden.moden, static_cast<std::size_t>(j), static_cast<std::size_t>(boden.links), rate, boden.laengeS);
    const std::vector<double> rechts = bodenAntwort(boden.moden, static_cast<std::size_t>(j), static_cast<std::size_t>(boden.rechts), rate, boden.laengeS);
    auto klang = std::make_shared<Klang>();
    klang->daten.resize(2 * links.size());
    for (std::size_t i = 0; i < links.size(); ++i)
    {
        klang->daten[2 * i] = static_cast<float>(links[i]);
        klang->daten[2 * i + 1] = static_cast<float>(rechts[i]);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    tonspeicher().lege(schluessel, klang, ms);
    return klang;
}

std::int64_t bodenAusklang(const Klang& antwort, int rate)
{
    return std::max<std::int64_t>(0, antwort.frames() - 1 - static_cast<std::int64_t>(bodenVorlauf(rate)));
}

void falteMitBoden(std::span<const float> kraft, const Klang& antwort, int rate, std::vector<float>& stereo, const core_models::Fft& umsetzung)
{
    const auto lang = static_cast<std::size_t>(antwort.frames());
    const std::size_t vor = bodenVorlauf(rate);
    if (kraft.empty() || lang <= vor)
    {
        stereo.clear();
        return;
    }
    const std::size_t laenge = kraft.size() + lang - 1;  // die ganze Faltung, ab dem Vorlauf der Antwort
    const std::size_t n = core_models::powerOfTwoFrom(laenge);
    // die Kraft einmal ins Spektrum, je Seite die Antwort (FT1 a)
    std::vector<double> zeit(n, 0.0);
    for (std::size_t i = 0; i < kraft.size(); ++i) zeit[i] = static_cast<double>(kraft[i]) * core_models::hammer::kHammerForceReference;
    std::vector<std::complex<double>> f(n / 2 + 1), h(n / 2 + 1);
    umsetzung.forward(zeit, f);
    const std::size_t aus = laenge - vor;  // ab dem Beginn des Tons (VB1 a)
    stereo.assign(2 * aus, 0.0f);
    for (std::size_t seite = 0; seite < 2; ++seite)
    {
        std::fill(zeit.begin(), zeit.end(), 0.0);
        for (std::size_t i = 0; i < lang; ++i) zeit[i] = antwort.daten[2 * i + seite];
        umsetzung.forward(zeit, h);
        for (std::size_t k = 0; k < h.size(); ++k) h[k] *= f[k];
        umsetzung.backward(h, zeit);
        for (std::size_t i = 0; i < aus; ++i) stereo[2 * i + seite] = static_cast<float>(zeit[vor + i] / core_models::hammer::kSoundPressureReference);
    }
}

}  // namespace lumi::loop
