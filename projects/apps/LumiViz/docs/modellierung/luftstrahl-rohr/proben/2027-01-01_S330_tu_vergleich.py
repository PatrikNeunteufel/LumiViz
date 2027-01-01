"""S330 (38-4, FL22 a): the flute of TU Berlin (mean over 32 microphones) against Iowa, TinySOL and a path of the model.

    python 2027-01-01_S330_tu_vergleich.py <tu_flute.tsv> <tones.txt> [<tones.txt> ...]       (tones.txt: output of `tune`)
    python 2027-01-01_S330_tu_vergleich.py <tu_flute.tsv> goals <folder>               (targets for `polish`, outside the repo)

Needs 2027-01-01_S328_weg_suche.py and 2027-01-01_S327_ziele_toene.tsv beside it. All values: median over the keys of the register, dB against the
sum of the partials. The TU values come from recordings under CC BY-NC-SA: the output stays local, reports give differences.
"""
import importlib.util
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("w", HERE + "/2027-01-01_S328_weg_suche.py")
w = importlib.util.module_from_spec(spec)
spec.loader.exec_module(w)
H4, H8, C0 = w.TOLERANCE["flute"]
STEP = {"pp": 0, "mf": 2, "ff": 4}


def table(path):
    rows = [line.rstrip("\n").split("\t") for line in open(path, encoding="utf-8")]
    return [dict(zip(rows[0], c)) for c in rows[1:]]


def weight(hz):
    """K weighting of BS.1770 as a power factor (the two filters at 48 kHz), as in the probe of the path."""
    z = np.exp(-2j * np.pi * np.asarray(hz) / 48000)
    a = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
    b = (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)
    return np.abs(a * b) ** 2


def text(v, sign=False):
    return " ".join(f"{x:{'+' if sign else ''}6.1f}" for x in v[:8]) + f" | c {v[8]:.2f}"


def wrong(v, g):
    return sum(abs(max(v[n], -60) - max(g[n], -60)) > (H4 if n < 4 else H8) for n in range(8)) + (abs(math.log(v[8] / g[8])) > math.log(C0))


rec = {}  # (collection, strength) -> key -> h1..h8, centroid
for z in table(HERE + "/2027-01-01_S327_ziele_toene.tsv"):
    if z["instrument"] == "flute" and z["staerke"] in STEP and float(z["vib_cent"] or 0) <= 5:
        h = np.array([float(z[f"h{n}"]) if z[f"h{n}"] not in ("", "nan") else -120.0 for n in range(1, 31)])
        e = 10 ** (h / 10)
        rec.setdefault((z["quelle"], z["staerke"]), {}).setdefault(int(z["midi"]), []).append(np.append(h[:8], (e * np.arange(1, 31)).sum() / e.sum()))
rec = {k: {m: np.median(v, axis=0) for m, v in d.items()} for k, d in rec.items()}
level, mics, floor = {}, {}, {}
for z in table(sys.argv[1]):
    k = ("TU steady" if z["window"] == "steady" else "TU", z["strength"])
    rec.setdefault(k, {})[int(z["key"])] = np.array([float(z[f"h{n}"]) for n in range(1, 9)] + [float(z["centroid"])])
    if k[0] == "TU":
        level[int(z["key"]), z["strength"]] = float(z["spl_db"]) + 20 * math.log10(2.06) - 0.691 + 10 * math.log10(sum(
            10 ** (float(z[f"h{n}"]) / 10) * weight(n * float(z["hz"])) for n in range(1, 31) if n * float(z["hz"]) < 21000))  # at 1 m, K weighted like the model
        mics[int(z["key"]), z["strength"]] = np.array([[float(z[f"mic{p}_h{n}"]) for n in range(1, 9)] for p in (10, 50, 90)])
        floor[int(z["key"]), z["strength"]] = np.array([float(z[f"h{n}"]) - max(float(z[f"floor_{max(n - 1, 1)}"]), float(z[f"floor_{n}"])) for n in range(1, 9)])


def mid(d, reg):
    v = [x for k, x in d.items() if w.register("flute", k) == reg]
    return (np.median(v, axis=0), len(v)) if len(v) >= 4 else (None, len(v))


print("## Collections, register and strength: H1..H8, centroid\n")
goal_old, goal_tu, goal_all = {}, {}, {}
for reg in (1, 2, 3):
    for s in ("pp", "mf", "ff"):
        got = {}
        for c in ("iowa", "tinysol", "TU", "TU steady"):
            if (c, s) in rec:
                v, n = mid(rec[c, s], reg)
                if v is not None:
                    got[c] = v
                    print(f"{reg} {s} {c:10} {text(v)}  n{n}")
        goal_old[reg, s] = np.mean([got[c] for c in ("iowa", "tinysol") if c in got], axis=0)
        if "TU" in got:
            goal_tu[reg, s] = got["TU"]
            goal_all[reg, s] = np.mean([got[c] for c in ("iowa", "tinysol", "TU") if c in got], axis=0)
            print(f"{reg} {s} TU - old goal {text(got['TU'] - goal_old[reg, s], True)}   beside {wrong(got['TU'], goal_old[reg, s])}")
            m = [v for (k, t), v in mics.items() if t == s and w.register("flute", k) == reg]
            m = np.median(m, axis=0)
            print(f"{reg} {s} TU mics 10 % {text(np.append(m[0], 0))[:55]}\n{reg} {s} TU mics 90 % {text(np.append(m[2], 0))[:55]}")
            f = np.median([v for (k, t), v in floor.items() if t == s and w.register("flute", k) == reg], axis=0)
            print(f"{reg} {s} TU above the floor {' '.join(f'{x:5.0f}' for x in f)}")
        print()

# the TU values at the level the model has to have: ff = TU ff, mf 4.2 LU below it = between TU pp and TU ff, pp 12 LU below = quieter than TU pp, old goal
goal_level = {}
for reg in (1, 2, 3):
    gap = np.median([level[k, "ff"] - level[k, "pp"] for (k, s) in level if s == "pp" and (k, "ff") in level and w.register("flute", k) == reg])
    share = 1 - w.DYNAMIC * (1 - w.MF_SHARE) / gap
    goal_level[reg, "pp"], goal_level[reg, "ff"] = goal_old[reg, "pp"], goal_tu[reg, "ff"]
    goal_level[reg, "mf"] = goal_tu[reg, "pp"] + share * (goal_tu[reg, "ff"] - goal_tu[reg, "pp"])
    print(f"register {reg}: TU pp to ff {gap:.1f} LU, mf of the model at share {share:.2f} of the way; TU at mf minus old goal {text(goal_level[reg, 'mf'] - goal_old[reg, 'mf'], True)}")
    goal_all[reg, "mf"] = goal_old[reg, "mf"]
c5 = np.polyfit([(k - 72) / 12 for (k, s) in level if s == "ff"], [v - 94 for (k, s), v in level.items() if s == "ff"], 1)
print(f"TU ff: {c5[0]:.1f} LU per octave, {c5[1]:.1f} dB re 1 Pa at C5 (line)\n")
if sys.argv[2] == "goals":  # for `polish`; stays local
    for name, goal in (("level", goal_level), ("mean", goal_all)):
        with open(f"{sys.argv[3]}/goals_{name}.txt", "w") as o:
            for (reg, s), g in goal.items():
                print("flute", reg, {"pp": 0, "mf": 2, "ff": 4}[s], *[f"{x:.3f}" for x in g], file=o)
    sys.exit()

for path in sys.argv[2:]:
    d = w.read(path)
    print(f"## {os.path.basename(path)}\n")
    model = {}
    for i, z in enumerate(d):
        if z["right"]:
            model[int(z["key"]), i % 5] = (np.array([z[f"h{n}"] for n in range(1, 9)] + [z["centroid"]]), z["loud"] + 94)
    for name, goal in (("old goals (Iowa, TinySOL)", goal_old), ("mean of the three", goal_all), ("TU at its level", goal_level)):
        held = total = 0
        print(f"model minus {name}")
        for (reg, s), g in sorted(goal.items(), key=lambda x: (x[0][0], STEP[x[0][1]])):
            v, n = mid({k: x[0] for (k, t), x in model.items() if t == STEP[s]}, reg)
            b = wrong(v, g)
            held += b <= 1
            total += b
            print(f"  {reg} {s} {text(v - g, True)}  beside {b}")
        print(f"  groups held {held} of {len(goal)}, values beside {total}\n")
    # the same level instead of the same name: per key the model strength next to the level of the TU tone
    print("model minus TU at the same level (per key, model interpolated over its five strengths; only where the level is in its range)")
    for reg in (1, 2, 3):
        for s in ("pp", "ff"):
            out, lack = [], []
            for (k, t), lv in level.items():
                if t != s or w.register("flute", k) != reg:
                    continue
                q = [model[k, i] for i in range(5) if (k, i) in model]
                if len(q) < 2:
                    continue
                lo = np.array([x[1] for x in q])
                lack.append(lv - lo.max())
                if lo.min() - 1 <= lv <= lo.max() + 1:
                    o = np.argsort(lo)
                    out.append(np.array([np.interp(lv, lo[o], np.array([x[0][j] for x in q])[o]) for j in range(9)]) - rec["TU", s][k])
            print(f"  {reg} {s} " + (text(np.median(out, axis=0), True) if out else "-") + f"  n{len(out)}; TU level above the loudest model tone {np.median(lack):+.1f} dB")
    for s in ("pp", "ff"):
        gap = [[model[k, STEP[s]][1] - v for (k, t), v in level.items() if t == s and w.register("flute", k) == reg and (k, STEP[s]) in model] for reg in (1, 2, 3)]
        print(f"loudness of the model minus TU, {s}, register 1 / 2 / 3: " + " / ".join(f"{np.median(v):+.1f}" for v in gap))
    print()
