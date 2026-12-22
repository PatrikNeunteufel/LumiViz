/**
 * @file Geraeusche.cpp
 * @brief Loop: Loslass- und Pedalgeraeusche des Fluegels (S303, GR2 a)
 */

#include "loop/Geraeusche.hpp"

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Pedalplan.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

const QLatin1String kVorsatz("noise:");

// die SFZ von Salamander (Alexander Holm, CC BY 3.0)
constexpr double kLoslassenDb = -37.0;       // volume=-37
constexpr double kLoslassenJeSekunde = 2.0;  // rt_decay=2
constexpr double kLoslassenFolge = 0.82;     // amp_veltrack=82
constexpr double kPedalAbDb = -20.0;
constexpr double kPedalAufDb = -19.0;
// der Bezug auf unseren Fluegel (gemessen S303, siehe Kopf)
constexpr double kBezugDb = -3.85;
constexpr double kBezugLevel = 4.7215;

double faktorAus(const GeraeuschAuskunft& a, double db)
{
    return a.laut / kBezugLevel * std::pow(10.0, (kBezugDb + db) / 20.0);
}

}  // namespace

bool istGeraeuschKlang(const QString& klang)
{
    return klang.startsWith(kVorsatz);
}

QString geraeuschName(const QString& klang)
{
    if (!istGeraeuschKlang(klang)) return {};
    const QString name = klang.mid(kVorsatz.size());
    const bool erlaubt = std::all_of(name.begin(), name.end(), [](QChar z) {
        return (z >= QLatin1Char('a') && z <= QLatin1Char('z')) || (z >= QLatin1Char('0') && z <= QLatin1Char('9')) ||
               z == QLatin1Char('_');
    });
    return erlaubt ? name : QString();
}

std::optional<GeraeuschAuskunft> geraeuschAuskunft(const Instrument& instrument)
{
    if (!instrument.tastatur || instrument.tastatur->geraeusche == TastenGeraeusche::Keine) return std::nullopt;
    return GeraeuschAuskunft{instrument.tastatur->geraeusche, std::clamp(instrument.laut, 0.0, kInstrumentLautMax)};
}

double loslassFaktor(const GeraeuschAuskunft& auskunft, double laut, double haltenS)
{
    if (laut <= 0.0) return 0.0;
    return faktorAus(auskunft, kLoslassenDb - kLoslassenJeSekunde * std::max(0.0, haltenS)) * std::pow(laut, kLoslassenFolge);
}

double pedalFaktor(const GeraeuschAuskunft& auskunft, bool ab)
{
    return faktorAus(auskunft, ab ? kPedalAbDb : kPedalAufDb);
}

std::vector<GeplantesGeraeusch> geraeuscheImKanal(const Loop& loop, std::size_t kanalNr, const InstrumentVon& saiten,
                                                  const Eingefroren& eingefroren)
{
    std::vector<GeplantesGeraeusch> plan;
    if (!saiten || kanalNr >= loop.kanaele.size() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return plan;
    const Kanal& kanal = loop.kanaele[kanalNr];
    const Tempoachse achse = loop.zeitachse();
    const int jeTakt = loop.schritteJeTakt();
    for (std::size_t clipNr = 0; clipNr < kanal.clips.size(); ++clipNr)
    {
        const LoopClip& clip = kanal.clips[clipNr];
        if (eingefroren.contains({static_cast<int>(kanalNr), clip.startTakt})) continue;
        const Muster* muster = loop.findeMuster(clip.muster);
        if (muster == nullptr || muster->art != MusterArt::Instrument || muster->stumm) continue;
        const std::optional<GeraeuschAuskunft> auskunft = saiten(muster->instrument).geraeusche;
        if (!auskunft) continue;
        const QString satz = kVorsatz + geraeuscheName(auskunft->satz);
        const double clipSchritt = static_cast<double>(clip.startTakt) * jeTakt;

        // das Sustain-Pedal: jedes Treten und Loslassen, die zwei Aufnahmen abwechselnd
        const std::vector<std::pair<double, double>> getreten = sustainGetreten(loop, *muster, clip.wiederholungen);
        for (std::size_t i = 0; i < getreten.size(); ++i)
        {
            const QString nr = QString::number(1 + static_cast<int>(i % 2));
            plan.push_back({satz + QStringLiteral("_pedal_down_") + nr, clipSchritt + getreten[i].first,
                            pedalFaktor(*auskunft, true) * muster->laut, clipNr});
            plan.push_back({satz + QStringLiteral("_pedal_up_") + nr, clipSchritt + getreten[i].second,
                            pedalFaktor(*auskunft, false) * muster->laut, clipNr});
        }

        // je Note das Loslassen der Taste, an der Stelle, an der `plane` sie enden laesst — ohne Pedal
        const double swing = swingVon(loop, *muster);
        for (int runde = 0; runde < clip.wiederholungen; ++runde)
        {
            const double davor = clipSchritt + static_cast<double>(runde * muster->takte) * jeTakt;
            for (const Note& note : muster->noten)
            {
                if (note.laut <= 0.0 || note.hoehe < kTastaturMin || note.hoehe > kTastaturMax) continue;
                const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
                const double anfang = davor + notenAnfang(note) + (versetzt ? swing * 0.5 : 0.0);
                const double halten = achse.dauerMs(anfang, notenDauer(note)) / 1000.0;
                plan.push_back({satz + QStringLiteral("_rel_%1").arg(note.hoehe, 3, 10, QLatin1Char('0')), anfang + notenDauer(note),
                                loslassFaktor(*auskunft, note.laut, halten) * muster->laut, clipNr});
            }
        }
    }
    std::stable_sort(plan.begin(), plan.end(), [](const GeplantesGeraeusch& a, const GeplantesGeraeusch& b) { return a.schritt < b.schritt; });
    return plan;
}

}  // namespace lumi::loop
