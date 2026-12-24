/**
 * @file Schleife.hpp
 * @brief InstrumentModels, Kern `pluckedString` Rechenfassung 2: die Saitenschleife einer Note an ihren Stegpunkten
 *        (Instrumente_IC_Konzept.md GZ5 a, GZ5-1 a, ZU1 a, UL3 a, GZ8 a, DSP1 a; Schnittfolge 34k-7d-4 (a), 7d-5; Herleitung
 *        `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md`)
 *
 * Was der Bezug des Pruefstands (`proben/2026-11-26_S222_bezug_zupf.py`, `werte/zupf_pruefstand.txt`) geschlossen je
 * Frequenz rechnet, hier im Takt wie der Kandidat S200 (`proben/2026-11-16_S200_zeitbereich_kandidat.py`) — seit SU1 a
 * (S225) bei 96 kHz (`kSchleifenRate`), die Kraft zurueck auf den Takt des Kerns (`kKernRate`, 48 kHz) als jeder zweite
 * Wert: Quelle und Schleife tragen ueber 24 kHz nichts (die Bandgrenze der Quelle, VL5 a, darueber −120 dB; die Schleife
 * ist linear). Bei 48 kHz nahm der Steg „foh“ ueber 8 kHz 0,5–1,2 dB zu wenig ab — Cembalo 84 +0,066 LU, hohe Teiltoene
 * 11,5 % zu langsam (`proben/2026-11-28_S225_steg_zaehler.txt`):
 *
 * - **Quelle** (ZU1 a): die Welle, die der Zupf am Steg einspeist, je Saite genau aus der Frequenzantwort und mit einer FFT
 *   in den Takt gebracht (`quelleImTakt`, wie `quelle` des Bezugs): Kraftstufe F0 = T d L / (x_p (L − x_p)), Fingerbreite
 *   als Gauss-Tiefpass, Neigung je Stufe ohne Pegel mit dem Betrag 10^(Stufe k lb(f / 1 kHz) / 20) (GZ6 a; den Pegel traegt d),
 *   kausal als minimalphasiges Filter (VL2 a) zusammen mit der Bandgrenze (VL5 a: 1 bis 20 kHz, darueber auf −120 dB;
 *   `quellfilterKausal`), bei der Harfe die Geschwindigkeit beim Abloesen als verteilter
 *   Kraftstoss ueber das Dreieck; der Winkel teilt sie auf die zwei Polarisationen (senkrecht cos, parallel sin). Gerechnet
 *   auf der Geraden ω − i s₀ mit einer FFT fester Laenge (VL3 a: 2¹⁸ Werte, s₀ · Dauer = 8 wie der Pruefstand, genutzt die
 *   erste Haelfte), der Ton beginnt nach `vorlauf` (was vor dem Loslassen liegt — Vorschwinger der Bandgrenze, VL1 —
 *   faellt dorthin).
 * - **Umlauf** Steg → Sattel → Steg: je Saite und Polarisation das Umlauf-Filter (`umlauf::Umlauffilter`, UL3 a; aus der
 *   Tafel des Kerns, das Glied am Grundton gestimmt), mit dem ganzzahligen Verzug N ≥ 1 als Ringpuffer:
 *   v⁺[n] = g[n] − (H ∗ (u − v⁺))[n].
 * - **Steg** (GZ5 a): die Moden der Koerperdatei (`Steg::moden`, der Formwert des Stegpunkts senkrecht φ cos α, parallel
 *   φ sin α), „genau fuer stueckweise lineare Kraft“ diskretisiert (`moden_diskret` „foh“ des Kandidaten:
 *   z[n] = pol z[n−1] + B1 (e F)[n−1] + B0 (e F)[n], u = Re Σ e z), dazu der **Daempfer** ueber 5 kHz (GZ5-1 a) als sieben
 *   breite Moden (Q 1,5; Mitten 6 … 23 kHz) nur senkrecht, die Gewichte φ² ≥ 0 per NNLS an Re Y = n(f) φ_rms² / 4
 *   angepasst (`daempferAn`, wie `daempfer` des Bezugs). Der **Durchgriff** B0 macht den Steg in einem Schritt loesbar:
 *   (I + M Z) u = u_frei + 2 M Z v⁺ mit M = Σ Re B0 e eᵀ und Z = diag(√(T m)) je Saite und Polarisation, gleich
 *   F = Z A (2 v⁺ − u_frei) mit A = (I + M Z)⁻¹.
 * - **Mehrere Stegpunkte** (34k-7d-5, GZ8 a): die Moden der Datei koppeln sie, der Daempfer sitzt an jedem Punkt fuer
 *   sich (die dichten Moden sind von Punkt zu Punkt unabhaengig). Der Durchgriff geht ueber alle Punkte zugleich (DSP1 a;
 *   nur je Punkt geloest waere der Steg nicht passiv, `proben/2026-11-30_S227_durchgriff_punkte.txt`). Eine mitschwingende
 *   Saite (`gezupft` falsch) hat keine Quelle. LS3-2 a / LS3-2-1 a (S254): an einem Stegpunkt, an dem keine Saite gezupft
 *   wird, koppeln nur die Moden bis `mitschwingenBisHz` — die Formwerte darueber sind null (auch im Durchgriff), der
 *   Modenschritt ueberspringt sie (die Moden der Datei steigen nach Frequenz; sonst bleibt die Zeile lang und rechnet Nullen
 *   mit). Ohne Grenze Bit fuer Bit wie vorher.
 * - **Notenende** (ZN1 a): ein Daempfer am Sattel — derselbe Baustein wie der Lautenzug (GZ11 a). Ein Widerstand R dicht
 *   am Sattel (R ≫ Z₀) reflektiert die Welle mit (R − Z₀) / (R + Z₀) statt 1, fuer alle Teiltoene gleich (Herleitung §7);
 *   hier als Leitwert G = 1/R, ab `daempferAb` ueber `daempferRampe` Frames linear von 0 auf `daempferLeitwert` gefahren,
 *   Faktor (1 − Z₀ G) / (1 + Z₀ G) auf die zurueckkehrende Welle. `leitwertFuerAbklingen` gibt den Leitwert, mit dem die
 *   Saite ueber die Rampe um 60 dB faellt.
 * - **Lautenzug** (34k-7d-6; GZ11 a): ein Daempfer R im Abstand a vom Sattel (40 N s/m, 0,5 mm). Das Stueck dahinter ist kurz
 *   gegen jede Welle, eine Feder K = T / a; die Reflexion am Sattel im Takt ist ρ = F(z) A(z) z^m mit
 *   F = ((z₀ − R) s − K) / ((z₀ + R) s + K), bilinear (passiv fuer jedes R ≥ 0), und dem Vorziehen um Δ = 2 a f_s / c Takte:
 *   der Ring m = ⌊Δ + 0,3⌋ + 1 Takte kuerzer, der Rest m − Δ ein Allpass 1. Ordnung. |F| ≤ 1, |A| = 1 — die Schleife bleibt
 *   so passiv wie ohne (der Kipppunkt von GZ11 a, ZN1 a tritt nicht ein; gegen den geschlossenen Sattel ≤ 0,02 LU,
 *   `proben/2026-11-30_S228_lautenzug_takt.txt`). Die Quelle traegt die geschlossene Reflexion (`sattelBei`).
 * - **Tastenstoss** (34k-7d-6; GZ10 a, KQ30 a): ein Kraftstoss senkrecht auf den Boden am ersten Stegpunkt, ein Gauss um
 *   `vorlauf`. Er bewegt den Steg, an dem die Saiten haengen: u = u_frei + M (Z w + f), also F = Z A (2 v⁺ − u_frei − M f);
 *   der Boden traegt F + f (gegen die einfache Summe am Hoerort ≤ 0,06 LU,
 *   `proben/2026-11-30_S228_tastenstoss_kopplung.txt`).
 * - **Punkte im Ring** (34k-8d, ZG7 a; Palm mute): der Ring einer Saite an Punkten nahe am Steg geteilt (`Ringpunkt`) — je
 *   Stueck bis zum letzten Punkt ein Hin- und ein Rueckweg reinen Verzugs, an jedem Punkt die Streuung eines Widerstands,
 *   dahinter der Ring mit dem Umlauf-Filter, um zweimal den Abstand des letzten Punkts kuerzer. Die Quelle speist dort ein,
 *   um diesen Abstand frueher; am Steg kommt an, was der Rueckweg traegt. Ohne Punkte Bit fuer Bit wie vorher.
 * - **Slide** (34k-8d-4, ZG8 a, GW1 a, GW2 a): je Slide ein Widerstand am Saitenende ueber die Gleitdauer (wenigstens ein
 *   Umlauf), eine Glocke sin², die Spitze so, dass die Energie der Welle um den Verlust faellt (`Lagelauf::Gleitfenster`); ohne
 *   Buende traegt die zurueckkehrende Welle je Umlauf exp(m(t) − m(t − N)) (E / ω bleibt, `Lagelauf::gleitMass`), und beim
 *   glatten Verlaengern ruht kein Stueck. Ohne Slide Bit fuer Bit wie vorher.
 * - **Ausgang**: die Stegkraft je Stegpunkt (samt Tastenstoss); die senkrecht zur Decke gibt der Kern aus (GZ5 a).
 *
 * Mehrere Saiten eines Chors haengen am selben Stegpunkt und koppeln ueber ihn.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/HandPath.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"

#include <array>
#include <complex>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace lumi::core_models::zupf
{

/// Der Takt des Kerns nach aussen (Auftrag, Frames der Noten, Ausgang).
inline constexpr double kKernRate = 48000.0;
/// Der Takt der Schleife (SU1 a): Quelle, Umlauf, Steg und Daempfer.
inline constexpr double kSchleifenRate = umlauf::kRate;
/// So viele Takte der Schleife je Takt des Kerns.
inline constexpr std::size_t kUeberabtastung = static_cast<std::size_t>(kSchleifenRate / kKernRate);
static_assert(static_cast<double>(kUeberabtastung) * kKernRate == kSchleifenRate, "the loop rate is a multiple of the core rate");
/// Die FFT der Quelle (VL3 a): immer so viele Werte (5,46 s), genutzt die erste Haelfte.
inline constexpr std::size_t kQuelleLaenge = (std::size_t{1} << 18) * kUeberabtastung;
/// Die Gerade ω − i s₀ der Quelle, 1/s: s₀ · Dauer = 8 wie der Pruefstand (4 s · 2 1/s), VL3 a.
inline constexpr double kQuelleS0 = 8.0 * kSchleifenRate / static_cast<double>(kQuelleLaenge);
/// Das Raster der reellen Achse, auf dem das Quellfilter kausal wird (VL2 a, wie `NFEIN` des Bezugs: 2²¹ bei 48 kHz,
/// dieselbe Aufloesung in Hz).
inline constexpr std::size_t kNeigungFein = (std::size_t{1} << 21) * kUeberabtastung;
/// Die Bandgrenze der Quelle (VL5 a): Betrag 1 bis hier, darueber mit einem halben Kosinus bis kBandSperre auf den Boden
/// (wie der Bezug bis f_s / 2 bei 48 kHz), darueber der Boden.
inline constexpr double kBandDurchlass = 20000.0;
inline constexpr double kBandSperre = kKernRate / 2.0;
inline constexpr double kBandBodenDb = -120.0;
/// Die Mitten der breiten Moden des Daempfers (GZ5-1 a), Hz, und ihr Verlustfaktor (Q 1,5).
inline constexpr std::array<double, 7> kDaempferMitten = {6000.0, 7500.0, 9500.0, 12000.0, 15000.0, 19000.0, 23000.0};
inline constexpr double kDaempferVerlust = 1.0 / 1.5;

/// Der Zupf einer Note (an allen Saiten eines Chors derselbe).
struct Zupfangabe
{
    double ort = 0.16;          ///< x_p, m vom Steg
    double auslenkung = 0.004;  ///< d, m
    double winkelGrad = 30.0;   ///< gegen die Senkrechte der Decke
    double breite = 0.0075;     ///< Fingerbreite, m (Gauss-Tiefpass)
    double tempo = 0.0;         ///< Geschwindigkeit beim Abloesen, m/s (Harfe; 0 = keine)
    double neigung = 0.0;       ///< Stufe in dB (≤ 0) fuer die Neigung je Oktave (GZ6 a); 0 = keine
    double kipp = 0.0;          ///< k: dB je Oktave um 1 kHz je dB Stufe (Gitarre, Laute, Oud 0,16; Harfe, Cembalo 0)
    /// 34k-8d-2 (ZG5 a): beim Flageolett der Teilton n ≥ 2 — die Quelle sind dann die n Bilder der Zupfkraft (±F₀ / n an den
    /// Orten x_p + 2 L m / n der ungeraden Fortsetzung, `flageolettBilder`): genau die Teiltoene mit Knoten am Finger
    int teilton = 1;
    double kuppe = 0.0;         ///< Breite der Fingerkuppe, m: Gauss-Tiefpass der Bilder wie die Fingerbreite (ZG5 a (3))
    /// 34k-8d-3 (ZG8 a): Hammer-on und Tapping — statt des Zupfs geht das Saitenende in h / v um `endeHoehe` (h, m) zur Decke
    /// hin (`endeTempo`, v in m/s; 0 = ein Zupf). Die Quelle ist die Schnelle des Endes, die zum Steg laeuft:
    /// g = v_Ende e^(−i k L) mit v_Ende = −h (1 − e^(−i ω τ)) / (i ω τ), τ = h / v, und dem Quellfilter (Herleitung §10a), senkrecht
    double endeHoehe = 0.0;
    double endeTempo = 0.0;
};

/// 34k-8d-2 (ZG5 a): die Projektion einer Kraft bei `ort` auf die Teiltoene mit Knoten bei L / n (vom Sattel) — das Mittel
/// ueber die n Verschiebungen um 2 L / n der ungeraden, 2 L-periodischen Fortsetzung: n Kraefte ±1 / n an den gespiegelten
/// Orten (Ort vom Steg, Gewicht). Die Moden der Saite mit festen Enden sind sin(j π x / L), auch der steifen: das gilt genau.
[[nodiscard]] std::vector<std::pair<double, double>> flageolettBilder(double ort, double laenge, int teilton);

/// 34k-8c (ZG3 b): so viele Takte der Schleife gilt ein Umlauf-Filter einer Saite mit wechselnder Lage (0,25 ms).
inline constexpr long long kLageSchritt = 24;
/// Das Raster der Lage, auf dem `Lagelauf` den Verzug des Glieds vorrechnet (Halbtoene): bei 1/8 lag der Verzug zwischen den
/// Stellen bis 0,0103 Cent neben `filterAn`, bei 1/16 ein Viertel davon (UL2 a: Grundton ±0,1 Cent).
inline constexpr double kLageRaster = 0.0625;
/// Die Schleife rundet die Lage auf so viele Teile eines Halbtons und merkt sich das Filter je gerundeter Lage (ein Vibrato
/// kommt immer wieder an dieselben): hoechstens 0,05 Cent Rundung.
inline constexpr double kLageTeile = 1024.0;

/// 34k-8c (ZG3 b, GZ9 a): die Lage einer gegriffenen Saite des Satzes ueber die Zeit — Legato, Slide, Bend, Vibrato aus dem
/// `Handweg` als gleichwertige Laenge — und ihr Umlauf-Filter an jeder Lage: Kette und Verlust aus der Tafel (die Lage dafuer
/// in 0 … Buende gehalten), das Glied an Grundton und Verzug, die `gliedZielAmGrundton` auf einem Raster von `kLageRaster`
/// Halbtoenen vorrechnet, dazwischen linear (an den Stellen des Rasters genau `filterAn`).
class Lagelauf
{
public:
    /// 34k-8d-4 (ZG8 a, GW1 a): ein Slide als Widerstand am Saitenende ueber seine Gleitdauer — in den Takten der Schleife
    /// [`von`, `bis`) die Glocke a(t) = `spitze` · sin²(π (t − von) / (bis − von)), auf die zurueckkehrende Welle der Faktor
    /// (1 − a) / (1 + a) (a = z₀ G wie am Notenende, ZN1 a). `spitze` ist so gesucht, dass die Energie der Welle danach, gemittelt
    /// ueber ihre Phase, um `slideVerlustDb` faellt: 10 lg ⟨Π_k r(t_k)²⟩ ueber die Durchgaenge t_k einer Stelle am Ende (Abstand
    /// N = f_s / f₁ an der Lage); bei langen Fenstern gleich der Summe ueber die Umlaeufe. Hoechstens `kGleitSpitzeMax` (dann
    /// `erreicht` falsch).
    struct Gleitfenster
    {
        long long von = 0;
        long long bis = 0;
        double spitze = 0.0;
        bool erreicht = true;
    };
    static constexpr double kGleitSpitzeMax = 0.999;

    /// `lageStart`: die Lage am Anschlag (Halbtoene ueber der leeren Saite, mit dem Versatz eines verstimmten Chors);
    /// `vorlaufFrames`: so viele Frames (Takt des Kerns) nach dem Beginn der Note setzt der Ton ein — ab dort laeuft der Weg;
    /// `slideVerlustDb`: der Verlust je Slide (34k-8d-4; 0 = keiner, wie bis 34k-8d-3).
    Lagelauf(umlauf::Saitentafel tafel, umlauf::Saitenwerte werte, double lageStart, HandPath weg, long long vorlaufFrames,
             double slideVerlustDb = 0.0);

    /// Gilt der Lauf (jede Stelle des Rasters hat einen Grundton und ein Glied)?
    [[nodiscard]] bool gilt() const { return m_gilt; }
    /// Die Lage beim Takt der Schleife `takt`.
    [[nodiscard]] double lageBei(long long takt) const;
    /// 34k-8d-3: die gegriffene Lage beim Takt `takt` — die Hand ohne Biegung und Spuren (eine kuerzere Lage heisst, die
    /// Saite wird wirklich laenger; ein Bend aendert den Zug, nicht die Laenge).
    [[nodiscard]] double griffBei(long long takt) const;
    /// Das Filter an der Lage (die Lage im Raster gehalten); `std::nullopt`, wenn das Glied nicht passt.
    [[nodiscard]] std::optional<umlauf::Umlauffilter> filterAn(double lage) const;
    /// Der groesste ganzzahlige Verzug, der vorkommt (der Ring muss ihn tragen).
    [[nodiscard]] int verzugHoechstens() const { return m_verzugHoechstens; }
    /// Die Laenge an der Lage, m.
    [[nodiscard]] double laengeAn(double lage) const;

    /// 34k-8d-4: die Slides als Widerstand am Saitenende (siehe `Gleitfenster`), in der Folge des Wegs.
    [[nodiscard]] const std::vector<Gleitfenster>& gleitfenster() const { return m_gleiten; }
    /// a(t) beim Takt `takt` (0 ausserhalb aller Fenster).
    [[nodiscard]] double gleitDaempfung(long long takt) const;
    /// 34k-8d-4 (ZG8 a; Herleitung §10a): gleitet die Hand glatt (ohne Buende), haelt jeder Teilton E / ω (Pakarinen u. a. 2005)
    /// und die Schnelle waechst wie 1 / L. Das Mass m(t) = Σ ln(L vor dem Slide / L(t)), nur ueber gleitende Abschnitte (ein
    /// Legato springt, ein Bend aendert den Zug); die zurueckkehrende Welle traegt je Umlauf exp(m(t) − m(t − N)) — ueber die
    /// Umlaeufe genau L vorher / L nachher. Mit Buenden und ohne Slide 0.
    [[nodiscard]] double gleitMass(long long takt) const;
    /// Wirkt `gleitMass` irgendwo (bundlos und wenigstens ein Slide)?
    [[nodiscard]] bool gleitetGlatt() const { return m_glatt; }
    /// Gleitet die Hand beim Takt `takt` glatt (bundlos, in einem Slide)? Dann ruht beim Verlaengern kein neues Stueck — die
    /// Welle wird am Ende gedehnt (der Ring liest alte Takte noch einmal), den Pegel traegt `gleitMass`; die Ruhe gilt fuer
    /// Spruenge (Pull-off, Legato, Bund). `proben/2026-12-04_S236_slide_glatt.txt`: so gegen die Saite mit bewegtem Ende nach
    /// d'Alembert ≤ 0,11 dB bis 7 Halbtoene, mit Ruhe und Faktor zusammen abwaerts doppelt (−6,30 statt −3,51 dB).
    [[nodiscard]] bool gleitetGlattBei(long long takt) const;
    /// Der Umlauf beim Takt `takt` in Takten der Schleife: f_s / f₁ an der Lage (je `kLageSchritt` Takte). Nicht der Verzug des
    /// Rings — den Rest des Umlaufs tragen Glied und Kette des Filters. f₁ aus dem Raster der Glieder, dazwischen linear (UB1 a,
    /// S238: so wie das Glied gestimmt ist; der genaue Grundton je Block kostete am glatten Slide bis 156 % der Echtzeit).
    [[nodiscard]] double umlaufBei(long long takt) const;

private:
    /// Der Frame des Wegs beim Takt der Schleife (vor dem Einsatz 0).
    [[nodiscard]] long long frameBei(long long takt) const;

    umlauf::Saitentafel m_tafel;
    umlauf::Saitenwerte m_werte;
    double m_start = 0.0;
    HandPath m_weg;
    long long m_vorlauf = 0;
    std::vector<Gleitfenster> m_gleiten;
    bool m_glatt = false;
    double m_von = 0.0;  ///< die erste Stelle des Rasters
    std::vector<umlauf::GliedZiel> m_ziele;
    int m_verzugHoechstens = 0;
    bool m_gilt = false;
};

/// 34k-8d (ZG7 a): ein Punkt im Ring nahe am Steg — die Hand als Widerstand R an der Saite. Die Welle laeuft vom Steg bis zum
/// letzten Punkt als reiner Verzug auf ganzen Takten (ohne Dispersion und Verlust), an jedem Punkt geht sie mit −ρ / (2 + ρ)
/// zurueck und mit 2 / (2 + ρ) durch (Pakarinen 2005; Herleitung §10a); der Rest des Rings traegt das ganze Umlauf-Filter, der
/// Umlauf bleibt ohne Widerstand genau der der Saite. Die Quelle des Zupfs speist hinter dem letzten Punkt ein.
struct Ringpunkt
{
    std::size_t takte = 1;  ///< Abstand vom Steg in Takten der Schleife (ein Weg), streng steigend, ≥ 1
    double rho = 0.0;       ///< ρ = R / z₀ (≥ 0)
};

/// 34k-8d-3 (ZG8 a; Herleitung §10a, `proben/2026-12-03_S234_legato_sprung.py`): die Saite wird laenger (Pull-off, ein Slide
/// abwaerts) — das neue Stueck ruht. Im Ring (`ring`, geschrieben wird an `stelle`, gelesen `alt` Takte dahinter) liegt es in
/// der Mitte, wo die Welle am Ende umkehrt: die aelteren `alt` / 2 Takte ruecken um `neu` − `alt` nach hinten, dazwischen null;
/// gelesen wird danach `neu` Takte dahinter. Ohne das liest der Ring alte Takte noch einmal (einzelne Teiltoene bis ±6 dB).
/// Verlangt `alt` < `neu` < Groesse des Rings.
void ruheInDieMitte(std::vector<double>& ring, std::size_t stelle, std::size_t alt, std::size_t neu, std::size_t davor = 0);

/// Eine Saite in der Schleife.
struct SchleifenSaite
{
    umlauf::Saitenwerte werte;
    double laenge = 0.0;            ///< schwingende Laenge, m
    umlauf::Umlauffilter filter;    ///< mit gestimmtem Glied (N ≥ 1)
    long long daempferAb = -1;      ///< ZN1 a: ab diesem Frame (Takt des Kerns) setzt der Daempfer an; −1 = keiner
    long long daempferRampe = 0;    ///< so viele Frames (Takt des Kerns) bis zum vollen Leitwert (0 = sofort)
    double daempferLeitwert = 0.0;  ///< G = 1/R am Ende der Rampe, m/(N s)
    double sattelWiderstand = 0.0;  ///< Lautenzug: R, N s/m (0 = starrer Sattel)
    double sattelAbstand = 0.0005;  ///< Lautenzug: a, m vom Sattel
    std::size_t punkt = 0;          ///< welcher Stegpunkt des Auftrags
    bool gezupft = true;            ///< falsch: schwingt nur mit (keine Quelle)
    /// 34k-8c: die Lage ueber die Zeit (`nullptr` = fest, wie bisher); `filter` gilt dann nur fuer die Quelle, die Schleife
    /// nimmt je `kLageSchritt` Takte das Filter an der Lage
    std::shared_ptr<const Lagelauf> lage = nullptr;
    /// 34k-8d (ZG7 a): Punkte im Ring nahe am Steg (leer = keine, wie bisher); nicht zusammen mit dem Lautenzug
    std::vector<Ringpunkt> punkte;
};

/// ZN1 a: der Leitwert G, mit dem eine Saite (Wellenwiderstand `z0`, `umlaeufe` Umlaeufe je Sekunde — ihr Grundton) ueber
/// eine lineare Rampe von 0 auf G in `sekunden` um 60 dB faellt: f₁ τ ∫₀¹ ln((1 − a x) / (1 + a x)) dx = −ln 1000 mit
/// a = Z₀ G, geschlossen ∫ = −[(1 − a) ln(1 − a) + (1 + a) ln(1 + a)] / a, nach a halbiert. Reichen die Umlaeufe auch mit
/// a → 1 nicht (f₁ τ < 4,98), gilt a = 0,999.
[[nodiscard]] double leitwertFuerAbklingen(double z0, double umlaeufe, double sekunden);

/// Der Daempfer an einem Stegpunkt: φ_rms senkrecht und die Gewichte φ² je Mitte.
struct Daempfer
{
    double streuung = 0.0;
    std::array<double, kDaempferMitten.size()> gewichte{};
};

/// GZ5-1 a: die Gewichte des Daempfers aus der Dichte des statistischen Teils und φ_rms senkrecht (wie `daempfer` des
/// Bezugs: Raster 0,5–4,5 kHz und 5,25–20 kHz in 250 Hz, unter `vonHz` Ziel 0 mit Gewicht 3). Ohne Dichte alle 0.
[[nodiscard]] Daempfer daempferAn(const Bridge::Density& dichte, double streuung);

/// Die Wellenzahl k und die Impedanz z₀ = T k / ω der Saite bei komplexer Kreisfrequenz ω − i s₀ (VL7 a, wie
/// `wellen_kausal` des Bezugs): k′(T′, EI′) fortgesetzt plus `umlauf::kausalerVerlustAuf(saite, s₀)` — der Verlust
/// samt seiner Dispersion als eine analytische Funktion auf der Geraden.
struct Welle
{
    std::complex<double> k, z0;
    /// der verlustfreie Teil der Impedanz T′ k_vf / ω und sein Grenzwert fuer lange Wellen √(T′ μ) (ZT1 a: die Quelle
    /// nimmt den Anteil der Steife heraus, den die Saite am Steg mit festem z nicht traegt)
    std::complex<double> zVerlustfrei;
    double zLang = 0.0;
    /// der Anteil der Steife am Zug x = EI′ k_vf² / T′ (ZI1 a: die Kraft der gelenkigen steifen Saite am Steg)
    std::complex<double> steife;
};
[[nodiscard]] Welle welleBei(const umlauf::Saitenwerte& saite, double laenge, std::complex<double> omega);
/// Dasselbe mit den Merkwerten der Saite in der Hand (`kausalerVerlustAuf(saite, s₀)` mit s₀ = −Im ω,
/// `kausalAngepasst(saite, laenge)`) — fuer viele ω derselben Saite (RK2 a), Bit fuer Bit wie oben.
[[nodiscard]] Welle welleBei(const umlauf::Saitenwerte& saite, std::complex<double> omega, const umlauf::KausalerVerlustAufGerade& verlust,
                             const umlauf::KausalAngepasst& angepasst);

/// Das Quellfilter kausal (VL2 a, VL5 a): die Antwort h je Takt (kQuelleLaenge Werte) des minimalphasigen Filters mit
/// dem Betrag 10^(p lb(max(f, 20 Hz) / 1 kHz) / 20) (die Neigung je Stufe, p = Stufe · k in dB je Oktave um 1 kHz) mal der
/// Bandgrenze (kBandDurchlass, kBandBodenDb). Je p einmal gerechnet, geteilt.
[[nodiscard]] std::shared_ptr<const std::vector<double>> quellfilterKausal(double neigungDb);

/// Die Reflexion am Sattel mit einem Daempfer R im Abstand a davor, auf die Sattelebene bezogen (wie `sattel` der Probe S200):
/// (z₀ − z_l) / (z₀ + z_l) e^(2 i k a), z_l = R + z₀ / (i tan k a); ohne Daempfer (R = 0) −1.
[[nodiscard]] std::complex<double> sattelBei(std::complex<double> k, std::complex<double> z0, double widerstand, double abstand);

/// Dieselbe Reflexion im Takt der Schleife (siehe Kopf, Lautenzug): `vorziehen` Takte vom Ring, dann `schritt`.
struct Sattelfilter
{
    std::size_t vorziehen = 0;          ///< m
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;  ///< −F
    double g = 0.0;                     ///< der Allpass
    double fx = 0.0, fy = 0.0, ax = 0.0, ay = 0.0;

    double schritt(double x)
    {
        fy = b0 * x + b1 * fx - a1 * fy;
        fx = x;
        ay = g * fy + ax - g * ay;
        ax = fy;
        return ay;
    }
};
[[nodiscard]] Sattelfilter sattelfilterFuer(const umlauf::Saitenwerte& saite, double widerstand, double abstand);

/// Die Quelle g einer Saite am Steg im Takt der Schleife (ohne Aufteilung auf die Polarisationen), `frames` Werte bei
/// kSchleifenRate, der Ton ab `vorlauf` Sekunden (siehe Kopf); ab der halben FFT (kQuelleLaenge / 2) null. Mit
/// `sattelWiderstand` > 0 spiegelt der Sattel mit Lautenzug.
[[nodiscard]] std::vector<double> quelleImTakt(const umlauf::Saitenwerte& saite, double laenge, const Zupfangabe& zupf,
                                               std::size_t frames, double vorlauf, double sattelWiderstand = 0.0,
                                               double sattelAbstand = 0.0005);

/// Ein Zupf an einer Saite eines Auftrags (BZ1 a: mehrere Noten in einer Schleife).
struct Zupfung
{
    std::size_t saite = 0;  ///< welche Saite des Auftrags
    Zupfangabe zupf;
    long long beginn = 0;   ///< Frame im Takt des Kerns (≥ 0); der Ton setzt `vorlauf` danach ein
    double laenge = 0.0;    ///< 34k-8d-3: die Laenge der Saite fuer diese Quelle, m (0 = die der Saite; Legato in einer Kette)
};

/// Was die Schleife rechnet.
struct Schleifenauftrag
{
    std::vector<SchleifenSaite> saiten;  ///< je Saite ihr Stegpunkt (ein Chor: am selben, zusammen gezupft)
    Zupfangabe zupf;                     ///< an jeder Saite mit `gezupft`, ab Frame 0 (wenn `zupfe` leer ist)
    std::vector<Zupfung> zupfe;          ///< BZ1 a: statt `zupf` je Zupf Saite und Beginn (`gezupft` zaehlt dann nicht)
    const Bridge* steg = nullptr;          ///< die Moden und die Dichte
    std::vector<const Bridge::Point*> punkte;  ///< die Stegpunkte (verschieden), auf die `SchleifenSaite::punkt` zeigt
    std::size_t frames = 0;              ///< im Takt des Kerns (die Schleife rechnet kUeberabtastung-mal so viele)
    double vorlauf = 0.0;                ///< s
    double stossImpuls = 0.0;            ///< Tastenstoss, N s (0 = keiner), am ersten Stegpunkt senkrecht
    double stossBreite = 0.0004;         ///< Standardabweichung des Gauss, s
    /// LS3-2 a, LS3-2-1 a (S254): an Stegpunkten ohne gezupfte Saite (nur mitschwingende) koppeln nur die Moden bis hierher, Hz;
    /// unendlich = alle (wie vorher)
    double mitschwingenBisHz = std::numeric_limits<double>::infinity();
};

/// Die Stegkraft, je Frame im Takt des Kerns.
struct Schleifenkraft
{
    /// An einem Stegpunkt.
    struct Punkt
    {
        std::vector<double> senkrecht;  ///< Summe ueber die Saiten am Punkt und Tastenstoss, senkrecht zur Decke (der Ausgang)
        std::vector<double> parallel;   ///< Summe ueber die Saiten am Punkt, parallel zur Decke
        Daempfer daempfer;
    };
    std::vector<Punkt> punkte;  ///< wie `Schleifenauftrag::punkte`
};

/// Rechnet die Schleife (siehe Kopf). Wirft `std::invalid_argument`, wenn Saiten, Steg oder Punkte fehlen, ein Punkt
/// nicht so viele Formwerte wie der Steg Moden traegt, eine Saite auf keinen Punkt zeigt, ein Filter N < 1 hat oder der
/// Lautenzug mehr Takte vorzieht, als der Ring traegt (N ≤ m), oder die Punkte im Ring nicht passen (nicht streng steigend ab
/// 1, ρ < 0, N ≤ 2 · Abstand des letzten, zusammen mit dem Lautenzug).
[[nodiscard]] Schleifenkraft rechneSchleife(const Schleifenauftrag& auftrag);

/// Dieselbe Schleife in Stuecken (NK1 a, S229): jeder Aufruf von `weiter` rechnet die naechsten Frames. Zusammen Bit fuer Bit
/// wie `rechneSchleife` ueber die ganze Laenge, gleich wie sie geteilt ist (die Quelle hat eine feste FFT, VL3 a;
/// `Schleifenauftrag::frames` zaehlt hier nicht). Steg und Punkte des Auftrags werden nur beim Bauen gelesen.
class Schleife
{
public:
    /// Wirft wie `rechneSchleife`, dazu, wenn ein Zupf auf keine Saite zeigt oder vor Frame 0 beginnt.
    explicit Schleife(const Schleifenauftrag& auftrag);
    ~Schleife();
    Schleife(Schleife&&) noexcept;
    Schleife& operator=(Schleife&&) noexcept;

    [[nodiscard]] Schleifenkraft weiter(std::size_t frames);

private:
    struct Zustand;
    std::unique_ptr<Zustand> m_z;
};

}  // namespace lumi::kern::zupf
