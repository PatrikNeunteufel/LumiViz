"""Alto recorder CL 417 (Poerschmann): resonances from the measured dimensions against its own tuning table.

Usage: python 2026-12-31_S327_blockfloete_gegenprobe.py <folder Musikmuseet_CL417_Altblockfloete under samples> [<degrees C>]
The two tables stay outside the repo until the museum allows it (FL4-1 a).

Independent of the program of the run: holes and losses from the reed class, window from the probe of S327. Nothing is fitted.
Per note also theta = U / (f W) of the blowing pressure in the table. Thumb half open is taken as a hole of 3 mm diameter.
"""
import contextlib
import importlib.util
import io
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    argv, sys.argv = sys.argv, sys.argv[:1]
    with contextlib.redirect_stdout(io.StringIO()):
        spec.loader.exec_module(module)
    sys.argv = argv
    return module


T = load(HERE.parent.parent / "rohrblatt-rohr/proben/2026-12-30_S325_tonloch_bezug.py")
WINDOW = load(HERE / "2026-12-31_S327_fenster_und_bak.py")
TABLES = pathlib.Path(sys.argv[1])
CELSIUS = float(sys.argv[2]) if len(sys.argv) > 2 else 20.0
T.C = 331.45 * math.sqrt(1 + CELSIUS / 273.15)
T.RHO = 1.2929 * 273.15 / (273.15 + CELSIUS)
rows = [z.split("\t") for z in (TABLES / "2026-12-31_S327_altblockfloete_masse_cl417.tsv").read_text("utf-8").splitlines() if not z.startswith("#")]
bore = [(float(r[2]) / 1e3, float(r[5]) / 2e3) for r in rows if r[0] == "bohrung" and r[1] != "ende"]
head = {r[1]: float(r[5]) / 1e3 for r in rows if r[0] == "kopf"}
W, WIDTH = head["fenster_laenge_W"], head["fenster_breite"]
X0 = head["kernspalt_ende_x"] + W / 2  # middle of the window
END = next(float(r[2]) / 1e3 for r in rows if r[:2] == ["bohrung", "ende"])
points = [(0.0, bore[0][1])] + [(x - X0, r) for x, r in bore] + [(END - X0, bore[-1][1])]
holes = [(float(r[2]) / 1e3 - X0, float(r[5]) / 2e3, float(r[6]) / 1e3) for r in rows if r[0] == "loch"]
mass = sum(WINDOW.inertance(math.radians(15), 5.6e-3, bore[0][1], WIDTH, W)) * T.RHO / WINDOW.RHO


def total(f, grip):
    closed = set(grip)
    chosen = [(x, 1.5e-3 if i == 0 and "Ø" in grip else b, h, str(i) not in closed) for i, (x, b, h) in enumerate(holes)]
    return abs(T.impedance(points, chosen, 0.0, f) + 2j * math.pi * f * mass)


groups = {"thumb closed or open": [], "thumb half open": []}
for z in (TABLES / "2026-12-31_S327_altblockfloete_stimmung_cl417.tsv").read_text("utf-8").splitlines():
    if z.startswith("#") or z.startswith("note"):
        continue
    note, _, _, pa, grip, _, freq, _ = z.split("\t")
    goal, pa = float(freq), float(pa)
    grid = goal * 2 ** (np.arange(-200, 201, 8) / 1200)
    a = np.array([total(f, grip) for f in grid])
    low = [i for i in range(1, len(a) - 1) if a[i] <= a[i - 1] and a[i] <= a[i + 1]]
    i = min(low, key=lambda k: abs(k - 25))
    p = np.polyfit([-8, 0, 8], a[i - 1:i + 2] ** 2, 2)
    cents = -200 + 8 * i - p[1] / (2 * p[0])
    groups["thumb half open" if "Ø" in grip else "thumb closed or open"].append(cents)
    print(f"{note:6s} {grip:10s} {goal:7.1f} Hz  {cents:+5.0f} cents   {pa:4.0f} Pa  theta {math.sqrt(2 * pa / T.RHO) / (goal * W):5.1f}")
for name, c in groups.items():
    print(f"{name}: n = {len(c)}, mean {np.mean(c):+.0f}, spread (sd) {np.std(c):.0f}, largest {max(c, key=abs):+.0f} cents at {CELSIUS} C")
