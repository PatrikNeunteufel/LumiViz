/**
 * @file MidiFile.cpp
 * @brief Loop: read a standard MIDI file (stage 35b)
 */
#include "loop/MidiFile.hpp"

#include <algorithm>
#include <deque>
#include <map>
#include <tuple>
#include <utility>

namespace lumi::loop::midi
{

namespace
{

/// Reads bytes in order; beyond the end `good` is false and every value 0.
class Reader
{
public:
    explicit Reader(std::string_view bytes) : m_bytes(bytes) {}

    [[nodiscard]] bool good() const { return m_good; }
    [[nodiscard]] bool atEnd() const { return m_position >= m_bytes.size(); }
    [[nodiscard]] std::size_t rest() const { return m_bytes.size() - m_position; }

    int byte()
    {
        if (atEnd())
        {
            m_good = false;
            return 0;
        }
        return static_cast<unsigned char>(m_bytes[m_position++]);
    }
    /// The next byte without consuming it; 0 at the end.
    [[nodiscard]] int peek() const { return atEnd() ? 0 : static_cast<unsigned char>(m_bytes[m_position]); }
    std::uint32_t number(int bytes)
    {
        std::uint32_t value = 0;
        for (int i = 0; i < bytes; ++i) value = (value << 8) | static_cast<std::uint32_t>(byte());
        return value;
    }
    /// A number of variable length, at most four bytes according to the standard.
    std::uint32_t length()
    {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            const int b = byte();
            value = (value << 7) | static_cast<std::uint32_t>(b & 0x7F);
            if ((b & 0x80) == 0) return value;
        }
        m_good = false;
        return 0;
    }
    /// That many bytes in one piece; if there are not enough, the rest and `good` false.
    std::string_view piece(std::size_t bytes)
    {
        const std::size_t present = std::min(bytes, rest());
        if (present < bytes) m_good = false;
        const std::string_view part = m_bytes.substr(m_position, present);
        m_position += present;
        return part;
    }

private:
    std::string_view m_bytes;
    std::size_t m_position = 0;
    bool m_good = true;
};

/// Is the text valid UTF-8 (without overlong forms and surrogates)?
bool isUtf8(std::string_view text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto b = static_cast<unsigned char>(text[i]);
        const std::size_t sequence = b < 0x80 ? 0 : b >= 0xC2 && b < 0xE0 ? 1 : b >= 0xE0 && b < 0xF0 ? 2 : b >= 0xF0 && b < 0xF5 ? 3 : 9;
        if (sequence == 9 || i + sequence >= text.size()) return false;
        for (std::size_t k = 1; k <= sequence; ++k)
        {
            const auto c = static_cast<unsigned char>(text[i + k]);
            if ((c & 0xC0) != 0x80) return false;
            if (k == 1 && ((b == 0xE0 && c < 0xA0) || (b == 0xED && c > 0x9F) || (b == 0xF0 && c < 0x90) || (b == 0xF4 && c > 0x8F)))
                return false;
        }
        i += sequence + 1;
    }
    return true;
}

/// The standard does not define an encoding: UTF-8 if it is valid UTF-8, otherwise Latin-1. Control characters become
/// spaces, white space at the edges is dropped.
std::string asUtf8(std::string_view text)
{
    const bool utf8 = isUtf8(text);
    std::string out;
    for (const char character : text)
    {
        const auto b = static_cast<unsigned char>(character);
        if (b < 0x20 || b == 0x7F) out += ' ';
        else if (b < 0x80 || utf8) out += character;
        else
        {
            out += static_cast<char>(0xC0 | (b >> 6));
            out += static_cast<char>(0x80 | (b & 0x3F));
        }
    }
    const std::size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) return {};
    return out.substr(first, out.find_last_not_of(' ') - first + 1);
}

using Place = std::pair<int, int>;  ///< port, channel

/// Collects what the tracks fill jointly.
struct Collection
{
    MidiFile file;
    std::map<Place, MidiChannel> channels;
    bool smpte = false;  ///< time in seconds: tempo events do not apply
};

/// One track. false = it could not be read to the end; what came before is kept.
bool readTrack(std::string_view bytes, int number, Collection& all)
{
    Reader reader(bytes);
    std::int64_t tick = 0;
    int status = 0;
    int port = 0;
    std::string name;
    std::vector<std::string> texts;  // Stage 35f (ME4 a)
    std::map<Place, std::vector<MidiNote>> notes;
    // per port, channel and key the open notes, oldest first: a note-off ends them
    std::map<std::tuple<int, int, int>, std::deque<std::size_t>> open;
    bool intact = true;

    while (!reader.atEnd())
    {
        const std::uint32_t delta = reader.length();
        if (!reader.good() || reader.atEnd())
        {
            intact = false;
            break;
        }
        tick += delta;
        if (reader.peek() == 0xFF)
        {
            reader.byte();
            const int kind = reader.byte();
            const std::uint32_t length = reader.length();
            Reader content(reader.piece(length));
            if (!reader.good())
            {
                intact = false;
                break;
            }
            if (kind == 0x2F) break;  // end of track
            if (kind == 0x03 && name.empty()) name = asUtf8(content.piece(length));
            else if (kind == 0x01) texts.push_back(asUtf8(content.piece(length)));
            else if (kind == 0x21 && length >= 1) port = content.byte();
            else if (kind == 0x51 && length >= 3 && !all.smpte)
            {
                const std::uint32_t micros = content.number(3);
                if (micros > 0) all.file.tempo.push_back({tick, 60'000'000.0 / micros});
            }
            else if (kind == 0x58 && length >= 2)
            {
                const int numerator = content.byte();
                const int high = content.byte();
                if (numerator > 0 && high <= 6) all.file.timeSignatures.push_back({tick, numerator, 1 << high});
            }
            continue;
        }
        if (reader.peek() == 0xF0 || reader.peek() == 0xF7)
        {
            reader.byte();
            reader.piece(reader.length());
            if (!reader.good())
            {
                intact = false;
                break;
            }
            continue;
        }
        // The status of a channel message stays valid until a new one comes — also across meta and SysEx: the standard
        // forbids it, but some programs write it that way.
        if ((reader.peek() & 0x80) != 0) status = reader.byte();
        if (status < 0x80 || status >= 0xF0)
        {
            intact = false;
            break;
        }
        const int kind = status & 0xF0;
        const int channel = status & 0x0F;
        const int a = reader.byte();
        const int b = kind == 0xC0 || kind == 0xD0 ? 0 : reader.byte();
        if (!reader.good() || a > 127 || b > 127)
        {
            intact = false;
            break;
        }
        const Place place{port, channel};
        if (kind == 0x90 && b > 0)
        {
            std::vector<MidiNote>& list = notes[place];
            open[{port, channel, a}].push_back(list.size());
            list.push_back({tick, -1, a, b});
        }
        else if (kind == 0x80 || kind == 0x90)
        {
            const auto matches = open.find({port, channel, a});
            if (matches != open.end() && !matches->second.empty())
            {
                notes[place][matches->second.front()].end = tick;
                matches->second.pop_front();
            }
        }
        else if (kind == 0xB0 || kind == 0xC0 || kind == 0xE0)
        {
            MidiChannel& target = all.channels[place];
            if (kind == 0xB0) target.controllers.push_back({tick, a, b});
            else if (kind == 0xC0) target.programme.push_back({tick, 0, a});
            else target.bend.push_back({tick, 0, ((b << 7) | a) - 8192});
        }
    }

    if (number == 0) all.file.title = name;
    for (auto& [place, list] : notes)
    {
        for (MidiNote& note : list)
        {
            if (note.end < 0)
            {
                note.end = tick;
                ++all.file.withoutEnd;
            }
            all.file.end = std::max(all.file.end, note.end);
        }
        std::stable_sort(list.begin(), list.end(), [](const MidiNote& x, const MidiNote& y)
                         { return std::tie(x.start, x.height) < std::tie(y.start, y.height); });
        all.file.voices.push_back({number, place.first, place.second, name, std::move(list), texts});
    }
    return intact;
}

template <typename Values>
void arrange(Values& values)
{
    std::stable_sort(values.begin(), values.end(), [](const auto& x, const auto& y) { return x.tick < y.tick; });
}

/// By time, per time only the last one in the file.
template <typename Values>
void arrangeSingle(Values& values)
{
    arrange(values);
    Values single;
    for (const auto& value : values)
    {
        if (!single.empty() && single.back().tick == value.tick) single.back() = value;
        else single.push_back(value);
    }
    values = std::move(single);
}

std::optional<MidiFile> rejected(MidiError reason, MidiError* errorText)
{
    if (errorText != nullptr) *errorText = reason;
    return std::nullopt;
}

/// The content of a RIFF wrapper (`RIFF … RMID`, inside it `data`); otherwise the bytes themselves.
std::string_view withoutWrapper(std::string_view bytes)
{
    if (bytes.size() < 20 || !bytes.starts_with("RIFF") || bytes.substr(8, 4) != "RMID") return bytes;
    std::size_t place = 12;
    while (place + 8 <= bytes.size())
    {
        std::size_t length = 0;
        for (int i = 3; i >= 0; --i)
            length = (length << 8) | static_cast<unsigned char>(bytes[place + 4 + static_cast<std::size_t>(i)]);
        if (bytes.substr(place, 4) == "data") return bytes.substr(place + 8, length);
        place += 8 + length + (length & 1);
    }
    return bytes;
}

}  // namespace

const MidiChannel* MidiFile::findChannel(int port, int channel) const
{
    const auto matches = std::find_if(channels.begin(), channels.end(), [&](const MidiChannel& k)
                                      { return k.port == port && k.channel == channel; });
    return matches == channels.end() ? nullptr : &*matches;
}

std::size_t MidiFile::noteCount() const
{
    std::size_t number = 0;
    for (const MidiVoice& voice : voices) number += voice.notes.size();
    return number;
}

std::optional<MidiFile> readMidi(std::string_view bytes, MidiError* errorText)
{
    if (errorText != nullptr) *errorText = MidiError::None;
    Reader reader(withoutWrapper(bytes));
    if (reader.piece(4) != "MThd") return rejected(MidiError::NoMidiFile, errorText);
    const std::uint32_t header = reader.number(4);
    Collection all;
    all.file.format = static_cast<int>(reader.number(2));
    reader.number(2);  // number of tracks: what counts is what is really there
    const std::uint32_t division = reader.number(2);
    if (!reader.good() || header < 6 || division == 0) return rejected(MidiError::NoMidiFile, errorText);
    if (all.file.format == 2) return rejected(MidiError::Format2, errorText);
    if (all.file.format > 2) return rejected(MidiError::NoMidiFile, errorText);
    reader.piece(header - 6);
    if ((division & 0x8000) != 0)
    {
        // frames per second (as a negative number; 29 stands for 30000/1001) times ticks per frame
        const int images = 256 - static_cast<int>(division >> 8);
        const auto perFrame = static_cast<double>(division & 0xFF);
        if (perFrame <= 0.0) return rejected(MidiError::NoMidiFile, errorText);
        const double perSecond = (images == 29 ? 30000.0 / 1001.0 : static_cast<double>(images)) * perFrame;
        all.smpte = true;
        all.file.ticksPerQuarter = perSecond / 2.0;
        all.file.tempo.push_back({0, 120.0});
    }
    else all.file.ticksPerQuarter = static_cast<double>(division);

    while (!reader.atEnd())
    {
        const std::string_view kind = reader.piece(4);
        const std::uint32_t length = reader.number(4);
        if (!reader.good()) break;  // a remainder after the last track, no longer a complete header
        const std::string_view content = reader.piece(length);
        if (kind == "MTrk")
        {
            if (!readTrack(content, all.file.lanes, all)) all.file.damaged = true;
            ++all.file.lanes;
            if (!reader.good()) all.file.damaged = true;
        }
        if (!reader.good()) break;
    }

    MidiFile& file = all.file;
    if (file.voices.empty()) return rejected(MidiError::NoNotes, errorText);
    for (auto& [place, channel] : all.channels)
    {
        std::tie(channel.port, channel.channel) = place;
        arrange(channel.controllers);
        arrange(channel.bend);
        arrange(channel.programme);
        file.channels.push_back(std::move(channel));
    }
    arrangeSingle(file.tempo);
    arrangeSingle(file.timeSignatures);
    return std::move(all.file);
}

}  // namespace lumi::loop::midi
