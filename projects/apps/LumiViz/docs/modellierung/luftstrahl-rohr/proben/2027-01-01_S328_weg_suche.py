"""38-4 (S328): the path of strength of flute and alto flute, searched on the table of `2027-01-01_S328_weg_der_staerke.cpp`.

    python 2027-01-01_S328_weg_suche.py search <ziele_toene.tsv> <table.txt> <a|b|c> <out list>     five strengths per key, as a list for `tune`
    python 2027-01-01_S328_weg_suche.py goals  <ziele_toene.tsv>                                    the targets for `polish`
    python 2027-01-01_S328_weg_suche.py check  <ziele_toene.tsv> <tones.txt> ...                    against FL10 a to FL13 a

Paths: a = pressure and lip opening, b = lip opening alone (one pressure per key), c = pressure alone (one opening per key).
Length and aim of the jet are one value per key (Fletcher 1975: the players hardly change the length with the strength).
Targets: mean of the medians of the collections without vibrato (38-1). Between the grid: straight in log pressure and log width.
"""
import itertools
import math
import sys

import numpy as np

NAMES = ["pp", "p", "mf", "f", "ff"]
SPLIT = {"flute": (74, 86), "alto": (69, 81)}
TOLERANCE = {"flute": (3, 5, 1.22), "alto": (6, 10, 1.5)}
SLOPE, DYNAMIC, MF_SHARE = 6.5, 12.0, 0.65  # LU per octave, LU pp to ff, share reached at mf
NOTE = "C C♯ D D♯ E F F♯ G G♯ A A♯ B".split()


def note(k):
    return f"{NOTE[int(k) % 12]}{int(k) // 12 - 1}"


def register(name, key):
    return 1 + (key >= SPLIT[name][0]) + (key >= SPLIT[name][1])


def targets(path):
    """{(instrument, register, pp|mf|ff): h1..h8 and the centroid}"""
    rows = [line.rstrip("\n").split("\t") for line in open(path, encoding="utf-8")]
    head, groups = rows[0], {}
    for c in rows[1:]:
        z = dict(zip(head, c))
        name = {"flute": "flute", "alto_flute": "alto", "altoflute": "alto", "alto": "alto"}.get(z["instrument"].lower())
        if name is None or z["staerke"] not in ("pp", "mf", "ff"):
            continue
        if name == "flute" and float(z["vib_cent"] or 0) > 5:
            continue
        h = np.array([float(z[f"h{n}"]) if z[f"h{n}"] not in ("", "nan") else -120.0 for n in range(1, 31)])
        e = 10 ** (h / 10)
        groups.setdefault((name, register(name, int(z["midi"])), z["staerke"]), {}).setdefault(z["quelle"], []).append(list(h[:8]) + [(e * np.arange(1, 31)).sum() / e.sum()])
    return {k: np.mean([np.median(np.array(v), axis=0) for v in g.values()], axis=0) for k, g in groups.items()}


def read(path):
    lines = open(path).read().split("\n")
    i = next(n for n, x in enumerate(lines) if x.startswith("inst "))
    head = lines[i].split()
    return [dict(zip(head, [x.split()[0]] + [float(v) for v in x.split()[1:]])) for x in lines[i + 1:] if x.strip()]


HK = [f"h{n}" for n in range(1, 9)]


def search(goal, rows, way, out):
    name = rows[0]["inst"]
    keys = sorted({int(r["key"]) for r in rows})
    widths = sorted({r["width"] for r in rows})
    lengths = sorted({r["length"] for r in rows})
    aims = sorted({r["aim"] for r in rows})
    shares = np.linspace(0, 1, 5)
    lips = {int(r["key"]): r["lip"] for r in rows}
    per_key = {}
    for key in keys:
        sub = [r for r in rows if int(r["key"]) == key]
        press = sorted({r["P"] for r in sub})
        nP, nW = len(press), len(widths)
        data = np.full((nP, nW, len(lengths), len(aims), 12), np.nan)
        for r in sub:
            data[press.index(r["P"]), widths.index(r["width"]), lengths.index(r["length"]), aims.index(r["aim"])] = \
                [r["right"] * (r["h1"] > -14 or key < SPLIT[name][0]), r["loud"], r["attack"]] + [max(r[h], -60) for h in HK] + [math.log(r["centroid"] or 1)]
        ends = []
        for p0, p1, w0, w1 in itertools.product(range(nP), range(nP), range(nW), range(nW)):
            if p1 < p0 or w1 < w0 or (way == "b" and p0 != p1) or (way == "c" and w0 != w1):
                continue
            ends.append((p0, p1, w0, w1))
        lw = np.log(widths)
        found = []
        for (il, ia) in itertools.product(range(len(lengths)), range(len(aims))):
            d = data[:, :, il, ia]
            for p0, p1, w0, w1 in ends:
                points, ok = [], True
                for s in shares:
                    p = p0 + s * (p1 - p0)
                    x = lw[w0] + s * (lw[w1] - lw[w0])
                    j = min(nW - 2, max(0, int(np.searchsorted(lw, x + 1e-9)) - 1))
                    u = (x - lw[j]) / (lw[j + 1] - lw[j])
                    i = min(nP - 2, int(p + 1e-9))
                    t = p - i
                    v = 0
                    for a, b, g in ((i, j, (1 - t) * (1 - u)), (i + 1, j, t * (1 - u)), (i, j + 1, (1 - t) * u), (i + 1, j + 1, t * u)):
                        if g > 1e-6:
                            if d[a, b, 0] != 1:
                                ok = False
                                break
                            v = v + g * d[a, b, 1:]
                    if not ok:
                        break
                    points.append(v)
                if not ok:
                    continue
                v = np.array(points)
                cost = 0.0
                h4, h8, c = TOLERANCE[name]
                for s, k in ((0, "pp"), (2, "mf"), (4, "ff")):
                    g = goal.get((name, register(name, key), k))
                    if g is None:
                        continue
                    e = np.abs(v[s, 2:10] - np.maximum(g[:8], -60)) / np.array([h4] * 4 + [h8] * 4)
                    cost += np.sum(np.minimum(e, 4) ** 2 * np.array([1, 1, 1, .7, .5, .3, .2, .2])) * 0.25
                    cost += min(abs(v[s, 10] - math.log(g[8])) / math.log(c), 4) ** 2
                    if s >= 2:
                        cost += 4 * max(0, v[s, 1] - 110) / 40
                x0, x1 = math.log(press[0]), math.log(press[-1])
                lp0, lp1 = math.log(press[p0]), math.log(press[p1])
                found.append((cost, v[0, 0], v[2, 0], v[4, 0], (lp0 - x0) / (x1 - x0), (lp1 - x0) / (x1 - x0), lw[w0], lw[w1], lengths[il], aims[ia], lp0, lp1))
        per_key[key] = np.array(found)
    missing = [note(k) for k in keys if len(per_key[k]) == 0]
    if missing:
        print("no path:", ", ".join(missing))
    use = [k for k in keys if len(per_key[k])]
    best = None
    for base in np.arange(-36, -8, 1.5):  # loudness at ff of C5 (S329: up to -8, the jet of FL21 is louder)
        total, back, kept = None, [], []
        for k in use:
            f = per_key[k]
            g = base + SLOPE * (k - 72) / 12
            c = f[:, 0] + ((f[:, 3] - g) / 2.5) ** 2 + ((f[:, 1] - g + DYNAMIC) / 2.5) ** 2 + 0.5 * ((f[:, 2] - g + DYNAMIC * (1 - MF_SHARE)) / 2.5) ** 2
            sel = np.argsort(c)[:400]
            f, c = f[sel], c[sel]
            if total is None:
                total = c
            else:
                e = kept[-1]
                step = 0
                for col, scale in ((4, .3), (5, .3), (6, .35), (7, .35), (8, .2), (9, .5), (1, 3.), (3, 3.)):
                    step = step + ((f[:, None, col] - e[None, :, col]) / scale) ** 2
                m = total[None, :] + step
                back.append(np.argmin(m, axis=1))
                total = c + np.min(m, axis=1)
            kept.append(f)
        if best is None or total.min() < best[0]:
            i = int(np.argmin(total))
            path = [i]
            for b in reversed(back):
                i = int(b[i])
                path.append(i)
            best = (total.min(), base, [kept[n][j] for n, j in enumerate(reversed(path))])
    print(f"{name} way {way}: cost {best[0]:.0f}, loudness at ff of C5 {best[1]:.1f}")
    with open(out, "w") as o:
        for k, f in zip(use, best[2]):
            for s in shares:
                print(name, k, f"{math.exp(f[10] + s * (f[11] - f[10])):.2f} {math.exp(f[6] + s * (f[7] - f[6])):.3f} {f[8]} {f[9]} {lips[k]} {rows[0]['ratio']}", file=o)


def spread(keys, loud):
    k, v = np.array(keys, float), np.array(loud)
    a, b = np.polyfit(k / 12, v, 1)
    e = v - (a * k / 12 + b)
    pairs = [(abs(e[j] - e[i]), k[i], k[j]) for i in range(len(k)) for j in range(i + 1, len(k)) if k[j] - k[i] <= 4]
    return a, np.ptp(e), max(pairs), float(np.mean(np.abs(np.diff(e))))


def check(goal, path):
    d = read(path)
    name = d[0]["inst"]
    for i, z in enumerate(d):
        z["s"] = i % 5
    print(f"\n### {path.replace(chr(92), '/').split('/')[-1]}\n")
    bad = [f"{note(z['key'])} {NAMES[z['s']]}" for z in d if not z["right"]]
    print(f"In ihrem Register {len(d) - len(bad)} von {len(d)}" + (f"; nicht: {', '.join(bad)}" if bad else "") + "\n")
    print("| Stärke | Druck Pa | Öffnung mm | Neigung | Spanne | größter Sprung | mittlerer | in 150 ms | Ansatz Median / größter ms | Cent | hält |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for s in range(5):
        q = [z for z in d if z["right"] and z["s"] == s]
        a, p, m, j = spread([z["key"] for z in q], [z["loud"] for z in q])
        lim = (18, 14, 3) if s == 0 else (15, 12, 3)
        on = [z["attack"] for z in q]
        quick = np.mean([x <= 150 for x in on])
        ok = p <= lim[0] and m[0] <= lim[1] and j <= lim[2] and (s < 2 or (5 <= a <= 8 and quick >= 0.85))
        c = [z["cent"] for z in q]
        print(f"| {NAMES[s]} | {min(z['P'] for z in q):.0f}–{max(z['P'] for z in q):.0f} | {min(z['width'] for z in q):.1f}–{max(z['width'] for z in q):.1f} | {a:.1f} | {p:.1f} | {m[0]:.1f} ({note(m[1])}/{note(m[2])}) | {j:.1f} "
              f"| {100 * quick:.0f} % | {np.median(on):.0f} / {max(on):.0f} | {min(c):+.0f} … {max(c):+.0f} | {'ja' if ok else 'nein'} |")
    by = {}
    for z in d:
        if z["right"]:
            by.setdefault(z["key"], {})[z["s"]] = z
    dyn = [v[4]["loud"] - v[0]["loud"] for v in by.values() if 0 in v and 4 in v]
    print(f"\nDynamik pp nach ff: Median {np.median(dyn):.1f} LU ({np.percentile(dyn, 10):.1f} bis {np.percentile(dyn, 90):.1f}), Schwelle 10 bis 16: {'hält' if 10 <= np.median(dyn) <= 16 else 'hält nicht'}\n")
    print("| Register | Stärke | " + " | ".join(f"H{n}" for n in range(1, 9)) + " | Schwerpunkt (Ziel) | daneben |\n|" + "---|" * 12)
    h4, h8, c0 = TOLERANCE[name]
    held = groups = 0
    for r in (1, 2, 3):
        for s, k in ((0, "pp"), (2, "mf"), (4, "ff")):
            q = [z for z in d if z["right"] and z["s"] == s and register(name, z["key"]) == r]
            g = goal.get((name, r, k))
            if not q or g is None:
                continue
            m = [np.median([z[h] for z in q]) for h in HK]
            c = np.median([z["centroid"] for z in q])
            wrong = sum(abs(m[n] - g[n]) > (h4 if n < 4 else h8) for n in range(8)) + (abs(math.log(c / g[8])) > math.log(c0))
            held += wrong <= 1
            groups += 1
            print(f"| {r} | {k} | " + " | ".join(f"{m[n]:.0f} ({m[n] - g[n]:+.0f})" for n in range(8)) + f" | {c:.2f} ({g[8]:.2f}) | {wrong} |")
    print(f"\nFL12: {held} von {groups} Gruppen halten")


if __name__ == "__main__":
    goal = targets(sys.argv[2])
    if sys.argv[1] == "goals":  # for `polish`
        for (i, r, s), g in goal.items():
            print(i, r, {"pp": 0, "mf": 2, "ff": 4}[s], *[f"{x:.3f}" for x in g])
    elif sys.argv[1] == "search":
        search(goal, read(sys.argv[3]), sys.argv[4], sys.argv[5])
    else:
        for f in sys.argv[3:]:
            check(goal, f)
