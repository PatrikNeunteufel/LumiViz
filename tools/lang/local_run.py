"""V4 and V5 on this machine: all test programs with the whole pieces, one process per test file.

    python tools/lang/local_run.py <folder> --programs <build>/exec [--checks reference,unit,integration] [--jobs 6]

Writes <folder>/<check>-1/*.xml, <folder>/tests.json (for tests_diff.py --compare) and uses <folder>/sounds.txt:
the checksum of every sample of every bundled instrument and loop. The first run of test_LoopWerte.cpp writes it.
A run that is to be compared gets the file of the reference first; then a different sample turns the case red.

A run that was stopped goes on where it was: a test file with a complete result is not run again. So one folder
belongs to one state of the code. The unit and integration tests run alone, after the reference tests: they
depend on the clock and share their settings.

Exit 0 = every test file ran to its end (red cases are listed), 3 = one broke off.
"""
from __future__ import annotations

import argparse
import ctypes
import json
import os
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools" / "ci"))
import collect  # noqa: E402
import windows_ci  # noqa: E402

ORDER = ("reference", "unit", "integration")
# With the whole pieces these take longest; the durations of the runner do not show that.
FIRST = ("test_LoopWerte.cpp", "test_LoopDurchlauf.cpp", "test_LoopTonThreads.cpp")


def whole(file: Path) -> bool:
    try:
        return ET.parse(file).getroot().find("OverallResultsTestCases") is not None
    except (ET.ParseError, OSError):
        return False


def behind(process: subprocess.Popen, cores: int) -> None:
    """Keep the machine usable: the long tests only get these logical processors."""
    if cores:
        ctypes.WinDLL("kernel32").SetProcessAffinityMask(ctypes.c_void_p(int(process._handle)), ctypes.c_size_t(cores))


def run_check(check: str, programs: Path, out: Path, jobs: int, cores: int, sounds: Path) -> None:
    name = windows_ci.TESTS[check]
    exe = max(programs.glob(f"{name}/bin/*/{name}.exe"), key=lambda p: p.stat().st_mtime)
    folder = out / f"{check}-1"
    folder.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, LUMIVIZ_GANZE_STUECKE="1", LUMIVIZ_LOOP_WERTE_GENAU=str(sounds))
    env.setdefault("LUMIVIZ_REF_BILDSCHIRM", "DISPLAY2")
    count = subprocess.run([str(exe), "-c"], cwd=REPO, env=env, capture_output=True, text=True, errors="replace").stdout
    files = windows_ci.test_files(check, 1, 1)
    files.sort(key=lambda f: FIRST.index(f) if f in FIRST else len(FIRST))
    (folder / "count.json").write_text(json.dumps({"program": name, "files": files,
                                                   "cases": int(re.search(r"filters: (\d+)", count)[1])}), "utf-8")
    alone = jobs == 1

    def one(file: str) -> None:
        result = folder / f"{file}.xml"
        if whole(result):
            return
        start = time.time()
        with (folder / f"{file}.log").open("wb") as log:
            process = subprocess.Popen([str(exe), f"--source-file=*{file}", "-r=xml", "-d", f"-o={result}"], cwd=REPO, env=env,
                                       stdout=log, stderr=subprocess.STDOUT,
                                       creationflags=0 if alone else subprocess.BELOW_NORMAL_PRIORITY_CLASS)
            if not alone:
                behind(process, cores)
            code = process.wait()
        print(f"{time.strftime('%H:%M')} {time.time() - start:7.1f} s  exit {code}  {file}", flush=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(one, files))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("folder", type=Path)
    ap.add_argument("--programs", type=Path, required=True)
    ap.add_argument("--checks", default=",".join(ORDER))
    ap.add_argument("--jobs", type=int, default=6, help="processes at a time for the reference tests")
    ap.add_argument("--cores", type=lambda s: int(s, 0), default=0, help="mask of the logical processors for them")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    out = a.folder.resolve()
    wanted = a.checks.split(",")
    for check in ORDER:
        if check in wanted:
            run_check(check, a.programs.resolve(), out, a.jobs if check == "reference" else 1, a.cores, out / "sounds.txt")
    cases, notes = collect.merge_tests(out, {})
    (out / "tests.json").write_text(json.dumps(cases, indent=1, ensure_ascii=False, sort_keys=True) + "\n", "utf-8", newline="\n")
    for name, case in cases.items():
        if not case["ok"]:
            print(f"red: {name}: {'; '.join(case['messages'][:2])[:200]}")
    print(f"{len(cases)} cases, {sum(not c['ok'] for c in cases.values())} red", *notes, sep="\n")
    return 3 if notes else 0


if __name__ == "__main__":
    sys.exit(main())
