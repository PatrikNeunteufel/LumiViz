#include "loop/BridgeTone.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kHammerKraftBezug, kSchalldruckBezug
#include "loop/ToneState.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <map>
#include <memory>
#include <utility>

namespace lumi::loop
{

namespace
{

using Spektrum = std::vector<std::complex<double>>;

/// Die Antwort eines Stegpunkts im Spektrum, links und rechts.
struct Punktantwort
{
    Spektrum seite[2];
};

}  // namespace

StegTon rechneStegTon(const core_models::ToneCore& kern, core_models::ToneJob auftrag, const BodenImKlang& boden, std::int64_t hoechstens, bool bisZurGrenze)
{
    StegTon ton;
    const int rate = static_cast<int>(auftrag.rate);
    if (hoechstens <= 0 || rate <= 0 || auftrag.notes.empty()) return ton;
    const std::int64_t notenEnde = auftrag.notes.front().end;
    const std::int64_t vor = static_cast<std::int64_t>(bodenVorlauf(rate));
    const std::int64_t block = std::max<std::int64_t>(1, std::llround(kStegTonBlockS * rate));

    const std::unique_ptr<core_models::BridgeCalculation> lauf = kern.beginAtBridge(auftrag);
    std::vector<core_models::BridgeForce> am;  // am Stueck, wenn der Kern nicht in Stuecken rechnet
    if (!lauf)
    {
        auftrag.frames = hoechstens + vor;
        kern.computeAtBridge(auftrag, am);
    }

    const core_models::Fft& fft = core_models::fft();
    std::size_t lang = 0;  // Laenge der Antworten mit Vorlauf
    std::size_t n = 0;
    std::map<std::pair<int, int>, std::shared_ptr<const Punktantwort>> antworten;  // je Steg und Taste
    std::vector<double> zeit;
    const auto antwortFuer = [&](int taste, int steg) -> const Punktantwort* {
        const std::pair<int, int> ort{steg, taste};
        const auto da = antworten.find(ort);
        if (da != antworten.end()) return da->second.get();
        const std::shared_ptr<const Klang> klang = taste >= 0 ? bodenAntwortFuer(boden, taste, rate, steg) : nullptr;
        if (!klang) return antworten.emplace(ort, nullptr).first->second.get();
        if (n == 0)
        {
            lang = static_cast<std::size_t>(klang->frames());
            n = core_models::powerOfTwoFrom(static_cast<std::size_t>(block) + lang - 1);
            zeit.assign(n, 0.0);
        }
        auto p = std::make_shared<Punktantwort>();
        for (std::size_t s = 0; s < 2; ++s)
        {
            std::fill(zeit.begin(), zeit.end(), 0.0);
            for (std::size_t i = 0; i < lang; ++i) zeit[i] = klang->daten[2 * i + s];
            p->seite[s].resize(n / 2 + 1);
            fft.forward(zeit, p->seite[s]);
        }
        return antworten.emplace(ort, std::move(p)).first->second.get();
    };

    // der Druck ab dem Vorlauf der Antwort; was davor faellt, faellt weg (VB1 a)
    std::vector<double> druck[2];
    std::int64_t fertig = 0;       // so viele Frames des Tons stehen fest
    std::int64_t gerechnet = 0;    // so viele Frames Kraft
    const std::int64_t fenster = std::max<std::int64_t>(2, std::llround(kStegTonFensterS * rate));
    const std::int64_t schritt = fenster / 2;
    std::int64_t naechstes = 0;    // Beginn des naechsten Fensters
    double lautestes = 0.0;
    std::int64_t ende = hoechstens;
    const double skala = core_models::hammer::kHammerForceReference / core_models::hammer::kSoundPressureReference;
    const double tief = std::pow(10.0, -kStegTonTiefDb / 10.0);

    while (fertig < hoechstens && ende == hoechstens)
    {
        std::vector<core_models::BridgeForce> stueck;
        if (lauf)
            lauf->advance(block, stueck);
        else
            for (const core_models::BridgeForce& k : am)
            {
                core_models::BridgeForce s;
                s.key = k.key;
                s.bridge = k.bridge;
                s.force.assign(static_cast<std::size_t>(block), 0.0f);
                for (std::int64_t i = 0; i < block && gerechnet + i < static_cast<std::int64_t>(k.force.size()); ++i)
                    s.force[static_cast<std::size_t>(i)] = k.force[static_cast<std::size_t>(gerechnet + i)];
                stueck.push_back(std::move(s));
            }
        ton.punkte = static_cast<int>(stueck.size());
        for (const core_models::BridgeForce& k : stueck) (void)antwortFuer(k.key, k.bridge);
        const std::size_t hinten = n == 0 ? static_cast<std::size_t>(block) : static_cast<std::size_t>(block) + lang - 1;
        for (auto& d : druck) d.resize(static_cast<std::size_t>(gerechnet) + hinten, 0.0);
        if (n > 0)
        {
            Spektrum summe[2] = {Spektrum(n / 2 + 1), Spektrum(n / 2 + 1)}, f(n / 2 + 1);
            for (const core_models::BridgeForce& k : stueck)
            {
                const Punktantwort* a = antwortFuer(k.key, k.bridge);
                if (a == nullptr) continue;  // ohne Stegpunkt im Koerper: kein Weg zum Hoerort
                std::fill(zeit.begin(), zeit.end(), 0.0);
                for (std::size_t i = 0; i < k.force.size(); ++i) zeit[i] = static_cast<double>(k.force[i]) * skala;
                fft.forward(zeit, f);
                for (std::size_t s = 0; s < 2; ++s)
                    for (std::size_t q = 0; q < f.size(); ++q) summe[s][q] += f[q] * a->seite[s][q];
            }
            for (std::size_t s = 0; s < 2; ++s)
            {
                fft.backward(summe[s], zeit);
                for (std::size_t i = 0; i < hinten; ++i) druck[s][static_cast<std::size_t>(gerechnet) + i] += zeit[i];
            }
        }
        gerechnet += block;
        // LS1 a: der Stand gegen die obere Grenze des Tons; ist der Auftrag abgebrochen, gilt der Ton nicht mehr
        meldeTonAnteil(static_cast<double>(gerechnet) / static_cast<double>(hoechstens + vor));
        if (tonAbgebrochen()) return StegTon{};
        // Der Druck des Frames t steht an t + vor; fest ist er, wenn alle Kraft bis dorthin gerechnet ist
        fertig = std::min(hoechstens, gerechnet - vor);
        while (!bisZurGrenze && naechstes + fenster <= fertig)
        {
            double leistung = 0.0;
            for (std::int64_t i = naechstes + vor; i < naechstes + vor + fenster; ++i)
                for (const auto& d : druck) leistung += d[static_cast<std::size_t>(i)] * d[static_cast<std::size_t>(i)];
            lautestes = std::max(lautestes, leistung);
            if (naechstes >= notenEnde && leistung <= lautestes * tief)
            {
                ende = naechstes + fenster;
                ton.still = true;
                break;
            }
            naechstes += schritt;
        }
        if (n == 0) break;  // kein Stegpunkt mit Antwort: still
    }
    if (n == 0) return ton;

    const std::int64_t frames = std::min(ende, hoechstens);
    ton.stereo.assign(static_cast<std::size_t>(2 * frames), 0.0f);
    const std::int64_t blende = std::min(frames, std::max<std::int64_t>(1, std::llround(kStegTonBlendeS * rate)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        const std::int64_t rest = frames - 1 - i;
        const double g = rest < blende ? static_cast<double>(rest) / static_cast<double>(blende) : 1.0;
        for (std::size_t s = 0; s < 2; ++s)
            ton.stereo[static_cast<std::size_t>(2 * i) + s] = static_cast<float>(druck[s][static_cast<std::size_t>(i + vor)] * g);
    }
    return ton;
}

}  // namespace lumi::loop
