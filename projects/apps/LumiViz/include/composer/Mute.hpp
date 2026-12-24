/**
 * @file Mute.hpp
 * @brief Composer: mute for spontaneous announcements — mute profiles and the
 *        contour of the level (specified by Patrik S101; concept §4)
 *
 * One button lowers the audio and brings it back. **How** is determined by the
 * mute profile:
 *
 *  - the curve of the fade-out (duration and shape),
 *  - the curve of the fade-in (duration and shape),
 *  - the level to which it is lowered — 0 to 100 %, so also "just softer".
 *
 * Profiles are files (`.lvmute`), bundled ones and the user's own, stored like
 * the curve presets (`FormPresets.hpp`):
 *
 * | bundled | user's own |
 * |---|---|
 * | `asset/composer/mutes/` | `<AppData>/composer/mutes/` |
 *
 * `MuteContour` computes the factor over time: if toggled in the middle of a
 * fade, it continues from the level currently in effect — without a jump.
 *
 * No widget, no audio: whoever applies the factor (player, mixer) fetches it
 * here.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`; plus the
 * folder `asset/composer/mutes`.
 */
#pragma once

#include "composer/FormPresets.hpp"
#include "composer/LevelShape.hpp"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include <cstdint>
#include <functional>
#include <vector>

class IAudioPlayer;
class QTimer;

namespace lumi::composer
{

struct MuteProfile
{
    std::int64_t fadeOutMs = 400;  ///< from full level to the target level
    LevelShape fadeOutShape = simpleFade();
    std::int64_t fadeInMs = 800;  ///< from the target level back to full
    LevelShape fadeInShape = simpleFade();
    double targetLevel = 0.0;  ///< 0…1 — the level it is lowered to
    /// Do the visuals see the lowered level (decision Patrik S101, AM3: c)? No by
    /// default: the image keeps reacting to the full music.
    bool visualsFollow = false;

    /// Durations not negative, target level 0…1, shapes sanitized as fades.
    void sanitize();
};

[[nodiscard]] bool same(const MuteProfile& a, const MuteProfile& b);
[[nodiscard]] QJsonObject profileToJson(const MuteProfile& profile);
/// false = not a mute profile; `profile` then stays as it was.
bool profileFromJson(const QJsonObject& object, MuteProfile& profile);

/// The contour of the level. The time comes from the caller (milliseconds of a
/// steady clock) — so it can be tested without waiting.
class MuteContour
{
public:
    /// Applies from the next toggle on; a running fade runs to its end.
    void setProfile(const MuteProfile& profile);
    [[nodiscard]] const MuteProfile& profile() const { return m_profile; }

    /// Toggle: muted = toward the target level, otherwise back to full — from the
    /// level in effect at `nowMs`. In the middle of a fade the rest takes
    /// correspondingly less time.
    void toggle(bool muted, std::int64_t nowMs);
    [[nodiscard]] bool muted() const { return m_muted; }

    /// The factor on the audio at `nowMs`: 1 = full, target level = fully lowered.
    [[nodiscard]] double factorAt(std::int64_t nowMs) const;
    /// Is a fade still running at `nowMs`?
    [[nodiscard]] bool isFading(std::int64_t nowMs) const;

private:
    MuteProfile m_profile;
    MuteProfile m_running;  ///< the profile of the fade currently running
    bool m_muted = false;
    std::int64_t m_startMs = 0;
    std::int64_t m_durationMs = 0;  ///< 0 = no fade, `m_target` applies
    double m_from = 1.0;
    double m_target = 1.0;
};

/**
 * The ONE mute of the app (decision Patrik S101, AM2: c): it belongs to the
 * player and always applies — whether the playlist plays or the Composer controls
 * the audio. Every button (Player panel, Composer panel) toggles this state.
 *
 * The switch sets the factor on the player (`IAudioPlayer::setLevel`, seam
 * N17) — during a fade on a timer of its own. The Composer reads it there on
 * each timer tick together with the volume. Lives as a child of the QApplication.
 */
class MuteSwitch : public QObject
{
    Q_OBJECT

public:
    /// The switch of the app; created on the first call (needs a
    /// QCoreApplication).
    [[nodiscard]] static MuteSwitch& instance();
    /// Does it exist already? Whoever only wants to read does not create it.
    [[nodiscard]] static MuteSwitch* present();

    /// Whose audio is switched — set once (nullptr = none).
    void setPlayer(IAudioPlayer* player);

    /// Toggle according to the selected profile (`muteprofile::selectedProfile`).
    void toggle(bool muted);
    [[nodiscard]] bool muted() const { return m_course.muted(); }
    /// The profile was switched or changed: it applies from the next toggle on.
    void loadProfile();

    /// The factor on the audio now.
    [[nodiscard]] double factor() const;
    /// The factor for the visuals' spectrum and waveform now: 1 as long as the
    /// profile of the current ducking does not carry "Visuals follow".
    [[nodiscard]] double factorForVisuals() const;

    /// Test hook: the time from outside (milliseconds); nullptr = the clock.
    void setClockForTests(std::function<std::int64_t()> clock);
    /// Trigger the timer tick once by hand (test).
    void bar();

Q_SIGNALS:
    /// The "muted" state has changed.
    void toggled(bool muted);

private:
    explicit MuteSwitch(QObject* parent);
    [[nodiscard]] std::int64_t now() const;

    MuteContour m_course;
    bool m_visualsFollow = false;  ///< from the profile of the current ducking
    IAudioPlayer* m_player = nullptr;
    QTimer* m_tickTimer = nullptr;
    QElapsedTimer m_clock;
    std::function<std::int64_t()> m_testClock;
};

/// Mute profiles as files — the same layout as `formpresets`.
namespace muteprofile
{

using Entry = formpresets::Entry;

[[nodiscard]] const char* extension();  ///< `.lvmute`
/// First the bundled ones, then the user's own, each sorted by name; one of the
/// user's own with the name of a bundled one displaces it.
[[nodiscard]] std::vector<Entry> list();
[[nodiscard]] Entry find(const QString& name);
[[nodiscard]] bool load(const QString& filePath, MuteProfile& profile);
/// Save as a user profile (name cleaned up, a user profile of the same name is
/// overwritten). false = invalid name or write error.
[[nodiscard]] bool save(const QString& name, const MuteProfile& profile, QString* filePath = nullptr);
/// Delete a user profile. Bundled ones are NOT deleted.
[[nodiscard]] bool deleteKit(const Entry& entry);

[[nodiscard]] QString userFolder();  ///< is not created
[[nodiscard]] QString assetFolder();     ///< empty if not found

/// The selected profile across a restart (`composer/muteProfile`, the name).
/// If it is missing or the file no longer exists, the default of `MuteProfile` applies.
[[nodiscard]] QString selected();
void setSelected(const QString& name);
[[nodiscard]] MuteProfile selectedProfile();

/// Test hook: subfolders `user/` and `asset/` under `root`; empty = normal
/// behavior.
void setRootForTests(const QString& root);

}  // namespace muteprofile

}  // namespace lumi::composer
