/**
 ****************************************************************************************
 * @file   ScopeRenderer.cpp
 * @brief  Implementation of the reusable scope point/line renderer (Roadmap 5.4d)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 0.1.0
 ****************************************************************************************
 */

#include "visualizers/render/ScopeRenderer.hpp"

#include <QOpenGLContext>
#include <QOpenGLFunctions>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace lumi::render {

using lumi::modules::SuperscopePoint;
using lumi::modules::SuperscopeRenderMode;

namespace {

// Shaders match SuperscopeVisualizer 1:1 (point size + soft glow, thin lines).
const char* kPointVertexShader = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
out vec4 vColor;
uniform float uPointSize;
void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    gl_PointSize = uPointSize;
    vColor = aColor;
}
)";

const char* kPointFragmentShader = R"(
#version 330 core
in vec4 vColor;
out vec4 FragColor;
uniform bool uGlowEnabled;
uniform float uGlowIntensity;
void main()
{
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    float dist = length(coord);
    if (dist > 1.0) discard;
    float alpha = 1.0;
    if (uGlowEnabled)
    {
        alpha = exp(-dist * dist * 2.0) * uGlowIntensity + (1.0 - dist) * 0.5;
        alpha = clamp(alpha, 0.0, 1.0);
    }
    else
    {
        alpha = 1.0 - smoothstep(0.8, 1.0, dist);
    }
    FragColor = vec4(vColor.rgb, vColor.a * alpha);
}
)";

// AVS colors a line segment in ONE COLOR: `line(framebuffer, lx,ly, x,y, w,h,
// thiscolor, linesize)` gets the color of the CURRENT point and paints
// the whole segment from the predecessor with it (r_sscope:297/325) — there is no
// interpolation along the stretch. We used to let the vertex colors
// interpolate; with few sample points and a strong gradient that is a visible
// difference ("Lost Cause" draws a line across FIVE points from white to
// blue). `flat` with the GL default LAST_VERTEX hits the reference exactly: the
// segment gets the color of its end point (finding S58).
const char* kLineVertexShader = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
flat out vec4 vColor;
void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    vColor = aColor;
}
)";

const char* kLineFragmentShader = R"(
#version 330 core
flat in vec4 vColor;
out vec4 FragColor;
uniform float uAlpha;
void main()
{
    FragColor = vec4(vColor.rgb, vColor.a * uAlpha);
}
)";

} // namespace

bool ScopeRenderer::ensure()
{
    if (ready()) return true;

    auto makeProgram = [](const char* vs, const char* fs) {
        auto program = std::make_unique<QOpenGLShaderProgram>();
        if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vs) ||
            !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fs) ||
            !program->link())
        {
            return std::unique_ptr<QOpenGLShaderProgram>{};
        }
        return program;
    };

    m_pointShader = makeProgram(kPointVertexShader, kPointFragmentShader);
    m_lineShader = makeProgram(kLineVertexShader, kLineFragmentShader);
    if (m_pointShader == nullptr || m_lineShader == nullptr)
    {
        m_pointShader.reset();
        m_lineShader.reset();
        return false;
    }

    m_pointUniPointSize = m_pointShader->uniformLocation("uPointSize");
    m_pointUniGlowEnabled = m_pointShader->uniformLocation("uGlowEnabled");
    m_pointUniGlowIntensity = m_pointShader->uniformLocation("uGlowIntensity");
    m_lineUniAlpha = m_lineShader->uniformLocation("uAlpha");

    m_vao = std::make_unique<QOpenGLVertexArrayObject>();
    m_vao->create();
    m_vbo = std::make_unique<QOpenGLBuffer>(QOpenGLBuffer::VertexBuffer);
    m_vbo->create();
    m_vbo->setUsagePattern(QOpenGLBuffer::DynamicDraw);
    return true;
}

void ScopeRenderer::destroy()
{
    m_pointShader.reset();
    m_lineShader.reset();
    m_vao.reset();
    m_vbo.reset();
    m_pointUniPointSize = -1;
    m_pointUniGlowEnabled = -1;
    m_pointUniGlowIntensity = -1;
    m_lineUniAlpha = -1;
}

void ScopeRenderer::draw(const std::vector<SuperscopePoint>& points,
                         const Params& params)
{
    if (!ready() || points.empty()) return;

    switch (params.mode)
    {
        case SuperscopeRenderMode::Dots:
            renderDots(points, params);
            break;
        case SuperscopeRenderMode::Lines:
            if (params.lineWidth > 1.0f) renderThickLines(points, params.lineWidth);
            else renderThinLines(points);
            break;
        case SuperscopeRenderMode::ThickLines:
            renderThickLines(points, params.lineWidth);
            break;
    }
}

void ScopeRenderer::uploadVertexData(const std::vector<float>& vertices)
{
    auto* f = QOpenGLContext::currentContext()->functions();

    m_vao->bind();
    m_vbo->bind();
    m_vbo->allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(float)));

    f->glEnableVertexAttribArray(0);
    f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    f->glEnableVertexAttribArray(1);
    f->glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                             reinterpret_cast<void*>(2 * sizeof(float)));

    m_vbo->release();
    m_vao->release();
}

void ScopeRenderer::renderDots(const std::vector<SuperscopePoint>& points,
                               const Params& params)
{
    auto* f = QOpenGLContext::currentContext()->functions();

    if (params.avsPixelDots)
    {
        renderPixelDots(points);
        return;
    }

    std::vector<float> vertices;
    vertices.reserve(points.size() * 6);
    for (const auto& pt : points)
    {
        if (pt.skip) continue;
        // x/y are DOUBLE (AVS precision, see SuperscopePoint); the
        // vertex buffer is float — narrowed deliberately here.
        vertices.insert(vertices.end(), {static_cast<float>(pt.x),
                                        static_cast<float>(pt.y),
                                        pt.r, pt.g, pt.b, pt.a});
    }
    if (vertices.empty()) return;

    uploadVertexData(vertices);

    f->glEnable(GL_PROGRAM_POINT_SIZE);
    m_pointShader->bind();
    m_vao->bind();
    m_pointShader->setUniformValue(m_pointUniPointSize, params.dotSize);
    m_pointShader->setUniformValue(m_pointUniGlowEnabled, params.glowEnabled);
    m_pointShader->setUniformValue(m_pointUniGlowIntensity, params.glowIntensity);
    f->glDrawArrays(GL_POINTS, 0, static_cast<int>(vertices.size() / 6));
    m_vao->release();
    m_pointShader->release();
}

void ScopeRenderer::renderPixelDots(const std::vector<SuperscopePoint>& points)
{
    // r_sscope.cpp:294-305 — EXACTLY ONE pixel per point:
    //   x=(int)((var_x+1.0)*w*0.5); y=(int)((var_y+1.0)*h*0.5);
    //   if (in image) BLEND_LINE(framebuffer+x+y*w, color);
    // So a truncated integer, a hard edge, discarded outside. The
    // GL_POINTS path did not match that: point size rasterizes by its own
    // convention, and the fragment shader puts a soft border around it
    // (finding S50: centroid 14 px off, with few points nothing at all).
    // Hence a congruent quad per target pixel here.
    auto* f = QOpenGLContext::currentContext()->functions();
    GLint viewport[4];
    f->glGetIntegerv(GL_VIEWPORT, viewport);
    const int w = viewport[2];
    const int h = viewport[3];
    if (w <= 0 || h <= 0) return;

    std::vector<float> vertices;
    vertices.reserve(points.size() * 6 * 6);
    for (const auto& pt : points)
    {
        if (pt.skip) continue;
        // Points are in GL space (y+ up), AVS computes with y+ down.
        const int px = static_cast<int>((static_cast<double>(pt.x) + 1.0) * w * 0.5);
        const int pyTop =
            static_cast<int>((-static_cast<double>(pt.y) + 1.0) * h * 0.5);
        if (px < 0 || px >= w || pyTop < 0 || pyTop >= h) continue;  // AVS discards
        const int row = h - 1 - pyTop;  // GL counts from the bottom
        const float x0 = static_cast<float>(px) * 2.0f / w - 1.0f;
        const float x1 = static_cast<float>(px + 1) * 2.0f / w - 1.0f;
        const float y0 = static_cast<float>(row) * 2.0f / h - 1.0f;
        const float y1 = static_cast<float>(row + 1) * 2.0f / h - 1.0f;
        const float c[4] = {pt.r, pt.g, pt.b, pt.a};
        const float quad[6][2] = {{x0, y0}, {x1, y0}, {x1, y1},
                                  {x0, y0}, {x1, y1}, {x0, y1}};
        for (const auto& v : quad)
        {
            vertices.insert(vertices.end(), {v[0], v[1], c[0], c[1], c[2], c[3]});
        }
    }
    if (vertices.empty()) return;

    uploadVertexData(vertices);
    // Line shader: flat color without point falloff.
    m_lineShader->bind();
    m_vao->bind();
    m_lineShader->setUniformValue(m_lineUniAlpha, 1.0f);
    f->glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(vertices.size() / 6));
    m_vao->release();
    m_lineShader->release();
}

namespace
{
/// AVS draws lines between INTEGER pixels: `x=(int)((var_x+1.0)*w*0.5)`
/// (r_sscope:292-293), then Bresenham from pixel to pixel. GL on the other hand
/// rasterizes against pixel CENTERS — a sample point at window coordinate 160.0 lies
/// exactly on the boundary and falls one column to the left. Measured on the
/// reference image: our diagonal was consistently one column to the left of the
/// reference (row 120: 159..161 instead of 160..162). So we put the sample point
/// at the center of the pixel that AVS computes (finding S58).
float toPixelCenterX(double v, int width)
{
    if (width <= 0) return static_cast<float>(v);
    // `(int)` truncates toward ZERO, not downward — for slightly
    // negative values (getosc yields them) that is a difference of a whole
    // row: the reference still draws, we had cut it off.
    const double pixel = std::trunc((v + 1.0) * static_cast<double>(width) * 0.5);
    return static_cast<float>((pixel + 0.5) * 2.0 / static_cast<double>(width) - 1.0);
}

/// y likewise, but computed through the AVS ROW. The point is in GL space
/// (y+ up), AVS counts from the top: `r = (int)((var_y+1)*h*0.5)`. Rounding directly
/// on the mirrored value is NOT the same — if the value lies exactly on
/// a pixel boundary (var_y = -1, 0, +1 …), `floor(h - R)` ends up one row
/// off. Noticed on a probe with `y = getspec(...)*2-1`, where the value
/// is zero: the reference draws in row 0, we in row 239 (finding S58).
float toPixelCenterY(double v, int height)
{
    if (height <= 0) return static_cast<float>(v);
    const double row = std::trunc((-v + 1.0) * static_cast<double>(height) * 0.5);
    const double glRow = static_cast<double>(height) - 1.0 - row;
    return static_cast<float>((glRow + 0.5) * 2.0 / static_cast<double>(height) - 1.0);
}
}  // namespace

void ScopeRenderer::renderThinLines(const std::vector<SuperscopePoint>& points)
{
    auto* f = QOpenGLContext::currentContext()->functions();
    GLint viewport[4];
    f->glGetIntegerv(GL_VIEWPORT, viewport);

    std::vector<float> vertices;
    vertices.reserve(points.size() * 6);
    std::vector<std::pair<int, int>> segments;
    int currentStart = 0;
    int currentCount = 0;

    for (const auto& pt : points)
    {
        // In AVS `skip` suppresses ONLY the drawing of the segment that ends in
        // this point — `lx/ly` are set all the same (r_sscope:295-334:
        // the assignment comes AFTER the if block). So the point remains
        // the anchor point for the next segment. We used to discard it
        // entirely; with a script that toggles `skip` per point (Bright
        // Light District: `ip=bnot(ip); skip=ip`) there was therefore always a break
        // between two drawn points — NOTHING AT ALL was drawn
        // where the reference draws every second segment (finding S58).
        // breakStrip: hard separator without an anchor function — the point is not
        // even put into the vertex buffer (see SuperscopePoint)
        if (pt.breakStrip)
        {
            if (currentCount > 0) segments.emplace_back(currentStart, currentCount);
            currentStart = static_cast<int>(vertices.size() / 6);
            currentCount = 0;
            continue;
        }
        if (pt.skip)
        {
            if (currentCount > 0) segments.emplace_back(currentStart, currentCount);
            currentStart = static_cast<int>(vertices.size() / 6);
            currentCount = 0;
        }
        // x/y are DOUBLE (AVS precision, see SuperscopePoint); the
        // vertex buffer is float — narrowed deliberately here.
        vertices.insert(vertices.end(), {toPixelCenterX(pt.x, viewport[2]),
                                        toPixelCenterY(pt.y, viewport[3]),
                                        pt.r, pt.g, pt.b, pt.a});
        ++currentCount;
    }
    if (currentCount > 0) segments.emplace_back(currentStart, currentCount);
    if (vertices.empty()) return;

    uploadVertexData(vertices);

    m_lineShader->bind();
    m_vao->bind();
    m_lineShader->setUniformValue(m_lineUniAlpha, 1.0f);
    f->glLineWidth(1.0f);
    for (const auto& seg : segments)
    {
        if (seg.second >= 2) f->glDrawArrays(GL_LINE_STRIP, seg.first, seg.second);
    }
    m_vao->release();
    m_lineShader->release();
}

namespace
{
/// AVS pixel of a point: `(int)((var+1)*dim*0.5)` — trunc toward zero,
/// also outside the image (linedraw clips itself). Coarsely limited, so that
/// wild script values do not produce an int overflow.
int avsColumn(double v, int width)
{
    const double p = std::trunc((v + 1.0) * static_cast<double>(width) * 0.5);
    return static_cast<int>(std::clamp(p, -100000.0, 100000.0));
}
int avsRow(double v, int height)
{
    // Points are in GL space (y+ up), AVS counts rows from the top.
    const double p = std::trunc((-v + 1.0) * static_cast<double>(height) * 0.5);
    return static_cast<int>(std::clamp(p, -100000.0, 100000.0));
}
}  // namespace

void ScopeRenderer::renderThickLines(const std::vector<SuperscopePoint>& points,
                                     float lineWidth)
{
    // AVS semantics (linedraw.cpp), one quad per SEGMENT instead of a shared
    // triangle strip — only this way can two quirks of the reference be
    // matched (finding S59, splendora rings):
    //  1. On the MAJOR axis the end with the LARGER coordinate is
    //     EXCLUSIVE: the vertical loop `while (d++ < ye)` never paints the end row
    //     (the same in all four branches). Inner sample points are closed by the
    //     following segment (start inclusive) — it becomes visible at the end of the chain,
    //     at skip breaks and at the image edge.
    //  2. The fast paths clamp the end to the last image row/column BEFORE the
    //     exclusivity: `ye=min(max(y1,y2),h-1)` — a segment that runs to
    //     y=240 paints up to row 238, NOT 239. The Movement clamp
    //     of a ring preset samples exactly this bottom row.
    // Widening stays AXIS-PARALLEL (x-major: a vertical column per
    // column, y-major: a horizontal run per row; S46/Wormhole), but with the
    // asymmetric anchor of the reference: start at `koord - lw/2`, lw pixels.
    auto* f = QOpenGLContext::currentContext()->functions();

    GLint viewport[4];
    f->glGetIntegerv(GL_VIEWPORT, viewport);
    const int w = viewport[2];
    const int h = viewport[3];
    if (w <= 0 || h <= 0) return;

    // r_sscope calls `line(..., (int)(*var_linesize+0.5))` — ROUND, do not
    // truncate: linesize=1.51 draws 2 pixels wide (wedge probe, S59).
    const int lw = std::clamp(static_cast<int>(lineWidth + 0.5f), 1, 255);
    const int lw2 = lw / 2;
    // Margin INSIDE the pixel (<0.5), so that rasterization against pixel centers
    // is sure to hit the intended pixels and sure not to hit their neighbors.
    constexpr double kBorder = 0.3;

    // Column/row spans [a..b] (inclusive, AVS pixels) -> GL clip space.
    const auto glX = [&](double p) { return static_cast<float>(p * 2.0 / w - 1.0); };
    const auto glY = [&](double p) { return static_cast<float>(1.0 - p * 2.0 / h); };

    std::vector<float> vertices;
    vertices.reserve(points.size() * 6 * 6);
    const auto quad = [&](double c0, double c1, double rT0, double rB0,
                          double rT1, double rB1, const SuperscopePoint& color)
    {
        // c0/c1: left/right column limit (pixel centers +- margin), rT/rB the
        // row limits at the left (0) and right (1) edge.
        const float xL = glX(c0);
        const float xR = glX(c1);
        const float v[6][2] = {{xL, glY(rT0)}, {xR, glY(rT1)}, {xR, glY(rB1)},
                               {xL, glY(rT0)}, {xR, glY(rB1)}, {xL, glY(rB0)}};
        for (const auto& p : v)
        {
            vertices.insert(vertices.end(),
                            {p[0], p[1], color.r, color.g, color.b, color.a});
        }
    };

    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        const auto& p0 = points[i];
        const auto& p1 = points[i + 1];
        // `skip` suppresses ONLY the segment that ENDS in the skipped
        // point — the point remains the anchor point of the next one (r_sscope:334).
        // breakStrip separators, however, do NOT anchor (both neighboring segments gone).
        if (p0.breakStrip || p1.breakStrip) continue;
        if (p1.skip) continue;

        const int ax0 = avsColumn(p0.x, w);
        const int ay0 = avsRow(p0.y, h);
        const int ax1 = avsColumn(p1.x, w);
        const int ay1 = avsRow(p1.y, h);
        const int dx = std::abs(ax1 - ax0);
        const int dy = std::abs(ay1 - ay0);

        if (dx == 0)
        {
            // Vertical fast path: columns [ax-lw2 .. +lw-1], rows
            // [min .. min(max,h-1)-1] — end row exclusive AFTER clamping.
            const int d = std::max(std::min(ay0, ay1), 0);
            const int ye = std::min(std::max(ay0, ay1), h - 1);
            if (d >= ye) continue;
            const int xs = ax0 - lw2;
            quad(xs + 0.5 - kBorder, xs + lw - 1 + 0.5 + kBorder,
                 d + 0.5 - kBorder, ye - 1 + 0.5 + kBorder,
                 d + 0.5 - kBorder, ye - 1 + 0.5 + kBorder, p1);
        }
        else if (dy == 0)
        {
            // Horizontal fast path — mirrored.
            const int d = std::max(std::min(ax0, ax1), 0);
            const int xe = std::min(std::max(ax0, ax1), w - 1);
            if (d >= xe) continue;
            const int ys = ay0 - lw2;
            quad(d + 0.5 - kBorder, xe - 1 + 0.5 + kBorder,
                 ys + 0.5 - kBorder, ys + lw - 1 + 0.5 + kBorder,
                 ys + 0.5 - kBorder, ys + lw - 1 + 0.5 + kBorder, p1);
        }
        else if (dy <= dx)
        {
            // x-major: Bresenham paints lw FULL rows per column starting at the
            // stepped row minus lw2. A continuous band never reliably hits
            // its tie columns (finding S59: the wedge probe
            // lost one row at every rounding boundary) — so here
            // the INTEGER Bresenham of the reference runs along, and each y run yields
            // one rectangle. Procedure and clamping order exactly as in
            // linedraw.cpp:145-199 (incl. the quirk that `d` does NOT advance with the
            // left clip); column end exclusive, x2 clamped only to w
            // — the last column w-1 stays reachable.
            int x1 = ax0;
            int y1 = ay0;
            int x2 = ax1;
            int y2 = ay1;
            if (x2 < x1)
            {
                std::swap(x1, x2);
                std::swap(y1, y2);
            }
            const int yincr = y2 > y1 ? 1 : -1;
            y1 -= lw2;
            int d = dy + dy - dx;
            const int eIncr = dy + dy;
            const int neIncr = d - dx;
            if (x2 < 0 || x1 >= w) continue;
            if (x1 < 0)
            {
                int v = yincr * -x1;
                if (dx != 0) v = (v * dy) / dx;
                y1 += v;
                x1 = 0;
            }
            if (x2 > w) x2 = w;
            int runStart = x1;
            while (x1 < x2)
            {
                const bool step = d >= 0;
                d += step ? neIncr : eIncr;
                ++x1;
                if (step || x1 >= x2)
                {
                    // run [runStart..x1-1], rows [y1, y1+lw) clamped
                    const int rT = std::max(y1, 0);
                    const int rB = std::min(y1 + lw, h) - 1;
                    if (rB >= rT)
                    {
                        quad(runStart + 0.5 - kBorder, x1 - 1 + 0.5 + kBorder,
                             rT + 0.5 - kBorder, rB + 0.5 + kBorder,
                             rT + 0.5 - kBorder, rB + 0.5 + kBorder, p1);
                    }
                    runStart = x1;
                    if (step) y1 += yincr;
                }
            }
        }
        else
        {
            // y-major — mirrored to x-major (row end exclusive,
            // y2 clamped only to h, one rectangle per x run).
            int x1 = ax0;
            int y1 = ay0;
            int x2 = ax1;
            int y2 = ay1;
            if (y2 < y1)
            {
                std::swap(x1, x2);
                std::swap(y1, y2);
            }
            const int xincr = x2 > x1 ? 1 : -1;
            x1 -= lw2;
            int d = dx + dx - dy;
            const int eIncr = dx + dx;
            const int neIncr = d - dy;
            if (y2 < 0 || y1 >= h) continue;
            if (y1 < 0)
            {
                int v = xincr * -y1;
                if (dy != 0) v = (v * dx) / dy;
                x1 += v;
                y1 = 0;
            }
            if (y2 > h) y2 = h;
            int runStart = y1;
            while (y1 < y2)
            {
                const bool step = d >= 0;
                d += step ? neIncr : eIncr;
                ++y1;
                if (step || y1 >= y2)
                {
                    const int cL = std::max(x1, 0);
                    const int cR = std::min(x1 + lw, w) - 1;
                    if (cR >= cL)
                    {
                        quad(cL + 0.5 - kBorder, cR + 0.5 + kBorder,
                             runStart + 0.5 - kBorder, y1 - 1 + 0.5 + kBorder,
                             runStart + 0.5 - kBorder, y1 - 1 + 0.5 + kBorder, p1);
                    }
                    runStart = y1;
                    if (step) x1 += xincr;
                }
            }
        }
    }
    if (vertices.empty()) return;

    uploadVertexData(vertices);

    m_lineShader->bind();
    m_vao->bind();
    m_lineShader->setUniformValue(m_lineUniAlpha, 1.0f);
    f->glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(vertices.size() / 6));
    m_vao->release();
    m_lineShader->release();
}

} // namespace lumi::render
