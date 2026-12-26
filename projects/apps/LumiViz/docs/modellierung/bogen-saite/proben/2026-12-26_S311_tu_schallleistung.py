"""S311 (BO5 a): BO2 und die Dynamik aus BO3 an der Schallleistung der TU-Berlin-Datenbank (32 Mikrofone).

    python tu_schallleistung.py <3_Audio_Features.csv>

Nur Einzeltoene (`_et_`). Schallleistung in dB, ohne Gehoerbewertung, im gehaltenen Ton; Kennzahlen wie KQ34 a.
"""
import csv
import re
import sys
from collections import defaultdict

import numpy as np

HALB = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11, "h": 11}
SCHWELLE = {"ff": (15, 12, 3), "pp": (18, 15, 4), "bass": (22, 12, 4)}
STREICHER = ("Violin", "Viola", "Cello", "Double bass")


def midi(t):
    m = re.fullmatch(r"([a-h])(k?)(\d)", t)
    return 12 * (int(m[3]) + 1) + HALB[m[1]] + (1 if m[2] else 0) if m else None


g, fremd = defaultdict(lambda: defaultdict(list)), []
z = list(csv.reader(open(sys.argv[1], encoding="utf-8")))
for r in z[2:]:
    if r[2] != "String" or "_et_" not in r[0]:
        continue
    n = midi(r[5])
    if n is None:
        fremd.append(r[0])
        continue
    g[(r[1], r[4])][n].append(float(r[6]))
print("# BO2 an 32 Mikrofonen: Schallleistung der TU-Datenbank (S311)\n\nNicht lesbare Tonnamen:", fremd or "keine",
      "\n\n| Instrument | Staerke | Tasten | Zahl | Spanne | groesster (zwischen) | mittlerer | je Oktave | BO2 a | haelt |\n|" + "---|" * 10)
k = {}
for name in sorted({a for a, _ in g}, key=lambda a: ([i for i, s in enumerate(STREICHER) if a.startswith(s)], a)):
    for s in ("pp", "ff"):
        l = {n: float(np.median(v)) for n, v in sorted(g[(name, s)].items())}
        t = list(l)
        d = [(abs(l[a] - l[b]), a, b) for i, a in enumerate(t) for b in t[i + 1:] if b - a <= 4]
        sp, gr, mi = max(l.values()) - min(l.values()), max(d), float(np.median([e[0] for e in d]))
        w = SCHWELLE["bass" if name.startswith("Double") else s]
        k[(name, s)] = l
        print(f"| {name} | {s} | {t[0]}–{t[-1]} | {len(t)} | {sp:.1f} | {gr[0]:.1f} ({gr[1]}/{gr[2]}) | {mi:.1f} | "
              f"{np.polyfit(np.array(t) / 12, list(l.values()), 1)[0]:+.1f} | {w[0]} / {w[1]} / {w[2]} | {'ja' if sp <= w[0] and gr[0] <= w[1] and mi <= w[2] else 'nein'} |")
print("\n## Dynamik pp nach ff je Taste (dB)\n\n| Instrument | Median | 10. Perzentil | 90. Perzentil | Tasten |\n|---|---|---|---|---|")
for name in dict.fromkeys(a for a, _ in k):
    d = [k[(name, "ff")][n] - v for n, v in k[(name, "pp")].items() if n in k[(name, "ff")]]
    print(f"| {name} | {np.median(d):.1f} | {np.percentile(d, 10):.1f} | {np.percentile(d, 90):.1f} | {len(d)} |")
