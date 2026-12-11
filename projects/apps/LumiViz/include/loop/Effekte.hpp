/**
 * @file Effekte.hpp
 * @brief Loop: die Effekte am Clip als Rechenbausteine — Verzerrer, Echo, Hall
 *        (docs/audio/Loop_Konzept.md §4g, Entscheide Patrik S113: E2 b, G1 b)
 *
 * Nach G1 b rechnen die Effekte eines Clips im Ton-Thread Block fuer Block
 * mit. Hier stehen nur die Bausteine: sie kennen weder den Loop noch die
 * Engine. Eine `EffektKette` ist das, was EIN Clip braucht — die Bausteine
 * seiner Reihe (Filter, Verzerrer, Echo, Hall), in ihrer Folge (Stufe 16b).
 *
 * Das Gedaechtnis des Loops sitzt hier (der Rechenkern bleibt ohne): Echo und
 * Hall klingen nach. Dieselbe Eingabe ergibt dieselbe Ausgabe, gleich in
 * welchen Bloecken gerechnet wird — so laesst sich alles ohne Ton pruefen.
 *
 * **Im Ton-Thread** erlaubt: `rechne` und `leere` — sie holen keinen Speicher.
 * **Nicht im Ton-Thread:** `richteEin` (legt die Verzoegerungen an).
 */
#pragma once

#include "loop/Loop.hpp"

#include <array>
#include <cstdint>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// Wie lange ein Clip mit diesen Effekten nach seinem letzten Ton noch
/// klingt, in Sekunden — bis Echo und Hall um 60 dB gefallen sind. 0, wenn
/// weder Echo noch Hall an ist. Stehen mehrere in der Reihe, zaehlt jeder.
[[nodiscard]] double nachklangSekunden(const ClipEffekte& effekte, double bpm);

/// Verzerrer: formt den Augenblickswert um, danach ein Tiefpass fuer die
/// Klangfarbe. Leises wird lauter, die Spitze nicht: eine Eingabe bis 1
/// bleibt bis 1.
class Verzerrer
{
public:
    void richteEin(const ClipVerzerrung& werte, int rate);
    void leere();
    void rechne(float* stereo, int frames);
    void uebernimm(Verzerrer& alt) { m_zustand = alt.m_zustand; }

private:
    bool m_an = false;
    float m_staerke = 0.0f;  ///< 8 * Drive
    float m_norm = 1.0f;     ///< 1 / tanh(m_staerke)
    float m_tief = 1.0f;     ///< Beiwert des Tiefpasses, 1 = offen
    float m_mix = 1.0f;
    std::array<float, 2> m_zustand{};
};

/// Echo: eine Verzoegerung mit Rueckfuehrung, in der Rueckfuehrung ein
/// Tiefpass (jede Wiederholung wird dunkler). Links und rechts getrennt.
class EchoEffekt
{
public:
    /// `bpm` bestimmt die Laenge: die Zeit ist ein Notenwert. Mit `langsamstesBpm` > 0 (der Loop
    /// traegt eine Tempo-Spur, SPT-3, TP1 a) **gleitet** die Verzoegerung mit dem Tempo, das
    /// `setzeTempo` je Block nennt; der Speicher reicht fuer das langsamste Tempo. In einer Rampe
    /// aendert sich dabei die Tonhoehe der Wiederholungen leicht, wie beim Bandecho.
    void richteEin(const ClipEcho& werte, int rate, double bpm, double langsamstesBpm = 0.0);
    /// Nur gleitend: das Tempo am Anfang und am Ende des naechsten Blocks; dazwischen gleitet die
    /// Verzoegerung linear. Holt keinen Speicher.
    void setzeTempo(double bpmAnfang, double bpmEnde);
    void leere();
    void rechne(float* stereo, int frames);
    /// Die Verzoegerung in Abtastwerten; 0 = aus. Gleitend die am Anfang des naechsten Blocks.
    [[nodiscard]] int verzoegerung() const;
    /// Das Gedaechtnis von `alt` uebernehmen, wenn es passt (dieselbe
    /// Verzoegerung, gleitend derselbe Speicher); `alt` hat danach dieses. Holt keinen Speicher.
    void uebernimm(EchoEffekt& alt);

private:
    void rechneGleitend(float* stereo, int frames);

    bool m_an = false;
    int m_laenge = 0;  ///< fest die Verzoegerung; gleitend die Laenge des Speichers
    int m_stelle = 0;
    bool m_gleitend = false;
    double m_schlaegeMalRate = 0.0;  ///< gleitend: Schlaege der Echo-Zeit mal 60 mal Rate
    double m_verzoegerungVon = 0.0;  ///< gleitend: Verzoegerung am Anfang des Blocks, in Abtastwerten
    double m_verzoegerungBis = 0.0;
    float m_feedback = 0.0f;
    float m_daempfung = 0.0f;
    float m_mix = 0.0f;
    std::vector<float> m_speicher;  ///< Stereo, `2 * m_laenge`
    std::array<float, 2> m_zustand{};
};

/// Hall: acht gedaempfte Kammfilter nebeneinander, danach vier Allpaesse, je
/// Seite — die Bauart von Freeverb (Jezar, gemeinfrei). Die Rueckfuehrung
/// jedes Kamms folgt aus `sekunden`: nach dieser Zeit ist er um 60 dB gefallen.
class HallEffekt
{
public:
    void richteEin(const ClipHall& werte, int rate);
    void leere();
    void rechne(float* stereo, int frames);
    /// Wie beim Echo: nur, wenn alle Laengen gleich sind (dieselbe Groesse).
    void uebernimm(HallEffekt& alt);

private:
    static constexpr int kKaemme = 8;
    static constexpr int kAllpaesse = 4;
    struct Kamm
    {
        std::vector<float> speicher;
        int stelle = 0;
        float feedback = 0.0f;
        float zustand = 0.0f;
    };
    struct Allpass
    {
        std::vector<float> speicher;
        int stelle = 0;
    };

    bool m_an = false;
    float m_daempfung = 0.0f;
    float m_mix = 0.0f;
    std::array<std::array<Kamm, kKaemme>, 2> m_kaemme;
    std::array<std::array<Allpass, kAllpaesse>, 2> m_allpaesse;
};

/// Filter (Stufe 16b; Entscheid Patrik S117, K3 a): Tiefpass, Hochpass oder
/// Bandpass zweiter Ordnung mit der Grenze in Hertz — er folgt keiner
/// Tonhoehe und keiner Huellkurve. Die Resonanz wirkt wie am Filter einer
/// Schicht: die Guete waechst von 0,707 bis rund 11, bei Tiefpass und
/// Hochpass wird der Ton dabei leiser gestellt. Links und rechts getrennt.
class FilterEffekt
{
public:
    void richteEin(const ClipFilter& werte, int rate);
    void leere();
    void rechne(float* stereo, int frames);
    void uebernimm(FilterEffekt& alt) { m_zustand = alt.m_zustand; }

private:
    struct Zustand
    {
        double x1 = 0.0;
        double x2 = 0.0;
        double y1 = 0.0;
        double y2 = 0.0;
    };
    bool m_an = false;
    double m_b0 = 1.0;
    double m_b1 = 0.0;
    double m_b2 = 0.0;
    double m_a1 = 0.0;
    double m_a2 = 0.0;
    double m_laut = 1.0;
    std::array<Zustand, 2> m_zustand{};
};

/// Sidechain (Stufe 15l, Entscheide Patrik WV5 a, ST1 a): senkt den Ton, wenn das
/// Steuersignal laut ist. Die Huelle folgt der Spitze beider Seiten des Steuersignals
/// (Attack beim Steigen, Release beim Fallen, Tiefpaesse erster Ordnung), hoechstens 1;
/// der Ton wird um `tiefeDb` mal Huelle dB leiser. Ohne Steuersignal bleibt er, wie er ist.
class SidechainEffekt
{
public:
    void richteEin(const ClipSidechain& werte, int rate);
    void leere() { m_huelle = 0.0f; }
    /// `steuer`: der Block des genannten Kanals (Stereo, `2 * frames` Werte); nullptr = keins.
    void rechne(float* stereo, int frames, const float* steuer);
    void uebernimm(SidechainEffekt& alt) { m_huelle = alt.m_huelle; }

private:
    bool m_an = false;
    float m_tiefe = 0.0f;   ///< ln(10) / 20 · `tiefeDb`: der Faktor ist exp(−m_tiefe · Huelle)
    float m_attack = 1.0f;  ///< Beiwert beim Steigen
    float m_release = 1.0f; ///< Beiwert beim Fallen
    float m_huelle = 0.0f;
};

/// Was ein Clip braucht: die Bausteine seiner Reihe, von vorn nach hinten
/// (seit Stufe 16b; davor fest Verzerrer, Echo, Hall). Ein ausgeschalteter
/// Baustein steht in der Kette und wird uebersprungen.
class EffektKette
{
public:
    /// Die Werte uebernehmen und die Verzoegerungen anlegen; das Gedaechtnis
    /// ist danach leer. Holt Speicher — nicht im Ton-Thread.
    void richteEin(const ClipEffekte& effekte, int rate, double bpm, double langsamstesBpm = 0.0);
    /// SPT-3: das Tempo am Anfang und Ende des naechsten Blocks an jedes gleitende Echo.
    void setzeTempo(double bpmAnfang, double bpmEnde);
    /// Echo und Hall vergessen, was sie gehoert haben (nach einem weiten
    /// Sprung der Stelle, G1 b). Holt keinen Speicher.
    void leere();
    /// Einen Block am Ort umrechnen (Stereo, `2 * frames` Werte). `steuer` (Stufe 15l): je
    /// Baustein der Reihe der Block seines Steuersignals oder nullptr; ohne `steuer` hat
    /// keiner eins.
    void rechne(float* stereo, int frames, const float* const* steuer = nullptr);
    [[nodiscard]] bool an() const { return m_an; }
    /// Von der Kette desselben Clips aus dem Programm davor uebernehmen, was
    /// an Gedaechtnis passt: aendert jemand nur Mix, Feedback, Decay oder
    /// Damping — oder das Muster —, reisst der Nachklang nicht ab. Aendert
    /// sich die Echo-Zeit, das Tempo oder die Groesse des Raums, beginnt
    /// dieser Effekt leer. Zusammen gehoeren der erste Baustein einer Art
    /// hier und der erste dort, der zweite und der zweite — wer einen
    /// Baustein verschiebt oder einen anderer Art dazusetzt, reisst nichts
    /// ab. Im Ton-Thread erlaubt: holt keinen Speicher.
    void uebernimm(EffektKette& alt);

private:
    using Glied = std::variant<FilterEffekt, Verzerrer, EchoEffekt, HallEffekt, SidechainEffekt>;
    bool m_an = false;
    std::vector<Glied> m_glieder;  ///< je Baustein der Reihe eines, in ihrer Folge
};

}  // namespace lumi::loop
