/**
 * @file Packing.hpp
 * @brief Publish, stage P-A: a found item as a package `<name>.<art>.lvdata`
 *        (docs/core-services/Publish_Konzept.md §3; decisions P3 a, P5 a,
 *        Patrik S125)
 *
 * The package is a `.lvdata` in **version 2** (a zip):
 *
 *     manifest.json                 like version 1, plus the block `package`
 *     data/<area>/<name>.<ext>      every dependency — and the main item
 *                                    if its kind has a folder of its own
 *     package/<file>                the main item without its own folder (a loop)
 *     frozen/<fingerprint>.wav      the waveform of a frozen clip (stage 30i,
 *                                    FP1 a) — in the manifest under `package.frozen`; a
 *                                    program before 30i ignores it
 *
 * The files in the package already refer to each other by the names they have at the
 * receiver: every reference to a dependency is `user:<name>` (P5 a).
 * Bundled and missing items stay as they were. A program that knows only
 * version 1 rejects the package and reports the newer version.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/Info.hpp"  // InstrumentLookup (HT5 a); brings in StringSets.hpp
#include "package/Collector.hpp"

#include <QByteArray>
#include <QString>

#include <vector>

namespace lumi::package
{

/// The version of the `.lvdata` that a package carries; an export of all data
/// stays at version 1 (`core::data_backup::kVersion`).
inline constexpr int kPackageVersion = 2;

/// The folder of a kind in the user folder (`instruments`, `samples`, `kits`,
/// `contours`); empty = the kind has none (loop).
[[nodiscard]] QString areaFolder(Kind kind);
/// The id of the data backup area (`instruments`, `samples`,
/// `kits`, `shapes`); empty = none.
[[nodiscard]] QString areaId(Kind kind);

/// The suggested name of the package: `<name>.<art>.lvdata` — for example
/// `titan.lvloop.lvdata`, `pump_bass.lvinst.lvdata`.
[[nodiscard]] QString packageName(const FoundItem& foundItem);
/// Where the main item is in the package (`package/titan.lvloop`,
/// `data/instruments/pump_bass.lvinst`).
[[nodiscard]] QString mainPath(const FoundItem& foundItem);
/// Where a dependency is in the package (`data/samples/snare_hit.wav`).
[[nodiscard]] QString packagePath(const Dependency& dependency);

/// A frozen clip of the loop as Publish sees it (stage 30i, FP1 a).
struct FrozenPart
{
    lumi::loop::ClipPlace place;
    QString label;      ///< "Bass · bar 5" — the channel, otherwise the pattern
    QByteArray fingerprint;   ///< the current one, not the saved one (FV2 a)
    QString file;        ///< the waveform; empty = it is not available
    qint64 size = 0;
};

/// Per clip with a marker, by channel and bar: the current fingerprint for `rate` and whether its
/// waveform is available. Writes nothing.
[[nodiscard]] std::vector<FrozenPart> frozenParts(const lumi::loop::Loop& loop, int rate,
                                                  const lumi::loop::InstrumentLookup& strings);
/// The same for the saved file (Publish uses it). Empty = not a readable loop file.
[[nodiscard]] std::vector<FrozenPart> frozenParts(const QString& loopFile, int rate,
                                                  const lumi::loop::InstrumentLookup& strings);

struct PackResult
{
    bool ok = false;
    QString errorText;
    int files = 0;      ///< without manifest, with the waveforms
    qint64 size = 0;   ///< of the files before packing
    int frozen = 0;       ///< of these, waveforms
};

/// Writes the package to `target` (completely or not at all). `foundItem` must be `ok`.
/// `frozen`: the fingerprints whose waveform goes along (from `frozenParts`); each one once,
/// one that is not available (any more) stays out.
[[nodiscard]] PackResult pack(const FoundItem& foundItem, const QString& target, const QString& appVersion,
                                 const std::vector<QByteArray>& frozen = {});
/// Where the waveform for the fingerprint is in the package (`frozen/<fingerprint>.wav`).
[[nodiscard]] QString frozenPath(const QByteArray& fingerprint);

}  // namespace lumi::package
