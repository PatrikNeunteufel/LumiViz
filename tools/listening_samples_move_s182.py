"""Move U6 (S182, Aufloesung_IC_Plan.md, AU3, AU3-1 a): audio probes to `…\\cmake\\samples\\Hoerproben\\`.

    python tools/listening_samples_move_s182.py kopiere     # copy, check SHA-256 per file
    python tools/listening_samples_move_s182.py loesche     # delete the sources in LumiViz (only if the target is identical)

a) IC `hoertest/listen/<classIndex>/` as a whole -> `Hoerproben\\IC\\<classIndex>\\`; `liste.json`, `klaenge.sha256` additionally to
   LumiViz `hoertest/listen/ic/<classIndex>/` (versioned, AU3-1 a). Nothing is deleted in IC.
b) LumiViz `hoertest/listen/<list_>/` with `klaenge/` -> `Hoerproben\\LumiViz\\<list_>\\` (list, fingerprints, sounds); in the
   repo `liste.json`, `klaenge.sha256` stay; `delete_files` removes only `klaenge/` there (not versioned).
c) LumiViz `.claude/handover/hoerproben_*` and `salamander_31d3`, `salamander_31d6` unchanged ->
   `Hoerproben\\LumiViz\\<folder>\\`; `delete_files` removes the source.
d) HoerTest_Helper `out/build/windows-ninja-release-clang/exec/Hoertest/bin/Release/` -> `Hoerproben\\_werkzeug\\Hoertest\\`
   with `FASSUNG.txt` (commit of HoerTest_Helper).
Writes `Hoerproben\\UMZUG_S182.tsv` (sha256, target, source).
"""

import hashlib
import shutil
import subprocess
import sys
from pathlib import Path

C = Path(__file__).resolve().parents[2]
R, IC, HT = C / "LumiViz", C / "InstrumentsCalculation", C / "HörTest_Helper"
TARGET = C / "samples" / "Hoerproben"
LIST = TARGET / "UMZUG_S182.tsv"
HANDOVER = R / ".claude" / "handover"
HT_EXE = HT / "out/build/windows-ninja-release-clang/exec/Hoertest/bin/Release"


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def plan():
    """(source, target, deletable) per file."""
    result = []
    for k in sorted((IC / "hoertest/listen").iterdir()):
        for p in sorted(k.rglob("*")):
            if p.is_file():
                result.append((p, TARGET / "IC" / k.name / p.relative_to(k), False))
                if p.parent == k and p.name in ("liste.json", "klaenge.sha256"):
                    result.append((p, R / "hoertest/listen/ic" / k.name / p.name, False))
    for l in sorted((R / "hoertest/listen").iterdir()):
        if not (l / "klaenge").is_dir():
            continue
        for p in sorted(l.rglob("*")):
            if p.is_file():
                im_repo = p.parent == l
                result.append((p, TARGET / "LumiViz" / l.name / p.relative_to(l), not im_repo))
    for o in sorted(list(HANDOVER.glob("hoerproben_*")) + [HANDOVER / "salamander_31d3", HANDOVER / "salamander_31d6"]):
        for p in sorted(o.rglob("*")):
            if p.is_file():
                result.append((p, TARGET / "LumiViz" / o.name / p.relative_to(o), True))
    for p in sorted(HT_EXE.rglob("*")):
        if p.is_file():
            result.append((p, TARGET / "_werkzeug" / "Hoertest" / p.relative_to(HT_EXE), False))
    return result


def copy():
    rows = ["sha256\tziel\tquelle"]
    n = b = 0
    for q, z, _ in plan():
        h = sha(q)
        if z.exists() and sha(z) != h:
            raise SystemExit(f"Target with different content: {z}")
        z.parent.mkdir(parents=True, exist_ok=True)
        if not z.exists():
            shutil.copy2(q, z)
        if sha(z) != h:
            raise SystemExit(f"Copy differs: {z}")
        rows.append(f"{h}\t{z}\t{q}")
        n += 1
        b += q.stat().st_size
    commit = subprocess.run(["git", "-C", str(HT), "log", "-1", "--format=%H %ci %s"], capture_output=True, text=True,
                            encoding="utf-8").stdout.strip()
    (TARGET / "_werkzeug" / "Hoertest" / "FASSUNG.txt").write_text(
        f"Hoertest.exe aus HoerTest_Helper, Bau windows-ninja-release-clang (Release)\nCommit: {commit}\n"
        f"Kopiert: S182 (LumiViz), tools/hoerproben_umzug_s182.py\n", encoding="utf-8", newline="\n")
    LIST.write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    print(f"{n} files copied ({b / 1e6:.0f} MB), SHA-256 equal for each; HoerTest_Helper {commit[:12]}")


def delete_kit():
    way = 0
    folder = set()
    for q, z, deletable in plan():
        if not deletable or not q.exists():
            continue
        if sha(q) != sha(z):
            raise SystemExit(f"not equal, nothing deleted from: {q}")
        q.unlink()
        way += 1
        folder.add(q.parent)
    for o in sorted(folder, key=lambda p: len(p.parts), reverse=True):
        while o != R and o.exists() and not any(o.iterdir()) and o != HANDOVER and o != R / "hoertest/listen":
            o.rmdir()
            o = o.parent
    print(f"{way} files deleted in LumiViz")


if __name__ == "__main__":
    {"kopiere": copy, "loesche": delete_kit}[sys.argv[1]]()
