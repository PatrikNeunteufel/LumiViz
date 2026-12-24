/**
 ****************************************************************************************
 * @file   test_ManualExamples.cpp
 * @brief  Checker: the script examples of the user manual
 *
 * @details
 * Session 92 (decision Patrik a). In S90 and in S91 the manual each time contained one
 * script example that had never been run, or whose effect no
 * test checked — noticed only before the commit, by hand. This test turns that
 * into a rule, in two stages:
 *
 * 1. **Translate:** every piece of code in the manual that looks like a script
 *    (assignment and semicolon — inline code and code blocks) goes
 *    through the EEL transpiler. A syntax error makes the test fail.
 * 2. **Classify:** every example is in the list below — either as
 *    **evidenced** (it runs verbatim in the named test file; this is
 *    looked up) or explicitly as **translated only** (with a reason).
 *
 * A new example without an entry makes the test fail and names the
 * line in the manual; so does an entry that no longer exists in the manual.
 *
 * Limit: "evidenced" means that the example RUNS in a test — whether its
 * checks match what the sentence in the manual claims, this test does
 * not see. Only the syntax is translated; a mistyped variable name is a
 * new variable in EEL and is noticed only in an evidencing test.
 ****************************************************************************************
 */

#include <doctest.h>

#include <EelTranspiler.hpp>

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace
{
enum class Kind
{
    Verified,         ///< runs verbatim in the named test file
    CompiledOnly   ///< only the syntax is checked — the reason is given
};

struct Entry
{
    const char* code;  ///< the example, whitespace reduced to one space each
    Kind kind;
    const char* where;    ///< Evidenced: test file · CompiledOnly: why not more
};

// The list. Order as in the manual.
const Entry kExamples[] = {
    // §11 Lyrics — fields Line and Word
    {"yshift = -6 - rand(8);", Kind::Verified, "test_FieldControlGl.cpp"},
    {"halign = line % 3;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"yshift = -6 - word;", Kind::Verified, "test_FieldControlGl.cpp"},
    // §11 Lyrics — advancing unsynchronized text by script
    {"linetrigger = 1;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"wordtrigger = 1;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"linetrigger = b;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"n = 0;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"n = n + b; linetrigger = if(b, equal(n % 4, 0), 0);", Kind::Verified,
     "test_FieldControlGl.cpp"},
    {"wordtrigger = b;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"wordtrigger = if(below(word, wordcount), b, 0);", Kind::Verified, "test_FieldControlGl.cpp"},
    // §11 Lyrics — pulse on the beat
    {"ref = fontheight; p = 0;", Kind::Verified, "test_FieldControlGl.cpp"},
    {"p = if(b, 1, p * 0.93); fontheight = ref * (1 + p);", Kind::Verified,
     "test_FieldControlGl.cpp"},
    // §11 Lyrics Trail — field Line
    {"xshift = rand(21) - 10; yshift = -6 - rand(8);", Kind::Verified, "test_FieldControlGl.cpp"},
    {"blendstrength = if(line % 2, 100, 50);", Kind::Verified, "test_FieldControlGl.cpp"},
    // §11 Shape — the controls from Beat and Frame, the field Point
    {"harmonics = 3;", Kind::Verified, "test_ShapeNodes.cpp"},
    {"harmonics = harmonics + (64 - harmonics) * 0.06;", Kind::Verified, "test_ShapeNodes.cpp"},
    {"r = 1 + v * 0.35; x = x * r; y = y * r;", Kind::Verified, "test_ShapeNodes.cpp"},
    {"skip = above(i, 0.5);", Kind::Verified, "test_ShapeNodes.cpp"},
    // §11 XY Scope — gain in time with the music, the field Point
    {"gain = 2.5;", Kind::Verified, "test_XyScopeNode.cpp"},
    {"gain = gain + (1 - gain) * 0.12;", Kind::Verified, "test_XyScopeNode.cpp"},
    {"y = x; x = i * 2 - 1;", Kind::Verified, "test_XyScopeNode.cpp"},
    // Song field: a pattern with freely invented variables, no effect to check
    {"farbe = rand(6); zaehler = 0;", Kind::CompiledOnly,
     "Muster fuer das Song-Feld mit eigenen Variablen — zeigt nur die Schreibweise"},
    // MilkDrop node, drift: four one-liners for the frame field
    {"drift_dir = time * 0.5;", Kind::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_ang = 1.5708 + bass_att * 0.8;", Kind::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_rad = if(above(bass, 1.3), 3, 0.5);", Kind::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_cx = 0.5 + 0.3 * sin(time);", Kind::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    // Host Switcher
    {"nextgroup = above(beatcount, 31);", Kind::CompiledOnly,
     "Host Switcher: nextgroup ist getestet, dieses Beispiel woertlich nicht (offen)"},
};

/// Folder of the app (`projects/apps/LumiViz`) — upward from the source code of this test.
std::filesystem::path appFolder()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 8 && p.has_parent_path(); ++i)
    {
        p = p.parent_path();
        if (std::filesystem::exists(p / "docs" / "Benutzerhandbuch.md")) return p;
    }
    return {};
}

QString read(const std::filesystem::path& file)
{
    QFile f(QString::fromStdWString(file.wstring()));
    if (!f.open(QIODevice::ReadOnly)) return QString();
    QString text = QString::fromUtf8(f.readAll());
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    return text;
}

struct FoundItem
{
    int row = 0;
    QString code;
};

/// Does the piece look like a script? An assignment and a semicolon.
bool isScript(const QString& code)
{
    static const QRegularExpression assignment(QStringLiteral("[A-Za-z_0-9\\)\\]]\\s*=[^=]"));
    return code.contains(QLatin1Char(';')) && assignment.match(code).hasMatch();
}

/// The script examples of a Markdown text: code blocks line by line (a
/// prefix such as "Song:" and a `//` comment are dropped), inline code also
/// across ONE line break (wrapped running text).
std::vector<FoundItem> collect(QString text)
{
    std::vector<FoundItem> findings;
    const auto lineAt = [](const QString& t, qsizetype pos) {
        return static_cast<int>(t.left(pos).count(QLatin1Char('\n'))) + 1;
    };
    static const QRegularExpression block(QStringLiteral("```[^\\n]*\\n(.*?)```"),
                                          QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression prefix(QStringLiteral("^\\s*[A-Za-z]+:\\s+"));
    static const QRegularExpression comment(QStringLiteral("\\s*//.*$"));
    for (QRegularExpressionMatch m = block.match(text); m.hasMatch(); m = block.match(text))
    {
        const int first = lineAt(text, m.capturedStart(1));
        const QStringList rows = m.captured(1).split(QLatin1Char('\n'));
        for (int i = 0; i < rows.size(); ++i)
        {
            QString code = rows.at(i);
            code.remove(prefix);
            code.remove(comment);
            code = code.simplified();
            if (isScript(code)) findings.push_back({first + i, code});
        }
        // take the block out, keep the number of lines
        text.replace(m.capturedStart(0), m.capturedLength(0),
                     QString(m.captured(0).count(QLatin1Char('\n')), QLatin1Char('\n')));
    }
    static const QRegularExpression inlineCode(QStringLiteral("`([^`\\n]+(?:\\n[^`\\n]+)?)`"));
    QRegularExpressionMatchIterator it = inlineCode.globalMatch(text);
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        const QString code = m.captured(1).simplified();
        if (isScript(code)) findings.push_back({lineAt(text, m.capturedStart(0)), code});
    }
    return findings;
}
}  // namespace

TEST_CASE("Manual examples S92: the collector finds inline code and blocks and nothing else")
{
    const QString probe = QStringLiteral(
        "Text mit `a = 1;` und ohne Skript `Name` oder `x == 1;`.\n"
        "Umbrochen: `b = if(c,\n1, 2);` fertig.\n"
        "\n"
        "```\n"
        "Song:   d = 3; e = 4;   // Kommentar\n"
        "kein Skript hier\n"
        "```\n"
        "Danach `f = 5;`.\n");
    const std::vector<FoundItem> f = collect(probe);
    REQUIRE(f.size() == 4);
    // blocks first, then inline — each with its line in the text
    CHECK(f[0].code == QStringLiteral("d = 3; e = 4;"));
    CHECK(f[0].row == 6);  // the wrapped inline code before it takes up two lines
    CHECK(f[1].code == QStringLiteral("a = 1;"));
    CHECK(f[1].row == 1);
    CHECK(f[2].code == QStringLiteral("b = if(c, 1, 2);"));
    CHECK(f[2].row == 2);
    CHECK(f[3].code == QStringLiteral("f = 5;"));
    CHECK(f[3].row == 9);  // the removed block leaves the number of lines as it is
}

TEST_CASE("Manual examples S92: every script example compiles and is classified")
{
    const std::filesystem::path app = appFolder();
    REQUIRE_MESSAGE(!app.empty(), "docs/Benutzerhandbuch.md not found");
    const QString manual = read(app / "docs" / "Benutzerhandbuch.md");
    REQUIRE_FALSE(manual.isEmpty());
    const std::vector<FoundItem> findings = collect(manual);
    // Counter-check against a silent collector: there are clearly more than a handful
    REQUIRE(findings.size() >= 15);

    std::map<QString, const Entry*> list;
    for (const Entry& e : kExamples) list[QString::fromUtf8(e.code)] = &e;
    REQUIRE(list.size() == std::size(kExamples));  // no example twice in the list

    // --- stages 1 and 2: translate, classify
    std::map<QString, int> seen;
    for (const FoundItem& f : findings)
    {
        const std::string code = f.code.toStdString();
        CAPTURE(f.row);
        CAPTURE(code);
        ++seen[f.code];
        const auto avs = lumi::eel::transpile(code, lumi::eel::Dialect::Avs);
        const auto milk = lumi::eel::transpile(code, lumi::eel::Dialect::Milkdrop);
        CHECK_MESSAGE((avs.ok || milk.ok),
                      "Benutzerhandbuch.md:" << f.row << " does not compile: " << avs.error);
        CHECK_MESSAGE(list.count(f.code) == 1,
                      "Benutzerhandbuch.md:" << f.row
                          << " — new script example without an entry in kExamples "
                             "(test_ManualExamples.cpp): enter it as Verified with a test file or as "
                             "CompiledOnly with a reason");
    }

    // --- no entry without an example (the manual has changed)
    for (const Entry& e : kExamples)
    {
        CAPTURE(e.code);
        CHECK_MESSAGE(seen.count(QString::fromUtf8(e.code)) == 1,
                      "entry in kExamples that the manual does not contain (any more)");
    }

    // --- "evidenced" means: the example is verbatim in the named test file
    static const QRegularExpression concatenation(QStringLiteral("\"\\s*\\n\\s*\""));
    std::map<std::string, QString> files;
    int occupied = 0;
    for (const Entry& e : kExamples)
    {
        if (e.kind != Kind::Verified)
        {
            CAPTURE(e.code);
            CHECK(std::string(e.where).size() > 10);  // a reason, not a placeholder
            continue;
        }
        ++occupied;
        if (files.count(e.where) == 0)
        {
            std::filesystem::path file = app / "tests" / "unit" / "UnitTests" / e.where;
            if (!std::filesystem::exists(file)) file = app / "tests" / "integration" / "IntegrationTests" / e.where;
            QString source = read(file);
            source.remove(concatenation);  // "a " ⏎ "b" is one string in the program
            files[e.where] = source;
        }
        CAPTURE(e.code);
        CAPTURE(e.where);
        CHECK_MESSAGE(files[e.where].contains(QString::fromUtf8(e.code)),
                      "entered as verified but not found word for word in the test file");
    }
    MESSAGE("script examples in the manual: " << findings.size() << ", of these verified " << occupied
                                            << ", only compiled "
                                            << (std::size(kExamples) - occupied));
}
