"""37-5 (S325): targets of the single reeds for the search of the lip, and the check of a path against the thresholds of 37-1.

    python 2026-12-30_S325_ansatz_ziele.py targets <ziele_toene.tsv> > targets.tsv
    python 2026-12-30_S325_ansatz_ziele.py check <targets.tsv> <instrument>=<table.tsv> ...     tables of `lippentafel.exe lips`

Targets: per register and strength the mean of the collections' medians (without vibrato). The tenor has two layers without a
name (VCSL); they stand for mf and ff. The check needs a held tone of one listening point (mean at 1 m).
"""
import math
import sys

import numpy as np

SPLIT = {"clarinet": 69, "soprano": 72, "alto": 65, "tenor": 60, "oboe": 75, "bassoon": 54}
TOP = {"clarinet": 85, "soprano": 200, "alto": 200, "tenor": 200, "oboe": 85, "bassoon": 66}
TILT = {"clarinet": 3.75, "soprano": 1.0, "alto": 1.0, "tenor": 1.0, "oboe": 1.0, "bassoon": 1.0}
DYNAMIC = {"clarinet": 27.0, "soprano": 14.0, "alto": 14.0, "tenor": 14.0, "oboe": 14.0, "bassoon": 14.0}
RANGE = {"clarinet": (22, 30), "soprano": (12, 18), "alto": (12, 18), "tenor": (12, 18), "oboe": (12, 18), "bassoon": (12, 18)}
TILTS = {"clarinet": (3, 4.5), "soprano": (-1, 3), "alto": (-1, 3), "tenor": (-1, 3), "oboe": (-1, 3), "bassoon": (-1, 3)}
TIGHT = {"clarinet": 1.0, "soprano": 2.0, "alto": 1.0, "tenor": 2.0, "oboe": 1.0, "bassoon": 1.0}
STRENGTH = {"pp": 0, "mf": 1, "ff": 2, "vl2": 1, "vl3": 2}
NAMES = ["pp", "p", "mf", "f", "ff"]
NOTE = "C C♯ D D♯ E F F♯ G G♯ A A♯ B".split()


def note(k):
    return f"{NOTE[int(k) % 12]}{int(k) // 12 - 1}"


def targets(path):
    head, rows = None, []
    for line in open(path, encoding="utf-8"):
        c = line.rstrip("\n").split("\t")
        if head is None:
            head = c
        else:
            rows.append(dict(zip(head, c)))
    for i in SPLIT:
        print(i, 0, 0, TILT[i], DYNAMIC[i], TIGHT[i])
        for r in (1, 2):
            for s in range(3):
                groups = {}
                for z in rows:
                    k = int(z["midi"])
                    if z["instrument"] != i or STRENGTH.get(z["staerke"]) != s or k >= TOP[i] or (k < SPLIT[i]) != (r == 1):
                        continue
                    if float(z["vib_cent"] or 0) > 5:
                        continue
                    h = np.array([float(z[f"h{n}"]) if z[f"h{n}"] not in ("", "nan") else -120.0 for n in range(1, 31)])
                    e = 10 ** (h / 10)
                    groups.setdefault(z["quelle"], []).append(list(h[:10]) + [float((e * np.arange(1, 31)).sum() / e.sum())])
                if not groups:
                    print(i, r, s, *[999] * 11)
                    continue
                m = np.mean([np.median(np.array(v), axis=0) for v in groups.values()], axis=0)
                print(i, r, s, *[f"{x:.2f}" for x in m])


def spread(keys, loud):
    k, v = np.array(keys, float), np.array(loud)
    a, b = np.polyfit(k / 12, v, 1)
    e = v - (a * k / 12 + b)
    pairs = [(abs(e[j] - e[i]), k[i], k[j]) for i in range(len(k)) for j in range(i + 1, len(k)) if k[j] - k[i] <= 4]
    return a, np.ptp(e), max(pairs), float(np.mean(np.abs(np.diff(e))))


def check(targetFile, files):
    t = {}
    for line in open(targetFile, encoding="utf-8"):
        c = line.split()
        t[c[0], int(c[1]), int(c[2])] = [float(x) for x in c[3:]]
    for f in files:
        name, path = f.split("=", 1)
        head, d = None, []
        for line in open(path):
            c = line.split()
            if head is None:
                head = c
            else:
                d.append(dict(zip(head, (float(x) if x != "-" else math.nan for x in c))))
        for z in d:
            z["cent"] = 1200 * math.log2(max(z["hz"], 1) / (440 * 2 ** ((z["key"] - 69) / 12)))
            z["ok"] = abs(z["cent"]) < 150 and z["per"] > 0.97
        print(f"\n### {name}\n")
        bad = [f"{note(z['key'])} {NAMES[int(z['lip'])]}" for z in d if not z["ok"]]
        print(f"In ihrem Register {sum(z['ok'] for z in d)} von {len(d)} Tönen" + (f"; nicht: {', '.join(bad)}" if bad else "") + "\n")
        print("| Stärke | Druck kPa | Neigung LU/Okt | Spanne | größter Sprung | mittlerer | in 120 ms | Einschwingen Median ms | hält |")
        print("|---|---|---|---|---|---|---|---|---|")
        for s in range(5):
            q = [z for z in d if z["ok"] and z["lip"] == s]
            a, p, m, j = spread([z["key"] for z in q], [z["loud"] for z in q])
            lim = (18, 14, 3) if s == 0 else (15, 12, 3)
            on = [z["onset"] for z in q]
            quick = np.mean([0 <= x <= 120 for x in on])
            holds = p <= lim[0] and m[0] <= lim[1] and j <= lim[2]
            if s >= 2:
                holds = holds and TILTS[name][0] <= a <= TILTS[name][1] and quick >= 0.85
            pr = [z["P"] / 1000 for z in q]
            print(f"| {NAMES[s]} | {min(pr):.1f}–{max(pr):.1f} | {a:.1f} | {p:.1f} | {m[0]:.1f} ({note(m[1])}/{note(m[2])}) | {j:.1f} | {100 * quick:.0f} % | {np.median(on):.0f} | {'ja' if holds else 'nein'} |")
        by = {}
        for z in d:
            if z["ok"]:
                by.setdefault(z["key"], {})[int(z["lip"])] = z
        dyn = [v[4]["loud"] - v[0]["loud"] for v in by.values() if 0 in v and 4 in v]
        lo, hi = RANGE[name]
        print(f"\nDynamik pp nach ff: Median {np.median(dyn):.1f} LU ({np.percentile(dyn, 10):.1f} bis {np.percentile(dyn, 90):.1f}), Schwelle {lo} bis {hi}: {'hält' if lo <= np.median(dyn) <= hi else 'hält nicht'}")
        cent = [z["cent"] for z in d if z["ok"]]
        move = [max(x["cent"] for x in v.values()) - min(x["cent"] for x in v.values()) for v in by.values()]
        print(f"Tonhöhe: Median {np.median(cent):+.0f} Cent (10 bis 90 %: {np.percentile(cent, 10):+.0f} bis {np.percentile(cent, 90):+.0f}); über die Stärke bewegt sie sich im Median um {np.median(move):.0f}, höchstens {max(move):.0f} Cent\n")
        print("| Register | Stärke | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 | H9 | H10 | Schwerpunkt (Ziel) | daneben |")
        print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
        g = TIGHT[name]
        for r in (1, 2):
            for s, k in ((0, 0), (2, 1), (4, 2)):
                q = [z for z in d if z["ok"] and z["lip"] == s and z["reg"] == r]
                goal = t[name, r, k]
                if not q or goal[0] > 900:
                    continue
                m = [np.median([z[f"h{n}"] for z in q]) for n in range(1, 11)]
                c = np.median([z["centroid"] for z in q])
                wrong = sum(abs(m[n] - goal[n]) > (3 if n < 4 else 5) * g for n in range(10)) + (abs(math.log(c / goal[10])) > math.log(1.22 if g == 1 else 1.5))
                cells = " | ".join(f"{m[n]:.0f} ({m[n] - goal[n]:+.0f})" for n in range(10))
                print(f"| {r} | {NAMES[s]} | {cells} | {c:.2f} ({goal[10]:.2f}) | {wrong} |")


if sys.argv[1] == "targets":
    targets(sys.argv[2])
else:
    check(sys.argv[2], sys.argv[3:])
