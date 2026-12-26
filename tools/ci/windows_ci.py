"""Build and check LumiViz on a clean Windows machine (GitHub runner or a fresh clone).

.github/workflows/lumiviz-windows.yml calls this script. It also runs in a fresh local clone,
which is how it is tested. Never run it in the working copy: it writes to externals/bass.

    python tools/ci/windows_ci.py bass       fetch BASS from un4seen.com into externals/bass
    python tools/ci/windows_ci.py build      configure and build Testing (MSVC, Ninja), pack the programs into ci/programs
    python tools/ci/windows_ci.py check --check <name> [--part 1 --parts 3]
                                             run one of the checks of plan.py with the packed programs

BASS must not be passed on (externals/bass/SETUP.md) and this repository is public. Every job
fetches it itself; it is neither packed nor part of a result.

Every step writes ci/result/<name>/ with a time.json. Exit 0 = the step ran (differences and red
tests are judged by collect.py), 3 = it did not.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.request
import zipfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PRESET = "windows-ninja-testing-msvc"
BUILD = REPO / "out" / "build" / PRESET
PACK = REPO / "ci" / "programs"
RESULT = REPO / "ci" / "result"
WEIGHTS = Path(__file__).with_name("durations.json")

TARGETS = ("LumiViz", "LumiViz.UnitTests", "LumiViz.IntegrationTests", "LumiViz.ReferenceTests", "AvsStandalone",
           "MilkdropStandalone")
PACKED = TARGETS[1:]
TESTS = {"unit": "LumiViz.UnitTests", "integration": "LumiViz.IntegrationTests", "reference": "LumiViz.ReferenceTests"}
BASS = {"bass24": "bass", "bassflac24": "bassflac", "bassmix24": "bassmix"}
LUA_URL = "https://www.lua.org/ftp/lua-5.4.2.tar.gz"
LUA_SHA256 = "11570d97e9d7303c0a59567ed1ac7c648340cd0db10d5fd594c09223ef2f524f"
# One test file runs in one process, so that a crash costs only that file. The longest on the runner is
# test_InstrumentModelsBrass.cpp with 22 minutes (durations.json); the limit only ends a process that hangs.
FILE_TIMEOUT = 90 * 60


def stop(text: str) -> None:
    print(f"STOP: {text}", flush=True)
    raise SystemExit(3)


def bass() -> None:
    for folder, name in BASS.items():
        target = REPO / "externals" / "bass" / folder
        needed = [target / f"win/c/{name}.h", target / f"win/c/x64/{name}.lib", target / f"win/x64/{name}.dll"]
        if all(p.is_file() for p in needed):
            continue
        url = f"https://www.un4seen.com/files/{folder}.zip"
        for attempt in range(4):
            try:
                with urllib.request.urlopen(url, timeout=60) as answer:
                    data = answer.read()
                zipfile.ZipFile(io.BytesIO(data)).extractall(target)
                break
            except (OSError, zipfile.BadZipFile) as e:
                print(f"{url}: {e}", flush=True)
                time.sleep(15 * (attempt + 1))
        # The packages hold their files below win/ or directly in the root.
        if not (target / "win").is_dir():
            inner = target.with_name(folder + "_inner")
            target.rename(inner)
            target.mkdir()
            inner.rename(target / "win")
        missing = [str(p.relative_to(REPO)) for p in needed if not p.is_file()]
        if missing:
            stop(f"{folder}: missing after the download: {missing}")
        print(f"fetched: {folder}", flush=True)
    # un4seen replaces a package under the same address. A new one could change a result without any change of ours.
    out = RESULT / "bass"
    out.mkdir(parents=True, exist_ok=True)
    sums = {n: hashlib.sha256((REPO / "externals/bass" / f / "win/x64" / f"{n}.dll").read_bytes()).hexdigest()[:16]
            for f, n in BASS.items()}
    (out / "bass.json").write_text(json.dumps(sums) + "\n", "utf-8")
    print(sums, flush=True)


def developer_environment() -> dict[str, str]:
    """The variables of the x64 developer prompt of the newest Visual Studio."""
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    found = subprocess.run([str(vswhere), "-latest", "-products", "*", "-property", "installationPath"], capture_output=True,
                           text=True, check=True).stdout.strip()
    if not found:
        stop("Visual Studio not found")
    prompt = Path(found) / "VC/Auxiliary/Build/vcvars64.bat"
    done = subprocess.run(f'"{prompt}" >nul && set', shell=True, capture_output=True, text=True, errors="replace")
    env = dict(line.split("=", 1) for line in done.stdout.splitlines() if "=" in line)
    if "VCToolsVersion" not in env:
        stop(f"no developer environment in {found}")
    print(f"{found}, tools {env['VCToolsVersion']}", flush=True)
    tools = Path(found) / "Common7/IDE/CommonExtensions/Microsoft/CMake"
    # Clang and MinGW of the runner also stand in the path: name the compiler.
    return env | {"CC": "cl", "CXX": "cl",
                  "PATH": os.pathsep.join([str(tools / "CMake/bin"), str(tools / "Ninja"), env.get("PATH") or env["Path"]])}


def lua(env: dict[str, str]) -> None:
    """lua54.dll and its import library: .gitignore keeps them out of the repository. Same version as the headers in it."""
    folder = REPO / "externals/lua54/win"
    dll, library = folder / "bin/lua54.dll", folder / "lib/lua54.lib"
    if dll.is_file() and library.is_file():
        return
    with urllib.request.urlopen(LUA_URL, timeout=60) as answer:
        data = answer.read()
    if hashlib.sha256(data).hexdigest() != LUA_SHA256:
        stop(f"checksum of {LUA_URL} differs")
    with tempfile.TemporaryDirectory(prefix="lua_") as temp:
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            archive.extractall(temp, filter="data")
        source = next(Path(temp).glob("lua-*/src"))
        files = sorted(p.name for p in source.glob("*.c") if p.name not in ("lua.c", "luac.c"))
        # /MD like the program; LUA_COMPAT_5_3 as in Lua's own makefile
        command = ["cl", "/nologo", "/O2", "/MD", "/LD", "/DLUA_BUILD_AS_DLL", "/DLUA_COMPAT_5_3", *files, "/Fe:lua54.dll"]
        done = subprocess.run(command, cwd=source, env=env, capture_output=True, text=True, errors="replace",
                              executable=shutil.which("cl", path=env["PATH"]))
        if done.returncode:
            stop(f"Lua does not build:\n{done.stdout[-1500:]}")
        for built, place in ((source / "lua54.dll", dll), (source / "lua54.lib", library)):
            place.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(built, place)
    print("built: Lua", flush=True)


def logged(command: list[str], log: Path, env: dict[str, str]) -> int:
    with log.open("wb") as file:
        return subprocess.run(command, cwd=REPO, env=env, stdout=file, stderr=subprocess.STDOUT, shell=False).returncode


def build(jobs: int) -> None:
    out = RESULT / "build"
    env = developer_environment()
    if not os.environ.get("QT_ROOT"):
        stop("QT_ROOT is not set")
    lua(env)
    cmake = shutil.which("cmake", path=env["PATH"]) or stop("cmake not found")
    times = {}
    for name, command in (("configure", [cmake, "--preset", PRESET]),
                          ("build", [cmake, "--build", str(BUILD), "-j", str(jobs), "--target", *TARGETS])):
        start = time.time()
        code = logged(command, out / f"{name}.txt", env)
        times[name] = round(time.time() - start)
        lines = (out / f"{name}.txt").read_text("utf-8", "replace").splitlines()
        if code:
            errors = [x.strip() for x in lines if re.search(r"(error|fatal|CMake Error|FAILED)", x)]
            print("\n".join(list(dict.fromkeys(errors))[:40] + lines[-25:]))
            write_time(out, times)
            stop(f"{name} failed (exit {code})")
        print(f"{name}: {times[name]} s", flush=True)
    warnings = {x.strip() for x in lines if re.search(r"warning (C|LNK)\d+", x)}
    (out / "warnings.txt").write_text("\n".join(sorted(warnings)) + "\n", "utf-8")
    pack()
    write_time(out, times | {"warnings": len(warnings)})


def bin_folder(target: str) -> Path:
    found = list((BUILD / "exec" / target / "bin").glob(f"*/{target}.exe"))
    if len(found) != 1:
        stop(f"{target}: expected one program, found {found}")
    return found[0].parent


def pack() -> None:
    if PACK.exists():
        shutil.rmtree(PACK)
    mesa = Path(os.environ["QT_ROOT"]) / "bin" / "opengl32sw.dll"
    if not mesa.is_file():
        stop(f"the software renderer of Qt is missing: {mesa}")
    for target in PACKED:
        source = bin_folder(target)
        place = PACK / target / "bin" / source.name
        shutil.copytree(source, place, ignore=shutil.ignore_patterns("*.pdb", "*.ilk", "bass*.dll", "vc_redist*"))
        shutil.copy2(mesa, place)
    left = [p for p in PACK.rglob("*") if p.name.lower().startswith("bass") and p.suffix.lower() in (".dll", ".lib", ".h")]
    if left:
        stop(f"BASS must not be packed: {left}")
    print(f"packed: {sum(p.stat().st_size for p in PACK.rglob('*') if p.is_file()) / 1e6:.0f} MB", flush=True)


def unpacked(target: str) -> Path:
    """The packed program with the BASS of this machine beside it."""
    found = list((PACK / target / "bin").glob(f"*/{target}.exe"))
    if len(found) != 1:
        stop(f"{target} is not packed")
    for folder, name in BASS.items():
        dll = REPO / "externals/bass" / folder / "win/x64" / f"{name}.dll"
        if not (found[0].parent / dll.name).exists():
            shutil.copy2(dll, found[0].parent)
    return found[0]


def test_files(check: str, part: int, parts: int) -> list[str]:
    """The files of this part: the longest first, each to the part with the least to do."""
    folder = REPO / "projects/apps/LumiViz/tests" / check / TESTS[check].removeprefix("LumiViz.")
    weights = json.loads(WEIGHTS.read_text("utf-8")) if WEIGHTS.is_file() else {}
    files = sorted((p.name for p in folder.glob("*.cpp")), key=lambda n: (-weights.get(n, 1), n))
    load = [0.0] * parts
    mine = []
    for name in files:
        least = load.index(min(load))
        load[least] += weights.get(name, 1)
        if least == part - 1:
            mine.append(name)
    return mine


def run_tests(check: str, part: int, parts: int, out: Path, env: dict[str, str]) -> dict[str, float]:
    exe = unpacked(TESTS[check])
    count = subprocess.run([str(exe), "-c"], cwd=REPO, env=env, capture_output=True, text=True, errors="replace").stdout
    found = re.search(r"filters: (\d+)", count)
    files = test_files(check, part, parts)
    # Written first: collect.py sees which files are missing when the job is cancelled.
    (out / "count.json").write_text(json.dumps({"program": TESTS[check], "cases": int(found[1]) if found else -1,
                                                "files": files}), "utf-8")
    times = {}
    for name in files:
        start = time.time()
        log = out / f"{name}.log"
        with log.open("wb") as file:
            try:
                code = subprocess.run([str(exe), f"--source-file=*{name}", "-r=xml", "-d", f"-o={out / (name + '.xml')}"],
                                      cwd=REPO, env=env, stdout=file, stderr=subprocess.STDOUT, timeout=FILE_TIMEOUT).returncode
            except subprocess.TimeoutExpired:
                code = -1
        times[name] = round(time.time() - start, 1)
        write_time(out, {"check": round(sum(times.values())), "files": times, "exit": "cancelled"})
        print(f"{times[name]:7.1f} s  exit {code}  {name}", flush=True)
        if code == 0:
            log.unlink()
    return times


def check_step(check: str, part: int, parts: int, out: Path) -> None:
    env = dict(os.environ, QT_OPENGL="software", MESA_GL_VERSION_OVERRIDE="3.3", MESA_GLSL_VERSION_OVERRIDE="330",
               PYTHONUTF8="1", PYTHONDONTWRITEBYTECODE="1",
               LUMIVIZ_CORPUS_OPTIONAL="1")  # preset packs and reference clones are not in the repo
    lang = REPO / "tools" / "lang"
    start = time.time()
    files: dict[str, float] = {}
    if check in TESTS:
        files = run_tests(check, part, parts, out, env)
        code = 0
    else:
        command = {"snapshot": [str(lang / "snapshot.py"), str(out / "snapshot"), "--jobs", "3"],
                   "images": [str(lang / "images.py"), "--take", str(out / "images.json"), "--programs", str(PACK)],
                   "writers": [str(lang / "writers.py"), "--take", str(out / "writers.json"), "--jobs", "4"]}[check]
        if check == "snapshot":
            command += ["--exe", str(unpacked("LumiViz.IntegrationTests"))]
        if check == "images":
            for target in ("AvsStandalone", "MilkdropStandalone"):
                unpacked(target)
            for option, file in (("--like", "images.json"), ("--map", "map.txt")):
                if (lang / "baseline" / file).is_file():
                    command += [option, str(lang / "baseline" / file)]
        code = subprocess.run([sys.executable, *command], cwd=REPO, env=env).returncode
        if check == "images" and code == 0 and not (lang / "baseline" / "images.json").is_file():
            # The run that takes the reference draws twice: what differs has to be known before anything is compared.
            second = out / "images_second.json"
            command[command.index("--take") + 1] = str(second)
            code = subprocess.run([sys.executable, *command], cwd=REPO, env=env).returncode
            if code == 0:
                done = subprocess.run([sys.executable, "-X", "utf8", str(lang / "images.py"), "--compare", str(out / "images.json"),
                                       str(second), "--limit", "2000"], cwd=REPO, env=env, capture_output=True)
                (out / "images_twice.txt").write_bytes(done.stdout + done.stderr)
    write_time(out, {"check": round(time.time() - start), "files": files, "exit": code})
    if code:
        stop(f"{check} exit {code}")


def write_time(out: Path, times: dict) -> None:
    (out / "time.json").write_text(json.dumps(times, indent=1) + "\n", "utf-8")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("step", choices=("bass", "build", "check"))
    ap.add_argument("--check", default="")
    ap.add_argument("--part", type=int, default=1)
    ap.add_argument("--parts", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    name = a.step if a.step != "check" else f"{a.check}-{a.part}"
    out = RESULT / name
    if out.exists():
        shutil.rmtree(out)                      # nothing left of an earlier run
    if a.step == "bass":
        bass()
        return 0
    out.mkdir(parents=True)
    if a.step == "build":
        build(a.jobs)
    else:
        check_step(a.check, a.part, a.parts, out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
