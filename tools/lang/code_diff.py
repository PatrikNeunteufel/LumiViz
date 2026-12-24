"""K1 and K3: prove that a conversion step changed only what it was meant to change.

Compares the working tree (or a second commit) with an earlier commit, token by token.
Works without a build, so it also covers branches behind #ifdef and the scripts.
Taken over from UART (tools/lang) and extended for the size of LumiViz.

    python tools/lang/code_diff.py --base <commit> --mode comments
        Only comments (and Python docstrings) may differ.

    python tools/lang/code_diff.py --base <commit> --mode names --map <file>
        Comments may differ, and names exactly as listed in the map file:
            oldName newName                      an identifier
            oldName newName|otherName            one word, several meanings in a file:
                                                 any of them; bindings.py proves which
            path/to/Old.cpp path/to/New.cpp      a file; #include and CMake follow it
            "old text" "new text"                a literal that is exactly this text:
                                                 test names, environment variables
            f"old piece" f"new piece"            a piece of a Python f-string between its fields
        A line "[pattern ...]" starts a section: its names apply only to files (old path)
        that match a pattern ("*" also matches "/"). The first section with the name wins,
        names above all sections come last.
        A renamed name that also stands alone in a literal must be listed as a literal,
        too ("name" "name" = the text stays): somebody may look it up by its text.

    python tools/lang/code_diff.py --base <commit> --mode wrap
        Comments may differ, and a literal may be wrapped in tr(), translate() or a NOOP
        macro. The text itself stays byte for byte (part C of the plan).

Options: --head <commit> instead of the working tree, --in <path prefix>,
--skip <file> (repeatable; named in the output), --pairs <file> writes every
(old, new) name that occurred. Exit 0 = as intended, 2 = other differences.
"""
from __future__ import annotations

import argparse
import fnmatch
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

import lexer
from lexer import Token

MODES = ("comments", "names", "wrap")
_COMPOUND = re.compile(r"[a-z0-9][A-Z]")
_TEXT = r""" f?"(?:\\.|[^"\\])*" | '(?:\\.|[^'\\])*' """.replace(" ", "")
_ENTRY = re.compile(rf"""({_TEXT}|[^\s"']+)\s+({_TEXT}|[^\s"']+)\s*(?:#.*)?$""")
_BOM = b"\xef\xbb\xbf"

# A literal alone in one of these calls is the same text with another type.
_WRAPPERS = {"QStringLiteral", "QLatin1String", "QString", "tr", "QT_TR_NOOP",
             "QT_TRANSLATE_NOOP", "translate"}
_WITH_CONTEXT = ("QT_TRANSLATE_NOOP", "translate")


def is_text(entry: str) -> bool:
    """A literal in the map, not a name or a file."""
    return entry[:1] in "\"'" or entry[:2] == 'f"'


def as_entry(token: str) -> str:
    """A literal token the way the map writes it. The pieces of an f-string have no quotes of their own."""
    if re.match(r"""(?i)[rbut]*["']|u8R?["']|[uUL]R?["']|R"|@["']|\[=*\[""", token):
        q = next((q for q in ('"""', "'''", '"', "'") if token.startswith(q)), "")
        if len(token) >= 2 * len(q) and token.endswith(q):
            return token         # else a piece that begins with quotes, as in f'"""{text}'
    return 'f"' + token.replace('"', '\\"') + '"'


@dataclass
class NameMap:
    names: dict[str, tuple[str, ...]] = field(default_factory=dict)      # apply to every file
    sections: list[tuple[tuple[str, ...], dict[str, tuple[str, ...]]]] = field(default_factory=list)
    paths: dict[str, str] = field(default_factory=dict)
    confirmed: set[str] = field(default_factory=set)     # new names that may already exist

    @staticmethod
    def parse(text: str) -> "NameMap":
        result = NameMap()
        current = result.names
        for no, line in enumerate(text.splitlines(), 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if line.startswith("["):
                patterns = tuple(line[1:-1].split())
                if not line.endswith("]") or not patterns:
                    raise SystemExit(f"map line {no}: expected '[pattern ...]'")
                current = {}
                result.sections.append((patterns, current))
                continue
            m = _ENTRY.match(line)
            if not m:
                raise SystemExit(f"map line {no}: expected 'old new'")
            old, new = m.groups()
            if is_text(old) != is_text(new):
                raise SystemExit(f"map line {no}: quotes on one side only")
            if is_text(old):
                values: tuple[str, ...] = (new,)
            elif "/" in old:
                if old in result.paths:
                    raise SystemExit(f"map line {no}: '{old}' is listed twice")
                if new in result.paths.values():
                    raise SystemExit(f"map line {no}: two files become '{new}'")
                result.paths[old] = new
                continue
            else:
                values = tuple(n.rstrip("!") for n in new.split("|"))
                result.confirmed |= {n[:-1] for n in new.split("|") if n.endswith("!")}
                if not all(re.fullmatch(r"[^\W\d]\w*", n) for n in (old, *values)):
                    raise SystemExit(f"map line {no}: not an identifier")
            if old in current:
                raise SystemExit(f"map line {no}: '{old}' is listed twice")
            current[old] = values
        return result

    def for_file(self, file: str) -> dict[str, tuple[str, ...]]:
        """The names that apply to one file (its path before the renaming)."""
        result: dict[str, tuple[str, ...]] = {}
        for patterns, names in self.sections:
            if any(fnmatch.fnmatchcase(file, p) for p in patterns):
                for old, new in names.items():
                    result.setdefault(old, new)
        for old, new in self.names.items():
            result.setdefault(old, new)
        return result

    def entries(self) -> list[tuple[str, tuple[str, ...]]]:
        return [e for part in (self.names, *(n for _, n in self.sections)) for e in part.items()]

    def files_named(self) -> dict[str, list[tuple[list[str], list[str]]]]:
        """Old file name -> (old path parts, new path parts) of every renamed file."""
        if not hasattr(self, "_files"):
            self._files: dict[str, list[tuple[list[str], list[str]]]] = defaultdict(list)
            for old, new in self.paths.items():
                self._files[old.rsplit("/", 1)[-1]].append((old.split("/"), new.split("/")))
        return self._files

    def follows_file(self, old_text: str, new_text: str) -> bool:
        """new_text is old_text with the path of renamed files replaced, as far as it is given."""
        found = [f for f in re.findall(r"[\w.\- ]+\.\w+", old_text) if f in self.files_named()]
        texts = {old_text}
        for file in found:
            following = set()
            for old, new in self.files_named()[file]:
                for text in texts:
                    # The longest part of the old path that stands in the text decides.
                    for n in range(len(old), 0, -1):
                        part = "/".join(old[-n:])
                        if re.search(rf"(?<![\w.]){re.escape(part)}(?!\w)", text):
                            if len(new) >= n:
                                following.add(re.sub(rf"(?<![\w.]){re.escape(part)}(?!\w)",
                                                     "/".join(new[-n:]), text))
                            break
            texts = following or texts
        return bool(found) and new_text in texts and new_text != old_text


def powershell_text(text: str, names: dict[str, tuple[str, ...]]) -> str:
    """Variables inside a PowerShell literal are code."""
    return re.sub(r"(\$\{?(?:script:|global:)?)(\w+)",
                  lambda m: m.group(1) + names.get(m.group(2), (m.group(2),))[0], text)


def _code(name: str, source: str) -> list[Token]:
    return [t for t in lexer.lex(name, source) if t.kind != "comment"]


def _merge_texts(tokens: list[Token], lang: str | None) -> list[Token]:
    """Turn every literal, with its adjacent parts and wrappers, into one 'text' token."""
    out: list[Token] = []
    for t in tokens:
        if t.kind != "string":
            out.append(t)
            continue
        value = lexer.literal_value(t.text, lang)
        if lang in ("cpp", "python") and out and out[-1].kind == "text":
            out[-1] = Token("text", out[-1].text + value, out[-1].line)
        else:
            out.append(Token("text", value, t.line))
    if lang != "cpp":
        return out

    # wrapper ( text )  and  NOOP ( "Context" , text )
    changed = True
    while changed:
        changed = False
        result: list[Token] = []
        i = 0
        while i < len(out):
            if out[i].kind == "ident" and out[i].text in _WRAPPERS \
                    and i + 3 < len(out) and out[i + 1].text == "(":
                j = i + 2
                if out[i].text in _WITH_CONTEXT and out[j].kind == "text" and out[j + 1].text == ",":
                    j += 2
                end = j + 1
                if out[i].text in ("tr", "translate") and end + 2 < len(out) and out[end].text == "," \
                        and out[end + 1].kind == "text":
                    end += 2                 # tr("Open", "verb"): the comment is not shown
                if out[j].kind == "text" and end < len(out) and out[end].text == ")":
                    # QObject::tr / QCoreApplication::translate: the scope goes as well.
                    while len(result) >= 3 and result[-1].text == ":" and result[-2].text == ":" \
                            and result[-3].text in ("QObject", "QCoreApplication"):
                        del result[-3:]
                    result.append(Token("text", out[j].text, out[j].line))
                    i, changed = end + 1, True
                    continue
            result.append(out[i])
            i += 1
        out = result
    return out


def compare(name: str, old: str, new: str, mode: str, names: NameMap | None = None,
            old_name: str | None = None, pairs: Counter | None = None) -> list[str]:
    """Differences the mode does not allow, as readable lines. Empty = as intended."""
    lang = lexer.language_of(name)
    before, after = _code(old_name or name, old), _code(name, new)
    problems: list[str] = []
    here = names.for_file(old_name or name) if mode == "names" and names else {}
    if mode == "wrap":
        before, after = _merge_texts(before, lang), _merge_texts(after, lang)
    became: dict[str, set[str]] = defaultdict(set)

    def allowed(a: Token, b: Token) -> bool:
        if a.kind == "ident" or (lang == "cmake" and a.text in here):
            became[b.text].add(a.text)
            if a.text in here:          # a listed name has to change, else a place was forgotten
                if pairs is not None and a.text != b.text:
                    pairs[a.text, b.text] += 1
                return b.text in here[a.text]
            return a.text == b.text
        if a.kind == "string" and mode == "names":
            if as_entry(a.text) in here:
                return as_entry(b.text) == here[as_entry(a.text)][0]
            if names and names.follows_file(a.text, b.text):
                return True
            if lang == "powershell":
                return b.text == powershell_text(a.text, here)
            return a.text == b.text and not (names and _forgotten_path(names, a.text))
        return a.text == b.text

    for a, b in zip(before, after):
        if a.kind == b.kind and allowed(a, b):
            continue
        problems.append(f"{name}:{b.line}: code differs (base line {a.line}): "
                        f"{a.text[:80]!r} -> {b.text[:80]!r}")
        if a.kind != "ident" or b.kind != "ident" or len(problems) >= 20:
            return problems      # everything after a shift is noise
    if len(before) != len(after):
        longer, what = (before, "removed") if len(before) > len(after) else (after, "added")
        t = longer[min(len(before), len(after))]
        problems.append(f"{name}:{t.line}: code {what} at the end: {t.text[:80]!r}")
    if lang != "cpp":            # C++: bindings.py knows whether the scopes are different ones
        problems += [f"{name}: {' and '.join(sorted(olds))} both become '{new_name}'"
                     for new_name, olds in sorted(became.items()) if len(olds) > 1]
    return problems


def _forgotten_path(names: NameMap, text: str) -> bool:
    """An #include or a CMake entry that still names a renamed file by its full old path."""
    if text[:1] != '"' or "/" not in text and "." not in text:
        return False
    for old, new in names.files_named().get(text.strip('"').rsplit("/", 1)[-1], ()):
        part = text.strip('"').split("/")
        if old[-len(part):] == part and new[-len(part):] != part:
            return True
    return False


def collisions(names: NameMap, base_identifiers: set[str]) -> list[str]:
    """New names that exist already: allowed only when confirmed with '!'."""
    olds = {o for o, _ in names.entries()}
    return [f"map: new name '{n}' (for '{old}') already exists in the base"
            for old, new in names.entries() if not is_text(old) for n in new
            if n in base_identifiers and n not in names.confirmed and n != old and n not in olds]


def texts_left(names: NameMap, where: dict[str, set[str]]) -> list[str]:
    """Renamed compound names that a literal still calls by the old name."""
    problems = []
    for old in sorted({o for o, n in names.entries() if (o,) != n and _COMPOUND.search(o) and not is_text(o)}):
        text = f'"{old}"'
        rest = sorted(f for f in where.get(text, ()) if text not in names.for_file(f))
        if rest:
            problems.append(f"map: '{old}' is renamed, but the text {text} stays in {', '.join(rest)}")
    return problems


def unused(names: NameMap, where: dict[str, set[str]]) -> list[str]:
    """Entries no file needs."""
    problems = [f"map: '{old}' does not exist in the base" for old in names.names if old not in where]
    for patterns, part in names.sections:
        for old in part:
            if not any(fnmatch.fnmatchcase(f, p) for f in where.get(old, ()) for p in patterns):
                problems.append(f"map: '{old}' does not exist in [{' '.join(patterns)}]")
    return problems


def bom_changed(name: str, old: bytes, new: bytes) -> list[str]:
    """Line ends are normalised by .gitattributes; the byte order mark is not."""
    return [] if old.startswith(_BOM) == new.startswith(_BOM) else [f"{name}: byte order mark changed"]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--base", required=True, help="commit to compare with")
    ap.add_argument("--head", help="commit instead of the working tree")
    ap.add_argument("--mode", required=True, choices=MODES)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--in", dest="prefix", default="")
    ap.add_argument("--skip", action="append", default=[])
    ap.add_argument("--pairs", type=Path)
    ap.add_argument("--limit", type=int, default=100)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if (a.mode == "names") != bool(a.map):
        ap.error("--mode names needs --map, and only that mode")

    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    every_base = lexer.tracked_files(a.base)
    base_files = {f for f in every_base if f.startswith(a.prefix)}
    now_files = {f for f in lexer.tracked_files(a.head) if f.startswith(a.prefix)}

    problems: list[str] = [f"map: '{p}' does not exist in the base" for p in names.paths
                           if lexer.language_of(p) and p not in every_base]
    if a.mode == "names":
        where: dict[str, set[str]] = defaultdict(set)
        for f in every_base:
            for t in lexer.lex(f, lexer.read_source(f, a.base)):
                if t.kind in ("ident", "string"):
                    where[t.text if t.kind == "ident" else as_entry(t.text)].add(f)
        problems += collisions(names, set(where)) + texts_left(names, where) + unused(names, where)

    pairs: Counter = Counter()
    compared = changed = 0
    for old_file in sorted(base_files):
        file = names.paths.get(old_file, old_file)
        if file in a.skip:
            print(f"skipped: {file}")
            now_files.discard(file)
            continue
        if file not in now_files:
            problems.append(f"{old_file}: missing now")
            continue
        now_files.discard(file)
        compared += 1
        problems += bom_changed(file, lexer.raw_bytes(old_file, a.base), lexer.raw_bytes(file, a.head))
        old, new = lexer.read_source(old_file, a.base), lexer.read_source(file, a.head)
        if old == new and a.mode != "names":
            continue
        changed += old != new
        problems += compare(file, old, new, a.mode, names, old_file, pairs)
    problems += [f"{f}: new file" for f in sorted(now_files) if f not in a.skip]

    if a.pairs:
        a.pairs.write_text("".join(f"{o} {n} {c}\n" for (o, n), c in sorted(pairs.items())), "utf-8", newline="\n")
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{compared} files compared with {a.base}, {changed} changed, {len(problems)} problems "
          f"({a.mode}): {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
