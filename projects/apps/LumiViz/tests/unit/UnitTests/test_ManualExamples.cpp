/**
 ****************************************************************************************
 * @file   test_HandbuchBeispiele.cpp
 * @brief  Pruefer: die Skriptbeispiele des Benutzerhandbuchs
 *
 * @details
 * Session 92 (Entscheid Patrik a). In S90 und S91 stand je einmal ein
 * Skriptbeispiel im Handbuch, das nie gelaufen war bzw. dessen Wirkung kein
 * Test pruefte — bemerkt erst vor dem Commit, von Hand. Dieser Test macht das
 * zur Regel, in zwei Stufen:
 *
 * 1. **Uebersetzen:** jedes Code-Stueck des Handbuchs, das wie ein Skript
 *    aussieht (Zuweisung und Semikolon — Inline-Code und Code-Bloecke), geht
 *    durch den EEL-Transpiler. Ein Syntaxfehler laesst den Test scheitern.
 * 2. **Einordnen:** jedes Beispiel steht in der Liste unten — entweder als
 *    **belegt** (es laeuft woertlich in der genannten Testdatei; das wird
 *    nachgesehen) oder ausdruecklich als **nur uebersetzt** (mit Grund).
 *
 * Ein neues Beispiel ohne Eintrag laesst den Test scheitern und nennt die
 * Zeile im Handbuch; ein Eintrag, den es im Handbuch nicht mehr gibt, ebenso.
 *
 * Grenze: „belegt" heisst, dass das Beispiel in einem Test LAEUFT — ob dessen
 * Pruefungen treffen, was der Satz im Handbuch behauptet, sieht dieser Test
 * nicht. Uebersetzt wird nur die Syntax; ein vertippter Variablenname ist in
 * EEL eine neue Variable und faellt erst in einem belegenden Test auf.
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
enum class Art
{
    Verified,         ///< laeuft woertlich in der genannten Testdatei
    CompiledOnly   ///< nur die Syntax ist geprueft — der Grund steht dabei
};

struct Entry
{
    const char* code;  ///< das Beispiel, Leerraum auf je ein Leerzeichen gebracht
    Art art;
    const char* wo;    ///< Belegt: Testdatei · NurUebersetzt: warum nicht mehr
};

// Die Liste. Reihenfolge wie im Handbuch.
const Entry kExamples[] = {
    // §11 Lyrics — Felder Line und Word
    {"yshift = -6 - rand(8);", Art::Verified, "test_FieldControlGl.cpp"},
    {"halign = line % 3;", Art::Verified, "test_FieldControlGl.cpp"},
    {"yshift = -6 - word;", Art::Verified, "test_FieldControlGl.cpp"},
    // §11 Lyrics — unsynchronen Text per Skript weiterruecken
    {"linetrigger = 1;", Art::Verified, "test_FieldControlGl.cpp"},
    {"wordtrigger = 1;", Art::Verified, "test_FieldControlGl.cpp"},
    {"linetrigger = b;", Art::Verified, "test_FieldControlGl.cpp"},
    {"n = 0;", Art::Verified, "test_FieldControlGl.cpp"},
    {"n = n + b; linetrigger = if(b, equal(n % 4, 0), 0);", Art::Verified,
     "test_FieldControlGl.cpp"},
    {"wordtrigger = b;", Art::Verified, "test_FieldControlGl.cpp"},
    {"wordtrigger = if(below(word, wordcount), b, 0);", Art::Verified, "test_FieldControlGl.cpp"},
    // §11 Lyrics — Puls auf den Beat
    {"ref = fontheight; p = 0;", Art::Verified, "test_FieldControlGl.cpp"},
    {"p = if(b, 1, p * 0.93); fontheight = ref * (1 + p);", Art::Verified,
     "test_FieldControlGl.cpp"},
    // §11 Lyrics Trail — Feld Line
    {"xshift = rand(21) - 10; yshift = -6 - rand(8);", Art::Verified, "test_FieldControlGl.cpp"},
    {"blendstrength = if(line % 2, 100, 50);", Art::Verified, "test_FieldControlGl.cpp"},
    // §11 Shape — die Regler aus Beat und Frame, das Feld Point
    {"harmonics = 3;", Art::Verified, "test_ShapeNodes.cpp"},
    {"harmonics = harmonics + (64 - harmonics) * 0.06;", Art::Verified, "test_ShapeNodes.cpp"},
    {"r = 1 + v * 0.35; x = x * r; y = y * r;", Art::Verified, "test_ShapeNodes.cpp"},
    {"skip = above(i, 0.5);", Art::Verified, "test_ShapeNodes.cpp"},
    // §11 XY Scope — Gain im Takt, das Feld Point
    {"gain = 2.5;", Art::Verified, "test_XyScopeNode.cpp"},
    {"gain = gain + (1 - gain) * 0.12;", Art::Verified, "test_XyScopeNode.cpp"},
    {"y = x; x = i * 2 - 1;", Art::Verified, "test_XyScopeNode.cpp"},
    // Song-Feld: ein Muster mit frei erfundenen Variablen, keine Wirkung zu pruefen
    {"farbe = rand(6); zaehler = 0;", Art::CompiledOnly,
     "Muster fuer das Song-Feld mit eigenen Variablen — zeigt nur die Schreibweise"},
    // Milkdrop-Node, Drift: vier Einzeiler fuer das Frame-Feld
    {"drift_dir = time * 0.5;", Art::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_ang = 1.5708 + bass_att * 0.8;", Art::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_rad = if(above(bass, 1.3), 3, 0.5);", Art::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    {"drift_cx = 0.5 + 0.3 * sin(time);", Art::CompiledOnly,
     "Drift des Milkdrop-Nodes: Wirkung nur im Bild pruefbar, kein Test dafuer (offen)"},
    // Host Switcher
    {"nextgroup = above(beatcount, 31);", Art::CompiledOnly,
     "Host Switcher: nextgroup ist getestet, dieses Beispiel woertlich nicht (offen)"},
};

/// Ordner der App (`projects/apps/LumiViz`) — vom Quelltext dieses Tests aufwaerts.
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

/// Sieht das Stueck wie ein Skript aus? Eine Zuweisung und ein Semikolon.
bool isScript(const QString& code)
{
    static const QRegularExpression assignment(QStringLiteral("[A-Za-z_0-9\\)\\]]\\s*=[^=]"));
    return code.contains(QLatin1Char(';')) && assignment.match(code).hasMatch();
}

/// Die Skriptbeispiele eines Markdown-Texts: Code-Bloecke zeilenweise (ein
/// Vorsatz wie „Song:" und ein `//`-Kommentar fallen weg), Inline-Code auch
/// ueber EINEN Zeilenumbruch (umbrochener Fliesstext).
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
        // den Block herausnehmen, die Zeilenzahl lassen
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
    // Bloecke zuerst, dann Inline — jeweils mit der Zeile im Text
    CHECK(f[0].code == QStringLiteral("d = 3; e = 4;"));
    CHECK(f[0].row == 6);  // der umbrochene Inline-Code davor belegt zwei Zeilen
    CHECK(f[1].code == QStringLiteral("a = 1;"));
    CHECK(f[1].row == 1);
    CHECK(f[2].code == QStringLiteral("b = if(c, 1, 2);"));
    CHECK(f[2].row == 2);
    CHECK(f[3].code == QStringLiteral("f = 5;"));
    CHECK(f[3].row == 9);  // der herausgenommene Block laesst die Zeilenzahl stehen
}

TEST_CASE("Manual examples S92: every script example compiles and is classified")
{
    const std::filesystem::path app = appFolder();
    REQUIRE_MESSAGE(!app.empty(), "docs/Benutzerhandbuch.md not found");
    const QString manual = read(app / "docs" / "Benutzerhandbuch.md");
    REQUIRE_FALSE(manual.isEmpty());
    const std::vector<FoundItem> findings = collect(manual);
    // Gegenprobe gegen einen stummen Sammler: es gibt deutlich mehr als eine Handvoll
    REQUIRE(findings.size() >= 15);

    std::map<QString, const Entry*> list;
    for (const Entry& e : kExamples) list[QString::fromUtf8(e.code)] = &e;
    REQUIRE(list.size() == std::size(kExamples));  // kein Beispiel doppelt in der Liste

    // --- Stufe 1 und 2: uebersetzen, einordnen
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

    // --- kein Eintrag ohne Beispiel (das Handbuch hat sich geaendert)
    for (const Entry& e : kExamples)
    {
        CAPTURE(e.code);
        CHECK_MESSAGE(seen.count(QString::fromUtf8(e.code)) == 1,
                      "entry in kExamples that the manual does not contain (any more)");
    }

    // --- „belegt" heisst: das Beispiel steht woertlich in der genannten Testdatei
    static const QRegularExpression concatenation(QStringLiteral("\"\\s*\\n\\s*\""));
    std::map<std::string, QString> files;
    int occupied = 0;
    for (const Entry& e : kExamples)
    {
        if (e.art != Art::Verified)
        {
            CAPTURE(e.code);
            CHECK(std::string(e.wo).size() > 10);  // ein Grund, kein Platzhalter
            continue;
        }
        ++occupied;
        if (files.count(e.wo) == 0)
        {
            std::filesystem::path file = app / "tests" / "unit" / "UnitTests" / e.wo;
            if (!std::filesystem::exists(file)) file = app / "tests" / "integration" / "IntegrationTests" / e.wo;
            QString source = read(file);
            source.remove(concatenation);  // "a " ⏎ "b" ist im Programm ein String
            files[e.wo] = source;
        }
        CAPTURE(e.code);
        CAPTURE(e.wo);
        CHECK_MESSAGE(files[e.wo].contains(QString::fromUtf8(e.code)),
                      "entered as verified but not found word for word in the test file");
    }
    MESSAGE("script examples in the manual: " << findings.size() << ", of these verified " << occupied
                                            << ", only compiled "
                                            << (std::size(kExamples) - occupied));
}
