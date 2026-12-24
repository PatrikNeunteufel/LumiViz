/**
 ****************************************************************************************
 * @file   ScriptGridModule.hpp
 * @brief  Scriptable grid field: EEL point slot runs per grid node (AVS Movement/
 *         Dynamic Movement, MilkDrop per_vertex)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Import-Fundament-Entwurf §2.1 (Roadmap 4.2). CPU-only, no GL: execute() fills
 * a displacement field (one source coordinate per grid node) that a render path
 * later applies as a mesh over the feedback/source image.
 *
 * Node contract (superset of AVS DMove and MilkDrop per_vertex):
 * - Inputs per node: x, y (-1..1), d (distance from center), r (angle, atan2),
 *   plus frame-level w, h, time, dt, b. The host never writes `t` (script-owned).
 * - Outputs: x, y (rect mode) or d, r (polar mode, AVS default) — the flag
 *   rectCoords() picks which pair is read back; alpha (0..1) only when the
 *   point source mentions it (else 1).
 * - Runtime errors disable the slot (LuaScriptEngine behavior) — the field
 *   falls back to the identity mapping.
 *
 * Slots are EEL via ScriptSlotHost; a shared ScriptContext connects the module
 * to the other script bearers of the same preset (reg/q/gmegabuf).
 * Threading: one thread at a time (render-mutex contract, §12).
 ****************************************************************************************
 */

#pragma once

#include "scripting/ScriptContext.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lumi::scripting { class ScriptSlotHost; class LuaScriptEngine; }

namespace lumi::modules {

/// One grid node result: target source coordinate (-1..1) + alpha
struct GridNode
{
    float u = 0.0f;
    float v = 0.0f;
    float alpha = 1.0f;
};

/// The same grid node in AVS raw form (r_dmove.cpp:336-362): source position as
/// 16.16 fixed point in PIXELS, alpha as (alpha*255)<<16. NOT CLAMPED — the
/// caller knows w_adj/h_adj (they depend on subpixel) and wrap. Row order as in
/// AVS: index 0 = TOPMOST row (the float field above is in GL order, y+ = up).
struct GridNodeFx
{
    int x = 0;
    int y = 0;
    int a = 0;
};

/**
 * @class ScriptGridModule
 * @brief EEL script runs per grid node and yields a displacement field
 */
class ScriptGridModule
{
public:
    static constexpr int kMinRes = 2;
    static constexpr int kMaxResX = 256;  ///< AVS limit (r_dmove.cpp:235-238)
    static constexpr int kMaxResY = 256;
    static constexpr int kDefaultResX = 32;  ///< MilkDrop default mesh
    static constexpr int kDefaultResY = 24;

    explicit ScriptGridModule(std::shared_ptr<scripting::ScriptContext> context = {});
    ~ScriptGridModule();  // out-of-line: unique_ptr<ScriptSlotHost> member

    // =========================================================================
    // Sources (EEL) — changes take effect at the next execute()
    // =========================================================================

    void setInitCode(const std::string& code);
    void setBeatCode(const std::string& code);
    void setFrameCode(const std::string& code);
    void setPointCode(const std::string& code);
    /// Song slot (S82): runs on the next execute() after songChange()
    void setSongCode(const std::string& code);
    /// Report a song change — song slot in the next execute() BEFORE the Frame slot
    void songChange() { m_songPending = true; }

    /// Block F (S86): hook points of the host for the field table, like
    /// `SuperscopeModule::setFieldHooks`. `before` runs immediately BEFORE the
    /// Init slot (`fresh` = true) and in every execute() before Song/Frame/Beat;
    /// `to` immediately AFTER the Beat slot, before the point run. The host
    /// sets them before execute() and removes them again afterwards.
    using FieldHook = std::function<void(scripting::LuaScriptEngine&, bool fresh)>;
    void setFieldHooks(FieldHook before, FieldHook to)
    {
        m_fieldBefore = std::move(before);
        m_fieldAfter = std::move(to);
    }

    // =========================================================================
    // Configuration
    // =========================================================================

    /// @brief Grid resolution (clamped to [kMinRes, kMaxRes*]); resets the field
    void setGridSize(int xres, int yres);
    [[nodiscard]] int xres() const { return m_xres; }
    [[nodiscard]] int yres() const { return m_yres; }

    /// @brief true: scripts read/write x,y — false (AVS default): d,r
    void setRectCoords(bool rect) { m_rectCoords = rect; }
    [[nodiscard]] bool rectCoords() const { return m_rectCoords; }

    /**
     * @brief Place the sampling points exactly like r_dmove (truncated 16.16 step)
     *
     * r_dmove walks the grid with `xc_pos += (w<<16)/(XRES-1)` — so the
     * sampling points lie slightly beside x*w/(XRES-1) and the last
     * point falls just short of the edge. That is a quirk of Dynamic
     * Movement. Movement (r_trans) has no grid at all (it evaluates per
     * PIXEL); there our grid is an approximation, for which the exact
     * positions are the better sampling points. Default: exact.
     */
    void setAvsGridPositions(bool avs) { m_avsGridPositions = avs; }

    // =========================================================================
    // Execution
    // =========================================================================

    /**
     * @brief Run Beat (on beat), Frame, then the Point slot per grid node
     * @param width/height Viewport size (script inputs w/h)
     * @param isBeat       Beat flag for this frame
     * @param deltaTime    Seconds since last frame
     */
    void execute(float width, float height, bool isBeat, float deltaTime);

    /// @brief Field in row-major order (yres rows x xres columns), GL row order
    [[nodiscard]] const std::vector<GridNode>& field() const { return m_field; }

    /// @brief The same field as an AVS fixed-point table (AVS row order, 0 = top)
    [[nodiscard]] const std::vector<GridNodeFx>& fieldFx() const { return m_fieldFx; }

    /**
     * @brief Build the r_trans table: the point script runs per PIXEL
     *
     * Movement — unlike Dynamic Movement — has NO grid: r_trans.cpp:453-526
     * evaluates the script for every pixel and stores ONE int per pixel:
     * `ow + oh*w | (ypartial<<22) | (xpartial<<27)` (AVS row order, 0 = top),
     * so the subpixel parts are quantized to **5 bits**. As in the original it is
     * built only when the size or the script changes (expensive: w*h script runs).
     *
     * @param out  w*h entries, packed as above
     * @return false if no point slot is alive (caller: passthrough)
     */
    bool buildTransTable(int width, int height, bool wrap, bool subpixel,
                         std::vector<int>& out);

    /// Status of a build in slices
    enum class TransBuild
    {
        Done,  ///< the table is complete — `takeTransTable()`
        Running,  ///< budget used up, it continues on the next call
        Error   ///< no build started, or the script has failed
    };

    /**
     * @brief Build the same r_trans table in slices (S94)
     *
     * `beginTransTable` sets up the build, `continueTransTable(budgetMs)` computes
     * whole rows until the budget is used up and continues there on the next
     * call. Same script engine, same pixel order —
     * the result is that of `buildTransTable`, as long as nobody uses this
     * engine between the slices (that is, no `execute()` on
     * this module). `budgetMs <= 0` = without limit, in one piece.
     *
     * @return beginTransTable: false if no point slot is alive
     */
    bool beginTransTable(int width, int height, bool wrap, bool subpixel);
    TransBuild continueTransTable(double budgetMs);
    [[nodiscard]] bool transTableBuilding() const { return m_trans.active; }
    /// Share 0…1 of the rows already computed
    [[nodiscard]] double transTableProgress() const
    {
        return m_trans.active && m_trans.h > 0 ? static_cast<double>(m_trans.y) / m_trans.h : 0.0;
    }
    /// Take out the finished table; the build is over after that.
    [[nodiscard]] std::vector<int> takeTransTable();

    [[nodiscard]] const GridNode& node(int gx, int gy) const
    {
        return m_field[static_cast<std::size_t>(gy) * static_cast<std::size_t>(m_xres) +
                       static_cast<std::size_t>(gx)];
    }

    [[nodiscard]] const std::string& lastScriptError() const { return m_lastScriptError; }

    /// @brief Env access for tests/diagnosis
    [[nodiscard]] double getVariable(const std::string& name) const;
    void setVariable(const std::string& name, double value);

    /// Feed AVS-layout visualisation data (576*4 bytes) + gettime clock so the
    /// grid's EEL can call getspec/getosc.
    void setVisData(const unsigned char* data576x4, double scriptTime);

    /// @brief Reset scripts/time/field (fresh sandbox at next execute())
    void resetState();

private:
    void initializeScripts();
    void fillIdentity();
    /// @brief Fixed-point table = identity (the grid positions themselves), AVS order
    void fillIdentityFx(int width, int height);

    std::string m_initCode;
    std::string m_beatCode;
    std::string m_frameCode;
    std::string m_pointCode;
    std::string m_songCode;
    bool m_songPending = false;
    FieldHook m_fieldBefore;        ///< Block F (S86), see setFieldHooks
    FieldHook m_fieldAfter;
    bool m_fieldFresh = false;  ///< Init has run again since the last `to`

    int m_xres = kDefaultResX;
    int m_yres = kDefaultResY;
    bool m_rectCoords = false;  ///< AVS default: polar (d, r)
    bool m_avsGridPositions = false;  ///< s. setAvsGridPositions()
    bool m_scriptSetsAlpha = false;

    bool m_compiled = false;
    float m_totalTime = 0.0f;

    /// visdata buffer + gettime() clock (fed in afterwards at the first compile, S47)
    const unsigned char* m_visBytes = nullptr;
    double m_visTime = 0.0;

    std::shared_ptr<scripting::ScriptContext> m_context;
    std::unique_ptr<scripting::ScriptSlotHost> m_script;
    std::string m_lastScriptError;
    std::vector<GridNode> m_field;
    std::vector<GridNodeFx> m_fieldFx;

    /// Build of the r_trans table in slices (beginTransTable / continueTransTable)
    struct TransState
    {
        bool active = false;
        int w = 0;
        int h = 0;
        bool wrap = false;
        bool subpixel = false;
        int y = 0;  ///< next row to compute
        std::vector<int> tab;
    };
    TransState m_trans;
};

} // namespace lumi::modules
