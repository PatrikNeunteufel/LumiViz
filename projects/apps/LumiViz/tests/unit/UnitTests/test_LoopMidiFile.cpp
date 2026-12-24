/**
 ****************************************************************************************
 * @file   test_LoopMidiFile.cpp
 * @brief  Loop, stage 35b: reading a standard MIDI file (docs/audio/Loop_Konzept.md §4r)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without audio, without a window, without Qt; the test builds the files byte by byte. With
 * `LUMIVIZ_MIDI_ORDNER=<ordner>` one case reads every `.mid` below it and writes numbers per file
 * to `LUMIVIZ_MIDI_BERICHT=<datei.tsv>` — for comparison with a second reader.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/MidiFile.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>

using namespace lumi::loop::midi;

namespace
{

std::string bytes(std::initializer_list<int> values)
{
    std::string out;
    for (const int value : values) out += static_cast<char>(value);
    return out;
}

std::string large(std::uint32_t value, int length)
{
    std::string out;
    for (int i = length - 1; i >= 0; --i) out += static_cast<char>((value >> (8 * i)) & 0xFF);
    return out;
}

std::string header(int format, int lanes, int division = 480)
{
    return "MThd" + large(6, 4) + large(static_cast<std::uint32_t>(format), 2) + large(static_cast<std::uint32_t>(lanes), 2) +
           large(static_cast<std::uint32_t>(division), 2);
}

/// A track with its end.
std::string track(const std::string& content)
{
    const std::string whole = content + bytes({0x00, 0xFF, 0x2F, 0x00});
    return "MTrk" + large(static_cast<std::uint32_t>(whole.size()), 4) + whole;
}

std::string text(int kind, const std::string& word)
{
    return bytes({0x00, 0xFF, kind, static_cast<int>(word.size())}) + word;
}

/// Two quarters C4 and E4 on channel 1, before them tempo 100 and 3/4.
std::string simpleFile()
{
    return header(0, 1) + track(bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0}) + bytes({0x00, 0xFF, 0x58, 0x04, 0x03, 0x02, 0x18, 0x08}) +
                             bytes({0x00, 0x90, 60, 80}) + bytes({0x83, 0x60, 0x80, 60, 0}) + bytes({0x00, 0x90, 64, 100}) +
                             bytes({0x83, 0x60, 0x80, 64, 0}));
}

}  // namespace

TEST_CASE("Loop MIDI 35b: notes; tempo and time signature of a simple file")
{
    MidiError errorText = MidiError::NoNotes;
    const auto file = readMidi(simpleFile(), &errorText);
    REQUIRE(file);
    CHECK(errorText == MidiError::None);
    CHECK(file->format == 0);
    CHECK(file->ticksPerQuarter == 480.0);
    REQUIRE(file->voices.size() == 1);
    CHECK(file->voices[0].channel == 0);
    CHECK(file->voices[0].notes == std::vector<MidiNote>{{0, 480, 60, 80}, {480, 960, 64, 100}});
    CHECK(file->tempo == std::vector<MidiTempo>{{0, 100.0}});
    CHECK(file->timeSignatures == std::vector<MidiTimeSignature>{{0, 3, 4}});
    CHECK(file->end == 960);
    CHECK(file->withoutEnd == 0);
    CHECK_FALSE(file->damaged);
}

TEST_CASE("Loop MIDI 35b: running status; Note-On with velocity 0 and the same key twice")
{
    // running status also across a meta event; two open C4: the first note-off applies to the older one
    const auto file = readMidi(header(0, 1) + track(bytes({0x00, 0x90, 60, 80, 10, 60, 90}) + text(0x01, "x") +
                                                  bytes({10, 60, 0, 10, 60, 0}) + bytes({5, 62, 70})));
    REQUIRE(file);
    REQUIRE(file->voices.size() == 1);
    CHECK(file->voices[0].notes == std::vector<MidiNote>{{0, 20, 60, 80}, {10, 30, 60, 90}, {35, 35, 62, 70}});
    CHECK(file->withoutEnd == 1);
    CHECK_FALSE(file->damaged);
}

TEST_CASE("Loop MIDI 35b: voices per track and channel; controllers per channel from every track")
{
    const std::string conductor = track(text(0x03, "Mein St\xFC" "ck") + bytes({0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20}) +
                                      bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0}));
    // two channels in one track; the pedal of channel 1 is in the third track
    const std::string two = track(text(0x03, "Klavier \xC3\xA4") + bytes({0x00, 0xC0, 0, 0x00, 0xC1, 33}) +
                                  bytes({0x00, 0x90, 60, 80, 0x00, 0x91, 36, 90, 20, 0x80, 60, 0, 0x00, 0x81, 36, 0}));
    const std::string control = track(bytes({5, 0xB0, 64, 127, 5, 64, 0, 0x00, 0xE1, 0, 0x60}) +
                                    bytes({0x00, 0x99, 38, 100, 5, 38, 0}));
    const auto file = readMidi(header(1, 3) + conductor + two + control);
    REQUIRE(file);
    CHECK(file->lanes == 3);
    CHECK(file->title == "Mein St\xC3\xBC" "ck");  // Latin-1 becomes UTF-8
    REQUIRE(file->voices.size() == 3);
    CHECK(file->voices[0].name == "Klavier \xC3\xA4");
    CHECK(file->voices[0].track == 1);
    CHECK(file->voices[1].channel == 1);
    CHECK(file->voices[2].channel == kDrumChannel);
    CHECK(file->tempo == std::vector<MidiTempo>{{0, 100.0}});  // two at the same time: the last one applies
    REQUIRE(file->findChannel(0, 0) != nullptr);
    CHECK(file->findChannel(0, 0)->controllers == std::vector<MidiValue>{{5, 64, 127}, {10, 64, 0}});
    CHECK(file->findChannel(0, 0)->programme == std::vector<MidiValue>{{0, 0, 0}});
    REQUIRE(file->findChannel(0, 1) != nullptr);
    CHECK(file->findChannel(0, 1)->bend == std::vector<MidiValue>{{10, 0, 4096}});
    CHECK(file->findChannel(0, 1)->programme == std::vector<MidiValue>{{0, 0, 33}});
    CHECK(file->findChannel(0, 5) == nullptr);
    CHECK(file->noteCount() == 3);
}

TEST_CASE("Loop MIDI 35b: two outputs separate the same channel")
{
    const std::string note = bytes({0x00, 0x90, 60, 80, 10, 60, 0});
    const auto file = readMidi(header(1, 2) + track(bytes({0x00, 0xB0, 7, 50}) + note) +
                                track(bytes({0x00, 0xFF, 0x21, 0x01, 0x01, 0x00, 0xB0, 7, 90}) + note));
    REQUIRE(file);
    REQUIRE(file->voices.size() == 2);
    CHECK(file->voices[1].port == 1);
    REQUIRE(file->findChannel(1, 0) != nullptr);
    CHECK(file->findChannel(1, 0)->controllers == std::vector<MidiValue>{{0, 7, 90}});
    CHECK(file->findChannel(0, 0)->controllers == std::vector<MidiValue>{{0, 7, 50}});
}

TEST_CASE("Loop MIDI 35b: time in seconds (SMPTE) and the RIFF wrapper")
{
    // 25 frames times 40 ticks = 1000 ticks per second, at 120 BPM 500 per quarter; a tempo in the file does not apply
    const std::string content = header(0, 1, 0xE728) + track(bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0, 0x00, 0x90, 60, 80, 0x83, 0x74, 60, 0}));
    const auto file = readMidi(content);
    REQUIRE(file);
    CHECK(file->ticksPerQuarter == doctest::Approx(500.0));
    CHECK(file->tempo == std::vector<MidiTempo>{{0, 120.0}});
    CHECK(file->end == 500);

    const std::string raw = simpleFile();
    const auto tiny = [](std::size_t n)
    {
        std::string out;
        for (int i = 0; i < 4; ++i) out += static_cast<char>((n >> (8 * i)) & 0xFF);
        return out;
    };
    const auto envelope = readMidi("RIFF" + tiny(raw.size() + 12) + "RMIDdata" + tiny(raw.size()) + raw);
    REQUIRE(envelope);
    CHECK(envelope->voices == readMidi(raw)->voices);
}

TEST_CASE("Loop MIDI 35b: what is no MIDI file is rejected with a reason")
{
    const auto reason = [](const std::string& content)
    {
        MidiError errorText = MidiError::None;
        CHECK_FALSE(readMidi(content, &errorText));
        return errorText;
    };
    CHECK(reason("") == MidiError::NoMidiFile);
    CHECK(reason("{\"format\": \"lumiviz-loop\"}") == MidiError::NoMidiFile);
    CHECK(reason(header(0, 1, 0)) == MidiError::NoMidiFile);
    CHECK(reason(header(7, 1)) == MidiError::NoMidiFile);
    CHECK(reason(header(2, 1) + track(bytes({0x00, 0x90, 60, 80, 10, 60, 0}))) == MidiError::Format2);
    CHECK(reason(header(0, 1) + track({})) == MidiError::NoNotes);
}

TEST_CASE("Loop MIDI 35b: damage costs only the rest of its track")
{
    const std::string good = track(bytes({0x00, 0x91, 50, 80, 10, 50, 0}));
    // a data byte above 127 after the first note
    const auto file = readMidi(header(1, 2) + track(bytes({0x00, 0x90, 60, 80, 10, 60, 0, 0x00, 61, 200, 5, 62, 80})) + good);
    REQUIRE(file);
    CHECK(file->damaged);
    REQUIRE(file->voices.size() == 2);
    CHECK(file->voices[0].notes == std::vector<MidiNote>{{0, 10, 60, 80}});
    CHECK(file->voices[1].notes == std::vector<MidiNote>{{0, 10, 50, 80}});
}

TEST_CASE("Loop MIDI 35b: every truncation and every changed byte stays without a crash and within the limits")
{
    const std::string whole = simpleFile();
    const auto check = [](const std::string& content)
    {
        const auto file = readMidi(content);
        if (!file) return true;
        bool good = file->ticksPerQuarter > 0.0 && file->noteCount() > 0;
        for (const MidiVoice& voice : file->voices)
            for (const MidiNote& note : voice.notes)
                good = good && note.start >= 0 && note.end >= note.start && note.end <= file->end && note.height >= 0 &&
                      note.height <= 127 && note.strength >= 1 && note.strength <= 127;
        for (const MidiTempo& tempo : file->tempo) good = good && tempo.bpm > 0.0;
        for (const MidiTimeSignature& bar : file->timeSignatures) good = good && bar.numerator > 0 && bar.denominator > 0;
        return good;
    };
    bool allGood = true;
    for (std::size_t n = 0; n <= whole.size(); ++n) allGood = allGood && check(whole.substr(0, n));
    for (std::size_t i = 0; i < whole.size(); ++i)
        for (int value = 0; value < 256; ++value)
        {
            std::string different = whole;
            different[i] = static_cast<char>(value);
            allGood = allGood && check(different);
        }
    CHECK(allGood);
    // cut off in the middle of the track: the first note stays, the file counts as damaged
    const auto half = readMidi(whole.substr(0, whole.size() - 10));
    REQUIRE(half);
    CHECK(half->damaged);
    CHECK(half->voices[0].notes[0] == MidiNote{0, 480, 60, 80});
}

TEST_CASE("Loop MIDI 35b Measurement case: real files; per file numbers for comparison")
{
    const char* folder = std::getenv("LUMIVIZ_MIDI_ORDNER");
    const char* report = std::getenv("LUMIVIZ_MIDI_BERICHT");
    if (folder == nullptr || report == nullptr)
    {
        MESSAGE("LUMIVIZ_MIDI_ORDNER and LUMIVIZ_MIDI_BERICHT not set - nothing read");
        return;
    }
    std::ofstream out(report, std::ios::binary);
    REQUIRE(out.good());
    int number = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
    {
        if (entry.path().extension() != ".mid") continue;
        std::ifstream in(entry.path(), std::ios::binary);
        const std::string content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const auto file = readMidi(content);
        INFO(entry.path().filename().string());
        REQUIRE(file);
        CHECK_FALSE(file->damaged);
        // a checksum that depends on every time, pitch and velocity
        std::uint64_t sum = 0;
        for (const MidiVoice& voice : file->voices)
            for (const MidiNote& note : voice.notes)
                sum += static_cast<std::uint64_t>(note.start * 3 + note.end * 5 + 1) *
                         static_cast<std::uint64_t>(note.height * 128 + note.strength) * static_cast<std::uint64_t>(voice.channel + 1);
        std::size_t control = 0;
        for (const MidiChannel& channel : file->channels) control += channel.controllers.size();
        out << entry.path().filename().string() << '\t' << file->lanes << '\t' << file->noteCount() << '\t' << file->withoutEnd
            << '\t' << sum << '\t' << control << '\t' << file->tempo.size() << '\n';
        ++number;
    }
    CHECK(number > 0);
}
