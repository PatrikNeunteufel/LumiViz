/**
 * @file Connection.hpp
 * @brief Sichttest control: the tester `Sichttest.exe` triggers actions in
 *        LumiViz (docs/ui/Composer_Konzept.md §12.2 seam N20;
 *        specification: SichtTest_Helper `docs/Specification.md`, up to v0.4.0
 *        `docs/Konzept_Steuerung.md`; LumiViz specifics: docs/Sichttest_Steuerung.md)
 *
 * Only with the switch `--testing` does LumiViz load the `SichttestSteuerung1.dll`
 * from the folder of the exe — nothing is linked, an ordinary start loads
 * nothing and opens nothing. The headers of the package are only in
 * `Connection.cpp`, behind `SICHTTEST_VORHANDEN`; this header carries only types
 * of the app so that every part can register its actions itself.
 *
 * Threads: everything in the GUI thread. The actions run there when the tester
 * triggers them — never before `connect()` has been called.
 *
 * Removal (concept §12): delete `include/sichttest` and `src/sichttest`,
 * take out the include() line in `src/Source.cmake`, revert seam N20.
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

/// What an action answers to the tester: done, failed or
/// "the arguments do not fit" — plus a sentence shown at the item in the tester.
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

/// The switches of an action (concept of the control §3).
enum Flag : unsigned
{
    None = 0,
    AsksFirst = 0x1,         ///< replaces state that can be lost; the tester asks beforehand
    FirstRunOnly = 0x2,       ///< cleans up; is omitted when a run is resumed
    WaitsForHuman = 0x4,   ///< asks in the app; no time limit in the tester
    QuitsApplication = 0x8,  ///< after the answer the app quits or restarts
};

/// Is `--testing` among the arguments?
[[nodiscard]] bool requested(const QStringList& arguments);

/// Is the DLL of the control next to the exe? It is missing in the release package —
/// then there is no tester, and what serves only it (a setting)
/// stays invisible. Built without the package: always false.
/// `exeFolder`: empty = the folder of this exe (only tests name another one).
[[nodiscard]] bool present(const QString& exeFolder = {});

/// The root of the project: from `ab` upward the first folder that
/// contains `.sichttest/sichttest.projekt.json` — the same rule as in the
/// tester. Empty = none found.
[[nodiscard]] QString projectRoot(const QString& from);

/// A file from the arguments of an action: absolute as given, relative
/// from `root` (the lists name their templates relative to the root of the project).
/// Empty = `spec` is empty or names no existing file.
[[nodiscard]] QString resolve(const QString& spec, const QString& root);

/// `an` or `aus` from the arguments — as a single value (`composer an`,
/// arrives as `value`) or under `key`. Empty = neither of the two.
[[nodiscard]] std::optional<bool> onOrOff(const QJsonObject& arguments,
                                            const QString& key = QStringLiteral("wert"));

/// A time from the arguments, in milliseconds: `m:ss`, `m:ss.z` (as the
/// lists and the panel Composer write it) or seconds as a number
/// (`20`, `20.5`). Empty = not a time or negative.
[[nodiscard]] std::optional<qint64> timeMs(const QString& spec);

/// The first non-empty value among the keys — `key`, otherwise
/// `value` (a single value without a key arrives as `value`).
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
        Rejected,  ///< the version of the interface or the protocol does not match
    };

    /// Load the DLL from the folder of the exe and create the session. Empty =
    /// there is no control (built without the package, the DLL is missing, the
    /// version does not match); `reason` then gives a sentence about it.
    /// `exeFolder`: the folder that contains the DLL and from which the root
    /// of the project is searched — empty = the folder of this exe (only tests
    /// name another one).
    [[nodiscard]] static std::unique_ptr<Connector> load(const QString& version,
                                                         QString* reason = nullptr,
                                                         const QString& exeFolder = {});
    ~Connector();
    Connector(const Connector&) = delete;
    Connector& operator=(const Connector&) = delete;

    /// Register an action — before or after `connect()`. false = the name
    /// is invalid or already taken.
    bool action(const QString& name, const QString& description, const QString& parameter,
                Action action, unsigned flags = None);
    /// The registered names, in the order of registration.
    [[nodiscard]] QStringList actions() const;

    /// Connect to the tester; starts it if none is listening. Returns
    /// immediately — from here on the app can be controlled. How it turned out
    /// is in the log as soon as it is known.
    bool connect();
    [[nodiscard]] State state() const;
    [[nodiscard]] QString lastError() const;
    /// What the loaded DLL says about itself, as one sentence for the log:
    /// product version, version of the interface, span of the protocol.
    [[nodiscard]] QString dllVersion() const;
    /// The root of the project from which the actions look for their files.
    [[nodiscard]] const QString& root() const;

private:
    Connector();
    struct Inner;
    std::unique_ptr<Inner> m;
};

}  // namespace lumi::sichttest
