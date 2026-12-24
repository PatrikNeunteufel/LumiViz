/**
 ****************************************************************************************
 * @file   test_LoopSalamanderSetzen.cpp
 * @brief  Loop, Stufe 31d-4: die Groessen ohne Quelle durch das Modell hindurch setzen
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S151/S152: UF1 a, UF5 a,
 *         D1 a, S1 a, S2 a, S3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_31D4_SETZEN=<Ordner>`: Startwert je Taste ist die Messung an Salamander
 * (`werte/salamander_c5.txt`); das Modell wird an den 30 Tasten gerechnet und gemessen
 * (`ModellMessung.hpp`), jeder Parameter je Taste berichtigt (S1 a, mit dem halben Schritt nach
 * S3 a: logarithmische mit √(Ziel / Modell), lineare mit der halben Differenz), hoechstens acht
 * Runden. Die Ziele nach S2 a; nach S3 a die Verstimmung nur bei mindestens zwei Saiten und messbarer
 * Schwebung, die zweite Stufe nicht gesetzt (dreimal Decay, Kipppunkt der Nacharbeit).
 * 31d-7 B (SZ3 a, SM1 a, SM2 a — ersetzt das Vorgehen oben): Stufe 1 setzt je Taste decay, highDecay, lateDecay
 * und Verstimmung (an Tasten mit einer Saite δ) gemeinsam am Modell der Moden (`modelltest::modenWerte`, Nelder–Mead,
 * Faktor 3 um die Messwerte, an der Grenze gemeldet; `stufe1_<n>.txt`); Stufe 2 setzt am gerechneten Ton nur u leise
 * und laut (Tiefe v6–v10, v12–v16, US1 a), γ (Tiefe der Tasten mit einer Saite, US3 a), B und Winkel; beide wechseln
 * hoechstens dreimal. Knick und Tiefe ueber v6–v16 im Bericht.
 * Legt je Runde `runde_<n>.txt` und am Ende `stuetzpunkte.txt` (zum Eintragen in
 * `baueVorgabe()`) in den Ordner. Ohne die Variable meldet der Fall das und prueft nichts.
 *
 * S307 (31i-2, FW1 a): `LUMIVIZ_31I_WINKEL=<ergebnis_*.txt>` setzt an den Kurven einer Suche nur den Winkel an den Tasten
 * 21–45 neu (Phantome ±3 dB, hoechstens acht Runden, je Runde nur die Tasten daneben) und schreibt neben die Datei
 * `winkel.txt` und `grand_piano_31i.lvinst` — den Fluegel mit diesen Kurven, fuer die Hoerliste 31i-5.
 *
 * Dazu der dauerhafte Test (UF5 a): die Vorgabe trifft an jeder dritten Taste die Messung — er
 * rechnet rund 50 s und liest vom Arbeitsordner aus (Test-Exe aus dem Projekt-Root starten).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "ModellMessung.hpp"
#include "InstrumentMeasure/NelderMead.hpp"
#include "InstrumentMeasure/Probe.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Suche.hpp"

#include "FluegelSchicht.hpp"
#include "loop/Instrument.hpp"
#include "loop/Tonspeicher.hpp"

#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <functional>
#include <thread>
#include <fstream>
#include <iomanip>
#include <numbers>
#include <optional>
#include <sstream>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kWerteDatei = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt";

/// B im Bass bis hier (S2 a: Uebergang zum Diskantsteg nach RT-0425), der Winkel bis hier.
constexpr int kBBis = 40;
constexpr int kWinkelBis = 45;
constexpr int kRunden = 8;  // S3 a
/// γ beim Setzen zwischen diesen Grenzen (P7 a erlaubt 0–90°; ab 45° koppeln beide Richtungen gleich).
constexpr double kGammaMin = 0.5;
constexpr double kGammaMax = 40.0;

/// Die hoechste Verstimmung, deren Schwebung am Grundton der Taste noch messbar ist (S3 a): die
/// Schwebung unter 8 Hz und unter der halben Fensterrate der Messung (`Teiltonmessung.hpp`).
double centGrenze(int midi)
{
    const double f = keyFrequency(midi);
    const double fensterS = std::clamp(Settings{}.windowPeriods / f, 0.02, 0.5);
    const double grenzeHz = std::min(Settings{}.beatingToHz, 0.5 / fensterS);
    return 1200.0 * std::log2(1.0 + grenzeHz / f);
}

/// Ein Parameter beim Setzen: je Taste der Wert, ob es ein Ziel gibt, ob er trifft.
struct Parameter
{
    std::string name;   ///< wie in `baueVorgabe()`
    bool logarithmisch = true;
    std::vector<double> wert;
    std::vector<bool> ziel;
    std::vector<bool> trifft;
};

/// Der mittlere Abstand der Phantome (Salamander − Modell) ueber die gemeinsamen n ≥ 10, in dB.
std::optional<double> phantomAbstand(const KeyValues& s, const KeyValues& m)
{
    double summe = 0.0;
    int zahl = 0;
    for (const auto& [n, db] : s.phantoms)
    {
        if (n < 10) continue;
        for (const auto& [nm, dbm] : m.phantoms)
            if (nm == n)
            {
                summe += db - dbm;
                ++zahl;
            }
    }
    if (zahl == 0) return std::nullopt;
    return summe / zahl;
}

/// Stuetzpunkte aus den Tasten mit Ziel; `rest` haengt Punkte ausserhalb an (nach Taste sortiert).
lumi::core_models::Curve kurveAus(const std::vector<int>& tasten, const Parameter& p, const std::vector<lumi::core_models::NoteValue>& rest = {})
{
    lumi::core_models::Curve k;
    for (std::size_t i = 0; i < tasten.size(); ++i)
        if (p.ziel[i]) k.points.push_back({tasten[i], p.wert[i]});
    for (const lumi::core_models::NoteValue& w : rest) k.points.push_back(w);
    std::sort(k.points.begin(), k.points.end(), [](const auto& a, const auto& b) { return a.note < b.note; });
    return k;
}

/// Trifft die Tiefe der Einbrueche? Vorlaeufig ±20 % oder ±1,5 dB (US5 a: die Toleranz des dauerhaften Tests kommt
/// erst nach den Werten aus der Streuung ueber die Ebenen).
bool tiefeTrifft(const Value& modell, const Value& ziel)
{
    return modell.count > 0 && std::abs(modell.value - ziel.value) <= std::max(1.5, 0.2 * ziel.value);
}

/// γ aus der Tiefe an einer Saite (US3 a): zwei Eigenrichtungen, der Hammer stoesst senkrecht — am Steg kommen sie
/// mit cos²γ und sin²γ an; die Einbrueche zweier Moden mit Verhaeltnis r = tan²γ sind 20·log10((1 + r)/(1 − r)) tief.
double gammaAusTiefe(double tiefeDb)
{
    const double q = std::pow(10.0, tiefeDb / 20.0);
    const double r = (q - 1.0) / (q + 1.0);
    return std::clamp(std::atan(std::sqrt(r)) * 180.0 / std::numbers::pi, kGammaMin, kGammaMax);
}

/// γ beim Setzen: zu flach heisst γ zu klein; mit dem halben Schritt die Wurzel des Verhaeltnisses. Ohne erkannte
/// Schwebung im Modell (keine Tiefe) γ um die Haelfte groesser.
double gammaBerichtigt(double gammaGrad, const Value& modell, double zielDb)
{
    const double neu = modell.count > 0 && modell.value > 0.0 ? gammaGrad * std::sqrt(zielDb / modell.value) : gammaGrad * 1.5;
    return std::clamp(neu, kGammaMin, kGammaMax);
}

/// Der Stoss beim Setzen (US1 a): die Tiefe faellt mit u (Raster S154: an 60 49,8 → 21,5 → 15,5 → 13,2 dB fuer
/// u = 0 … 0,6, etwa wie u^−0,44) — zu tief heisst u zu klein; der Schritt u·(Modell/Ziel). Ohne erkannte Schwebung im
/// Modell (flacher als messbar) u halbiert.
double stossBerichtigt(double u, const Value& modell, double zielDb)
{
    const double neu = modell.count > 0 && modell.value > 0.0 ? u * (modell.value / zielDb) : 0.5 * u;
    return std::clamp(neu, 0.01, 1.0);
}

std::string punkteText(const lumi::core_models::Curve& k)
{
    std::ostringstream s;
    s << std::setprecision(4) << '{';
    for (std::size_t i = 0; i < k.points.size(); ++i) s << (i ? ", " : "") << '{' << k.points[i].note << ", " << k.points[i].value << '}';
    s << '}';
    return s.str();
}

}  // namespace

TEST_CASE("Loop Salamander 31d-4 das Modell trifft die gesetzten Kurven (UF5 a)")
{
    // Der dauerhafte Test: die Vorgabe der Hammer-Saite, gerechnet wie im Programm mit dem Steinway-Boden, an
    // jeder dritten Taste (den 30 von Salamander) — wo eine Groesse einen Stuetzpunkt traegt, trifft das Modell
    // die Messung: B ±5 %, Phantome ±3 dB. Rund 50 s.
    // AUSGESETZT bis 31d-7 (N2 a, S152): Abklingzeiten (`decay`, `highDecay`, ±10 %) und Verstimmung (±0,5 Cent) —
    // mit der Messung nach Schroeder (N1 a) trifft die Vorgabe aus 31d-4 sie nicht mehr, und das Modell trennt die
    // zwei Stufen erst mit der zweiten Polarisation; danach wird neu gesetzt und hier wieder geprueft.
    // AUSGESETZT bis 31d-7 B Punkt 7 (WK1 a, S153): der Winkel an den Tasten mit Chor (MIDI 33–45) — seit der
    // Laengskraft je Saite (P5 a) liegen die Phantome dort 5–8 dB ueber dem in 31d-4 mit Y/N gesetzten Wert; B
    // setzt den Winkel mit γ und δ neu. An den Tasten mit einer Saite (21–30) rechnet der Ton wie vorher.
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE_MESSAGE(gelesen.has_value(), "werte/salamander_c5.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    const std::vector<KeyValues> s = keyValuesFrom(*gelesen);
    REQUIRE(s.size() == 30);
    REQUIRE_MESSAGE(lumi::loop::bodenVon(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    lumi::loop::tonspeicher().leere();
    std::vector<int> tasten;
    for (const KeyValues& w : s) tasten.push_back(w.midi);
    const lumi::core_models::hammer::HammerString& v = lumi::core_models::hammer::defaultHammerString();
    const auto hatPunkt = [](const lumi::core_models::Curve& k, int taste) {
        return std::any_of(k.points.begin(), k.points.end(), [taste](const lumi::core_models::NoteValue& p) { return p.note == taste; });
    };
    const std::vector<KeyValues> m =
        modelltest::verdichteAlle(tasten, modelltest::messeTasten(modelltest::fluegel(QStringLiteral("lib:steinway_d")), tasten));
    int geprueft = 0;
    // HU2 a (S159): die Pruefgroesse Huellkurve vorwaerts an Modell und Salamander mit derselben Rechnung — bis zum
    // Setzen (SM4 b) nur als Bericht, dann als Pruefung
    std::ostringstream pruef;
    pruef << std::fixed << std::setprecision(2)
          << "HU2 a: Huellkurve vorwaerts, Salamander | Modell — T60 vorwaerts T1 / T2 / T3 s; Knick T1 dB; ganzer Ton bis -20/-30/-40 dB s\n";
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const KeyValues& z = s[i];
        const KeyValues& mo = m[i];
        CAPTURE(z.midi);
        pruef << z.midi << ": " << z.forwardT60.value << " / " << z.forwardT60K[0].value << " / " << z.forwardT60K[1].value << " | "
              << mo.forwardT60.value << " / " << mo.forwardT60K[0].value << " / " << mo.forwardT60K[1].value << "; Knick "
              << z.kinkDepth.value << " (" << z.kinkDepth.count << ") | " << mo.kinkDepth.value << " (" << mo.kinkDepth.count
              << "); Ton " << z.envelope[0].value << " / " << z.envelope[1].value << " / " << z.envelope[2].value << " | " << mo.envelope[0].value
              << " / " << mo.envelope[1].value << " / " << mo.envelope[2].value << '\n';
        if (z.midi <= kBBis && hatPunkt(v.inharmonicity, z.midi))
        {
            CHECK(mo.b.value == doctest::Approx(z.b.value).epsilon(0.05).scale(0.0));
            ++geprueft;
        }
        if (z.midi <= kWinkelBis && hatPunkt(v.bridgeAngleDegrees, z.midi) && lumi::core_models::hammer::courseAt(v, z.midi) == 1)
        {
            const std::optional<double> abstand = phantomAbstand(z, mo);
            REQUIRE(abstand.has_value());
            CHECK(std::abs(*abstand) <= 3.0);
            ++geprueft;
        }
    }
    MESSAGE(pruef.str());
    MESSAGE("31d-4: " << geprueft << " gesetzte Werte am Modell gegen Salamander geprueft");
    // B, Winkel an den Tasten mit einer Saite (31d-4); decay, highDecay, detune ausgesetzt bis 31d-7 (N2 a), der
    // Winkel im Chor bis 31d-7 B (WK1 a)
    CHECK(geprueft == 7 + 4);
}

TEST_CASE("Loop Salamander 31d-4 Setzen (LUMIVIZ_31D4_SETZEN)")
{
    // SZ3 a, SM1 a, SM2 a: Stufe 1 am Modell der Moden (je Taste Nelder–Mead ueber decay, highDecay, lateDecay und
    // Verstimmung bzw. δ), Stufe 2 am gerechneten Ton (u leise, u laut, γ an der Tiefe; B und Winkel wie bisher);
    // beide wechseln hoechstens dreimal
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D4_SETZEN");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D4_SETZEN=<Ordner> setzt die Groessen ohne Quelle durch das Modell hindurch (SZ3 a, SM1 a, SM2 a)");
        return;
    }
    const std::filesystem::path ziel = variable.toStdU16String();
    std::filesystem::create_directories(ziel);
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    REQUIRE_MESSAGE(gelesen.has_value(), "werte/salamander_c5.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    const std::vector<KeyValues> s = keyValuesFrom(*gelesen);
    REQUIRE(s.size() == 30);
    std::vector<int> tasten;
    for (const KeyValues& w : s) tasten.push_back(w.midi);
    REQUIRE_MESSAGE(lumi::loop::bodenVon(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");
    lumi::loop::tonspeicher().leere();

    const std::size_t n = tasten.size();
    const auto neu = [n](std::string name, bool log) { return Parameter{std::move(name), log, std::vector<double>(n, 0.0), std::vector<bool>(n, false), std::vector<bool>(n, false)}; };
    Parameter decay = neu("abklingS", true);
    Parameter hoch = neu("abklingHoch", true);
    Parameter spaet = neu("abklingSpaetS", true);
    Parameter cent = neu("verstimmungCent", false);
    Parameter b = neu("inharmonizitaet", true);
    Parameter winkel = neu("stegWinkelGrad", false);
    Parameter gamma = neu("polarisationWinkelGrad", false);  // US3 a
    Parameter delta = neu("polarisationCent", false);         // P4 a
    Parameter stossLeise = neu("stossLeise", false);          // US1 a, US2 a
    Parameter stossLaut = neu("stossLaut", false);
    const lumi::core_models::hammer::HammerString vorgabe = lumi::core_models::hammer::defaultHammerString();
    // Ziele und Startwerte (S2 a, US1 a, US3 a, RB1-1 a)
    for (std::size_t i = 0; i < n; ++i)
    {
        const KeyValues& w = s[i];
        const int chor = lumi::core_models::hammer::courseAt(vorgabe, w.midi);
        // SM3 a: Start an der fruehen Stufe von Teilton 1, sonst am Ausgleich (der Ausgleich bleibt Pruefgroesse am Ton)
        if (w.t60Early.count > 0 && w.t60Early.value > 0.0)
        {
            decay.ziel[i] = true;
            decay.wert[i] = w.t60Early.value;
        }
        else if (w.t60LeastSquares.count > 0 && w.t60LeastSquares.value > 0.0)
        {
            decay.ziel[i] = true;
            decay.wert[i] = w.t60LeastSquares.value;
        }
        if (w.highDecay.count > 0 && w.highDecay.value > 0.0)
        {
            hoch.ziel[i] = true;
            hoch.wert[i] = std::clamp(w.highDecay.value, 0.001, 1.0);
        }
        if (w.twoStageShare.value >= 0.5 && w.t60Late.count > 0 && w.t60Late.value > 0.0)
        {
            spaet.ziel[i] = true;
            spaet.wert[i] = std::max(w.t60Late.value, decay.wert[i]);
        }
        if (w.beatingCent.count > 0 && w.beatingCent.value <= centGrenze(w.midi))
        {
            Parameter& p = chor >= 2 ? cent : delta;
            p.ziel[i] = true;
            p.wert[i] = std::clamp(w.beatingCent.value, 0.0, 20.0);
        }
        if (w.midi <= kBBis && w.b.count > 0 && w.b.value > 0.0)
        {
            b.ziel[i] = true;
            b.wert[i] = w.b.value;
        }
        if (w.midi <= kWinkelBis && !w.phantoms.empty())
        {
            winkel.ziel[i] = true;
            winkel.wert[i] = 2.0;
        }
        if (chor == 1 && w.depthDb.count > 0 && w.depthDb.value > 0.0)
        {
            gamma.ziel[i] = true;
            gamma.wert[i] = gammaAusTiefe(w.depthDb.value);
        }
        if (chor >= 2 && w.depthSoft.count > 0 && w.depthSoft.value > 0.0)
        {
            stossLeise.ziel[i] = true;
            stossLeise.wert[i] = 0.25;
        }
        if (chor >= 2 && w.depthLoud.count > 0 && w.depthLoud.value > 0.0)
        {
            stossLaut.ziel[i] = true;
            stossLaut.wert[i] = 0.25;
        }
    }
    const auto saiteAus = [&]() {
        lumi::core_models::hammer::HammerString saite = vorgabe;
        saite.decayS = kurveAus(tasten, decay);
        saite.decayHigh = kurveAus(tasten, hoch);
        saite.decayLateS = kurveAus(tasten, spaet);
        saite.detuneCent = kurveAus(tasten, cent);
        std::vector<lumi::core_models::NoteValue> rigaud;
        for (const lumi::core_models::NoteValue& p : vorgabe.inharmonicity.points)
            if (p.note > kBBis) rigaud.push_back(p);
        saite.inharmonicity = kurveAus(tasten, b, rigaud);
        const auto letzterWert = [&](const Parameter& p, double sonst) {
            double l = sonst;
            for (std::size_t i = 0; i < n; ++i)
                if (p.ziel[i]) l = p.wert[i];
            return l;
        };
        saite.bridgeAngleDegrees = kurveAus(tasten, winkel, {{lumi::core_models::hammer::kKeyMax, letzterWert(winkel, 2.0)}});
        saite.polarizationAngleDegrees = kurveAus(tasten, gamma, {{lumi::core_models::hammer::kKeyMax, letzterWert(gamma, 0.0)}});
        saite.polarizationCent = kurveAus(tasten, delta, {{lumi::core_models::hammer::kKeyMax, letzterWert(delta, 0.0)}});
        saite.impulseSoft = kurveAus(tasten, stossLeise);
        saite.impulseLoud = kurveAus(tasten, stossLaut);
        lumi::core_models::hammer::sanitizeHammerString(saite);
        return saite;
    };

    // --- Stufe 1 (SM2 a): je Taste gemeinsam am Modell der Moden ---
    struct Ergebnis1
    {
        std::vector<double> x;
        double rest = 0.0;
        int auswertungen = 0;
        std::string grenzen;  ///< Parameter, die an ihrer Grenze liegen
    };
    // die freien Groessen einer Taste: decay, highDecay, lateDecay (log), Verstimmung oder δ (linear)
    const auto stufe1 = [&](std::size_t i, const lumi::core_models::hammer::HammerString& basis, double startFaktor) {
        const KeyValues& z = s[i];
        const int midi = tasten[i];
        Parameter& verstimmung = cent.ziel[i] ? cent : delta;
        std::vector<Parameter*> frei;
        for (Parameter* p : {&decay, &hoch, &spaet, &verstimmung})
            if (p->ziel[i]) frei.push_back(p);
        std::vector<double> unten, oben, x0;
        for (Parameter* p : frei)
        {
            const double v = p->wert[i];
            if (p->logarithmisch)
            {
                const double grenzeOben = p == &hoch ? std::min(1.0, 3.0 * v) : 3.0 * v;
                unten.push_back(std::log(v / 3.0));
                oben.push_back(std::log(grenzeOben));
                x0.push_back(std::log(v) + std::log(startFaktor));
            }
            else
            {
                unten.push_back(0.0);
                oben.push_back(std::min(20.0, std::max(1.0, 3.0 * v)));
                x0.push_back(v * startFaktor);
            }
        }
        const auto saiteMit = [&](const std::vector<double>& x) {
            lumi::core_models::hammer::HammerString saite = basis;
            for (std::size_t j = 0; j < frei.size(); ++j)
            {
                const double v = frei[j]->logarithmisch ? std::exp(x[j]) : x[j];
                lumi::core_models::Curve* k = frei[j] == &decay ? &saite.decayS
                                             : frei[j] == &hoch ? &saite.decayHigh
                                             : frei[j] == &spaet ? &saite.decayLateS
                                             : frei[j] == &cent ? &saite.detuneCent
                                                                : &saite.polarizationCent;
                k->deviations = {{midi, v}};
            }
            return saite;
        };
        const auto rest = [&](const std::vector<double>& xRoh) {
            std::vector<double> x = xRoh;
            for (std::size_t j = 0; j < x.size(); ++j) x[j] = std::clamp(x[j], unten[j], oben[j]);
            const KeyValues mo = modelltest::modenWerte(saiteMit(x), midi, -10);
            double r = 0.0;
            const auto logAbstand = [&r](const Value& m, const Value& zw) {
                if (zw.count == 0 || zw.value <= 0.0) return;  // kein Ziel
                if (m.count == 0 || m.value <= 0.0)
                    r += 4.0;  // nicht messbar am Modell: wie ein Faktor e²
                else
                    r += std::pow(std::log(m.value / zw.value), 2.0);
            };
            // SM3 a: je Teilton 1–3 die fruehe Stufe, die spaete (wo Salamander meist zwei zeigt) und die Schwebung
            logAbstand(mo.t60Early, z.t60Early);
            if (z.twoStageShare.value >= 0.5) logAbstand(mo.twoStageShare.value >= 0.5 ? mo.t60Late : Value{}, z.t60Late);
            for (std::size_t j = 0; j < 2; ++j)
            {
                logAbstand(mo.t60EarlyK[j], z.t60EarlyK[j]);
                if (z.twoStageShareK[j].value >= 0.5)
                    logAbstand(mo.twoStageShareK[j].value >= 0.5 ? mo.t60LateK[j] : Value{}, z.t60LateK[j]);
            }
            if (verstimmung.ziel[i])
                r += std::pow(((mo.beatingCent.count > 0 ? mo.beatingCent.value : 0.0) - z.beatingCent.value) / 5.0, 2.0);  // 0,5 Cent wie 10 %
            return r;
        };
        Ergebnis1 e;
        if (frei.empty()) return e;
        std::vector<double> schritte;
        for (std::size_t j = 0; j < frei.size(); ++j) schritte.push_back(frei[j]->logarithmisch ? 0.3 : 0.5);
        const NelderMead nm = nelderMead(rest, x0, schritte, 150);
        e.x = nm.x;
        for (std::size_t j = 0; j < e.x.size(); ++j)
        {
            e.x[j] = std::clamp(e.x[j], unten[j], oben[j]);
            if (e.x[j] <= unten[j] + 1e-6 || e.x[j] >= oben[j] - 1e-6) e.grenzen += ' ' + frei[j]->name;
        }
        e.rest = nm.rest;
        e.auswertungen = nm.evaluations;
        return e;
    };
    const auto uebernehme = [&](std::size_t i, const Ergebnis1& e) {
        Parameter& verstimmung = cent.ziel[i] ? cent : delta;
        std::size_t j = 0;
        for (Parameter* p : {&decay, &hoch, &spaet, &verstimmung})
            if (p->ziel[i]) p->wert[i] = p->logarithmisch ? std::exp(e.x[j++]) : e.x[j++];
        if (spaet.ziel[i] && decay.ziel[i]) spaet.wert[i] = std::max(spaet.wert[i], decay.wert[i]);
    };

    // SM3 a, die zweite Probe: Stufe 1 an sechs Tasten mit zwei Startpunkten, dann der Ton mit den Werten des ersten —
    // je Teilton 1–3 Salamander | Summe der Moden | Ton
    if (qEnvironmentVariableIsSet("LUMIVIZ_31D7_PROBE2"))
    {
        const lumi::core_models::hammer::HammerString basis = saiteAus();
        std::ostringstream probe;
        probe << std::fixed << std::setprecision(2)
              << "Zweite Probe (SM3 a): je Taste x (ln decay, ln highDecay, ln lateDecay, Cent) und Rest fuer zwei Startpunkte; "
                 "je Teilton T60 frueh / spaet (Stufen) und Schwebung in Cent: Salamander | Moden | Ton\n";
        for (const int midi : {33, 48, 60, 66, 81, 84})
        {
            const auto i = static_cast<std::size_t>(std::find(tasten.begin(), tasten.end(), midi) - tasten.begin());
            REQUIRE(i < n);
            const Ergebnis1 erster = stufe1(i, basis, 1.0);
            const Ergebnis1 zweiter = stufe1(i, basis, 1.6);
            probe << "MIDI " << midi << ": Rest " << erster.rest << " / " << zweiter.rest << " — x";
            for (const double v : erster.x) probe << ' ' << v;
            probe << " /";
            for (const double v : zweiter.x) probe << ' ' << v;
            probe << " — an der Grenze:" << erster.grenzen << " /" << zweiter.grenzen << '\n';
            uebernehme(i, erster);
            lumi::core_models::hammer::HammerString saite = basis;
            const Parameter& verstimmung = cent.ziel[i] ? cent : delta;
            if (decay.ziel[i]) saite.decayS.deviations = {{midi, decay.wert[i]}};
            if (hoch.ziel[i]) saite.decayHigh.deviations = {{midi, hoch.wert[i]}};
            if (spaet.ziel[i]) saite.decayLateS.deviations = {{midi, spaet.wert[i]}};
            if (verstimmung.ziel[i])
                (cent.ziel[i] ? saite.detuneCent : saite.polarizationCent).deviations = {{midi, verstimmung.wert[i]}};
            probe << "  Werte: decay " << decay.wert[i] << " s, highDecay " << hoch.wert[i] << ", lateDecay " << spaet.wert[i]
                  << " s, Verstimmung " << verstimmung.wert[i] << " Cent\n";
            const KeyValues ausModen = modelltest::modenWerte(saite, midi, -10);
            lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            fluegeltest::setzeUngedaempftAb(instrument.schichten[0], 89);
            const KeyValues ausTon = modelltest::verdichteAlle({midi}, modelltest::messeTasten(instrument, {midi})).front();
            const KeyValues& z = s[i];
            const auto stufe = [](const Value& frueh, const Value& spaet, const Value& anteil) {
                std::ostringstream t;
                t << std::fixed << std::setprecision(2) << frueh.value << " / " << (anteil.value >= 0.5 ? spaet.value : 0.0) << " ("
                  << anteil.value << ')';
                return t.str();
            };
            for (const auto& [name, w] : {std::pair{"Salamander", &z}, std::pair{"Moden     ", &ausModen}, std::pair{"Ton       ", &ausTon}})
                probe << "  " << name << ": T1 " << stufe(w->t60Early, w->t60Late, w->twoStageShare) << " | T2 "
                      << stufe(w->t60EarlyK[0], w->t60LateK[0], w->twoStageShareK[0]) << " | T3 "
                      << stufe(w->t60EarlyK[1], w->t60LateK[1], w->twoStageShareK[1]) << " | Cent " << w->beatingCent.value
                      << " | Ausgleich " << w->t60LeastSquares.value << " | highDecay " << w->highDecay.value << " | Tiefe " << w->depthDb.value
                      << '\n';
        }
        std::ofstream(ziel / "probe2.txt", std::ios::binary) << probe.str();
        MESSAGE(probe.str());
        return;
    }

    std::ostringstream verlauf;
    std::ostringstream vermerkt;
    std::vector<KeyValues> m;
    int runde = 0;
    for (int wechsel = 1; wechsel <= 3; ++wechsel)
    {
        // Stufe 1 auf acht Threads ueber die Tasten
        const lumi::core_models::hammer::HammerString basis = saiteAus();
        std::vector<Ergebnis1> ergebnisse(n);
        std::atomic<std::size_t> naechste{0};
        std::vector<std::thread> arbeiter;
        const unsigned zahl = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
        for (unsigned a = 0; a < zahl; ++a)
            arbeiter.emplace_back([&] {
                for (std::size_t i = naechste++; i < n; i = naechste++) ergebnisse[i] = stufe1(i, basis, 1.0);
            });
        for (std::thread& t : arbeiter) t.join();
        std::ostringstream bericht1;
        bericht1 << std::fixed << std::setprecision(3) << "Wechsel " << wechsel
                 << ", Stufe 1 (Modell der Moden): je Taste decay | highDecay | lateDecay | Verstimmung bzw. delta | Rest | Auswertungen | an der Grenze\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            uebernehme(i, ergebnisse[i]);
            const Parameter& verstimmung = cent.ziel[i] ? cent : delta;
            bericht1 << tasten[i] << " | " << (decay.ziel[i] ? decay.wert[i] : 0.0) << " | " << (hoch.ziel[i] ? hoch.wert[i] : 0.0) << " | "
                     << (spaet.ziel[i] ? spaet.wert[i] : 0.0) << " | " << (verstimmung.ziel[i] ? verstimmung.wert[i] : 0.0) << " | "
                     << ergebnisse[i].rest << " | " << ergebnisse[i].auswertungen << " |" << ergebnisse[i].grenzen << '\n';
        }
        // SM2 a, Kipppunkt: im ersten Wechsel an drei Tasten ein zweiter Startpunkt — eindeutig?
        if (wechsel == 1)
        {
            bericht1 << "Zweiter Startpunkt (Faktor 1,6 auf alle Startwerte), dieselbe Suche:\n";
            for (const int midi : {33, 60, 81})
            {
                const auto it = std::find(tasten.begin(), tasten.end(), midi);
                if (it == tasten.end()) continue;
                const auto i = static_cast<std::size_t>(it - tasten.begin());
                const Ergebnis1 zweiter = stufe1(i, basis, 1.6);
                bericht1 << midi << ": Rest " << zweiter.rest << " (erster " << ergebnisse[i].rest << ") — x";
                for (const double v : zweiter.x) bericht1 << ' ' << v;
                bericht1 << " gegen";
                for (const double v : ergebnisse[i].x) bericht1 << ' ' << v;
                bericht1 << '\n';
            }
        }
        std::ofstream(ziel / ("stufe1_" + std::to_string(wechsel) + ".txt"), std::ios::binary) << bericht1.str();
        verlauf << bericht1.str() << '\n';

        // --- Stufe 2 (SM1 a): am gerechneten Ton nur u leise, u laut, γ — dazu B und Winkel ---
        const std::vector<double> uVorher = stossLeise.wert;
        const std::vector<double> lautVorher = stossLaut.wert;
        const std::vector<double> gammaVorher = gamma.wert;
        for (int r = 1; r <= kRunden; ++r)
        {
            ++runde;
            const lumi::core_models::hammer::HammerString saite = saiteAus();
            lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &saite);
            fluegeltest::setzeUngedaempftAb(instrument.schichten[0], 89);  // D1 a
            m = modelltest::verdichteAlle(tasten, modelltest::messeTasten(instrument, tasten));

            std::ostringstream tabelle;
            tabelle << std::fixed << std::setprecision(3) << "Wechsel " << wechsel << ", Stufe 2, Runde " << r << " (" << runde << ")"
                    << " — je Taste Parameter | Salamander | Modell (* = trifft: T60 und highDecay ±10 %, B ±5 %, Cent ±0,5, "
                       "Phantome ±3 dB, Tiefe vorlaeufig ±20 % oder ±1,5 dB)\n";
            bool alle = true;
            for (std::size_t i = 0; i < n; ++i)
            {
                const KeyValues& z = s[i];
                const KeyValues& mo = m[i];
                const auto relativ = [](double ist, double soll, double grenze) { return soll > 0.0 && std::abs(ist / soll - 1.0) <= grenze; };
                // die Groessen aus Stufe 1 nur geprueft (am Ton)
                decay.trifft[i] = decay.ziel[i] && mo.t60LeastSquares.count > 0 && relativ(mo.t60LeastSquares.value, z.t60LeastSquares.value, 0.10);
                hoch.trifft[i] = hoch.ziel[i] && mo.highDecay.count > 0 && relativ(mo.highDecay.value, z.highDecay.value, 0.10);
                spaet.trifft[i] = spaet.ziel[i] && mo.t60Late.count > 0 && relativ(mo.t60Late.value, z.t60Late.value, 0.10);
                const double centModell = mo.beatingCent.count > 0 ? mo.beatingCent.value : 0.0;
                cent.trifft[i] = cent.ziel[i] && std::abs(centModell - z.beatingCent.value) <= 0.5;
                delta.trifft[i] = delta.ziel[i] && std::abs(centModell - z.beatingCent.value) <= 0.5;
                // die Groessen der Stufe 2
                b.trifft[i] = b.ziel[i] && mo.b.count > 0 && relativ(mo.b.value, z.b.value, 0.05);
                const std::optional<double> abstand = phantomAbstand(z, mo);
                winkel.trifft[i] = winkel.ziel[i] && abstand && std::abs(*abstand) <= 3.0;
                gamma.trifft[i] = gamma.ziel[i] && tiefeTrifft(mo.depthDb, z.depthDb);
                stossLeise.trifft[i] = stossLeise.ziel[i] && tiefeTrifft(mo.depthSoft, z.depthSoft);
                stossLaut.trifft[i] = stossLaut.ziel[i] && tiefeTrifft(mo.depthLoud, z.depthLoud);
                for (const Parameter* p : {&b, &winkel, &gamma, &stossLeise, &stossLaut})
                    if (p->ziel[i] && !p->trifft[i]) alle = false;

                tabelle << z.midi << " | decay " << decay.wert[i] << ' ' << z.t60LeastSquares.value << ' ' << mo.t60LeastSquares.value
                        << (decay.trifft[i] ? '*' : ' ') << " | high " << hoch.wert[i] << ' ' << z.highDecay.value << ' ' << mo.highDecay.value
                        << (hoch.trifft[i] ? '*' : ' ') << " | late " << (spaet.ziel[i] ? spaet.wert[i] : 0.0) << ' ' << z.t60Late.value << " ("
                        << z.twoStageShare.value << ") " << mo.t60Late.value << " (" << mo.twoStageShare.value << ")"
                        << (spaet.trifft[i] ? '*' : ' ') << " | cent " << (cent.ziel[i] ? cent.wert[i] : delta.wert[i]) << ' '
                        << z.beatingCent.value << ' ' << centModell << (cent.trifft[i] || delta.trifft[i] ? '*' : ' ');
                if (b.ziel[i]) tabelle << " | B " << 1e4 * b.wert[i] << ' ' << 1e4 * z.b.value << ' ' << 1e4 * mo.b.value << (b.trifft[i] ? '*' : ' ');
                if (winkel.ziel[i]) tabelle << " | Winkel " << winkel.wert[i] << " Abstand " << (abstand ? *abstand : 0.0) << (winkel.trifft[i] ? '*' : ' ');
                if (gamma.ziel[i]) tabelle << " | gamma " << gamma.wert[i] << (gamma.trifft[i] ? '*' : ' ');
                if (stossLeise.ziel[i])
                    tabelle << " | u leise " << stossLeise.wert[i] << ' ' << z.depthSoft.value << ' ' << mo.depthSoft.value << (stossLeise.trifft[i] ? '*' : ' ');
                if (stossLaut.ziel[i])
                    tabelle << " | u laut " << stossLaut.wert[i] << ' ' << z.depthLoud.value << ' ' << mo.depthLoud.value << (stossLaut.trifft[i] ? '*' : ' ');
                tabelle << " | Tiefe " << z.depthDb.value << ' ' << mo.depthDb.value << " | Knick " << z.kinkS.value << ' ' << mo.kinkS.value << '\n';
            }
            for (const Parameter* p : {&decay, &hoch, &spaet, &cent, &delta, &b, &winkel, &gamma, &stossLeise, &stossLaut})
            {
                int ziele = 0;
                int treffer = 0;
                for (std::size_t i = 0; i < n; ++i)
                {
                    ziele += p->ziel[i] ? 1 : 0;
                    treffer += p->trifft[i] ? 1 : 0;
                }
                tabelle << p->name << ": " << treffer << " von " << ziele << " Tasten treffen\n";
            }
            std::ofstream(ziel / ("runde_" + std::to_string(runde) + ".txt"), std::ios::binary) << tabelle.str();
            verlauf << tabelle.str() << '\n';
            if (alle || r == kRunden) break;
            for (std::size_t i = 0; i < n; ++i)
            {
                const KeyValues& z = s[i];
                const KeyValues& mo = m[i];
                if (b.ziel[i] && !b.trifft[i] && mo.b.count > 0 && mo.b.value > 0.0)
                    b.wert[i] = std::clamp(b.wert[i] * std::sqrt(z.b.value / mo.b.value), 1e-6, 0.1);
                if (const std::optional<double> abstand = phantomAbstand(z, mo); winkel.ziel[i] && !winkel.trifft[i] && abstand)
                {
                    const double rad = winkel.wert[i] * std::numbers::pi / 180.0;
                    winkel.wert[i] = std::clamp(std::atan(std::tan(rad) * std::pow(10.0, *abstand / 40.0)) * 180.0 / std::numbers::pi, 0.0, 10.0);
                }
                if (gamma.ziel[i] && !gamma.trifft[i]) gamma.wert[i] = gammaBerichtigt(gamma.wert[i], mo.depthDb, z.depthDb.value);
                if (stossLeise.ziel[i] && !stossLeise.trifft[i])
                    stossLeise.wert[i] = stossBerichtigt(stossLeise.wert[i], mo.depthSoft, z.depthSoft.value);
                if (stossLaut.ziel[i] && !stossLaut.trifft[i])
                    stossLaut.wert[i] = stossBerichtigt(stossLaut.wert[i], mo.depthLoud, z.depthLoud.value);
            }
        }
        // ruhig? — u und γ aenderten sich um hoechstens 10 %
        bool ruhig = true;
        for (std::size_t i = 0; i < n; ++i)
            for (const auto& [neuWert, alt] : {std::pair{stossLeise.wert[i], uVorher[i]}, std::pair{stossLaut.wert[i], lautVorher[i]},
                                                std::pair{gamma.wert[i], gammaVorher[i]}})
                if (alt > 0.0 && std::abs(neuWert / alt - 1.0) > 0.10) ruhig = false;
        verlauf << "Wechsel " << wechsel << (ruhig ? ": u und gamma ruhig — Ende\n" : ": u oder gamma noch bewegt\n");
        if (ruhig) break;
    }

    // vermerkt, was am Ende am Ton nicht trifft (UF5 a); eingetragen wird alles, was gesetzt ist — die Pruefung am Ton
    // steht in der letzten Runde
    for (const Parameter* p : {&decay, &hoch, &spaet, &cent, &delta, &b, &winkel, &gamma, &stossLeise, &stossLaut})
        for (std::size_t i = 0; i < n; ++i)
            if (p->ziel[i] && !p->trifft[i]) vermerkt << ' ' << p->name << '@' << tasten[i];

    const lumi::core_models::hammer::HammerString saite = saiteAus();
    std::ostringstream punkte;
    punkte << "// gemessen an Salamander (Yamaha C5), gesetzt durch das Modell hindurch (31d-7 B: SZ3 a, SM1 a, SM2 a — Stufe 1 am "
              "Modell der Moden, Stufe 2 am Ton), "
           << runde << " Runden am Ton; die letzte Runde ist mit diesen Werten gemessen\n"
           << "s.abklingS = kurveAusPunkten(" << punkteText(saite.decayS) << ");\n"
           << "s.abklingSpaetS = kurveAusPunkten(" << punkteText(saite.decayLateS) << ");\n"
           << "s.abklingHoch = kurveAusPunkten(" << punkteText(saite.decayHigh) << ");\n"
           << "s.verstimmungCent = kurveAusPunkten(" << punkteText(saite.detuneCent) << ");\n"
           << "s.inharmonizitaet = kurveAusPunkten(" << punkteText(saite.inharmonicity) << ");\n"
           << "s.stegWinkelGrad = kurveAusPunkten(" << punkteText(saite.bridgeAngleDegrees) << ");\n"
           << "s.polarisationWinkelGrad = kurveAusPunkten(" << punkteText(saite.polarizationAngleDegrees) << ");\n"
           << "s.polarisationCent = kurveAusPunkten(" << punkteText(saite.polarizationCent) << ");\n"
           << "s.stossLeise = kurveAusPunkten(" << punkteText(saite.impulseSoft) << ");\n"
           << "s.stossLaut = kurveAusPunkten(" << punkteText(saite.impulseLoud) << ");\n"
           << "// am Ton ohne Treffer (UF5 a: vermerkt):" << vermerkt.str() << '\n';
    std::ofstream(ziel / "stuetzpunkte.txt", std::ios::binary) << punkte.str();
    MESSAGE(verlauf.str() << punkte.str());
}

TEST_CASE("Loop Salamander 31i Winkel nach den Kurven der Suche (LUMIVIZ_31I_WINKEL)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_31I_WINKEL");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_WINKEL=<ergebnis_*.txt> setzt den Winkel an den Tasten 21-45 nach den Kurven der Suche und schreibt grand_piano_31i.lvinst");
        return;
    }
    const std::filesystem::path pfad = variable.toStdU16String();
    const std::optional<SalamanderValues> gelesen = readValues(kWerteDatei);
    const std::optional<Structures> strukturen = readStructure("projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt");
    REQUIRE(gelesen.has_value());
    REQUIRE(strukturen.has_value());
    std::vector<int> suchTasten;
    for (const KeySum& t : readReport(pfad)) suchTasten.push_back(t.midi);
    std::optional<lumi::core_models::hammer::HammerString> saite = modelltest::saiteAusErgebnis(pfad, suchTasten, *strukturen);
    REQUIRE_MESSAGE(saite.has_value(), pfad.string());
    REQUIRE_MESSAGE(lumi::loop::bodenVon(QStringLiteral("lib:steinway_d")), "steinway_d nicht gefunden — aus dem Projekt-Root starten");

    struct Punkt
    {
        KeyValues ziel;
        double winkel = 0.0;
        double besterWinkel = 0.0;  ///< der gemessene Winkel mit dem kleinsten Abstand — die Phantome folgen ihm nicht ueberall stetig
        double besterAbstand = 1e9;
        bool trifft = false;
    };
    std::vector<Punkt> punkte;
    for (const KeyValues& w : keyValuesFrom(*gelesen))
        if (w.midi <= kWinkelBis && !w.phantoms.empty())
            punkte.push_back({w, lumi::core_models::valueAtNote(saite->bridgeAngleDegrees, w.midi, lumi::core_models::Scale::Linear)});
    // ueber den Tasten mit Phantomen bleibt die Kurve, wie sie ist
    const lumi::core_models::Curve vorher = saite->bridgeAngleDegrees;
    REQUIRE(!punkte.empty());
    const auto setzeKurve = [&] {
        saite->bridgeAngleDegrees = {};
        for (const Punkt& p : punkte) saite->bridgeAngleDegrees.points.push_back({p.ziel.midi, p.winkel});
        for (const int midi : {kWinkelBis + 3, lumi::core_models::hammer::kKeyMax})
            saite->bridgeAngleDegrees.points.push_back({midi, lumi::core_models::valueAtNote(vorher, midi, lumi::core_models::Scale::Linear)});
    };
    std::ostringstream s;
    s << std::fixed << std::setprecision(2) << "# 31i-2: Winkel nach " << pfad.filename().string()
      << "; Abstand = Salamander − Modell der Phantome n >= 10, Treffer bis 3 dB (WK1 a)\n";
    constexpr double kWinkelMax = 10.0;
    for (int runde = 1; runde <= kRunden; ++runde)
    {
        setzeKurve();
        std::vector<int> offen;
        for (const Punkt& p : punkte)
            if (!p.trifft) offen.push_back(p.ziel.midi);
        lumi::loop::tonspeicher().leere();
        lumi::loop::Instrument instrument = modelltest::fluegel(QStringLiteral("lib:steinway_d"), &*saite);
        const std::vector<KeyValues> m = modelltest::verdichteAlle(offen, modelltest::messeTasten(instrument, offen));
        bool bewegt = false;
        std::size_t j = 0;
        s << "Runde " << runde << ':';
        for (Punkt& p : punkte)
        {
            if (p.trifft) continue;
            const std::optional<double> abstand = phantomAbstand(p.ziel, m[j++]);
            if (!abstand)
            {
                s << ' ' << p.ziel.midi << " ohne gemeinsame Phantome;";
                continue;
            }
            if (std::abs(*abstand) < std::abs(p.besterAbstand))
            {
                p.besterAbstand = *abstand;
                p.besterWinkel = p.winkel;
            }
            p.trifft = std::abs(*abstand) <= 3.0;
            s << ' ' << p.ziel.midi << ' ' << p.winkel << " Grad " << *abstand << " dB" << (p.trifft ? "*;" : ";");
            if (p.trifft || runde == kRunden) continue;
            const double tangens = std::tan(p.winkel * std::numbers::pi / 180.0) * std::pow(10.0, *abstand / 40.0);
            const double neu = std::clamp(std::atan(tangens) * 180.0 / std::numbers::pi, 0.05, kWinkelMax);
            bewegt = bewegt || std::abs(neu - p.winkel) > 0.01;
            p.winkel = neu;
        }
        s << '\n';
        if (!bewegt) break;
    }
    for (Punkt& p : punkte)
        if (p.besterAbstand < 1e9) p.winkel = p.besterWinkel;
    setzeKurve();
    s << "s.stegWinkelGrad = kurveAusPunkten(" << punkteText(saite->bridgeAngleDegrees) << ");\n"
      << "getroffen " << std::count_if(punkte.begin(), punkte.end(), [](const Punkt& p) { return p.trifft; }) << " von " << punkte.size() << '\n';
    std::ofstream(pfad.parent_path() / "winkel.txt", std::ios::binary) << s.str();

    lumi::loop::Instrument fluegel;
    REQUIRE(lumi::loop::ladeInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), fluegel));
    lumi::core_models::hammer::sanitizeHammerString(*saite);
    fluegeltest::setzeSaite(fluegel.schichten[0], *saite);
    fluegel.titel = QStringLiteral("Grand Piano 31i");
    REQUIRE(lumi::loop::speichereInstrument(fluegel, QString::fromStdU16String((pfad.parent_path() / "grand_piano_31i.lvinst").u16string())));
    MESSAGE(s.str());
}
