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

/// Derselbe Gitterknoten in AVS-Rohform (r_dmove.cpp:336-362): Quellposition als
/// 16.16-Fixpunkt in PIXELN, Alpha als (alpha*255)<<16. UNGECLAMPT — der
/// Aufrufer kennt w_adj/h_adj (haengen an subpixel) und wrap. Zeilenordnung wie
/// AVS: Index 0 = OBERSTE Zeile (das float-Feld oben ist GL-Ordnung, y+ = oben).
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
    static constexpr int kMaxResX = 256;  ///< AVS-Grenze (r_dmove.cpp:235-238)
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
    /// Song-Slot (S82): laeuft beim naechsten execute() nach songWechsel()
    void setSongCode(const std::string& code);
    /// Songwechsel melden — Song-Slot im naechsten execute() VOR dem Frame-Slot
    void songChange() { m_songPending = true; }

    /// Block F (S86): Einhaenge-Punkte des Hosts fuer die Feldtabelle, wie
    /// `SuperscopeModule::setFeldHooks`. `vor` laeuft unmittelbar VOR dem
    /// Init-Slot (`fresh` = true) und in jedem execute() vor Song/Frame/Beat;
    /// `nach` unmittelbar NACH dem Beat-Slot, vor dem Punkt-Lauf. Der Host
    /// setzt sie vor execute() und raeumt sie danach wieder ab.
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
     * @brief Stuetzstellen exakt wie r_dmove legen (trunkierter 16.16-Schritt)
     *
     * r_dmove laeuft das Gitter mit `xc_pos += (w<<16)/(XRES-1)` ab — die
     * Stuetzstellen liegen dadurch leicht neben x*w/(XRES-1) und der letzte
     * Punkt erreicht den Rand knapp nicht. Das ist eine Eigenheit von Dynamic
     * Movement. Movement (r_trans) hat gar kein Gitter (es wertet je PIXEL
     * aus); dort ist unser Gitter eine Naeherung, fuer die die exakten
     * Positionen die besseren Stuetzstellen sind. Default: exakt.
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

    /// @brief Dasselbe Feld als AVS-Fixpunkt-Tabelle (AVS-Zeilenordnung, 0 = oben)
    [[nodiscard]] const std::vector<GridNodeFx>& fieldFx() const { return m_fieldFx; }

    /**
     * @brief r_trans-Tabelle bauen: das Punkt-Skript laeuft je PIXEL
     *
     * Movement hat — anders als Dynamic Movement — KEIN Gitter: r_trans.cpp:453-526
     * wertet das Skript fuer jedes Pixel aus und legt EINEN int je Pixel ab:
     * `ow + oh*w | (ypartial<<22) | (xpartial<<27)` (AVS-Zeilenordnung, 0 = oben),
     * die Subpixel-Anteile also auf **5 Bit** quantisiert. Wird wie im Original
     * nur bei Groessen-/Skriptwechsel gebaut (teuer: w*h Skript-Laeufe).
     *
     * @param out  w*h Eintraege, gepackt wie oben
     * @return false, wenn kein Punkt-Slot lebt (Aufrufer: Passthrough)
     */
    bool buildTransTable(int width, int height, bool wrap, bool subpixel,
                         std::vector<int>& out);

    /// Stand eines Baus in Scheiben
    enum class TransBuild
    {
        Done,  ///< die Tabelle ist vollstaendig — `takeTransTable()`
        Running,  ///< Budget verbraucht, beim naechsten Aufruf geht es weiter
        Error   ///< kein Bau begonnen oder das Skript ist gescheitert
    };

    /**
     * @brief Dieselbe r_trans-Tabelle in Scheiben bauen (S94)
     *
     * `beginTransTable` legt den Bau an, `continueTransTable(budgetMs)` rechnet
     * ganze Zeilen, bis das Budget verbraucht ist, und setzt beim naechsten
     * Aufruf dort fort. Dieselbe Skript-Maschine, dieselbe Pixel-Reihenfolge —
     * das Ergebnis ist das von `buildTransTable`, solange zwischen den
     * Scheiben niemand diese Maschine benutzt (also kein `execute()` auf
     * diesem Modul). `budgetMs <= 0` = ohne Grenze, in einem Stueck.
     *
     * @return beginTransTable: false, wenn kein Punkt-Slot lebt
     */
    bool beginTransTable(int width, int height, bool wrap, bool subpixel);
    TransBuild continueTransTable(double budgetMs);
    [[nodiscard]] bool transTableBuilding() const { return m_trans.active; }
    /// Anteil 0…1 der schon gerechneten Zeilen
    [[nodiscard]] double transTableProgress() const
    {
        return m_trans.active && m_trans.h > 0 ? static_cast<double>(m_trans.y) / m_trans.h : 0.0;
    }
    /// Die fertige Tabelle herausnehmen; der Bau ist danach beendet.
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
    /// @brief Fixpunkt-Tabelle = Identitaet (Gitterpositionen selbst), AVS-Ordnung
    void fillIdentityFx(int width, int height);

    std::string m_initCode;
    std::string m_beatCode;
    std::string m_frameCode;
    std::string m_pointCode;
    std::string m_songCode;
    bool m_songPending = false;
    FieldHook m_fieldBefore;        ///< Block F (S86), s. setFeldHooks
    FieldHook m_fieldAfter;
    bool m_fieldFresh = false;  ///< Init lief seit dem letzten `nach` neu

    int m_xres = kDefaultResX;
    int m_yres = kDefaultResY;
    bool m_rectCoords = false;  ///< AVS default: polar (d, r)
    bool m_avsGridPositions = false;  ///< s. setAvsGridPositions()
    bool m_scriptSetsAlpha = false;

    bool m_compiled = false;
    float m_totalTime = 0.0f;

    /// visdata-Puffer + gettime()-Uhr (Nachfüttern beim Erst-Compile, S47)
    const unsigned char* m_visBytes = nullptr;
    double m_visTime = 0.0;

    std::shared_ptr<scripting::ScriptContext> m_context;
    std::unique_ptr<scripting::ScriptSlotHost> m_script;
    std::string m_lastScriptError;
    std::vector<GridNode> m_field;
    std::vector<GridNodeFx> m_fieldFx;

    /// Bau der r_trans-Tabelle in Scheiben (beginTransTable / continueTransTable)
    struct TransState
    {
        bool active = false;
        int w = 0;
        int h = 0;
        bool wrap = false;
        bool subpixel = false;
        int y = 0;  ///< naechste zu rechnende Zeile
        std::vector<int> tab;
    };
    TransState m_trans;
};

} // namespace lumi::modules
