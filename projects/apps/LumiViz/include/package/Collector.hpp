/**
 * @file Collector.hpp
 * @brief Publish, stage P-A: what an item refers to — collected over all levels
 *        (docs/core-services/Publish_Konzept.md §2a, §3; decisions P1 a, P3 a,
 *        Patrik S125)
 *
 * A loop refers to instruments, sounds and a kit; a kit to sounds and
 * instruments; an instrument to samples and shapes. Starting from a file, `collect`
 * walks all references and divides them into three heaps:
 *
 *  - **Dependencies** — own ones (`user:<name>`) and files in a free place; they
 *    go into the package and are called `user:<name>` at the receiver (P3 a).
 *  - **Bundled items** — `piano`, `kit:kick`, `lib:clap_1`, `heart`, `808`;
 *    only the name goes along.
 *  - **Missing items** — a reference whose file does not exist.
 *
 * No Qt widget, writes nothing. Whoever wants to check bundled items (instruments,
 * shapes, kits) needs a `QCoreApplication` — as everywhere in the loop.
 */
#pragma once

#include "loop/Exchange.hpp"

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace lumi::package
{

/// The kinds of the loop family (stage P-A); composition and effect chain follow in P-B.
enum class Kind : int
{
    Instrument = 0,
    Kit,
    Loop,
    Contour,
    Sample,
    /// A chord (`.lvchord`, stage 26a, S-T3 a): refers to nothing, nothing refers to it —
    /// it goes into the package only as the main item.
    Chord,
    /// Pattern, clip and track as files (loop, stage 33, PE1-1 a): they have references like a loop,
    /// are not referred to and go to the receiver's user folder.
    Pattern,
    Clip,
    Lane,
};

/// How the kind appears in the manifest and in the name of the package: `lvinst`, `lvkit`,
/// `lvloop`, `lvcontour`, `sample`, `lvchord`, `lvpattern`, `lvclip`, `lvtrack`.
[[nodiscard]] QString kindText(Kind kind);
/// Pattern, clip and track as the kind of the files in the loop (`loop/Exchange.hpp`); nothing = none of them.
[[nodiscard]] std::optional<loop::ExchangeKind> exchangeKind(Kind kind);
/// The kind of a file by its extension; a sample by any extension of
/// `loop::sampleExtensions`. Empty = not a kind that can be published.
[[nodiscard]] std::optional<Kind> kindOfFile(const QString& file);

enum class Origin : int
{
    Own,      ///< in the user folder of the kind (`user:<name>`)
    FreePlace,  ///< anywhere else — next to the loop, on the disk
};

/// A file that goes into the package.
struct Dependency
{
    Kind kind = Kind::Sample;
    QString file;  ///< absolute, as it is at the sender
    /// The name at the receiver: `user:<name>`. Own ones keep their name,
    /// a file in a free place gets it from the file name
    /// (`loop::ownName`); equal names of a kind become `<name>_2`.
    QString name;
    Origin origin = Origin::Own;
    /// The references that pointed to it, as the model carries them (a
    /// path is absolute) — packing rewrites these.
    QStringList refs;
    /// Who refers to it: the titles, in the order of the found item, each once.
    QStringList namedBy;
};

struct MissingItem
{
    Kind kind = Kind::Sample;
    QString ref;
    QString namedBy;

    [[nodiscard]] bool operator==(const MissingItem&) const = default;
};

/// A reference with its kind — for bundled items, whose name alone does not
/// tell the kind (`piano` is an instrument, `heart` a shape).
struct Ref
{
    Kind kind = Kind::Sample;
    QString text;

    [[nodiscard]] bool operator==(const Ref&) const = default;
};

struct FoundItem
{
    bool ok = false;
    QString errorText;  ///< only if `ok` is false: the main file is missing or not readable
    Kind kind = Kind::Loop;
    QString mainFile;  ///< absolut
    QString title;       ///< what the program calls the item
    /// For instrument, kit, contour, sample and chord: the name at the receiver
    /// (`user:<name>`). A loop has none — it goes where the
    /// receiver stores it.
    QString mainName;
    /// By kind (in the order of `Art`), within that by name.
    std::vector<Dependency> dependencies;
    /// The references to bundled items, sorted by text, each once.
    std::vector<Ref> bundled;
    std::vector<MissingItem> missing;

    /// The dependency of a kind with this name; nullptr = none.
    [[nodiscard]] const Dependency* find(Kind kind, const QString& name) const;
};

/// Collects what `file` refers to, over all levels. Every file occurs once,
/// even if it is referred to several times.
[[nodiscard]] FoundItem collect(const QString& file);

/// What a reference is for the reader.
enum class Finding : int
{
    Nothing,        ///< empty or a computed tone
    Bundled,  ///< and present
    File,         ///< own or in a free place, and present
    Missing,
};
/// Resolves a reference of a kind like the collector does (a relative path from
/// `basis`); for `Finding::File`, `file` holds the path.
[[nodiscard]] Finding findingOfRef(Kind kind, const QString& ref, const QString& basis, QString* file = nullptr);
/// The file that a reference points to. Empty = bundled, nothing or missing.
[[nodiscard]] QString fileOfRef(Kind kind, const QString& ref, const QString& basis);
/// A key that counts a file once, even under two spellings.
[[nodiscard]] QString fileKey(const QString& file);

}  // namespace lumi::package
