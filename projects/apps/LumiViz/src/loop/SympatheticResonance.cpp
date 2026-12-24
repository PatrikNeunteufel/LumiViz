/**
 * @file Mitschwingen.cpp
 * @brief Loop: das Mitschwingen der ungedaempften Saiten des Fluegels als Klang je Pedalfenster (31e-2, MS1 a, MS2 a)
 */

#include "loop/SympatheticResonance.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Once.hpp"
#include "loop/Instrument.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ToneCache.hpp"

#include "InstrumentCore/Strike.hpp"     // anschlagRest
#include "InstrumentCore/Checksum.hpp"   // der Abdruck des Modells
#include "InstrumentCore/Resampler.hpp"     // 6 kHz hin und zurueck
#include "InstrumentModels/hammer/HammerCore.hpp"

#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>

namespace lumi::loop
{

namespace
{

namespace km = core_models::hammer;

constexpr int kRate = km::kSympatheticRate;
constexpr int kTasten = km::kKeyMax - km::kKeyMin + 1;
const QString kVorsatz = QStringLiteral("mit:");
const QString kFassung = QStringLiteral("1");
/// So viel laenger als geschaetzt kann die Kraft eines Tons sein (Rundung und Umsetzer), s.
constexpr double kKraftZuschlagS = 0.05;

/// Die Kraft eines Tons zuletzt auf diesem Thread (`legeKraftAb`) — falls der Tonspeicher sie gleich wieder verwirft.
thread_local std::shared_ptr<const Klang> t_letzteKraft;
/// Der Abdruck des Instruments, das dieser Thread gerade rechnet (`KraftAbdruckAmThread`); nullptr = je Ton bilden.
thread_local const QByteArray* t_abdruck = nullptr;

QString kraftSchluessel(const QString& ton, int rate, const QByteArray& abdruck)
{
    return QStringLiteral("kraft|") + tonSchluessel(ton, rate, abdruck);
}

/// Strecken vereinigen (sortiert, ohne Ueberlappung): wo sich zwei ueberlappen, gilt die hoehere Stufe des Daempfers (S306),
/// Nachbarn gleicher Stufe werden eine.
std::vector<km::OpenStretch> vereinige(const std::vector<km::OpenStretch>& s)
{
    struct Rand
    {
        std::int64_t takt = 0;
        int stufe = 0;
        int dazu = 0;
    };
    std::vector<Rand> raender;
    raender.reserve(2 * s.size());
    for (const km::OpenStretch& x : s)
    {
        if (x.to <= x.from || x.velocityLevel <= 0) continue;
        raender.push_back({x.from, std::min(x.velocityLevel, core_models::kDamperSteps), 1});
        raender.push_back({x.to, std::min(x.velocityLevel, core_models::kDamperSteps), -1});
    }
    std::sort(raender.begin(), raender.end(), [](const Rand& a, const Rand& b) { return a.takt < b.takt; });
    std::vector<km::OpenStretch> aus;
    std::array<int, core_models::kDamperSteps + 1> offen{};  // so viele Strecken liegen gerade auf jeder Stufe
    for (std::size_t i = 0; i < raender.size();)
    {
        const std::int64_t ab = raender[i].takt;
        for (; i < raender.size() && raender[i].takt == ab; ++i) offen[static_cast<std::size_t>(raender[i].stufe)] += raender[i].dazu;
        if (i == raender.size()) break;
        int stufe = core_models::kDamperSteps;
        while (stufe > 0 && offen[static_cast<std::size_t>(stufe)] == 0) --stufe;
        if (stufe == 0) continue;
        if (!aus.empty() && aus.back().to == ab && aus.back().velocityLevel == stufe)
            aus.back().to = raender[i].takt;
        else
            aus.push_back({ab, raender[i].takt, stufe});
    }
    return aus;
}

}  // namespace

bool istMitschwingKlang(const QString& klang)
{
    return klang.startsWith(kVorsatz);
}

QString mitschwingKlang(const MitschwingFenster& fenster)
{
    // mit:1|<instrument>|<ende>|[B<ein>;<aus ab>;<aus>|]T<ab>;<bis>;<faktor>;<ton>|…|O<taste>:<von>-<bis>[s<stufe>],…|…  (Takte bei 6 kHz;
    // s: halb getreten, S306)
    QStringList teile;
    teile << kVorsatz + kFassung << fenster.instrument << QString::number(fenster.ende);
    if (fenster.blendeEin > 0 || fenster.blendeAus > 0)
        teile << QStringLiteral("B%1;%2;%3").arg(fenster.blendeEin).arg(fenster.blendeAusAb).arg(fenster.blendeAus);
    for (const MitschwingTon& t : fenster.toene)
        teile << QStringLiteral("T%1;%2;%3;%4").arg(t.ab).arg(t.bis).arg(QString::number(t.faktor, 'g', 9), t.ton);
    for (const auto& [taste, strecken] : fenster.offen)
    {
        QStringList s;
        for (const km::OpenStretch& x : strecken)
            s << QStringLiteral("%1-%2").arg(x.from).arg(x.to) + (x.velocityLevel < core_models::kDamperSteps ? QStringLiteral("s%1").arg(x.velocityLevel) : QString());
        teile << QStringLiteral("O%1:").arg(taste) + s.join(QLatin1Char(','));
    }
    return teile.join(QLatin1Char('|'));
}

bool zerlegeMitschwingKlang(const QString& klang, MitschwingFenster& fenster)
{
    if (!istMitschwingKlang(klang)) return false;
    const QStringList teile = klang.split(QLatin1Char('|'));
    if (teile.size() < 3 || teile[0] != kVorsatz + kFassung) return false;
    MitschwingFenster f;
    f.instrument = teile[1];
    bool gut = false;
    f.ende = teile[2].toLongLong(&gut);
    if (!gut || f.instrument.isEmpty()) return false;
    for (qsizetype i = 3; i < teile.size(); ++i)
    {
        const QString& t = teile[i];
        if (t.startsWith(QLatin1Char('B')))
        {
            const QStringList x = t.mid(1).split(QLatin1Char(';'));
            if (x.size() != 3) return false;
            bool a = false, b = false, d = false;
            f.blendeEin = x[0].toLongLong(&a);
            f.blendeAusAb = x[1].toLongLong(&b);
            f.blendeAus = x[2].toLongLong(&d);
            if (!a || !b || !d) return false;
        }
        else if (t.startsWith(QLatin1Char('T')))
        {
            const QStringList x = t.mid(1).split(QLatin1Char(';'));
            if (x.size() < 4) return false;
            MitschwingTon ton;
            bool a = false, b = false, c = false;
            ton.ab = x[0].toLongLong(&a);
            ton.bis = x[1].toLongLong(&b);
            ton.faktor = x[2].toDouble(&c);
            ton.ton = x.mid(3).join(QLatin1Char(';'));  // ein Name mit ';' bleibt ganz
            if (!a || !b || !c) return false;
            f.toene.push_back(std::move(ton));
        }
        else if (t.startsWith(QLatin1Char('O')))
        {
            const qsizetype doppel = t.indexOf(QLatin1Char(':'));
            if (doppel < 0) return false;
            bool a = false;
            const int taste = t.mid(1, doppel - 1).toInt(&a);
            if (!a) return false;
            std::vector<km::OpenStretch> strecken;
            for (const QString& s : t.mid(doppel + 1).split(QLatin1Char(','), Qt::SkipEmptyParts))
            {
                const qsizetype strich = s.indexOf(QLatin1Char('-'));
                if (strich <= 0) return false;
                bool v = false, w = false, u = true;
                const qsizetype stufeAb = s.indexOf(QLatin1Char('s'), strich);
                km::OpenStretch x{s.left(strich).toLongLong(&v), s.mid(strich + 1, stufeAb < 0 ? -1 : stufeAb - strich - 1).toLongLong(&w)};
                if (stufeAb >= 0) x.velocityLevel = s.mid(stufeAb + 1).toInt(&u);
                if (!v || !w || !u || x.velocityLevel < 1 || x.velocityLevel > core_models::kDamperSteps) return false;
                strecken.push_back(x);
            }
            f.offen.emplace_back(taste, std::move(strecken));
        }
        else
            return false;
    }
    fenster = std::move(f);
    return true;
}

int mitschwingSchicht(const Instrument& instrument)
{
    for (std::size_t i = 0; i < instrument.schichten.size(); ++i)
    {
        const Schicht& s = instrument.schichten[i];
        if (!s.an || !istKernSchicht(s) || s.kernName != QLatin1String(km::kCoreName) || s.koerper.isEmpty()) continue;
        if (bodenVon(s.koerper) == nullptr) continue;  // „Body not found“: der Ton klingt ohne Boden, also auch ohne Mitschwingen
        return static_cast<int>(i);
    }
    return -1;
}

km::SympatheticBody mitschwingKoerperAus(const BodenImKlang& boden)
{
    km::SympatheticBody k;
    // nur der Hauptsteg: der Fluegel hat je Taste einen Punkt (GZ12 a: ein zweiter Steg traegt dieselben Tasten noch einmal)
    std::vector<std::size_t> haupt;
    for (std::size_t p = 0; p < boden.koerper.bridgeKeys.size(); ++p)
        if (boden.koerper.bridgeOf(p) == 0) haupt.push_back(p);
    for (const std::size_t p : haupt) k.bridgeKeys.push_back(boden.koerper.bridgeKeys[p]);
    k.modes.reserve(boden.koerper.modes.size());
    for (const body::ModeInBody& m : boden.koerper.modes)
    {
        km::SympatheticBody::Mode mode;
        mode.hz = m.frequencyHz;
        mode.loss = m.lossFactor;
        mode.form.reserve(haupt.size());
        for (const std::size_t p : haupt) mode.form.push_back(m.verticalAt(p));
        const auto hoerort = [&](int h) {
            return h >= 0 && static_cast<std::size_t>(h) < m.radiation.size() ? m.radiation[static_cast<std::size_t>(h)] : std::complex<double>{};
        };
        mode.radiation = {hoerort(boden.links), hoerort(boden.rechts)};
        k.modes.push_back(std::move(mode));
    }
    return k;
}

std::shared_ptr<const km::SympatheticResonance> mitschwingModellFuer(const Schicht& schicht)
{
    if (!schicht.an || !istKernSchicht(schicht) || schicht.kernName != QLatin1String(km::kCoreName) || schicht.koerper.isEmpty())
        return nullptr;
    const std::shared_ptr<const BodenImKlang> boden = bodenFuer(schicht);  // 31i-8: der bespannte
    if (boden == nullptr) return nullptr;
    // gemerkt unter dem Abdruck der Werte und des Koerpers (wie `tonkernFuer`)
    core_models::Sha256 sha;
    sha.add(schicht.kernName.toStdString() + "\n");
    for (const auto& [name, wert] : schicht.kernWerte.fields) sha.add(name + " " + core_models::valueAsText(wert) + "\n");
    sha.add("body " + boden->abdruck.toStdString() + "\n");
    const std::string abdruck = sha.finish();
    static EinmalJe<std::string, km::SympatheticResonance> gemerkt(64);
    return gemerkt.hole(abdruck, [&]() -> std::shared_ptr<const km::SympatheticResonance> {
        const std::shared_ptr<const core_models::ToneCore> tonkern = tonkernFuer(schicht);
        const auto* hammer = dynamic_cast<const km::HammerCore*>(tonkern.get());
        if (hammer == nullptr) return nullptr;
        return std::make_shared<const km::SympatheticResonance>(hammer->stringIndex(), hammer->pedals().undampedFrom, mitschwingKoerperAus(*boden),
                                                        km::kSympatheticRate, km::kSympatheticLimitHz, true, boden->steg.get());
    });
}

std::optional<MitschwingAuskunft> mitschwingAuskunft(const Instrument& instrument)
{
    const int platz = mitschwingSchicht(instrument);
    if (platz < 0) return std::nullopt;
    const Schicht& s = instrument.schichten[static_cast<std::size_t>(platz)];
    MitschwingAuskunft a;
    a.modell = mitschwingModellFuer(s);
    a.tonkern = tonkernFuer(s);
    if (a.modell == nullptr || a.tonkern == nullptr) return std::nullopt;
    a.versatz = std::clamp(s.versatzHalbtoene, -24, 24);
    a.einsatzMs = std::clamp(s.einsatzMs, 0.0, 1000.0);
    return a;
}

// --- die Planung ---------------------------------------------------------------------------------------------------

std::vector<GeplantesMitschwingen> mitschwingenImKanal(const Loop& loop, std::size_t kanalNr, const InstrumentVon& saiten,
                                                       const Eingefroren& eingefroren, double horizontDb,
                                                       double hoechstensS)
{
    std::vector<GeplantesMitschwingen> plan;
    if (!saiten || kanalNr >= loop.kanaele.size() || loop.bpm <= 0.0 || loop.schritteJeSchlag <= 0) return plan;
    const Kanal& kanal = loop.kanaele[kanalNr];
    // die Fassung eines Clips (FZ8 a): seine Fenster, wie sie im ganzen Loop liegen
    if (std::any_of(kanal.clips.begin(), kanal.clips.end(), [](const LoopClip& c) { return c.mitschwingenImLoop != nullptr; }))
    {
        for (std::size_t c = 0; c < kanal.clips.size(); ++c)
            if (kanal.clips[c].mitschwingenImLoop)
                for (const auto& [name, takt] : *kanal.clips[c].mitschwingenImLoop) plan.push_back({name, takt, c});
        return plan;
    }
    const Tempoachse achse = loop.zeitachse();
    const int jeTakt = loop.schritteJeTakt();
    const auto taktBei = [&](double schritt) { return achse.frameBei(schritt, kRate); };
    const std::int64_t durchlauf = std::llround(taktBei(static_cast<double>(loop.durchlaufSchritte())));
    if (durchlauf <= 0) return plan;

    struct Eintrag
    {
        QString ton;
        std::int64_t takt = 0;
        std::int64_t kraftBis = 0;  ///< so lange wirkt seine Kraft (geschaetzt, mit Zuschlag)
        double faktor = 1.0;
        std::size_t clip = 0;
        QString stimme;  ///< Muster und Ton: wer ihn schneidet (wie `plane`)
    };
    struct Gruppe
    {
        QString instrument;
        MitschwingAuskunft auskunft;
        std::vector<Eintrag> toene;
        std::vector<km::OpenStretch> pedal;
        std::vector<std::vector<km::OpenStretch>> gehalten = std::vector<std::vector<km::OpenStretch>>(kTasten);
    };
    std::vector<Gruppe> gruppen;

    for (std::size_t clipNr = 0; clipNr < kanal.clips.size(); ++clipNr)
    {
        // ein eingefrorener Clip zaehlt mit: seine Toene regen die Saiten an wie live (seine eigenen Fenster traegt die
        // Wellenform, sie fallen unten weg)
        const LoopClip& clip = kanal.clips[clipNr];
        const Muster* muster = loop.findeMuster(clip.muster);
        if (muster == nullptr || muster->art != MusterArt::Instrument || muster->stumm) continue;
        const InstrumentAuskunft auskunft = saiten(muster->instrument);
        if (!auskunft.mitschwingen || auskunft.mitschwingen->modell == nullptr || auskunft.saiten.istSaiteninstrument()) continue;
        auto gruppe = std::find_if(gruppen.begin(), gruppen.end(), [&](const Gruppe& g) { return g.instrument == muster->instrument; });
        if (gruppe == gruppen.end())
        {
            gruppen.push_back({muster->instrument, *auskunft.mitschwingen, {}, {}});
            gruppe = std::prev(gruppen.end());
        }
        const MitschwingAuskunft& ma = gruppe->auskunft;
        const int ungedaempftAb = ma.modell->undampedFrom();
        const double clipSchritt = static_cast<double>(clip.startTakt) * jeTakt;
        const int mal = std::max(1, clip.wiederholungen);
        // das Sustain-Pedal: dann sind alle Saiten mit Daempfer frei, halb getreten halb (S306, HP7-4 a)
        for (const SustainStrecke& s : sustainStufen(loop, *muster, mal))
            gruppe->pedal.push_back({std::llround(taktBei(clipSchritt + s.von)), std::llround(taktBei(clipSchritt + s.bis)), s.stufe});
        // gehalten ohne Sustain: die Note und was Sostenuto faengt (wie die Planung)
        Muster ohneSustain = *muster;
        ohneSustain.zeitspuren.von(Steuerspur::Sustain).clear();
        // die Toene wie `plane`
        const std::vector<double> harfenEnden = harfenEndenImClip(loop, *muster, clip.wiederholungen, auskunft);
        const std::uint32_t grund = saatGrundVon(kanal, clip);
        const std::vector<int> lunge = lungeImClip(loop, *muster, clip, auskunft);
        const std::vector<int> bindungen = bindungenImMuster(loop, *muster, auskunft);
        const double swing = swingVon(loop, *muster);
        for (int runde = 0; runde < clip.wiederholungen; ++runde)
        {
            const std::int64_t schrittDavor = static_cast<std::int64_t>(clip.startTakt + runde * muster->takte) * jeTakt;
            for (std::size_t noteNr = 0; noteNr < muster->noten.size(); ++noteNr)
            {
                const Note& note = muster->noten[noteNr];
                const bool versetzt = (note.schritt % loop.schritteJeSchlag) % 2 == 1;
                const double schritt = static_cast<double>(schrittDavor + note.schritt);
                const double stelle = taktBei(schritt) + (versetzt ? swing * 0.5 * achse.schrittFramesBei(schritt, kRate) : 0.0) +
                                      note.versatzAnfang * achse.schrittFramesBei(schritt, kRate);
                const std::int64_t takt = std::llround(stelle);
                const double faktor =
                    (auskunft.stufeImNamen ? core_models::velocityRemainder(note.laut, stufeDerNote(note, true)) : note.laut) * muster->laut;
                for (const TonAngabe& ton : toeneImClip(loop, *muster, clip.wiederholungen, runde, noteNr, auskunft, harfenEnden,
                                                        clip.startTakt, grund, lunge, bindungen, &clip))
                {
                    // so lange wirkt die Kraft: gehalten, dann der Nachklang des Kerns (wie `rendereTon`, hoechstens 30 s)
                    const int taste = std::clamp(ton.hoehe + ma.versatz, 0, 127);
                    const auto halten = std::max<std::int64_t>(1, std::llround(std::max(1.0, ton.dauerMs - ma.einsatzMs) * kRate / 1000.0));
                    const std::int64_t einsatz = std::llround(ma.einsatzMs * kRate / 1000.0);
                    core_models::ToneJob auftrag = core_models::singleNote(taste, tonHz(taste), ton.anschlagStufe, halten, 0, kRate);
                    haengeDaempferAn(ton, std::string(km::kLaneMute), kRate, einsatz, auftrag);  // S306: halbes Pedal
                    const std::int64_t nach = ma.tonkern->tail(auftrag, static_cast<std::int64_t>(kTonMaxSekunden * kRate));
                    const std::int64_t laenge = std::min<std::int64_t>(einsatz + halten + nach + std::llround(kKraftZuschlagS * kRate),
                                                                       static_cast<std::int64_t>((kTonMaxSekunden + kKraftZuschlagS) * kRate));
                    gruppe->toene.push_back({tonKlang(ton), takt, takt + laenge, faktor, clipNr, muster->name + QLatin1Char('|') + tonKlang(ton)});
                }
                const int taste = note.hoehe + ma.versatz;
                if (taste < km::kKeyMin || taste > km::kKeyMax || taste >= ungedaempftAb) continue;
                const double bis = gehaltenBis(loop, ohneSustain, mal, runde, noteNr);
                const std::int64_t losTakt = std::llround(taktBei(clipSchritt + bis));
                if (losTakt > takt) gruppe->gehalten[static_cast<std::size_t>(taste - km::kKeyMin)].push_back({takt, losTakt});
            }
        }
    }

    for (Gruppe& g : gruppen)
    {
        if (g.toene.empty()) continue;
        const km::SympatheticResonance& modell = *g.auskunft.modell;
        // der Schnitt: der naechste Anschlag derselben Stimme, nach dem letzten der erste im naechsten Durchlauf
        std::map<QString, std::vector<std::size_t>> stimmen;
        for (std::size_t i = 0; i < g.toene.size(); ++i) stimmen[g.toene[i].stimme].push_back(i);
        for (auto& [name, liste] : stimmen)
        {
            std::stable_sort(liste.begin(), liste.end(), [&](std::size_t a, std::size_t b) { return g.toene[a].takt < g.toene[b].takt; });
            for (std::size_t k = 0; k < liste.size(); ++k)
            {
                const std::int64_t schnitt =
                    k + 1 < liste.size() ? g.toene[liste[k + 1]].takt : g.toene[liste.front()].takt + durchlauf;
                Eintrag& e = g.toene[liste[k]];
                e.kraftBis = std::min(e.kraftBis, std::max(schnitt, e.takt));
            }
        }
        // je Taste mit Daempfer die Strecken in einem Durchlauf: Pedal oder gehalten
        std::vector<std::vector<km::OpenStretch>> offen(kTasten);
        for (int j = 0; j < kTasten; ++j)
        {
            if (km::kKeyMin + j >= modell.undampedFrom()) continue;
            std::vector<km::OpenStretch> roh = g.pedal;
            roh.insert(roh.end(), g.gehalten[static_cast<std::size_t>(j)].begin(), g.gehalten[static_cast<std::size_t>(j)].end());
            offen[static_cast<std::size_t>(j)] = vereinige(roh);
        }
        // die Grenzen der Fenster: jedes Treten und jeder Wechsel zwischen zwei Stufen, auf das Raster gelegt
        std::vector<std::int64_t> tritte{0};
        for (const km::OpenStretch& p : g.pedal)
            tritte.push_back(std::max<std::int64_t>(0, (p.from + kMitschwingRaster / 2) / kMitschwingRaster * kMitschwingRaster));
        std::sort(tritte.begin(), tritte.end());
        tritte.erase(std::unique(tritte.begin(), tritte.end()), tritte.end());
        // MS1-4 a: eine Strecke ueber `hoechstensS` in gleich lange Stuecke; an diesen Teilungen ueberblenden die Nachbarn
        struct Grenze
        {
            std::int64_t takt = 0;
            bool weich = false;
        };
        std::vector<Grenze> grenzen;
        for (std::size_t p = 0; p < tritte.size(); ++p)
        {
            const std::int64_t von = tritte[p];
            const std::int64_t strecke = std::max<std::int64_t>(0, (p + 1 < tritte.size() ? tritte[p + 1] : durchlauf) - von);
            const std::int64_t teile =
                hoechstensS > 0.0 ? std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil(static_cast<double>(strecke) / (hoechstensS * kRate)))) : 1;
            for (std::int64_t k = 0; k < teile; ++k)
                grenzen.push_back({von + strecke * k / teile / kMitschwingRaster * kMitschwingRaster, k > 0});
        }
        const auto blende = static_cast<std::int64_t>(std::llround(std::min(kMitschwingBlendeS, 0.5 * hoechstensS) * kRate));
        const auto nachMax = static_cast<std::int64_t>(kMitschwingNachMaxS * kRate);
        for (std::size_t w = 0; w < grenzen.size(); ++w)
        {
            const std::int64_t a = grenzen[w].takt;
            std::int64_t b = w + 1 < grenzen.size() ? grenzen[w + 1].takt : std::numeric_limits<std::int64_t>::max();
            MitschwingFenster fenster;
            if (grenzen[w].weich) fenster.blendeEin = blende;
            if (w + 1 < grenzen.size() && grenzen[w + 1].weich)
            {
                fenster.blendeAusAb = b - a;
                fenster.blendeAus = blende;
                b += blende;
            }
            fenster.instrument = g.instrument;
            std::int64_t kraftEnde = 0;
            std::size_t ersterClip = 0;
            std::int64_t ersterTakt = std::numeric_limits<std::int64_t>::max();
            for (const Eintrag& e : g.toene)
            {
                if (e.takt >= b || e.kraftBis <= a) continue;
                MitschwingTon t;
                t.ton = e.ton;
                t.ab = e.takt - a;
                t.bis = std::min(e.kraftBis, b) - a;
                t.faktor = e.faktor;
                kraftEnde = std::max(kraftEnde, t.bis);
                if (e.takt < ersterTakt)
                {
                    ersterTakt = e.takt;
                    ersterClip = e.clip;
                }
                fenster.toene.push_back(std::move(t));
            }
            if (fenster.toene.empty()) continue;
            std::sort(fenster.toene.begin(), fenster.toene.end(), [](const MitschwingTon& x, const MitschwingTon& y) {
                return std::tie(x.ab, x.ton, x.bis) < std::tie(y.ab, y.ton, y.bis);
            });
            // die Strecken ab dem Anfang des Fensters, so weit es reichen kann — ueber das Ende des Durchlaufs in die naechsten
            const std::int64_t weit = kraftEnde + nachMax + static_cast<std::int64_t>(std::ceil(modell.bodyS() * kRate)) + kRate;
            km::OpenStrings relativ(kTasten);
            for (int j = 0; j < kTasten; ++j)
            {
                const auto J = static_cast<std::size_t>(j);
                for (std::int64_t runde = a / durchlauf; runde * durchlauf < a + weit; ++runde)
                    for (const km::OpenStretch& s : offen[J])
                    {
                        const std::int64_t von = std::max<std::int64_t>(s.from + runde * durchlauf - a, 0);
                        const std::int64_t bis = std::min<std::int64_t>(s.to + runde * durchlauf - a, weit);
                        if (bis > von) relativ[J].push_back({von, bis, s.velocityLevel});
                    }
                relativ[J] = vereinige(relativ[J]);
            }
            const km::SympatheticReach r = modell.reach(relativ, kraftEnde, horizontDb);
            fenster.ende = std::min(r.end, kraftEnde + nachMax);
            // je Saite ihre Strecken nur, bis sie still ist — was danach kommt, aendert das Fenster nicht
            for (std::size_t i = 0; i < r.keys.size(); ++i)
            {
                const std::int64_t still = std::min(r.to[i], fenster.ende);
                std::vector<km::OpenStretch> s;
                for (const km::OpenStretch& x : relativ[static_cast<std::size_t>(r.keys[i] - km::kKeyMin)])
                    if (x.from < still) s.push_back({x.from, std::min(x.to, still), x.velocityLevel});
                if (!s.empty()) fenster.offen.emplace_back(r.keys[i], std::move(s));
            }
            // ein Fenster, das in einem eingefrorenen Clip beginnt, steckt in dessen Wellenform (`clipFassung`)
            if (eingefroren.contains({static_cast<int>(kanalNr), kanal.clips[ersterClip].startTakt})) continue;
            plan.push_back({mitschwingKlang(fenster), a, ersterClip});
        }
    }
    return plan;
}

// --- das Rechnen ---------------------------------------------------------------------------------------------------

void legeKraftAb(const Instrument& instrument, const TonAngabe& ton, int rate, std::span<const float> mono, std::int64_t einsatz)
{
    if (rate <= 0) return;
    std::vector<float> roh(static_cast<std::size_t>(std::max<std::int64_t>(einsatz, 0)) + mono.size(), 0.0f);
    std::copy(mono.begin(), mono.end(), roh.begin() + static_cast<std::ptrdiff_t>(roh.size() - mono.size()));
    auto kraft = std::make_shared<Klang>();
    kraft->daten = core_models::resample(roh, 1, rate, kRate);
    std::shared_ptr<const Klang> geteilt = std::move(kraft);
    t_letzteKraft = geteilt;
    const QByteArray abdruck = t_abdruck != nullptr ? *t_abdruck : instrumentAbdruck(instrument);
    tonspeicher().lege(kraftSchluessel(tonKlang(ton), rate, abdruck), std::move(geteilt), 0.0);
}

KraftAbdruckAmThread::KraftAbdruckAmThread(const QByteArray& abdruck) : m_vorher(t_abdruck)
{
    t_abdruck = &abdruck;
}

KraftAbdruckAmThread::~KraftAbdruckAmThread()
{
    t_abdruck = m_vorher;
}

std::shared_ptr<const Klang> kraftFuer(const Instrument& instrument, const QByteArray& abdruck, const QString& ton, int rate)
{
    const QString schluessel = kraftSchluessel(ton, rate, abdruck);
    if (std::shared_ptr<const Klang> k = tonspeicher().hole(schluessel)) return k;
    TonAngabe angabe;
    if (!zerlegeTon(ton, angabe)) return nullptr;
    const KraftAbdruckAmThread amThread(abdruck);
    // der Ton selbst: einmal gerechnet (rechnet ihn gerade ein anderer Thread, wartet es auf ihn) — er legt die Kraft ab
    const QString tonName = tonSchluessel(ton, rate, abdruck);
    t_letzteKraft.reset();
    if (tonspeicher().hole(tonName) == nullptr) (void)rechneEinmal(tonName, [&] { return rendereTon(instrument, angabe, rate); });
    if (std::shared_ptr<const Klang> k = tonspeicher().hole(schluessel)) return k;
    if (t_letzteKraft) return t_letzteKraft;
    // im Speicher war der Ton, die Kraft nicht (verworfen): noch einmal rechnen
    (void)rendereTon(instrument, angabe, rate);
    return t_letzteKraft;
}

Klang rendereMitschwingen(const Instrument& instrument, const QByteArray& abdruck, const MitschwingFenster& fenster, int rate, double stilleDb)
{
    Klang klang;
    const int platz = mitschwingSchicht(instrument);
    if (platz < 0 || rate <= 0) return klang;
    const Schicht& schicht = instrument.schichten[static_cast<std::size_t>(platz)];
    const std::shared_ptr<const km::SympatheticResonance> modell = mitschwingModellFuer(schicht);
    if (modell == nullptr) return klang;
    const int versatz = std::clamp(schicht.versatzHalbtoene, -24, 24);
    std::vector<km::SympatheticSource> quellen;
    quellen.reserve(fenster.toene.size());
    for (const MitschwingTon& t : fenster.toene)
    {
        TonAngabe ton;
        if (!zerlegeTon(t.ton, ton)) continue;
        const std::shared_ptr<const Klang> kraft = kraftFuer(instrument, abdruck, t.ton, rate);
        if (kraft == nullptr) continue;
        const auto& k = kraft->daten;
        const std::int64_t i0 = std::max<std::int64_t>(0, -t.ab);
        const std::int64_t i1 = std::min<std::int64_t>(static_cast<std::int64_t>(k.size()), t.bis - t.ab);
        if (i1 <= i0) continue;
        km::SympatheticSource q;
        q.key = ton.hoehe + versatz;
        q.start = t.ab + i0;
        q.force.resize(static_cast<std::size_t>(i1 - i0));
        const auto faktor = static_cast<float>(t.faktor * km::kHammerForceReference);
        for (std::int64_t i = i0; i < i1; ++i) q.force[static_cast<std::size_t>(i - i0)] = k[static_cast<std::size_t>(i)] * faktor;
        if (fenster.blendeEin > 0 || fenster.blendeAus > 0)  // MS1-4 a: die Gewichte der Nachbarn sind zusammen 1
            for (std::size_t i = 0; i < q.force.size(); ++i)
            {
                const auto takt = static_cast<double>(q.start + static_cast<std::int64_t>(i));
                double gewicht = 1.0;
                if (fenster.blendeEin > 0) gewicht = std::min(gewicht, takt / static_cast<double>(fenster.blendeEin));
                if (fenster.blendeAus > 0)
                    gewicht = std::min(gewicht, 1.0 - (takt - static_cast<double>(fenster.blendeAusAb)) / static_cast<double>(fenster.blendeAus));
                q.force[i] *= static_cast<float>(std::max(gewicht, 0.0));
            }
        quellen.push_back(std::move(q));
    }
    km::OpenStrings offen(kTasten);
    for (const auto& [taste, strecken] : fenster.offen)
        if (taste >= km::kKeyMin && taste <= km::kKeyMax) offen[static_cast<std::size_t>(taste - km::kKeyMin)] = strecken;
    const std::vector<float> druck = modell->compute(quellen, offen, fenster.ende, stilleDb);
    if (druck.empty()) return klang;
    klang.daten = core_models::resample(druck, 2, kRate, rate);
    // in Einheiten von `kSchalldruckBezug`, mal Lautstaerke des Instruments und Pan der Schicht (wie `rendereTon`)
    const double laut = std::clamp(instrument.laut, 0.0, kInstrumentLautMax) / km::kSoundPressureReference;
    const double pan = std::clamp(schicht.pan, -1.0, 1.0);
    const auto links = static_cast<float>(laut * std::min(1.0, 1.0 - pan));
    const auto rechts = static_cast<float>(laut * std::min(1.0, 1.0 + pan));
    for (std::size_t i = 0; i + 1 < klang.daten.size(); i += 2)
    {
        klang.daten[i] *= links;
        klang.daten[i + 1] *= rechts;
    }
    return klang;
}

}  // namespace lumi::loop
