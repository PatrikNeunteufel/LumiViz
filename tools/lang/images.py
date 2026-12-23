"""V6: the same pictures before and after, drawn by the standalones without a graphics card.

    python tools/lang/images.py --take before.json [--programs <folder>] [--only <part>]
        Render the bundled presets of FOLDERS and keep the SHA-256 of every picture.

    python tools/lang/images.py --compare before.json after.json [--map <file>]
        Every picture the same, none missing, none new.

The pictures come from the software renderer of Qt (opengl32sw.dll, Mesa llvmpipe), so that
two machines of the same kind give the same bytes. A graphics card would not. Only one
window is open at a time: one that lies behind another does not draw, and the run hangs.

A picture that differs from run to run is listed in images_varying.txt
("<folder>/<preset> # reason"). It only has to be there.

Exit 0 = the same, 2 = differences, 3 = a program is missing or did not end.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from code_diff import NameMap

REPO = Path(__file__).resolve().parents[2]
VARYING_FILE = Path(__file__).with_name("images_varying.txt")
FIELDS = "asset/calibration/fields/probes"
MILK = "asset/calibration/milkdrop"
ATTEMPTS = 3
PICTURE = re.compile(r"_auto\.png$")


def tracked() -> list[str]:
    done = subprocess.run(["git", "-c", "core.quotepath=off", "ls-files", "asset"], cwd=REPO, capture_output=True, check=True)
    return done.stdout.decode("utf-8").splitlines()


def folders(files: list[str]) -> list[tuple[str, str]]:
    """(program, folder): one probe folder per node type, the effect chains, the presets of both importers."""
    def with_files(prefix: str, *endings: str) -> list[str]:
        return sorted({f.rsplit("/", 1)[0] for f in files if f.startswith(prefix + "/") and f.endswith(endings)})
    avs = with_files(FIELDS, ".lvfx") + ["asset/effectchain"] + with_files("asset/calibration/avs/probes", ".avs")
    milk = [f for f in with_files(MILK, ".milk") if f.count("/") == MILK.count("/") + 1]
    return [("AvsStandalone", f) for f in avs] + [("MilkdropStandalone", f) for f in milk]


def program(name: str, base: Path | None) -> Path:
    pattern = f"{name}/bin/*/{name}.exe"
    places = base.glob(pattern) if base else (REPO / "out" / "build").glob("*/exec/" + pattern)
    found = max(places, key=lambda p: p.stat().st_mtime, default=None)
    if found is None:
        print(f"{name} is not built")
        raise SystemExit(3)
    return found


def software_renderer() -> dict[str, str]:
    """Mesa 11.2 reports GL 3.0, but knows all of 3.3 that the program uses."""
    return {"QT_OPENGL": "software", "MESA_GL_VERSION_OVERRIDE": "3.3", "MESA_GLSL_VERSION_OVERRIDE": "330"}


def take(base: Path | None, only: str, frames: int, qt: str) -> dict[str, str]:
    files = tracked()
    env = dict(os.environ, **software_renderer())
    env.setdefault("LUMIVIZ_REF_BILDSCHIRM", "DISPLAY2")
    if qt:
        env["PATH"] = qt + os.pathsep + env["PATH"]
    pictures: dict[str, str] = {}
    for name, folder in folders(files):
        if only not in folder:
            continue
        # Only what git knows: a working copy may hold presets of the user beside them.
        presets = [f for f in files if f.rsplit("/", 1)[0] == folder and f.endswith((".avs", ".lvfx", ".milk"))]
        start = time.time()
        with tempfile.TemporaryDirectory(prefix="lang_images_") as temp:
            out = Path(temp)
            command = [str(program(name, base)), folder, "--auto", "--frames", str(frames), "--size", "160x120", "--out", temp]
            # A window that something else covers does not draw, and the program waits for ever: try again.
            for attempt in range(1, ATTEMPTS + 1):
                try:
                    done = subprocess.run(command, cwd=REPO, env=env, capture_output=True, timeout=45 + 4 * len(presets))
                    break
                except subprocess.TimeoutExpired as e:
                    reached = re.findall(r"=== Preset [^=]*===", (e.stdout or b"").decode("utf-8", "replace"))
                    print(f"{folder}: {name} did not end (attempt {attempt}): {(reached or ['no preset'])[-1]}", flush=True)
            else:
                raise SystemExit(3)
            log = done.stdout.decode("utf-8", "replace")
            if "llvmpipe" not in log:
                print(f"{folder}: not drawn by the software renderer (exit {done.returncode})\n{log[-600:]}")
                raise SystemExit(3)
            got = {PICTURE.sub("", p.name): hashlib.sha256(p.read_bytes()).hexdigest() for p in out.glob("*_auto.png")}
        for preset in presets:
            stem, _, ending = preset.rsplit("/", 1)[1].rpartition(".")
            # AvsStandalone keeps the ending in the name of the picture, MilkdropStandalone does not.
            pictures[preset] = got.get(f"{stem}_{ending}", got.get(stem, "no picture"))
        print(f"{time.time() - start:5.0f} s  {len(presets):3} presets  {folder}", flush=True)
    return pictures


def varying(listing: str) -> set[str]:
    result = set()
    for no, line in enumerate(listing.splitlines(), 1):
        if line.strip() and not line.startswith("#"):
            name, _, reason = line.rpartition(" # ")
            if not name or not reason.strip():
                raise SystemExit(f"{VARYING_FILE.name}:{no}: expected <preset> # <reason>")
            result.add(name.strip())
    return result


def compare(before: dict[str, str], after: dict[str, str], names: NameMap, free: set[str]) -> list[str]:
    problems, rest = [], dict(after)
    for preset, old in before.items():
        path = names.paths.get(preset, preset)
        now = rest.pop(path, None)
        if now is None:
            problems.append(f"missing: {path}")
        elif "no picture" in (old, now):
            if old != now:
                problems.append(f"{'no picture any more' if now == 'no picture' else 'a picture now'}: {path}")
        elif old != now and preset not in free:
            problems.append(f"another picture: {path}")
    return problems + [f"new: {p}" for p in rest]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--take", type=Path)
    ap.add_argument("--compare", type=Path, nargs=2)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--programs", type=Path, help="folder that holds <program>/bin/<configuration>/")
    ap.add_argument("--qt", default="", help="folder of opengl32sw.dll, if it is not beside the program")
    ap.add_argument("--only", default="")
    ap.add_argument("--frames", type=int, default=30)
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if a.take:
        pictures = take(a.programs, a.only, a.frames, a.qt)
        if not pictures:
            ap.error("no preset")
        a.take.write_text(json.dumps(pictures, indent=1, ensure_ascii=False, sort_keys=True) + "\n", "utf-8", newline="\n")
        print(f"{len(pictures)} presets, {sum(p == 'no picture' for p in pictures.values())} without a picture")
        return 0
    if not a.compare:
        ap.error("--take or --compare")
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    before, after = (json.loads(p.read_text("utf-8")) for p in a.compare)
    free = varying(VARYING_FILE.read_text("utf-8")) if VARYING_FILE.is_file() else set()
    problems = compare(before, after, names, free)
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(before)} pictures compared, {len(problems)} differences: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
