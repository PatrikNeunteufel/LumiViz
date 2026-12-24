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
constexpr int kVersion = kLoopFassung;
constexpr int kVersionAelteste = 2;
const QString kKitVorsatz = QStringLiteral("kit:");
const QString kBibliothekVorsatz = QStringLiteral("lib:");
const QString kFrozenVorsatz = QStringLiteral("frozen:");
const QString kArtDrumkit = QStringLiteral("drumkit");
const QString kArtInstrument = QStringLiteral("instrument");
const QString kArtWave = QStringLiteral("wave");

/// Sieht der Text aus wie ein Abdruck (`clipAbdruck`: 40 Zeichen 0–9, a–f)?
bool istAbdruck(const QString& text)
{
    return text.size() == 40 && std::all_of(text.begin(), text.end(), [](QChar z) {
               return (z >= u'0' && z <= u'9') || (z >= u'a' && z <= u'f');
           });
}
const QString kTonVorsatz = QStringLiteral("inst:");
const QString kInstrumentVorgabe = QStringLiteral("piano");
const QString kInstrumentEndung = QStringLiteral(".lvinst");
const QString kKitEndung = QStringLiteral(".lvkit");

// Pfade wie in der `.lvcomp` (composer/Komposition.cpp): relativ zum Ordner
// der Datei, wenn das Sample darunter liegt, sonst absolut.
QString fuerDatei(const QString& datei, const QString& basisOrdner)
{
    if (datei.isEmpty() || basisOrdner.isEmpty()) return QDir::fromNativeSeparators(datei);
    const QString rel = QDir(basisOrdner).relativeFilePath(datei);
    if (rel.startsWith(QStringLiteral("..")) || QFileInfo(rel).isAbsolute())
        return QDir::fromNativeSeparators(datei);
    return rel;
}

QString ausDatei(const QString& eintrag, const QString& basisOrdner)
{
    if (eintrag.isEmpty()) return {};
    if (QFileInfo(eintrag).isAbsolute() || basisOrdner.isEmpty())
        return QDir::cleanPath(QDir::fromNativeSeparators(eintrag));
    return QDir::cleanPath(QDir(basisOrdner).absoluteFilePath(eintrag));
}

double inGrenzen(double wert, double von, double bis, double ersatz)
{
    return std::isfinite(wert) ? std::clamp(wert, von, bis) : ersatz;
}

/// Qt schreibt jede Zahl einer Liste auf eine eigene Zeile — bei 64 Schritten
/// je Spur wird die Datei unlesbar lang. Listen, die nur Zahlen enthalten,
/// kommen hier auf eine Zeile.
QByteArray zahlenreihenAufEineZeile(const QByteArray& json)
{
    static const QRegularExpression kReihe(QStringLiteral("\\[\\s*(-?[0-9][-0-9.eE+,\\s]*)\\]"));
    static const QRegularExpression kLuft(QStringLiteral("\\s+"));
    const QString text = QString::fromUtf8(json);
    QString aus;
    aus.reserve(text.size());
    qsizetype stelle = 0;
    QRegularExpressionMatchIterator treffer = kReihe.globalMatch(text);
    while (treffer.hasNext())
    {
        const QRegularExpressionMatch m = treffer.next();
        aus += QStringView(text).mid(stelle, m.capturedStart() - stelle);
        aus += QLatin1Char('[') + m.captured(1).remove(kLuft).replace(QLatin1Char(','), QStringLiteral(", ")) +
               QLatin1Char(']');
        stelle = m.capturedEnd();
    }
    aus += QStringView(text).mid(stelle);
    return aus.toUtf8();
}

// --- Effekte am Clip ---

struct ZeitName
{
    EchoZeit zeit;
    const char* name;
};
constexpr ZeitName kEchoZeiten[] = {
    {EchoZeit::Sechzehntel, "1/16"}, {EchoZeit::Achtel, "1/8"}, {EchoZeit::AchtelPunktiert, "1/8d"},
    {EchoZeit::Viertel, "1/4"},      {EchoZeit::Halbe, "1/2"},
};

QString echoZeitName(EchoZeit zeit)
{
    for (const ZeitName& z : kEchoZeiten)
        if (z.zeit == zeit) return QLatin1String(z.name);
    return QLatin1String(kEchoZeiten[2].name);
}

const QString kBausteinFilter = QStringLiteral("filter");
const QString kBausteinVerzerrung = QStringLiteral("distortion");
const QString kBausteinEcho = QStringLiteral("echo");
const QString kBausteinHall = QStringLiteral("reverb");
const QString kBausteinSidechain = QStringLiteral("sidechain");

void richteBaustein(ClipFilter& f)
{
    const ClipFilter vorgabe;
    if (f.art < FilterArt::Tiefpass || f.art > FilterArt::Bandpass) f.art = vorgabe.art;
    f.hz = inGrenzen(f.hz, kClipFilterHzMin, kClipFilterHzMax, vorgabe.hz);
    f.resonanz = inGrenzen(f.resonanz, 0.0, 1.0, vorgabe.resonanz);
}

void richteBaustein(ClipVerzerrung& v)
{
    const ClipVerzerrung vorgabe;
    v.drive = inGrenzen(v.drive, 0.0, 1.0, vorgabe.drive);
    v.ton = inGrenzen(v.ton, 0.0, 1.0, vorgabe.ton);
    v.mix = inGrenzen(v.mix, 0.0, 1.0, vorgabe.mix);
}

void richteBaustein(ClipEcho& e)
{
    const ClipEcho vorgabe;
    if (e.zeit < EchoZeit::Sechzehntel || e.zeit > EchoZeit::Halbe) e.zeit = vorgabe.zeit;
    e.feedback = inGrenzen(e.feedback, 0.0, kEchoFeedbackMax, vorgabe.feedback);
    e.daempfung = inGrenzen(e.daempfung, 0.0, 1.0, vorgabe.daempfung);
    e.mix = inGrenzen(e.mix, 0.0, 1.0, vorgabe.mix);
}

void richteBaustein(ClipHall& h)
{
    const ClipHall vorgabe;
    h.groesse = inGrenzen(h.groesse, 0.0, 1.0, vorgabe.groesse);
    h.sekunden = inGrenzen(h.sekunden, kHallSekMin, kHallSekMax, vorgabe.sekunden);
    h.daempfung = inGrenzen(h.daempfung, 0.0, 1.0, vorgabe.daempfung);
    h.mix = inGrenzen(h.mix, 0.0, 1.0, vorgabe.mix);
}

void richteBaustein(ClipSidechain& s)
{
    const ClipSidechain vorgabe;
    s.kanal = std::max(0, s.kanal);
    s.tiefeDb = inGrenzen(s.tiefeDb, 0.0, kSidechainTiefeMaxDb, vorgabe.tiefeDb);
    s.attackMs = inGrenzen(s.attackMs, kSidechainAttackMinMs, kSidechainAttackMaxMs, vorgabe.attackMs);
    s.releaseMs = inGrenzen(s.releaseMs, kSidechainReleaseMinMs, kSidechainReleaseMaxMs, vorgabe.releaseMs);
}

/// Die Reihe eines Clips: hoechstens `kBausteineMax` (K4 a — was dahinter
/// steht, faellt weg), jeder Wert in seinen Grenzen.
void richteEffekte(ClipEffekte& e)
{
    if (e.reihe.size() > static_cast<std::size_t>(kBausteineMax))
        e.reihe.erase(e.reihe.begin() + kBausteineMax, e.reihe.end());
    for (ClipBaustein& baustein : e.reihe)
        std::visit([](auto& werte) { richteBaustein(werte); }, baustein);
}

QJsonObject bausteinAlsJson(const ClipFilter& f)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kBausteinFilter;
    v[QStringLiteral("on")] = f.an;
    v[QStringLiteral("filterType")] = filterArtName(f.art);
    v[QStringLiteral("cutoff")] = f.hz;
    v[QStringLiteral("resonance")] = f.resonanz;
    return v;
}

QJsonObject bausteinAlsJson(const ClipVerzerrung& w)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kBausteinVerzerrung;
    v[QStringLiteral("on")] = w.an;
    v[QStringLiteral("drive")] = w.drive;
    v[QStringLiteral("tone")] = w.ton;
    v[QStringLiteral("mix")] = w.mix;
    return v;
}

QJsonObject bausteinAlsJson(const ClipEcho& e)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kBausteinEcho;
    v[QStringLiteral("on")] = e.an;
    v[QStringLiteral("time")] = echoZeitName(e.zeit);
    v[QStringLiteral("feedback")] = e.feedback;
    v[QStringLiteral("damping")] = e.daempfung;
    v[QStringLiteral("mix")] = e.mix;
    return v;
}

QJsonObject bausteinAlsJson(const ClipHall& h)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kBausteinHall;
    v[QStringLiteral("on")] = h.an;
    v[QStringLiteral("size")] = h.groesse;
    v[QStringLiteral("decay")] = h.sekunden;
    v[QStringLiteral("damping")] = h.daempfung;
    v[QStringLiteral("mix")] = h.mix;
    return v;
}

QJsonObject bausteinAlsJson(const ClipSidechain& s)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kBausteinSidechain;
    v[QStringLiteral("on")] = s.an;
    v[QStringLiteral("channel")] = s.kanal;
    v[QStringLiteral("depth")] = s.tiefeDb;
    v[QStringLiteral("attack")] = s.attackMs;
    v[QStringLiteral("release")] = s.releaseMs;
    return v;
}

/// Die Reihe als Liste `path`, von vorn nach hinten. Ein Clip ohne Bausteine
/// traegt das Feld nicht; ein ausgeschalteter Baustein steht mit seinen Werten da.
QJsonArray reiheAlsJson(const ClipEffekte& e)
{
    QJsonArray reihe;
    for (const ClipBaustein& baustein : e.reihe)
        reihe.append(std::visit([](const auto& werte) { return bausteinAlsJson(werte); }, baustein));
    return reihe;
}

ClipFilter filterAusJson(const QJsonObject& v)
{
    ClipFilter f;
    f.an = v.value(QStringLiteral("on")).toBool(false);
    f.art = filterArtAus(v.value(QStringLiteral("filterType")).toString());
    f.hz = v.value(QStringLiteral("cutoff")).toDouble(f.hz);
    f.resonanz = v.value(QStringLiteral("resonance")).toDouble(f.resonanz);
    return f;
}

ClipVerzerrung verzerrungAusJson(const QJsonObject& v)
{
    ClipVerzerrung w;
    w.an = v.value(QStringLiteral("on")).toBool(false);
    w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
    w.ton = v.value(QStringLiteral("tone")).toDouble(w.ton);
    w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
    return w;
}

ClipEcho echoAusJson(const QJsonObject& v, QStringList* bericht)
{
    ClipEcho e;
    e.an = v.value(QStringLiteral("on")).toBool(false);
    if (const QJsonValue zeit = v.value(QStringLiteral("time")); !zeit.isUndefined())
    {
        const QString name = zeit.toString();
        const auto* treffer = std::find_if(std::begin(kEchoZeiten), std::end(kEchoZeiten),
                                           [&name](const ZeitName& z) { return name == QLatin1String(z.name); });
        if (treffer != std::end(kEchoZeiten))
            e.zeit = treffer->zeit;
        else if (bericht != nullptr)
        {
            const QString zeile = QStringLiteral("Unknown echo time '%1'").arg(name);
            if (!bericht->contains(zeile)) bericht->append(zeile);
        }
    }
    e.feedback = v.value(QStringLiteral("feedback")).toDouble(e.feedback);
    e.daempfung = v.value(QStringLiteral("damping")).toDouble(e.daempfung);
    e.mix = v.value(QStringLiteral("mix")).toDouble(e.mix);
    return e;
}

ClipHall hallAusJson(const QJsonObject& v)
{
    ClipHall h;
    h.an = v.value(QStringLiteral("on")).toBool(false);
    h.groesse = v.value(QStringLiteral("size")).toDouble(h.groesse);
    h.sekunden = v.value(QStringLiteral("decay")).toDouble(h.sekunden);
    h.daempfung = v.value(QStringLiteral("damping")).toDouble(h.daempfung);
    h.mix = v.value(QStringLiteral("mix")).toDouble(h.mix);
    return h;
}

ClipSidechain sidechainAusJson(const QJsonObject& v)
{
    ClipSidechain s;
    s.an = v.value(QStringLiteral("on")).toBool(false);
    s.kanal = v.value(QStringLiteral("channel")).toInt(0);
    s.tiefeDb = v.value(QStringLiteral("depth")).toDouble(s.tiefeDb);
    s.attackMs = v.value(QStringLiteral("attack")).toDouble(s.attackMs);
    s.releaseMs = v.value(QStringLiteral("release")).toDouble(s.releaseMs);
    return s;
}

/// Die Liste `path` (seit Fassung 5). Einen Baustein, den dieses Programm
/// nicht kennt, laesst es weg — das steht im Bericht.
ClipEffekte reiheAusJson(const QJsonArray& reihe, QStringList* bericht)
{
    ClipEffekte e;
    for (const QJsonValue& eintrag : reihe)
    {
        const QJsonObject v = eintrag.toObject();
        const QString art = v.value(QStringLiteral("type")).toString();
        if (art == kBausteinFilter)
            e.reihe.emplace_back(filterAusJson(v));
        else if (art == kBausteinVerzerrung)
            e.reihe.emplace_back(verzerrungAusJson(v));
        else if (art == kBausteinEcho)
            e.reihe.emplace_back(echoAusJson(v, bericht));
        else if (art == kBausteinHall)
            e.reihe.emplace_back(hallAusJson(v));
        else if (art == kBausteinSidechain)  // seit Fassung 17
            e.reihe.emplace_back(sidechainAusJson(v));
        else if (bericht != nullptr)
        {
            const QString zeile = QStringLiteral("Unknown effect '%1'").arg(art);
            if (!bericht->contains(zeile)) bericht->append(zeile);
        }
    }
    return e;
}

/// Das Feld `effects` bis Fassung 4: drei feste Effekte, von denen nur in der
/// Datei stand, was von der Vorgabe abwich. Daraus wird die Reihe in der
/// Folge, in der sie gerechnet wurden — Distortion, Echo, Reverb; was nicht
/// in der Datei stand, wird kein Baustein.
ClipEffekte effekteAusJson(const QJsonObject& o, QStringList* bericht)
{
    ClipEffekte e;
    if (const QJsonValue wert = o.value(kBausteinVerzerrung); wert.isObject())
        e.reihe.emplace_back(verzerrungAusJson(wert.toObject()));
    if (const QJsonValue wert = o.value(kBausteinEcho); wert.isObject())
        e.reihe.emplace_back(echoAusJson(wert.toObject(), bericht));
    if (const QJsonValue wert = o.value(kBausteinHall); wert.isObject())
        e.reihe.emplace_back(hallAusJson(wert.toObject()));
    return e;
}

// --- Klaenge und Wave-Muster ---

/// Die Zeile fuer den Bericht, wenn ein genannter Klang fehlt — ein eigenes oder
/// mitgeliefertes Sample, eine Datei; leer = er ist da (oder ein Klang des Kits, oder keiner).
QString fehltKlang(const QString& klang)
{
    if (istEigenerKlang(klang) || istBibliotheksKlang(klang))
    {
        const QString datei = sampleDatei(klang);
        if (datei.isEmpty() || !QFileInfo::exists(datei)) return QStringLiteral("Sample not found: %1").arg(klang);
        return {};
    }
    if (!klang.isEmpty() && !istKitKlang(klang) && !QFileInfo::exists(klang))
        return QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(klang));
    return {};
}

/// Ein Wave-Muster in `o` (Name, Takte und Art stehen schon da): seit Fassung 16, alle
/// Felder immer geschrieben.
QJsonObject waveAlsJson(const Muster& m, const QString& basisOrdner, QJsonObject o)
{
    const WaveAngaben& w = m.wave;
    // eine Nennung wie eine Sample-Schicht (WV2 a): ein eigenes oder mitgeliefertes beim Namen
    o[QStringLiteral("file")] =
        istMitgelieferterKlang(w.datei) || istEigenerKlang(w.datei) ? w.datei : fuerDatei(w.datei, basisOrdner);
    o[QStringLiteral("start")] = w.start;
    o[QStringLiteral("end")] = w.ende;
    o[QStringLiteral("offset")] = w.versatz;
    o[QStringLiteral("gain")] = w.gainDb;
    o[QStringLiteral("fadeIn")] = w.fadeInMs;
    o[QStringLiteral("fadeOut")] = w.fadeOutMs;
    o[QStringLiteral("referenceBpm")] = w.bezugBpm;
    o[QStringLiteral("followTempo")] = w.folgtTempo;
    o[QStringLiteral("pitchMethod")] = tonhoehenArtName(w.tonhoehenArt);
    o[QStringLiteral("lanes")] = zeitspurenAlsJson(m.zeitspuren);
    // Autotune: je Abschnitt eine Zeile Anfang, Ende, Zielton, Cent, Strength, Speed
    QJsonArray abschnitte;
    for (const AutotuneAbschnitt& a : w.autotune.abschnitte)
        abschnitte.append(QJsonArray{a.anfang, a.ende, a.zielHoehe, a.zielCent, a.staerke, a.speedMs});
    o[QStringLiteral("autotune")] = QJsonObject{
        {QStringLiteral("key"), w.autotune.grundton},
        {QStringLiteral("scale"), skalaName(w.autotune.skala)},
        {QStringLiteral("strength"), w.autotune.staerke},
        {QStringLiteral("speed"), w.autotune.speedMs},
        {QStringLiteral("sections"), abschnitte},
    };
    // die Herkunft nach Bounce (WV7 a) in der Huelle einer `.lvclip` (§4o); leer = keine
    o[QStringLiteral("origin")] =
        w.herkunft.leer() ? QJsonObject{} : austauschAlsJson(AustauschArt::Clip, w.herkunft.clip(), basisOrdner);
    return o;
}

void waveAusJson(const QJsonObject& o, Muster& m, const QString& basisOrdner, QStringList* bericht)
{
    WaveAngaben& w = m.wave;
    const QString datei = o.value(QStringLiteral("file")).toString();
    w.datei = istMitgelieferterKlang(datei) || istEigenerKlang(datei) ? datei : ausDatei(datei, basisOrdner);
    if (bericht != nullptr)
        if (const QString zeile = fehltKlang(w.datei); !zeile.isEmpty() && !bericht->contains(zeile))
            bericht->append(zeile);
    w.start = o.value(QStringLiteral("start")).toDouble(0.0);
    w.ende = o.value(QStringLiteral("end")).toDouble(0.0);
    w.versatz = o.value(QStringLiteral("offset")).toDouble(0.0);
    w.gainDb = o.value(QStringLiteral("gain")).toDouble(0.0);
    w.fadeInMs = o.value(QStringLiteral("fadeIn")).toDouble(0.0);
    w.fadeOutMs = o.value(QStringLiteral("fadeOut")).toDouble(0.0);
    w.bezugBpm = o.value(QStringLiteral("referenceBpm")).toDouble(120.0);
    w.folgtTempo = o.value(QStringLiteral("followTempo")).toBool(false);
    w.tonhoehenArt = tonhoehenArtAusName(o.value(QStringLiteral("pitchMethod")).toString());
    m.zeitspuren = zeitspurenAusJson(o.value(QStringLiteral("lanes")).toObject());
    const QJsonObject autotune = o.value(QStringLiteral("autotune")).toObject();
    w.autotune.grundton = autotune.value(QStringLiteral("key")).toInt(0);
    w.autotune.skala = skalaAusName(autotune.value(QStringLiteral("scale")).toString());
    w.autotune.staerke = autotune.value(QStringLiteral("strength")).toDouble(w.autotune.staerke);
    w.autotune.speedMs = autotune.value(QStringLiteral("speed")).toDouble(w.autotune.speedMs);
    for (const QJsonValue& av : autotune.value(QStringLiteral("sections")).toArray())
    {
        const QJsonArray werte = av.toArray();
        if (werte.size() < 3) continue;
        AutotuneAbschnitt a;
        a.anfang = werte[0].toDouble();
        a.ende = werte[1].toDouble();
        a.zielHoehe = werte[2].toInt(60);
        a.zielCent = werte.size() > 3 ? werte[3].toInt(0) : 0;
        a.staerke = werte.size() > 4 ? werte[4].toDouble(w.autotune.staerke) : w.autotune.staerke;
        a.speedMs = werte.size() > 5 ? werte[5].toDouble(w.autotune.speedMs) : w.autotune.speedMs;
        w.autotune.abschnitte.push_back(a);
    }
    const QJsonObject herkunft = o.value(QStringLiteral("origin")).toObject();
    if (herkunft.isEmpty()) return;
    // was in der Herkunft fehlt, meldet erst *Bounce again* — gespielt wird sie nicht
    Loop clip;
    if (austauschAusJson(herkunft, AustauschArt::Clip, clip, basisOrdner))
        w.herkunft = Herkunft(std::move(clip));
    else if (bericht != nullptr)
        bericht->append(QStringLiteral("Bounce origin not readable: %1").arg(m.name));
}

}  // namespace

double echoSchlaege(EchoZeit zeit)
{
    switch (zeit)
    {
        case EchoZeit::Sechzehntel: return 0.25;
        case EchoZeit::Achtel: return 0.5;
        case EchoZeit::AchtelPunktiert: return 0.75;
        case EchoZeit::Viertel: return 1.0;
        case EchoZeit::Halbe: return 2.0;
    }
    return 0.75;
}

bool istKitKlang(const QString& klang)
{
    return klang.startsWith(kKitVorsatz);
}

bool istBibliotheksKlang(const QString& klang)
{
    return klang.startsWith(kBibliothekVorsatz);
}

bool istMitgelieferterKlang(const QString& klang)
{
    return istKitKlang(klang) || istBibliotheksKlang(klang);
}

QString pfadFuerDatei(const QString& datei, const QString& basisOrdner)
{
    return fuerDatei(datei, basisOrdner);
}

QString pfadAusDatei(const QString& eintrag, const QString& basisOrdner)
{
    return ausDatei(eintrag, basisOrdner);
}

bool istEigenerKlang(const QString& klang)
{
    return istEigenesSample(klang);
}

std::vector<KernSpurWert> richteKernSpuren(std::vector<KernSpurWert> werte)
{
    std::vector<KernSpurWert> aus;
    for (KernSpurWert& w : werte)
    {
        w.name = w.name.trimmed();
        if (w.name.isEmpty() || !std::isfinite(w.wert)) continue;
        if (!std::all_of(w.name.begin(), w.name.end(), [](QChar c) { return c.isLetter() && c.unicode() < 128; })) continue;
        const auto da = std::find_if(aus.begin(), aus.end(), [&w](const KernSpurWert& x) { return x.name == w.name; });
        if (da != aus.end())
            da->wert = w.wert;  // der letzte gilt
        else
            aus.push_back(std::move(w));
    }
    std::sort(aus.begin(), aus.end(), [](const KernSpurWert& a, const KernSpurWert& b) { return a.name < b.name; });
    return aus;
}

QJsonObject kernSpurenAlsJson(const std::vector<KernSpurWert>& werte)
{
    QJsonObject o;
    for (const KernSpurWert& w : richteKernSpuren(werte)) o[w.name] = w.wert;
    return o;
}

std::vector<KernSpurWert> kernSpurenAusJson(const QJsonObject& objekt)
{
    std::vector<KernSpurWert> werte;
    for (auto it = objekt.begin(); it != objekt.end(); ++it)
        if (it.value().isDouble()) werte.push_back(KernSpurWert{it.key(), it.value().toDouble()});
    return richteKernSpuren(std::move(werte));
}

QString Spur::spielt() const
{
    if (instrument.isEmpty()) return klang;
    if (kernSpuren.empty()) return tonKlang(instrument, hoehe, dauerMs);  // derselbe Name wie bis Stufe 34h
    TonAngabe ton;
    ton.instrument = instrument;
    ton.hoehe = hoehe;
    ton.dauerMs = dauerMs;
    ton.kernSpuren = kernSpuren;
    return tonKlang(ton);
}

bool istTon(const QString& klang)
{
    return klang.startsWith(kTonVorsatz);
}

QString tonKlang(const QString& instrument, int hoehe, int dauerMs)
{
    return QStringLiteral("%1%2:%3:%4").arg(kTonVorsatz, instrument).arg(hoehe).arg(dauerMs);
}

QString instrumentVorgabe()
{
    return kInstrumentVorgabe;
}

bool istInstrumentDatei(const QString& nennung)
{
    return nennung.endsWith(kInstrumentEndung, Qt::CaseInsensitive);
}

QString tonKlang(const TonAngabe& ton)
{
    QString name = tonKlang(ton.instrument, ton.hoehe, ton.dauerMs);
    if (ton.saite >= 0) name += QStringLiteral(":s%1").arg(ton.saite);
    if (ton.teilton > 1) name += QStringLiteral(":h%1").arg(ton.teilton);  // seit Stufe 24b
    if (ton.richtung == Richtung::Auf) name += QStringLiteral(":u");
    if ((ton.artikulationen & kPalmMute) != 0) name += QStringLiteral(":m");
    if ((ton.artikulationen & kTapping) != 0) name += QStringLiteral(":t");
    // seit Stufe 34m-8 (BW1 a, BW2 a): Fall, Doit, Growl
    if ((ton.artikulationen & kFall) != 0) name += QStringLiteral(":f");
    if ((ton.artikulationen & kDoit) != 0) name += QStringLiteral(":d");
    if ((ton.artikulationen & kGrowl) != 0) name += QStringLiteral(":g");
    if ((ton.artikulationen & kOberesManual) != 0) name += QStringLiteral(":o");  // seit S304 (RG2 a)
    // seit Stufe 25b (S-L6 a): der Verlauf und der Bend, lesbar
    if (!ton.verlauf.empty())
    {
        QStringList teile;
        for (const TonWechsel& w : ton.verlauf)
        {
            QString teil = QStringLiteral("%1%2%3").arg(w.ms).arg(w.gleitet ? QLatin1Char('g') : w.weich ? QLatin1Char('w') : QLatin1Char('l')).arg(w.hoehe);
            if (w.stufe) teil += QLatin1Char('a') + QString::number(*w.stufe);  // seit 34m-10h-3
            if (w.growl) teil += QLatin1Char('g');
            teile << teil;
        }
        name += QStringLiteral(":v") + teile.join(QLatin1Char(','));
    }
    if (!ton.biegung.empty())
    {
        QStringList teile;
        for (const TonBiegung& b : ton.biegung) teile << QStringLiteral("%1-%2").arg(b.ms).arg(b.viertel);
        name += QStringLiteral(":b") + teile.join(QLatin1Char(','));
    }
    // seit Stufe 28c-1b: die Spuren Pitch und Vibrato, je Punkt ms und Cent; seit 28c-2b
    // Expression, je Punkt ms und Tausendstel
    const auto verlaufText = [](const auto& punkte, auto wert) {
        QStringList teile;
        for (const auto& p : punkte) teile << QStringLiteral("%1=%2").arg(p.ms).arg(p.*wert);
        return teile.join(QLatin1Char(','));
    };
    if (!ton.tonhoehe.empty()) name += QStringLiteral(":q") + verlaufText(ton.tonhoehe, &TonPunkt::cent);
    if (!ton.vibrato.empty()) name += QStringLiteral(":w") + verlaufText(ton.vibrato, &TonPunkt::cent);
    if (!ton.ausdruckMuster.empty()) name += QStringLiteral(":x") + verlaufText(ton.ausdruckMuster, &PegelPunkt::tausendstel);
    if (!ton.ausdruckClip.empty()) name += QStringLiteral(":y") + verlaufText(ton.ausdruckClip, &PegelPunkt::tausendstel);
    if (ton.teil != TonTeil::Alle) name += QStringLiteral(":p%1").arg(static_cast<int>(ton.teil));  // seit Stufe 25c
    // seit Stufe 34h-5 (TM2 a): die festen Werte der Spuren des Kerns, geordnet
    if (const std::vector<KernSpurWert> werte = richteKernSpuren(ton.kernSpuren); !werte.empty())
    {
        QStringList teile;
        for (const KernSpurWert& w : werte) teile << w.name + QLatin1Char('=') + QString::number(w.wert, 'g', 12);
        name += QStringLiteral(":k") + teile.join(QLatin1Char(','));
    }
    // seit Stufe 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit
    if (!ton.schalterVerlauf.empty())
    {
        QStringList spuren;
        for (const SchalterVerlauf& v : ton.schalterVerlauf)
        {
            QStringList punkte;
            for (const SchalterPunkt& p : v.punkte) punkte << QStringLiteral("%1=%2").arg(p.ms).arg(QString::number(p.wert, 'g', 12));
            spuren << v.name + QLatin1Char('@') + punkte.join(QLatin1Char(','));
        }
        name += QStringLiteral(":z") + spuren.join(QLatin1Char('/'));
    }
    if (ton.saat != 0) name += QStringLiteral(":r%1").arg(ton.saat);  // seit Stufe 34m-10d-1 (SA1 a)
    if (ton.anschlagStufe < 0) name += QStringLiteral(":a%1").arg(ton.anschlagStufe);  // seit Stufe 31a (HK2 a)
    if (ton.endeMs > 0) name += QStringLiteral(":e%1").arg(ton.endeMs);
    return name;
}

namespace
{

/// `:v240l59,480g62` — je Wechsel ms, `l`, `g` oder (34m-10h-3) `w`, die Tonhoehe; an geblasenen Noten dahinter `a<stufe>`
/// und `g` bei Growl (`240w62a-6g`).
bool zerlegeVerlauf(QStringView text, std::vector<TonWechsel>& verlauf)
{
    for (const QStringView teil : text.split(QLatin1Char(',')))
    {
        qsizetype art = 0;
        while (art < teil.size() && teil[art].isDigit()) ++art;
        if (art == 0 || art + 1 >= teil.size()) return false;
        const QChar zeichen = teil[art];
        if (zeichen != QLatin1Char('l') && zeichen != QLatin1Char('g') && zeichen != QLatin1Char('w')) return false;
        bool msOk = false;
        bool hoeheOk = false;
        const int ms = teil.left(art).toInt(&msOk);
        TonWechsel w{ms, 0, zeichen == QLatin1Char('g'), zeichen == QLatin1Char('w')};
        QStringView rest = teil.mid(art + 1);
        if (rest.endsWith(QLatin1Char('g')))
        {
            w.growl = true;
            rest.chop(1);
        }
        if (const qsizetype a = rest.indexOf(QLatin1Char('a')); a >= 0)
        {
            bool stufeOk = false;
            w.stufe = rest.mid(a + 1).toInt(&stufeOk);
            if (!stufeOk || *w.stufe > 0) return false;
            rest = rest.left(a);
        }
        w.hoehe = rest.toInt(&hoeheOk);
        if (!msOk || !hoeheOk) return false;
        verlauf.push_back(w);
    }
    return !verlauf.empty();
}
/// `:b0-0,90-8` — je Punkt ms und Viertel.
bool zerlegeBiegung(QStringView text, std::vector<TonBiegung>& biegung)
{
    for (const QStringView teil : text.split(QLatin1Char(',')))
    {
        const qsizetype strich = teil.indexOf(QLatin1Char('-'));
        if (strich <= 0) return false;
        bool msOk = false;
        bool viertelOk = false;
        const int ms = teil.left(strich).toInt(&msOk);
        const int viertel = teil.mid(strich + 1).toInt(&viertelOk);
        if (!msOk || !viertelOk || ms < 0 || viertel < 0) return false;
        biegung.push_back(TonBiegung{ms, viertel});
    }
    return !biegung.empty();
}
/// `:q0=0,500=-150` — je Punkt ms und Cent (Stufe 28c-1b; der Wert darf negativ sein);
/// `:x0=1000,500=250` — je Punkt ms und Tausendstel (Stufe 28c-2b; 0 … 1000).
template <class Punkt>
bool zerlegePunkte(QStringView text, std::vector<Punkt>& punkte)
{
    for (const QStringView teil : text.split(QLatin1Char(',')))
    {
        const qsizetype gleich = teil.indexOf(QLatin1Char('='));
        if (gleich <= 0) return false;
        bool msOk = false;
        bool wertOk = false;
        const int ms = teil.left(gleich).toInt(&msOk);
        const int wert = teil.mid(gleich + 1).toInt(&wertOk);
        if (!msOk || !wertOk || ms < 0) return false;
        if constexpr (std::is_same_v<Punkt, PegelPunkt>)
            if (wert < 0 || wert > 1000) return false;
        punkte.push_back(Punkt{ms, wert});
    }
    return !punkte.empty();
}

/// `:zmute@0=2/wah@0=1,120=1,120=0` — je Schalter-Spur der Name, `@`, die Punkte ms=wert (Stufe 34m-8, BW5 a).
bool zerlegeSchalterVerlauf(QStringView text, std::vector<SchalterVerlauf>& verlauf)
{
    for (const QStringView spur : text.split(QLatin1Char('/')))
    {
        const qsizetype at = spur.indexOf(QLatin1Char('@'));
        if (at <= 0) return false;
        SchalterVerlauf v{spur.left(at).toString(), {}};
        for (const QStringView teil : spur.mid(at + 1).split(QLatin1Char(',')))
        {
            const qsizetype gleich = teil.indexOf(QLatin1Char('='));
            if (gleich <= 0) return false;
            bool msOk = false, wertOk = false;
            const int ms = teil.left(gleich).toInt(&msOk);
            const double wert = teil.mid(gleich + 1).toDouble(&wertOk);
            if (!msOk || !wertOk || ms < 0) return false;
            v.punkte.push_back({ms, wert});
        }
        verlauf.push_back(std::move(v));
    }
    return !verlauf.empty();
}

/// `:kroll=1,stroke=4` — je Wert der Name (Buchstaben) und die Zahl (Stufe 34h-5).
bool zerlegeKernSpuren(QStringView text, std::vector<KernSpurWert>& werte)
{
    for (const QStringView teil : text.split(QLatin1Char(',')))
    {
        const qsizetype gleich = teil.indexOf(QLatin1Char('='));
        if (gleich <= 0) return false;
        bool ok = false;
        const double wert = teil.mid(gleich + 1).toDouble(&ok);
        if (!ok) return false;
        werte.push_back(KernSpurWert{teil.left(gleich).toString(), wert});
    }
    return !werte.empty();
}

/// Den Namen eines Tons zerlegen (ohne Vorsatz). Von hinten: die Zusaetze
/// `:e<ms>`, `:s<n>` (seit Stufe 23b), `:h<n>`, `:u`, `:m`, `:t` (seit Stufe
/// 24b), `:v…`, `:b…` (seit Stufe 25b), `:q…`, `:w…` (seit Stufe 28c-1b), `:x…`, `:y…` (seit Stufe 28c-2b),
/// `:p1`, `:p2` (seit Stufe 25c), `:a<stufe>` (seit Stufe 31a), dann Dauer und Tonhoehe als reine Zahlen — davor
/// das Instrument, das als Pfad selbst einen Doppelpunkt tragen kann (C:/…).
bool zerlegeTonRest(QString rest, TonAngabe& ton)
{
    TonAngabe zusatz;
    for (int runde = 0; runde < 20; ++runde)
    {
        const qsizetype vor = rest.lastIndexOf(QLatin1Char(':'));
        if (vor < 0 || vor + 2 > rest.size()) break;
        const QStringView stueck = QStringView(rest).mid(vor + 1);
        if (stueck == QLatin1String("u"))
            zusatz.richtung = Richtung::Auf;
        else if (stueck == QLatin1String("p1"))
            zusatz.teil = TonTeil::Folgend;
        else if (stueck == QLatin1String("p2"))
            zusatz.teil = TonTeil::Eigen;
        else if (stueck == QLatin1String("m"))
            zusatz.artikulationen |= kPalmMute;
        else if (stueck == QLatin1String("t"))
            zusatz.artikulationen |= kTapping;
        else if (stueck == QLatin1String("f"))
            zusatz.artikulationen |= kFall;
        else if (stueck == QLatin1String("d"))
            zusatz.artikulationen |= kDoit;
        else if (stueck == QLatin1String("g"))
            zusatz.artikulationen |= kGrowl;
        else if (stueck == QLatin1String("o"))
            zusatz.artikulationen |= kOberesManual;
        else if (stueck.front() == QLatin1Char('v') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegeVerlauf(stueck.mid(1), zusatz.verlauf)) return false;
        }
        else if (stueck.front() == QLatin1Char('b') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegeBiegung(stueck.mid(1), zusatz.biegung)) return false;
        }
        else if (stueck.front() == QLatin1Char('q') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegePunkte(stueck.mid(1), zusatz.tonhoehe)) return false;
        }
        else if (stueck.front() == QLatin1Char('w') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegePunkte(stueck.mid(1), zusatz.vibrato)) return false;
        }
        else if (stueck.front() == QLatin1Char('x') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegePunkte(stueck.mid(1), zusatz.ausdruckMuster)) return false;
        }
        else if (stueck.front() == QLatin1Char('y') && stueck.size() > 1 && stueck[1].isDigit())
        {
            if (!zerlegePunkte(stueck.mid(1), zusatz.ausdruckClip)) return false;
        }
        else if (stueck.front() == QLatin1Char('k') && stueck.size() > 1 && stueck[1].isLetter())
        {
            // seit Stufe 34h-5 (TM2 a): feste Werte der Spuren des Kerns
            if (!zerlegeKernSpuren(stueck.mid(1), zusatz.kernSpuren)) return false;
            zusatz.kernSpuren = richteKernSpuren(std::move(zusatz.kernSpuren));
        }
        else if (stueck.front() == QLatin1Char('z') && stueck.size() > 1 && stueck[1].isLetter())
        {
            // seit Stufe 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit
            if (!zerlegeSchalterVerlauf(stueck.mid(1), zusatz.schalterVerlauf)) return false;
        }
        else if (stueck.front() == QLatin1Char('r') && stueck.size() > 1 && stueck[1].isDigit())
        {
            // seit Stufe 34m-10d-1 (SA1 a): die Saat eines Kerns mit Zufall, nie 0
            bool ok = false;
            const qulonglong saat = stueck.mid(1).toULongLong(&ok);
            if (!ok || saat == 0 || saat > 0xFFFFFFFFull) return false;
            zusatz.saat = static_cast<std::uint32_t>(saat);
        }
        else if (stueck.front() == QLatin1Char('a') && stueck.size() > 2 && stueck[1] == QLatin1Char('-'))
        {
            // seit Stufe 31a (HK2 a): die Anschlagstufe, immer unter 0
            bool ok = false;
            const int stufe = stueck.mid(1).toInt(&ok);
            if (!ok || stufe >= 0) return false;
            zusatz.anschlagStufe = stufe;
        }
        else
        {
            const QChar art = stueck.front();
            if (art != QLatin1Char('s') && art != QLatin1Char('e') && art != QLatin1Char('h')) break;
            bool ok = false;
            const int wert = stueck.mid(1).toInt(&ok);
            if (!ok || wert < 0) return false;
            (art == QLatin1Char('s') ? zusatz.saite : art == QLatin1Char('e') ? zusatz.endeMs : zusatz.teilton) = wert;
        }
        rest.truncate(vor);
    }
    const qsizetype vorDauer = rest.lastIndexOf(QLatin1Char(':'));
    const qsizetype vorHoehe = vorDauer > 0 ? rest.lastIndexOf(QLatin1Char(':'), vorDauer - 1) : -1;
    if (vorHoehe <= 0) return false;
    bool hoeheOk = false;
    bool dauerOk = false;
    const int h = rest.mid(vorHoehe + 1, vorDauer - vorHoehe - 1).toInt(&hoeheOk);
    const int ms = rest.mid(vorDauer + 1).toInt(&dauerOk);
    if (!hoeheOk || !dauerOk || ms <= 0) return false;
    zusatz.instrument = rest.left(vorHoehe);
    zusatz.hoehe = h;
    zusatz.dauerMs = ms;
    ton = std::move(zusatz);
    return true;
}

}  // namespace

bool zerlegeTon(const QString& klang, TonAngabe& ton)
{
    return istTon(klang) && zerlegeTonRest(klang.mid(kTonVorsatz.size()), ton);
}

bool zerlegeTon(const QString& klang, QString& instrument, int& hoehe, int& dauerMs)
{
    TonAngabe ton;
    if (!zerlegeTon(klang, ton)) return false;
    instrument = ton.instrument;
    hoehe = ton.hoehe;
    dauerMs = ton.dauerMs;
    return true;
}

const Muster* Loop::findeMuster(const QString& name) const
{
    const auto it = std::find_if(muster.begin(), muster.end(), [&name](const Muster& m) { return m.name == name; });
    return it == muster.end() ? nullptr : &*it;
}

double swingVon(const Loop& loop, const Muster& muster)
{
    // ohne Offset genau der Swing des Loops — alte Loops rechnen Bit fuer Bit wie bis Fassung 14
    if (muster.swingOffset == 0.0) return loop.swing;
    return std::clamp(loop.swing + muster.swingOffset, 0.0, 1.0);
}

double Kanal::gainFaktor() const
{
    if (gainDb <= kKanalGainMinDb) return 0.0;  // an der unteren Grenze: −∞
    return std::pow(10.0, std::min(gainDb, kKanalGainMaxDb) / 20.0);
}

int Loop::clipTakte(const LoopClip& clip) const
{
    const Muster* m = findeMuster(clip.muster);
    return m != nullptr ? std::max(1, clip.wiederholungen) * m->takte : 0;
}

int Loop::durchlaufTakte() const
{
    int ende = 0;
    for (const Kanal& kanal : kanaele)
        for (const LoopClip& clip : kanal.clips) ende = std::max(ende, clip.startTakt + clipTakte(clip));
    return std::max(1, ende);
}

double Loop::durchlaufMs() const
{
    if (bpm <= 0.0 || schritteJeSchlag <= 0) return 0.0;
    // SPT-3: ohne Tempo-Spur genau `durchlaufSchritte() * 60000.0 / bpm / schritteJeSchlag`
    return zeitachse().dauerMs(0.0, durchlaufSchritte());
}

double Loop::takteFuerSekunden(int startTakt, double sekunden) const
{
    const double taktSekunden = bpm > 0.0 ? schlaegeJeTakt * 60.0 / bpm : 0.0;
    if (taktSekunden <= 0.0 || schritteJeSchlag <= 0) return 0.0;
    if (tempo.empty()) return sekunden / taktSekunden;
    const Tempoachse achse = zeitachse();
    const double von = static_cast<double>(startTakt) * schritteJeTakt();
    return (achse.schrittBeiMs(achse.msBei(von) + sekunden * 1000.0) - von) / schritteJeTakt();
}

double Loop::sekundenDerTakte(int startTakt, double takte) const
{
    const double taktSekunden = bpm > 0.0 ? schlaegeJeTakt * 60.0 / bpm : 0.0;
    if (taktSekunden <= 0.0 || schritteJeSchlag <= 0) return 0.0;
    if (tempo.empty()) return takte * taktSekunden;
    const double von = static_cast<double>(startTakt) * schritteJeTakt();
    return zeitachse().dauerMs(von, takte * schritteJeTakt()) / 1000.0;
}

double Loop::schritteVonMs(double ms) const
{
    if (!tempo.empty() && bpm > 0.0 && schritteJeSchlag > 0) return zeitachse().schrittBeiMs(ms);
    const double dauer = durchlaufMs();
    return dauer > 0.0 ? ms / dauer * durchlaufSchritte() : 0.0;
}

double Loop::stelleImMuster(double schritt, const QString& name) const
{
    const std::vector<double> stellen = stellenImMuster(schritt, name);
    return stellen.empty() ? -1.0 : stellen.front();
}

std::vector<double> Loop::stellenImMuster(double schritt, const QString& name) const
{
    const Muster* m = findeMuster(name);
    if (m == nullptr || schritt < 0.0) return {};
    const int spt = schritteJeTakt();
    const double musterSchritte = static_cast<double>(m->takte) * spt;
    if (musterSchritte <= 0.0) return {};
    struct Treffer
    {
        int startTakt;
        double stelle;
    };
    // eingeschaltete Kanaele zuerst: was man hoert, geht vor — ein ausgeschalteter nur,
    // wenn sonst keiner dort liegt
    for (const bool nurAn : {true, false})
    {
        std::vector<Treffer> treffer;
        for (const Kanal& kanal : kanaele)
        {
            if (nurAn != kanal.an) continue;
            for (const LoopClip& clip : kanal.clips)
            {
                if (clip.muster != name) continue;
                const double anfang = static_cast<double>(clip.startTakt) * spt;
                const double ende = anfang + static_cast<double>(clipTakte(clip)) * spt;
                if (schritt >= anfang && schritt < ende)
                    treffer.push_back({clip.startTakt, std::fmod(schritt - anfang, musterSchritte)});
            }
        }
        if (treffer.empty()) continue;
        if (!nurAn) return {treffer.front().stelle};
        // W8-2 a: der zuletzt begonnene zuerst — bei gleichem Anfang bleibt der obere Kanal vorn
        std::stable_sort(treffer.begin(), treffer.end(),
                         [](const Treffer& a, const Treffer& b) { return a.startTakt > b.startTakt; });
        std::vector<double> stellen;
        stellen.reserve(treffer.size());
        for (const Treffer& t : treffer) stellen.push_back(t.stelle);
        return stellen;
    }
    return {};
}

QString frozenKlang(const QString& abdruck)
{
    return kFrozenVorsatz + abdruck;
}

QString abdruckVonKlang(const QString& klang)
{
    return klang.startsWith(kFrozenVorsatz) ? klang.mid(kFrozenVorsatz.size()) : QString();
}

QStringList Loop::klangNamen(const InstrumentVon& saiten, const Eingefroren& eingefroren) const
{
    QStringList namen;
    QSet<QString> gesehen;
    const auto nimm = [&](const QString& klang) {
        if (klang.isEmpty() || gesehen.contains(klang)) return;
        gesehen.insert(klang);
        namen << klang;
    };
    // eingefrorene Clips (Stufe 30f) spielen ihre Wellenform, nicht ihre Toene
    const auto istEingefroren = [&](std::size_t k, const LoopClip& clip) {
        return eingefroren.contains({static_cast<int>(k), clip.startTakt});
    };
    // ein Muster, das nur in eingefrorenen Clips liegt, braucht keine Klaenge — eines ohne
    // Clip nennt sie wie bisher
    const auto gebraucht = [&](const Muster& m) {
        if (eingefroren.empty()) return true;
        bool liegt = false;
        for (std::size_t k = 0; k < kanaele.size(); ++k)
            for (const LoopClip& clip : kanaele[k].clips)
            {
                if (clip.muster != m.name) continue;
                if (!istEingefroren(k, clip)) return true;
                liegt = true;
            }
        return !liegt;
    };
    // die Toene der Saiteninstrumente je Vorkommen (Stufe 23b) — dieselbe Rechnung wie `plane`
    std::vector<std::vector<ClipToene>> jeKanal;
    if (saiten)
        for (std::size_t k = 0; k < kanaele.size(); ++k) jeKanal.push_back(toeneImKanal(*this, k, saiten));
    for (const Muster& m : muster)
    {
        if (!gebraucht(m)) continue;
        if (m.art == MusterArt::Wave)
        {
            // Stufe 15c (WV8 a): je Wave-Muster ein vorab gerechneter Klang; ohne Datei keiner
            if (m.wave.datei.isEmpty()) continue;
            if (tempo.empty())
            {
                nimm(waveKlangName(waveKlangVon(*this, m)));
                continue;
            }
            // SPT-3 (SPT3-1 a): mit Tempo-Spur je Wiederholung eines Clips einer — dieselbe Rechnung wie `plane`
            for (std::size_t k = 0; k < kanaele.size(); ++k)
                for (const LoopClip& clip : kanaele[k].clips)
                {
                    if (clip.muster != m.name || istEingefroren(k, clip)) continue;
                    for (int r = 0; r < clip.wiederholungen; ++r) nimm(waveKlangName(waveKlangVon(*this, m, clip.startTakt, r)));
                }
            continue;
        }
        if (m.art != MusterArt::Instrument)
        {
            for (const Spur& spur : m.spuren) nimm(spur.spielt());
            continue;
        }
        const InstrumentAuskunft auskunft = saiten ? saiten(m.instrument) : InstrumentAuskunft{};
        if (!auskunft.saiten.istSaiteninstrument())
        {
            // GS-5-5: an der Harfe auch mit *Let ring*; SPT-3: mit Tempo-Spur haengt jede Dauer an ihrer Stelle
            // XB1 a (S296): mit Expression im Ton ebenso
            if (!spieltJeVorkommen(m, auskunft) && tempo.empty() && !spieltExpressionImTon(*this, m, auskunft))
            {
                for (const Note& note : m.noten)
                {
                    // Stufe 31b (HK2 a): an einer Hammer-Saite mit der Anschlagstufe — wie in `plane`
                    TonAngabe ton;
                    ton.instrument = m.instrument;
                    ton.hoehe = note.hoehe;
                    ton.dauerMs = notenMs(note);
                    ton.anschlagStufe = stufeDerNote(note, auskunft.stufeImNamen);
                    ton.teilton = teiltonDerNote(note, auskunft);  // GS-5-4 (GS13 a), wie `tonImClip`
                    nimm(tonKlang(ton));
                }
                continue;
            }
            // mit Pedal (Stufe 28b), Pitch oder Vibrato (28c-1b): je Vorkommen — dieselbe Rechnung wie `plane`
            for (std::size_t k = 0; k < kanaele.size(); ++k)
                for (const LoopClip& clip : kanaele[k].clips)
                {
                    if (clip.muster != m.name || istEingefroren(k, clip)) continue;
                    // S259: die Enden von *Let ring* an der Harfe einmal je Clip (sonst quadratisch in den Noten)
                    const std::vector<double> harfenEnden = harfenEndenImClip(*this, m, clip.wiederholungen, auskunft);
                    const std::uint32_t grund = saatGrundVon(kanaele[k], clip);  // 34m-10d-1 (SA1 a)
                    const std::vector<int> lunge = lungeImClip(*this, m, clip, auskunft);  // 34m-10f-3 (LV1 a)
                    const std::vector<int> bindungen = bindungenImMuster(*this, m, auskunft);  // 34m-10h-3
                    for (int r = 0; r < clip.wiederholungen; ++r)
                        for (std::size_t i = 0; i < m.noten.size(); ++i)
                            for (const TonAngabe& ton : toeneImClip(*this, m, clip.wiederholungen, r, i, auskunft, harfenEnden, clip.startTakt,
                                                                    grund, lunge, bindungen, &clip))
                                nimm(tonKlang(ton));  // ohne Vorrat keiner, in einer Kette der des Kopfes
                }
            continue;
        }
        for (std::size_t k = 0; k < kanaele.size(); ++k)
            for (std::size_t c = 0; c < kanaele[k].clips.size(); ++c)
            {
                if (kanaele[k].clips[c].muster != m.name || istEingefroren(k, kanaele[k].clips[c])) continue;
                for (const std::vector<GeplanterTon>& runde : jeKanal[k][c])
                    for (const GeplanterTon& ton : runde)
                    {
                        nimm(tonKlang(ton));
                        for (const TonAngabe& zusatz : ton.zusatz) nimm(tonKlang(zusatz));  // Stufe 25c
                    }
            }
    }
    for (std::size_t k = 0; k < kanaele.size(); ++k)
        for (const LoopClip& clip : kanaele[k].clips)
            if (const auto ort = eingefroren.find({static_cast<int>(k), clip.startTakt}); ort != eingefroren.end())
                nimm(frozenKlang(ort->second));
    // S303 (GR2 a): je Kanal die Geraeusche der Mechanik — dieselbe Rechnung wie `plane`
    for (std::size_t k = 0; k < kanaele.size(); ++k)
        for (const GeplantesGeraeusch& g : geraeuscheImKanal(*this, k, saiten, eingefroren)) nimm(g.name);
    // 31e-2 (MS1 a): je Kanal die Fenster des Mitschwingens — dieselbe Rechnung wie `plane`
    for (std::size_t k = 0; k < kanaele.size(); ++k)
        for (const GeplantesMitschwingen& fenster : mitschwingenImKanal(*this, k, saiten, eingefroren)) nimm(fenster.name);
    return namen;
}

int Loop::notenMs(const Note& note) const
{
    if (bpm <= 0.0 || schritteJeSchlag <= 0) return 1;
    // mit dem Versatz des Endes (31d-9, N1 a); ohne ihn wie bis Fassung 13
    return std::max(1, static_cast<int>(std::lround(notenDauer(note) * 60000.0 / bpm / schritteJeSchlag)));
}

const Anschlag* anschlagAn(const Muster& muster, int schritt)
{
    for (const Anschlag& anschlag : muster.anschlaege)
        if (anschlag.schritt == schritt) return &anschlag;
    return nullptr;
}

void setzeAnschlag(Muster& muster, const Anschlag& anschlag)
{
    std::vector<Anschlag>& liste = muster.anschlaege;
    liste.erase(std::remove_if(liste.begin(), liste.end(),
                               [&anschlag](const Anschlag& a) { return a.schritt == anschlag.schritt; }),
                liste.end());
    if (anschlag.weichtAb()) liste.push_back(anschlag);
    richteAnschlaege(muster);
}

void richteAnschlaege(Muster& muster)
{
    std::vector<Anschlag>& liste = muster.anschlaege;
    for (Anschlag& anschlag : liste)
    {
        // −1 heisst „wie das Muster"; was keine Zahl oder negativ ist, auch
        anschlag.spreadMs = std::isfinite(anschlag.spreadMs) && anschlag.spreadMs >= 0.0
                                ? std::min(anschlag.spreadMs, kSpreadMaxMs)
                                : -1.0;
        const int art = static_cast<int>(anschlag.art);
        if (art < static_cast<int>(Anschlagart::Hand) || art > static_cast<int>(Anschlagart::Zugleich))
            anschlag.art = Anschlagart::Hand;
    }
    const auto ohneNote = [&muster](const Anschlag& anschlag) {
        return std::none_of(muster.noten.begin(), muster.noten.end(),
                            [&anschlag](const Note& note) { return note.schritt == anschlag.schritt; });
    };
    liste.erase(std::remove_if(liste.begin(), liste.end(),
                               [&ohneNote](const Anschlag& a) { return !a.weichtAb() || ohneNote(a); }),
                liste.end());
    std::stable_sort(liste.begin(), liste.end(),
                     [](const Anschlag& a, const Anschlag& b) { return a.schritt < b.schritt; });
    liste.erase(std::unique(liste.begin(), liste.end(),
                            [](const Anschlag& a, const Anschlag& b) { return a.schritt == b.schritt; }),
                liste.end());
}

void uebernimmVorgaben(Muster& muster, const Saitensatz& saiten)
{
    muster.saitenwahl = saiten.wahl;
    muster.strum = saiten.strum;
}

void wechsleVorgaben(Muster& muster, const Saitensatz& alt, const Saitensatz& neu)
{
    // ohne Saiten gelten die leeren Vorgaben — so wird eine neue Basis mit der
    // ersten Gitarre zu einer Gitarre mit deren Vorgaben
    const Saitensatz ohne;
    const Saitensatz& vorher = alt.istSaiteninstrument() ? alt : ohne;
    const Saitensatz& nachher = neu.istSaiteninstrument() ? neu : ohne;
    if (muster.saitenwahl == vorher.wahl) muster.saitenwahl = nachher.wahl;
    if (muster.strum == vorher.strum) muster.strum = nachher.strum;
}

void Loop::richte(QStringList* bericht)
{
    bpm = inGrenzen(bpm, kBpmMin, kBpmMax, 120.0);
    schlaegeJeTakt = std::clamp(schlaegeJeTakt, 1, kRasterMax);
    schritteJeSchlag = std::clamp(schritteJeSchlag, 1, kRasterMax);
    swing = inGrenzen(swing, 0.0, 1.0, 0.0);
    laut = inGrenzen(laut, 0.0, 1.0, 0.5);
    richteTempo(tempo, kBpmMin, kBpmMax);

    QStringList namen;
    for (std::size_t i = 0; i < muster.size(); ++i)
    {
        Muster& m = muster[i];
        if (m.name.isEmpty()) m.name = QStringLiteral("Pattern %1").arg(i + 1);
        if (namen.contains(m.name))
        {
            if (bericht != nullptr) bericht->append(QStringLiteral("Pattern name used twice: %1").arg(m.name));
        }
        else
            namen.append(m.name);
        m.takte = std::clamp(m.takte, kTakteMin, taktHoechstens(m.art));
        m.swingOffset = inGrenzen(m.swingOffset, -kSwingOffsetMax, kSwingOffsetMax, 0.0);
        if (m.art == MusterArt::Wave)
        {
            // eine Tondatei hat weder Spuren noch Noten, keinen Swing offset (RS1-1 a) und von
            // den Spuren ueber der Zeit nur Expression und Pitch (Stufe 15b)
            m.spuren.clear();
            m.zeilen.clear();
            m.kit.clear();
            m.instrument.clear();
            m.noten.clear();
            m.stimmen.clear();
            m.saitenwahl = Saitenwahl::JeKlang;
            m.strum = Strum{};
            m.anschlaege.clear();
            m.laut = 1.0;
            m.pan = 0.0;
            m.stumm = false;
            m.swingOffset = 0.0;
            for (const Steuerspur spur : kAlleSteuerspuren)
                if (spur != Steuerspur::Expression && spur != Steuerspur::Pitch) m.zeitspuren.von(spur).clear();
            m.zeitspuren.schalter.clear();
            m.zeitspuren.linien.clear();  // 34m-10e: ein Wave-Muster hat keinen Kern
            m.zeitspuren.atem.clear();    // 34m-10f-2: und keine Noten, die ein Atem kuerzt
            m.lunge = Lunge{};            // 34m-10f-3
            m.streuung = false;           // 34m-10f-5
            const double schritte = static_cast<double>(m.takte) * schritteJeTakt();
            richteZeitspuren(m.zeitspuren, schritte);
            richteWave(m.wave, schritte);
            continue;
        }
        m.wave = WaveAngaben{};  // nur ein Wave-Muster traegt sie
        if (m.art == MusterArt::Instrument)
        {
            // ein Instrument hat keine Spuren; seine Noten bleiben im Muster
            m.spuren.clear();
            m.zeilen.clear();
            if (m.instrument.isEmpty()) m.instrument = kInstrumentVorgabe;
            m.laut = inGrenzen(m.laut, 0.0, 1.0, 1.0);
            m.pan = inGrenzen(m.pan, -1.0, 1.0, 0.0);
            const int schritte = m.takte * schritteJeTakt();
            for (Note& note : m.noten)
            {
                note.hoehe = std::clamp(note.hoehe, kHoeheMin, kHoeheMax);
                note.laenge = std::clamp(note.laenge, 1, std::max(1, schritte - note.schritt));
                note.laut = inGrenzen(note.laut, 0.0, 1.0, 1.0);
                if (note.saite < -1 || note.saite >= kSaitenMax) note.saite = -1;
                note.artikulationen &= kArtikulationenAlle;
                richteBend(note.bend);
                // 31d-9: Stimme 0 … 16 (HD2-1 a), Versatz des Anfangs 0 … < 1, des Endes > −1 … 0 (N1 a);
                // die Note endet nicht hinter dem Muster
                note.stimme = std::clamp(note.stimme, 0, kStimmenMax);
                note.versatzAnfang = inGrenzen(note.versatzAnfang, 0.0, kVersatzHoechstens, 0.0);
                note.versatzEnde = inGrenzen(note.versatzEnde, -kVersatzHoechstens, 0.0, 0.0);
                if (const double ueber = notenAnfang(note) + notenDauer(note) - schritte; ueber > 0.0)
                    note.versatzEnde = std::max(-kVersatzHoechstens, note.versatzEnde - ueber);
            }
            while (m.stimmen.size() > kStimmenMax) m.stimmen.removeLast();
            if (m.saitenwahl != Saitenwahl::Hand) m.saitenwahl = Saitenwahl::JeKlang;
            richteStrum(m.strum, handStellen(m.strum.raster, schlaegeJeTakt, schritteJeSchlag));
            m.noten.erase(std::remove_if(m.noten.begin(), m.noten.end(),
                                         [schritte](const Note& n) {
                                             return n.schritt < 0 || n.schritt >= schritte || n.laut <= 0.0;
                                         }),
                          m.noten.end());
            // nach Anfang (Schritt, dann Versatz), dann Tonhoehe; je Anfang und Tonhoehe eine (31d-9:
            // zwei gleiche Toene im selben Schritt mit verschiedenem Versatz bleiben beide)
            std::stable_sort(m.noten.begin(), m.noten.end(), [](const Note& a, const Note& b) {
                if (a.schritt != b.schritt) return a.schritt < b.schritt;
                if (a.versatzAnfang != b.versatzAnfang) return a.versatzAnfang < b.versatzAnfang;
                return a.hoehe < b.hoehe;
            });
            m.noten.erase(std::unique(m.noten.begin(), m.noten.end(),
                                      [](const Note& a, const Note& b) {
                                          return a.schritt == b.schritt && a.versatzAnfang == b.versatzAnfang &&
                                                 a.hoehe == b.hoehe;
                                      }),
                          m.noten.end());
            richteAnschlaege(m);
            richteZeitspuren(m.zeitspuren, schritte);
            // 34m-10f-3 (LV1 a): der Vorrat in seinen Grenzen
            m.lunge.vorratL = std::isfinite(m.lunge.vorratL) ? std::clamp(m.lunge.vorratL, kLungeMinL, kLungeMaxL) : kLungeVorgabeL;
            m.lunge.massstab = std::isfinite(m.lunge.massstab) ? std::clamp(m.lunge.massstab, kDynamikMassstabMin, kDynamikMassstabMax) : 1.0;
            continue;
        }
        m.instrument.clear();
        m.noten.clear();
        m.saitenwahl = Saitenwahl::JeKlang;
        m.strum = Strum{};
        m.anschlaege.clear();
        m.zeitspuren = Zeitspuren{};  // ein Drumkit traegt keine Spuren ueber der Zeit
        m.lunge = Lunge{};            // 34m-10f-3: und atmet nicht
        m.streuung = false;           // 34m-10f-5: und streut nicht
        m.laut = 1.0;
        m.pan = 0.0;
        m.stumm = false;
        for (Spur& spur : m.spuren)
        {
            spur.laut = inGrenzen(spur.laut, 0.0, 1.0, 1.0);
            spur.pan = inGrenzen(spur.pan, -1.0, 1.0, 0.0);
        }
        m.zeilen.resize(m.spuren.size());
        const auto schritte = static_cast<std::size_t>(m.takte * schritteJeTakt());
        for (std::vector<double>& zeile : m.zeilen)
        {
            zeile.resize(schritte, 0.0);
            for (double& wert : zeile) wert = inGrenzen(wert, 0.0, 1.0, 0.0);
        }
    }

    for (Kanal& kanal : kanaele)
    {
        // Clips ohne Muster gehen: sie haetten keine Laenge
        const auto fehlt = [&](const LoopClip& clip) {
            if (namen.contains(clip.muster)) return false;
            if (bericht != nullptr) bericht->append(QStringLiteral("Pattern not found: %1").arg(clip.muster));
            return true;
        };
        kanal.clips.erase(std::remove_if(kanal.clips.begin(), kanal.clips.end(), fehlt), kanal.clips.end());
        for (LoopClip& clip : kanal.clips)
        {
            clip.startTakt = std::max(0, clip.startTakt);
            clip.wiederholungen = std::max(1, clip.wiederholungen);
            richteEffekte(clip.effekte);
            richtePunkte(clip.expression, 0.0, 1.0);  // Punkte hinter dem Ende bleiben (SK8 a)
            // Freeze (30f): nur ein Abdruck zaehlt, sonst nicht eingefroren
            if (!clip.frozen.isEmpty() && !istAbdruck(clip.frozen))
            {
                if (bericht != nullptr) bericht->append(QStringLiteral("Frozen mark not valid: %1").arg(clip.frozen));
                clip.frozen.clear();
            }
        }
        std::stable_sort(kanal.clips.begin(), kanal.clips.end(),
                         [](const LoopClip& a, const LoopClip& b) { return a.startTakt < b.startTakt; });
        // Ueberlappung: der spaetere Clip beginnt, wo der fruehere endet
        int frei = 0;
        for (LoopClip& clip : kanal.clips)
        {
            clip.startTakt = std::max(clip.startTakt, frei);
            frei = clip.startTakt + clipTakte(clip);
        }
    }

    // Stufe 15l (ST2 a): eine fehlende oder doppelte Kennung bekommt die naechste freie
    // (`freieKennung`); die erste von zweien gleichen bleibt
    int naechste = freieKennung(*this);
    QSet<int> vergeben;
    for (Kanal& kanal : kanaele)
    {
        if (kanal.kennung <= 0 || vergeben.contains(kanal.kennung)) kanal.kennung = naechste++;
        vergeben.insert(kanal.kennung);
    }
    // ein Verweis ins Leere oder im Kreis bleibt stehen und klingt ohne Steuersignal (WV5 a)
    if (bericht == nullptr) return;
    for (std::size_t k = 0; k < kanaele.size(); ++k)
        for (const LoopClip& clip : kanaele[k].clips)
            for (const ClipBaustein& baustein : clip.effekte.reihe)
            {
                const int kennung = steuerKennung(baustein);
                if (kennung <= 0) continue;
                const int ziel = kanalMitKennung(*this, kennung);
                QString zeile;
                if (ziel < 0)
                    zeile = QStringLiteral("Sidechain channel not found: %1 (channel %2)").arg(kennung).arg(kanaele[k].name);
                else if (steuerKanal(*this, static_cast<int>(k), baustein) < 0)
                    zeile = QStringLiteral("Sidechain in a loop: %1 from %2")
                                .arg(kanaele[k].name, kanaele[static_cast<std::size_t>(ziel)].name);
                if (!zeile.isEmpty() && !bericht->contains(zeile)) bericht->append(zeile);
            }
}

int steuerKennung(const ClipBaustein& baustein)
{
    const auto* sidechain = std::get_if<ClipSidechain>(&baustein);
    return sidechain != nullptr ? sidechain->kanal : 0;
}

int freieKennung(const Loop& loop)
{
    int hoechste = 0;
    for (const Kanal& kanal : loop.kanaele)
    {
        hoechste = std::max(hoechste, kanal.kennung);
        for (const LoopClip& clip : kanal.clips)
            for (const ClipBaustein& baustein : clip.effekte.reihe) hoechste = std::max(hoechste, steuerKennung(baustein));
    }
    return hoechste + 1;
}

bool bausteinAn(const ClipBaustein& baustein)
{
    return std::visit([](const auto& werte) { return werte.an; }, baustein);
}

std::vector<int> steuerQuellen(const Loop& loop, int kanal, const LoopClip& clip)
{
    std::vector<bool> drin(loop.kanaele.size(), false);
    const auto nimm = [&](const auto& selbst, int k, const LoopClip& c) -> void {
        if (!c.effekteWirken()) return;
        for (const ClipBaustein& baustein : c.effekte.reihe)
        {
            if (!bausteinAn(baustein)) continue;
            const int ziel = steuerKanal(loop, k, baustein);
            if (ziel < 0 || drin[static_cast<std::size_t>(ziel)]) continue;
            drin[static_cast<std::size_t>(ziel)] = true;
            for (const LoopClip& weiter : loop.kanaele[static_cast<std::size_t>(ziel)].clips) selbst(selbst, ziel, weiter);
        }
    };
    nimm(nimm, kanal, clip);
    std::vector<int> quellen;
    for (std::size_t k = 0; k < drin.size(); ++k)
        if (drin[k]) quellen.push_back(static_cast<int>(k));
    return quellen;
}

int kanalMitKennung(const Loop& loop, int kennung)
{
    if (kennung <= 0) return -1;
    for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        if (loop.kanaele[k].kennung == kennung) return static_cast<int>(k);
    return -1;
}

int steuerKanal(const Loop& loop, int kanal, const ClipBaustein& baustein)
{
    const int ziel = kanalMitKennung(loop, steuerKennung(baustein));
    if (ziel < 0) return -1;
    // ein Kreis: vom genannten Kanal fuehren Steuersignale (jeder Baustein, an oder aus) zurueck zu `kanal`
    std::vector<bool> gesehen(loop.kanaele.size(), false);
    std::vector<int> offen{ziel};
    while (!offen.empty())
    {
        const int k = offen.back();
        offen.pop_back();
        if (k == kanal) return -1;
        if (gesehen[static_cast<std::size_t>(k)]) continue;
        gesehen[static_cast<std::size_t>(k)] = true;
        for (const LoopClip& clip : loop.kanaele[static_cast<std::size_t>(k)].clips)
            for (const ClipBaustein& b : clip.effekte.reihe)
                if (const int weiter = kanalMitKennung(loop, steuerKennung(b)); weiter >= 0) offen.push_back(weiter);
    }
    return ziel;
}

QJsonObject alsJson(const Loop& loop, const QString& basisOrdner)
{
    QJsonObject wurzel;
    wurzel[QStringLiteral("format")] = kFormat;
    wurzel[QStringLiteral("version")] = kVersion;
    wurzel[QStringLiteral("bpm")] = loop.bpm;
    wurzel[QStringLiteral("beatsPerBar")] = loop.schlaegeJeTakt;
    wurzel[QStringLiteral("stepsPerBeat")] = loop.schritteJeSchlag;
    wurzel[QStringLiteral("swing")] = loop.swing;
    wurzel[QStringLiteral("volume")] = loop.laut;
    wurzel[QStringLiteral("limiter")] = loop.limiter;  // seit Fassung 11, immer geschrieben
    wurzel[QStringLiteral("tempo")] = tempoAlsJson(loop.tempo);  // seit Fassung 20, immer geschrieben
    // die Tags: nur, was gesetzt ist — ein Loop ohne Tags traegt den Block nicht
    QJsonObject tags;
    const auto tag = [&tags](const char* name, const QString& wert) {
        if (!wert.isEmpty()) tags[QLatin1String(name)] = wert;
    };
    tag("title", loop.tags.titel);
    tag("artist", loop.tags.kuenstler);
    tag("album", loop.tags.album);
    tag("year", loop.tags.jahr);
    tag("genre", loop.tags.genre);
    tag("track", loop.tags.nummer);
    tag("lyrics", loop.tags.text);
    if (!tags.isEmpty()) wurzel[QStringLiteral("tags")] = tags;

    QJsonArray muster;
    for (const Muster& m : loop.muster)
    {
        QJsonObject o;
        o[QStringLiteral("name")] = m.name;
        o[QStringLiteral("bars")] = m.takte;
        if (m.art == MusterArt::Wave)
        {
            // seit Fassung 16, alle Felder immer — ohne Swing offset (RS1-1 a)
            o[QStringLiteral("kind")] = kArtWave;
            muster.append(waveAlsJson(m, basisOrdner, o));
            continue;
        }
        o[QStringLiteral("swingOffset")] = m.swingOffset;  // seit Fassung 15, immer
        if (m.art == MusterArt::Instrument)
        {
            o[QStringLiteral("kind")] = kArtInstrument;
            // ein mitgeliefertes beim Namen, eine eigene Datei beim Pfad — wie ein Sample
            o[QStringLiteral("instrument")] =
                istInstrumentDatei(m.instrument) ? fuerDatei(m.instrument, basisOrdner) : m.instrument;
            o[QStringLiteral("volume")] = m.laut;
            o[QStringLiteral("pan")] = m.pan;
            o[QStringLiteral("mute")] = m.stumm;
            // je Note eine Zeile: Schritt, Laenge, Tonhoehe, Lautstaerke — seit
            // Fassung 8 als fuenfter Wert die Saite, nur wenn die Note eine traegt;
            // seit Fassung 9 als sechster die Artikulationen (die Saite dann als −1),
            // seit Fassung 10 als siebter der Bend (Saite und Artikulationen dann davor);
            // seit Fassung 14 als achter bis zehnter Stimme, Versatz des Anfangs, Versatz des
            // Endes — nur wenn einer davon gesetzt ist (alles davor dann ausgeschrieben). Die
            // Zeile traegt, was die Note braucht; „keine Stimme, auf dem Raster“ aendert sich nie
            QJsonArray noten;
            for (const Note& note : m.noten)
            {
                QJsonArray zeile{note.schritt, note.laenge, note.hoehe, note.laut};
                const bool mitStimme = note.stimme != 0 || note.versatzAnfang != 0.0 || note.versatzEnde != 0.0;
                const bool mitBend = !note.bend.empty() || mitStimme;
                if (note.saite >= 0 || note.artikulationen != 0 || mitBend) zeile.append(note.saite);
                if (note.artikulationen != 0 || mitBend) zeile.append(note.artikulationen);
                if (mitBend) zeile.append(bendAlsJson(note.bend));
                if (mitStimme)
                {
                    zeile.append(note.stimme);
                    zeile.append(note.versatzAnfang);
                    zeile.append(note.versatzEnde);
                }
                noten.append(zeile);
            }
            o[QStringLiteral("notes")] = noten;
            o[QStringLiteral("voices")] = QJsonArray::fromStringList(m.stimmen);  // seit Fassung 14, immer
            // seit Fassung 8; Per chord ist die Vorgabe und steht nicht da
            if (m.saitenwahl != Saitenwahl::JeKlang)
                o[QStringLiteral("stringChoice")] = saitenwahlName(m.saitenwahl);
            // seit Fassung 9, immer (S-W11 a): die Datei klingt gleich, wie immer die Vorgabe spaeter lautet
            o[QStringLiteral("strum")] = strumAlsJson(m.strum);
            if (!m.anschlaege.empty())
            {
                QJsonArray anschlaege;
                for (const Anschlag& anschlag : m.anschlaege)
                {
                    QJsonObject a{{QStringLiteral("step"), anschlag.schritt},
                                  {QStringLiteral("stroke"), anschlagartName(anschlag.art)}};
                    if (anschlag.spreadMs >= 0.0) a[QStringLiteral("spread")] = anschlag.spreadMs;
                    anschlaege.append(a);
                }
                o[QStringLiteral("strokes")] = anschlaege;
            }
            o[QStringLiteral("lanes")] = zeitspurenAlsJson(m.zeitspuren);  // seit Fassung 12, immer
            // 34m-10f-3 (LV1 a): die Lunge, seit Fassung 22 immer
            o[QStringLiteral("lungs")] = QJsonObject{{QStringLiteral("on"), m.lunge.an},
                                                     {QStringLiteral("capacity"), m.lunge.vorratL},
                                                     {QStringLiteral("dynamicScale"), m.lunge.massstab}};
            o[QStringLiteral("spread")] = m.streuung;  // 34m-10f-5 (ST1 a): seit Fassung 22 immer
            muster.append(o);
            continue;
        }
        o[QStringLiteral("kind")] = kArtDrumkit;
        QJsonArray spuren;
        for (const Spur& spur : m.spuren)
        {
            QJsonObject s;
            s[QStringLiteral("name")] = spur.name;
            s[QStringLiteral("sound")] = istMitgelieferterKlang(spur.klang) || istEigenerKlang(spur.klang)
                                             ? spur.klang
                                             : fuerDatei(spur.klang, basisOrdner);
            s[QStringLiteral("volume")] = spur.laut;
            s[QStringLiteral("pan")] = spur.pan;
            s[QStringLiteral("mute")] = spur.stumm;
            if (!spur.instrument.isEmpty())
            {
                // seit Fassung 4; `sound` bleibt daneben stehen — ein aelteres Programm spielt dann den
                s[QStringLiteral("instrument")] =
                    istInstrumentDatei(spur.instrument) ? fuerDatei(spur.instrument, basisOrdner) : spur.instrument;
                s[QStringLiteral("note")] = spur.hoehe;
                s[QStringLiteral("length")] = spur.dauerMs;
                s[QStringLiteral("coreTracks")] = kernSpurenAlsJson(spur.kernSpuren);  // seit Fassung 18, immer geschrieben
            }
            // seit S123 (Entscheid K1 a): freiwillig, ein aelteres Programm liest es nicht
            if (!spur.rolle.isEmpty()) s[QStringLiteral("role")] = spur.rolle;
            spuren.append(s);
        }
        o[QStringLiteral("tracks")] = spuren;
        // seit S123 (Entscheid K4 a): das zuletzt angewendete Kit, freiwillig
        if (!m.kit.isEmpty())
            o[QStringLiteral("kit")] = m.kit.endsWith(kKitEndung, Qt::CaseInsensitive) ? fuerDatei(m.kit, basisOrdner) : m.kit;
        QJsonArray zeilen;
        for (const std::vector<double>& zeile : m.zeilen)
        {
            QJsonArray werte;
            for (const double wert : zeile) werte.append(wert);
            zeilen.append(werte);
        }
        o[QStringLiteral("rows")] = zeilen;
        muster.append(o);
    }
    wurzel[QStringLiteral("patterns")] = muster;

    QJsonArray kanaele;
    for (const Kanal& kanal : loop.kanaele)
    {
        QJsonObject k;
        k[QStringLiteral("name")] = kanal.name;
        k[QStringLiteral("enabled")] = kanal.an;
        k[QStringLiteral("gain")] = kanal.gainDb;  // seit Fassung 11, immer geschrieben
        k[QStringLiteral("id")] = kanal.kennung;   // seit Fassung 17, immer geschrieben
        QJsonArray clips;
        for (const LoopClip& clip : kanal.clips)
        {
            QJsonObject c;
            c[QStringLiteral("pattern")] = clip.muster;
            c[QStringLiteral("start")] = clip.startTakt;
            c[QStringLiteral("repeat")] = clip.wiederholungen;
            if (!clip.effekte.reihe.empty()) c[QStringLiteral("path")] = reiheAlsJson(clip.effekte);
            if (!clip.effekteAn) c[QStringLiteral("fxOn")] = false;  // seit Fassung 7
            c[QStringLiteral("expression")] = punkteAlsJson(clip.expression);  // seit Fassung 12, immer
            c[QStringLiteral("frozen")] = clip.frozen;                         // seit Fassung 13, immer
            clips.append(c);
        }
        k[QStringLiteral("clips")] = clips;
        kanaele.append(k);
    }
    wurzel[QStringLiteral("channels")] = kanaele;
    return wurzel;
}

bool ausJson(const QJsonObject& wurzel, Loop& loop, const QString& basisOrdner, QStringList* bericht)
{
    if (wurzel.value(QStringLiteral("format")).toString() != kFormat) return false;
    const int version = wurzel.value(QStringLiteral("version")).toInt(kVersion);
    if (version < kVersionAelteste) return false;
    if (bericht != nullptr && version > kVersion)
        bericht->append(QStringLiteral("File was written by a newer version"));

    Loop neu;
    neu.bpm = wurzel.value(QStringLiteral("bpm")).toDouble(neu.bpm);
    neu.schlaegeJeTakt = wurzel.value(QStringLiteral("beatsPerBar")).toInt(neu.schlaegeJeTakt);
    neu.schritteJeSchlag = wurzel.value(QStringLiteral("stepsPerBeat")).toInt(neu.schritteJeSchlag);
    neu.swing = wurzel.value(QStringLiteral("swing")).toDouble(neu.swing);
    neu.laut = wurzel.value(QStringLiteral("volume")).toDouble(neu.laut);
    neu.limiter = wurzel.value(QStringLiteral("limiter")).toBool(true);  // seit Fassung 11; fehlt es: an
    neu.tempo = tempoAusJson(wurzel.value(QStringLiteral("tempo")).toArray());  // seit Fassung 20; fehlt sie: fest
    const QJsonObject tags = wurzel.value(QStringLiteral("tags")).toObject();
    neu.tags.titel = tags.value(QStringLiteral("title")).toString();
    neu.tags.kuenstler = tags.value(QStringLiteral("artist")).toString();
    neu.tags.album = tags.value(QStringLiteral("album")).toString();
    neu.tags.jahr = tags.value(QStringLiteral("year")).toString();
    neu.tags.genre = tags.value(QStringLiteral("genre")).toString();
    neu.tags.nummer = tags.value(QStringLiteral("track")).toString();
    neu.tags.text = tags.value(QStringLiteral("lyrics")).toString();

    for (const QJsonValue& mv : wurzel.value(QStringLiteral("patterns")).toArray())
    {
        const QJsonObject o = mv.toObject();
        Muster m;
        m.name = o.value(QStringLiteral("name")).toString();
        // eine Art, die diese Fassung nicht kennt: das Muster bleibt weg,
        // seine Clips meldet `richte`
        const QString art = o.value(QStringLiteral("kind")).toString(kArtDrumkit);
        if (art != kArtDrumkit && art != kArtInstrument && art != kArtWave)
        {
            if (bericht != nullptr)
                bericht->append(QStringLiteral("Unknown pattern kind '%1': %2").arg(art, m.name));
            continue;
        }
        m.takte = o.value(QStringLiteral("bars")).toInt(kTakteNeu);
        if (art == kArtWave)  // seit Fassung 16
        {
            m.art = MusterArt::Wave;
            waveAusJson(o, m, basisOrdner, bericht);
            neu.muster.push_back(std::move(m));
            continue;
        }
        m.swingOffset = o.value(QStringLiteral("swingOffset")).toDouble(0.0);  // seit Fassung 15; fehlt es: wie der Loop
        if (art == kArtInstrument)
        {
            m.art = MusterArt::Instrument;
            m.instrument = o.value(QStringLiteral("instrument")).toString();
            if (istInstrumentDatei(m.instrument))
            {
                m.instrument = ausDatei(m.instrument, basisOrdner);
                if (bericht != nullptr && !QFileInfo::exists(m.instrument))
                {
                    const QString zeile =
                        QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(m.instrument));
                    if (!bericht->contains(zeile)) bericht->append(zeile);
                }
            }
            m.laut = o.value(QStringLiteral("volume")).toDouble(1.0);
            m.pan = o.value(QStringLiteral("pan")).toDouble(0.0);
            m.stumm = o.value(QStringLiteral("mute")).toBool(false);
            for (const QJsonValue& nv : o.value(QStringLiteral("notes")).toArray())
            {
                const QJsonArray werte = nv.toArray();
                if (werte.size() < 3) continue;
                Note note;
                note.schritt = werte[0].toInt();
                note.laenge = werte[1].toInt(1);
                note.hoehe = werte[2].toInt(60);
                note.laut = werte.size() > 3 ? werte[3].toDouble(1.0) : 1.0;
                note.saite = werte.size() > 4 ? werte[4].toInt(-1) : -1;  // seit Fassung 8
                note.artikulationen = werte.size() > 5 ? werte[5].toInt(0) : 0;  // seit Fassung 9
                if (werte.size() > 6) note.bend = bendAusJson(werte[6].toArray());  // seit Fassung 10
                // seit Fassung 14; fehlen sie: keine Stimme, auf dem Raster
                note.stimme = werte.size() > 7 ? werte[7].toInt(0) : 0;
                note.versatzAnfang = werte.size() > 8 ? werte[8].toDouble(0.0) : 0.0;
                note.versatzEnde = werte.size() > 9 ? werte[9].toDouble(0.0) : 0.0;
                m.noten.push_back(std::move(note));
            }
            for (const QJsonValue& name : o.value(QStringLiteral("voices")).toArray())  // seit Fassung 14
                m.stimmen.append(name.toString());
            m.saitenwahl = saitenwahlAusName(o.value(QStringLiteral("stringChoice")).toString());
            // seit Fassung 9; fehlt es, gilt die Vorgabe
            m.strum = strumAusJson(o.value(QStringLiteral("strum")).toObject());
            for (const QJsonValue& av : o.value(QStringLiteral("strokes")).toArray())
            {
                const QJsonObject a = av.toObject();
                Anschlag anschlag;
                anschlag.schritt = a.value(QStringLiteral("step")).toInt(-1);
                anschlag.art = anschlagartAusName(a.value(QStringLiteral("stroke")).toString());
                anschlag.spreadMs = a.value(QStringLiteral("spread")).toDouble(-1.0);
                m.anschlaege.push_back(anschlag);
            }
            // seit Fassung 12; fehlt es, gelten die Vorgaben des Instruments
            m.zeitspuren = zeitspurenAusJson(o.value(QStringLiteral("lanes")).toObject());
            // 34m-10f-3: seit Fassung 22; davor ohne Lunge
            const QJsonObject lunge = o.value(QStringLiteral("lungs")).toObject();
            m.lunge.an = lunge.value(QStringLiteral("on")).toBool(false);
            m.lunge.vorratL = lunge.value(QStringLiteral("capacity")).toDouble(kLungeVorgabeL);
            m.lunge.massstab = lunge.value(QStringLiteral("dynamicScale")).toDouble(1.0);
            m.streuung = o.value(QStringLiteral("spread")).toBool(false);  // 34m-10f-5: fehlt es, ohne Streuung
            neu.muster.push_back(std::move(m));
            continue;
        }
        for (const QJsonValue& sv : o.value(QStringLiteral("tracks")).toArray())
        {
            const QJsonObject s = sv.toObject();
            Spur spur;
            spur.name = s.value(QStringLiteral("name")).toString();
            const QString klang = s.value(QStringLiteral("sound")).toString();
            spur.klang = istMitgelieferterKlang(klang) || istEigenerKlang(klang) ? klang : ausDatei(klang, basisOrdner);
            spur.laut = s.value(QStringLiteral("volume")).toDouble(1.0);
            spur.pan = s.value(QStringLiteral("pan")).toDouble(0.0);
            spur.stumm = s.value(QStringLiteral("mute")).toBool(false);
            // seit Fassung 4: ein Instrument mit Note und Laenge
            spur.instrument = s.value(QStringLiteral("instrument")).toString();
            if (istInstrumentDatei(spur.instrument)) spur.instrument = ausDatei(spur.instrument, basisOrdner);
            spur.hoehe = std::clamp(s.value(QStringLiteral("note")).toInt(spur.hoehe), 0, 127);
            spur.dauerMs = std::clamp(s.value(QStringLiteral("length")).toInt(spur.dauerMs), kSpurDauerMinMs, kSpurDauerMaxMs);
            // seit Fassung 18 (Stufe 34h-5): die Spielweise des Instruments; davor gibt es keine
            if (!spur.instrument.isEmpty()) spur.kernSpuren = kernSpurenAusJson(s.value(QStringLiteral("coreTracks")).toObject());
            // seit S123: die Rolle im Kit, so wie sie dasteht (geprueft wird sie beim Kitwechsel, DrumKit.hpp)
            spur.rolle = s.value(QStringLiteral("role")).toString().trimmed().toLower();
            if (bericht != nullptr)
            {
                // was fehlt, steht im Bericht — fuer den Klang nur, wenn die Spur ihn auch spielt
                QString zeile;
                if (!spur.instrument.isEmpty())
                {
                    if (istInstrumentDatei(spur.instrument) && !QFileInfo::exists(spur.instrument))
                        zeile = QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(spur.instrument));
                }
                else
                    zeile = fehltKlang(spur.klang);
                if (!zeile.isEmpty() && !bericht->contains(zeile)) bericht->append(zeile);
            }
            m.spuren.push_back(std::move(spur));
        }
        for (const QJsonValue& zv : o.value(QStringLiteral("rows")).toArray())
        {
            std::vector<double> zeile;
            for (const QJsonValue& wert : zv.toArray()) zeile.push_back(wert.toDouble());
            m.zeilen.push_back(std::move(zeile));
        }
        // seit S123: das zuletzt angewendete Kit
        m.kit = o.value(QStringLiteral("kit")).toString();
        if (m.kit.endsWith(kKitEndung, Qt::CaseInsensitive)) m.kit = ausDatei(m.kit, basisOrdner);
        neu.muster.push_back(std::move(m));
    }

    for (const QJsonValue& kv : wurzel.value(QStringLiteral("channels")).toArray())
    {
        const QJsonObject k = kv.toObject();
        Kanal kanal;
        kanal.name = k.value(QStringLiteral("name")).toString();
        kanal.an = k.value(QStringLiteral("enabled")).toBool(true);
        // seit Fassung 11; fehlt es: 0 dB
        kanal.gainDb = std::clamp(k.value(QStringLiteral("gain")).toDouble(0.0), kKanalGainMinDb, kKanalGainMaxDb);
        kanal.kennung = k.value(QStringLiteral("id")).toInt(0);  // seit Fassung 17; fehlt es: `richte` vergibt
        for (const QJsonValue& cv : k.value(QStringLiteral("clips")).toArray())
        {
            const QJsonObject c = cv.toObject();
            LoopClip clip;
            clip.muster = c.value(QStringLiteral("pattern")).toString();
            clip.startTakt = c.value(QStringLiteral("start")).toInt(0);
            clip.wiederholungen = c.value(QStringLiteral("repeat")).toInt(1);
            clip.effekteAn = c.value(QStringLiteral("fxOn")).toBool(true);
            clip.expression = punkteAusJson(c.value(QStringLiteral("expression")).toArray());  // seit Fassung 12
            clip.frozen = c.value(QStringLiteral("frozen")).toString();  // seit Fassung 13; fehlt es: nicht eingefroren
            // seit Fassung 5 die Reihe `path`; davor die drei festen `effects`
            if (const QJsonValue reihe = c.value(QStringLiteral("path")); reihe.isArray())
                clip.effekte = reiheAusJson(reihe.toArray(), bericht);
            else
                clip.effekte = effekteAusJson(c.value(QStringLiteral("effects")).toObject(), bericht);
            kanal.clips.push_back(std::move(clip));
        }
        neu.kanaele.push_back(std::move(kanal));
    }

    // bis Fassung 18 galt vor dem ersten Punkt einer Kurve ihr Wert und ein Pedal als Stufe —
    // seit 19 die Vorgabe und eine Linie (SV1 a, SV2 a, SPT-1): umgestellt, so klingt die Datei gleich
    if (version < 19)
    {
        for (Muster& m : neu.muster) zeitspurenVorFassung19(m.zeitspuren);
        for (Kanal& kanal : neu.kanaele)
            for (LoopClip& clip : kanal.clips) ergaenzeAnfang(clip.expression);
    }
    neu.richte(bericht);
    loop = std::move(neu);
    return true;
}

bool speichereLoop(const Loop& loop, const QString& pfad)
{
    QSaveFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    return datei.write(loopDateiText(alsJson(loop, QFileInfo(pfad).absolutePath()))) >= 0 && datei.commit();
}

QByteArray loopDateiText(const QJsonObject& wurzel)
{
    return zahlenreihenAufEineZeile(QJsonDocument(wurzel).toJson(QJsonDocument::Indented));
}

bool ladeLoop(const QString& pfad, Loop& loop, QStringList* bericht)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return false;
    QJsonParseError fehler;
    const QJsonDocument doc = QJsonDocument::fromJson(datei.readAll(), &fehler);
    if (fehler.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return ausJson(doc.object(), loop, QFileInfo(pfad).absolutePath(), bericht);
}

}  // namespace lumi::loop
