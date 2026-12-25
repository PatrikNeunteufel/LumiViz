"""R3 and R4: the German texts of the interface, projects/apps/LumiViz/language/lumiviz_de.ts

    python tools/lang/ts.py --check        nothing missing, nothing left over, everything well formed
    python tools/lang/ts.py --update       take new texts of the code into the file, drop those that are gone

lupdate (Qt) finds what stands in tr(). Texts out of tables (`lumi::core::language::trTable`) are in the
context `Table`: --check demands that each of them still stands in the code, in a library or in a
bundled file. That every table text that is shown has an entry is checked by the running program
(test_LanguageGerman.cpp).

Checked per text (R4): placeholders %1 and %n, both forms where a number decides, line breaks,
the mnemonic &, blanks and dots at the end, no straight quotation marks, no ASCII for umlauts, words
the glossary rules out, and the width: a German label may be wider than the English one only up to
the limits below. A text that is the same in both languages must be listed in same_ok.txt.

Needs lupdate in the path. Exit 0 = clean, 2 = findings.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path
from xml.sax.saxutils import escape

REPO = Path(__file__).resolve().parents[2]
APP = REPO / "projects/apps/LumiViz"
FILE = APP / "language/lumiviz_de.ts"
SAME_OK = Path(__file__).with_name("same_ok.txt")
WIDE_OK = Path(__file__).with_name("wide_ok.txt")
TABLE = "Table"
HELP_PAGES = ("src/UI/panels/MultiEffectPanel.cpp", "include/UI/panels/EelScriptEditing.hpp")
SOURCES = ("projects/apps/LumiViz/src", "projects/apps/LumiViz/include", "projects/libs", "asset")

# A label (one line, no sentence) may grow to this many characters: English length -> factor.
WIDTHS = ((4, 12), (10, 2.6), (20, 2.0), (40, 1.7), (80, 1.6))
ASCII_UMLAUT = re.compile(r"\b(?:fuer|ueber\w*|koenn\w*|zurueck\w*|waehl\w*|laeuft|moeglich\w*|geaendert\w*|loesch\w*|schliess\w*|groess\w*)\b", re.I)
RULED_OUT = {"publishen": "weitergeben", "Frame Mode": "Frame-Modus", "Einstellungs-Dialog": "Einstellungen"}

Key = tuple[str, str, str]  # context, source, comment


@dataclass
class Entry:
    forms: list[str] = field(default_factory=list)
    plural: bool = False


def read(path: Path) -> dict[Key, Entry]:
    result: dict[Key, Entry] = {}
    for context in ET.parse(path).getroot().iter("context"):
        name = context.findtext("name") or ""
        for m in context.iter("message"):
            t = m.find("translation")
            if t is not None and t.get("type") in ("vanished", "obsolete"):
                continue
            plural = m.get("numerus") == "yes"
            forms = [f.text or "" for f in t.iter("numerusform")] if plural and t is not None else [(t.text or "") if t is not None else ""]
            result[name, m.findtext("source") or "", m.findtext("comment") or ""] = Entry(forms, plural)
    return result


def write(path: Path, entries: dict[Key, Entry]) -> None:
    out = ['<?xml version="1.0" encoding="utf-8"?>', "<!DOCTYPE TS>", '<TS version="2.1" language="de" sourcelanguage="en">']
    last = None
    text = lambda s: escape(s, {'"': "&quot;", "'": "&apos;"})
    for (context, source, comment), entry in sorted(entries.items()):
        if context != last:
            out += (["</context>"] if last is not None else []) + ["<context>", f"    <name>{text(context)}</name>"]
            last = context
        out.append('    <message numerus="yes">' if entry.plural else "    <message>")
        out.append(f"        <source>{text(source)}</source>")
        if comment:
            out.append(f"        <comment>{text(comment)}</comment>")
        mark = "" if all(entry.forms) and entry.forms else ' type="unfinished"'
        if entry.plural:
            out += [f"        <translation{mark}>", *(f"            <numerusform>{text(f)}</numerusform>" for f in entry.forms), "        </translation>"]
        else:
            out.append(f"        <translation{mark}>{text(entry.forms[0] if entry.forms else '')}</translation>")
        out.append("    </message>")
    out += ["</context>", "</TS>"]
    path.write_text("\n".join(out) + "\n", "utf-8", newline="\n")


def in_code() -> dict[Key, Entry]:
    """What lupdate finds in tr()."""
    with tempfile.TemporaryDirectory(prefix="lumiviz_ts_") as folder:
        out = Path(folder) / "found.ts"
        run = subprocess.run(["lupdate", "-silent", "-no-obsolete", "-locations", "none", str(APP / "src"), str(APP / "include"), "-ts", str(out)],
                             capture_output=True, text=True, encoding="utf-8", errors="replace")
        if run.returncode or not out.is_file():
            raise SystemExit("lupdate failed: " + run.stderr[-800:])
        return read(out)


def all_texts() -> str:
    """Every literal of the code and every text of a bundled file, for the context Table."""
    parts = []
    for folder in SOURCES:
        for path in sorted((REPO / folder).rglob("*")):
            if path.suffix in (".cpp", ".hpp"):
                code = re.sub(r'"[ \t]*(?:\n[ \t]*)+"', "", path.read_text("utf-8", errors="replace"))
                parts.append(re.sub(r"\\x[0-9A-Fa-f]{2}|\\[0-7]{3}|\\.", unescape, code))
            elif path.suffix.startswith(".lv") or path.suffix == ".json":
                parts.append(path.stem)            # a preset is called like its file
                try:
                    strings: list[str] = []
                    collect(json.loads(path.read_text("utf-8-sig")), strings)
                    parts += strings
                except (ValueError, UnicodeDecodeError):
                    continue
    return "\n".join(parts)


def rows_of_help() -> set[str]:
    """The texts the reference pages of the script editor put through trTable: everything but the first argument."""
    literal = r'(?:"(?:\\.|[^"\\])*"\s*)+'
    found = set()
    for path in HELP_PAGES:
        code = (APP / path).read_text("utf-8")
        for call in re.finditer(rf"\b(?:refRow|fnRow|row)\(\s*({literal}(?:,\s*{literal})*)\)", code):
            for part in re.findall(literal, call.group(1))[1:]:
                text = "".join(re.findall(r'"((?:\\.|[^"\\])*)"', part))
                found.add(re.sub(r"\\x[0-9A-Fa-f]{2}|\\[0-7]{3}|\\.", unescape, text))
    return {t for t in found if re.search(r"\w", t)}


def unescape(m: re.Match) -> str:
    t = m.group()
    if t[1] == "x":
        return chr(int(t[2:], 16))
    if t[1].isdigit():
        return chr(int(t[1:], 8))
    return {"n": "\n", "t": "\t", '"': '"', "\\": "\\"}.get(t[1], t)


def collect(value: object, out: list[str]) -> None:
    if isinstance(value, str):
        out.append(value)
    elif isinstance(value, dict):
        for k, v in value.items():
            out.append(k)
            collect(v, out)
    elif isinstance(value, list):
        for v in value:
            collect(v, out)


# Table texts that the program puts together: the whole pattern -> the pieces that stand in the code.
COMPOSED = ((r"(?:CH[1-4]|M[12]) Enabled", (" Enabled",)), (r"[A-G] \(−1 flat, 0 natural, \+1 sharp\)", (" (−1 flat, 0 natural, +1 sharp)",)),
            (r"Bend at pallet 0\.\d\d", ("Bend at pallet ",)), (r"Strength at -\d+ dB", ("Strength at ", " dB")),
            (r"fr \d+", ("fr %1",)),
            (r"Bow force (?:low|high) (?:pp|mf|ff)", ("Bow force low ", "Bow force high ")))


def stands_in(text: str, haystack: str) -> bool:
    for pattern, pieces in COMPOSED:
        if re.fullmatch(pattern, text):
            return all(p in haystack for p in pieces)
    return text in haystack or text.encode("utf-8").decode("latin-1") in haystack


def listed(path: Path) -> set[str]:
    """`text` or `text  # reason` per line; \\n for a line break."""
    if not path.is_file():
        return set()
    return {line.split("  # ")[0].rstrip().replace("\\n", "\n") for line in path.read_text("utf-8").splitlines() if line.strip() and not line.startswith("#")}


def is_label(text: str) -> bool:
    return "\n" not in text and len(text) <= 60 and not re.search(r"[.!?]\s*$|\. |<\w", text) and len(text.split()) <= 7


def allowed_width(source: str) -> int:
    plain = len(re.sub(r"%\d|%n|&(?=\w)", "", source))
    for length, factor in WIDTHS:
        if plain <= length:
            return int(factor if factor == 12 else max(12, plain * factor))
    return int(plain * 1.6)


def findings(key: Key, entry: Entry, same: set[str], wide: set[str]) -> list[str]:
    _, source, _ = key
    found = []
    if entry.plural and len(entry.forms) != 2:
        found.append(f"{len(entry.forms)} forms instead of 2")
    if not entry.forms or not all(entry.forms):
        return found + ["no translation"]
    for german in entry.forms:
        marks = lambda t: Counter(re.findall(r"%L?\d+|%n", t))
        if marks(german) != marks(source) and not (entry.plural and german is entry.forms[0] and marks(german) == {k: v for k, v in marks(source).items() if k != "%n"}):
            found.append("other placeholders")
        if german.count("\n") != source.count("\n") and is_label(source):
            found.append("other line breaks")
        if len(re.findall(r"&(?=\w)", german)) != len(re.findall(r"&(?=\w)", source)) and "&amp;" not in source and "&lt;" not in source:
            found.append("mnemonic & lost or added")
        for side, strip in (("start", str.lstrip), ("end", str.rstrip)):
            gap = lambda t: len(t) - len(strip(t))
            if gap(german) != gap(source):
                found.append(f"other blanks at the {side}")
        ends = lambda t: t.rstrip().endswith(("...", "…"))
        if ends(german) != ends(source):
            found.append("dots at the end lost or added")
        if source.rstrip().endswith(":") != german.rstrip().endswith(":"):
            found.append("colon at the end lost or added")
        if re.search(r'(?<![=\w])"(?!>)', re.sub(r"<[^>]*>", "", german)) and not re.search(r'[{\[]"', german):
            found.append("straight quotation marks")
        if m := ASCII_UMLAUT.search(german):
            found.append(f"ASCII instead of an umlaut: {m.group()}")
        for word, better in RULED_OUT.items():
            if word in german and word not in source:
                found.append(f"'{word}', the glossary says '{better}'")
        if is_label(source) and len(re.sub(r"%\d|%n|&(?=\w)", "", german)) > allowed_width(source) and source not in wide:
            found.append(f"too wide: {len(german)} characters, {allowed_width(source)} allowed")
        if german == source and key[0] == TABLE:
            found.append("needless entry, the same as in English")
        elif german == source and source not in same and re.search(r"[^\W\d_]{2}", re.sub(r"%\d|%n|<[^>]*>", "", source)):
            found.append("the same as in English and not in same_ok.txt")
    return sorted(set(found))


def shortcuts(entries: dict[Key, Entry]) -> list[str]:
    """Two entries of one context (a menu, a dialog) with the same mnemonic, where the English ones differ."""
    found = []
    letters: dict[str, dict[str, set[str]]] = {}
    for (context, source, _), entry in entries.items():
        for text, side in ((source, "en"), (entry.forms[0] if entry.forms else "", "de")):
            if m := re.search(r"&(\w)", text):
                letters.setdefault(context, {}).setdefault(side + m.group(1).lower(), set()).add(source)
    for context, by in letters.items():
        for letter, texts in by.items():
            if letter.startswith("de") and len(texts) > 1 and len(texts) > len(by.get("en" + letter[2:], ())):
                found.append(f"{context}: {sorted(texts)} share the mnemonic &{letter[2:]}")
    return found


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--update", action="store_true")
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    entries = read(FILE) if FILE.is_file() else {}
    code = in_code()
    if a.update:
        fresh = {k: Entry(entries[k].forms if k in entries else e.forms, e.plural) for k, e in code.items()}
        fresh |= {k: e for k, e in entries.items() if k[0] == TABLE}
        write(FILE, fresh)
        print(f"{len(fresh)} texts, {len(fresh.keys() - entries.keys())} new, {len(entries.keys() - fresh.keys())} gone")
        entries = fresh
    problems = [f"{k[0]}: not in the file: {k[1]!r}" for k in sorted(code.keys() - entries.keys())]
    problems += [f"{k[0]}: no longer in the code: {k[1]!r}" for k in sorted(entries.keys() - code.keys()) if k[0] != TABLE]
    problems += [f"{TABLE}: no entry for the reference page: {t!r}" for t in sorted(rows_of_help() - {k[1] for k in entries if k[0] == TABLE} - listed(SAME_OK))]
    haystack = all_texts()
    problems += [f"{TABLE}: stands nowhere: {k[1]!r}" for k in sorted(entries) if k[0] == TABLE and not stands_in(k[1], haystack)]
    same, wide = listed(SAME_OK), listed(WIDE_OK)
    for key, entry in sorted(entries.items()):
        problems += [f"{key[0]}: {key[1]!r}: {f}" for f in findings(key, entry, same, wide)]
    problems += shortcuts(entries)
    german = {t for e in entries.values() for t in e.forms}
    sources = {k[1] for k in entries}
    problems += [f"same_ok.txt: {t!r} stands nowhere" for t in sorted(same - sources)
                 if not all(word in haystack for word in re.findall(r"[^\W\d_]{3,}", t))]
    problems += [f"wide_ok.txt: {t!r} is not among the texts" for t in sorted(wide - sources)]
    for p in problems[: a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"… and {len(problems) - a.limit} more")
    print(f"{len(entries)} texts, {len(german)} different German ones, {len(problems)} findings: {'PASS' if not problems else 'FAIL'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
