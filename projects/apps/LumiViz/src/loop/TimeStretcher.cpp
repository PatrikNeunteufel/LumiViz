/**
 * @file Dehner.cpp
 * @brief Loop: Dauer und Tonhoehe mit Signalsmith Stretch (Stufe 15f, S169)
 */

#include "loop/TimeStretcher.hpp"

#include "loop/PYin.hpp"
#include "loop/Psola.hpp"

#include <signalsmith-stretch.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace lumi::loop
{

namespace
{

/// Der Samen der Zufallszahlen (von Claude gesetzt): Stretch verteilt die Zeit je Band ein
/// wenig zufaellig. Fest, damit derselbe Klang immer gleich gerechnet wird (Tonspeicher, Freeze).
constexpr long kSamen = 0x4C756D69;  // „Lumi"

/// Zwei Kanaele als Zeiger, ab einer Stelle — so liest und schreibt Stretch (`kanal[c][i]`).
struct Kanaele
{
    float* links = nullptr;
    float* rechts = nullptr;
    float* operator[](int c) const { return c == 0 ? links : rechts; }
};

/// Signalsmith Stretch (externals/signalsmith-stretch, WV6 a): fuer jedes Material, *General*.
/// Fuer ein Stueck fester Laenge wie im README der Bibliothek: am Anfang `seek` mit
/// `inputLatency()` Abtastwerten, am Ende `inputLatency()` Stille und `flush`; das Ergebnis traegt
/// `outputLatency()` Vorlauf, der wegfaellt.
/// Mit `formanten` haelt Stretch die Huelle des Spektrums fest (`setFormantFactor(1, true)`,
/// Grundton fuer die Huelle je Block aus pYIN, `setFormantBase`) — der Gegenkandidat zu PSOLA im
/// Pruefstein 15h.
class DehnerSignalsmith final : public Dehner
{
public:
    explicit DehnerSignalsmith(bool formanten = false) : m_formanten(formanten) {}

    [[nodiscard]] std::string name() const override
    {
        return m_formanten ? "Signalsmith Stretch 1.4.0, formants kept" : "Signalsmith Stretch 1.4.0";
    }
    [[nodiscard]] bool behaeltFormanten() const override { return m_formanten; }

    [[nodiscard]] std::vector<float> compute(const std::vector<float>& stereo, int rate, std::int64_t ausFrames,
                                            const std::function<double(std::int64_t)>& halbtoene,
                                            const std::function<double(double)>& karte) const override
    {
        if (ausFrames <= 0 || rate <= 0) return {};
        std::vector<float> ergebnis(static_cast<std::size_t>(2 * ausFrames), 0.0f);
        const auto n = static_cast<std::int64_t>(stereo.size() / 2);
        if (n == 0) return ergebnis;

        signalsmith::stretch::SignalsmithStretch<float, std::mt19937> stretch(kSamen);
        stretch.presetDefault(2, static_cast<float>(rate));
        if (m_formanten) stretch.setFormantFactor(1.0f, true);
        const std::int64_t ein = stretch.inputLatency();
        const std::int64_t aus = stretch.outputLatency();

        // getrennt nach Kanaelen, hinten Stille: `ein` Abtastwerte, damit die Rechnung das Ende
        // erreicht — und bei einem Klang kuerzer als `ein` so viel, dass `seek` `ein` lesen kann
        const std::int64_t alle = std::max(n, ein) + ein;
        std::vector<float> links(static_cast<std::size_t>(alle), 0.0f);
        std::vector<float> rechts(static_cast<std::size_t>(alle), 0.0f);
        for (std::int64_t i = 0; i < n; ++i)
        {
            links[static_cast<std::size_t>(i)] = stereo[static_cast<std::size_t>(2 * i)];
            rechts[static_cast<std::size_t>(i)] = stereo[static_cast<std::size_t>(2 * i + 1)];
        }
        std::vector<float> ausLinks(static_cast<std::size_t>(ausFrames + aus), 0.0f);
        std::vector<float> ausRechts(static_cast<std::size_t>(ausFrames + aus), 0.0f);

        const double verhaeltnis = static_cast<double>(n) / static_cast<double>(ausFrames);
        // die Stelle der Eingabe unter Abtastwert o des Ergebnisses; ohne Karte genau `o * verhaeltnis` (SPT3-1 a)
        const auto eingabeBei = [&](std::int64_t o) {
            return karte ? karte(static_cast<double>(o)) : static_cast<double>(o) * verhaeltnis;
        };
        const double erstes = karte ? (karte(static_cast<double>(std::min<std::int64_t>(kDehnerBlock, ausFrames))) - karte(0.0)) /
                                          static_cast<double>(std::min<std::int64_t>(kDehnerBlock, ausFrames))
                                    : verhaeltnis;
        stretch.seek(Kanaele{links.data(), rechts.data()}, static_cast<int>(ein), erstes);
        // die Stelle der Eingabe, bis zu der gelesen ist: nach `seek` steht die Rechnung am Anfang
        // des Klangs, gelesen sind seine ersten `ein` Abtastwerte; `process` liest danach genau n
        const std::int64_t anfang = ein;
        std::int64_t gelesen = anfang;
        double tonhoehe = std::nan("");
        // mit Formanterhalt: der Grundton fuer die Huelle aus pYIN statt der eigenen Schaetzung von
        // Stretch (die bei tiefen Stimmen eine Oktave daneben lag, Pruefstein 15h)
        const Tonhoehenverlauf verlauf = m_formanten ? messeTonhoehenverlauf(stereo, rate) : Tonhoehenverlauf{};
        double grundton = std::nan("");
        for (std::int64_t k = 0; k < ausFrames; k += kDehnerBlock)
        {
            const std::int64_t block = std::min<std::int64_t>(kDehnerBlock, ausFrames - k);
            if (m_formanten && verlauf.schritt > 0 && !verlauf.hz.empty())
            {
                const auto rahmen = std::clamp<std::int64_t>(
                    std::llround(eingabeBei(k + block / 2) / verlauf.schritt), 0,
                    static_cast<std::int64_t>(verlauf.hz.size()) - 1);
                const double hz = verlauf.hz[static_cast<std::size_t>(rahmen)];  // 0 = stumm: Stretch schaetzt selbst
                if (!(hz == grundton))
                {
                    // in Bruchteilen der Abtastrate wie alle Frequenzen von Stretch (`stft.freqToBin`)
                    stretch.setFormantBase(static_cast<float>(hz / rate));
                    grundton = hz;
                }
            }
            // die Tonhoehe gilt an der Stelle, die gerade gerechnet wird — `aus` vor der Ausgabe,
            // also genau bei Abtastwert k des Ergebnisses
            const double ht = halbtoene ? halbtoene(k + block / 2) : 0.0;
            if (!(ht == tonhoehe))
            {
                stretch.setTransposeSemitones(static_cast<float>(ht));
                tonhoehe = ht;
            }
            const std::int64_t bis = anfang + std::llround(eingabeBei(k + block));
            const std::int64_t lies = std::max<std::int64_t>(0, bis - gelesen);
            stretch.process(Kanaele{links.data() + gelesen, rechts.data() + gelesen}, static_cast<int>(lies),
                            Kanaele{ausLinks.data() + k, ausRechts.data() + k}, static_cast<int>(block));
            gelesen += lies;
        }
        stretch.flush(Kanaele{ausLinks.data() + ausFrames, ausRechts.data() + ausFrames}, static_cast<int>(aus));

        for (std::int64_t k = 0; k < ausFrames; ++k)
        {
            ergebnis[static_cast<std::size_t>(2 * k)] = ausLinks[static_cast<std::size_t>(k + aus)];
            ergebnis[static_cast<std::size_t>(2 * k + 1)] = ausRechts[static_cast<std::size_t>(k + aus)];
        }
        return ergebnis;
    }

private:
    bool m_formanten = false;
};

}  // namespace

std::vector<std::unique_ptr<Dehner>> dehnerUmsetzungen()
{
    std::vector<std::unique_ptr<Dehner>> alle;
    alle.push_back(std::make_unique<DehnerSignalsmith>());
    alle.push_back(dehnerPsola());
    return alle;
}

std::unique_ptr<Dehner> dehnerSignalsmithFormanten()
{
    return std::make_unique<DehnerSignalsmith>(true);
}

const Dehner& dehner()
{
    static const DehnerSignalsmith vorgabe;
    return vorgabe;
}

const Dehner& dehnerStimme()
{
    static const std::unique_ptr<Dehner> stimme = dehnerPsola();
    return *stimme;
}

}  // namespace lumi::loop
