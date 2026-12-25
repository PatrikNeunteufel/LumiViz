"""K2, K4 and K5: every name still means the same declaration.

A renamed variable can compile and yet point to another one. This check asks the
compiler (libclang) for each identifier in our C++ sources which declaration it
refers to, and stores that as "file, number of the token". Renaming moves no token,
so the two lists must be equal, whatever the names are.

    python tools/lang/bindings.py --take before.json.gz
        Read the working tree, or with --tree <dir> another checkout of the repository
        (git archive <commit> | tar -x -C <dir>), and store the facts.

    python tools/lang/bindings.py --compare before.json.gz after.json.gz [--map <file>]
        K2  each identifier refers to the same declaration
        K4  -Wshadow reports no line it did not report before
        K5  no member newly hides a member of its base classes (also of Qt), and no new
            name is a macro of the platform headers (windows_macros.txt)
        The map of code_diff.py is needed when files or names changed.
        Names no compiler run could resolve (templates, other platforms) must be
        renamed as the map says; code_diff.py checks that for every single place.

    python tools/lang/bindings.py --macros
        Rebuild windows_macros.txt from the headers this build uses (Windows only).

Options: --build <dir> with compile_commands.json, --only <text in the path of the
source>, --jobs <n>. libclang is searched in LIBCLANG, next to the compiler of the build,
in Visual Studio and in the Python package "libclang"; no other package is needed.
Exit 0 = as intended, 2 = differences, 3 = a source could not be read.
"""
from __future__ import annotations

import argparse
import ctypes as C
import glob
import gzip
import importlib.util
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import time
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import lexer
from code_diff import NameMap, is_text

MACRO_FILE = Path(__file__).with_name("windows_macros.txt")
PARTS = 24
DEFAULT_BUILD = "out/build/windows-ninja-release-clang"


# --- the few functions of libclang that are needed ---------------------------------

class Cursor(C.Structure):
    _fields_ = [("kind", C.c_int), ("xdata", C.c_int), ("data", C.c_void_p * 3)]


class Location(C.Structure):
    _fields_ = [("ptr", C.c_void_p * 2), ("data", C.c_uint)]


class String(C.Structure):
    _fields_ = [("data", C.c_void_p), ("flags", C.c_uint)]


class Unsaved(C.Structure):
    _fields_ = [("name", C.c_char_p), ("contents", C.c_char_p), ("length", C.c_ulong)]


VISIT = C.CFUNCTYPE(C.c_int, Cursor, Cursor, C.c_void_p)
CONTINUE, RECURSE = 1, 2
KEYWORDS = frozenset("""alignas alignof and asm auto bool break case catch char char8_t char16_t char32_t class concept
    const consteval constexpr constinit const_cast continue co_await co_return co_yield decltype default define defined
    delete do double dynamic_cast elif else endif enum explicit export extern false final float for friend goto if ifdef
    ifndef include inline int long mutable namespace new noexcept nullptr operator or override pragma private protected
    public register reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch
    template this thread_local throw true try typedef typeid typename undef union unsigned using virtual void volatile
    wchar_t while once error""".split())
CLASS_KINDS = (2, 4, 31, 32)                    # struct, class, class template, partial specialisation
AGAIN_KINDS = (2, 3, 4, 5, 8, 9, 21, 22, 24, 25, 30, 31, 32)    # what can be declared in more than one place, also namespaces
FIELD, METHOD, BASE = 6, 21, 44


# Set by commands(): libclang has to have the version of the compiler whose own headers it reads. A newer or older
# one does not know their built-in functions and gives up on everything that includes them.
BESIDE_COMPILER = "LANG_COMPILER_FOLDER"


def library_path() -> str:
    if os.environ.get("LIBCLANG"):
        return os.environ["LIBCLANG"]
    beside = Path(os.environ.get(BESIDE_COMPILER, "")) / "libclang.dll"
    if beside.is_file():
        return str(beside)
    found = sorted(glob.glob(r"C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\Llvm\x64\bin\libclang.dll"))
    if found:
        return found[-1]
    spec = importlib.util.find_spec("clang")
    if spec and spec.submodule_search_locations:
        for name in ("libclang.so", "libclang.dll", "libclang.dylib"):
            path = Path(list(spec.submodule_search_locations)[0]) / "native" / name
            if path.is_file():
                return str(path)
    raise SystemExit("libclang not found: set LIBCLANG or install the Python package 'libclang'")


def load() -> C.CDLL:
    lib = C.CDLL(library_path())
    p, u = C.c_void_p, C.c_uint
    for name, res, args in (
            ("createIndex", p, [C.c_int, C.c_int]), ("disposeTranslationUnit", None, [p]), ("disposeIndex", None, [p]),
            ("parseTranslationUnit2", C.c_int, [p, C.c_char_p, C.POINTER(C.c_char_p), C.c_int, p, u, u, C.POINTER(p)]),
            ("getTranslationUnitCursor", Cursor, [p]), ("visitChildren", u, [Cursor, VISIT, p]),
            ("getCursorLocation", Location, [Cursor]), ("getCursorReferenced", Cursor, [Cursor]),
            ("getCursorSpelling", String, [Cursor]), ("getCursorUSR", String, [Cursor]),
            ("getCursorSemanticParent", Cursor, [Cursor]), ("getCursorDefinition", Cursor, [Cursor]),
            ("getCanonicalCursor", Cursor, [Cursor]), ("getSpecializedCursorTemplate", Cursor, [Cursor]),
            ("getSpellingLocation", None, [Location, C.POINTER(p), C.POINTER(u), C.POINTER(u), C.POINTER(u)]),
            ("getFileLocation", None, [Location, C.POINTER(p), C.POINTER(u), C.POINTER(u), C.POINTER(u)]),
            ("getFileName", String, [p]), ("getCString", C.c_char_p, [String]), ("disposeString", None, [String]),
            ("getNumDiagnostics", u, [p]), ("getDiagnostic", p, [p, u]), ("disposeDiagnostic", None, [p]),
            ("getDiagnosticSeverity", C.c_int, [p]), ("getDiagnosticSpelling", String, [p]),
            ("getDiagnosticOption", String, [p, p]), ("getDiagnosticLocation", Location, [p]),
            ("isInvalid", u, [C.c_int]), ("CXXMethod_isVirtual", u, [Cursor])):
        f = getattr(lib, "clang_" + name)
        f.restype, f.argtypes = res, args
    return lib


class Reader:
    """Facts of one source file with its headers."""

    def __init__(self, tree: Path) -> None:
        self.lib = load()
        self.tree = tree
        self.names: dict[int, str | None] = {}         # file handle -> path below the tree
        self.tokens: dict[str, dict[int, tuple[int, str]]] = {}     # byte offset -> (number, text)
        self.members: dict[str, dict[str, str]] = {}

    def text(self, s: String) -> str:
        value = self.lib.clang_getCString(s) or b""
        self.lib.clang_disposeString(s)
        return value.decode("utf-8", "replace")

    def file_of(self, handle: int | None) -> str | None:
        if handle not in self.names:
            path = self.text(self.lib.clang_getFileName(handle)) if handle else ""
            try:
                rel = Path(os.path.normpath(path)).relative_to(self.tree).as_posix() if path else ""
            except ValueError:
                rel = ""
            ours = rel.startswith(("projects/", "tools/")) and lexer.language_of(rel) == "cpp"
            self.names[handle] = rel if ours else None
        return self.names[handle]

    def tokens_of(self, file: str) -> dict[int, tuple[int, str]]:
        if file not in self.tokens:
            self.tokens[file] = token_offsets((self.tree / file).read_bytes())
        return self.tokens[file]

    def place(self, where: Location, name: str) -> tuple[str, int] | None:
        """(file, token number) when the identifier `name` is written at this location."""
        for find in (self.lib.clang_getSpellingLocation, self.lib.clang_getFileLocation):
            handle, line, column, offset = C.c_void_p(), C.c_uint(), C.c_uint(), C.c_uint()
            find(where, C.byref(handle), C.byref(line), C.byref(column), C.byref(offset))
            file = self.file_of(handle.value)
            if file:
                token = self.tokens_of(file).get(offset.value)
                if token and token[1] == name:
                    return file, token[0]
        return None

    def declaration(self, cursor: Cursor) -> str:
        """The declaration as file and token, or for foreign code its unique name."""
        lib = self.lib
        template = lib.clang_getSpecializedCursorTemplate(cursor)
        if not lib.clang_isInvalid(template.kind) and template.kind:
            cursor = template
        cursor = lib.clang_getCanonicalCursor(cursor)
        name = plain(self.text(lib.clang_getCursorSpelling(cursor)))
        at = self.place(lib.clang_getCursorLocation(cursor), name)
        if at:
            return f"{at[0]}#{at[1]}"
        handle, line, column, offset = C.c_void_p(), C.c_uint(), C.c_uint(), C.c_uint()
        lib.clang_getFileLocation(lib.clang_getCursorLocation(cursor), C.byref(handle), C.byref(line),
                                  C.byref(column), C.byref(offset))
        file = self.file_of(handle.value)
        if file:                                  # declared by a macro of ours: the place is enough
            return f"{file}@{line.value}"
        return "ext:" + self.text(lib.clang_getCursorUSR(cursor))

    def members_of(self, cls: Cursor, depth: int = 0) -> dict[str, str]:
        """Names of all members of a class and of its bases -> the class that has it."""
        lib = self.lib
        definition = lib.clang_getCursorDefinition(cls)
        if definition.kind and not lib.clang_isInvalid(definition.kind):
            cls = definition
        key = self.text(lib.clang_getCursorUSR(cls))
        if key in self.members or depth > 20:
            return self.members.get(key, {})
        self.members[key] = {}
        found: dict[str, str] = {}
        owner = self.text(lib.clang_getCursorSpelling(cls))
        bases: list[Cursor] = []

        def visit(c: Cursor, _parent: Cursor, _data: int) -> int:
            if c.kind == BASE:
                bases.append(Cursor.from_buffer_copy(c))
            elif c.kind in (FIELD, METHOD):
                found[self.text(lib.clang_getCursorSpelling(c))] = owner
            return CONTINUE
        lib.clang_visitChildren(cls, VISIT(visit), None)
        for b in bases:
            for name, origin in self.members_of(lib.clang_getCursorReferenced(b), depth + 1).items():
                found.setdefault(name, origin)
        self.members[key] = found
        return found

    def read(self, source: str, args: list[str], done: set[str]) -> dict:
        lib = self.lib
        index = lib.clang_createIndex(0, 0)
        argv = [a.encode() for a in args]
        unit = C.c_void_p()
        code = lib.clang_parseTranslationUnit2(index, str(self.tree / source).encode(), (C.c_char_p * len(argv))(*argv),
                                               len(argv), None, 0, 0, C.byref(unit))
        if code or not unit:
            return {"source": source, "errors": [f"not parsed (code {code})"]}
        refs: dict[str, dict[int, str]] = defaultdict(dict)
        hides: set[tuple[str, int, str]] = set()
        also: dict[str, dict[int, set[str]]] = defaultdict(lambda: defaultdict(set))
        again: dict[str, str] = {}
        errors, shadows = [], set()
        for i in range(lib.clang_getNumDiagnostics(unit)):
            d = lib.clang_getDiagnostic(unit, i)
            handle, line, column, offset = C.c_void_p(), C.c_uint(), C.c_uint(), C.c_uint()
            lib.clang_getFileLocation(lib.clang_getDiagnosticLocation(d), C.byref(handle), C.byref(line),
                                      C.byref(column), C.byref(offset))
            file = self.file_of(handle.value)
            if lib.clang_getDiagnosticSeverity(d) >= 3:
                errors.append(f"{file or '(foreign)'}:{line.value}: {self.text(lib.clang_getDiagnosticSpelling(d))}")
            elif file and "shadow" in self.text(lib.clang_getDiagnosticOption(d, None)):
                token = self.tokens_of(file).get(offset.value)
                shadows.add((file, token[0] if token else -line.value))
            lib.clang_disposeDiagnostic(d)

        def record(c: Cursor) -> None:
            target = lib.clang_getCursorReferenced(c)
            if not target.kind or lib.clang_isInvalid(target.kind):
                return
            name = plain(self.text(lib.clang_getCursorSpelling(target)))
            if not name:
                return
            at = self.place(lib.clang_getCursorLocation(c), name)
            if not at:
                return
            # A type name can stand for the class and for its constructor: always keep the same one.
            found, known = self.declaration(target), refs[at[0]].get(at[1])
            refs[at[0]][at[1]] = min(found, known) if known else found
            if known and known != found:
                also[at[0]][at[1]] |= {found, known}
            if c.kind in AGAIN_KINDS:
                again[f"{at[0]}#{at[1]}"] = self.text(lib.clang_getCursorUSR(c))
            if c.kind in (FIELD, METHOD):
                parent = lib.clang_getCursorSemanticParent(c)
                bases: list[Cursor] = []

                def collect(b: Cursor, _parent: Cursor, _data: int) -> int:
                    if b.kind == BASE:
                        bases.append(Cursor.from_buffer_copy(b))
                    return CONTINUE
                if parent.kind in CLASS_KINDS:
                    lib.clang_visitChildren(parent, VISIT(collect), None)
                for b in bases:
                    origin = self.members_of(lib.clang_getCursorReferenced(b)).get(name)
                    if origin:
                        hides.add((at[0], at[1], origin))

        def visit(c: Cursor, _parent: Cursor, _data: int) -> int:
            record(c)
            return RECURSE

        def top(c: Cursor, _parent: Cursor, _data: int) -> int:
            handle, line, column, offset = C.c_void_p(), C.c_uint(), C.c_uint(), C.c_uint()
            lib.clang_getFileLocation(lib.clang_getCursorLocation(c), C.byref(handle), C.byref(line), C.byref(column),
                                      C.byref(offset))
            file = self.file_of(handle.value)
            if not file or file in done:
                return CONTINUE
            seen.add(file)
            record(c)
            lib.clang_visitChildren(c, inner, None)
            return CONTINUE
        inner, seen = VISIT(visit), set()
        lib.clang_visitChildren(lib.clang_getTranslationUnitCursor(unit), VISIT(top), None)
        done |= seen
        lib.clang_disposeTranslationUnit(unit)
        lib.clang_disposeIndex(index)
        self.names.clear()
        self.members.clear()
        return {"source": source, "errors": errors, "also": {f: dict(a) for f, a in also.items()}, "refs": {f: dict(r) for f, r in refs.items()},
                "shadows": sorted(shadows), "hides": sorted(hides), "again": again}


def plain(name: str) -> str:
    """'~Foo' and 'Foo<int>' are written as Foo at the place the location points to."""
    return re.sub(r"<.*", "", name).lstrip("~") if not name.startswith("operator") else ""


def token_offsets(raw: bytes) -> dict[int, tuple[int, str]]:
    """Byte offset of every identifier -> (number among all code tokens, text)."""
    result: dict[int, tuple[int, str]] = {}
    number, at = 0, 0
    text = raw.decode("utf-8", "surrogateescape")
    ascii_only = len(text) == len(raw)
    last = 0
    for m in lexer._CPP.finditer(text):
        kind = m.lastgroup if m.lastgroup != "delim" else "raw"
        if m.group("lcom") or m.group("bcom") or m.group("ws") or m.group("cont") or m.group("nl") or m.group() == "\r":
            continue
        if m.group("id") is not None:
            if ascii_only:
                at = m.start()
            else:
                at += len(text[last:m.start()].encode("utf-8", "surrogateescape"))
                last = m.start()
            result[at] = (number, m.group())
            if raw.startswith(b"~", at - 1) and at:
                result.setdefault(at - 1, (number, m.group()))      # a destructor starts at its tilde
        del kind
        number += 1
    return result


# --- the whole tree ----------------------------------------------------------------

_DROP = {"-c", "-MD", "-MMD", "/c"}
_DROP_WITH_VALUE = {"-o", "-MT", "-MF", "-MQ", "-Xclang"}


def system_folders(compiler: str) -> list[str]:
    """Where the compiler finds the standard library. On Linux only its own driver knows, libclang does not."""
    said = subprocess.run([compiler, "-E", "-x", "c++", "-v", os.devnull], capture_output=True, text=True, check=True).stderr
    listed = said.partition("#include <...> search starts here:")[2].partition("End of search list.")[0].split("\n")
    folders = [str(Path(f.strip()).resolve()) for f in listed if f.strip()]
    if not folders:
        raise SystemExit(f"{compiler} does not say where its headers are")
    return ["-nostdinc", "-nostdinc++", *(word for f in folders for word in ("-isystem", f))]


def commands(build: Path, tree: Path, only: str) -> list[tuple[str, list[str]]]:
    database = json.loads((build / "compile_commands.json").read_text("utf-8"))
    result, seen = [], set()
    # libclang does not know the folder of the compiler's own headers (intrinsics).
    compiler = re.match(r'"[^"]+"|\S+', database[0]["command"]).group().strip('"')
    own = subprocess.run([compiler, "-print-resource-dir"], capture_output=True, text=True, check=True).stdout.strip()
    os.environ[BESIDE_COMPILER] = str(Path(compiler).parent)
    system = [] if os.name == "nt" else system_folders(compiler)
    here = lexer.REPO.as_posix()
    for entry in database:
        file = Path(entry["file"]).as_posix()
        if not file.lower().startswith(here.lower() + "/"):
            continue
        rel = file[len(here) + 1:]
        if not rel.startswith(("projects/", "tools/")) or rel.endswith(".rc") or rel in seen or only not in rel or not (tree / rel).is_file():
            continue
        seen.add(rel)
        words = shlex.split(re.sub(r'\\(?!")', "/", entry["command"]))[1:]
        args, skip = ["-resource-dir", own], False
        # The precompiled header itself is of no use here, the header it was made from is.
        pch = next((w for w in words if w.endswith("cmake_pch.hxx")), None)
        if pch:
            args += ["-include", pch]
        for w in words:
            if skip:
                skip = False
            elif w in _DROP_WITH_VALUE:
                skip = True
            elif w in _DROP or w.replace("\\", "/").lower() == file.lower() or "cmake_pch" in w or w.startswith("-W"):
                pass
            else:
                # Our own folders come from the tree that is read, generated files from the build.
                args.append(re.sub(re.escape(here) + r"/(projects|tools)\b", tree.as_posix() + r"/\1", w))
        result.append((rel, [*args, *system, "-Wno-everything", "-Wshadow", "-ferror-limit=0", "-fsyntax-only"]))
    return result


def _worker(job: tuple[str, list[tuple[str, list[str]]]]) -> list[dict]:
    tree, part = job
    reader, done, result = Reader(Path(tree)), set(), []
    for source, args in part:
        # A header is read once per worker; the sources themselves always.
        result.append(reader.read(source, args, done))
    return result


def take(tree: Path, build: Path, only: str, jobs: int) -> dict:
    todo = commands(build, tree, only)
    if not todo:
        raise SystemExit("no source to read: is there a compile_commands.json, and does --only match?")
    # Which source brings a header in first must not depend on the number of processes.
    parts = [todo[i::PARTS] for i in range(PARTS)]
    facts = {"refs": defaultdict(dict), "shadows": set(), "hides": set(), "errors": [], "conflicts": 0}
    also: dict[str, dict[int, set[str]]] = defaultdict(lambda: defaultdict(set))
    again: dict[str, set[str]] = defaultdict(set)
    with ProcessPoolExecutor(jobs) as pool:
        for results in pool.map(_worker, [(str(tree), p) for p in parts if p]):
            for r in results:
                facts["errors"] += [f"{r['source']}: {e}" for e in r["errors"]]
                for file, refs in r.get("refs", {}).items():
                    for number, target in refs.items():
                        known = facts["refs"][file].setdefault(number, target)
                        if known != target:      # a header read in two ways: keep the smaller, always the same
                            facts["conflicts"] += 1
                            facts["refs"][file][number] = min(known, target)
                            also[file][number] |= {known, target}
                for file, numbers in r.get("also", {}).items():
                    for number, targets in numbers.items():
                        also[file][number] |= targets
                for place, name in r.get("again", {}).items():
                    again[name].add(place)
                facts["shadows"] |= {tuple(s) for s in r.get("shadows", [])}
                facts["hides"] |= {tuple(h) for h in r.get("hides", [])}
    facts["again"] = sorted(sorted(places) for name, places in again.items() if name and len(places) > 1)
    facts["sources"] = [s for s, _ in todo]
    facts["refs"] = {f: {str(n): t for n, t in sorted(r.items())} for f, r in sorted(facts["refs"].items())}
    # Which of several is the smallest depends on the names of the files: all of them are kept for the comparison.
    facts["also"] = {f: {str(n): sorted(t) for n, t in sorted(a.items())} for f, a in sorted(also.items())}
    facts["shadows"], facts["hides"] = sorted(facts["shadows"]), sorted(facts["hides"])
    return facts


def unresolved(facts: dict, tree: Path) -> tuple[int, int]:
    """(identifiers without a declaration, all identifiers) in the files that were read."""
    without = total = 0
    for file, refs in facts["refs"].items():
        for number, text in set(token_offsets((tree / file).read_bytes()).values()):
            if text not in KEYWORDS:
                total += 1
                without += str(number) not in refs
    return without, total


def store(facts: dict, path: Path) -> None:
    with open(path, "wb") as raw, gzip.GzipFile("", "wb", mtime=0, fileobj=raw) as f:
        f.write(json.dumps(facts, separators=(",", ":"), sort_keys=True).encode())


def fetch(path: Path) -> dict:
    return json.loads(gzip.decompress(path.read_bytes()))


def first_places(groups: list[list[str]], moved) -> dict[str, str]:
    """Each declaration of something that is declared several times -> the smallest place among them."""
    return {moved(place): min(map(moved, group)) for group in groups for place in group}


def by_rank(facts: dict) -> dict:
    """The facts with "file@line" (declared by a macro of ours) as "file@1", "file@2" …: a comment above may have got longer."""
    lines: dict[str, set[int]] = defaultdict(set)

    def every():
        for refs in facts["refs"].values():
            yield from refs.values()
        for refs in facts.get("also", {}).values():
            for targets in refs.values():
                yield from targets
    for target in every():
        if "@" in target and "#" not in target and not target.startswith("ext:"):
            file, _, line = target.rpartition("@")
            lines[file].add(int(line))
    rank = {f"{file}@{line}": f"{file}@{i}" for file, found in lines.items() for i, line in enumerate(sorted(found), 1)}
    return {**facts, "refs": {f: {n: rank.get(t, t) for n, t in r.items()} for f, r in facts["refs"].items()},
            "also": {f: {n: [rank.get(t, t) for t in ts] for n, ts in a.items()} for f, a in facts.get("also", {}).items()}}


def differences(before: dict, after: dict, names: NameMap) -> list[str]:
    before, after = by_rank(before), by_rank(after)
    paths = names.paths
    # What could not be read is missing on both sides and would look the same.
    problems = [f"{side} has errors, take it again: {e}" for side, f in (("before", before), ("after", after)) for e in f["errors"][:3]]

    def moved(target: str) -> str:
        file, mark, rest = target.partition("#")
        if not mark:
            file, mark, rest = target.partition("@")
        return paths.get(file, file) + mark + rest if mark and not target.startswith("ext:") else target

    # A namespace or a class that is declared in several headers has one of them as its first declaration, and which one
    # depends on the names of the files. All its declarations count as one place: the smallest of them by its new path.
    first_before, first_after = first_places(before.get("again", []), moved), first_places(after.get("again", []), str)

    def name_free(target: str) -> str:
        """Foreign templates carry our type names in their unique name: only its frame counts."""
        return re.sub(r"\$?@?\w+", "", target) if target.startswith("ext:") else target

    missing = {paths.get(s, s) for s in before["sources"]} - set(after["sources"])
    problems += [f"{s}: not read any more" for s in sorted(missing)]
    count = 0
    for file, refs in before["refs"].items():
        now_file = paths.get(file, file)
        now = after["refs"].get(now_file)
        if now is None:
            problems.append(f"{now_file}: no names found any more")
            continue
        two_before, two_after = before["also"].get(file, {}), after["also"].get(now_file, {})
        for number, target in refs.items():
            count += 1
            other = now.get(number)
            if other is not None and number in two_before:
                # A name that stands for several things, such as a class and its constructor: all of them count. It may stand
                # for fewer afterwards, as `image.image()` when only the function gets another name, but never for a different one.
                left = {name_free(first_before.get(moved(t), moved(t))) for t in two_before[number]}
                right = {name_free(first_after.get(t, t)) for t in two_after.get(number, [other])}
                if not right <= left or (number in two_after and right != left):
                    problems.append(f"{now_file}: token {number}: pointed to {two_before[number]}, now to {two_after.get(number, other)}")
                continue
            if other is None:
                problems.append(f"{now_file}: token {number}: pointed to {target}, now to nothing the compiler knows")
            elif first_after.get(other, other) != first_before.get(moved(target), moved(target)) and name_free(other) != name_free(moved(target)):
                problems.append(f"{now_file}: token {number}: pointed to {target}, now to {other}")
        for number in now.keys() - refs.keys():
            problems.append(f"{now_file}: token {number}: newly points to {now[number]}")
    old = {(paths.get(f, f), n) for f, n in map(tuple, before["shadows"])}
    problems += [f"{f}: token {n}: newly shadows another declaration (-Wshadow)"
                 for f, n in map(tuple, after["shadows"]) if (f, n) not in old]
    old = {(paths.get(f, f), n) for f, n, _ in map(tuple, before["hides"])}
    problems += [f"{f}: token {n}: newly hides a member of the base class {o}"
                 for f, n, o in map(tuple, after["hides"]) if (f, n) not in old]
    print(f"{count} names compared in {len(before['refs'])} files")
    return problems


def macro_clashes(names: NameMap, macros: set[str]) -> list[str]:
    return [f"map: new name '{n}' (for '{old}') is a macro of the platform headers"
            for old, new in names.entries() if not is_text(old) for n in new if n in macros and n != old]


def macros() -> set[str]:
    return set(MACRO_FILE.read_text("utf-8").split()) if MACRO_FILE.is_file() else set()


def rebuild_macros(build: Path) -> None:
    """All macros after windows.h, the Qt and BASS headers; reserved names (_X, __x) left out."""
    database = json.loads((build / "compile_commands.json").read_text("utf-8"))
    entry = next(e for e in database if "BassEngine.cpp" in e["file"])
    words = shlex.split(re.sub(r'\\(?!")', "/", entry["command"]))
    keep = [words[0]] + [w for i, w in enumerate(words) if w.startswith(("-I", "-D", "-std", "-f"))
                         and "cmake_pch" not in w or words[i - 1] == "-isystem" or w == "-isystem"]
    with tempfile.TemporaryDirectory() as tmp:
        probe = Path(tmp) / "probe.cpp"
        probe.write_text("#include <windows.h>\n#include <windowsx.h>\n#include <commctrl.h>\n#include <mmsystem.h>\n"
                         "#include <QtCore>\n#include <QtGui>\n#include <QtWidgets>\n#include <bass.h>\n#include <cmath>\n",
                         "utf-8")
        out = subprocess.run([*keep, "-w", "-dM", "-E", str(probe)], capture_output=True, text=True, check=True).stdout
    found = {m for m in re.findall(r"^#define (\w+)", out, re.M) if not re.match(r"_[A-Z_]", m)}
    # Names in capitals with an underscore are constants; ours are written differently.
    found = {m for m in found if not re.fullmatch(r"[A-Z0-9]+(_[A-Z0-9]+)+_?", m)}
    MACRO_FILE.write_text("\n".join(sorted(found)) + "\n", "utf-8", newline="\n")
    print(f"{len(found)} macros -> {MACRO_FILE}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--take", type=Path)
    ap.add_argument("--compare", type=Path, nargs=2)
    ap.add_argument("--macros", action="store_true")
    ap.add_argument("--map", type=Path)
    ap.add_argument("--tree", type=Path, default=lexer.REPO)
    ap.add_argument("--build", type=Path, default=lexer.REPO / DEFAULT_BUILD)
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=min(12, max(1, (os.cpu_count() or 2) - 1)))
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if a.macros:
        rebuild_macros(a.build)
        return 0
    if a.take:
        start = time.time()
        facts = take(a.tree.resolve(), a.build, a.only, a.jobs)
        store(facts, a.take)
        print(f"{len(facts['sources'])} sources, {len(facts['refs'])} files, "
              f"{sum(map(len, facts['refs'].values()))} names, {len(facts['shadows'])} shadowings, "
              f"{len(facts['hides'])} hidden members, {facts['conflicts']} read in two ways, "
              f"{len(facts['errors'])} errors, {time.time() - start:.0f} s")
        without, total = unresolved(facts, a.tree.resolve())
        print(f"{without} of {total} identifiers have no declaration (macros, templates, other platforms)")
        for e in facts["errors"][:a.limit]:
            print("error:", e)
        return 3 if facts["errors"] else 0
    if not a.compare:
        ap.error("--take, --compare or --macros")
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    before, after = fetch(a.compare[0]), fetch(a.compare[1])
    problems = differences(before, after, names) + macro_clashes(names, macros())
    known = {e.split(": ", 1)[-1] for e in before["errors"]}
    problems += [f"new error: {e}" for e in after["errors"] if e.split(": ", 1)[-1] not in known]
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(problems)} problems: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
