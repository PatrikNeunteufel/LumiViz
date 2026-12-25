/**
 * @file DrumKit.cpp
 * @brief Loop: kits as a unit of their own (stage 21a, S123)
 */

#include "loop/DrumKit.hpp"

#include "core/Bundled.hpp"
#include "loop/Editing.hpp"  // patternIn
#include "loop/Instrument.hpp"  // isOwnName, kOwnPrefix
#include "core/Language.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QDirIterator>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-kit");

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

/// The words of a name, lower case: "drum_hat_open" → drum, hat, open; "Hi-Hat" → hi, hat.
QStringList words(const QString& text)
{
    static const QRegularExpression separator(QStringLiteral("[^a-z0-9]+"));
    return text.toLower().split(separator, Qt::SkipEmptyParts);
}

bool hasAny(const QStringList& w, std::initializer_list<const char*> list)
{
    return std::any_of(list.begin(), list.end(), [&w](const char* word) { return w.contains(QLatin1String(word)); });
}

/// The kind from the words of a name; empty = none.
QString kindFrom(const QStringList& w)
{
    const bool isHiHat = hasAny(w, {"hat", "hh", "hihat", "chh", "ohh", "openhat"});
    if ((isHiHat && w.contains(QStringLiteral("open"))) || hasAny(w, {"ohh", "openhat"})) return QStringLiteral("open hat");
    if (isHiHat) return QStringLiteral("hat");
    if (hasAny(w, {"kick", "bd", "bassdrum", "boom"})) return QStringLiteral("kick");
    if (hasAny(w, {"snare", "sn"})) return QStringLiteral("snare");
    if (hasAny(w, {"clap", "snap", "claps"})) return QStringLiteral("clap");
    if (hasAny(w, {"rim", "rimshot", "stick", "sidestick"})) return QStringLiteral("rim");
    if (hasAny(w, {"ride"})) return QStringLiteral("ride");
    if (hasAny(w, {"crash", "china", "splash", "cymbal"})) return QStringLiteral("crash");
    if (hasAny(w, {"tom", "toms"})) return QStringLiteral("tom");
    if (hasAny(w, {"shaker", "shake", "tambourine", "conga", "bongo", "djembe", "darbuka", "cowbell", "clave",
                     "perc", "percussion", "agogo", "guiro", "timbales", "tabla"}))
        return QStringLiteral("perc");
    if (hasAny(w, {"hey", "fx", "voice", "vox", "gliss", "laser"})) return QStringLiteral("fx");
    return {};
}

/// The name behind a ref: without prefix, without folder and extension.
QString core(const QString& soundRef)
{
    if (soundRef.isEmpty()) return {};
    const int colon = static_cast<int>(soundRef.indexOf(QLatin1Char(':')));
    if (colon > 1 && !soundRef.contains(QLatin1Char('/')) && !soundRef.contains(QLatin1Char('\\')))
        return soundRef.mid(colon + 1);  // kit:, lib:, user:
    return QFileInfo(soundRef).completeBaseName();
}

/// Low before high: low and floor first, high last (for the numbers of the toms).
int placement(const Track& lane)
{
    QStringList w = words(lane.name);
    w << words(core(lane.instrument)) << words(core(lane.sound));
    if (hasAny(w, {"low", "floor", "tief"})) return 0;
    if (hasAny(w, {"high", "hi", "hoch"})) return 2;
    return 1;
}

QString forFileEntry(const QString& sound, const QString& basis)
{
    return isBundledSound(sound) || isOwnSound(sound) || sound.isEmpty() ? sound : pathForFile(sound, basis);
}

QString fromFileEntry(const QString& sound, const QString& basis)
{
    return isBundledSound(sound) || isOwnSound(sound) || sound.isEmpty() ? sound : pathFromFile(sound, basis);
}

QString& ownFolderInTest()
{
    static QString folder;
    return folder;
}

std::vector<DrumKit> readFolder(const QString& folder, const QString& prefix)
{
    std::vector<DrumKit> all;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.lvkit")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        const QString name = QFileInfo(file).completeBaseName();
        if (!isOwnName(name)) continue;  // a name no pattern can refer to
        DrumKit kit;
        if (!loadKit(QDir(folder).filePath(file), kit)) continue;
        kit.name = prefix + name;
        all.push_back(std::move(kit));
    }
    std::stable_sort(all.begin(), all.end(),
                     [](const DrumKit& a, const DrumKit& b) { return a.title.compare(b.title, Qt::CaseInsensitive) < 0; });
    return all;
}

}  // namespace

// --- Roles -------------------------------------------------------------------

const QStringList& roleKinds()
{
    static const QStringList kKinds = {QStringLiteral("kick"),     QStringLiteral("snare"), QStringLiteral("clap"),
                                       QStringLiteral("rim"),      QStringLiteral("hat"),   QStringLiteral("open hat"),
                                       QStringLiteral("ride"),     QStringLiteral("crash"), QStringLiteral("tom"),
                                       QStringLiteral("perc"),     QStringLiteral("fx")};
    return kKinds;
}

std::optional<Role> readRole(const QString& text)
{
    QStringList parts = text.trimmed().toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return std::nullopt;
    Role role;
    bool isNumber = false;
    const int number = parts.last().toInt(&isNumber);
    if (isNumber)
    {
        if (number < 1 || number > 99 || parts.size() < 2) return std::nullopt;
        role.number = number;
        parts.removeLast();
    }
    role.kind = parts.join(QLatin1Char(' '));
    if (!roleKinds().contains(role.kind)) return std::nullopt;
    return role;
}

QString roleText(const Role& role)
{
    const bool alwaysWithNumber = role.kind == QLatin1String("tom") || role.kind == QLatin1String("perc");
    return alwaysWithNumber || role.number > 1 ? QStringLiteral("%1 %2").arg(role.kind).arg(role.number) : role.kind;
}

QString guessRoleKind(const Track& lane)
{
    for (const QString& source : {core(lane.instrument), core(lane.sound), lane.name})
        if (const QString kind = kindFrom(words(source)); !kind.isEmpty()) return kind;
    return {};
}

void guessRoles(Pattern& pattern)
{
    std::map<QString, std::set<int>> taken;
    std::map<QString, std::vector<std::size_t>> without;  // per kind the tracks without a valid role
    for (std::size_t i = 0; i < pattern.lanes.size(); ++i)
    {
        const Track& lane = pattern.lanes[i];
        if (const std::optional<Role> role = readRole(lane.role))
            taken[role->kind].insert(role->number);
        else if (const QString kind = guessRoleKind(lane); !kind.isEmpty())
            without[kind].push_back(i);
    }
    for (auto& [kind, lanes] : without)
    {
        if (kind == QLatin1String("tom"))
            std::stable_sort(lanes.begin(), lanes.end(),
                             [&pattern](std::size_t a, std::size_t b) { return placement(pattern.lanes[a]) < placement(pattern.lanes[b]); });
        std::set<int>& occupied = taken[kind];
        for (const std::size_t i : lanes)
        {
            int number = 1;
            while (occupied.count(number) != 0) ++number;
            occupied.insert(number);
            pattern.lanes[i].role = roleText({kind, number});
        }
    }
}

// --- The kit -----------------------------------------------------------------

const KitSound* DrumKit::findFor(const Role& role) const
{
    const KitSound* highest = nullptr;
    int highestNumber = 0;
    for (const KitSound& sound : sounds)
    {
        const std::optional<Role> own = readRole(sound.role);
        if (!own || own->kind != role.kind) continue;
        if (own->number == role.number) return &sound;
        if (own->number > highestNumber)
        {
            highestNumber = own->number;
            highest = &sound;
        }
    }
    return highest;
}

QJsonObject asJson(const DrumKit& kit, const QString& baseFolder)
{
    QJsonObject o;
    o[QStringLiteral("format")] = kFormat;
    o[QStringLiteral("version")] = kKitFormatVersion;
    o[QStringLiteral("title")] = kit.title;
    o[QStringLiteral("description")] = kit.description;
    QJsonArray roles;
    for (const KitSound& sound : kit.sounds)
    {
        QJsonObject r;
        r[QStringLiteral("role")] = sound.role;
        r[QStringLiteral("sound")] = forFileEntry(sound.sound, baseFolder);
        if (!sound.instrument.isEmpty())
        {
            r[QStringLiteral("instrument")] =
                isInstrumentFile(sound.instrument) ? pathForFile(sound.instrument, baseFolder) : sound.instrument;
            r[QStringLiteral("note")] = sound.height;
            r[QStringLiteral("length")] = sound.durationMs;
            r[QStringLiteral("coreTracks")] = coreLanesToJson(sound.coreTracks);  // since version 2, always written
        }
        r[QStringLiteral("volume")] = sound.loudness;
        r[QStringLiteral("pan")] = sound.pan;
        roles.append(r);
    }
    o[QStringLiteral("roles")] = roles;
    return o;
}

bool fromJson(const QJsonObject& root, DrumKit& kit, const QString& baseFolder, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    if (root.value(QStringLiteral("version")).toInt(1) > kKitFormatVersion)
    {
        if (tooNew != nullptr) *tooNew = true;  // a version from tomorrow: rather nothing than something wrong
        return false;
    }
    DrumKit fresh;
    fresh.name = kit.name;
    fresh.title = root.value(QStringLiteral("title")).toString().trimmed();
    fresh.description = root.value(QStringLiteral("description")).toString().trimmed();
    QStringList seen;
    for (const QJsonValue& value : root.value(QStringLiteral("roles")).toArray())
    {
        const QJsonObject r = value.toObject();
        const std::optional<Role> role = readRole(r.value(QStringLiteral("role")).toString());
        if (!role) continue;  // a role this program does not know
        KitSound sound;
        sound.role = roleText(*role);
        if (seen.contains(sound.role)) continue;  // duplicate: the first one counts
        seen << sound.role;
        sound.sound = fromFileEntry(r.value(QStringLiteral("sound")).toString(), baseFolder);
        sound.instrument = r.value(QStringLiteral("instrument")).toString();
        if (isInstrumentFile(sound.instrument)) sound.instrument = pathFromFile(sound.instrument, baseFolder);
        sound.height = std::clamp(r.value(QStringLiteral("note")).toInt(sound.height), 0, 127);
        sound.durationMs = std::clamp(r.value(QStringLiteral("length")).toInt(sound.durationMs), kTrackDurationMinMs, kTrackDurationMaxMs);
        if (!sound.instrument.isEmpty()) sound.coreTracks = coreLanesFromJson(r.value(QStringLiteral("coreTracks")).toObject());
        sound.loudness = inLimits(r.value(QStringLiteral("volume")).toDouble(1.0), 0.0, 1.0, 1.0);
        sound.pan = inLimits(r.value(QStringLiteral("pan")).toDouble(0.0), -1.0, 1.0, 0.0);
        fresh.sounds.push_back(std::move(sound));
    }
    kit = std::move(fresh);
    return true;
}

bool loadKit(const QString& filePath, DrumKit& kit, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    DrumKit fresh;
    if (!fromJson(doc.object(), fresh, QFileInfo(filePath).absolutePath(), tooNew)) return false;
    fresh.name = filePath;
    if (fresh.title.isEmpty()) fresh.title = QFileInfo(filePath).completeBaseName();
    kit = std::move(fresh);
    return true;
}

bool saveKit(const QString& filePath, const DrumKit& kit)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(asJson(kit, QFileInfo(filePath).absolutePath()));
    return file.write(doc.toJson(QJsonDocument::Indented)) >= 0 && file.commit();
}

// --- Store -------------------------------------------------------------------

QString bundledKitFolder()
{
    const QString loop = lumi::core::bundled::folder(QStringLiteral("loop"));
    if (loop.isEmpty()) return {};
    const QString folder = loop + QStringLiteral("/kits");
    return QFileInfo(folder).isDir() ? folder : QString();
}

const std::vector<DrumKit>& bundledKits()
{
    // read once and remembered — but only if the folder was there
    static std::vector<DrumKit> all;
    if (all.empty()) all = readFolder(bundledKitFolder(), QString());
    return all;
}

QString ownKitFolder()
{
    if (!ownFolderInTest().isEmpty()) return ownFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("kits"));
}

void setOwnKitFolderForTests(const QString& folder)
{
    ownFolderInTest() = folder;
}

QString ownKitFile(const QString& name)
{
    const QString folder = ownKitFolder();
    if (folder.isEmpty() || !isOwnName(name)) return {};
    return QDir(folder).filePath(name + QLatin1String(kKitFileExtension));
}

std::vector<DrumKit> ownKits()
{
    return readFolder(ownKitFolder(), QLatin1String(kOwnPrefix));
}

namespace
{
bool isBundledKit(const DrumKit& kit)
{
    const std::vector<DrumKit>& all = bundledKits();
    return std::any_of(all.begin(), all.end(), [&kit](const DrumKit& k) { return k.name == kit.name; });
}
}  // namespace

QString shownTitle(const DrumKit& kit) { return isBundledKit(kit) ? trTable(kit.title) : kit.title; }

QString shownDescription(const DrumKit& kit) { return isBundledKit(kit) ? trTable(kit.description) : kit.description; }

bool fetchKit(const QString& soundRef, DrumKit& kit)
{
    if (soundRef.startsWith(QLatin1String(kOwnPrefix)))
    {
        const QString file = ownKitFile(soundRef.mid(static_cast<int>(qstrlen(kOwnPrefix))));
        DrumKit own;
        if (file.isEmpty() || !loadKit(file, own)) return false;
        own.name = soundRef;
        kit = std::move(own);
        return true;
    }
    if (soundRef.endsWith(QLatin1String(kKitFileExtension), Qt::CaseInsensitive) || QFileInfo(soundRef).isAbsolute())
        return loadKit(soundRef, kit);
    const std::vector<DrumKit>& all = bundledKits();
    const auto it = std::find_if(all.begin(), all.end(), [&soundRef](const DrumKit& k) { return k.name == soundRef; });
    if (it == all.end()) return false;
    kit = *it;
    return true;
}

// --- Kit change --------------------------------------------------------------

KitChange applyKit(Pattern& pattern, const DrumKit& kit)
{
    KitChange changes;
    guessRoles(pattern);
    QStringList occupied;
    for (Track& lane : pattern.lanes)
    {
        const std::optional<Role> role = readRole(lane.role);
        if (!role) continue;  // cannot be guessed: the track stays as it is
        occupied << roleText(*role);
        const KitSound* sound = kit.findFor(*role);
        if (sound == nullptr)
        {
            changes.withoutCounterpart << lane.role;
            continue;
        }
        if (!sound->sound.isEmpty()) lane.sound = sound->sound;  // next to an instrument the old one stays if the kit
                                                                 // names none
        lane.instrument = sound->instrument;
        lane.coreTracks = sound->coreTracks;  // Stage 34h-5: the articulation moves along (empty without an instrument)
        if (!sound->instrument.isEmpty())
        {
            lane.height = sound->height;
            lane.durationMs = sound->durationMs;
        }
        lane.loudness = sound->loudness;
        lane.pan = sound->pan;
        ++changes.hit;
    }
    for (const KitSound& sound : kit.sounds)
        if (!occupied.contains(sound.role)) changes.missing << sound.role;
    pattern.kit = kit.name;
    return changes;
}

Track trackFromKitSound(const KitSound& sound)
{
    Track lane;
    lane.name = sound.role.isEmpty() ? sound.role : sound.role.left(1).toUpper() + sound.role.mid(1);
    lane.role = sound.role;
    lane.sound = sound.sound;
    lane.instrument = sound.instrument;
    lane.coreTracks = sound.coreTracks;
    if (!sound.instrument.isEmpty())
    {
        lane.height = sound.height;
        lane.durationMs = sound.durationMs;
    }
    lane.loudness = sound.loudness;
    lane.pan = sound.pan;
    return lane;
}

QString freeTrackName(const Pattern& pattern, const QString& role)
{
    const QString basis = role.isEmpty() ? role : role.left(1).toUpper() + role.mid(1);
    const auto taken = [&pattern](const QString& name) {
        return std::any_of(pattern.lanes.begin(), pattern.lanes.end(), [&name](const Track& s) { return s.name == name; });
    };
    QString name = basis;
    for (int n = 2; taken(name); ++n) name = basis + QStringLiteral(" (%1)").arg(n);
    return name;
}

KitChange applyKit(Loop& loop, const QString& pattern, const DrumKit& kit, const KitOptions& options)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr) return {};
    KitChange changes = applyKit(*target, kit);
    target->rows.resize(target->lanes.size());  // one row per track, also in an untidy file
    // the index of a role in the kit; what the kit does not know is at the back
    const auto slotInKit = [&kit](const QString& role) {
        for (std::size_t i = 0; i < kit.sounds.size(); ++i)
            if (kit.sounds[i].role == role) return static_cast<int>(i);
        return static_cast<int>(kit.sounds.size());
    };
    if (options.removeEmpty)
        for (int s = static_cast<int>(target->lanes.size()) - 1; s >= 0; --s)
        {
            const Track& lane = target->lanes[static_cast<std::size_t>(s)];
            const std::optional<Role> role = readRole(lane.role);
            if (!role || kit.findFor(*role) != nullptr) continue;  // without a role or in the kit: stays
            const std::vector<double>& row = target->rows[static_cast<std::size_t>(s)];
            if (std::any_of(row.begin(), row.end(), [](double w) { return w > 0.0; })) continue;  // carries steps
            changes.withoutCounterpart.removeOne(lane.role);
            changes.removed.prepend(lane.name);
            target->lanes.erase(target->lanes.begin() + s);
            target->rows.erase(target->rows.begin() + s);
        }
    if (options.allRoles)
    {
        const int steps = target->bars * loop.stepsPerBar();
        for (const QString& role : std::as_const(changes.missing))
        {
            const auto sound = std::find_if(kit.sounds.begin(), kit.sounds.end(), [&role](const KitSound& k) { return k.role == role; });
            if (sound == kit.sounds.end()) continue;
            Track fresh = trackFromKitSound(*sound);
            fresh.name = freeTrackName(*target, role);
            const int own = slotInKit(role);
            const auto before = std::find_if(target->lanes.begin(), target->lanes.end(),
                                          [&](const Track& s) { return slotInKit(s.role) > own; });
            const auto slot = before - target->lanes.begin();
            target->lanes.insert(before, fresh);
            target->rows.insert(target->rows.begin() + slot, std::vector<double>(static_cast<std::size_t>(steps), 0.0));
            changes.created << role;
        }
        changes.missing.clear();
    }
    return changes;
}

bool deviates(const Pattern& pattern, const DrumKit& kit)
{
    for (const Track& lane : pattern.lanes)
    {
        const std::optional<Role> role = readRole(lane.role);
        if (!role) continue;
        const KitSound* sound = kit.findFor(*role);
        if (sound == nullptr) continue;
        if (lane.instrument != sound->instrument) return true;
        if (sound->instrument.isEmpty() ? lane.sound != sound->sound
                                         : (lane.height != sound->height || lane.durationMs != sound->durationMs || lane.coreTracks != sound->coreTracks))
            return true;
        if (std::abs(lane.loudness - sound->loudness) > 1e-9 || std::abs(lane.pan - sound->pan) > 1e-9) return true;
    }
    return false;
}

DrumKit kitFromPattern(const Pattern& pattern, const QString& title)
{
    Pattern copy = pattern;
    guessRoles(copy);
    DrumKit kit;
    kit.title = title;
    for (const Track& lane : copy.lanes)
    {
        const std::optional<Role> role = readRole(lane.role);
        if (!role) continue;
        const QString text = roleText(*role);
        if (std::any_of(kit.sounds.begin(), kit.sounds.end(), [&text](const KitSound& k) { return k.role == text; }))
            continue;  // two tracks with the same role: the first one counts
        KitSound sound;
        sound.role = text;
        sound.sound = lane.sound;
        sound.instrument = lane.instrument;
        if (!lane.instrument.isEmpty())
        {
            sound.height = lane.height;
            sound.durationMs = lane.durationMs;
            sound.coreTracks = lane.coreTracks;
        }
        sound.loudness = lane.loudness;
        sound.pan = lane.pan;
        kit.sounds.push_back(std::move(sound));
    }
    return kit;
}

// --- Who refers to a kit -----------------------------------------------------

namespace
{
const char* const kRecentLoops = "loop/recentFiles";
}  // namespace

void rememberOpenedLoop(const QString& filePath)
{
    if (filePath.isEmpty()) return;
    const QString clean = QFileInfo(filePath).absoluteFilePath();
    QSettings settings;
    QStringList list = settings.value(QLatin1String(kRecentLoops)).toStringList();
    list.removeAll(clean);
    list.prepend(clean);
    while (list.size() > kRecentLoopsMax) list.removeLast();
    settings.setValue(QLatin1String(kRecentLoops), list);
}

QStringList recentlyOpenedLoops()
{
    QStringList list;
    for (const QString& filePath : QSettings().value(QLatin1String(kRecentLoops)).toStringList())
        if (QFileInfo::exists(filePath)) list << filePath;
    return list;
}

namespace
{

std::optional<QStringList>& bundledLoopsInTest()
{
    static std::optional<QStringList> files;
    return files;
}

}  // namespace

void setBundledLoopsForTests(std::optional<QStringList> files)
{
    bundledLoopsInTest() = std::move(files);
}

QStringList bundledLoopFiles()
{
    if (const auto& inTest = bundledLoopsInTest()) return *inTest;
    const QString folder = lumi::core::bundled::folder(QStringLiteral("loop"));
    if (folder.isEmpty()) return {};
    QStringList files;
    QDirIterator dirIterator(folder, {QStringLiteral("*.lvloop")}, QDir::Files, QDirIterator::Subdirectories);
    while (dirIterator.hasNext()) files << dirIterator.next();
    files.sort(Qt::CaseInsensitive);
    return files;
}

bool namesKit(const Loop& loop, const QString& soundRef)
{
    return !soundRef.isEmpty() && std::any_of(loop.pattern.begin(), loop.pattern.end(), [&soundRef](const Pattern& m) {
               return m.kind == PatternKind::Drumkit && m.kit == soundRef;
           });
}

QStringList loopsWithKit(const QString& soundRef, const QStringList& files)
{
    QStringList names;
    QStringList seen;
    for (const QString& file : files)
    {
        const QString clean = QFileInfo(file).absoluteFilePath();
        if (seen.contains(clean, Qt::CaseInsensitive)) continue;
        seen << clean;
        Loop loop;
        if (loadLoop(file, loop) && namesKit(loop, soundRef)) names << QFileInfo(file).completeBaseName();
    }
    return names;
}

}  // namespace lumi::loop
