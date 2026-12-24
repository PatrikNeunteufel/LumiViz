/**
 * @file Loop.cpp
 * @brief Loop: Datenmodell und Datei `.lvloop`
 */

#include "loop/Loop.hpp"

#include "loop/Exchange.hpp"  // die Huelle der Herkunft eines Wave-Musters (Stufe 15b)
#include "loop/Noises.hpp"  // Loslassen und Pedal (S303)
#include "loop/SympatheticResonance.hpp"  // die Fenster des Mitschwingens (31e-2)
#include "loop/PedalPlan.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Sample.hpp"
#include "loop/WaveSound.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace lumi::loop
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-loop");
// 2 (S108): ein Arrangement — Kanaele mit Clips, das Kit im Muster. Fassung 1
// (Kit am Loop, Abfolge als Liste) gab es nur einen Tag und wird nicht gelesen.
// 3 (S113, Entscheid F2 a): die Effekte am Clip. Fassung 2 wird weiter
// gelesen, geschrieben wird immer 3.
// 4 (S115, Stufe 11c, Entscheide K1 a und K2 a): eine Spur nennt auch ein
// eigenes Sample (`user:<name>`) oder ein Instrument mit Note und Laenge.
// 5 (S118, Stufe 16a, Entscheide K1 a, K3 a, K4 a): die Effekte am Clip sind
// eine Reihe von Bausteinen — `path` statt `effects`, mit dem Filter als
// viertem Baustein. Fassung 2 bis 4 werden weiter gelesen: ihre `effects`
// werden zur Reihe Distortion, Echo, Reverb.
// 6 (S124, Entscheid B1 a): ein Muster kann 1 bis 3 Takte lang sein — ein
// aelteres Programm streckte es auf 4 und haengte Stille an; es liest die Datei
// weiter, meldet aber, dass sie neuer ist.
// 7 (S124, Entscheid E1 a): der Schalter `fxOn` am Clip — ein aelteres
// Programm spielte einen abgeschalteten Clip mit Effekten.
// 8 (S132, Stufe 23a, Entscheide S-M2 a, S-M2c a): eine Note kann als fuenften
// Wert ihre Saite tragen, ein Instrument-Muster das Feld `stringChoice` — ein
// aelteres Programm verloere beides still.
// 9 (S134, Stufe 24a, Entscheide S-W2 a bis S-W4 a, S-W11 a): ein Instrument-Muster
// traegt immer `strum`, dazu `strokes`, wenn es welche gibt; eine Note als sechsten Wert ihre Artikulationen
// (dann steht die Saite als fuenfter Wert da, −1 = keine).
// 10 (S136, Stufe 25a, Entscheide S-L1 a, S-L2 a): die Artikulationen Legato (16)
// und Slide (32), eine Note als siebten Wert ihren Bend (`[[zeit, halbtoene], …]`,
// dann stehen Saite und Artikulationen davor) — ein aelteres Programm verloere
// beides still.
// 11 (S139, Stufe 27e-1, Entscheid LL3 a): der Fader je Kanal `gain` in dB — ein
// aelteres Programm spielte jeden Kanal mit 0 dB. Dazu (27e-3, LL7 a) `limiter`
// am Loop.
// 12 (S140, Stufe 28a, Entscheide SF5 d, SK1 a bis SK8 a): die Spuren ueber der Zeit —
// am Instrument-Muster `lanes` (Sustain, Sostenuto, Expression, Vibrato, Pitch und
// `switches`), am Clip `expression`, beide immer geschrieben — ein aelteres Programm
// verloere beides still.
// 13 (S144, Stufe 30f, Entscheid FV2 a): am Clip `frozen`, der Abdruck des
// eingefrorenen Stands, immer geschrieben (leer = nicht eingefroren) — ein
// aelteres Programm verloere ihn still.
// 14 (S157, Stufe 31d-9, Entscheide HD2 a, HD2-1 a, N1 a): je Note die Stimme und der
// Versatz von Anfang und Ende in Bruchteilen eines Schritts (in der Zeile der Note, wenn
// gesetzt), am Instrument-Muster die Namen der Stimmen `voices` (immer geschrieben) — ein
// aelteres Programm verloere beides still.
// 15 (S168, Stufe 15a, Entscheid RS1-1 a): je Muster `swingOffset`, der Abstand seines Swings
// zum Swing des Loops, immer geschrieben — ein aelteres Programm swingte still falsch.
// 16 (S169, Stufe 15b, Entscheide WV1 a bis WV9 a): die Art `wave` — ein Muster spielt eine
// Tondatei, alle Felder immer geschrieben; ein aelteres Programm liesse das Muster mit
// seinen Clips weg (unbekannte Art, mit Zeile im Bericht).
// 17 (S171, Stufe 15l, Entscheide WV5 a, ST1 a, ST2 a): je Kanal die Kennung `id` (immer
// geschrieben) und der Baustein `sidechain`, der einen Kanal ueber die Kennung nennt — ein
// aelteres Programm liesse den Baustein weg (unbekannt, mit Zeile im Bericht) und vergaesse
// die Kennungen.
// 18 (Stufe 34h-5, TM2 a): `coreTracks` an einer Drum-Spur mit Instrument.
// 19 (S265, SPT-1, Entscheide SV1 a, SV2 a, SPT1-1 a): jede Steuer-Spur und die Expression am
// Clip sind Linien — vor dem ersten Punkt gilt die Vorgabe, zwei Punkte an einer Stelle sind
// ein Sprung, die Pedale laufen als Linie (Schalter bleiben Stufen). Beim Lesen einer aelteren
// Datei bekommt eine Kurve, deren erster Punkt nach dem Anfang liegt, dort einen Punkt mit
// dessen Wert, und jede Stufe eines Pedals wird ein Sprung — sie klingt gleich. Ein aelteres
// Programm laese zwei Punkte an einer Stelle als einen und Pedal-Rampen als Stufen.
// 20 (S266, SPT-3, Entscheide TP1 a, TP1-1 a): die Tempo-Spur `tempo` am Loop (Stelle in
// Schritten, BPM, q der Rampe), immer geschrieben — ein aelteres Programm spielte still im
// festen Tempo.
// 21 (S280, 34m-10e, AT3-1 a): die Linien des Kerns `lines` in `lanes` (etwa `breath`, `lip`
// am Blech), immer geschrieben — ein aelteres Programm liess sie still weg.
// 22 (S281, 34m-10f-2, AZ1 a): die Atemzeichen `breaths` in `lanes` (Stelle in Schritten,
// Dauer in Sekunden), immer geschrieben — ein aelteres Programm spielte die Noten ungekuerzt;
// dazu (34m-10f-3, LV1 a, FS1-1 a) am Instrument-Muster die Lunge `lungs` (`on`, `capacity` in Litern,
// `dynamicScale`),
// immer geschrieben — ein aelteres Programm spielte ohne Lunge.
// 23 (S284, 34m-10f-8, EA1 a): ein Atemzeichen in `breaths` als Tripel [Schritt, Dauer, Menge] (Menge
// 0,05 … 1 des Vorrats), immer geschrieben; ein Paar aus Fassung 22 atmet ganz — ein aelteres Programm
// liest die Menge nicht und atmet an jedem Zeichen ganz.
// 24 (S295, 34m-10h-3, BH1 a): die Artikulation Soft tongue (512) an der Note; Legato (16) und Slide (32)
// binden jetzt auch geblasene Noten — ein aelteres Programm liess das Bit weg und stiesse jede Note neu an.
// 25 (S304, 31g, RG2 a): das obere Manual des Cembalos (1024) an der Note — ein aelteres Programm liess das Bit weg und
// spielte die Note auf dem unteren.
// Geschrieben wird immer die neueste.
constexpr int kVersion = kLoopFormatVersion;
constexpr int kVersionOldest = 2;
const QString kKitPrefix = QStringLiteral("kit:");
const QString kLibraryPrefix = QStringLiteral("lib:");
const QString kFrozenPrefix = QStringLiteral("frozen:");
const QString kArtDrumkit = QStringLiteral("drumkit");
const QString kArtInstrument = QStringLiteral("instrument");
const QString kArtWave = QStringLiteral("wave");

/// Sieht der Text aus wie ein Abdruck (`clipAbdruck`: 40 Zeichen 0–9, a–f)?
bool isFingerprint(const QString& text)
{
    return text.size() == 40 && std::all_of(text.begin(), text.end(), [](QChar z) {
               return (z >= u'0' && z <= u'9') || (z >= u'a' && z <= u'f');
           });
}
const QString kTonePrefix = QStringLiteral("inst:");
const QString kInstrumentDefault = QStringLiteral("piano");
const QString kInstrumentExtension = QStringLiteral(".lvinst");
const QString kKitExtension = QStringLiteral(".lvkit");

// Pfade wie in der `.lvcomp` (composer/Komposition.cpp): relativ zum Ordner
// der Datei, wenn das Sample darunter liegt, sonst absolut.
QString forFile(const QString& file, const QString& baseFolder)
{
    if (file.isEmpty() || baseFolder.isEmpty()) return QDir::fromNativeSeparators(file);
    const QString rel = QDir(baseFolder).relativeFilePath(file);
    if (rel.startsWith(QStringLiteral("..")) || QFileInfo(rel).isAbsolute())
        return QDir::fromNativeSeparators(file);
    return rel;
}

QString fromFile(const QString& entry, const QString& baseFolder)
{
    if (entry.isEmpty()) return {};
    if (QFileInfo(entry).isAbsolute() || baseFolder.isEmpty())
        return QDir::cleanPath(QDir::fromNativeSeparators(entry));
    return QDir::cleanPath(QDir(baseFolder).absoluteFilePath(entry));
}

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

/// Qt schreibt jede Zahl einer Liste auf eine eigene Zeile — bei 64 Schritten
/// je Spur wird die Datei unlesbar lang. Listen, die nur Zahlen enthalten,
/// kommen hier auf eine Zeile.
QByteArray numberSeriesOnOneLine(const QByteArray& json)
{
    static const QRegularExpression kSeries(QStringLiteral("\\[\\s*(-?[0-9][-0-9.eE+,\\s]*)\\]"));
    static const QRegularExpression kWhitespace(QStringLiteral("\\s+"));
    const QString text = QString::fromUtf8(json);
    QString out;
    out.reserve(text.size());
    qsizetype position = 0;
    QRegularExpressionMatchIterator matches = kSeries.globalMatch(text);
    while (matches.hasNext())
    {
        const QRegularExpressionMatch m = matches.next();
        out += QStringView(text).mid(position, m.capturedStart() - position);
        out += QLatin1Char('[') + m.captured(1).remove(kWhitespace).replace(QLatin1Char(','), QStringLiteral(", ")) +
               QLatin1Char(']');
        position = m.capturedEnd();
    }
    out += QStringView(text).mid(position);
    return out.toUtf8();
}

// --- Effekte am Clip ---

struct TimeName
{
    EchoTime time;
    const char* name;
};
constexpr TimeName kEchoTimes[] = {
    {EchoTime::Sixteenth, "1/16"}, {EchoTime::Eighth, "1/8"}, {EchoTime::DottedEighth, "1/8d"},
    {EchoTime::Quarter, "1/4"},      {EchoTime::Half, "1/2"},
};

QString echoTimeName(EchoTime time)
{
    for (const TimeName& z : kEchoTimes)
        if (z.time == time) return QLatin1String(z.name);
    return QLatin1String(kEchoTimes[2].name);
}

const QString kEffectBlockFilter = QStringLiteral("filter");
const QString kEffectBlockDistortion = QStringLiteral("distortion");
const QString kEffectBlockEcho = QStringLiteral("echo");
const QString kEffectBlockReverb = QStringLiteral("reverb");
const QString kEffectBlockSidechain = QStringLiteral("sidechain");

void sanitizeEffectBlock(ClipFilter& f)
{
    const ClipFilter defaultValue;
    if (f.art < FilterArt::LowPass || f.art > FilterArt::Bandpass) f.art = defaultValue.art;
    f.hz = inLimits(f.hz, kClipFilterHzMin, kClipFilterHzMax, defaultValue.hz);
    f.resonance = inLimits(f.resonance, 0.0, 1.0, defaultValue.resonance);
}

void sanitizeEffectBlock(ClipDistortion& v)
{
    const ClipDistortion defaultValue;
    v.drive = inLimits(v.drive, 0.0, 1.0, defaultValue.drive);
    v.tone = inLimits(v.tone, 0.0, 1.0, defaultValue.tone);
    v.mix = inLimits(v.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipEcho& e)
{
    const ClipEcho defaultValue;
    if (e.time < EchoTime::Sixteenth || e.time > EchoTime::Half) e.time = defaultValue.time;
    e.feedback = inLimits(e.feedback, 0.0, kEchoFeedbackMax, defaultValue.feedback);
    e.damping = inLimits(e.damping, 0.0, 1.0, defaultValue.damping);
    e.mix = inLimits(e.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipHall& h)
{
    const ClipHall defaultValue;
    h.size = inLimits(h.size, 0.0, 1.0, defaultValue.size);
    h.seconds = inLimits(h.seconds, kReverbSecMin, kReverbSecMax, defaultValue.seconds);
    h.damping = inLimits(h.damping, 0.0, 1.0, defaultValue.damping);
    h.mix = inLimits(h.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipSidechain& s)
{
    const ClipSidechain defaultValue;
    s.channel = std::max(0, s.channel);
    s.depthDb = inLimits(s.depthDb, 0.0, kSidechainDepthMaxDb, defaultValue.depthDb);
    s.attackMs = inLimits(s.attackMs, kSidechainAttackMinMs, kSidechainAttackMaxMs, defaultValue.attackMs);
    s.releaseMs = inLimits(s.releaseMs, kSidechainReleaseMinMs, kSidechainReleaseMaxMs, defaultValue.releaseMs);
}

/// Die Reihe eines Clips: hoechstens `kBausteineMax` (K4 a — was dahinter
/// steht, faellt weg), jeder Wert in seinen Grenzen.
void sanitizeEffects(ClipEffects& e)
{
    if (e.series.size() > static_cast<std::size_t>(kEffectBlocksMax))
        e.series.erase(e.series.begin() + kEffectBlocksMax, e.series.end());
    for (ClipEffectBlock& effectBlock : e.series)
        std::visit([](auto& values) { sanitizeEffectBlock(values); }, effectBlock);
}

QJsonObject effectBlockToJson(const ClipFilter& f)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockFilter;
    v[QStringLiteral("on")] = f.an;
    v[QStringLiteral("filterType")] = filterArtName(f.art);
    v[QStringLiteral("cutoff")] = f.hz;
    v[QStringLiteral("resonance")] = f.resonance;
    return v;
}

QJsonObject effectBlockToJson(const ClipDistortion& w)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockDistortion;
    v[QStringLiteral("on")] = w.an;
    v[QStringLiteral("drive")] = w.drive;
    v[QStringLiteral("tone")] = w.tone;
    v[QStringLiteral("mix")] = w.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipEcho& e)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockEcho;
    v[QStringLiteral("on")] = e.an;
    v[QStringLiteral("time")] = echoTimeName(e.time);
    v[QStringLiteral("feedback")] = e.feedback;
    v[QStringLiteral("damping")] = e.damping;
    v[QStringLiteral("mix")] = e.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipHall& h)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockReverb;
    v[QStringLiteral("on")] = h.an;
    v[QStringLiteral("size")] = h.size;
    v[QStringLiteral("decay")] = h.seconds;
    v[QStringLiteral("damping")] = h.damping;
    v[QStringLiteral("mix")] = h.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipSidechain& s)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockSidechain;
    v[QStringLiteral("on")] = s.an;
    v[QStringLiteral("channel")] = s.channel;
    v[QStringLiteral("depth")] = s.depthDb;
    v[QStringLiteral("attack")] = s.attackMs;
    v[QStringLiteral("release")] = s.releaseMs;
    return v;
}

/// Die Reihe als Liste `path`, von vorn nach hinten. Ein Clip ohne Bausteine
/// traegt das Feld nicht; ein ausgeschalteter Baustein steht mit seinen Werten da.
QJsonArray chainToJson(const ClipEffects& e)
{
    QJsonArray series;
    for (const ClipEffectBlock& effectBlock : e.series)
        series.append(std::visit([](const auto& values) { return effectBlockToJson(values); }, effectBlock));
    return series;
}

ClipFilter filterFromJson(const QJsonObject& v)
{
    ClipFilter f;
    f.an = v.value(QStringLiteral("on")).toBool(false);
    f.art = filterKindFrom(v.value(QStringLiteral("filterType")).toString());
    f.hz = v.value(QStringLiteral("cutoff")).toDouble(f.hz);
    f.resonance = v.value(QStringLiteral("resonance")).toDouble(f.resonance);
    return f;
}

ClipDistortion distortionFromJson(const QJsonObject& v)
{
    ClipDistortion w;
    w.an = v.value(QStringLiteral("on")).toBool(false);
    w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
    w.tone = v.value(QStringLiteral("tone")).toDouble(w.tone);
    w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
    return w;
}

ClipEcho echoFromJson(const QJsonObject& v, QStringList* report)
{
    ClipEcho e;
    e.an = v.value(QStringLiteral("on")).toBool(false);
    if (const QJsonValue time = v.value(QStringLiteral("time")); !time.isUndefined())
    {
        const QString name = time.toString();
        const auto* matches = std::find_if(std::begin(kEchoTimes), std::end(kEchoTimes),
                                           [&name](const TimeName& z) { return name == QLatin1String(z.name); });
        if (matches != std::end(kEchoTimes))
            e.time = matches->time;
        else if (report != nullptr)
        {
            const QString row = QStringLiteral("Unknown echo time '%1'").arg(name);
            if (!report->contains(row)) report->append(row);
        }
    }
    e.feedback = v.value(QStringLiteral("feedback")).toDouble(e.feedback);
    e.damping = v.value(QStringLiteral("damping")).toDouble(e.damping);
    e.mix = v.value(QStringLiteral("mix")).toDouble(e.mix);
    return e;
}

ClipHall reverbFromJson(const QJsonObject& v)
{
    ClipHall h;
    h.an = v.value(QStringLiteral("on")).toBool(false);
    h.size = v.value(QStringLiteral("size")).toDouble(h.size);
    h.seconds = v.value(QStringLiteral("decay")).toDouble(h.seconds);
    h.damping = v.value(QStringLiteral("damping")).toDouble(h.damping);
    h.mix = v.value(QStringLiteral("mix")).toDouble(h.mix);
    return h;
}

ClipSidechain sidechainFromJson(const QJsonObject& v)
{
    ClipSidechain s;
    s.an = v.value(QStringLiteral("on")).toBool(false);
    s.channel = v.value(QStringLiteral("channel")).toInt(0);
    s.depthDb = v.value(QStringLiteral("depth")).toDouble(s.depthDb);
    s.attackMs = v.value(QStringLiteral("attack")).toDouble(s.attackMs);
    s.releaseMs = v.value(QStringLiteral("release")).toDouble(s.releaseMs);
    return s;
}

/// Die Liste `path` (seit Fassung 5). Einen Baustein, den dieses Programm
/// nicht kennt, laesst es weg — das steht im Bericht.
ClipEffects chainFromJson(const QJsonArray& series, QStringList* report)
{
    ClipEffects e;
    for (const QJsonValue& entry : series)
    {
        const QJsonObject v = entry.toObject();
        const QString art = v.value(QStringLiteral("type")).toString();
        if (art == kEffectBlockFilter)
            e.series.emplace_back(filterFromJson(v));
        else if (art == kEffectBlockDistortion)
            e.series.emplace_back(distortionFromJson(v));
        else if (art == kEffectBlockEcho)
            e.series.emplace_back(echoFromJson(v, report));
        else if (art == kEffectBlockReverb)
            e.series.emplace_back(reverbFromJson(v));
        else if (art == kEffectBlockSidechain)  // seit Fassung 17
            e.series.emplace_back(sidechainFromJson(v));
        else if (report != nullptr)
        {
            const QString row = QStringLiteral("Unknown effect '%1'").arg(art);
            if (!report->contains(row)) report->append(row);
        }
    }
    return e;
}

/// Das Feld `effects` bis Fassung 4: drei feste Effekte, von denen nur in der
/// Datei stand, was von der Vorgabe abwich. Daraus wird die Reihe in der
/// Folge, in der sie gerechnet wurden — Distortion, Echo, Reverb; was nicht
/// in der Datei stand, wird kein Baustein.
ClipEffects effectsFromJson(const QJsonObject& o, QStringList* report)
{
    ClipEffects e;
    if (const QJsonValue value = o.value(kEffectBlockDistortion); value.isObject())
        e.series.emplace_back(distortionFromJson(value.toObject()));
    if (const QJsonValue value = o.value(kEffectBlockEcho); value.isObject())
        e.series.emplace_back(echoFromJson(value.toObject(), report));
    if (const QJsonValue value = o.value(kEffectBlockReverb); value.isObject())
        e.series.emplace_back(reverbFromJson(value.toObject()));
    return e;
}

// --- Klaenge und Wave-Muster ---

/// Die Zeile fuer den Bericht, wenn ein genannter Klang fehlt — ein eigenes oder
/// mitgeliefertes Sample, eine Datei; leer = er ist da (oder ein Klang des Kits, oder keiner).
QString missingSound(const QString& sound)
{
    if (isOwnSound(sound) || isLibrarySound(sound))
    {
        const QString file = sampleFile(sound);
        if (file.isEmpty() || !QFileInfo::exists(file)) return QStringLiteral("Sample not found: %1").arg(sound);
        return {};
    }
    if (!sound.isEmpty() && !isKitSound(sound) && !QFileInfo::exists(sound))
        return QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(sound));
    return {};
}

/// Ein Wave-Muster in `o` (Name, Takte und Art stehen schon da): seit Fassung 16, alle
/// Felder immer geschrieben.
QJsonObject waveAlsJson(const Pattern& m, const QString& baseFolder, QJsonObject o)
{
    const WaveSpec& w = m.wave;
    // eine Nennung wie eine Sample-Schicht (WV2 a): ein eigenes oder mitgeliefertes beim Namen
    o[QStringLiteral("file")] =
        isBundledSound(w.file) || isOwnSound(w.file) ? w.file : forFile(w.file, baseFolder);
    o[QStringLiteral("start")] = w.start;
    o[QStringLiteral("end")] = w.end;
    o[QStringLiteral("offset")] = w.offset;
    o[QStringLiteral("gain")] = w.gainDb;
    o[QStringLiteral("fadeIn")] = w.fadeInMs;
    o[QStringLiteral("fadeOut")] = w.fadeOutMs;
    o[QStringLiteral("referenceBpm")] = w.referenceBpm;
    o[QStringLiteral("followTempo")] = w.followsTempo;
    o[QStringLiteral("pitchMethod")] = pitchKindName(w.pitchKind);
    o[QStringLiteral("lanes")] = timeLanesToJson(m.timeLanes);
    // Autotune: je Abschnitt eine Zeile Anfang, Ende, Zielton, Cent, Strength, Speed
    QJsonArray sections;
    for (const AutotuneSection& a : w.autotune.sections)
        sections.append(QJsonArray{a.start, a.end, a.targetPitch, a.targetCent, a.strength, a.speedMs});
    o[QStringLiteral("autotune")] = QJsonObject{
        {QStringLiteral("key"), w.autotune.rootNote},
        {QStringLiteral("scale"), scaleName(w.autotune.scale)},
        {QStringLiteral("strength"), w.autotune.strength},
        {QStringLiteral("speed"), w.autotune.speedMs},
        {QStringLiteral("sections"), sections},
    };
    // die Herkunft nach Bounce (WV7 a) in der Huelle einer `.lvclip` (§4o); leer = keine
    o[QStringLiteral("origin")] =
        w.origin.empty() ? QJsonObject{} : exchangeToJson(ExchangeKind::Clip, w.origin.clip(), baseFolder);
    return o;
}

void waveFromJson(const QJsonObject& o, Pattern& m, const QString& baseFolder, QStringList* report)
{
    WaveSpec& w = m.wave;
    const QString file = o.value(QStringLiteral("file")).toString();
    w.file = isBundledSound(file) || isOwnSound(file) ? file : fromFile(file, baseFolder);
    if (report != nullptr)
        if (const QString row = missingSound(w.file); !row.isEmpty() && !report->contains(row))
            report->append(row);
    w.start = o.value(QStringLiteral("start")).toDouble(0.0);
    w.end = o.value(QStringLiteral("end")).toDouble(0.0);
    w.offset = o.value(QStringLiteral("offset")).toDouble(0.0);
    w.gainDb = o.value(QStringLiteral("gain")).toDouble(0.0);
    w.fadeInMs = o.value(QStringLiteral("fadeIn")).toDouble(0.0);
    w.fadeOutMs = o.value(QStringLiteral("fadeOut")).toDouble(0.0);
    w.referenceBpm = o.value(QStringLiteral("referenceBpm")).toDouble(120.0);
    w.followsTempo = o.value(QStringLiteral("followTempo")).toBool(false);
    w.pitchKind = pitchKindFromName(o.value(QStringLiteral("pitchMethod")).toString());
    m.timeLanes = timeLanesFromJson(o.value(QStringLiteral("lanes")).toObject());
    const QJsonObject autotune = o.value(QStringLiteral("autotune")).toObject();
    w.autotune.rootNote = autotune.value(QStringLiteral("key")).toInt(0);
    w.autotune.scale = scaleFromName(autotune.value(QStringLiteral("scale")).toString());
    w.autotune.strength = autotune.value(QStringLiteral("strength")).toDouble(w.autotune.strength);
    w.autotune.speedMs = autotune.value(QStringLiteral("speed")).toDouble(w.autotune.speedMs);
    for (const QJsonValue& av : autotune.value(QStringLiteral("sections")).toArray())
    {
        const QJsonArray values = av.toArray();
        if (values.size() < 3) continue;
        AutotuneSection a;
        a.start = values[0].toDouble();
        a.end = values[1].toDouble();
        a.targetPitch = values[2].toInt(60);
        a.targetCent = values.size() > 3 ? values[3].toInt(0) : 0;
        a.strength = values.size() > 4 ? values[4].toDouble(w.autotune.strength) : w.autotune.strength;
        a.speedMs = values.size() > 5 ? values[5].toDouble(w.autotune.speedMs) : w.autotune.speedMs;
        w.autotune.sections.push_back(a);
    }
    const QJsonObject origin = o.value(QStringLiteral("origin")).toObject();
    if (origin.isEmpty()) return;
    // was in der Herkunft fehlt, meldet erst *Bounce again* — gespielt wird sie nicht
    Loop clip;
    if (exchangeFromJson(origin, ExchangeKind::Clip, clip, baseFolder))
        w.origin = Origin(std::move(clip));
    else if (report != nullptr)
        report->append(QStringLiteral("Bounce origin not readable: %1").arg(m.name));
}

}  // namespace

double echoBeats(EchoTime time)
{
    switch (time)
    {
        case EchoTime::Sixteenth: return 0.25;
        case EchoTime::Eighth: return 0.5;
        case EchoTime::DottedEighth: return 0.75;
        case EchoTime::Quarter: return 1.0;
        case EchoTime::Half: return 2.0;
    }
    return 0.75;
}

bool isKitSound(const QString& sound)
{
    return sound.startsWith(kKitPrefix);
}

bool isLibrarySound(const QString& sound)
{
    return sound.startsWith(kLibraryPrefix);
}

bool isBundledSound(const QString& sound)
{
    return isKitSound(sound) || isLibrarySound(sound);
}

QString pathForFile(const QString& file, const QString& baseFolder)
{
    return forFile(file, baseFolder);
}

QString pathFromFile(const QString& entry, const QString& baseFolder)
{
    return fromFile(entry, baseFolder);
}

bool isOwnSound(const QString& sound)
{
    return isOwnSample(sound);
}

std::vector<CoreLaneValue> sanitizeCoreLanes(std::vector<CoreLaneValue> values)
{
    std::vector<CoreLaneValue> out;
    for (CoreLaneValue& w : values)
    {
        w.name = w.name.trimmed();
        if (w.name.isEmpty() || !std::isfinite(w.value)) continue;
        if (!std::all_of(w.name.begin(), w.name.end(), [](QChar c) { return c.isLetter() && c.unicode() < 128; })) continue;
        const auto da = std::find_if(out.begin(), out.end(), [&w](const CoreLaneValue& x) { return x.name == w.name; });
        if (da != out.end())
            da->value = w.value;  // der letzte gilt
        else
            out.push_back(std::move(w));
    }
    std::sort(out.begin(), out.end(), [](const CoreLaneValue& a, const CoreLaneValue& b) { return a.name < b.name; });
    return out;
}

QJsonObject coreLanesToJson(const std::vector<CoreLaneValue>& values)
{
    QJsonObject o;
    for (const CoreLaneValue& w : sanitizeCoreLanes(values)) o[w.name] = w.value;
    return o;
}

std::vector<CoreLaneValue> coreLanesFromJson(const QJsonObject& object)
{
    std::vector<CoreLaneValue> values;
    for (auto it = object.begin(); it != object.end(); ++it)
        if (it.value().isDouble()) values.push_back(CoreLaneValue{it.key(), it.value().toDouble()});
    return sanitizeCoreLanes(std::move(values));
}

QString Track::isPlaying() const
{
    if (instrument.isEmpty()) return sound;
    if (coreTracks.empty()) return toneSound(instrument, height, durationMs);  // derselbe Name wie bis Stufe 34h
    ToneSpec tone;
    tone.instrument = instrument;
    tone.height = height;
    tone.durationMs = durationMs;
    tone.coreTracks = coreTracks;
    return toneSound(tone);
}

bool isTone(const QString& sound)
{
    return sound.startsWith(kTonePrefix);
}

QString toneSound(const QString& instrument, int height, int durationMs)
{
    return QStringLiteral("%1%2:%3:%4").arg(kTonePrefix, instrument).arg(height).arg(durationMs);
}

QString instrumentDefault()
{
    return kInstrumentDefault;
}

bool isInstrumentFile(const QString& soundRef)
{
    return soundRef.endsWith(kInstrumentExtension, Qt::CaseInsensitive);
}

QString toneSound(const ToneSpec& tone)
{
    QString name = toneSound(tone.instrument, tone.height, tone.durationMs);
    if (tone.stringIndex >= 0) name += QStringLiteral(":s%1").arg(tone.stringIndex);
    if (tone.partial > 1) name += QStringLiteral(":h%1").arg(tone.partial);  // seit Stufe 24b
    if (tone.direction == Direction::Up) name += QStringLiteral(":u");
    if ((tone.articulations & kPalmMute) != 0) name += QStringLiteral(":m");
    if ((tone.articulations & kTapping) != 0) name += QStringLiteral(":t");
    // seit Stufe 34m-8 (BW1 a, BW2 a): Fall, Doit, Growl
    if ((tone.articulations & kFall) != 0) name += QStringLiteral(":f");
    if ((tone.articulations & kDoit) != 0) name += QStringLiteral(":d");
    if ((tone.articulations & kGrowl) != 0) name += QStringLiteral(":g");
    if ((tone.articulations & kUpperManual) != 0) name += QStringLiteral(":o");  // seit S304 (RG2 a)
    // seit Stufe 25b (S-L6 a): der Verlauf und der Bend, lesbar
    if (!tone.contour.empty())
    {
        QStringList parts;
        for (const ToneChange& w : tone.contour)
        {
            QString part = QStringLiteral("%1%2%3").arg(w.ms).arg(w.glides ? QLatin1Char('g') : w.soft ? QLatin1Char('w') : QLatin1Char('l')).arg(w.height);
            if (w.velocityLevel) part += QLatin1Char('a') + QString::number(*w.velocityLevel);  // seit 34m-10h-3
            if (w.growl) part += QLatin1Char('g');
            parts << part;
        }
        name += QStringLiteral(":v") + parts.join(QLatin1Char(','));
    }
    if (!tone.bend.empty())
    {
        QStringList parts;
        for (const ToneBend& b : tone.bend) parts << QStringLiteral("%1-%2").arg(b.ms).arg(b.quarter);
        name += QStringLiteral(":b") + parts.join(QLatin1Char(','));
    }
    // seit Stufe 28c-1b: die Spuren Pitch und Vibrato, je Punkt ms und Cent; seit 28c-2b
    // Expression, je Punkt ms und Tausendstel
    const auto contourText = [](const auto& points, auto value) {
        QStringList parts;
        for (const auto& p : points) parts << QStringLiteral("%1=%2").arg(p.ms).arg(p.*value);
        return parts.join(QLatin1Char(','));
    };
    if (!tone.pitch.empty()) name += QStringLiteral(":q") + contourText(tone.pitch, &TonePoint::cent);
    if (!tone.vibrato.empty()) name += QStringLiteral(":w") + contourText(tone.vibrato, &TonePoint::cent);
    if (!tone.patternExpression.empty()) name += QStringLiteral(":x") + contourText(tone.patternExpression, &LevelPoint::thousandths);
    if (!tone.clipExpression.empty()) name += QStringLiteral(":y") + contourText(tone.clipExpression, &LevelPoint::thousandths);
    if (tone.part != TonePart::All) name += QStringLiteral(":p%1").arg(static_cast<int>(tone.part));  // seit Stufe 25c
    // seit Stufe 34h-5 (TM2 a): die festen Werte der Spuren des Kerns, geordnet
    if (const std::vector<CoreLaneValue> values = sanitizeCoreLanes(tone.coreTracks); !values.empty())
    {
        QStringList parts;
        for (const CoreLaneValue& w : values) parts << w.name + QLatin1Char('=') + QString::number(w.value, 'g', 12);
        name += QStringLiteral(":k") + parts.join(QLatin1Char(','));
    }
    // seit Stufe 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit
    if (!tone.switchContour.empty())
    {
        QStringList lanes;
        for (const SwitchContour& v : tone.switchContour)
        {
            QStringList points;
            for (const SwitchPoint& p : v.points) points << QStringLiteral("%1=%2").arg(p.ms).arg(QString::number(p.value, 'g', 12));
            lanes << v.name + QLatin1Char('@') + points.join(QLatin1Char(','));
        }
        name += QStringLiteral(":z") + lanes.join(QLatin1Char('/'));
    }
    if (tone.seed != 0) name += QStringLiteral(":r%1").arg(tone.seed);  // seit Stufe 34m-10d-1 (SA1 a)
    if (tone.velocityLevel < 0) name += QStringLiteral(":a%1").arg(tone.velocityLevel);  // seit Stufe 31a (HK2 a)
    if (tone.endMs > 0) name += QStringLiteral(":e%1").arg(tone.endMs);
    return name;
}

namespace
{

/// `:v240l59,480g62` — je Wechsel ms, `l`, `g` oder (34m-10h-3) `w`, die Tonhoehe; an geblasenen Noten dahinter `a<stufe>`
/// und `g` bei Growl (`240w62a-6g`).
bool parseContour(QStringView text, std::vector<ToneChange>& contour)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        qsizetype art = 0;
        while (art < part.size() && part[art].isDigit()) ++art;
        if (art == 0 || art + 1 >= part.size()) return false;
        const QChar character = part[art];
        if (character != QLatin1Char('l') && character != QLatin1Char('g') && character != QLatin1Char('w')) return false;
        bool msOk = false;
        bool pitchOk = false;
        const int ms = part.left(art).toInt(&msOk);
        ToneChange w{ms, 0, character == QLatin1Char('g'), character == QLatin1Char('w')};
        QStringView rest = part.mid(art + 1);
        if (rest.endsWith(QLatin1Char('g')))
        {
            w.growl = true;
            rest.chop(1);
        }
        if (const qsizetype a = rest.indexOf(QLatin1Char('a')); a >= 0)
        {
            bool velocityLevelOk = false;
            w.velocityLevel = rest.mid(a + 1).toInt(&velocityLevelOk);
            if (!velocityLevelOk || *w.velocityLevel > 0) return false;
            rest = rest.left(a);
        }
        w.height = rest.toInt(&pitchOk);
        if (!msOk || !pitchOk) return false;
        contour.push_back(w);
    }
    return !contour.empty();
}
/// `:b0-0,90-8` — je Punkt ms und Viertel.
bool parseBend(QStringView text, std::vector<ToneBend>& bend)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype tick = part.indexOf(QLatin1Char('-'));
        if (tick <= 0) return false;
        bool msOk = false;
        bool quarterOk = false;
        const int ms = part.left(tick).toInt(&msOk);
        const int quarter = part.mid(tick + 1).toInt(&quarterOk);
        if (!msOk || !quarterOk || ms < 0 || quarter < 0) return false;
        bend.push_back(ToneBend{ms, quarter});
    }
    return !bend.empty();
}
/// `:q0=0,500=-150` — je Punkt ms und Cent (Stufe 28c-1b; der Wert darf negativ sein);
/// `:x0=1000,500=250` — je Punkt ms und Tausendstel (Stufe 28c-2b; 0 … 1000).
template <class Point>
bool parsePoints(QStringView text, std::vector<Point>& points)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype same = part.indexOf(QLatin1Char('='));
        if (same <= 0) return false;
        bool msOk = false;
        bool valueOk = false;
        const int ms = part.left(same).toInt(&msOk);
        const int value = part.mid(same + 1).toInt(&valueOk);
        if (!msOk || !valueOk || ms < 0) return false;
        if constexpr (std::is_same_v<Point, LevelPoint>)
            if (value < 0 || value > 1000) return false;
        points.push_back(Point{ms, value});
    }
    return !points.empty();
}

/// `:zmute@0=2/wah@0=1,120=1,120=0` — je Schalter-Spur der Name, `@`, die Punkte ms=wert (Stufe 34m-8, BW5 a).
bool parseSwitchContour(QStringView text, std::vector<SwitchContour>& contour)
{
    for (const QStringView lane : text.split(QLatin1Char('/')))
    {
        const qsizetype at = lane.indexOf(QLatin1Char('@'));
        if (at <= 0) return false;
        SwitchContour v{lane.left(at).toString(), {}};
        for (const QStringView part : lane.mid(at + 1).split(QLatin1Char(',')))
        {
            const qsizetype same = part.indexOf(QLatin1Char('='));
            if (same <= 0) return false;
            bool msOk = false, valueOk = false;
            const int ms = part.left(same).toInt(&msOk);
            const double value = part.mid(same + 1).toDouble(&valueOk);
            if (!msOk || !valueOk || ms < 0) return false;
            v.points.push_back({ms, value});
        }
        contour.push_back(std::move(v));
    }
    return !contour.empty();
}

/// `:kroll=1,stroke=4` — je Wert der Name (Buchstaben) und die Zahl (Stufe 34h-5).
bool parseCoreLanes(QStringView text, std::vector<CoreLaneValue>& values)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype same = part.indexOf(QLatin1Char('='));
        if (same <= 0) return false;
        bool ok = false;
        const double value = part.mid(same + 1).toDouble(&ok);
        if (!ok) return false;
        values.push_back(CoreLaneValue{part.left(same).toString(), value});
    }
    return !values.empty();
}

/// Den Namen eines Tons zerlegen (ohne Vorsatz). Von hinten: die Zusaetze
/// `:e<ms>`, `:s<n>` (seit Stufe 23b), `:h<n>`, `:u`, `:m`, `:t` (seit Stufe
/// 24b), `:v…`, `:b…` (seit Stufe 25b), `:q…`, `:w…` (seit Stufe 28c-1b), `:x…`, `:y…` (seit Stufe 28c-2b),
/// `:p1`, `:p2` (seit Stufe 25c), `:a<stufe>` (seit Stufe 31a), dann Dauer und Tonhoehe als reine Zahlen — davor
/// das Instrument, das als Pfad selbst einen Doppelpunkt tragen kann (C:/…).
bool parseToneRemainder(QString rest, ToneSpec& tone)
{
    ToneSpec extra;
    for (int round = 0; round < 20; ++round)
    {
        const qsizetype before = rest.lastIndexOf(QLatin1Char(':'));
        if (before < 0 || before + 2 > rest.size()) break;
        const QStringView piece = QStringView(rest).mid(before + 1);
        if (piece == QLatin1String("u"))
            extra.direction = Direction::Up;
        else if (piece == QLatin1String("p1"))
            extra.part = TonePart::Following;
        else if (piece == QLatin1String("p2"))
            extra.part = TonePart::Own;
        else if (piece == QLatin1String("m"))
            extra.articulations |= kPalmMute;
        else if (piece == QLatin1String("t"))
            extra.articulations |= kTapping;
        else if (piece == QLatin1String("f"))
            extra.articulations |= kFall;
        else if (piece == QLatin1String("d"))
            extra.articulations |= kDoit;
        else if (piece == QLatin1String("g"))
            extra.articulations |= kGrowl;
        else if (piece == QLatin1String("o"))
            extra.articulations |= kUpperManual;
        else if (piece.front() == QLatin1Char('v') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parseContour(piece.mid(1), extra.contour)) return false;
        }
        else if (piece.front() == QLatin1Char('b') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parseBend(piece.mid(1), extra.bend)) return false;
        }
        else if (piece.front() == QLatin1Char('q') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.pitch)) return false;
        }
        else if (piece.front() == QLatin1Char('w') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.vibrato)) return false;
        }
        else if (piece.front() == QLatin1Char('x') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.patternExpression)) return false;
        }
        else if (piece.front() == QLatin1Char('y') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.clipExpression)) return false;
        }
        else if (piece.front() == QLatin1Char('k') && piece.size() > 1 && piece[1].isLetter())
        {
            // seit Stufe 34h-5 (TM2 a): feste Werte der Spuren des Kerns
            if (!parseCoreLanes(piece.mid(1), extra.coreTracks)) return false;
            extra.coreTracks = sanitizeCoreLanes(std::move(extra.coreTracks));
        }
        else if (piece.front() == QLatin1Char('z') && piece.size() > 1 && piece[1].isLetter())
        {
            // seit Stufe 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit
            if (!parseSwitchContour(piece.mid(1), extra.switchContour)) return false;
        }
        else if (piece.front() == QLatin1Char('r') && piece.size() > 1 && piece[1].isDigit())
        {
            // seit Stufe 34m-10d-1 (SA1 a): die Saat eines Kerns mit Zufall, nie 0
            bool ok = false;
            const qulonglong seed = piece.mid(1).toULongLong(&ok);
            if (!ok || seed == 0 || seed > 0xFFFFFFFFull) return false;
            extra.seed = static_cast<std::uint32_t>(seed);
        }
        else if (piece.front() == QLatin1Char('a') && piece.size() > 2 && piece[1] == QLatin1Char('-'))
        {
            // seit Stufe 31a (HK2 a): die Anschlagstufe, immer unter 0
            bool ok = false;
            const int velocityLevel = piece.mid(1).toInt(&ok);
            if (!ok || velocityLevel >= 0) return false;
            extra.velocityLevel = velocityLevel;
        }
        else
        {
            const QChar art = piece.front();
            if (art != QLatin1Char('s') && art != QLatin1Char('e') && art != QLatin1Char('h')) break;
            bool ok = false;
            const int value = piece.mid(1).toInt(&ok);
            if (!ok || value < 0) return false;
            (art == QLatin1Char('s') ? extra.stringIndex : art == QLatin1Char('e') ? extra.endMs : extra.partial) = value;
        }
        rest.truncate(before);
    }
    const qsizetype beforeDuration = rest.lastIndexOf(QLatin1Char(':'));
    const qsizetype beforePitch = beforeDuration > 0 ? rest.lastIndexOf(QLatin1Char(':'), beforeDuration - 1) : -1;
    if (beforePitch <= 0) return false;
    bool pitchOk = false;
    bool durationOk = false;
    const int h = rest.mid(beforePitch + 1, beforeDuration - beforePitch - 1).toInt(&pitchOk);
    const int ms = rest.mid(beforeDuration + 1).toInt(&durationOk);
    if (!pitchOk || !durationOk || ms <= 0) return false;
    extra.instrument = rest.left(beforePitch);
    extra.height = h;
    extra.durationMs = ms;
    tone = std::move(extra);
    return true;
}

}  // namespace

bool parseTone(const QString& sound, ToneSpec& tone)
{
    return isTone(sound) && parseToneRemainder(sound.mid(kTonePrefix.size()), tone);
}

bool parseTone(const QString& sound, QString& instrument, int& height, int& durationMs)
{
    ToneSpec tone;
    if (!parseTone(sound, tone)) return false;
    instrument = tone.instrument;
    height = tone.height;
    durationMs = tone.durationMs;
    return true;
}

const Pattern* Loop::findPattern(const QString& name) const
{
    const auto it = std::find_if(pattern.begin(), pattern.end(), [&name](const Pattern& m) { return m.name == name; });
    return it == pattern.end() ? nullptr : &*it;
}

double swingOf(const Loop& loop, const Pattern& pattern)
{
    // ohne Offset genau der Swing des Loops — alte Loops rechnen Bit fuer Bit wie bis Fassung 14
    if (pattern.swingOffset == 0.0) return loop.swing;
    return std::clamp(loop.swing + pattern.swingOffset, 0.0, 1.0);
}

double Channel::gainFactor() const
{
    if (gainDb <= kChannelGainMinDb) return 0.0;  // an der unteren Grenze: −∞
    return std::pow(10.0, std::min(gainDb, kChannelGainMaxDb) / 20.0);
}

int Loop::clipBars(const LoopClip& clip) const
{
    const Pattern* m = findPattern(clip.pattern);
    return m != nullptr ? std::max(1, clip.repeats) * m->bars : 0;
}

int Loop::passBars() const
{
    int end = 0;
    for (const Channel& channel : channels)
        for (const LoopClip& clip : channel.clips) end = std::max(end, clip.startBar + clipBars(clip));
    return std::max(1, end);
}

double Loop::passMs() const
{
    if (bpm <= 0.0 || stepsPerBeat <= 0) return 0.0;
    // SPT-3: ohne Tempo-Spur genau `durchlaufSchritte() * 60000.0 / bpm / schritteJeSchlag`
    return timeline().durationMs(0.0, passSteps());
}

double Loop::barsForSeconds(int startBar, double seconds) const
{
    const double barSeconds = bpm > 0.0 ? beatsPerBar * 60.0 / bpm : 0.0;
    if (barSeconds <= 0.0 || stepsPerBeat <= 0) return 0.0;
    if (tempo.empty()) return seconds / barSeconds;
    const TempoMap axis = timeline();
    const double from = static_cast<double>(startBar) * stepsPerBar();
    return (axis.stepAtMs(axis.msAt(from) + seconds * 1000.0) - from) / stepsPerBar();
}

double Loop::secondsOfBars(int startBar, double bars) const
{
    const double barSeconds = bpm > 0.0 ? beatsPerBar * 60.0 / bpm : 0.0;
    if (barSeconds <= 0.0 || stepsPerBeat <= 0) return 0.0;
    if (tempo.empty()) return bars * barSeconds;
    const double from = static_cast<double>(startBar) * stepsPerBar();
    return timeline().durationMs(from, bars * stepsPerBar()) / 1000.0;
}

double Loop::stepsFromMs(double ms) const
{
    if (!tempo.empty() && bpm > 0.0 && stepsPerBeat > 0) return timeline().stepAtMs(ms);
    const double duration = passMs();
    return duration > 0.0 ? ms / duration * passSteps() : 0.0;
}

double Loop::positionInPattern(double step, const QString& name) const
{
    const std::vector<double> positions = positionsInPattern(step, name);
    return positions.empty() ? -1.0 : positions.front();
}

std::vector<double> Loop::positionsInPattern(double step, const QString& name) const
{
    const Pattern* m = findPattern(name);
    if (m == nullptr || step < 0.0) return {};
    const int spt = stepsPerBar();
    const double patternSteps = static_cast<double>(m->bars) * spt;
    if (patternSteps <= 0.0) return {};
    struct Match
    {
        int startBar;
        double position;
    };
    // eingeschaltete Kanaele zuerst: was man hoert, geht vor — ein ausgeschalteter nur,
    // wenn sonst keiner dort liegt
    for (const bool onlyOn : {true, false})
    {
        std::vector<Match> matches;
        for (const Channel& channel : channels)
        {
            if (onlyOn != channel.an) continue;
            for (const LoopClip& clip : channel.clips)
            {
                if (clip.pattern != name) continue;
                const double start = static_cast<double>(clip.startBar) * spt;
                const double end = start + static_cast<double>(clipBars(clip)) * spt;
                if (step >= start && step < end)
                    matches.push_back({clip.startBar, std::fmod(step - start, patternSteps)});
            }
        }
        if (matches.empty()) continue;
        if (!onlyOn) return {matches.front().position};
        // W8-2 a: der zuletzt begonnene zuerst — bei gleichem Anfang bleibt der obere Kanal vorn
        std::stable_sort(matches.begin(), matches.end(),
                         [](const Match& a, const Match& b) { return a.startBar > b.startBar; });
        std::vector<double> positions;
        positions.reserve(matches.size());
        for (const Match& t : matches) positions.push_back(t.position);
        return positions;
    }
    return {};
}

QString frozenSound(const QString& fingerprint)
{
    return kFrozenPrefix + fingerprint;
}

QString fingerprintOfSound(const QString& sound)
{
    return sound.startsWith(kFrozenPrefix) ? sound.mid(kFrozenPrefix.size()) : QString();
}

QStringList Loop::soundNames(const InstrumentLookup& strings, const Frozen& frozen) const
{
    QStringList names;
    QSet<QString> seen;
    const auto take = [&](const QString& sound) {
        if (sound.isEmpty() || seen.contains(sound)) return;
        seen.insert(sound);
        names << sound;
    };
    // eingefrorene Clips (Stufe 30f) spielen ihre Wellenform, nicht ihre Toene
    const auto isFrozen = [&](std::size_t k, const LoopClip& clip) {
        return frozen.contains({static_cast<int>(k), clip.startBar});
    };
    // ein Muster, das nur in eingefrorenen Clips liegt, braucht keine Klaenge — eines ohne
    // Clip nennt sie wie bisher
    const auto used = [&](const Pattern& m) {
        if (frozen.empty()) return true;
        bool isPlaced = false;
        for (std::size_t k = 0; k < channels.size(); ++k)
            for (const LoopClip& clip : channels[k].clips)
            {
                if (clip.pattern != m.name) continue;
                if (!isFrozen(k, clip)) return true;
                isPlaced = true;
            }
        return !isPlaced;
    };
    // die Toene der Saiteninstrumente je Vorkommen (Stufe 23b) — dieselbe Rechnung wie `plane`
    std::vector<std::vector<ClipTones>> perChannel;
    if (strings)
        for (std::size_t k = 0; k < channels.size(); ++k) perChannel.push_back(tonesInChannel(*this, k, strings));
    for (const Pattern& m : pattern)
    {
        if (!used(m)) continue;
        if (m.art == PatternKind::Wave)
        {
            // Stufe 15c (WV8 a): je Wave-Muster ein vorab gerechneter Klang; ohne Datei keiner
            if (m.wave.file.isEmpty()) continue;
            if (tempo.empty())
            {
                take(waveSoundName(waveSoundOf(*this, m)));
                continue;
            }
            // SPT-3 (SPT3-1 a): mit Tempo-Spur je Wiederholung eines Clips einer — dieselbe Rechnung wie `plane`
            for (std::size_t k = 0; k < channels.size(); ++k)
                for (const LoopClip& clip : channels[k].clips)
                {
                    if (clip.pattern != m.name || isFrozen(k, clip)) continue;
                    for (int r = 0; r < clip.repeats; ++r) take(waveSoundName(waveSoundOf(*this, m, clip.startBar, r)));
                }
            continue;
        }
        if (m.art != PatternKind::Instrument)
        {
            for (const Track& lane : m.lanes) take(lane.isPlaying());
            continue;
        }
        const InstrumentInfo info = strings ? strings(m.instrument) : InstrumentInfo{};
        if (!info.strings.isStringInstrument())
        {
            // GS-5-5: an der Harfe auch mit *Let ring*; SPT-3: mit Tempo-Spur haengt jede Dauer an ihrer Stelle
            // XB1 a (S296): mit Expression im Ton ebenso
            if (!playsPerOccurrence(m, info) && tempo.empty() && !playsExpressionInTone(*this, m, info))
            {
                for (const Note& note : m.notes)
                {
                    // Stufe 31b (HK2 a): an einer Hammer-Saite mit der Anschlagstufe — wie in `plane`
                    ToneSpec tone;
                    tone.instrument = m.instrument;
                    tone.height = note.height;
                    tone.durationMs = noteMs(note);
                    tone.velocityLevel = velocityLevelOfNote(note, info.velocityLevelInName);
                    tone.partial = partialOfNote(note, info);  // GS-5-4 (GS13 a), wie `tonImClip`
                    take(toneSound(tone));
                }
                continue;
            }
            // mit Pedal (Stufe 28b), Pitch oder Vibrato (28c-1b): je Vorkommen — dieselbe Rechnung wie `plane`
            for (std::size_t k = 0; k < channels.size(); ++k)
                for (const LoopClip& clip : channels[k].clips)
                {
                    if (clip.pattern != m.name || isFrozen(k, clip)) continue;
                    // S259: die Enden von *Let ring* an der Harfe einmal je Clip (sonst quadratisch in den Noten)
                    const std::vector<double> harpEnds = harpEndsInClip(*this, m, clip.repeats, info);
                    const std::uint32_t reason = seedBaseOf(channels[k], clip);  // 34m-10d-1 (SA1 a)
                    const std::vector<int> lungs = lungsInClip(*this, m, clip, info);  // 34m-10f-3 (LV1 a)
                    const std::vector<int> slurs = slursInPattern(*this, m, info);  // 34m-10h-3
                    for (int r = 0; r < clip.repeats; ++r)
                        for (std::size_t i = 0; i < m.notes.size(); ++i)
                            for (const ToneSpec& tone : tonesInClip(*this, m, clip.repeats, r, i, info, harpEnds, clip.startBar,
                                                                    reason, lungs, slurs, &clip))
                                take(toneSound(tone));  // ohne Vorrat keiner, in einer Kette der des Kopfes
                }
            continue;
        }
        for (std::size_t k = 0; k < channels.size(); ++k)
            for (std::size_t c = 0; c < channels[k].clips.size(); ++c)
            {
                if (channels[k].clips[c].pattern != m.name || isFrozen(k, channels[k].clips[c])) continue;
                for (const std::vector<PlannedTone>& round : perChannel[k][c])
                    for (const PlannedTone& tone : round)
                    {
                        take(toneSound(tone));
                        for (const ToneSpec& extra : tone.extra) take(toneSound(extra));  // Stufe 25c
                    }
            }
    }
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const LoopClip& clip : channels[k].clips)
            if (const auto place = frozen.find({static_cast<int>(k), clip.startBar}); place != frozen.end())
                take(frozenSound(place->second));
    // S303 (GR2 a): je Kanal die Geraeusche der Mechanik — dieselbe Rechnung wie `plane`
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const PlannedNoise& g : noisesInChannel(*this, k, strings, frozen)) take(g.name);
    // 31e-2 (MS1 a): je Kanal die Fenster des Mitschwingens — dieselbe Rechnung wie `plane`
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const PlannedSympatheticResonance& window : sympatheticResonanceInChannel(*this, k, strings, frozen)) take(window.name);
    return names;
}

int Loop::noteMs(const Note& note) const
{
    if (bpm <= 0.0 || stepsPerBeat <= 0) return 1;
    // mit dem Versatz des Endes (31d-9, N1 a); ohne ihn wie bis Fassung 13
    return std::max(1, static_cast<int>(std::lround(noteDuration(note) * 60000.0 / bpm / stepsPerBeat)));
}

const Stroke* strokeAt(const Pattern& pattern, int step)
{
    for (const Stroke& stroke : pattern.strokes)
        if (stroke.step == step) return &stroke;
    return nullptr;
}

void setStroke(Pattern& pattern, const Stroke& stroke)
{
    std::vector<Stroke>& list = pattern.strokes;
    list.erase(std::remove_if(list.begin(), list.end(),
                               [&stroke](const Stroke& a) { return a.step == stroke.step; }),
                list.end());
    if (stroke.deviates()) list.push_back(stroke);
    sanitizeStrokes(pattern);
}

void sanitizeStrokes(Pattern& pattern)
{
    std::vector<Stroke>& list = pattern.strokes;
    for (Stroke& stroke : list)
    {
        // −1 heisst „wie das Muster"; was keine Zahl oder negativ ist, auch
        stroke.spreadMs = std::isfinite(stroke.spreadMs) && stroke.spreadMs >= 0.0
                                ? std::min(stroke.spreadMs, kSpreadMaxMs)
                                : -1.0;
        const int art = static_cast<int>(stroke.art);
        if (art < static_cast<int>(StrokeKind::Hand) || art > static_cast<int>(StrokeKind::Together))
            stroke.art = StrokeKind::Hand;
    }
    const auto withoutNote = [&pattern](const Stroke& stroke) {
        return std::none_of(pattern.notes.begin(), pattern.notes.end(),
                            [&stroke](const Note& note) { return note.step == stroke.step; });
    };
    list.erase(std::remove_if(list.begin(), list.end(),
                               [&withoutNote](const Stroke& a) { return !a.deviates() || withoutNote(a); }),
                list.end());
    std::stable_sort(list.begin(), list.end(),
                     [](const Stroke& a, const Stroke& b) { return a.step < b.step; });
    list.erase(std::unique(list.begin(), list.end(),
                            [](const Stroke& a, const Stroke& b) { return a.step == b.step; }),
                list.end());
}

void applyDefaults(Pattern& pattern, const StringSet& strings)
{
    pattern.stringChoice = strings.choice;
    pattern.strum = strings.strum;
}

void switchDefaults(Pattern& pattern, const StringSet& old, const StringSet& fresh)
{
    // ohne Saiten gelten die leeren Vorgaben — so wird eine neue Basis mit der
    // ersten Gitarre zu einer Gitarre mit deren Vorgaben
    const StringSet without;
    const StringSet& previous = old.isStringInstrument() ? old : without;
    const StringSet& after = fresh.isStringInstrument() ? fresh : without;
    if (pattern.stringChoice == previous.choice) pattern.stringChoice = after.choice;
    if (pattern.strum == previous.strum) pattern.strum = after.strum;
}

void Loop::sanitize(QStringList* report)
{
    bpm = inLimits(bpm, kBpmMin, kBpmMax, 120.0);
    beatsPerBar = std::clamp(beatsPerBar, 1, kGridMax);
    stepsPerBeat = std::clamp(stepsPerBeat, 1, kGridMax);
    swing = inLimits(swing, 0.0, 1.0, 0.0);
    loudness = inLimits(loudness, 0.0, 1.0, 0.5);
    sanitizeTempo(tempo, kBpmMin, kBpmMax);

    QStringList names;
    for (std::size_t i = 0; i < pattern.size(); ++i)
    {
        Pattern& m = pattern[i];
        if (m.name.isEmpty()) m.name = QStringLiteral("Pattern %1").arg(i + 1);
        if (names.contains(m.name))
        {
            if (report != nullptr) report->append(QStringLiteral("Pattern name used twice: %1").arg(m.name));
        }
        else
            names.append(m.name);
        m.bars = std::clamp(m.bars, kBarsMin, maxBars(m.art));
        m.swingOffset = inLimits(m.swingOffset, -kSwingOffsetMax, kSwingOffsetMax, 0.0);
        if (m.art == PatternKind::Wave)
        {
            // eine Tondatei hat weder Spuren noch Noten, keinen Swing offset (RS1-1 a) und von
            // den Spuren ueber der Zeit nur Expression und Pitch (Stufe 15b)
            m.lanes.clear();
            m.rows.clear();
            m.kit.clear();
            m.instrument.clear();
            m.notes.clear();
            m.voices.clear();
            m.stringChoice = StringChoice::PerSound;
            m.strum = Strum{};
            m.strokes.clear();
            m.loudness = 1.0;
            m.pan = 0.0;
            m.muted = false;
            m.swingOffset = 0.0;
            for (const ControlLane lane : kAllControlLanes)
                if (lane != ControlLane::Expression && lane != ControlLane::Pitch) m.timeLanes.from(lane).clear();
            m.timeLanes.switchControl.clear();
            m.timeLanes.lines.clear();  // 34m-10e: ein Wave-Muster hat keinen Kern
            m.timeLanes.breath.clear();    // 34m-10f-2: und keine Noten, die ein Atem kuerzt
            m.lungs = Lungs{};            // 34m-10f-3
            m.spread = false;           // 34m-10f-5
            const double steps = static_cast<double>(m.bars) * stepsPerBar();
            sanitizeTimeLanes(m.timeLanes, steps);
            sanitizeWave(m.wave, steps);
            continue;
        }
        m.wave = WaveSpec{};  // nur ein Wave-Muster traegt sie
        if (m.art == PatternKind::Instrument)
        {
            // ein Instrument hat keine Spuren; seine Noten bleiben im Muster
            m.lanes.clear();
            m.rows.clear();
            if (m.instrument.isEmpty()) m.instrument = kInstrumentDefault;
            m.loudness = inLimits(m.loudness, 0.0, 1.0, 1.0);
            m.pan = inLimits(m.pan, -1.0, 1.0, 0.0);
            const int steps = m.bars * stepsPerBar();
            for (Note& note : m.notes)
            {
                note.height = std::clamp(note.height, kPitchMin, kPitchMax);
                note.length = std::clamp(note.length, 1, std::max(1, steps - note.step));
                note.loudness = inLimits(note.loudness, 0.0, 1.0, 1.0);
                if (note.stringIndex < -1 || note.stringIndex >= kStringsMax) note.stringIndex = -1;
                note.articulations &= kAllArticulations;
                sanitizeBend(note.bend);
                // 31d-9: Stimme 0 … 16 (HD2-1 a), Versatz des Anfangs 0 … < 1, des Endes > −1 … 0 (N1 a);
                // die Note endet nicht hinter dem Muster
                note.voice = std::clamp(note.voice, 0, kVoicesMax);
                note.startOffset = inLimits(note.startOffset, 0.0, kOffsetMax, 0.0);
                note.endOffset = inLimits(note.endOffset, -kOffsetMax, 0.0, 0.0);
                if (const double excess = noteStart(note) + noteDuration(note) - steps; excess > 0.0)
                    note.endOffset = std::max(-kOffsetMax, note.endOffset - excess);
            }
            while (m.voices.size() > kVoicesMax) m.voices.removeLast();
            if (m.stringChoice != StringChoice::Hand) m.stringChoice = StringChoice::PerSound;
            sanitizeStrum(m.strum, handPositions(m.strum.grid, beatsPerBar, stepsPerBeat));
            m.notes.erase(std::remove_if(m.notes.begin(), m.notes.end(),
                                         [steps](const Note& n) {
                                             return n.step < 0 || n.step >= steps || n.loudness <= 0.0;
                                         }),
                          m.notes.end());
            // nach Anfang (Schritt, dann Versatz), dann Tonhoehe; je Anfang und Tonhoehe eine (31d-9:
            // zwei gleiche Toene im selben Schritt mit verschiedenem Versatz bleiben beide)
            std::stable_sort(m.notes.begin(), m.notes.end(), [](const Note& a, const Note& b) {
                if (a.step != b.step) return a.step < b.step;
                if (a.startOffset != b.startOffset) return a.startOffset < b.startOffset;
                return a.height < b.height;
            });
            m.notes.erase(std::unique(m.notes.begin(), m.notes.end(),
                                      [](const Note& a, const Note& b) {
                                          return a.step == b.step && a.startOffset == b.startOffset &&
                                                 a.height == b.height;
                                      }),
                          m.notes.end());
            sanitizeStrokes(m);
            sanitizeTimeLanes(m.timeLanes, steps);
            // 34m-10f-3 (LV1 a): der Vorrat in seinen Grenzen
            m.lungs.airSupplyL = std::isfinite(m.lungs.airSupplyL) ? std::clamp(m.lungs.airSupplyL, kLungsMinL, kLungsMaxL) : kLungsDefaultL;
            m.lungs.scaleFactor = std::isfinite(m.lungs.scaleFactor) ? std::clamp(m.lungs.scaleFactor, kDynamicsScaleMin, kDynamicsScaleMax) : 1.0;
            continue;
        }
        m.instrument.clear();
        m.notes.clear();
        m.stringChoice = StringChoice::PerSound;
        m.strum = Strum{};
        m.strokes.clear();
        m.timeLanes = TimeLanes{};  // ein Drumkit traegt keine Spuren ueber der Zeit
        m.lungs = Lungs{};            // 34m-10f-3: und atmet nicht
        m.spread = false;           // 34m-10f-5: und streut nicht
        m.loudness = 1.0;
        m.pan = 0.0;
        m.muted = false;
        for (Track& lane : m.lanes)
        {
            lane.loudness = inLimits(lane.loudness, 0.0, 1.0, 1.0);
            lane.pan = inLimits(lane.pan, -1.0, 1.0, 0.0);
        }
        m.rows.resize(m.lanes.size());
        const auto steps = static_cast<std::size_t>(m.bars * stepsPerBar());
        for (std::vector<double>& row : m.rows)
        {
            row.resize(steps, 0.0);
            for (double& value : row) value = inLimits(value, 0.0, 1.0, 0.0);
        }
    }

    for (Channel& channel : channels)
    {
        // Clips ohne Muster gehen: sie haetten keine Laenge
        const auto missing = [&](const LoopClip& clip) {
            if (names.contains(clip.pattern)) return false;
            if (report != nullptr) report->append(QStringLiteral("Pattern not found: %1").arg(clip.pattern));
            return true;
        };
        channel.clips.erase(std::remove_if(channel.clips.begin(), channel.clips.end(), missing), channel.clips.end());
        for (LoopClip& clip : channel.clips)
        {
            clip.startBar = std::max(0, clip.startBar);
            clip.repeats = std::max(1, clip.repeats);
            sanitizeEffects(clip.effects);
            sanitizePoints(clip.expression, 0.0, 1.0);  // Punkte hinter dem Ende bleiben (SK8 a)
            // Freeze (30f): nur ein Abdruck zaehlt, sonst nicht eingefroren
            if (!clip.frozen.isEmpty() && !isFingerprint(clip.frozen))
            {
                if (report != nullptr) report->append(QStringLiteral("Frozen mark not valid: %1").arg(clip.frozen));
                clip.frozen.clear();
            }
        }
        std::stable_sort(channel.clips.begin(), channel.clips.end(),
                         [](const LoopClip& a, const LoopClip& b) { return a.startBar < b.startBar; });
        // Ueberlappung: der spaetere Clip beginnt, wo der fruehere endet
        int free = 0;
        for (LoopClip& clip : channel.clips)
        {
            clip.startBar = std::max(clip.startBar, free);
            free = clip.startBar + clipBars(clip);
        }
    }

    // Stufe 15l (ST2 a): eine fehlende oder doppelte Kennung bekommt die naechste freie
    // (`freieKennung`); die erste von zweien gleichen bleibt
    int next = freeId(*this);
    QSet<int> taken;
    for (Channel& channel : channels)
    {
        if (channel.id <= 0 || taken.contains(channel.id)) channel.id = next++;
        taken.insert(channel.id);
    }
    // ein Verweis ins Leere oder im Kreis bleibt stehen und klingt ohne Steuersignal (WV5 a)
    if (report == nullptr) return;
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const LoopClip& clip : channels[k].clips)
            for (const ClipEffectBlock& effectBlock : clip.effects.series)
            {
                const int id = controlId(effectBlock);
                if (id <= 0) continue;
                const int target = channelWithId(*this, id);
                QString row;
                if (target < 0)
                    row = QStringLiteral("Sidechain channel not found: %1 (channel %2)").arg(id).arg(channels[k].name);
                else if (controlChannel(*this, static_cast<int>(k), effectBlock) < 0)
                    row = QStringLiteral("Sidechain in a loop: %1 from %2")
                                .arg(channels[k].name, channels[static_cast<std::size_t>(target)].name);
                if (!row.isEmpty() && !report->contains(row)) report->append(row);
            }
}

int controlId(const ClipEffectBlock& effectBlock)
{
    const auto* sidechain = std::get_if<ClipSidechain>(&effectBlock);
    return sidechain != nullptr ? sidechain->channel : 0;
}

int freeId(const Loop& loop)
{
    int highest = 0;
    for (const Channel& channel : loop.channels)
    {
        highest = std::max(highest, channel.id);
        for (const LoopClip& clip : channel.clips)
            for (const ClipEffectBlock& effectBlock : clip.effects.series) highest = std::max(highest, controlId(effectBlock));
    }
    return highest + 1;
}

bool effectBlockOn(const ClipEffectBlock& effectBlock)
{
    return std::visit([](const auto& values) { return values.an; }, effectBlock);
}

std::vector<int> controlSources(const Loop& loop, int channel, const LoopClip& clip)
{
    std::vector<bool> inside(loop.channels.size(), false);
    const auto take = [&](const auto& self, int k, const LoopClip& c) -> void {
        if (!c.effectsActive()) return;
        for (const ClipEffectBlock& effectBlock : c.effects.series)
        {
            if (!effectBlockOn(effectBlock)) continue;
            const int target = controlChannel(loop, k, effectBlock);
            if (target < 0 || inside[static_cast<std::size_t>(target)]) continue;
            inside[static_cast<std::size_t>(target)] = true;
            for (const LoopClip& advance : loop.channels[static_cast<std::size_t>(target)].clips) self(self, target, advance);
        }
    };
    take(take, channel, clip);
    std::vector<int> sources;
    for (std::size_t k = 0; k < inside.size(); ++k)
        if (inside[k]) sources.push_back(static_cast<int>(k));
    return sources;
}

int channelWithId(const Loop& loop, int id)
{
    if (id <= 0) return -1;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        if (loop.channels[k].id == id) return static_cast<int>(k);
    return -1;
}

int controlChannel(const Loop& loop, int channel, const ClipEffectBlock& effectBlock)
{
    const int target = channelWithId(loop, controlId(effectBlock));
    if (target < 0) return -1;
    // ein Kreis: vom genannten Kanal fuehren Steuersignale (jeder Baustein, an oder aus) zurueck zu `kanal`
    std::vector<bool> seen(loop.channels.size(), false);
    std::vector<int> open{target};
    while (!open.empty())
    {
        const int k = open.back();
        open.pop_back();
        if (k == channel) return -1;
        if (seen[static_cast<std::size_t>(k)]) continue;
        seen[static_cast<std::size_t>(k)] = true;
        for (const LoopClip& clip : loop.channels[static_cast<std::size_t>(k)].clips)
            for (const ClipEffectBlock& b : clip.effects.series)
                if (const int advance = channelWithId(loop, controlId(b)); advance >= 0) open.push_back(advance);
    }
    return target;
}

QJsonObject alsJson(const Loop& loop, const QString& baseFolder)
{
    QJsonObject root;
    root[QStringLiteral("format")] = kFormat;
    root[QStringLiteral("version")] = kVersion;
    root[QStringLiteral("bpm")] = loop.bpm;
    root[QStringLiteral("beatsPerBar")] = loop.beatsPerBar;
    root[QStringLiteral("stepsPerBeat")] = loop.stepsPerBeat;
    root[QStringLiteral("swing")] = loop.swing;
    root[QStringLiteral("volume")] = loop.loudness;
    root[QStringLiteral("limiter")] = loop.limiter;  // seit Fassung 11, immer geschrieben
    root[QStringLiteral("tempo")] = tempoAlsJson(loop.tempo);  // seit Fassung 20, immer geschrieben
    // die Tags: nur, was gesetzt ist — ein Loop ohne Tags traegt den Block nicht
    QJsonObject tags;
    const auto tag = [&tags](const char* name, const QString& value) {
        if (!value.isEmpty()) tags[QLatin1String(name)] = value;
    };
    tag("title", loop.tags.title);
    tag("artist", loop.tags.artist);
    tag("album", loop.tags.album);
    tag("year", loop.tags.year);
    tag("genre", loop.tags.genre);
    tag("track", loop.tags.trackNumber);
    tag("lyrics", loop.tags.text);
    if (!tags.isEmpty()) root[QStringLiteral("tags")] = tags;

    QJsonArray pattern;
    for (const Pattern& m : loop.pattern)
    {
        QJsonObject o;
        o[QStringLiteral("name")] = m.name;
        o[QStringLiteral("bars")] = m.bars;
        if (m.art == PatternKind::Wave)
        {
            // seit Fassung 16, alle Felder immer — ohne Swing offset (RS1-1 a)
            o[QStringLiteral("kind")] = kArtWave;
            pattern.append(waveAlsJson(m, baseFolder, o));
            continue;
        }
        o[QStringLiteral("swingOffset")] = m.swingOffset;  // seit Fassung 15, immer
        if (m.art == PatternKind::Instrument)
        {
            o[QStringLiteral("kind")] = kArtInstrument;
            // ein mitgeliefertes beim Namen, eine eigene Datei beim Pfad — wie ein Sample
            o[QStringLiteral("instrument")] =
                isInstrumentFile(m.instrument) ? forFile(m.instrument, baseFolder) : m.instrument;
            o[QStringLiteral("volume")] = m.loudness;
            o[QStringLiteral("pan")] = m.pan;
            o[QStringLiteral("mute")] = m.muted;
            // je Note eine Zeile: Schritt, Laenge, Tonhoehe, Lautstaerke — seit
            // Fassung 8 als fuenfter Wert die Saite, nur wenn die Note eine traegt;
            // seit Fassung 9 als sechster die Artikulationen (die Saite dann als −1),
            // seit Fassung 10 als siebter der Bend (Saite und Artikulationen dann davor);
            // seit Fassung 14 als achter bis zehnter Stimme, Versatz des Anfangs, Versatz des
            // Endes — nur wenn einer davon gesetzt ist (alles davor dann ausgeschrieben). Die
            // Zeile traegt, was die Note braucht; „keine Stimme, auf dem Raster“ aendert sich nie
            QJsonArray notes;
            for (const Note& note : m.notes)
            {
                QJsonArray row{note.step, note.length, note.height, note.loudness};
                const bool withVoice = note.voice != 0 || note.startOffset != 0.0 || note.endOffset != 0.0;
                const bool withBend = !note.bend.empty() || withVoice;
                if (note.stringIndex >= 0 || note.articulations != 0 || withBend) row.append(note.stringIndex);
                if (note.articulations != 0 || withBend) row.append(note.articulations);
                if (withBend) row.append(bendAlsJson(note.bend));
                if (withVoice)
                {
                    row.append(note.voice);
                    row.append(note.startOffset);
                    row.append(note.endOffset);
                }
                notes.append(row);
            }
            o[QStringLiteral("notes")] = notes;
            o[QStringLiteral("voices")] = QJsonArray::fromStringList(m.voices);  // seit Fassung 14, immer
            // seit Fassung 8; Per chord ist die Vorgabe und steht nicht da
            if (m.stringChoice != StringChoice::PerSound)
                o[QStringLiteral("stringChoice")] = stringChoiceName(m.stringChoice);
            // seit Fassung 9, immer (S-W11 a): die Datei klingt gleich, wie immer die Vorgabe spaeter lautet
            o[QStringLiteral("strum")] = strumAlsJson(m.strum);
            if (!m.strokes.empty())
            {
                QJsonArray strokes;
                for (const Stroke& stroke : m.strokes)
                {
                    QJsonObject a{{QStringLiteral("step"), stroke.step},
                                  {QStringLiteral("stroke"), strokeKindName(stroke.art)}};
                    if (stroke.spreadMs >= 0.0) a[QStringLiteral("spread")] = stroke.spreadMs;
                    strokes.append(a);
                }
                o[QStringLiteral("strokes")] = strokes;
            }
            o[QStringLiteral("lanes")] = timeLanesToJson(m.timeLanes);  // seit Fassung 12, immer
            // 34m-10f-3 (LV1 a): die Lunge, seit Fassung 22 immer
            o[QStringLiteral("lungs")] = QJsonObject{{QStringLiteral("on"), m.lungs.an},
                                                     {QStringLiteral("capacity"), m.lungs.airSupplyL},
                                                     {QStringLiteral("dynamicScale"), m.lungs.scaleFactor}};
            o[QStringLiteral("spread")] = m.spread;  // 34m-10f-5 (ST1 a): seit Fassung 22 immer
            pattern.append(o);
            continue;
        }
        o[QStringLiteral("kind")] = kArtDrumkit;
        QJsonArray lanes;
        for (const Track& lane : m.lanes)
        {
            QJsonObject s;
            s[QStringLiteral("name")] = lane.name;
            s[QStringLiteral("sound")] = isBundledSound(lane.sound) || isOwnSound(lane.sound)
                                             ? lane.sound
                                             : forFile(lane.sound, baseFolder);
            s[QStringLiteral("volume")] = lane.loudness;
            s[QStringLiteral("pan")] = lane.pan;
            s[QStringLiteral("mute")] = lane.muted;
            if (!lane.instrument.isEmpty())
            {
                // seit Fassung 4; `sound` bleibt daneben stehen — ein aelteres Programm spielt dann den
                s[QStringLiteral("instrument")] =
                    isInstrumentFile(lane.instrument) ? forFile(lane.instrument, baseFolder) : lane.instrument;
                s[QStringLiteral("note")] = lane.height;
                s[QStringLiteral("length")] = lane.durationMs;
                s[QStringLiteral("coreTracks")] = coreLanesToJson(lane.coreTracks);  // seit Fassung 18, immer geschrieben
            }
            // seit S123 (Entscheid K1 a): freiwillig, ein aelteres Programm liest es nicht
            if (!lane.role.isEmpty()) s[QStringLiteral("role")] = lane.role;
            lanes.append(s);
        }
        o[QStringLiteral("tracks")] = lanes;
        // seit S123 (Entscheid K4 a): das zuletzt angewendete Kit, freiwillig
        if (!m.kit.isEmpty())
            o[QStringLiteral("kit")] = m.kit.endsWith(kKitExtension, Qt::CaseInsensitive) ? forFile(m.kit, baseFolder) : m.kit;
        QJsonArray rows;
        for (const std::vector<double>& row : m.rows)
        {
            QJsonArray values;
            for (const double value : row) values.append(value);
            rows.append(values);
        }
        o[QStringLiteral("rows")] = rows;
        pattern.append(o);
    }
    root[QStringLiteral("patterns")] = pattern;

    QJsonArray channels;
    for (const Channel& channel : loop.channels)
    {
        QJsonObject k;
        k[QStringLiteral("name")] = channel.name;
        k[QStringLiteral("enabled")] = channel.an;
        k[QStringLiteral("gain")] = channel.gainDb;  // seit Fassung 11, immer geschrieben
        k[QStringLiteral("id")] = channel.id;   // seit Fassung 17, immer geschrieben
        QJsonArray clips;
        for (const LoopClip& clip : channel.clips)
        {
            QJsonObject c;
            c[QStringLiteral("pattern")] = clip.pattern;
            c[QStringLiteral("start")] = clip.startBar;
            c[QStringLiteral("repeat")] = clip.repeats;
            if (!clip.effects.series.empty()) c[QStringLiteral("path")] = chainToJson(clip.effects);
            if (!clip.effectsOn) c[QStringLiteral("fxOn")] = false;  // seit Fassung 7
            c[QStringLiteral("expression")] = pointsToJson(clip.expression);  // seit Fassung 12, immer
            c[QStringLiteral("frozen")] = clip.frozen;                         // seit Fassung 13, immer
            clips.append(c);
        }
        k[QStringLiteral("clips")] = clips;
        channels.append(k);
    }
    root[QStringLiteral("channels")] = channels;
    return root;
}

bool fromJson(const QJsonObject& root, Loop& loop, const QString& baseFolder, QStringList* report)
{
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    const int version = root.value(QStringLiteral("version")).toInt(kVersion);
    if (version < kVersionOldest) return false;
    if (report != nullptr && version > kVersion)
        report->append(QStringLiteral("File was written by a newer version"));

    Loop fresh;
    fresh.bpm = root.value(QStringLiteral("bpm")).toDouble(fresh.bpm);
    fresh.beatsPerBar = root.value(QStringLiteral("beatsPerBar")).toInt(fresh.beatsPerBar);
    fresh.stepsPerBeat = root.value(QStringLiteral("stepsPerBeat")).toInt(fresh.stepsPerBeat);
    fresh.swing = root.value(QStringLiteral("swing")).toDouble(fresh.swing);
    fresh.loudness = root.value(QStringLiteral("volume")).toDouble(fresh.loudness);
    fresh.limiter = root.value(QStringLiteral("limiter")).toBool(true);  // seit Fassung 11; fehlt es: an
    fresh.tempo = tempoFromJson(root.value(QStringLiteral("tempo")).toArray());  // seit Fassung 20; fehlt sie: fest
    const QJsonObject tags = root.value(QStringLiteral("tags")).toObject();
    fresh.tags.title = tags.value(QStringLiteral("title")).toString();
    fresh.tags.artist = tags.value(QStringLiteral("artist")).toString();
    fresh.tags.album = tags.value(QStringLiteral("album")).toString();
    fresh.tags.year = tags.value(QStringLiteral("year")).toString();
    fresh.tags.genre = tags.value(QStringLiteral("genre")).toString();
    fresh.tags.trackNumber = tags.value(QStringLiteral("track")).toString();
    fresh.tags.text = tags.value(QStringLiteral("lyrics")).toString();

    for (const QJsonValue& mv : root.value(QStringLiteral("patterns")).toArray())
    {
        const QJsonObject o = mv.toObject();
        Pattern m;
        m.name = o.value(QStringLiteral("name")).toString();
        // eine Art, die diese Fassung nicht kennt: das Muster bleibt weg,
        // seine Clips meldet `richte`
        const QString art = o.value(QStringLiteral("kind")).toString(kArtDrumkit);
        if (art != kArtDrumkit && art != kArtInstrument && art != kArtWave)
        {
            if (report != nullptr)
                report->append(QStringLiteral("Unknown pattern kind '%1': %2").arg(art, m.name));
            continue;
        }
        m.bars = o.value(QStringLiteral("bars")).toInt(kBarsNew);
        if (art == kArtWave)  // seit Fassung 16
        {
            m.art = PatternKind::Wave;
            waveFromJson(o, m, baseFolder, report);
            fresh.pattern.push_back(std::move(m));
            continue;
        }
        m.swingOffset = o.value(QStringLiteral("swingOffset")).toDouble(0.0);  // seit Fassung 15; fehlt es: wie der Loop
        if (art == kArtInstrument)
        {
            m.art = PatternKind::Instrument;
            m.instrument = o.value(QStringLiteral("instrument")).toString();
            if (isInstrumentFile(m.instrument))
            {
                m.instrument = fromFile(m.instrument, baseFolder);
                if (report != nullptr && !QFileInfo::exists(m.instrument))
                {
                    const QString row =
                        QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(m.instrument));
                    if (!report->contains(row)) report->append(row);
                }
            }
            m.loudness = o.value(QStringLiteral("volume")).toDouble(1.0);
            m.pan = o.value(QStringLiteral("pan")).toDouble(0.0);
            m.muted = o.value(QStringLiteral("mute")).toBool(false);
            for (const QJsonValue& nv : o.value(QStringLiteral("notes")).toArray())
            {
                const QJsonArray values = nv.toArray();
                if (values.size() < 3) continue;
                Note note;
                note.step = values[0].toInt();
                note.length = values[1].toInt(1);
                note.height = values[2].toInt(60);
                note.loudness = values.size() > 3 ? values[3].toDouble(1.0) : 1.0;
                note.stringIndex = values.size() > 4 ? values[4].toInt(-1) : -1;  // seit Fassung 8
                note.articulations = values.size() > 5 ? values[5].toInt(0) : 0;  // seit Fassung 9
                if (values.size() > 6) note.bend = bendFromJson(values[6].toArray());  // seit Fassung 10
                // seit Fassung 14; fehlen sie: keine Stimme, auf dem Raster
                note.voice = values.size() > 7 ? values[7].toInt(0) : 0;
                note.startOffset = values.size() > 8 ? values[8].toDouble(0.0) : 0.0;
                note.endOffset = values.size() > 9 ? values[9].toDouble(0.0) : 0.0;
                m.notes.push_back(std::move(note));
            }
            for (const QJsonValue& name : o.value(QStringLiteral("voices")).toArray())  // seit Fassung 14
                m.voices.append(name.toString());
            m.stringChoice = stringChoiceFromName(o.value(QStringLiteral("stringChoice")).toString());
            // seit Fassung 9; fehlt es, gilt die Vorgabe
            m.strum = strumFromJson(o.value(QStringLiteral("strum")).toObject());
            for (const QJsonValue& av : o.value(QStringLiteral("strokes")).toArray())
            {
                const QJsonObject a = av.toObject();
                Stroke stroke;
                stroke.step = a.value(QStringLiteral("step")).toInt(-1);
                stroke.art = strokeKindFromName(a.value(QStringLiteral("stroke")).toString());
                stroke.spreadMs = a.value(QStringLiteral("spread")).toDouble(-1.0);
                m.strokes.push_back(stroke);
            }
            // seit Fassung 12; fehlt es, gelten die Vorgaben des Instruments
            m.timeLanes = timeLanesFromJson(o.value(QStringLiteral("lanes")).toObject());
            // 34m-10f-3: seit Fassung 22; davor ohne Lunge
            const QJsonObject lungs = o.value(QStringLiteral("lungs")).toObject();
            m.lungs.an = lungs.value(QStringLiteral("on")).toBool(false);
            m.lungs.airSupplyL = lungs.value(QStringLiteral("capacity")).toDouble(kLungsDefaultL);
            m.lungs.scaleFactor = lungs.value(QStringLiteral("dynamicScale")).toDouble(1.0);
            m.spread = o.value(QStringLiteral("spread")).toBool(false);  // 34m-10f-5: fehlt es, ohne Streuung
            fresh.pattern.push_back(std::move(m));
            continue;
        }
        for (const QJsonValue& sv : o.value(QStringLiteral("tracks")).toArray())
        {
            const QJsonObject s = sv.toObject();
            Track lane;
            lane.name = s.value(QStringLiteral("name")).toString();
            const QString sound = s.value(QStringLiteral("sound")).toString();
            lane.sound = isBundledSound(sound) || isOwnSound(sound) ? sound : fromFile(sound, baseFolder);
            lane.loudness = s.value(QStringLiteral("volume")).toDouble(1.0);
            lane.pan = s.value(QStringLiteral("pan")).toDouble(0.0);
            lane.muted = s.value(QStringLiteral("mute")).toBool(false);
            // seit Fassung 4: ein Instrument mit Note und Laenge
            lane.instrument = s.value(QStringLiteral("instrument")).toString();
            if (isInstrumentFile(lane.instrument)) lane.instrument = fromFile(lane.instrument, baseFolder);
            lane.height = std::clamp(s.value(QStringLiteral("note")).toInt(lane.height), 0, 127);
            lane.durationMs = std::clamp(s.value(QStringLiteral("length")).toInt(lane.durationMs), kTrackDurationMinMs, kTrackDurationMaxMs);
            // seit Fassung 18 (Stufe 34h-5): die Spielweise des Instruments; davor gibt es keine
            if (!lane.instrument.isEmpty()) lane.coreTracks = coreLanesFromJson(s.value(QStringLiteral("coreTracks")).toObject());
            // seit S123: die Rolle im Kit, so wie sie dasteht (geprueft wird sie beim Kitwechsel, DrumKit.hpp)
            lane.role = s.value(QStringLiteral("role")).toString().trimmed().toLower();
            if (report != nullptr)
            {
                // was fehlt, steht im Bericht — fuer den Klang nur, wenn die Spur ihn auch spielt
                QString row;
                if (!lane.instrument.isEmpty())
                {
                    if (isInstrumentFile(lane.instrument) && !QFileInfo::exists(lane.instrument))
                        row = QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(lane.instrument));
                }
                else
                    row = missingSound(lane.sound);
                if (!row.isEmpty() && !report->contains(row)) report->append(row);
            }
            m.lanes.push_back(std::move(lane));
        }
        for (const QJsonValue& zv : o.value(QStringLiteral("rows")).toArray())
        {
            std::vector<double> row;
            for (const QJsonValue& value : zv.toArray()) row.push_back(value.toDouble());
            m.rows.push_back(std::move(row));
        }
        // seit S123: das zuletzt angewendete Kit
        m.kit = o.value(QStringLiteral("kit")).toString();
        if (m.kit.endsWith(kKitExtension, Qt::CaseInsensitive)) m.kit = fromFile(m.kit, baseFolder);
        fresh.pattern.push_back(std::move(m));
    }

    for (const QJsonValue& kv : root.value(QStringLiteral("channels")).toArray())
    {
        const QJsonObject k = kv.toObject();
        Channel channel;
        channel.name = k.value(QStringLiteral("name")).toString();
        channel.an = k.value(QStringLiteral("enabled")).toBool(true);
        // seit Fassung 11; fehlt es: 0 dB
        channel.gainDb = std::clamp(k.value(QStringLiteral("gain")).toDouble(0.0), kChannelGainMinDb, kChannelGainMaxDb);
        channel.id = k.value(QStringLiteral("id")).toInt(0);  // seit Fassung 17; fehlt es: `richte` vergibt
        for (const QJsonValue& cv : k.value(QStringLiteral("clips")).toArray())
        {
            const QJsonObject c = cv.toObject();
            LoopClip clip;
            clip.pattern = c.value(QStringLiteral("pattern")).toString();
            clip.startBar = c.value(QStringLiteral("start")).toInt(0);
            clip.repeats = c.value(QStringLiteral("repeat")).toInt(1);
            clip.effectsOn = c.value(QStringLiteral("fxOn")).toBool(true);
            clip.expression = pointsFromJson(c.value(QStringLiteral("expression")).toArray());  // seit Fassung 12
            clip.frozen = c.value(QStringLiteral("frozen")).toString();  // seit Fassung 13; fehlt es: nicht eingefroren
            // seit Fassung 5 die Reihe `path`; davor die drei festen `effects`
            if (const QJsonValue series = c.value(QStringLiteral("path")); series.isArray())
                clip.effects = chainFromJson(series.toArray(), report);
            else
                clip.effects = effectsFromJson(c.value(QStringLiteral("effects")).toObject(), report);
            channel.clips.push_back(std::move(clip));
        }
        fresh.channels.push_back(std::move(channel));
    }

    // bis Fassung 18 galt vor dem ersten Punkt einer Kurve ihr Wert und ein Pedal als Stufe —
    // seit 19 die Vorgabe und eine Linie (SV1 a, SV2 a, SPT-1): umgestellt, so klingt die Datei gleich
    if (version < 19)
    {
        for (Pattern& m : fresh.pattern) timeLanesBeforeVersion19(m.timeLanes);
        for (Channel& channel : fresh.channels)
            for (LoopClip& clip : channel.clips) completeStart(clip.expression);
    }
    fresh.sanitize(report);
    loop = std::move(fresh);
    return true;
}

bool saveLoop(const Loop& loop, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    return file.write(loopFileText(alsJson(loop, QFileInfo(filePath).absolutePath()))) >= 0 && file.commit();
}

QByteArray loopFileText(const QJsonObject& root)
{
    return numberSeriesOnOneLine(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool loadLoop(const QString& filePath, Loop& loop, QStringList* report)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return fromJson(doc.object(), loop, QFileInfo(filePath).absolutePath(), report);
}

}  // namespace lumi::loop
