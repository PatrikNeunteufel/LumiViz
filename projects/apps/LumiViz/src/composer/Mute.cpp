/**
 * @file Mute.cpp
 * @brief Composer: mute profiles and the contour of the level (S101)
 */

#include "composer/Mute.hpp"

#include "audio/IAudioPlayer.hpp"
#include "core/Bundled.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

namespace lumi::composer
{

namespace
{
const QString kFormat = QStringLiteral("lumiviz-mute");
constexpr int kVersion = 1;
const QLatin1String kSelected("composer/muteProfile");
const QString kSubfolder = QStringLiteral("composer/mutes");
}  // namespace

// =============================================================================
// The profile
// =============================================================================

void MuteProfile::sanitize()
{
    fadeOutMs = std::max<std::int64_t>(0, fadeOutMs);
    fadeInMs = std::max<std::int64_t>(0, fadeInMs);
    targetLevel = std::clamp(targetLevel, 0.0, 1.0);
    for (LevelShape* f : {&fadeOutShape, &fadeInShape})
    {
        f->kind = ShapeKind::Fade;
        f->sanitize();
    }
}

QJsonObject profileToJson(const MuteProfile& profile)
{
    MuteProfile p = profile;
    p.sanitize();
    QJsonObject o;
    o.insert(QStringLiteral("format"), kFormat);
    o.insert(QStringLiteral("version"), kVersion);
    o.insert(QStringLiteral("level"), p.targetLevel);
    o.insert(QStringLiteral("out"), static_cast<double>(p.fadeOutMs));
    o.insert(QStringLiteral("outShape"), shapeAsJson(p.fadeOutShape));
    o.insert(QStringLiteral("in"), static_cast<double>(p.fadeInMs));
    o.insert(QStringLiteral("inShape"), shapeAsJson(p.fadeInShape));
    o.insert(QStringLiteral("visualsFollow"), p.visualsFollow);
    return o;
}

bool profileFromJson(const QJsonObject& object, MuteProfile& profile)
{
    if (object.value(QStringLiteral("format")).toString() != kFormat) return false;
    MuteProfile p;
    p.targetLevel = object.value(QStringLiteral("level")).toDouble(0.0);
    p.fadeOutMs = static_cast<std::int64_t>(object.value(QStringLiteral("out")).toDouble(0.0));
    p.fadeInMs = static_cast<std::int64_t>(object.value(QStringLiteral("in")).toDouble(0.0));
    p.visualsFollow = object.value(QStringLiteral("visualsFollow")).toBool(false);
    // without a shape: linear
    if (!shapeFromJson(object.value(QStringLiteral("outShape")).toObject(), p.fadeOutShape))
        p.fadeOutShape = simpleFade();
    if (!shapeFromJson(object.value(QStringLiteral("inShape")).toObject(), p.fadeInShape))
        p.fadeInShape = simpleFade();
    p.sanitize();
    profile = std::move(p);
    return true;
}

bool same(const MuteProfile& a, const MuteProfile& b)
{
    return profileToJson(a) == profileToJson(b);
}

// =============================================================================
// The contour
// =============================================================================

void MuteContour::setProfile(const MuteProfile& profile)
{
    m_profile = profile;
    m_profile.sanitize();
}

void MuteContour::toggle(bool muted, std::int64_t nowMs)
{
    if (muted == m_muted) return;
    const double now = factorAt(nowMs);
    m_running = m_profile;
    m_muted = muted;
    m_from = now;
    m_target = muted ? m_running.targetLevel : 1.0;
    m_startMs = nowMs;
    // The whole way (full <-> target level) takes the time of the profile; a
    // partial way — toggled in the middle of a fade — is proportionally shorter.
    const double whole = 1.0 - m_running.targetLevel;
    const double share = whole > 0.0 ? std::clamp(std::abs(m_target - m_from) / whole, 0.0, 1.0) : 0.0;
    const std::int64_t full = muted ? m_running.fadeOutMs : m_running.fadeInMs;
    m_durationMs = static_cast<std::int64_t>(std::llround(static_cast<double>(full) * share));
}

double MuteContour::factorAt(std::int64_t nowMs) const
{
    if (m_durationMs <= 0 || nowMs >= m_startMs + m_durationMs) return m_target;
    if (nowMs <= m_startMs) return m_from;
    const double x = static_cast<double>(nowMs - m_startMs) / static_cast<double>(m_durationMs);
    // the fade-out reads its shape backward (1 -> 0), as on the clip
    const double path = m_muted ? 1.0 - fadeLevel(m_running.fadeOutShape, x, true)
                               : fadeLevel(m_running.fadeInShape, x, false);
    return m_from + (m_target - m_from) * std::clamp(path, 0.0, 1.0);
}

bool MuteContour::isFading(std::int64_t nowMs) const
{
    return m_durationMs > 0 && nowMs < m_startMs + m_durationMs;
}

// =============================================================================
// The switch of the app
// =============================================================================

namespace
{
QPointer<MuteSwitch>& muteSwitch()
{
    static QPointer<MuteSwitch> switchControl;  // becomes null when the QApplication deletes it
    return switchControl;
}
constexpr int kIntervalMs = 16;
}  // namespace

MuteSwitch::MuteSwitch(QObject* parent) : QObject(parent)
{
    m_clock.start();
    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &MuteSwitch::bar);
    // On quitting: no more timer ticks to a player that is about to be gone
    if (QCoreApplication* app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            m_tickTimer->stop();
            m_player = nullptr;
        });
    loadProfile();
}

MuteSwitch& MuteSwitch::instance()
{
    if (muteSwitch().isNull()) muteSwitch() = new MuteSwitch(QCoreApplication::instance());
    return *muteSwitch();
}

MuteSwitch* MuteSwitch::present()
{
    return muteSwitch().data();
}

void MuteSwitch::setPlayer(IAudioPlayer* player)
{
    m_player = player;
    if (m_player != nullptr) m_player->setLevel(static_cast<float>(factor()));
}

std::int64_t MuteSwitch::now() const
{
    return m_testClock ? m_testClock() : m_clock.elapsed();
}

void MuteSwitch::setClockForTests(std::function<std::int64_t()> clock)
{
    m_testClock = std::move(clock);
}

void MuteSwitch::loadProfile()
{
    m_course.setProfile(muteprofile::selectedProfile());
}

void MuteSwitch::toggle(bool muted)
{
    if (muted == m_course.muted()) return;
    // "Visuals follow" applies to the whole ducking, including its fade-in: what
    // applied when muting applies until the audio is back at full level.
    if (muted) m_visualsFollow = m_course.profile().visualsFollow;
    m_course.toggle(muted, now());
    bar();
    if (m_course.isFading(now())) m_tickTimer->start();
    Q_EMIT toggled(muted);
}

double MuteSwitch::factor() const
{
    return m_course.factorAt(now());
}

double MuteSwitch::factorForVisuals() const
{
    return m_visualsFollow ? factor() : 1.0;
}

void MuteSwitch::bar()
{
    const std::int64_t time = now();
    if (m_player != nullptr) m_player->setLevel(static_cast<float>(m_course.factorAt(time)));
    if (!m_course.isFading(time)) m_tickTimer->stop();
}

// =============================================================================
// Profiles as files
// =============================================================================

namespace muteprofile
{

namespace
{

QString& testRoot()
{
    static QString root;
    return root;
}

void collect(const QString& folder, bool bundled, std::vector<Entry>& out)
{
    if (folder.isEmpty()) return;
    const QDir dir(folder);
    if (!dir.exists()) return;
    const QStringList files = dir.entryList({QLatin1Char('*') + QLatin1String(extension())}, QDir::Files,
                                              QDir::Name | QDir::IgnoreCase);
    for (const QString& file : files)
        out.push_back({QFileInfo(file).completeBaseName(), dir.filePath(file), bundled});
}

/// Next to the exe or in the project folder (core/Bundled.hpp, S114).
QString findAsset()
{
    return lumi::core::bundled::folder(kSubfolder);
}

}  // namespace

const char* extension()
{
    return ".lvmute";
}

QString assetFolder()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("asset/") + kSubfolder);
    static const QString kFolder = findAsset();  // resolved once and remembered
    return kFolder;
}

QString userFolder()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("user/") + kSubfolder);
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (basis.isEmpty()) return {};
    return QDir(basis).filePath(kSubfolder);
}

std::vector<Entry> list()
{
    std::vector<Entry> own;
    collect(userFolder(), false, own);
    std::vector<Entry> out;
    collect(assetFolder(), true, out);
    // one of the user's own with the name of a bundled one displaces it
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&own](const Entry& e) {
                                 return std::any_of(own.cbegin(), own.cend(), [&e](const Entry& o) {
                                     return QString::compare(o.name, e.name, Qt::CaseInsensitive) == 0;
                                 });
                             }),
              out.end());
    out.insert(out.end(), own.begin(), own.end());
    return out;
}

Entry find(const QString& name)
{
    for (const Entry& e : list())
        if (QString::compare(e.name, name, Qt::CaseInsensitive) == 0) return e;
    return {};
}

bool load(const QString& filePath, MuteProfile& profile)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return profileFromJson(doc.object(), profile);
}

bool save(const QString& name, const MuteProfile& profile, QString* filePath)
{
    const QString clean = lumi::multieffect::nodepresets::sanitize(name);
    const QString folder = userFolder();
    if (clean.isEmpty() || folder.isEmpty()) return false;
    if (!QDir().mkpath(folder)) return false;
    const QString target = QDir(folder).filePath(clean + QLatin1String(extension()));
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(profileToJson(profile)).toJson(QJsonDocument::Indented)) < 0 ||
        !file.commit())
        return false;
    if (filePath != nullptr) *filePath = target;
    return true;
}

bool deleteKit(const Entry& entry)
{
    if (entry.bundled || entry.filePath.isEmpty()) return false;
    // only what really is in the user folder
    const QString folder = QDir::cleanPath(userFolder());
    if (folder.isEmpty() ||
        QDir::cleanPath(QFileInfo(entry.filePath).absolutePath()).compare(folder, Qt::CaseInsensitive) != 0)
        return false;
    return QFile::remove(entry.filePath);
}

QString selected()
{
    return QSettings().value(kSelected).toString();
}

void setSelected(const QString& name)
{
    if (name.isEmpty())
        QSettings().remove(kSelected);
    else
        QSettings().setValue(kSelected, name);
}

MuteProfile selectedProfile()
{
    MuteProfile profile;
    const QString name = selected();
    if (name.isEmpty()) return profile;
    const Entry e = find(name);
    if (!e.filePath.isEmpty()) (void)load(e.filePath, profile);
    return profile;
}

void setRootForTests(const QString& root)
{
    testRoot() = root;
}

}  // namespace muteprofile

}  // namespace lumi::composer
