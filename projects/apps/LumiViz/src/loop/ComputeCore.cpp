/**
 * @file Rechenkern.cpp
 * @brief Loop: aus einem Loop und einer Stelle werden Abtastwerte
 */

#include "loop/ComputeCore.hpp"

#include "InstrumentCore/Strike.hpp"  // anschlagRest (Stufe 31b, seit S175 in der Bibliothek)
#include "loop/Noises.hpp"  // Loslassen und Pedal (S303)
#include "loop/SympatheticResonance.hpp"  // die Fenster des Mitschwingens (31e-2)
#include "loop/PedalPlan.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Piecewise.hpp"
#include "loop/WaveSound.hpp"

#include <QHash>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace lumi::loop
{

namespace
{

/// Die Stimme eines Wave-Musters in `stimmeVon`: keine Spur hat diese Nummer.
constexpr std::size_t kWaveVoice = std::numeric_limits<std::size_t>::max();

/// Die Kurve einer Spur ueber die Wiederholungen eines Clips (Stufe 28c-1): je
/// Durchlauf am Anfang der erste Wert, die Punkte, bis zur Naht der letzte.
Pieces overRepeats(const std::vector<LanePoint>& lane, double clipStep, double steps, int times,
                               const TempoMap& axis, int rate)
{
    Pieces pieces;
    if (lane.empty()) return pieces;
    // SPT-3: ohne Tempo-Spur `(clipSchritt + schritt) * schrittFrames`
    const auto frame = [&](double step) { return std::llround(axis.frameAt(clipStep + step, rate)); };
    for (int r = 0; r < times; ++r)
    {
        const double before = r * steps;
        pieces.emplace_back(frame(before), lane.front().value);
        for (const LanePoint& p : lane) pieces.emplace_back(frame(before + p.position), p.value);
        pieces.emplace_back(frame(before + steps), lane.back().value);
    }
    return pieces;
}

/// Die Kanaele, deren Steuersignal die Bausteine im Kanal `kanal` bekommen (Stufe 15l): nur
/// wirksame — der Clip nicht eingefroren (seine Effekte stecken in der Wellenform), seine
/// Effekte wirken, der Baustein ist an —, ohne Kreis (`steuerKanal`).
std::vector<int> namedChannels(const Loop& loop, std::size_t channel, const Frozen& frozen)
{
    std::vector<int> targets;
    for (const LoopClip& clip : loop.channels[channel].clips)
    {
        if (!clip.effectsActive() || frozen.contains({static_cast<int>(channel), clip.startBar})) continue;
        for (const ClipEffectBlock& effectBlock : clip.effects.series)
            if (effectBlockOn(effectBlock))
                if (const int target = controlChannel(loop, static_cast<int>(channel), effectBlock); target >= 0) targets.push_back(target);
    }
    return targets;
}

/// Die Abgriffe (Stufe 15l, WV5 a): ausgehend von den eingeschalteten Kanaelen jeder Kanal,
/// den ein wirksamer Baustein nennt, auch mittelbar — je einer, jeder hinter denen, deren
/// Signal er selbst braucht (ohne Kreis ist das immer moeglich). `abgriffVon` bekommt je
/// Kanal den Index oder -1.
std::vector<Tap> planTaps(const Loop& loop, const Frozen& frozen, std::vector<int>& tapOf)
{
    std::vector<Tap> taps;
    tapOf.assign(loop.channels.size(), -1);
    std::vector<bool> visited(loop.channels.size(), false);
    const auto visit = [&](const auto& self, std::size_t channel) -> void {
        for (const int target : namedChannels(loop, channel, frozen))
        {
            const auto z = static_cast<std::size_t>(target);
            if (visited[z]) continue;
            visited[z] = true;
            self(self, z);  // zuerst, was der genannte Kanal selbst braucht
            tapOf[z] = static_cast<int>(taps.size());
            taps.push_back(Tap{target, 0.0f, {}});
        }
    };
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        if (loop.channels[k].an) visit(visit, k);
    return taps;
}

}  // namespace

double Expression::value(std::int64_t frame) const
{
    const std::int64_t x = std::min(frame, end);
    PieceReader m(pattern);
    PieceReader c(clip);
    return m.at(x) * c.at(x);
}

Procedure plane(const Loop& loop, int rate, const InstrumentLookup& strings, const Frozen& frozen)
{
    Procedure procedure;
    procedure.rate = rate;
    procedure.soundNames = loop.soundNames(strings, frozen);
    procedure.bpm = loop.bpm;
    procedure.tempo = loop.tempo;
    procedure.stepsPerBeat = loop.stepsPerBeat;
    if (rate <= 0 || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return procedure;

    // SPT-3: die Stelle eines Schritts in Frames ueber die Tempoachse — ohne Tempo-Spur genau
    // `schritt * schrittFrames` mit `schrittFrames = rate * 60 / bpm / schritteJeSchlag`
    const TempoMap axis = loop.timeline();
    const auto frameAt = [&](double step) { return axis.frameAt(step, rate); };
    const auto stepFramesAt = [&](double step) { return axis.stepFramesAt(step, rate); };
    const double stepFrames = stepFramesAt(0.0);
    procedure.stepFrames = stepFrames;
    // Stufe 15a (RS1-1 a): der Swing je Muster — der des Loops mit dem Offset des Musters, in der
    // Laenge des Schritts an seiner Stelle
    const auto swingFramesAt = [&](const Pattern& m, double step) {
        return swingOf(loop, m) * 0.5 * stepFramesAt(step);
    };
    const int perBar = loop.stepsPerBar();
    QHash<QString, int> soundOf;
    for (int i = 0; i < procedure.soundNames.size(); ++i) soundOf.insert(procedure.soundNames[i], i);
    // Stufe 15l (WV5 a): die Kanaele, die ein Baustein als Steuersignal nennt
    std::vector<int> tapOf;
    procedure.taps = planTaps(loop, frozen, tapOf);

    for (std::size_t channelIndex = 0; channelIndex < loop.channels.size(); ++channelIndex)
    {
        const Channel& channel = loop.channels[channelIndex];
        // ein genannter Kanal klingt auch ausgeschaltet — nur als Steuersignal (vor dem Schalter)
        const int tap = tapOf[channelIndex];
        if (!channel.an && tap < 0) continue;
        // der Fader (Stufe 27e-1) und die Lautstaerke des Loops (Stufe 30, WX5 a): ohne
        // Effekte am Schlag, mit Effekten am Bus — nach den Effekten, wie an einem Mischpult.
        // In einem genannten Kanal traegt beides der Abgriff, nach dem Steuersignal (15l).
        const double fader = channel.gainFactor();
        const auto output = static_cast<float>(channel.an ? fader * loop.loudness : 0.0);
        if (tap >= 0) procedure.taps[static_cast<std::size_t>(tap)].factor = output;
        const double faderWithoutBus = tap < 0 ? fader : 1.0;
        const double loopWithoutBus = tap < 0 ? loop.loudness : 1.0;
        // je Kanal: (Muster, Spur) -> Stimme
        std::map<std::pair<const Pattern*, std::size_t>, std::size_t> voiceOf;
        // je Kanal: (Instrument-Muster, Ton) -> Stimme. Jeder Ton — Tonhoehe
        // und Dauer — ist eine eigene Stimme: ein Akkord klingt zusammen, und
        // nur derselbe Ton schneidet sich selbst ab.
        std::map<std::pair<const Pattern*, int>, std::size_t> toneVoiceOf;
        // die Toene der Saiteninstrumente je Vorkommen (Stufe 23b); leer ohne `saiten`
        const std::vector<ClipTones> stringTones = tonesInChannel(loop, channelIndex, strings);
        // 31e-2: je Clip, was ein Fenster des Mitschwingens am Schlag traegt (Lautstaerke, Bus, Expression, Abgriff)
        struct AtStrike
        {
            bool isSet = false;
            double loudness = 1.0;
            double pan = 0.0;
            int bus = -1;
            int expression = -1;
            int tap = -1;
        };
        std::vector<AtStrike> atStrike(channel.clips.size());
        for (std::size_t clipNr = 0; clipNr < channel.clips.size(); ++clipNr)
        {
            const LoopClip& clip = channel.clips[clipNr];
            const ClipTones& tonesOfClip = stringTones[clipNr];
            const Pattern* pattern = loop.findPattern(clip.pattern);
            if (pattern == nullptr) continue;
            // eingefroren (Stufe 30f): die Wellenform als ein Klang ab dem Anfang des Clips, mit
            // Fader und Lautstaerke des Loops (F3 a) — Effekte und Expression stecken in ihr
            if (const auto place = frozen.find({static_cast<int>(channelIndex), clip.startBar}); place != frozen.end())
            {
                Voice voice;
                voice.sound = soundOf.value(frozenSound(place->second), -1);
                voice.cuts = false;  // FV1 a
                Strike strike;
                strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar) * perBar));
                strike.left = static_cast<float>(faderWithoutBus * loopWithoutBus);
                strike.right = strike.left;
                strike.tap = tap;
                voice.strikes.push_back(strike);
                procedure.voices.push_back(std::move(voice));
                continue;
            }
            // ein Clip mit Effekten: seine Schlaege gehen in einen eigenen Bus —
            // nicht, wenn sein Schalter aus ist (E1 a): dann klingt er trocken
            int bus = -1;
            if (clip.effectsActive())
            {
                bus = static_cast<int>(procedure.buses.size());
                Bus fresh{static_cast<int>(channelIndex), clip.startBar, clip.effects,
                        tap < 0 ? static_cast<float>(fader * loop.loudness) : output};
                // Stufe 15l: je Baustein das Steuersignal, das er bekommt
                fresh.tap = tap;
                for (const ClipEffectBlock& effectBlock : clip.effects.series)
                {
                    const int target = effectBlockOn(effectBlock) ? controlChannel(loop, static_cast<int>(channelIndex), effectBlock) : -1;
                    fresh.controller.push_back(target >= 0 ? tapOf[static_cast<std::size_t>(target)] : -1);
                }
                if (std::all_of(fresh.controller.begin(), fresh.controller.end(), [](int s) { return s < 0; })) fresh.controller.clear();
                if (tap >= 0) procedure.taps[static_cast<std::size_t>(tap)].buses.push_back(bus);
                procedure.buses.push_back(std::move(fresh));
            }
            const double faderAtStrike = bus < 0 ? faderWithoutBus : 1.0;
            const double loopAtStrike = bus < 0 ? loopWithoutBus : 1.0;
            const int tapAtStrike = bus < 0 ? tap : -1;
            // Expression (Stufe 28c-1): die Spur des Musters und die Kurve am Clip — an einem
            // Drumkit nur die Kurve; ein Instrument mit Saiten traegt sie im Ton (28c-2b, SK12 a);
            // ein Wave-Muster (Stufe 15c) wie ein Instrument ohne Saiten
            // XB1 a (S296): ein Instrument mit dauernder Anregung (Blech, Zunge) traegt sie im Ton, als Staerke der Anregung
            int expression = -1;
            const bool inTone = pattern->art == PatternKind::Instrument && strings && expressionInTone(strings(pattern->instrument));
            if (tonesOfClip.empty() && !inTone)
            {
                static const std::vector<LanePoint> kNone;
                const std::vector<LanePoint>& lane = pattern->art == PatternKind::Instrument || pattern->art == PatternKind::Wave
                                                         ? pattern->timeLanes.from(ControlLane::Expression)
                                                         : kNone;
                if (!lane.empty() || !clip.expression.empty())
                {
                    const double steps = static_cast<double>(pattern->bars) * perBar;
                    const double clipStep = static_cast<double>(clip.startBar) * perBar;
                    const int times = std::max(1, clip.repeats);
                    Expression a;
                    a.pattern = overRepeats(lane, clipStep, steps, times, axis, rate);
                    for (const LanePoint& p : clip.expression)
                        a.clip.emplace_back(std::llround(frameAt((clip.startBar + p.position) * perBar)), p.value);
                    a.end = std::llround(frameAt(clipStep + times * steps));
                    expression = static_cast<int>(procedure.expressions.size());
                    procedure.expressions.push_back(std::move(a));
                }
            }
            atStrike[clipNr] = {true, loopAtStrike * faderAtStrike, pattern->pan, bus, expression, tapAtStrike};
            if (pattern->art == PatternKind::Wave)
            {
                // Stufe 15c (WV8 a): je Wiederholung ein Schlag am Anfang des Musters — ohne Swing,
                // ohne Panorama; die naechste Wiederholung schneidet die vorige ab (sie endet dort)
                if (pattern->wave.file.isEmpty()) continue;
                const auto loudness = static_cast<float>(loopAtStrike * faderAtStrike);
                if (!loop.tempo.empty())
                {
                    // SPT-3 (SPT3-1 a): je Wiederholung ihr eigener Klang — Lage, Laenge und Dehnung an ihrer
                    // Stelle; eine Stimme je Klang (sie enden am Ende ihrer Wiederholung)
                    for (int round = 0; round < clip.repeats; ++round)
                    {
                        const int sound = soundOf.value(waveSoundName(waveSoundOf(loop, *pattern, clip.startBar, round)), -1);
                        const auto [place, fresh] = toneVoiceOf.try_emplace({pattern, sound}, procedure.voices.size());
                        if (fresh)
                        {
                            Voice voice;
                            voice.sound = sound;
                            procedure.voices.push_back(std::move(voice));
                        }
                        Strike strike;
                        strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar + round * pattern->bars) * perBar));
                        strike.left = loudness;
                        strike.right = loudness;
                        strike.bus = bus;
                        strike.expression = expression;
                        strike.tap = tapAtStrike;
                        procedure.voices[place->second].strikes.push_back(strike);
                    }
                    continue;
                }
                const int sound = soundOf.value(waveSoundName(waveSoundOf(loop, *pattern)), -1);
                const auto [place, fresh] = voiceOf.try_emplace({pattern, kWaveVoice}, procedure.voices.size());
                if (fresh)
                {
                    Voice voice;
                    voice.sound = sound;
                    procedure.voices.push_back(std::move(voice));
                }
                for (int round = 0; round < clip.repeats; ++round)
                {
                    Strike strike;
                    strike.frame = std::llround(frameAt(static_cast<double>(clip.startBar + round * pattern->bars) * perBar));
                    strike.left = loudness;
                    strike.right = loudness;
                    strike.bus = bus;
                    strike.expression = expression;
                    strike.tap = tapAtStrike;
                    procedure.voices[place->second].strikes.push_back(strike);
                }
                continue;
            }
            if (pattern->art == PatternKind::Instrument)
            {
                if (pattern->muted) continue;
                const double patternVolume = pattern->loudness * loopAtStrike * faderAtStrike;
                // Stufe 31b (HK2 a): an einer Hammer-Saite traegt der Ton die Stufe, der Rest ist Pegel
                // GS-5-1: die ganze Auskunft — Stufe und die Schalter des Kerns gehoeren zum Namen des Tons
                const InstrumentInfo info = strings ? strings(pattern->instrument) : InstrumentInfo{};
                const bool hammer = info.velocityLevelInName;
                // S259: die Enden von *Let ring* an der Harfe einmal je Clip (sonst quadratisch in den Noten)
                const std::vector<double> harpEnds = harpEndsInClip(loop, *pattern, clip.repeats, info);
                const std::uint32_t reason = seedBaseOf(channel, clip);  // 34m-10d-1 (SA1 a)
                const std::vector<int> lungs = lungsInClip(loop, *pattern, clip, info);  // 34m-10f-3 (LV1 a)
                const std::vector<int> slurs = slursInPattern(loop, *pattern, info);  // 34m-10h-3
                for (int round = 0; round < clip.repeats; ++round)
                {
                    const std::int64_t stepBefore =
                        static_cast<std::int64_t>(clip.startBar + round * pattern->bars) * perBar;
                    for (std::size_t noteNr = 0; noteNr < pattern->notes.size(); ++noteNr)
                    {
                        const Note& note = pattern->notes[noteNr];
                        const PlannedTone* planned =
                            tonesOfClip.empty() ? nullptr : &tonesOfClip[static_cast<std::size_t>(round)][noteNr];
                        const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                        // Strum (Stufe 24b): eine Saite des Akkords schlaegt so viel spaeter an
                        const double strumFrames = planned == nullptr ? 0.0 : planned->offsetMs * rate / 1000.0;
                        // 31d-9 (N1 a): der Versatz des Anfangs in Bruchteilen eines Schritts; ohne ihn + 0
                        // SPT-3: Swing und Versatz in der Laenge des Schritts an der Stelle der Note
                        const double step = static_cast<double>(stepBefore + note.step);
                        const double position = frameAt(step) + (shifted ? swingFramesAt(*pattern, step) : 0.0) +
                                              strumFrames + note.startOffset * stepFramesAt(step);
                        const double loudness =
                            (hammer ? core_models::velocityRemainder(note.loudness, velocityLevelOfNote(note, true)) : note.loudness) * patternVolume;
                        const auto strum = [&](const QString& name) {
                            const int sound = soundOf.value(name, -1);
                            const auto [place, fresh] = toneVoiceOf.try_emplace({pattern, sound}, procedure.voices.size());
                            if (fresh)
                            {
                                Voice voice;
                                voice.sound = sound;
                                procedure.voices.push_back(std::move(voice));
                            }
                            Strike strike;
                            strike.frame = std::llround(position);
                            strike.left = static_cast<float>(loudness * std::min(1.0, 1.0 - pattern->pan));
                            strike.right = static_cast<float>(loudness * std::min(1.0, 1.0 + pattern->pan));
                            strike.bus = bus;
                            strike.expression = expression;
                            strike.tap = tapAtStrike;
                            procedure.voices[place->second].strikes.push_back(strike);
                        };
                        // ohne Saiten: so lange, wie die Pedale halten (Stufe 28b), mit Pitch und
                        // Vibrato (28c-1b) — ohne Spuren derselbe Name wie bis Stufe 27
                        if (planned == nullptr)
                        {
                            // 34m-10f-3: ohne Vorrat keiner; 34m-10h-3: gebundene geblasene Noten klingen im Ton ihres Kopfes
                            for (const ToneSpec& tone : tonesInClip(loop, *pattern, clip.repeats, round, noteNr, info, harpEnds,
                                                                    clip.startBar, reason, lungs, slurs, &clip))
                                strum(toneSound(tone));
                        }
                        else
                            strum(toneSound(*planned));
                        // Stufe 25c (S-L12 a): beim Kopf einer Kette die Saite ueber die ganze Kette
                        if (planned != nullptr)
                            for (const ToneSpec& extra : planned->extra) strum(toneSound(extra));
                    }
                }
                continue;
            }
            const int steps = pattern->bars * perBar;
            const std::size_t rows = std::min(pattern->rows.size(), pattern->lanes.size());
            for (int round = 0; round < clip.repeats; ++round)
            {
                const std::int64_t stepBefore =
                    static_cast<std::int64_t>(clip.startBar + round * pattern->bars) * perBar;
                for (std::size_t s = 0; s < rows; ++s)
                {
                    const Track& lane = pattern->lanes[s];
                    if (lane.muted) continue;
                    const std::vector<double>& row = pattern->rows[s];
                    const int count = std::min(steps, static_cast<int>(row.size()));
                    for (int i = 0; i < count; ++i)
                    {
                        const double value = row[static_cast<std::size_t>(i)];
                        if (value <= 0.0) continue;
                        const auto [place, fresh] = voiceOf.try_emplace({pattern, s}, procedure.voices.size());
                        if (fresh)
                        {
                            Voice voice;
                            voice.sound = static_cast<int>(procedure.soundNames.indexOf(lane.isPlaying()));
                            procedure.voices.push_back(std::move(voice));
                        }
                        const bool shifted = (i % loop.stepsPerBeat) % 2 == 1;
                        const double step = static_cast<double>(stepBefore + i);
                        const double position = frameAt(step) + (shifted ? swingFramesAt(*pattern, step) : 0.0);
                        const double loudness = value * lane.loudness * loopAtStrike * faderAtStrike;
                        Strike strike;
                        strike.frame = std::llround(position);
                        strike.left = static_cast<float>(loudness * std::min(1.0, 1.0 - lane.pan));
                        strike.right = static_cast<float>(loudness * std::min(1.0, 1.0 + lane.pan));
                        strike.bus = bus;
                        strike.expression = expression;
                        strike.tap = tapAtStrike;
                        procedure.voices[place->second].strikes.push_back(strike);
                    }
                }
            }
        }
        // S303 (GR2 a): die Geraeusche der Mechanik — je Klang eine Stimme, die sich nicht selbst schneidet. Was genau am Ende
        // des Durchlaufs liegt (die letzte Taste, das Pedal am Ende des Clips), schlaegt in dessen letztem Frame an und klingt
        // ueber die Naht
        std::map<QString, std::size_t> noiseVoice;
        const std::int64_t last = std::llround(frameAt(static_cast<double>(loop.passSteps()))) - 1;
        for (const PlannedNoise& g : noisesInChannel(loop, channelIndex, strings, frozen))
        {
            const AtStrike& c = atStrike[g.clip];
            if (!c.isSet) continue;
            const auto [place, fresh] = noiseVoice.try_emplace(g.name, procedure.voices.size());
            if (fresh)
            {
                Voice voice;
                voice.sound = soundOf.value(g.name, -1);
                voice.cuts = false;
                procedure.voices.push_back(std::move(voice));
            }
            Strike strike;
            strike.frame = std::clamp<std::int64_t>(std::llround(frameAt(g.step)), 0, std::max<std::int64_t>(0, last));
            strike.left = static_cast<float>(g.factor * c.loudness * std::min(1.0, 1.0 - c.pan));
            strike.right = static_cast<float>(g.factor * c.loudness * std::min(1.0, 1.0 + c.pan));
            strike.bus = c.bus;
            strike.expression = c.expression;
            strike.tap = c.tap;
            procedure.voices[place->second].strikes.push_back(strike);
        }
        // 31e-2 (MS1 a): die Fenster des Mitschwingens — je eines eine Stimme mit einem Schlag an seinem Anfang, die sich nicht
        // selbst schneidet (ihr Nachklang reicht in das naechste Fenster und ueber die Naht), mit dem Clip seines ersten Tons
        for (const PlannedSympatheticResonance& window : sympatheticResonanceInChannel(loop, channelIndex, strings, frozen))
        {
            const AtStrike& c = atStrike[window.clip];
            if (!c.isSet) continue;
            Voice voice;
            voice.sound = soundOf.value(window.name, -1);
            voice.cuts = false;
            Strike strike;
            strike.frame = std::llround(static_cast<double>(window.bar) * rate / core_models::hammer::kSympatheticRate);
            strike.left = static_cast<float>(c.loudness * std::min(1.0, 1.0 - c.pan));
            strike.right = static_cast<float>(c.loudness * std::min(1.0, 1.0 + c.pan));
            strike.bus = c.bus;
            strike.expression = c.expression;
            strike.tap = c.tap;
            voice.strikes.push_back(strike);
            procedure.voices.push_back(std::move(voice));
        }
    }
    procedure.passFrames = std::llround(frameAt(static_cast<double>(loop.passSteps())));
    return procedure;
}

void compute(const Procedure& procedure, const Sounds& sounds, std::int64_t from, int frames, float* out,
            float* const* busOutputs, float* const* tapOutputs)
{
    if (frames <= 0) return;
    std::fill(out, out + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    if (busOutputs != nullptr)
        for (std::size_t b = 0; b < procedure.buses.size(); ++b)
            std::fill(busOutputs[b], busOutputs[b] + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    if (tapOutputs != nullptr)
        for (std::size_t a = 0; a < procedure.taps.size(); ++a)
            std::fill(tapOutputs[a], tapOutputs[a] + 2 * static_cast<std::ptrdiff_t>(frames), 0.0f);
    const std::int64_t pass = procedure.passFrames;
    const std::int64_t to = from + frames;
    if (pass <= 0 || to <= 0) return;
    const std::int64_t ab = std::max<std::int64_t>(0, from);

    for (const Voice& voice : procedure.voices)
    {
        const std::vector<Strike>& strikes = voice.strikes;
        const auto count = static_cast<std::int64_t>(strikes.size());
        if (count == 0 || voice.sound < 0 || static_cast<std::size_t>(voice.sound) >= sounds.size()) continue;
        const Sound* found = sounds[static_cast<std::size_t>(voice.sound)].get();
        if (found == nullptr) continue;
        const Sound& soundOfVoice = *found;
        const std::int64_t length = soundOfVoice.frames();
        if (length == 0) continue;
        const float* sound = soundOfVoice.data.data();

        // Die Schlaege der Stimme ueber alle Durchlaeufe, durchgezaehlt ab 0.
        const auto startOf = [&](std::int64_t g) {
            return (g / count) * pass + strikes[static_cast<std::size_t>(g % count)].frame;
        };
        // Der letzte Schlag, der bei `ab` schon begonnen hat — und der davor:
        // er kann noch in seiner Schnitt-Blende klingen. Schneidet die Stimme sich
        // nicht (FV1 a), so weit zurueck, wie ihr Klang reicht.
        const std::int64_t round = ab / pass;
        std::int64_t g = 0;
        if (voice.cuts)
        {
            const auto after = std::upper_bound(strikes.begin(), strikes.end(), ab - round * pass,
                                                 [](std::int64_t position, const Strike& h) { return position < h.frame; });
            g = round * count + (after - strikes.begin()) - 2;
        }
        else
            g = (round - length / pass - 1) * count;
        g = std::max<std::int64_t>(0, g);

        for (;; ++g)
        {
            const std::int64_t start = startOf(g);
            if (start >= to) break;
            const std::int64_t next =
                voice.cuts ? startOf(g + 1) : std::numeric_limits<std::int64_t>::max();
            const std::int64_t end =
                voice.cuts ? std::min(start + length, next + kCutFrames) : start + length;
            const Strike& strike = strikes[static_cast<std::size_t>(g % count)];
            // auch die Schnitt-Blende eines Schlags bleibt in seinem Bus (oder Abgriff, 15l)
            float* target = out;
            // ohne Busse geht ein Schlag mit Effekten unbearbeitet nach `aus` — dann mit dem Fader;
            // ebenso ohne Abgriffe ein Schlag eines genannten Kanals
            float fader = 1.0f;
            if (strike.bus >= 0)
            {
                if (busOutputs != nullptr)
                    target = busOutputs[strike.bus];
                else
                    fader = procedure.buses[static_cast<std::size_t>(strike.bus)].factor;
            }
            else if (strike.tap >= 0)
            {
                if (tapOutputs != nullptr)
                    target = tapOutputs[strike.tap];
                else
                    fader = procedure.taps[static_cast<std::size_t>(strike.tap)].factor;
            }
            if (strike.expression < 0)
            {
                for (std::int64_t f = std::max(ab, start); f < std::min(to, end); ++f)
                {
                    const float fade =
                        f < next ? 1.0f : 1.0f - static_cast<float>(f - next) / kCutFrames;
                    const std::int64_t inSound = f - start;
                    const std::int64_t imBlock = f - from;
                    target[2 * imBlock] += sound[2 * inSound] * strike.left * fade * fader;
                    target[2 * imBlock + 1] += sound[2 * inSound + 1] * strike.right * fade * fader;
                }
                continue;
            }
            // Expression (Stufe 28c-1, SK9 a): der Pegel e² an der Stelle des Abtastwerts im
            // Durchlauf — hinter dem Ende des Clips der Wert dort
            const Expression& expression = procedure.expressions[static_cast<std::size_t>(strike.expression)];
            PieceReader pattern(expression.pattern);
            PieceReader clip(expression.clip);
            for (std::int64_t f = std::max(ab, start); f < std::min(to, end); ++f)
            {
                const float fade =
                    f < next ? 1.0f : 1.0f - static_cast<float>(f - next) / kCutFrames;
                const std::int64_t inSound = f - start;
                const std::int64_t imBlock = f - from;
                const std::int64_t x = std::min(strike.frame + inSound, expression.end);
                const double e = pattern.at(x) * clip.at(x);
                const auto level = static_cast<float>(e * e);
                target[2 * imBlock] += sound[2 * inSound] * strike.left * fade * fader * level;
                target[2 * imBlock + 1] += sound[2 * inSound + 1] * strike.right * fade * fader * level;
            }
        }
    }
}

}  // namespace lumi::loop
