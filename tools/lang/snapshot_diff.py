"""V1, V2, V3: compare a snapshot of the program with the reference taken before.

    LUMIVIZ_LANG_SNAPSHOT=<folder>  LumiViz.IntegrationTests --test-suite="Lang snapshot*"
        writes the snapshot: ui_*.txt (V1), files_*.txt (V2), ids_*.txt (V3)

    python tools/lang/snapshot_diff.py <reference folder> <folder> [--map <file>]
        Nothing may differ. Files, lines and their order count.

Each line is "key<tab>value". Class names inside the keys follow the map of
code_diff.py; the values never do. A difference made on purpose is listed in
expected_changes.txt, exactly as this script prints it, below a "#" line with the
reason. An entry that does not occur is a problem as well: the list cannot hide
anything else.

Exit 0 = as intended, 2 = differences, 3 = something is missing.
"""
from __future__ import annotations

import argparse
import difflib
import re
import sys
from collections import Counter
from pathlib import Path

from code_diff import NameMap

EXPECTED_FILE = Path(__file__).with_name("expected_changes.txt")
PREFIXES = ("ui_", "files_", "ids_")


def files_in(folder: Path) -> list[str]:
    return sorted(p.name for p in folder.glob("*.txt") if p.name.startswith(PREFIXES))


def read(path: Path) -> list[str]:
    return path.read_text("utf-8").splitlines()


def rename_keys(lines: list[str], names: NameMap, file: str = "ui_") -> list[str]:
    """Only class names: a key also holds object names and field names, and those stay. The keys of files_*.txt are paths."""
    if file.startswith("files_"):
        return lines
    classes = {old: new[0] for old, new in reversed(names.entries()) if old[:1].isupper()}
    if not classes:
        return lines
    result = []
    for line in lines:
        key, tab, value = line.partition("\t")
        # A class stands at the start of a step of the path: "Editor[name]/QLabel#2 text"
        key = re.sub(r"(^|/|::)([A-Za-z_]\w*)", lambda m: m[1] + classes.get(m[2], m[2]), key)
        result.append(key + tab + value)
    return result


def differences(name: str, before: list[str], after: list[str]) -> list[str]:
    if before == after:
        return []
    return [f"{name}: {d}" for d in difflib.unified_diff(before, after, "before", "now", "", "", 0)
            if d[0] in "+-" and not d.startswith(("+++ now", "--- before"))]


def without_expected(problems: list[str], listing: list[str], file: Path = EXPECTED_FILE) -> list[str]:
    """The problems that are not listed, and the entries of the list that did not occur. Also for tests_diff.py and writers.py."""
    left = Counter(problems)
    unused, reason = [], False
    for line in listing:
        if line.startswith("#"):
            reason = True
        elif not line.strip():
            reason = False
        elif not reason:
            raise SystemExit(f"{file.name}: a reason is missing: {line}")
        elif left[line] > 0:
            left[line] -= 1
        else:
            unused.append(f"expected change did not occur: {line}")
    rest = []
    for p in problems:
        if left[p] > 0:
            left[p] -= 1
            rest.append(p)
    return rest + unused


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("reference", type=Path)
    ap.add_argument("folder", type=Path)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--expected", type=Path, default=EXPECTED_FILE)
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    before, now = files_in(a.reference), files_in(a.folder)
    if not before or not now:
        print(f"no snapshot in {a.reference if not before else a.folder}")
        return 3
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    problems = [f"{n}: missing" for n in before if n not in now] + [f"{n}: new" for n in now if n not in before]
    lines = 0
    for name in before:
        if name in now:
            old = rename_keys(read(a.reference / name), names, name)
            lines += len(old)
            problems += differences(name, old, read(a.folder / name))
    if a.expected.is_file():
        problems = without_expected(problems, read(a.expected))
    for p in problems[:a.limit]:
        print(p[:400])
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(before)} files, {lines} lines compared, {len(problems)} differences: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
