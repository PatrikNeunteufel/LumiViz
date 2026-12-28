"""S319 (36-6): das Modell gegen gemessene Ansaetze (Lampis, Zenodo 13374477: Cello-G, starre Enden, beta 0,0786).

Gemessen und gerechnet laufen durch dieselbe Erkennung: Spruenge der Stegkraft (Ableitung, geglaettet), je Periode genau einer.
Striche wie dort: feste Kraft, feste Beschleunigung ueber 6 cm. Zeit = erster Sprung bis zur bleibenden Helmholtz-Bewegung.

  python 2026-12-28_S319_lampis.py <ordner mit ansatz.exe> <ordner der Messung> [threads]
"""
import pathlib
import re
import subprocess
import sys

import numpy as np

WORK, DATA, THREADS = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3] if len(sys.argv) > 3 else "11"
BETA, TRAVEL, F0 = 0.0786, 0.06, 98.0


def wav64(path):
    raw = path.read_bytes()
    at = raw.index(b"data")
    size = int.from_bytes(raw[at + 4:at + 8], "little")
    return np.frombuffer(raw[at + 8:at + 8 + size // 8 * 8], "<f8")


def pitch(x, rate):
    """Grundton im letzten Drittel (Spektrum, 80 bis 115 Hz), sonst F0."""
    y = x[len(x) * 2 // 3:]
    y = (y - y.mean()) * np.hanning(len(y))
    s = np.abs(np.fft.rfft(y, 1 << 19))
    f = np.fft.rfftfreq(1 << 19, 1 / rate)
    m = (f > 85) & (f < 110)
    return f[m][np.argmax(s[m])]


def transient(x, rate, end):
    """(Zeit des ersten Sprungs, Dauer bis zur bleibenden Helmholtz-Bewegung in Perioden oder nan)."""
    x = x[:int(end * rate)]
    if len(x) < 0.1 * rate:
        return np.nan, np.nan
    n = int(0.0004 * rate)
    kernel = np.gradient(np.exp(-0.5 * (np.arange(-3 * n, 3 * n + 1) / n) ** 2))
    d = np.convolve(x, kernel, "same")
    if abs(d.min()) > abs(d.max()):
        d = -d
    f0 = pitch(x, rate)
    period = rate / f0
    # Hoehe der Spruenge: Maximum je Periode, daran die Schwelle
    p = int(period)
    top = np.array([d[max(0, i - p):i + p].max() for i in range(0, len(d), p // 4)])
    top = np.interp(np.arange(len(d)), np.arange(len(top)) * (p // 4), top)
    floor = 0.05 * d.max()
    peak = (d[1:-1] > d[:-2]) & (d[1:-1] >= d[2:]) & (d[1:-1] > np.maximum(0.4 * top[1:-1], floor))
    at = np.flatnonzero(peak) + 1
    if len(at) < 8:
        return np.nan, np.nan
    gaps = np.diff(at) / period
    bad = np.flatnonzero(np.abs(gaps - 1) > 0.12)
    start = 0 if len(bad) == 0 else bad[-1] + 1
    if len(at) - 1 - start < 5 or len(x) - at[-1] > 2.5 * period:
        return at[0] / rate, np.nan
    return at[0] / rate, (at[start] - at[0]) / period


def table(name, rows):
    """Anteil unter 5 / 20 Perioden je Feld aus Kraft und Beschleunigung."""
    fe, ae = [0.8, 1.2, 1.6, 2.0, 2.5, 3.2], [0.1, 0.4, 0.8, 1.3, 1.9, 2.5, 3.2]
    print(f"\n{name}: {len(rows)} Striche; je Feld % unter 20 Perioden (Median der Dauer in Perioden)")
    print("  Kraft N \\ a m/s2 " + "".join(f"{a:>5.1f}-{b:<5.1f}" for a, b in zip(ae, ae[1:])))
    r = np.array(rows)
    for lo, hi in zip(fe, fe[1:]):
        line = f"  {lo:.1f}-{hi:.1f}          "
        for a, b in zip(ae, ae[1:]):
            m = r[(r[:, 0] >= lo) & (r[:, 0] < hi) & (r[:, 1] >= a) & (r[:, 1] < b)]
            ok = m[m[:, 2] < 20] if len(m) else m
            line += f"{100 * len(ok) / len(m):4.0f} ({np.median(ok[:, 2]) if len(ok) else np.nan:3.0f}) " if len(m) else "     -     "
        print(line)
    ok = r[:, 2] < 20
    print(f"  zusammen unter 20 Perioden: {100 * ok.mean():.0f} %")


for model in ("model_A_2", "model_B_2", "model_C_2", "model_D_2"):
    folder = sorted(p for p in (DATA / model).iterdir() if p.is_dir())[0]
    rows = []
    for w in folder.glob("*.wav"):
        m = re.match(r"Fb_([\d.]+)_a_([\d.]+)\.wav", w.name)
        if not m:
            continue
        force, accel = float(m[1]), float(m[2])
        x = wav64(w) * 10
        first, dur = transient(x, 50000, min(len(x) / 50000, 10))
        rows.append((force, accel, dur))
    table(f"{model}/{folder.name}", rows)
    if model == "model_A_2":
        print("  Laenge der ersten Datei s:", len(x) / 50000)

grid = [(f, a) for f in np.arange(0.85, 3.2, 0.1) for a in np.arange(0.15, 3.16, 0.15)]
with open(WORK / "lampis_jobs.tsv", "w") as out:
    for f, a in grid:
        v = (2 * a * TRAVEL) ** 0.5
        out.write(f"2 1 43 {BETA} {v:.5f} {a:.3f} {f:.3f} 1 1 0 0 0 0.15 1 {v / a:.4f} -\n")
dump = WORK / "lampis_dump"
dump.mkdir(exist_ok=True)
subprocess.run([str(WORK / "ansatz.exe"), str(WORK / "lampis_jobs.tsv"), str(WORK / "lampis.tsv"), THREADS, str(dump)], check=True)
rows = []
for i, (f, a) in enumerate(grid):
    x = np.fromfile(dump / f"{i}.f32", "<f4").astype(float)
    rows.append((f, a, transient(x, 96000, len(x) / 96000)[1]))
table("Modell, Saite Cello G", rows)
