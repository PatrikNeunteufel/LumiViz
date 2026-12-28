"""S319 (36-7): woher kommt der Versatz je Band am Kern? Kern und Aufnahmen mit einem Verfahren zerlegt.

Teil 1  Pegel + 20 lg n = Zahl je Ton + Wert je Band + runde Ecke(n) (2026-12-28_S317_cello_abstrahlung_ecke.py; damit haben Viola, Cello und
        Kontrabass ihre Abstrahlung bekommen) an Iowa, TinySOL, TU-Note und am Kern, Teiltoene 1 bis 30.
Teil 2  Der gebaute Koerper an den Teiltoenen der Toene herausgerechnet: es bleibt die Stegkraft des Kerns (Saegezahn = 0 dB), je Teilton.
Teil 3  Die Abweichung des Kerns von der Mitte der Sammlungen je Band in drei Teile zerlegt: gebauter Koerper gegen seine Vorgabe,
        Ecke der gerechneten gegen die der gespielten Saite, Iowa gegen die Mitte der Sammlungen.

    python 2026-12-28_S319_abstrahlung_zerlegt.py <kern_arco.tsv> <double_bass.lvinstbody>
"""
import csv
import importlib.util
import json
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[6]
spec = importlib.util.spec_from_file_location("e", HERE / "2026-12-28_S317_cello_abstrahlung_ecke.py")
e = importlib.util.module_from_spec(spec)
spec.loader.exec_module(e)
BODIES = REPO / "asset/loop/instrument_bodies"
FILES = dict(violin=BODIES / "violin_stoppani.lvinstbody", viola=BODIES / "viola.lvinstbody", cello=BODIES / "cello.lvinstbody", bass=pathlib.Path(sys.argv[2]))
EDGES = np.array([60, 90, 125, 180, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000])
REF = dict(violin=slice(5, 9), viola=slice(4, 9), cello=slice(3, 9), bass=slice(3, 9))
SETS = ("iowa", "tinysol", "tunote")


def read(path):
    out = []
    for z in csv.DictReader(open(path, encoding="utf-8"), delimiter="\t"):
        z["f0"], z["midi"] = float(z["f0"]), int(float(z["midi"]))
        z["h"] = np.array([float(z[f"h{k}"]) if z[f"h{k}"] not in ("", "nan") else math.nan for k in range(1, 31)])
        out.append(z)
    return out


class Body:
    """Mean square pressure per force of both listening points, and per point."""

    def __init__(self, path):
        m = json.load(open(path, encoding="utf-8"))["modes"]
        self.f = np.array([x["f"] for x in m])
        self.s = np.array([x["eta"] for x in m]) * np.pi * self.f
        self.phi = np.array([x["bridge"][0] for x in m])
        self.g = np.array([[complex(*r) for r in x["radiation"]] for x in m])

    def level(self, f):
        w = 2 * np.pi * np.atleast_1d(f)[:, None]
        t = 1j * w / ((2 * np.pi * self.f) ** 2 - w ** 2 + 2j * self.s * w) * 1j * w * self.phi
        return 20 * np.log10(np.abs(t @ self.g) + 1e-12)


def rows(notes, minus=None):
    out = []
    for i, z in enumerate(notes):
        for k in range(1, 31):
            f, h = k * z["f0"], z["h"][k - 1]
            if math.isfinite(h) and 60 <= f < 8000:
                out.append((str(i), f, h + 20 * math.log10(k) - (0 if minus is None else minus[i][k - 1]), z["midi"], k))
    return out


def text(v, w=6):
    return "".join(f"{x:{w}.1f}" if math.isfinite(x) else " " * (w - 1) + "–" for x in v)


core, rec = read(sys.argv[1]), read(HERE / "2026-12-26_S311_ziele_arco.tsv")
for inst in ("violin", "viola", "cello", "bass"):
    e.EDGES, e.NB, e.REF = EDGES, len(EDGES) - 1, REF[inst]
    body = Body(FILES[inst])
    print(f"\n## {inst}\n{'Band ab Hz':26s}" + "".join(f"{x:6d}" for x in EDGES[:-1]))
    band, corner = {}, {}
    keys = {(z["saite"], z["midi"]) for z in rec if z["instrument"] == inst}
    for st in ("ff", "mf", "pp"):
        for q in ("kern", *SETS):
            n = [z for z in (core if q == "kern" else rec) if z["instrument"] == inst and z["staerke"] == st and (z["saite"], z["midi"]) in keys and (q == "kern" or z["quelle"] == q)]
            if len(n) < 20:
                continue
            band[q, st], corner[q, st], cut = e.fit(rows(n))
            print(f"{q + ' ' + st:26s}" + text(band[q, st]))
        # the bridge force alone
        n = [z for z in core if z["instrument"] == inst and z["staerke"] == st and (z["saite"], z["midi"]) in keys]
        gone = []
        for z in n:
            t = body.level(z["f0"] * np.arange(1, 31))
            power = np.nansum(10 ** (t / 10) / np.arange(1, 31)[:, None] ** 2, axis=0)
            gone.append(t[:, int(np.argmax(power))])
        r = rows(n, gone)
        level = {}
        for name, _, v, _, k in r:
            level.setdefault(name, {})[k] = v
        low = {name: np.mean([v for k, v in d.items() if k <= 4]) for name, d in level.items()}
        force = np.array([np.median([d[k] - low[name] for name, d in level.items() if k in d] or [math.nan]) for k in range(1, 31)])
        corner["force", st] = force
        b, c, _ = e.fit(r)
        print(f"{'Stegkraft Kern ' + st + ', je Band':26s}" + text(b))
    grid = np.arange(60, 8000, 0.5)
    p = 10 * np.log10(np.mean(10 ** (body.level(grid) / 10), axis=1))
    made = np.array([10 * np.log10(np.mean(10 ** (p[(grid >= a) & (grid < b)] / 10))) for a, b in zip(EDGES[:-1], EDGES[1:])])
    print(f"{'Koerper, Mittel im Band':26s}" + text(made - made[REF[inst]].mean()))
    print("\nEcke, dB ab Teilton      " + "".join(f"{k + 1:7d}" for k in cut[:-1]))
    for key, c in corner.items():
        if key[0] != "force":
            print(f"  {key[0] + ' ' + key[1]:23s}" + text(c[:-1], 7))
    print("Stegkraft des Kerns gegen Saegezahn, Median je Teilton 1-4, 5, 6, 8, 10, 15, 20, 30")
    for st in ("ff", "mf", "pp"):
        c = corner["force", st]
        print(f"  {st:23s}" + text([c[i - 1] for i in (1, 2, 3, 4, 5, 6, 8, 10, 15, 20, 30)], 7))
    refs = [q for q in SETS if (q, "ff") in band]
    mean = np.mean([band[q, "ff"] for q in refs], axis=0)
    print(f"\n{'Kern - Mitte (ff)':26s}" + text(band['kern', 'ff'] - mean))
    print(f"{'  davon Kern - Iowa':26s}" + text(band['kern', 'ff'] - band['iowa', 'ff']))
    print(f"{'  davon Iowa - Mitte':26s}" + text(band['iowa', 'ff'] - mean))
