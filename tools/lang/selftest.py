"""Counter-check of the checks: a good change passes, a bad one is found.

    python tools/lang/selftest.py

Run it after every change to a script in this folder. The bindings are checked on a
small source tree in the temporary folder. Exit 0 = every check does its work.
"""
from __future__ import annotations

import copy
import json
import re
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

import bindings
import code_diff
import german
import germanwords
import images
import lexer
import rename
import snapshot_diff
import tests_diff
import ts
import writers
from code_diff import NameMap

failed = 0


def expect(what: str, problems: list, found: bool) -> None:
    global failed
    ok = bool(problems) == found
    failed += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what}" + ("" if ok else f": {problems}"))


def code(what: str, old: str, new: str, found: bool, mode: str = "comments", names: str = "", file: str = "a/x.cpp") -> None:
    expect(f"{mode}: {what}", code_diff.compare(file, old, new, mode, NameMap.parse(names)), found)


def check_code() -> None:
    code("only a comment differs", "int a; // Zahl\n", "int a; // number\n", False)
    code("a number differs", "int a = 1; // Zahl\n", "int a = 2; // number\n", True)
    code("a literal differs", 'f("Datei"); // x\n', 'f("File"); // y\n', True)
    code("code commented out", "a(); // x\nb();\n", "a(); // x b();\n", True)
    code("branch behind #ifdef differs", "#ifdef X\na();\n#endif\n", "#ifdef X\nb();\n#endif\n", True)
    code("docstring differs", '"""Alt."""\nx = 1\n', '"""New."""\nx = 1\n', False, file="a/x.py")
    code("python literal differs", 'x = "alt"\n', 'x = "neu"\n', True, file="a/x.py")
    expect("comments: byte order mark lost", code_diff.bom_changed("x", b"\xef\xbb\xbfa", b"a"), True)

    names = "wert value\nladeLoop loadLoop\n"
    code("renamed as listed", "int wert = ladeLoop();", "int value = loadLoop();", False, "names", names)
    code("renamed to something else", "int wert;", "int amount;", True, "names", names)
    code("one place forgotten", "wert = wert + 1;", "value = wert + 1;", True, "names", names)
    code("name not listed", "int zahl;", "int number;", True, "names", names)
    code("literal changed on the way", 'f(wert, "wert");', 'f(value, "value");', True, "names", names)
    code("listed literal", 'TEST_CASE("Alter Fall")', 'TEST_CASE("Old case")', False, "names", '"Alter Fall" "Old case"\n')
    code("listed piece of an f-string", 'print(f"Wert: {x}")\n', 'print(f"Value: {x}")\n', False, "names", 'f"Wert: " f"Value: "\n', "a/x.py")
    code("piece of an f-string, not listed", 'print(f"Wert: {x}")\n', 'print(f"Value: {x}")\n', True, "names", "wert value\n", "a/x.py")
    code("listed literal in single quotes", "f('Alt')\n", "f('Old')\n", False, "names", "'Alt' 'Old'\n", "a/x.py")
    code("include follows the file", '#include "loop/Klang.hpp"', '#include "loop/Sound.hpp"', False, "names",
         "p/loop/Klang.hpp p/loop/Sound.hpp\n")
    code("include forgotten", '#include "loop/Klang.hpp"', '#include "loop/Klang.hpp"', True, "names",
         "p/loop/Klang.hpp p/loop/Sound.hpp\n")
    code("two names become one in a script", "a = 1\nb = 2\n", "c = 1\nc = 2\n", True, "names", "a c\nb c\n", "a/x.py")
    expect("names: new name exists already", code_diff.collisions(NameMap.parse("wert value\n"), {"wert", "value"}), True)
    expect("names: confirmed with !", code_diff.collisions(NameMap.parse("wert value!\n"), {"wert", "value"}), False)

    code("wrapped in tr()", 'f(QStringLiteral("Open"));', 'f(tr("Open"));', False, "wrap")
    code("wrapped and changed", 'f(QStringLiteral("Open"));', 'f(tr("Open..."));', True, "wrap")


def check_words() -> None:
    expect("words: German found", germanwords.german_words("ladeInstrument mit Schichten"), True)
    expect("words: English passes", germanwords.german_words("load the instrument with its layers"), False)


BASE = {
    "projects/basis.hpp": "#pragma once\nstruct Basis { void zeige(); int breite = 0; };\nint wert();\n",
    "projects/a.cpp": '#include "basis.hpp"\nint wert() { return 1; }\nstruct Fenster : Basis { int hoehe = 0; };\n'
               "int f(int zahl)\n{\n    int summe = zahl;\n    { int teil = 2; summe += teil + zahl; }\n    return summe + wert();\n}\n",
}
MAP = "zahl number\nsumme sum\nteil part\nhoehe height\n"


def compiler() -> str:
    """The one of the real build, or clang++ from the path."""
    database = lexer.REPO / bindings.DEFAULT_BUILD / "compile_commands.json"
    if not database.is_file():
        return "clang++"
    return re.match(r'"[^"]+"|\S+', json.loads(database.read_text("utf-8"))[0]["command"]).group()


def tree(folder: Path, change: dict[str, str], files: dict[str, str] = BASE) -> dict:
    """The facts of a small tree in which the words of `change` are replaced."""
    for name, text in files.items():
        for old, new in change.items():
            text = text.replace(old, new)
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, "utf-8", newline="\n")
    source = (lexer.REPO / "projects/a.cpp").as_posix()     # bindings.py puts the tree in its place
    build = folder / "build"
    build.mkdir(exist_ok=True)
    (build / "compile_commands.json").write_text(json.dumps([{
        "directory": str(folder), "file": source, "command": f'{compiler()} -std=c++20 -c "{source}" -o a.obj'}]), "utf-8")
    facts = bindings.take(folder, build, "", 1)
    if facts["errors"]:
        raise SystemExit(f"the small tree was not read: {facts['errors']}")
    return facts


def check_bindings() -> None:
    names = NameMap.parse(MAP)
    good = {"zahl": "number", "summe": "sum", "teil": "part", "hoehe": "height"}
    with tempfile.TemporaryDirectory() as temp:
        def facts(name: str, change: dict[str, str]) -> dict:
            return tree(Path(temp) / name, change)
        before = facts("before", {})
        expect("bindings: nothing changed", bindings.differences(before, facts("same", {}), NameMap()), False)
        expect("bindings: renamed as listed", bindings.differences(before, facts("good", good), names), False)
        broken = {**before, "errors": ["a.cpp: not read"]}
        expect("bindings: a source was not read", bindings.differences(broken, broken, NameMap()), True)
        # "teil" becomes the name of the parameter: it compiles, but "+ zahl" now means the inner variable
        captured = {**good, "teil": "number"}
        expect("bindings: a name is captured", bindings.differences(before, facts("captured", captured),
                                                                    NameMap.parse(MAP.replace("part", "number"))), True)
        hidden = {**good, "hoehe": "breite"}
        expect("bindings: a member of the base is hidden", bindings.differences(before, facts("hidden", hidden),
                                                                               NameMap.parse(MAP.replace("height", "breite"))), True)
        # A namespace opened in two headers: which one is the first depends on their names.
        two = {"projects/b.hpp": "#pragma once\nnamespace n { int eins(); struct T; }\n",
               "projects/c.hpp": "#pragma once\nnamespace n { struct T { int x; }; int zwei(); }\n",
               "projects/a.cpp": '#include "c.hpp"\n#include "b.hpp"\nint f(n::T& t) { return n::eins() + n::zwei() + t.x; }\n'}
        after = {f.replace("/b.hpp", "/z.hpp"): t.replace('"b.hpp"', '"z.hpp"') for f, t in two.items()}
        moved = NameMap.parse("projects/b.hpp projects/z.hpp\n")
        first = tree(Path(temp) / "two", {}, two)
        expect("bindings: a header of a namespace is renamed", bindings.differences(first, tree(Path(temp) / "moved", {}, after), moved), False)
        other = {**after, "projects/a.cpp": after["projects/a.cpp"].replace("n::eins() + n::zwei()", "n::eins() + n::eins()")}
        expect("bindings: a header is renamed and a call differs", bindings.differences(first, tree(Path(temp) / "other", {}, other), moved), True)
        # A `new` expression stands for the class and for its constructor; which place is the smaller one depends on the names of the files.
        two = {"projects/a1.hpp": "#pragma once\nclass Bild;\n",
               "projects/b.hpp": "#pragma once\n// one line\n#define MACRO static int count();\nclass Bild { public: explicit Bild(int x); MACRO };\nclass Zahl { public: explicit Zahl(int x); MACRO };\n",
               "projects/a.cpp": '#include "a1.hpp"\n#include "b.hpp"\nBild* f() { Bild::count(); return new Bild(1); }\nZahl* g() { return new Zahl(1); }\n'}
        after = {f.replace("/a1.hpp", "/z.hpp"): t.replace('"a1.hpp"', '"z.hpp"').replace("// one line", "// now\n// two lines") for f, t in two.items()}
        moved = NameMap.parse("projects/a1.hpp projects/z.hpp\n")
        first = tree(Path(temp) / "class", {}, two)
        expect("bindings: a name for two things, a header renamed", bindings.differences(first, tree(Path(temp) / "class2", {}, after), moved), False)
        other = {**after, "projects/a.cpp": after["projects/a.cpp"].replace("Bild::count()", "Zahl::count()")}
        expect("bindings: a member declared by a macro differs", bindings.differences(first, tree(Path(temp) / "class3", {}, other), moved), True)
        other = {f: t.replace("Zahl* g() { return new Zahl(1); }", "Zahl* g() { return nullptr; }").replace("return new Bild(1);", "return reinterpret_cast<Bild*>(new Zahl(1));") for f, t in after.items()}
        expect("bindings: another class is made", bindings.differences(first, tree(Path(temp) / "class4", {}, other), moved), True)
        # `image.image()`: the compiler gives the first word the variable and the function; renamed apart they are two words.
        both = {"projects/a.cpp": "struct Leinwand { int bild() const; };\nint f() { Leinwand bild; return bild.bild(); }\n"}
        apart = {"projects/a.cpp": both["projects/a.cpp"].replace("int bild()", "int image()").replace("bild.bild()", "bild.image()")}
        first = tree(Path(temp) / "both", {}, both)
        expect("bindings: variable and function of one name, one renamed", bindings.differences(
            first, tree(Path(temp) / "both2", {}, apart), NameMap.parse("bild image|bild\n")), False)
        other = {"projects/a.cpp": apart["projects/a.cpp"].replace("int f() {", "Leinwand drueben;\nint f() {").replace("return bild.", "return ::drueben.")}
        expect("bindings: variable and function of one name, another variable", bindings.differences(
            first, tree(Path(temp) / "both3", {}, other), NameMap.parse("bild image|bild\n")), True)
    expect("bindings: name is a macro", bindings.macro_clashes(NameMap.parse("klein small\n"), bindings.macros()), True)
    expect("bindings: name is no macro", bindings.macro_clashes(NameMap.parse("klein tiny\n"), bindings.macros()), False)


RENAMED = {
    "projects/basis.hpp": "#pragma once\nstruct Basis { virtual void zeige(); int wert = 0; };\nnamespace kern { int zahl(); }\n",
    "projects/a.cpp": '#include "basis.hpp"\nstruct Fenster : Basis { void zeige() override; };\nvoid Fenster::zeige() { wert = kern::zahl(); }\n'
               'int f() { int wert = 2; /* wert */ const char* kern = "wert"; return wert + kern[0]; }\n#ifdef _WIN32\nint g() { return kern::zahl(); }\n#endif\n',
}
TABLE = "wert value\nzahl number\nkern core\nzeige show\n[namespace]\nkern core_models\n[projects/a.cpp]\nwert amount\n"


def check_rename() -> None:
    names = NameMap.parse(TABLE)
    raw = {f: t.encode() for f, t in RENAMED.items()}

    def renamed(areas: list[str], table: NameMap = names) -> str:
        rename._TABLES.clear()
        with tempfile.TemporaryDirectory() as temp:
            facts = tree(Path(temp), {}, RENAMED)
        return "\n".join((raw | rename.rename_cpp(rename.Tree(raw, facts["refs"]), table, areas, {}))[f].decode() for f in raw)
    every = renamed(["projects/"])

    def wants(what: str, text: str, there: bool = True) -> None:
        expect(f"rename: {what}", [] if (text in every) == there else [every], False)
    wants("a member follows its declaration", "{ value = core_models::number(); }")
    wants("a local variable of the same name follows its own", "int amount = 2;")
    wants("literals and comments stay", '/* wert */ const char* core = "wert"; return amount + core[0];')
    wants("branches of another platform follow the name", "int g() { return core_models::number(); }")
    header = renamed(["projects/basis.hpp"])
    expect("rename: the overriding method goes with the virtual one", [] if "void Fenster::show() { value" in header else [header], False)
    expect("rename: other names wait for their area", [] if "int wert = 2;" in header else [header], False)
    expect("rename: script", [] if rename.rename_script("a/x.py", 'wert = f("wert")  # wert\n', {"wert": ("value",)})
           == 'value = f("wert")  # wert\n' else ["differs"], False)
    using = {"projects/a.hpp": "#pragma once\nnamespace a { struct Wert { int x; }; enum class Art { A }; }\n",
             "projects/a.cpp": '#include "a.hpp"\n#include <vector>\nusing std::vector;\nusing a::Wert;\nusing a::Art;\nint f(Wert& w) { return w.x; }\n'}
    with tempfile.TemporaryDirectory() as temp:
        facts = tree(Path(temp), {}, using)
    rename._TABLES.clear()
    source = {f: t.encode() for f, t in using.items()}
    got = rename.rename_cpp(rename.Tree(source, facts["refs"]), NameMap.parse("Wert Value\nArt Kind\n"), ["projects/a.hpp"], {})
    expect("rename: a using declaration follows", [] if b"using std::vector;\nusing a::Value;\nusing a::Kind;\nint f(Value& w)" in got.get("projects/a.cpp", b"") else [got], False)
    found = {"projects/a.cpp": {"wert": {"amount"}, "zahl": {"number"}}, "projects/b.cpp": {"wert": {"value"}, "zahl": {"number"}}}
    text, problems = rename.write_map(names, found, {"wert", "zahl", "value"}, set())
    expect("rename: map written", problems, False)
    expect("rename: map says the same", [] if NameMap.parse(text).for_file("projects/a.cpp")["wert"] == ("amount",) else [text], False)
    found["projects/b.cpp"]["zahl"] = {"count"}
    expect("rename: a name the table does not know", rename.write_map(names, found, set(), set())[1], True)


def check_snapshot() -> None:
    old = ["Fenster[a]/QLabel#0 text\tOpen", "Fenster[a]/QLabel#1 text\tClose"]
    renamed = snapshot_diff.rename_keys(old, NameMap.parse("Fenster Window\n"))
    now = [line.replace("Fenster[", "Window[") for line in old]
    expect("snapshot: class renamed", snapshot_diff.differences("ui_x.txt", renamed, now), False)
    path = ["asset/Fenster Back.lvtrail\t12", "asset/Fenster/a.avs\t34"]
    names = NameMap.parse("Fenster Window\n")
    expect("snapshot: a file named like a class", snapshot_diff.differences(
        "files_x.txt", snapshot_diff.rename_keys(path, names, "files_x.txt"), path), False)
    expect("snapshot: such a file renamed", snapshot_diff.differences(
        "files_x.txt", snapshot_diff.rename_keys(path, names, "files_x.txt"), [path[0].replace("Fenster", "Window"), path[1]]), True)
    changed = snapshot_diff.differences("ui_x.txt", old, [old[0], old[1].replace("Close", "Quit")])
    expect("snapshot: a text differs", changed, True)
    expect("snapshot: order differs", snapshot_diff.differences("ui_x.txt", old, old[::-1]), True)
    expect("snapshot: a line is missing", snapshot_diff.differences("ui_x.txt", old, old[:1]), True)
    expect("snapshot: listed with a reason", snapshot_diff.without_expected(changed, ["# wanted", *changed]), False)
    expect("snapshot: listed, did not occur", snapshot_diff.without_expected([], ["# wanted", *changed]), True)


RUN = """<doctest binary="x\\LumiViz.UnitTests.exe"><TestSuite name="S"><TestCase name="Fall eins" filename="C:/r/projects/t.cpp">
<OverallResultsAsserts successes="3" failures="0" test_case_success="true"/></TestCase>
<TestCase name="Fall zwei" filename="C:/r/projects/t.cpp"><Expression success="false" type="CHECK"><Expanded>1 == 2</Expanded></Expression>
<OverallResultsAsserts successes="1" failures="1" test_case_success="false"/></TestCase></TestSuite>
<OverallResultsTestCases/></doctest>"""


def check_tests() -> None:
    before = tests_diff.condense(ET.fromstring(RUN))

    def run(what: str, old: str, new: str, found: bool, names: str = "", free: set[str] = frozenset()) -> None:
        after = tests_diff.condense(ET.fromstring(RUN.replace(old, new)))
        expect(f"tests: {what}", tests_diff.compare(before, after, NameMap.parse(names), set(free)), found)
    expect(
        "tests: the same", tests_diff.compare(before, copy.deepcopy(before), NameMap(), set()), False)
    run("fewer checks", 'successes="3"', 'successes="2"', True)
    run("fewer checks in a varying case", 'successes="3"', 'successes="2"', False, free={"Fall eins"})
    run("green becomes red", 'failures="0" test_case_success="true"', 'failures="1" test_case_success="false"', True)
    run("red with another value", "1 == 2", "1 == 3", True)
    run("renamed as listed", "Fall eins", "Case one", False, '"Fall eins" "Case one"\n')
    run("renamed, not listed", "Fall eins", "Case one", True)
    run("renamed, written as two strings", "Fall eins", "Case one", False, '"Fall " "Case "\n"eins" "one"\n')
    run("renamed, one of two strings not listed", "Fall eins", "Case one", True, '"Fall " "Case "\n')
    more = before | {"P |  | Case new": next(iter(before.values()))}
    problems = tests_diff.compare(before, more, NameMap(), set())
    listing = ["# part C", *problems, "new: Q |  | of a program that did not run"]
    for what, entries, found in (("a new case", [], True), ("a new case, listed", listing, False),
                                 ("listed, but it did not come", [*listing, "new: P |  | Case other"], True)):
        expect(f"tests: {what}", snapshot_diff.without_expected(problems, tests_diff.expected(entries, more)), found)
    broken, moved = ({f"P |  | {tests_diff.BROKE_OFF}{f}": {"ok": False, "checks": 0, "failures": 1, "messages": [], "file": f}}
                     for f in ("projects/t_alt.cpp", "projects/t_new.cpp"))
    names = NameMap.parse("projects/t_alt.cpp projects/t_new.cpp\n")
    expect("tests: a file that broke off, renamed", tests_diff.compare(broken, moved, names, set()), False)
    expect("tests: a file breaks off now", tests_diff.compare({}, broken, NameMap(), set()), True)


def check_images() -> None:
    before = {"asset/a/x.lvfx": "1", "asset/a/y.lvfx": "2", "asset/a/z.lvfx": "no picture"}
    names = NameMap.parse("asset/a/x.lvfx asset/a/w.lvfx\n")
    moved = {"asset/a/w.lvfx": "1", "asset/a/y.lvfx": "2", "asset/a/z.lvfx": "no picture"}
    for what, after, free, found in (
            ("the same", before, set(), False), ("another picture", before | {"asset/a/y.lvfx": "3"}, set(), True),
            ("a varying picture", before | {"asset/a/y.lvfx": "3"}, {"asset/a/y.lvfx"}, False),
            ("no picture any more", before | {"asset/a/y.lvfx": "no picture"}, {"asset/a/y.lvfx"}, True),
            ("a preset is missing", {k: v for k, v in before.items() if "x" not in k[8:9]}, set(), True)):
        expect(f"images: {what}", images.compare(before, after, NameMap(), free), found)
    both = {"asset/a/x.avs": "1 2"}
    for what, value, free, found in (
            ("late one varies, early one the same", "1 3", {"asset/a/x.avs"}, False),
            ("early one differs", "4 3", {"asset/a/x.avs"}, True),
            ("early one varies too", "4 3", {"asset/a/x.avs", "asset/a/x.avs early"}, False),
            ("reference without an early one", "2", set(), False)):
        expect(f"images: {what}", images.compare(both, {"asset/a/x.avs": value}, NameMap(), free), found)
    expect("images: preset renamed", images.compare(before, moved, names, set()), False)
    chance = moved | {"asset/a/w.lvfx": "5"}
    for what, draws, found, count in (
            ("drawn again, as before", ["1"], False, 1), ("as before at the second time", ["6", "1"], False, 2),
            ("drawn again, still another", ["5", "5"], True, 2), ("drawn again, no picture", ["no picture"] * 2, True, 2)):
        asked = []

        def draw(presets: set[str]) -> dict[str, str]:
            asked.append(presets)
            return {"asset/a/w.lvfx": draws[len(asked) - 1], "asset/a/y.lvfx": "9"}
        settled = images.settle(before, chance, names, set(), draw)
        expect(f"images: {what}", images.compare(before, settled, names, set()), found)
        expect(f"images: {what}, only this preset", [] if asked == [{"asset/a/w.lvfx"}] * count and settled["asset/a/y.lvfx"] == "2"
               else [asked, settled], False)
    many = {f"asset/a/{i}.lvfx": "1" for i in range(images.REDRAWS_UP_TO + 1)}
    asked = []
    images.settle(many, {k: "2" for k in many}, NameMap(), set(), lambda p: asked.append(p) or {})
    expect("images: many differences are not drawn again", asked, False)


def check_writers() -> None:
    before = {"asset/a.py": {"exit": 0, "output": "1", "files": {"asset/x.json": "aa"}, "error": ""}}
    for what, change, found in (("the same", {}, False), ("another file content", {"files": {"asset/x.json": "bb"}}, True),
                                ("a file is not written", {"files": {}}, True), ("another output", {"output": "2"}, True),
                                ("it fails", {"exit": 1}, True)):
        after = copy.deepcopy(before)
        after["asset/a.py"].update(change)
        expect(f"writers: {what}", writers.compare(before, after, NameMap()), found)
    for what, data, there, same in (("generated code as in the repository", b"a\r\n", b"a\n", True), ("generated code differs", b"b", b"a", False),
                                    ("generated code, new file", b"a", None, False)):
        expect(f"writers: {what}", [] if writers.written_as("x.cpp", data, there) == writers.AS_THERE else [what], not same)
    expect("writers: a data file is kept by its content", [] if writers.written_as("x.json", b"a", b"a") == writers.digest(b"a") else ["x"], False)
    moved = {"asset/b.py": before["asset/a.py"]}
    expect("writers: script renamed", writers.compare(before, moved, NameMap.parse("asset/a.py asset/b.py\n")), False)


def check_german() -> None:
    def text(what: str, source: str, german: str | list[str], found: bool, context: str = "Panel", same: set[str] = frozenset(),
             wide: set[str] = frozenset()) -> None:
        entry = ts.Entry([german] if isinstance(german, str) else german, isinstance(german, list))
        expect(f"german: {what}", ts.findings((context, source, ""), entry, set(same), set(wide)), found)
    text("a good text", "Open %1...", "%1 öffnen...", False)
    text("no translation", "Open", "", True)
    text("a placeholder is missing", "Open %1", "Öffnen", True)
    text("the mnemonic is missing", "&File", "Datei", True)
    text("the dots are missing", "Save as...", "Speichern unter", True)
    text("the colon is missing", "Name:", "Bezeichnung", True)
    text("the blank at the start is missing", " samples", "Samples", True)
    text("straight quotation marks", 'The "main" clip', 'Der "erste" Clip', True)
    text("ASCII instead of umlauts", "Delete", "Loeschen", True)
    text("a word the glossary rules out", "Share it.", "Datei publishen.", True)
    text("the same as in English", "Volume", "Volume", True)
    text("the same as in English, listed", "Volume", "Volume", False, same={"Volume"})
    text("nothing but signs", "%1 / %2", "%1 / %2", False)
    text("needless entry of the table", "Volume", "Volume", True, context=ts.TABLE, same={"Volume"})
    text("too wide", "Cut", "Ausschneiden und behalten", True)
    text("too wide, listed", "Cut", "Ausschneiden und behalten", False, wide={"Cut"})
    text("one form where two are needed", "%n clips", ["%n Clips"], True)
    text("both forms", "%n clips", ["%n Clip", "%n Clips"], False)
    menu = lambda second: {("Menu", "&Open", ""): ts.Entry(["Ö&ffnen"]), ("Menu", "&Save", ""): ts.Entry([second])}
    expect("german: two entries with one mnemonic", ts.shortcuts(menu("&fertig")), True)
    expect("german: different mnemonics", ts.shortcuts(menu("&Speichern")), False)
    expect("german: a composed title stands in the code", [] if ts.stands_in("Strength at -4 dB", '"Strength at " " dB"') else ["x"], False)
    expect("german: a text that stands nowhere", [] if ts.stands_in("Gone", "Here") else ["x"], True)

    with tempfile.TemporaryDirectory() as folder:
        def shown(name: str, *lines: str, missing: str = "") -> dict:
            path = Path(folder) / name
            path.mkdir()
            (path / "ui_main.txt").write_text("\n".join(lines) + "\n", "utf-8")
            if missing:
                (path / "missing_main.txt").write_text(f"no German text\t{missing}\n", "utf-8")
            return path
        english = shown("en", "a text\tOpen", "b text\t12 dB", "c text\tVolume")
        run = lambda other: german.differences(english, other, {"Volume"})
        expect("german: the interface is German", run(shown("good", "a text\tÖffnen", "b text\t12 dB", "c text\tVolume")), False)
        expect("german: a text stayed English", run(shown("same", "a text\tOpen", "b text\t12 dB", "c text\tVolume")), True)
        expect("german: a widget is missing", run(shown("less", "a text\tÖffnen", "b text\t12 dB")), True)
        expect("german: a table text without an entry", run(shown("table", "a text\tÖffnen", "b text\t12 dB", "c text\tVolume", missing="Bow")), True)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    for check in (check_code, check_words, check_snapshot, check_tests, check_images, check_writers, check_bindings,
                  check_rename, check_german):
        check()
    print("PASS" if not failed else f"{failed} checks FAILED")
    sys.exit(1 if failed else 0)
