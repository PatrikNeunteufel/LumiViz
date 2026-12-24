/**
 * @file MidiLoop.cpp
 * @brief Loop: aus einer gelesenen MIDI-Datei ein Arrangement machen (Stufe 35c)
 */
#include "loop/MidiLoop.hpp"

#include "loop/Exchange.hpp"  // setzeEin
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"  // hatUnaCorda (ME4 a)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace lumi::loop::midi
{

namespace
{

/// Gleitkomma: ein Rest unter dieser Grenze gilt als genau auf dem Schritt (wie `rechneUm`).
constexpr double kExact = 1e-9;
/// So weit neben dem Schritt zaehlt ein Anfang noch als „auf dem Raster“ (in Schritten): die Ticks einer Datei treffen
/// Triolen nicht genau (von Claude gesetzt, S300).
constexpr double kOnGrid = 0.02;
/// Der letzte Punkt eines Verlaufs liegt so weit vor dem Ende des Musters (in Schritten) — einer genau am Ende fiele beim
/// Richten weg.
constexpr double kBeforeEnd = 1e-6;
/// Folgen zwei Werte eines Reglers dichter als so viele Schlaege, ist es eine Bewegung (Linie), sonst haelt der erste Wert
/// bis zum zweiten (Sprung). Von Claude gesetzt, S300.
constexpr double kMotionBeats = 0.25;
/// So kurz wird eine Note hoechstens (in Schritten): manche Dateien schreiben Laenge 0.
constexpr double kShortestNote = 0.05;
/// Ohne Angabe steht das Volume eines Kanals nach General MIDI auf 100.
constexpr int kVolumeDefault = 100;

enum Control : int
{
    kModulation = 1,
    kDataCoarse = 6,
    kVolume = 7,
    kPan = 10,
    kExpression = 11,
    kDataFine = 38,
    kSustain = 64,
    kSostenuto = 66,
    kSoft = 67,
    kRpnFine = 100,
    kRpnCoarse = 101,
};

// --- Raster ----------------------------------------------------------------------

struct Grid
{
    double beatsPerQuarter = 1.0;
    int beatsPerBar = 4;
    int stepsPerBeat = 4;
    double stepsPerTick = 0.0;
    bool replaced = false;  ///< die Taktart der Datei passt nicht: 4/4

    [[nodiscard]] int stepsPerBar() const { return beatsPerBar * stepsPerBeat; }
};

Grid gridOf(const MidiFile& file, int stepsPerBeat, int targetBeats)
{
    Grid r;
    r.stepsPerBeat = std::clamp(stepsPerBeat, 1, kGridMax);
    int counter = file.timeSignatures.empty() ? 4 : file.timeSignatures.front().numerator;
    int denominator = file.timeSignatures.empty() ? 4 : file.timeSignatures.front().denominator;
    // ein Takt mit mehr Schlaegen, als der Loop traegt: in doppelt so langen zaehlen
    while (counter > kGridMax && counter % 2 == 0 && denominator > 1)
    {
        counter /= 2;
        denominator /= 2;
    }
    if (counter > kGridMax)
    {
        counter = denominator = 4;
        r.replaced = true;
    }
    if (targetBeats <= 0)
    {
        // liegt ein Tempo ausserhalb des Loops, in halb oder doppelt so langen Schlaegen zaehlen, wenn der Takt es hergibt
        double slow = 120.0;
        double fast = 120.0;
        if (!file.tempo.empty())
        {
            const auto [a, b] = std::minmax_element(file.tempo.begin(), file.tempo.end(),
                                                    [](const MidiTempo& x, const MidiTempo& y) { return x.bpm < y.bpm; });
            slow = a->bpm;
            fast = b->bpm;
        }
        while (fast * denominator / 4.0 > kBpmMax && counter % 2 == 0 && denominator > 1)
        {
            counter /= 2;
            denominator /= 2;
        }
        while (slow * denominator / 4.0 < kBpmMin && counter * 2 <= kGridMax && fast * denominator / 2.0 <= kBpmMax)
        {
            counter *= 2;
            denominator *= 2;
        }
        r.beatsPerBar = counter;
        r.beatsPerQuarter = denominator / 4.0;
    }
    else
    {
        r.beatsPerBar = std::clamp(targetBeats, 1, kGridMax);
        r.beatsPerQuarter = r.beatsPerBar == counter ? denominator / 4.0 : 1.0;
        r.replaced = false;  // es gilt ohnehin die Taktart des Loops
    }
    r.stepsPerTick = r.beatsPerQuarter * r.stepsPerBeat / file.ticksPerQuarter;
    return r;
}

// --- Toene -----------------------------------------------------------------------

/// Eine Note in Schritten ab dem Anfang des Stuecks.
struct Sound
{
    double start = 0.0;
    double end = 0.0;
    int height = 60;
    double loudness = 1.0;
};

double volumeOf(int strength)
{
    const double v = std::clamp(strength, 1, 127) / 127.0;
    return v * v;
}

/// Die Noten einer Stimme, die kein Schlagzeug ist.
std::vector<Sound> soundsOf(const MidiVoice& voice, const Grid& grid, bool snap, MidiMessages& m)
{
    std::vector<Sound> out;
    out.reserve(voice.notes.size());
    for (const MidiNote& note : voice.notes)
    {
        if (note.height < kPitchMin || note.height > kPitchMax)
        {
            ++m.outside;  // nicht klemmen: das gaebe einen falschen Ton
            continue;
        }
        Sound k{static_cast<double>(note.start) * grid.stepsPerTick, static_cast<double>(note.end) * grid.stepsPerTick,
                note.height, volumeOf(note.strength)};
        if (snap)
        {
            k.start = std::floor(k.start + 0.5);
            k.end = std::max(k.start + 1.0, std::floor(k.end + 0.5));
        }
        else k.end = std::max(k.end, k.start + kShortestNote);
        out.push_back(k);
    }
    std::stable_sort(out.begin(), out.end(), [](const Sound& a, const Sound& b)
                     { return a.start != b.start ? a.start < b.start : a.height < b.height; });
    std::vector<Sound> single;
    for (const Sound& k : out)
    {
        if (!single.empty() && single.back().height == k.height && k.start - single.back().start < kExact)
        {
            ++m.doubled;
            if (k.loudness > single.back().loudness) single.back() = k;
        }
        else single.push_back(k);
    }
    return single;
}

Note alsNote(const Sound& k, double from, double to, int voice)
{
    const double start = k.start - from;
    Note n;
    n.step = static_cast<int>(std::floor(start + kExact));
    n.startOffset = std::clamp(start - n.step, 0.0, kOffsetMax);
    if (n.startOffset < kExact) n.startOffset = 0.0;
    const double duration = std::min(k.end, to) - k.start;
    n.length = std::max(1, static_cast<int>(std::ceil(duration - kExact)));
    n.endOffset = std::clamp(duration - n.length, -kOffsetMax, 0.0);
    if (n.endOffset > -kExact) n.endOffset = 0.0;
    n.height = k.height;
    n.loudness = k.loudness;
    n.voice = voice;
    return n;
}

// --- Verlaeufe -------------------------------------------------------------------

/// Baut aus einzelnen Werten eine Linie mit Spruengen (SV2 a), in Schritten ab dem Anfang des Stuecks.
class Contour
{
public:
    /// `bewegung`: so nahe beieinander (in Schritten) laufen zwei Werte als Linie; 0 = immer Spruenge.
    Contour(double defaultValue, double motion) : m_defaultValue(defaultValue), m_value(defaultValue), m_motion(motion) {}

    void set(double position, double value)
    {
        if (m_hasValue && position - m_position < kExact && !m_points.empty() && std::abs(m_points.back().position - position) < kExact)
        {
            m_points.back().value = m_value = value;  // zur selben Zeit gilt der letzte
            return;
        }
        if (value != m_value)
        {
            if (m_hasValue && position - m_position <= m_motion)
            {
                if (m_points.empty() || m_points.back().position < m_position - kExact) m_points.push_back({m_position, m_value});
            }
            else m_points.push_back({position, m_value});
            m_points.push_back({position, value});
            m_value = value;
        }
        m_position = position;
        m_hasValue = true;
    }

    /// Das Stueck von `von` bis `bis`, ab `von` gezaehlt; leer, wenn dort nur die Vorgabe gilt.
    [[nodiscard]] std::vector<LanePoint> excerpt(double from, double to) const
    {
        std::vector<LanePoint> out;
        if (m_points.empty()) return out;
        out.push_back({0.0, curveAt(m_points, from, m_defaultValue)});
        for (const LanePoint& p : m_points)
            if (p.position > from && p.position < to - kBeforeEnd) out.push_back({p.position - from, p.value});
        const double ending = curveAt(m_points, to - kBeforeEnd, m_defaultValue);
        if (ending != out.back().value) out.push_back({to - from - kBeforeEnd, ending});
        if (std::all_of(out.begin(), out.end(), [this](const LanePoint& p) { return p.value == m_defaultValue; })) return {};
        thinOut(out);
        return out;
    }

private:
    /// Laesst Punkte weg, die fast auf der Linie ihrer Nachbarn liegen, bis die Spur sie fasst.
    static void thinOut(std::vector<LanePoint>& points)
    {
        for (double limit = 0.002; points.size() > static_cast<std::size_t>(kTimeLanePointsMax); limit *= 2.0)
        {
            std::vector<LanePoint> thin{points.front()};
            for (std::size_t i = 1; i + 1 < points.size(); ++i)
            {
                const LanePoint& a = thin.back();
                const LanePoint& b = points[i + 1];
                const double farEnd = b.position - a.position;
                const double line = farEnd > 0.0 ? a.value + (b.value - a.value) * (points[i].position - a.position) / farEnd : a.value;
                if (std::abs(points[i].value - line) > limit) thin.push_back(points[i]);
            }
            thin.push_back(points.back());
            points = std::move(thin);
        }
    }

    double m_defaultValue;
    double m_value;
    double m_motion;
    double m_position = 0.0;
    bool m_hasValue = false;
    std::vector<LanePoint> m_points;
};

/// Was fuer alle Stimmen eines Kanals gilt.
struct ChannelPerformance
{
    Contour sustain{0.0, 0.0};
    Contour sostenuto{0.0, 0.0};
    Contour expression{1.0, 0.0};
    Contour pitch{0.0, 0.0};
    Contour unaCorda{0.0, 0.0};  ///< Stufe 35f (ME4 a): 67 ab 64 getreten
    int unaPresses = 0;           ///< so oft wird Una corda getreten
    int volume = kVolumeDefault;  ///< der hoechste Wert, der ab der ersten Note gilt
    double pan = 0.0;
    std::vector<std::pair<double, double>> pedalDown;  ///< Sustain getreten: von, bis (Schritte)
};

ChannelPerformance performanceOf(const MidiChannel& channel, const Grid& grid, std::int64_t firstNote)
{
    ChannelPerformance performance;
    const double motion = kMotionBeats * grid.stepsPerBeat;
    performance.expression = Contour(1.0, motion);
    performance.pitch = Contour(0.0, motion);
    const auto step = [&grid](std::int64_t tick) { return static_cast<double>(tick) * grid.stepsPerTick; };

    // Ein Pedal mit nur zwei Werten ist ein Schalter (ab 64 getreten, so die Norm); mit mehr Werten ein halbes Pedal
    std::set<int> pedalValues;
    int volume = kVolumeDefault;
    int highest = -1;
    bool panIsSet = false;
    for (const MidiValue& w : channel.controllers)
    {
        if (w.number == kSustain) pedalValues.insert(w.value);
        if (w.number == kVolume)
        {
            if (w.tick > firstNote && highest < 0) highest = volume;
            volume = w.value;
            if (w.tick > firstNote) highest = std::max(highest, volume);
        }
        if (w.number == kPan && (!panIsSet || w.tick <= firstNote))
        {
            performance.pan = std::clamp((w.value - 64) / 63.0, -1.0, 1.0);
            panIsSet = true;
        }
    }
    performance.volume = highest < 0 ? volume : highest;

    const bool halfPedal = pedalValues.size() > 2;
    double pedal = 0.0;
    double pedalSince = 0.0;
    volume = kVolumeDefault;
    int expression = 127;
    bool unaDown = false;
    // Pitch bend range: RPN 0 ueber 101/100, dann der Wert ueber 6 (Halbtoene) und 38 (Cent)
    int rpnCoarse = 127;
    int rpnFine = 127;
    double range = 2.0;
    std::size_t nextBend = 0;
    const auto bendUntil = [&](std::int64_t tick)
    {
        for (; nextBend < channel.bend.size() && channel.bend[nextBend].tick < tick; ++nextBend)
        {
            const MidiValue& b = channel.bend[nextBend];
            performance.pitch.set(step(b.tick), std::clamp(b.value / 8192.0 * range, -kPitchSemitonesMax, kPitchSemitonesMax));
        }
    };
    for (const MidiValue& w : channel.controllers)
    {
        const double position = step(w.tick);
        switch (w.number)
        {
            case kSustain:
            {
                const double fresh = halfPedal ? w.value / 127.0 : w.value >= 64 ? 1.0 : 0.0;
                performance.sustain.set(position, fresh);
                if (pedal <= 0.0 && fresh > 0.0) pedalSince = position;
                if (pedal > 0.0 && fresh <= 0.0) performance.pedalDown.emplace_back(pedalSince, position);
                pedal = fresh;
                break;
            }
            case kSostenuto: performance.sostenuto.set(position, w.value >= 64 ? 1.0 : 0.0); break;
            case kSoft:
            {
                const bool pressed = w.value >= 64;
                if (pressed && !unaDown) ++performance.unaPresses;
                unaDown = pressed;
                performance.unaCorda.set(position, pressed ? 1.0 : 0.0);
                break;
            }
            case kVolume:
            case kExpression:
                (w.number == kVolume ? volume : expression) = w.value;
                // dieselbe Kurve wie die Expression des Loops: die Anteile multiplizieren sich
                performance.expression.set(
                    position, performance.volume > 0 ? std::min(1.0, static_cast<double>(volume) / performance.volume) * expression / 127.0 : 1.0);
                break;
            case kRpnCoarse: rpnCoarse = w.value; break;
            case kRpnFine: rpnFine = w.value; break;
            case kDataCoarse:
            case kDataFine:
                if (rpnCoarse != 0 || rpnFine != 0) break;
                bendUntil(w.tick);
                range = w.number == kDataCoarse ? w.value : std::floor(range) + w.value / 100.0;
                break;
            default: break;
        }
    }
    bendUntil(std::numeric_limits<std::int64_t>::max());
    if (pedal > 0.0) performance.pedalDown.emplace_back(pedalSince, std::numeric_limits<double>::infinity());
    return performance;
}

// --- Schlagzeug ------------------------------------------------------------------

/// Die Rolle einer Taste nach General MIDI; Percussion bekommt ihre Nummer spaeter, nach dem, was die Datei spielt.
Role roleOfKey(int height)
{
    const auto r = [](const char* art, int number = 1) { return Role{QString::fromLatin1(art), number}; };
    switch (height)
    {
        case 36: return r("kick");
        case 35: return r("kick", 2);
        case 38: return r("snare");
        case 40: return r("snare", 2);
        case 37: return r("rim");
        case 39: return r("clap");
        case 42: return r("hat");
        case 44: return r("hat", 2);
        case 46: return r("open hat");
        case 51: return r("ride");
        case 59: return r("ride", 2);
        case 53: return r("ride", 3);
        case 49: return r("crash");
        case 57: return r("crash", 2);
        case 55: return r("crash", 3);
        case 52: return r("crash", 4);
        case 41: return r("tom", 1);
        case 43: return r("tom", 2);
        case 45: return r("tom", 3);
        case 47: return r("tom", 4);
        case 48: return r("tom", 5);
        case 50: return r("tom", 6);
        default: return r("perc", 0);
    }
}

/// Die Rollen der gespielten Tasten, je Taste eine.
std::map<int, Role> rolesOf(const std::set<int>& keys)
{
    std::map<int, Role> out;
    int perc = 0;
    int toms = 0;
    for (const int height : keys)
    {
        Role role = roleOfKey(height);
        // Toms und Percussion der Reihe nach: ein Kit mit drei Toms soll drei verschiedene spielen, nicht dreimal das hoechste
        if (role.art == QLatin1String("perc")) role.number = ++perc;
        if (role.art == QLatin1String("tom")) role.number = ++toms;
        out.emplace(height, role);
    }
    return out;
}

/// Der Klang des Kits fuer eine Rolle — fehlt die Art, der einer verwandten.
const KitSound* soundFor(const DrumKit& kit, const Role& role)
{
    if (const KitSound* sound = kit.findFor(role)) return sound;
    static const std::map<QString, std::vector<QString>> related = [] {
        const auto l = [](std::initializer_list<const char*> kinds) {
            std::vector<QString> out;
            for (const char* art : kinds) out.push_back(QString::fromLatin1(art));
            return out;
        };
        return std::map<QString, std::vector<QString>>{
            {QStringLiteral("rim"), l({"clap", "snare"})},   {QStringLiteral("clap"), l({"snare"})},
            {QStringLiteral("hat"), l({"ride", "perc"})},    {QStringLiteral("open hat"), l({"hat", "ride", "perc"})},
            {QStringLiteral("ride"), l({"hat"})},            {QStringLiteral("crash"), l({"open hat", "ride", "hat"})},
            {QStringLiteral("tom"), l({"perc", "kick"})},    {QStringLiteral("perc"), l({"rim", "tom", "clap"})}};
    }();
    if (const auto matches = related.find(role.art); matches != related.end())
        for (const QString& art : matches->second)
            if (const KitSound* sound = kit.findFor({art, 1})) return sound;
    return nullptr;
}

struct Strike
{
    std::int64_t step = 0;
    std::size_t lane = 0;
    double loudness = 1.0;
};

struct Drums
{
    std::vector<Track> lanes;
    std::vector<Strike> beats;
    QString kit;
};

Drums drumsOf(const MidiVoice& voice, const QString& kitRef, const Grid& grid, MidiMessages& m)
{
    Drums out;
    DrumKit kit;
    holeKit(kitRef, kit);  // nicht gefunden: ein leeres — jeder Schlag wird als ohne Klang gemeldet
    out.kit = kitRef;
    std::set<int> keys;
    for (const MidiNote& note : voice.notes) keys.insert(note.height);
    const std::map<int, Role> roles = rolesOf(keys);

    // die Spuren in der Reihenfolge der Rollen, wie ein Kit sie anbietet
    std::vector<std::pair<int, Role>> ordered(roles.begin(), roles.end());
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        const auto place = [](const Role& r) { return std::pair(roleKinds().indexOf(r.art), r.number); };
        return place(a.second) < place(b.second);
    });
    std::map<int, std::size_t> trackOf;
    for (const auto& [height, role] : ordered)
    {
        const KitSound* sound = soundFor(kit, role);
        if (sound == nullptr) continue;
        Track lane = trackFromKitSound(*sound);
        lane.name = drumName(height);
        lane.role = roleText(role);
        if (const std::optional<Role> played = readRole(sound->role); played && played->art != role.art)
            m.rolesReplaced << QStringLiteral("%1 → %2").arg(lane.name, sound->role);
        trackOf.emplace(height, out.lanes.size());
        out.lanes.push_back(std::move(lane));
    }

    std::map<std::pair<std::int64_t, std::size_t>, double> placed;
    for (const MidiNote& note : voice.notes)
    {
        const auto lane = trackOf.find(note.height);
        if (lane == trackOf.end())
        {
            ++m.strikesWithoutSound;
            continue;
        }
        const double position = static_cast<double>(note.start) * grid.stepsPerTick;
        const auto step = static_cast<std::int64_t>(std::floor(position + 0.5));
        if (std::abs(position - static_cast<double>(step)) > kOnGrid) ++m.strikesShifted;
        const auto [place, fresh] = placed.try_emplace({step, lane->second}, volumeOf(note.strength));
        if (!fresh)
        {
            ++m.strikesMerged;
            place->second = std::max(place->second, volumeOf(note.strength));
        }
    }
    for (const auto& [place, loudness] : placed) out.beats.push_back({place.first, place.second, loudness});
    return out;
}

// --- Teilen ----------------------------------------------------------------------

/// Die Takte, an denen ein Muster beginnt, und zuletzt das Ende. Laenger als 64 Takte: geteilt wird dort, wo die wenigsten
/// Noten und Pedale ueber den Taktstrich reichen, frueh genug nach 32 Takten.
std::vector<int> parts(int bars, const std::vector<int>& crossing)
{
    std::vector<int> limits{0};
    while (bars - limits.back() > kBarsMax)
    {
        const int ab = limits.back();
        int best = ab + kBarsMax;
        for (int t = best - 1; t >= ab + kBarsMax / 2; --t)
            if (crossing[static_cast<std::size_t>(t)] < crossing[static_cast<std::size_t>(best)]) best = t;
        limits.push_back(best);
    }
    limits.push_back(bars);
    return limits;
}

/// Zaehlt je Taktstrich zwischen `von` und `bis` (Schritte) einen dazu.
void countCrossing(std::vector<int>& crossing, double from, double to, int stepsPerBar)
{
    const double last = static_cast<double>(crossing.size()) - 1.0;
    const int a = static_cast<int>(std::floor((from + kExact) / stepsPerBar)) + 1;
    const int b = static_cast<int>(std::min(last, std::ceil((to - kBeforeEnd) / stepsPerBar) - 1.0));
    for (int t = std::max(0, a); t <= b; ++t) ++crossing[static_cast<std::size_t>(t)];
}

QString freeName(const QString& request, QStringList& taken)
{
    QString name = request;
    for (int n = 2; taken.contains(name); ++n) name = QStringLiteral("%1 (%2)").arg(request).arg(n);
    taken << name;
    return name;
}

bool isDrums(const MidiVoice& voice)
{
    return voice.channel == kDrumChannel;
}

/// Das Tempo der Datei als Vorgabe und Spur; Wechsel sind Spruenge, wie die Datei sie schreibt.
void setTempo(Loop& loop, const MidiFile& file, const Grid& grid, MidiMessages& m)
{
    const auto bpmOf = [&](double quarter)
    {
        const double bpm = quarter * grid.beatsPerQuarter;
        if (bpm < kBpmMin || bpm > kBpmMax) m.tempoClamped = true;
        return std::clamp(bpm, kBpmMin, kBpmMax);
    };
    double now = bpmOf(!file.tempo.empty() && file.tempo.front().tick == 0 ? file.tempo.front().bpm : 120.0);
    loop.bpm = now;
    for (const MidiTempo& t : file.tempo)
    {
        if (t.tick > file.end) break;  // genau am Ende kann noch eine Note der Laenge 0 stehen
        const double bpm = bpmOf(t.bpm);
        if (t.tick == 0 || bpm == now) continue;
        const double position = static_cast<double>(t.tick) * grid.stepsPerTick;
        loop.tempo.push_back({position, now});
        loop.tempo.push_back({position, bpm});
        now = bpm;
    }
    if (loop.tempo.size() > static_cast<std::size_t>(kTimeLanePointsMax))
    {
        loop.tempo.resize(static_cast<std::size_t>(kTimeLanePointsMax));
        m.tempoClamped = true;
    }
}

}  // namespace

// --- Namen nach General MIDI -------------------------------------------------------

QString instrumentForProgram(int program)
{
    static constexpr std::array<const char*, 128> kInstruments{
        // Klaviere
        "grand_piano", "upright_piano", "electric_grand_piano", "honky_tonk_piano", "tine_electric_piano",
        "reed_electric_piano", "harpsichord", "clavinet",
        // Stabspiele
        "celesta", "glockenspiel", "celesta", "vibraphone", "marimba", "xylophone", "tubular_bells", "dulcimer",
        // Orgeln
        "organ", "house_organ", "organ", "organ", "harmonium", "accordion", "harmonica", "accordion",
        // Gitarren
        "classical_guitar", "guitar", "jazz_guitar", "clean_guitar", "muted_guitar", "overdrive_guitar", "overdrive_guitar",
        "overdrive_guitar",
        // Baesse
        "upright_bass", "finger_bass", "finger_bass", "round_bass", "slap_bass", "slap_bass", "bass", "acid_bass",
        // Streicher, Harfe, Pauken
        "violin", "violin", "strings", "strings", "strings", "pizzicato_violin", "concert_harp", "timpani",
        // Ensemble und Stimmen
        "strings", "strings", "strings", "warm_pad", "female_choir", "hum_pad", "vocal_lead", "chord_stab",
        // Blech
        "trumpet", "trombone", "trombone", "trumpet", "brass", "brass", "brass", "brass",
        // Rohrblatt
        "sax", "alto_sax", "sax", "sax", "sax", "sax", "sax", "sax",
        // Floeten
        "flute", "flute", "flute", "flute", "alto_flute", "shakuhachi", "flute", "alto_flute",
        // Synth lead
        "lead", "super_saw", "lead", "lead", "hoover", "vocal_lead", "fifth_pad", "lead",
        // Synth pad
        "warm_pad", "warm_pad", "trance_lead", "female_choir", "warm_pad", "warm_pad", "hum_pad", "warm_pad",
        // Synth effects
        "cascade", "fifth_pad", "bell", "angel_harp", "trance_pluck", "ghost", "cascade", "alien_choir",
        // aus aller Welt
        "oud", "ukulele", "koto", "koto", "kalimba", "harmonium", "violin", "sax",
        // Schlaginstrumente mit Tonhoehe
        "glockenspiel", "cowbell", "steel_drum", "clave", "bass_drum", "low_tom", "drum_tom", "reverse_swell",
        // Geraeusche
        "muted_guitar", "wind_voices", "ghost", "siren", "bell", "ghost", "drum_clap", "drum_snare"};
    if (program < 0 || program >= static_cast<int>(kInstruments.size())) return QStringLiteral("grand_piano");
    return QString::fromLatin1(kInstruments[static_cast<std::size_t>(program)]);
}

QString programName(int program)
{
    static constexpr std::array<const char*, 128> kNames{
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano", "Electric Piano 1",
        "Electric Piano 2", "Harpsichord", "Clavi", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
        "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
        "Reed Organ", "Accordion", "Harmonica", "Tango Accordion", "Acoustic Guitar (nylon)", "Acoustic Guitar (steel)",
        "Electric Guitar (jazz)", "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
        "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass", "Electric Bass (finger)", "Electric Bass (pick)",
        "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2", "Violin", "Viola", "Cello",
        "Contrabass", "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani", "String Ensemble 1",
        "String Ensemble 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice",
        "Orchestra Hit", "Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1",
        "Synth Brass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon",
        "Clarinet", "Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
        "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)", "Lead 4 (chiff)", "Lead 5 (charang)",
        "Lead 6 (voice)", "Lead 7 (fifths)", "Lead 8 (bass + lead)", "Pad 1 (new age)", "Pad 2 (warm)",
        "Pad 3 (polysynth)", "Pad 4 (choir)", "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)",
        "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)", "FX 5 (brightness)", "FX 6 (goblins)",
        "FX 7 (echoes)", "FX 8 (sci-fi)", "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bag Pipe", "Fiddle", "Shanai",
        "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
        "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause",
        "Gunshot"};
    if (program < 0 || program >= static_cast<int>(kNames.size())) return {};
    return QString::fromLatin1(kNames[static_cast<std::size_t>(program)]);
}

QString drumName(int height)
{
    static constexpr int kFirst = 35;
    static constexpr std::array<const char*, 47> kNames{
        "Kick 2", "Kick", "Side stick", "Snare", "Hand clap", "Snare 2", "Low floor tom", "Closed hat", "High floor tom",
        "Pedal hat", "Low tom", "Open hat", "Low mid tom", "High mid tom", "Crash", "High tom", "Ride", "China cymbal",
        "Ride bell", "Tambourine", "Splash cymbal", "Cowbell", "Crash 2", "Vibraslap", "Ride 2", "High bongo", "Low bongo",
        "Mute high conga", "Open high conga", "Low conga", "High timbale", "Low timbale", "High agogo", "Low agogo",
        "Cabasa", "Maracas", "Short whistle", "Long whistle", "Short guiro", "Long guiro", "Claves", "High wood block",
        "Low wood block", "Mute cuica", "Open cuica", "Mute triangle", "Open triangle"};
    if (height < kFirst || height >= kFirst + static_cast<int>(kNames.size())) return QStringLiteral("Drum %1").arg(height);
    return QString::fromLatin1(kNames[static_cast<std::size_t>(height - kFirst)]);
}

Role roleForKey(int height)
{
    return roleOfKey(height);
}

bool hasUnaCorda(const QString& instrument)
{
    Instrument fetched;
    if (instrument.isEmpty() || !holeInstrument(instrument, fetched)) return false;
    const std::vector<CoreSwitch> switchControl = coreSwitches(fetched);
    return std::any_of(switchControl.begin(), switchControl.end(),
                       [](const CoreSwitch& s) { return s.name == QLatin1String(kLaneUnaCorda); });
}

// --- Vorauswahl ----------------------------------------------------------------------

namespace
{

/// Der Rest des ersten Texts der Stimme mit diesem Vorsatz (ME4 a); leer = keiner.
QString textAfter(const MidiVoice& voice, std::string_view prefix)
{
    for (const std::string& text : voice.texts)
        if (text.starts_with(prefix))
            return QString::fromUtf8(text.data() + prefix.size(), static_cast<qsizetype>(text.size() - prefix.size())).trimmed();
    return {};
}

}  // namespace

int programOf(const MidiFile& file, const MidiVoice& voice)
{
    const MidiChannel* channel = file.findChannel(voice.port, voice.channel);
    if (channel == nullptr || channel->programme.empty() || voice.notes.empty()) return -1;
    int program = channel->programme.front().value;
    for (const MidiValue& p : channel->programme)
        if (p.tick <= voice.notes.front().start) program = p.value;
    return program;
}

QStringList voiceNames(const MidiFile& file)
{
    QStringList requests;
    for (const MidiVoice& voice : file.voices)
    {
        // in Format 0 ist der Name der einen Spur der des Stuecks, nicht der einer Stimme
        QString name = file.format == 0 ? QString() : QString::fromUtf8(voice.name.data(), static_cast<qsizetype>(voice.name.size()));
        if (name.isEmpty() && isDrums(voice)) name = QStringLiteral("Drums");
        if (name.isEmpty()) name = programName(programOf(file, voice));
        if (name.isEmpty()) name = QStringLiteral("Channel %1").arg(voice.channel + 1);
        requests << name;
    }
    QStringList names;
    for (qsizetype i = 0; i < requests.size(); ++i)
    {
        const bool multiple = requests.count(requests[i]) > 1;
        freeName(multiple ? QStringLiteral("%1 (ch %2)").arg(requests[i]).arg(file.voices[static_cast<std::size_t>(i)].channel + 1)
                            : requests[i],
                   names);
    }
    return names;
}

double gridShare(const MidiFile& file, int stepsPerBeat, int beatsPerBar)
{
    const Grid grid = gridOf(file, stepsPerBeat, beatsPerBar);
    const bool drumsOnly = std::all_of(file.voices.begin(), file.voices.end(), isDrums);
    std::size_t all = 0;
    std::size_t onGrid = 0;
    for (const MidiVoice& voice : file.voices)
    {
        if (isDrums(voice) && !drumsOnly) continue;
        for (const MidiNote& note : voice.notes)
        {
            const double position = static_cast<double>(note.start) * grid.stepsPerTick;
            ++all;
            if (std::abs(position - std::floor(position + 0.5)) <= kOnGrid) ++onGrid;
        }
    }
    return all == 0 ? 0.0 : static_cast<double>(onGrid) / static_cast<double>(all);
}

MidiOptions suggestion(const MidiFile& file)
{
    constexpr double kAlmostAll = 0.95;
    MidiOptions options;
    for (const int steps : {4, 3, 6, 8, 12, 16})
        if (gridShare(file, steps) >= kAlmostAll)
        {
            options.stepsPerBeat = steps;
            break;
        }
    for (const MidiVoice& voice : file.voices)
    {
        MidiSelection choice;
        if (!isDrums(voice))
        {
            // ME4 a: das Instrument, das der Text nennt, wenn es das gibt — sonst nach dem Programm
            const QString named = textAfter(voice, kTextInstrument);
            Instrument found;
            choice.instrument = !named.isEmpty() && holeInstrument(named, found) ? named
                                                                                     : instrumentForProgram(programOf(file, voice));
        }
        else if (const QString named = textAfter(voice, kTextKit); !named.isEmpty() && [&named] {
                     DrumKit kit;
                     return holeKit(named, kit);
                 }())
            choice.kit = named;  // ME4 a
        else
        {
            std::set<int> keys;
            for (const MidiNote& note : voice.notes) keys.insert(note.height);
            const std::map<int, Role> roles = rolesOf(keys);
            const auto hits = [&](const DrumKit& kit)
            {
                return std::count_if(voice.notes.begin(), voice.notes.end(),
                                     [&](const MidiNote& note) { return kit.findFor(roles.at(note.height)) != nullptr; });
            };
            // das Kit `classic`, solange es fast alles spielt; sonst das mit den meisten Treffern
            choice.kit = QStringLiteral("classic");
            DrumKit classic;
            std::ptrdiff_t best = holeKit(choice.kit, classic) ? hits(classic) : -1;
            if (static_cast<double>(best) < kAlmostAll * static_cast<double>(voice.notes.size()))
                for (const DrumKit& kit : bundledKits())
                    if (const std::ptrdiff_t number = hits(kit); number > best)
                    {
                        best = number;
                        choice.kit = kit.name;
                    }
        }
        options.voices.push_back(std::move(choice));
    }
    return options;
}

// --- Umsetzung -----------------------------------------------------------------------

MidiConversion alsLoop(const MidiFile& file, const MidiOptions& options, const QString& title)
{
    MidiConversion out;
    Loop& loop = out.loop;
    MidiMessages& m = out.messages;
    const Grid grid = gridOf(file, options.stepsPerBeat, options.beatsPerBar);
    const int perBar = grid.stepsPerBar();
    loop.beatsPerBar = grid.beatsPerBar;
    loop.stepsPerBeat = grid.stepsPerBeat;
    loop.tags.title = file.title.empty() ? title : QString::fromUtf8(file.title.data(), static_cast<qsizetype>(file.title.size()));
    m.timeSignatureReplaced = grid.replaced;
    for (std::size_t i = 1; i < file.timeSignatures.size(); ++i)
        if (file.timeSignatures[i].tick < file.end && (file.timeSignatures[i].numerator != file.timeSignatures[i - 1].numerator ||
                                                    file.timeSignatures[i].denominator != file.timeSignatures[i - 1].denominator))
            ++m.timeSignatureChanges;
    setTempo(loop, file, grid, m);

    struct Work
    {
        QString name;
        std::vector<Sound> sounds;
        std::optional<Drums> drums;
        const MidiSelection* choice = nullptr;
        const ChannelPerformance* performance = nullptr;
        bool unaCorda = false;  ///< die Spur `unaCorda` mitnehmen (ME4 a)
    };
    const QStringList names = voiceNames(file);
    std::vector<Work> workItems;
    std::map<std::pair<int, int>, ChannelPerformance> performances;
    std::map<QString, bool> unaByInstrument;                 // je Instrument einmal nachgesehen
    std::set<std::pair<int, int>> unaReported;      // je Kanal einmal gemeldet
    double end = 0.0;
    for (std::size_t i = 0; i < file.voices.size() && i < options.voices.size(); ++i)
    {
        const MidiVoice& voice = file.voices[i];
        if (!options.voices[i].an) continue;
        Work a;
        a.name = names[static_cast<qsizetype>(i)];
        a.choice = &options.voices[i];
        const std::pair place(voice.port, voice.channel);
        const MidiChannel* channel = file.findChannel(voice.port, voice.channel);
        if (!performances.contains(place))
        {
            const MidiChannel empty;
            std::int64_t firstNote = voice.notes.front().start;
            for (const MidiVoice& other : file.voices)
                if (other.port == voice.port && other.channel == voice.channel)
                    firstNote = std::min(firstNote, other.notes.front().start);
            performances.emplace(place, performanceOf(channel != nullptr ? *channel : empty, grid, firstNote));
            if (channel != nullptr)
            {
                int program = programOf(file, voice);
                for (const MidiValue& p : channel->programme)
                    if (p.tick > firstNote && p.value != program)
                    {
                        ++m.programChanges;
                        program = p.value;
                    }
            }
        }
        a.performance = &performances.at(place);
        // Stufe 35f (ME4 a): Una corda auf die Spur, wo das Instrument sie kennt — sonst gemeldet, je Kanal einmal
        if (a.performance->unaPresses > 0)
        {
            const auto knows = [&unaByInstrument](const QString& instrument) {
                const auto [entry, fresh] = unaByInstrument.try_emplace(instrument, false);
                if (fresh) entry->second = hasUnaCorda(instrument);
                return entry->second;
            };
            if (!isDrums(voice) && knows(a.choice->instrument))
                a.unaCorda = true;
            else if (unaReported.insert(place).second)
                m.softPedal += a.performance->unaPresses;
        }
        if (channel != nullptr && std::any_of(channel->controllers.begin(), channel->controllers.end(),
                                            [](const MidiValue& w) { return w.number == kModulation && w.value > 0; }))
            ++m.modulation;
        if (isDrums(voice))
        {
            a.drums = drumsOf(voice, a.choice->kit, grid, m);
            if (!a.drums->beats.empty()) end = std::max(end, static_cast<double>(a.drums->beats.back().step) + 1.0);
        }
        else
        {
            a.sounds = soundsOf(voice, grid, options.snap, m);
            for (const Sound& k : a.sounds) end = std::max(end, k.end);
        }
        workItems.push_back(std::move(a));
    }

    const int bars = std::max(1, static_cast<int>(std::ceil(end / perBar - kExact)));
    std::vector<int> crossing(static_cast<std::size_t>(bars) + 1, 0);
    if (bars > kBarsMax)
    {
        for (const Work& a : workItems)
            for (const Sound& k : a.sounds) countCrossing(crossing, k.start, k.end, perBar);
        for (const auto& [place, performance] : performances)
            for (const auto& [from, to] : performance.pedalDown) countCrossing(crossing, from, to, perBar);
    }
    const std::vector<int> limits = parts(bars, crossing);

    int loudest = 0;
    for (const Work& a : workItems) loudest = std::max(loudest, a.performance->volume);
    QStringList patternNames;
    for (Work& a : workItems)
    {
        Channel channel;
        channel.name = a.name;
        // der lauteste Kanal steht auf 0 dB, die anderen im Abstand der Datei darunter
        if (loudest > 0)
            channel.gainDb = a.performance->volume > 0 ? std::max(kChannelGainMinDb, 40.0 * std::log10(static_cast<double>(a.performance->volume) / loudest))
                                               : kChannelGainMinDb;
        for (std::size_t part = 0; part + 1 < limits.size(); ++part)
        {
            const double from = static_cast<double>(limits[part]) * perBar;
            const double to = static_cast<double>(limits[part + 1]) * perBar;
            Pattern pattern;
            pattern.bars = limits[part + 1] - limits[part];
            bool empty = true;
            if (a.drums)
            {
                pattern.art = PatternKind::Drumkit;
                pattern.kit = a.drums->kit;
                pattern.lanes = a.drums->lanes;
                pattern.rows.assign(pattern.lanes.size(), std::vector<double>(static_cast<std::size_t>(pattern.bars) * static_cast<std::size_t>(perBar), 0.0));
                for (const Strike& s : a.drums->beats)
                {
                    const auto position = static_cast<double>(s.step);
                    if (position < from || position >= to) continue;
                    pattern.rows[s.lane][static_cast<std::size_t>(position - from)] = s.loudness;
                    empty = false;
                }
            }
            else
            {
                pattern.art = PatternKind::Instrument;
                pattern.instrument = a.choice->instrument;
                pattern.pan = a.performance->pan;
                pattern.strum.spreadMs = 0.0;  // die Datei sagt selbst, wann jede Saite klingt
                for (const Sound& k : a.sounds)
                {
                    // ein Rest unter der Rechengenauigkeit vor dem Taktstrich gehoert schon in das naechste Muster
                    if (k.start < from - kExact || k.start >= to - kExact) continue;
                    if (k.end > to + kBeforeEnd) ++m.shortened;
                    pattern.notes.push_back(alsNote({std::max(k.start, from), k.end, k.height, k.loudness}, from, to, 0));
                    empty = false;
                }
                pattern.timeLanes.from(ControlLane::Sustain) = a.performance->sustain.excerpt(from, to);
                pattern.timeLanes.from(ControlLane::Sostenuto) = a.performance->sostenuto.excerpt(from, to);
                pattern.timeLanes.from(ControlLane::Expression) = a.performance->expression.excerpt(from, to);
                pattern.timeLanes.from(ControlLane::Pitch) = a.performance->pitch.excerpt(from, to);
                if (a.unaCorda)
                    if (std::vector<LanePoint> points = a.performance->unaCorda.excerpt(from, to); !points.empty())
                        pattern.timeLanes.switchControl.push_back({QString::fromLatin1(kLaneUnaCorda), std::move(points)});
            }
            if (empty) continue;
            pattern.name = freeName(limits.size() > 2 ? QStringLiteral("%1 %2").arg(a.name).arg(part + 1) : a.name, patternNames);
            channel.clips.emplace_back(pattern.name, limits[part], 1);
            loop.pattern.push_back(std::move(pattern));
        }
        if (!channel.clips.empty()) loop.channels.push_back(std::move(channel));
    }
    loop.sanitize();
    return out;
}

MidiPreview preview(const MidiFile& file, const MidiOptions& options, std::size_t voice, int bars, std::optional<double> bpm)
{
    constexpr double kReleaseTailMs = 600.0;
    MidiPreview out;
    if (voice >= file.voices.size() || voice >= options.voices.size()) return out;
    MidiOptions only = options;
    for (std::size_t i = 0; i < only.voices.size(); ++i) only.voices[i].an = i == voice;
    // die ganze Stimme umsetzen und dann kuerzen: so klingt jeder Ton, wie er im Loop klaenge
    Loop loop = alsLoop(file, only).loop;
    if (loop.channels.empty()) return out;
    if (bpm)
    {
        loop.bpm = *bpm;
        loop.tempo.clear();
    }
    const int perBar = loop.stepsPerBar();
    const std::vector<LoopClip> clips = loop.channels[0].clips;  // alsLoop legt jedes Muster genau einmal
    std::int64_t first = std::numeric_limits<std::int64_t>::max();
    for (const LoopClip& clip : clips)
    {
        const Pattern* m = loop.findPattern(clip.pattern);
        if (m == nullptr) continue;
        const std::int64_t start = static_cast<std::int64_t>(clip.startBar) * perBar;
        for (const Note& n : m->notes) first = std::min(first, start + n.step);
        for (const std::vector<double>& row : m->rows)
            for (std::size_t s = 0; s < row.size(); ++s)
                if (row[s] > 0.0)
                {
                    first = std::min(first, start + static_cast<std::int64_t>(s));
                    break;
                }
    }
    if (first == std::numeric_limits<std::int64_t>::max()) return out;
    const std::int64_t from = first / perBar * perBar;
    const std::int64_t to = from + static_cast<std::int64_t>(std::max(1, bars)) * perBar;
    for (const LoopClip& clip : clips)
    {
        const auto m = std::find_if(loop.pattern.begin(), loop.pattern.end(), [&clip](const Pattern& x) { return x.name == clip.pattern; });
        if (m == loop.pattern.end()) continue;
        const std::int64_t start = static_cast<std::int64_t>(clip.startBar) * perBar;
        std::erase_if(m->notes, [&](const Note& n) { return start + n.step >= to; });
        for (Note& n : m->notes)
            if (start + n.step + n.length > to)
            {
                n.length = static_cast<int>(to - start) - n.step;
                n.endOffset = 0.0;
            }
        for (std::vector<double>& row : m->rows)
            for (std::size_t s = 0; s < row.size(); ++s)
                if (start + static_cast<std::int64_t>(s) >= to) row[s] = 0.0;
    }
    // zwei leere Takte danach: im Ausklang beginnt der Loop nicht von vorn
    Pattern still;
    still.name = QStringLiteral("(silence)");
    still.bars = 2;
    still.art = PatternKind::Instrument;
    still.instrument = QStringLiteral("grand_piano");
    Channel channel;
    channel.name = still.name;
    channel.clips.emplace_back(still.name, loop.passBars(), 1);
    loop.pattern.push_back(std::move(still));
    loop.channels.push_back(std::move(channel));
    loop.sanitize();
    const TempoMap axis = loop.timeline();
    out.startStep = static_cast<int>(from);
    out.durationMs = axis.msAt(static_cast<double>(to)) - axis.msAt(static_cast<double>(from)) + kReleaseTailMs;
    out.loop = std::move(loop);
    return out;
}

int insertTracks(Loop& target, const Loop& part, int bar)
{
    if (part.beatsPerBar != target.beatsPerBar || part.stepsPerBeat != target.stepsPerBeat) return 0;
    int number = 0;
    for (const Channel& channel : part.channels)
    {
        // eine Spur wie aus einer `.lvtrack`: ein Kanal und die Muster, die er nennt
        Loop lane = part;
        lane.channels = {channel};
        for (LoopClip& clip : lane.channels[0].clips) clip.startBar += std::max(0, bar);
        std::erase_if(lane.pattern, [&channel](const Pattern& m) {
            return std::none_of(channel.clips.begin(), channel.clips.end(), [&m](const LoopClip& c) { return c.pattern == m.name; });
        });
        // die Datei bringt ihre Zeiten mit: der Swing des Loops soll sie nicht noch einmal verschieben
        for (Pattern& m : lane.pattern) m.swingOffset = -target.swing;
        if (insertInto(target, std::move(lane), ExchangeKind::Lane).channel >= 0) ++number;
    }
    return number;
}

}  // namespace lumi::loop::midi
