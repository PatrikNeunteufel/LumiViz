"""S319 (36-7): Abstrahlung je Band aus den Aufnahmen, mit der gerechneten Stegkraft statt „Saegezahn mit geschaetzter runder Ecke“.

Pegel der Aufnahme (Ton, Teilton) - Stegkraft des Kerns (derselbe Ton, dieselbe Staerke) = Zahl je Ton + Wert je Band.
Die Stegkraft ist der Pegel des Kerns minus die Uebertragung des gebauten Koerpers am Teilton. Der Koerper selbst wird an denselben Teiltoenen
mit derselben Anpassung beschrieben; der Unterschied ist das, was ihm fehlt.
Gegenprobe: ist es Abstrahlung, muss je Staerke, je Saite und fuer tiefe wie hohe Teiltoene dieselbe Kurve herauskommen.

    python 2026-12-28_S319_abstrahlung_aus_stegkraft.py <kern_arco.tsv> <double_bass.lvinstbody> [<kurven.json> [<staerken, Vorgabe ff>]]
"""
import importlib.util
import json
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.stdout, out = open(__import__("os").devnull, "w"), sys.stdout      # the probe prints its own tables when loaded
spec = importlib.util.spec_from_file_location("z", HERE / "2026-12-28_S319_abstrahlung_zerlegt.py")
z = importlib.util.module_from_spec(spec)
spec.loader.exec_module(z)
sys.stdout = out
EDGES, REF, SETS, text = z.EDGES, z.REF, z.SETS, z.text
NB = len(EDGES) - 1


def fit(rows, ref):
    """rows: (note, f, value); one number per note plus one per band, Huber 6 dB; mean of the reference bands = 0"""
    if len(rows) < 30:
        return np.full(NB, np.nan)
    f, v = np.array([r[1] for r in rows]), np.array([r[2] for r in rows])
    b = np.digitize(f, EDGES) - 1
    ids, t = np.unique([r[0] for r in rows], return_inverse=True)
    count = np.bincount(b, minlength=NB)
    A = np.zeros((len(v) + 1, len(ids) + NB))
    A[np.arange(len(v)), t] = 1
    A[np.arange(len(v)), len(ids) + b] = 1
    A[-1, len(ids) + np.arange(NB)[ref]] = 1
    y, w = np.append(v, 0.0), np.ones(len(v) + 1)
    for _ in range(12):
        x = np.linalg.lstsq(A * w[:, None], y * w, rcond=None)[0]
        w = np.sqrt(np.minimum(1, 6 / np.maximum(np.abs(y - A @ x), 1e-9)))
        w[-1] = 1
    band = np.where(count >= 4, x[len(ids):], np.nan)
    return band - np.nanmean(band[ref])


STRENGTHS = sys.argv[4].split(",") if len(sys.argv) > 4 else ["ff"]      # BO14 a: the ff carries
OPEN = dict(violin="GDAE", viola="CGDA", cello="CGDA", bass="EADG")
result = {}
for inst in OPEN:
    body, ref = z.Body(z.FILES[inst]), REF[inst]
    force, transfer = {}, {}
    for c in z.core:
        if c["instrument"] != inst or c["staerke"] == "soft":
            continue
        t = body.level(c["f0"] * np.arange(1, 31))
        ch = int(np.argmax(np.nansum(10 ** (t / 10) / np.arange(1, 31)[:, None] ** 2, axis=0)))
        key = c["saite"], c["midi"], c["staerke"]
        force[key], transfer[key] = c["h"] - t[:, ch], 10 * np.log10(np.mean(10 ** (t / 10), axis=1))

    def rows(q, st=None, string=None, parity=None, low=None, what="rec"):
        r = []
        for i, n in enumerate(z.rec):
            key = n["saite"], n["midi"], n["staerke"]
            if n["instrument"] != inst or n["quelle"] not in q or (st and n["staerke"] != st) or (string and n["saite"] != string) or key not in force:
                continue
            if parity is not None and n["midi"] % 2 != parity:
                continue
            for k in range(1, 31):
                f, a = k * n["f0"], force[key][k - 1]
                v = n["h"][k - 1] - a if what == "rec" else transfer[key][k - 1]
                if low is not None and (k <= 6) != low:
                    continue
                if math.isfinite(v) and math.isfinite(n["h"][k - 1]) and math.isfinite(a) and EDGES[0] <= f < EDGES[-1]:
                    r.append((i, f, v))
        return r

    have = [q for q in SETS if any(n["instrument"] == inst and n["quelle"] == q for n in z.rec)]
    print(f"\n## {inst}\n{'Band ab Hz':30s}" + "".join(f"{x:6d}" for x in EDGES[:-1]))
    curve = {q: np.nanmean([fit(rows([q], st), ref) for st in STRENGTHS], axis=0) for q in have}
    for q in have:
        for st in ("ff", "mf", "pp"):
            print(f"{q + ' ' + st:30s}" + text(fit(rows([q], st), ref)))
    built = fit(rows(have, what="body"), ref)
    mean = np.nanmean(list(curve.values()), axis=0)
    print(f"{'Koerper, dieselben Teiltoene':30s}" + text(built))
    for q in have:
        print(f"{'fehlt gegen ' + q:30s}" + text(curve[q] - built))
    print(f"{'fehlt gegen die Mitte':30s}" + text(mean - built))
    print("Gegenprobe: fehlt gegen die Mitte (mf und ff), nur ein Teil der Daten")
    for name, kw in [*((f"Saite {s}", dict(string=s)) for s in OPEN[inst]), ("Teiltoene 1-6", dict(low=True)), ("Teiltoene 7-30", dict(low=False)),
                     *((st, dict(st=st)) for st in ("pp", "mf", "ff"))]:
        parts = [fit(rows([q], **{"st": None, **kw}), ref) for q in have]
        print(f"  {name:28s}" + text(np.nanmean(parts, axis=0) - built))
    result[inst] = {"edges": EDGES.tolist(), "built": built.tolist(), "mean": mean.tolist(), **{q: c.tolist() for q, c in curve.items()}}
if len(sys.argv) > 3:
    json.dump(result, open(sys.argv[3], "w"), indent=1)
