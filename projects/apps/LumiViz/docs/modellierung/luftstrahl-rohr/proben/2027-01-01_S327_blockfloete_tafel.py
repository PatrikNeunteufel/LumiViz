"""The alto recorder CL 417 as a text for `2027-01-01_S327_strahl_volksfloete.cpp played` (38-3).

Usage: python 2027-01-01_S327_blockfloete_tafel.py <folder Musikmuseet_CL417_...> <out.txt> [celsius]

The dimensions and the played frequencies are local only until the museum agrees (FL4-1 a): write the output outside the repository.
Same geometry as `2027-01-01_S327_mund_und_griffe.py recorder`: tube from the block, window after Ernoult & Fabre 2017, half open thumb hole 3 mm.
"""
import importlib.util
import math
import pathlib
import sys

spec = importlib.util.spec_from_file_location("fenster", pathlib.Path(__file__).parent / "2026-12-31_S327_fenster_und_bak.py")
module = importlib.util.module_from_spec(spec)
saved, sys.argv = sys.argv, [sys.argv[0]]
import contextlib
import io
with contextlib.redirect_stdout(io.StringIO()):
    spec.loader.exec_module(module)
sys.argv = saved

folder, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
table = lambda name: [z.split("\t") for z in next(folder.glob(name)).read_text("utf-8").splitlines() if not z.startswith("#")]
rows = table("*masse*")
bore = [(float(r[2]) / 1e3, float(r[5]) / 2e3) for r in rows if r[0] == "bohrung" and r[1] != "ende"]
head = {r[1]: float(r[5]) / 1e3 for r in rows if r[0] == "kopf"}
W, H, h = head["fenster_laenge_W"], head["fenster_breite"], head["kernspalt_hoehe_ende"]
x0 = head["kernspalt_ende_x"]
end = next(float(r[2]) / 1e3 for r in rows if r[:2] == ["bohrung", "ende"])
points = [(0.0, bore[0][1])] + [(x - x0, r) for x, r in bore if x > x0] + [(end - x0, bore[-1][1])]
mass = sum(module.inertance(math.radians(15), 5.6e-3, bore[0][1], H, W)) / 1.2


def radius(x):
    for (a, ra), (b, rb) in zip(points, points[1:]):
        if a <= x <= b:
            return ra + (rb - ra) * (x - a) / max(b - a, 1e-9)
    return points[-1][1]


lines = [f"air {sys.argv[3] if len(sys.argv) > 3 else 20}", f"mouth {mass:.5g} {W:.5g} {H:.5g} {h:.5g}"]
lines += [f"tube {b - a:.6g} {ra:.6g} {rb:.6g}" for (a, ra), (b, rb) in zip(points, points[1:]) if b - a > 1e-6]
holes = [(float(r[2]) / 1e3 - x0, float(r[5]) / 2e3, float(r[6]) / 1e3) for r in rows if r[0] == "loch"]
for r in table("*stimmung*"):
    if r[0] == "note":
        continue
    grip = r[4]
    half = "Ø" in grip
    lines.append(f"note {r[0]} {2 if half or r[0] == chr(103) + chr(35) + chr(39) * 2 else 1} {float(r[3]):.5g} {float(r[6]):.6g}")
    for i, (x, b, c) in enumerate(holes):
        is_open = str(i) not in grip
        if i == 0 and half:
            b, is_open = 1.5e-3, True
        if not is_open:
            c = max(0.2e-3, c - 0.76 * b * b / radius(x))  # the finger fills a part of the hole
        lines.append(f"hole {x:.6g} {b:.6g} {c:.6g} {radius(x) + c:.6g} {int(is_open)}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"W {1e3 * W:.2f} mm, h {1e3 * h:.2f} mm, mass of the window as length of the bore {1e3 * mass * math.pi * bore[0][1] ** 2:.1f} mm")
