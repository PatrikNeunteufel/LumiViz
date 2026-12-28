"""S317, 36-5: Moden des Kontrabasses mit dem Fit von make_violin.py.

Aufruf: python -X utf8 -B <diese Datei> <rau|rau_viola|guettler> <rau.npz|g.npz> <moden.txt>
rau: Rohdaten Rau u. a. 2023, 45 Hz bis 6 kHz; guettler: Abb. 7 der Arbeit von 2008 ("cushion"), 40 bis 497 Hz.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"))
import make_violin as v  # noqa: E402  (setzt die Zahl der Rechen-Threads vor numpy)
import numpy as np  # noqa: E402

kind, d = sys.argv[1], np.load(sys.argv[2])
if kind == "guettler":
    f, L, deg = (d[f"cushion_{k}"] for k in ("f", "dB", "deg"))
    Y = 10 ** (L / 10) * np.exp(-1j * np.radians(deg + 180))
    v.FROM, v.TO, v.WHOLE_HZ = 40.0, 497.0, 22.0
else:
    n = {"rau": "bass", "rau_viola": "viola"}[kind]
    f, Y = d[f"{n}_f"][::4], -d[f"{n}_v"][::4]                     # Schritt 0,73 Hz; Laser und Schlag zaehlen gegeneinander
    v.FROM, v.TO, v.WHOLE_HZ = (45.0, 6000.0, 22.0) if n == "bass" else (180.0, 6000.0, 40.0)
m = (f >= v.FROM) & (f < v.TO)
f, Y = f[m], Y[m]
fj, s, phi, phi0, tau, model = v.fit_modes(f, Y * np.exp(-2j * np.pi * f * 1.2e-3))
model = model * np.exp(2j * np.pi * f * 1.2e-3)
print(f"{kind}: {len(fj)} Moden, Laufzeit {1e6 * (tau - 1.2e-3):.1f} us, Bewegung im Ganzen {v.WHOLE_HZ:.0f} Hz {1 / max(phi0, 1e-9) ** 2:.2f} kg")
edges = [40, 63, 100, 200, 400, 800, 1600, 3000, 6000]
G = v.terms(2 * np.pi * f, fj, s).real @ phi ** 2
for a, b in zip(edges[:-1], edges[1:]):
    q = (f >= a) & (f < b)
    if q.any():
        print(f"  {a:5d}-{b:5d} Hz: Fehler Betrag {np.sqrt(np.mean((20 * np.log10(np.abs(model[q] / Y[q]))) ** 2)):5.2f} dB, komplex {100 * np.sqrt(np.mean(np.abs(model[q] / Y[q] - 1) ** 2)):5.1f} %, "
              f"Re Y Messung {Y[q].real.mean():.5f} ohne Laufzeit {(Y[q] * np.exp(2j * np.pi * f[q] * (tau - 1.2e-3))).real.mean():.5f} Moden {G[q].mean():.5f}, {int(((fj >= a) & (fj < b)).sum())} Moden")
top = np.argsort(-phi ** 2 / (2 * s))[:12]
print("  staerkste (Hz, Q, kg, s/kg): " + "; ".join(f"{fj[k]:.1f} Q{np.pi * fj[k] / s[k]:.0f} {1 / phi[k] ** 2:.2f} {phi[k] ** 2 / 2 / s[k]:.4f}" for k in sorted(top)))
with open(sys.argv[3], "w", encoding="utf-8", newline="\n") as out:
    out.write(f"# {kind}: Moden (S317, 2026-12-28_S317_bass_fit.py), Bezug 1 s/kg\n# f_Hz  Q  Masse_kg; Bewegung im Ganzen {v.WHOLE_HZ:.0f} Hz, Q {v.WHOLE_Q:.0f}, {1 / max(phi0, 1e-9) ** 2:.4g} kg\n")
    for a, b, c in zip(fj, s, phi):
        out.write(f"{a:.3f} {np.pi * a / b:.3f} {1 / c ** 2:.6g}\n")
