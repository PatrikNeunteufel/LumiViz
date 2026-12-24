/**
 * @file Tonspeicher.hpp
 * @brief Loop: ein Speicher je Ton fuer das ganze Programm
 *        (docs/audio/Spielweisen_Konzept.md §4.5, Stufe 29b; Entscheide H1 a, H3 a,
 *        TV2 a, TV4 a)
 *
 * Was einmal gerechnet oder dekodiert ist, liegt hier — Loop-Panel, Composer und
 * alle Clips desselben Loops teilen es, eine Bearbeitung rechnet nur die neuen
 * Toene. Der Speicher liegt im Arbeitsspeicher und hat eine Grenze; ist sie
 * erreicht, geht der am laengsten nicht gebrauchte Ton. Ein Programm, das einen
 * verworfenen Ton noch haelt, behaelt ihn, bis es ihn loslaesst.
 *
 * Der Schluessel ist ein Fingerabdruck der Eingaben (TV2 a): der Tonname, die
 * Rate und `instrumentAbdruck` — aendert sich ein Instrument, bekommen seine
 * Toene neue Schluessel, die alten fallen mit der Zeit heraus. Von jedem Thread
 * aus benutzbar.
 */
#pragma once

#include "loop/Instrument.hpp"
#include "loop/ComputeCore.hpp"

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace lumi::loop
{

/// Die Grenze, solange nichts anderes eingestellt ist (H3 a): 1 GB.
inline constexpr std::size_t kTonspeicherVorgabeBytes = std::size_t{1} << 30;

/// Was der Speicher gerade haelt und was er bisher getan hat.
struct TonspeicherStand
{
    std::size_t toene = 0;        ///< Eintraege
    std::size_t bytes = 0;        ///< ihre Abtastwerte zusammen
    std::uint64_t treffer = 0;    ///< `hole` fand den Ton
    std::uint64_t gelegt = 0;     ///< `lege` nahm einen neuen auf
    std::uint64_t verworfen = 0;  ///< an der Grenze gegangen
};

class Tonspeicher
{
public:
    /// Der Ton zum Schluessel, nullptr = keiner. Ein gefundener gilt als gerade gebraucht. FZ9 a (S259): auch einer, der
    /// an der Grenze ging, den aber ein Programm oder Auftrag noch haelt — er kommt nicht zurueck in den Speicher (sonst
    /// verdraengte er andere), wird aber nicht ein zweites Mal gerechnet.
    [[nodiscard]] std::shared_ptr<const Klang> hole(const QString& schluessel);
    /// Einen Ton aufnehmen (ein vorhandener zum selben Schluessel wird ersetzt), mit der
    /// Zeit, die er zum Rechnen oder Dekodieren brauchte. Danach gilt die Grenze.
    void lege(const QString& schluessel, std::shared_ptr<const Klang> klang, double rechenzeitMs);
    /// Die gemessene Zeit des Tons (Grundlage fuer F4 a); leer = nie gemessen. FZ9 a (S259): die Zeit bleibt, wenn der Ton
    /// an der Grenze geht — sie ist eine Messung, kein Speicher; erst `leere` vergisst sie.
    [[nodiscard]] std::optional<double> rechenzeitMs(const QString& schluessel) const;

    void setzeGrenze(std::size_t bytes);
    [[nodiscard]] std::size_t grenze() const;
    [[nodiscard]] TonspeicherStand stand() const;
    /// Alles vergessen, auch die Zaehler (fuer Tests und nach einem Import).
    void leere();

private:
    struct Eintrag
    {
        QString schluessel;
        std::shared_ptr<const Klang> klang;
        std::size_t bytes = 0;
        double rechenzeitMs = 0.0;
    };
    void haltGrenze();  ///< unter der Sperre

    mutable std::mutex m_sperre;
    std::list<Eintrag> m_reihe;  ///< vorn der zuletzt gebrauchte
    std::map<QString, std::list<Eintrag>::iterator> m_orte;
    /// FZ9 a: je Schluessel die gemessene Zeit — auch fuer Toene, die an der Grenze gingen
    std::map<QString, double> m_zeiten;
    /// FZ9 a: je Schluessel der Ton, solange ihn jemand haelt — auch nachdem er an der Grenze ging
    std::map<QString, std::weak_ptr<const Klang>> m_gehalten;
    std::size_t m_grenze = kTonspeicherVorgabeBytes;
    TonspeicherStand m_stand;
};

/// Der eine Speicher des Programms.
[[nodiscard]] Tonspeicher& tonspeicher();

/// 31e-2: einen Ton einmal rechnen — rechnet ihn gerade ein anderer Thread unter demselben Schluessel, wartet es auf dessen
/// Ergebnis, statt ihn ein zweites Mal zu rechnen (ein Fenster des Mitschwingens braucht die Kraft der Toene, die der Auftrag
/// zugleich rechnet). Das Ergebnis kommt in den Speicher, wenn `gilt` leer ist oder wahr sagt (LS1 a: ein abgebrochener Ton
/// gilt nicht).
[[nodiscard]] std::shared_ptr<const Klang> rechneEinmal(const QString& schluessel, const std::function<Klang()>& rechne,
                                                        const std::function<bool()>& gilt = {});

/// Was in den Settings fuer die Grenze einstellbar ist (Stufe 29f, TS1 a): 0,25 bis 64 GB.
inline constexpr int kTonspeicherMinMb = 256;
inline constexpr int kTonspeicherMaxMb = 64 * 1024;

/// Die Grenze aus den Settings (`loop/soundMemoryMB`) in MB, ohne Eintrag die Vorgabe;
/// auf den einstellbaren Bereich geklemmt.
[[nodiscard]] int gemerkteTonspeicherGrenzeMb();
/// Die Grenze in den Settings merken (geklemmt) und dem Speicher geben — eine kleinere
/// gilt sofort. Die Vorgabe selbst wird nicht eingetragen.
void merkeTonspeicherGrenzeMb(int mb);

/// Der Fingerabdruck eines Instruments (TV2 a): ein Hash ueber das Instrument, wie es
/// in die Datei geschrieben wuerde, je Sample-Schicht Ort, Groesse und Aenderungszeit
/// der Datei und je Shape-Schicht der Inhalt der Zeichnung.
[[nodiscard]] QByteArray instrumentAbdruck(const Instrument& instrument);

/// Der Schluessel eines gerechneten Tons (`inst:…`).
[[nodiscard]] QString tonSchluessel(const QString& tonName, int rate, const QByteArray& abdruck);

/// Der Schluessel eines dekodierten Klangs (`kit:`, `lib:`, eigenes Sample, Datei):
/// Name, Rate, Ort, Groesse und Aenderungszeit der Datei.
[[nodiscard]] QString klangSchluessel(const QString& klangName, const QString& datei, int rate);

}  // namespace lumi::loop
