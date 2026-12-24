/**
 * @file Mute.hpp
 * @brief Composer: Mute fuer spontane Durchsagen — Mute-Profile und der
 *        Verlauf des Pegels (Vorgabe Patrik S101; Konzept §4)
 *
 * Ein Knopf senkt den Ton ab und holt ihn wieder. **Wie**, bestimmt das
 * Mute-Profil:
 *
 *  - die Kurve des Ausblendens (Dauer und Form),
 *  - die Kurve des Einblendens (Dauer und Form),
 *  - der Pegel, auf den abgesenkt wird — 0 bis 100 %, also auch „nur leiser".
 *
 * Profile sind Dateien (`.lvmute`), mitgelieferte und eigene, abgelegt wie die
 * Kurven-Presets (`FormPresets.hpp`):
 *
 * | mitgeliefert | eigene |
 * |---|---|
 * | `asset/composer/mutes/` | `<AppData>/composer/mutes/` |
 *
 * `MuteVerlauf` rechnet den Faktor ueber der Zeit: wird mitten in einer Blende
 * umgeschaltet, geht es von dem Pegel weiter, der gerade gilt — ohne Sprung.
 *
 * Kein Widget, kein Ton: wer den Faktor anwendet (Player, Mixer), holt ihn
 * hier ab.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`; dazu
 * der Ordner `asset/composer/mutes`.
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
    std::int64_t fadeOutMs = 400;  ///< vom vollen Pegel bis zum Zielpegel
    LevelShape fadeOutShape = simpleFade();
    std::int64_t fadeInMs = 800;  ///< vom Zielpegel zurueck auf voll
    LevelShape fadeInShape = simpleFade();
    double targetLevel = 0.0;  ///< 0…1 — worauf abgesenkt wird
    /// Sehen die Visuals die Absenkung (Entscheid Patrik S101, AM3: c)? Vorgabe
    /// nein: das Bild reagiert weiter auf die volle Musik.
    bool visualsFollow = false;

    /// Dauern nicht negativ, Zielpegel 0…1, Formen als Blenden gerichtet.
    void sanitize();
};

[[nodiscard]] bool same(const MuteProfile& a, const MuteProfile& b);
[[nodiscard]] QJsonObject profileToJson(const MuteProfile& profile);
/// false = kein Mute-Profil; `profil` bleibt dann, wie es war.
bool profileFromJson(const QJsonObject& object, MuteProfile& profile);

/// Der Verlauf des Pegels. Die Zeit kommt vom Aufrufer (Millisekunden einer
/// stetigen Uhr) — so laesst er sich ohne Warten pruefen.
class MuteContour
{
public:
    /// Gilt ab dem naechsten Umschalten; eine laufende Blende laeuft zu Ende.
    void setProfile(const MuteProfile& profile);
    [[nodiscard]] const MuteProfile& profile() const { return m_profile; }

    /// Umschalten: stumm = zum Zielpegel hin, sonst zurueck auf voll — vom
    /// Pegel aus, der bei `jetztMs` gilt. Mitten in einer Blende dauert der
    /// Rest entsprechend kuerzer.
    void toggle(bool muted, std::int64_t nowMs);
    [[nodiscard]] bool muted() const { return m_muted; }

    /// Der Faktor am Ton bei `jetztMs`: 1 = voll, Zielpegel = ganz abgesenkt.
    [[nodiscard]] double factorAt(std::int64_t nowMs) const;
    /// Laeuft bei `jetztMs` noch eine Blende?
    [[nodiscard]] bool isFading(std::int64_t nowMs) const;

private:
    MuteProfile m_profile;
    MuteProfile m_running;  ///< das Profil der Blende, die gerade laeuft
    bool m_muted = false;
    std::int64_t m_startMs = 0;
    std::int64_t m_durationMs = 0;  ///< 0 = keine Blende, es gilt `m_ziel`
    double m_from = 1.0;
    double m_target = 1.0;
};

/**
 * Der EINE Mute der App (Entscheid Patrik S101, AM2: c): er gehoert dem
 * Player und gilt immer — ob die Playlist spielt oder der Composer den Ton
 * fuehrt. Jeder Knopf (Panel Player, Panel Composer) schaltet diesen Zustand.
 *
 * Der Schalter setzt den Faktor am Player (`IAudioPlayer::setPegel`, Naht
 * N17) — waehrend einer Blende in einem eigenen Takt. Der Composer liest ihn
 * dort je Takt mit der Lautstaerke. Lebt als Kind der QApplication.
 */
class MuteSwitch : public QObject
{
    Q_OBJECT

public:
    /// Der Schalter der App; beim ersten Aufruf angelegt (braucht eine
    /// QCoreApplication).
    [[nodiscard]] static MuteSwitch& instance();
    /// Gibt es ihn schon? Wer nur lesen will, legt ihn nicht an.
    [[nodiscard]] static MuteSwitch* present();

    /// Wessen Ton geschaltet wird — einmal gesetzt (nullptr = keiner).
    void setPlayer(IAudioPlayer* player);

    /// Umschalten nach dem gewaehlten Profil (`muteprofile::gewaehltesProfil`).
    void toggle(bool muted);
    [[nodiscard]] bool muted() const { return m_course.muted(); }
    /// Das Profil wurde gewechselt oder geaendert: es gilt ab dem naechsten
    /// Umschalten.
    void loadProfile();

    /// Der Faktor am Ton jetzt.
    [[nodiscard]] double factor() const;
    /// Der Faktor fuer Spektrum und Wellenform der Visuals jetzt: 1, solange
    /// das Profil der laufenden Absenkung „Visuals follow" nicht traegt.
    [[nodiscard]] double factorForVisuals() const;

    /// Test-Haken: die Zeit von aussen (Millisekunden); nullptr = die Uhr.
    void setClockForTests(std::function<std::int64_t()> clock);
    /// Den Takt einmal von Hand ausloesen (Test).
    void bar();

Q_SIGNALS:
    /// Der Zustand „stumm" hat gewechselt.
    void toggled(bool muted);

private:
    explicit MuteSwitch(QObject* parent);
    [[nodiscard]] std::int64_t now() const;

    MuteContour m_course;
    bool m_visualsFollow = false;  ///< aus dem Profil der laufenden Absenkung
    IAudioPlayer* m_player = nullptr;
    QTimer* m_tickTimer = nullptr;
    QElapsedTimer m_clock;
    std::function<std::int64_t()> m_testClock;
};

/// Mute-Profile als Dateien — derselbe Zuschnitt wie `formpresets`.
namespace muteprofile
{

using Entry = formpresets::Entry;

[[nodiscard]] const char* extension();  ///< `.lvmute`
/// Erst die mitgelieferten, dann die eigenen, je nach Namen sortiert; ein
/// eigenes mit dem Namen eines mitgelieferten verdraengt es.
[[nodiscard]] std::vector<Entry> list();
[[nodiscard]] Entry find(const QString& name);
[[nodiscard]] bool load(const QString& filePath, MuteProfile& profile);
/// Als eigenes Profil speichern (Name bereinigt, gleichnamiges eigenes
/// ueberschrieben). false = ungueltiger Name oder Schreibfehler.
[[nodiscard]] bool save(const QString& name, const MuteProfile& profile, QString* filePath = nullptr);
/// Ein eigenes Profil loeschen. Mitgelieferte werden NICHT geloescht.
[[nodiscard]] bool deleteKit(const Entry& entry);

[[nodiscard]] QString userFolder();  ///< wird nicht angelegt
[[nodiscard]] QString assetFolder();     ///< leer, wenn nicht gefunden

/// Das gewaehlte Profil ueber den Neustart (`composer/muteProfile`, der Name).
/// Fehlt es oder gibt es die Datei nicht mehr, gilt die Vorgabe von `MuteProfil`.
[[nodiscard]] QString selected();
void setSelected(const QString& name);
[[nodiscard]] MuteProfile selectedProfile();

/// Test-Haken: Unterordner `user/` und `asset/` unter `wurzel`; leer =
/// normales Verhalten.
void setRootForTests(const QString& root);

}  // namespace muteprofile

}  // namespace lumi::composer
