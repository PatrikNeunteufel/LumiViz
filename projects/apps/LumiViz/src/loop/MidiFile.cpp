/**
 * @file MidiDatei.cpp
 * @brief Loop: eine Standard-MIDI-Datei lesen (Stufe 35b)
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

/// Liest Bytes der Reihe nach; hinter dem Ende ist `gut` false und jeder Wert 0.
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
    /// Das naechste Byte, ohne es zu verbrauchen; 0 am Ende.
    [[nodiscard]] int peek() const { return atEnd() ? 0 : static_cast<unsigned char>(m_bytes[m_position]); }
    std::uint32_t number(int bytes)
    {
        std::uint32_t value = 0;
        for (int i = 0; i < bytes; ++i) value = (value << 8) | static_cast<std::uint32_t>(byte());
        return value;
    }
    /// Eine Zahl veraenderlicher Laenge, nach der Norm hoechstens vier Bytes.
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
    /// So viele Bytes am Stueck; reichen sie nicht, der Rest und `gut` false.
    std::string_view piece(std::size_t bytes)
    {
        const std::size_t da = std::min(bytes, rest());
        if (da < bytes) m_good = false;
        const std::string_view part = m_bytes.substr(m_position, da);
        m_position += da;
        return part;
    }

private:
    std::string_view m_bytes;
    std::size_t m_position = 0;
    bool m_good = true;
};

/// Ist der Text gueltiges UTF-8 (ohne ueberlange Formen und Surrogate)?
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

/// Die Norm legt keine Kodierung fest: UTF-8, wenn es eines ist, sonst Latin-1. Steuerzeichen werden zu Leerzeichen,
/// Leerraum am Rand faellt weg.
std::string alsUtf8(std::string_view text)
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

using Place = std::pair<int, int>;  ///< Ausgang, Kanal

/// Sammelt, was die Spuren gemeinsam fuellen.
struct Collection
{
    MidiFile file;
    std::map<Place, MidiChannel> channels;
    bool smpte = false;  ///< Zeit in Sekunden: Tempo-Angaben gelten nicht
};

/// Eine Spur. false = sie war nicht bis zum Ende lesbar; was davor stand, ist uebernommen.
bool readTrack(std::string_view bytes, int number, Collection& all)
{
    Reader reader(bytes);
    std::int64_t tick = 0;
    int status = 0;
    int port = 0;
    std::string name;
    std::vector<std::string> texts;  // Stufe 35f (ME4 a)
    std::map<Place, std::vector<MidiNote>> notes;
    // je Ausgang, Kanal und Taste die offenen Noten, die aelteste zuerst: ein Note-Off beendet sie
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
            const int art = reader.byte();
            const std::uint32_t length = reader.length();
            Reader content(reader.piece(length));
            if (!reader.good())
            {
                intact = false;
                break;
            }
            if (art == 0x2F) break;  // Ende der Spur
            if (art == 0x03 && name.empty()) name = alsUtf8(content.piece(length));
            else if (art == 0x01) texts.push_back(alsUtf8(content.piece(length)));
            else if (art == 0x21 && length >= 1) port = content.byte();
            else if (art == 0x51 && length >= 3 && !all.smpte)
            {
                const std::uint32_t micros = content.number(3);
                if (micros > 0) all.file.tempo.push_back({tick, 60'000'000.0 / micros});
            }
            else if (art == 0x58 && length >= 2)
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
        // Der Status einer Kanalnachricht gilt weiter, bis einer kommt — auch ueber Meta und SysEx hinweg: die Norm
        // verbietet es, manche Programme schreiben so.
        if ((reader.peek() & 0x80) != 0) status = reader.byte();
        if (status < 0x80 || status >= 0xF0)
        {
            intact = false;
            break;
        }
        const int art = status & 0xF0;
        const int channel = status & 0x0F;
        const int a = reader.byte();
        const int b = art == 0xC0 || art == 0xD0 ? 0 : reader.byte();
        if (!reader.good() || a > 127 || b > 127)
        {
            intact = false;
            break;
        }
        const Place place{port, channel};
        if (art == 0x90 && b > 0)
        {
            std::vector<MidiNote>& list = notes[place];
            open[{port, channel, a}].push_back(list.size());
            list.push_back({tick, -1, a, b});
        }
        else if (art == 0x80 || art == 0x90)
        {
            const auto matches = open.find({port, channel, a});
            if (matches != open.end() && !matches->second.empty())
            {
                notes[place][matches->second.front()].end = tick;
                matches->second.pop_front();
            }
        }
        else if (art == 0xB0 || art == 0xC0 || art == 0xE0)
        {
            MidiChannel& target = all.channels[place];
            if (art == 0xB0) target.controllers.push_back({tick, a, b});
            else if (art == 0xC0) target.programme.push_back({tick, 0, a});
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

/// Nach der Zeit, je Zeit nur der letzte der Datei.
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

/// Der Inhalt einer RIFF-Huelle (`RIFF … RMID`, darin `data`); sonst die Bytes selbst.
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
    reader.number(2);  // Zahl der Spuren: es zaehlt, was wirklich da ist
    const std::uint32_t division = reader.number(2);
    if (!reader.good() || header < 6 || division == 0) return rejected(MidiError::NoMidiFile, errorText);
    if (all.file.format == 2) return rejected(MidiError::Format2, errorText);
    if (all.file.format > 2) return rejected(MidiError::NoMidiFile, errorText);
    reader.piece(header - 6);
    if ((division & 0x8000) != 0)
    {
        // Bilder je Sekunde (als negative Zahl; 29 steht fuer 30000/1001) mal Ticks je Bild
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
        const std::string_view art = reader.piece(4);
        const std::uint32_t length = reader.number(4);
        if (!reader.good()) break;  // ein Rest hinter der letzten Spur, kein ganzer Kopf mehr
        const std::string_view content = reader.piece(length);
        if (art == "MTrk")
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
