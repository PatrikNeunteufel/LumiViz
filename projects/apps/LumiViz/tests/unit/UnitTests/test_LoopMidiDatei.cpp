/**
 ****************************************************************************************
 * @file   test_LoopMidiDatei.cpp
 * @brief  Loop, Stufe 35b: eine Standard-MIDI-Datei lesen (docs/audio/Loop_Konzept.md §4r)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Qt; die Dateien baut der Test Byte fuer Byte. Mit
 * `LUMIVIZ_MIDI_ORDNER=<ordner>` liest ein Fall jede `.mid` darunter und schreibt je Datei
 * Zahlen nach `LUMIVIZ_MIDI_BERICHT=<datei.tsv>` — zum Vergleich mit einem zweiten Leser.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/MidiDatei.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>

using namespace lumi::loop::midi;

namespace
{

std::string bytes(std::initializer_list<int> werte)
{
    std::string aus;
    for (const int wert : werte) aus += static_cast<char>(wert);
    return aus;
}

std::string gross(std::uint32_t wert, int laenge)
{
    std::string aus;
    for (int i = laenge - 1; i >= 0; --i) aus += static_cast<char>((wert >> (8 * i)) & 0xFF);
    return aus;
}

std::string kopf(int format, int spuren, int teilung = 480)
{
    return "MThd" + gross(6, 4) + gross(static_cast<std::uint32_t>(format), 2) + gross(static_cast<std::uint32_t>(spuren), 2) +
           gross(static_cast<std::uint32_t>(teilung), 2);
}

/// Eine Spur mit ihrem Ende.
std::string spur(const std::string& inhalt)
{
    const std::string ganz = inhalt + bytes({0x00, 0xFF, 0x2F, 0x00});
    return "MTrk" + gross(static_cast<std::uint32_t>(ganz.size()), 4) + ganz;
}

std::string text(int art, const std::string& wort)
{
    return bytes({0x00, 0xFF, art, static_cast<int>(wort.size())}) + wort;
}

/// Zwei Viertel C4 und E4 auf Kanal 1, davor Tempo 100 und 3/4.
std::string einfache()
{
    return kopf(0, 1) + spur(bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0}) + bytes({0x00, 0xFF, 0x58, 0x04, 0x03, 0x02, 0x18, 0x08}) +
                             bytes({0x00, 0x90, 60, 80}) + bytes({0x83, 0x60, 0x80, 60, 0}) + bytes({0x00, 0x90, 64, 100}) +
                             bytes({0x83, 0x60, 0x80, 64, 0}));
}

}  // namespace

TEST_CASE("Loop MIDI 35b: Noten, Tempo und Taktart einer einfachen Datei")
{
    MidiFehler fehler = MidiFehler::KeineNoten;
    const auto datei = liesMidi(einfache(), &fehler);
    REQUIRE(datei);
    CHECK(fehler == MidiFehler::Keiner);
    CHECK(datei->format == 0);
    CHECK(datei->ticksJeViertel == 480.0);
    REQUIRE(datei->stimmen.size() == 1);
    CHECK(datei->stimmen[0].kanal == 0);
    CHECK(datei->stimmen[0].noten == std::vector<MidiNote>{{0, 480, 60, 80}, {480, 960, 64, 100}});
    CHECK(datei->tempo == std::vector<MidiTempo>{{0, 100.0}});
    CHECK(datei->taktarten == std::vector<MidiTaktart>{{0, 3, 4}});
    CHECK(datei->ende == 960);
    CHECK(datei->ohneEnde == 0);
    CHECK_FALSE(datei->beschaedigt);
}

TEST_CASE("Loop MIDI 35b: laufender Status, Note-On mit Staerke 0 und dieselbe Taste zweimal")
{
    // laufender Status auch ueber ein Meta-Ereignis hinweg; zwei offene C4: das erste Note-Off gilt der aelteren
    const auto datei = liesMidi(kopf(0, 1) + spur(bytes({0x00, 0x90, 60, 80, 10, 60, 90}) + text(0x01, "x") +
                                                  bytes({10, 60, 0, 10, 60, 0}) + bytes({5, 62, 70})));
    REQUIRE(datei);
    REQUIRE(datei->stimmen.size() == 1);
    CHECK(datei->stimmen[0].noten == std::vector<MidiNote>{{0, 20, 60, 80}, {10, 30, 60, 90}, {35, 35, 62, 70}});
    CHECK(datei->ohneEnde == 1);
    CHECK_FALSE(datei->beschaedigt);
}

TEST_CASE("Loop MIDI 35b: Stimmen je Spur und Kanal, Regler je Kanal aus jeder Spur")
{
    const std::string dirigent = spur(text(0x03, "Mein St\xFC" "ck") + bytes({0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20}) +
                                      bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0}));
    // zwei Kanaele in einer Spur; das Pedal von Kanal 1 steht in der dritten Spur
    const std::string zwei = spur(text(0x03, "Klavier \xC3\xA4") + bytes({0x00, 0xC0, 0, 0x00, 0xC1, 33}) +
                                  bytes({0x00, 0x90, 60, 80, 0x00, 0x91, 36, 90, 20, 0x80, 60, 0, 0x00, 0x81, 36, 0}));
    const std::string regler = spur(bytes({5, 0xB0, 64, 127, 5, 64, 0, 0x00, 0xE1, 0, 0x60}) +
                                    bytes({0x00, 0x99, 38, 100, 5, 38, 0}));
    const auto datei = liesMidi(kopf(1, 3) + dirigent + zwei + regler);
    REQUIRE(datei);
    CHECK(datei->spuren == 3);
    CHECK(datei->titel == "Mein St\xC3\xBC" "ck");  // Latin-1 wird UTF-8
    REQUIRE(datei->stimmen.size() == 3);
    CHECK(datei->stimmen[0].name == "Klavier \xC3\xA4");
    CHECK(datei->stimmen[0].spur == 1);
    CHECK(datei->stimmen[1].kanal == 1);
    CHECK(datei->stimmen[2].kanal == kSchlagzeugKanal);
    CHECK(datei->tempo == std::vector<MidiTempo>{{0, 100.0}});  // zwei zur selben Zeit: der letzte gilt
    REQUIRE(datei->findeKanal(0, 0) != nullptr);
    CHECK(datei->findeKanal(0, 0)->regler == std::vector<MidiWert>{{5, 64, 127}, {10, 64, 0}});
    CHECK(datei->findeKanal(0, 0)->programme == std::vector<MidiWert>{{0, 0, 0}});
    REQUIRE(datei->findeKanal(0, 1) != nullptr);
    CHECK(datei->findeKanal(0, 1)->biegung == std::vector<MidiWert>{{10, 0, 4096}});
    CHECK(datei->findeKanal(0, 1)->programme == std::vector<MidiWert>{{0, 0, 33}});
    CHECK(datei->findeKanal(0, 5) == nullptr);
    CHECK(datei->notenZahl() == 3);
}

TEST_CASE("Loop MIDI 35b: zwei Ausgaenge trennen denselben Kanal")
{
    const std::string note = bytes({0x00, 0x90, 60, 80, 10, 60, 0});
    const auto datei = liesMidi(kopf(1, 2) + spur(bytes({0x00, 0xB0, 7, 50}) + note) +
                                spur(bytes({0x00, 0xFF, 0x21, 0x01, 0x01, 0x00, 0xB0, 7, 90}) + note));
    REQUIRE(datei);
    REQUIRE(datei->stimmen.size() == 2);
    CHECK(datei->stimmen[1].anschluss == 1);
    REQUIRE(datei->findeKanal(1, 0) != nullptr);
    CHECK(datei->findeKanal(1, 0)->regler == std::vector<MidiWert>{{0, 7, 90}});
    CHECK(datei->findeKanal(0, 0)->regler == std::vector<MidiWert>{{0, 7, 50}});
}

TEST_CASE("Loop MIDI 35b: Zeit in Sekunden (SMPTE) und die RIFF-Huelle")
{
    // 25 Bilder mal 40 Ticks = 1000 Ticks je Sekunde, bei 120 BPM 500 je Viertel; ein Tempo der Datei gilt nicht
    const std::string inhalt = kopf(0, 1, 0xE728) + spur(bytes({0x00, 0xFF, 0x51, 0x03, 0x09, 0x27, 0xC0, 0x00, 0x90, 60, 80, 0x83, 0x74, 60, 0}));
    const auto datei = liesMidi(inhalt);
    REQUIRE(datei);
    CHECK(datei->ticksJeViertel == doctest::Approx(500.0));
    CHECK(datei->tempo == std::vector<MidiTempo>{{0, 120.0}});
    CHECK(datei->ende == 500);

    const std::string roh = einfache();
    const auto klein = [](std::size_t n)
    {
        std::string aus;
        for (int i = 0; i < 4; ++i) aus += static_cast<char>((n >> (8 * i)) & 0xFF);
        return aus;
    };
    const auto huelle = liesMidi("RIFF" + klein(roh.size() + 12) + "RMIDdata" + klein(roh.size()) + roh);
    REQUIRE(huelle);
    CHECK(huelle->stimmen == liesMidi(roh)->stimmen);
}

TEST_CASE("Loop MIDI 35b: was keine MIDI-Datei ist, wird mit Grund abgelehnt")
{
    const auto grund = [](const std::string& inhalt)
    {
        MidiFehler fehler = MidiFehler::Keiner;
        CHECK_FALSE(liesMidi(inhalt, &fehler));
        return fehler;
    };
    CHECK(grund("") == MidiFehler::KeineMidiDatei);
    CHECK(grund("{\"format\": \"lumiviz-loop\"}") == MidiFehler::KeineMidiDatei);
    CHECK(grund(kopf(0, 1, 0)) == MidiFehler::KeineMidiDatei);
    CHECK(grund(kopf(7, 1)) == MidiFehler::KeineMidiDatei);
    CHECK(grund(kopf(2, 1) + spur(bytes({0x00, 0x90, 60, 80, 10, 60, 0}))) == MidiFehler::Format2);
    CHECK(grund(kopf(0, 1) + spur({})) == MidiFehler::KeineNoten);
}

TEST_CASE("Loop MIDI 35b: ein Schaden kostet nur den Rest seiner Spur")
{
    const std::string gut = spur(bytes({0x00, 0x91, 50, 80, 10, 50, 0}));
    // ein Datenbyte ueber 127 hinter der ersten Note
    const auto datei = liesMidi(kopf(1, 2) + spur(bytes({0x00, 0x90, 60, 80, 10, 60, 0, 0x00, 61, 200, 5, 62, 80})) + gut);
    REQUIRE(datei);
    CHECK(datei->beschaedigt);
    REQUIRE(datei->stimmen.size() == 2);
    CHECK(datei->stimmen[0].noten == std::vector<MidiNote>{{0, 10, 60, 80}});
    CHECK(datei->stimmen[1].noten == std::vector<MidiNote>{{0, 10, 50, 80}});
}

TEST_CASE("Loop MIDI 35b: jede Kuerzung und jedes veraenderte Byte bleibt ohne Absturz und in den Grenzen")
{
    const std::string ganz = einfache();
    const auto pruefe = [](const std::string& inhalt)
    {
        const auto datei = liesMidi(inhalt);
        if (!datei) return true;
        bool gut = datei->ticksJeViertel > 0.0 && datei->notenZahl() > 0;
        for (const MidiStimme& stimme : datei->stimmen)
            for (const MidiNote& note : stimme.noten)
                gut = gut && note.anfang >= 0 && note.ende >= note.anfang && note.ende <= datei->ende && note.hoehe >= 0 &&
                      note.hoehe <= 127 && note.staerke >= 1 && note.staerke <= 127;
        for (const MidiTempo& tempo : datei->tempo) gut = gut && tempo.bpm > 0.0;
        for (const MidiTaktart& takt : datei->taktarten) gut = gut && takt.zaehler > 0 && takt.nenner > 0;
        return gut;
    };
    bool alleGut = true;
    for (std::size_t n = 0; n <= ganz.size(); ++n) alleGut = alleGut && pruefe(ganz.substr(0, n));
    for (std::size_t i = 0; i < ganz.size(); ++i)
        for (int wert = 0; wert < 256; ++wert)
        {
            std::string anders = ganz;
            anders[i] = static_cast<char>(wert);
            alleGut = alleGut && pruefe(anders);
        }
    CHECK(alleGut);
    // mitten in der Spur abgeschnitten: die erste Note bleibt, die Datei gilt als beschaedigt
    const auto halb = liesMidi(ganz.substr(0, ganz.size() - 10));
    REQUIRE(halb);
    CHECK(halb->beschaedigt);
    CHECK(halb->stimmen[0].noten[0] == MidiNote{0, 480, 60, 80});
}

TEST_CASE("Loop MIDI 35b Messfall: echte Dateien, je Datei Zahlen zum Vergleich")
{
    const char* ordner = std::getenv("LUMIVIZ_MIDI_ORDNER");
    const char* bericht = std::getenv("LUMIVIZ_MIDI_BERICHT");
    if (ordner == nullptr || bericht == nullptr)
    {
        MESSAGE("LUMIVIZ_MIDI_ORDNER und LUMIVIZ_MIDI_BERICHT nicht gesetzt - nichts gelesen");
        return;
    }
    std::ofstream aus(bericht, std::ios::binary);
    REQUIRE(aus.good());
    int zahl = 0;
    for (const auto& eintrag : std::filesystem::recursive_directory_iterator(ordner))
    {
        if (eintrag.path().extension() != ".mid") continue;
        std::ifstream ein(eintrag.path(), std::ios::binary);
        const std::string inhalt{std::istreambuf_iterator<char>(ein), std::istreambuf_iterator<char>()};
        const auto datei = liesMidi(inhalt);
        INFO(eintrag.path().filename().string());
        REQUIRE(datei);
        CHECK_FALSE(datei->beschaedigt);
        // eine Quersumme, die an jeder Zeit, Hoehe und Staerke haengt
        std::uint64_t summe = 0;
        for (const MidiStimme& stimme : datei->stimmen)
            for (const MidiNote& note : stimme.noten)
                summe += static_cast<std::uint64_t>(note.anfang * 3 + note.ende * 5 + 1) *
                         static_cast<std::uint64_t>(note.hoehe * 128 + note.staerke) * static_cast<std::uint64_t>(stimme.kanal + 1);
        std::size_t regler = 0;
        for (const MidiKanal& kanal : datei->kanaele) regler += kanal.regler.size();
        aus << eintrag.path().filename().string() << '\t' << datei->spuren << '\t' << datei->notenZahl() << '\t' << datei->ohneEnde
            << '\t' << summe << '\t' << regler << '\t' << datei->tempo.size() << '\n';
        ++zahl;
    }
    CHECK(zahl > 0);
}
