/**
 ****************************************************************************************
 * @file   EelScriptEditing.hpp
 * @brief  Shared EEL script-editing toolkit: highlighter, symbol categories,
 *         reference/editor dialogs (extracted from MultiEffectPanel, Session 40)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.1.0
 *
 * @details
 * The SSOT variable categories (Skript_Variablen_Konzept §3) with the MilkDrop
 * set from the M2 contract, the category-aware EEL syntax highlighter (§4,
 * error marking §6), the HTML reference-table helpers + built-ins page, and the
 * two dialogs (read-only reference popup, large expand editor). Used by the
 * MultiEffectPanel and, from M6 on, the MilkdropPanel — header-only so panels
 * just include it (EelHighlighter has no Q_OBJECT: no moc needed).
 *
 * 1.1.0 (S69, Offene_Punkte §7): the large editor gets optional hooks —
 * Apply (apply + recompile without closing, error text IN the dialog, with
 * follow-up polling for asynchronous GL compiles) and Beautify (ScriptFormatter,
 * options from the QSettings, block "editor/...").
 ****************************************************************************************
 */

#pragma once

#include "scripting/ScriptFormatter.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"  // sanitize (template file name)
#include "visualizers/multieffect/ShaderTemplates.hpp"

#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QString>
#include <QSyntaxHighlighter>
#include <QTextBrowser>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

#include <array>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::scriptedit {

/// SSOT variable categories (Skript_Variablen_Konzept §3). Drives highlighting
/// (§4) and error marking (§6). Only ReadOnly + Constant are "write = error".
enum class SymCat
{
    None,          ///< custom-local (unknown identifier) — default colour
    ReadOnly,      ///< host sets, script must not write (w, h, dt)
    Input,         ///< host sets per frame/point, script reads (audio, i, v, beat)
    Output,        ///< script sets, host reads (x, y, red/green/blue, skip)
    InOut,         ///< both (accumulators, driven params)
    Constant,      ///< fixed (pi, pi2)
    CustomGlobal   ///< preset-global user vars (reg00-99, q1-64, gmegabuf)
};

/// Global (module-independent) classification. The per-module reference gives
/// the precise contract; this is the broad map for colouring + error marking.
/// The ReadOnly/Constant sets are kept small on purpose (no false-positive errors).
[[nodiscard]] inline SymCat symbolCategory(const QString& n)
{
    static const QSet<QString> kReadOnly = {"w", "h", "dt"};
    // Only what the Lua preamble really predefines (LuaScriptEngine: pi, pi2).
    // `phi`/`e` were wrongly listed here: they exist solely as
    // EEL constants `$PHI`/`$E`, which the transpiler replaces with their number
    // at translation time — as bare identifiers both are quite
    // ordinary variables. In the corpus `e` is exactly that in 128 presets (S54).
    static const QSet<QString> kConstant = {"pi", "pi2"};
    // MilkDrop names (M2 script contract): read-only frame infos + point inputs
    // `b` is NOT here although it is the beat in the AVS Superscope: in
    // MilkDrop wave/shape code it is blue (i/o, next to r/g) and must look
    // like its siblings there (finding S80). The table knows only ONE
    // category per name — context-dependent coloring is material for block F.
    static const QSet<QString> kInput = {
        "i",    "v",        "bass",     "mid",      "treb",
        "treble", "vol",    "beat",     "time",
        "bass_att", "mid_att", "treb_att", "fps",   "frame",    "progress",
        "meshx", "meshy",   "pixelsx",  "pixelsy",  "aspectx",  "aspecty",
        "sample", "value1", "value2",   "instance", "num_inst"};
    static const QSet<QString> kOutput = {"x",  "y",     "skip",  "x1",   "y1",
                                          "x2", "y2",    "x3",    "y3",   "sizex",
                                          "sizey"};
    static const QSet<QString> kInOut = {
        "n",     "t",       "red",    "green", "blue",  "cx",    "cy",   "zoom",
        "rot",   "jx",      "jy",     "power", "scale", "warp",  "warpscale",
        "speed", "ox",      "oy",     "morph", "feed",  "kill",  "a",    "c",
        "d",     "r",       "amin",   "amax",  "bmin",  "bmax",  "alpha","dist",
        "yaw",   "pitch",   "fold",   "zoomspeed", "rotspeed", "rotation",
        "enabled", "clear", "alphain", "alphaout",
        // MilkDrop per_frame/per_pixel (M2): warp parameters + post/decoration controls
        "zoomexp", "dx", "dy", "sx", "sy", "decay", "gamma", "monitor",
        "wave_a", "wave_r", "wave_g", "wave_b", "wave_x", "wave_y",
        "wave_mystery", "wave_mode", "wave_usedots", "wave_thick",
        "wave_additive", "wave_brighten", "darken_center", "wrap", "invert",
        "brighten", "darken", "solarize", "echo_zoom", "echo_alpha",
        "echo_orient", "ob_size", "ob_r", "ob_g", "ob_b", "ob_a",
        "ib_size", "ib_r", "ib_g", "ib_b", "ib_a",
        "mv_x", "mv_y", "mv_dx", "mv_dy", "mv_l", "mv_r", "mv_g", "mv_b", "mv_a",
        "blur1_min", "blur2_min", "blur3_min", "blur1_max", "blur2_max",
        "blur3_max", "blur1_edge_darken",
        // LumiViz styling in the Milkdrop per_frame (S80; radians)
        "drift_lin", "drift_dir", "drift_rad", "drift_ang", "drift_cx", "drift_cy", "weich",
        // MilkDrop wave/shape code (M2): g stands for green there (i/o);
        // t1-t8 are wave-/shape-LOCAL snapshot accumulators (not preset-global)
        "g", "b", "samples", "rad", "ang", "r2", "g2", "b2", "a2",
        "border_r", "border_g", "border_b", "border_a",
        "sides", "textured", "tex_ang", "tex_zoom", "additive", "thick",
        "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8"};
    if (kReadOnly.contains(n)) return SymCat::ReadOnly;
    if (kConstant.contains(n)) return SymCat::Constant;
    if (kInput.contains(n)) return SymCat::Input;
    if (kOutput.contains(n)) return SymCat::Output;
    if (kInOut.contains(n)) return SymCat::InOut;
    static const QRegularExpression kGlobal("^(reg\\d\\d|q\\d+|gmegabuf)$");
    if (kGlobal.match(n).hasMatch()) return SymCat::CustomGlobal;
    return SymCat::None;
}

/**
 * @class EelHighlighter
 * @brief EEL/expression highlighter (no Q_OBJECT: only overrides a virtual).
 *
 * Colours functions/numbers/comments + variables by category, and
 * red-underlines writes to read-only / constant identifiers and to conflicting
 * (double-declared) globals.
 */
class EelHighlighter : public QSyntaxHighlighter
{
public:
    /// `module` (block F, F5, S84): categories of the variables of THIS module from
    /// its reference (`scriptVariables`) — they take precedence over the global
    /// table. This way all scriptable fields of a node appear colored, and
    /// a name like `b` is the beat in the parameter script, blue in the wave code.
    explicit EelHighlighter(QTextDocument* doc, QSet<QString> conflicts = {},
                            QHash<QString, SymCat> module = {})
        : QSyntaxHighlighter(doc), m_conflicts(std::move(conflicts)), m_module(std::move(module))
    {
        m_func.setForeground(QColor(0x4F, 0xC1, 0xFF));
        m_num.setForeground(QColor(0xB5, 0xCE, 0xA8));
        m_comment.setForeground(QColor(0x6A, 0x99, 0x55));
        m_comment.setFontItalic(true);
        m_cat[static_cast<int>(SymCat::ReadOnly)].setForeground(QColor(0x9C, 0xDC, 0xFE));
        m_cat[static_cast<int>(SymCat::Input)].setForeground(QColor(0x4E, 0xC9, 0xB0));
        m_cat[static_cast<int>(SymCat::Output)].setForeground(QColor(0xDC, 0xDC, 0xAA));
        m_cat[static_cast<int>(SymCat::InOut)].setForeground(QColor(0xC5, 0x86, 0xC0));
        m_cat[static_cast<int>(SymCat::Constant)].setForeground(QColor(0x4F, 0xC1, 0xFF));
        m_cat[static_cast<int>(SymCat::Constant)].setFontItalic(true);
        m_cat[static_cast<int>(SymCat::CustomGlobal)].setForeground(QColor(0xD7, 0xBA, 0x7D));
        m_error.setForeground(QColor(0xF4, 0x47, 0x47));
        m_error.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        m_error.setUnderlineColor(QColor(0xF4, 0x47, 0x47));

        static const QStringList kFns = {
            "sin", "cos", "tan", "asin", "acos", "atan", "atan2", "sqrt", "sqr",
            "invsqrt", "pow", "exp", "log", "abs", "sign", "min", "max", "floor",
            "ceil", "mod", "rand", "sigmoid", "if", "above", "below", "equal",
            "bnot", "band", "bor", "assign", "loop", "while", "megabuf", "gmegabuf",
            "getspec", "getspecdb", "getosc", "gettime"};
        for (const QString& f : kFns) m_funcNames.insert(f);
        m_funcRe = QRegularExpression("\\b(" + kFns.join('|') + ")\\b");
        m_numRe = QRegularExpression("\\b\\d+(\\.\\d+)?\\b");
        m_identRe = QRegularExpression("\\b[A-Za-z_]\\w*\\b");
        m_assignRe = QRegularExpression("\\b([A-Za-z_]\\w*)\\s*=(?![=<>])");
        m_commentRe = QRegularExpression("//[^\\n]*");
    }

protected:
    void highlightBlock(const QString& text) override
    {
        // 1. Variables by category (functions handled below, skip them here).
        auto ids = m_identRe.globalMatch(text);
        while (ids.hasNext())
        {
            const QRegularExpressionMatch m = ids.next();
            const QString name = m.captured();
            if (m_funcNames.contains(name)) continue;
            const SymCat cat = category(name);
            if (cat != SymCat::None)
                setFormat(static_cast<int>(m.capturedStart()),
                          static_cast<int>(m.capturedLength()),
                          m_cat[static_cast<int>(cat)]);
        }
        // 2. Numbers + functions.
        auto apply = [&](const QRegularExpression& re, const QTextCharFormat& fmt) {
            auto it = re.globalMatch(text);
            while (it.hasNext())
            {
                const QRegularExpressionMatch m = it.next();
                setFormat(static_cast<int>(m.capturedStart()),
                          static_cast<int>(m.capturedLength()), fmt);
            }
        };
        apply(m_numRe, m_num);
        apply(m_funcRe, m_func);
        // 3. Error: writing to a read-only / constant identifier, or re-declaring
        //    a global already initialised in another node (conflict set).
        auto as = m_assignRe.globalMatch(text);
        while (as.hasNext())
        {
            const QRegularExpressionMatch m = as.next();
            const QString name = m.captured(1);
            const SymCat cat = category(name);
            // Overwriting a constant is NOT an error: `$PI` was only added to
            // AVS later, older presets set `pi` themselves — in the corpus
            // 629 of them, more than the 469 with `$PI` (finding Patrik, S54). The
            // sandbox allows it (test_ParamScript), and it has to: the
            // authors meant `3.14159`, not the full circle constant, and
            // twenty presets do not mean the circle constant by `pi` at all (`pi=2`).
            if (cat == SymCat::ReadOnly || m_conflicts.contains(name))
                setFormat(static_cast<int>(m.capturedStart(1)),
                          static_cast<int>(m.capturedLength(1)), m_error);
        }
        // 4. Comments last — they win over any token inside them.
        apply(m_commentRe, m_comment);
    }

private:
    /// Module category before the global one (F5).
    [[nodiscard]] SymCat category(const QString& name) const
    {
        const auto it = m_module.constFind(name);
        return it != m_module.constEnd() ? *it : symbolCategory(name);
    }

    QTextCharFormat m_func, m_num, m_comment, m_error;
    std::array<QTextCharFormat, 7> m_cat;  // indexed by SymCat
    QSet<QString> m_funcNames;
    QSet<QString> m_conflicts;  // globals double-declared elsewhere (init slot)
    QHash<QString, SymCat> m_module;  // Categories of this module (F5)
    QRegularExpression m_funcRe, m_numRe, m_identRe, m_assignRe, m_commentRe;
};

// =============================================================================
// Reference HTML helpers
// =============================================================================

[[nodiscard]] inline QString refRow(const char* name, const char* type, const char* range,
                                    const char* desc)
{
    return QStringLiteral("<tr><td><b>%1</b></td><td><i>%2</i></td><td>%3</td><td>%4</td></tr>")
        .arg(QString::fromUtf8(name), QString::fromUtf8(type), QString::fromUtf8(range),
             QString::fromUtf8(desc));
}

/// One function-reference row: signature (with params) · return · description.
[[nodiscard]] inline QString fnRow(const char* sig, const char* ret, const char* desc)
{
    return QStringLiteral("<tr><td><code>%1</code></td><td><i>%2</i></td><td>%3</td></tr>")
        .arg(QString::fromUtf8(sig), QString::fromUtf8(ret), QString::fromUtf8(desc));
}

[[nodiscard]] inline QString fnTable(const QString& rows)
{
    return QStringLiteral(
               "<table cellspacing='0' cellpadding='4' style='border-collapse:collapse'>"
               "<tr><th align='left'>Function</th><th align='left'>Returns</th>"
               "<th align='left'>Description</th></tr>%1</table>")
        .arg(rows);
}

[[nodiscard]] inline QString varTable(const QString& rows)
{
    return QStringLiteral(
               "<table cellspacing='0' cellpadding='4' "
               "style='border-collapse:collapse'>"
               "<tr><th align='left'>Name</th><th align='left'>Type</th>"
               "<th align='left'>Range</th><th align='left'>Meaning</th></tr>%1</table>")
        .arg(rows);
}

/// The EEL built-ins shared by every scripted module (functions + constants).
[[nodiscard]] inline QString builtinsHtml()
{
    const QString math = fnTable(
        fnRow("sin(x) · cos(x) · tan(x)", "number", "trigonometry, x in radians") +
        fnRow("asin(x) · acos(x) · atan(x)", "radians", "inverse trigonometry") +
        fnRow("atan2(y, x)", "radians [-π,π]", "angle of the vector (x,y), quadrant-correct") +
        fnRow("sqrt(x)", "number", "square root (√x)") +
        fnRow("sqr(x)", "number", "square (x·x)") +
        fnRow("invsqrt(x)", "number", "fast inverse square root (1/√x)") +
        fnRow("pow(base, exp)", "number", "base raised to exp (base^exp)") +
        fnRow("exp(x)", "number", "e^x") +
        fnRow("log(x [, base])", "number", "natural log; log(x,10) for base-10") +
        fnRow("abs(x)", "number", "absolute value |x|") +
        fnRow("sign(x)", "-1 / 0 / 1", "sign of x") +
        fnRow("min(a, b) · max(a, b)", "number", "smaller / larger of a and b") +
        fnRow("mod(a, b)", "number", "floating-point remainder of a/b (fmod)") +
        fnRow("rand(n)", "integer 0..n-1", "pseudo-random integer (deterministic, seedable)") +
        fnRow("sigmoid(x, k)", "≈ 0..1", "smooth ramp; k = steepness"));

    const QString logic = fnTable(
        fnRow("if(cond, a, b)", "a or b", "returns a if cond≠0 else b (both args evaluated)") +
        fnRow("above(a, b)", "0 / 1", "1 if a > b") +
        fnRow("below(a, b)", "0 / 1", "1 if a < b") +
        fnRow("equal(a, b)", "0 / 1", "1 if |a-b| < 1e-5 (epsilon)") +
        fnRow("band(a, b)", "0 / 1", "logical AND (a≠0 and b≠0)") +
        fnRow("bor(a, b)", "0 / 1", "logical OR") +
        fnRow("bnot(a)", "0 / 1", "logical NOT (1 if a=0)"));

    const QString mem = fnTable(
        fnRow("megabuf(i)", "number", "read module-local buffer slot i (write: megabuf(i)=v)") +
        fnRow("gmegabuf(i)", "number", "read preset-global buffer slot i (write: gmegabuf(i)=v)"));

    const QString ctrl = fnTable(
        fnRow("loop(n, expr)", "—", "evaluate expr n times") +
        fnRow("while(cond)", "—", "loop while cond≠0 (with a body block)"));

    const QString audio = fnTable(
        fnRow("getspec(band, width, ch)", "≈ 0..1",
              "spectrum energy. band 0..1 (low→high), width 0..1 (averaging window), "
              "ch 0=both 1=left 2=right") +
        fnRow("getspecdb(band, width, ch)", "0..1",
              "getspec on the WebAudio dB scale (20·log10 mapped from -100..-30 dB "
              "— same scale as the Shadertoy audio texture). Quiet spectrum tails "
              "that read ≈0 linearly become usable (~0.5-0.8). LumiViz extra — "
              "not an AVS/MilkDrop builtin") +
        fnRow("getosc(band, width, ch)", "≈ -1..1",
              "waveform (oscilloscope) sample; same band/width/ch as getspec") +
        fnRow("gettime(sc)", "seconds", "seconds since start minus sc (use gettime(0))"));

    return QStringLiteral(
               "<h3>Math</h3>%1"
               "<h3>Logic (EEL, → 0/1)</h3>%2"
               "<h3>Memory</h3>%3"
               "<h3>Control</h3>%4"
               "<h3>Audio (all modules)</h3>"
               "<p><b>Variables:</b> <code>bass</code> <code>mid</code> <code>treb</code> "
               "(≈0..1 band energy) · <code>vol</code> (level) · <code>beat</code> (0/1) · "
               "<code>time</code> (seconds)</p>%5"
               "<h3>Constants</h3>"
               "<p><code>pi</code> ≈ 3.14159 · <code>pi2</code> ≈ 6.28319 (2·pi)</p>"
               "<p>EEL form (replaced by its number at translation time, as in "
               "AVS): <code>$PI</code> 3.141592653589793 · <code>$E</code> "
               "2.71828183 · <code>$PHI</code> 1.61803399 (golden ratio)</p>"
               "<p style='color:#888'>Older presets predate <code>$PI</code> and "
               "define <code>pi</code> themselves — that is allowed and wins over "
               "the preset value above.</p>"
               "<p style='color:#888'>All values are floating-point. Assignment: "
               "<code>x = expr;</code> — statements separated by <code>;</code>. "
               "Comments: <code>// …</code></p>"
               "<p style='color:#888'>Chained assignment: <code>r = r2 = red;</code> "
               "sets both (right to left). Fine in MilkDrop code; in AVS-style "
               "scripts it runs too, but is flagged — original AVS rejects it.</p>")
        .arg(math).arg(logic).arg(mem).arg(ctrl).arg(audio);
}

/// Colour legend matching the EelHighlighter category palette.
[[nodiscard]] inline QString highlightLegendHtml()
{
    return QStringLiteral(
        "<h3>Highlight colours</h3><p>"
        "<span style='color:#9CDCFE'>read-only</span> &nbsp; "
        "<span style='color:#4EC9B0'>input</span> &nbsp; "
        "<span style='color:#DCDCAA'>output</span> &nbsp; "
        "<span style='color:#C586C0'>in/out</span> &nbsp; "
        "<span style='color:#4FC1FF'><i>constant</i></span> &nbsp; "
        "<span style='color:#D7BA7D'>custom-global</span> &nbsp; "
        "custom-local &nbsp; "
        "<span style='color:#F44747'>error</span> (writing a read-only/constant)</p>");
}

// =============================================================================
// Dialogs
// =============================================================================

/// Read-only reference popup (resizable window).
/// When and how often a script slot runs (request Patrik S85) — the header of the
/// ⓘ page opened from THIS slot. `field` is the JSON name of the
/// slot, `label` its label (Milkdrop wave/shape share one field).
[[nodiscard]] inline QString slotScopeHtml(const QString& typeKey, const QString& field, const QString& label)
{
    // Unit of the point slot per module (texts like the field tooltips)
    static const QHash<QString, QString> kDot = {
        {QStringLiteral("superScope"), QStringLiteral("once per <b>point</b> (<code>n</code> points; <code>i</code> runs 0..1)")},
        {QStringLiteral("superScope3d"), QStringLiteral("once per <b>point</b> (<code>n</code> points; <code>i</code> runs 0..1)")},
        {QStringLiteral("texerII"), QStringLiteral("once per <b>sprite</b> (<code>n</code> sprites; <code>i</code> runs 0..1)")},
        {QStringLiteral("triangle"), QStringLiteral("once per <b>triangle</b> (<code>n</code> triangles)")},
        {QStringLiteral("dynamicMovement"), QStringLiteral("once per <b>grid node</b>, every frame")},
        {QStringLiteral("terrain3d"), QStringLiteral("once per <b>grid point</b>")},
        {QStringLiteral("glowOrbs"), QStringLiteral("once per <b>orb</b> (<code>i</code> = orb index)")},
        {QStringLiteral("xyScope"), QStringLiteral("once per <b>sample</b> of the block (<code>i</code> runs 0..1)")},
        {QStringLiteral("shape"),QStringLiteral("once per <b>point</b> of the line (<code>points</code> per contour; <code>i</code> runs 0..1)")},
    };

    QString whenText;
    QString rest;
    const bool milk = typeKey == QLatin1String("milkdrop");
    if (field == QLatin1String("initCode") || field == QLatin1String("perFrameInit") ||
        (milk && label.endsWith(QLatin1String("Init"))))
    {
        whenText = QStringLiteral("<b>once</b> — when the node starts: on load, after any "
                              "change to one of its scripts, and on reset");
        rest = QStringLiteral("Sets start values. Variables keep their values afterwards; "
                              "the other slots continue from them.");
    }
    else if (field == QLatin1String("songCode"))
    {
        whenText = QStringLiteral("<b>once per song change</b>, before the Frame slot of that frame");
    }
    else if (field == QLatin1String("lineCode") && typeKey == QLatin1String("lyricsTrail"))
    {
        // S91: at the Lyrics Trail, `line` means the line that has just gone
        whenText = QStringLiteral("<b>once per line that has just ended</b> (when the Lyrics node "
                              "it follows moves on), before the Frame slot of that frame");
        rest = QStringLiteral("Reads <code>line</code> (number of the line that has just ended "
                              "— the one this node draws) and <code>linecount</code>. The place "
                              "to send every line off differently, e.g. "
                              "<code>xshift = rand(21) - 10;</code>");
    }
    else if (field == QLatin1String("lineCode"))  // S89: Lyrics
    {
        whenText = QStringLiteral("<b>once per line change</b> of the lyrics, before the Frame "
                              "slot of that frame");
        rest = QStringLiteral("Reads <code>line</code> (running line, 0 = before the first) "
                              "and <code>linecount</code>. The place for whatever should "
                              "change with the line.");
    }
    else if (field == QLatin1String("wordCode"))  // S90: Lyrics
    {
        whenText = QStringLiteral("<b>once per word change</b> of the lyrics, after Line and "
                              "before the Frame slot of that frame");
        rest = QStringLiteral("Needs lyrics with word times. Reads <code>word</code> (word "
                              "being sung in the running line, 1 = first) and "
                              "<code>wordcount</code>.");
    }
    else if (field == QLatin1String("beatCode"))
    {
        whenText = QStringLiteral("<b>once per beat</b> — in each frame with a beat, after the "
                              "Frame slot");
    }
    else if (field == QLatin1String("frameCode") || field == QLatin1String("perFrame") ||
             (milk && (label.endsWith(QLatin1String("Frame")) ||
                       // S93: the frame field of the shape is called "… · Frame (per instance)"
                       label.endsWith(QLatin1String("Frame (per instance)")))))
    {
        whenText = milk && label.startsWith(QLatin1String("Shape"))
                   ? QStringLiteral("<b>once per frame and shape instance</b> "
                                    "(<code>instance</code> counts up)")
                   : QStringLiteral("<b>once per frame</b>, before the node draws");
    }
    else if (field == QLatin1String("perPixel"))
    {
        whenText = QStringLiteral("<b>once per mesh vertex</b>, every frame (not per screen pixel)");
    }
    else if (milk && label.endsWith(QLatin1String("Point")))
    {
        whenText = QStringLiteral("<b>once per sample point</b> of the wave, every frame "
                              "(<code>sample</code> runs 0..1)");
    }
    else if (field == QLatin1String("pointCode"))
    {
        whenText = kDot.value(typeKey, QStringLiteral("once per <b>point</b>")) +
               QStringLiteral(", after Init/Frame/Beat of the same frame");
        rest = QStringLiteral("The most frequent slot — keep it short.");
    }
    else if (field == QLatin1String("levelCode"))
    {
        whenText = QStringLiteral("once per <b>table entry</b> (256 levels per channel) — when "
                              "the table is built, or every frame with <i>Recompute</i>");
    }
    else if (field == QLatin1String("pixelCode"))
    {
        whenText = QStringLiteral("once per <b>distance value</b> <code>d</code> of the lookup "
                              "table, every frame");
    }
    else if (field == QLatin1String("code") && milk)
    {
        whenText = QStringLiteral("<b>once per frame</b> for this sprite, before it is drawn");
    }
    else if (field == QLatin1String("code") && typeKey == QLatin1String("movement"))
    {
        whenText = QStringLiteral("once per <b>grid point</b>, only when the table is built "
                              "(a static table — it does not change per frame)");
    }
    if (whenText.isEmpty()) return {};
    return QStringLiteral("<h3>This slot: %1</h3><p>Runs %2.%3</p>"
                          "<p><small>Order within a frame: Init (once) → Song → Frame → "
                          "Beat → per-point slot.</small></p><hr>")
        .arg(label.toHtmlEscaped(), whenText,
             rest.isEmpty() ? QString() : QStringLiteral(" ") + rest);
}

inline void showScriptReference(QWidget* parent, const QString& html)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Script reference"));
    dlg.resize(560, 540);
    auto* lay = new QVBoxLayout(&dlg);
    auto* browser = new QTextBrowser(&dlg);
    browser->setHtml(html);
    lay->addWidget(browser, 1);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);
    dlg.exec();
}

/// Format options of the Beautify cores from the QSettings (shared block
/// "Editor" in the settings dialog, S69). Defaults = FormatOptions defaults.
[[nodiscard]] inline lumi::scripting::FormatOptions formatOptionsFromSettings()
{
    QSettings s;
    lumi::scripting::FormatOptions o;
    o.indentWidth =
        s.value(QStringLiteral("editor/indentWidth"), o.indentWidth).toInt();
    o.spaceAroundOperators =
        s.value(QStringLiteral("editor/spaceAroundOperators"), o.spaceAroundOperators)
            .toBool();
    o.maxBlankLines =
        s.value(QStringLiteral("editor/maxBlankLines"), o.maxBlankLines).toInt();
    return o;
}

/**
 * @brief Optional hooks of the large editor (S69, Offene_Punkte §7).
 *
 * Without hooks the dialog behaves as before (only OK/Cancel). All
 * callbacks are called from the GUI thread while the modal dialog
 * is open — callers may capture `this`/widgets.
 */
struct ScriptEditorHooks
{
    /// Apply button: apply the text + recompile, the dialog stays open
    /// (live tuning against the viewport). Return value = error text known
    /// IMMEDIATELY ("" = error-free/unknown) — e.g. a synchronous
    /// transpiler probe. No hook = no Apply button.
    std::function<QString(const QString&)> apply;
    /// Delayed error query for compiles that only run in the render thread
    /// (Shadertoy GL): polled several times after an error-free Apply,
    /// updating the error line in the dialog.
    std::function<QString()> pollError;
    /// Beautify button: text -> beautified text (ScriptFormatter).
    /// No hook = no Beautify button.
    std::function<QString(const QString&)> beautify;
    /// Suggested file name for the shader export, pattern
    /// `<preset>[.<slot>].<contract>.<extension>` (S69, scheme S71). Not empty =
    /// the dialog shows Import…/Export… buttons (file ↔ editor text, UTF-8).
    QString exportFileName;
    /// Finished origin header (see `originHeader`) that the export PREPENDS
    /// to the code — otherwise an exported file loses the author and license
    /// of its original (finding S71, license obligation S72). Empty = no header.
    QString originHeader;
    /// Contract of this field (`ShaderContract::key`, e.g. "pixelfilter").
    /// Controls the import file filter, the folder memory
    /// (`editor/shaderFileDir/<contract>`) and the contract check on
    /// import. Empty = no check, shared folder.
    QString contractKey;
    /// Key of the shader templates (S83, see `ShaderTemplates.hpp`), e.g.
    /// "pixelfilter" or "milkdrop/warp". Not empty = the dialog shows the row
    /// "Template:" at the top with "Empty", the templates and "Save as
    /// template…". The selection exists ONLY here, not in the panel.
    QString templateKey;
    /// Categories of the variables of the module (F5, S84) for the highlighter in the
    /// large editor — the same as in the inline field. Empty = global only.
    QHash<QString, SymCat> moduleCategories;
};

/**
 * @brief A known shader contract: which node expects which entry point
 *
 * SSOT for three things that would otherwise diverge (S71): the export name,
 * the import file filter and the contract check on import. The contracts
 * are pairwise INCOMPATIBLE — a Shadertoy shader in a pixelFilter
 * only yields a cryptic compiler error from deep inside the wrapper.
 */
struct ShaderContract
{
    QString key;       ///< name component/folder, e.g. "shadertoy"
    QString display;   ///< plain text for messages, e.g. "Shadertoy"
    QString function;  ///< entry point, e.g. "mainImage"
    QString signature;  ///< complete signature for the message
    QString extension;    ///< "glsl" or "hlsl" — what the file really is
    /// Further patterns that should appear FIRST in the file dialog because the
    /// node accepts them directly (S72: the style filter translates ISF `.fs`
    /// automatically). Without this entry the preselection only showed
    /// `*.pixelfilter.glsl` — a freshly downloaded ISF file was
    /// simply invisible in the dialog.
    QString importExtra;
};

/// All known contracts (SSOT). The order does not matter; `key` is unique.
[[nodiscard]] inline const QList<ShaderContract>& shaderContracts()
{
    static const QList<ShaderContract> kContracts = {
        {QStringLiteral("pixelfilter"), QStringLiteral("Pixel Filter"),
         QStringLiteral("farbe"), QStringLiteral("vec4 farbe(vec2 uv, vec4 src)"),
         QStringLiteral("glsl")},
        // ISF filter (S72, decision Patrik): a node of its own with BOTH
        // shader stages. `main()` is the entry point here — ISF files are
        // NOT rewritten to a contract of our own, they run as they
        // are. `*.fs` therefore belongs in the preselection of the file dialog.
        {QStringLiteral("isffilter"), QStringLiteral("ISF Filter"),
         QStringLiteral("main"), QStringLiteral("void main()"),
         QStringLiteral("fs"), QStringLiteral("*.fs")},
        {QStringLiteral("shadertoy"), QStringLiteral("Shadertoy"),
         QStringLiteral("mainImage"),
         QStringLiteral("void mainImage(out vec4 fragColor, in vec2 fragCoord)"),
         QStringLiteral("glsl")},
        {QStringLiteral("meshwarp"), QStringLiteral("Mesh Warp"),
         QStringLiteral("warp"), QStringLiteral("vec2 warp(vec2 uv)"),
         QStringLiteral("glsl")},
        {QStringLiteral("gpuparticles"), QStringLiteral("GPU Particles"),
         QStringLiteral("kraft"),
         QStringLiteral("vec2 kraft(vec2 pos, vec2 vel, float alter)"),
         QStringLiteral("glsl")},
        // Milkdrop fields are HLSL — the extension now says so too, so that
        // external editors color correctly (decision Patrik S71).
        {QStringLiteral("milkdrop"), QStringLiteral("MilkDrop"),
         QStringLiteral("shader_body"), QStringLiteral("shader_body { … }"),
         QStringLiteral("hlsl")},
    };
    return kContracts;
}

/// Contract for a key (nullptr = unknown).
[[nodiscard]] inline const ShaderContract* shaderContract(const QString& key)
{
    for (const auto& v : shaderContracts())
        if (v.key == key) return &v;
    return nullptr;
}

/// Does `function` occur in the text as a CALL/definition (word boundary + parenthesis)?
[[nodiscard]] inline bool namesFunction(const QString& text, const QString& function)
{
    const QRegularExpression re(QStringLiteral("\\b") +
                                QRegularExpression::escape(function) +
                                QStringLiteral("\\s*[({]"));
    return re.match(text).hasMatch();
}

/// Does the text carry an embedded ISF JSON header (`/*{ … }* /` at the start)?
/// With ISF the parameter declaration is INSIDE the shader, not in a
/// neighboring file — so a `.fs` is complete by itself.
[[nodiscard]] inline bool isIsfFile(const QString& text)
{
    const QString header = text.left(400).trimmed();
    return header.startsWith(QStringLiteral("/*")) &&
           header.contains(QLatin1Char('{')) &&
           (header.contains(QStringLiteral("\"ISFVSN\"")) ||
            header.contains(QStringLiteral("\"INPUTS\"")) ||
            header.contains(QStringLiteral("\"CATEGORIES\"")));
}

/**
 * @brief Does `text` match the expected contract? If not: what is in it?
 * @param text       file content that was read
 * @param ownKey contract of the field to be loaded into
 * @return empty string = matches (or nothing known detected, then do not
 *         complain); otherwise a finished warning text including a recommended action.
 */
[[nodiscard]] inline QString checkShaderContract(const QString& text,
                                                 const QString& ownKey)
{
    const ShaderContract* own = shaderContract(ownKey);
    if (own == nullptr) return {};
    // Expected entry point present => matches, no warning.
    if (namesFunction(text, own->function)) return {};
    if (isIsfFile(text))
    {
        return QObject::tr(
            "This file is an <b>ISF shader</b> (parameter declaration as "
            "JSON in the header).<br>The contract here is <code>%1</code>.<br><br>"
            "ISF files cannot be translated automatically yet — the "
            "code can still serve as a template. Load anyway?")
            .arg(own->signature);
    }
    for (const auto& foreign : shaderContracts())
    {
        if (foreign.key == ownKey) continue;
        // `main` identifies NO format — it is in almost every shader.
        // The ISF node has it as its entry point; if it were included here,
        // every ordinary `void main()` file would supposedly be an ISF filter.
        // Instead, ISF is recognized by its JSON header (branch above).
        if (foreign.function == QLatin1String("main")) continue;
        if (!namesFunction(text, foreign.function)) continue;
        return QObject::tr(
            "This file looks like a <b>%1</b> shader "
            "(<code>%2</code>).<br>But <code>%3</code> is expected here.<br><br>"
            "The <b>%1</b> node is responsible for it. Load anyway?")
            .arg(foreign.display, foreign.function, own->signature);
    }
    return {};  // nothing known detected — allow fragments/helper functions
}

/**
 * @brief Find a free file name in the folder: `name.ext` → `name(2).ext`, …
 *
 * The counter sits BEFORE the extensions so that `.contract.extension` stays intact
 * (`preset(2).image.shadertoy.glsl`, not `preset.image.shadertoy(2).glsl`).
 * Qt asks about overwriting when saving anyway — but a free
 * suggestion prevents getting into that situation in the first place.
 */
[[nodiscard]] inline QString freeFileName(const QString& folder,
                                             const QString& suggestion)
{
    if (folder.isEmpty() || !QFileInfo::exists(folder + QLatin1Char('/') + suggestion))
        return suggestion;
    // Stem = everything before the FIRST extension, rest = all extensions together.
    const int point = suggestion.indexOf(QLatin1Char('.'));
    const QString naturalNote = point < 0 ? suggestion : suggestion.left(point);
    const QString extensions = point < 0 ? QString() : suggestion.mid(point);
    for (int i = 2; i < 1000; ++i)
    {
        const QString candidate =
            naturalNote + QLatin1Char('(') + QString::number(i) + QLatin1Char(')') + extensions;
        if (!QFileInfo::exists(folder + QLatin1Char('/') + candidate)) return candidate;
    }
    return suggestion;
}

/**
 * @brief Suggested export name `<preset>[.<slot>].<contract>.<extension>`
 *
 * Classification from RIGHT to LEFT, ever more specific (decision Patrik
 * S71, the pattern of file extensions themselves): file type · contract · slot · name.
 * @param slot optional field part (e.g. "image", "bufferA", "warp")
 */
[[nodiscard]] inline QString shaderExportName(QString presetName,
                                              const QString& contractKey,
                                              const QString& slot = {})
{
    static const QRegularExpression kBad(QStringLiteral("[\\\\/:*?\"<>|]"));
    static const QRegularExpression kWs(QStringLiteral("\\s+"));
    presetName.replace(kBad, QString());
    presetName = presetName.trimmed();
    presetName.replace(kWs, QStringLiteral("_"));
    if (presetName.isEmpty()) presetName = QStringLiteral("preset");
    const ShaderContract* v = shaderContract(contractKey);
    const QString extension = v != nullptr ? v->extension : QStringLiteral("glsl");
    QString name = presetName;
    if (!slot.isEmpty()) name += QLatin1Char('.') + slot;
    return name + QLatin1Char('.') + contractKey + QLatin1Char('.') + extension;
}

/**
 * @brief Origin header for the shader export (license obligation, S72)
 *
 * FINDING S71: the export only wrote the code — the author and license of an
 * imported shader were lost in the process. Whoever passed the file on did so
 * without any hint of its origin. The header closes this gap.
 *
 * The block deliberately starts with `/* LumiViz` and NOT with `/*{` — the latter
 * is the ISF JSON header, and an export must never accidentally look like an
 * ISF file (a guard test pins this down). All four fields empty
 * ⇒ empty return value, then nothing at all is prepended.
 */
[[nodiscard]] inline QString originHeader(const QString& name, const QString& autor,
                                          const QString& url, const QString& license)
{
    if (name.isEmpty() && autor.isEmpty() && url.isEmpty() && license.isEmpty())
        return {};
    QString k = QStringLiteral("/* LumiViz export — origin of the content\n");
    const auto row = [&k](const char* field, const QString& value) {
        if (!value.isEmpty())
            k += QStringLiteral("   %1: %2\n")
                     .arg(QString::fromUtf8(field), QString(value).replace(
                                                       QStringLiteral("*/"),
                                                       QStringLiteral("*_/")));
    };
    row("Title", name);
    row("Author", autor);
    row("Source", url);
    row("License", license);
    k += QStringLiteral("   This license applies when passing it on.\n*/\n");
    return k;
}

/**
 * @brief "Template:" row of the large editor (S83, state S84)
 *
 * The selection REPLACES the text via the cursor, so that Ctrl+Z takes it back.
 * Afterwards the combo shows the state like the preset row in the panel (request
 * Patrik S84 — previously it jumped back to "— choose a template —"):
 * the name as long as the text equals the template; "(unsaved) – Name" as soon
 * as it deviates from it; "(none)" if the text does not come from any template. On
 * opening, a text that equals a template is recognized as that one; if
 * the text returns to the initial state (Ctrl+Z), its state applies again.
 *
 * Extracted so that the UI test can check the row without a modal dialog.
 * Widgets are attached to `parent`; combo `shaderVorlage`, button `shaderVorlageSpeichern`.
 */
[[nodiscard]] inline QHBoxLayout* templateRow(QWidget* parent, QPlainTextEdit* editor,
                                                const QString& key)
{
    namespace sv = lumi::multieffect::shadervorlagen;
    constexpr int kTextRole = Qt::UserRole;
    constexpr int kNameRole = Qt::UserRole + 1;

    auto* row = new QHBoxLayout();
    row->addWidget(new QLabel(QObject::tr("Template:"), parent));
    auto* templates = new QComboBox(parent);
    templates->setObjectName(QStringLiteral("shaderVorlage"));
    templates->setToolTip(
        QObject::tr("Replaces the editor content (Ctrl+Z takes it back). "
                    "Empty = just the required function body; * = your own; "
                    "(unsaved) = changed since the template was chosen."));
    row->addWidget(templates, 1);
    auto* saveButton = new QPushButton(QObject::tr("Save as template…"), parent);
    saveButton->setObjectName(QStringLiteral("shaderVorlageSpeichern"));
    saveButton->setToolTip(QObject::tr("Store the editor content as your own template."));
    row->addWidget(saveButton);

    // Marker = name of the template the text comes from (empty = none).
    auto marker = std::make_shared<QString>();
    const QString initialText = editor->toPlainText();
    auto initialMarker = std::make_shared<QString>();

    const auto fill = [templates, key]() {
        const QSignalBlocker blocker(templates);
        templates->clear();
        templates->addItem(QString());  // State: "(none)" / "(unsaved) – Name"
        for (const sv::Eintrag& e : sv::liste(key))
        {
            templates->addItem(e.builtin ? e.name : e.name + QStringLiteral(" *"), e.text);
            templates->setItemData(templates->count() - 1, e.name, kNameRole);
        }
    };
    // Align the combo with the text. The template of the marker takes precedence over
    // others with the same text (own copy of a bundled one).
    const auto syncTemplates = [templates, editor, marker, initialText, initialMarker]() {
        const QString text = editor->toPlainText();
        if (text == initialText) *marker = *initialMarker;
        int matches = marker->isEmpty() ? -1 : templates->findData(*marker, kNameRole);
        if (matches > 0 && templates->itemData(matches, kTextRole).toString() != text)
            matches = -1;
        for (int i = 1; matches < 0 && i < templates->count(); ++i)
            if (templates->itemData(i, kTextRole).toString() == text) matches = i;
        const QSignalBlocker blocker(templates);
        if (matches > 0) *marker = templates->itemData(matches, kNameRole).toString();
        templates->setItemText(0, matches < 0 && !marker->isEmpty()
                                     ? QObject::tr("(unsaved) – %1").arg(*marker)
                                     : QObject::tr("(none)"));
        templates->setCurrentIndex(matches > 0 ? matches : 0);
    };
    fill();
    syncTemplates();
    *initialMarker = *marker;

    QObject::connect(editor, &QPlainTextEdit::textChanged, templates, syncTemplates);
    QObject::connect(templates, &QComboBox::activated, templates,
                     [editor, templates, marker, syncTemplates](int idx) {
                         if (idx <= 0)
                         {
                             syncTemplates();  // a state row is not a selection
                             return;
                         }
                         *marker = templates->itemData(idx, kNameRole).toString();
                         QTextCursor c(editor->document());
                         c.select(QTextCursor::Document);
                         c.insertText(templates->itemData(idx, kTextRole).toString());
                         syncTemplates();  // the same text does not trigger textChanged
                     });
    QObject::connect(
        saveButton, &QPushButton::clicked, parent,
        [editor, key, fill, syncTemplates, marker, initialText, initialMarker, parent]() {
            bool ok = false;
            const QString name = QInputDialog::getText(
                parent, QObject::tr("Save as template"), QObject::tr("Template name:"),
                QLineEdit::Normal, QString(), &ok).trimmed();
            if (!ok || name.isEmpty()) return;
            // The same file name that save() writes (sanitized).
            const QString target = sv::userDir(key) + QLatin1Char('/') +
                                 lumi::multieffect::nodepresets::sanitize(name) +
                                 QLatin1Char('.') + sv::endung(key);
            if (QFileInfo::exists(target) &&
                QMessageBox::question(parent, QObject::tr("Save as template"),
                                      QObject::tr("Your template '%1' already exists. "
                                                  "Overwrite it?")
                                          .arg(name)) != QMessageBox::Yes)
                return;
            QString filePath;
            if (!sv::speichere(key, name, editor->toPlainText(), &filePath))
            {
                QMessageBox::warning(parent, QObject::tr("Save as template"),
                                     QObject::tr("Template '%1' could not be saved.")
                                         .arg(name));
                return;
            }
            // Marker = the WRITTEN (sanitized) name, not the typed one.
            const QString file = QFileInfo(filePath).fileName();
            *marker = file.left(file.size() - sv::endung(key).size() - 1);
            if (editor->toPlainText() == initialText) *initialMarker = *marker;
            fill();
            syncTemplates();
        });
    return row;
}

/// Full, resizable editor: big code pane + the module's reference side-by-side.
/// Returns true and fills `out` when accepted. `eelHighlight = false` omits the
/// EEL highlighter — for foreign-language fields (HLSL/GLSL, strand S/S42),
/// whose identifiers the EEL categories would only color wrongly.
/// `hooks` (S69): Apply/Beautify buttons + error line in the dialog.
[[nodiscard]] inline bool openScriptEditor(QWidget* parent, const QString& label,
                                           const QString& text, const QString& refHtml,
                                           QString& out,
                                           const QSet<QString>& conflicts = {},
                                           bool eelHighlight = true,
                                           const ScriptEditorHooks& hooks = {})
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Edit script — %1").arg(label));
    dlg.resize(920, 620);
    auto* lay = new QVBoxLayout(&dlg);
    auto* split = new QSplitter(Qt::Horizontal, &dlg);
    auto* editor = new QPlainTextEdit(split);
    editor->setPlainText(text);
    editor->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    editor->setFont(mono);
    if (eelHighlight) new EelHighlighter(editor->document(), conflicts, hooks.moduleCategories);
    auto* ref = new QTextBrowser(split);
    ref->setHtml(refHtml);
    split->addWidget(editor);
    split->addWidget(ref);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    lay->addWidget(split, 1);

    // Templates (S83, decision Patrik E4a): only in the large editor.
    if (!hooks.templateKey.isEmpty())
        lay->insertLayout(0, templateRow(&dlg, editor, hooks.templateKey));

    // Status/error line (S69): shows the Apply result IN the dialog — not
    // only in the panel behind it (Offene_Punkte §7 item 1).
    auto* status = new QLabel(&dlg);
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status->setVisible(false);
    lay->addWidget(status);
    const auto setStatus = [status](const QString& err) {
        if (err.isEmpty())
        {
            status->setStyleSheet(QStringLiteral("color:#7fbf7f"));
            status->setText(QObject::tr("✓ Applied — no errors."));
        }
        else
        {
            status->setStyleSheet(QStringLiteral("color:#d08080"));
            status->setText(QStringLiteral("⚠ ") + err);
        }
        status->setVisible(true);
    };

    QDialogButtonBox::StandardButtons buttons =
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel;
    if (hooks.apply) buttons |= QDialogButtonBox::Apply;
    auto* bb = new QDialogButtonBox(buttons, &dlg);
    if (!hooks.exportFileName.isEmpty())
    {
        // Shader file ↔ editor text (request Patrik, S69; contract separation
        // S71). The folder is remembered PER CONTRACT — a shared
        // memory would otherwise lead straight into mix-ups, because the
        // contracts are incompatible.
        const ShaderContract* contract = shaderContract(hooks.contractKey);
        const QString ownExtension =
            contract != nullptr ? contract->extension : QStringLiteral("glsl");
        // The own contract comes first; ISF (.fs/.vs) is listed too,
        // because that is the convention of the largest treasure trove of filters.
        QString fitting = QStringLiteral("*.%1.%2").arg(
            hooks.contractKey.isEmpty() ? QStringLiteral("*") : hooks.contractKey,
            ownExtension);
        if (contract != nullptr && !contract->importExtra.isEmpty())
            fitting += QLatin1Char(' ') + contract->importExtra;
        const QString kRest =
            QObject::tr(";;Shader (*.glsl *.hlsl *.frag *.vert *.fs *.vs *.txt)"
                        ";;All Files (*)");
        const QString filter = QObject::tr("Matching Shaders (%1)").arg(fitting) + kRest;
        // For the EXPORT without the import addition: we never write ISF, `*.fs`
        // would be a false promise there.
        const QString exportFilter =
            QObject::tr("Matching Shaders (*.%1.%2)")
                .arg(hooks.contractKey.isEmpty() ? QStringLiteral("*")
                                                : hooks.contractKey,
                     ownExtension) +
            kRest;
        const QString dirKey = QStringLiteral("editor/shaderFileDir/") +
                               (hooks.contractKey.isEmpty()
                                    ? QStringLiteral("allgemein")
                                    : hooks.contractKey);
        const auto rememberedDir = [dirKey]() {
            QSettings s;
            QString d = s.value(dirKey, QString()).toString();
            // Fallback to the old shared memory (data from before S71)
            if (d.isEmpty())
                d = s.value(QStringLiteral("editor/shaderFileDir"), QString())
                        .toString();
            return d;
        };
        const auto rememberDir = [dirKey](const QString& filePath) {
            QSettings().setValue(dirKey, QFileInfo(filePath).absolutePath());
        };
        const QString contractKey = hooks.contractKey;
        auto* importBtn =
            bb->addButton(QObject::tr("Import…"), QDialogButtonBox::ActionRole);
        importBtn->setToolTip(
            QObject::tr("Load a shader file — replaces the editor content "
                        "(takes effect only with Apply/OK)."));
        QObject::connect(
            importBtn, &QPushButton::clicked, &dlg,
            [editor, filter, contractKey, rememberedDir, rememberDir, &dlg]() {
                const QString path = QFileDialog::getOpenFileName(
                    &dlg, QObject::tr("Import Shader"), rememberedDir(),
                    filter);
                if (path.isEmpty()) return;
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
                {
                    QMessageBox::warning(
                        &dlg, QObject::tr("Import"),
                        QObject::tr("File not readable: %1").arg(path));
                    return;
                }
                const QString content = QString::fromUtf8(f.readAll());
                // CONTRACT CHECK (S71): folder and filter only help on the
                // usual path — from the download folder neither of them
                // applies. Therefore look into the content here and WARN instead
                // of letting the user run into a cryptic shader compiler
                // error. Deliberately not a ban: loading fragments and
                // helper functions stays allowed.
                const QString warning = checkShaderContract(content, contractKey);
                if (!warning.isEmpty())
                {
                    QMessageBox box(&dlg);
                    box.setIcon(QMessageBox::Warning);
                    box.setWindowTitle(QObject::tr("Different Shader Contract"));
                    box.setTextFormat(Qt::RichText);
                    box.setText(warning);
                    box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
                    box.setDefaultButton(QMessageBox::No);
                    box.button(QMessageBox::Yes)
                        ->setText(QObject::tr("Load Anyway"));
                    box.button(QMessageBox::No)->setText(QObject::tr("Cancel"));
                    if (box.exec() != QMessageBox::Yes) return;
                }
                editor->setPlainText(content);
                rememberDir(path);
            });
        const QString exportName = hooks.exportFileName;
        const QString header = hooks.originHeader;
        auto* exportBtn =
            bb->addButton(QObject::tr("Export…"), QDialogButtonBox::ActionRole);
        exportBtn->setToolTip(
            QObject::tr("Save the editor content as a file (suggested: %1).")
                .arg(exportName));
        QObject::connect(
            exportBtn, &QPushButton::clicked, &dlg,
            [editor, exportFilter, exportName, header, rememberedDir, rememberDir,
             &dlg]() {
                const QString dir = rememberedDir();
                // Suggest a free name instead of waiting for the overwrite
                // question (request Patrik S71).
                const QString name = freeFileName(dir, exportName);
                QString start =
                    dir.isEmpty() ? name : dir + QLatin1Char('/') + name;
                const QString path = QFileDialog::getSaveFileName(
                    &dlg, QObject::tr("Export Shader"), start, exportFilter);
                if (path.isEmpty()) return;
                QFile f(path);
                if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate |
                            QIODevice::Text))
                {
                    QMessageBox::warning(
                        &dlg, QObject::tr("Export"),
                        QObject::tr("File not writable: %1").arg(path));
                    return;
                }
                // PREPEND the origin (S72) — only if the code does not
                // already carry it (export of a previously exported file).
                QString content = editor->toPlainText();
                if (!header.isEmpty() &&
                    !content.contains(QStringLiteral("LumiViz export")) &&
                    !content.contains(QStringLiteral("LumiViz-Export")))
                {
                    content = header + content;
                }
                f.write(content.toUtf8());
                rememberDir(path);
            });
    }
    if (hooks.beautify)
    {
        auto* beautifyBtn =
            bb->addButton(QObject::tr("Beautify"), QDialogButtonBox::ActionRole);
        beautifyBtn->setToolTip(
            QObject::tr("Reformat the code (whitespace only — settings "
                        "under Settings → Editor). Does not apply anything yet."));
        const auto beautifyFn = hooks.beautify;
        QObject::connect(beautifyBtn, &QPushButton::clicked, &dlg,
                         [editor, beautifyFn]() {
                             // Roughly keep the cursor line (the text is replaced).
                             const int scroll = editor->verticalScrollBar() != nullptr
                                                    ? editor->verticalScrollBar()->value()
                                                    : 0;
                             editor->setPlainText(beautifyFn(editor->toPlainText()));
                             if (editor->verticalScrollBar() != nullptr)
                                 editor->verticalScrollBar()->setValue(scroll);
                         });
    }
    if (hooks.apply)
    {
        auto* applyBtn = bb->button(QDialogButtonBox::Apply);
        applyBtn->setToolTip(
            QObject::tr("Apply without closing — the chain recompiles, "
                        "the viewport shows the result immediately."));
        const auto applyFn = hooks.apply;
        const auto pollFn = hooks.pollError;
        QObject::connect(
            applyBtn, &QPushButton::clicked, &dlg,
            [editor, applyFn, pollFn, setStatus, &dlg]() {
                const QString err = applyFn(editor->toPlainText());
                setStatus(err);
                // GL compiles only run in the render thread: poll briefly afterwards,
                // so that the driver error (or the disappearance of an old one)
                // still arrives in the open dialog.
                if (err.isEmpty() && pollFn)
                    for (const int delayMs : {300, 900, 1800})
                        QTimer::singleShot(delayMs, &dlg, [pollFn, setStatus]() {
                            setStatus(pollFn());
                        });
            });
    }
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);
    if (dlg.exec() == QDialog::Accepted)
    {
        out = editor->toPlainText();
        return true;
    }
    return false;
}

} // namespace lumi::scriptedit
