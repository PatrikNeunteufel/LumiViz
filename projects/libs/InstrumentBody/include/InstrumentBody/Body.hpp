/**
 * @file Body.hpp
 * @brief A computed instrument body: what the file `.lvinstbody` carries
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S146–S148: KB1 a, BM3 a,
 *        BM5 a, PL31c-5 a, ST1 a; stage 31c-5d)
 *
 * The computed modes (per mode the frequency, loss factor, value of the shape per bridge point,
 * radiation weight per listening point) and above them the statistical part (its quantities and the seed;
 * the drawing happens when the responses are formed). Plus what the body was made from and how: the
 * fingerprint of the build plan and the version of the calculation — a test reports a body that no
 * longer matches its build plan or the calculation (BM3 a, modelled on the guard of the sound revision).
 *
 * Reading and writing with Qt JSON in the app (`loop/Body`); here only the data.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Statistics.hpp"

#include <string>
#include <vector>

namespace lumi::body
{

/// The version of the file `.lvinstbody` this program writes; it does not read a higher one.
/// Version 2 (S149, DM1 a): the materials with their loss factor, per mode the shares of the
/// strain energy per material, in the statistical part their mean. Version 1 stays readable.
/// Version 3 (S196, F-K1 a): per mode `airShare`, the share of the kinetic energy in the air of the
/// holes (always written, 0 = without a cavity) — with it the damping of a coupled
/// mode can be recomputed: η = (1 − share) · η of the plate + share / Q factor of the air. Version 2 stays readable
/// (share 0).
/// Version 4 (S199, KQ25 a): `origin` — where the body comes from, `plan` (computed from a build plan) or
/// `measurement` (modal fit to a measurement, e.g. the guitar from the archive Mores 2021); plus `measurement` with
/// file, fingerprint and version of the fit. Both always written. Version 3 is read as `plan`.
/// Version 5 (S206, KQ35-2 a): the direction at the bridge — per mode `bridgeAngle` (angle against the normal of the
/// top plate, degrees; `bridge` is the shape value along this direction), in the statistical part `bridgeAngle`
/// (magnitude for the drawn modes, sign drawn) and `parallelFactor` (KQ35-1 a: modes only parallel to the top plate).
/// All always written; a body from a build plan writes 0. Version 4 is read with 0.
/// Version 6 (S211, KQ53 a): per mode `springShare`, the share of the strain energy in the point springs
/// (KQ49 a; always written, 0 = without springs) — with it the damping of a body with springs can be
/// recomputed. Version 5 is read with 0.
/// Version 7 (S215, KQ59 a, KQ63 a): per mode `tubeShare`, the share of the kinetic energy in the air along a
/// tube (build plan version 10; always written, 0 = one pressure), a part of `airShare` — with it the
/// damping can be recomputed: η = (1 − airShare) · η of the plate + (airShare − tubeShare) / Q factor of the openings +
/// tubeShare / Q factor of the tube. Version 6 is read with 0.
/// Version 8 (S218, KQ71 a): per mode `airLoss`, the loss factor the air gives the mode (always written,
/// 0 = without a cavity): η = (1 − airShare) · η of the plate + airLoss. With the openings from their geometry
/// (build plan version 11) it depends on the radiation per mode and cannot be recomputed from the shares.
/// Version 7 is read with 0.
/// Version 9 (S304, GZ12 a, RG1 a): `bridgePointBridges`, per bridge point the bridge (0 = main bridge, 1 = 4' bridge;
/// always written). Version 8 is read with 0.
inline constexpr int kBodyVersion = 9;

/// The version of the modal fit for measured bodies (`asset/loop/instrument_bodies/make_guitar.py` carries the same
/// number). Increment it when the same measurement and the same description would yield a different body.
/// 2 (KQ26 a, S199): above the fitted modes a statistical part, its quantities determined from the measurement.
/// 3 (KQ28 a, S201): the shape per mode along the bridge fitted jointly to bridge and sound curves.
/// 4 (KQ35-1 a, KQ35-2 a, S206): the mode density 2.2–5 kHz and above filled up after Elie 2011, the direction at the
/// bridge per mode after Elie 2012 and per mode a second one only parallel to the top plate.
/// One number for all fit scripts: `make_violin.py` (S315), `make_cello.py` and `make_viola.py` (S317) take it over from
/// `make_guitar.py`.
inline constexpr int kFitVersion = 4;

/// Where a body comes from (KQ25 a).
enum class Origin
{
    BuildPlan,  ///< computed: `buildPlan`, `buildPlanFingerprint`, `calculation.version` apply
    Measurement,  ///< modal fit to a measurement: `measurement`, `measurementFingerprint`, `fitVersion` apply
};

/// The version of the calculation (mesh, plate, solver, evaluation, statistical part). Increment it
/// when the same build plan would yield a different body — then the guard reports every
/// bundled body as stale until the tool recomputes it.
/// 2 (S149, DM1 a): damping per material by the strain energy.
inline constexpr int kAlgorithmVersion = 2;

/// How a body was computed.
struct Calculation
{
    int version = 0;               ///< kAlgorithmVersion at the time of computing
    std::string meshProvider;         ///< name of the implementation
    std::string solver;            ///< name of the implementation
    int order = 0;               ///< k of the elements
    double meshForHz = 0.0;       ///< the element size per MAESSTRO eq. 1 for this frequency
    double fromHz = 0.0;            ///< the window of the computed modes
    double toHz = 0.0;
    int freeQuantities = 0;         ///< for information
    double seconds = 0.0;         ///< for information

    [[nodiscard]] bool operator==(const Calculation&) const = default;
};

struct Body
{
    std::string title;
    std::string description;
    std::string buildPlan;           ///< the name of the build plan file, without folder
    std::string buildPlanFingerprint;    ///< SHA-256 of the build plan (as `loop/Body` forms it)
    Origin origin = Origin::BuildPlan;
    std::string measurement;           ///< origin measurement: the name of the description `.lvinstbodyfit`, without folder
    std::string measurementFingerprint;    ///< SHA-256 of the description (`loop/Body`: `measurementFingerprint`)
    int fitVersion = 0;            ///< kFitVersion at the time of the fit; 0 for origin build plan
    Calculation calculation;
    std::vector<int> bridgeKeys;   ///< the bridge points in the order of the values per mode (MIDI)
    std::vector<int> bridgeIndices;  ///< per bridge point the bridge (build plan version 12); empty = all on the main
                                     ///< bridge
    std::vector<std::string> listeningPoints;  ///< the listening points in the order of the weights per mode
    Air air;
    Damping damping;
    std::vector<std::string> materialNames;    ///< order of the shares per mode (DM1 a)
    std::vector<double> materialLoss;   ///< per material its loss factor, 0 = the law
    std::vector<ModeInBody> modes;   ///< ascending
    StatisticalPart statistics;        ///< density = 0: none

    /// The bridge of the bridge point `p` (0 = main bridge).
    [[nodiscard]] int bridgeOf(std::size_t p) const { return p < bridgeIndices.size() ? bridgeIndices[p] : 0; }
    /// This many bridge points lie on the main bridge (they come first, S304).
    [[nodiscard]] std::size_t mainPoints() const
    {
        std::size_t p = 0;
        while (p < bridgeKeys.size() && bridgeOf(p) == 0) ++p;
        return p;
    }

    [[nodiscard]] bool operator==(const Body&) const = default;
};

}  // namespace lumi::body
