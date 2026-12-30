"""First modes per fingering of four early Heckel bassoons (Rachor, comparison sheet), linear, no reed.

Usage: python 2026-12-30_S325_fagott_vier_heckel.py <folder "ergebnisse" of the Research-Werkbank>

Same calculation as 2026-12-30_S325_bohrungen_oboe_fagott.py (rohr.py of rb11 with Eq. (16) of Debut 2005 corrected); crook and
equivalent volume 1.9 cm^3 from Grothe 2014. No side key holes. Data: ../recherche/2026-12-30_S325_fagott_vier_heckel.tsv
"""
import pathlib
import sys

import numpy as np

source = (pathlib.Path(sys.argv[1]) / "2026-11-17_rb11_rohrblatt_grundlagen" / "rohr.py").read_text("utf-8")
WRONG = "hr = 0.82 * b * (1 + (0.77 * k * b) ** 2) / (1 + 0.77 * k * b)"
assert source.count(WRONG) == 1
rohr = {}
exec(source.replace(WRONG, "hr = 0.82 * b * (1 + 0.77 * k * b) / (1 + (0.77 * k * b) ** 2)"), rohr)

table = pathlib.Path(__file__).parent.parent / "recherche" / "2026-12-30_S325_fagott_vier_heckel.tsv"
rows = [x.split("\t") for x in table.read_text("utf-8").splitlines() if x and not x.startswith("#")]
CROOK = 328.0
NAMES = "f2 e d c b a g f1 e1 d1 c1".split()
MIDI = {"A#1": 34, "C2": 36, "D2": 38, "E2": 40, "F2": 41, "G2": 43, "A2": 45, "B2": 47, "C3": 48, "D3": 50, "E3": 52, "F3": 53}
TONES = "F3 E3 D3 C3 B2 A2 G2 F2 E2 D2 C2".split()

for column in range(1, 5):
    v = {r[0]: float(r[column]) for r in rows[1:]}
    boot = CROOK + v["wing_length"] - v["wing_tenon"]
    turn = boot + v["boot_length"] + v["extreme_bore"] - (v["boot_sep_small"] + v["boot_sep_large"]) / 2
    top = turn + v["boot_length"]                       # top of the boot on the large bore
    long = top - v["long_tenon_bottom"]
    bell = long + v["long_length"] - v["bell_socket"]
    end = bell + v["bell_length"]
    rod = {d: v[f"d{d}"] for d in range(10, 33) if v[f"d{d}"] > 0}
    points = [(0, 4.2), (CROOK - .1, 8.8), (CROOK, v["choke_bore"])]
    points += [(CROOK + v["wing_length"] - x, d) for d, x in rod.items()
               if d <= 16 and v["choke_bore"] < d < v["wing_bottom_bore"] and x > v["wing_tenon"]]
    points += [(boot - .1, v["wing_bottom_bore"]), (boot + .1, v["boot_top_small"])]
    points += [(boot + x, d) for d, x in rod.items() if 17 <= d <= 19] + [(boot + v["boot_length"], v["boot_sep_small"])]
    points += [(turn, v["boot_sep_large"])]
    points += [(top - x, d) for d, x in rod.items() if 20 <= d <= 24 and x > v["long_tenon_bottom"]]
    points += [(long - .1, v["boot_top_large"]), (long, v["long_bottom_bore"])]
    points += [(long + v["long_length"] - x, d) for d, x in rod.items() if d >= 25]
    points += [(bell, v["long_top_bore"]), (bell + .1, v["bell_bottom_bore"]), (end, v["bell_top_bore"])]
    assert all(a[0] < b[0] for a, b in zip(points[:-1], points[1:])), (column, points)
    place = [CROOK + v["wing_f2"], CROOK + v["wing_e"], CROOK + v["wing_d"], boot + v["boot_c"], boot + v["boot_b"], boot + v["boot_a"],
             top - v["boot_g"], top - v["boot_f1"], long + v["long_e1"], long + v["long_d1"], long + v["long_c1"]]
    miss = [v[f"bore_{n}"] - np.interp(x, [p[0] for p in points], [p[1] for p in points]) for n, x in zip(NAMES, place)]
    bore = [(x / 1000, d / 2000) for x, d in points]
    print(f"\nHeckel{column}: {end:.0f} mm; bore at the holes, sheet minus profile " + " ".join(f"{m:+.1f}" for m in miss))
    f = np.arange(35, 700, 0.5)
    for volume in (0.0, 1.9e-6):
        cents, text = [], []
        for tone, midi in MIDI.items():
            first = TONES.index(tone) if tone in TONES else 11
            holes = [(x / 1000, v[f"hole_{n}"] / 2000, v[f"depth_{n}"] / 1000, i >= first) for i, (n, x) in enumerate(zip(NAMES, place))]
            m = rohr["moden"](f, rohr["Bohrung"](bore, holes, volumen=volume).impedanz(f), 3)
            cents.append(1200 * np.log2(m[0][0] / (440 * 2 ** ((midi - 69) / 12))))
            text.append(f"{tone} {cents[-1]:+.0f} ({m[1][0] / m[0][0]:.2f})")
        print(f" {volume * 1e6:.1f} cm^3: mean {np.mean(cents):+.0f} sigma {np.std(cents, ddof=1):.0f} | " + "  ".join(text))
