/**
 * @file Freeze.cpp
 * @brief Loop: Freeze — der Fingerabdruck eines Clips (Stufe 30d; Dateien ueber ihren Inhalt seit FZ2 a)
 */

#include "loop/Freeze.hpp"

#include "loop/Boden.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Mitschwingen.hpp"
#include "loop/Sample.hpp"
#include "loop/Tonauftrag.hpp"
#include "loop/WaveKlang.hpp"
#include "loop/Wellenform.hpp"
#include "shape/Kontur.hpp"

#include "audio/WavDatei.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <set>

namespace lumi::loop
{

namespace
{

/// Namen, die nicht klingen, werden fest — so teilen gleiche Clips einen Abdruck.
constexpr char kClipName[] = "clip";
constexpr char kPlatzName[] = "~tail";

/// Der Inhalts-Hash einer Datei, gemerkt zu Ort, Groesse und Aenderungszeit (FZ2 a): gelesen
/// wird nur, wenn sich davon etwas geaendert hat. Von jedem Thread aus benutzbar.
struct DateiStand
{
    qint64 groesse = -1;
    qint64 zeit = -1;
    QByteArray hash;
};

std::mutex& inhaltSperre()
{
    static std::mutex sperre;
    return sperre;
}

std::map<QString, DateiStand>& inhalte()
{
    static std::map<QString, DateiStand> gemerkt;
    return gemerkt;
}

/// Leer = keine Datei.
QByteArray inhaltVon(const QString& datei)
{
    const QFileInfo info(datei);
    if (datei.isEmpty() || !info.isFile()) return {};
    const QString pfad = QDir::cleanPath(info.absoluteFilePath());
    const qint64 groesse = info.size();
    const qint64 zeit = info.lastModified().toMSecsSinceEpoch();
    {
        const std::lock_guard<std::mutex> halt(inhaltSperre());
        const auto ort = inhalte().find(pfad);
        if (ort != inhalte().end() && ort->second.groesse == groesse && ort->second.zeit == zeit) return ort->second.hash;
    }
    QFile lesen(pfad);
    if (!lesen.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&lesen)) return {};
    const QByteArray ergebnis = hash.result().toHex();
    const std::lock_guard<std::mutex> halt(inhaltSperre());
    inhalte()[pfad] = DateiStand{groesse, zeit, ergebnis};
    return ergebnis;
}

/// Ein Verweis auf eine Datei, ersetzt durch ihren Inhalt; fehlt sie, bleibt die Nennung.
QString verweis(const QString& nennung, const QString& datei)
{
    const QByteArray hash = inhaltVon(datei);
    return hash.isEmpty() ? QStringLiteral("missing:") + nennung : QStringLiteral("content:") + QString::fromLatin1(hash);
}

/// SPT-4 (TP1-4 a): klingt nach dem Ende des Clips ein Echo, das dem Tempo folgt? Sein eigenes,
/// oder eines in den Kanaelen, die ihn steuern (Stufe 15l) — sie laufen mit, solange er nachklingt.
bool echoKlingtNach(const Loop& loop, int kanal, const LoopClip& clip, const std::vector<int>& quellen)
{
    const auto mitEcho = [](const LoopClip& c) {
        if (!c.effekteWirken()) return false;
        return std::any_of(c.effekte.reihe.begin(), c.effekte.reihe.end(), [](const ClipBaustein& b) {
            const auto* echo = std::get_if<ClipEcho>(&b);
            return echo != nullptr && echo->an;
        });
    };
    if (mitEcho(clip)) return true;
    for (const int quelle : quellen)
    {
        if (quelle == kanal || quelle < 0 || quelle >= static_cast<int>(loop.kanaele.size())) continue;
        const auto& clips = loop.kanaele[static_cast<std::size_t>(quelle)].clips;
        if (std::any_of(clips.begin(), clips.end(), mitEcho)) return true;
    }
    return false;
}

/// Je Instrument einmal: es selbst mit seinen Samples und Zeichnungen, aus dem Inhalt.
class Instrumente
{
public:
    QString inhalt(const QString& nennung)
    {
        const auto [ort, neu] = m_gemerkt.try_emplace(nennung);
        if (!neu) return ort->second;
        Instrument instrument;
        if (!holeInstrument(nennung, instrument))
        {
            ort->second = QStringLiteral("missing:") + nennung;
            return ort->second;
        }
        for (Schicht& schicht : instrument.schichten)
        {
            if (schicht.schwingung == Schwingung::Sample) schicht.sample = verweis(schicht.sample, sampleDatei(schicht.sample));
            // 34k-7e: der Koerper einer Kern-Schicht, wie jede Datei aus ihrem Inhalt (FZ2 a)
            if (istKernSchicht(schicht) && !schicht.koerper.isEmpty()) schicht.koerper = verweis(schicht.koerper, bodenDatei(schicht.koerper));
            if (schicht.schwingung == Schwingung::Form)
            {
                shape::Zeichnung zeichnung;
                schicht.form = shape::holeZeichnung(schicht.form, zeichnung)
                                   ? QStringLiteral("shape:") +
                                         QString::fromLatin1(QCryptographicHash::hash(
                                                                 QJsonDocument(shape::alsJson(zeichnung)).toJson(QJsonDocument::Compact),
                                                                 QCryptographicHash::Sha1)
                                                                 .toHex())
                                   : QStringLiteral("missing:") + schicht.form;
            }
        }
        ort->second = QStringLiteral("instrument:") +
                      QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(alsJson(instrument)).toJson(QJsonDocument::Compact),
                                                                   QCryptographicHash::Sha1)
                                              .toHex());
        return ort->second;
    }

private:
    std::map<QString, QString> m_gemerkt;
};

}  // namespace

std::optional<Loop> abdruckFassung(const Loop& loop, ClipOrt ort, const InstrumentVon& saiten)
{
    const int nr = findeClip(loop, ort);
    if (nr < 0) return std::nullopt;
    Loop kopie = loop;
    // FZ8 a (S259): die Toene der Saiten an der Stelle im ganzen Loop — sie gehen ueber die Namen in den Abdruck
    const std::optional<Loop> imLoop = clipFassung(loop, ort, saiten);
    if (!imLoop) return std::nullopt;
    LoopClip clip = imLoop->kanaele.front().clips.front();
    const int startImLoop = clip.startTakt;
    // die Stelle im Loop klingt nicht: der Clip allein auf Takt 0 — ausser er bekommt ein
    // Steuersignal (Stufe 15l): dann klingt, wo er zu den genannten Kanaelen liegt
    const std::vector<int> quellen = steuerQuellen(loop, ort.kanal, clip);
    if (quellen.empty()) clip.startTakt = 0;
    clip.frozen.clear();  // die Marke klingt nicht (30f) — sonst aenderte das Einfrieren den Abdruck
    kopie.kanaele[static_cast<std::size_t>(ort.kanal)].clips = {clip};
    // SPT-4 (TP1-4 a): von der Tempo-Spur nur, was der Clip hoert — die Takte mit allen
    // Wiederholungen, verschoben auf seinen Anfang, mit dem Tempo dort als Vorgabe. Klingt ein
    // Echo nach (sein Abstand ist ein Notenwert, er gleitet mit dem Tempo), reicht der
    // Ausschnitt ueber den Nachklang. Ohne Spur bleibt alles wie bis Fassung 19.
    if (!loop.tempo.empty())
    {
        const double jeTakt = loop.schritteJeTakt();
        const double anfang = static_cast<double>(startImLoop) * jeTakt;
        const double ende = anfang + static_cast<double>(loop.clipTakte(clip)) * jeTakt;
        double bis = ende;
        if (echoKlingtNach(loop, ort.kanal, clip, quellen))
        {
            const Tempoachse achse = loop.zeitachse();
            bis = achse.schrittBeiMs(achse.msBei(ende) + static_cast<double>(kNachklangHoechstensMs));
        }
        // mit Steuersignal bleibt der Clip an seinem Takt — die Spur dann ab dem Anfang des Loops
        const double von = quellen.empty() ? anfang : 0.0;
        const TempoAusschnitt aus = tempoAusschnitt(loop.tempo, loop.bpm, loop.schritteJeSchlag, von, bis);
        kopie.bpm = aus.bpm;
        kopie.tempo = aus.punkte;
    }
    std::optional<Loop> fassung = clipFassung(kopie, ClipOrt{ort.kanal, clip.startTakt}, saiten);
    if (!fassung || fassung->muster.size() < 2 || fassung->kanaele.size() < 2) return std::nullopt;

    // was nicht klingt, faellt weg oder wird fest: der eigene Kanal mit dem Muster `clip`
    // und Kennung 1, die genannten Kanaele (15l) mit `clip~1` … und Kennung 2 …, dahinter der
    // Platz `~tail` ohne Kennung — Namen, Kennungen und Marken anderswo im Loop klingen nicht
    fassung->tags = {};
    fassung->limiter = true;
    const QString platzMuster = fassung->kanaele.back().clips.front().muster;
    std::map<QString, QString> musterNeu;
    for (std::size_t i = 0; i < fassung->muster.size(); ++i)
    {
        Muster& muster = fassung->muster[i];
        const QString neu = i == 0                         ? QString::fromLatin1(kClipName)
                            : muster.name == platzMuster ? QString::fromLatin1(kPlatzName)
                                                         : QStringLiteral("%1~%2").arg(QLatin1String(kClipName)).arg(i);
        musterNeu[muster.name] = neu;
        muster.name = neu;
        muster.kit.clear();
    }
    std::map<int, int> kennungNeu;
    for (std::size_t k = 0; k + 1 < fassung->kanaele.size(); ++k)
        kennungNeu[fassung->kanaele[k].kennung] = static_cast<int>(k) + 1;
    for (std::size_t k = 0; k < fassung->kanaele.size(); ++k)
    {
        Kanal& kanal = fassung->kanaele[k];
        kanal.name.clear();
        kanal.kennung = k + 1 < fassung->kanaele.size() ? static_cast<int>(k) + 1 : 0;
        for (LoopClip& c : kanal.clips)
        {
            c.muster = musterNeu[c.muster];
            c.frozen.clear();
            for (ClipBaustein& baustein : c.effekte.reihe)
                if (auto* sidechain = std::get_if<ClipSidechain>(&baustein))
                {
                    const auto treffer = kennungNeu.find(sidechain->kanal);
                    sidechain->kanal = treffer != kennungNeu.end() ? treffer->second : 0;
                }
        }
    }
    return fassung;
}

QByteArray clipAbdruck(const Loop& loop, ClipOrt ort, int rate, const InstrumentVon& saiten)
{
    const std::optional<Loop> fassung = abdruckFassung(loop, ort, saiten);
    if (!fassung || rate <= 0) return {};
    const QStringList namen = fassung->klangNamen(saiten);  // mit den Nennungen: zum Nachschlagen

    // jeder Verweis auf eine Datei wird ihr Inhalt (FZ2 a)
    Instrumente instrumente;
    Loop inhalt = *fassung;
    for (Muster& muster : inhalt.muster)
    {
        if (!muster.instrument.isEmpty()) muster.instrument = instrumente.inhalt(muster.instrument);
        // ein Wave-Muster (Stufe 15c): seine Datei als Inhalt; die Herkunft klingt nicht
        if (!muster.wave.datei.isEmpty()) muster.wave.datei = verweis(muster.wave.datei, klangDatei(muster.wave.datei));
        muster.wave.herkunft = Herkunft{};
        for (Spur& spur : muster.spuren)
        {
            if (!spur.instrument.isEmpty())
                spur.instrument = instrumente.inhalt(spur.instrument);
            else if (!spur.klang.isEmpty())
                spur.klang = verweis(spur.klang, klangDatei(spur.klang));
        }
    }

    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayView("lumiviz-freeze|"));
    hash.addData(QByteArray::number(kKlangfassung) + '|' + QByteArray::number(rate) + '|');
    hash.addData(QJsonDocument(alsJson(inhalt)).toJson(QJsonDocument::Compact));
    for (const QString& name : namen)
    {
        hash.addData(QByteArrayView("|"));
        if (istTon(name))
        {
            TonAngabe ton;
            if (!zerlegeTon(name, ton))
            {
                hash.addData(name.toUtf8());
                continue;
            }
            ton.instrument = instrumente.inhalt(ton.instrument);
            hash.addData(tonKlang(ton).toUtf8());
        }
        else if (MitschwingFenster fenster; zerlegeMitschwingKlang(name, fenster))
        {
            // 31e-2: ein Fenster des Mitschwingens — das Instrument und jeder seiner Toene als Inhalt, wie ein Ton
            fenster.instrument = instrumente.inhalt(fenster.instrument);
            for (MitschwingTon& t : fenster.toene)
                if (TonAngabe ton; zerlegeTon(t.ton, ton))
                {
                    ton.instrument = instrumente.inhalt(ton.instrument);
                    t.ton = tonKlang(ton);
                }
            hash.addData(mitschwingKlang(fenster).toUtf8());
        }
        else if (WaveKlang wave; zerlegeWaveKlang(name, wave))
        {
            wave.datei = verweis(wave.datei, klangDatei(wave.datei));  // Stufe 15c
            hash.addData(waveKlangName(wave).toUtf8());
        }
        else
            hash.addData(verweis(name, klangDatei(name)).toUtf8());
    }
    return hash.result().toHex();
}

// --- die Dateien (Stufe 30e) ----------------------------------------------------------

namespace
{

constexpr char kFrozenGrenze[] = "loop/frozenMB";

QString& frozenOrdnerImTest()
{
    static QString ordner;
    return ordner;
}

/// Heisst die Datei wie ein Abdruck (40 Hex-Zeichen, `.wav`)?
bool istFrozenName(const QString& name)
{
    static const QRegularExpression muster(QStringLiteral("^[0-9a-f]{40}\\.wav$"));
    return muster.match(name).hasMatch();
}

/// Die eingefrorenen Wellenformen im Ordner, die am laengsten nicht gespielte zuerst.
QFileInfoList frozenDateien()
{
    const QString ordner = frozenOrdner();
    if (ordner.isEmpty()) return {};
    QFileInfoList alle = QDir(ordner).entryInfoList({QStringLiteral("*.wav")}, QDir::Files, QDir::Time | QDir::Reversed);
    alle.erase(std::remove_if(alle.begin(), alle.end(), [](const QFileInfo& i) { return !istFrozenName(i.fileName()); }),
               alle.end());
    return alle;
}

}  // namespace

QString frozenOrdner()
{
    if (!frozenOrdnerImTest().isEmpty()) return frozenOrdnerImTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("frozen"));
}

void setzeFrozenOrdnerFuerTests(const QString& ordner)
{
    frozenOrdnerImTest() = ordner;
}

QString frozenDatei(const QByteArray& abdruck)
{
    const QString ordner = frozenOrdner();
    const QString name = QString::fromLatin1(abdruck) + QStringLiteral(".wav");
    if (ordner.isEmpty() || !istFrozenName(name)) return {};
    return QDir(ordner).filePath(name);
}

namespace
{

/// Abdruecke, deren Datei sich nicht lesen liess (30f) — bis sie neu abgelegt werden.
std::mutex& unlesbarSperre()
{
    static std::mutex sperre;
    return sperre;
}

std::set<QByteArray>& unlesbar()
{
    static std::set<QByteArray> abdruecke;
    return abdruecke;
}

std::atomic<std::uint64_t>& frozenZaehler()
{
    static std::atomic<std::uint64_t> zaehler{0};
    return zaehler;
}

/// Liegt die Wellenform zum Abdruck vor — und liess sie sich bisher lesen?
bool liegtVor(const QByteArray& abdruck)
{
    {
        const std::lock_guard<std::mutex> halt(unlesbarSperre());
        if (unlesbar().contains(abdruck)) return false;
    }
    const QString datei = frozenDatei(abdruck);
    return !datei.isEmpty() && QFileInfo(datei).isFile();
}

}  // namespace

bool legeFrozen(const QByteArray& abdruck, const std::vector<float>& stereo, int rate)
{
    const QString datei = frozenDatei(abdruck);
    if (datei.isEmpty() || !QDir().mkpath(QFileInfo(datei).absolutePath())) return false;
    if (!audio::schreibeWav(datei, stereo, rate, audio::WavTiefe::Gleitkomma32).geschrieben) return false;
    {
        const std::lock_guard<std::mutex> halt(unlesbarSperre());
        unlesbar().erase(abdruck);
    }
    halteFrozenGrenze();
    ++frozenZaehler();
    return true;
}

FrozenAblage legeFrozenDaten(const QByteArray& abdruck, const QByteArray& wav, int rate)
{
    const QString datei = frozenDatei(abdruck);
    if (datei.isEmpty() || rate <= 0 || !QDir().mkpath(QFileInfo(datei).absolutePath())) return FrozenAblage::Ungueltig;
    if (liegtVor(abdruck)) return FrozenAblage::SchonDa;
    // erst neben dem Ziel unter einem Namen, der nicht wie ein Abdruck heisst, lesen, dann umbenennen
    const QString teil = datei + QStringLiteral(".part");
    {
        QFile schreiben(teil);
        if (!schreiben.open(QIODevice::WriteOnly) || schreiben.write(wav) != wav.size()) return FrozenAblage::Ungueltig;
    }
    const std::optional<audio::WavInhalt> inhalt = audio::liesWav(teil);
    if (!inhalt || inhalt->rate != rate || inhalt->stereo.empty())
    {
        (void)QFile::remove(teil);
        return FrozenAblage::Ungueltig;
    }
    (void)QFile::remove(datei);  // eine, die sich nicht lesen liess
    if (!QFile::rename(teil, datei))
    {
        (void)QFile::remove(teil);
        return FrozenAblage::Ungueltig;
    }
    {
        const std::lock_guard<std::mutex> halt(unlesbarSperre());
        unlesbar().erase(abdruck);
    }
    halteFrozenGrenze();
    ++frozenZaehler();
    return FrozenAblage::Gelegt;
}

std::uint64_t frozenFassung()
{
    return frozenZaehler().load();
}

std::optional<std::vector<float>> holeFrozen(const QByteArray& abdruck, int rate)
{
    const QString datei = frozenDatei(abdruck);
    if (datei.isEmpty() || !QFileInfo(datei).isFile()) return std::nullopt;
    std::optional<audio::WavInhalt> inhalt = audio::liesWav(datei);
    if (!inhalt || inhalt->rate != rate) return std::nullopt;
    // gerade gespielt: die Aenderungszeit ist der letzte Gebrauch
    QFile zeit(datei);
    if (zeit.open(QIODevice::ReadWrite)) (void)zeit.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    return std::move(inhalt->stereo);
}

FrozenStand frozenStand()
{
    FrozenStand stand;
    for (const QFileInfo& info : frozenDateien())
    {
        ++stand.dateien;
        stand.bytes += info.size();
    }
    return stand;
}

int leereFrozen()
{
    int geloescht = 0;
    for (const QFileInfo& info : frozenDateien())
        if (QFile::remove(info.absoluteFilePath())) ++geloescht;
    ++frozenZaehler();
    return geloescht;
}

void halteFrozenGrenze()
{
    halteFrozenGrenze(static_cast<qint64>(gemerkteFrozenGrenzeMb()) << 20);
}

void halteFrozenGrenze(qint64 grenze)
{
    const QFileInfoList alle = frozenDateien();
    qint64 summe = 0;
    for (const QFileInfo& info : alle) summe += info.size();
    for (const QFileInfo& info : alle)
    {
        if (summe <= grenze) break;
        if (QFile::remove(info.absoluteFilePath()))
        {
            summe -= info.size();
            ++frozenZaehler();
        }
    }
}

int gemerkteFrozenGrenzeMb()
{
    const int mb = QSettings().value(QLatin1String(kFrozenGrenze), kFrozenVorgabeMb).toInt();
    return std::clamp(mb, kFrozenMinMb, kFrozenMaxMb);
}

void merkeFrozenGrenzeMb(int mb)
{
    mb = std::clamp(mb, kFrozenMinMb, kFrozenMaxMb);
    QSettings einstellungen;
    if (mb == kFrozenVorgabeMb)
        einstellungen.remove(QLatin1String(kFrozenGrenze));
    else
        einstellungen.setValue(QLatin1String(kFrozenGrenze), mb);
    halteFrozenGrenze();
}

// --- abspielen (Stufe 30f) -------------------------------------------------------------

Eingefroren eingefrorenVon(const Loop& loop, int rate, const InstrumentVon& saiten)
{
    Eingefroren eingefroren;
    for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        for (const LoopClip& clip : loop.kanaele[k].clips)
        {
            if (clip.frozen.isEmpty()) continue;
            const ClipOrt ort{static_cast<int>(k), clip.startTakt};
            // der jetzige Abdruck, nicht der gespeicherte (FV2 a)
            const QByteArray abdruck = clipAbdruck(loop, ort, rate, saiten);
            if (!liegtVor(abdruck)) continue;
            const QString datei = frozenDatei(abdruck);
            // gebraucht: die Aenderungszeit ist der letzte Gebrauch (auch wenn der Klang
            // dann aus dem Tonspeicher kommt)
            QFile zeit(datei);
            if (zeit.open(QIODevice::ReadWrite)) (void)zeit.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
            eingefroren[{ort.kanal, ort.startTakt}] = QString::fromLatin1(abdruck);
        }
    return eingefroren;
}

void vergissFrozen(const QByteArray& abdruck)
{
    {
        const std::lock_guard<std::mutex> halt(unlesbarSperre());
        unlesbar().insert(abdruck);
    }
    if (const QString datei = frozenDatei(abdruck); !datei.isEmpty()) (void)QFile::remove(datei);
    ++frozenZaehler();
}

// --- bedienen (Stufe 30g) --------------------------------------------------------------

namespace
{

LoopClip* clipAn(Loop& loop, ClipOrt ort)
{
    const int nr = findeClip(loop, ort);
    return nr < 0 ? nullptr : &loop.kanaele[static_cast<std::size_t>(ort.kanal)].clips[static_cast<std::size_t>(nr)];
}

}  // namespace

FrozenZustand frozenZustand(const Loop& loop, ClipOrt ort, int rate, const InstrumentVon& saiten)
{
    const int nr = findeClip(loop, ort);
    if (nr < 0) return FrozenZustand::Aus;
    const LoopClip& clip = loop.kanaele[static_cast<std::size_t>(ort.kanal)].clips[static_cast<std::size_t>(nr)];
    if (clip.frozen.isEmpty()) return FrozenZustand::Aus;
    const QByteArray jetzt = clipAbdruck(loop, ort, rate, saiten);
    if (liegtVor(jetzt)) return FrozenZustand::Frozen;
    return QString::fromLatin1(jetzt) == clip.frozen ? FrozenZustand::Fehlt : FrozenZustand::Veraendert;
}

std::vector<ClipOrt> setzeFrozenMarken(Loop& loop, const std::vector<ClipOrt>& orte, int rate, const InstrumentVon& saiten)
{
    std::vector<ClipOrt> zuRechnen;
    for (const ClipOrt& ort : orte)
    {
        LoopClip* clip = clipAn(loop, ort);
        if (clip == nullptr) continue;
        // der Abdruck sieht die Marke nicht: es ist gleich, ob sie vorher schon stand
        const QByteArray jetzt = clipAbdruck(loop, ort, rate, saiten);
        if (jetzt.isEmpty()) continue;
        clip->frozen = QString::fromLatin1(jetzt);
        if (!liegtVor(jetzt)) zuRechnen.push_back(ort);
    }
    return zuRechnen;
}

std::vector<ClipOrt> frischeFrozenMarken(Loop& loop, int rate, const InstrumentVon& saiten)
{
    std::vector<ClipOrt> markiert;
    for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        for (const LoopClip& clip : loop.kanaele[k].clips)
            if (!clip.frozen.isEmpty()) markiert.push_back(ClipOrt{static_cast<int>(k), clip.startTakt});
    return setzeFrozenMarken(loop, markiert, rate, saiten);
}

void loeseFrozenMarken(Loop& loop, const std::vector<ClipOrt>& orte)
{
    for (const ClipOrt& ort : orte)
        if (LoopClip* clip = clipAn(loop, ort)) clip->frozen.clear();
}

std::vector<ClipOrt> fehlendeFrozen(const Loop& loop, int rate, const InstrumentVon& saiten)
{
    std::vector<ClipOrt> fehlend;
    for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        for (const LoopClip& clip : loop.kanaele[k].clips)
        {
            const ClipOrt ort{static_cast<int>(k), clip.startTakt};
            if (!clip.frozen.isEmpty() && frozenZustand(loop, ort, rate, saiten) == FrozenZustand::Fehlt)
                fehlend.push_back(ort);
        }
    return fehlend;
}

// --- messen (Stufe 30h) ----------------------------------------------------------------

std::optional<double> clipRechenzeitMs(const Loop& loop, ClipOrt ort, int rate, const InstrumentVon& saiten)
{
    const std::optional<Loop> fassung = clipFassung(loop, ort, saiten);
    if (!fassung || rate <= 0) return std::nullopt;
    // die Klaenge, wie der Clip sie live braucht — die Schluessel findet der Tonauftrag, ohne zu laden
    Tonauftrag nachsehen(fassung->klangNamen(saiten), rate, {});
    return nachsehen.rechenzeitImSpeicherMs();
}

std::optional<ClipRechenzeit> clipRechenzeit(const Loop& loop, ClipOrt ort, int rate, const InstrumentVon& saiten)
{
    const std::optional<Loop> fassung = clipFassung(loop, ort, saiten);
    if (!fassung || rate <= 0) return std::nullopt;
    Tonauftrag nachsehen(fassung->klangNamen(saiten), rate, {});
    const Tonauftrag::Rechenzeit r = nachsehen.rechenzeitBisher();
    if (r.gemessen == 0) return r.offen == 0 ? std::optional<ClipRechenzeit>(ClipRechenzeit{}) : std::nullopt;
    return ClipRechenzeit{r.gemessenMs + r.offen * r.gemessenMs / r.gemessen, r.offen > 0};
}

namespace
{
constexpr char kFreezeHinweis[] = "loop/freezeHintS";
constexpr char kFreezeHinweisWarten[] = "loop/freezeHintWaiting";
}  // namespace

double gemerkterFreezeHinweisS()
{
    const double s = QSettings().value(QLatin1String(kFreezeHinweis), kFreezeHinweisVorgabeS).toDouble();
    return std::clamp(s, kFreezeHinweisMinS, kFreezeHinweisMaxS);
}

void merkeFreezeHinweisS(double sekunden)
{
    sekunden = std::clamp(sekunden, kFreezeHinweisMinS, kFreezeHinweisMaxS);
    QSettings einstellungen;
    if (std::abs(sekunden - kFreezeHinweisVorgabeS) < 1e-9)
        einstellungen.remove(QLatin1String(kFreezeHinweis));
    else
        einstellungen.setValue(QLatin1String(kFreezeHinweis), sekunden);
}

FreezeHinweisArt gemerkteFreezeHinweisArt()
{
    return QSettings().value(QLatin1String(kFreezeHinweisWarten), false).toBool() ? FreezeHinweisArt::Warten
                                                                                  : FreezeHinweisArt::Arbeit;
}

void merkeFreezeHinweisArt(FreezeHinweisArt art)
{
    QSettings einstellungen;
    if (art == FreezeHinweisArt::Arbeit)
        einstellungen.remove(QLatin1String(kFreezeHinweisWarten));
    else
        einstellungen.setValue(QLatin1String(kFreezeHinweisWarten), true);
}

bool frozenFehlt(const QStringList& namen, const Klaenge& klaenge)
{
    for (qsizetype i = 0; i < namen.size(); ++i)
        if (!abdruckVonKlang(namen[i]).isEmpty() &&
            (static_cast<std::size_t>(i) >= klaenge.size() || klaenge[static_cast<std::size_t>(i)] == nullptr))
            return true;
    return false;
}

}  // namespace lumi::loop
