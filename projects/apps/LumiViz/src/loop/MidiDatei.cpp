/**
 * @file MidiDatei.cpp
 * @brief Loop: eine Standard-MIDI-Datei lesen (Stufe 35b)
 */
#include "loop/MidiDatei.hpp"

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
class Leser
{
public:
    explicit Leser(std::string_view bytes) : m_bytes(bytes) {}

    [[nodiscard]] bool gut() const { return m_gut; }
    [[nodiscard]] bool amEnde() const { return m_ort >= m_bytes.size(); }
    [[nodiscard]] std::size_t rest() const { return m_bytes.size() - m_ort; }

    int byte()
    {
        if (amEnde())
        {
            m_gut = false;
            return 0;
        }
        return static_cast<unsigned char>(m_bytes[m_ort++]);
    }
    /// Das naechste Byte, ohne es zu verbrauchen; 0 am Ende.
    [[nodiscard]] int schau() const { return amEnde() ? 0 : static_cast<unsigned char>(m_bytes[m_ort]); }
    std::uint32_t zahl(int bytes)
    {
        std::uint32_t wert = 0;
        for (int i = 0; i < bytes; ++i) wert = (wert << 8) | static_cast<std::uint32_t>(byte());
        return wert;
    }
    /// Eine Zahl veraenderlicher Laenge, nach der Norm hoechstens vier Bytes.
    std::uint32_t laenge()
    {
        std::uint32_t wert = 0;
        for (int i = 0; i < 4; ++i)
        {
            const int b = byte();
            wert = (wert << 7) | static_cast<std::uint32_t>(b & 0x7F);
            if ((b & 0x80) == 0) return wert;
        }
        m_gut = false;
        return 0;
    }
    /// So viele Bytes am Stueck; reichen sie nicht, der Rest und `gut` false.
    std::string_view stueck(std::size_t bytes)
    {
        const std::size_t da = std::min(bytes, rest());
        if (da < bytes) m_gut = false;
        const std::string_view teil = m_bytes.substr(m_ort, da);
        m_ort += da;
        return teil;
    }

private:
    std::string_view m_bytes;
    std::size_t m_ort = 0;
    bool m_gut = true;
};

/// Ist der Text gueltiges UTF-8 (ohne ueberlange Formen und Surrogate)?
bool istUtf8(std::string_view text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto b = static_cast<unsigned char>(text[i]);
        const std::size_t folge = b < 0x80 ? 0 : b >= 0xC2 && b < 0xE0 ? 1 : b >= 0xE0 && b < 0xF0 ? 2 : b >= 0xF0 && b < 0xF5 ? 3 : 9;
        if (folge == 9 || i + folge >= text.size()) return false;
        for (std::size_t k = 1; k <= folge; ++k)
        {
            const auto c = static_cast<unsigned char>(text[i + k]);
            if ((c & 0xC0) != 0x80) return false;
            if (k == 1 && ((b == 0xE0 && c < 0xA0) || (b == 0xED && c > 0x9F) || (b == 0xF0 && c < 0x90) || (b == 0xF4 && c > 0x8F)))
                return false;
        }
        i += folge + 1;
    }
    return true;
}

/// Die Norm legt keine Kodierung fest: UTF-8, wenn es eines ist, sonst Latin-1. Steuerzeichen werden zu Leerzeichen,
/// Leerraum am Rand faellt weg.
std::string alsUtf8(std::string_view text)
{
    const bool utf8 = istUtf8(text);
    std::string aus;
    for (const char zeichen : text)
    {
        const auto b = static_cast<unsigned char>(zeichen);
        if (b < 0x20 || b == 0x7F) aus += ' ';
        else if (b < 0x80 || utf8) aus += zeichen;
        else
        {
            aus += static_cast<char>(0xC0 | (b >> 6));
            aus += static_cast<char>(0x80 | (b & 0x3F));
        }
    }
    const std::size_t erstes = aus.find_first_not_of(' ');
    if (erstes == std::string::npos) return {};
    return aus.substr(erstes, aus.find_last_not_of(' ') - erstes + 1);
}

using Ort = std::pair<int, int>;  ///< Ausgang, Kanal

/// Sammelt, was die Spuren gemeinsam fuellen.
struct Sammlung
{
    MidiDatei datei;
    std::map<Ort, MidiKanal> kanaele;
    bool smpte = false;  ///< Zeit in Sekunden: Tempo-Angaben gelten nicht
};

/// Eine Spur. false = sie war nicht bis zum Ende lesbar; was davor stand, ist uebernommen.
bool liesSpur(std::string_view bytes, int nummer, Sammlung& alles)
{
    Leser leser(bytes);
    std::int64_t tick = 0;
    int status = 0;
    int anschluss = 0;
    std::string name;
    std::vector<std::string> texte;  // Stufe 35f (ME4 a)
    std::map<Ort, std::vector<MidiNote>> noten;
    // je Ausgang, Kanal und Taste die offenen Noten, die aelteste zuerst: ein Note-Off beendet sie
    std::map<std::tuple<int, int, int>, std::deque<std::size_t>> offen;
    bool heil = true;

    while (!leser.amEnde())
    {
        const std::uint32_t delta = leser.laenge();
        if (!leser.gut() || leser.amEnde())
        {
            heil = false;
            break;
        }
        tick += delta;
        if (leser.schau() == 0xFF)
        {
            leser.byte();
            const int art = leser.byte();
            const std::uint32_t laenge = leser.laenge();
            Leser inhalt(leser.stueck(laenge));
            if (!leser.gut())
            {
                heil = false;
                break;
            }
            if (art == 0x2F) break;  // Ende der Spur
            if (art == 0x03 && name.empty()) name = alsUtf8(inhalt.stueck(laenge));
            else if (art == 0x01) texte.push_back(alsUtf8(inhalt.stueck(laenge)));
            else if (art == 0x21 && laenge >= 1) anschluss = inhalt.byte();
            else if (art == 0x51 && laenge >= 3 && !alles.smpte)
            {
                const std::uint32_t mikro = inhalt.zahl(3);
                if (mikro > 0) alles.datei.tempo.push_back({tick, 60'000'000.0 / mikro});
            }
            else if (art == 0x58 && laenge >= 2)
            {
                const int zaehler = inhalt.byte();
                const int hoch = inhalt.byte();
                if (zaehler > 0 && hoch <= 6) alles.datei.taktarten.push_back({tick, zaehler, 1 << hoch});
            }
            continue;
        }
        if (leser.schau() == 0xF0 || leser.schau() == 0xF7)
        {
            leser.byte();
            leser.stueck(leser.laenge());
            if (!leser.gut())
            {
                heil = false;
                break;
            }
            continue;
        }
        // Der Status einer Kanalnachricht gilt weiter, bis einer kommt — auch ueber Meta und SysEx hinweg: die Norm
        // verbietet es, manche Programme schreiben so.
        if ((leser.schau() & 0x80) != 0) status = leser.byte();
        if (status < 0x80 || status >= 0xF0)
        {
            heil = false;
            break;
        }
        const int art = status & 0xF0;
        const int kanal = status & 0x0F;
        const int a = leser.byte();
        const int b = art == 0xC0 || art == 0xD0 ? 0 : leser.byte();
        if (!leser.gut() || a > 127 || b > 127)
        {
            heil = false;
            break;
        }
        const Ort ort{anschluss, kanal};
        if (art == 0x90 && b > 0)
        {
            std::vector<MidiNote>& liste = noten[ort];
            offen[{anschluss, kanal, a}].push_back(liste.size());
            liste.push_back({tick, -1, a, b});
        }
        else if (art == 0x80 || art == 0x90)
        {
            const auto treffer = offen.find({anschluss, kanal, a});
            if (treffer != offen.end() && !treffer->second.empty())
            {
                noten[ort][treffer->second.front()].ende = tick;
                treffer->second.pop_front();
            }
        }
        else if (art == 0xB0 || art == 0xC0 || art == 0xE0)
        {
            MidiKanal& ziel = alles.kanaele[ort];
            if (art == 0xB0) ziel.regler.push_back({tick, a, b});
            else if (art == 0xC0) ziel.programme.push_back({tick, 0, a});
            else ziel.biegung.push_back({tick, 0, ((b << 7) | a) - 8192});
        }
    }

    if (nummer == 0) alles.datei.titel = name;
    for (auto& [ort, liste] : noten)
    {
        for (MidiNote& note : liste)
        {
            if (note.ende < 0)
            {
                note.ende = tick;
                ++alles.datei.ohneEnde;
            }
            alles.datei.ende = std::max(alles.datei.ende, note.ende);
        }
        std::stable_sort(liste.begin(), liste.end(), [](const MidiNote& x, const MidiNote& y)
                         { return std::tie(x.anfang, x.hoehe) < std::tie(y.anfang, y.hoehe); });
        alles.datei.stimmen.push_back({nummer, ort.first, ort.second, name, std::move(liste), texte});
    }
    return heil;
}

template <typename Werte>
void ordne(Werte& werte)
{
    std::stable_sort(werte.begin(), werte.end(), [](const auto& x, const auto& y) { return x.tick < y.tick; });
}

/// Nach der Zeit, je Zeit nur der letzte der Datei.
template <typename Werte>
void ordneEinzeln(Werte& werte)
{
    ordne(werte);
    Werte einzeln;
    for (const auto& wert : werte)
    {
        if (!einzeln.empty() && einzeln.back().tick == wert.tick) einzeln.back() = wert;
        else einzeln.push_back(wert);
    }
    werte = std::move(einzeln);
}

std::optional<MidiDatei> abgelehnt(MidiFehler grund, MidiFehler* fehler)
{
    if (fehler != nullptr) *fehler = grund;
    return std::nullopt;
}

/// Der Inhalt einer RIFF-Huelle (`RIFF … RMID`, darin `data`); sonst die Bytes selbst.
std::string_view ohneHuelle(std::string_view bytes)
{
    if (bytes.size() < 20 || !bytes.starts_with("RIFF") || bytes.substr(8, 4) != "RMID") return bytes;
    std::size_t ort = 12;
    while (ort + 8 <= bytes.size())
    {
        std::size_t laenge = 0;
        for (int i = 3; i >= 0; --i)
            laenge = (laenge << 8) | static_cast<unsigned char>(bytes[ort + 4 + static_cast<std::size_t>(i)]);
        if (bytes.substr(ort, 4) == "data") return bytes.substr(ort + 8, laenge);
        ort += 8 + laenge + (laenge & 1);
    }
    return bytes;
}

}  // namespace

const MidiKanal* MidiDatei::findeKanal(int anschluss, int kanal) const
{
    const auto treffer = std::find_if(kanaele.begin(), kanaele.end(), [&](const MidiKanal& k)
                                      { return k.anschluss == anschluss && k.kanal == kanal; });
    return treffer == kanaele.end() ? nullptr : &*treffer;
}

std::size_t MidiDatei::notenZahl() const
{
    std::size_t zahl = 0;
    for (const MidiStimme& stimme : stimmen) zahl += stimme.noten.size();
    return zahl;
}

std::optional<MidiDatei> liesMidi(std::string_view bytes, MidiFehler* fehler)
{
    if (fehler != nullptr) *fehler = MidiFehler::Keiner;
    Leser leser(ohneHuelle(bytes));
    if (leser.stueck(4) != "MThd") return abgelehnt(MidiFehler::KeineMidiDatei, fehler);
    const std::uint32_t kopf = leser.zahl(4);
    Sammlung alles;
    alles.datei.format = static_cast<int>(leser.zahl(2));
    leser.zahl(2);  // Zahl der Spuren: es zaehlt, was wirklich da ist
    const std::uint32_t teilung = leser.zahl(2);
    if (!leser.gut() || kopf < 6 || teilung == 0) return abgelehnt(MidiFehler::KeineMidiDatei, fehler);
    if (alles.datei.format == 2) return abgelehnt(MidiFehler::Format2, fehler);
    if (alles.datei.format > 2) return abgelehnt(MidiFehler::KeineMidiDatei, fehler);
    leser.stueck(kopf - 6);
    if ((teilung & 0x8000) != 0)
    {
        // Bilder je Sekunde (als negative Zahl; 29 steht fuer 30000/1001) mal Ticks je Bild
        const int bilder = 256 - static_cast<int>(teilung >> 8);
        const auto jeBild = static_cast<double>(teilung & 0xFF);
        if (jeBild <= 0.0) return abgelehnt(MidiFehler::KeineMidiDatei, fehler);
        const double jeSekunde = (bilder == 29 ? 30000.0 / 1001.0 : static_cast<double>(bilder)) * jeBild;
        alles.smpte = true;
        alles.datei.ticksJeViertel = jeSekunde / 2.0;
        alles.datei.tempo.push_back({0, 120.0});
    }
    else alles.datei.ticksJeViertel = static_cast<double>(teilung);

    while (!leser.amEnde())
    {
        const std::string_view art = leser.stueck(4);
        const std::uint32_t laenge = leser.zahl(4);
        if (!leser.gut()) break;  // ein Rest hinter der letzten Spur, kein ganzer Kopf mehr
        const std::string_view inhalt = leser.stueck(laenge);
        if (art == "MTrk")
        {
            if (!liesSpur(inhalt, alles.datei.spuren, alles)) alles.datei.beschaedigt = true;
            ++alles.datei.spuren;
            if (!leser.gut()) alles.datei.beschaedigt = true;
        }
        if (!leser.gut()) break;
    }

    MidiDatei& datei = alles.datei;
    if (datei.stimmen.empty()) return abgelehnt(MidiFehler::KeineNoten, fehler);
    for (auto& [ort, kanal] : alles.kanaele)
    {
        std::tie(kanal.anschluss, kanal.kanal) = ort;
        ordne(kanal.regler);
        ordne(kanal.biegung);
        ordne(kanal.programme);
        datei.kanaele.push_back(std::move(kanal));
    }
    ordneEinzeln(datei.tempo);
    ordneEinzeln(datei.taktarten);
    return std::move(alles.datei);
}

}  // namespace lumi::loop::midi
