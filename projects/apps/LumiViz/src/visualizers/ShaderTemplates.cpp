/**
 ****************************************************************************************
 * @file   ShaderVorlagen.cpp
 * @brief  Umsetzung der Shader-Vorlagen (s. ShaderVorlagen.hpp)
 ****************************************************************************************
 */

#include "visualizers/multieffect/ShaderTemplates.hpp"

#include "core/Bundled.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"  // sanitize: dieselbe Namensregel

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>

namespace lumi::multieffect::shadertemplates {
namespace {

QString& testRoot()
{
    static QString root;
    return root;
}

/**
 * Wurzel der mitgelieferten Vorlagen — neben der Exe oder im Projektordner
 * (core/Mitgeliefert.hpp, S114); einmal aufgeloest und gemerkt.
 */
QString assetRoot()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("asset"));

    static const QString kRoot = lumi::core::bundled::folder(QStringLiteral("shadertemplates"));
    return kRoot;
}

QString userRoot()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("user"));
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) return QString();
    return QDir(base).filePath(QStringLiteral("shadertemplates"));
}

bool known(const QString& key) { return keys().contains(key); }

/// Dateien eines Ordners mit der Endung des Schluessels einsammeln.
void collect(const QString& dirPath, const QString& key, bool builtin,
            std::vector<Entry>& out)
{
    if (dirPath.isEmpty()) return;
    const QDir dir(dirPath);
    const QStringList files = dir.entryList({QStringLiteral("*.") + extension(key)},
                                            QDir::Files, QDir::Name);
    for (const QString& f : files)
    {
        QFile file(dir.filePath(f));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        Entry e;
        e.name = QFileInfo(f).completeBaseName();
        e.text = QString::fromUtf8(file.readAll());
        e.filePath = file.fileName();
        e.builtin = builtin;
        out.push_back(std::move(e));
    }
}

}  // namespace

const QStringList& keys()
{
    static const QStringList kKeys = {
        QStringLiteral("shadertoy"),     QStringLiteral("meshwarp"),
        QStringLiteral("pixelfilter"),   QStringLiteral("gpuparticles"),
        QStringLiteral("isffilter"),     QStringLiteral("isffilter/vs"),
        QStringLiteral("milkdrop/warp"), QStringLiteral("milkdrop/comp"),
    };
    return kKeys;
}

QString emptyBody(const QString& key)
{
    if (key == QLatin1String("shadertoy"))
        return QStringLiteral(
            "void mainImage(out vec4 fragColor, in vec2 fragCoord)\n"
            "{\n"
            "    vec2 uv = fragCoord / iResolution.xy;\n"
            "    fragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
            "}\n");
    if (key == QLatin1String("meshwarp"))
        return QStringLiteral(
            "vec2 warp(vec2 uv)\n"
            "{\n"
            "    return uv;\n"
            "}\n");
    if (key == QLatin1String("pixelfilter"))
        return QStringLiteral(
            "vec4 farbe(vec2 uv, vec4 src)\n"
            "{\n"
            "    return src;\n"
            "}\n");
    if (key == QLatin1String("gpuparticles"))
        return QStringLiteral(
            "vec2 kraft(vec2 pos, vec2 vel, float alter)\n"
            "{\n"
            "    return vec2(0.0);\n"
            "}\n");
    // ISF: Quellen und Regler kommen ueber den Import in den Knoten, nicht
    // ueber den Code — ein frischer Knoten hat KEIN inputImage. Der Rumpf
    // benutzt deshalb nur, was der Wrapper immer bereitstellt.
    if (key == QLatin1String("isffilter"))
        return QStringLiteral(
            "void main()\n"
            "{\n"
            "    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
            "}\n");
    if (key == QLatin1String("isffilter/vs"))
        return QStringLiteral(
            "void main()\n"
            "{\n"
            "    isf_vertShaderInit();\n"
            "}\n");
    // MilkDrop: Durchreichen des aktuellen Bilds — die Vorgabe des Originals.
    if (key == QLatin1String("milkdrop/warp") || key == QLatin1String("milkdrop/comp"))
        return QStringLiteral(
            "shader_body\n"
            "{\n"
            "    ret = tex2D(sampler_main, uv).xyz;\n"
            "}\n");
    return {};
}

QString extension(const QString& key)
{
    if (key.startsWith(QLatin1String("milkdrop"))) return QStringLiteral("hlsl");
    if (key == QLatin1String("isffilter")) return QStringLiteral("fs");
    if (key == QLatin1String("isffilter/vs")) return QStringLiteral("vs");
    return QStringLiteral("glsl");
}

QString assetDir(const QString& key)
{
    const QString root = assetRoot();
    if (root.isEmpty() || !known(key)) return QString();
    return QDir(root).filePath(key);
}

QString userDir(const QString& key)
{
    const QString root = userRoot();
    if (root.isEmpty() || !known(key)) return QString();
    return QDir(root).filePath(key);
}

std::vector<Entry> list(const QString& key)
{
    std::vector<Entry> out;
    if (!known(key)) return out;

    Entry empty;
    empty.name = QStringLiteral("Empty");  // Namen englisch (Vorgabe Patrik S83)
    empty.text = emptyBody(key);
    out.push_back(std::move(empty));

    std::vector<Entry> files;
    collect(assetDir(key), key, true, files);
    std::vector<Entry> own;
    collect(userDir(key), key, false, own);
    // Eigene verdraengen gleichnamige mitgelieferte.
    for (const Entry& e : own)
        std::erase_if(files, [&](const Entry& d) { return d.name == e.name; });
    files.insert(files.end(), own.begin(), own.end());
    std::sort(files.begin(), files.end(), [](const Entry& a, const Entry& b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    out.insert(out.end(), files.begin(), files.end());
    return out;
}

bool save(const QString& key, const QString& name, const QString& text, QString* outPath)
{
    const QString dirPath = userDir(key);
    const QString clean = nodepresets::sanitize(name);
    if (dirPath.isEmpty() || clean.isEmpty()) return false;
    if (!QDir().mkpath(dirPath)) return false;
    QFile f(QDir(dirPath).filePath(clean + QLatin1Char('.') + extension(key)));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    f.write(text.toUtf8());
    if (outPath != nullptr) *outPath = f.fileName();
    return true;
}

void setRootForTesting(const QString& root) { testRoot() = root; }

}  // namespace lumi::multieffect::shadervorlagen
