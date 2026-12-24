/**
 * @file Bearbeiten.cpp
 * @brief Composer: Clips verschieben, an den Kanten ziehen, loeschen (Stufe C3a)
 */

#include "composer/Editing.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <vector>

namespace lumi::composer
{

namespace
{
using Clips = std::vector<VisualClip>;

/// Der Kanal und sein Clip — nullptr, wenn es einen davon nicht gibt.
Clips* clipsOf(Composition& composition, int channel, int clip)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return nullptr;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return nullptr;
    return &k.clips;
}

void moveBy(VisualClip& clip, std::int64_t delta)
{
    clip.startMs += delta;
    clip.endMs += delta;
}

/// Anhalten: der Start, der `wunsch` am naechsten liegt und an dem ein Clip
/// der Laenge `dauer` zwischen die anderen passt. Hinter dem letzten ist immer Platz.
std::int64_t nearestSlot(const Clips& other, std::int64_t request, std::int64_t duration)
{
    std::int64_t best = -1;
    std::int64_t distance = std::numeric_limits<std::int64_t>::max();
    const auto check = [&](std::int64_t from, std::int64_t to) {
        if (to - from < duration) return;
        const std::int64_t slot = std::clamp(request, from, to - duration);
        const std::int64_t a = std::llabs(slot - request);
        if (a < distance)
        {
            distance = a;
            best = slot;
        }
    };
    std::int64_t free = 0;
    for (const VisualClip& o : other)
    {
        check(free, o.startMs);
        free = std::max(free, o.endMs);
    }
    const std::int64_t back = std::max(request, free);
    if (best < 0 || std::llabs(back - request) < distance) best = back;
    return best;
}

/// Kuerzen: alles, was in [von, bis) liegt, weicht. Von einem Clip, der den
/// Bereich ganz umschliesst, bleibt der vordere Teil.
void shorten(Clips& other, std::int64_t from, std::int64_t to)
{
    for (VisualClip& o : other)
    {
        if (o.endMs <= from || o.startMs >= to) continue;
        if (o.startMs < from)
            setLimits(o, o.startMs, from);
        else if (o.endMs > to)
            setLimits(o, to, o.endMs);
        else
            o.endMs = o.startMs;  // ganz ueberdeckt
    }
    other.erase(std::remove_if(other.begin(), other.end(),
                                [](const VisualClip& o) { return o.durationMs() < kMinClipMs; }),
                 other.end());
}

/// Schieben nach links: die ersten `n` Clips liegen links der Kante `grenze`
/// und weichen ihr aus. Liefert, um wie viel die Kante nach rechts ruecken
/// muss, weil am Anfang der Zeitachse kein Platz mehr war.
std::int64_t pushLeft(Clips& other, int n, std::int64_t limit)
{
    int pushed = 0;
    for (int i = n - 1; i >= 0; --i)
    {
        VisualClip& o = other[static_cast<std::size_t>(i)];
        if (o.endMs <= limit) break;
        moveBy(o, limit - o.endMs);
        limit = o.startMs;
        ++pushed;
    }
    if (pushed == 0) return 0;
    const std::int64_t front = other[static_cast<std::size_t>(n - pushed)].startMs;
    if (front >= 0) return 0;
    for (int i = n - pushed; i < n; ++i) moveBy(other[static_cast<std::size_t>(i)], -front);
    return -front;
}

/// Schieben nach rechts: die Clips ab Platz `n` weichen der Kante `grenze` aus.
void pushRight(Clips& other, int n, std::int64_t limit)
{
    for (int i = n; i < static_cast<int>(other.size()); ++i)
    {
        VisualClip& o = other[static_cast<std::size_t>(i)];
        if (o.startMs >= limit) break;
        moveBy(o, limit - o.startMs);
        limit = o.endMs;
    }
}

/// Den bearbeiteten Clip wieder einsortieren; liefert seinen Platz.
int insertInto(Clips& other, VisualClip self)
{
    const auto place = std::find_if(other.begin(), other.end(), [&self](const VisualClip& o) {
        return o.startMs >= self.startMs;
    });
    const int slot = static_cast<int>(place - other.begin());
    other.insert(place, std::move(self));
    return slot;
}

/// Den Clip `ich` (nicht in `andere`) an `start` legen, nach der Regel
/// `stoss`. `links` = wie viele der anderen fuer das Schieben links von ihm
/// liegen; -1 = aus der Lage bestimmen (die, deren Mitte vor seiner liegt).
int placeClip(Clips& other, VisualClip self, std::int64_t start, Collision impulse, int left)
{
    const std::int64_t duration = self.durationMs();
    if (left < 0)
    {
        left = 0;
        for (const VisualClip& o : other)
            if (o.startMs + o.endMs < 2 * start + duration) ++left;
    }
    switch (impulse)
    {
        case Collision::Hold:
            start = nearestSlot(other, start, duration);
            break;
        case Collision::Shorten:
            shorten(other, start, start + duration);
            break;
        case Collision::Move:
            start += pushLeft(other, left, start);
            pushRight(other, left, start + duration);
            break;
    }
    self.startMs = start;
    self.endMs = start + duration;
    return insertInto(other, std::move(self));
}

/// Eine gesetzte Laenge waechst mit, wenn ein Clip ueber sie hinausragt.
void adjustLength(Composition& composition)
{
    if (composition.lengthMs <= 0) return;
    for (const Channel& k : composition.channels)
        for (const VisualClip& c : k.clips)
            composition.lengthMs = std::max(composition.lengthMs, c.endMs);
}
}  // namespace

void setLimits(VisualClip& clip, std::int64_t startMs, std::int64_t endMs)
{
    // Die Blenden haengen an ihren Kanten, die Stuecke an ihrem Anteil — und
    // alle behalten ihre eingestellte Weite (Entscheid Patrik S96). Was nicht
    // mehr Platz hat, staucht `VisualClip::verteilung` beim Rechnen.
    // Ton: wird vorn etwas weggenommen, beginnt der Song entsprechend spaeter —
    // was bleibt, ist an derselben Stelle zu hoeren. (Am Bild zaehlt der
    // Einsatz nicht; `richte` und die Datei kennen ihn dort nicht.)
    clip.onsetMs = std::max<std::int64_t>(0, clip.onsetMs + (startMs - clip.startMs));
    clip.startMs = startMs;
    clip.endMs = startMs + std::max<std::int64_t>(0, endMs - startMs);
}

int moveClip(Composition& composition, int channel, int clip, std::int64_t newStartMs,
                   Collision impulse)
{
    return shiftClip(composition, channel, clip, channel, newStartMs, impulse);
}

int shiftClip(Composition& composition, int fromChannel, int clip, int toChannel,
                 std::int64_t newStartMs, Collision impulse)
{
    Clips* source = clipsOf(composition, fromChannel, clip);
    if (source == nullptr) return -1;
    // ein Clip wechselt nur in einen Kanal seiner Art: Bild zu Bild, Ton zu Ton
    if (toChannel < 0 || toChannel >= static_cast<int>(composition.channels.size()) ||
        composition.channels[static_cast<std::size_t>(toChannel)].art !=
            composition.channels[static_cast<std::size_t>(fromChannel)].art)
        return -1;
    VisualClip self = (*source)[static_cast<std::size_t>(clip)];
    source->erase(source->begin() + clip);
    Clips* clips = &composition.channels[static_cast<std::size_t>(toChannel)].clips;

    // Im eigenen Kanal liegen links die bisherigen Vorgaenger.
    const int slot = placeClip(*clips, std::move(self), std::max<std::int64_t>(0, newStartMs),
                                impulse, toChannel == fromChannel ? clip : -1);
    adjustLength(composition);
    return slot;
}

int dragEdge(Composition& composition, int channel, int clip, bool left, std::int64_t timeMs,
               Collision impulse)
{
    Clips* clips = clipsOf(composition, channel, clip);
    if (clips == nullptr) return -1;
    VisualClip self = (*clips)[static_cast<std::size_t>(clip)];
    clips->erase(clips->begin() + clip);
    // Ton: der Clip zeigt nie mehr, als der Song hat — nach vorn nicht vor den
    // Anfang des Songs, nach hinten nicht hinter seinen Schluss
    const bool tone = composition.channels[static_cast<std::size_t>(channel)].art == ChannelKind::Audio;
    if (tone)
    {
        if (left)
            timeMs = std::max(timeMs, self.startMs - self.onsetMs);
        else if (self.quellMs > 0)
            timeMs = std::min(timeMs, self.startMs + (self.quellMs - self.onsetMs));
    }

    if (left)
    {
        std::int64_t t = std::clamp<std::int64_t>(timeMs, 0, self.endMs - kMinClipMs);
        switch (impulse)
        {
            case Collision::Hold:
                if (clip > 0) t = std::max(t, (*clips)[static_cast<std::size_t>(clip - 1)].endMs);
                break;
            case Collision::Shorten:
                shorten(*clips, t, self.endMs);
                break;
            case Collision::Move:
                t += pushLeft(*clips, clip, t);
                t = std::min(t, self.endMs - kMinClipMs);
                break;
        }
        setLimits(self, t, self.endMs);
    }
    else
    {
        std::int64_t t = std::max(timeMs, self.startMs + kMinClipMs);
        switch (impulse)
        {
            case Collision::Hold:
                if (clip < static_cast<int>(clips->size()))
                    t = std::min(t, (*clips)[static_cast<std::size_t>(clip)].startMs);
                break;
            case Collision::Shorten:
                shorten(*clips, self.startMs, t);
                break;
            case Collision::Move:
                pushRight(*clips, clip, t);
                break;
        }
        setLimits(self, self.startMs, t);
    }
    const int slot = insertInto(*clips, std::move(self));
    adjustLength(composition);
    return slot;
}

bool deleteClip(Composition& composition, int channel, int clip)
{
    Clips* clips = clipsOf(composition, channel, clip);
    if (clips == nullptr) return false;
    clips->erase(clips->begin() + clip);
    return true;
}

namespace
{
/// Einen neuen Clip in einen Kanal der Art `art` legen — der gemeinsame Weg
/// fuer Presets und Songs.
int insert(Composition& composition, int channel, ChannelKind art, const QString& file,
             std::int64_t startMs, std::int64_t durationMs, std::int64_t quellMs, Collision impulse);
}  // namespace

int insertClip(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t durationMs, Collision impulse)
{
    return insert(composition, channel, ChannelKind::Visual, file, startMs, durationMs, 0, impulse);
}

int insertSong(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t songMs, Collision impulse)
{
    // ohne bekannte Laenge: so lang wie ein neuer Bild-Clip. Ein Loop ist zu
    // Beginn einen Durchlauf lang (`songMs`) und laesst sich beliebig laenger
    // ziehen: er traegt keine Song-Laenge.
    return insert(composition, channel, ChannelKind::Audio, file, startMs, songMs > 0 ? songMs : kNewClipMs,
                    isLoop(file) ? 0 : std::max<std::int64_t>(0, songMs), impulse);
}

namespace
{
int insert(Composition& composition, int channel, ChannelKind art, const QString& file,
             std::int64_t startMs, std::int64_t durationMs, std::int64_t quellMs, Collision impulse)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return -1;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (k.art != art) return -1;

    std::int64_t start = std::max<std::int64_t>(0, startMs);
    std::int64_t duration = std::max(durationMs, kMinClipMs);
    if (impulse == Collision::Hold)
    {
        // Faellt der Clip in freie Flaeche, reicht er hoechstens bis zum naechsten Clip.
        bool free = true;
        std::int64_t next = std::numeric_limits<std::int64_t>::max();
        for (const VisualClip& o : k.clips)
        {
            if (o.startMs <= start && start < o.endMs) free = false;
            if (o.startMs > start) next = std::min(next, o.startMs);
        }
        if (free && next - start >= kMinClipMs) duration = std::min(duration, next - start);
    }
    VisualClip fresh;
    fresh.file = file;
    fresh.startMs = start;
    fresh.endMs = start + duration;
    fresh.quellMs = quellMs;
    const int slot = placeClip(k.clips, std::move(fresh), start, impulse, -1);
    adjustLength(composition);
    return slot;
}
}  // namespace

int insertCopy(Composition& composition, int channel, ChannelKind art, const Clip& templateValue,
                  std::int64_t startMs, Collision impulse)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return -1;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (k.art != art) return -1;
    // Blenden haengen an den Kanten, Stuecke an ihrem Anteil, der Einsatz am
    // Song: alles zieht mit dem Clip um, wenn nur Start und Ende wandern.
    Clip fresh = templateValue;
    const std::int64_t duration = std::max(templateValue.durationMs(), kMinClipMs);
    const std::int64_t start = std::max<std::int64_t>(0, startMs);
    fresh.startMs = start;
    fresh.endMs = start + duration;
    const int slot = placeClip(k.clips, std::move(fresh), start, impulse, -1);
    adjustLength(composition);
    return slot;
}

int insertChannel(Composition& composition, const QString& name, ChannelKind art)
{
    Channel fresh;
    fresh.art = art;
    fresh.name = name;
    if (fresh.name.isEmpty())
    {
        // Bild-Kanaele heissen CH1, CH2 ...; Ton-Kanaele A1, A2 ...
        const QString pattern = art == ChannelKind::Audio ? QStringLiteral("A%1") : QStringLiteral("CH%1");
        for (int n = 1; fresh.name.isEmpty(); ++n)
        {
            const QString candidate = pattern.arg(n);
            const bool assign =
                std::any_of(composition.channels.begin(), composition.channels.end(),
                            [&candidate](const Channel& k) { return k.name == candidate; });
            if (!assign) fresh.name = candidate;
        }
    }
    // S100 (Entscheid Patrik K1 b): die naechste freie Farbe der Reihe seiner Art
    fresh.color = composition.freeColor(art);
    composition.channels.push_back(std::move(fresh));
    return static_cast<int>(composition.channels.size()) - 1;
}

bool deleteChannel(Composition& composition, int channel)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return false;
    composition.channels.erase(composition.channels.begin() + channel);
    return true;
}

bool moveChannel(Composition& composition, int from, int to)
{
    const int count = static_cast<int>(composition.channels.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) return false;
    auto& k = composition.channels;
    if (from < to)
        std::rotate(k.begin() + from, k.begin() + from + 1, k.begin() + to + 1);
    else
        std::rotate(k.begin() + to, k.begin() + from, k.begin() + from + 1);
    return true;
}

bool isSortedByKind(const Composition& composition, bool visualFirst)
{
    const ChannelKind first = visualFirst ? ChannelKind::Visual : ChannelKind::Audio;
    bool secondSeen = false;
    for (const Channel& k : composition.channels)
    {
        if (k.art != first)
            secondSeen = true;
        else if (secondSeen)
            return false;  // ein Kanal der ersten Art hinter einem der zweiten
    }
    return true;
}

std::vector<int> sortByKind(Composition& composition, bool visualFirst)
{
    if (isSortedByKind(composition, visualFirst)) return {};
    const ChannelKind first = visualFirst ? ChannelKind::Visual : ChannelKind::Audio;
    const int count = static_cast<int>(composition.channels.size());
    // die alten Plaetze in der neuen Reihenfolge — stabil: innerhalb der Art bleibt alles
    std::vector<int> order(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) order[static_cast<std::size_t>(i)] = i;
    std::stable_partition(order.begin(), order.end(), [&](int old) {
        return composition.channels[static_cast<std::size_t>(old)].art == first;
    });
    std::vector<Channel> fresh;
    fresh.reserve(composition.channels.size());
    std::vector<int> slot(static_cast<std::size_t>(count), -1);
    for (int n = 0; n < count; ++n)
    {
        const int old = order[static_cast<std::size_t>(n)];
        slot[static_cast<std::size_t>(old)] = n;
        fresh.push_back(std::move(composition.channels[static_cast<std::size_t>(old)]));
    }
    composition.channels = std::move(fresh);
    return slot;
}

int slotAfterMove(int channel, int from, int to)
{
    if (channel < 0 || from == to) return channel;
    if (channel == from) return to;
    if (from < to && channel > from && channel <= to) return channel - 1;
    if (to < from && channel >= to && channel < from) return channel + 1;
    return channel;
}

Composition newComposition()
{
    Composition k;
    (void)insertChannel(k);
    return k;
}

bool readFades(const VisualClip& clip, Fades& fades)
{
    fades = Fades{};
    // eine Form mit eigenen Punkten zeigt sich nicht als Kurvenform mit Anfassern
    if ((clip.in.durationMs > 0 && !simple(clip.in.form)) ||
        (clip.out.durationMs > 0 && !simple(clip.out.form)))
        return false;
    if (clip.in.durationMs > 0)
    {
        fades.fadeInMs = clip.in.durationMs;
        fades.fadeInShape = clip.in.form.points.front().form;
        fades.fadeInBezier = clip.in.form.points.front().bezier;
    }
    if (clip.out.durationMs > 0)
    {
        fades.fadeOutMs = clip.out.durationMs;
        fades.fadeOutShape = clip.out.form.points.front().form;
        fades.fadeOutBezier = clip.out.form.points.front().bezier;
    }
    return true;
}

void setFades(VisualClip& clip, const Fades& fades)
{
    clip.in = {std::max<std::int64_t>(0, fades.fadeInMs),
                simpleFade(fades.fadeInShape, fades.fadeInBezier)};
    clip.out = {std::max<std::int64_t>(0, fades.fadeOutMs),
                simpleFade(fades.fadeOutShape, fades.fadeOutBezier)};
}

void bakeLength(VisualClip& clip)
{
    const Distribution v = clip.distribution();
    const std::int64_t duration = clip.durationMs();
    if (v.in.compressed) clip.in.durationMs = v.in.extentMs();
    if (v.out.compressed) clip.out.durationMs = v.out.extentMs();
    for (std::size_t i = 0; i < clip.pieces.size(); ++i)
    {
        if (!v.pieces[i].compressed) continue;
        clip.pieces[i].extentMs = v.pieces[i].extentMs();
        if (duration > 0)
            clip.pieces[i].placement = static_cast<double>(v.pieces[i].fromMs + v.pieces[i].toMs) /
                                   (2.0 * static_cast<double>(duration));
    }
}

bool hasPart(const VisualClip& clip, Part part)
{
    switch (part.art)
    {
        case PartKind::In: return clip.in.durationMs > 0;
        case PartKind::Off: return clip.out.durationMs > 0;
        case PartKind::Segment:
            return part.piece >= 0 && part.piece < static_cast<int>(clip.pieces.size());
        case PartKind::None: break;
    }
    return false;
}

Area rangeOf(const VisualClip& clip, Part part)
{
    if (!hasPart(clip, part)) return {};
    const Distribution v = clip.distribution();
    if (part.art == PartKind::In) return v.in;
    if (part.art == PartKind::Off) return v.out;
    return v.pieces[static_cast<std::size_t>(part.piece)];
}

Part partAt(const VisualClip& clip, std::int64_t timeInClipMs)
{
    // dieselbe Reihenfolge wie `VisualClip::pegelBei`
    const Distribution v = clip.distribution();
    if (v.in.extentMs() > 0 && timeInClipMs < v.in.toMs) return {PartKind::In, -1};
    if (v.out.extentMs() > 0 && timeInClipMs >= v.out.fromMs) return {PartKind::Off, -1};
    for (int i = 0; i < static_cast<int>(v.pieces.size()); ++i)
    {
        const Area& b = v.pieces[static_cast<std::size_t>(i)];
        if (b.extentMs() > 0 && timeInClipMs >= b.fromMs && timeInClipMs < b.toMs)
            return {PartKind::Segment, i};
    }
    return {};
}

int insertSegment(VisualClip& clip, std::int64_t centerMs)
{
    const std::int64_t duration = std::max<std::int64_t>(1, clip.durationMs());
    ClipSegment fresh;
    fresh.placement = std::clamp(static_cast<double>(centerMs) / static_cast<double>(duration), 0.0, 1.0);
    fresh.extentMs = std::max<std::int64_t>(1, std::min(kNewSegmentMs, duration / 4));
    clip.pieces.push_back(std::move(fresh));
    return static_cast<int>(clip.pieces.size()) - 1;
}

bool deleteSegment(VisualClip& clip, int piece)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    clip.pieces.erase(clip.pieces.begin() + piece);
    return true;
}

Area clearanceOf(const VisualClip& clip, int piece)
{
    Area space{0, std::max<std::int64_t>(0, clip.durationMs()), false};
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return space;
    const Distribution v = clip.distribution();
    const Area& self = v.pieces[static_cast<std::size_t>(piece)];
    const std::int64_t center = self.fromMs + self.toMs;  // doppelt — zum Vergleichen genuegt es
    if (v.in.extentMs() > 0) space.fromMs = std::max(space.fromMs, v.in.toMs);
    if (v.out.extentMs() > 0) space.toMs = std::min(space.toMs, v.out.fromMs);
    for (int j = 0; j < static_cast<int>(v.pieces.size()); ++j)
    {
        if (j == piece) continue;
        const Area& b = v.pieces[static_cast<std::size_t>(j)];
        if (b.extentMs() <= 0) continue;
        const std::int64_t otherCenterTwice = b.fromMs + b.toMs;
        // bei gleicher Mitte entscheidet der Platz in der Liste — wie beim Verteilen
        if (otherCenterTwice < center || (otherCenterTwice == center && j < piece))
            space.fromMs = std::max(space.fromMs, b.toMs);
        else
            space.toMs = std::min(space.toMs, b.fromMs);
    }
    space.toMs = std::max(space.toMs, space.fromMs);
    return space;
}

bool moveSegment(VisualClip& clip, int piece, std::int64_t centerMs)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    bakeLength(clip);
    const std::int64_t duration = clip.durationMs();
    if (duration <= 0) return true;
    ClipSegment& s = clip.pieces[static_cast<std::size_t>(piece)];
    const Area space = clearanceOf(clip, piece);
    const std::int64_t front = s.extentMs / 2;  // wie `verteile` die Mitte teilt
    const std::int64_t back = s.extentMs - front;
    const std::int64_t center = space.extentMs() >= s.extentMs
                                   ? std::clamp(centerMs, space.fromMs + front, space.toMs - back)
                                   : (space.fromMs + space.toMs) / 2;
    s.placement = std::clamp(static_cast<double>(center) / static_cast<double>(duration), 0.0, 1.0);
    return true;
}

bool setSegmentExtent(VisualClip& clip, int piece, std::int64_t extentMs)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    bakeLength(clip);
    const Area self = clip.distribution().pieces[static_cast<std::size_t>(piece)];
    const Area space = clearanceOf(clip, piece);
    const std::int64_t center = (self.fromMs + self.toMs) / 2;
    // die Mitte bleibt: nach beiden Seiten gleich weit, bis an den naeheren Nachbarn
    const std::int64_t maximum = 2 * std::min(center - space.fromMs, space.toMs - center);
    ClipSegment& s = clip.pieces[static_cast<std::size_t>(piece)];
    s.extentMs = std::clamp(extentMs, kMinSegmentMs, std::max(kMinSegmentMs, maximum));
    // die Mitte, wie sie zu sehen ist (ein Stueck an der Kante war hineingerueckt)
    if (clip.durationMs() > 0)
        s.placement = std::clamp(static_cast<double>(center) / static_cast<double>(clip.durationMs()), 0.0, 1.0);
    return true;
}

const char* curveShapeName(CurveShape form)
{
    switch (form)
    {
        case CurveShape::Linear: return "Linear";
        case CurveShape::SCurve: return "S-curve";
        case CurveShape::EaseIn: return "Ease in";
        case CurveShape::EaseOut: return "Ease out";
        case CurveShape::Exponential: return "Exponential";
        case CurveShape::Hold: return "Hold";
        case CurveShape::Bezier: return "Bezier";
    }
    return "Linear";
}

bool same(const Composition& a, const Composition& b)
{
    return alsJson(a) == alsJson(b);
}

}  // namespace lumi::composer
