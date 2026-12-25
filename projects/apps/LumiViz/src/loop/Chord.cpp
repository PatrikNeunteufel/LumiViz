/**
 * @file Chord.cpp
 * @brief Loop: chords — chord diagram or voicing, the `.lvchord` file (stage 26a, S137)
 */

#include "loop/Chord.hpp"

#include "core/Bundled.hpp"
#include "loop/Instrument.hpp"  // isOwnName, kOwnPrefix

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
        return title != 0 ? title < 0 : a.name < b.name;  // same title (hand positions): by ref
    });
}

/// The chords of a folder (without subfolders), named `prefix` + file name.
std::vector<Chord> readFolder(const QString& folder, const QString& prefix)
{
    std::vector<Chord> all;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    QDirIterator run(folder, {QStringLiteral("*") + QLatin1String(kChordFileExtension)}, QDir::Files);
    while (run.hasNext())
    {
        const QString filePath = run.next();
        const QString name = QFileInfo(filePath).completeBaseName();
        if (!isOwnName(name)) continue;  // a name nobody can refer to
        Chord chord;
        if (!loadChord(filePath, chord)) continue;
        chord.name = prefix + name;
        all.push_back(std::move(chord));
    }
    arrangeByTitle(all);
    return all;
}

const QString kCollectionFormat = QStringLiteral("lumiviz-chord-collection");

/// The header of a collection: format, version, description, tuning — the chords stay.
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

/// The chords under `chords` into the collection whose header has already been read.
void readCollectionChords(const QJsonArray& field, ChordCollection& collection)
{
    const QString prefix = collection.name + QLatin1Char('/');
    QSet<QString> named;
    for (const Chord& a : collection.chords) named.insert(a.name);
    for (const QJsonValue& value : field)
    {
        const QJsonObject o = value.toObject();
        const QString name = o.value(QStringLiteral("name")).toString();
        if (!isOwnName(name)) continue;  // a name nobody can refer to
        Chord chord;
        if (!fromJson(o, chord)) continue;
        // the tuning of the collection applies to every chord diagram; without a tuning only voicings
        if (chord.emptyStrings != collection.emptyStrings) continue;
        chord.name = prefix + name;
        if (chord.title.isEmpty()) chord.title = name;
        if (named.contains(chord.name)) continue;  // duplicate: the first one counts
        named.insert(chord.name);
        collection.chords.push_back(std::move(chord));
    }
}

/// The bundled collections: on first use every file is read and its header remembered (six files),
/// the chords of a collection only once it is needed.
class BundledCollections
{
public:
    static BundledCollections& store()
    {
        static BundledCollections store;
        return store;
    }

    /// The chords of the collections for which `select(header)` holds, by title.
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

    /// A chord by its ref `<collection>/<name>`; reads only this collection.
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
        ChordCollection collection;  ///< header; the chords after `readChords`
        QJsonArray raw;           ///< `chords` until the chords have been read
        bool loaded = false;
    };

    void readHeaders()
    {
        // only if the folder was there — otherwise try again next time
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
        chord.frets.resize(chord.emptyStrings.size(), -1);  // a fret is missing: the string does not play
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
    // the lowest tone is the reference: everything shifts relative to it
    if (!a.empty() && a.front() != 0)
        for (int i = static_cast<int>(a.size()) - 1; i >= 0; --i) a[static_cast<std::size_t>(i)] -= a.front();
    if (a.size() > static_cast<std::size_t>(kVoicingTonesMax)) a.resize(static_cast<std::size_t>(kVoicingTonesMax));
}

QJsonObject asJson(const Chord& chord)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kChordVersion;
    o[QStringLiteral("title")] = chord.title;
    o[QStringLiteral("root")] = rootNoteNames().at(((chord.rootNote % 12) + 12) % 12);
    o[QStringLiteral("type")] = chord.kind;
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
        if (tooNew != nullptr) *tooNew = true;  // a version from tomorrow: rather nothing than something wrong
        return false;
    }
    Chord fresh;
    fresh.name = chord.name;
    fresh.title = root.value(QStringLiteral("title")).toString().trimmed();
    const std::optional<int> rootNote = rootNoteFromName(root.value(QStringLiteral("root")).toString());
    if (!rootNote) return false;  // no chord without a root note
    fresh.rootNote = *rootNote;
    fresh.kind = root.value(QStringLiteral("type")).toString().trimmed();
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
    // a chord diagram without a played string, a voicing without a tone: nothing to place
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
    const QJsonDocument doc(asJson(chord));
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

// --- Store -------------------------------------------------------------------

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
    // a collection carries one tuning: it fits entirely or not at all (like `fitsWith`)
    std::vector<Chord> fitting = BundledCollections::store().chords([&strings](const ChordCollection& header) {
        return header.emptyStrings.empty() ? !strings.isStringInstrument() : header.emptyStrings == strings.openNote;
    });
    // since 34k-8f: only what lies within the limit of the instrument (`fitsWith`)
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

// --- Editing a chord diagram -----------------------------------------------------

namespace
{

/// After a change: clamp to the limits, and a barre without a string on its fret is dropped.
void sanitizeAfterChange(Chord& chord)
{
    sanitizeChord(chord);
    std::erase_if(chord.barre, [&](int fret) {
        return std::count(chord.frets.begin(), chord.frets.end(), fret) < 2;  // a barre covers at least two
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
        if (here < fret) here = fret;  // open, not played or lower: under the barre
        if (here == fret) chord.finger[static_cast<std::size_t>(s)] = finger;
    }
    if (std::find(chord.barre.begin(), chord.barre.end(), fret) == chord.barre.end()) chord.barre.push_back(fret);
    sanitizeAfterChange(chord);
}

// --- What fits an instrument, and the notes -----------------------------------

bool fitsWith(const Chord& chord, const StringSet& strings)
{
    if (!chord.isChordDiagram()) return !strings.isStringInstrument();
    if (chord.emptyStrings != strings.openNote) return false;
    // since 34k-8f: every fretted fret within the limit of the instrument above the capo (without a limit 24 as before)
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
        if (fret < 0) continue;  // not played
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
        if (fret < 0) continue;  // not played
        // the grip moves, an open string is fretted along with it (barre of the hand)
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

// --- Types and names ---------------------------------------------------------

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
        ChordKind kind;
        kind.name = o.value(QStringLiteral("name")).toString();
        kind.degrees = fromArray(o.value(QStringLiteral("steps")), -1);
        // valid: one name, once; ascending from 0, within the extent of a voicing
        if (kind.name.isEmpty() || kind.degrees.empty() || kind.degrees.front() != 0 ||
            !std::is_sorted(kind.degrees.begin(), kind.degrees.end()) ||
            std::adjacent_find(kind.degrees.begin(), kind.degrees.end()) != kind.degrees.end() ||
            kind.degrees.back() > kVoicingExtentMax)
            return false;
        if (std::any_of(loaded.begin(), loaded.end(), [&](const ChordKind& a) { return a.name == kind.name; })) return false;
        loaded.push_back(std::move(kind));
    }
    if (loaded.empty()) return false;
    kinds = std::move(loaded);
    return true;
}

const std::vector<ChordKind>& chordKinds()
{
    // read once and remembered — but only if the file was there (S-T13 a)
    static std::vector<ChordKind> kinds;
    if (kinds.empty())
        if (const QString folder = bundledChordFolder(); !folder.isEmpty())
            (void)loadChordKinds(QDir(folder).filePath(QLatin1String(kChordKindsFile)), kinds);
    return kinds;
}

namespace
{

/// The pitch classes of a type (0 … 11), as a bit field.
int classesOfKind(const ChordKind& kind)
{
    int pitchClasses = 0;
    for (const int velocityLevel : kind.degrees) pitchClasses |= 1 << (velocityLevel % 12);
    return pitchClasses;
}

/// A bit field rotated by `rootNote`: the classes above this tone.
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
    // Priority: complete with the root note in the bass, then major or minor over a different bass
    // (C-E-A is Am/C, not C6 without its fifth), then without the fifth; at each step the order of the types
    for (const ChordKind& kind : kinds)
        if (rotated(pitchClasses, bass) == classesOfKind(kind)) return ChordName{bass, kind.name, -1};
    // Slash: the bass may belong to the chord (C/E) or not (A/G#)
    std::vector<const ChordKind*> majorMinor;
    for (const ChordKind& kind : kinds)
        if (kind.name == QLatin1String("major") || kind.name == QLatin1String("minor")) majorMinor.push_back(&kind);
    for (int rootNote = 0; rootNote < 12; ++rootNote)
    {
        if (rootNote == bass || !(pitchClasses & (1 << rootNote))) continue;
        for (const ChordKind* kind : majorMinor)
            if (rotated(pitchClasses, rootNote) == (classesOfKind(*kind) | (1 << ((bass - rootNote + 12) % 12))))
                return ChordName{rootNote, kind->name, bass};
    }
    for (const ChordKind& kind : kinds)
    {
        const int expected = classesOfKind(kind);
        if (kind.degrees.size() >= 4 && (expected & kFifth) && rotated(pitchClasses, bass) == (expected & ~kFifth))
            return ChordName{bass, kind.name, -1};
    }
    return std::nullopt;
}

std::optional<int> lowestPitchClass(const Chord& voicing)
{
    if (voicing.isChordDiagram()) return std::nullopt;
    for (const ChordKind& kind : chordKinds())
    {
        if (kind.name != voicing.kind) continue;
        int expected = 0;
        for (const int s : kind.degrees) expected |= 1 << (s % 12);
        for (int bottom = 0; bottom < 12; ++bottom)
        {
            int actual = 0;  // the classes above the root note, if `bottom` lies above it at the bottom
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
    if (const auto present = std::find(tones.begin(), tones.end(), pitch); present != tones.end())
        tones.erase(present);
    else
        tones.push_back(pitch);
    std::sort(tones.begin(), tones.end());
    // no wider than a voicing reaches, no more tones: then it stays as it was
    if (!tones.empty() && (tones.back() - tones.front() > kVoicingExtentMax || static_cast<int>(tones.size()) > kVoicingTonesMax))
        return;
    voicing.intervals.clear();
    if (!tones.empty()) lowest = tones.front();
    for (const int t : tones) voicing.intervals.push_back(t - lowest);
}

QString chordKindText(const ChordName& name)
{
    if (name.bass < 0) return name.kind;
    const QString bass = rootNoteNames().at(name.bass);
    return (name.kind == QLatin1String("minor") ? QStringLiteral("m/") : QStringLiteral("/")) + bass;
}

QString chordSymbol(const ChordName& name)
{
    QString symbol = rootNoteNames().at(((name.rootNote % 12) + 12) % 12);
    if (name.kind == QLatin1String("minor"))
        symbol += QLatin1Char('m');
    else if (name.kind != QLatin1String("major"))
        symbol += name.kind;
    if (name.bass >= 0) symbol += QLatin1Char('/') + rootNoteNames().at(name.bass);
    return symbol;
}

std::optional<std::vector<int>> foreignPitchClasses(const Chord& chord)
{
    if (!chord.isChordDiagram()) return std::nullopt;
    // the type without the bass: `m/E` is minor, `/E` major — the bass is part of it
    const QString front = chord.kind.section(QLatin1Char('/'), 0, 0);
    const QString kind = chord.kind.contains(QLatin1Char('/'))
                            ? (front == QLatin1String("m") ? QStringLiteral("minor") : front.isEmpty() ? QStringLiteral("major") : front)
                            : chord.kind;
    const auto known = std::find_if(chordKinds().begin(), chordKinds().end(),
                                      [&kind](const ChordKind& a) { return a.name == kind; });
    if (known == chordKinds().end()) return std::nullopt;
    int allowed = 0;
    for (const int velocityLevel : known->degrees) allowed |= 1 << ((chord.rootNote + velocityLevel) % 12);
    if (chord.kind.contains(QLatin1Char('/')))
        if (const std::optional<int> bass = rootNoteFromName(chord.kind.section(QLatin1Char('/'), 1))) allowed |= 1 << *bass;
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
        // the presets name their placement; otherwise from the lowest tone and the extent
        static const std::pair<const char*, const char*> kNames[] = {
            {"Root position", "root"},      {"First inversion", "1st inv."}, {"Second inversion", "2nd inv."},
            {"Third inversion", "3rd inv."}, {"Open position", "open"},     {"Drop 2", "drop 2"},
        };
        for (const auto& [set, brief] : kNames)
            if (chord.description == QLatin1String(set)) return QLatin1String(brief);
        if (chord.intervals.empty()) return {};
        const int bottom = lowestPitchClass(chord).value_or(chord.rootNote);
        if (bottom == chord.rootNote) return chord.intervals.back() > 12 ? QStringLiteral("open") : QStringLiteral("root");
        // which degree of the type is at the bottom: 1st, 2nd, 3rd
        std::vector<int> steps;
        for (const ChordKind& kind : chordKinds())
            if (kind.name == chord.kind)
                for (const int s : kind.degrees) steps.push_back(s % 12);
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

Pattern chordForListening(const Chord& placement, const StringSet& strings, const Strum& strum, ChordPlayingStyle kind,
                         int stepsPerBeat, int lowest)
{
    Pattern notes;
    notes.kind = PatternKind::Instrument;
    if (!placement.isChordDiagram())
    {
        // a voicing: all tones at once, two beats — without strings there is no stroke
        if (const auto tones = tonesOfVoicing(placement, lowest))
            for (const ChordTone& tone : *tones) notes.notes.push_back(Note{0, 2 * std::max(1, stepsPerBeat), tone.pitch, 1.0});
        return notes;
    }
    notes.strum = strum;
    const std::optional<std::vector<ChordTone>> tones = tonesOfChordDiagram(placement, strings);
    if (!tones || tones->empty()) return notes;
    const int beat = std::max(1, stepsPerBeat);
    const int half = std::max(1, beat / 2);
    // a stroke: all tones at `step`, `length` steps long, in this direction
    const auto strike = [&](int step, int length, StrokeKind direction) {
        for (const ChordTone& tone : *tones) notes.notes.push_back(Note{step, length, tone.pitch, 1.0, tone.stringIndex});
        notes.strokes.push_back(Stroke{step, direction});
    };
    switch (kind)
    {
    case ChordPlayingStyle::Down: strike(0, 2 * beat, StrokeKind::Down); break;
    case ChordPlayingStyle::Up: strike(0, 2 * beat, StrokeKind::Up); break;
    case ChordPlayingStyle::Together: strike(0, 2 * beat, StrokeKind::Together); break;
    case ChordPlayingStyle::DownUp:
        strike(0, half, StrokeKind::Down);
        strike(half, 2 * beat, StrokeKind::Up);
        break;
    }
    return notes;
}

}  // namespace lumi::loop
