/**
 ****************************************************************************************
 * @file   IsfImport.hpp
 * @brief  Header reader for ISF files (Interactive Shader Format) — the pure
 *         half of the `isfFilter` node (S72)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 2.0.0
 *
 * @details
 * ISF is "Shadertoy for filters" (Vidvox, isf.video): GLSL plus a
 * JSON parameter declaration. The `isfFilter` node executes such shaders
 * **unchanged** — the wrapper provides the ISF language (`IMG_*` macros, `RENDERSIZE`,
 * `TIME`, `isf_FragNormCoord` …) as macros and uniforms.
 * So this module only reads the **header** and passes the code
 * through; it translates nothing.
 *
 * > **Decision Patrik S72 — and why the previous version (1.0.0) looked different:**
 * > At first ISF was to be mapped to the existing `pixelFilter`.
 * > That forced us to rewrite the code to `vec4 color(vec2, vec4)` and to FOLD the
 * > `.vs` companion into the filter function — and hence rejections
 * > of everything that is not image in/image out. With a node of its own
 * > that has both shader stages, all of this is gone: **nothing is
 * > rejected any more and nothing is rewritten any more.**
 *
 * **Format (checked against the spec and the corpus):** the JSON sits as a
 * block comment `/*{ … }* /` at the START OF THE FILE, there is NO neighboring file for
 * the declaration; extension `.fs`, optionally a `.vs` of the same name. In the whole
 * Vidvox corpus only these two shader extensions occur.
 *
 * **There are no categories, only different numbers of image sources:**
 * | Image inputs | Kind | typical names |
 * |---|---|---|
 * | 0 | Generator | — |
 * | 1 | Filter | `inputImage` |
 * | 2 | Transition | `startImage`, `endImage` |
 *
 * Each of these kinds may additionally have a `.vs` — `Rotate` is a
 * transition with, `Life` a generator with a vertex shader. For us the names are
 * merely sampler identifiers; which image is attached to them is decided by the
 * source list in the node.
 *
 * Contract boundary like `PixelFilterWrapper`: text → text, no GL, no GUI —
 * fully unit-testable.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace lumi::isf {

/// The INPUT types of the ISF spec. `Unknown` = something new, is reported.
enum class IsfType
{
    Event,
    Bool,
    Long,
    Float,
    Point2D,
    Color,
    Image,
    Audio,
    AudioFft,
    Unknown,
};

/// A declared control of the shader (`INPUTS[i]`).
struct IsfParam
{
    QString name;   ///< GLSL identifier (`NAME`) — this is what the uniform is called
    QString label;  ///< Plain text (`LABEL`), otherwise `NAME`
    IsfType type = IsfType::Unknown;

    double number = 0.0;   ///< DEFAULT for float/long/event/bool (bool: 0/1)
    double min = 0.0;    ///< MIN — valid only with `hasRange`
    double max = 1.0;    ///< MAX — valid only with `hasRange`
    bool hasRange = false;

    std::array<double, 4> vector{{0.0, 0.0, 0.0, 0.0}};  ///< point2D (xy) / color (rgba)

    QStringList selectionLabels;  ///< `LABELS` of a `long` — plain text in the dropdown
    QList<int> selectionValues;    ///< `VALUES` of a `long` — the real numbers
};

/// What the import has found.
struct ImportResult
{
    bool ok = false;
    QString error;  ///< hard error (no ISF header, broken JSON)

    QString fragCode;    ///< the `.fs` WITHOUT the JSON header, otherwise unchanged
    QString vertexCode;  ///< the `.vs`, unchanged (empty = none present)

    /// Image inputs in DECLARATION order. Their count determines the
    /// kind (see `kindName`), the names are the samplers in the shader.
    QStringList imageInputs;
    /// `audio` inputs: the **waveform** (time signal). In ISF these are
    /// ORDINARY SAMPLERS that are sampled with `IMG_NORM_PIXEL` — so they
    /// belong in the source list, not among the controls (finding S72
    /// from the GL smoke test: without their sampler declaration the shader aborts with
    /// "undeclared identifier"). They do NOT count toward the kind: a filter
    /// with an audio input is a filter, not a transition.
    QStringList audioWaveInputs;
    /// `audioFFT` inputs: the **spectrum**. Kept separately, because the two
    /// kinds get different textures — lumping them together was the
    /// original error (see `isffilter::kSourceAudioWave`).
    QStringList audioFftInputs;

    /// Passes from `PASSES` (empty = one pass). Their `TARGET` names
    /// are ordinary samplers in the shader.
    std::vector<lumi::multieffect::IsfPassTarget> passes;

    QList<IsfParam> parameter;
    lumi::multieffect::ImportOrigin origin;
    QStringList report;  ///< Limits/hints, "ℹ " prefix (import report style)
};

/// Plain text of the kind for the info line in the panel (request by Patrik S72).
/// Derived FROM THE NUMBER of image sources — not from their binding:
/// a source set to "black" is a filter that filters black; NO
/// source is a generator.
[[nodiscard]] inline QString kindName(int sources)
{
    if (sources <= 0) return QStringLiteral("Generator (creates an image)");
    if (sources == 1) return QStringLiteral("Filter (one source image)");
    if (sources == 2) return QStringLiteral("Transition (two source images)");
    return QStringLiteral("Multi-source (%1 images)").arg(sources);
}

namespace detail {

[[nodiscard]] inline IsfType typeFromText(const QString& t)
{
    const QString k = t.trimmed().toLower();
    if (k == QLatin1String("event")) return IsfType::Event;
    if (k == QLatin1String("bool")) return IsfType::Bool;
    if (k == QLatin1String("long")) return IsfType::Long;
    if (k == QLatin1String("float")) return IsfType::Float;
    if (k == QLatin1String("point2d")) return IsfType::Point2D;
    if (k == QLatin1String("color")) return IsfType::Color;
    if (k == QLatin1String("image")) return IsfType::Image;
    if (k == QLatin1String("audio")) return IsfType::Audio;
    if (k == QLatin1String("audiofft")) return IsfType::AudioFft;
    return IsfType::Unknown;
}

/// GLSL number literal that is ALWAYS a float (`1` would be an int and would break
/// `float x = 1;` in strict drivers).
[[nodiscard]] inline QString glslFloat(double v)
{
    QString s = QString::number(v, 'g', 9);
    if (!s.contains(QLatin1Char('.')) && !s.contains(QLatin1Char('e')) &&
        !s.contains(QLatin1Char('E')))
        s += QStringLiteral(".0");
    return s;
}

/**
 * Tiny calculator for the `WIDTH`/`HEIGHT` expressions of the PASSES.
 *
 * There ISF allows expressions over `$WIDTH`/`$HEIGHT` and the INPUT names —
 * `"$WIDTH/16"` turns a pass into a reduction stage, and exactly this
 * decides whether a histogram shader works at all. Supported
 * are numbers, `$name`, the four basic operations with precedence, parentheses and
 * `floor`/`ceil`/`min`/`max`.
 *
 * Deliberately NOT a complete expression parser: what does not work out here
 * falls back to the full image size — a buffer that is too large computes
 * more slowly but correctly, while a wrongly guessed one silently gives wrong
 * images.
 */
class DimensionCalculator
{
public:
    DimensionCalculator(const QString& text, double width, double height,
                const QList<IsfParam>& params)
        : m_t(text), m_w(width), m_h(height), m_p(params)
    {
    }

    /// Value of the expression; `ok` stays false if something did not work out.
    [[nodiscard]] double compute(bool& ok)
    {
        m_i = 0;
        const double v = expression();
        skipSpace();
        ok = m_ok && m_i >= m_t.size();
        return v;
    }

private:
    void skipSpace()
    {
        while (m_i < m_t.size() && m_t.at(m_i).isSpace()) ++m_i;
    }
    [[nodiscard]] bool consume(QChar c)
    {
        skipSpace();
        if (m_i < m_t.size() && m_t.at(m_i) == c)
        {
            ++m_i;
            return true;
        }
        return false;
    }
    double expression()
    {
        double v = term();
        for (;;)
        {
            if (consume(QLatin1Char('+'))) v += term();
            else if (consume(QLatin1Char('-'))) v -= term();
            else return v;
        }
    }
    double term()
    {
        double v = factor();
        for (;;)
        {
            if (consume(QLatin1Char('*'))) v *= factor();
            else if (consume(QLatin1Char('/')))
            {
                const double d = factor();
                // Dividing by 0 would be a buffer of infinite size —
                // better to report an error and fall back to the full image.
                if (d == 0.0) { m_ok = false; return v; }
                v /= d;
            }
            else return v;
        }
    }
    double factor()
    {
        skipSpace();
        if (consume(QLatin1Char('(')))
        {
            const double v = expression();
            if (!consume(QLatin1Char(')'))) m_ok = false;
            return v;
        }
        if (consume(QLatin1Char('-'))) return -factor();
        if (m_i < m_t.size() && m_t.at(m_i) == QLatin1Char('$'))
        {
            ++m_i;
            return size(identifier());
        }
        if (m_i < m_t.size() && (m_t.at(m_i).isDigit() || m_t.at(m_i) == QLatin1Char('.')))
        {
            const int a = m_i;
            while (m_i < m_t.size() &&
                   (m_t.at(m_i).isDigit() || m_t.at(m_i) == QLatin1Char('.')))
                ++m_i;
            bool numberOk = false;
            const double v = m_t.mid(a, m_i - a).toDouble(&numberOk);
            if (!numberOk) m_ok = false;
            return v;
        }
        const QString name = identifier();
        if (name.isEmpty()) { m_ok = false; return 0.0; }
        // Function call?
        if (consume(QLatin1Char('(')))
        {
            const double a = expression();
            double b = 0.0;
            const bool two = consume(QLatin1Char(','));
            if (two) b = expression();
            if (!consume(QLatin1Char(')'))) m_ok = false;
            if (name == QLatin1String("floor")) return std::floor(a);
            if (name == QLatin1String("ceil")) return std::ceil(a);
            if (name == QLatin1String("min")) return std::min(a, b);
            if (name == QLatin1String("max")) return std::max(a, b);
            m_ok = false;
            return a;
        }
        return size(name);
    }
    [[nodiscard]] QString identifier()
    {
        skipSpace();
        const int a = m_i;
        while (m_i < m_t.size() &&
               (m_t.at(m_i).isLetterOrNumber() || m_t.at(m_i) == QLatin1Char('_')))
            ++m_i;
        return m_t.mid(a, m_i - a);
    }
    /// `$WIDTH`/`$HEIGHT` and the default values of the INPUTS — a
    /// size expression cannot sensibly need more.
    [[nodiscard]] double size(const QString& name)
    {
        if (name.compare(QLatin1String("WIDTH"), Qt::CaseInsensitive) == 0)
            return m_w;
        if (name.compare(QLatin1String("HEIGHT"), Qt::CaseInsensitive) == 0)
            return m_h;
        for (const IsfParam& p : m_p)
        {
            if (p.name == name) return p.number;
        }
        m_ok = false;
        return 0.0;
    }

    QString m_t;
    int m_i = 0;
    double m_w = 0.0;
    double m_h = 0.0;
    QList<IsfParam> m_p;
    bool m_ok = true;
};

}  // namespace detail

/**
 * @brief Separates the ISF JSON header from the shader code
 * @param content complete file content
 * @param codeBody  receives everything AFTER the header comment
 * @return the JSON text (without the comment signs), empty if there is no header
 *
 * The header MUST be the first thing in the file (spec) — only
 * spaces/line breaks are allowed before it.
 */
[[nodiscard]] inline QString splitHeader(const QString& content, QString& codeBody)
{
    int i = 0;
    while (i < content.size() && content.at(i).isSpace()) ++i;
    if (i + 1 >= content.size() || content.at(i) != QLatin1Char('/') ||
        content.at(i + 1) != QLatin1Char('*'))
    {
        codeBody = content;
        return {};
    }
    const int closeAt = content.indexOf(QStringLiteral("*/"), i + 2);
    if (closeAt < 0)
    {
        codeBody = content;
        return {};
    }
    codeBody = content.mid(closeAt + 2);
    return content.mid(i + 2, closeAt - (i + 2)).trimmed();
}

/**
 * @brief Is this an ISF file? (SSOT of the format detection)
 *
 * Strict: the header must be there AND contain a valid JSON object. The
 * import dialog uses the same answer as the importer — otherwise one would
 * warn about a file that the other does not accept at all.
 */
[[nodiscard]] inline bool isIsf(const QString& content)
{
    QString codeBody;
    const QString header = splitHeader(content, codeBody);
    if (header.isEmpty() || !header.startsWith(QLatin1Char('{'))) return false;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(header.toUtf8(), &err);
    return err.error == QJsonParseError::NoError && doc.isObject();
}

/**
 * @brief Read an ISF file — evaluate the header, pass the code through
 * @param content       complete file content of the `.fs`
 * @param fileName    file name without extension — ISF has no title field, the
 *                     file name IS the title (convention of the library)
 * @param vertexContent content of the `.vs` of the same name, if present. It
 *                     is NOT folded in but passed on as a
 *                     vertex shader of its own — the `isfFilter` node
 *                     has a field of its own for it.
 *
 * Only what is not an ISF file at all is rejected. Kind, geometry and number
 * of image sources are properties, not grounds for exclusion.
 */
[[nodiscard]] inline ImportResult importIsf(const QString& content,
                                                  const QString& fileName = {},
                                                  const QString& vertexContent = {})
{
    ImportResult r;

    QString codeBody;
    const QString headerText = splitHeader(content, codeBody);
    if (headerText.isEmpty() || !headerText.startsWith(QLatin1Char('{')))
    {
        r.error = QStringLiteral(
            "Not an ISF shader: the JSON header `/*{ … }*/` at the start "
            "of the file is missing.");
        return r;
    }
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(headerText.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject())
    {
        r.error = QStringLiteral("ISF header is not valid JSON: %1")
                      .arg(perr.errorString());
        return r;
    }
    const QJsonObject header = doc.object();

    // --- Read the INPUTS ------------------------------------------------------
    for (const QJsonValue& v : header.value(QStringLiteral("INPUTS")).toArray())
    {
        if (!v.isObject()) continue;
        const QJsonObject in = v.toObject();
        IsfParam p;
        p.name = in.value(QStringLiteral("NAME")).toString();
        if (p.name.isEmpty()) continue;
        p.type = detail::typeFromText(in.value(QStringLiteral("TYPE")).toString());
        p.label = in.value(QStringLiteral("LABEL")).toString();
        if (p.label.isEmpty()) p.label = p.name;

        if (p.type == IsfType::Image)
        {
            // Image inputs are not controls but sources. The order
            // is kept — it is the only assignment that the
            // user recognizes in the panel.
            r.imageInputs << p.name;
            continue;
        }

        const QJsonValue def = in.value(QStringLiteral("DEFAULT"));
        const QJsonValue mn = in.value(QStringLiteral("MIN"));
        const QJsonValue mx = in.value(QStringLiteral("MAX"));
        if (mn.isDouble() && mx.isDouble())
        {
            p.min = mn.toDouble();
            p.max = mx.toDouble();
            p.hasRange = true;
        }
        if (def.isArray())
        {
            const QJsonArray a = def.toArray();
            for (int i = 0; i < 4 && i < a.size(); ++i)
                p.vector[static_cast<std::size_t>(i)] = a.at(i).toDouble();
        }
        else if (def.isBool())
        {
            p.number = def.toBool() ? 1.0 : 0.0;
        }
        else
        {
            p.number = def.toDouble();
        }
        for (const QJsonValue& l : in.value(QStringLiteral("LABELS")).toArray())
            p.selectionLabels << l.toString();
        for (const QJsonValue& w : in.value(QStringLiteral("VALUES")).toArray())
            p.selectionValues << w.toInt();

        if (p.type == IsfType::Audio)
        {
            r.audioWaveInputs << p.name;  // Sampler, not a control
            continue;
        }
        if (p.type == IsfType::AudioFft)
        {
            r.audioFftInputs << p.name;
            continue;
        }
        if (p.type == IsfType::Unknown)
        {
            r.report << QStringLiteral("ℹ Unknown INPUT type for '%1' — "
                                       "skipped.")
                            .arg(p.name);
            continue;
        }
        r.parameter << p;
    }

    // --- Origin (license obligation S72) --------------------------------------
    r.origin.name = fileName.trimmed().toStdString();
    // In the library CREDIT is mostly given as "by <name>". The panel itself
    // puts a "by" in front — without this cut it would read "by by Carter
    // Rosenberg" (visual test Patrik S72).
    QString credit = header.value(QStringLiteral("CREDIT")).toString().trimmed();
    if (credit.startsWith(QStringLiteral("by "), Qt::CaseInsensitive))
        credit = credit.mid(3).trimmed();
    r.origin.author = credit.toStdString();
    r.origin.license =
        header.value(QStringLiteral("LICENSE")).toString().trimmed().toStdString();
    // NO report line for a missing license (decision Patrik S72:
    // "a message about the license can be shown in a license field") —
    // the origin field in the panel shows it as "License: unknown" anyway.
    // A second message in the dialog would only be noise.

    // --- PASSES: the passes of a multipass shader ----------------------------
    for (const QJsonValue& v : header.value(QStringLiteral("PASSES")).toArray())
    {
        if (!v.isObject()) continue;
        const QJsonObject pj = v.toObject();
        lumi::multieffect::IsfPassTarget pz;
        pz.target = pj.value(QStringLiteral("TARGET")).toString().toStdString();
        // WIDTH/HEIGHT are EXPRESSIONS, not numbers — the reduction stages
        // of a histogram depend on exactly this (`$WIDTH/16`). Accept both number and
        // text, so that `"WIDTH": 16` does not fall through.
        const auto dimension = [&pj](const char* key) {
            const QJsonValue w = pj.value(QLatin1String(key));
            if (w.isString()) return w.toString().trimmed().toStdString();
            if (w.isDouble())
                return QString::number(w.toDouble(), 'g', 9).toStdString();
            return std::string();
        };
        pz.width = dimension("WIDTH");
        pz.height = dimension("HEIGHT");
        pz.floatingPoint = pj.value(QStringLiteral("FLOAT")).toBool();
        pz.persistent = pj.value(QStringLiteral("PERSISTENT")).toBool();
        r.passes.push_back(std::move(pz));
    }
    if (header.contains(QStringLiteral("IMPORTED")))
    {
        r.report << QStringLiteral(
            "ℹ IMPORTED textures are not loaded — the affected "
            "samples return black.");
    }
    // Likewise NO line for the kind — it is shown as an info line in the panel
    // (`kindName`) and changes there when sources are added.
    // So the report is reserved for what the user would OTHERWISE not
    // see: multipass, IMPORTED textures, unknown INPUT types. If a
    // file has none of these, no dialog appears at all.

    // --- Code: pass through unchanged ----------------------------------------
    // No rewriting, no folding: the wrapper provides the ISF language.
    r.fragCode = codeBody.trimmed();
    // The `.vs` can carry a header too (rare, but the spec allows it).
    if (!vertexContent.isEmpty())
    {
        QString vsBody;
        splitHeader(vertexContent, vsBody);
        r.vertexCode = vsBody.trimmed();
    }
    r.ok = true;
    return r;
}

/**
 * @brief Transfer the ISF controls into the generic store
 *
 * `IsfParam` is the importer's view, `ParamGroup` that of the node and
 * of the parameter tree. Deliberately two types: the store is NOT specific to ISF
 * (requirement by Patrik, S71) and will later carry the parameters of every module.
 */
[[nodiscard]] inline lumi::multieffect::ParamGroup asParamGroup(
    const QList<IsfParam>& params)
{
    using lumi::multieffect::ParamType;
    lumi::multieffect::ParamGroup g;
    for (const IsfParam& p : params)
    {
        lumi::multieffect::ParamValue w;
        w.key = p.name.toStdString();
        w.label = p.label.toStdString();
        w.min = p.min;
        w.max = p.max;
        w.hasRange = p.hasRange;
        switch (p.type)
        {
            case IsfType::Bool:
            case IsfType::Event:
                w.type = ParamType::Bool;
                w.ja = p.number != 0.0;
                w.hasRange = false;
                break;
            case IsfType::Long:
                // With LABELS/VALUES this becomes a PLAIN-TEXT dropdown, otherwise
                // an ordinary integer spin box.
                w.type = p.selectionLabels.isEmpty() ? ParamType::Integer
                                                  : ParamType::Selection;
                w.number = p.number;
                for (const QString& l : p.selectionLabels)
                    w.selectionLabels.push_back(l.toStdString());
                for (int v : p.selectionValues) w.selectionValues.push_back(v);
                break;
            case IsfType::Point2D:
                w.type = ParamType::Point2D;
                w.vector = p.vector;
                break;
            case IsfType::Color:
                w.type = ParamType::Color;
                w.vector = p.vector;
                break;
            default:
                w.type = ParamType::Number;
                w.number = p.number;
                break;
        }
        g.values.push_back(std::move(w));
    }
    return g;
}

/**
 * @brief Transfer the image inputs into source rows of the node
 *
 * The default per row is the **chain image** — AVS convention: nothing
 * selected means the normal pipeline (decision Patrik S72).
 */
[[nodiscard]] inline std::vector<lumi::multieffect::IsfImageSource> asImageSources(
    const QStringList& image, const QStringList& audioWave = {},
    const QStringList& audioFft = {})
{
    namespace ic = lumi::multieffect::isffilter;
    std::vector<lumi::multieffect::IsfImageSource> out;
    const auto appendInputs = [&out](const QStringList& names, int binding) {
        for (const QString& n : names)
        {
            lumi::multieffect::IsfImageSource q;
            q.name = n.toStdString();
            q.binding = binding;
            out.push_back(std::move(q));
        }
    };
    appendInputs(image, ic::kSourceChain);
    // Audio inputs are samplers too — the same list, but depending on the
    // ISF type the waveform or the spectrum texture.
    appendInputs(audioWave, ic::kSourceAudioWave);
    appendInputs(audioFft, ic::kSourceAudioFft);
    return out;
}

/**
 * @brief Size of a pass target in pixels
 * @param expression  `WIDTH`/`HEIGHT` of the pass declaration (empty = full image)
 * @param fullSize  the edge length of the chain image in this direction
 *
 * If the expression does not work out, the **full image size** is returned: a
 * buffer that is too large computes more slowly but correctly — a wrongly guessed one
 * would silently give wrong images.
 */
[[nodiscard]] inline int passSize(const std::string& expression, int fullSize,
                                     int width, int height,
                                     const QList<IsfParam>& params = {})
{
    if (expression.empty()) return fullSize;
    detail::DimensionCalculator calculator(QString::fromStdString(expression), width, height,
                                params);
    bool ok = false;
    const double v = calculator.compute(ok);
    if (!ok || !(v >= 1.0)) return fullSize;
    // Clamp at the top: otherwise an expression like `$WIDTH*100` would
    // blow up the graphics memory.
    return static_cast<int>(std::min(v, 8192.0));
}

}  // namespace lumi::isf
