"""S319 (36-7): Fassungen der Abstrahlung je Band, nachgerechnet an den Tabellen des Kerns (die Abstrahlung wirkt nicht auf Saite und Bogen zurueck).

    python 2026-12-28_S319_abstrahlung_fassungen.py tabelle <kern_arco.tsv> <kurven.json> <double_bass.lvinstbody>
        BO3 a je Fassung gegen die Mitte der Sammlungen und gegen jede Sammlung allein; Energie: um wie viel leiser der Koerper wird,
        damit er nirgends mehr abstrahlt, als er aufnimmt
    python ... filter <liste.tsv> <zielordner> <fassung> <kurven.json>
        dieselbe Korrektur als Filter ohne Phase auf die WAV des Messfalls (fuer Lautheit und Dynamik mit ziele_messung)

kurven.json aus 2026-12-28_S319_abstrahlung_aus_stegkraft.py (aus dem ff wie in BO14 a, oder den dort genannten Staerken).
"""
import csv
import json
import math
import pathlib
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OPEN = dict(violin="GDAE", viola="CGDA", cello="CGDA", bass="EADG")
ALL = ("iowa", "tinysol", "tunote")
FREE = ("iowa", "tunote")                       # reflexionsarm
VERSIONS = {"heute": None, "mitte": ALL, "frei": FREE, "raum": ("tinysol",), "frei_quellen": FREE}


def correction(curves, version, inst):
    """f -> dB; between the band centres linear in log f, outside the last value. frei_quellen: violin and the bass below 340 Hz stay."""
    use = VERSIONS[version]
    if use is None or (version == "frei_quellen" and inst == "violin"):
        return lambda f: np.zeros_like(np.asarray(f, float))
    c = curves[inst]
    d = np.nanmean([c[q] for q in use if q in c], axis=0) - np.array(c["built"])
    centre = np.sqrt(np.array(c["edges"][:-1]) * np.array(c["edges"][1:]))
    ok = np.isfinite(d)
    if version == "frei_quellen" and inst == "bass":
        d = np.where(centre < 340, 0.0, d)
    return lambda f: np.interp(np.log(np.maximum(f, 1.0)), np.log(centre[ok]), d[ok])


def med(x):
    x = np.array(x, float)
    return float(np.nanmedian(x)) if np.isfinite(x).any() else math.nan


def read(path):
    out = []
    for z in csv.DictReader(open(path, encoding="utf-8"), delimiter="\t"):
        num = lambda k: float(z[k]) if z[k] not in ("", "nan") else math.nan
        out.append(dict(q=z["quelle"], i=z["instrument"], st=z["staerke"], s=z["saite"], midi=int(float(z["midi"])), f0=num("f0"), c=num("schwerpunkt_hz"),
                        h=np.array([num(f"h{k}") for k in range(1, 31)])))
    return out


def moved(z, corr):
    f = z["f0"] * np.arange(1, 31)
    p, d = 10 ** (z["h"] / 10), corr(f)
    q = p * 10 ** (d / 10)
    return {**z, "h": z["h"] + d - 10 * math.log10(np.nansum(q) / np.nansum(p)), "c": z["c"] * (np.nansum(q * f) / np.nansum(q)) / (np.nansum(p * f) / np.nansum(p))}


def held(core, sets, inst):
    good = total = 0
    high = {}
    for st in ("pp", "mf", "ff"):
        for s in OPEN[inst]:
            r = [[z for z in x if z["i"] == inst and z["st"] == st and z["s"] == s] for x in sets]
            r = [x for x in r if len(x) >= 5]
            keys = {z["midi"] for x in r for z in x}
            m = [z for z in core if z["i"] == inst and z["st"] == st and z["s"] == s and z["midi"] in keys]
            if not m or not r:
                continue
            off = np.array([med([z["h"][k] for z in m]) - np.mean([med([z["h"][k] for z in x]) for x in r]) for k in range(10)])
            sp = med([z["c"] for z in m]) / math.exp(np.mean([math.log(med([z["c"] for z in x])) for x in r]))
            wrong = sum(abs(o) > (3 if k < 4 else 5) for k, o in enumerate(off)) + (max(sp, 1 / sp) > 1.22)
            good, total = good + (wrong <= 1), total + 1
            high.setdefault(st, []).append(np.nanmean(off[4:]))
    return good, total, np.mean(high["ff"]) - np.mean(high["pp"]) if "pp" in high and "ff" in high else math.nan


def energy(path, corr, lowest):
    b = json.load(open(path, encoding="utf-8"))
    m = [x for x in b["modes"]]
    fj, eta = np.array([x["f"] for x in m]), np.array([x["eta"] for x in m])
    phi, g = np.array([x["bridge"][0] for x in m]), np.array([[abs(complex(*r)) for r in x["radiation"]] for x in m])
    f = np.arange(lowest, 10000, 1.0)
    w = 2 * np.pi * f[:, None]
    t = 1j * w / ((2 * np.pi * fj) ** 2 - w ** 2 + 2j * eta * np.pi * fj * w)
    received = t.real @ phi ** 2
    raw = (np.abs(t * w * phi) ** 2) @ (g ** 2).mean(axis=1)            # over all directions: the modes add in power
    share = raw * 4 * np.pi * 1.2 ** 2 / (1.2 * 343.0) / received
    after = share * 10 ** (corr(f) / 10)
    return 10 * math.log10(share.max() / after.max()), f[int(np.argmax(after))]


if sys.argv[1] == "tabelle":
    core, rec, curves = read(sys.argv[2]), read(HERE / "2026-12-26_S311_ziele_arco.tsv"), json.load(open(sys.argv[3]))
    bodies = HERE.parents[6] / "asset/loop/instrument_bodies"
    files = dict(violin=bodies / "violin_stoppani.lvinstbody", viola=bodies / "viola.lvinstbody", cello=bodies / "cello.lvinstbody", bass=pathlib.Path(sys.argv[4]))
    by = {q: [z for z in rec if z["q"] == q] for q in ALL}
    print("BO3 a, Gruppen: Violine / Viola / Cello / Kontrabass = Summe; Kippen H5-H10 pp nach ff; Pegel des Koerpers nach der Energiegrenze\n")
    print("| Fassung | gegen die Mitte | gegen Iowa | gegen TinySOL | gegen TU-Note | Kippen in dB | Pegel in dB (engste Stelle) |\n" + "|---" * 7 + "|")
    for v in VERSIONS:
        corr = {i: correction(curves, v, i) for i in OPEN}
        c = [moved(z, corr[z["i"]]) for z in core]
        cells = []
        tilt = []
        for sets in ([by[q] for q in ALL], [by["iowa"]], [by["tinysol"]], [by["tunote"]]):
            got = [held(c, sets, i) for i in OPEN]
            got = [g for g in got if g[1]]
            tilt = tilt or [g[2] for g in got]
            cells.append(" / ".join(f"{g[0]}" for g in got) + f" = {sum(g[0] for g in got)} von {sum(g[1] for g in got)}")
        level = [energy(files[i], corr[i], dict(violin=180, viola=125, cello=90, bass=45)[i]) for i in OPEN]
        print(f"| {v} | " + " | ".join(cells) + " | " + " / ".join(f"{t:+.1f}" for t in tilt) + " | " + " / ".join(f"{a:+.1f} ({f:.0f} Hz)" for a, f in level) + " |")
    print("\nEine Sammlung gegen die andere (Massstab fuer das Erreichbare):")
    for a, b in (("iowa", "tinysol"), ("iowa", "tunote"), ("tinysol", "tunote")):
        got = [held(by[a], [by[b]], i) for i in OPEN]
        print(f"  {a} gegen {b}: " + " / ".join(f"{g[0]} von {g[1]}" for g in got))
else:
    target, version, curves = pathlib.Path(sys.argv[3]), sys.argv[4], json.load(open(sys.argv[5]))
    target.mkdir(parents=True, exist_ok=True)
    corr = {i: correction(curves, version, i) for i in OPEN}
    lines = open(sys.argv[2], encoding="utf-8-sig").read().splitlines()

    def one(line):
        c = line.split("\t")
        source = pathlib.Path(c[5])
        raw = source.read_bytes()
        x = np.frombuffer(raw[44:], np.float32).reshape(-1, 2).astype(float)
        n = 1 << 18
        y = np.fft.irfft(np.fft.rfft(x, n, axis=0) * 10 ** (corr[c[1]](np.fft.rfftfreq(n, 1 / 48000)) / 20)[:, None], n, axis=0)[:len(x)]
        (target / source.name).write_bytes(raw[:44] + y.astype(np.float32).tobytes())
        c[5] = str(target / source.name)
        return "\t".join(c)

    with ThreadPoolExecutor(8) as pool:
        out = list(pool.map(one, [l for l in lines if l.strip()]))
    (target / "list.tsv").write_text("\n".join(out) + "\n", encoding="utf-8")
    print(version, len(out))
