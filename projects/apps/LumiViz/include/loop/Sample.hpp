/**
 * @file Sample.hpp
 * @brief Loop: user samples — where they are stored, how a layer refers to them, and
 *        their loaded data (docs/audio/Loop_Konzept.md §4h, stage 11a;
 *        decisions S1 a and S2 a, Patrik S115)
 *
 * A user sample is stored as an audio file in the user folder of the app under
 * `samples`, and a layer refers to it as `user:<name>` — the same rule as
 * for user instruments (P2 a). A file at an arbitrary place is given by its
 * path. Recordings are `<name>.wav`; a file copied in keeps its
 * extension, the name without extension is unique in the folder.
 *
 * The data of a sample is decoded once and remembered — in
 * `kSampleRate`, stereo. Only code that has an audio engine can decode
 * (`loadSounds` in Kit.hpp); `renderTone` takes what is remembered.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/ComputeCore.hpp"

#include <QString>
#include <QStringList>

#include <memory>

namespace lumi::loop
{

/// The prefix of a user sample: `user:table_knock`.
inline constexpr const char* kSamplePrefix = "user:";

/// Does `soundRef` refer to a user sample (`user:<name>`)?
[[nodiscard]] bool isOwnSample(const QString& soundRef);
/// The folder of the user samples (it is not created); empty = Qt reports
/// no user folder.
[[nodiscard]] QString ownSampleFolder();
/// For tests only: another folder; empty = the real one again.
void setOwnSampleFolderForTests(const QString& folder);
/// The extensions that count as a sample in the folder (lower case, without the dot).
[[nodiscard]] const QStringList& sampleExtensions();
/// The file of a user sample — the one in the folder, whatever its
/// extension. Empty = not a valid name (`isOwnName`), no folder or
/// no such file.
[[nodiscard]] QString ownSampleFile(const QString& name);
/// The user samples as `user:<name>`, sorted by name. Read anew every
/// time. Files with a name that no layer can use are left out.
[[nodiscard]] QStringList ownSamples();
/// The file for what a layer refers to: a user sample by name, a
/// sound of the bundled kit (`kit:kick`, since stage 11c), a
/// bundled sample (`lib:<name>`, S123), otherwise the ref itself as a
/// path. Empty = nothing given or not found.
[[nodiscard]] QString sampleFile(const QString& soundRef);
/// What a sample is called in the program: "table_knock" or the file name.
[[nodiscard]] QString sampleTitle(const QString& soundRef);

/// Copy an audio file to the user samples (S2 a: "Copy the file to My
/// samples"). The name is derived from the file name (`ownName`); if
/// the same file (same content) already exists under it, that one is taken; with
/// different content the copy gets a number appended (`cello_2`).
/// Empty = the source is missing, its name yields none, or writing
/// failed; otherwise the ref `user:<name>`.
[[nodiscard]] QString addToOwn(const QString& source);
/// Delete a user sample. false = there was none.
bool deleteOwnSample(const QString& name);

/// What happens to an audio file chosen via "File..." (decision
/// S2 a): the user is asked until "Don't ask again" remembers the choice
/// (`loop/sampleCopyChoice`); it can be changed in the Settings.
enum class SampleCopy : int
{
    Ask = 0,
    Copy,  ///< to the user samples, `user:<name>`
    InPlace,     ///< the file stays where it is and is given by its path
};
[[nodiscard]] SampleCopy sampleCopyChoice();
void setSampleCopyChoice(SampleCopy choice);

// --- the loaded data ------------------------------------------------------

/// Samples are decoded and remembered at this sample rate.
inline constexpr int kSampleRate = 48000;

/// The data of a sample as it was decoded.
struct SampleData
{
    int rate = 0;  ///< Sample rate of `sound`
    Sound sound;   ///< Stereo
};

/// The remembered data for a ref; nullptr = not loaded (yet), or
/// the file has changed since — then the data is forgotten.
[[nodiscard]] std::shared_ptr<const SampleData> sampleData(const QString& soundRef);
/// Remember data — whoever decoded it (`loadSounds`), a recording, a test.
/// Empty data is not remembered.
void rememberSampleData(const QString& soundRef, int rate, std::vector<float> stereo);
/// Forget: one, or with an empty ref all of them.
void forgetSampleData(const QString& soundRef = {});

}  // namespace lumi::loop
