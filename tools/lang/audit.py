"""R1: what is still German in the sources, by folder and by kind.

    python tools/lang/audit.py                          table on the console
    python tools/lang/audit.py --list ident --in projects/libs/     every hit with its line
    python tools/lang/audit.py --words ident            the German words by frequency
    python tools/lang/audit.py --check [--only ident,filename] [--in <path prefix>]
                                                        exit 2 while anything is left

Kinds: comment, ident, filename, testname (doctest cases and suites), string (all other
literals; the texts of the interface are English already, so these are messages of tools
and tests, keys of files and data). --check looks at the first four unless --only says more.

Hits that must stay are in allowed.txt, one rule per line:
    <file pattern> <kind> <regular expression> # reason
    <file pattern> <kind> words:<regular expression> # reason
    <file pattern> <kind> text:<regular expression> # reason
The third form takes the matching text out before the words are looked at, such as the name of
a document in a comment: the rest of the comment still counts. The first form covers a whole hit in which the expression is found, the second only the
German words that match completely: any other German word in the same hit still counts.
A rule that matches nothing any more fails a check over everything.
"""
from __future__ import annotations

import argparse
import fnmatch
import os
import re
import sys
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from typing import NamedTuple

import germanwords
import lexer

ALLOWED_FILE = Path(__file__).with_name("allowed.txt")
KINDS = ("comment", "ident", "filename", "testname", "string")
CHECKED = KINDS[:4]
_TEST_MACROS = {"TEST_CASE", "TEST_SUITE", "SUBCASE", "TEST_CASE_FIXTURE", "TEST_CASE_TEMPLATE"}


class Hit(NamedTuple):
    kind: str
    file: str
    line: int
    text: str
    size: int        # comment: German lines of the block; everything else: 1


class Allowed:
    def __init__(self, listing: str) -> None:
        self.rules: list[tuple[str, str, str, re.Pattern, int]] = []
        self.used: set[int] = set()
        for no, line in enumerate(listing.splitlines(), 1):
            if not line.strip() or line.startswith("#"):
                continue
            rule, _, reason = line.partition(" # ")
            parts = rule.split(None, 2)
            if len(parts) != 3 or not reason.strip() or parts[1] not in (*KINDS, "*"):
                raise SystemExit(f"{ALLOWED_FILE.name}:{no}: expected <files> <kind> <regex> # <reason>")
            form = next((f for f in ("words:", "text:") if parts[2].startswith(f)), "")
            self.rules.append((parts[0], parts[1], form, re.compile(parts[2].strip()[len(form):]), no))

    def covers(self, hit: Hit) -> bool:
        rules = [r for r in self.rules if r[1] in ("*", hit.kind) and fnmatch.fnmatchcase(hit.file, r[0])]
        text, used = hit.text, set()
        for _, _, form, rx, no in rules:
            if form == "text:" and rx.search(text):
                text = rx.sub(" ", text)
                used.add(no)
        left = germanwords.german_words(text)
        for _, _, form, rx, no in rules:
            if form == "text:":
                continue
            if not form:
                if rx.search(hit.text):
                    self.used.add(no)
                    return True
            elif found := {w for w in left if rx.fullmatch(w)}:
                left -= found
                used.add(no)
        if not left and used:
            self.used |= used
        return not left

    def unused(self) -> list[int]:
        return [no for *_, no in self.rules if no not in self.used]


def comment_blocks(tokens) -> list[tuple[int, str]]:
    """Comments on consecutive lines form one block: (first line, text)."""
    blocks: list[list] = []
    end = -1
    for t in tokens:
        if t.kind != "comment":
            continue
        if blocks and end + 1 == t.line:
            blocks[-1][1] += "\n" + t.text
        else:
            blocks.append([t.line, t.text])
        end = t.line + t.text.count("\n")
    return [(line, text) for line, text in blocks]


def hits_of(file: str, source: str) -> list[Hit]:
    tokens, german = lexer.lex(file, source), germanwords.is_german
    result = [Hit("filename", file, 0, file.rsplit("/", 1)[-1], 1)] if german(file.rsplit("/", 1)[-1]) else []
    for line, text in comment_blocks(tokens):
        if size := sum(german(row) for row in text.split("\n")):
            result.append(Hit("comment", file, line, text, size))
    code = [t for t in tokens if t.kind != "comment"]
    for i, t in enumerate(code):
        if t.kind == "ident" and german(t.text):
            result.append(Hit("ident", file, t.line, t.text, 1))
        elif t.kind == "string" and german(t.text):
            j = i - 1
            while j > 0 and code[j].kind == "string":      # a long name in several parts
                j -= 1
            is_test = j > 0 and code[j].text == "(" and code[j - 1].text in _TEST_MACROS
            result.append(Hit("testname" if is_test else "string", file, t.line,
                              lexer.literal_value(t.text, lexer.language_of(file)), 1))
    return result


def _hits_of_files(files: list[str]) -> list[Hit]:
    return [h for f in files for h in hits_of(f, lexer.read_source(f))]


def hits(files: list[str]) -> list[Hit]:
    parts = [files[i::32] for i in range(32)]
    with ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        return sorted(h for part in pool.map(_hits_of_files, parts) for h in part)


def folder_of(file: str) -> str:
    """projects/apps/LumiViz/src/loop -> LumiViz/loop: header and source count together."""
    p = file.split("/")
    if file.startswith("projects/apps/"):
        if p[3] in ("src", "include"):
            return f"{p[2]}/{p[4]}" if len(p) > 5 else p[2]
        return "/".join(p[2:5]) if len(p) > 5 else "/".join(p[2:4])
    return "/".join(p[:3]) if len(p) > 3 else "/".join(p[:-1]) or "(root)"


def table(found: list[Hit]) -> str:
    rows: dict[str, Counter] = defaultdict(Counter)
    for h in found:
        for folder in (folder_of(h.file), "~total"):
            rows[folder][h.kind] += 1
            if h.kind == "comment":
                rows[folder]["lines"] += h.size
    columns = ("comment", "lines", *KINDS[1:])
    width = max(map(len, rows), default=6) + 1
    out = ["folder".ljust(width) + "".join(c.rjust(10) for c in columns)]
    out += [name.strip("~").ljust(width) + "".join(str(row[c]).rjust(10) for c in columns)
            for name, row in sorted(rows.items())]
    out.append(f"\n{len({h.file for h in found})} files, "
               f"{len({h.text for h in found if h.kind == 'ident'})} different identifiers")
    return "\n".join(out)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--in", dest="prefix", default="", help="only files below this path")
    ap.add_argument("--only", default="", help="only these kinds, separated by commas")
    ap.add_argument("--list", choices=KINDS, help="print every hit of one kind")
    ap.add_argument("--words", choices=KINDS, help="print the German words of one kind by frequency")
    ap.add_argument("--check", action="store_true", help="exit 2 while anything is left")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    kinds = set(a.only.split(",")) if a.only else set(CHECKED if a.check else KINDS)
    if unknown := kinds - set(KINDS):
        ap.error(f"unknown kind: {', '.join(sorted(unknown))}")
    files = [f for f in lexer.tracked_files() if f.startswith(a.prefix)]
    if not files:
        ap.error(f"no source file below '{a.prefix}'")

    allowed = Allowed(ALLOWED_FILE.read_text("utf-8") if ALLOWED_FILE.is_file() else "")
    every = [h for h in hits(files) if h.kind in kinds]
    found = [h for h in every if not allowed.covers(h)]

    if a.list or a.words:
        counted: Counter = Counter()
        for h in (h for h in found if h.kind == (a.list or a.words)):
            words = germanwords.german_words(h.text)
            counted.update(words)
            if a.list:
                print(f"{h.file}:{h.line}: [{' '.join(sorted(words))}] {' '.join(h.text.split())[:160]}")
        if a.words:
            for word, n in counted.most_common():
                print(n, word)
        return 0

    print(table(found))
    print(f"{len(every) - len(found)} hits covered by {ALLOWED_FILE.name}")
    if not a.check:
        return 0
    stale = allowed.unused() if not a.prefix and not a.only else []
    for no in stale:
        print(f"{ALLOWED_FILE.name}:{no}: matches nothing any more")
    for h in found[:40]:
        print(f"left: {h.file}:{h.line} {h.kind} {sorted(germanwords.german_words(h.text))[:6]}")
    print("CHECK: " + ("FAIL" if found or stale else "PASS"))
    return 2 if found or stale else 0


if __name__ == "__main__":
    sys.exit(main())
