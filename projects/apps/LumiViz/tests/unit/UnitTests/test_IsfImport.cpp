/**
 ****************************************************************************************
 * @file   test_IsfImport.cpp
 * @brief  Tests for the ISF header reader of the isfFilter node (S72)
 *
 * Two levels, both on purpose:
 *   1. **Fixtures** (`asset/testdata/isf/`) — written by hand against the spec,
 *      covering every sort (filter, generator, transition, all
 *      INPUT types, .vs companions), and they ALWAYS run, even without a clone.
 *   2. **Corpus** against the real library under `../ref-2026-08-07/isf` (Vidvox,
 *      MIT) — the same design as the AvsParser corpus. If the folder is missing,
 *      the case reports that and is green; nothing foreign lies in the repo.
 *
 * CORE GUARANTEE since the decision Patrik S72 (a node of its own instead of a mapping
 * to the pixelFilter): **nothing is rejected and nothing is
 * rewritten any more.** Sort, geometry and number of image sources are
 * properties, not grounds for exclusion — exactly that is what the cases here check.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/IsfImport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <algorithm>
#include <filesystem>
#include <variant>

using lumi::isf::IsfType;
using lumi::multieffect::ChainNode;
using lumi::multieffect::IsfFilterParams;

namespace {

/// Repo root from the path of THIS file (pattern: test_FieldInventory).
[[nodiscard]] QString repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return QString::fromStdString(p.string());
}

[[nodiscard]] QString readFile(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

/// The fixtures in the repo — deterministic, license-free, always there.
[[nodiscard]] QString fixture(const QString& name)
{
    return readFile(repoRoot() + QStringLiteral("/asset/testdata/isf/") + name);
}

}  // namespace

TEST_CASE("IsfImport: filter — one image input and the code unchanged")
{
    const QString source = fixture(QStringLiteral("posterize.fs"));
    REQUIRE_MESSAGE(!source.isEmpty(), "fixture asset/testdata/isf/posterize.fs missing");

    const auto r = lumi::isf::importIsf(source, QStringLiteral("posterize"));
    REQUIRE_MESSAGE(r.ok, r.error.toStdString());

    // ONE image input => filter.
    REQUIRE(r.imageInputs.size() == 1);
    CHECK(r.imageInputs.first() == QStringLiteral("inputImage"));
    CHECK(lumi::isf::kindName(1).contains(QStringLiteral("Filter")));

    // The code is PASSED THROUGH, not translated: the ISF vocabulary stays
    // in place (the wrapper provides it), the JSON header is off.
    CHECK(r.fragCode.contains(QStringLiteral("void main")));
    CHECK(r.fragCode.contains(QStringLiteral("IMG_THIS_PIXEL(inputImage)")));
    CHECK(r.fragCode.contains(QStringLiteral("gl_FragColor")));
    CHECK_FALSE(r.fragCode.contains(QStringLiteral("\"INPUTS\"")));
    CHECK_FALSE(r.fragCode.startsWith(QStringLiteral("/*")));
    // No .vs supplied => empty, not guessed.
    CHECK(r.vertexCode.isEmpty());

    // Control with a range; origin from CREDIT + file name (ISF has no
    // title field) — license obligation S72.
    REQUIRE(r.parameter.size() == 1);
    CHECK(r.parameter.first().name == QStringLiteral("levels"));
    CHECK(r.parameter.first().type == IsfType::Float);
    CHECK(r.parameter.first().hasRange);
    CHECK(r.parameter.first().min == doctest::Approx(2.0));
    CHECK(r.parameter.first().max == doctest::Approx(30.0));
    CHECK(r.origin.name == "posterize");
    // A leading "by " from CREDIT is dropped — the panel itself puts
    // a "by" in front, otherwise it would read "by by zoidberg" (visual test S72).
    CHECK(r.origin.author == "zoidberg");
    // No license in the header — the panel shows "licence: unknown" for it;
    // there is deliberately NO additional dialog message.
    CHECK(r.origin.license.empty());
    CHECK(r.report.isEmpty());
}

TEST_CASE("IsfImport: generator and transition are ACCEPTED and not rejected")
{
    // Exactly the cases that the previous version (mapping to the pixelFilter)
    // HAD to reject. With a node of its own they are normal sorts.
    const QString gen = fixture(QStringLiteral("generator.fs"));
    REQUIRE(!gen.isEmpty());
    const auto rg = lumi::isf::importIsf(gen, QStringLiteral("generator"));
    REQUIRE_MESSAGE(rg.ok, rg.error.toStdString());
    CHECK(rg.imageInputs.isEmpty());  // zero sources = generator
    CHECK(lumi::isf::kindName(0).contains(QStringLiteral("Generator")));
    CHECK_FALSE(rg.fragCode.isEmpty());

    const QString transition = fixture(QStringLiteral("uebergang.fs"));
    REQUIRE(!transition.isEmpty());
    const auto ru = lumi::isf::importIsf(transition, QStringLiteral("uebergang"));
    REQUIRE_MESSAGE(ru.ok, ru.error.toStdString());
    REQUIRE(ru.imageInputs.size() == 2);  // two sources = transition
    CHECK(ru.imageInputs.at(0) == QStringLiteral("startImage"));
    CHECK(ru.imageInputs.at(1) == QStringLiteral("endImage"));
    CHECK(lumi::isf::kindName(2).contains(QStringLiteral("Transition")));
    // `progress` is an ordinary control, not a special case.
    const bool hasProgress =
        std::any_of(ru.parameter.begin(), ru.parameter.end(),
                    [](const lumi::isf::IsfParam& p) {
                        return p.name == QStringLiteral("progress");
                    });
    CHECK(hasProgress);

    // The report remains reserved for what the user would NOT see OTHERWISE
    // (decision Patrik S72). Sort and license are in the panel as a line
    // and a field of their own — in the dialog they would be mere noise. An ordinary
    // file without peculiarities therefore reports NOTHING AT ALL.
    CHECK(ru.report.isEmpty());
}

TEST_CASE("IsfImport: only what is no ISF at all is turned away")
{
    // No header.
    const auto rk = lumi::isf::importIsf(
        QStringLiteral("void main() { gl_FragColor = vec4(1.0); }"));
    CHECK_FALSE(rk.ok);
    CHECK(rk.error.contains(QStringLiteral("JSON header")));

    // Header present, but broken JSON.
    const auto rj = lumi::isf::importIsf(
        QStringLiteral("/*{ \"INPUTS\": [ }*/\nvoid main(){}"));
    CHECK_FALSE(rj.ok);
    CHECK(rj.error.contains(QStringLiteral("JSON")));
}

TEST_CASE("IsfImport: all INPUT types arrive with the right type")
{
    const QString source = fixture(QStringLiteral("alle_typen.fs"));
    REQUIRE(!source.isEmpty());
    const auto r = lumi::isf::importIsf(source, QStringLiteral("alle_typen"));
    REQUIRE_MESSAGE(r.ok, r.error.toStdString());

    // Two image inputs => two source rows in the panel, NOT a special case.
    REQUIRE(r.imageInputs.size() == 2);
    CHECK(r.imageInputs.at(0) == QStringLiteral("inputImage"));
    CHECK(r.imageInputs.at(1) == QStringLiteral("zweitesBild"));

    const auto search = [&r](const char* name) {
        return std::find_if(r.parameter.begin(), r.parameter.end(),
                            [name](const lumi::isf::IsfParam& p) {
                                return p.name == QLatin1String(name);
                            });
    };
    REQUIRE(search("zahl") != r.parameter.end());
    CHECK(search("zahl")->type == IsfType::Float);
    REQUIRE(search("schalter") != r.parameter.end());
    CHECK(search("schalter")->type == IsfType::Bool);
    CHECK(search("schalter")->number == doctest::Approx(1.0));
    REQUIRE(search("punkt") != r.parameter.end());
    CHECK(search("punkt")->vector[0] == doctest::Approx(0.25));
    REQUIRE(search("tonung") != r.parameter.end());
    CHECK(search("tonung")->vector[3] == doctest::Approx(1.0));
    REQUIRE(search("ausloeser") != r.parameter.end());
    CHECK(search("ausloeser")->type == IsfType::Event);

    // `long` with LABELS/VALUES becomes a plain-text dropdown (parameter tree).
    const auto mode = search("modus");
    REQUIRE(mode != r.parameter.end());
    CHECK(mode->type == IsfType::Long);
    CHECK(mode->selectionLabels.size() == 3);
    CHECK(mode->selectionLabels.at(1) == QStringLiteral("Mittel"));
    CHECK(mode->selectionValues.size() == 3);

    // Audio inputs are ordinary SAMPLERS in ISF, not controls — they
    // end up in the source list (finding S72 from the GL smoke: without their
    // sampler declaration the shader aborts with "undeclared identifier").
    REQUIRE(r.audioWaveInputs.size() == 1);
    CHECK(r.audioWaveInputs.first() == QStringLiteral("tonspur"));
    CHECK(r.audioFftInputs.isEmpty());
    CHECK_FALSE(std::any_of(r.parameter.begin(), r.parameter.end(),
                            [](const lumi::isf::IsfParam& p) {
                                return p.type == IsfType::Audio ||
                                       p.type == IsfType::AudioFft;
                            }));
    // They do NOT count toward the sort: a filter with an audio input stays a
    // filter (this fixture has two IMAGE inputs, see above).
    const auto sources = lumi::isf::asImageSources(r.imageInputs, r.audioWaveInputs,
                                                   r.audioFftInputs);
    REQUIRE(sources.size() == 3);
    CHECK(sources[2].name == "tonspur");
    CHECK(sources[2].binding == lumi::multieffect::isffilter::kSourceAudioWave);
}

TEST_CASE("IsfImport: the .vs stays a shader of its OWN")
{
    // Up to the decision S72 the vertex shader was folded into the filter
    // function — that forced rejections for everything geometric. Now it
    // is a field of its own and arrives unchanged.
    const QString fs = fixture(QStringLiteral("kanten.fs"));
    const QString vs = fixture(QStringLiteral("kanten.vs"));
    REQUIRE(!fs.isEmpty());
    REQUIRE(!vs.isEmpty());

    const auto r = lumi::isf::importIsf(fs, QStringLiteral("kanten"), vs);
    REQUIRE_MESSAGE(r.ok, r.error.toStdString());
    CHECK(r.vertexCode.contains(QStringLiteral("isf_vertShaderInit")));
    CHECK(r.vertexCode.contains(QStringLiteral("left_coord = ")));
    // The varying declarations stay where they belong: `out` in the
    // vertex, `in` in the fragment shader. Nothing is mirrored or removed.
    CHECK(r.vertexCode.contains(QStringLiteral("out vec2 left_coord;")));
    CHECK(r.fragCode.contains(QStringLiteral("in vec2 left_coord;")));

    // WITHOUT a .vs the fragment part arrives all the same (the user can also
    // write the vertex part by hand) — no abort any more.
    const auto without = lumi::isf::importIsf(fs, QStringLiteral("kanten"));
    CHECK(without.ok);
    CHECK(without.vertexCode.isEmpty());
}

TEST_CASE("IsfImport: PASSES are read and size expressions computed")
{
    // Multipass is the class of effects that is fundamentally impossible in
    // ONE pass (separable blur, bloom, auto levels). Before
    // the extension 76 of the 327 Vidvox files failed because of it.
    // Two pitfalls in one line: QString::fromUtf8 instead of QStringLiteral,
    // because the raw string contains COMMAS and a function-like macro would split them
    // into arguments — and a delimiter of our OWN, `ISF`, because
    // `"floor($HEIGHT/8)"` contains the sequence `)"` and would otherwise end the raw string
    // early.
    const QString source = QString::fromUtf8(R"ISF(/*{
    "INPUTS": [ { "NAME": "inputImage", "TYPE": "image" } ],
    "PASSES": [
        { "TARGET": "reduziert", "WIDTH": "$WIDTH/16", "HEIGHT": "floor($HEIGHT/8)",
          "FLOAT": true, "PERSISTENT": true },
        { "TARGET": "zwischen" },
        { }
    ]
}*/
void main() { gl_FragColor = IMG_THIS_PIXEL(reduziert); }
)ISF");
    const auto r = lumi::isf::importIsf(source, QStringLiteral("mehrpass"));
    REQUIRE_MESSAGE(r.ok, r.error.toStdString());
    REQUIRE(r.passes.size() == 3);
    CHECK(r.passes[0].target == "reduziert");
    CHECK(r.passes[0].floatingPoint);
    CHECK(r.passes[0].persistent);
    CHECK(r.passes[1].target == "zwischen");
    CHECK_FALSE(r.passes[1].floatingPoint);
    // The LAST pass has no target — it writes to the chain image.
    CHECK(r.passes[2].target.empty());

    // The size EXPRESSIONS are the core of it: the reduction stages of a
    // histogram depend on them.
    CHECK(lumi::isf::passSize(r.passes[0].width, 1920, 1920, 1080) == 120);
    CHECK(lumi::isf::passSize(r.passes[0].height, 1080, 1920, 1080) == 135);
    // Without an expression: full image size.
    CHECK(lumi::isf::passSize("", 1920, 1920, 1080) == 1920);
    // What does NOT work out falls back to full size — a buffer that is too large
    // computes more slowly, but correctly; a guessed one would silently deliver wrong
    // images.
    CHECK(lumi::isf::passSize("$WIDTH/0", 1920, 1920, 1080) == 1920);
    CHECK(lumi::isf::passSize("kaputt(", 1920, 1920, 1080) == 1920);
    CHECK(lumi::isf::passSize("$UNBEKANNT", 1920, 1920, 1080) == 1920);
    // Clamped at the top, so that an expression does not blow the graphics memory.
    CHECK(lumi::isf::passSize("$WIDTH*100", 1920, 1920, 1080) == 8192);
    // min/max and parentheses work as well.
    CHECK(lumi::isf::passSize("max(2, min($WIDTH, 64))", 1920, 1920, 1080) == 64);
}

TEST_CASE("IsfImport: isIsf detects the format strictly")
{
    CHECK(lumi::isf::isIsf(QStringLiteral("/*{ \"INPUTS\": [] }*/\nvoid main(){}")));
    CHECK(lumi::isf::isIsf(QStringLiteral("\n\n  /*{}*/\nvoid main(){}")));
    // An ordinary comment is not an ISF header …
    CHECK_FALSE(lumi::isf::isIsf(
        QStringLiteral("/* nur ein Kommentar */\nvoid main(){}")));
    // … and neither is broken JSON.
    CHECK_FALSE(lumi::isf::isIsf(QStringLiteral("/*{ \"A\": }*/\nvoid main(){}")));
    CHECK_FALSE(lumi::isf::isIsf(QStringLiteral("void main(){}")));
}

TEST_CASE("IsfImport: source rows get the AVS default")
{
    // AVS convention (decision Patrik S72): nothing selected = normal
    // pipeline, that is, the chain image.
    const auto q = lumi::isf::asImageSources(
        {QStringLiteral("startImage"), QStringLiteral("endImage")});
    REQUIRE(q.size() == 2);
    CHECK(q[0].name == "startImage");
    CHECK(q[0].binding == lumi::multieffect::isffilter::kSourceChain);
    CHECK(q[1].binding == lumi::multieffect::isffilter::kSourceChain);
    CHECK(lumi::isf::asImageSources({}).empty());  // Generator
}

TEST_CASE("ParamGroup: round trip with nesting and all types")
{
    using namespace lumi::multieffect;

    ParamGroup root;
    root.label = "Wurzel";
    {
        ParamValue w;
        w.key = "zahl";
        w.label = "Zahl";
        w.type = ParamType::Number;
        w.number = 0.5;
        w.min = 0.0;
        w.max = 1.0;
        w.hasRange = true;
        root.values.push_back(w);
    }
    {
        ParamValue w;
        w.key = "ja";
        w.type = ParamType::Bool;
        w.ja = true;
        root.values.push_back(w);
    }
    {
        ParamValue w;
        w.key = "modus";
        w.type = ParamType::Selection;
        w.number = 2;
        w.selectionLabels = {"Grob", "Mittel", "Fein"};
        w.selectionValues = {0, 1, 2};
        root.values.push_back(w);
    }
    {
        ParamValue w;
        w.key = "wort";
        w.type = ParamType::Text;
        w.text = "hallo";
        root.values.push_back(w);
    }
    // Nesting is included from the start (design Patrik) — which is exactly
    // why it is checked here too and not only later.
    ParamGroup below;
    below.key = "farben";
    below.label = "Farben";
    {
        ParamValue w;
        w.key = "tonung";
        w.type = ParamType::Color;
        w.vector = {{1.0, 0.5, 0.25, 1.0}};
        below.values.push_back(w);
    }
    {
        ParamValue w;
        w.key = "mitte";
        w.type = ParamType::Point2D;
        w.vector = {{0.25, 0.75, 0.0, 0.0}};
        below.values.push_back(w);
    }
    root.groups.push_back(below);

    IsfFilterParams p;
    p.fragCode = "void main() { gl_FragColor = vec4(1.0); }";
    p.parameter = root;

    ChainNode node;
    node.params = p;
    QStringList report;
    const ChainNode back =
        lumi::multieffect::nodeFromJson(lumi::multieffect::nodeToJson(node), &report);
    const auto* q = std::get_if<IsfFilterParams>(&back.params);
    REQUIRE(q != nullptr);

    REQUIRE(q->parameter.values.size() == 4);
    CHECK(q->parameter.values[0].key == "zahl");
    CHECK(q->parameter.values[0].number == doctest::Approx(0.5));
    CHECK(q->parameter.values[0].hasRange);
    CHECK(q->parameter.values[1].type == ParamType::Bool);
    CHECK(q->parameter.values[1].ja);
    CHECK(q->parameter.values[2].type == ParamType::Selection);
    CHECK(q->parameter.values[2].selectionLabels.size() == 3);
    CHECK(q->parameter.values[2].selectionLabels[1] == "Mittel");
    CHECK(q->parameter.values[3].text == "hallo");

    REQUIRE(q->parameter.groups.size() == 1);
    CHECK(q->parameter.groups[0].label == "Farben");
    REQUIRE(q->parameter.groups[0].values.size() == 2);
    CHECK(q->parameter.groups[0].values[0].vector[1] == doctest::Approx(0.5));
    CHECK(q->parameter.groups[0].values[1].vector[0] == doctest::Approx(0.25));

    // An empty store writes NO key — that is why it does not show up in the
    // field inventory, which serializes a default node.
    ChainNode emptyNode;
    emptyNode.params = IsfFilterParams{};
    CHECK_FALSE(lumi::multieffect::nodeToJson(emptyNode).contains("parameter"));
}

TEST_CASE("ParamGroup: the reader clamps broken values")
{
    using namespace lumi::multieffect;
    QJsonObject value;
    value["key"] = "x";
    value["typ"] = 99;      // does not exist
    value["zahl"] = 500.0;  // far outside
    value["min"] = 10.0;
    value["max"] = 1.0;  // reversed
    QJsonArray values;
    values.append(value);
    QJsonObject tree;
    tree["werte"] = values;
    QJsonObject o;
    o["type"] = "isfFilter";
    o["parameter"] = tree;

    QStringList report;
    const ChainNode n = lumi::multieffect::nodeFromJson(o, &report);
    const auto* q = std::get_if<IsfFilterParams>(&n.params);
    REQUIRE(q != nullptr);
    REQUIRE(q->parameter.values.size() == 1);
    const ParamValue& w = q->parameter.values[0];
    // Type clamped to the enumeration (otherwise the panel chooses an editor
    // that does not exist), limits put in order, value clamped into them.
    CHECK(static_cast<int>(w.type) <= static_cast<int>(ParamType::Selection));
    CHECK(w.min == doctest::Approx(1.0));
    CHECK(w.max == doctest::Approx(10.0));
    CHECK(w.number == doctest::Approx(10.0));
}

TEST_CASE("isfFilter: node makes the round trip incl. sources and geometry")
{
    using namespace lumi::multieffect;
    IsfFilterParams p;
    p.fragCode = "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }";
    p.vertexCode = "void main() { isf_vertShaderInit(); }";
    p.sources = {{"startImage", isffilter::kSourceChain},
                 {"endImage", isffilter::kSourceBufferBase + 2}};
    p.geometrie = 2;
    p.gridX = 128;
    p.gridY = 96;
    p.blend = 1;
    p.mixAmount = 0.5;
    p.origin.author = "Vidvox";

    ChainNode node;
    node.params = p;
    QStringList report;
    const ChainNode back =
        lumi::multieffect::nodeFromJson(lumi::multieffect::nodeToJson(node), &report);
    const auto* q = std::get_if<IsfFilterParams>(&back.params);
    REQUIRE(q != nullptr);
    CHECK(q->fragCode == p.fragCode);
    CHECK(q->vertexCode == p.vertexCode);
    REQUIRE(q->sources.size() == 2);
    CHECK(q->sources[0].name == "startImage");
    CHECK(q->sources[0].binding == isffilter::kSourceChain);
    CHECK(q->sources[1].name == "endImage");
    CHECK(q->sources[1].binding == isffilter::kSourceBufferBase + 2);
    CHECK(q->geometrie == 2);
    CHECK(q->gridX == 128);
    CHECK(q->blend == 1);
    CHECK(q->mixAmount == doctest::Approx(0.5));
    CHECK(q->origin.author == "Vidvox");

    // Clamping: geometry, grid and binding must never land outside —
    // otherwise the renderer chooses a primitive or a slot that does not exist.
    QJsonObject o;
    o["type"] = "isfFilter";
    o["geometrie"] = 99;
    o["gridX"] = 9999;
    o["gridY"] = 0;
    QJsonObject source;
    source["name"] = "x";
    source["bindung"] = 42;
    QJsonArray sources;
    sources.append(source);
    o["quellen"] = sources;
    const ChainNode k = lumi::multieffect::nodeFromJson(o, &report);
    const auto* qk = std::get_if<IsfFilterParams>(&k.params);
    REQUIRE(qk != nullptr);
    CHECK(qk->geometrie == isffilter::kGeometryMax);
    CHECK(qk->gridX == isffilter::kGridMax);
    CHECK(qk->gridY == isffilter::kGridMin);
    REQUIRE(qk->sources.size() == 1);
    CHECK(qk->sources[0].binding == isffilter::kSourceMax);
}

TEST_CASE("IsfImport: reference corpus (Vidvox ISF files)")
{
    // Pattern of the AvsParser corpus: the library lies OUTSIDE the repo
    // (`../ref-2026-08-07/isf`, MIT license). If it is missing, the case is green and says so.
    const QString dir = repoRoot() + QStringLiteral("/../ref-2026-08-07/isf/ISF");
    if (!QFileInfo(dir).isDir())
    {
        MESSAGE("ISF corpus not present (" << dir.toStdString()
                                               << ") — skipped. Clone: "
                                                  "git clone --depth 1 "
                                                  "https://github.com/Vidvox/"
                                                  "ISF-Files.git ../ref-2026-08-07/isf");
        return;
    }

    int total = 0;
    int generator = 0;
    int filter = 0;
    int transition = 0;
    int multiple = 0;
    int withVs = 0;
    QStringList errorText;
    const QFileInfoList files =
        QDir(dir).entryInfoList({QStringLiteral("*.fs")}, QDir::Files, QDir::Name);
    for (const QFileInfo& fi : files)
    {
        ++total;
        const QString content = readFile(fi.absoluteFilePath());
        const QString vsPath = fi.absolutePath() + QLatin1Char('/') +
                               fi.completeBaseName() + QStringLiteral(".vs");
        const QString vs =
            QFileInfo::exists(vsPath) ? readFile(vsPath) : QString();
        if (!vs.isEmpty()) ++withVs;

        const auto r = lumi::isf::importIsf(content, fi.completeBaseName(), vs);
        // CORE GUARANTEE: every file of the library is ACCEPTED. An error
        // here means that the header reader does not understand a real ISF file.
        if (!r.ok)
        {
            if (errorText.size() < 10)
                errorText << (fi.fileName() + QStringLiteral(": ") + r.error);
            continue;
        }
        switch (r.imageInputs.size())
        {
            case 0: ++generator; break;
            case 1: ++filter; break;
            case 2: ++transition; break;
            default: ++multiple; break;
        }
        // The header must be off, the code there.
        if (r.fragCode.isEmpty() || r.fragCode.contains(QStringLiteral("\"ISFVSN\"")))
        {
            if (errorText.size() < 10)
                errorText << (fi.fileName() + QStringLiteral(": Kopf nicht sauber getrennt"));
        }
        // An existing .vs must arrive too.
        if (!vs.isEmpty() && r.vertexCode.isEmpty())
        {
            if (errorText.size() < 10)
                errorText << (fi.fileName() + QStringLiteral(": .vs verschluckt"));
        }
    }

    MESSAGE("ISF corpus: " << total << " files accepted — " << generator
                           << " generators, " << filter << " Filter, " << transition
                           << " transitions, " << multiple << " mehrquellig; " << withVs
                           << " with a .vs companion");
    for (const QString& f : errorText) MESSAGE("  " << f.toStdString());
    CHECK(total > 0);
    CHECK(errorText.isEmpty());
}
