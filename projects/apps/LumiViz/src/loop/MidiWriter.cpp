/**
 * @file MidiWriter.cpp
 * @brief Loop: write a standard MIDI file (stage 35f)
 */
#include "loop/MidiWriter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

namespace lumi::loop::midi
{

namespace
{

/// The sequence at one time (see header).
enum Rank : int
{
    kMeta = 0,
    kConductor = 1,
    kNoteOff = 2,
    kProgram = 3,
    kController = 4,
    kBend = 5,
    kNoteOn = 6,
};

struct MidiEvent
{
    std::int64_t tick = 0;
    int rank = kMeta;
    std::size_t sequence = 0;
    std::string bytes;
};

void large(std::string& target, std::uint32_t value, int length)
{
    for (int i = length - 1; i >= 0; --i) target += static_cast<char>((value >> (8 * i)) & 0xFF);
}

/// A number of variable length.
void length(std::string& target, std::uint64_t value)
{
    value = std::min<std::uint64_t>(value, 0x0FFFFFFF);  // the standard carries at most four bytes
    std::string part(1, static_cast<char>(value & 0x7F));
    for (value >>= 7; value > 0; value >>= 7) part.insert(part.begin(), static_cast<char>((value & 0x7F) | 0x80));
    target += part;
}

std::string meta(int kind, const std::string& content)
{
    std::string out{static_cast<char>(0xFF), static_cast<char>(kind)};
    length(out, content.size());
    return out + content;
}

std::string channelMessage(int status, int channel, int a, int b, bool two = true)
{
    std::string out{static_cast<char>(status | (channel & 0x0F)), static_cast<char>(std::clamp(a, 0, 127))};
    if (two) out += static_cast<char>(std::clamp(b, 0, 127));
    return out;
}

/// A track as an `MTrk` block.
std::string trackBlock(std::vector<MidiEvent> events)
{
    std::stable_sort(events.begin(), events.end(), [](const MidiEvent& x, const MidiEvent& y)
                     { return std::tie(x.tick, x.rank, x.sequence) < std::tie(y.tick, y.rank, y.sequence); });
    std::string content;
    std::int64_t now = 0;
    for (const MidiEvent& e : events)
    {
        const std::int64_t tick = std::max(e.tick, now);
        length(content, static_cast<std::uint64_t>(tick - now));
        content += e.bytes;
        now = tick;
    }
    content += '\0';
    content += meta(0x2F, {});
    std::string out = "MTrk";
    large(out, static_cast<std::uint32_t>(content.size()), 4);
    return out + content;
}

}  // namespace

std::string writeMidi(const MidiFile& file)
{
    int lanes = std::max(1, file.lanes);
    for (const MidiVoice& s : file.voices) lanes = std::max(lanes, s.track + 1);
    std::vector<std::vector<MidiEvent>> content(static_cast<std::size_t>(lanes));
    const auto add = [&content](int lane, std::int64_t tick, int rank, std::string bytes)
    {
        std::vector<MidiEvent>& list = content[static_cast<std::size_t>(std::max(0, lane))];
        list.push_back({std::max<std::int64_t>(0, tick), rank, list.size(), std::move(bytes)});
    };

    // header of every track: name, texts, port
    for (int lane = 0; lane < lanes; ++lane)
    {
        std::string name = lane == 0 ? file.title : std::string();
        std::vector<std::string> texts;
        int port = 0;
        bool first = true;
        for (const MidiVoice& s : file.voices)
        {
            if (s.track != lane) continue;
            if (first)
            {
                if (lane != 0) name = s.name;
                port = s.port;
                first = false;
            }
            for (const std::string& t : s.texts)
                if (std::find(texts.begin(), texts.end(), t) == texts.end()) texts.push_back(t);
        }
        if (!name.empty()) add(lane, 0, kMeta, meta(0x03, name));
        for (const std::string& t : texts) add(lane, 0, kMeta, meta(0x01, t));
        if (port != 0) add(lane, 0, kMeta, meta(0x21, std::string(1, static_cast<char>(port & 0x7F))));
    }

    // tempo and time signature in track 0
    for (const MidiTempo& t : file.tempo)
    {
        if (t.bpm <= 0.0) continue;
        const auto micros = static_cast<std::uint32_t>(std::clamp(std::llround(60'000'000.0 / t.bpm), 1LL, 0xFFFFFFLL));
        std::string tempoContent;
        large(tempoContent, micros, 3);
        add(0, t.tick, kConductor, meta(0x51, tempoContent));
    }
    for (const MidiTimeSignature& t : file.timeSignatures)
    {
        int high = 0;
        while ((1 << high) < t.denominator && high < 6) ++high;
        const std::string values{static_cast<char>(std::clamp(t.numerator, 1, 255)), static_cast<char>(high), static_cast<char>(24),
                                static_cast<char>(8)};
        add(0, t.tick, kConductor, meta(0x58, values));
    }

    // notes per voice
    for (const MidiVoice& s : file.voices)
        for (const MidiNote& n : s.notes)
        {
            add(s.track, n.start, kNoteOn, channelMessage(0x90, s.channel, n.height, std::clamp(n.strength, 1, 127)));
            add(s.track, std::max(n.end, n.start), kNoteOff, channelMessage(0x80, s.channel, n.height, 0));
        }

    // controllers, pitch bend, programs in the track of the first voice of the channel
    for (const MidiChannel& k : file.channels)
    {
        int lane = 0;
        const auto first = std::find_if(file.voices.begin(), file.voices.end(), [&k](const MidiVoice& s)
                                        { return s.port == k.port && s.channel == k.channel; });
        if (first != file.voices.end()) lane = first->track;
        for (const MidiValue& w : k.programme) add(lane, w.tick, kProgram, channelMessage(0xC0, k.channel, w.value, 0, false));
        for (const MidiValue& w : k.controllers) add(lane, w.tick, kController, channelMessage(0xB0, k.channel, w.number, w.value));
        for (const MidiValue& w : k.bend)
        {
            const int value = std::clamp(w.value, -8192, 8191) + 8192;
            add(lane, w.tick, kBend, channelMessage(0xE0, k.channel, value & 0x7F, value >> 7));
        }
    }

    std::string out = "MThd";
    large(out, 6, 4);
    large(out, 1, 2);
    large(out, static_cast<std::uint32_t>(lanes), 2);
    large(out, static_cast<std::uint32_t>(std::clamp(std::lround(file.ticksPerQuarter), 1L, 0x7FFFL)), 2);
    for (std::vector<MidiEvent>& lane : content) out += trackBlock(std::move(lane));
    return out;
}

}  // namespace lumi::loop::midi
