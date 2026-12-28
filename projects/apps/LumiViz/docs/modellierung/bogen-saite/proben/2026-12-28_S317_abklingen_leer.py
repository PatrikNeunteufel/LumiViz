"""S317, BO7 a: die leeren Saiten. Fehlt auch ihnen Verlust, und sagen zwei Quellen dasselbe?

Aufruf: python -X utf8 -B <diese Datei> <raten.npz> <double_bass.lvinstbody>
Percival 2013 Tab. 3.5: r1 bis r5 und r10 in 1/s an 5 Violinen, 2 Violen, 3 Celli (leere Saiten); Iowa: abklingen_messen.py.
Rechnung: Saite + Koerper; dazu c n dB je Umlauf (Form von eta_F), je Quelle angepasst.
"""
import importlib.util
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
data = np.load(sys.argv[1])
sys.argv = ["", sys.argv[2]]
spec = importlib.util.spec_from_file_location("lage", HERE / "2026-12-28_S317_abklingen_lage.py")
q = importlib.util.module_from_spec(spec)
spec.loader.exec_module(q)
DB = 8.686
rows = []


def add(source, i, s, n, rate):
    own, f, f1, z = q.string(i, s, q.OPEN[i][s], np.array([n]))
    rows.append((source, list(q.OPEN).index(i), n, DB * own[0] / f1, DB * 2 * z * q.conductance(q.body(q.FILES[i]), f)[0], DB * rate / f1))


# Percival 2013 S. 81, am Seitenbild gelesen: r1 r2 r3 r4 r5 r10 je Saite und Instrument
PERCIVAL = {
    ("violin", "E"): "3.0 3.1 7.4 5.9 6.1 11.4  2.9 3.9 7.8 6.1 8.6 15.3  2.9 2.2 6.7 7.3 6.0 9.5  3.7 4.3 5.9 6.4 7.9 12.6  2.8 2.6 6.6 4.1 7.7 11.7",
    ("violin", "A"): "2.5 4.5 6.1 7.5 11.2 29.3  1.7 4.8 5.5 8.6 11.0 30.0  1.7 3.8 3.8 6.1 8.6 25.2  2.5 4.7 5.0 6.8 8.1 32.1  2.1 4.8 4.8 8.0 10.5 38.5",
    ("violin", "D"): "1.7 3.6 6.1 8.2 10.3 28.7  1.2 4.1 3.5 8.5 8.8 26.9  1.5 3.4 3.9 4.6 8.5 28.3  1.3 1.8 4.1 4.1 7.9 18.3  1.0 2.1 3.6 4.5 9.1 45.6",
    ("violin", "G"): "0.7 2.0 2.0 4.1 6.4 20.1  0.6 1.0 2.8 3.6 4.3 20.0  1.0 2.5 3.0 4.8 5.4 24.9  0.4 2.1 1.9 2.5 3.5 9.1  0.6 1.5 1.6 3.8 5.8 22.1",
    ("viola", "A"): "2.9 3.1 6.1 8.3 7.2 21.6  2.3 2.3 5.3 4.7 5.4 15.7",
    ("viola", "D"): "1.3 4.2 2.9 4.5 6.0 17.5  0.9 2.9 5.1 4.5 6.7 12.1",
    ("viola", "G"): "1.4 1.1 3.3 3.2 3.9 18.2  0.9 0.7 1.4 1.7 3.2 10.4",
    ("viola", "C"): "0.6 1.8 3.4 4.2 6.3 11.5  0.6 2.1 1.3 3.1 3.5 8.1",
    ("cello", "A"): "2.5 2.5 4.7 4.0 6.8 15.7  1.6 3.3 2.8 2.9 3.1 6.7  1.7 2.4 3.5 3.9 3.9 8.3",
    ("cello", "D"): "0.8 1.8 3.8 4.1 4.9 17.8  1.3 2.9 4.2 5.0 7.7 17.6  1.8 1.5 3.4 2.4 2.9 10.2",
    ("cello", "G"): "0.3 1.1 1.5 2.0 1.3 6.6  0.6 2.4 1.2 1.8 2.6 7.6  0.5 2.1 1.4 2.2 2.8 7.5",
    ("cello", "C"): "0.4 2.2 2.8 2.7 4.0 15.3  0.4 1.3 1.6 2.7 3.3 16.2  0.4 1.4 1.3 2.1 3.1 11.3"}
for (inst, s), v in PERCIVAL.items():
    for k, r in enumerate(v.split()):
        add(0, inst, s, (1, 2, 3, 4, 5, 10)[k % 6], float(r))
print("Percival:", len(rows), "Werte an", len(rows) // 6, "Saiten")
for a in range(len(data["key"])):
    i, s = data["inst"][a], data["string"][a]
    if (i, s) in q.STRINGS and data["key"][a] == q.OPEN[i][s]:
        for n in range(1, 11):
            if np.isfinite(data["rate"][a, n - 1]) and data["level"][a, n - 1] > -35 and data["rate"][a, n - 1] > 0:
                add(1, i, s, n, data["rate"][a, n - 1] * q.string(i, s, q.OPEN[i][s], np.array([n]))[2] / data["f1"][a])
R = np.array(rows, float)
src, I, N, own, body, meas = R.T
grid = np.exp(np.linspace(np.log(0.002), np.log(0.5), 300))


def report(name, v, m):
    x = np.log(v[m] / meas[m])
    print(f"    {name:34s} Mittel {np.exp(np.median(x)):.2f}, in 1,5 {100 * np.mean(abs(x) < np.log(1.5)):3.0f} %, in 2 {100 * np.mean(abs(x) < np.log(2)):3.0f} %   je Teilton 1 | 2-3 | 4-5 | 10: "
          + " | ".join(f"{np.exp(np.median(x[(N[m] >= a) & (N[m] <= b)])):.2f}" for a, b in ((1, 1), (2, 3), (4, 5), (10, 10))))


best = {}
for k, name in enumerate(("Percival", "Iowa")):
    print(f"\n{name}")
    for i, inst in enumerate(list(q.OPEN) + ["alle"]):
        m = (src == k) & ((I == i) if i < 4 else True)
        if m.sum() < 5:
            continue
        cost = [np.mean(abs(np.log((own + body + c * N)[m] / meas[m]))) for c in grid]
        best[k, i] = grid[int(np.argmin(cost))]
        print(f"  {inst} ({m.sum()} Werte)")
        report("heute", own + body, m)
        report(f"dazu {best[k, i]:.3f} n dB (eta_F + {best[k, i] / DB / np.pi:.1e})", own + body + best[k, i] * N, m)
c = best[0, 4]
print(f"\nGegenprobe: Iowa mit dem Wert aus Percival ({c:.3f} n)")
report("", own + body + c * N, src == 1)
c = best[1, 4]
print(f"Gegenprobe: Percival mit dem Wert aus Iowa ({c:.3f} n)")
report("", own + body + c * N, src == 0)
