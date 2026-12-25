"""V4: the same tests with the same result, before and after.

    <test program> -r=xml -d -o=<file.xml>        one or more files per side, one per program or part

    python tools/lang/tests_diff.py --take result.json run1.xml [run2.xml ...]
        Condense a run: per case the number of checks, the result and the messages.

    python tools/lang/tests_diff.py --compare before.json after.json [--map <file>]
        Per case the same number of checks and the same result; a case that was red stays
        red with the same values. No case missing, none new. The map of code_diff.py holds
        renamed cases ("old name" "new name") and renamed files; of a name that the code writes
        as two strings in a row, both parts.

    A case whose number of checks depends on the clock or on the machine is listed in
    tests_varying.txt ("<case name> # reason"). For it only the result counts.
    A difference made on purpose, such as a new case, is listed in expected_tests.txt in the
    way of expected_changes.txt (snapshot_diff.py). Entries of a program that did not run rest.

Exit 0 = the same, 2 = differences, 3 = a file cannot be read (a run that broke off).
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import lexer
from code_diff import NameMap
from snapshot_diff import without_expected

VARYING_FILE = Path(__file__).with_name("tests_varying.txt")
EXPECTED_FILE = Path(__file__).with_name("expected_tests.txt")
BROKE_OFF = "(broke off) "      # tools/ci/collect.py: a test file whose process did not end, with its path


def condense(root: ET.Element) -> dict[str, dict]:
    program = re.sub(r"\.exe$", "", Path(root.get("binary", "").replace("\\", "/")).name)
    cases: dict[str, dict] = {}
    for suite in root.iter("TestSuite"):
        for case in suite.iter("TestCase"):
            total = case.find("OverallResultsAsserts")
            if total is None:                 # listed as skipped by the filter
                continue
            failed = [normal(e) for e in case.iter("Expression") if e.get("success") == "false"]
            failed += [f"exception: {(e.text or '').strip()}" for e in case.iter("Exception")]
            failed += [f"message: {(m.findtext('Text') or '').strip()}" for m in case.iter("Message")
                       if m.get("type") in ("ERROR", "FATAL ERROR")]
            name = f"{program} | {suite.get('name') or ''} | {case.get('name')}"
            if name in cases:
                raise SystemExit(f"case twice in one run: {name}")
            cases[name] = {"ok": total.get("test_case_success") == "true", "checks": int(total.get("successes", 0)) +
                           int(total.get("failures", 0)), "failures": int(total.get("failures", 0)),
                           "messages": failed[:50], "file": source(case.get("filename", ""))}
    return cases


def normal(expression: ET.Element) -> str:
    """The values of a failed check. Its wording holds names of the code and may change."""
    return f"{expression.get('type')}: {(expression.findtext('Expanded') or '').strip()}"


def source(path: str) -> str:
    return re.sub(r"^.*?(projects/)", r"\1", path.replace("\\", "/"))


def take(files: list[Path]) -> dict[str, dict]:
    cases: dict[str, dict] = {}
    for file in files:
        try:
            root = ET.parse(file).getroot()
        except (ET.ParseError, OSError) as e:
            print(f"{file}: {e}")
            raise SystemExit(3) from None
        if root.find("OverallResultsTestCases") is None:
            print(f"{file}: the run broke off")
            raise SystemExit(3)
        for name, case in condense(root).items():
            if name in cases:
                raise SystemExit(f"case in two files: {name}")
            cases[name] = case
    return cases


def varying(listing: str) -> set[str]:
    result = set()
    for no, line in enumerate(listing.splitlines(), 1):
        if line.strip() and not line.startswith("#"):
            name, _, reason = line.rpartition(" # ")
            if not reason.strip() or not name:
                raise SystemExit(f"{VARYING_FILE.name}:{no}: expected <case name> # <reason>")
            result.add(name.strip())
    return result


def joined(case: str, texts: dict[str, str]) -> str:
    """The new name of a case whose name is written as several strings in a row: the map holds each of them."""
    for end in range(len(case), 0, -1):
        if case[:end] in texts:
            return texts[case[:end]] + joined(case[end:], texts)
    return case


def compare(before: dict[str, dict], after: dict[str, dict], names: NameMap, free: set[str]) -> list[str]:
    texts = {lexer.literal_value(o, "cpp"): lexer.literal_value(n[0], "cpp") for o, n in names.entries() if o[0] == '"'}

    def renamed(key: str) -> str:
        program, suite, case = key.split(" | ", 2)
        if case.startswith(BROKE_OFF):
            path = case.removeprefix(BROKE_OFF)
            return f"{program} | {suite} | {BROKE_OFF}{names.paths.get(path, path)}"
        return f"{program} | {texts.get(suite, suite)} | {texts.get(case, case)}"
    problems, rest, found = [], dict(after), set()
    for key, old in before.items():
        now_key = renamed(key)
        if now_key not in rest:
            program, suite, case = key.split(" | ", 2)
            whole = f"{program} | {texts.get(suite, suite)} | {joined(case, texts)}"
            now_key = whole if whole in rest else now_key
        now = rest.pop(now_key, None)
        if now is None:
            problems.append(f"missing: {now_key}")
            continue
        case = key.split(" | ", 2)[2]
        loose = case in free
        if loose:
            found.add(case)
        if old["ok"] != now["ok"]:
            problems.append(f"{'red' if old['ok'] else 'green'} now: {now_key}: {'; '.join(now['messages'][:3])[:300]}")
        elif not loose and old["checks"] != now["checks"]:
            problems.append(f"checks {old['checks']} -> {now['checks']}: {now_key}")
        elif not loose and (old["failures"], old["messages"]) != (now["failures"], now["messages"]):
            problems.append(f"red with other values: {now_key}: {'; '.join(now['messages'][:3])[:300]}")
        if names.paths.get(old["file"], old["file"]) != now["file"]:
            problems.append(f"in another file: {now_key}: {old['file']} -> {now['file']}")
    problems += [f"new: {k}" for k in rest]
    return problems


def expected(listing: list[str], after: dict[str, dict]) -> list[str]:
    """The entries of the programs that ran, with the lines of their reasons."""
    ran = {k.split(" | ")[0] for k in after}
    return [e for e in listing if e.startswith("#") or " | " not in e or any(f" {p} | " in e for p in ran)]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--take", type=Path)
    ap.add_argument("--compare", type=Path, nargs=2)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--limit", type=int, default=60)
    ap.add_argument("runs", type=Path, nargs="*")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if a.take:
        cases = take(a.runs)
        if not cases:
            ap.error("no case in the given files")
        a.take.write_text(json.dumps(cases, indent=1, ensure_ascii=False, sort_keys=True) + "\n", "utf-8", newline="\n")
        print(f"{len(cases)} cases, {sum(c['checks'] for c in cases.values())} checks, "
              f"{sum(not c['ok'] for c in cases.values())} red")
        return 0
    if not a.compare:
        ap.error("--take or --compare")
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    before, after = (json.loads(p.read_text("utf-8")) for p in a.compare)
    free = varying(VARYING_FILE.read_text("utf-8")) if VARYING_FILE.is_file() else set()
    problems = compare(before, after, names, free)
    if EXPECTED_FILE.is_file():
        problems = without_expected(problems, expected(EXPECTED_FILE.read_text("utf-8").splitlines(), after), EXPECTED_FILE)
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(before)} cases compared, {len(problems)} differences: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
