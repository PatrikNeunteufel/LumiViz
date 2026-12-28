"""S319 (BO22 a, BO23 a): die Bogenkraft des gestimmten Wegs in N je Staerke, gegen Askenfelt 1988 Abb. 5 (Violine, Crescendo pp -> ff).

    python 2026-12-28_S319_kraft_je_staerke.py <name=bow_path.json> ...

Askenfelt: 0,3 bis 0,7 N im pp, rund 2,6 N (Aufstrich) und mindestens 3 N (Abstrich) im ff; Abstand 35 mm, etwa halbiert; bis 0,3 m/s.
Dazu der Anteil der Tasten, die im ff auf 5 % an der Kraftgrenze des Instruments liegen.
"""
import json
import math
import sys

import numpy as np

LIMIT = dict(violin=3.0, viola=3.5, cello=4.0, double_bass=8.0)
S = ("Pp", "P", "Mf", "F", "Ff")


def points(node):
    return {int(k): v for k, v in node["points"]}


for arg in sys.argv[1:]:
    name, path = arg.split("=", 1)
    inst = json.load(open(path, encoding="utf-8"))["instruments"]
    if name == "?":
        first = next(iter(inst.values()))["bowPath"][0]
        print({k: (v if not isinstance(v, dict) else str(v)[:90]) for k, v in first.items()})
        continue
    print(f"\n### {name}\n\n| Instrument | Saite von unten | Kraft in N, Median pp / p / mf / f / ff | groesste ff | ff / pp | ff an der Grenze |\n|---|---|---|---|---|---|")
    for i in LIMIT:
        for s, row in enumerate(inst[i]["bowPath"]):
            f = [np.array(list(points(row["force" + x]).values())) for x in S]
            at = np.mean(f[4] > 0.95 * LIMIT[i])
            print(f"| {i} | {s} | " + " / ".join(f"{np.median(x):.2f}" for x in f) + f" | {f[4].max():.2f} | {np.median(f[4] / f[0]):.1f} | {100 * at:.0f} % |")
