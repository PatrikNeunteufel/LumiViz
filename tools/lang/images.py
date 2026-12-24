"""V6: the same pictures before and after, drawn by the standalones without a graphics card.

    python tools/lang/images.py --take before.json [--programs <folder>] [--only <part>]
        Render the bundled presets of FOLDERS and keep the SHA-256 of every picture.

    python tools/lang/images.py --take before.json --gpu NVIDIA [--also <folder>] [--sample <folder> <count>]
        The same with a graphics card; its name must contain the given part. --also adds every preset below a folder, whether git knows
        it or not; --sample adds <count> presets spread evenly over a large collection. Both may be repeated.

    python tools/lang/images.py --take after.json --like before.json [--map <file>]
        A picture that is not the one in before.json is drawn again, up to REDRAWS times, and counts as the same only if it
        is exactly that one then. A few pictures come out differently now and then; a real change never comes out as before.

    python tools/lang/images.py --compare before.json after.json [--map <file>]
        Every picture the same, none missing, none new.

The pictures come from the software renderer of Qt (opengl32sw.dll, Mesa llvmpipe), so that
two machines of the same kind give the same bytes. Pictures of a graphics card (--gpu) compare only with
pictures of the same card and driver; what varies there is listed with --varying <file>. Only one
window is open at a time. Windows sometimes never asks a new window for its first picture, then the
program waits for ever; run() asks for it.

The beat detection of AvsStandalone reads the clock, so it gets a beat every BEAT frames instead. A preset that
differs from run to run all the same is listed in images_varying.txt ("<folder>/<preset> # reason"): its last
picture only has to be there. AvsStandalone also keeps an early picture (frame EARLY); where that varies too,
the list holds "<folder>/<preset> early # reason".

Exit 0 = the same, 2 = differences, 3 = a program is missing or did not end.
"""
from __future__ import annotations

import argparse
import ctypes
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
from pathlib import Path

from code_diff import NameMap

REPO = Path(__file__).resolve().parents[2]
VARYING_FILE = Path(__file__).with_name("images_varying.txt")
FIELDS = "asset/calibration/fields/probes"
MILK = "asset/calibration/milkdrop"
ATTEMPTS = 3
REDRAWS = 2
REDRAWS_UP_TO = 40    # more differences than this are a change, not chance
PICTURE = re.compile(r"_auto\.png$")
ENDINGS = {"AvsStandalone": (".avs", ".lvfx"), "MilkdropStandalone": (".milk",)}
SIZE = (160, 120)
EVERY = 5     # AvsStandalone saves the frames 1, 6, 11 ...
EARLY = 6
BEAT = 10     # as AvsRef --beat-period: a beat on the frames 1, 11, 21
PORTION = 60  # presets of a sample per process, so that a hang costs little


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


def size_of(png: bytes) -> tuple[int, int]:
    return int.from_bytes(png[16:20], "big"), int.from_bytes(png[20:24], "big")


def ask_for_picture(pid: int) -> None:
    """Invalidate the visible windows of a process; it draws the next frame in its own time."""
    from ctypes import wintypes
    user = ctypes.WinDLL("user32")
    user.RedrawWindow.argtypes = [wintypes.HWND, ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]
    user.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user.IsWindowVisible.argtypes = [wintypes.HWND]

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def each(window, _):
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and user.IsWindowVisible(window):
            user.RedrawWindow(window, None, None, 0x0101)  # RDW_INVALIDATE | RDW_UPDATENOW
        return True
    user.EnumWindows(each, 0)


def run(command: list[str], env: dict[str, str], timeout: float) -> subprocess.CompletedProcess:
    """subprocess.run, with a request for a picture every half second. Frames are counted, so the pictures stay the same."""
    process = subprocess.Popen(command, cwd=REPO, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    over = threading.Event()

    def ask():
        while not over.wait(0.5):
            ask_for_picture(process.pid)
    asker = threading.Thread(target=ask, daemon=True)
    asker.start()
    try:
        out, err = process.communicate(timeout=timeout)
    except subprocess.TimeoutExpired as e:
        process.kill()
        e.stdout = process.communicate()[0]
        raise
    finally:
        over.set()
        asker.join()
    return subprocess.CompletedProcess(command, process.returncode, out, err)


def below(place: Path) -> list[Path]:
    """Every preset below a folder, sorted without regard to case."""
    endings = tuple(e for group in ENDINGS.values() for e in group)
    return sorted((p for p in place.rglob("*") if p.name.lower().endswith(endings) and p.is_file()),
                  key=lambda p: p.as_posix().lower())


def spread(items: list[Path], count: int) -> list[Path]:
    """<count> items at equal distances, always the same ones for the same collection."""
    return items if len(items) <= count else [items[i * len(items) // count] for i in range(count)]


def jobs(files: list[str], also: list[Path], samples: list[tuple[Path, int]], temp: Path) -> list[tuple[str, Path, dict[str, str]]]:
    """(program, folder to render, {file name in it: name in the result})."""
    result = []
    for name, folder in folders(files):
        # Only what git knows: a working copy may hold presets of the user beside them.
        own = {f.rsplit("/", 1)[1]: f for f in files if f.rsplit("/", 1)[0] == folder and f.endswith(ENDINGS[name])}
        result.append((name, REPO / folder, own))
    for place in also:
        groups: dict[Path, list[Path]] = {}
        for p in below(place):
            groups.setdefault(p.parent, []).append(p)
        for folder, presets in groups.items():
            for name, endings in ENDINGS.items():
                own = {p.name: p.relative_to(REPO).as_posix() for p in presets if p.name.lower().endswith(endings)}
                if own:
                    result.append((name, folder, own))
    for no, (place, count) in enumerate(samples):
        for name, endings in ENDINGS.items():
            chosen = spread([p for p in below(place) if p.name.lower().endswith(endings)], count)
            for start in range(0, len(chosen), PORTION):
                # Copied: the standalones render whole folders. The number keeps equal names apart.
                folder = temp / f"sample{no}_{name}_{start}"
                folder.mkdir()
                own = {}
                for i, p in enumerate(chosen[start:start + PORTION], start):
                    copy = f"{i:05}{p.suffix.lower()}"
                    shutil.copyfile(p, folder / copy)
                    own[copy] = f"sample/{p.relative_to(place).as_posix()}"
                result.append((name, folder, own))
    return result


def take(base: Path | None, only: str, frames: int, qt: str, gpu: str = "", also: list[Path] = [],
         samples: list[tuple[Path, int]] = [], wanted: set[str] | None = None) -> dict[str, str]:
    """{preset: SHA-256 of its pictures}; with <wanted> only the folders that hold one of these presets."""
    files = tracked()
    # The variable asks a laptop with two cards for the NVIDIA one, for this process only.
    env = dict(os.environ, **({"SHIM_MCCOMPAT": "0x800000001"} if gpu else software_renderer()))
    env.setdefault("LUMIVIZ_REF_SCREEN", "DISPLAY2")
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"    # two screens with different scales gave pictures of different sizes
    if qt:
        env["PATH"] = qt + os.pathsep + env["PATH"]
    pictures: dict[str, str] = {}
    bundled = set(files)
    copies = tempfile.TemporaryDirectory(prefix="lang_samples_")
    for name, place, presets in jobs(files, also, samples, Path(copies.name)):
        folder = place.relative_to(REPO).as_posix() if place.is_relative_to(REPO) else place.name
        if only not in folder or (wanted is not None and wanted.isdisjoint(presets.values())):
            continue
        start = time.time()
        with tempfile.TemporaryDirectory(prefix="lang_images_") as temp:
            out = Path(temp)
            command = [str(program(name, base)), str(place), "--auto", "--frames", str(frames), "--size", "{}x{}".format(*SIZE), "--out", temp]
            if name == "AvsStandalone":
                command += ["--save-every", str(EVERY), "--beat-period", str(BEAT)]
            for attempt in range(1, ATTEMPTS + 1):
                try:
                    done = run(command, env, 45 + 4 * len(presets))
                    break
                except subprocess.TimeoutExpired as e:
                    stopped = e.stdout
                    reached = re.findall(r"=== Preset [^=]*===", (e.stdout or b"").decode("utf-8", "replace"))
                    print(f"{folder}: {name} did not end (attempt {attempt}): {(reached or ['no preset'])[-1]}", flush=True)
            else:
                if set(presets.values()) <= bundled:
                    raise SystemExit(3)
                # A preset from outside may hang for good: the pictures up to it count, the rest is "no picture".
                done = subprocess.CompletedProcess(command, -1, stopped or b"", b"")
            log = done.stdout.decode("utf-8", "replace")
            card = re.search(r"GL initiali(?:zed|siert):[^\r\n]*", log)
            if card is None or (gpu or "llvmpipe") not in card.group(0):
                print(f"{folder}: not drawn by {gpu or 'the software renderer'} (exit {done.returncode})\n{log[-600:]}")
                raise SystemExit(3)
            got = {}
            for p in out.glob("*_auto.png"):
                png, stem = p.read_bytes(), PICTURE.sub("", p.name)
                if size_of(png) != SIZE:
                    print(f"{folder}: {p.name} has the size {size_of(png)}, not {SIZE}")
                    raise SystemExit(3)
                early = out / f"{stem}_f{EARLY:04}.png"
                hashes = [hashlib.sha256(early.read_bytes()).hexdigest()] if early.is_file() else []
                got[stem] = " ".join([*hashes, hashlib.sha256(png).hexdigest()])
            if gpu and not pictures:
                print(card.group(0), flush=True)
        for file, preset in presets.items():
            # AvsStandalone writes the whole name with "_" for ".", MilkdropStandalone the name without its ending.
            pictures[preset] = got.get(file.replace(".", "_"), got.get(file.rpartition(".")[0], "no picture"))
        print(f"{time.time() - start:5.0f} s  {len(presets):3} presets  {folder}", flush=True)
    copies.cleanup()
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
        else:
            (*early, last), (*early_now, last_now) = old.split(" "), now.split(" ")
            if last != last_now and preset not in free:
                problems.append(f"another picture: {path}")
            elif early and early_now and early != early_now and f"{preset} early" not in free:
                problems.append(f"another early picture: {path}")
    return problems + [f"new: {p}" for p in rest]


def settle(before: dict[str, str], after: dict[str, str], names: NameMap, free: set[str], draw) -> dict[str, str]:
    """<after>, with the picture of the reference wherever draw(presets) brings exactly that one after all."""
    after = dict(after)

    def differ(old: str, new: str, picture: str) -> bool:
        return bool(compare({old: before[old]}, {new: picture}, names, free))
    for again in range(1, REDRAWS + 1):
        pairs = [(old, names.paths.get(old, old)) for old in before]
        still = [(old, new) for old, new in pairs if new in after and differ(old, new, after[new])]
        if not still or len(still) > REDRAWS_UP_TO:
            break
        drawn = draw({new for _, new in still})
        for old, new in still:
            same = new in drawn and not differ(old, new, drawn[new])
            if same:
                after[new] = drawn[new]
            print(f"drawn again ({again}), {'now as before' if same else 'still another'}: {new}", flush=True)
    return after


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--take", type=Path)
    ap.add_argument("--compare", type=Path, nargs=2)
    ap.add_argument("--map", type=Path)
    ap.add_argument("--like", type=Path, metavar="FILE", help="with --take: the pictures to draw again for")
    ap.add_argument("--programs", type=Path, help="folder that holds <program>/bin/<configuration>/")
    ap.add_argument("--qt", default="", help="folder of opengl32sw.dll, if it is not beside the program")
    ap.add_argument("--gpu", default="", metavar="NAME")
    ap.add_argument("--also", type=Path, action="append", default=[])
    ap.add_argument("--sample", nargs=2, action="append", default=[], metavar=("FOLDER", "COUNT"))
    ap.add_argument("--varying", type=Path, default=VARYING_FILE)
    ap.add_argument("--only", default="")
    ap.add_argument("--frames", type=int, default=30)
    ap.add_argument("--limit", type=int, default=60)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    names = NameMap.parse(a.map.read_text("utf-8")) if a.map else NameMap()
    free = varying(a.varying.read_text("utf-8")) if a.varying.is_file() else set()
    if a.take:
        def draw(wanted: set[str] | None = None) -> dict[str, str]:
            return take(a.programs, a.only, a.frames, a.qt, a.gpu, [p.resolve() for p in a.also],
                        [(Path(p).resolve(), int(n)) for p, n in a.sample], wanted)
        pictures = draw()
        if not pictures:
            ap.error("no preset")
        if a.like:
            pictures = settle(json.loads(a.like.read_text("utf-8")), pictures, names, free, draw)
        a.take.write_text(json.dumps(pictures, indent=1, ensure_ascii=False, sort_keys=True) + "\n", "utf-8", newline="\n")
        print(f"{len(pictures)} presets, {sum(p == 'no picture' for p in pictures.values())} without a picture")
        return 0
    if not a.compare:
        ap.error("--take or --compare")
    before, after = (json.loads(p.read_text("utf-8")) for p in a.compare)
    problems = compare(before, after, names, free)
    for p in problems[:a.limit]:
        print(p)
    if len(problems) > a.limit:
        print(f"... and {len(problems) - a.limit} more")
    print(f"{len(before)} pictures compared, {len(problems)} differences: {'FAIL' if problems else 'PASS'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
