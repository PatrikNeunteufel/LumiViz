"""36-8a (S321): Spielweisen am gebauten Kern gegengerechnet, mit 2026-12-28_S321_spielweisen.cpp.

  python -X utf8 -B 2026-12-28_S321_spielweisen_kern.py <repo> <arbeitsordner mit spielweisen.exe> [threads]

Je Instrument vier Tasten (drei Halbtoene ueber jeder leeren Saite), Staerken mf und ff nach dem gestimmten Weg (bow_path.json).
Gemessen am Hoerort: Stegkraft mal Abstrahlung des Koerpers, Lautheit (K-Bewertung, Maximum ueber 0,4 s), Schwerpunkt, immer gegen
denselben Ton normal gestrichen. Der Daempfer ist eine Punktmasse am Steg: M = 1 + m phi phi^T, Moden neu geloest.
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from scipy.linalg import eigh
sys.path.insert(0, str(Path(__file__).resolve().parent))
import importlib
mess = importlib.import_module("2026-12-28_S321_spielweisen")

repo, out = Path(sys.argv[1]), Path(sys.argv[2])
threads = sys.argv[3] if len(sys.argv) > 3 else "8"
FS = 48000
INS = ["violin", "viola", "cello", "bass"]
OPEN = [[55, 62, 69, 76], [48, 55, 62, 69], [36, 43, 50, 57], [28, 33, 38, 43]]
LEN = [0.327, 0.375, 0.690, 1.06]
KRAFT = [3.0, 3.5, 4.0, 8.0]  # forceLimit des Kerns, als Massstab der Kraft zwischen den Instrumenten
MASSEN = [(6.44, 8.38), (8.38, 12.0), (6.0, 20.0), (12.0, 40.0)]  # g; belegt nur Violine (Evangelista & Freire 2022), Cello 6 g Haendler
BODY = [repo / "asset/loop/instrument_bodies/violin_stoppani.lvinstbody", repo / "asset/loop/instrument_bodies/viola.lvinstbody",
        repo / "asset/loop/instrument_bodies/cello.lvinstbody",
        repo.parent / "samples/Klasse 3 - Bogen-Saite/Rau_FA2023_Impulsantworten/body/double_bass.lvinstbody"]
daten = json.load(open(repo / "projects/apps/LumiViz/tests/common/TestSupport/werte/bow_path.json", encoding="utf-8"))["instruments"]


daten.update(json.load(open(BODY[3].parent / "bow_path.json", encoding="utf-8"))["instruments"])  # Kontrabass, nicht im Repo


def koerper(i, s, masse=0.0):
    b = json.load(open(BODY[i], encoding="utf-8"))["modes"]
    w = 2 * np.pi * np.array([m["f"] for m in b]); eta = np.array([m["eta"] for m in b])
    phi = np.array([m["bridge"][s] for m in b], float)
    rad = np.array([[complex(*r) for r in m["radiation"]] for m in b])
    if masse:
        w2, V = eigh(np.diag(w ** 2), np.eye(len(w)) + masse * np.outer(phi, phi))
        wn = np.sqrt(np.maximum(w2, 1.0))
        eta = (V ** 2 * (eta * w)[:, None]).sum(axis=0) / wn
        phi, rad, w = V.T @ phi, V.T @ rad, wn
    return w, eta, phi, rad


def antwort(k, n):
    w, eta, phi, rad = k
    om = 2 * np.pi * np.fft.rfftfreq(n, 1 / FS)
    H = np.zeros((rad.shape[1], len(om)), complex)
    for wi, e, p, r in zip(w, eta, phi, rad):
        if p:
            H += (r[:, None] * p) * (-om ** 2 / (wi ** 2 - om ** 2 + 1j * e * wi * om))
    return H


def weg(i, s, key, st):
    q = daten[INS[i]] if INS[i] in daten else daten["double_bass"]
    e = q["bowPath"][s]
    def bei(name):
        x, y = np.array(e[name]["points"], float).T
        return float(np.exp(np.interp(key, x, np.log(y))))
    n = {"mf": "Mf", "ff": "Ff"}[st]
    soft, laut = 0.8, bei([k for k in e if k.lower().startswith("loudest")][0])
    d = bei("distance" + n)
    return d, d * soft * (laut / soft) ** {"mf": 0.5, "ff": 1.0}[st], bei("acceleration" + n), bei("force" + n)


jobs, info, koerperVon = [], {}, {}
def job(kind, i, s, key, ort, body, sek, werte, st, name):
    id_ = f"r{len(jobs):04d}"
    jobs.append(" ".join(map(str, [id_, kind, i, s, key, 440 * 2 ** ((key - 69) / 12), ort, out / f"{body}.txt", sek, *(list(werte) + [0] * 6)[:6]])))
    info[id_] = (i, s, st, name, body)

for i in range(4):
    for s in range(4):
        key = OPEN[i][s] + 3
        L, klingt = LEN[i], LEN[i] * 2 ** (-3 / 12)
        for g in (0.0, *MASSEN[i]):
            n = f"k{i}{s}_{g:g}"
            koerperVon[n] = koerper(i, s, g / 1000)
            np.savetxt(out / f"{n}.txt", np.column_stack([koerperVon[n][0] / 2 / np.pi, koerperVon[n][1], koerperVon[n][2]]))
        k0 = f"k{i}{s}_0"
        for st in ("mf", "ff"):
            d, v, a, F = weg(i, s, key, st)
            job("arco", i, s, key, d * klingt, k0, 1.6, (v, a, F), st, "arco")
            for g in MASSEN[i]:
                job("arco", i, s, key, d * klingt, f"k{i}{s}_{g:g}", 1.6, (v, a, F), st, f"mute {MASSEN[i].index(g) + 1}")
            for r, nm in ((5 / 327, "pont 5 mm"), (8 / 327, "pont 8 mm")):
                for fk in (1.0, 2.0):
                    job("arco", i, s, key, r * L, k0, 1.6, (v, a, F * fk), st, f"{nm} F x{fk:g}")
            for fk in (0.25, 0.5, 1.0):
                job("arco", i, s, key, 60 / 327 * L, k0, 1.6, (v, a, F * fk), st, f"tasto 60 mm F x{fk:g}")
            for rate in (8.0, 12.5):
                for fk in (0.6, 1.0):
                    job("trem", i, s, key, d * klingt, k0, 1.6, (v, rate, F * fk), st, f"trem {rate:g}/s F x{fk:g}")
            # Demoucron 2010 Abb. 4 (Violine): 90 und 150 bpm, mf und f; Kraft der anderen im Verhaeltnis der Kraftgrenzen
            for T, V, fz in ((1 / 6, *((0.33, 0.65) if st == "mf" else (0.75, 2.1))), (0.1, *((0.50, 1.85) if st == "mf" else (0.60, 3.3)))):
                job("spic", i, s, key, d * klingt, k0, 1.2, (V, T, fz * KRAFT[i] / 3, 0.6, 53), st, f"spic {1000 * T:.0f} ms")
            if st == "ff":
                for r in (0.15, 0.25, 0.35, 0.45):
                    job("pluck", i, s, key, r * L, k0, 1.6, (1.0, 0.02, 0.0005), st, f"pizz {r:.2f} L 1 N")
                for c in (1e4, 1e5):
                    job("strike", i, s, key, d * klingt, k0, 1.6, (0.5, 0.043, c), st, f"legno {c:.0e} N/m")
(out / "jobs.tsv").write_text("\n".join(jobs) + "\n", encoding="utf-8")
print(len(jobs), "Laeufe", flush=True)
subprocess.run([str(out / "spielweisen.exe"), str(out / "jobs.tsv"), str(out), threads], check=True)

N = 1 << 17
with ThreadPoolExecutor(8) as ex:
    H = dict(zip(koerperVon, ex.map(lambda k: antwort(k, N), koerperVon.values())))


def werte(id_):
    x = np.fromfile(out / f"{id_}.f32", np.float32).astype(float)
    art = info[id_][3]
    p = np.fft.irfft(np.fft.rfft(x - x[0], N) * H[info[id_][4]], N).T[: len(x)]
    if art.startswith("pizz"):
        p = p[int(0.018 * FS):]  # nur das Loslassen
    P = np.sum(np.abs(np.fft.rfft(p[: int(1.2 * FS)], axis=0)) ** 2, axis=1); f = np.fft.rfftfreq(min(len(p), int(1.2 * FS)), 1 / FS)
    m = (f > 50) & (f < 16000)
    return mess.lautheit(p, FS), np.sum(f[m] * P[m]) / np.sum(P[m]), mess.stoss(p, FS)[2], not np.isfinite(x).all()


with ThreadPoolExecutor(8) as ex:
    w = dict(zip(info, ex.map(werte, info)))
sl = {z.split("\t")[0]: tuple(map(float, z.split("\t")[1:])) for z in open(out / "slips.tsv", encoding="utf-8")}
bezug = {info[k][:3]: w[k] for k in info if info[k][3] == "arco"}
print("nicht endlich:", sum(v[3] for v in w.values()))
print("\nMedian ueber die vier Saiten [kleinster .. groesster]; LU gegen arco, Schwerpunkt : arco, Anteil mit einer Gleitphase je Periode, Gleitphasen je Periode")
gr = {}
for k, (i, s, st, name, _) in info.items():
    b = bezug[(i, s, st)]
    gr.setdefault((name, st), {}).setdefault(i, []).append((w[k][0] - b[0], w[k][1] / b[1], *sl[k], w[k][2]))
for (name, st), je in sorted(gr.items()):
    print(f"{name:22}{st}")
    for i, v in je.items():
        a = np.array(v)
        q = lambda c, n=1: f"{np.nanmedian(a[:, c]):.{n}f} [{np.nanmin(a[:, c]):.{n}f} .. {np.nanmax(a[:, c]):.{n}f}]"
        print(f"    {INS[i]:7} LU {q(0):26} Schw {q(1, 2):24} eine {q(2, 2):22} je Per. {q(3, 2):20} -20 dB {np.nanmedian(a[:, 4]):.0f} ms")
