/**
 * @file Import.hpp
 * @brief Publish, stage P-A: look at a package `.lvdata` version 2 and
 *        import it (docs/core-services/Publish_Konzept.md §3; decisions P3 a,
 *        P5 a, P6 a, Patrik S125)
 *
 * Every dependency goes to the user folder of its kind, and so does the main item —
 * except a loop, which goes where the receiver stores it. If a name
 * already exists with different content, the choice per file decides (P6 a):
 * **Keep both** (default) — the one from the package is called `<name>_2`, and every
 * reference in the package is changed along with it; **Replace mine**; **Use mine** — the
 * package then names the own one. What is identical byte for byte is not
 * written.
 *
 * Only what the manifest names is read, and only under paths that match kind
 * and name; everything else in the archive is left alone. No Qt widget.
 *
 * Waveforms of frozen clips (stage 30i, FP3 a): first write loop and files,
 * then compute the fingerprint at the receiver per clip with a marker; only what
 * equals one of them goes into the folder `frozen`, and only where there is no
 * readable file yet.
 */
#pragma once

#include "core/DataBackup.hpp"
#include "package/Collector.hpp"

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <map>
#include <optional>
#include <vector>

namespace lumi::package
{

/// The kind for its text in the manifest (`artText`); empty = unknown.
[[nodiscard]] std::optional<Kind> kindFromText(const QString& text);

/// A file in the package, compared with the user folder.
struct PackageFile
{
    Kind kind = Kind::Sample;
    QString filePath;  ///< in the package (`data/samples/kick.wav`)
    QString name;  ///< its name in the package (`kick`)
    bool mainItem = false;
    bool ownAtSender = true;  ///< `origin` in the manifest: `own` or `elsewhere`
    QStringList namedBy;
    qint64 size = 0;
    QDateTime changed;
    lumi::core::databackup::State state = lumi::core::databackup::State::New;
    QString ownFile;  ///< only for `Same` and `NameTaken`: the file of the receiver
    qint64 ownSize = 0;
    QDateTime ownChanged;
};

struct PackageContent
{
    bool ok = false;
    QString errorText;
    QString appVersion;
    QDateTime exported;
    Kind kind = Kind::Loop;
    QString title;
    QString name;       ///< the name of the main item; empty for a loop
    QString mainPath;  ///< in the package
    /// The main item (if its kind has a folder) and the dependencies,
    /// in the order of the manifest.
    std::vector<PackageFile> files;
    std::vector<Ref> bundled;
    /// Bundled items that do not exist at the receiver (an older version).
    std::vector<Ref> bundledMissingHere;
    /// What was already missing at the sender.
    std::vector<MissingItem> missing;
    /// Waveforms of frozen clips in the package (only for a loop) and their bytes in total.
    int frozen = 0;
    qint64 frozenSize = 0;

    /// Does the main item need a storage place (`PackageSelection::target`)? A loop does.
    [[nodiscard]] bool needsTarget() const { return kind == Kind::Loop; }
    /// The file name of the main item as the sender had it (`titan.lvloop`).
    [[nodiscard]] QString fileName() const;
    /// This many names already exist with different content.
    [[nodiscard]] int taken() const;
};

/// Is `file` a package (version 2 with the block `package`)? Reads only the manifest.
[[nodiscard]] bool isPackage(const QString& file);

/// Look at a package and compare it with the user folder. Writes nothing.
[[nodiscard]] PackageContent openPackage(const QString& file);

struct PackageSelection
{
    /// Path in the package -> choice; what is missing is **Keep both** (`Choice::Both`, P6 a).
    std::map<QString, lumi::core::databackup::Choice> perFile;
    /// Where the main item goes if `needsTarget()`: the full path.
    QString target;
    /// The output rate of the receiver — the fingerprint is computed with it (FP3 a);
    /// 0 = store no waveforms.
    int rate = 0;
};

struct PackageResult
{
    bool ok = false;
    QString errorText;
    int fresh = 0;             ///< new names written
    int replaced = 0;         ///< own ones replaced (Replace mine)
    int renamed = 0;       ///< added under a new name (Keep both)
    int ownTaken = 0;  ///< the own one taken (Use mine)
    int same = 0;          ///< already there, identical byte for byte
    /// Per renamed file "bass → bass_2", for the message.
    QStringList renamings;
    /// Where the main item is now.
    QString mainFile;
    /// Frozen clips (FP3 a): how many the imported loop carries, how many now play
    /// their waveform, how many of those came from the package.
    int frozenClips = 0;
    int frozenReady = 0;
    int frozenPlaced = 0;
};

/// Imports the package.
[[nodiscard]] PackageResult importPackage(const QString& file, const PackageSelection& choice);

/// The name that **Keep both** gives a file: `<name>_2`, `_3` … — the
/// first one that exists neither at the receiver nor in the package. For the dialog.
[[nodiscard]] QString keepBothName(const PackageContent& content, const PackageFile& file);
/// The bytes of a file in the package (`filePath` as in `PackageFile`); empty = none.
[[nodiscard]] QByteArray packageData(const QString& package, const QString& filePath);

}  // namespace lumi::package
