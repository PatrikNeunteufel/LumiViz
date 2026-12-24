/**
 ****************************************************************************************
 * @file   test_IsfImport.cpp
 * @brief  Tests fuer den ISF-Kopf-Leser des isfFilter-Knotens (S72)
 *
 * Zwei Ebenen, absichtlich beide:
 *   1. **Fixtures** (`asset/testdata/isf/`) — von Hand gegen die Spec
 *      geschrieben, decken jede Sorte ab (Filter, Generator, Uebergang, alle
 *      INPUT-Typen, .vs-Begleiter) und laufen IMMER, auch ohne Klon.
 *   2. **Korpus** gegen die echte Bibliothek unter `../ref/isf` (Vidvox,
 *      MIT) — dieselbe Bauart wie der AvsParser-Korpus. Fehlt der Ordner,
 *      meldet der Fall das und ist gruen; nichts Fremdes liegt im Repo.
 *
 * KERNZUSAGE seit dem Entscheid Patrik S72 (eigener Knoten statt Abbildung
 * auf den pixelFilter): **es wird nichts mehr abgelehnt und nichts mehr
 * umgeschrieben.** Sorte, Geometrie und Zahl der Bildquellen sind
 * Eigenschaften, keine Ausschlussgruende — genau das pruefen die Faelle hier.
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

/// Repo-Wurzel aus dem Pfad DIESER Datei (Muster: test_FieldInventory).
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

/// Die Fixtures im Repo — deterministisch, lizenzfrei, immer da.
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

    // EIN Bild-Eingang => Filter.
    REQUIRE(r.imageInputs.size() == 1);
    CHECK(r.imageInputs.first() == QStringLiteral("inputImage"));
    CHECK(lumi::isf::kindName(1).contains(QStringLiteral("Filter")));

    // Der Code wird DURCHGEREICHT, nicht uebersetzt: das ISF-Vokabular bleibt
    // stehen (der Wrapper stellt es bereit), der JSON-Kopf ist ab.
    CHECK(r.fragCode.contains(QStringLiteral("void main")));
    CHECK(r.fragCode.contains(QStringLiteral("IMG_THIS_PIXEL(inputImage)")));
    CHECK(r.fragCode.contains(QStringLiteral("gl_FragColor")));
    CHECK_FALSE(r.fragCode.contains(QStringLiteral("\"INPUTS\"")));
    CHECK_FALSE(r.fragCode.startsWith(QStringLiteral("/*")));
    // Kein .vs mitgegeben => leer, nicht etwa geraten.
    CHECK(r.vertexCode.isEmpty());

    // Regler mit Bereich; Herkunft aus CREDIT + Dateiname (ISF hat kein
    // Titelfeld) — Lizenz-Pflicht S72.
    REQUIRE(r.parameter.size() == 1);
    CHECK(r.parameter.first().name == QStringLiteral("levels"));
    CHECK(r.parameter.first().type == IsfType::Float);
    CHECK(r.parameter.first().hasRange);
    CHECK(r.parameter.first().min == doctest::Approx(2.0));
    CHECK(r.parameter.first().max == doctest::Approx(30.0));
    CHECK(r.origin.name == "posterize");
    // Ein fuehrendes "by " aus CREDIT faellt weg — das Panel setzt selbst
    // ein "von" davor, sonst laese sich "von by zoidberg" (Sichttest S72).
    CHECK(r.origin.author == "zoidberg");
    // Keine Lizenz im Kopf — das Panel zeigt dafuer „Lizenz: unbekannt";
    // eine zusaetzliche Dialog-Meldung gibt es bewusst NICHT.
    CHECK(r.origin.license.empty());
    CHECK(r.report.isEmpty());
}

TEST_CASE("IsfImport: generator and transition are ACCEPTED and not rejected")
{
    // Genau die Faelle, die die Vorfassung (Abbildung auf den pixelFilter)
    // zurueckweisen MUSSTE. Mit eigenem Knoten sind sie normale Sorten.
    const QString gen = fixture(QStringLiteral("generator.fs"));
    REQUIRE(!gen.isEmpty());
    const auto rg = lumi::isf::importIsf(gen, QStringLiteral("generator"));
    REQUIRE_MESSAGE(rg.ok, rg.error.toStdString());
    CHECK(rg.imageInputs.isEmpty());  // null Quellen = Generator
    CHECK(lumi::isf::kindName(0).contains(QStringLiteral("Generator")));
    CHECK_FALSE(rg.fragCode.isEmpty());

    const QString transition = fixture(QStringLiteral("uebergang.fs"));
    REQUIRE(!transition.isEmpty());
    const auto ru = lumi::isf::importIsf(transition, QStringLiteral("uebergang"));
    REQUIRE_MESSAGE(ru.ok, ru.error.toStdString());
    REQUIRE(ru.imageInputs.size() == 2);  // zwei Quellen = Uebergang
    CHECK(ru.imageInputs.at(0) == QStringLiteral("startImage"));
    CHECK(ru.imageInputs.at(1) == QStringLiteral("endImage"));
    CHECK(lumi::isf::kindName(2).contains(QStringLiteral("Transition")));
    // `progress` ist ein gewoehnlicher Regler, kein Sonderfall.
    const bool hasProgress =
        std::any_of(ru.parameter.begin(), ru.parameter.end(),
                    [](const lumi::isf::IsfParam& p) {
                        return p.name == QStringLiteral("progress");
                    });
    CHECK(hasProgress);

    // Der Report bleibt dem vorbehalten, was der Nutzer SONST nicht sieht
    // (Entscheid Patrik S72). Sorte und Lizenz stehen im Panel als eigene
    // Zeile bzw. Feld — im Dialog waeren sie nur Laerm. Eine gewoehnliche
    // Datei ohne Besonderheit meldet deshalb GAR NICHTS.
    CHECK(ru.report.isEmpty());
}

TEST_CASE("IsfImport: only what is no ISF at all is turned away")
{
    // Kein Kopf.
    const auto rk = lumi::isf::importIsf(
        QStringLiteral("void main() { gl_FragColor = vec4(1.0); }"));
    CHECK_FALSE(rk.ok);
    CHECK(rk.error.contains(QStringLiteral("JSON header")));

    // Kopf da, aber kaputtes JSON.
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

    // Zwei Bild-Eingaenge => zwei Quell-Zeilen im Panel, KEIN Sonderfall.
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

    // `long` mit LABELS/VALUES wird ein Klartext-Dropdown (Parameter-Baum).
    const auto mode = search("modus");
    REQUIRE(mode != r.parameter.end());
    CHECK(mode->type == IsfType::Long);
    CHECK(mode->selectionLabels.size() == 3);
    CHECK(mode->selectionLabels.at(1) == QStringLiteral("Mittel"));
    CHECK(mode->selectionValues.size() == 3);

    // Audio-Inputs sind in ISF gewoehnliche SAMPLER, keine Regler — sie
    // landen in der Quellen-Liste (Befund S72 aus dem GL-Smoke: ohne ihre
    // Sampler-Deklaration bricht der Shader mit "undeclared identifier" ab).
    REQUIRE(r.audioWaveInputs.size() == 1);
    CHECK(r.audioWaveInputs.first() == QStringLiteral("tonspur"));
    CHECK(r.audioFftInputs.isEmpty());
    CHECK_FALSE(std::any_of(r.parameter.begin(), r.parameter.end(),
                            [](const lumi::isf::IsfParam& p) {
                                return p.type == IsfType::Audio ||
                                       p.type == IsfType::AudioFft;
                            }));
    // Sie zaehlen NICHT zur Sorte: ein Filter mit Audio-Eingang bleibt ein
    // Filter (zwei BILD-Eingaenge hat diese Fixture, s. oben).
    const auto sources = lumi::isf::asImageSources(r.imageInputs, r.audioWaveInputs,
                                                   r.audioFftInputs);
    REQUIRE(sources.size() == 3);
    CHECK(sources[2].name == "tonspur");
    CHECK(sources[2].binding == lumi::multieffect::isffilter::kSourceAudioWave);
}

TEST_CASE("IsfImport: the .vs stays a shader of its OWN")
{
    // Bis zum Entscheid S72 wurde der Vertex-Shader in die Filterfunktion
    // gefaltet — das erzwang Ablehnungen fuer alles Geometrische. Jetzt ist
    // er ein eigenes Feld und kommt unveraendert an.
    const QString fs = fixture(QStringLiteral("kanten.fs"));
    const QString vs = fixture(QStringLiteral("kanten.vs"));
    REQUIRE(!fs.isEmpty());
    REQUIRE(!vs.isEmpty());

    const auto r = lumi::isf::importIsf(fs, QStringLiteral("kanten"), vs);
    REQUIRE_MESSAGE(r.ok, r.error.toStdString());
    CHECK(r.vertexCode.contains(QStringLiteral("isf_vertShaderInit")));
    CHECK(r.vertexCode.contains(QStringLiteral("left_coord = ")));
    // Die Varying-Deklarationen bleiben, wo sie hingehoeren: `out` im
    // Vertex-, `in` im Fragment-Shader. Nichts wird gespiegelt oder entfernt.
    CHECK(r.vertexCode.contains(QStringLiteral("out vec2 left_coord;")));
    CHECK(r.fragCode.contains(QStringLiteral("in vec2 left_coord;")));

    // OHNE .vs kommt der Fragment-Teil trotzdem an (der Nutzer kann den
    // Vertex-Teil auch von Hand schreiben) — kein Abbruch mehr.
    const auto without = lumi::isf::importIsf(fs, QStringLiteral("kanten"));
    CHECK(without.ok);
    CHECK(without.vertexCode.isEmpty());
}

TEST_CASE("IsfImport: PASSES are read and size expressions computed")
{
    // Multipass ist die Klasse von Effekten, die in EINEM Durchgang
    // grundsaetzlich nicht geht (separabler Blur, Bloom, Auto-Levels). Vor
    // dem Ausbau scheiterten daran 76 der 327 Vidvox-Dateien.
    // Zwei Fallstricke in einer Zeile: QString::fromUtf8 statt QStringLiteral,
    // weil der Rohstring KOMMAS enthaelt und ein funktionsaehnliches Makro sie
    // zu Argumenten zerlegte — und ein EIGENER Begrenzer `ISF`, weil
    // `"floor($HEIGHT/8)"` die Sequenz `)"` enthaelt und den Rohstring sonst
    // vorzeitig beendet.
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
    // Der LETZTE Durchgang hat kein Ziel — er schreibt aufs Kettenbild.
    CHECK(r.passes[2].target.empty());

    // Die Groessen-AUSDRUECKE sind der Kern: daran haengen die
    // Reduktionsstufen eines Histogramms.
    CHECK(lumi::isf::passSize(r.passes[0].width, 1920, 1920, 1080) == 120);
    CHECK(lumi::isf::passSize(r.passes[0].height, 1080, 1920, 1080) == 135);
    // Ohne Ausdruck: volle Bildgroesse.
    CHECK(lumi::isf::passSize("", 1920, 1920, 1080) == 1920);
    // Was NICHT aufgeht, faellt auf Vollbild zurueck — ein zu grosser Puffer
    // rechnet langsamer, aber richtig; ein geratener lieferte stumm falsche
    // Bilder.
    CHECK(lumi::isf::passSize("$WIDTH/0", 1920, 1920, 1080) == 1920);
    CHECK(lumi::isf::passSize("kaputt(", 1920, 1920, 1080) == 1920);
    CHECK(lumi::isf::passSize("$UNBEKANNT", 1920, 1920, 1080) == 1920);
    // Nach oben geklemmt, damit ein Ausdruck nicht den Grafikspeicher sprengt.
    CHECK(lumi::isf::passSize("$WIDTH*100", 1920, 1920, 1080) == 8192);
    // min/max und Klammern gehen ebenfalls.
    CHECK(lumi::isf::passSize("max(2, min($WIDTH, 64))", 1920, 1920, 1080) == 64);
}

TEST_CASE("IsfImport: isIsf detects the format strictly")
{
    CHECK(lumi::isf::isIsf(QStringLiteral("/*{ \"INPUTS\": [] }*/\nvoid main(){}")));
    CHECK(lumi::isf::isIsf(QStringLiteral("\n\n  /*{}*/\nvoid main(){}")));
    // Ein gewoehnlicher Kommentar ist kein ISF-Kopf …
    CHECK_FALSE(lumi::isf::isIsf(
        QStringLiteral("/* nur ein Kommentar */\nvoid main(){}")));
    // … und kaputtes JSON auch nicht.
    CHECK_FALSE(lumi::isf::isIsf(QStringLiteral("/*{ \"A\": }*/\nvoid main(){}")));
    CHECK_FALSE(lumi::isf::isIsf(QStringLiteral("void main(){}")));
}

TEST_CASE("IsfImport: source rows get the AVS default")
{
    // AVS-Konvention (Entscheid Patrik S72): nichts ausgewaehlt = normale
    // Pipeline, also das Ketten-Bild.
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
    // Verschachtelung ist von Anfang an dabei (Entwurf Patrik) — genau
    // deshalb wird sie hier auch geprueft und nicht erst spaeter.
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

    // Leere Ablage schreibt KEINEN Schluessel — deshalb taucht sie im
    // Feld-Inventar nicht auf, das einen Vorgabe-Knoten serialisiert.
    ChainNode emptyNode;
    emptyNode.params = IsfFilterParams{};
    CHECK_FALSE(lumi::multieffect::nodeToJson(emptyNode).contains("parameter"));
}

TEST_CASE("ParamGroup: the reader clamps broken values")
{
    using namespace lumi::multieffect;
    QJsonObject value;
    value["key"] = "x";
    value["typ"] = 99;      // gibt es nicht
    value["zahl"] = 500.0;  // weit ausserhalb
    value["min"] = 10.0;
    value["max"] = 1.0;  // verdreht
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
    // Typ auf die Aufzaehlung geklemmt (sonst waehlt das Panel einen Editor,
    // den es nicht gibt), Grenzen entdreht, Wert hineingeklemmt.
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

    // Klemmen: Geometrie, Gitter und Bindung duerfen nie ausserhalb landen —
    // der Renderer waehlt sonst eine Bauart oder einen Slot, den es nicht gibt.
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
    // Muster des AvsParser-Korpus: die Bibliothek liegt AUSSERHALB des Repos
    // (`../ref/isf`, MIT-Lizenz). Fehlt sie, ist der Fall gruen und sagt das.
    const QString dir = repoRoot() + QStringLiteral("/../ref/isf/ISF");
    if (!QFileInfo(dir).isDir())
    {
        MESSAGE("ISF corpus not present (" << dir.toStdString()
                                               << ") — skipped. Clone: "
                                                  "git clone --depth 1 "
                                                  "https://github.com/Vidvox/"
                                                  "ISF-Files.git ../ref/isf");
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
        // KERNZUSAGE: jede Datei der Bibliothek wird ANGENOMMEN. Ein Fehler
        // hier heisst, dass der Kopf-Leser eine echte ISF-Datei nicht versteht.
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
        // Der Kopf muss ab sein, der Code da.
        if (r.fragCode.isEmpty() || r.fragCode.contains(QStringLiteral("\"ISFVSN\"")))
        {
            if (errorText.size() < 10)
                errorText << (fi.fileName() + QStringLiteral(": Kopf nicht sauber getrennt"));
        }
        // Ein vorhandener .vs muss auch ankommen.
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
