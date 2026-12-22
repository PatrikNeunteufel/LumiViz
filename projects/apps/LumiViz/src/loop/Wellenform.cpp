/**
 * @file Wellenform.cpp
 * @brief Loop: ein Clip als Wellenform (Stufe 30a; der ganze Loop seit 30c)
 */

#include "loop/Wellenform.hpp"

#include "audio/Begrenzer.hpp"
#include "loop/Mitschwingen.hpp"  // die Fenster des Clips im ganzen Loop (31e-2)
#include "loop/Pedalplan.hpp"  // saatGrund (34m-10d-1)
#include "loop/Saitenplan.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumi::loop
{

namespace
{

/// Der Name des leeren Musters, das den Durchlauf verlaengert — eines, das der Loop nicht hat.
QString freierName(const Loop& loop)
{
    QString name = QStringLiteral("~tail");
    while (loop.findeMuster(name) != nullptr) name += QLatin1Char('~');
    return name;
}

/// Hinter `abTakt` Platz fuer den laengsten Nachklang: ein ausgeschalteter Kanal zaehlt beim
/// Durchlauf mit, ein Muster ohne Spuren klingt nicht.
void platzFuerNachklang(Loop& fassung, const Loop& vorbild, int abTakt)
{
    // SPT-3: mit Tempo-Spur nach dem langsamsten Tempo — der Nachklang braucht dann die meisten Takte
    double bpm = vorbild.bpm;
    for (const TempoPunkt& p : vorbild.tempo) bpm = std::min(bpm, p.bpm);
    const double msJeTakt = 60000.0 / bpm * vorbild.schlaegeJeTakt;
    const int platz = static_cast<int>(std::ceil(kNachklangHoechstensMs / msJeTakt)) + 1;
    Muster leer;
    leer.name = freierName(fassung);
    leer.takte = 1;
    fassung.muster.push_back(leer);
    Kanal ende;
    ende.name = leer.name;
    ende.an = false;
    ende.clips = {LoopClip{leer.name, abTakt + platz, 1}};
    fassung.kanaele.push_back(std::move(ende));
}

/// `frames` Abtastwerte ab der gesetzten Stelle rechnen und anhaengen, in Bloecken wie im
/// Mixer. `weiter` sieht jeden Block (Anfang in Frames, Zahl der Frames) und sagt, ob es
/// weitergeht.
template <typename Weiter>
void rechneBloecke(Klangerzeuger& erzeuger, std::int64_t frames, std::vector<float>& daten, Weiter&& weiter)
{
    daten.reserve(daten.size() + 2 * static_cast<std::size_t>(frames));
    std::int64_t gerechnet = 0;
    while (gerechnet < frames)
    {
        const int n = static_cast<int>(std::min<std::int64_t>(kEffektBlock, frames - gerechnet));
        const std::size_t anfang = daten.size();
        daten.resize(anfang + 2 * static_cast<std::size_t>(n));
        erzeuger.render(daten.data() + anfang, n);
        gerechnet += n;
        if (!weiter(anfang / 2, n)) return;
    }
}

/// Ab `anfang` den Clip (`clipFrames`) und seinen Nachklang rechnen: er endet, wenn die
/// Summe `kNachklangStilleMs` lang unter `kNachklangStilleDb` bleibt, sonst nach
/// `kNachklangHoechstensMs`. false = abgebrochen.
bool rechneMitNachklang(const std::shared_ptr<const Programm>& programm, std::int64_t anfang, Wellenform& welle,
                        const Fortschritt& fortschritt)
{
    const int rate = welle.rate;
    const std::int64_t hoechstens = welle.clipFrames + std::int64_t{kNachklangHoechstensMs} * rate / 1000;
    const std::int64_t stilleFrames = std::int64_t{kNachklangStilleMs} * rate / 1000;
    const float grenze = static_cast<float>(std::pow(10.0, kNachklangStilleDb / 20.0));

    Klangerzeuger erzeuger;
    erzeuger.setzeProgramm(programm);
    erzeuger.setzeStelle(anfang);
    std::int64_t stillSeit = -1;  // seit wann hinter dem Ende alles unter der Grenze liegt
    std::int64_t still = -1;      // wo der Nachklang endet
    bool abgebrochen = false;
    rechneBloecke(erzeuger, hoechstens, welle.klang.daten, [&](std::size_t ab, int n) {
        const float* werte = welle.klang.daten.data() + 2 * ab;
        for (int i = 0; i < n; ++i)
        {
            const auto frame = static_cast<std::int64_t>(ab) + i;
            if (frame < welle.clipFrames) continue;
            if (std::abs(werte[2 * i]) < grenze && std::abs(werte[2 * i + 1]) < grenze)
            {
                if (stillSeit < 0) stillSeit = frame;
                if (frame + 1 - stillSeit >= stilleFrames)
                {
                    still = stillSeit;
                    return false;
                }
            }
            else
                stillSeit = -1;
        }
        if (fortschritt && !fortschritt(static_cast<double>(ab + n) / static_cast<double>(hoechstens)))
        {
            abgebrochen = true;
            return false;
        }
        return true;
    });
    if (abgebrochen) return false;
    welle.nachklangGekappt = still < 0;
    welle.klang.daten.resize(2 * static_cast<std::size_t>(still < 0 ? hoechstens : still));
    return true;
}

/// Den Limiter des Loops ueber alles legen, wie im Panel (27e-3). Er verzoegert um
/// `verzoegerungFrames()`: so viele Frames Stille kommen hinten dazu, vorn fallen so viele weg.
void begrenze(std::vector<float>& daten, int rate, std::size_t nachlauf = 0)
{
    Begrenzer begrenzer(rate);
    const std::size_t verzug = begrenzer.verzoegerungFrames();
    const std::size_t frames = daten.size() / 2;
    if (nachlauf < verzug) daten.resize(daten.size() + 2 * (verzug - nachlauf), 0.0f);
    begrenzer.verarbeite(daten.data(), daten.size() / 2);
    daten.erase(daten.begin(), daten.begin() + static_cast<std::ptrdiff_t>(2 * verzug));
    daten.resize(2 * (frames - nachlauf));
}

}  // namespace

std::optional<Loop> clipFassung(const Loop& loop, ClipOrt ort, const InstrumentVon& saiten)
{
    const int nr = findeClip(loop, ort);
    if (nr < 0) return std::nullopt;
    const Kanal& kanal = loop.kanaele[static_cast<std::size_t>(ort.kanal)];
    LoopClip clip = kanal.clips[static_cast<std::size_t>(nr)];
    const Muster* muster = loop.findeMuster(clip.muster);
    if (muster == nullptr || loop.bpm <= 0.0) return std::nullopt;
    // FZ8 a (S259): die Toene seiner Saiten, wie sie im ganzen Loop liegen — allein klaengen die Saiten ueber die Naht
    // des Durchlaufs und ueber die Anschlaege der anderen Clips im Kanal hinaus
    if (saiten && !clip.saitenImLoop)
    {
        std::vector<ClipToene> toene = toeneImKanal(loop, static_cast<std::size_t>(ort.kanal), saiten);
        if (static_cast<std::size_t>(nr) < toene.size() && !toene[static_cast<std::size_t>(nr)].empty())
            clip.saitenImLoop = std::make_shared<const ClipToene>(std::move(toene[static_cast<std::size_t>(nr)]));
    }
    // 34m-10d-1 (SA1 a), wie FZ8 a: der Grund der Saat aus dem ganzen Loop — die Fassung setzt Kennung und Anfang neu
    if (!clip.saatImLoop) clip.saatImLoop = saatGrund(kanal.kennung, clip.startTakt);
    // 31e-2 (MS1 a), wie FZ8 a: die Fenster des Mitschwingens, die im ganzen Loop mit einem Ton dieses Clips beginnen
    if (saiten && !clip.mitschwingenImLoop)
    {
        std::vector<std::pair<QString, std::int64_t>> fenster;
        for (const GeplantesMitschwingen& g : mitschwingenImKanal(loop, static_cast<std::size_t>(ort.kanal), saiten))
            if (g.clip == static_cast<std::size_t>(nr)) fenster.emplace_back(g.name, g.takt);
        if (!fenster.empty()) clip.mitschwingenImLoop = std::make_shared<const std::vector<std::pair<QString, std::int64_t>>>(std::move(fenster));
    }

    Loop fassung = loop;
    fassung.laut = 1.0;  // nach den Effekten, bleibt live (WX5 a)
    fassung.muster = {*muster};
    Kanal eigener = kanal;
    eigener.an = true;
    eigener.gainDb = 0.0;  // der Fader bleibt live (F3 a)
    eigener.clips = {clip};
    fassung.kanaele = {std::move(eigener)};
    // Stufe 15l (WV5 a): die Kanaele, die seine Bausteine als Steuersignal nennen, ausgeschaltet
    // dabei — sie steuern, klingen aber nicht; ihre Muster kommen mit
    for (const int quelle : steuerQuellen(loop, ort.kanal, clip))
    {
        Kanal genannt = loop.kanaele[static_cast<std::size_t>(quelle)];
        genannt.an = false;
        genannt.gainDb = 0.0;  // abgegriffen vor dem Fader: er zaehlt nicht
        for (const LoopClip& c : genannt.clips)
            if (fassung.findeMuster(c.muster) == nullptr)
                if (const Muster* m = loop.findeMuster(c.muster)) fassung.muster.push_back(*m);
        fassung.kanaele.push_back(std::move(genannt));
    }
    platzFuerNachklang(fassung, loop, clip.startTakt + loop.clipTakte(clip));
    return fassung;
}

std::optional<Wellenform> rechneClip(const Loop& loop, ClipOrt ort, int rate, std::shared_ptr<const Klaenge> klaenge,
                                     const InstrumentVon& saiten, const Fortschritt& fortschritt)
{
    const std::optional<Loop> fassung = clipFassung(loop, ort, saiten);
    if (!fassung || rate <= 0) return std::nullopt;
    const LoopClip& clip = fassung->kanaele.front().clips.front();
    const std::shared_ptr<const Programm> programm = baueProgramm(*fassung, rate, std::move(klaenge), saiten);
    const double jeTakt = fassung->schritteJeTakt();
    // dieselbe Stelle wie live: der Clip bleibt an seinem Takt — SPT-3 ueber die Tempoachse, ohne
    // Tempo-Spur `takt * jeTakt * schrittFrames`
    const Tempoachse achse = fassung->zeitachse();
    const std::int64_t anfang = std::llround(achse.frameBei(clip.startTakt * jeTakt, rate));
    const std::int64_t ende = std::llround(achse.frameBei((clip.startTakt + fassung->clipTakte(clip)) * jeTakt, rate));

    Wellenform welle;
    welle.rate = rate;
    welle.clipFrames = ende - anfang;
    if (!rechneMitNachklang(programm, anfang, welle, fortschritt)) return std::nullopt;
    if (fortschritt) (void)fortschritt(1.0);
    return welle;
}

std::optional<Loop> loopFassung(const Loop& loop, int durchlaeufe)
{
    if (loop.bpm <= 0.0) return std::nullopt;
    const bool clips = std::any_of(loop.kanaele.begin(), loop.kanaele.end(), [](const Kanal& k) { return !k.clips.empty(); });
    if (!clips) return std::nullopt;
    const int mal = std::clamp(durchlaeufe, 1, kDurchlaeufeMax);
    const int takte = loop.durchlaufTakte();
    Loop fassung = loop;
    // SPT-3 (TP1-6 a): jeder Durchlauf spielt die Tempo-Spur von vorn
    fassung.tempo = tempoFuerDurchlaeufe(loop.tempo, loop.bpm, loop.schritteJeSchlag,
                                         static_cast<double>(takte) * loop.schritteJeTakt(), mal);
    for (Kanal& kanal : fassung.kanaele)
    {
        const std::vector<LoopClip> einmal = kanal.clips;
        for (int runde = 1; runde < mal; ++runde)
            for (LoopClip clip : einmal)
            {
                clip.startTakt += runde * takte;
                kanal.clips.push_back(std::move(clip));
            }
    }
    platzFuerNachklang(fassung, loop, mal * takte);
    return fassung;
}

QStringList loopKlangNamen(const Loop& loop, LoopEnde ende, int durchlaeufe, const InstrumentVon& saiten)
{
    if (ende == LoopEnde::Nahtlos) return loop.klangNamen(saiten);
    const std::optional<Loop> fassung = loopFassung(loop, durchlaeufe);
    return fassung ? fassung->klangNamen(saiten) : QStringList{};
}

std::optional<Wellenform> rechneLoop(const Loop& loop, LoopEnde ende, int durchlaeufe, int rate,
                                     std::shared_ptr<const Klaenge> klaenge, const InstrumentVon& saiten,
                                     const Fortschritt& fortschritt)
{
    if (rate <= 0) return std::nullopt;
    const int mal = std::clamp(durchlaeufe, 1, kDurchlaeufeMax);
    Wellenform welle;
    welle.rate = rate;

    if (ende == LoopEnde::Nachklang)
    {
        const std::optional<Loop> fassung = loopFassung(loop, mal);
        if (!fassung) return std::nullopt;
        const std::shared_ptr<const Programm> programm = baueProgramm(*fassung, rate, std::move(klaenge), saiten);
        welle.clipFrames =
            std::llround(fassung->zeitachse().frameBei(static_cast<double>(mal * loop.durchlaufSchritte()), rate));
        if (!rechneMitNachklang(programm, 0, welle, fortschritt)) return std::nullopt;
        if (loop.limiter) begrenze(welle.klang.daten, rate);
        if (fortschritt) (void)fortschritt(1.0);
        return welle;
    }

    // nahtlos: der erste Durchlauf gibt Effekten und Limiter ihr Gedaechtnis und faellt weg
    const std::shared_ptr<const Programm> programm = baueProgramm(loop, rate, std::move(klaenge), saiten);
    const std::int64_t durchlauf = programm->ablauf.durchlaufFrames;
    if (durchlauf <= 0) return std::nullopt;
    const std::size_t verzug = loop.limiter ? Begrenzer(rate).verzoegerungFrames() : 0;
    const std::int64_t alle = durchlauf * (mal + 1) + static_cast<std::int64_t>(verzug);
    Klangerzeuger erzeuger;
    erzeuger.setzeProgramm(programm);
    erzeuger.setzeStelle(0);
    bool abgebrochen = false;
    rechneBloecke(erzeuger, alle, welle.klang.daten, [&](std::size_t ab, int n) {
        if (fortschritt && !fortschritt(static_cast<double>(ab + n) / static_cast<double>(alle)))
        {
            abgebrochen = true;
            return false;
        }
        return true;
    });
    if (abgebrochen) return std::nullopt;
    if (loop.limiter) begrenze(welle.klang.daten, rate, verzug);
    welle.klang.daten.erase(welle.klang.daten.begin(), welle.klang.daten.begin() + 2 * durchlauf);
    welle.clipFrames = durchlauf * mal;
    welle.klang.daten.resize(2 * static_cast<std::size_t>(welle.clipFrames));
    if (fortschritt) (void)fortschritt(1.0);
    return welle;
}

std::optional<Wellenform> rechneAusschnitt(const Loop& loop, double versatzMs, double laengeMs, int rate,
                                           std::shared_ptr<const Klaenge> klaenge, const InstrumentVon& saiten,
                                           const Fortschritt& fortschritt)
{
    if (rate <= 0) return std::nullopt;
    const std::shared_ptr<const Programm> programm = baueProgramm(loop, rate, std::move(klaenge), saiten);
    const std::int64_t durchlauf = programm->ablauf.durchlaufFrames;
    const auto frames = static_cast<std::int64_t>(std::llround(laengeMs * rate / 1000.0));
    if (durchlauf <= 0 || frames <= 0) return std::nullopt;
    // wie die Tonfuehrung: die Stelle im Durchlauf, er wiederholt sich
    const double durchlaufMs = 1000.0 * static_cast<double>(durchlauf) / rate;
    double rest = std::fmod(versatzMs, durchlaufMs);
    if (rest < 0.0) rest += durchlaufMs;

    Wellenform welle;
    welle.rate = rate;
    welle.clipFrames = frames;
    Klangerzeuger erzeuger;
    erzeuger.setzeProgramm(programm);
    erzeuger.setzeStelle(std::llround(rest * rate / 1000.0));
    bool abgebrochen = false;
    rechneBloecke(erzeuger, frames, welle.klang.daten, [&](std::size_t ab, int n) {
        if (fortschritt && !fortschritt(static_cast<double>(ab + n) / static_cast<double>(frames)))
        {
            abgebrochen = true;
            return false;
        }
        return true;
    });
    if (abgebrochen) return std::nullopt;
    if (fortschritt) (void)fortschritt(1.0);
    return welle;
}

}  // namespace lumi::loop
