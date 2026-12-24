/**
 ****************************************************************************************
 * @file   test_ShaderVorlagen.cpp
 * @brief  Shader-Vorlagen (S83): jede nennt ihren Einstieg und laeuft im echten Knoten
 *
 * @details
 * Eine Vorlage, die nicht kompiliert, ist schlimmer als keine — sie ist der
 * Startpunkt, von dem aus jemand weiterschreibt. Deshalb:
 * - Store: „Empty" steht immer vorn, eigene verdraengen gleichnamige mitgelieferte.
 * - Jede Vorlage (auch „Empty") nennt den Einstieg ihres Vertrags.
 * - Jede HLSL-Vorlage uebersetzt der HlslTranspiler.
 * - Jede GLSL-Vorlage kompiliert im echten Knoten (GL-Kontext; ohne Kontext
 *   wird dieser Teil uebersprungen, wie in test_ScriptVariablesGl).
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/panels/EelScriptEditing.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ShaderTemplates.hpp"

#include <HlslTranspiler.hpp>

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <optional>
#include <string>

namespace sv = lumi::multieffect::shadertemplates;
using namespace lumi::multieffect;

namespace {

/// Schreibt eine Vorlagen-Datei von Hand (der Store schreibt nur in user/).
void write(const QString& filePath, const QString& text)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(text.toUtf8());
}

struct TestRoot
{
    QTemporaryDir dir;
    TestRoot() { sv::setRootForTesting(dir.path()); }
    ~TestRoot() { sv::setRootForTesting(QString()); }
};

/// Knoten, dessen Shader-Feld den Vorlagen-Text traegt (nullopt = kein GLSL).
std::optional<EffectParams> nodeWith(const QString& key, const std::string& code)
{
    if (key == QLatin1String("shadertoy"))
    {
        ShadertoyParams p;
        p.code = code;
        return EffectParams{p};
    }
    if (key == QLatin1String("meshwarp"))
    {
        MeshWarpParams p;
        p.code = code;
        return EffectParams{p};
    }
    if (key == QLatin1String("pixelfilter"))
    {
        PixelFilterParams p;
        p.code = code;
        return EffectParams{p};
    }
    if (key == QLatin1String("gpuparticles"))
    {
        GpuParticlesParams p;
        p.forceCode = code;
        return EffectParams{p};
    }
    if (key == QLatin1String("isffilter"))
    {
        IsfFilterParams p;
        p.fragCode = code;
        return EffectParams{p};
    }
    if (key == QLatin1String("isffilter/vs"))
    {
        IsfFilterParams p;
        p.vertexCode = code;
        return EffectParams{p};
    }
    return std::nullopt;
}

}  // namespace

TEST_CASE("ShaderTemplates: Empty stands first and names the entry point of every key")
{
    TestRoot root;
    for (const QString& key : sv::keys())
    {
        INFO(key.toStdString());
        const auto entries = sv::list(key);
        REQUIRE_FALSE(entries.empty());
        CHECK(entries.front().name == QStringLiteral("Empty"));
        CHECK(entries.front().text == sv::emptyBody(key));
        const auto* contract =
            lumi::scriptedit::shaderContract(key.section(QLatin1Char('/'), 0, 0));
        REQUIRE(contract != nullptr);
        CHECK(lumi::scriptedit::namesFunction(entries.front().text, contract->function));
    }
    CHECK(sv::list(QStringLiteral("gibtsnicht")).empty());
    CHECK(sv::emptyBody(QStringLiteral("gibtsnicht")).isEmpty());
}

TEST_CASE("ShaderTemplates: an own template displaces the bundled one of the same name")
{
    TestRoot root;
    const QString asset = QDir(root.dir.path()).filePath(QStringLiteral("asset/pixelfilter"));
    write(asset + QStringLiteral("/Grayscale.glsl"), QStringLiteral("// werk"));
    write(asset + QStringLiteral("/Posterize.glsl"), QStringLiteral("// werk"));
    write(asset + QStringLiteral("/falsch.hlsl"), QStringLiteral("// andere Endung"));

    QString filePath;
    REQUIRE(sv::save(QStringLiteral("pixelfilter"), QStringLiteral("Grayscale"),
                          QStringLiteral("// eigen"), &filePath));
    CHECK(filePath.endsWith(QStringLiteral("user/pixelfilter/Grayscale.glsl")));

    const auto e = sv::list(QStringLiteral("pixelfilter"));
    REQUIRE(e.size() == 3);  // Empty + Grayscale (eigen) + Posterize
    CHECK(e[1].name == QStringLiteral("Grayscale"));
    CHECK_FALSE(e[1].builtin);
    CHECK(e[1].text == QStringLiteral("// eigen"));
    CHECK(e[2].name == QStringLiteral("Posterize"));
    CHECK(e[2].builtin);

    // Stufen-Schluessel sind eigene Unterordner mit eigener Endung.
    REQUIRE(sv::save(QStringLiteral("milkdrop/comp"), QStringLiteral("a/b:c"),
                          QStringLiteral("shader_body { ret = 0; }"), &filePath));
    CHECK(filePath.endsWith(QStringLiteral("user/milkdrop/comp/a_b_c.hlsl")));
    CHECK_FALSE(sv::save(QStringLiteral("gibtsnicht"), QStringLiteral("x"),
                              QStringLiteral("x")));
}

TEST_CASE("ShaderTemplates: every bundled template names its entry point and HLSL compiles")
{
    int checked = 0;
    for (const QString& key : sv::keys())
    {
        REQUIRE_MESSAGE(!sv::assetDir(key).isEmpty(), "asset/shadertemplates not found");
        const auto* contract =
            lumi::scriptedit::shaderContract(key.section(QLatin1Char('/'), 0, 0));
        REQUIRE(contract != nullptr);
        for (const sv::Entry& e : sv::list(key))
        {
            INFO(key.toStdString() << " / " << e.name.toStdString());
            CHECK(lumi::scriptedit::namesFunction(e.text, contract->function));
            // Eine Vorlage darf nie wie eine ISF-Datei aussehen, wenn sie keine ist.
            CHECK_FALSE(lumi::scriptedit::isIsfFile(e.text));
            if (key.startsWith(QLatin1String("milkdrop")))
            {
                const auto r = lumi::hlsl::transpile(e.text.toStdString(),
                                                     key.endsWith(QLatin1String("warp"))
                                                         ? lumi::hlsl::ShaderKind::Warp
                                                         : lumi::hlsl::ShaderKind::Comp);
                CHECK_MESSAGE(r.ok, r.error);
            }
            if (e.filePath.isEmpty()) continue;
            ++checked;
        }
    }
    CHECK(checked >= 16);  // Schutz gegen einen Test, der still nichts prueft
}

TEST_CASE("ShaderTemplates: every GLSL template compiles in the real node")
{
    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    std::optional<QGuiApplication> app;
    if (QCoreApplication::instance() == nullptr) app.emplace(argc, argv);

    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QOpenGLContext ctx;
    ctx.setFormat(fmt);
    if (!ctx.create())
    {
        MESSAGE("No GL context possible (headless?) — test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    constexpr int kSize = 64;
    int checked = 0;
    for (const QString& key : sv::keys())
    {
        for (const sv::Entry& e : sv::list(key))
        {
            const auto params = nodeWith(key, e.text.toStdString());
            if (!params) continue;  // HLSL: oben ueber den Transpiler
            INFO(key.toStdString() << " / " << e.name.toStdString());
            ChainNode root;
            root.params = ListParams{};
            ChainNode leaf;
            leaf.params = *params;
            root.children.push_back(std::move(leaf));
            MultiEffectVisualizer vis;
            vis.setChain(std::move(root));
            vis.initialize();
            vis.resize(QSize(kSize, kSize));
            QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
            vis.render(1.0f / 60.0f);
            vis.render(1.0f / 60.0f);
            const std::uint64_t nodeId = vis.chain().children.front().nodeId;
            REQUIRE(nodeId != 0);
            const std::string errorText = vis.shadertoyError(nodeId);
            CHECK_MESSAGE(errorText.empty(), errorText);
            ++checked;
        }
    }
    CHECK(checked >= 18);  // 6 GLSL-Schluessel × (Leer + Dateien)
}
