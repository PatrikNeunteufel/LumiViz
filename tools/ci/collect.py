"""Put the results of all jobs together and compare them with the reference. Runs on Linux, without a program.

    python tools/ci/collect.py <folder of the job results> <folder for the result>

The reference is tools/lang/baseline/: tests.json, snapshot/, images.json, writers.json, bass.json, map.txt (renamed files,
names and cases since the reference was taken). A part that is missing there is offered in the result as the new
reference; the session or the user commits it on purpose, never this script.

Writes RESULT.txt (one line per check), the condensed results and the times. Exit 0 = everything as in the reference.
"""
from __future__ import annotations

import json
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
LANG = REPO / "tools" / "lang"
BASELINE = LANG / "baseline"
MAP = BASELINE / "map.txt"
sys.path.insert(0, str(LANG))
import tests_diff  # noqa: E402


def merge_tests(jobs: Path, times: dict[str, float]) -> tuple[dict[str, dict], list[str]]:
    """All test files of all parts. A file that broke off is one red case of its own."""
    cases: dict[str, dict] = {}
    notes, expected, found = [], {}, {}
    for count in sorted(jobs.glob("*/count.json")):
        data = json.loads(count.read_text("utf-8"))
        program = data["program"]
        expected[program] = data["cases"]
        folder = count.parent
        if (folder / "time.json").is_file():
            times |= json.loads((folder / "time.json").read_text("utf-8"))["files"]
        for name in data["files"]:
            file = folder / f"{name}.xml"
            try:
                root = ET.parse(file).getroot()
                whole = root.find("OverallResultsTestCases") is not None
            except (ET.ParseError, OSError):
                whole = False
            if whole:
                got = tests_diff.condense(root)
            else:
                text = file.read_text("utf-8", "replace") if file.is_file() else ""
                last = text.rpartition('<TestCase name="')[2].partition('"')[0]
                path = f"projects/apps/LumiViz/tests/{folder.name.partition('-')[0]}/{program.removeprefix('LumiViz.')}/{name}"
                got = {f"{program} |  | {tests_diff.BROKE_OFF}{path}": {"ok": False, "checks": 0, "failures": 1, "file": path,
                                                                       "messages": ["broke off"]}}
                notes.append(f"broke off: {name} in: {last}")
            found[program] = found.get(program, 0) + (len(got) if whole else 0)
            cases |= got
    for program, number in expected.items():
        if number != found.get(program, 0):
            notes.append(f"{program}: {found.get(program, 0)} of {number} cases ran to the end")
    return cases, notes


def run(script: str, *arguments: str) -> tuple[int, str]:
    extra = ["--map", str(MAP)] if MAP.is_file() else []
    done = subprocess.run([sys.executable, "-X", "utf8", str(LANG / script), *arguments, *extra], capture_output=True,
                          encoding="utf-8", errors="replace")
    return done.returncode, done.stdout + done.stderr


def main() -> int:
    jobs, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    lines, bad, times = [], False, {}

    def judge(name: str, script: str, reference: Path, now: Path, compare: list[str]) -> None:
        nonlocal bad
        if not reference.exists():
            lines.append(f"{name}: no reference yet, taken as {now.name}")
            return
        code, text = run(script, *compare, str(reference), str(now))
        (out / f"{name}_differences.txt").write_text(text, "utf-8")
        lines.append(f"{name}: {(text.strip().splitlines() or ['nothing printed'])[-1]}")
        bad |= code != 0

    cases, notes = merge_tests(jobs, times)
    if cases:
        (out / "tests.json").write_text(json.dumps(cases, indent=1, ensure_ascii=False, sort_keys=True) + "\n", "utf-8")
        red = [k for k, c in cases.items() if not c["ok"]]
        lines.append(f"tests: {len(cases)} cases, {sum(c['checks'] for c in cases.values())} checks, {len(red)} red")
        lines += [f"  {n}" for n in notes]
        (out / "tests_red.txt").write_text("".join(f"{k}\n    {'; '.join(cases[k]['messages'][:4])[:600]}\n" for k in red), "utf-8")
        reference = BASELINE / "tests.json"
        if reference.is_file():
            # Only the programs that ran: a run may leave some out.
            ran = {k.split(" | ")[0] for k in cases}
            old = {k: v for k, v in json.loads(reference.read_text("utf-8")).items() if k.split(" | ")[0] in ran}
            part = out / "tests_reference.json"
            part.write_text(json.dumps(old), "utf-8")
            judge("tests", "tests_diff.py", part, out / "tests.json", ["--compare"])
            part.unlink()
        else:
            judge("tests", "tests_diff.py", reference, out / "tests.json", ["--compare"])
    for folder in jobs.glob("*/snapshot"):
        shutil.copytree(folder, out / "snapshot", ignore=shutil.ignore_patterns("files.lst", "*.log"), dirs_exist_ok=True)
        judge("snapshot", "snapshot_diff.py", BASELINE / "snapshot", out / "snapshot", [])
    for name in ("images", "writers"):
        for file in jobs.glob(f"*/{name}.json"):
            shutil.copy2(file, out)
            judge(name, f"{name}.py", BASELINE / file.name, out / file.name, ["--compare"])

    for file in jobs.glob("*/images_twice.txt"):
        shutil.copy2(file, out)
        lines.append(f"images drawn twice: {(file.read_text('utf-8').strip().splitlines() or ['nothing printed'])[-1]}")

    for file in jobs.glob("bass/bass.json"):
        shutil.copy2(file, out)
        reference = BASELINE / "bass.json"
        same = not reference.is_file() or json.loads(reference.read_text("utf-8")) == json.loads(file.read_text("utf-8"))
        lines.append("bass: " + file.read_text("utf-8").strip() + ("" if same else " - NOT the BASS of the reference"))

    seconds = {}
    for file in sorted(jobs.glob("*/time.json")):
        data = json.loads(file.read_text("utf-8"))
        seconds[file.parent.name] = {k: v for k, v in data.items() if k != "files"}
        lines.append(f"time {file.parent.name}: " + ", ".join(f"{k} {v}" for k, v in seconds[file.parent.name].items()))
    # To be copied to tools/ci/durations.json when the parts of a check take unequally long.
    (out / "durations.json").write_text(json.dumps(dict(sorted(times.items())), indent=1) + "\n", "utf-8")
    text = "\n".join(lines) + "\n"
    (out / "RESULT.txt").write_text(text, "utf-8")
    print(text)
    return 2 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
