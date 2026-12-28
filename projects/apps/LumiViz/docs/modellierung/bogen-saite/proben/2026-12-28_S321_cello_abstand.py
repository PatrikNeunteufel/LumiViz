"""BO33 a: distance of the bow from the bridge in Zenodo 17207713 (Pamies-Vila, CC BY 4.0), per exercise.

python -I -X utf8 2026-12-28_S321_cello_abstand.py <folder with Participant*.zip> [<n>,...]

Reads the motion capture out of the zip. The line of the string goes from the nut marker to the bridge marker, the bow from the
frog marker to the tip marker; the distance is where the two lines come closest, along the string from the bridge marker.
Exercise 7 is bowed on the bridge: its median is the zero of the player. The times of the list are those of the sound; the
clapperboard ("cleck" in the list, the moment its markers stop closing in the motion capture) gives the shift.
"""
import csv, io, sys, zipfile
from pathlib import Path
import numpy as np

FS = 240.0


def number(s):
    s = s.strip().replace(",", ".")
    return float(s) if s and s.lower() != "nan" else np.nan


def exercises(folder, player):
    rows = list(csv.reader(io.open(folder / "BeginningsDurationsR3.csv", encoding="utf-8-sig"), delimiter=";"))
    head = rows[0]
    b, d = head.index(f"P{player}_R3_Begin_s"), head.index(f"P{player}_R3_Duration_s")
    return [(r[1], r[2], number(r[b]), number(r[d])) for r in rows[1:] if r[1]]


def markers(folder, player):
    z = zipfile.ZipFile(folder / f"Participant{player}.zip")
    name = next(n for n in z.namelist() if n.endswith(".csv"))
    # an export of Motive: names of the markers in the row "Name", x y z each, then the rows frame, time, positions
    with z.open(name) as f:
        names = None
        for line in f:
            cells = line.decode("utf-8-sig").rstrip("\r\n").split(",")
            if len(cells) > 2 and cells[1] == "Name":
                names = ["Frame", "Time_s"] + [f"{m.split(':')[-1]}_{'xyz'[i % 3]}" for i, m in enumerate(cells[2:])]
            if cells[0] == "Frame":
                break
        data = np.genfromtxt(f, delimiter=",", encoding="utf-8")
    return names, data


def distance(names, data):
    """Along the string from the bridge marker (mm), the gap between the lines (mm), the length nut to bridge (mm), bow speed (m/s)."""
    p = lambda m: data[:, [names.index(f"{m}_{a}") for a in "xyz"]]
    bridge, nut, tip, frog = p("bridge"), p("topstrings"), p("Tip"), p("Frog")
    s, b = nut - bridge, tip - frog
    length = np.linalg.norm(s, axis=1)
    s, b = s / length[:, None], b / np.linalg.norm(b, axis=1)[:, None]
    w = bridge - frog
    sb, sw, bw = (s * b).sum(1), (s * w).sum(1), (b * w).sum(1)
    along = (sb * bw - sw) / (1 - sb * sb)
    on_bow = (bw - sb * sw) / (1 - sb * sb)
    gap = np.linalg.norm(w + along[:, None] * s - on_bow[:, None] * b, axis=1)
    k = 12
    speed = np.full(len(on_bow), np.nan)
    speed[k:-k] = (on_bow[2 * k:] - on_bow[:-2 * k]) / (2 * k / FS)
    return 1000 * along, 1000 * gap, 1000 * length, speed, np.degrees(np.arccos(np.abs(sb)))


def main():
    folder = Path(sys.argv[1])
    players = [int(x) for x in sys.argv[2].split(",")] if len(sys.argv) > 2 else range(1, 7)
    for n in players:
        names, data = markers(folder, n)
        t = data[:, names.index("Time_s")] if "Time_s" in names else np.arange(len(data)) / FS
        along, gap, length, speed, angle = distance(names, data)
        for m in ("bridgeLeft", "head", "Spike"):  # where the other markers lie: along the string and beside it
            if f"{m}_x" in names:
                p = lambda k: data[:, [names.index(f"{k}_{a}") for a in "xyz"]]
                s, v = p("topstrings") - p("bridge"), p(m) - p("bridge")
                x = (s * v).sum(1) / np.linalg.norm(s, axis=1)
                print(f"   {m}: {1000 * np.nanmedian(x):.1f} mm along, {1000 * np.nanmedian(np.sqrt((v * v).sum(1) - x * x)):.1f} beside")
        print(f"P{n}: {len(data)} frames, {t[0]:.1f} to {t[-1]:.1f} s, nut to bridge {np.nanmedian(length):.1f} mm (10-90 % {np.nanpercentile(length, 10):.1f} to {np.nanpercentile(length, 90):.1f})")
        zero = np.nan
        ex = exercises(folder, n)
        p = lambda m: data[:, [names.index(f"{m}_{a}") for a in "xyz"]]
        d = np.linalg.norm(p("High") - p("Low"), axis=1)[: int(40 * FS)]
        fast = int(np.nanargmin(np.gradient(d)))
        clap = t[fast + int(np.nanargmin(d[fast:fast + 40]))]
        shift = ex[0][2] - clap
        print(f"   clap at {clap:.1f} s, in the list {ex[0][2]:.1f} s")
        ex = [(a, b, c - shift, e) for a, b, c, e in ex]
        for number_, name, begin, dur in ex:
            if number_ == "7" and begin == begin:
                m = (t > begin) & (t < begin + dur) & (np.abs(speed) > 0.02)
                zero = np.nanmedian(along[m])
        for number_, name, begin, dur in ex[1:]:
            m = (t > begin) & (t < begin + dur) & (np.abs(speed) > 0.05)
            if begin != begin or not m.any():
                print(f"  {number_:>3} {name:30} -")
                continue
            # the four strings follow each other, two bars (6 s) each
            q = [np.nanmedian(along[m & (t >= begin + 6 * i + 1) & (t < begin + 6 * i + 5.5)]) - zero if (m & (t >= begin + 6 * i + 1) & (t < begin + 6 * i + 5.5)).any() else np.nan for i in range(4)]
            a = along[m]
            print(f"  {number_:>3} {name:30} raw {np.nanmedian(a):6.1f}  over ex. 7 {np.nanmedian(a) - zero:6.1f} (10-90 % {np.nanpercentile(a, 10) - zero:6.1f} to {np.nanpercentile(a, 90) - zero:6.1f})"
                  f"  A D G C {q[0]:6.1f} {q[1]:6.1f} {q[2]:6.1f} {q[3]:6.1f}  gap {np.nanmedian(gap[m]):5.1f}  speed {np.nanmedian(np.abs(speed[m])):.2f} m/s  angle {np.nanmedian(angle[m]):.0f}")


main()
