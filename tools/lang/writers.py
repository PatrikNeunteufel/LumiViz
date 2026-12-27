"""V7: the Python scripts under asset/ write the same files before and after.

    python tools/lang/writers.py --take before.json     run every script in a copy of the repository
    python tools/lang/writers.py --compare before.json after.json [--map <file>]

A script runs in a copy in the temporary folder, never in the repository. Kept are, per
script, the exit code, the SHA-256 of its output and of every file it wrote or deleted.
Afterwards the copy is put back, so that no script sees the files of another one. A new
script is run without asking; one that cannot run here is listed in NOT_RUN with the reason.
Of C++ that a script writes over a file of the repository only one thing is kept: whether it is
the same as there. Renaming changes that code; that the change is right is shown by code_diff.py.

A difference made on purpose is listed in expected_writers.txt in the way of expected_changes.txt
(snapshot_diff.py).

Options: --python <exe> (needs numpy, scipy and Pillow), --only <part of the path>, --jobs <n>.
Exit 0 = the same, 2 = differences, 3 = a script failed that must run.
"""
from __future__ import annotations

import argparse
import fnmatch
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from code_diff import NameMap
from snapshot_diff import without_expected

REPO = Path(__file__).resolve().parents[2]
EXPECTED_FILE = Path(__file__).with_name("expected_writers.txt")
AS_THERE = "as in the repository"
COPIED = ("asset", "tools", "projects/apps/LumiViz/include", "projects/apps/LumiViz/src",
          "projects/apps/LumiViz/docs/modellierung", "projects/libs")

# Pattern of the path -> why the script is not run. The map of code_diff.py renames these, too.
RENDERS = "starts the reference renderer or the standalone and reads its pictures"
OUTSIDE = "reads recordings or papers that are not part of the repository"
READER = "reads a file the user names, writes nothing of the program"
NOT_RUN = {
    "asset/calibration/avs/analyse_colormap.py": RENDERS,
    "asset/calibration/avs/compare_avsref.py": RENDERS,
    "asset/calibration/avs/freeze_lvfx_twins.py": RENDERS,
    "asset/calibration/avs/run_matrix.py": RENDERS,
    "asset/calibration/avs/run_module_probes.py": RENDERS,
    "asset/calibration/fields/run_edit_probes.py": RENDERS,
    "asset/calibration/fields/run_field_probes.py": RENDERS,
    "asset/calibration/milkdrop/comp_sources.py": RENDERS,
    "asset/calibration/milkdrop/compare_milkref.py": RENDERS,
    "asset/calibration/milkdrop/compare_ref.py": RENDERS,
    "asset/calibration/milkdrop/drift/drift_probe.py": RENDERS,
    "asset/calibration/milkdrop/gitter/lattice_probe.py": RENDERS,
    "asset/calibration/milkdrop/make_triage_report.py": RENDERS,
    "asset/calibration/milkdrop/spectrum_wave.py": RENDERS,
    "asset/calibration/milkdrop/triage_presets.py": RENDERS,
    "asset/calibration/milkdrop/ysonde/yprobe_evaluate.py": RENDERS,
    "asset/calibration/sichttest/sichttest_auto.py": RENDERS,
    "asset/loop/chords/make_chords.py": OUTSIDE,
    "asset/loop/instrument_bodies/maesstro_read_off.py": OUTSIDE,
    "asset/loop/instrument_bodies/make_guitar.py": OUTSIDE,
    "asset/loop/instrument_bodies/make_steinway_d.py": OUTSIDE,
    "asset/loop/instrument_bodies/make_violin.py": OUTSIDE,
    "asset/loop/samples/make_drumgizmo.py": OUTSIDE,
    "asset/loop/samples/make_noises.py": OUTSIDE,
    "asset/loop/samples/make_samples.py": OUTSIDE,
    "asset/loop/loop_volume.py": "needs the measurement of a test run",
    "asset/loop/midi_bars.py": READER,
    "asset/loop/musicxml_bars.py": READER,
    "asset/loop/check_image_bars.py": READER,
}
_AVS = "asset/calibration/avs/"
_PROBE = _AVS + "colormap_probe/01_key0_ident.avs"
ARGUMENTS: dict[str, list[str]] = {
    _AVS + "bisect_avs.py": [_PROBE, "written/bisect"],
    _AVS + "make_bufferprobe_avs.py": ["written/buffer", "--raster", _AVS + "colormap_probe/00_rampe.avs", "--second", _PROBE],
    _AVS + "make_eelprobe_avs.py": ["written/eelprobe.avs"],
    _AVS + "make_listprobe_avs.py": ["written/lists", "--raster", _AVS + "colormap_probe/00_rampe.avs",
                                       "--node", _PROBE + "#0", "--order"],
    _AVS + "make_grid_avs.py": ["written/raster.avs"],
    "asset/calibration/milkdrop/make_eelprobe_milk.py": ["written/eelprobe.milk"],
}
# A result, not a failure: it found something to complain about in the bundled chains.
EXPECTED_EXIT = {"asset/calibration/fields/lint_chain_scripts.py": 1}


def tracked() -> list[str]:
    out = subprocess.run(["git", "-c", "core.quotepath=off", "ls-files", "-z", "--", *COPIED], cwd=REPO,
                         capture_output=True, check=True).stdout.decode("utf-8")
    return [f for f in out.split("\0") if f and (REPO / f).is_file()]


def reason_not_to_run(script: str) -> str | None:
    return next((why for pattern, why in NOT_RUN.items() if fnmatch.fnmatchcase(script, pattern)), None)


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def written_as(file: str, data: bytes, there: bytes | None) -> str:
    """What is kept of a written file; `there` is the file of the repository, if it has one."""
    if there is not None and file.endswith((".cpp", ".hpp")):
        same = data.replace(b"\r\n", b"\n") == there.replace(b"\r\n", b"\n")
        return AS_THERE if same else f"not {AS_THERE}: {digest(data)}"
    return digest(data)


class Copy:
    """One copy of the repository, for one script at a time."""

    def __init__(self, root: Path, files: list[str]):
        # Some scripts look beside the repository (../VisualsPresets): that is inside the copy as well.
        self.root = root / "beside" / "LumiViz"
        self.files = files
        for f in files:
            to = self.root / f
            to.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(REPO / f, to)
        (self.root / "written").mkdir()         # for scripts that are told where to write
        self.before = self.state()

    def state(self) -> dict[str, tuple[int, int]]:
        found = {}
        for folder, folders, names in os.walk(self.root):
            folders[:] = [d for d in folders if d != "__pycache__"]
            for n in names:
                path = os.path.join(folder, n)
                s = os.stat(path)
                found[os.path.relpath(path, self.root).replace("\\", "/")] = (s.st_mtime_ns, s.st_size)
        return found

    def without_place(self, data: bytes) -> bytes:
        """Some files and messages name the folder of the copy; it is another one in every run."""
        place = str(self.root)
        for form in (place.replace("\\", "\\\\"), place, place.replace("\\", "/")):
            data = data.replace(form.encode(), b"<repo>")
        return data

    def run(self, script: str, python: str) -> dict:
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", PYTHONUTF8="1", PYTHONHASHSEED="0")
        start = time.time()
        try:
            done = subprocess.run([python, str(self.root / script), *ARGUMENTS.get(script, [])], cwd=self.root, env=env,
                                  capture_output=True, stdin=subprocess.DEVNULL, timeout=600)
            code, out, error = done.returncode, done.stdout, done.stderr
        except subprocess.TimeoutExpired:
            code, out, error = -1, b"", b"longer than 600 s"
        now = self.state()
        written = {f: written_as(f, self.without_place((self.root / f).read_bytes()),
                                 (REPO / f).read_bytes() if f in self.before and (REPO / f).is_file() else None)
                   for f, s in now.items() if self.before.get(f) != s}
        written |= {f: "deleted" for f in self.before if f not in now}
        for f in written:                       # back to the state of the repository
            if f in self.before:
                shutil.copy2(REPO / f, self.root / f)
            else:
                (self.root / f).unlink()
        return {"exit": code, "output": digest(self.without_place(out).replace(b"\r\n", b"\n")), "files": dict(sorted(written.items())),
                "seconds": round(time.time() - start, 1), "error": error.decode("utf-8", "replace")[-400:]}


def take(python: str, only: str, jobs: int) -> dict[str, dict]:
    files = tracked()
    scripts = [f for f in files if f.startswith("asset/") and f.endswith(".py") and only in f and not reason_not_to_run(f)]
    result: dict[str, dict] = {}
    with tempfile.TemporaryDirectory(prefix="lumiviz_writers_") as temp:
        temp = Path(temp).resolve()      # the runner names it RUNNER~1, scripts print the long name
        own = threading.local()
        lock = threading.Lock()
        copies: list[Copy] = []

        def one(script: str) -> tuple[str, dict]:
            if not hasattr(own, "copy"):
                with lock:
                    folder = Path(temp) / str(len(copies))
                    copies.append(None)         # type: ignore[arg-type]
                own.copy = Copy(folder, files)
            return script, own.copy.run(script, python)
        with ThreadPoolExecutor(jobs) as pool:
            result.update(pool.map(one, scripts))
    return dict(sorted(result.items()))


def short(value: str) -> str:
    return value[:12] if re.fullmatch(r"[0-9a-f]{64}", value) else value


def compare(before: dict[str, dict], after: dict[str, dict], names: NameMap) -> list[str]:
    def now(path: str) -> str:
        return names.paths.get(path, path)
    problems, rest = [], dict(after)
    for script, old in before.items():
        new = rest.pop(now(script), None)
        if new is None:
            problems.append(f"{script}: not run any more")
            continue
        if old["exit"] != new["exit"]:
            problems.append(f"{script}: exit {old['exit']} -> {new['exit']}: {new['error'][-200:]}")
        if old["output"] != new["output"]:
            problems.append(f"{script}: another output on the console: {old['output'][:12]} -> {new['output'][:12]}")
        old_files = {now(f): h for f, h in old["files"].items()}
        for f in sorted(old_files.keys() | new["files"].keys()):
            a, b = old_files.get(f, "not written"), new["files"].get(f, "not written")
            if a != b:
                problems.append(f"{script}: {f}: {short(a)} -> {short(b)}")
    return problems + [f"{s}: new" for s in rest]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--take", type=Path)
    ap.add_argument("--compare", type=Path, nargs=2)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--python", default=sys.executable)
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if a.take:
        result = take(a.python, a.only, a.jobs)
        a.take.write_text(json.dumps(result, indent=1, ensure_ascii=False) + "\n", "utf-8", newline="\n")
        failed = {s: r for s, r in result.items() if r["exit"] != EXPECTED_EXIT.get(s, 0)}
        for s, r in failed.items():
            print(f"exit {r['exit']}: {s}: {re.sub(r'\s+', ' ', r['error'])[-250:]}")
        print(f"{len(result)} scripts, {sum(len(r['files']) for r in result.values())} files written, {len(failed)} failed")
        return 3 if failed or not result else 0
    if not a.compare:
        ap.error("--take or --compare")
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    before, after = (json.loads(p.read_text("utf-8")) for p in a.compare)
    problems = compare(before, after, names)
    if EXPECTED_FILE.is_file():
        problems = without_expected(problems, EXPECTED_FILE.read_text("utf-8").splitlines(), EXPECTED_FILE)
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(before)} scripts compared, {len(problems)} differences: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
