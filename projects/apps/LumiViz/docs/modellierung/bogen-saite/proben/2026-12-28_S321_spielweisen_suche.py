"""36-8a (S321), zweiter Teil: Suche fuer Spiccato und Tremolo, Daempfer ueber alle Tasten der Violine, Kraft des Zupfs.

  python -X utf8 -B 2026-12-28_S321_spielweisen_suche.py <repo> <arbeitsordner mit spielweisen.exe>     (ohne Kontrabass-Quelle: siehe _kern.py)

Der erste Teil (2026-12-28_S321_spielweisen_kern.py) muss gelaufen sein, seine Koerperdateien k<i><s>_0.txt werden benutzt.
"""
import json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from scipy.linalg import eigh
sys.path.insert(0, str(Path(__file__).resolve().parent))
import importlib
mess = importlib.import_module("2026-12-28_S321_spielweisen")

repo, out = Path(sys.argv[1]), Path(sys.argv[2])
ziel = out / "suche"; ziel.mkdir(exist_ok=True)
FS, N = 48000, 1 << 17
INS = ["violin", "viola", "cello", "bass"]
OPEN = [[55, 62, 69, 76], [48, 55, 62, 69], [36, 43, 50, 57], [28, 33, 38, 43]]
LEN = [0.327, 0.375, 0.690, 1.06]
BODY = [repo / "asset/loop/instrument_bodies/violin_stoppani.lvinstbody", repo / "asset/loop/instrument_bodies/viola.lvinstbody",
        repo / "asset/loop/instrument_bodies/cello.lvinstbody",
        repo.parent / "samples/Klasse 3 - Bogen-Saite/Rau_FA2023_Impulsantworten/body/double_bass.lvinstbody"]
daten = json.load(open(repo / "projects/apps/LumiViz/tests/common/TestSupport/werte/bow_path.json", encoding="utf-8"))["instruments"]
daten.update(json.load(open(BODY[3].parent / "bow_path.json", encoding="utf-8"))["instruments"])


def moden(i, s):
    b = json.load(open(BODY[i], encoding="utf-8"))["modes"]
    return (2 * np.pi * np.array([m["f"] for m in b]), np.array([m["eta"] for m in b]), np.array([m["bridge"][s] for m in b], float),
            np.array([[complex(*r) for r in m["radiation"]] for m in b]))


def mitMasse(k, masse):
    w, eta, phi, rad = k
    w2, V = eigh(np.diag(w ** 2), np.eye(len(w)) + masse * np.outer(phi, phi))
    wn = np.sqrt(np.maximum(w2, 1.0))
    return wn, (V ** 2 * (eta * w)[:, None]).sum(axis=0) / wn, V.T @ phi, V.T @ rad


def antwort(k, om):
    w, eta, phi, rad = k
    H = np.zeros((rad.shape[1], len(om)), complex)
    for wi, e, p, r in zip(w, eta, phi, rad):
        if p:
            H += (r[:, None] * p) * (-om ** 2 / (wi ** 2 - om ** 2 + 1j * e * wi * om))
    return H


def weg(i, s, key):
    e = (daten[INS[i]] if INS[i] in daten else daten["double_bass"])["bowPath"][s]
    b = lambda n: float(np.exp(np.interp(key, *(lambda p: (p[0], np.log(p[1])))(np.array(e[n]["points"], float).T))))
    d = b("distanceMf")
    return d, d * 0.8 * (b("loudest") / 0.8) ** 0.5, b("forceMf")


OM = 2 * np.pi * np.fft.rfftfreq(N, 1 / FS)
jobs, info = [], {}
def job(kind, i, s, sek, werte, name):
    key = OPEN[i][s] + 3; id_ = f"s{len(jobs):04d}"
    jobs.append(" ".join(map(str, [id_, kind, i, s, key, 440 * 2 ** ((key - 69) / 12), weg(i, s, key)[0] * LEN[i] * 2 ** -0.25, out / f"k{i}{s}_0.txt", sek,
                                   *(list(werte) + [0] * 6)[:6]])))
    info[id_] = (i, s, name)

for i in range(4):
    for s in range(4):
        d, v, F = weg(i, s, OPEN[i][s] + 3)
        job("arco", i, s, 1.6, (v, 2.0, F), "arco")
        for fv in (0.25, 0.5, 1.0):
            for fk in (1.0, 2.0, 3.0):
                job("trem", i, s, 1.6, (v * fv, 12.5, F * fk), ("trem", fv, fk))
        for fv in (0.5, 1.0, 2.0):
            for fk in (1.0, 2.0, 3.0):
                for lag in (30, 53, 80):
                    job("spic", i, s, 1.2, (v * fv, 0.15, F * fk, 0.62, lag), ("spic", fv, fk, lag))
(ziel / "jobs.tsv").write_text("\n".join(jobs) + "\n", encoding="utf-8")
print(len(jobs), "Laeufe", flush=True)
subprocess.run([str(out / "spielweisen.exe"), str(ziel / "jobs.tsv"), str(ziel), "8"], check=True)
paare = [(i, s) for i in range(4) for s in range(4)]
with ThreadPoolExecutor(8) as ex:
    H = dict(zip(paare, ex.map(lambda p: antwort(moden(*p), OM), paare)))
    def lu(id_):
        x = np.fromfile(ziel / f"{id_}.f32", np.float32).astype(float)
        return mess.lautheit(np.fft.irfft(np.fft.rfft(x - x[0], N) * H[info[id_][:2]], N).T[: len(x)], FS)
    L = dict(zip(info, ex.map(lu, info)))
sl = {z.split("\t")[0]: tuple(map(float, z.split("\t")[1:])) for z in open(ziel / "slips.tsv", encoding="utf-8")}
arco = {info[k][:2]: L[k] for k in info if info[k][2] == "arco"}
print("\n1. Spiccato 150 ms und Tremolo 12,5/s, mf: je Instrument Mittel ueber vier Saiten: Anteil eine Gleitphase / Gleitphasen je Periode / LU gegen arco")
gr = {}
for k, (i, s, n) in info.items():
    if n != "arco":
        gr.setdefault(n, [[] for _ in range(4)])[i].append((*sl[k], L[k] - arco[(i, s)]))
for n, je in gr.items():
    print(f"  {n[0]} v x{n[1]:<4} F x{n[2]:g} {('lag %d' % n[3]) if len(n) > 3 else '':7}", "   ".join(f"{INS[i]} " + "%.2f / %.2f / %5.1f" % tuple(np.mean(v, axis=0)) for i, v in enumerate(je)))

print("\n2. Daempfer, Violine: Saegezahn (1/n) je Taste durch den Koerper mit Punktmasse; Lautheit in Sone ueber alle Tasten gemittelt (2^(LU/10)), dB = 33,22 lg")
print("   gemessen (Evangelista & Freire 2022, Tab. 1 und 3): 1,53 g -0,6 .. -1,2; 3,06 g -2,3 .. -3,7; 6,44 g -3,2; 8,38 g -5,4 dB")
def saege(k):
    aus = []
    for s in range(4):
        for t in range(OPEN[0][s], OPEN[0][s] + 13):
            f = 440 * 2 ** ((t - 69) / 12) * np.arange(1, 81); f = f[f < 16000]
            p = np.abs(antwort((k[0], k[1], k[2], k[3]), 2 * np.pi * f)) / np.arange(1, len(f) + 1)
            kw = 1 / (1 + (38 / f) ** 2) ** 2 * 10 ** (0.4 * np.clip(np.log2(f / 1000) + 0.5, 0, 1))  # K-Bewertung genaehert
            aus.append(10 * np.log10(np.sum(p ** 2 * kw)))
    return np.array(aus)
k0 = moden(0, 0)
ohne = saege(k0)
for g in (1.53, 3.06, 4.59, 6.44, 8.38):
    m = saege(mitMasse(k0, g / 1000))
    print(f"   {g:5.2f} g: {33.22 * np.log10(np.mean(2 ** (m / 10)) / np.mean(2 ** (ohne / 10))):5.1f} dB   je Taste {np.percentile(m - ohne, 10):.1f} .. {np.percentile(m - ohne, 90):.1f}")
fr = np.array([200, 280, 400, 630, 1000, 1600, 2500, 4000, 6300.0])
band = lambda k: np.array([10 * np.log10(np.mean(np.abs(antwort(k, 2 * np.pi * np.geomspace(f / 1.12, f * 1.12, 40))) ** 2)) for f in fr])
b0 = band(k0)
for g in (6.44, 8.38):
    print(f"   {g} g je Terz " + "  ".join(f"{int(f)}: {x:.1f}" for f, x in zip(fr, band(mitMasse(k0, g / 1000)) - b0)))
