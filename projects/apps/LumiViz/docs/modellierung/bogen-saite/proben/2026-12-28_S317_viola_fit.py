"""S317, 36-5: Moden der Viola aus Maestre u. a. 2013 Abb. 4 (Y_hh, Betrag und Phase) mit dem Fit von make_violin.py.

Aufruf: python -X utf8 -B <diese Datei> <m.npz aus 2026-12-28_S317_maestre_lesen.py> <moden.txt> [viola|violin|cello]
Bezug 0 dB = 1 s/kg (an Violine und Cello derselben Abbildung geprueft). 110 Hz bis 6 kHz; die Halterung unter 100 Hz traegt die eine
Mode bei 40 Hz. Der Fit sucht eine Laufzeit um 1,2 ms; die Quelle ist laufzeitbereinigt, sie wird deshalb vorher eingesetzt.
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"))
import make_violin as v  # noqa: E402  (setzt die Zahl der Rechen-Threads vor numpy)
import numpy as np  # noqa: E402

name = sys.argv[3] if len(sys.argv) > 3 else "viola"
d = np.load(sys.argv[1])
f, Y = d[f"{name}_f"], d[f"{name}_Y"]
v.FROM, v.TO = 110.0, 6000.0
m = (f >= v.FROM) & (f < v.TO)
f, Y = f[m], Y[m]
fj, s, phi, phi0, tau, model = v.fit_modes(f, Y * np.exp(-2j * np.pi * f * 1.2e-3))
model = model * np.exp(2j * np.pi * f * 1.2e-3)
print(f"{name}: {len(fj)} Moden, Laufzeit {1e6 * (tau - 1.2e-3):.1f} us Rest, Masse des Ganzen {1 / max(phi0, 1e-9) ** 2:.2f} kg")
print("Fehler |M - Y| / |Y| in dB (rms des Betrags):", ", ".join(
    f"{a}-{b} Hz {np.sqrt(np.mean((20 * np.log10(np.abs(model[(f >= a) & (f < b)] / Y[(f >= a) & (f < b)]))) ** 2)):.2f}"
    for a, b in ((110, 200), (200, 400), (400, 800), (800, 1600), (1600, 3000), (3000, 6000))))
top = np.argsort(-phi ** 2 / (2 * s))[:12]
print("staerkste Moden (Hz, Q, Masse kg, |Y| s/kg):")
for k in sorted(top):
    print(f"  {fj[k]:7.1f}  Q {np.pi * fj[k] / s[k]:5.1f}  {1 / phi[k] ** 2:7.3f} kg  {phi[k] ** 2 / (2 * s[k]):.4f}")
hi = (d[f"{name}_f"] >= 5000) & (d[f"{name}_f"] < 6000)
late = np.exp(2j * np.pi * d[f"{name}_f"] * (tau - 1.2e-3))        # Restlaufzeit der Messkette, siehe 2026-12-28_S317_viola_laufzeit.py
print("mittlerer Leitwert 5-6 kHz: wie gemessen", round(float(d[f"{name}_Y"][hi].real.mean()), 5), "ohne Restlaufzeit",
      round(float((d[f"{name}_Y"] * late)[hi].real.mean()), 5), "Moden", round(float((v.terms(2 * np.pi * d[f"{name}_f"][hi], fj, s).real @ phi ** 2).mean()), 5),
      "s/kg; Moden 3-6 kHz:", int((fj >= 3000).sum()))
with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as out:
    out.write(f"# {name}: Moden an Maestre, Scavone & Smith 2013 Abb. 4 (Y_hh) gefittet (S317), Bezug 1 s/kg\n# f_Hz  Q  Masse_kg; dazu die Bewegung im Ganzen: {v.WHOLE_HZ:.0f} Hz, Q {v.WHOLE_Q:.0f}, {1 / phi0 ** 2:.4g} kg\n")
    for a, b, c in zip(fj, s, phi):
        out.write(f"{a:.3f} {np.pi * a / b:.3f} {1 / c ** 2:.6g}\n")
