"""36-8a (S321), dritter Teil: gibt es ueberhaupt Werte, mit denen der Kern Spiccato und Tremolo sauber spielt?

  python -X utf8 -B 2026-12-28_S321_spielweisen_zufall.py <arbeitsordner mit spielweisen.exe>

Zufaellige Punkte (fester Startwert) an leeren und gegriffenen Saiten. Kennzahl: Anteil der Kontaktzeit (Spiccato) bzw. der Dauer
(Tremolo) mit genau einer Gleitphase je Periode. Obergrenze: beim Spiccato fehlen die ersten Perioden bis zum ersten Loesen, beim
Tremolo die Umkehr; sauber heisst hier ab 0,6 (Spiccato) und ab 0,5 (Tremolo).
"""
import subprocess, sys
from pathlib import Path
import numpy as np

out = Path(sys.argv[1]); ziel = out / "zufall"; ziel.mkdir(exist_ok=True)
LEN = [0.329, 0.37, 0.69, 1.06]
FALL = [(0, 0, 55, 1), (0, 1, 67, 1), (0, 2, 69, 1), (1, 0, 48, 1), (1, 2, 67, 1), (2, 1, 43, 1.33), (2, 3, 62, 1.33), (3, 1, 33, 2.67), (3, 3, 48, 2.67)]
NAME = ["violin", "viola", "cello", "bass"]
OPEN = [[55, 62, 69, 76], [48, 55, 62, 69], [36, 43, 50, 57], [28, 33, 38, 43]]
rng = np.random.default_rng(321)
jobs, info = [], []
for i, s, key, kraft in FALL:
    hz = 440 * 2 ** ((key - 69) / 12); L = LEN[i] * 2 ** (-(key - OPEN[i][s]) / 12)
    for kind, n in (("spic", 450), ("trem", 200)):
        for _ in range(n):
            v = float(np.exp(rng.uniform(np.log(0.08), np.log(1.2)))); F = kraft * float(np.exp(rng.uniform(np.log(0.15), np.log(4))))
            beta = 1 / rng.uniform(6, 16)
            if kind == "spic":
                w = [v, rng.uniform(0.1, 0.3), F, rng.uniform(0.4, 0.7), rng.uniform(20, 120), 0]; sek = 0.3
            else:
                w = [v, rng.uniform(6, 13), F, 0, 0, 0]; sek = 1.2
            id_ = f"z{len(jobs):05d}"
            jobs.append(" ".join(map(str, [id_, kind, i, s, key, hz, beta * L, out / f"k{i}{s}_0.txt", sek, *w])))
            info.append((kind, f"{NAME[i]} {key}", 1 / beta, *w[:5]))
(ziel / "jobs.tsv").write_text("\n".join(jobs) + "\n", encoding="utf-8")
subprocess.run([str(out / "spielweisen.exe"), str(ziel / "jobs.tsv"), str(ziel), "8"], check=True)
eins = np.array([float(z.split("\t")[1]) for z in open(ziel / "slips.tsv", encoding="utf-8")])
for f in ziel.glob("z*.f32"):
    f.unlink()
print(len(jobs), "Laeufe")
for kind, grenze in (("spic", 0.6), ("trem", 0.5)):
    print(f"\n{kind}: Taste, bester Anteil, Zahl ab {grenze}, bester Punkt, Median der besten zehn")
    for fall in dict.fromkeys(x[1] for x in info):
        k = [j for j, x in enumerate(info) if x[0] == kind and x[1] == fall]
        k.sort(key=lambda j: -eins[j]); b = np.array([info[j][2:] for j in k[:10]], float)
        t = lambda x: f"1/beta {x[0]:4.1f}  v {x[1]:.2f}  {'T' if kind == 'spic' else 'Rate'} {x[2]:5.2f}  F {x[3]:.2f}" + (f"  Kontakt {x[4]:.2f}  lag {x[5]:3.0f}" if kind == "spic" else "")
        print(f"  {fall:10} {eins[k[0]]:.2f}  {int((eins[k] >= grenze).sum()):3}/{len(k)}   {t(b[0])}   |  {t(np.median(b, axis=0))}")
