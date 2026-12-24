/**
 * @file Mischer.hpp
 * @brief Composer: fertige Bilder mehrerer Renderer zu einem Bild mischen
 *        (docs/ui/Composer_Konzept.md §5, Stufe C1a)
 *
 * Der Composer laesst je laufendem Clip einen eigenen Renderer laufen. Jeder
 * legt sein fertiges Bild in eine `Leinwand`; der `Mischer` fuehrt die
 * Leinwaende von unten nach oben zusammen — jede mit ihrem Pegel (0…1) und
 * ihrer Mischart. Der Grund ist Schwarz.
 *
 * Eigener Code des Composers: beruehrt keinen bestehenden Renderweg. Vom
 * Renderer braucht er nur die Composer-Naehte R1 (Present-Ziel) und R2
 * (Karaoke-Ebene auslassen / einmal auflegen).
 *
 * Rueckbau (Konzept §12): Verzeichnisse `include/composer`, `src/composer`
 * loeschen, die Zeile in `src/Source.cmake` nehmen.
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

/// Wie ein Clip auf das trifft, was unter ihm liegt. Jede Art nimmt einen
/// Pegel: `ergebnis = mix(unten, art(unten, oben), pegel)` — Pegel 0 laesst
/// das Untere stehen, Pegel 1 ist die volle Mischart.
enum class MixMode : int
{
    Normal = 0,    ///< das Obere ersetzt das Untere (mit Pegel: ueberblenden)
    Additive = 1,  ///< unten + oben, begrenzt
    Subtract = 2,  ///< unten - oben, begrenzt
    Maximum = 3,
    Minimum = 4,
    Multiply = 5,
    Xor = 6,       ///< je Farbkanal bitweise
};

inline constexpr int kBlendModes = 7;

/// Name der Mischart fuer die Oberflaeche (englisch, wie die App).
[[nodiscard]] const char* mixModeName(MixMode art);

/**
 * Das Bild eines Renderers: ein Framebuffer-Objekt in Fenstergroesse, in das
 * der Renderer seinen Present legt (Composer-Naht R1) — samt Render Scale und
 * Post-Bloom, also genau so, wie er allein am Fenster stuende.
 */
class Canvas
{
public:
    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /// Ein Bild des Renderers in diese Leinwand rechnen. Setzt Present-Ziel
    /// und Viewport, ruft `render`, stellt das Present-Ziel danach wieder auf
    /// das Fenster. Braucht einen aktuellen GL-Kontext.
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

    /// Neues Bild beginnen: Groesse sicherstellen, Grund schwarz.
    /// false = GL-Mittel liessen sich nicht anlegen.
    bool begin(QSize size);
    /// Eine Textur ueber das bisher Gemischte legen. Pegel <= 0 tut nichts.
    void blend(unsigned int texture, double level, MixMode art);
    void blend(const Canvas& image, double level, MixMode art)
    {
        blend(image.texture(), level, art);
    }

    /// Framebuffer, der das Gemischte haelt — gebunden kann ein Renderer die
    /// Karaoke-Ebene darueberlegen (`legeKaraokeEbeneAuf`).
    [[nodiscard]] unsigned int framebuffer() const;
    void bind();
    [[nodiscard]] unsigned int texture() const;
    [[nodiscard]] QImage image() const;
    /// Das Gemischte 1:1 in einen Framebuffer zeichnen (0 = das Fenster).
    void drawInto(unsigned int framebuffer, QSize size);

private:
    bool ensure(QSize size);
    void drawPass(unsigned int bottom, unsigned int top, double level, int art);

    std::unique_ptr<QOpenGLShaderProgram> m_shader;
    std::unique_ptr<QOpenGLVertexArrayObject> m_vao;
    std::unique_ptr<QOpenGLBuffer> m_vbo;
    std::unique_ptr<QOpenGLFramebufferObject> m_image[2];
    int m_current = 0;
};

}  // namespace lumi::composer
