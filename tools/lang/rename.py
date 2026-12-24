"""Rename identifiers by a table, declaration by declaration. Literals and comments are never touched.

    python tools/lang/rename.py --names <table> --facts <facts.json.gz> --area <path prefix> [--area ...] [--done ...]
        Rename every name that is declared below --area, at all places, also outside. --facts comes from
        bindings.py --take on this tree, or on an earlier one with the same code apart from names, files and comments.

    python tools/lang/rename.py --names <table> --base <commit> --write-map <file>
        Write the map for code_diff.py, bindings.py and the comparisons with the reference: what each name of
        <commit> is called now. Stops when a name became something the table does not say.

The table has the format of code_diff.py (names, sections, literals, files). A section selects by the file of the
DECLARATION (its path before any renaming, as --area does), so the same word can get two names. "old new" is one name; "old a|b" is not allowed here.

A name in C++ follows its declaration as the compiler sees it. Names it could not resolve (dependent members in
templates, macros, branches of another platform) become what the same name became elsewhere in the file, else what
the table says for this file, as soon as a declaration of the name lies below --area. A section "[namespace]" holds the names of namespaces, which may differ from a
variable of the same name. Lines "file:number new" in --places override single places; the number is
that of bindings.py, the file its path before any renaming. An overriding method goes with the virtual one, wherever it is declared.
Scripts and CMake files have no declarations: there a name follows the table when the file is below --area.
Exit 0 = done, 2 = something was not decided.
"""
from __future__ import annotations

import argparse
import io
import re
import sys
import tokenize
from collections import Counter, defaultdict
from pathlib import Path

import bindings
import lexer
from code_diff import NameMap, as_entry, is_text

_VIRTUAL = re.compile(r"\b(virtual|override|final)\b")


_FOREIGN = re.compile(r"/patched/")          # sources of others with changes of ours: only our comments are translated
_INCLUDE = re.compile(rb"\s*#\s*include\b")
_USING = re.compile(r"\busing\s+(?:typename\s+)?(?:::)?(?:\w+::)+$")
_NAMESPACE = re.compile(r"\s*(inline\s+)?namespace\b[\w\s:]*$")


_FORMER: dict[str, str] = {}        # file now -> its path in the table (before it was renamed)


def below(file: str, areas: list[str]) -> bool:
    return any(_FORMER.get(file, file).startswith(a) for a in areas)


def tracked_below(tree: Path) -> list[str]:
    """The source files of a copy of the repository that is no checkout."""
    every = (p.relative_to(tree).as_posix() for d in lexer.SOURCE_DIRS for p in (tree / d).rglob("*") if p.is_file())
    return sorted(f for f in every if lexer.language_of(f) and not lexer._NOT_COVERED.search(f))


def merged(parts: list[NameMap]) -> NameMap:
    """One table out of the files of all steps; a name may stand in one of them only."""
    result = NameMap()
    for part in parts:
        twice = result.names.keys() & part.names.keys() | result.paths.keys() & part.paths.keys()
        if twice:
            raise SystemExit(f"in two tables: {sorted(twice)[:5]}")
        result.names |= part.names
        result.paths |= part.paths
        result.sections += part.sections
    # The longest pattern is the most precise one, whatever the order of the files.
    result.sections.sort(key=lambda s: -max(map(len, s[0])))
    return result


def new_name(names: NameMap, file: str, old: str) -> str | None:
    """What the table says for a name declared in `file`; None = not listed."""
    if file not in _TABLES:
        _TABLES[file] = names.for_file(_FORMER.get(file, file))
    found = _TABLES[file].get(old)
    if found and len(found) != 1:
        raise SystemExit(f"table: '{old}' has several names; use a section for each")
    return found[0] if found else None


_TABLES: dict[str, dict[str, tuple[str, ...]]] = {}


def statement_at(text: str, at: int) -> str:
    """The declaration around a place, up to the next ; or {."""
    start = max(text.rfind(c, 0, at) for c in ";{}") + 1
    ends = [e for e in (text.find(";", at), text.find("{", at)) if e >= 0]
    return text[start:min(ends) if ends else len(text)]


class Tree:
    """The C++ files with the facts of the compiler."""

    def __init__(self, files: dict[str, bytes], refs: dict[str, dict[str, str]]) -> None:
        self.files = files
        self.refs = refs
        self.tokens: dict[str, list[tuple[int, int, str]]] = {}        # file -> (offset, number, name)
        self.spaces: set[str] = set()                                  # places where a namespace is opened or named
        self.virtual: set[str] = set()
        self.using: set[str] = set()                                   # the name in "using a::Name;"
        spaces: list[tuple[str, str]] = []
        names: dict[str, str] = {}                                     # place -> name
        targets = {t for r in refs.values() for t in r.values() if "#" in t and not t.startswith("ext:")}
        for file, raw in files.items():
            seen, rows = set(), []
            for at, (number, name) in sorted(bindings.token_offsets(raw).items(), key=lambda t: -t[0]):
                if number not in seen:          # a destructor stands at its tilde, too: the name itself counts
                    seen.add(number)
                    rows.append((at, number, name))
            self.tokens[file] = rows[::-1]
            text = raw.decode("latin-1")
            for at, number, name in rows:
                place = f"{file}#{number}"
                if _NAMESPACE.match(text[text.rfind("\n", 0, at) + 1:at]):
                    self.spaces.add(place)
                    spaces.append((name, file))
                if _USING.search(text, max(0, at - 200), at) and text[at + len(name.encode()):at + 200].lstrip()[:1] in (";", ","):
                    self.using.add(place)
                elif place in targets:
                    names[place] = name
                    if _VIRTUAL.search(statement_at(text, at)):
                        self.virtual.add(place)
        self.opened: dict[str, set[str]] = defaultdict(set)            # namespace -> files that open it
        for name, file in spaces:
            self.opened[name].add(file)
        # What is declared several times (class A; in one header, the class in another) has a different first
        # declaration from source to source: join them.
        self.first: dict[str, str] = {}
        for place in names:
            file, _, number = place.rpartition("#")
            other = refs.get(file, {}).get(number)
            if other and other != place and other in names:
                self._join(place, other)
        self.members: dict[str, set[str]] = defaultdict(set)           # first place -> files that declare it
        self.declared: dict[str, set[str]] = defaultdict(set)          # name -> files
        self.families: dict[str, set[str]] = defaultdict(set)          # name -> files with a virtual one
        for place, name in names.items():
            file = place.rpartition("#")[0]
            self.members[self._first(place)].add(file)
            self.declared[name].add(file)
            if place in self.virtual:
                self.families[name].add(file)
        self.virtual_first = {self._first(p) for p in self.virtual}
        self.named = names

    def _first(self, place: str) -> str:
        while place in self.first:
            place = self.first[place]
        return place

    def _join(self, a: str, b: str) -> None:
        a, b = self._first(a), self._first(b)
        if a != b:
            self.first[max(a, b)] = min(a, b)

    def is_namespace(self, file: str, number: int, name: str, at: int) -> bool:
        if f"{file}#{number}" in self.spaces:
            return True
        target = self.refs.get(file, {}).get(str(number), "")
        if "#" in target:
            return target in self.spaces
        raw = self.files[file]
        end = at + len(name.encode())
        line = raw[raw.rfind(b"\n", 0, at) + 1:at].decode("latin-1")
        return name in self.opened and (raw[end:end + 2] == b"::" or bool(re.search(r"\bnamespace\b[^;]*$", line)))

    def is_known(self, file: str, number: int) -> bool:
        """False also for "using a::Name;" and what points there: the line brings a name in, it declares nothing."""
        target = self.refs.get(file, {}).get(str(number))
        return bool(target) and f"{file}#{number}" not in self.using and target not in self.using

    def owners(self, file: str, number: int, name: str) -> set[str] | None:
        """The files whose declarations decide about this place; None = foreign."""
        target = self.refs.get(file, {}).get(str(number))
        if target and target.startswith("ext:"):
            return None
        if not self.is_known(file, number):
            target = None
        if target and "#" in target and target in self.named:
            first = self._first(target)
            return self.families[name] | self.members[first] if first in self.virtual_first else self.members[first]
        if target:
            return {re.split("[#@]", target)[0]}
        known = self.declared.get(name, set())
        return {file} if file in known or not known else known


def rename_cpp(tree: Tree, names: NameMap, areas: list[str], places: dict[tuple[str, int], str]) -> dict[str, bytes]:
    result = {}
    spaces = {old: new for patterns, part in names.sections if patterns == ("namespace",) for old, new in part.items()}

    def decided(owners: set[str], name: str) -> str | None:
        # A name of its own for one of the declarations goes before the common one.
        said = [new_name(names, f, name) for f in sorted(owners)]
        return next((n for n in said if n != names.names.get(name, (None,))[0]), said[0])

    for file, rows in tree.tokens.items():
        if _FOREIGN.search(file):
            continue
        raw, new, open_places = tree.files[file], {}, []
        same: dict[str, Counter] = defaultdict(Counter)       # name -> what the resolved places of this file became
        for at, number, name in rows:
            if (_FORMER.get(file, file), number) in places:
                new[number] = places[_FORMER.get(file, file), number]
            elif _INCLUDE.match(raw[raw.rfind(b"\n", 0, at) + 1:at]):
                continue
            elif tree.is_namespace(file, number, name, at):
                if name in spaces and any(below(f, areas) for f in tree.opened[name] | {file}):
                    new[number] = spaces[name][0]
            elif not tree.is_known(file, number):
                open_places.append((at, number, name))
            else:
                owners = tree.owners(file, number, name)
                if owners is not None:
                    to = decided(owners, name) if any(below(f, areas) for f in owners) else None
                    same[name][to or name] += 1
                    if to:
                        new[number] = to
        for at, number, name in open_places:
            if name in same:
                new[number] = same[name].most_common(1)[0][0]
                continue
            if any(below(f, areas) for f in tree.owners(file, number, name) or ()) and (to := new_name(names, file, name)):
                new[number] = to
        out, last = [], 0
        for at, number, name in rows:
            if new.get(number, name) != name:
                out += [raw[last:at], new[number].encode()]
                last = at + len(name.encode())
        if last:
            result[file] = b"".join(out) + raw[last:]
    return result


def rename_script(file: str, text: str, table: dict[str, tuple[str, ...]]) -> str:
    """Python and CMake: by the table alone. Text and comments stay."""
    lines = text.split("\n")
    if lexer.language_of(file) == "python":
        spots = [(t.start[0], t.start[1], t.string) for t in tokenize.generate_tokens(io.StringIO(text).readline)
                 if t.type == tokenize.NAME and t.string in table]
    else:
        spots, number = [], 1
        for m in lexer._CMAKE.finditer(text):
            if m.group("ident") in table:
                before = text[:m.start()]
                spots.append((before.count("\n") + 1, m.start() - before.rfind("\n") - 1, m.group()))
        del number
    for row, column, name in reversed(spots):
        line = lines[row - 1]
        lines[row - 1] = line[:column] + table[name][0] + line[column + len(name):]
    return "\n".join(lines)


def became(base: str | None, names: NameMap, now: dict[str, str] | None = None) -> dict[str, dict[str, set[str]]]:
    """file of the base -> old name -> what stands in its places now (the name itself, where it stayed)."""
    result: dict[str, dict[str, set[str]]] = {}
    listed = {old for old, new in names.entries() if is_text(old) and new != (old,)}
    for file in lexer.tracked_files(base):
        here = names.paths.get(file, file)
        if now is None and not (lexer.REPO / here).is_file():
            raise SystemExit(f"{file}: not there any more, a line for the file is missing in the table")
        old = [t for t in lexer.lex(file, lexer.read_source(file, base)) if t.kind != "comment"]
        new = [t for t in lexer.lex(here, lexer.read_source(here) if now is None else now[here]) if t.kind != "comment"]
        if len(old) != len(new):
            raise SystemExit(f"{here}: {len(old)} tokens before, {len(new)} now: more than names has changed")
        found: dict[str, set[str]] = defaultdict(set)
        for a, b in zip(old, new):
            if a.kind == b.kind == "ident":
                found[a.text].add(b.text)
            elif a.kind == b.kind == "string" and as_entry(a.text) in listed:
                found[as_entry(a.text)].add(as_entry(b.text))
        result[file] = found
    return result


def compact(found: dict[str, dict[str, set[str]]]) -> dict[str, dict[str, str]]:
    """pattern -> old -> "a|b". The widest folder in which a name became the same everywhere; "" = everywhere."""
    where: dict[str, dict[str, tuple[str, ...]]] = defaultdict(dict)
    for file, pairs in found.items():
        for old, new in pairs.items():
            where[old][file] = tuple(sorted(new, key=lambda n: (n == old, n)))
    result: dict[str, dict[str, str]] = defaultdict(dict)

    def put(old: str, places: dict[str, tuple[str, ...]], prefix: str) -> None:
        kinds = set(places.values())
        if kinds == {(old,)}:
            return
        if len(kinds) == 1:
            pattern = next(iter(places)) if len(places) == 1 and prefix else prefix + "*" if prefix else ""
            result[pattern][old] = "|".join(next(iter(kinds)))
            return
        deeper: dict[str, dict[str, tuple[str, ...]]] = defaultdict(dict)
        for file, new in places.items():
            head, slash, _ = file[len(prefix):].partition("/")
            deeper[prefix + head + slash][file] = new
        for part, rest in deeper.items():
            put(old, rest, part)
    for old, places in where.items():
        if any(new != (old,) for new in places.values()):
            put(old, places, "")
    return result


def write_map(names: NameMap, found: dict[str, dict[str, set[str]]], existing: set[str], texts: set[str]) -> tuple[str, list[str]]:
    """The map and what the table does not say. `existing` are the names of the base, `texts` its literals."""
    said: dict[str, set[str]] = defaultdict(set)
    for old, new in names.entries():
        said[old] |= set(new)
    problems = sorted({f"{file}: '{old}' became '{n}', the table does not say so" for file, pairs in found.items()
                       for old, new in pairs.items() for n in new if n != old and n not in said[old]})
    olds = {old for part in compact(found).values() for old in part}
    out = [f"{o} {n}" for o, n in sorted(names.paths.items())]
    # Texts that stay although a name of the same wording changes.
    out += [f"{o} {o}" for o, n in sorted(names.names.items()) if is_text(o) and n == (o,) and o in texts]

    def entry(old: str, new: str) -> str:
        parts = [n + "!" if n != old and n in existing and n not in olds else n for n in new.split("|")]
        return f"{old} {'|'.join(parts)}"
    tables = compact(found)
    out += [entry(o, n) for o, n in sorted(tables.pop("", {}).items())]
    for pattern, part in sorted(tables.items()):
        out += [f"[{pattern}]", *(entry(o, n) for o, n in sorted(part.items()))]
    return "\n".join(out) + "\n", problems


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--names", type=Path, action="append", required=True)
    ap.add_argument("--facts", type=Path)
    ap.add_argument("--area", action="append", default=[])
    ap.add_argument("--places", type=Path)
    ap.add_argument("--tree", type=Path, default=lexer.REPO)
    ap.add_argument("--base")
    ap.add_argument("--write-map", type=Path)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    names = merged([NameMap.parse(p.read_text("utf-8")) for p in a.names])
    # A file is renamed in its own step: until then its old path counts.
    names.paths = {old: new for old, new in names.paths.items() if (a.tree / new).is_file() and not (a.tree / old).is_file()}
    _FORMER.update({new: old for old, new in names.paths.items()})
    if a.write_map:
        there = set(lexer.tracked_files(a.base))
        names.paths = {old: new for old, new in names.paths.items() if old in there}
        found = became(a.base, names)
        texts = {as_entry(t.text) for f in lexer.tracked_files(a.base) for t in lexer.lex(f, lexer.read_source(f, a.base)) if t.kind == "string"}
        text, problems = write_map(names, found, {o for pairs in found.values() for o in pairs}, texts)
        a.write_map.write_text(text, "utf-8", newline="\n")
        for p in problems[:40]:
            print(p)
        print(f"{text.count(chr(10))} lines -> {a.write_map}, {len(problems)} names against the table")
        return 2 if problems else 0
    if not a.facts or not a.area:
        ap.error("--facts and --area, or --base and --write-map")
    files = [f for f in (lexer.tracked_files() if a.tree == lexer.REPO else tracked_below(a.tree)) if (a.tree / f).is_file()]
    cpp = {f: (a.tree / f).read_bytes() for f in files if lexer.language_of(f) == "cpp"}
    places = {}
    for line in a.places.read_text("utf-8").splitlines() if a.places else ():
        if line.strip() and not line.startswith("#"):
            place, new = line.split()[:2]
            file, _, number = place.rpartition(":")
            places[file, int(number)] = new
    refs = bindings.fetch(a.facts)["refs"]
    if names.paths:           # facts of an earlier step: no token has moved, only files have
        def now(place: str) -> str:
            file, mark, rest = place.partition("#")
            return names.paths.get(file, file) + mark + rest if mark and not place.startswith("ext:") else place
        refs = {names.paths.get(f, f): {n: now(t) for n, t in r.items()} for f, r in refs.items()}
    changed = rename_cpp(Tree(cpp, refs), names, a.area, places)
    for file in files:
        if file not in cpp and below(file, a.area) and lexer.language_of(file) in ("python", "cmake"):
            raw = (a.tree / file).read_bytes()
            new = rename_script(file, raw.decode("utf-8"), names.for_file(_FORMER.get(file, file))).encode()
            if new != raw:
                changed[file] = new
    for file, raw in changed.items():
        (a.tree / file).write_bytes(raw)
    print(f"{len(changed)} files changed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
