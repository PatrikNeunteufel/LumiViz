/**
 * @file Anbindung.hpp
 * @brief Sichttest-Steuerung: der Tester `Sichttest.exe` loest in LumiViz
 *        Aktionen aus (docs/ui/Composer_Konzept.md §12.2 Naht N20;
 *        Spezifikation: SichtTest_Helper `docs/Specification.md`, bis v0.4.0
 *        `docs/Konzept_Steuerung.md`; LumiViz-Eigenes: docs/Sichttest_Steuerung.md)
 *
 * Nur mit dem Schalter `--testing` laedt LumiViz die `SichttestSteuerung1.dll`
 * aus dem Ordner der Exe — gelinkt wird nichts, ein gewoehnlicher Start laedt
 * nichts und oeffnet nichts. Die Koepfe des Pakets stehen allein in
 * `Anbindung.cpp`, hinter `SICHTTEST_VORHANDEN`; dieser Kopf traegt nur Typen
 * der App, damit jeder Teil seine Aktionen selbst anmelden kann.
 *
 * Threads: alles im GUI-Thread. Die Aktionen laufen dort, wenn der Tester sie
 * ausloest — nie, bevor `verbinde()` gerufen wurde.
 *
 * Rueckbau (Konzept §12): `include/sichttest` und `src/sichttest` loeschen,
 * die include()-Zeile in `src/Source.cmake` nehmen, Naht N20 zuruecknehmen.
 */
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace lumi::sichttest
{

/// Was eine Aktion dem Tester antwortet: erledigt, gescheitert oder
/// „die Argumente passen nicht" — dazu ein Satz, der im Tester am Punkt steht.
struct Result
{
    enum class Status
    {
        Ok,
        Error,
        Invalid,
    };
    Status status = Status::Ok;
    QString text;
};

[[nodiscard]] inline Result ok(const QString& text = {}) { return {Result::Status::Ok, text}; }
[[nodiscard]] inline Result errorText(const QString& text) { return {Result::Status::Error, text}; }
[[nodiscard]] inline Result invalid(const QString& text)
{
    return {Result::Status::Invalid, text};
}

/// Die Schalter einer Aktion (Konzept der Steuerung §3).
enum Flag : unsigned
{
    None = 0,
    AsksFirst = 0x1,         ///< ersetzt Zustand, der verloren gehen kann; der Tester fragt vorher
    FirstRunOnly = 0x2,       ///< raeumt ab; entfaellt beim Fortsetzen eines Laufs
    WaitsForHuman = 0x4,   ///< fragt in der App nach; keine Frist im Tester
    QuitsApplication = 0x8,  ///< nach der Antwort endet die App oder startet neu
};

/// Steht `--testing` unter den Argumenten?
[[nodiscard]] bool requested(const QStringList& arguments);

/// Liegt die DLL der Steuerung neben der Exe? Im Release-Paket fehlt sie —
/// dann gibt es keinen Tester, und was nur ihm dient (eine Einstellung),
/// bleibt unsichtbar. Ohne das Paket gebaut: immer false.
/// `exeOrdner`: leer = der Ordner dieser Exe (nur Tests nennen einen anderen).
[[nodiscard]] bool present(const QString& exeFolder = {});

/// Der Root des Projekts: von `ab` aufwaerts der erste Ordner, der
/// `.sichttest/sichttest.projekt.json` enthaelt — dieselbe Regel wie im
/// Tester. Leer = keiner gefunden.
[[nodiscard]] QString projectRoot(const QString& ab);

/// Eine Datei aus den Argumenten einer Aktion: absolut wie angegeben, relativ
/// ab `root` (die Listen nennen ihre Vorlagen ab dem Root des Projekts).
/// Leer = `angabe` ist leer oder benennt keine vorhandene Datei.
[[nodiscard]] QString resolve(const QString& spec, const QString& root);

/// `an` oder `aus` aus den Argumenten — als einzelner Wert (`composer an`,
/// kommt als `wert` an) oder unter `schluessel`. Leer = keines von beiden.
[[nodiscard]] std::optional<bool> onOrOff(const QJsonObject& arguments,
                                            const QString& key = QStringLiteral("wert"));

/// Eine Zeit aus den Argumenten, in Millisekunden: `m:ss`, `m:ss.z` (wie die
/// Listen und das Panel Composer sie schreiben) oder Sekunden als Zahl
/// (`20`, `20.5`). Leer = keine Zeit oder negativ.
[[nodiscard]] std::optional<qint64> timeMs(const QString& spec);

/// Der erste nicht leere Wert unter den Schluesseln — `schluessel`, sonst
/// `wert` (ein einzelner Wert ohne Schluessel kommt als `wert` an).
[[nodiscard]] QString argument(const QJsonObject& arguments, const QString& key);

class Connector
{
public:
    using Action = std::function<Result(const QJsonObject& arguments)>;

    enum class State
    {
        Disconnected,
        Connecting,
        Connected,
        Rejected,  ///< die Fassung von Schnittstelle oder Protokoll passt nicht
    };

    /// Die DLL aus dem Ordner der Exe laden und die Sitzung anlegen. Leer =
    /// es gibt keine Steuerung (ohne das Paket gebaut, die DLL fehlt, die
    /// Fassung passt nicht); `grund` nennt dann einen Satz dazu.
    /// `exeOrdner`: der Ordner, in dem die DLL liegt und von dem aus der Root
    /// des Projekts gesucht wird — leer = der Ordner dieser Exe (nur Tests
    /// nennen einen anderen).
    [[nodiscard]] static std::unique_ptr<Connector> load(const QString& version,
                                                         QString* reason = nullptr,
                                                         const QString& exeFolder = {});
    ~Connector();
    Connector(const Connector&) = delete;
    Connector& operator=(const Connector&) = delete;

    /// Eine Aktion anmelden — vor oder nach `verbinde()`. false = der Name
    /// ist ungueltig oder schon vergeben.
    bool action(const QString& name, const QString& description, const QString& parameter,
                Action action, unsigned flags = None);
    /// Die angemeldeten Namen, in der Reihenfolge des Anmeldens.
    [[nodiscard]] QStringList actions() const;

    /// Mit dem Tester verbinden; startet ihn, wenn keiner lauscht. Kehrt
    /// sofort zurueck — ab hier kann die App gesteuert werden. Wie es ausging,
    /// steht im Log, sobald es feststeht.
    bool connect();
    [[nodiscard]] State state() const;
    [[nodiscard]] QString lastError() const;
    /// Was die geladene DLL ueber sich sagt, als ein Satz fuer das Log:
    /// Produktversion, Fassung der Schnittstelle, Spanne des Protokolls.
    [[nodiscard]] QString dllVersion() const;
    /// Der Root des Projekts, ab dem die Aktionen ihre Dateien suchen.
    [[nodiscard]] const QString& root() const;

private:
    Connector();
    struct Inner;
    std::unique_ptr<Inner> m;
};

}  // namespace lumi::sichttest
