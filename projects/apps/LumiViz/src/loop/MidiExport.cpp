/**
 * @file MidiExport.cpp
 * @brief Loop: einen Loop oder einen Kanal als MIDI-Datei (Stufe 35f)
 */
#include "loop/MidiExport.hpp"

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/MidiLoop.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace lumi::loop::midi
{

namespace
{

/// Die MIDI-Kanaele fuer Instrumente, ab 0 gezaehlt: alle ausser dem des Schlagzeugs (ME2 a).
constexpr std::array<int, 15> kInstrumentKanaele{0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15};
/// Eine Linie wird je Achtel eines Schlags abgetastet: der Import liest Werte, die dichter als ein Viertel eines Schlags
/// folgen, als Linie (`kBewegungSchlaege` in MidiLoop.cpp).
constexpr double kAbtastungSchlaege = 0.125;
/// So weit vor einer Stelle (in Schritten) gilt der Wert von links.
constexpr double kLinks = 1e-7;
constexpr double kGleich = 1e-12;

enum Regler : int
{
    kDatenGrob = 6,
    kVolume = 7,
    kPan = 10,
    kExpression = 11,
    kDatenFein = 38,
    kSustain = 64,
    kSostenuto = 66,
    kSoft = 67,
    kRpnFein = 100,
    kRpnGrob = 101,
};

/// Freie Tasten nach General MIDI fuer Spuren ohne eigene Rolle (Percussion), in dieser Folge.
constexpr std::array<int, 26> kPercTasten{54, 56, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70,
                                          71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 58, 34};

/// Was der Export von einem Instrument wissen muss.
struct Angaben
{
    double bereich = kPitchHalbtoeneMax;  ///< *Pitch range*; 0 = Pitch wirkt nicht. Nicht gefunden: die ganze Spur
    int programm = 0;
};

const Angaben& angabenVon(std::map<QString, Angaben>& gemerkt, const QString& nennung)
{
    const auto [ort, neu] = gemerkt.try_emplace(nennung);
    if (neu)
    {
        Instrument instrument;
        if (holeInstrument(nennung, instrument)) ort->second.bereich = pitchBereichHt(instrument);
        ort->second.programm = programmFuer(nennung);
    }
    return ort->second;
}

int wert127(double v)
{
    return std::clamp(static_cast<int>(std::lround(127.0 * v)), 0, 127);
}

int staerkeVon(double laut)
{
    return std::clamp(static_cast<int>(std::lround(127.0 * std::sqrt(std::max(0.0, laut)))), 1, 127);
}

/// Werte einer Linie `f` ueber [0, `laenge`) Schritte: an jeder Stuetzstelle ein Wert, dazwischen — wo sich etwas aendert —
/// je `raster` einer; vor einem Sprung zuerst der Wert von links (so liest der Import einen Sprung, keine Linie).
std::vector<SpurPunkt> tasteAb(const std::function<double(double)>& f, std::vector<double> stellen, double laenge, double raster)
{
    stellen.push_back(0.0);
    stellen.push_back(laenge);
    std::erase_if(stellen, [laenge](double x) { return x < 0.0 || x > laenge; });
    std::sort(stellen.begin(), stellen.end());
    stellen.erase(std::unique(stellen.begin(), stellen.end(), [](double a, double b) { return std::abs(a - b) < kLinks; }),
                  stellen.end());
    std::vector<SpurPunkt> aus;
    const auto dazu = [&aus](double x, double v) {
        if (!aus.empty() && std::abs(aus.back().stelle - x) < kGleich && std::abs(aus.back().wert - v) < kGleich) return;
        aus.push_back({x, v});
    };
    dazu(0.0, f(0.0));
    for (std::size_t j = 0; j + 1 < stellen.size(); ++j)
    {
        const double a = stellen[j];
        const double b = stellen[j + 1];
        const double vonLinks = f(b - kLinks);
        if (std::abs(f(a) - vonLinks) > kGleich)
        {
            dazu(a, f(a));
            for (double x = a + raster; x < b - raster * 0.5; x += raster) dazu(x, f(x));
            dazu(b, vonLinks);
        }
        if (j + 2 < stellen.size() && std::abs(f(b) - vonLinks) > kGleich)
        {
            dazu(b, vonLinks);
            dazu(b, f(b));
        }
    }
    return aus;
}

/// Was ein Kanal des Loops beitraegt.
struct Beitrag
{
    std::vector<MidiNote> noten;     ///< auf seinem MIDI-Kanal
    std::vector<MidiNote> schlaege;  ///< auf Kanal 10
    std::vector<MidiWert> regler;
    std::vector<MidiWert> biegung;
    std::vector<MidiWert> programme;
    QString instrument;  ///< das erste
    QString kit;         ///< das erste
};

/// Eine Spur der Datei: ein Kanal des Loops.
struct Ausgabe
{
    QString name;
    double gainDb = 0.0;
    Beitrag beitrag;
};

/// Zu jeder Taste die Note davor nicht laenger als bis zu ihrem Anfang; zwei an derselben Stelle: die lautere bleibt
/// (wie der Import). So liest `liesMidi` jede Note zurueck, wie sie geschrieben wurde.
void entwirre(std::vector<MidiNote>& noten)
{
    std::stable_sort(noten.begin(), noten.end(), [](const MidiNote& x, const MidiNote& y) {
        return x.anfang != y.anfang ? x.anfang < y.anfang : x.hoehe < y.hoehe;
    });
    std::vector<MidiNote> aus;
    std::map<int, std::size_t> letzte;  // Taste -> Stelle in `aus`
    for (MidiNote n : noten)
    {
        n.ende = std::max(n.ende, n.anfang + 1);
        if (const auto ort = letzte.find(n.hoehe); ort != letzte.end())
        {
            MidiNote& davor = aus[ort->second];
            if (davor.anfang == n.anfang)
            {
                if (n.staerke > davor.staerke) davor.staerke = n.staerke;
                davor.ende = std::max(davor.ende, n.ende);
                continue;
            }
            davor.ende = std::min(davor.ende, n.anfang);
        }
        letzte[n.hoehe] = aus.size();
        aus.push_back(n);
    }
    noten = std::move(aus);
}

}  // namespace

int programmFuer(const QString& instrument)
{
    for (int p = 0; p < 128; ++p)
        if (instrumentFuerProgramm(p) == instrument) return p;
    Instrument geholt;
    if (!holeInstrument(instrument, geholt)) return 0;
    static const std::map<QString, int> kNachArt{
        {QStringLiteral("keys"), 0},       {QStringLiteral("bass"), 33},      {QStringLiteral("lead"), 80},
        {QStringLiteral("pads"), 48},      {QStringLiteral("plucked"), 24},   {QStringLiteral("wind"), 73},
        {QStringLiteral("percussion"), 12}, {QStringLiteral("drums"), 118}};
    const auto art = kNachArt.find(gueltigeArt(geholt.art));
    return art == kNachArt.end() ? 0 : art->second;
}

MidiExport alsMidi(const Loop& loop, const QString& titel, std::optional<int> nurKanal)
{
    MidiExport aus;
    MidiDatei& d = aus.datei;
    MidiExportMeldungen& m = aus.meldungen;
    d.format = 1;
    d.ticksJeViertel = kExportTicksJeViertel;
    const QString name = loop.tags.titel.isEmpty() ? titel : loop.tags.titel;
    d.titel = name.toUtf8().toStdString();
    const int jeSchlag = std::max(1, loop.schritteJeSchlag);
    const int jeTakt = loop.schritteJeTakt();
    const double tickJeSchritt = static_cast<double>(kExportTicksJeViertel) / jeSchlag;
    const double raster = kAbtastungSchlaege * jeSchlag;
    const Tempoachse achse = loop.zeitachse();
    d.taktarten = {{0, std::max(1, loop.schlaegeJeTakt), 4}};

    const auto tickBeiSchritt = [&](double schritt) { return static_cast<std::int64_t>(std::llround(schritt * tickJeSchritt)); };
    // je Schritt laeuft die Datei mit dem mittleren Tempo des Schritts: innerhalb eines Schritts ist die Zeit linear in Ticks
    const auto tickBeiMs = [&](double ms) {
        const double k = std::floor(achse.schrittBeiMs(ms));
        const double a = achse.msBei(k);
        const double b = achse.msBei(k + 1.0);
        const double bruch = b > a ? (ms - a) / (b - a) : 0.0;
        return static_cast<std::int64_t>(std::llround((k + bruch) * tickJeSchritt));
    };

    std::map<QString, Angaben> gemerkt;
    std::set<QString> gezaehlteMuster;
    double endeSchritte = loop.durchlaufSchritte();
    std::vector<Ausgabe> spuren;

    for (std::size_t kanalNr = 0; kanalNr < loop.kanaele.size(); ++kanalNr)
    {
        const Kanal& kanal = loop.kanaele[kanalNr];
        if (nurKanal ? static_cast<int>(kanalNr) != *nurKanal : !kanal.an) continue;
        Beitrag b;
        // welche Verlaeufe der Kanal traegt: nur die, die eines seiner Muster setzt
        bool mitSustain = false;
        bool mitSostenuto = false;
        bool mitExpression = false;
        bool mitPitch = false;
        bool mitUna = false;
        for (const LoopClip& clip : kanal.clips)
        {
            const Muster* muster = loop.findeMuster(clip.muster);
            if (muster == nullptr || muster->art != MusterArt::Instrument) continue;
            const Zeitspuren& z = muster->zeitspuren;
            mitSustain = mitSustain || !z.von(Steuerspur::Sustain).empty();
            mitSostenuto = mitSostenuto || !z.von(Steuerspur::Sostenuto).empty();
            mitExpression = mitExpression || !z.von(Steuerspur::Expression).empty() || !clip.expression.empty();
            mitPitch = mitPitch || !z.von(Steuerspur::Pitch).empty();
            for (const SchalterSpur& s : z.schalter)
                mitUna = mitUna || (s.art == QLatin1String(kSpurUnaCorda) && !s.punkte.empty());
        }

        // Drum-Spuren auf Tasten: zuerst nach der Rolle, dann nach dem Namen der Taste, sonst eine freie
        std::map<std::pair<QString, std::size_t>, int> tasteVon;  // (Muster, Spur) -> Taste
        std::set<int> vergeben;
        const auto tasteFuer = [&](const Muster& muster, std::size_t s) {
            const auto [ort, neu] = tasteVon.try_emplace({muster.name, s}, -1);
            if (!neu) return ort->second;
            const Spur& spur = muster.spuren[s];
            std::optional<Rolle> rolle = leseRolle(spur.rolle);
            if (!rolle)
                if (const QString art = rateRollenArt(spur); !art.isEmpty()) rolle = Rolle{art, 1};
            int taste = -1;
            // der Name der Taste (so nennt der Import seine Spuren), dann eine freie Taste mit dieser Rolle, dann mit ihrer
            // Art (Percussion hat keine eigene), sonst eine freie fuer Percussion
            for (int t = 35; taste < 0 && t <= 81; ++t)
                if (schlagzeugName(t) == spur.name && !vergeben.contains(t)) taste = t;
            for (int t = 35; rolle && rolle->art != QLatin1String("perc") && t <= 81 && taste < 0; ++t)
                if (rolleDerTaste(t) == *rolle && !vergeben.contains(t)) taste = t;
            for (int t = 35; rolle && taste < 0 && t <= 81; ++t)
                if (rolleDerTaste(t).art == rolle->art && rolle->art != QLatin1String("perc") && !vergeben.contains(t)) taste = t;
            for (const int t : kPercTasten)
                if (taste < 0 && !vergeben.contains(t)) taste = t;
            if (taste < 0) taste = 81;
            vergeben.insert(taste);
            ort->second = taste;
            return taste;
        };

        QString jetztInstrument;
        double jetztPan = 2.0;  // keins
        for (const LoopClip& clip : kanal.clips)
        {
            const Muster* muster = loop.findeMuster(clip.muster);
            if (muster == nullptr) continue;
            if (muster->art == MusterArt::Wave)
            {
                ++m.waveClips;
                continue;
            }
            if (clip.effekteWirken()) ++m.effekte;
            const double clipSchritt = static_cast<double>(clip.startTakt) * jeTakt;
            const double musterSchritte = static_cast<double>(muster->takte) * jeTakt;
            const int mal = std::max(1, clip.wiederholungen);
            const double swing = swingVon(loop, *muster);
            const auto anschlagMs = [&](double schritt, int imMuster, double versatz) {
                const bool versetzt = (imMuster % jeSchlag) % 2 == 1;
                const double schrittMs = achse.schrittMsBei(schritt);
                return achse.msBei(schritt) + (versetzt ? swing * 0.5 * schrittMs : 0.0) + versatz * schrittMs;
            };

            if (muster->art == MusterArt::Drumkit)
            {
                if (b.kit.isEmpty()) b.kit = muster->kit;
                const std::size_t zeilen = std::min(muster->zeilen.size(), muster->spuren.size());
                for (int runde = 0; runde < mal; ++runde)
                {
                    const double davor = clipSchritt + runde * musterSchritte;
                    for (std::size_t s = 0; s < zeilen; ++s)
                    {
                        if (muster->spuren[s].stumm) continue;
                        const std::vector<double>& zeile = muster->zeilen[s];
                        const int anzahl = std::min(static_cast<int>(musterSchritte), static_cast<int>(zeile.size()));
                        for (int i = 0; i < anzahl; ++i)
                        {
                            const double wert = zeile[static_cast<std::size_t>(i)];
                            if (wert <= 0.0) continue;
                            const double schritt = davor + i;
                            // die Kurve Expression des Clips wirkt am Schlagzeug als Pegel e² (SK9 a): in die Staerke
                            const double e = kurveBei(clip.expression, (schritt - clipSchritt) / jeTakt, 1.0);
                            const double laut = wert * e * e;
                            if (laut <= 0.0) continue;
                            const std::int64_t anfang = tickBeiMs(anschlagMs(schritt, i, 0.0));
                            b.schlaege.push_back({anfang, anfang + std::max<std::int64_t>(1, std::llround(tickJeSchritt)),
                                                  tasteFuer(*muster, s), staerkeVon(laut)});
                            endeSchritte = std::max(endeSchritte, schritt + 1.0);
                        }
                    }
                }
                continue;
            }

            // --- ein Instrument
            if (muster->stumm) continue;
            const std::int64_t clipTick = tickBeiSchritt(clipSchritt);
            const Angaben& angaben = angabenVon(gemerkt, muster->instrument);
            if (muster->instrument != jetztInstrument)
            {
                const std::int64_t tick = jetztInstrument.isEmpty() ? 0 : clipTick;
                if (b.instrument.isEmpty()) b.instrument = muster->instrument;
                jetztInstrument = muster->instrument;
                b.programme.push_back({tick, 0, angaben.programm});
                if (mitPitch && angaben.bereich > 0.0)
                {
                    // RPN 0: die Reichweite des Pitch Bend in Halbtoenen und Cent, danach RPN „keiner“
                    const int halbtoene = static_cast<int>(std::floor(angaben.bereich));
                    const int cent = static_cast<int>(std::lround((angaben.bereich - halbtoene) * 100.0));
                    for (const auto& [nummer, wert] : std::array<std::pair<int, int>, 6>{
                             {{kRpnGrob, 0}, {kRpnFein, 0}, {kDatenGrob, halbtoene}, {kDatenFein, cent}, {kRpnGrob, 127}, {kRpnFein, 127}}})
                        b.regler.push_back({tick, nummer, wert});
                }
            }
            if (muster->pan != jetztPan)
            {
                b.regler.push_back({jetztPan > 1.5 ? 0 : clipTick, kPan, std::clamp(static_cast<int>(std::lround(64.0 + 63.0 * muster->pan)), 0, 127)});
                jetztPan = muster->pan;
            }

            const Zeitspuren& z = muster->zeitspuren;
            if (gezaehlteMuster.insert(muster->name).second)
            {
                const bool andere =
                    !z.von(Steuerspur::Vibrato).empty() || !z.atem.empty() ||
                    std::any_of(z.linien.begin(), z.linien.end(), [](const LinienSpur& l) { return !l.punkte.empty(); }) ||
                    std::any_of(z.schalter.begin(), z.schalter.end(), [](const SchalterSpur& s) {
                        return !s.punkte.empty() && s.art != QLatin1String(kSpurUnaCorda);
                    });
                if (andere) ++m.andereSpuren;
            }

            for (int runde = 0; runde < mal; ++runde)
            {
                const double davor = clipSchritt + runde * musterSchritte;
                for (const Note& note : muster->noten)
                {
                    const double schritt = davor + note.schritt;
                    const double startMs = anschlagMs(schritt, note.schritt, note.versatzAnfang);
                    const double endeMs = startMs + achse.dauerMs(schritt + note.versatzAnfang, notenDauer(note));
                    b.noten.push_back({tickBeiMs(startMs), tickBeiMs(endeMs), note.hoehe, staerkeVon(note.laut * muster->laut)});
                    endeSchritte = std::max(endeSchritte, achse.schrittBeiMs(endeMs));
                    if (note.artikulationen != 0) ++m.artikulationen;
                    if (!note.bend.empty()) ++m.saitenBend;
                }
            }

            // die Verlaeufe ueber den ganzen Clip, alle Wiederholungen
            const double laenge = musterSchritte * mal;
            const auto imMuster = [musterSchritte](double x) { return std::fmod(x, musterSchritte); };
            std::vector<double> anfaenge;
            for (int runde = 1; runde < mal; ++runde) anfaenge.push_back(runde * musterSchritte);
            const auto stellenVon = [&](const std::vector<SpurPunkt>& punkte) {
                std::vector<double> stellen = anfaenge;
                for (int runde = 0; runde < mal; ++runde)
                    for (const SpurPunkt& p : punkte) stellen.push_back(runde * musterSchritte + p.stelle);
                return stellen;
            };
            const auto linie = [&](Steuerspur spur, int nummer, const std::function<int(double)>& alsWert, bool alsBiegung = false) {
                const std::vector<SpurPunkt>& punkte = z.von(spur);
                const double vorgabe = spurVorgabe(spur);
                const auto f = [&](double x) { return kurveBei(punkte, imMuster(x), vorgabe); };
                for (const SpurPunkt& p : tasteAb(f, stellenVon(punkte), laenge, raster))
                {
                    const std::int64_t tick = tickBeiSchritt(clipSchritt + p.stelle);
                    if (alsBiegung)
                        b.biegung.push_back({tick, 0, alsWert(p.wert)});
                    else
                        b.regler.push_back({tick, nummer, alsWert(p.wert)});
                }
            };
            if (mitSustain) linie(Steuerspur::Sustain, kSustain, wert127);
            if (mitSostenuto) linie(Steuerspur::Sostenuto, kSostenuto, wert127);
            if (mitPitch && angaben.bereich > 0.0)
                linie(Steuerspur::Pitch, 0, [bereich = angaben.bereich](double v) {
                    return std::clamp(static_cast<int>(std::lround(std::clamp(v, -bereich, bereich) / bereich * 8192.0)), -8192, 8191);
                }, true);
            if (mitExpression)
            {
                // die Spur des Musters mal die Kurve am Clip (in Takten ab dem Anfang des Clips)
                const std::vector<SpurPunkt>& punkte = z.von(Steuerspur::Expression);
                const auto f = [&](double x) { return kurveBei(punkte, imMuster(x), 1.0) * kurveBei(clip.expression, x / jeTakt, 1.0); };
                std::vector<double> stellen = stellenVon(punkte);
                for (const SpurPunkt& p : clip.expression) stellen.push_back(p.stelle * jeTakt);
                for (const SpurPunkt& p : tasteAb(f, stellen, laenge, raster))
                    b.regler.push_back({tickBeiSchritt(clipSchritt + p.stelle), kExpression, wert127(p.wert)});
            }
            if (mitUna)
            {
                // ein Schalter: je Wiederholung der Wert am Anfang, dann jeder Punkt
                const auto una = std::find_if(z.schalter.begin(), z.schalter.end(),
                                              [](const SchalterSpur& s) { return s.art == QLatin1String(kSpurUnaCorda); });
                static const std::vector<SpurPunkt> kKeine;
                const std::vector<SpurPunkt>& punkte = una == z.schalter.end() ? kKeine : una->punkte;
                for (int runde = 0; runde < mal; ++runde)
                {
                    const double davor = runde * musterSchritte;
                    b.regler.push_back({tickBeiSchritt(clipSchritt + davor), kSoft, stufeBei(punkte, 0.0) >= 0.5 ? 127 : 0});
                    for (const SpurPunkt& p : punkte)
                        if (p.stelle > 0.0 && p.stelle < musterSchritte)
                            b.regler.push_back({tickBeiSchritt(clipSchritt + davor + p.stelle), kSoft, p.wert >= 0.5 ? 127 : 0});
                }
            }
        }
        if (b.noten.empty() && b.schlaege.empty()) continue;
        spuren.push_back({kanal.name, kanal.gainDb, std::move(b)});
    }

    // der Fader als Volume (ME3 a): 0 dB ist 127 — liegt ein Kanal darueber, steht der lauteste auf 127 (40 · lg wie Expression)
    double lautester = 0.0;
    for (const Ausgabe& spur : spuren) lautester = std::max(lautester, spur.gainDb);

    std::map<int, MidiKanal> kanaele;
    int instrumentKanaele = 0;
    for (std::size_t i = 0; i < spuren.size(); ++i)
    {
        Ausgabe& spur = spuren[i];
        Beitrag& b = spur.beitrag;
        const int nummer = static_cast<int>(i) + 1;
        const int volume = spur.gainDb <= kKanalGainMinDb ? 0 : wert127(std::pow(10.0, (spur.gainDb - lautester) / 40.0));
        std::vector<std::string> texte;
        if (!b.noten.empty()) texte.push_back(std::string(kTextInstrument) + b.instrument.toUtf8().toStdString());
        if (!b.schlaege.empty() && !b.kit.isEmpty()) texte.push_back(std::string(kTextKit) + b.kit.toUtf8().toStdString());
        const std::string spurName = spur.name.toUtf8().toStdString();
        if (!b.noten.empty())
        {
            const int k = kInstrumentKanaele[static_cast<std::size_t>(instrumentKanaele % static_cast<int>(kInstrumentKanaele.size()))];
            if (instrumentKanaele >= static_cast<int>(kInstrumentKanaele.size())) ++m.geteilteKanaele;
            ++instrumentKanaele;
            entwirre(b.noten);
            d.stimmen.push_back({nummer, 0, k, spurName, std::move(b.noten), texte});
            MidiKanal& ziel = kanaele[k];
            ziel.kanal = k;
            ziel.regler.push_back({0, kVolume, volume});
            ziel.regler.insert(ziel.regler.end(), b.regler.begin(), b.regler.end());
            ziel.biegung.insert(ziel.biegung.end(), b.biegung.begin(), b.biegung.end());
            ziel.programme.insert(ziel.programme.end(), b.programme.begin(), b.programme.end());
        }
        if (!b.schlaege.empty())
        {
            entwirre(b.schlaege);
            d.stimmen.push_back({nummer, 0, kSchlagzeugKanal, spurName, std::move(b.schlaege), texte});
            MidiKanal& ziel = kanaele[kSchlagzeugKanal];
            ziel.kanal = kSchlagzeugKanal;
            ziel.regler.push_back({0, kVolume, volume});
        }
    }
    std::stable_sort(d.stimmen.begin(), d.stimmen.end(), [](const MidiStimme& x, const MidiStimme& y) {
        return x.spur != y.spur ? x.spur < y.spur : x.kanal < y.kanal;
    });
    const auto nachZeit = [](std::vector<MidiWert>& werte) {
        std::stable_sort(werte.begin(), werte.end(), [](const MidiWert& x, const MidiWert& y) { return x.tick < y.tick; });
    };
    for (auto& [nummer, kanal] : kanaele)
    {
        nachZeit(kanal.regler);
        nachZeit(kanal.biegung);
        nachZeit(kanal.programme);
        d.kanaele.push_back(std::move(kanal));
    }
    d.spuren = static_cast<int>(spuren.size()) + 1;
    for (const MidiStimme& s : d.stimmen)
        for (const MidiNote& n : s.noten) d.ende = std::max(d.ende, n.ende);

    // das Tempo: fest eine Angabe, mit Tempo-Spur je Schritt das mittlere des Schritts (ME3 a)
    const auto mikroVon = [](double msJeSchlag) { return std::clamp(std::llround(msJeSchlag * 1000.0), 1LL, 0xFFFFFFLL); };
    long long vorher = -1;
    const auto schritte = static_cast<long long>(std::ceil(endeSchritte));
    for (long long k = 0; k < (achse.fest() ? 1 : std::max(1LL, schritte)); ++k)
    {
        const double schrittMs = achse.dauerMs(static_cast<double>(k), 1.0);
        const long long mikro = mikroVon(schrittMs * jeSchlag);
        if (mikro == vorher) continue;
        d.tempo.push_back({tickBeiSchritt(static_cast<double>(k)), 60'000'000.0 / static_cast<double>(mikro)});
        vorher = mikro;
    }
    return aus;
}

QStringList exportTexte(const MidiExportMeldungen& m)
{
    const auto tr = [](const char* text) { return QCoreApplication::translate("MidiExport", text); };
    const auto zahl = [](int n, const QString& eins, const QString& mehr) { return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? eins : mehr); };
    QStringList texte;
    if (m.waveClips > 0)
        texte << tr("%1 left out: MIDI carries no recorded sound").arg(zahl(m.waveClips, tr("wave clip"), tr("wave clips")));
    if (m.effekte > 0) texte << tr("%1 without their effects").arg(zahl(m.effekte, tr("clip"), tr("clips")));
    if (m.artikulationen > 0)
        texte << tr("%1 without their articulations").arg(zahl(m.artikulationen, tr("note"), tr("notes")));
    if (m.saitenBend > 0) texte << tr("%1 without the string bend").arg(zahl(m.saitenBend, tr("note"), tr("notes")));
    if (m.andereSpuren > 0)
        texte << tr("%1 with lanes MIDI does not carry (vibrato, other switches, core lines, breath marks): left out")
                     .arg(zahl(m.andereSpuren, tr("pattern"), tr("patterns")));
    if (m.geteilteKanaele > 0)
        texte << tr("More than 15 tracks with notes: %1 a MIDI channel with another")
                     .arg(m.geteilteKanaele == 1 ? tr("1 track shares") : tr("%1 tracks share").arg(m.geteilteKanaele));
    return texte;
}

}  // namespace lumi::loop::midi
