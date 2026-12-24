/**
 * @file Mixer.hpp
 * @brief Composer: mix finished images of several renderers into one image
 *        (docs/ui/Composer_Konzept.md §5, stage C1a)
 *
 * The Composer runs a renderer of its own per running clip. Each places its
 * finished image into a `Canvas`; the `Mixer` combines the canvases from bottom
 * to top — each with its level (0…1) and its blend mode. The background is
 * black.
 *
 * Code of the Composer's own: touches no existing render path. From the
 * renderer it needs only the Composer seams R1 (present target) and R2 (omit
 * the karaoke layer / apply it once).
 *
 * Removal (concept §12): delete the directories `include/composer`,
 * `src/composer`, take out the line in `src/Source.cmake`.
 */
#pragma once

#include <QImage>
#include <QSize>

#include <memory>

class MultiEffectVisualizer;
class QOpenGLBuffer;
class QOpenGLFramebufferObject;
class QOpenGLShaderProgram;
class QOpenGLVertexArrayObject;

namespace lumi::composer
{

/// How a clip meets what lies below it. Every kind takes a level:
/// `result = mix(bottom, art(bottom, top), level)` — level 0 leaves the lower
/// one as it is, level 1 is the full blend mode.
enum class MixMode : int
{
    Normal = 0,    ///< the upper one replaces the lower one (with level: crossfade)
    Additive = 1,  ///< lower + upper, clamped
    Subtract = 2,  ///< lower - upper, clamped
    Maximum = 3,
    Minimum = 4,
    Multiply = 5,
    Xor = 6,       ///< bitwise per color channel
};

inline constexpr int kBlendModes = 7;

/// Name of the blend mode for the user interface (English, like the app).
[[nodiscard]] const char* mixModeName(MixMode kind);

/**
 * The image of a renderer: a framebuffer object in window size into which the
 * renderer places its present (Composer seam R1) — including render scale and
 * post-bloom, i.e. exactly as it would stand alone in the window.
 */
class Canvas
{
public:
    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /// Compute a frame of the renderer into this canvas. Sets present target and
    /// viewport, calls `render`, then sets the present target back to the window.
    /// Needs a current GL context.
    void render(MultiEffectVisualizer& renderer, float deltaSeconds, QSize size);

    [[nodiscard]] unsigned int texture() const;
    [[nodiscard]] unsigned int framebuffer() const;
    [[nodiscard]] QSize size() const;
    [[nodiscard]] QImage image() const;

private:
    std::unique_ptr<QOpenGLFramebufferObject> m_fbo;
};

class Mixer
{
public:
    Mixer();
    ~Mixer();
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    /// Begin a new frame: ensure the size, background black.
    /// false = GL resources could not be created.
    bool begin(QSize size);
    /// Place a texture over what has been mixed so far. Level <= 0 does nothing.
    void blend(unsigned int texture, double level, MixMode kind);
    void blend(const Canvas& image, double level, MixMode kind)
    {
        blend(image.texture(), level, kind);
    }

    /// Framebuffer that holds the mixed image — while it is bound, a renderer can
    /// place the karaoke layer on top (`overlayKaraokeLayer`).
    [[nodiscard]] unsigned int framebuffer() const;
    void bind();
    [[nodiscard]] unsigned int texture() const;
    [[nodiscard]] QImage image() const;
    /// Draw the mixed image 1:1 into a framebuffer (0 = the window).
    void drawInto(unsigned int framebuffer, QSize size);

private:
    bool ensure(QSize size);
    void drawPass(unsigned int bottom, unsigned int top, double level, int kind);

    std::unique_ptr<QOpenGLShaderProgram> m_shader;
    std::unique_ptr<QOpenGLVertexArrayObject> m_vao;
    std::unique_ptr<QOpenGLBuffer> m_vbo;
    std::unique_ptr<QOpenGLFramebufferObject> m_image[2];
    int m_current = 0;
};

}  // namespace lumi::composer
