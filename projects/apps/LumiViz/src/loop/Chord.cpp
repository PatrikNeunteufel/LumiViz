/**
 * @file Akkord.cpp
 * @brief Loop: Akkorde — Griffbild oder Voicing, die Datei `.lvchord` (Stufe 26a, S137)
 */

#include "loop/Chord.hpp"

#include "core/Bundled.hpp"
#include "loop/Instrument.hpp"  // istEigenerName, kEigenVorsatz

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <mutex>
#include <optional>

namespace lumi::loop
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-chord");

QString& ownFolderInTest()
{
    static QString folder;
    return folder;
}

QJsonArray toArray(const std::vector<int>& values)
{
    QJsonArray field;
    for (const int value : values) field.append(value);
    return field;
}

std::vector<int> fromArray(const QJsonValue& value, int fallback)
{
    std::vector<int> values;
    for (const QJsonValue& piece : value.toArray()) values.push_back(piece.toInt(fallback));
    return values;
}

void arrangeByTitle(std::vector<Chord>& all)
{
    std::stable_sort(all.begin(), all.end(), [](const Chord& a, const Chord& b) {
        const int title = a.title.compare(b.title, Qt::CaseInsensitive);
        return title != 0 ? title < 0 : a.name < b.name;  // gleiche Titel (Lagen): nach Nennung
    });
}

/// Die Akkorde eines Ordners (ohne Unterordner), genannt `vorsatz` + Dateiname.
std::vector<Chord> readFolder(const QString& folder, const QString& prefix)
{
    std::vector<Chord> all;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    QDirIterator run(folder, {QStringLiteral("*") + QLatin1String(kChordFileExtension)}, QDir::Files);
    while (run.hasNext())
    {
        const QString filePath = run.next();
        const QString name = QFileInfo(filePath).completeBaseName();
        if (!isOwnName(name)) continue;  // ein Name, den niemand nennen kann
        Chord chord;
        if (!loadChord(filePath, chord)) continue;
        chord.name = prefix + name;
        all.push_back(std::move(chord));
    }
    arrangeByTitle(all);
    return all;
}

const QString kCollectionFormat = QStringLiteral("lumiviz-chord-collection");

/// Der Kopf einer Sammlung: Format, Fassung, Beschreibung, Stimmung — die Akkorde bleiben.
bool readCollectionHeader(const QJsonObject& root, ChordCollection& collection, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != kCollectionFormat) return false;
    if (root.value(QStringLiteral("version")).toInt(1) > kChordCollectionVersion)
    {
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    collection.description = root.value(QStringLiteral("description")).toString().trimmed();
    collection.emptyStrings = fromArray(root.value(QStringLiteral("open")), 0);
    collection.chords.clear();
    return true;
}

/// Die Akkorde unter `chords` in die Sammlung, deren Kopf schon gelesen ist.
void readCollectionChords(const QJsonArray& field, ChordCollection& collection)
{
    const QString prefix = collection.name + QLatin1Char('/');
    QSet<QString> named;
    for (const Chord& a : collection.chords) named.insert(a.name);
    for (const QJsonValue& value : field)
    {
        const QJsonObject o = value.toObject();
        const QString name = o.value(QStringLiteral("name")).toString();
        if (!isOwnName(name)) continue;  // ein Name, den niemand nennen kann
        Chord chord;
        if (!fromJson(o, chord)) continue;
        // die Stimmung der Sammlung gilt fuer jedes Griffbild; ohne Stimmung nur Voicings
        if (chord.emptyStrings != collection.emptyStrings) continue;
        chord.name = prefix + name;
        if (chord.title.isEmpty()) chord.title = name;
        if (named.contains(chord.name)) continue;  // doppelt: der erste gilt
        named.insert(chord.name);
        collection.chords.push_back(std::move(chord));
    }
}

/// Die mitgelieferten Sammlungen: beim ersten Bedarf jede Datei gelesen und ihr Kopf
/// gemerkt (sechs Dateien), die Akkorde einer Sammlung erst, wenn sie gebraucht wird.
class BundledCollections
{
public:
    static BundledCollections& store()
    {
        static BundledCollections store;
        return store;
    }

    /// Die Akkorde der Sammlungen, fuer die `waehle(kopf)` gilt, nach Titel.
    template <typename Choice>
    std::vector<Chord> chords(Choice select)
    {
        const std::lock_guard lock(m_lock);
        readHeaders();
        std::vector<Chord> all;
        for (Entry& e : m_entries)
        {
            if (!select(e.collection)) continue;
            readChords(e);
            all.insert(all.end(), e.collection.chords.begin(), e.collection.chords.end());
        }
        arrangeByTitle(all);
        return all;
    }

    /// Einen Akkord bei seiner Nennung `<sammlung>/<name>`; liest nur diese Sammlung.
    std::optional<Chord> find(const QString& ref)
    {
        const QString collection = ref.section(QLatin1Char('/'), 0, 0);
        const std::lock_guard lock(m_lock);
        readHeaders();
        for (Entry& e : m_entries)
        {
            if (e.collection.name != collection) continue;
            readChords(e);
            for (const Chord& a : e.collection.chords)
                if (a.name == ref) return a;
        }
        return std::nullopt;
    }

private:
    struct Entry
    {
        ChordCollection collection;  ///< Kopf; die Akkorde nach `liesAkkorde`
        QJsonArray raw;           ///< `chords`, bis die Akkorde gelesen sind
        bool loaded = false;
    };

    void readHeaders()
    {
        // nur, wenn der Ordner da war — sonst beim naechsten Mal noch einmal
        if (!m_entries.empty()) return;
        const QString folder = bundledChordFolder();
        if (folder.isEmpty()) return;
        const QDir basis(folder);
        for (const QString& file :
             basis.entryList({QStringLiteral("*") + QLatin1String(kChordCollectionExtension)}, QDir::Files, QDir::Name))
        {
            QFile f(basis.filePath(file));
            if (!f.open(QIODevice::ReadOnly)) continue;
            QJsonParseError errorText;
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &errorText);
            if (errorText.error != QJsonParseError::NoError || !doc.isObject()) continue;
            Entry e;
            e.collection.name = QFileInfo(file).completeBaseName();
            if (!isOwnName(e.collection.name) || !readCollectionHeader(doc.object(), e.collection, nullptr)) continue;
            e.raw = doc.object().value(QStringLiteral("chords")).toArray();
            m_entries.push_back(std::move(e));
        }
    }

    static void readChords(Entry& e)
    {
        if (e.loaded) return;
        readCollectionChords(e.raw, e.collection);
        e.raw = QJsonArray();
        e.loaded = true;
    }

    std::mutex m_lock;
    std::vector<Entry> m_entries;
};

}  // namespace

const QStringList& rootNoteNames()
{
    static const QStringList kNames = {QStringLiteral("C"),  QStringLiteral("C#"), QStringLiteral("D"),  QStringLiteral("Eb"),
                                       QStringLiteral("E"),  QStringLiteral("F"),  QStringLiteral("F#"), QStringLiteral("G"),
                                       QStringLiteral("Ab"), QStringLiteral("A"),  QStringLiteral("Bb"), QStringLiteral("B")};
    return kNames;
}

std::optional<int> rootNoteFromName(const QString& name)
{
    const QString text = name.trimmed();
    if (text.isEmpty()) return std::nullopt;
    static const QString kSteps = QStringLiteral("CDEFGAB");
    static constexpr int kSemitones[] = {0, 2, 4, 5, 7, 9, 11};
    const qsizetype velocityLevel = kSteps.indexOf(text.front().toUpper());
    if (velocityLevel < 0) return std::nullopt;
    int tone = kSemitones[velocityLevel];
    const QString rest = text.mid(1);
    if (rest == QLatin1String("#"))
        ++tone;
    else if (rest == QLatin1String("b"))
        --tone;
    else if (!rest.isEmpty())
        return std::nullopt;
    return (tone + 12) % 12;
}

void sanitizeChord(Chord& chord)
{
    chord.rootNote = ((chord.rootNote % 12) + 12) % 12;
    if (chord.isChordDiagram())
    {
        if (chord.emptyStrings.size() > static_cast<std::size_t>(kStringsMax)) chord.emptyStrings.resize(static_cast<std::size_t>(kStringsMax));
        for (int& tone : chord.emptyStrings) tone = std::clamp(tone, 0, 127);
        chord.frets.resize(chord.emptyStrings.size(), -1);  // fehlt ein Bund: die Saite spielt nicht
        chord.finger.resize(chord.emptyStrings.size(), 0);
        for (int& fret : chord.frets) fret = std::clamp(fret, -1, kFretsMax);
        for (int& finger : chord.finger) finger = std::clamp(finger, 0, 4);
        std::erase_if(chord.barre, [](int fret) { return fret < 1 || fret > kFretsMax; });
        std::sort(chord.barre.begin(), chord.barre.end());
        chord.barre.erase(std::unique(chord.barre.begin(), chord.barre.end()), chord.barre.end());
        chord.intervals.clear();
        return;
    }
    chord.frets.clear();
    chord.finger.clear();
    chord.barre.clear();
    std::vector<int>& a = chord.intervals;
    std::erase_if(a, [](int velocityLevel) { return velocityLevel < 0 || velocityLevel > kVoicingExtentMax; });
    std::sort(a.begin(), a.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    // der tiefste Ton ist der Bezug: alles rueckt auf ihn
    if (!a.empty() && a.front() != 0)
        for (int i = static_cast<int>(a.size()) - 1; i >= 0; --i) a[static_cast<std::size_t>(i)] -= a.front();
    if (a.size() > static_cast<std::size_t>(kVoicingTonesMax)) a.resize(static_cast<std::size_t>(kVoicingTonesMax));
}

QJsonObject alsJson(const Chord& chord)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kChordVersion;
    o[QStringLiteral("title")] = chord.title;
    o[QStringLiteral("root")] = rootNoteNames().at(((chord.rootNote % 12) + 12) % 12);
    o[QStringLiteral("type")] = chord.art;
    if (!chord.origin.isEmpty()) o[QStringLiteral("origin")] = chord.origin;
    o[QStringLiteral("description")] = chord.description;
    if (chord.isChordDiagram())
    {
        QJsonObject strings;
        strings[QStringLiteral("open")] = toArray(chord.emptyStrings);
        strings[QStringLiteral("frets")] = toArray(chord.frets);
        strings[QStringLiteral("fingers")] = toArray(chord.finger);
        strings[QStringLiteral("barres")] = toArray(chord.barre);
        o[QStringLiteral("strings")] = strings;
    }
    else
        o[QStringLiteral("voicing")] = toArray(chord.intervals);
    return o;
}

bool fromJson(const QJsonObject& root, Chord& chord, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    if (root.value(QStringLiteral("version")).toInt(1) > kChordVersion)
    {
        if (tooNew != nullptr) *tooNew = true;  // eine Fassung von morgen: lieber nichts als etwas Falsches
        return false;
    }
    Chord fresh;
    fresh.name = chord.name;
    fresh.title = root.value(QStringLiteral("title")).toString().trimmed();
    const std::optional<int> rootNote = rootNoteFromName(root.value(QStringLiteral("root")).toString());
    if (!rootNote) return false;  // ohne Grundton kein Akkord
    fresh.rootNote = *rootNote;
    fresh.art = root.value(QStringLiteral("type")).toString().trimmed();
    fresh.origin = root.value(QStringLiteral("origin")).toString().trimmed();
    fresh.description = root.value(QStringLiteral("description")).toString().trimmed();
    if (root.contains(QStringLiteral("strings")))
    {
        const QJsonObject strings = root.value(QStringLiteral("strings")).toObject();
        fresh.emptyStrings = fromArray(strings.value(QStringLiteral("open")), 0);
        fresh.frets = fromArray(strings.value(QStringLiteral("frets")), -1);
        fresh.finger = fromArray(strings.value(QStringLiteral("fingers")), 0);
        fresh.barre = fromArray(strings.value(QStringLiteral("barres")), 0);
        if (fresh.emptyStrings.empty()) return false;
    }
    else
        fresh.intervals = fromArray(root.value(QStringLiteral("voicing")), -1);
    sanitizeChord(fresh);
    // ein Griffbild ohne gespielte Saite, ein Voicing ohne Ton: nichts zu setzen
    if (fresh.isChordDiagram() ? std::none_of(fresh.frets.begin(), fresh.frets.end(), [](int b) { return b >= 0; })
                           : fresh.intervals.empty())
        return false;
    chord = std::move(fresh);
    return true;
}

bool loadChord(const QString& filePath, Chord& chord, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    Chord fresh;
    if (!fromJson(doc.object(), fresh, tooNew)) return false;
    fresh.name = filePath;
    if (fresh.title.isEmpty()) fresh.title = QFileInfo(filePath).completeBaseName();
    chord = std::move(fresh);
    return true;
}

bool saveChord(const QString& filePath, const Chord& chord)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(chord));
    return file.write(doc.toJson(QJsonDocument::Indented)) >= 0 && file.commit();
}

bool loadChordCollection(const QString& filePath, ChordCollection& collection, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    ChordCollection fresh;
    fresh.name = QFileInfo(filePath).completeBaseName();
    if (!readCollectionHeader(doc.object(), fresh, tooNew)) return false;
    readCollectionChords(doc.object().value(QStringLiteral("chords")).toArray(), fresh);
    collection = std::move(fresh);
    return true;
}

// --- Ablage ------------------------------------------------------------------

QString bundledChordFolder()
{
    const QString loop = lumi::core::bundled::folder(QStringLiteral("loop"));
    if (loop.isEmpty()) return {};
    const QString folder = loop + QStringLiteral("/chords");
    return QFileInfo(folder).isDir() ? folder : QString();
}

std::vector<Chord> bundledChords()
{
    return BundledCollections::store().chords([](const ChordCollection&) { return true; });
}

std::vector<Chord> bundledChords(const StringSet& strings)
{
    // eine Sammlung traegt eine Stimmung: sie passt ganz oder gar nicht (wie `passtZu`)
    std::vector<Chord> fitting = BundledCollections::store().chords([&strings](const ChordCollection& header) {
        return header.emptyStrings.empty() ? !strings.isStringInstrument() : header.emptyStrings == strings.openNote;
    });
    // seit 34k-8f: nur, was in der Grenze des Instruments liegt (`passtZu`)
    if (strings.frets > 0) std::erase_if(fitting, [&strings](const Chord& a) { return !fitsWith(a, strings); });
    return fitting;
}

QString ownChordFolder()
{
    if (!ownFolderInTest().isEmpty()) return ownFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("chords"));
}

void setOwnChordFolderForTests(const QString& folder)
{
    ownFolderInTest() = folder;
}

QString ownChordFile(const QString& name)
{
    const QString folder = ownChordFolder();
    if (folder.isEmpty() || !isOwnName(name)) return {};
    return QDir(folder).filePath(name + QLatin1String(kChordFileExtension));
}

std::vector<Chord> ownChords()
{
    return readFolder(ownChordFolder(), QLatin1String(kOwnPrefix));
}

bool getChord(const QString& ref, Chord& chord)
{
    if (ref.startsWith(QLatin1String(kOwnPrefix)))
    {
        const QString file = ownChordFile(ref.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        Chord own;
        if (file.isEmpty() || !loadChord(file, own)) return false;
        own.name = ref;
        chord = std::move(own);
        return true;
    }
    if (ref.endsWith(QLatin1String(kChordFileExtension), Qt::CaseInsensitive) || QFileInfo(ref).isAbsolute())
        return loadChord(ref, chord);
    std::optional<Chord> bundled = BundledCollections::store().find(ref);
    if (!bundled) return false;
    chord = std::move(*bundled);
    return true;
}

QString freeChordName(const QString& title)
{
    QString basis = ownName(title);
    if (basis.isEmpty()) basis = QStringLiteral("chord");
    QString name = basis;
    for (int n = 2; QFileInfo::exists(ownChordFile(name)); ++n) name = QStringLiteral("%1_%2").arg(basis).arg(n);
    return name;
}

bool deleteOwnChord(const QString& ref)
{
    if (!ref.startsWith(QLatin1String(kOwnPrefix))) return false;
    const QString file = ownChordFile(ref.mid(static_cast<int>(qstrlen(kOwnPrefix))));
    return !file.isEmpty() && QFile::remove(file);
}

// --- ein Griffbild bearbeiten ----------------------------------------------------

namespace
{

/// Nach einer Aenderung: in die Grenzen, und ein Barre ohne Saite auf seinem Bund faellt weg.
void sanitizeAfterChange(Chord& chord)
{
    sanitizeChord(chord);
    std::erase_if(chord.barre, [&](int fret) {
        return std::count(chord.frets.begin(), chord.frets.end(), fret) < 2;  // ein Barre greift mindestens zwei
    });
}

bool isStringValid(const Chord& chord, int stringIndex)
{
    return chord.isChordDiagram() && stringIndex >= 0 && stringIndex < static_cast<int>(chord.frets.size());
}

}  // namespace

void togglePoint(Chord& chord, int stringIndex, int fret)
{
    if (!isStringValid(chord, stringIndex) || fret < 1 || fret > kFretsMax) return;
    int& here = chord.frets[static_cast<std::size_t>(stringIndex)];
    here = here == fret ? -1 : fret;
    chord.finger[static_cast<std::size_t>(stringIndex)] = 0;
    sanitizeAfterChange(chord);
}

void toggleOpenString(Chord& chord, int stringIndex)
{
    if (!isStringValid(chord, stringIndex)) return;
    int& here = chord.frets[static_cast<std::size_t>(stringIndex)];
    here = here == 0 ? -1 : 0;
    chord.finger[static_cast<std::size_t>(stringIndex)] = 0;
    sanitizeAfterChange(chord);
}

void setFinger(Chord& chord, int stringIndex, int finger)
{
    if (!isStringValid(chord, stringIndex) || chord.frets[static_cast<std::size_t>(stringIndex)] < 1) return;
    chord.finger[static_cast<std::size_t>(stringIndex)] = std::clamp(finger, 0, 4);
}

void setBarre(Chord& chord, int from, int to, int fret)
{
    if (from > to) std::swap(from, to);
    if (!isStringValid(chord, from) || !isStringValid(chord, to) || from == to || fret < 1 || fret > kFretsMax) return;
    const int firstFinger = chord.finger[static_cast<std::size_t>(from)];
    const int finger = firstFinger > 0 && chord.frets[static_cast<std::size_t>(from)] == fret ? firstFinger : 1;
    for (int s = from; s <= to; ++s)
    {
        int& here = chord.frets[static_cast<std::size_t>(s)];
        if (here < fret) here = fret;  // leer, nicht gespielt oder tiefer: unter den Barre
        if (here == fret) chord.finger[static_cast<std::size_t>(s)] = finger;
    }
    if (std::find(chord.barre.begin(), chord.barre.end(), fret) == chord.barre.end()) chord.barre.push_back(fret);
    sanitizeAfterChange(chord);
}

// --- Was zu einem Instrument passt, und die Noten -----------------------------

bool fitsWith(const Chord& chord, const StringSet& strings)
{
    if (!chord.isChordDiagram()) return !strings.isStringInstrument();
    if (chord.emptyStrings != strings.openNote) return false;
    // seit 34k-8f: jeder gegriffene Bund in der Grenze des Instruments ueber dem Capo (ohne Grenze 24 wie bisher)
    const int limit = highestFret(strings);
    return std::all_of(chord.frets.begin(), chord.frets.end(), [limit](int fret) { return fret <= limit; });
}

std::vector<Chord> fittingChords(const std::vector<Chord>& all, const StringSet& strings)
{
    std::vector<Chord> fitting;
    for (const Chord& chord : all)
        if (fitsWith(chord, strings)) fitting.push_back(chord);
    return fitting;
}

std::optional<std::vector<ChordTone>> tonesOfChordDiagram(const Chord& chord, const StringSet& strings, int shift)
{
    if (!fitsWith(chord, strings) || chord.frets.size() != chord.emptyStrings.size()) return std::nullopt;
    const std::optional<Chord> placement = shiftedChordDiagram(chord, shift);
    if (!placement) return std::nullopt;
    std::vector<ChordTone> tones;
    for (std::size_t s = 0; s < placement->frets.size(); ++s)
    {
        const int fret = placement->frets[s];
        if (fret < 0) continue;  // nicht gespielt
        tones.push_back({strings.openNote[s] + strings.capo + fret, static_cast<int>(s)});
    }
    for (const ChordTone& tone : tones)
        if (tone.pitch < kPitchMin || tone.pitch > kPitchMax) return std::nullopt;
    return tones;
}

std::optional<std::vector<ChordTone>> tonesOfVoicing(const Chord& chord, int lowest)
{
    if (chord.isChordDiagram() || chord.intervals.empty()) return std::nullopt;
    std::vector<ChordTone> tones;
    for (const int distance : chord.intervals)
    {
        const int pitch = lowest + distance;
        if (pitch < kPitchMin || pitch > kPitchMax) return std::nullopt;
        tones.push_back({pitch, -1});
    }
    return tones;
}

std::vector<Note> chordNotes(const Chord& chord, const StringSet& strings, int step, int length, int reference)
{
    const std::optional<std::vector<ChordTone>> tones =
        chord.isChordDiagram() ? tonesOfChordDiagram(chord, strings, reference) : tonesOfVoicing(chord, reference);
    std::vector<Note> notes;
    if (!tones) return notes;
    for (const ChordTone& tone : *tones)
    {
        Note note{std::max(0, step), std::max(1, length), tone.pitch};
        note.stringIndex = tone.stringIndex;
        notes.push_back(note);
    }
    return notes;
}

std::optional<Chord> shiftedChordDiagram(const Chord& chord, int shift)
{
    if (!chord.isChordDiagram()) return std::nullopt;
    Chord placement = chord;
    for (int& fret : placement.frets)
    {
        if (fret < 0) continue;  // nicht gespielt
        // der Griff wandert, eine leere Saite wird mitgegriffen (Barre der Hand)
        fret += shift;
        if (fret < 0 || fret > kFretsMax) return std::nullopt;
    }
    for (int& fret : placement.barre)
    {
        fret += shift;
        if (fret < 1 || fret > kFretsMax) return std::nullopt;
    }
    return placement;
}

// --- Arten und Namen ---------------------------------------------------------

bool loadChordKinds(const QString& filePath, std::vector<ChordKind>& kinds)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QLatin1String(kChordKindsFormat) ||
        root.value(QStringLiteral("version")).toInt() != 1)
        return false;
    std::vector<ChordKind> loaded;
    for (const QJsonValue& value : root.value(QStringLiteral("types")).toArray())
    {
        const QJsonObject o = value.toObject();
        ChordKind art;
        art.name = o.value(QStringLiteral("name")).toString();
        art.degrees = fromArray(o.value(QStringLiteral("steps")), -1);
        // gueltig: ein Name, einmal; aufsteigend ab 0, in der Weite eines Voicings
        if (art.name.isEmpty() || art.degrees.empty() || art.degrees.front() != 0 ||
            !std::is_sorted(art.degrees.begin(), art.degrees.end()) ||
            std::adjacent_find(art.degrees.begin(), art.degrees.end()) != art.degrees.end() ||
            art.degrees.back() > kVoicingExtentMax)
            return false;
        if (std::any_of(loaded.begin(), loaded.end(), [&](const ChordKind& a) { return a.name == art.name; })) return false;
        loaded.push_back(std::move(art));
    }
    if (loaded.empty()) return false;
    kinds = std::move(loaded);
    return true;
}

const std::vector<ChordKind>& chordKinds()
{
    // einmal gelesen und gemerkt — aber nur, wenn die Datei da war (S-T13 a)
    static std::vector<ChordKind> kinds;
    if (kinds.empty())
        if (const QString folder = bundledChordFolder(); !folder.isEmpty())
            (void)loadChordKinds(QDir(folder).filePath(QLatin1String(kChordKindsFile)), kinds);
    return kinds;
}

namespace
{

/// Die Tonklassen einer Art (0 … 11), als Bitfeld.
int classesOfKind(const ChordKind& art)
{
    int pitchClasses = 0;
    for (const int velocityLevel : art.degrees) pitchClasses |= 1 << (velocityLevel % 12);
    return pitchClasses;
}

/// Ein Bitfeld um `grundton` gedreht: die Klassen ueber diesem Ton.
int rotated(int pitchClasses, int rootNote)
{
    int fresh = 0;
    for (int k = 0; k < 12; ++k)
        if (pitchClasses & (1 << k)) fresh |= 1 << ((k - rootNote + 12) % 12);
    return fresh;
}

int classCount(int pitchClasses)
{
    int number = 0;
    for (int k = 0; k < 12; ++k) number += (pitchClasses >> k) & 1;
    return number;
}

}  // namespace

std::optional<ChordName> detectChord(const std::vector<int>& pitches)
{
    if (pitches.empty()) return std::nullopt;
    int pitchClasses = 0;
    for (const int h : pitches) pitchClasses |= 1 << (((h % 12) + 12) % 12);
    if (classCount(pitchClasses) < 3) return std::nullopt;
    const int bass = ((*std::min_element(pitches.begin(), pitches.end()) % 12) + 12) % 12;
    constexpr int kFifth = 1 << 7;
    const std::vector<ChordKind>& kinds = chordKinds();
    // Vorrang: vollstaendig mit dem Grundton im Bass, dann Dur oder Moll ueber einem
    // anderen Bass (C-E-A ist Am/C, nicht C6 ohne Quinte), dann ohne Quinte; je Stufe
    // die Reihenfolge der Arten
    for (const ChordKind& art : kinds)
        if (rotated(pitchClasses, bass) == classesOfKind(art)) return ChordName{bass, art.name, -1};
    // Slash: der Bass darf zum Akkord gehoeren (C/E) oder nicht (A/G#)
    std::vector<const ChordKind*> durMoll;
    for (const ChordKind& art : kinds)
        if (art.name == QLatin1String("major") || art.name == QLatin1String("minor")) durMoll.push_back(&art);
    for (int rootNote = 0; rootNote < 12; ++rootNote)
    {
        if (rootNote == bass || !(pitchClasses & (1 << rootNote))) continue;
        for (const ChordKind* art : durMoll)
            if (rotated(pitchClasses, rootNote) == (classesOfKind(*art) | (1 << ((bass - rootNote + 12) % 12))))
                return ChordName{rootNote, art->name, bass};
    }
    for (const ChordKind& art : kinds)
    {
        const int expected = classesOfKind(art);
        if (art.degrees.size() >= 4 && (expected & kFifth) && rotated(pitchClasses, bass) == (expected & ~kFifth))
            return ChordName{bass, art.name, -1};
    }
    return std::nullopt;
}

std::optional<int> lowestPitchClass(const Chord& voicing)
{
    if (voicing.isChordDiagram()) return std::nullopt;
    for (const ChordKind& art : chordKinds())
    {
        if (art.name != voicing.art) continue;
        int expected = 0;
        for (const int s : art.degrees) expected |= 1 << (s % 12);
        for (int bottom = 0; bottom < 12; ++bottom)
        {
            int actual = 0;  // die Klassen ueber dem Grundton, liegt `unten` ueber ihm unten
            for (const int a : voicing.intervals) actual |= 1 << ((bottom + a) % 12);
            if (actual == expected) return (voicing.rootNote + bottom) % 12;
        }
    }
    return voicing.rootNote;
}

int defaultLowest(const Chord& voicing, int octaveStart)
{
    return octaveStart + lowestPitchClass(voicing).value_or(voicing.rootNote);
}

QString gallerySymbol(const Chord& chord)
{
    if (chord.isChordDiagram()) return chord.title;
    const int bottom = lowestPitchClass(chord).value_or(chord.rootNote);
    if (bottom == chord.rootNote || chord.title.contains(QLatin1Char('/'))) return chord.title;
    return chord.title + QLatin1Char('/') + rootNoteNames().at(bottom);
}

void toggleVoicingTone(Chord& voicing, int& lowest, int pitch)
{
    if (voicing.isChordDiagram() || pitch < kPitchMin || pitch > kPitchMax) return;
    std::vector<int> tones;
    for (const int a : voicing.intervals) tones.push_back(lowest + a);
    if (const auto da = std::find(tones.begin(), tones.end(), pitch); da != tones.end())
        tones.erase(da);
    else
        tones.push_back(pitch);
    std::sort(tones.begin(), tones.end());
    // nicht weiter als ein Voicing reicht, nicht mehr Toene: dann bleibt es, wie es war
    if (!tones.empty() && (tones.back() - tones.front() > kVoicingExtentMax || static_cast<int>(tones.size()) > kVoicingTonesMax))
        return;
    voicing.intervals.clear();
    if (!tones.empty()) lowest = tones.front();
    for (const int t : tones) voicing.intervals.push_back(t - lowest);
}

QString chordKindText(const ChordName& name)
{
    if (name.bass < 0) return name.art;
    const QString bass = rootNoteNames().at(name.bass);
    return (name.art == QLatin1String("minor") ? QStringLiteral("m/") : QStringLiteral("/")) + bass;
}

QString chordSymbol(const ChordName& name)
{
    QString symbol = rootNoteNames().at(((name.rootNote % 12) + 12) % 12);
    if (name.art == QLatin1String("minor"))
        symbol += QLatin1Char('m');
    else if (name.art != QLatin1String("major"))
        symbol += name.art;
    if (name.bass >= 0) symbol += QLatin1Char('/') + rootNoteNames().at(name.bass);
    return symbol;
}

std::optional<std::vector<int>> foreignPitchClasses(const Chord& chord)
{
    if (!chord.isChordDiagram()) return std::nullopt;
    // die Art ohne den Bass: `m/E` ist Moll, `/E` Dur — der Bass gehoert dazu
    const QString front = chord.art.section(QLatin1Char('/'), 0, 0);
    const QString art = chord.art.contains(QLatin1Char('/'))
                            ? (front == QLatin1String("m") ? QStringLiteral("minor") : front.isEmpty() ? QStringLiteral("major") : front)
                            : chord.art;
    const auto known = std::find_if(chordKinds().begin(), chordKinds().end(),
                                      [&art](const ChordKind& a) { return a.name == art; });
    if (known == chordKinds().end()) return std::nullopt;
    int allowed = 0;
    for (const int velocityLevel : known->degrees) allowed |= 1 << ((chord.rootNote + velocityLevel) % 12);
    if (chord.art.contains(QLatin1Char('/')))
        if (const std::optional<int> bass = rootNoteFromName(chord.art.section(QLatin1Char('/'), 1))) allowed |= 1 << *bass;
    StringSet strings;
    strings.openNote = chord.emptyStrings;
    std::vector<int> foreign;
    if (const auto tones = tonesOfChordDiagram(chord, strings))
        for (const ChordTone& tone : *tones)
        {
            const int pitchClass = tone.pitch % 12;
            if (!(allowed & (1 << pitchClass)) && std::find(foreign.begin(), foreign.end(), pitchClass) == foreign.end()) foreign.push_back(pitchClass);
        }
    std::sort(foreign.begin(), foreign.end());
    return foreign;
}

QString placementText(const Chord& chord)
{
    if (!chord.isChordDiagram())
    {
        // die Vorlagen nennen ihre Lage; sonst aus dem tiefsten Ton und der Weite
        static const std::pair<const char*, const char*> kNames[] = {
            {"Root position", "root"},      {"First inversion", "1st inv."}, {"Second inversion", "2nd inv."},
            {"Third inversion", "3rd inv."}, {"Open position", "open"},     {"Drop 2", "drop 2"},
        };
        for (const auto& [set, brief] : kNames)
            if (chord.description == QLatin1String(set)) return QLatin1String(brief);
        if (chord.intervals.empty()) return {};
        const int bottom = lowestPitchClass(chord).value_or(chord.rootNote);
        if (bottom == chord.rootNote) return chord.intervals.back() > 12 ? QStringLiteral("open") : QStringLiteral("root");
        // die wievielte Stufe der Art unten liegt: 1st, 2nd, 3rd
        std::vector<int> steps;
        for (const ChordKind& art : chordKinds())
            if (art.name == chord.art)
                for (const int s : art.degrees) steps.push_back(s % 12);
        const auto slot = std::find(steps.begin(), steps.end(), (bottom - chord.rootNote + 12) % 12);
        static const char* const kInversion[] = {"root", "1st inv.", "2nd inv.", "3rd inv."};
        const auto number = slot - steps.begin();
        return slot != steps.end() && number < 4 ? QString::fromLatin1(kInversion[number]) : QStringLiteral("inv.");
    }
    int low = kFretsMax + 1;
    for (const int fret : chord.frets)
    {
        if (fret == 0) return QStringLiteral("open");
        if (fret > 0) low = std::min(low, fret);
    }
    return low > kFretsMax ? QString() : QStringLiteral("fr %1").arg(low);
}

Pattern chordForListening(const Chord& placement, const StringSet& strings, const Strum& strum, ChordPlayingStyle art,
                         int stepsPerBeat, int lowest)
{
    Pattern notes;
    notes.art = PatternKind::Instrument;
    if (!placement.isChordDiagram())
    {
        // ein Voicing: alle Toene zugleich, zwei Schlaege — ohne Saiten gibt es keinen Anschlag
        if (const auto tones = tonesOfVoicing(placement, lowest))
            for (const ChordTone& tone : *tones) notes.notes.push_back(Note{0, 2 * std::max(1, stepsPerBeat), tone.pitch, 1.0});
        return notes;
    }
    notes.strum = strum;
    const std::optional<std::vector<ChordTone>> tones = tonesOfChordDiagram(placement, strings);
    if (!tones || tones->empty()) return notes;
    const int beat = std::max(1, stepsPerBeat);
    const int half = std::max(1, beat / 2);
    // ein Anschlag: alle Toene an `schritt`, `laenge` Schritte lang, in dieser Richtung
    const auto strike = [&](int step, int length, StrokeKind direction) {
        for (const ChordTone& tone : *tones) notes.notes.push_back(Note{step, length, tone.pitch, 1.0, tone.stringIndex});
        notes.strokes.push_back(Stroke{step, direction});
    };
    switch (art)
    {
    case ChordPlayingStyle::Ab: strike(0, 2 * beat, StrokeKind::Ab); break;
    case ChordPlayingStyle::Up: strike(0, 2 * beat, StrokeKind::Up); break;
    case ChordPlayingStyle::Together: strike(0, 2 * beat, StrokeKind::Together); break;
    case ChordPlayingStyle::DownUp:
        strike(0, half, StrokeKind::Ab);
        strike(half, 2 * beat, StrokeKind::Up);
        break;
    }
    return notes;
}

}  // namespace lumi::loop
