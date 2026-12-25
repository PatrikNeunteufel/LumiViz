/**
 * @file Mixer.cpp
 * @brief Composer: canvas and mixer (stage C1a)
 */

#include "composer/Mixer.hpp"

#include "visualizers/MultiEffectVisualizer.hpp"

#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>

#include <algorithm>

namespace lumi::composer
{

namespace
{

const char* kVertex = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
out vec2 vTex;
void main()
{
    vTex = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

// Blend mode numbers == enum BlendMode. The formulas match those of the list
// mix pass of the chain (Additive, Subtractive, Maximum, Minimum, Multiply,
// XOR) — but here EVERY kind takes the level.
const char* kFragment = R"(
#version 330 core
in vec2 vTex;
uniform sampler2D uUnten;
uniform sampler2D uOben;
uniform int uArt;
uniform float uPegel;
out vec4 fragColor;
void main()
{
    vec3 d = texture(uUnten, vTex).rgb;
    vec3 s = texture(uOben, vTex).rgb;
    vec3 r;
    if (uArt == 1)      r = min(d + s, vec3(1.0));
    else if (uArt == 2) r = max(d - s, vec3(0.0));
    else if (uArt == 3) r = max(d, s);
    else if (uArt == 4) r = min(d, s);
    else if (uArt == 5) r = d * s;
    else if (uArt == 6)
    {
        ivec3 di = ivec3(d * 255.0 + 0.5);
        ivec3 si = ivec3(s * 255.0 + 0.5);
        r = vec3(di ^ si) / 255.0;
    }
    else                r = s;
    fragColor = vec4(mix(d, r, clamp(uPegel, 0.0, 1.0)), 1.0);
}
)";

QOpenGLFunctions* gl()
{
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    return ctx != nullptr ? ctx->functions() : nullptr;
}

std::unique_ptr<QOpenGLFramebufferObject> newImage(QSize size)
{
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
    format.setInternalTextureFormat(GL_RGBA8);
    auto fbo = std::make_unique<QOpenGLFramebufferObject>(size, format);
    if (!fbo->isValid()) return nullptr;
    if (QOpenGLFunctions* f = gl())
    {
        // read 1:1 — no filtering, no repeating at the border
        f->glBindTexture(GL_TEXTURE_2D, fbo->texture());
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        f->glBindTexture(GL_TEXTURE_2D, 0);
    }
    return fbo;
}

}  // namespace

const char* mixModeName(MixMode kind)
{
    switch (kind)
    {
        case MixMode::Normal: return "Normal";
        case MixMode::Additive: return "Additive";
        case MixMode::Subtract: return "Subtract";
        case MixMode::Maximum: return "Maximum";
        case MixMode::Minimum: return "Minimum";
        case MixMode::Multiply: return "Multiply";
        case MixMode::Xor: return "XOR";
    }
    return "Normal";
}

// =============================================================================
// Canvas
// =============================================================================

Canvas::Canvas() = default;
Canvas::~Canvas() = default;

void Canvas::render(MultiEffectVisualizer& renderer, float deltaSeconds, QSize size)
{
    QOpenGLFunctions* f = gl();
    if (f == nullptr || size.isEmpty()) return;
    if (m_fbo == nullptr || m_fbo->size() != size) m_fbo = newImage(size);
    if (m_fbo == nullptr) return;

    // The renderer reads the window size from the viewport and places its finished
    // image into the present target (Composer seam R1).
    f->glViewport(0, 0, size.width(), size.height());
    renderer.setPresentTarget(m_fbo->handle());
    renderer.render(deltaSeconds);
    renderer.setPresentTarget(0);
}

unsigned int Canvas::texture() const
{
    return m_fbo != nullptr ? m_fbo->texture() : 0;
}

unsigned int Canvas::framebuffer() const
{
    return m_fbo != nullptr ? m_fbo->handle() : 0;
}

QSize Canvas::size() const
{
    return m_fbo != nullptr ? m_fbo->size() : QSize();
}

QImage Canvas::image() const
{
    return m_fbo != nullptr ? m_fbo->toImage() : QImage();
}

// =============================================================================
// Mixer
// =============================================================================

Mixer::Mixer() = default;
Mixer::~Mixer() = default;

bool Mixer::ensure(QSize size)
{
    if (gl() == nullptr || size.isEmpty()) return false;
    if (m_shader == nullptr)
    {
        auto shader = std::make_unique<QOpenGLShaderProgram>();
        if (!shader->addShaderFromSourceCode(QOpenGLShader::Vertex, kVertex) ||
            !shader->addShaderFromSourceCode(QOpenGLShader::Fragment, kFragment) || !shader->link())
            return false;
        m_shader = std::move(shader);

        static const float kCorners[] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};
        m_vao = std::make_unique<QOpenGLVertexArrayObject>();
        m_vao->create();
        m_vao->bind();
        m_vbo = std::make_unique<QOpenGLBuffer>(QOpenGLBuffer::VertexBuffer);
        m_vbo->create();
        m_vbo->bind();
        m_vbo->allocate(kCorners, static_cast<int>(sizeof(kCorners)));
        QOpenGLFunctions* f = gl();
        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        m_vao->release();
        m_vbo->release();
    }
    for (auto& image : m_image)
        if (image == nullptr || image->size() != size)
        {
            image = newImage(size);
            if (image == nullptr) return false;
        }
    return true;
}

bool Mixer::begin(QSize size)
{
    if (!ensure(size)) return false;
    QOpenGLFunctions* f = gl();
    m_current = 0;
    m_image[0]->bind();
    f->glViewport(0, 0, size.width(), size.height());
    f->glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    f->glClear(GL_COLOR_BUFFER_BIT);
    m_image[0]->release();
    return true;
}

void Mixer::drawPass(unsigned int bottom, unsigned int top, double level, int kind)
{
    QOpenGLFunctions* f = gl();
    const GLboolean blendWas = f->glIsEnabled(GL_BLEND);
    f->glDisable(GL_BLEND);
    m_shader->bind();
    f->glActiveTexture(GL_TEXTURE0);
    f->glBindTexture(GL_TEXTURE_2D, bottom);
    m_shader->setUniformValue("uUnten", 0);
    f->glActiveTexture(GL_TEXTURE1);
    f->glBindTexture(GL_TEXTURE_2D, top);
    m_shader->setUniformValue("uOben", 1);
    f->glActiveTexture(GL_TEXTURE0);
    m_shader->setUniformValue("uArt", kind);
    m_shader->setUniformValue("uPegel", static_cast<float>(std::clamp(level, 0.0, 1.0)));
    m_vao->bind();
    f->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    m_vao->release();
    m_shader->release();
    f->glActiveTexture(GL_TEXTURE1);
    f->glBindTexture(GL_TEXTURE_2D, 0);
    f->glActiveTexture(GL_TEXTURE0);
    f->glBindTexture(GL_TEXTURE_2D, 0);
    if (blendWas) f->glEnable(GL_BLEND);
}

void Mixer::blend(unsigned int texture, double level, MixMode kind)
{
    if (m_shader == nullptr || m_image[0] == nullptr || texture == 0 || level <= 0.0) return;
    QOpenGLFunctions* f = gl();
    QOpenGLFramebufferObject& target = *m_image[1 - m_current];
    target.bind();
    f->glViewport(0, 0, target.width(), target.height());
    drawPass(m_image[m_current]->texture(), texture, level, static_cast<int>(kind));
    target.release();
    m_current = 1 - m_current;
}

unsigned int Mixer::framebuffer() const
{
    return m_image[m_current] != nullptr ? m_image[m_current]->handle() : 0;
}

void Mixer::bind()
{
    if (m_image[m_current] == nullptr) return;
    m_image[m_current]->bind();
    gl()->glViewport(0, 0, m_image[m_current]->width(), m_image[m_current]->height());
}

unsigned int Mixer::texture() const
{
    return m_image[m_current] != nullptr ? m_image[m_current]->texture() : 0;
}

QImage Mixer::image() const
{
    return m_image[m_current] != nullptr ? m_image[m_current]->toImage() : QImage();
}

void Mixer::drawInto(unsigned int framebuffer, QSize size)
{
    if (m_shader == nullptr || m_image[m_current] == nullptr) return;
    QOpenGLFunctions* f = gl();
    f->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    f->glViewport(0, 0, size.width(), size.height());
    // Normal with level 1 = the upper one alone
    drawPass(m_image[m_current]->texture(), m_image[m_current]->texture(), 1.0,
              static_cast<int>(MixMode::Normal));
}

}  // namespace lumi::composer
