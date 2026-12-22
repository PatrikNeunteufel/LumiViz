/**
 * @file MidiSchreiben.cpp
 * @brief Loop: eine Standard-MIDI-Datei schreiben (Stufe 35f)
 */
#include "loop/MidiSchreiben.hpp"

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

/// Die Folge zu einer Zeit (siehe Kopf).
enum Rang : int
{
    kMeta = 0,
    kDirigent = 1,
    kNoteAus = 2,
    kProgramm = 3,
    kRegler = 4,
    kBiegung = 5,
    kNoteAn = 6,
};

struct Ereignis
{
    std::int64_t tick = 0;
    int rang = kMeta;
    std::size_t folge = 0;
    std::string bytes;
};

void gross(std::string& ziel, std::uint32_t wert, int laenge)
{
    for (int i = laenge - 1; i >= 0; --i) ziel += static_cast<char>((wert >> (8 * i)) & 0xFF);
}

/// Eine Zahl veraenderlicher Laenge.
void laenge(std::string& ziel, std::uint64_t wert)
{
    wert = std::min<std::uint64_t>(wert, 0x0FFFFFFF);  // die Norm traegt hoechstens vier Bytes
    std::string teil(1, static_cast<char>(wert & 0x7F));
    for (wert >>= 7; wert > 0; wert >>= 7) teil.insert(teil.begin(), static_cast<char>((wert & 0x7F) | 0x80));
    ziel += teil;
}

std::string meta(int art, const std::string& inhalt)
{
    std::string aus{static_cast<char>(0xFF), static_cast<char>(art)};
    laenge(aus, inhalt.size());
    return aus + inhalt;
}

std::string kanalNachricht(int status, int kanal, int a, int b, bool zwei = true)
{
    std::string aus{static_cast<char>(status | (kanal & 0x0F)), static_cast<char>(std::clamp(a, 0, 127))};
    if (zwei) aus += static_cast<char>(std::clamp(b, 0, 127));
    return aus;
}

/// Eine Spur als Block `MTrk`.
std::string spurBlock(std::vector<Ereignis> ereignisse)
{
    std::stable_sort(ereignisse.begin(), ereignisse.end(), [](const Ereignis& x, const Ereignis& y)
                     { return std::tie(x.tick, x.rang, x.folge) < std::tie(y.tick, y.rang, y.folge); });
    std::string inhalt;
    std::int64_t jetzt = 0;
    for (const Ereignis& e : ereignisse)
    {
        const std::int64_t tick = std::max(e.tick, jetzt);
        laenge(inhalt, static_cast<std::uint64_t>(tick - jetzt));
        inhalt += e.bytes;
        jetzt = tick;
    }
    inhalt += '\0';
    inhalt += meta(0x2F, {});
    std::string aus = "MTrk";
    gross(aus, static_cast<std::uint32_t>(inhalt.size()), 4);
    return aus + inhalt;
}

}  // namespace

std::string schreibeMidi(const MidiDatei& datei)
{
    int spuren = std::max(1, datei.spuren);
    for (const MidiStimme& s : datei.stimmen) spuren = std::max(spuren, s.spur + 1);
    std::vector<std::vector<Ereignis>> inhalt(static_cast<std::size_t>(spuren));
    const auto dazu = [&inhalt](int spur, std::int64_t tick, int rang, std::string bytes)
    {
        std::vector<Ereignis>& liste = inhalt[static_cast<std::size_t>(std::max(0, spur))];
        liste.push_back({std::max<std::int64_t>(0, tick), rang, liste.size(), std::move(bytes)});
    };

    // Kopf jeder Spur: Name, Texte, Ausgang
    for (int spur = 0; spur < spuren; ++spur)
    {
        std::string name = spur == 0 ? datei.titel : std::string();
        std::vector<std::string> texte;
        int anschluss = 0;
        bool erste = true;
        for (const MidiStimme& s : datei.stimmen)
        {
            if (s.spur != spur) continue;
            if (erste)
            {
                if (spur != 0) name = s.name;
                anschluss = s.anschluss;
                erste = false;
            }
            for (const std::string& t : s.texte)
                if (std::find(texte.begin(), texte.end(), t) == texte.end()) texte.push_back(t);
        }
        if (!name.empty()) dazu(spur, 0, kMeta, meta(0x03, name));
        for (const std::string& t : texte) dazu(spur, 0, kMeta, meta(0x01, t));
        if (anschluss != 0) dazu(spur, 0, kMeta, meta(0x21, std::string(1, static_cast<char>(anschluss & 0x7F))));
    }

    // Tempo und Taktart in Spur 0
    for (const MidiTempo& t : datei.tempo)
    {
        if (t.bpm <= 0.0) continue;
        const auto mikro = static_cast<std::uint32_t>(std::clamp(std::llround(60'000'000.0 / t.bpm), 1LL, 0xFFFFFFLL));
        std::string inhaltTempo;
        gross(inhaltTempo, mikro, 3);
        dazu(0, t.tick, kDirigent, meta(0x51, inhaltTempo));
    }
    for (const MidiTaktart& t : datei.taktarten)
    {
        int hoch = 0;
        while ((1 << hoch) < t.nenner && hoch < 6) ++hoch;
        const std::string werte{static_cast<char>(std::clamp(t.zaehler, 1, 255)), static_cast<char>(hoch), static_cast<char>(24),
                                static_cast<char>(8)};
        dazu(0, t.tick, kDirigent, meta(0x58, werte));
    }

    // Noten je Stimme
    for (const MidiStimme& s : datei.stimmen)
        for (const MidiNote& n : s.noten)
        {
            dazu(s.spur, n.anfang, kNoteAn, kanalNachricht(0x90, s.kanal, n.hoehe, std::clamp(n.staerke, 1, 127)));
            dazu(s.spur, std::max(n.ende, n.anfang), kNoteAus, kanalNachricht(0x80, s.kanal, n.hoehe, 0));
        }

    // Regler, Pitch Bend, Programme in der Spur der ersten Stimme des Kanals
    for (const MidiKanal& k : datei.kanaele)
    {
        int spur = 0;
        const auto erste = std::find_if(datei.stimmen.begin(), datei.stimmen.end(), [&k](const MidiStimme& s)
                                        { return s.anschluss == k.anschluss && s.kanal == k.kanal; });
        if (erste != datei.stimmen.end()) spur = erste->spur;
        for (const MidiWert& w : k.programme) dazu(spur, w.tick, kProgramm, kanalNachricht(0xC0, k.kanal, w.wert, 0, false));
        for (const MidiWert& w : k.regler) dazu(spur, w.tick, kRegler, kanalNachricht(0xB0, k.kanal, w.nummer, w.wert));
        for (const MidiWert& w : k.biegung)
        {
            const int wert = std::clamp(w.wert, -8192, 8191) + 8192;
            dazu(spur, w.tick, kBiegung, kanalNachricht(0xE0, k.kanal, wert & 0x7F, wert >> 7));
        }
    }

    std::string aus = "MThd";
    gross(aus, 6, 4);
    gross(aus, 1, 2);
    gross(aus, static_cast<std::uint32_t>(spuren), 2);
    gross(aus, static_cast<std::uint32_t>(std::clamp(std::lround(datei.ticksJeViertel), 1L, 0x7FFFL)), 2);
    for (std::vector<Ereignis>& spur : inhalt) aus += spurBlock(std::move(spur));
    return aus;
}

}  // namespace lumi::loop::midi
