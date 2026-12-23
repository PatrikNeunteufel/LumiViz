#!/usr/bin/env python3
"""Take the snapshot of the program: V1 interface, V2 files, V3 identifiers (Englische_Codebasis_Plan.md section 3.2).

    python tools/lang/snapshot.py <folder> [--exe <LumiViz.IntegrationTests>] [--only <part of the case name>]

Runs each case of the suite "Lang snapshot" in a process of its own; the cases have settings and a user folder of their own
and may run side by side. The bundled files are those git knows (`git ls-files asset`). Compare two folders with
snapshot_diff.py. Exit 0 = every case passed, 1 = one failed, 3 = no program.
"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SUITE = "Lang snapshot"
# "Program" cases without a window come last; the order does not change the result.
CASES = ["main window", "every panel", "settings of every visualizer", "every node", "loop panel", "instrument creator",
         "windows and dialogs", "composer with", "every bundled file", "playlist", "identifiers stored", "names of the tones"]


def program() -> Path | None:
    names = ("LumiViz.IntegrationTests.exe", "LumiViz.IntegrationTests")
    found = [p for n in names for p in (ROOT / "out" / "build").glob(f"*/exec/LumiViz.IntegrationTests/bin/*/{n}")]
    return max(found, key=lambda p: p.stat().st_mtime, default=None)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", type=Path)
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--only", default="")
    parser.add_argument("--jobs", type=int, default=6)
    args = parser.parse_args()
    exe = args.exe or program()
    if exe is None or not exe.exists():
        print("LumiViz.IntegrationTests is not built", file=sys.stderr)
        return 3
    folder = args.folder.resolve()
    folder.mkdir(parents=True, exist_ok=True)
    listed = subprocess.run(["git", "-c", "core.quotepath=off", "ls-files", "asset"], cwd=ROOT, capture_output=True, check=True)
    files = folder / "files.lst"
    files.write_bytes(listed.stdout)
    env = dict(os.environ, LUMIVIZ_LANG_SNAPSHOT=str(folder), LUMIVIZ_LANG_FILES=str(files))
    env.setdefault("LUMIVIZ_REF_BILDSCHIRM", "DISPLAY2")

    def run(case: str) -> tuple[str, int, float, str]:
        start = time.time()
        done = subprocess.run([str(exe), f"--test-suite={SUITE}", f"--test-case=*{case}*"], cwd=ROOT, env=env,
                              capture_output=True, encoding="utf-8", errors="replace", timeout=240)
        # A filter that meets nothing also exits with 0.
        code = done.returncode or (0 if "test cases: 1 " in " ".join(done.stdout.split()) else 99)
        (folder / f"{case.replace(' ', '_')}.log").write_text(done.stdout + done.stderr, encoding="utf-8")
        return case, code, time.time() - start, done.stdout

    failed = 0
    with ThreadPoolExecutor(args.jobs) as pool:
        for case, code, seconds, _ in pool.map(run, [c for c in CASES if args.only in c]):
            print(f"{'ok  ' if code == 0 else 'FAIL'} {case}: {seconds:.0f} s" + ("" if code == 0 else f" (exit {code})"))
            failed += code != 0
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
