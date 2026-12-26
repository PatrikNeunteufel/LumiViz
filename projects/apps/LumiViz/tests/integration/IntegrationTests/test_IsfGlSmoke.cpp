/**
 ****************************************************************************************
 * @file   test_IsfGlSmoke.cpp
 * @brief  GL smoke test of the ISF filter (S72): compiles and LINKS the
 *         program pair in a real 3.3 core context
 *
 * The wrapper test checks the TEXT. Whether the driver accepts it as well, only a
 * real context can tell — and that is exactly where the things strike that cannot
 * be seen in the text: `gl_FragColor` no longer exists in 330 core, `#define main`
 * has to expand cleanly, and a fragment shader only links if the varyings of the
 * vertex stage really match (finding S70: `filter` is reserved and only surfaced
 * at the driver).
 *
 * Two layers as with the header reader: fixtures from the repo (always run) and
 * the Vidvox corpus under `../ref-2026-08-07/isf`, if cloned.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/IsfFilterWrapper.hpp"
#include "visualizers/multieffect/IsfImport.hpp"

#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLShaderProgram>
#include <QString>
#include <QSurfaceFormat>

#include <filesystem>
#include <string>

namespace {

std::filesystem::path repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return p;
}

[[nodiscard]] QString readFile(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

/// Compiles an ISF file and links the program pair. Empty return value = all
/// good, otherwise the driver log.
[[nodiscard]] std::string linkIsf(const QString& fsContent, const QString& name,
                                   const QString& vsContent)
{
    const auto r = lumi::isf::importIsf(fsContent, name, vsContent);
    if (!r.ok) return "Import: " + r.error.toStdString();

    const auto sources = lumi::isf::asImageSources(r.imageInputs, r.audioWaveInputs, r.audioFftInputs);
    const auto parameter = lumi::isf::asParamGroup(r.parameter);
    const std::string vert =
        lumi::isffilter::wrapVertex(r.vertexCode.toStdString(), parameter);
    const std::string frag = lumi::isffilter::wrapFragment(
        r.fragCode.toStdString(), sources, parameter, r.passes);

    QOpenGLShaderProgram program;
    if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex, vert.c_str()))
        return "Vertex: " + program.log().toStdString();
    if (!program.addShaderFromSourceCode(QOpenGLShader::Fragment, frag.c_str()))
        return "Fragment: " + program.log().toStdString();
    if (!program.link()) return "Link: " + program.log().toStdString();
    return {};
}

}  // namespace

TEST_CASE("IsfGlSmoke: the prelude links in the 3.3 core context")
{
    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    QGuiApplication app(argc, argv);

    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);

    QOpenGLContext ctx;
    ctx.setFormat(fmt);
    if (!ctx.create())
    {
        MESSAGE("No GL context possible (headless?) — smoke test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    // (1) Empty node — a freshly inserted one must link, otherwise the user
    //     would have an error in the panel right away.
    {
        QOpenGLShaderProgram empty;
        CHECK(empty.addShaderFromSourceCode(
            QOpenGLShader::Vertex, lumi::isffilter::wrapVertex("", {}).c_str()));
        CHECK(empty.addShaderFromSourceCode(
            QOpenGLShader::Fragment,
            lumi::isffilter::wrapFragment("", {}, {}).c_str()));
        CHECK_MESSAGE(empty.link(), empty.log().toStdString());
    }

    // (2) The starter shader of the node.
    {
        const std::vector<lumi::multieffect::IsfImageSource> q = {
            {"inputImage", lumi::multieffect::isffilter::kSourceChain}};
        QOpenGLShaderProgram st;
        CHECK(st.addShaderFromSourceCode(
            QOpenGLShader::Vertex, lumi::isffilter::wrapVertex("", {}).c_str()));
        CHECK(st.addShaderFromSourceCode(
            QOpenGLShader::Fragment,
            lumi::isffilter::wrapFragment(lumi::isffilter::starterFragment(), q, {})
                .c_str()));
        CHECK_MESSAGE(st.link(), st.log().toStdString());
    }

    // (3) The fixtures — one of each kind, incl. .vs companions.
    const QString fixDir =
        QString::fromStdString((repoRoot() / "asset" / "testdata" / "isf").string());
    for (const char* name : {"posterize", "generator", "uebergang", "alle_typen"})
    {
        const QString fs = readFile(fixDir + QStringLiteral("/") +
                                     QLatin1String(name) + QStringLiteral(".fs"));
        REQUIRE_MESSAGE(!fs.isEmpty(), name);
        const std::string log = linkIsf(fs, QLatin1String(name), {});
        CHECK_MESSAGE(log.empty(), name, ": ", log);
    }
    {
        const QString fs = readFile(fixDir + QStringLiteral("/kanten.fs"));
        const QString vs = readFile(fixDir + QStringLiteral("/kanten.vs"));
        REQUIRE(!fs.isEmpty());
        REQUIRE(!vs.isEmpty());
        // The .vs stays a stage of its OWN — this shows whether the varyings
        // between the two stages really match.
        const std::string log = linkIsf(fs, QStringLiteral("kanten"), vs);
        CHECK_MESSAGE(log.empty(), "edges: ", log);
    }

    ctx.doneCurrent();
}

TEST_CASE("IsfGlSmoke: reference corpus links (Vidvox ISF files)")
{
    const std::filesystem::path dir = repoRoot() / ".." / "ref-2026-08-07" / "isf" / "ISF";
    if (!std::filesystem::is_directory(dir))
    {
        MESSAGE("ISF corpus not present — skipped.");
        return;
    }

    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    QGuiApplication app(argc, argv);

    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    QOpenGLContext ctx;
    ctx.setFormat(fmt);
    if (!ctx.create())
    {
        MESSAGE("No GL context possible (headless?) — smoke test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    int total = 0;
    int ok = 0;
    std::vector<std::string> errorText;
    for (const auto& e : std::filesystem::directory_iterator(dir))
    {
        if (!e.is_regular_file() || e.path().extension() != ".fs") continue;
        ++total;
        const QString fs =
            readFile(QString::fromStdString(e.path().string()));
        std::filesystem::path vsPath = e.path();
        vsPath.replace_extension(".vs");
        const QString vs = std::filesystem::exists(vsPath)
                               ? readFile(QString::fromStdString(vsPath.string()))
                               : QString();
        const std::string log =
            linkIsf(fs, QString::fromStdString(e.path().stem().string()), vs);
        if (log.empty())
        {
            ++ok;
        }
        else if (errorText.size() < 12)
        {
            errorText.push_back(e.path().filename().string() + ": " + log.substr(0, 220));
        }
    }
    MESSAGE("ISF-GL-Smoke: ", ok, " of ", total, " files compiled and linked");
    for (const auto& f : errorText) MESSAGE("  ", f);
    CHECK(total > 0);
    // No claim of 100 %, but a SHARP lower limit: with the multipass extension
    // (S72) the rate rose from 251 to 321 of 327 (98 %).
    // The remaining ones need things we do not have —
    // `cursorImage` (VDMX mouse cursor) — or have GLSL dialect errors of their
    // own (`uint` against `int`). 95 % catches a regression without
    // making a dishonest claim of completeness.
    CHECK(ok * 100 / total >= 95);
    ctx.doneCurrent();
}
